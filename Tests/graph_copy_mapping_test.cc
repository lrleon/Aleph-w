/*
                          Aleph_w

  Data structures & Algorithms
  version 2.0.0b
  https://github.com/lrleon/Aleph-w

  This file is part of Aleph-w library

  Copyright (c) 2002-2026 Leandro Rabindranath Leon

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in all
  copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
  SOFTWARE.
*/

/**
 * @file graph_copy_mapping_test.cc
 * @brief The copies of a graph that map its items through their cookies.
 *
 * copy_graph(), inter_copy_graph() and Copy_Graph leave the cookies of the
 * original as they were if the copy fails, take in the nodes a NaN and data
 * without ==, and let out what the assignment of that data throws. Without
 * a mapping, they touch no cookie. build_subgraph() does not take for its
 * own what another algorithm left in a cookie.
 */
#include <cstddef>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

#include <tpl_array.H>
#include <tpl_graph.H>
#include <tpl_graph_utils.H>
#include <tpl_components.H>

#include "allocation_failure.H"
#include "graph_harness.H"

using namespace Aleph;

namespace
{
  /// What the cookies have before a copy
  enum class Before
  {
    null,   ///< nothing
    own,    ///< the address of their own node or arc
    apart,  ///< that of something out of the graph
    mapped  ///< the mapping of another copy
  };

  constexpr Before All_Before[] = {Before::null, Before::own, Before::apart, Before::mapped};

/// Whether an item is the one looked for: the predicate of
/// exists_node() and exists_arc(). A named type, not a lambda: MSVC
/// stopped with an internal error on a generic lambda within those of a
/// typed test
template <class T>
struct Is_Item
{
  T * item;  ///< The item looked for

  /// Whether `r` is the item looked for
  bool operator () (const T * r) const noexcept { return r == item; }
};

/// The predicate of whether an item is `item`
template <class T>
Is_Item<T> is_item(T * item) noexcept
{
  return Is_Item<T>{item};
}

  /// A graph with a loop, two parallel arcs and a cycle; from its first node
  /// the others are reached, also if it is directed
  template <class GT>
  struct Sample
  {
    static constexpr int N = 4;

    GT g, other;
    int apart = 0;
    Array<void *> nodes, arcs; ///< the cookies that set() left

    Sample()
    {
      typename GT::Node * p[N];
      for (int i = 0; i < N; ++i)
        p[i] = g.insert_node(i);
      g.insert_arc(p[0], p[1], 10);
      g.insert_arc(p[0], p[1], 11);
      g.insert_arc(p[1], p[1], 12);
      g.insert_arc(p[1], p[2], 13);
      g.insert_arc(p[2], p[3], 14);
      g.insert_arc(p[3], p[0], 15);
    }

    void set(const Before before)
    {
      g.for_each_node([] (auto p) { NODE_COOKIE(p) = nullptr; });
      g.for_each_arc([] (auto a) { ARC_COOKIE(a) = nullptr; });
      if (before == Before::mapped)
        copy_graph(other, g, true);
      else if (before != Before::null)
        {
          void * out = &apart;
          const bool own = before == Before::own;
          g.for_each_node([=] (auto p) { NODE_COOKIE(p) = own ? static_cast<void *>(p) : out; });
          g.for_each_arc([=] (auto a) { ARC_COOKIE(a) = own ? static_cast<void *>(a) : out; });
        }
      nodes.empty();
      arcs.empty();
      g.for_each_node([this] (auto p) { nodes.append(NODE_COOKIE(p)); });
      g.for_each_arc([this] (auto a) { arcs.append(ARC_COOKIE(a)); });
    }

    /// Whether every cookie is the one that set() left
    bool untouched()
    {
      bool same = true;
      size_t i = 0, j = 0;
      g.for_each_node([&] (auto p) { same = same and NODE_COOKIE(p) == nodes(i++); });
      g.for_each_arc([&] (auto a) { same = same and ARC_COOKIE(a) == arcs(j++); });
      return same;
    }
  };

  /// Calls f(name, copy), where copy(target, source) is each of the copies
  /// that map
  template <class GT, class F>
  void with_each_copy(F f)
  {
    f("copy_graph()", [] (GT & c, GT & g) { copy_graph(c, g, true); });
    f("inter_copy_graph()", [] (GT & c, GT & g) { inter_copy_graph(c, g, true); });
    f("Copy_Graph", [] (GT & c, GT & g) { Copy_Graph<GT>()(c, g, true); });
  }

  std::string where(const char * name, const Before before, const size_t n = 0)
  {
    return std::string(name) + ", cookies " + std::to_string(static_cast<int>(before))
      + ", failure " + std::to_string(n);
  }

