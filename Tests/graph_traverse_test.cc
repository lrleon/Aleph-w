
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
 * @file graph_traverse_test.cc
 * @brief Tests for Graph Traverse
 */
#include <gtest/gtest.h>
#include <vector>
#include <set>
#include <string>
#include <tuple>
#include <type_traits>
#include <graph-traverse.H>
#include <graph-traverse-generators.H>
#include <tpl_array.H>
#include <tpl_graph.H>
#include "graph_harness.H"

using namespace Aleph;

// Test graph types
using TestGraph = List_Graph<Graph_Node<int>, Graph_Arc<double>>;
using TestDigraph = List_Digraph<Graph_Node<int>, Graph_Arc<double>>;

// =============================================================================
// Test Fixtures
// =============================================================================

class GraphTraverseTest : public ::testing::Test
{
protected:
  TestGraph g;
  std::vector<TestGraph::Node *> nodes;

  void SetUp() override
  {
    // Create a simple connected graph:
    //     0 --- 1
    //     |     |
    //     2 --- 3 --- 4
    for (int i = 0; i < 5; ++i)
      nodes.push_back(g.insert_node(i));

    g.insert_arc(nodes[0], nodes[1], 1.0);
    g.insert_arc(nodes[0], nodes[2], 2.0);
    g.insert_arc(nodes[1], nodes[3], 3.0);
    g.insert_arc(nodes[2], nodes[3], 4.0);
    g.insert_arc(nodes[3], nodes[4], 5.0);
  }
};

class DisconnectedGraphTest : public ::testing::Test
{
protected:
  TestGraph g;
  std::vector<TestGraph::Node *> nodes;

  void SetUp() override
  {
    // Create two disconnected components:
    // Component 1: 0 --- 1 --- 2
    // Component 2: 3 --- 4
    for (int i = 0; i < 5; ++i)
      nodes.push_back(g.insert_node(i));

    g.insert_arc(nodes[0], nodes[1], 1.0);
    g.insert_arc(nodes[1], nodes[2], 2.0);
    g.insert_arc(nodes[3], nodes[4], 3.0);
  }
};

class TreeGraphTest : public ::testing::Test
{
protected:
  TestGraph g;
  std::vector<TestGraph::Node *> nodes;

  void SetUp() override
  {
    /*
     * Create a tree:
     *        0
     *       /|\
     *      1 2 3
     *     /|   |
     *    4 5   6
     */
    for (int i = 0; i < 7; ++i)
      nodes.push_back(g.insert_node(i));

    g.insert_arc(nodes[0], nodes[1], 1.0);
    g.insert_arc(nodes[0], nodes[2], 2.0);
    g.insert_arc(nodes[0], nodes[3], 3.0);
    g.insert_arc(nodes[1], nodes[4], 4.0);
    g.insert_arc(nodes[1], nodes[5], 5.0);
    g.insert_arc(nodes[3], nodes[6], 6.0);
  }
};

class CyclicGraphTest : public ::testing::Test
{
protected:
  TestGraph g;
  std::vector<TestGraph::Node *> nodes;

  void SetUp() override
  {
    // Create a graph with a cycle:
    //   0 --- 1
    //   |     |
    //   3 --- 2
    for (int i = 0; i < 4; ++i)
      nodes.push_back(g.insert_node(i));

    g.insert_arc(nodes[0], nodes[1], 1.0);
    g.insert_arc(nodes[1], nodes[2], 2.0);
    g.insert_arc(nodes[2], nodes[3], 3.0);
    g.insert_arc(nodes[3], nodes[0], 4.0);
  }
};

class DigraphTraverseTest : public ::testing::Test
{
protected:
  TestDigraph g;
  std::vector<TestDigraph::Node *> nodes;

  void SetUp() override
  {
    // Create a simple directed graph:
    //   0 --> 1 --> 2
    //   |           ^
    //   v           |
    //   3 ----------+
    for (int i = 0; i < 4; ++i)
      nodes.push_back(g.insert_node(i));

    g.insert_arc(nodes[0], nodes[1], 1.0);
    g.insert_arc(nodes[1], nodes[2], 2.0);
    g.insert_arc(nodes[0], nodes[3], 3.0);
    g.insert_arc(nodes[3], nodes[2], 4.0);
  }
};

// =============================================================================
// DFS Traversal Tests
// =============================================================================

TEST_F(GraphTraverseTest, DFSVisitsAllNodes)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  std::set<int> visited;
  auto op = [&visited](TestGraph::Node *node) {
    visited.insert(node->get_info());
    return true;
  };

  size_t count = dfs(nodes[0], op);

  EXPECT_EQ(count, 5);
  EXPECT_EQ(visited.size(), 5);
  for (int i = 0; i < 5; ++i)
    EXPECT_TRUE(visited.count(i) > 0);
}

TEST_F(GraphTraverseTest, DFSStartsFromCorrectNode)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  int first_visited = -1;
  auto op = [&first_visited](TestGraph::Node *node) {
    if (first_visited == -1)
      first_visited = node->get_info();
    return true;
  };

  dfs(nodes[2], op);

  EXPECT_EQ(first_visited, 2);
}

TEST_F(GraphTraverseTest, DFSEarlyTermination)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  int visit_count = 0;
  auto op = [&visit_count](TestGraph::Node *) {
    ++visit_count;
    return visit_count < 3; // Stop after visiting 3 nodes
  };

  size_t count = dfs(nodes[0], op);

  EXPECT_EQ(count, 3);
  EXPECT_EQ(visit_count, 3);
}

