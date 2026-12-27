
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
 * @file graph_as_digraph_test.cc
 * @brief A plain graph whose arcs are read by their direction.
 *
 * An arc of a graph that is not directed keeps its source and its target,
 * so that the graph also serves as a digraph in which each node sees the
 * arcs that arrive (see "A graph read as a digraph" in List_Graph).
 * These tests fix which algorithms follow the direction by themselves, which
 * ones follow it with Out_Iterator and In_Iterator, which ones go through the
 * arcs in both directions, and which ones reject the graph.
 *
 * The cases are all the digraphs of three nodes, loops included, with a
 * different weight for each arc, and some of five nodes. The expected answers
 * come from a closure of a matrix, and not from a digraph.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <limits>

#include <AStar.H>
#include <Bellman_Ford.H>
#include <Bidirectional_BFS.H>
#include <Dial.H>
#include <Dijkstra.H>
#include <Dominators.H>
#include <Floyd_Warshall.H>
#include <graph-traverse.H>
#include <Howard_Min_Mean_Cycle.H>
#include <IDA_Star.H>
#include <Johnson.H>
#include <K_Shortest_Paths.H>
#include <kosaraju.H>
#include <Min_Mean_Cycle.H>
#include <Tarjan.H>
#include <topological_sort.H>
#include <tpl_agraph.H>
#include <tpl_array.H>
#include <tpl_find_path.H>
#include <tpl_graph.H>
#include <tpl_graph_utils.H>
#include <tpl_sgraph.H>
#include <tpl_test_path.H>
#include <warshall.H>
#include <Zero_One_BFS.H>

using namespace Aleph;

namespace
{
  constexpr int No_Path = 1000000; // more than any sum of weights

  // An arc from src to tgt
  struct Link
  {
    int src = 0;
    int tgt = 0;
    int weight = 0;
  };

  // A digraph, as the numbers of its nodes and its arcs
  struct Case
  {
    int n = 0;
    Array<Link> links;
  };

  // The distances from each node to each one, and the degrees
  struct Oracle
  {
    static constexpr int Max = 5;
    int n;
    int dist[Max][Max];
    int in[Max] = {};
    int out[Max] = {};
    bool cycle = false;

    // If not directed, each arc goes in both directions
    Oracle(const Case & c, const bool directed) : n(c.n)
    {
      for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
          dist[i][j] = i == j ? 0 : No_Path;
      for (auto & l : c.links)
        {
          dist[l.src][l.tgt] = std::min(dist[l.src][l.tgt], l.weight);
          if (not directed)
            dist[l.tgt][l.src] = std::min(dist[l.tgt][l.src], l.weight);
          ++out[l.src];
          ++in[l.tgt];
        }
      for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i)
          for (int j = 0; j < n; ++j)
            dist[i][j] = std::min(dist[i][j], dist[i][k] + dist[k][j]);
      for (auto & l : c.links)
        cycle = cycle or dist[l.tgt][l.src] < No_Path; // a loop too
    }

    // How many nodes i reaches, itself included
    [[nodiscard]] int reached(const int i) const
    {
      return static_cast<int>(std::count_if(dist[i], dist[i] + n, [] (int d) { return d < No_Path; }));
    }

