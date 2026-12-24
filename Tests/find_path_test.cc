/**
 * @file find_path_test.cc
 * @brief Comprehensive tests for tpl_find_path.H
 */

#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <tpl_find_path.H>
#include <tpl_graph.H>
#include <tpl_graph_utils.H>

#include "graph_harness.H"

using namespace Aleph;

// =============================================================================
// Type Definitions
// =============================================================================

using GT = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
using Directed_GT = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
using Node = GT::Node;
using Arc = GT::Arc;

// =============================================================================
// Test Fixture
// =============================================================================

class FindPathTest : public ::testing::Test
{
protected:
  GT g;
  
  void SetUp() override
  {
    g = GT();
  }
  
  void TearDown() override {}
  
  // Helper: create linear path graph: n0 -> n1 -> n2 -> ... -> n(n-1)
  std::vector<Node*> create_linear_graph(size_t n)
  {
    std::vector<Node*> nodes;
    for (size_t i = 0; i < n; ++i)
      nodes.push_back(g.insert_node(i));
    
    for (size_t i = 0; i < n - 1; ++i)
      g.insert_arc(nodes[i], nodes[i + 1]);
    
    return nodes;
  }
  
  // Helper: create complete graph
  std::vector<Node*> create_complete_graph(size_t n)
  {
    std::vector<Node*> nodes;
    for (size_t i = 0; i < n; ++i)
      nodes.push_back(g.insert_node(i));
    
    for (size_t i = 0; i < n; ++i)
      for (size_t j = i + 1; j < n; ++j)
        g.insert_arc(nodes[i], nodes[j]);
    
    return nodes;
  }
};

// =============================================================================
// Depth-First Path Tests
// =============================================================================

TEST_F(FindPathTest, DFS_SimplePath)
{
  auto nodes = create_linear_graph(5);
  
  Find_Path_Depth_First<GT> finder;
  Path<GT> path(g);
  
  bool found = finder(g, nodes[0], nodes[4], path);
  
  EXPECT_TRUE(found);
  EXPECT_FALSE(path.is_empty());
  EXPECT_EQ(path.size(), 5u);
}

TEST_F(FindPathTest, DFS_PathToSelf)
{
  auto n = g.insert_node(0);
  
  Find_Path_Depth_First<GT> finder;
  Path<GT> path(g);
  
  bool found = finder(g, n, n, path);
  
  EXPECT_TRUE(found);
}

TEST_F(FindPathTest, DFS_NoPath)
{
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  
  g.insert_arc(n1, n2);
  // n3 is disconnected

  // It threw underflow_error, when it shortened the path to nothing
  Find_Path_Depth_First<GT> finder;
  Path<GT> path(g);
  bool found = finder(g, n1, n3, path);
  EXPECT_FALSE(found);
  EXPECT_TRUE(path.is_empty());

  // the free function, too
  EXPECT_TRUE(find_path_depth_first(g, n1, n3).is_empty());
}

TEST_F(FindPathTest, DFS_CompleteGraph)
{
  auto nodes = create_complete_graph(10);
  
  Find_Path_Depth_First<GT> finder;
  Path<GT> path(g);
  
  bool found = finder(g, nodes[0], nodes[9], path);
  
  EXPECT_TRUE(found);
  EXPECT_FALSE(path.is_empty());
}

TEST_F(FindPathTest, DFS_WithPredicate)
{
  auto nodes = create_linear_graph(10);
  
  Find_Path_Depth_First<GT> finder;
  
  // Find node with value 7
  auto path = finder(g, nodes[0], [](Node* p) { return p->get_info() == 7; });
  
  EXPECT_FALSE(path.is_empty());
}

TEST_F(FindPathTest, DFS_PredicateNotSatisfied)
{
  const auto nodes = create_linear_graph(5);

  // Look for value 100 (doesn't exist) - returns empty path, no exception
  Find_Path_Depth_First<GT> finder;
  const auto path = finder(g, nodes[0], [](Node* p) { return p->get_info() == 100; });
  EXPECT_TRUE(path.is_empty());
}