// =============================================================================
// BFS Traversal Tests
// =============================================================================

TEST_F(GraphTraverseTest, BFSVisitsAllNodes)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);

  std::set<int> visited;
  auto op = [&visited](TestGraph::Node *node) {
    visited.insert(node->get_info());
    return true;
  };

  size_t count = bfs(nodes[0], op);

  EXPECT_EQ(count, 5);
  EXPECT_EQ(visited.size(), 5);
}

TEST_F(TreeGraphTest, BFSVisitsInLevelOrder)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);

  std::vector<int> visit_order;
  auto op = [&visit_order](TestGraph::Node *node) {
    visit_order.push_back(node->get_info());
    return true;
  };

  bfs(nodes[0], op);

  // First should be root (0)
  EXPECT_EQ(visit_order[0], 0);

  // Level 1 nodes (1, 2, 3) should come before level 2 nodes (4, 5, 6)
  std::set<int> level1 = {1, 2, 3};
  std::set<int> level2 = {4, 5, 6};

  // Indices 1, 2, 3 should be level 1 nodes
  for (int i = 1; i <= 3; ++i)
    EXPECT_TRUE(level1.count(visit_order[i]) > 0);

  // Indices 4, 5, 6 should be level 2 nodes
  for (int i = 4; i <= 6; ++i)
    EXPECT_TRUE(level2.count(visit_order[i]) > 0);
}

TEST_F(GraphTraverseTest, BFSEarlyTermination)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);

  int visit_count = 0;
  auto op = [&visit_count](TestGraph::Node *) {
    ++visit_count;
    return visit_count < 2;
  };

  size_t count = bfs(nodes[0], op);

  EXPECT_EQ(count, 2);
}

// =============================================================================
// Disconnected Graph Tests
// =============================================================================

TEST_F(DisconnectedGraphTest, TraversalStopsAtComponentBoundary)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  std::set<int> visited;
  auto op = [&visited](TestGraph::Node *node) {
    visited.insert(node->get_info());
    return true;
  };

  // Start from component 1
  size_t count = dfs(nodes[0], op);

  EXPECT_EQ(count, 3); // Only nodes 0, 1, 2
  EXPECT_TRUE(visited.count(0) > 0);
  EXPECT_TRUE(visited.count(1) > 0);
  EXPECT_TRUE(visited.count(2) > 0);
  EXPECT_FALSE(visited.count(3) > 0);
  EXPECT_FALSE(visited.count(4) > 0);
}

TEST_F(DisconnectedGraphTest, CanTraverseSecondComponent)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  std::set<int> visited;
  auto op = [&visited](TestGraph::Node *node) {
    visited.insert(node->get_info());
    return true;
  };

  // Start from component 2
  size_t count = dfs(nodes[3], op);

  EXPECT_EQ(count, 2); // Only nodes 3, 4
  EXPECT_TRUE(visited.count(3) > 0);
  EXPECT_TRUE(visited.count(4) > 0);
}

// =============================================================================
// Cyclic Graph Tests
// =============================================================================

TEST_F(CyclicGraphTest, DFSHandlesCycle)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  std::set<int> visited;
  auto op = [&visited](TestGraph::Node *node) {
    visited.insert(node->get_info());
    return true;
  };

  size_t count = dfs(nodes[0], op);

  // Should visit all 4 nodes exactly once despite cycle
  EXPECT_EQ(count, 4);
  EXPECT_EQ(visited.size(), 4);
}

TEST_F(CyclicGraphTest, BFSHandlesCycle)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);

  std::set<int> visited;
  auto op = [&visited](TestGraph::Node *node) {
    visited.insert(node->get_info());
    return true;
  };

  size_t count = bfs(nodes[0], op);

  EXPECT_EQ(count, 4);
  EXPECT_EQ(visited.size(), 4);
}

// =============================================================================
// exec() Method Tests (with arc information)
// =============================================================================

TEST_F(GraphTraverseTest, ExecProvidesArcInformation)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  std::vector<std::pair<int, bool>> visits; // (node_info, has_arc)
  auto op = [&visits](TestGraph::Node *node, TestGraph::Arc *arc) {
    visits.push_back({node->get_info(), arc != nullptr});
    return true;
  };

  size_t count = dfs.exec(nodes[0], op);

  EXPECT_EQ(count, 5);

  // First node should have nullptr arc
  EXPECT_EQ(visits[0].first, 0);
  EXPECT_FALSE(visits[0].second);

  // All other nodes should have an arc
  for (size_t i = 1; i < visits.size(); ++i)
    EXPECT_TRUE(visits[i].second);
}

TEST_F(GraphTraverseTest, ExecEarlyTermination)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);

  int visit_count = 0;
  auto op = [&visit_count](TestGraph::Node *, TestGraph::Arc *) {
    ++visit_count;
    return visit_count < 2;
  };

  size_t count = bfs.exec(nodes[0], op);

  EXPECT_EQ(count, 2);
}

// =============================================================================
// Dual Operation Tests (node_op and arc_op)
// =============================================================================

TEST_F(GraphTraverseTest, DualOpVisitsNodesAndArcs)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  std::set<int> visited_nodes;
  int arc_count = 0;

  auto node_op = [&visited_nodes](TestGraph::Node *node) {
    visited_nodes.insert(node->get_info());
    return true;
  };

  auto arc_op = [&arc_count](TestGraph::Arc *) {
    ++arc_count;
    return true;
  };

  auto [nodes_visited, arcs_visited] = dfs(nodes[0], node_op, arc_op);

  EXPECT_EQ(nodes_visited, 5);
  EXPECT_EQ(visited_nodes.size(), 5);
  // The graph has 5 arcs, DFS visits all of them (tree + back edges)
  EXPECT_EQ(arcs_visited, 5);
  EXPECT_EQ(arc_count, 5);
}