  /// Checks that `c`, a copy of the graph of `s` that ended, maps each
  /// item with its image, which has the information of the original, and
  /// in its cookie what the original had, or the original if it had
  /// nothing. A function with loops, and not lambdas: within the generic
  /// lambda of with_each_copy(), the lambdas of each node and each arc
  /// stopped MSVC with an internal error
  template <class GT>
  void expect_mapped_images(Sample<GT> & s, GT & c, const char * name, const Before before)
  {
    ASSERT_EQ(c.get_num_nodes(), s.g.get_num_nodes()) << where(name, before);
    ASSERT_EQ(c.get_num_arcs(), s.g.get_num_arcs()) << where(name, before);
    size_t i = 0;
    for (Node_Iterator<GT> it(s.g); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr_ne();
        auto q = mapped_node<GT>(p);
        void * had = s.nodes(i++);
        ASSERT_TRUE(c.exists_node(is_item(q))) << where(name, before);
        EXPECT_EQ(q->get_info(), p->get_info()) << where(name, before);
        EXPECT_EQ(NODE_COOKIE(q), had == nullptr ? static_cast<void *>(p) : had) << where(name, before);
      }
    size_t j = 0;
    for (Arc_Iterator<GT> it(s.g); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr_ne();
        auto b = mapped_arc<GT>(a);
        void * had = s.arcs(j++);
        ASSERT_TRUE(c.exists_arc(is_item(b))) << where(name, before);
        EXPECT_EQ(b->get_info(), a->get_info()) << where(name, before);
        EXPECT_EQ(ARC_COOKIE(b), had == nullptr ? static_cast<void *>(a) : had) << where(name, before);
        EXPECT_EQ(c.get_src_node(b), mapped_node<GT>(s.g.get_src_node(a))) << where(name, before);
        EXPECT_EQ(c.get_tgt_node(b), mapped_node<GT>(s.g.get_tgt_node(a))) << where(name, before);
      }
  }

  /// Checks that the cookies of the items of `c`, a copy without a
  /// mapping, are null: a function with loops, as expect_mapped_images()
  template <class GT>
  void expect_null_cookies(GT & c, const char * name, const Before before)
  {
    for (Node_Iterator<GT> it(c); it.has_curr(); it.next_ne())
      EXPECT_EQ(NODE_COOKIE(it.get_curr_ne()), nullptr) << where(name, before);
    for (Arc_Iterator<GT> it(c); it.has_curr(); it.next_ne())
      EXPECT_EQ(ARC_COOKIE(it.get_curr_ne()), nullptr) << where(name, before);
  }
}

template <class GT>
struct CopyMapping : public ::testing::Test {};
TYPED_TEST_SUITE(CopyMapping, graph_harness::All_Kinds);

// With each allocation of the copy failing in turn, the original has the
// cookies that it had, and the copy is empty
TYPED_TEST(CopyMapping, ACopyThatFailsLeavesTheCookiesOfTheOriginal)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  with_each_copy<TypeParam>([] (const char * name, auto copy)
    {
      for (const Before before : All_Before)
        {
          Sample<TypeParam> s;
          s.set(before);
          size_t failures = 0;
          for (bool thrown = true; thrown; )
            {
              TypeParam c;
              thrown = false;
              try
                {
                  Fail_At fail(failures + 1);
                  copy(c, s.g);
                }
              catch (const std::bad_alloc &)
                {
                  thrown = true;
                  ++failures;
                }
              if (thrown)
                {
                  ASSERT_TRUE(s.untouched()) << where(name, before, failures);
                  ASSERT_EQ(c.get_num_nodes() + c.get_num_arcs(), 0u) << where(name, before, failures);
                }
            }
          // at least one for each node and each arc
          EXPECT_GE(failures, s.g.get_num_nodes() + s.g.get_num_arcs()) << where(name, before);
        }
    });
}

// The same in a path of more nodes and arcs, about the sizes where the
// cookies saved by the copy go to another block of memory, of 60 each one.
// A failure of each 7, and each one of the last ones
TYPED_TEST(CopyMapping, ALongCopyThatFailsLeavesTheCookiesOfTheOriginal)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  with_each_copy<TypeParam>([] (const char * name, auto copy)
    {
      for (const int n : {59, 60, 61, 120, 121})
        {
          TypeParam g;
          typename TypeParam::Node * last = nullptr;
          for (int i = 0; i <= n; ++i)
            {
              auto p = g.insert_node(i);
              NODE_COOKIE(p) = p;
              if (last != nullptr)
                {
                  auto a = g.insert_arc(last, p, i);
                  ARC_COOKIE(a) = a;
                }
              last = p;
            }

          const auto fails = [&] (const size_t failure)
            {
              TypeParam c;
              try
                {
                  Fail_At fail(failure);
                  copy(c, g);
                }
              catch (const std::bad_alloc &)
                {
                  size_t changed = 0;
                  g.for_each_node([&] (auto p) { changed += NODE_COOKIE(p) != p; });
                  g.for_each_arc([&] (auto a) { changed += ARC_COOKIE(a) != a; });
                  EXPECT_EQ(changed, 0u) << name << ", " << n << " arcs, failure " << failure;
                  return true;
                }
              return false;
            };

          size_t failure = 1;
          while (fails(failure))
            failure += 7;
          EXPECT_GT(failure, static_cast<size_t>(2*n)) << name;

          // a copy that ended mapped the items: their cookies, as before it
          g.for_each_node([] (auto p) { NODE_COOKIE(p) = p; });
          g.for_each_arc([] (auto a) { ARC_COOKIE(a) = a; });
          for (failure -= 6; fails(failure); ++failure)
            ;
        }
    });
}