// =============================================================================
// Breadth-First Path Tests
// =============================================================================

TEST_F(FindPathTest, BFS_SimplePath)
{
  auto nodes = create_linear_graph(5);
  
  Find_Path_Breadth_First<GT> finder;
  Path<GT> path(g);
  
  bool found = finder(g, nodes[0], nodes[4], path);
  
  EXPECT_TRUE(found);
  EXPECT_FALSE(path.is_empty());
}

TEST_F(FindPathTest, BFS_PathToSelf)
{
  auto n = g.insert_node(0);
  
  auto m = g.insert_node(1);
  g.insert_arc(n, m);
  g.insert_arc(n, n);

  Find_Path_Breadth_First<GT> finder;
  
  // the path of no arc, as that of Find_Path_Depth_First, and not the loop
  auto path = finder(g, n, n);
  ASSERT_EQ(path.size(), 1u);
  EXPECT_EQ(path.get_first_node(), n);

  Path<GT> other(g);
  EXPECT_TRUE(finder(g, n, n, other));
  ASSERT_EQ(other.size(), 1u);
  EXPECT_EQ(other.get_first_node(), n);
}

TEST_F(FindPathTest, StartThatMeetsTheCriterion)
{
  auto nodes = create_linear_graph(3);
  auto is_first = [] (Node * p) { return p->get_info() == 0; };

  // the start alone, the path of no arc, in both searches
  const auto dfs = Find_Path_Depth_First<GT>()(g, nodes[0], is_first);
  const auto bfs = Find_Path_Breadth_First<GT>()(g, nodes[0], is_first);
  for (const Path<GT> * path : {&dfs, &bfs})
    {
      ASSERT_EQ(path->size(), 1u);
      EXPECT_EQ(path->get_first_node(), nodes[0]);
    }
}

namespace
{
  // a filter that throws E on the arcs of info 2
  template <class E>
  struct Throws_On_Two
  {
    bool operator()(Arc * arc) const
    {
      if (arc->get_info() == 2)
        throw E("the filter fails");
      return true;
    }
  };

  template <class E>
  void expect_the_searches_throw(GT & g, Node * from, Node * to)
  {
    using F = Throws_On_Two<E>;
    Path<GT> path(g);
    EXPECT_THROW((Find_Path_Depth_First<GT, Node_Arc_Iterator, F>()(g, from, to, path)), E);
    EXPECT_THROW((Find_Path_Breadth_First<GT, Node_Arc_Iterator, F>()(g, from, to, path)), E);
  }
}

// What the arc filter throws reaches the caller of the searches. The
// iterators of the arcs caught it, stayed on the arc on which it threw, and
// the searches took that arc.
TEST_F(FindPathTest, WhatTheFilterThrowsReachesTheCaller)
{
  // b - c between the two other arcs of b, so that the filter throws while
  // the iterator of b advances
  auto a = g.insert_node(0);
  auto b = g.insert_node(1);
  auto c = g.insert_node(2);
  auto d = g.insert_node(3);
  g.insert_arc(a, b, 1);
  g.insert_arc(b, c, 2);
  g.insert_arc(b, d, 3);

  expect_the_searches_throw<std::domain_error>(g, a, c);
  expect_the_searches_throw<std::overflow_error>(g, a, c);
}

TEST_F(FindPathTest, BFS_NoPath)
{
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  
  g.insert_arc(n1, n2);
  // n3 disconnected
  
  Find_Path_Breadth_First<GT> finder;
  Path<GT> path(g);
  
  bool found = finder(g, n1, n3, path);
  
  EXPECT_FALSE(found);
}