TEST_F(GraphTraverseTest, DualOpNodeEarlyTermination)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  int node_count = 0;
  int arc_count = 0;

  auto node_op = [&node_count](TestGraph::Node *) {
    ++node_count;
    return node_count < 2; // Stop after 2 nodes
  };

  auto arc_op = [&arc_count](TestGraph::Arc *) {
    ++arc_count;
    return true;
  };

  auto [nodes_visited, arcs_visited] = dfs(nodes[0], node_op, arc_op);

  EXPECT_EQ(nodes_visited, 2);
}

TEST_F(GraphTraverseTest, DualOpArcEarlyTermination)
{
  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  int node_count = 0;
  int arc_count = 0;

  auto node_op = [&node_count](TestGraph::Node *) {
    ++node_count;
    return true;
  };

  auto arc_op = [&arc_count](TestGraph::Arc *) {
    ++arc_count;
    return arc_count < 2; // Stop after 2 arcs
  };

  auto [nodes_visited, arcs_visited] = dfs(nodes[0], node_op, arc_op);

  EXPECT_EQ(arcs_visited, 2);
}

// =============================================================================
// Digraph Tests (using Node_Arc_Iterator with matching filter)
// =============================================================================

TEST_F(DigraphTraverseTest, DFSOnDigraph)
{
  using Itor = Node_Arc_Iterator<TestDigraph>;
  using Filter = Dft_Show_Arc<TestDigraph>;
  Graph_Traverse<TestDigraph, Itor, DynListStack, Filter> dfs(g);

  std::set<int> visited;
  auto op = [&visited](TestDigraph::Node *node) {
    visited.insert(node->get_info());
    return true;
  };

  size_t count = dfs(nodes[0], op);

  // Should reach all 4 nodes following directed edges
  EXPECT_EQ(count, 4);
  EXPECT_EQ(visited.size(), 4);
}

TEST_F(DigraphTraverseTest, BFSOnDigraph)
{
  using Itor = Node_Arc_Iterator<TestDigraph>;
  using Filter = Dft_Show_Arc<TestDigraph>;
  Graph_Traverse<TestDigraph, Itor, DynListQueue, Filter> bfs(g);

  std::vector<int> visit_order;
  auto op = [&visit_order](TestDigraph::Node *node) {
    visit_order.push_back(node->get_info());
    return true;
  };

  bfs(nodes[0], op);

  EXPECT_EQ(visit_order.size(), 4);
  EXPECT_EQ(visit_order[0], 0); // Start node first
}

// =============================================================================
// Single Node Graph Tests
// =============================================================================

TEST(SingleNodeTest, DFSSingleNode)
{
  TestGraph g;
  auto node = g.insert_node(42);

  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  int visited_value = -1;
  auto op = [&visited_value](TestGraph::Node *n) {
    visited_value = n->get_info();
    return true;
  };

  size_t count = dfs(node, op);

  EXPECT_EQ(count, 1);
  EXPECT_EQ(visited_value, 42);
}

TEST(SingleNodeTest, BFSSingleNode)
{
  TestGraph g;
  auto node = g.insert_node(42);

  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);

  int visited_value = -1;
  auto op = [&visited_value](TestGraph::Node *n) {
    visited_value = n->get_info();
    return true;
  };

  size_t count = bfs(node, op);

  EXPECT_EQ(count, 1);
  EXPECT_EQ(visited_value, 42);
}

// =============================================================================
// Arc Filter Tests
// =============================================================================

template <class GT>
struct EvenArcFilter
{
  bool operator()(typename GT::Arc *arc) const
  {
    return static_cast<int>(arc->get_info()) % 2 == 0;
  }
};

TEST_F(GraphTraverseTest, DFSWithArcFilter)
{
  using Itor = Node_Arc_Iterator<TestGraph, EvenArcFilter<TestGraph>>;
  Graph_Traverse_DFS<TestGraph, Itor, EvenArcFilter<TestGraph>> dfs(g, EvenArcFilter<TestGraph>());

  std::set<int> visited;
  auto op = [&visited](TestGraph::Node *node) {
    visited.insert(node->get_info());
    return true;
  };

  size_t count = dfs(nodes[0], op);

  // With even arc filter, only arcs with weights 2.0 and 4.0 are visible
  // From node 0: only arc to node 2 (weight 2.0) is visible
  // From node 2: only arc to node 3 (weight 4.0) is visible
  // Node 3 has arc to node 4 (weight 5.0 - odd, filtered out)
  EXPECT_LE(count, 5);
  EXPECT_TRUE(visited.count(0) > 0);
  EXPECT_TRUE(visited.count(2) > 0);
}

// =============================================================================
// Linear Chain Tests
// =============================================================================

TEST(LinearChainTest, DFSLinearChain)
{
  TestGraph g;
  std::vector<TestGraph::Node *> nodes;

  // Create linear chain: 0 -- 1 -- 2 -- 3 -- 4
  for (int i = 0; i < 5; ++i)
    nodes.push_back(g.insert_node(i));

  for (int i = 0; i < 4; ++i)
    g.insert_arc(nodes[i], nodes[i + 1], static_cast<double>(i));

  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  std::vector<int> visit_order;
  auto op = [&visit_order](TestGraph::Node *node) {
    visit_order.push_back(node->get_info());
    return true;
  };

  dfs(nodes[0], op);

  EXPECT_EQ(visit_order.size(), 5);
  EXPECT_EQ(visit_order[0], 0); // Must start at 0
}