    // How many sets of nodes that reach each other there are
    [[nodiscard]] size_t components() const
    {
      size_t count = 0;
      for (int i = 0; i < n; ++i)
        {
          bool first = true; // of its component
          for (int j = 0; j < i; ++j)
            first = first and (dist[i][j] == No_Path or dist[j][i] == No_Path);
          count += first;
        }
      return count;
    }
  };

  // The graph of a case, and its nodes by number
  template <class GT>
  struct World
  {
    GT g;
    Array<typename GT::Node *> node;

    explicit World(const Case & c)
    {
      for (int i = 0; i < c.n; ++i)
        node.append(g.insert_node(i));
      for (auto & l : c.links)
        g.insert_arc(node(l.src), node(l.tgt), l.weight);
    }
  };

  // The weight of the arcs of a path, or No_Path
  template <class GT>
  int weight_of(const Path<GT> & path)
  {
    if (path.is_empty())
      return No_Path;
    int w = 0;
    for (typename Path<GT>::Iterator it(path); it.has_curr(); it.next_ne())
      if (it.has_current_arc())
        w += it.get_current_arc_ne()->get_info();
    return w;
  }

  // op gets each case: all those of three nodes, and some of five
  template <class Op>
  void for_each_case(Op op)
  {
    for (int mask = 0; mask < 512; ++mask)
      {
        Case c;
        c.n = 3;
        for (int i = 0; i < 9; ++i)
          if (mask & (1 << i))
            c.links.append(Link{i / 3, i % 3, 1 + (i * 5) % 9});
        op(c);
      }

    unsigned state = 7112; // of a generator that is the same everywhere
    auto next = [&state] (const unsigned n)
      {
        state = state * 1103515245u + 12345u;
        return static_cast<int>((state >> 16) % n);
      };
    for (int k = 0; k < 100; ++k)
      {
        Case c;
        c.n = 5;
        for (int i = 0; i < 25; ++i)
          if (next(4) == 0)
            c.links.append(Link{i / 5, i % 5, 1 + next(9)});
        op(c);
      }
  }

  // f(i, j) is the distance of the oracle for each pair of nodes
  template <class F>
  void expect_distances(const char * name, const Oracle & expected, F f)
  {
    for (int i = 0; i < expected.n; ++i)
      for (int j = 0; j < expected.n; ++j)
        ASSERT_EQ(f(i, j), expected.dist[i][j]) << name << " from " << i << " to " << j;
  }

  // f(i, j) says whether i reaches j
  template <class F>
  void expect_reach(const char * name, const Oracle & expected, F f)
  {
    for (int i = 0; i < expected.n; ++i)
      for (int j = 0; j < expected.n; ++j)
        ASSERT_EQ(f(i, j), expected.dist[i][j] < No_Path) << name << " from " << i << " to " << j;
  }

  // The searches that take the iterator of the arcs of a node. Fwd gives
  // those by which a path goes on, and Bck those by which it arrives
  template <class GT, template <typename, class> class Fwd, template <typename, class> class Bck>
  void expect_searches(const Case & c, const Oracle & expected)
  {
    using Dist = Dft_Dist<GT>;
    using Zero = Zero_Heuristic<GT, Dist>;
    World<GT> w(c);
    auto & g = w.g;
    auto & v = w.node;

    expect_distances("Dijkstra", expected, [&] (int i, int j)
      {
        Path<GT> p(g);
        Dijkstra_Min_Paths<GT, Dist, Fwd>().find_min_path(g, v(i), v(j), p);
        return weight_of(p);
      });
    expect_distances("A*", expected, [&] (int i, int j)
      {
        Path<GT> p(g);
        AStar_Min_Path<GT, Dist, Zero, Fwd>().find_min_path(g, v(i), v(j), p);
        return weight_of(p);
      });
    expect_distances("Dial", expected, [&] (int i, int j)
      {
        Path<GT> p(g);
        Dial_Min_Paths<GT, Dist, Fwd>().find_min_path(g, v(i), v(j), p);
        return weight_of(p);
      });
    expect_distances("IDA*", expected, [&] (int i, int j)
      {
        Path<GT> p(g);
        IDA_Star<GT, Dist, Zero, Fwd>()(g, v(i), v(j), p);
        return weight_of(p);
      });
    expect_reach("Find_Path_Breadth_First", expected, [&] (int i, int j)
      {
        Path<GT> p(g);
        Find_Path_Breadth_First<GT, Fwd>()(g, v(i), v(j), p);
        return not p.is_empty();
      });
    expect_reach("Find_Path_Depth_First", expected, [&] (int i, int j)
      {
        Path<GT> p(g);
        Find_Path_Depth_First<GT, Fwd>()(g, v(i), v(j), p);
        return not p.is_empty();
      });
    expect_reach("Bidirectional_BFS", expected, [&] (int i, int j)
      {
        Path<GT> p(g);
        return Bidirectional_BFS<GT, Fwd, Bck>().find_path(g, v(i), v(j), p);
      });
    for (int i = 0; i < expected.n; ++i)
      {
        auto all = [] (auto...) { return true; };
        ASSERT_EQ((Graph_Traverse_BFS<GT, Fwd<GT, Dft_Show_Arc<GT>>>(g).exec(v(i), all)), expected.reached(i));
        ASSERT_EQ((Graph_Traverse_DFS<GT, Fwd<GT, Dft_Show_Arc<GT>>>(g).exec(v(i), all)), expected.reached(i));
      }
  }

  // The weight 0 or 1 of an arc, for the 0-1 search
  template <class GT>
  struct Parity
  {
    using Distance_Type = int;
    int operator () (typename GT::Arc * a) const { return a->get_info() % 2; }
  };

  template <class GT>
  class GraphAsDigraph : public ::testing::Test {};

  using Kinds = ::testing::Types<List_Graph<Graph_Node<int>, Graph_Arc<int>>,
                                 List_SGraph<Graph_Snode<int>, Graph_Sarc<int>>,
                                 Array_Graph<Graph_Anode<int>, Graph_Aarc<int>>>;
  TYPED_TEST_SUITE(GraphAsDigraph, Kinds);
} // namespace