// A copy that ends maps each item with its image, and the image has what
// the original had, or the original if it had nothing
TYPED_TEST(CopyMapping, ACopyMapsEachItemWithItsImage)
{
  with_each_copy<TypeParam>([] (const char * name, auto copy)
    {
      for (const Before before : All_Before)
        {
          Sample<TypeParam> s;
          s.set(before);
          TypeParam c;
          copy(c, s.g);
          expect_mapped_images(s, c, name, before);
        }
    });
}

namespace
{
  /// The type of graph to which each kind is copied: another one, as
  /// directed as it is
  template <class GT>
  using Another = std::conditional_t<
    std::is_same_v<typename GT::Node, Graph_Anode<int>>,
    std::conditional_t<std::is_base_of_v<Array_Graph<Graph_Anode<int>, Graph_Aarc<int>>, GT>
                         and not std::is_same_v<Array_Graph<Graph_Anode<int>, Graph_Aarc<int>>, GT>,
                       List_Digraph<Graph_Node<int>, Graph_Arc<int>>, List_Graph<Graph_Node<int>, Graph_Arc<int>>>,
    std::conditional_t<std::is_same_v<GT, List_Graph<Graph_Node<int>, Graph_Arc<int>>>
                         or std::is_same_v<GT, List_SGraph<Graph_Snode<int>, Graph_Sarc<int>>>,
                       Array_Graph<Graph_Anode<int>, Graph_Aarc<int>>,
                       Array_Digraph<Graph_Anode<int>, Graph_Aarc<int>>>>;
}

// inter_copy_graph() to a graph of another type: each item is mapped with
// its image, and a copy that fails leaves the cookies of the original
TYPED_TEST(CopyMapping, ACopyToAnotherTypeMapsAndFailsAlike)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  using GT = TypeParam;
  using To = Another<GT>;
  static_assert(not std::is_same_v<GT, To>);
  for (const Before before : All_Before)
    {
      Sample<GT> s;
      s.set(before);
      ASSERT_EQ(s.g.is_digraph(), To().is_digraph());
      size_t failures = 0;
      for (bool thrown = true; thrown; )
        {
          To c;
          thrown = false;
          try
            {
              Fail_At fail(failures + 1);
              inter_copy_graph(c, s.g, true);
            }
          catch (const std::bad_alloc &)
            {
              thrown = true;
              ++failures;
            }
          if (thrown)
            {
              ASSERT_TRUE(s.untouched()) << where("to another type", before, failures);
              ASSERT_EQ(c.get_num_nodes() + c.get_num_arcs(), 0u) << where("to another type", before, failures);
              continue;
            }
          ASSERT_EQ(c.get_num_nodes(), s.g.get_num_nodes()) << where("to another type", before);
          ASSERT_EQ(c.get_num_arcs(), s.g.get_num_arcs()) << where("to another type", before);
          size_t i = 0, j = 0;
          for (Node_Iterator<GT> it(s.g); it.has_curr(); it.next_ne())
            {
              auto p = it.get_curr_ne();
              auto q = mapped_node<GT, To>(p);
              void * had = s.nodes(i++);
              ASSERT_TRUE(c.exists_node(is_item(q))) << where("to another type", before);
              EXPECT_EQ(q->get_info(), p->get_info()) << where("to another type", before);
              EXPECT_EQ(NODE_COOKIE(q), had == nullptr ? static_cast<void *>(p) : had)
                << where("to another type", before);
            }
          for (Arc_Iterator<GT> it(s.g); it.has_curr(); it.next_ne())
            {
              auto a = it.get_curr_ne();
              auto b = mapped_arc<GT, To>(a);
              void * had = s.arcs(j++);
              ASSERT_TRUE(c.exists_arc(is_item(b))) << where("to another type", before);
              EXPECT_EQ(b->get_info(), a->get_info()) << where("to another type", before);
              EXPECT_EQ(ARC_COOKIE(b), had == nullptr ? static_cast<void *>(a) : had)
                << where("to another type", before);
            }
        }
      EXPECT_GE(failures, s.g.get_num_nodes() + s.g.get_num_arcs()) << where("to another type", before);
    }
}

