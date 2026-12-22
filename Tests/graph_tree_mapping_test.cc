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
 * @file graph_tree_mapping_test.cc
 * @brief What the trees of a graph leave in its marks and in its cookies.
 *
 * An arc has the mark Spanning_Tree if and only if it is of the tree, and
 * its cookie is then its image; the cookie of any other arc is nullptr,
 * whatever it had before, also if the tree fails midway. The filter sees,
 * in an arc that is not yet of the tree, the cookie of before. Bellman_Ford
 * does not free what the cookies of the graph that it is given point to.
 */
#include <cstddef>
#include <new>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include <tpl_array.H>
#include <tpl_graph.H>
#include <tpl_graph_utils.H>
#include <tpl_spanning_tree.H>
#include <Kruskal.H>
#include <Bellman_Ford.H>

#include "allocation_failure.H"
#include "graph_harness.H"

using namespace Aleph;

namespace
{
  constexpr size_t N = 3; ///< nodes of each small graph
  constexpr size_t Max_Arcs = 4;

  /// Calls f(g, nodes, name) with every graph of N nodes and up to Max_Arcs
  /// arcs, with loops, parallel arcs, and each order and direction of them
  template <class GT, class F>
  void with_every_graph(F f)
  {
    size_t codes = 1;
    for (size_t m = 0; m <= Max_Arcs; ++m, codes *= N * N)
      for (size_t code = 0; code < codes; ++code)
        {
          GT g;
          Array<typename GT::Node *> nodes;
          for (size_t i = 0; i < N; ++i)
            nodes.append(g.insert_node(static_cast<int>(i)));
          std::string name;
          for (size_t i = 0, rest = code; i < m; ++i, rest /= N * N)
            {
              const size_t s = rest % (N * N) / N, t = rest % N;
              // the weights are not in the order of the arcs
              g.insert_arc(nodes(s), nodes(t), static_cast<int>((7 * i + 3) % 5));
              name += " " + std::to_string(s) + "-" + std::to_string(t);
            }
          f(g, nodes, name);
          if (::testing::Test::HasFailure())
            return; // the first graph that fails is enough
        }
  }

  /// Expects that the marks and the cookies of the arcs of g say which ones
  /// are of tree, that each item of tree and its original map to each other, and
  /// that the image of an arc is between the images of its nodes
  template <class GT>
  void expect_marks_and_cookies_of(GT & g, GT & tree, const std::string & name)
  {
    size_t marked = 0, mapped = 0;
    g.for_each_arc([&] (auto a)
      {
        marked += IS_ARC_VISITED(a, Spanning_Tree);
        if (ARC_COOKIE(a) == nullptr)
          {
            EXPECT_FALSE(IS_ARC_VISITED(a, Spanning_Tree)) << name << ": a marked arc without its image";
            return;
          }
        ++mapped;
        auto b = mapped_arc<GT>(a);
        ASSERT_TRUE(tree.exists_arc([b] (auto r) { return r == b; })) << name << ": a cookie to another thing";
        EXPECT_TRUE(IS_ARC_VISITED(a, Spanning_Tree)) << name << ": an image of an arc without the mark";
        EXPECT_EQ(b->get_info(), a->get_info()) << name;
        EXPECT_EQ(mapped_arc<GT>(b), a) << name << ": an arc whose image is of another";
        auto s = tree.get_src_node(b), t = tree.get_tgt_node(b);
        if (not g.is_digraph() and s != mapped_node<GT>(g.get_src_node(a)))
          std::swap(s, t);
        EXPECT_EQ(s, mapped_node<GT>(g.get_src_node(a))) << name << ": an arc from another node";
        EXPECT_EQ(t, mapped_node<GT>(g.get_tgt_node(a))) << name << ": an arc to another node";
      });
    tree.for_each_node([&] (auto q)
      {
        auto p = mapped_node<GT>(q);
        ASSERT_TRUE(g.exists_node([p] (auto r) { return r == p; })) << name << ": a node without its original";
        EXPECT_EQ(mapped_node<GT>(p), q) << name;
        EXPECT_EQ(p->get_info(), q->get_info()) << name;
      });
    EXPECT_EQ(marked, tree.get_num_arcs()) << name;
    EXPECT_EQ(mapped, tree.get_num_arcs()) << name;
  }