TEST(LinearChainTest, BFSLinearChain)
{
  TestGraph g;
  std::vector<TestGraph::Node *> nodes;

  for (int i = 0; i < 5; ++i)
    nodes.push_back(g.insert_node(i));

  for (int i = 0; i < 4; ++i)
    g.insert_arc(nodes[i], nodes[i + 1], static_cast<double>(i));

  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);

  std::vector<int> visit_order;
  auto op = [&visit_order](TestGraph::Node *node) {
    visit_order.push_back(node->get_info());
    return true;
  };

  bfs(nodes[0], op);

  // BFS on a linear chain visits in order
  EXPECT_EQ(visit_order.size(), 5);
  for (int i = 0; i < 5; ++i)
    EXPECT_EQ(visit_order[i], i);
}

// =============================================================================
// Complete Graph Tests
// =============================================================================

TEST(CompleteGraphTest, DFSCompleteGraph)
{
  TestGraph g;
  std::vector<TestGraph::Node *> nodes;

  // Create K4 (complete graph with 4 nodes)
  for (int i = 0; i < 4; ++i)
    nodes.push_back(g.insert_node(i));

  for (int i = 0; i < 4; ++i)
    for (int j = i + 1; j < 4; ++j)
      g.insert_arc(nodes[i], nodes[j], static_cast<double>(i * 10 + j));

  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  std::set<int> visited;
  auto op = [&visited](TestGraph::Node *node) {
    visited.insert(node->get_info());
    return true;
  };

  size_t count = dfs(nodes[0], op);

  EXPECT_EQ(count, 4);
  EXPECT_EQ(visited.size(), 4);
}

// =============================================================================
// Stress Tests
// =============================================================================

TEST(StressTest, LargeGraphDFS)
{
  TestGraph g;
  std::vector<TestGraph::Node *> nodes;

  const int N = 1000;

  // Create a chain of 1000 nodes
  for (int i = 0; i < N; ++i)
    nodes.push_back(g.insert_node(i));

  for (int i = 0; i < N - 1; ++i)
    g.insert_arc(nodes[i], nodes[i + 1], 1.0);

  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);

  int count = 0;
  auto op = [&count](TestGraph::Node *) {
    ++count;
    return true;
  };

  size_t result = dfs(nodes[0], op);

  EXPECT_EQ(result, N);
  EXPECT_EQ(count, N);
}

TEST(StressTest, LargeGraphBFS)
{
  TestGraph g;
  std::vector<TestGraph::Node *> nodes;

  const int N = 1000;

  // Create a star graph (central node connected to all others)
  for (int i = 0; i < N; ++i)
    nodes.push_back(g.insert_node(i));

  for (int i = 1; i < N; ++i)
    g.insert_arc(nodes[0], nodes[i], 1.0);

  using Itor = Node_Arc_Iterator<TestGraph>;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);

  int count = 0;
  auto op = [&count](TestGraph::Node *) {
    ++count;
    return true;
  };

  size_t result = bfs(nodes[0], op);

  EXPECT_EQ(result, N);
  EXPECT_EQ(count, N);
}

// =============================================================================
// Self-Loop Regression Tests
// =============================================================================
//
// The initial frontier-seeding loop in operator()(start, op), exec(), and
// operator()(start, node_op, arc_op) used to unconditionally overwrite the
// target node's state to Processing. For a self-loop at the start node
// (tgt == start), this clobbered start's already-Processed state, causing
// it to be re-discovered and visited a second time — and, depending on
// queue ordering, could prevent other reachable nodes from being visited
// at all.

TEST(SelfLoopTest, SingleOpVisitsStartOnce)
{
  TestGraph g;
  auto *a = g.insert_node(1);
  auto *b = g.insert_node(2);
  g.insert_arc(a, a, 0.0);  // self-loop at the start node
  g.insert_arc(a, b, 1.0);

  using Itor = Node_Arc_Iterator<TestGraph>;
  std::vector<int> bfs_seen;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);
  size_t bfs_count = bfs(a, [&](TestGraph::Node *n) {
    bfs_seen.push_back(n->get_info());
    return true;
  });
  EXPECT_EQ(bfs_count, 2u);
  EXPECT_EQ(bfs_seen, (std::vector<int>{1, 2}));

  std::vector<int> dfs_seen;
  Graph_Traverse_DFS<TestGraph, Itor> dfs(g);
  size_t dfs_count = dfs(a, [&](TestGraph::Node *n) {
    dfs_seen.push_back(n->get_info());
    return true;
  });
  EXPECT_EQ(dfs_count, 2u);
  EXPECT_EQ(dfs_seen, (std::vector<int>{1, 2}));
}

TEST(SelfLoopTest, ExecVisitsStartOnce)
{
  TestGraph g;
  auto *a = g.insert_node(1);
  auto *b = g.insert_node(2);
  g.insert_arc(a, a, 0.0);
  g.insert_arc(a, b, 1.0);

  using Itor = Node_Arc_Iterator<TestGraph>;
  std::vector<int> seen;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);
  size_t count = bfs.exec(a, [&](TestGraph::Node *n, TestGraph::Arc *) {
    seen.push_back(n->get_info());
    return true;
  });
  EXPECT_EQ(count, 2u);
  EXPECT_EQ(seen, (std::vector<int>{1, 2}));
}