namespace
{
  /// Shows the arcs whose two nodes have already an image
  template <class GT>
  struct Show_If_Nodes_Are_Mapped
  {
    bool operator()(typename GT::Arc * a) const noexcept
    {
      return NODE_COOKIE(static_cast<typename GT::Node *>(a->src_node)) != nullptr
        and NODE_COOKIE(static_cast<typename GT::Node *>(a->tgt_node)) != nullptr;
    }
  };
}

// The nodes are mapped before the first arc is looked at: a filter of the
// arcs may tell from the cookies which nodes were copied
TYPED_TEST(CopyMapping, TheFilterOfTheArcsSeesTheImagesOfTheNodes)
{
  using GT = TypeParam;
  Sample<GT> s;
  s.set(Before::null);
  GT c;
  Copy_Graph<GT, Dft_Show_Node<GT>, Show_If_Nodes_Are_Mapped<GT>>()(c, s.g, true);
  EXPECT_EQ(c.get_num_nodes(), s.g.get_num_nodes());
  EXPECT_EQ(c.get_num_arcs(), s.g.get_num_arcs());
}

namespace
{
  /// A node of a user that does not let reach its cookie
  struct Hidden_Node : Graph_Node<int>
  {
    using Graph_Node<int>::Graph_Node;

  private:
    using Graph_Node<int>::attrs;
  };

  /// A graph of a user whose nodes hide their cookies: it maps nothing
  struct Hidden_Cookies : List_Graph<Hidden_Node, Graph_Arc<int>>
  {
    static void map_nodes(Node *, Node *) {}
    static void map_arcs(Arc *, Arc *) {}
  };
}

// The copies of a graph whose nodes hide their cookies compile, with a
// mapping or without it, as before
TEST(CopyOfAUser, AGraphWhoseNodesHideTheirCookies)
{
  for (const bool map : {false, true})
    for (int way = 0; way < 2; ++way)
      {
        Hidden_Cookies g, c;
        auto p = g.insert_node(1);
        g.insert_arc(p, g.insert_node(2), 3);
        if (way == 0)
          copy_graph(c, g, map);
        else
          Copy_Graph<Hidden_Cookies>()(c, g, map);
        EXPECT_EQ(c.get_num_nodes(), 2u) << map << ' ' << way;
        EXPECT_EQ(c.get_num_arcs(), 1u) << map << ' ' << way;
      }
}

// What another algorithm left in the cookies is not taken for the image of
// a node: the subgraph has every node and arc, and the graph none more
TYPED_TEST(CopyMapping, BuildSubgraphDoesNotTakeTheCookiesOfAnotherForItsOwn)
{
  for (const Before before : All_Before)
    {
      Sample<TypeParam> s;
      s.set(before);
      s.g.reset_bit_nodes(Build_Subtree);
      s.g.reset_bit_arcs(Build_Subtree);
      const size_t n = s.g.get_num_nodes(), m = s.g.get_num_arcs();
      TypeParam sg;
      size_t count = 0;
      build_subgraph(std::as_const(s.g), sg, s.g.get_first_node(), count);
      EXPECT_EQ(count, n) << where("build_subgraph()", before);
      ASSERT_EQ(sg.get_num_nodes(), n) << where("build_subgraph()", before);
      ASSERT_EQ(sg.get_num_arcs(), m) << where("build_subgraph()", before);
      ASSERT_EQ(s.g.get_num_nodes(), n) << where("build_subgraph()", before);
      ASSERT_EQ(s.g.get_num_arcs(), m) << where("build_subgraph()", before);
      for (Node_Iterator<TypeParam> it(s.g); it.has_curr(); it.next_ne())
        {
          auto p = it.get_curr_ne();
          auto q = mapped_node<TypeParam>(p);
          ASSERT_TRUE(sg.exists_node(is_item(q))) << where("build_subgraph()", before);
          EXPECT_EQ(q->get_info(), p->get_info());
          EXPECT_EQ(mapped_node<TypeParam>(q), p);
        }
      for (Arc_Iterator<TypeParam> it(s.g); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr_ne();
          auto b = mapped_arc<TypeParam>(a);
          ASSERT_TRUE(sg.exists_arc(is_item(b))) << where("build_subgraph()", before);
          EXPECT_EQ(b->get_info(), a->get_info());
          EXPECT_EQ(mapped_arc<TypeParam>(b), a);
        }
    }
}