  /// Two trees of each graph over the same target, from two roots, with the
  /// cookies of the arcs in something else before the first one.
  /// make(g, root, tree) builds the tree
  template <class GT, class Make>
  void check_trees(Make make)
  {
    with_every_graph<GT>([&make] (GT & g, auto & nodes, const std::string & name)
      {
        int apart = 0;
        g.for_each_arc([&apart] (auto a) { ARC_COOKIE(a) = &apart; });
        GT tree;
        make(g, nodes(0), tree);
        expect_marks_and_cookies_of(g, tree, "the first tree of" + name);
        if (::testing::Test::HasFailure())
          return;
        make(g, nodes(N - 1), tree);
        expect_marks_and_cookies_of(g, tree, "the second tree of" + name);
      });
  }
}

namespace
{
  /// Shows the arcs whose counter is 1
  template <class GT>
  struct Show_Counted
  {
    bool operator()(typename GT::Arc * a) const noexcept { return ARC_COUNTER(a) == 1; }
  };

  /// Shows the arcs whose cookie is the one that it is given
  template <class GT>
  struct Show_With_Cookie
  {
    const void * value;

    bool operator()(typename GT::Arc * a) const noexcept { return ARC_COOKIE(a) == value; }
  };

  /// How many nodes the arcs that Show_Counted shows reach from the first
  /// one, itself included
  template <class GT>
  size_t reached_by_shown(GT & g)
  {
    bool reached[N] = {};
    reached[g.get_first_node()->get_info()] = true; // not always the one inserted first
    for (size_t i = 0; i < N; ++i)
      g.for_each_arc([&] (auto a)
        {
          const int s = g.get_src_node(a)->get_info(), t = g.get_tgt_node(a)->get_info();
          if (ARC_COUNTER(a) != 1)
            return;
          reached[t] = reached[t] or reached[s];
          reached[s] = reached[s] or (reached[t] and not g.is_digraph());
        });
    size_t n = 0;
    for (const bool r : reached)
      n += r;
    return n;
  }

  /// The number of arcs and the weight of a least spanning forest of the
  /// shown arcs, among every subset of them
  template <class GT>
  std::pair<size_t, int> least_forest(GT & g)
  {
    Array<typename GT::Arc *> arcs;
    g.for_each_arc([&arcs] (auto a) { if (ARC_COUNTER(a) == 1) arcs.append(a); });
    std::pair<size_t, int> best(0, 0);
    for (size_t subset = 0; subset < size_t(1) << arcs.size(); ++subset)
      {
        int block[N];
        for (size_t i = 0; i < N; ++i)
          block[i] = static_cast<int>(i);
        size_t n = 0;
        int weight = 0;
        bool forest = true;
        for (size_t i = 0; i < arcs.size(); ++i)
          if (subset >> i & 1)
            {
              const int s = block[g.get_src_node(arcs(i))->get_info()];
              const int t = block[g.get_tgt_node(arcs(i))->get_info()];
              forest = forest and s != t;
              for (int & b : block)
                b = b == t ? s : b;
              ++n;
              weight += arcs(i)->get_info();
            }
        if (forest and (n > best.first or (n == best.first and weight < best.second)))
          best = {n, weight};
      }
    return best;
  }

  /// In each graph, half of the arcs have a cookie: with a filter that
  /// shows them by it, or by not having it, the tree is the one that a
  /// filter that looks at the counter gives, and both have only shown arcs,
  /// as many as a search apart says. make(g, filter, tree) builds it; `least`
  /// tells the least spanning tree from that of a search
  template <class GT, class Make>
  void check_filters(const bool least, Make make)
  {
    int apart = 0;
    for (void * shown : {static_cast<void *>(&apart), static_cast<void *>(nullptr)})
      with_every_graph<GT>([&] (GT & g, auto &, const std::string & name)
        {
          void * hidden = shown == nullptr ? static_cast<void *>(&apart) : nullptr;
          size_t i = 0;
          g.for_each_arc([&i] (auto a) { ARC_COUNTER(a) = i++ % 2; });
          GT expected;
          make(g, Show_Counted<GT>(), expected);
          Array<bool> marks;
          int weight = 0;
          g.for_each_arc([&] (auto a)
            {
              const bool marked = IS_ARC_VISITED(a, Spanning_Tree);
              marks.append(marked);
              if (marked)
                {
                  EXPECT_EQ(ARC_COUNTER(a), 1) << name << ": an arc that the filter hides";
                  weight += a->get_info();
                }
              ARC_COOKIE(a) = ARC_COUNTER(a) == 1 ? shown : hidden;
            });
          if (least)
            {
              EXPECT_EQ(std::make_pair(size_t(expected.get_num_arcs()), weight), least_forest(g)) << name;
              EXPECT_EQ(expected.get_num_nodes(), N) << name;
            }
          else
            {
              EXPECT_EQ(expected.get_num_nodes(), reached_by_shown(g)) << name;
              EXPECT_EQ(expected.get_num_arcs() + 1, expected.get_num_nodes()) << name;
            }
          GT tree;
          make(g, Show_With_Cookie<GT>{shown}, tree);
          EXPECT_EQ(tree.get_num_nodes(), expected.get_num_nodes()) << name;
          i = 0;
          g.for_each_arc([&] (auto a) { EXPECT_EQ(IS_ARC_VISITED(a, Spanning_Tree), marks(i++)) << name; });
          expect_marks_and_cookies_of(g, tree, "the tree with a filter of" + name);
        });
  }