// With Out_Iterator and In_Iterator the searches follow the direction.
// Dijkstra and A* did not compile with Out_Iterator
TYPED_TEST(GraphAsDigraph, TheSearchesFollowTheIterator)
{
  using GT = TypeParam;
  for_each_case([] (const Case & c)
    {
      if (::testing::Test::HasFatalFailure())
        return;
      expect_searches<GT, Out_Iterator, In_Iterator>(c, Oracle(c, true));
      expect_searches<GT, Node_Arc_Iterator, Node_Arc_Iterator>(c, Oracle(c, false));

      Case parity = c;
      for (auto & l : parity.links)
        l.weight %= 2;
      const Oracle expected(parity, true);
      World<GT> w(c);
      expect_distances("Zero_One_BFS", expected, [&w] (int i, int j)
        {
          Path<GT> p(w.g);
          const int d = Zero_One_BFS<GT, Parity<GT>, Out_Iterator>().find_min_path(w.g, w.node(i), w.node(j), p);
          return p.is_empty() ? No_Path : d;
        });
    });
}

// These follow the direction without being told
TYPED_TEST(GraphAsDigraph, TheAlgorithmsOfDigraphsFollowTheDirection)
{
  using GT = TypeParam;
  for_each_case([] (const Case & c)
    {
      if (::testing::Test::HasFatalFailure())
        return;
      const Oracle expected(c, true);
      World<GT> w(c);
      auto & g = w.g;
      auto & v = w.node;

      expect_reach("Directed_Find_Path", expected, [&] (int i, int j)
        {
          return not Directed_Find_Path<GT>(g).bfs(v(i), v(j)).is_empty();
        });
      for (int i = 0; i < c.n; ++i)
        {
          Bellman_Ford<GT> bellman(g);
          ASSERT_FALSE(bellman.paint_spanning_tree(v(i)));
          for (int j = 0; j < c.n; ++j)
            if (expected.dist[i][j] < No_Path)
              ASSERT_EQ(bellman.get_distance(v(j)), expected.dist[i][j]);
            else
              ASSERT_ANY_THROW((void) bellman.get_distance(v(j)));
        }
      ASSERT_EQ(Tarjan_Connected_Components<GT>().num_connected_components(g), expected.components());
      ASSERT_EQ(Tarjan_Connected_Components<GT>().has_cycle(g), expected.cycle);
      ASSERT_EQ(Compute_Cycle_In_Digraph<GT>()(g).is_empty(), not expected.cycle);

      // Kahn leaves out the nodes of the cycles
      auto order = Q_Topological_Sort<GT>().template perform<DynList>(g);
      ASSERT_EQ(order.size() == g.get_num_nodes(), not expected.cycle);
      if (not expected.cycle)
        for (auto & sorted : {order, Topological_Sort<GT>().template perform<DynList>(g)})
          {
            Array<int> place = Array<int>::create(c.n);
            int next = 0;
            for (auto p : sorted)
              place(p->get_info()) = next++;
            ASSERT_EQ(next, c.n);
            for (auto & l : c.links)
              ASSERT_LT(place(l.src), place(l.tgt));
          }

      // Those of an algorithm on a digraph of the same arcs
      using DT = Digraph<GT>;
      World<DT> d(c);
      auto infos = [] (auto pairs)
        {
          Array<int> ret = Array<int>::create(Oracle::Max);
          std::fill(ret.begin(), ret.end(), -1);
          for (auto it = pairs.get_it(); it.has_curr(); it.next_ne())
            if (auto [p, q] = it.get_curr_ne(); q != nullptr)
              ret(p->get_info()) = q->get_info();
          return ret;
        };
      const auto of_graph = infos(Lengauer_Tarjan_Dominators<GT>().compute_idom(g, v(0)));
      const auto of_digraph = infos(Lengauer_Tarjan_Dominators<DT>().compute_idom(d.g, d.node(0)));
      ASSERT_TRUE(std::equal(of_graph.begin(), of_graph.end(), of_digraph.begin()));
    });
}