// Without a mapping, a copy touches no cookie of the original, and those of
// its own items are null
TYPED_TEST(CopyMapping, ACopyWithoutAMappingTouchesNoCookie)
{
  using GT = TypeParam;
  for (const Before before : All_Before)
    {
      Sample<GT> s;
      s.set(before);
      const auto check = [&] (auto c, const char * name, auto copy)
        {
          copy(c, s.g);
          EXPECT_TRUE(s.untouched()) << where(name, before);
          EXPECT_EQ(c.get_num_nodes(), s.g.get_num_nodes()) << where(name, before);
          EXPECT_EQ(c.get_num_arcs(), s.g.get_num_arcs()) << where(name, before);
          expect_null_cookies(c, name, before);
        };
      check(GT(), "copy_graph()", [] (auto & c, GT & g) { copy_graph(c, g, false); });
      check(GT(), "inter_copy_graph()", [] (auto & c, GT & g) { inter_copy_graph(c, g, false); });
      check(Another<GT>(), "to another type", [] (auto & c, GT & g) { inter_copy_graph(c, g, false); });
      check(GT(), "Copy_Graph", [] (auto & c, GT & g) { Copy_Graph<GT>()(c, g, false); });
    }
}

// A node that another visit marked and to which it gave no image, as that
// which makes a list of the nodes, gets its image in the subgraph, and is
// not visited again: u -> v -> w
TYPED_TEST(CopyMapping, BuildSubgraphGivesAnImageToANodeMarkedByAnotherVisit)
{
  using GT = TypeParam;
  for (const bool listed : {false, true})
    {
      GT g;
      auto u = g.insert_node(1);
      auto v = g.insert_node(2);
      auto w = g.insert_node(3);
      auto a = g.insert_arc(u, v, 4);
      g.insert_arc(v, w, 5);
      if (listed)
        {
          if (not g.is_digraph())
            continue; // the list would have the three nodes
          DynList<typename GT::Node *> reached;
          Build_Subgraph<GT>()(g, reached, v);
          ASSERT_EQ(reached.size(), 2u);
          g.reset_bit_arcs(Build_Subtree); // an arc with the mark is not followed
        }
      else
        NODE_BITS(v).set_bit(Build_Subtree, true);
      GT sg;
      size_t count = 0;
      build_subgraph(std::as_const(g), sg, u, count);
      EXPECT_EQ(count, 1u);
      ASSERT_EQ(sg.get_num_nodes(), 2u);
      ASSERT_EQ(sg.get_num_arcs(), 1u);
      for (auto p : {u, v})
        {
          auto q = mapped_node<GT>(p);
          ASSERT_TRUE(sg.exists_node(is_item(q)));
          EXPECT_EQ(q->get_info(), p->get_info());
          EXPECT_EQ(mapped_node<GT>(q), p);
        }
      EXPECT_EQ(mapped_arc<GT>(a), sg.get_first_arc());
      EXPECT_EQ(sg.get_src_node(sg.get_first_arc()), mapped_node<GT>(u));
      EXPECT_EQ(sg.get_tgt_node(sg.get_first_arc()), mapped_node<GT>(v));
      EXPECT_EQ(NODE_COOKIE(w), nullptr);

      // From a node that has the mark, nothing is copied
      GT none;
      build_subgraph(std::as_const(g), none, u, count);
      EXPECT_EQ(none.get_num_nodes(), 0u);
      EXPECT_EQ(count, 1u);
    }
}

// A second call goes on with the marks and the images of the first one: the
// arc to a node of the first visit goes to its image
TYPED_TEST(CopyMapping, BuildSubgraphGoesOnWithTheImagesOfAnEarlierCall)
{
  using GT = TypeParam;
  GT g, sg;
  auto u = g.insert_node(1);
  auto v = g.insert_node(2);
  auto w = g.insert_node(3);
  g.insert_arc(u, v, 4);
  g.insert_arc(v, w, 5);
  size_t count = 0;
  build_subgraph(std::as_const(g), sg, v, count);
  EXPECT_EQ(count, g.is_digraph() ? 2u : 3u);
  auto image = mapped_node<GT>(v);
  build_subgraph(std::as_const(g), sg, u, count);
  EXPECT_EQ(count, 3u);
  EXPECT_EQ(sg.get_num_nodes(), 3u);
  EXPECT_EQ(sg.get_num_arcs(), 2u);
  EXPECT_EQ(mapped_node<GT>(v), image);
}

namespace
{
  /// Copies the data of an arc, finds through the cookies the images of its
  /// two nodes, and leaves a label in the cookies of these images
  template <class GT>
  struct Copy_And_Label
  {
    static inline int label = 0, other = 0;
    static inline size_t found = 0;