  /// A second tree over the target of the first one, with each allocation
  /// failing in turn: no arc or node keeps a cookie to one that was freed
  template <class GT, class Make>
  void check_failures(Make make)
  {
    GT g;
    typename GT::Node * p[4];
    for (int i = 0; i < 4; ++i)
      p[i] = g.insert_node(i);
    for (int i = 0; i < 4; ++i)
      {
        g.insert_arc(p[i], p[(i + 1) % 4], 4 - i);
        g.insert_arc(p[i], p[(i + 1) % 4], 9 - i);
      }
    size_t failures = 0;
    for (bool thrown = true; thrown; )
      {
        GT tree;
        make(g, Dft_Show_Arc<GT>(), tree);
        ASSERT_EQ(tree.get_num_arcs(), 3u);
        thrown = false;
        try
          {
            const Fail_At fail(failures + 1);
            make(g, Dft_Show_Arc<GT>(), tree);
          }
        catch (const std::bad_alloc &)
          {
            thrown = true;
            ++failures;
          }
        g.for_each_arc([&] (auto a)
          {
            auto b = mapped_arc<GT>(a);
            EXPECT_TRUE(b == nullptr or tree.exists_arc([b] (auto r) { return r == b; }))
              << "a cookie to a freed arc, failure " << failures;
          });
        g.for_each_node([&] (auto p)
          {
            auto q = mapped_node<GT>(p);
            EXPECT_TRUE(q == nullptr or tree.exists_node([q] (auto r) { return r == q; }))
              << "a cookie to a freed node, failure " << failures;
          });
        if (::testing::Test::HasFailure())
          return;
      }
    EXPECT_GE(failures, 7u); // the nodes and the arcs of the tree
  }
}

template <class GT>
struct TreeMapping : public ::testing::Test {};
TYPED_TEST_SUITE(TreeMapping, graph_harness::All_Kinds);

TYPED_TEST(TreeMapping, TheClassOfTheBreadthFirstTree)
{
  check_trees<TypeParam>([] (TypeParam & g, auto root, TypeParam & tree)
    { Find_Breadth_First_Spanning_Tree<TypeParam>()(g, root, tree); });
}

TYPED_TEST(TreeMapping, TheFilterOfTheClassSeesTheCookiesOfBefore)
{
  using GT = TypeParam;
  check_filters<GT>(false, [] (GT & g, auto filter, GT & tree)
    {
      Find_Breadth_First_Spanning_Tree<GT, decltype(filter)> find{filter};
      find(g, g.get_first_node(), tree);
    });
  check_filters<GT>(false, [] (GT & g, auto filter, GT & tree)
    {
      Find_Breadth_First_Spanning_Tree<GT, decltype(filter)> find{filter};
      find(g, tree);
    });
}

TYPED_TEST(TreeMapping, AClassThatFailsLeavesNoArcTowardAFreedOne)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  check_failures<TypeParam>([] (TypeParam & g, auto, TypeParam & tree)
    { Find_Breadth_First_Spanning_Tree<TypeParam>()(g, g.get_first_node(), tree); });
}

TYPED_TEST(TreeMapping, TheFunctionOfTheBreadthFirstTree)
{
  check_trees<TypeParam>([] (TypeParam & g, auto root, TypeParam & tree)
    { tree = find_breadth_first_spanning_tree(g, root); });
}