TEST(SelfLoopTest, DualOpVisitsStartOnceAndSkipsSelfLoopArc)
{
  TestGraph g;
  auto *a = g.insert_node(1);
  auto *b = g.insert_node(2);
  g.insert_arc(a, a, 0.0);
  g.insert_arc(a, b, 1.0);

  using Itor = Node_Arc_Iterator<TestGraph>;
  std::vector<int> node_seen;
  int arc_count = 0;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);
  auto node_op = [&](TestGraph::Node *n) {
    node_seen.push_back(n->get_info());
    return true;
  };
  auto arc_op = [&](TestGraph::Arc *) {
    ++arc_count;
    return true;
  };
  auto [node_count, total_arc_count] = bfs(a, node_op, arc_op);

  EXPECT_EQ(node_count, 2u);
  EXPECT_EQ(node_seen, (std::vector<int>{1, 2}));
  // Only the real arc to b is reported; the self-loop arc leads to an
  // already-Processed node and is skipped, matching the main loop's own
  // "don't re-report arcs into already-visited nodes" behavior.
  EXPECT_EQ(total_arc_count, 1u);
  EXPECT_EQ(arc_count, 1);
}

TEST(SelfLoopTest, MidTraversalSelfLoopDoesNotBlockDiscovery)
{
  // A self-loop on a node discovered mid-traversal was already handled
  // correctly by the main loop's own guard; kept here for symmetry with
  // the start-node cases above.
  TestGraph g;
  auto *a = g.insert_node(1);
  auto *b = g.insert_node(2);
  auto *c = g.insert_node(3);
  g.insert_arc(a, b, 1.0);
  g.insert_arc(b, b, 0.0);  // self-loop at a non-start node
  g.insert_arc(b, c, 1.0);

  using Itor = Node_Arc_Iterator<TestGraph>;
  std::vector<int> seen;
  Graph_Traverse_BFS<TestGraph, Itor> bfs(g);
  size_t count = bfs(a, [&](TestGraph::Node *n) {
    seen.push_back(n->get_info());
    return true;
  });
  EXPECT_EQ(count, 3u);
  EXPECT_EQ(seen, (std::vector<int>{1, 2, 3}));
}

// =============================================================================
// The order of the visits, on every small graph
// =============================================================================

namespace
{
  using graph_harness::Spec;

  // A stack and a queue that graph-traverse.H does not list, which take
  // the way that is right for any frontier: a node is marked when it is
  // visited
  template <typename T>
  class Unlisted_Stack
  {
    Array<T> items;

  public:
    void put(const T & item) { items.append(item); }
    T get() { return items.remove_last(); }
    [[nodiscard]] bool is_empty() const noexcept { return items.is_empty(); }
  };

  template <typename T>
  class Unlisted_Queue
  {
    Array<T> items;
    size_t head = 0;

  public:
    void put(const T & item) { items.append(item); }
    T get() { return items(head++); }
    [[nodiscard]] bool is_empty() const noexcept { return head == items.size(); }
  };

  // The arcs of a spec that a traversal sees, those that the mask does
  // not hide, from the node where it stands
  struct Links
  {
    const Spec & s;
    bool directed;
    unsigned long hidden;

    // Whether the traversal, standing on u, sees the arc i lead to v
    [[nodiscard]] bool joins(int i, int u, int v) const
    {
      const auto & a = s.arcs[size_t(i)];
      return graph_filters::shown(hidden, i) and
             ((a[0] == u and a[1] == v) or (not directed and a[0] == v and a[1] == u));
    }

    [[nodiscard]] bool linked(int u, int v) const
    {
      for (int i = 0; i < int(s.num_arcs()); ++i)
        if (joins(i, u, v))
          return true;
      return false;
    }

    // Whether u leads to a node that the traversal has not visited
    [[nodiscard]] bool leads_out(int u, const Array<bool> & visited) const
    {
      for (int v = 0; v < s.n; ++v)
        if (not visited(size_t(v)) and linked(u, v))
          return true;
      return false;
    }
  };

  /* Why events, the visits of the operation of nodes and arcs, a node as
     its number and an arc as -1 minus its number, do not give after each
     visit of a node u the arcs that the traversal sees from u to a node
     not yet visited, each once, with a stack or with a queue, which has
     found some of those nodes already; empty if they do. For example,
     with the arcs 0→1, 0→2 and 1→2, a queue gives 0, the arcs 0 and 1, 1,
     the arc 2, and 2: the arc 2 leads to a node that the queue found */
  std::string why_not_the_arcs(const Links & l, const Array<int> & events)
  {
    Array<bool> visited(size_t(l.s.n), false);
    size_t k = 0;
    while (k < events.size())
      {
        if (events(k) < 0)
          return "arc " + std::to_string(-1 - events(k)) + " comes before any visit";
        const int u = events(k++);
        visited(size_t(u)) = true;
        Array<bool> want(l.s.num_arcs(), false);
        for (int i = 0; i < int(l.s.num_arcs()); ++i)
          for (int v = 0; v < l.s.n; ++v)
            if (not visited(size_t(v)) and l.joins(i, u, v))
              want(size_t(i)) = true;
        for (; k < events.size() and events(k) < 0; ++k)
          {
            const int i = -1 - events(k);
            if (not want(size_t(i)))
              return "after node " + std::to_string(u) + ", arc " + std::to_string(i) +
                     " does not lead from it to a node not visited, or comes again";
            want(size_t(i)) = false;
          }
        for (int i = 0; i < int(l.s.num_arcs()); ++i)
          if (want(size_t(i)))
            return "after node " + std::to_string(u) + ", arc " + std::to_string(i) +
                   " is missing";
      }
    return "";
  }