    void operator()(typename GT::Arc * tgt, typename GT::Arc * src)
    {
      tgt->get_info() = src->get_info();
      ARC_COOKIE(tgt) = &other;
      for (void * end : {src->src_node, src->tgt_node})
        if (auto image = mapped_node<GT>(static_cast<typename GT::Node *>(end)); image != nullptr)
          {
            found += image->get_info() == static_cast<typename GT::Node *>(end)->get_info();
            NODE_COOKIE(image) = &label;
          }
    }
  };
}

// The functor that copies the arcs sees the nodes already mapped, and what
// it leaves in the cookies of their images stays there. What it leaves in
// those of the arc goes: the arc is mapped after it
TYPED_TEST(CopyMapping, TheFunctorOfTheArcsSeesTheNodesMapped)
{
  using GT = TypeParam;
  using Labeler = Copy_And_Label<GT>;
  Sample<GT> s;
  s.set(Before::null);
  Labeler::found = 0;
  GT c;
  inter_copy_graph<GT, GT, Dft_Copy_Node<GT, GT>, Labeler>(c, s.g, true);
  EXPECT_EQ(Labeler::found, 2 * s.g.get_num_arcs());
  for (Node_Iterator<GT> it(s.g); it.has_curr(); it.next_ne())
    {
      auto q = mapped_node<GT>(it.get_curr_ne());
      ASSERT_TRUE(c.exists_node(is_item(q)));
      EXPECT_EQ(NODE_COOKIE(q), &Labeler::label);
    }
  for (Arc_Iterator<GT> it(s.g); it.has_curr(); it.next_ne())
    {
      auto a = it.get_curr_ne();
      auto b = mapped_arc<GT>(a);
      ASSERT_TRUE(c.exists_arc(is_item(b)));
      EXPECT_EQ(ARC_COOKIE(b), a);
    }
}

namespace
{
  /// A graph of a user, whose members map_nodes() and map_arcs() are others
  struct Own_Map : public List_Graph<Graph_Node<int>, Graph_Arc<int>>
  {
    static void map_nodes(Node *) {}
    static void map_arcs(Arc *) {}
  };
}

// inter_copy_graph() maps with the free functions, also between two graphs
// of one type
TEST(CopyOfAUser, InterCopyGraphDoesNotCallTheMembersOfTheGraph)
{
  Own_Map g, c;
  auto p = g.insert_node(1);
  auto q = g.insert_node(2);
  auto a = g.insert_arc(p, q, 3);
  inter_copy_graph(c, g, true);
  ASSERT_EQ(c.get_num_nodes(), 2u);
  ASSERT_EQ(c.get_num_arcs(), 1u);
  EXPECT_EQ(ARC_COOKIE(a), c.get_first_arc());
  EXPECT_EQ(NODE_COOKIE(p), c.get_src_node(c.get_first_arc()));
  EXPECT_EQ(NODE_COOKIE(q), c.get_tgt_node(c.get_first_arc()));
}

namespace
{
  /// A graph of a user, whose members map a node only while it has no arcs,
  /// and an arc only if its two nodes are mapped; and only a copy whose
  /// cookie is null
  struct Map_As_Copied : public List_Graph<Graph_Node<int>, Graph_Arc<int>>
  {
    using Base = List_Graph<Graph_Node<int>, Graph_Arc<int>>;

    static void map_nodes(Node * p, Node * q)
    {
      if (q->num_arcs == 0 and NODE_COOKIE(q) == nullptr)
        Base::map_nodes(p, q);
    }

    static void map_arcs(Arc * a, Arc * b)
    {
      if (ARC_COOKIE(b) == nullptr and NODE_COOKIE(static_cast<Node *>(b->src_node)) != nullptr
          and NODE_COOKIE(static_cast<Node *>(b->tgt_node)) != nullptr)
        Base::map_arcs(a, b);
    }
  };

  /// A number of items that converts to a size_t and from it
  struct Count
  {
    size_t value;

    Count(const size_t n) : value(n) {}
    operator size_t() const { return value; }
  };

  /// A graph of a user, which counts its items with another type
  struct Own_Count : public List_Graph<Graph_Node<int>, Graph_Arc<int>>
  {
    using Base = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
    Count get_num_nodes() const { return Base::get_num_nodes(); }
    Count get_num_arcs() const { return Base::get_num_arcs(); }
  };

  /// A graph of a user, which inserts arcs only between two variables, gives
  /// something that converts to the node that it inserts, and maps also the
  /// mark of a node
  struct Own_Insert : public List_Graph<Graph_Node<int>, Graph_Arc<int>>
  {
    using Base = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
    Arc * insert_arc(Node *& p, Node *& q, const int & info) { return Base::insert_arc(p, q, info); }

    struct Inserted
    {
      Node * node;
      operator Node * () const { return node; }
    };
    Inserted insert_node(const int & info) { return {Base::insert_node(info)}; }