namespace
{
  /// Whether a cookie is nullptr or points to an item of tree
  template <class GT>
  bool to_nothing_or_into(const GT & tree, void * cookie)
  {
    return cookie == nullptr
      or tree.exists_node([cookie] (auto r) { return r == cookie; })
      or tree.exists_arc([cookie] (auto r) { return r == cookie; });
  }

  /// Hides the arcs whose info is 9, and follows the cookies of those that it
  /// is asked about and of their ends: each one has the data of its image
  template <class GT>
  struct Follow_Cookies
  {
    const GT * g;
    size_t * followed;

    bool operator()(typename GT::Arc * a) const
    {
      if (auto b = mapped_arc<GT>(a); b != nullptr)
        {
          EXPECT_EQ(b->get_info(), a->get_info());
          ++*followed;
        }
      for (auto p : {g->get_src_node(a), g->get_tgt_node(a)})
        if (auto q = mapped_node<GT>(p); q != nullptr)
          {
            EXPECT_EQ(q->get_info(), p->get_info());
            ++*followed;
          }
      return a->get_info() != 9;
    }
  };
}

// A former tree in the same target is freed before the search, and no cookie
// leads to it: the filter of the class may follow them. At the end, a node or an arc
// that the new search does not take has no cookie, whatever it had
TYPED_TEST(TreeMapping, TheFilterOfTheClassMayFollowTheCookies)
{
  using GT = TypeParam;
  GT g;
  typename GT::Node * p[6];
  for (int i = 0; i < 6; ++i)
    p[i] = g.insert_node(i);
  for (int i = 0; i < 4; ++i)
    g.insert_arc(p[i], p[(i + 1) % 4], i);
  auto hidden = g.insert_arc(p[3], p[4], 9);

  GT tree;
  size_t followed = 0;
  tree.get_cookie() = &followed; // that of the target itself stays
  Find_Breadth_First_Spanning_Tree<GT>()(g, p[0], tree);
  ASSERT_EQ(tree.get_num_nodes(), 5u);
  ASSERT_NE(ARC_COOKIE(hidden), nullptr);
  NODE_COOKIE(p[5]) = &followed; // a value of the user, out of both trees

  Find_Breadth_First_Spanning_Tree<GT, Follow_Cookies<GT>> find({&g, &followed});
  find(g, p[0], tree);
  EXPECT_GT(followed, 0u);
  EXPECT_EQ(tree.get_num_nodes(), 4u);
  EXPECT_EQ(tree.get_num_arcs(), 3u);
  EXPECT_EQ(tree.get_cookie(), &followed);
  EXPECT_EQ(NODE_COOKIE(p[4]), nullptr);
  EXPECT_EQ(NODE_COOKIE(p[5]), nullptr);
  EXPECT_EQ(ARC_COOKIE(hidden), nullptr);
  for (int i = 0; i < 4; ++i)
    EXPECT_NE(NODE_COOKIE(p[i]), nullptr) << i;
  g.for_each_node([&] (auto q) { EXPECT_TRUE(to_nothing_or_into(tree, NODE_COOKIE(q))) << q->get_info(); });
  g.for_each_arc([&] (auto a) { EXPECT_TRUE(to_nothing_or_into(tree, ARC_COOKIE(a))) << a->get_info(); });
}

// A search into an empty target that fails: each cookie leads to the part of
// the tree that the target keeps, or is nullptr, whatever it had before
TYPED_TEST(TreeMapping, AClassThatFailsIntoAnEmptyTargetLeavesNoCookieOfBefore)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  using GT = TypeParam;
  GT g;
  typename GT::Node * p[4];
  for (int i = 0; i < 4; ++i)
    p[i] = g.insert_node(i);
  for (int i = 0; i < 4; ++i)
    g.insert_arc(p[i], p[(i + 1) % 4], i);
  int before = 0;
  size_t failures = 0;
  for (bool thrown = true; thrown; )
    {
      g.for_each_node([&before] (auto q) { NODE_COOKIE(q) = &before; });
      g.for_each_arc([&before] (auto a) { ARC_COOKIE(a) = &before; });
      GT tree;
      thrown = false;
      try
        {
          const Fail_At fail(failures + 1);
          Find_Breadth_First_Spanning_Tree<GT>()(g, p[0], tree);
        }
      catch (const std::bad_alloc &)
        {
          thrown = true;
          ++failures;
        }
      g.for_each_node([&] (auto q) { EXPECT_TRUE(to_nothing_or_into(tree, NODE_COOKIE(q))) << failures; });
      g.for_each_arc([&] (auto a) { EXPECT_TRUE(to_nothing_or_into(tree, ARC_COOKIE(a))) << failures; });
      if (::testing::Test::HasFailure())
        return;
    }
  EXPECT_GE(failures, 4u); // at least one for each node of the tree
}