  /* Why order is not one in which a search from order(0) visits the
     nodes that it reaches, depth-first if lifo and breadth-first if not,
     with arcs(k) the arc that reached order(k), or -1 if it is not
     known; empty if it is. A depth-first search goes on from the
     deepest node of its path that leads to a node not yet visited, and
     a breadth-first one from the first node visited that does, so that
     the node that comes next is one that the node from which it goes on
     leads to. For example, with the arcs 0→1, 0→2, 0→3 and 3→1, after 0
     and 3 a depth-first search goes on from 3, and visits 1 */
  std::string why_not_an_order(const Links & l, const Array<int> & order,
                               const Array<int> & arcs, bool lifo)
  {
    Array<bool> visited(size_t(l.s.n), false);
    Array<int> open; // the path, or the nodes by their visits
    size_t head = 0;
    for (size_t k = 0; k < order.size(); ++k)
      {
        const int v = order(k);
        const std::string at = "visit " + std::to_string(k) + " (node " + std::to_string(v) + ")";
        if (visited(size_t(v)))
          return at + " visits a node again";
        if (k > 0)
          {
            if (lifo)
              while (not open.is_empty() and not l.leads_out(open.get_last(), visited))
                (void) open.remove_last();
            else
              while (head < open.size() and not l.leads_out(open(head), visited))
                ++head;
            if (lifo ? open.is_empty() : head == open.size())
              return at + ": no visited node leads to a node not visited";
            const int u = lifo ? open.get_last() : open(head);
            if (not l.linked(u, v))
              return at + ": the search goes on from " + std::to_string(u) +
                     ", which does not lead to it";
            if (arcs(k) >= 0 and not l.joins(arcs(k), u, v))
              return at + ": its arc " + std::to_string(arcs(k)) + " does not come from " +
                     std::to_string(u);
          }
        visited(size_t(v)) = true;
        open.append(v);
      }
    for (size_t k = 0; k < order.size(); ++k)
      if (l.leads_out(order(k), visited))
        return "node " + std::to_string(order(k)) + " leads to a node not visited";
    return "";
  }

  // As an array
  Array<int> unknown_arcs(size_t n) { return Array<int>(n, -1); }

  /* How many nodes wait for their visit marked GT_Processing at each
     visit of order: none if the frontier leaves a node unmarked until
     it visits it, and else those that an arc of a node visited before
     finds; the arcs of the node of the visit go in after it */
  Array<size_t> waiting_marks(const Links & l, const Array<int> & order, bool marks_found)
  {
    Array<size_t> marks(order.size(), 0);
    if (not marks_found)
      return marks;
    for (size_t k = 0; k < order.size(); ++k)
      for (int v = 0; v < l.s.n; ++v)
        {
          bool visited = false, found = false;
          for (size_t j = 0; j <= k; ++j)
            visited = visited or order(j) == v;
          for (size_t j = 0; j < k; ++j)
            found = found or l.linked(order(j), v);
          if (found and not visited)
            ++marks(k);
        }
    return marks;
  }