    static void map_nodes(Node * p, Node * q)
    {
      Base::map_nodes(p, q);
      NODE_BITS(q).set_bit(Build_Subtree, IS_NODE_VISITED(p, Build_Subtree));
    }
  };
}

// copy_graph() and Copy_Graph call the members of the graph as each item is
// copied: a node before its arcs, and an arc after its nodes
TEST(CopyOfAUser, TheMembersOfTheGraphMapEachItemAsItIsCopied)
{
  for (const bool filtered : {false, true})
    {
      Map_As_Copied g, c;
      auto p = g.insert_node(1);
      auto q = g.insert_node(2);
      auto a = g.insert_arc(p, q, 3);
      if (filtered)
        Copy_Graph<Map_As_Copied>()(c, g, true);
      else
        copy_graph(c, g, true);
      ASSERT_EQ(c.get_num_arcs(), 1u) << filtered;
      auto b = c.get_first_arc();
      EXPECT_EQ(ARC_COOKIE(a), b) << filtered;
      EXPECT_EQ(ARC_COOKIE(b), a) << filtered;
      EXPECT_EQ(NODE_COOKIE(p), c.get_src_node(b)) << filtered;
      EXPECT_EQ(NODE_COOKIE(c.get_tgt_node(b)), q) << filtered;
    }
}

TEST(CopyOfAUser, TheNumbersOfItemsMayBeOfAnotherType)
{
  Own_Count g, c;
  auto p = g.insert_node(1);
  g.insert_arc(p, g.insert_node(2), 3);
  for (const bool map : {false, true})
    {
      copy_graph(c, g, map);
      EXPECT_EQ(size_t(c.get_num_arcs()), 1u);
      inter_copy_graph(c, g, map);
      EXPECT_EQ(size_t(c.get_num_arcs()), 1u);
      Copy_Graph<Own_Count>()(c, g, map);
      EXPECT_EQ(size_t(c.get_num_arcs()), 1u);
      EXPECT_EQ(NODE_COOKIE(p) != nullptr, map);
    }
}

TEST(CopyOfAUser, BuildSubgraphGivesVariablesToInsertArc)
{
  Own_Insert g, sg;
  Own_Insert::Node * p = g.insert_node(1);
  Own_Insert::Node * q = g.insert_node(2);
  g.insert_arc(p, q, 3);
  size_t count = 0;
  build_subgraph(std::as_const(g), sg, p, count);
  EXPECT_EQ(count, 2u);
  EXPECT_EQ(sg.get_num_arcs(), 1u);
  EXPECT_TRUE(IS_NODE_VISITED(mapped_node<Own_Insert>(p), Build_Subtree)); // the start is marked first
}

namespace
{
  /// Data whose assignment throws at its call number `fail`, from 1
  struct Throws
  {
    static inline size_t calls = 0, fail = 0;

    int value = 0;

    Throws(const int v = 0) : value(v) {}
    Throws(const Throws &) = default;
    Throws & operator=(const Throws & other)
    {
      if (++calls == fail)
        throw std::runtime_error("the assignment of the data");
      value = other.value;
      return *this;
    }

    bool operator==(const Throws &) const = default;
  };

  /// Calls f.template operator()<GT>() with each kind of graph whose nodes
  /// have a T
  template <class T, class F>
  void with_each_kind(F f)
  {
    f.template operator()<List_Graph<Graph_Node<T>, Graph_Arc<int>>>();
    f.template operator()<List_SGraph<Graph_Snode<T>, Graph_Sarc<int>>>();
    f.template operator()<Array_Graph<Graph_Anode<T>, Graph_Aarc<int>>>();
    f.template operator()<List_Digraph<Graph_Node<T>, Graph_Arc<int>>>();
    f.template operator()<List_SDigraph<Graph_Snode<T>, Graph_Sarc<int>>>();
    f.template operator()<Array_Digraph<Graph_Anode<T>, Graph_Aarc<int>>>();
  }
}

// The functor of inter_copy_graph() lets out what the assignment throws
TEST(CopyData, AnAssignmentThatThrowsDoesNotEndTheProgram)
{
  with_each_kind<Throws>([] <class GT> ()
    {
      Sample<GT> s;
      for (const Before before : {Before::null, Before::own, Before::apart})
        for (size_t fail = 1; fail <= s.g.get_num_nodes(); ++fail)
          {
            s.set(before);
            GT c;
            Throws::calls = 0;
            Throws::fail = fail;
            EXPECT_THROW(inter_copy_graph(c, s.g, true), std::runtime_error);
            Throws::fail = 0;
            EXPECT_TRUE(s.untouched()) << where("inter_copy_graph()", before, fail);
            EXPECT_EQ(c.get_num_nodes(), 0u);
          }
      using Node = typename GT::Node;
      EXPECT_FALSE((noexcept(Dft_Copy_Node<GT, GT>()(std::declval<Node *>(), std::declval<Node *>()))));
    });
  with_each_kind<int>([] <class GT> ()
    {
      using Node = typename GT::Node;
      EXPECT_TRUE((noexcept(Dft_Copy_Node<GT, GT>()(std::declval<Node *>(), std::declval<Node *>()))));
    });
}