// If the function fails, no cookie points to its tree, which is freed: each
// one points to the former tree, which is alive, or to nothing
TYPED_TEST(TreeMapping, AFunctionThatFailsLeavesNoCookieTowardItsTree)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  using GT = TypeParam;
  GT g;
  typename GT::Node * p[4];
  for (int i = 0; i < 4; ++i)
    p[i] = g.insert_node(i);
  for (int i = 0; i < 4; ++i)
    {
      g.insert_arc(p[i], p[(i + 1) % 4], 4 - i);
      g.insert_arc(p[i], p[(i + 1) % 4], 9 - i);
    }
  const GT former = find_breadth_first_spanning_tree(g, p[0]);
  ASSERT_EQ(former.get_num_arcs(), 3u);
  auto alone = g.insert_node(4); // not reached: it keeps what the user left
  size_t failures = 0;
  NODE_COOKIE(alone) = &failures;
  for (bool thrown = true; thrown; )
    {
      thrown = false;
      try
        {
          const Fail_At fail(failures + 1);
          const GT tree = find_breadth_first_spanning_tree(g, p[0]);
        }
      catch (const std::bad_alloc &)
        {
          thrown = true;
          ++failures;
        }
      if (not thrown)
        break;
      g.for_each_node([&] (auto q)
        {
          if (q == alone)
            EXPECT_EQ(NODE_COOKIE(q), &failures) << "failure " << failures;
          else
            EXPECT_TRUE(to_nothing_or_into(former, NODE_COOKIE(q))) << "a node, failure " << failures;
        });
      g.for_each_arc([&] (auto a)
        { EXPECT_TRUE(to_nothing_or_into(former, ARC_COOKIE(a))) << "an arc, failure " << failures; });
      if (::testing::Test::HasFailure())
        return;
    }
  EXPECT_GE(failures, 7u); // the nodes and the arcs of the tree
}

template <class GT>
struct UndirectedTreeMapping : public ::testing::Test {};
TYPED_TEST_SUITE(UndirectedTreeMapping, graph_harness::Undirected_Kinds);

TYPED_TEST(UndirectedTreeMapping, TheTreeOfKruskal)
{
  check_trees<TypeParam>([] (TypeParam & g, auto, TypeParam & tree)
    { Kruskal_Min_Spanning_Tree<TypeParam>()(g, tree); });
}

TYPED_TEST(UndirectedTreeMapping, TheFilterOfKruskalSeesTheCookiesOfBefore)
{
  using GT = TypeParam;
  check_filters<GT>(true, [] (GT & g, auto filter, GT & tree)
    { Kruskal_Min_Spanning_Tree<GT, Dft_Dist<GT>, decltype(filter)>(Dft_Dist<GT>(), filter)(g, tree); });
}

TYPED_TEST(UndirectedTreeMapping, AKruskalThatFailsLeavesNoArcTowardAFreedOne)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  check_failures<TypeParam>([] (TypeParam & g, auto, TypeParam & tree)
    { Kruskal_Min_Spanning_Tree<TypeParam>()(g, tree); });
}

// Kruskal without a target maps nothing, and touches no cookie
TYPED_TEST(UndirectedTreeMapping, PaintingTheTreeOfKruskalTouchesNoCookie)
{
  with_every_graph<TypeParam>([] (TypeParam & g, auto & nodes, const std::string & name)
    {
      g.for_each_arc([] (auto a) { ARC_COOKIE(a) = a; });
      for (size_t i = 0; i < nodes.size(); ++i)
        NODE_COOKIE(nodes(i)) = nodes(i);
      Kruskal_Min_Spanning_Tree<TypeParam>()(g);
      g.for_each_arc([&name] (auto a) { EXPECT_EQ(ARC_COOKIE(a), a) << name; });
      for (size_t i = 0; i < nodes.size(); ++i)
        EXPECT_EQ(NODE_COOKIE(nodes(i)), nodes(i)) << name;
    });
}