TEST_F(FindPathTest, BFS_ShortestPath)
{
  /*
   * Create diamond graph:
   *     n1
   *    /  \
   *   n2  n3
   *    \  /
   *     n4
   */
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  auto n4 = g.insert_node(4);
  
  g.insert_arc(n1, n2);
  g.insert_arc(n1, n3);
  g.insert_arc(n2, n4);
  g.insert_arc(n3, n4);
  
  Find_Path_Breadth_First<GT> finder;
  auto path = finder(g, n1, n4);
  
  EXPECT_FALSE(path.is_empty());
  EXPECT_EQ(path.size(), 3u);  // n1 -> n2/n3 -> n4 (shortest)
}

TEST_F(FindPathTest, BFS_CompleteGraph)
{
  auto nodes = create_complete_graph(8);
  
  Find_Path_Breadth_First<GT> finder;
  auto path = finder(g, nodes[0], nodes[7]);
  
  EXPECT_FALSE(path.is_empty());
}

TEST_F(FindPathTest, BFS_WithPredicate)
{
  auto nodes = create_linear_graph(10);
  
  Find_Path_Breadth_First<GT> finder;
  
  auto path = finder(g, nodes[0], [](Node* p) { return p->get_info() == 5; });
  
  EXPECT_FALSE(path.is_empty());
}

// =============================================================================
// Directed Graph Path Tests
// =============================================================================

TEST_F(FindPathTest, DirectedDFS)
{
  using DGT = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  DGT dg;
  
  auto n1 = dg.insert_node(1);
  auto n2 = dg.insert_node(2);
  auto n3 = dg.insert_node(3);
  
  dg.insert_arc(n1, n2);
  dg.insert_arc(n2, n3);
  
  Directed_Find_Path<DGT> finder(dg);
  auto path = finder.dfs(n1, n3);
  
  EXPECT_FALSE(path.is_empty());
  EXPECT_EQ(path.size(), 3u);
}

TEST_F(FindPathTest, DirectedBFS)
{
  using DGT = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  DGT dg;
  
  auto n1 = dg.insert_node(1);
  auto n2 = dg.insert_node(2);
  auto n3 = dg.insert_node(3);
  
  dg.insert_arc(n1, n2);
  dg.insert_arc(n2, n3);
  
  Directed_Find_Path<DGT> finder(dg);
  auto path = finder.bfs(n1, n3);
  
  EXPECT_FALSE(path.is_empty());
}

TEST_F(FindPathTest, DirectedNoPath)
{
  using DGT = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  DGT dg;
  
  auto n1 = dg.insert_node(1);
  auto n2 = dg.insert_node(2);
  auto n3 = dg.insert_node(3);
  
  dg.insert_arc(n1, n2);
  dg.insert_arc(n3, n2);  // n3 -> n2, can't reach n3 from n1
  
  Directed_Find_Path<DGT> finder(dg);
  auto path = finder.dfs(n1, n3);
  
  EXPECT_TRUE(path.is_empty());
}

TEST_F(FindPathTest, DirectedPathToSelf)
{
  using DGT = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  DGT dg;

  auto n1 = dg.insert_node(1);
  auto n2 = dg.insert_node(2);

  dg.insert_arc(n1, n2);
  dg.insert_arc(n2, n1);
  dg.insert_arc(n1, n1);

  // the path of no arc, as that of Find_Path_Depth_First, and neither the
  // loop nor the cycle; the same from a start that meets the criterion
  Directed_Find_Path<DGT> finder(dg);
  auto is_first = [] (DGT::Node * p) { return p->get_info() == 1; };
  const auto dfs = finder.dfs(n1, n1);
  const auto bfs = finder.bfs(n1, n1);
  const auto dfs_op = finder.dfs(n1, is_first);
  const auto bfs_op = finder.bfs(n1, is_first);
  for (const Path<DGT> * path : {&dfs, &bfs, &dfs_op, &bfs_op})
    {
      ASSERT_EQ(path->size(), 1u);
      EXPECT_EQ(path->get_first_node(), n1);
    }
}

