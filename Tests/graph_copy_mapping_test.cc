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