namespace
{
  /// A graph of a user, whose for_each_arc() is another
  struct Own_For_Each : public List_Graph<Graph_Node<int>, Graph_Arc<int>>
  {
    template <class F>
    void for_each_arc(Node *, F) const {}
  };

  /// What an iterator of a user gives: it converts to the pointer to the
  /// item, and its `->` needs a variable
  template <class Item>
  struct View
  {
    Item * item;
    operator Item * () const { return item; }
    Item * operator->() & { return item; }
  };

  /// A digraph of a user, whose iterator of the nodes lacks the calls that
  /// do not check its state, and gives views
  template <bool With_Next>
  struct Own_Iterator : public List_Digraph<Graph_Node<int>, Graph_Arc<int>>
  {
    using Of_Nodes = List_Digraph<Graph_Node<int>, Graph_Arc<int>>::Node_Iterator;

    struct Node_Iterator : public Of_Nodes
    {
      using Of_Nodes::Of_Nodes;
      View<Node> get_curr() const { return {Of_Nodes::get_curr()}; }
      Node * get_curr_ne() const = delete;
      void next_ne() requires With_Next { Of_Nodes::next_ne(); }
      void next_ne() requires (not With_Next) = delete;
    };
  };

  /// A graph of a user, whose iterator of the arcs gives views, which its
  /// map_arcs() takes
  struct Own_Arcs : public List_Graph<Graph_Node<int>, Graph_Arc<int>>
  {
    using Of_Arcs = List_Graph<Graph_Node<int>, Graph_Arc<int>>::Arc_Iterator;

    struct Arc_Iterator : public Of_Arcs
    {
      using Of_Arcs::Of_Arcs;
      View<Arc> get_curr() const { return {Of_Arcs::get_curr()}; }
      View<Arc> get_curr_ne() const { return {Of_Arcs::get_curr_ne()}; }
      View<Arc> get_current_arc_ne() const { return {Of_Arcs::get_current_arc_ne()}; }
    };

    template <class A>
    static void map_arcs(const A & a, Arc * b)
    {
      List_Graph<Graph_Node<int>, Graph_Arc<int>>::map_arcs(static_cast<Arc *>(a), b);
    }
  };

  /// A graph of a user, whose iterator of all the arcs lacks the calls that
  /// do not check its state
  struct Own_Checked_Arcs : public List_Graph<Graph_Node<int>, Graph_Arc<int>>
  {
    struct Arc_Iterator : public Own_Arcs::Of_Arcs
    {
      using Own_Arcs::Of_Arcs::Of_Arcs;
      Arc * get_curr_ne() const = delete;
      void next_ne() = delete;
    };
  };
}

TEST(TreeOfAUser, TheIteratorOfTheArcsMayGiveAView)
{
  Own_Arcs g, tree;
  auto p = g.insert_node(1);
  g.insert_arc(p, g.insert_node(2), 3);
  Kruskal_Min_Spanning_Tree<Own_Arcs>()(g, tree);
  EXPECT_EQ(tree.get_num_arcs(), 1u);
  Find_Breadth_First_Spanning_Tree<Own_Arcs>()(g, p, tree);
  EXPECT_EQ(tree.get_num_arcs(), 1u);
  EXPECT_EQ(find_breadth_first_spanning_tree(g, p).get_num_arcs(), 1u);
}

TEST(TreeOfAUser, TheFunctionOfTheBreadthFirstTreeNeedsNoUncheckedIterator)
{
  Own_Checked_Arcs g;
  auto p = g.insert_node(1);
  g.insert_arc(p, g.insert_node(2), 3);
  EXPECT_EQ(find_breadth_first_spanning_tree(g, p).get_num_arcs(), 1u);
}

namespace
{
  /// A graph of a user that cannot be made without an argument
  struct Own_Without_Default : public List_Graph<Graph_Node<int>, Graph_Arc<int>>
  {
    Own_Without_Default() = delete;
    explicit Own_Without_Default(int) {}
  };