  /* Checks, from each node of s, that every overload of a traversal with
     frontier Q, and its generator, visit in an order of a search
     depth-first if lifo and breadth-first if not, with the arc that
     reached each node, that they count what they visit, that the nodes
     waiting for their visit are marked GT_Processing only if marks_found,
     as a filter or an operation can read, and that an operation that
     stops at the k-th visit, for each k, stops there, after the same
     visits */
  template <class GT, template <typename> class Q>
  void check_orders(graph_harness::Check & check, const Spec & s, unsigned long hidden,
                    bool lifo, bool marks_found)
  {
    using SA = graph_filters::Hide_Mask<GT>;
    using Itor = Node_Arc_Iterator<GT, SA>;
    graph_harness::Built<GT> b(s);
    const Links l{s, b.g.is_digraph(), hidden};
    const SA sa{hidden};
    Graph_Traverse<GT, Itor, Q, SA> t(b.g, sa);
    Graph_Traverse_Generator<GT, Itor, Q, SA> generator(b.g, sa);
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    for (int start = 0; start < s.n; ++start)
      {
        check.run();
        Node * p = b.nodes[size_t(start)];
        const std::string from = "from " + std::to_string(start) + ", ";
        auto processing = [&]
          {
            size_t marked = 0;
            for (int i = 0; i < s.n; ++i)
              marked += b.nodes[size_t(i)]->state() == GT_Processing ? 1 : 0;
            return marked;
          };
        auto expect_marks = [&] (const char * what, const Array<size_t> & marks,
                                 const Array<int> & order)
          {
            const Array<size_t> want = waiting_marks(l, order, marks_found);
            for (size_t k = 0; k < marks.size() and k < want.size(); ++k)
              if (marks(k) != want(k))
                {
                  check.fail(s, from + what + ": at visit " + std::to_string(k) + ", " +
                                std::to_string(marks(k)) + " nodes are marked GT_Processing, and not " +
                                std::to_string(want(k)));
                  return;
                }
          };
        auto expect = [&] (const char * what, size_t count, const Array<int> & order,
                           const Array<int> & arcs)
          {
            const std::string why = why_not_an_order(l, order, arcs, lifo);
            if (not why.empty())
              check.fail(s, from + what + ": " + why);
            else if (count != order.size())
              check.fail(s, from + what + " counts " + std::to_string(count) + " of " +
                            std::to_string(order.size()) + " visits");
          };

        Array<int> by_op;
        Array<size_t> op_marks;
        const size_t op_count = t(p, [&] (Node * q)
          {
            by_op.append(q->get_info());
            op_marks.append(processing());
            return true;
          });
        expect("op", op_count, by_op, unknown_arcs(by_op.size()));
        expect_marks("op", op_marks, by_op);

        Array<int> by_exec, exec_arcs;
        Array<size_t> exec_marks;
        const size_t exec_count = t.exec(p, [&] (Node * q, Arc * a)
          {
            by_exec.append(q->get_info());
            exec_arcs.append(a == nullptr ? -1 : a->get_info());
            exec_marks.append(processing());
            return true;
          });
        expect("exec", exec_count, by_exec, exec_arcs);
        expect_marks("exec", exec_marks, by_exec);
        for (size_t k = 0; k < exec_arcs.size(); ++k) // only the start has no arc
          if ((k == 0) != (exec_arcs(k) == -1))
            check.fail(s, from + "exec gives visit " + std::to_string(k) +
                          (k == 0 ? " an arc" : " no arc"));

        Array<int> by_both;
        Array<size_t> both_marks;
        const size_t both_count =
          std::get<0>(t(p, [&] (Node * q)
                          {
                            by_both.append(q->get_info());
                            both_marks.append(processing());
                            return true;
                          },
                        [] (Arc *) { return true; }));
        expect("op of nodes and arcs", both_count, by_both, unknown_arcs(by_both.size()));
        expect_marks("op of nodes and arcs", both_marks, by_both);
        
        // Stopping at the k-th arc: the same nodes and arcs, a node as its
        // number and an arc as -1 minus its number, as without stopping up to
        // it, and nothing after it
        Array<int> events;
        (void) t(p, [&] (Node * q) { events.append(q->get_info()); return true; },
                 [&] (Arc * a) { events.append(-1 - a->get_info()); return true; });
        const std::string why_arcs = why_not_the_arcs(l, events);
        if (not why_arcs.empty())
          check.fail(s, from + "the op of nodes and arcs: " + why_arcs);
        size_t arc_events = 0;
        for (int e : events)
          arc_events += e < 0 ? 1 : 0;
        for (size_t k = 1; k <= arc_events; ++k)
          {
            Array<int> seen;
            size_t calls = 0;
            const auto [nodes, arcs] =
              t(p, [&] (Node * q) { seen.append(q->get_info()); return true; },
                [&] (Arc * a) { seen.append(-1 - a->get_info()); return ++calls < k; });
            size_t want_nodes = 0, upto = 0;
            for (size_t found = 0; upto < events.size() and found < k; ++upto)
              if (events(upto) < 0)
                ++found;
              else
                ++want_nodes;
            bool same = seen.size() == upto;
            for (size_t i = 0; same and i < upto; ++i)
              same = seen(i) == events(i);
            if (not same or nodes != want_nodes or arcs != k)
              check.fail(s, from + "the op of nodes and arcs stopping at arc " + std::to_string(k) +
                            " gives " + std::to_string(nodes) + " nodes and " + std::to_string(arcs) +
                            " arcs");
          }

        Array<int> by_generator;
        Array<size_t> generator_marks;
        for (Node * q : generator.traverse(p))
          {
            by_generator.append(q->get_info());
            generator_marks.append(processing());
          }
        expect_marks("generator", generator_marks, by_generator);
        expect("generator", by_generator.size(), by_generator,
               unknown_arcs(by_generator.size()));
        if (by_generator != by_op)
          check.fail(s, from + "the generator visits in another order");

        // Stopping at the k-th visit
        for (size_t k = 1; k <= by_op.size(); ++k)
          {
            const std::string at = from + "stopping at visit " + std::to_string(k) + ", ";
            auto same_prefix = [&] (const Array<int> & order, const Array<int> & whole)
              {
                for (size_t i = 0; i < order.size(); ++i)
                  if (order(i) != whole(i))
                    return false;
                return order.size() == k;
              };
            size_t calls = 0;
            Array<int> seen;
            const size_t c1 = t(p, [&] (Node * q) { seen.append(q->get_info()); return ++calls < k; });
            if (c1 != k or not same_prefix(seen, by_op))
              check.fail(s, at + "op counts " + std::to_string(c1));

            calls = 0;
            seen = Array<int>();
            const size_t c2 = t.exec(p, [&] (Node * q, Arc *) { seen.append(q->get_info()); return ++calls < k; });
            if (c2 != k or not same_prefix(seen, by_exec))
              check.fail(s, at + "exec counts " + std::to_string(c2));

            calls = 0;
            seen = Array<int>();
            const size_t c3 = std::get<0>(t(p, [&] (Node * q) { seen.append(q->get_info()); return ++calls < k; },
                                             [] (Arc *) { return true; }));
            if (c3 != k or not same_prefix(seen, by_both))
              check.fail(s, at + "the op of nodes and arcs counts " + std::to_string(c3));
          }
      }
  }