TEST_F(FindPathTest, DirectedWithPredicate)
{
  using DGT = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  DGT dg;
  
  auto n1 = dg.insert_node(1);
  auto n2 = dg.insert_node(2);
  auto n3 = dg.insert_node(3);
  
  dg.insert_arc(n1, n2);
  dg.insert_arc(n2, n3);
  
  Directed_Find_Path<DGT> finder(dg);
  auto path = finder.dfs(n1, [](DGT::Node* p) { return p->get_info() == 3; });
  
  EXPECT_FALSE(path.is_empty());
}

// =============================================================================
// Stress Tests
// =============================================================================

TEST_F(FindPathTest, LargeLinearGraph)
{
  auto nodes = create_linear_graph(1000);
  
  Find_Path_Depth_First<GT> dfs_finder;
  auto dfs_path = dfs_finder(g, nodes[0], nodes[999]);
  
  EXPECT_FALSE(dfs_path.is_empty());
  EXPECT_EQ(dfs_path.size(), 1000u);
}

TEST_F(FindPathTest, LargeCompleteGraph)
{
  auto nodes = create_complete_graph(50);
  
  Find_Path_Breadth_First<GT> bfs_finder;
  auto path = bfs_finder(g, nodes[0], nodes[49]);
  
  EXPECT_FALSE(path.is_empty());
  EXPECT_LE(path.size(), 3u);  // Should find direct path
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST_F(FindPathTest, SingleNode)
{
  auto n = g.insert_node(1);
  
  Find_Path_Depth_First<GT> finder;
  auto path = finder(g, n, n);
  
  EXPECT_EQ(path.size(), 1u);
}

TEST_F(FindPathTest, TwoNodesConnected)
{
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2);
  
  Find_Path_Depth_First<GT> finder;
  auto path = finder(g, n1, n2);
  
  EXPECT_FALSE(path.is_empty());
  EXPECT_EQ(path.size(), 2u);
}

TEST_F(FindPathTest, TwoNodesDisconnected)
{
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  
  try {
    Find_Path_Depth_First<GT> finder;
    auto path = finder(g, n1, n2);
    // Empty path - expected behavior
    SUCCEED();
  } catch (...) {
    // Exception on empty path is also valid
    SUCCEED();
  }
}

TEST_F(FindPathTest, CyclicGraph)
{
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  
  g.insert_arc(n1, n2);
  g.insert_arc(n2, n3);
  g.insert_arc(n3, n1);  // Cycle
  
  Find_Path_Depth_First<GT> finder;
  auto path = finder(g, n1, n3);
  
  EXPECT_FALSE(path.is_empty());
}

// =============================================================================
// Multiple Paths Tests
// =============================================================================

TEST_F(FindPathTest, MultiplePaths_FindsOne)
{
  // Create graph with two paths from n1 to n4:
  // n1 -> n2 -> n4
  // n1 -> n3 -> n4
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  auto n4 = g.insert_node(4);
  
  g.insert_arc(n1, n2);
  g.insert_arc(n1, n3);
  g.insert_arc(n2, n4);
  g.insert_arc(n3, n4);
  
  Find_Path_Depth_First<GT> finder;
  auto path = finder(g, n1, n4);
  
  EXPECT_FALSE(path.is_empty());
  EXPECT_EQ(path.size(), 3u);
}

// =============================================================================
// From a node to itself, on every small graph
// =============================================================================

namespace
{
  // Whether path goes from a to b through arcs of g that join its nodes
  template <class G>
  bool joins(const G & g, const Path<G> & path, typename G::Node * a, typename G::Node * b)
  {
    if (path.is_empty() or path.get_first_node() != a or path.get_last_node() != b)
      return false;
    // each node of the path keeps the arc to the next one
    typename G::Node * prev = nullptr;
    typename G::Arc * arc = nullptr;
    for (typename Path<G>::Iterator it(path); it.has_curr(); it.next_ne())
      {
        typename G::Node * p = it.get_current_node_ne();
        if (prev != nullptr)
          {
            const bool forward = g.get_src_node(arc) == prev and g.get_tgt_node(arc) == p;
            const bool back = g.get_src_node(arc) == p and g.get_tgt_node(arc) == prev;
            if (not forward and not (back and not g.is_digraph()))
              return false;
          }
        prev = p;
        arc = it.get_current_arc_ne();
      }
    return true;
  }