  /// A graph of a user that counts its nodes, which swap() of the graph does
  /// not know
  struct Own_Count : public List_Graph<Graph_Node<int>, Graph_Arc<int>>
  {
    using Base = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
    int count = 0;
    Node * insert_node(const int & i) { ++count; return Base::insert_node(i); }
    void remove_node(Node * p) override { --count; Base::remove_node(p); }
  };
}

// The tree is built in the target that the user gives: no other graph of its
// type is made, and what the type adds goes with the tree
TEST(TreeOfAUser, TheClassOfTheBreadthFirstTreeBuildsInItsTarget)
{
  Own_Without_Default g(0), tree(0);
  auto p = g.insert_node(1);
  g.insert_arc(p, g.insert_node(2), 3);
  Own_Count h, counted;
  auto q = h.insert_node(1);
  h.insert_arc(q, h.insert_node(2), 3);
  h.insert_node(4);
  for (int i = 0; i < 2; ++i)
    {
      Find_Breadth_First_Spanning_Tree<Own_Without_Default>()(g, p, tree);
      EXPECT_EQ(tree.get_num_arcs(), 1u);
      Find_Breadth_First_Spanning_Tree<Own_Count>()(h, q, counted);
      EXPECT_EQ(counted.get_num_nodes(), 2u);
      EXPECT_EQ(counted.count, 2);
    }
}

TEST(TreeOfAUser, TheBreadthFirstTreesDoNotCallForEachArc)
{
  Own_For_Each g, tree;
  auto p = g.insert_node(1);
  g.insert_arc(p, g.insert_node(2), 3);
  Find_Breadth_First_Spanning_Tree<Own_For_Each>()(g, p, tree);
  EXPECT_EQ(tree.get_num_arcs(), 1u);
  EXPECT_EQ(find_breadth_first_spanning_tree(g, p).get_num_arcs(), 1u);
}

TEST(TreeOfAUser, BellmanFordWithOtherIterators)
{
  Own_Iterator<true> g;
  auto p = g.insert_node(1);
  auto q = g.insert_node(2);
  g.insert_arc(p, q, 3);
  EXPECT_FALSE(Bellman_Ford<Own_Iterator<true>>(g).paint_spanning_tree(p));
  EXPECT_NE(NODE_COOKIE(q), nullptr);

  Own_Iterator<false> h;
  auto r = h.insert_node(1);
  h.insert_arc(r, h.insert_node(2), 3);
  EXPECT_FALSE(Bellman_Ford<Own_Iterator<false>>(h).has_negative_cycle(r));
}

template <class GT>
struct BellmanFordCookies : public ::testing::Test {};
TYPED_TEST_SUITE(BellmanFordCookies, graph_harness::Directed_Kinds);

// With each allocation of a painting failing in turn, what the cookies of
// the nodes pointed to is still there: nodes of another graph, which the
// sanitizers see freed, and which are read and freed here
TYPED_TEST(BellmanFordCookies, APaintingThatFailsDoesNotFreeWhatItFound)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  using GT = TypeParam;
  // With 3 nodes, the array of the arcs has room from the beginning; with
  // 40, it needs memory before the data of the first node does
  for (const size_t n : {size_t(3), size_t(40)})
    {
      size_t failures = 0;
      for (bool thrown = true; thrown; )
        {
          GT g, other;
          Array<typename GT::Node *> p;
          for (size_t i = 0; i < n; ++i)
            p.append(g.insert_node(static_cast<int>(i)));
          for (size_t i = 1; i < n; ++i)
            g.insert_arc(p(i - 1), p(i), 1);
          g.for_each_node([&other] (auto q) { NODE_COOKIE(q) = other.insert_node(q->get_info()); });

          thrown = false;
          {
            Bellman_Ford<GT> bellman_ford(g);
            try
              {
                Fail_At fail(failures + 1);
                bellman_ford.paint_spanning_tree(p(0));
              }
            catch (const std::bad_alloc &)
              {
                thrown = true;
                ++failures;
              }
          }
          size_t sum = 0;
          other.for_each_node([&sum] (auto q) { sum += q->get_info(); });
          ASSERT_EQ(sum, n * (n - 1) / 2) << n << " nodes, failure " << failures;
          ASSERT_EQ(g.get_num_nodes(), n);
          ASSERT_EQ(g.get_num_arcs(), n - 1);
        }
      // the data of each node, and with 40 also the array of the arcs
      EXPECT_GE(failures, n == 3 ? n : n + 1) << n << " nodes";
    }
}