  // Every simple graph of up to max_nodes nodes, and every multigraph of
  // the harness's domain of 3 nodes and 3 arcs, unmasked and with the arc
  // 1 hidden, for the stacks and the queues that can be a frontier and for
  // a stack and a queue that graph-traverse.H does not list
  template <class GT>
  void check_every_small_graph(int max_nodes)
  {
    const bool directed = GT().is_digraph();
    graph_harness::Check check("the order of the visits");
    auto each = [&] (const Spec & s, unsigned long hidden)
      {
        check_orders<GT, ArrayStack>(check, s, hidden, true, false);
        check_orders<GT, DynListStack>(check, s, hidden, true, false);
        check_orders<GT, Unlisted_Stack>(check, s, hidden, true, false);
        check_orders<GT, DynListQueue>(check, s, hidden, false, true);
        check_orders<GT, ArrayQueue>(check, s, hidden, false, true);
        check_orders<GT, FixedQueue>(check, s, hidden, false, true);
        check_orders<GT, Unlisted_Queue>(check, s, hidden, false, false);
      };
    const size_t simple = graph_harness::for_each_simple_graph(1, max_nodes, directed,
      [&] (const Spec & s) { each(s, 0); });
    const size_t multi = graph_harness::for_each_spec(graph_harness::domain(3, 3), directed,
      [&] (const Spec & s)
        {
          each(s, 0);
          each(s, 1UL << 1);
        });
    EXPECT_GT(simple + multi, 0U);
    check.expect();
  }
} // namespace

// A depth-first traversal, and one whose frontier is not given, keep their
// arcs in an ArrayStack, which takes memory only when it grows: with a
// DynListStack, which takes it for each arc, as the stack holds an arc for
// each arc to a node not yet visited, a traversal of 2000 nodes and 8000
// arcs took three times the instructions
TEST(GraphTraverseOrders, TheDepthFirstTraversalsKeepTheirArcsInAnArray)
{
  using GT = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  using Itor = Node_Arc_Iterator<GT>;
  static_assert(std::is_same_v<Graph_Traverse_DFS<GT, Itor>, Graph_Traverse<GT, Itor, ArrayStack>>);
  static_assert(std::is_same_v<Graph_Traverse<GT, Itor>, Graph_Traverse_DFS<GT, Itor>>);
  static_assert(std::is_same_v<Graph_Traverse_DFS_Generator<GT, Itor>,
                               Graph_Traverse_Generator<GT, Itor, ArrayStack>>);
  static_assert(std::is_same_v<Graph_Traverse_Generator<GT, Itor>,
                               Graph_Traverse_DFS_Generator<GT, Itor>>);
  static_assert(not graph_traverse_detail::marks_when_found<ArrayStack>);
}

// A FixedQueue holds an arc for each node that waits for its visit, 59 on a
// complete digraph of 60 nodes, whose 1711 arcs that lead at once to a node
// not yet visited do not fit in its 1024 items
TEST(GraphTraverseOrders, AFixedQueueHoldsAnArcForEachNodeOfACompleteDigraph)
{
  using GT = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  using Itor = Node_Arc_Iterator<GT>;
  constexpr int n = 60;
  GT g;
  Array<GT::Node *> nodes;
  for (int i = 0; i < n; ++i)
    nodes.append(g.insert_node(i));
  for (int i = 0; i < n; ++i)
    for (int j = 0; j < n; ++j)
      if (i != j)
        g.insert_arc(nodes(size_t(i)), nodes(size_t(j)), 1);

  Graph_Traverse<GT, Itor, FixedQueue> t(g);
  Array<int> by_op, by_exec, by_generator;
  EXPECT_EQ(t(nodes(0), [&] (GT::Node * p) { by_op.append(p->get_info()); return true; }), size_t(n));
  EXPECT_EQ(t.exec(nodes(0), [&] (GT::Node * p, GT::Arc *) { by_exec.append(p->get_info()); return true; }),
            size_t(n));
  Graph_Traverse_Generator<GT, Itor, FixedQueue> generator(g);
  for (GT::Node * p : generator.traverse(nodes(0)))
    by_generator.append(p->get_info());

  // The start and then its neighbors, in the order of its arcs
  Array<int> want;
  want.append(0);
  for (Itor it(nodes(0)); it.has_curr(); it.next_ne())
    want.append(it.get_tgt_node()->get_info());
  EXPECT_TRUE(by_op == want);
  EXPECT_TRUE(by_exec == want);
  EXPECT_TRUE(by_generator == want);
}

template <class GT>
class GraphTraverseOrders : public ::testing::Test {};

TYPED_TEST_SUITE(GraphTraverseOrders, graph_harness::All_Kinds);

// A depth-first traversal visited a node when the first arc that found it
// came out of the stack, and not from the deepest node that leads to it:
// with the arcs 0→1, 0→2, 0→3 and 3→1, it visited 0, 3, 2 and 1
TYPED_TEST(GraphTraverseOrders, EverySmallGraphIsVisitedInTheOrderOfItsSearch)
{
  check_every_small_graph<TypeParam>(TypeParam().is_digraph() ? 4 : 5);
}

TEST(GraphTraverseOrders, ADepthFirstTraversalGoesOnFromTheDeepestNode)
{
  using GT = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  Spec s;
  s.n = 4;
  s.arcs = {{0, 1}, {0, 2}, {0, 3}, {3, 1}};
  graph_harness::Check check("the arcs 0→1, 0→2, 0→3 and 3→1");
  check_orders<GT, ArrayStack>(check, s, 0, true, false);
  check_orders<GT, DynListStack>(check, s, 0, true, false);
  check.expect();

  graph_harness::Built<GT> b(s);
  using Itor = Node_Arc_Iterator<GT>;
  Graph_Traverse_DFS<GT, Itor> dfs(b.g);
  Array<int> order;
  dfs(b.nodes[0], [&] (GT::Node * p) { order.append(p->get_info()); return true; });
  ASSERT_EQ(order.size(), 4U);
  for (size_t k = 1; k < order.size(); ++k)
    if (order(k) == 3)
      {
        ASSERT_LT(k + 1, order.size());
        EXPECT_EQ(order(k + 1), 1) << "after 3 it visits " << order(k + 1);
      }
}

// =============================================================================
// Main
// =============================================================================

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