// A NaN is not equal to its copy, which is a good copy
TEST(CopyData, ANodeWithANaNIsCopied)
{
  with_each_kind<double>([] <class GT> ()
    {
      with_each_copy<GT>([] (const char * name, auto copy)
        {
          Sample<GT> s;
          s.set(Before::null);
          s.g.get_first_node()->get_info() = std::numeric_limits<double>::quiet_NaN();
          GT c;
          copy(c, s.g);
          size_t nans = 0;
          c.for_each_node([&nans] (auto p) { nans += p->get_info() != p->get_info(); });
          EXPECT_EQ(nans, 1u) << name;
          EXPECT_EQ(c.get_num_nodes(), s.g.get_num_nodes()) << name;
        });
    });
}

namespace
{
  /// Data without an operator ==
  struct No_Equal
  {
    int value = 0;

    No_Equal(const int v = 0) : value(v) {}
  };
}

// The data of the nodes needs no operator ==
TEST(CopyData, DataWithoutAnEqualityIsCopied)
{
  with_each_kind<No_Equal>([] <class GT> ()
    {
      with_each_copy<GT>([] (const char * name, auto copy)
        {
          Sample<GT> s;
          s.set(Before::null);
          GT c;
          copy(c, s.g);
          int sum = 0;
          c.for_each_node([&sum] (auto p) { sum += p->get_info().value; });
          EXPECT_EQ(sum, 0 + 1 + 2 + 3) << name;
        });
    });
}

// A graph is not copied to itself, which would free what is to be copied:
// nothing changes, neither in its items nor in their cookies. Neither is a
// digraph through its base
TEST(CopiesOfAGraph, NotToItself)
{
  with_each_kind<No_Equal>([] <class GT> ()
    {
      with_each_copy<GT>([] (const char * name, auto copy)
        {
          Sample<GT> s;
          s.set(Before::null);
          const auto nodes = s.g.get_num_nodes();
          const auto arcs = s.g.get_num_arcs();
          EXPECT_THROW(copy(s.g, s.g), std::invalid_argument) << name;
          EXPECT_EQ(s.g.get_num_nodes(), nodes) << name;
          EXPECT_EQ(s.g.get_num_arcs(), arcs) << name;
        });
    });
}

namespace
{
  // Copies whose second arc fails, to a digraph seen as its base, which is
  // left empty, and directed as it was
  template <class Base>
  void check_a_failed_copy_to_a_digraph()
  {
    Base src;
    auto p = src.insert_node(0), q = src.insert_node(1);
    src.insert_arc(p, q);
    src.insert_arc(q, p);
    struct Fail
    {
      void operator()(typename Base::Arc *, typename Base::Arc *) const { throw std::runtime_error("the arc"); }
    };
    struct Fail_Filter
    {
      bool operator()(typename Base::Arc *) const { throw std::runtime_error("the filter"); }
    };
    for (const bool filtered : {false, true})
      {
        Digraph<Base> d;
        Base & base = d;
        if (filtered)
          EXPECT_THROW((Copy_Graph<Base, Dft_Show_Node<Base>, Fail_Filter>()(base, src)), std::runtime_error);
        else
          EXPECT_THROW((inter_copy_graph<Base, Base, Dft_Copy_Node<Base, Base>, Fail>(base, src)), std::runtime_error);
        EXPECT_TRUE(d.is_digraph()) << filtered;
        EXPECT_EQ(d.get_num_nodes(), 0u) << filtered;
        auto r = d.insert_node(4), s = d.insert_node(5);
        d.insert_arc(r, s);
        EXPECT_EQ(d.get_num_arcs(r), 1u) << filtered;
        EXPECT_EQ(d.get_num_arcs(s), 0u) << filtered;
      }
    if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
      return;
    Digraph<Base> d;
    Base & base = d;
    const Fail_At fail(3);
    EXPECT_THROW(copy_graph(base, src), std::bad_alloc);
    EXPECT_TRUE(d.is_digraph());
  }
}

TEST(CopiesOfAGraph, AFailureLeavesADigraphDirected)
{
  check_a_failed_copy_to_a_digraph<List_Graph<Graph_Node<int>, Graph_Arc<int>>>();
  check_a_failed_copy_to_a_digraph<List_SGraph<Graph_Snode<int>, Graph_Sarc<int>>>();
  check_a_failed_copy_to_a_digraph<Array_Graph<Graph_Anode<int>, Graph_Aarc<int>>>();
}