// What arrives at a node and what leaves it, without going through the graph
TYPED_TEST(GraphAsDigraph, ANodeKnowsTheArcsThatArrive)
{
  using GT = TypeParam;
  for_each_case([] (const Case & c)
    {
      if (::testing::Test::HasFatalFailure())
        return;
      const Oracle expected(c, true);
      World<GT> w(c);
      In_Arcs_Index<GT> index(w.g);
      for (int i = 0; i < c.n; ++i)
        {
          auto p = w.node(i);
          ASSERT_EQ(in_degree<GT>(p), static_cast<size_t>(expected.in[i]));
          ASSERT_EQ(in_degree(w.g, p), static_cast<size_t>(expected.in[i]));
          ASSERT_EQ(index.in_degree(p), static_cast<size_t>(expected.in[i]));
          ASSERT_EQ(out_degree<GT>(p), static_cast<size_t>(expected.out[i]));

          int loops = 0;
          for (auto & l : c.links)
            loops += l.src == i and l.tgt == i;
          ASSERT_EQ(w.g.get_num_arcs(p), static_cast<size_t>(expected.in[i] + expected.out[i] - loops));

          for (In_Iterator<GT> it(p); it.has_curr(); it.next_ne())
            {
              ASSERT_EQ(w.g.get_tgt_node(it.get_curr_ne()), p);
              ASSERT_EQ(it.get_current_arc_ne(), it.get_curr_ne());
              ASSERT_EQ(it.get_node_ne(), w.g.get_src_node(it.get_curr_ne()));
            }
        }
    });
}

// These have no iterator to give them: they ask the graph whether it is
// directed, or go through all the arcs of each node
TYPED_TEST(GraphAsDigraph, TheOthersGoInBothDirections)
{
  using GT = TypeParam;
  for_each_case([] (const Case & c)
    {
      if (::testing::Test::HasFatalFailure())
        return;
      const Oracle expected(c, false);
      World<GT> w(c);
      auto & g = w.g;
      auto & v = w.node;
      auto finite = [] (const int d) { return d == std::numeric_limits<int>::max() ? No_Path : d; };

      Floyd_All_Shortest_Paths<GT> floyd(g);
      expect_distances("Floyd", expected, [&] (int i, int j)
        {
          return finite(floyd.get_dist_mat()(floyd.index_node(v(i)), floyd.index_node(v(j))));
        });
      Johnson<GT> johnson(g);
      expect_distances("Johnson", expected, [&] (int i, int j) { return finite(johnson.get_distance(v(i), v(j))); });
      expect_distances("Yen", expected, [&] (int i, int j)
        {
          auto paths = yen_k_shortest_paths(g, v(i), v(j), 1);
          return paths.is_empty() ? No_Path : static_cast<int>(paths.get_first().total_cost);
        });
      expect_distances("Eppstein", expected, [&] (int i, int j)
        {
          auto paths = eppstein_k_shortest_paths(g, v(i), v(j), 1);
          return paths.is_empty() ? No_Path : static_cast<int>(paths.get_first().total_cost);
        });
      Bit_Mat_Graph<GT> closure(g);
      warshall_compute_transitive_clausure(g, closure);
      expect_reach("Warshall", expected, [&] (int i, int j) { return i == j or bool(closure(v(i), v(j))); });
      expect_reach("Test_For_Path", expected, [&] (int i, int j) { return i == j or Test_For_Path<GT>()(g, v(i), v(j)); });
    });
}

// And these take only a digraph
TYPED_TEST(GraphAsDigraph, SomeRejectAGraph)
{
  using GT = TypeParam;
  Case c;
  c.n = 3;
  c.links.append(Link{0, 1, 1});
  c.links.append(Link{1, 2, 1});
  c.links.append(Link{2, 0, 1});
  World<GT> w(c);
  EXPECT_THROW((void) kosaraju_connected_components(w.g), std::domain_error);
  EXPECT_THROW((void) karp_minimum_mean_cycle(w.g), std::domain_error);
  EXPECT_THROW((void) howard_minimum_mean_cycle(w.g), std::domain_error);
  EXPECT_THROW((void) Invert_Digraph<GT>(Dft_Show_Arc<GT>())(w.g), std::domain_error);
}