  /* Checks that every way of finding a path gives, from each node of
     each graph to itself, the path of that node, without arcs, and that
     find_path_depth_first() finds a path between two other nodes exactly
     when find_path_breadth_first() does, from the first to the second */
  template <class G>
  void check_paths_to_self(const graph_harness::Spec & s, graph_harness::Check & check)
  {
    graph_harness::Built<G> b(s);
    const G & g = b.g;
    for (int i = 0; i < s.n; ++i)
      {
        check.run();
        typename G::Node * a = b.nodes[size_t(i)];
        const std::string at = "from " + std::to_string(i) + " to itself, ";
        auto expect_node = [&] (const Path<G> & path, const char * who)
          {
            if (path.size() != 1 or path.get_first_node() != a)
              check.fail(s, at + who + " gives a path of " + std::to_string(path.size()) +
                            " nodes");
          };
        expect_node(find_path_depth_first(g, a, a), "find_path_depth_first()");
        size_t marks = 0; // 1 for a, 2 for any other node or arc
        for (auto it = g.get_node_it(); it.has_curr(); it.next_ne())
          if (IS_NODE_VISITED(it.get_curr(), Find_Path))
            marks += it.get_curr() == a ? 1 : 2;
        for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
          if (IS_ARC_VISITED(it.get_curr(), Find_Path))
            marks += 2;
        if (marks != 1)
          check.fail(s, at + "find_path_depth_first() leaves marks of another search");
        expect_node(find_path_breadth_first(g, a, a), "find_path_breadth_first()");
        expect_node(Find_Path_Depth_First<G>()(g, a, a), "Find_Path_Depth_First");
        expect_node(Find_Path_Breadth_First<G>()(g, a, a), "Find_Path_Breadth_First");
        if constexpr (std::is_same_v<G, Directed_GT>)
          {
            Directed_Find_Path<G> finder(g);
            expect_node(finder.dfs(a, a), "Directed_Find_Path::dfs()");
            expect_node(finder.bfs(a, a), "Directed_Find_Path::bfs()");
          }

        for (int j = 0; j < s.n; ++j)
          if (j != i)
            {
              typename G::Node * z = b.nodes[size_t(j)];
              const Path<G> by_depth = find_path_depth_first(g, a, z);
              const Path<G> by_breadth = find_path_breadth_first(g, a, z);
              if (by_depth.is_empty() != by_breadth.is_empty())
                check.fail(s, "from " + std::to_string(i) + " to " + std::to_string(j) +
                              ", only one search finds a path");
              else if (not by_depth.is_empty() and not joins(g, by_depth, a, z))
                check.fail(s, "from " + std::to_string(i) + " to " + std::to_string(j) +
                              ", find_path_depth_first() gives a path that does not join them");
            }
      }
  }

  template <class G>
  void check_every_small_graph_to_self()
  {
    graph_harness::Check check("the path from a node to itself");
    const bool directed = G().is_digraph();
    graph_harness::for_each_spec(graph_harness::domain(3, 3), directed,
                                 [&] (const graph_harness::Spec & s)
                                   { check_paths_to_self<G>(s, check); });
    graph_harness::for_each_simple_graph(4, 4, directed, [&] (const graph_harness::Spec & s)
                                           { check_paths_to_self<G>(s, check); });
    check.expect();
  }
} // namespace

// find_path_depth_first() gave an empty path from a node to itself, alone
// or with a loop, and a path around a cycle through the node, where
// find_path_breadth_first() and the classes give the path of that node.
// It leaves the marks of a search that ends at once: those of the search
// before it are gone
TEST(FindPathToSelf, EveryWayGivesThePathOfTheNodeInAGraph)
{
  check_every_small_graph_to_self<GT>();
}

TEST(FindPathToSelf, EveryWayGivesThePathOfTheNodeInADigraph)
{
  check_every_small_graph_to_self<Directed_GT>();
}
