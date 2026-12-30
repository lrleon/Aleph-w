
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
 * @file astar_test.cc
 * @brief Tests for A* shortest path algorithm.
 *
 * Tests cover:
 * - Basic correctness on simple graphs
 * - Comparison with Dijkstra to verify optimality
 * - Different heuristics (zero, euclidean, manhattan)
 * - Grid-based pathfinding
 * - Edge cases: no path, same start/end, single node
 */

#include <gtest/gtest.h>
#include <tpl_graph.H>
#include <AStar.H>
#include <Dijkstra.H>
#include <tpl_graph_utils.H>
#include <random>
#include <bit>
#include <cmath>
#include <limits>
#include <type_traits>
#include <tpl_array.H>
#include <functional>
#include <stdexcept>
#include <vector>

using namespace Aleph;

// ==================== Heap Type Tags ====================

struct BinHeapTag
{
  template <class G, class D, class A>
  using Heap = ArcHeap<G, D, A>;
};

struct FibHeapTag
{
  template <class G, class D, class A>
  using Heap = ArcFibonacciHeap<G, D, A>;
};

// ==================== Type definitions ====================

// Simple weighted graph
struct SimpleNode : public Graph_Node<int>
{
  using Graph_Node<int>::Graph_Node;
};

struct SimpleArc : public Graph_Arc<double>
{
  using Graph_Arc<double>::Graph_Arc;
};

using SimpleGraph = List_Graph<SimpleNode, SimpleArc>;

// Grid-based node with coordinates
struct GridNode : public Graph_Node<int>
{
  int x = 0;
  int y = 0;

  GridNode() = default;
  GridNode(int id) : Graph_Node<int>(id), x(0), y(0) {}
  GridNode(int id, int _x, int _y) : Graph_Node<int>(id), x(_x), y(_y) {}
};

struct GridArc : public Graph_Arc<double>
{
  using Graph_Arc<double>::Graph_Arc;
};

using GridGraph = List_Graph<GridNode, GridArc>;

// Distance accessor for double weights
struct DoubleDistance
{
  using Distance_Type = double;

  Distance_Type operator()(SimpleGraph::Arc* arc) const
  {
    return arc->get_info();
  }

  Distance_Type operator()(GridGraph::Arc* arc) const
  {
    return arc->get_info();
  }

  static void set_zero(SimpleGraph::Arc* arc)
  {
    arc->get_info() = 0.0;
  }
};

// Euclidean heuristic for GridGraph
struct GridEuclideanHeuristic
{
  using Distance_Type = double;

  Distance_Type operator()(GridGraph::Node* from, GridGraph::Node* to) const
  {
    double dx = from->x - to->x;
    double dy = from->y - to->y;
    return std::sqrt(dx*dx + dy*dy);
  }
};

// Manhattan heuristic for GridGraph
struct GridManhattanHeuristic
{
  using Distance_Type = double;

  Distance_Type operator()(GridGraph::Node* from, GridGraph::Node* to) const
  {
    return std::abs(from->x - to->x) + std::abs(from->y - to->y);
  }
};

// ==================== Test Fixtures ====================

class AStarBasicTest : public ::testing::Test
{
protected:
  SimpleGraph g;
  std::vector<SimpleGraph::Node*> nodes;

  void SetUp() override
  {
    // Create a simple graph:
    //       1
    //   0 ----> 1
    //   |       |
    // 4 |       | 2
    //   v       v
    //   3 ----> 2
    //       1
    for (int i = 0; i < 4; ++i)
      nodes.push_back(g.insert_node(i));

    g.insert_arc(nodes[0], nodes[1], 1.0);
    g.insert_arc(nodes[1], nodes[2], 2.0);
    g.insert_arc(nodes[0], nodes[3], 4.0);
    g.insert_arc(nodes[3], nodes[2], 1.0);
  }
};

class AStarGridTest : public ::testing::Test
{
protected:
  GridGraph g;
  std::vector<GridGraph::Node*> nodes;
  static constexpr int GRID_SIZE = 5;

  void SetUp() override
  {
    // Create a 5x5 grid graph
    nodes.resize(GRID_SIZE * GRID_SIZE);

    for (int y = 0; y < GRID_SIZE; ++y)
      for (int x = 0; x < GRID_SIZE; ++x)
        {
          int idx = y * GRID_SIZE + x;
          GridNode node(idx, x, y);  // Stack-allocated, no leak
          nodes[idx] = g.insert_node(node.get_info());
          nodes[idx]->x = x;
          nodes[idx]->y = y;
        }

    // Connect adjacent cells (4-connected grid)
    for (int y = 0; y < GRID_SIZE; ++y)
      for (int x = 0; x < GRID_SIZE; ++x)
        {
          int idx = y * GRID_SIZE + x;

          // Right neighbor
          if (x + 1 < GRID_SIZE)
            {
              int right = y * GRID_SIZE + (x + 1);
              g.insert_arc(nodes[idx], nodes[right], 1.0);
              g.insert_arc(nodes[right], nodes[idx], 1.0);
            }

          // Down neighbor
          if (y + 1 < GRID_SIZE)
            {
              int down = (y + 1) * GRID_SIZE + x;
              g.insert_arc(nodes[idx], nodes[down], 1.0);
              g.insert_arc(nodes[down], nodes[idx], 1.0);
            }
        }
  }

  GridGraph::Node* get_node(int x, int y)
  {
    return nodes[y * GRID_SIZE + x];
  }
};

// ==================== Tests ====================

// Test basic path finding with zero heuristic (should match Dijkstra)
TEST_F(AStarBasicTest, ZeroHeuristicMatchesDijkstra)
{
  Path<SimpleGraph> astar_path(g);
  Path<SimpleGraph> dijkstra_path(g);

  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;
  Dijkstra_Min_Paths<SimpleGraph, DoubleDistance> dijkstra;

  auto astar_cost = astar.find_path(g, nodes[0], nodes[2], astar_path);
  auto dijkstra_cost = dijkstra.find_min_path(g, nodes[0], nodes[2], dijkstra_path);

  EXPECT_DOUBLE_EQ(astar_cost, dijkstra_cost);
  EXPECT_EQ(astar_path.size(), dijkstra_path.size());
}

// Test finding shortest path
TEST_F(AStarBasicTest, FindsShortestPath)
{
  Path<SimpleGraph> path(g);
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  auto cost = astar.find_path(g, nodes[0], nodes[2], path);

  // Shortest path: 0 -> 1 -> 2 with cost 3
  EXPECT_DOUBLE_EQ(cost, 3.0);
  EXPECT_EQ(path.size(), 3);
}

// Test paint_path version
TEST_F(AStarBasicTest, PaintPathWorks)
{
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  bool found = astar.paint_path(g, nodes[0], nodes[2]);
  EXPECT_TRUE(found);
  EXPECT_TRUE(astar.is_painted());

  Path<SimpleGraph> path(g);
  auto cost = astar.get_min_path(nodes[2], path);
  EXPECT_DOUBLE_EQ(cost, 3.0);
}

// Test compute_path (tree building version)
TEST_F(AStarBasicTest, ComputePathBuildsTree)
{
  SimpleGraph tree;
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  auto end_tree_node = astar.compute_path(g, nodes[0], nodes[2], tree);

  EXPECT_NE(end_tree_node, nullptr);
  EXPECT_GE(tree.get_num_nodes(), 2u);
}

// Test no path exists
TEST_F(AStarBasicTest, NoPathReturnsMax)
{
  // Add isolated node
  auto isolated = g.insert_node(99);

  Path<SimpleGraph> path(g);
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  auto cost = astar.find_path(g, nodes[0], isolated, path);

  EXPECT_EQ(cost, std::numeric_limits<double>::max());
  EXPECT_TRUE(path.is_empty());
}

// Test start equals end
TEST_F(AStarBasicTest, StartEqualsEnd)
{
  Path<SimpleGraph> path(g);
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  // When start == end, paint_path should find it immediately
  bool found = astar.paint_path(g, nodes[0], nodes[0]);
  EXPECT_TRUE(found);
}

// Test grid with Euclidean heuristic
TEST_F(AStarGridTest, EuclideanHeuristicFindsShortest)
{
  Path<GridGraph> path(g);
  AStar_Min_Path<GridGraph, DoubleDistance, GridEuclideanHeuristic> astar;

  auto start = get_node(0, 0);
  auto end = get_node(GRID_SIZE-1, GRID_SIZE-1);

  auto cost = astar.find_path(g, start, end, path);

  // Manhattan distance in 4-connected grid
  double expected = (GRID_SIZE-1) + (GRID_SIZE-1);
  EXPECT_DOUBLE_EQ(cost, expected);
}

// Test grid with Manhattan heuristic
TEST_F(AStarGridTest, ManhattanHeuristicFindsShortest)
{
  Path<GridGraph> path(g);
  AStar_Min_Path<GridGraph, DoubleDistance, GridManhattanHeuristic> astar;

  auto start = get_node(0, 0);
  auto end = get_node(GRID_SIZE-1, GRID_SIZE-1);

  auto cost = astar.find_path(g, start, end, path);

  double expected = (GRID_SIZE-1) + (GRID_SIZE-1);
  EXPECT_DOUBLE_EQ(cost, expected);
}

// Test that A* with good heuristic explores fewer nodes than Dijkstra
TEST_F(AStarGridTest, GoodHeuristicReducesExploration)
{
  // This is a qualitative test - A* should find the path
  Path<GridGraph> path(g);
  AStar_Min_Path<GridGraph, DoubleDistance, GridManhattanHeuristic> astar;

  auto start = get_node(0, 0);
  auto end = get_node(4, 4);

  auto cost = astar.find_path(g, start, end, path);

  EXPECT_FALSE(path.is_empty());
  EXPECT_EQ(cost, 8.0); // Manhattan distance in grid
}

// Test operator() interface
TEST_F(AStarBasicTest, OperatorInterface)
{
  Path<SimpleGraph> path(g);
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  auto cost = astar(g, nodes[0], nodes[2], path);

  EXPECT_DOUBLE_EQ(cost, 3.0);
}

// Test single node graph
TEST(AStarEdgeCases, SingleNodeGraph)
{
  SimpleGraph g;
  auto node = g.insert_node(0);

  Path<SimpleGraph> path(g);
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  bool found = astar.paint_path(g, node, node);
  EXPECT_TRUE(found);
}

// Test null parameters throw
TEST(AStarEdgeCases, NullParametersThrow)
{
  SimpleGraph g;
  auto node = g.insert_node(0);

  Path<SimpleGraph> path(g);
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  EXPECT_THROW(astar.find_path(g, nullptr, node, path), std::domain_error);
  EXPECT_THROW(astar.find_path(g, node, nullptr, path), std::domain_error);
}

// Test empty graph throws
TEST(AStarEdgeCases, EmptyGraphThrows)
{
  SimpleGraph empty_g;
  SimpleGraph g;
  auto node = g.insert_node(0);

  Path<SimpleGraph> path(empty_g);
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  EXPECT_THROW(astar.find_path(empty_g, node, node, path), std::domain_error);
}

// Test comparison: A* vs Dijkstra on random graph
TEST(AStarComparison, RandomGraphMatchesDijkstra)
{
  SimpleGraph g;
  std::vector<SimpleGraph::Node*> nodes;
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> weight_dist(0.1, 10.0);

  // Create 20 nodes
  for (int i = 0; i < 20; ++i)
    nodes.push_back(g.insert_node(i));

  // Create random edges
  for (size_t i = 0; i < nodes.size(); ++i)
    for (size_t j = i + 1; j < nodes.size(); ++j)
      if (rng() % 3 == 0)
        {
          double w = weight_dist(rng);
          g.insert_arc(nodes[i], nodes[j], w);
          g.insert_arc(nodes[j], nodes[i], w);
        }

  // Compare paths for multiple pairs
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;
  Dijkstra_Min_Paths<SimpleGraph, DoubleDistance> dijkstra;

  for (int i = 0; i < 5; ++i)
    {
      auto start = nodes[rng() % nodes.size()];
      auto end = nodes[rng() % nodes.size()];

      if (start == end)
        continue;

      Path<SimpleGraph> astar_path(g);
      Path<SimpleGraph> dijkstra_path(g);

      auto astar_cost = astar.find_path(g, start, end, astar_path);
      auto dijkstra_cost = dijkstra.find_min_path(g, start, end, dijkstra_path);

      // Costs should match (both should be optimal)
      EXPECT_NEAR(astar_cost, dijkstra_cost, 1e-9)
        << "Mismatch for start=" << start->get_info()
        << " end=" << end->get_info();
    }
}

// ==================== Tests for New Dijkstra-Compatible Methods ====================

class AStarDijkstraModeTest : public ::testing::Test
{
protected:
  SimpleGraph g;
  std::vector<SimpleGraph::Node*> nodes;

  void SetUp() override
  {
    // Create a larger graph for testing complete tree
    //     1        2
    // 0 ----> 1 ----> 2
    //  \      |       ^
    //   \5    |3      |1
    //    \    v       |
    //     --> 3 ------+
    for (int i = 0; i < 4; ++i)
      nodes.push_back(g.insert_node(i));

    g.insert_arc(nodes[0], nodes[1], 1.0);
    g.insert_arc(nodes[1], nodes[2], 2.0);
    g.insert_arc(nodes[0], nodes[3], 5.0);
    g.insert_arc(nodes[1], nodes[3], 3.0);
    g.insert_arc(nodes[3], nodes[2], 1.0);
  }
};

// Test compute_min_paths_tree (Dijkstra mode - complete tree)
TEST_F(AStarDijkstraModeTest, ComputeMinPathsTreeBuildsCompleteTree)
{
  SimpleGraph tree;
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  auto root = astar.compute_min_paths_tree(g, nodes[0], tree);

  ASSERT_NE(root, nullptr);
  // Tree should have all reachable nodes
  EXPECT_EQ(tree.get_num_nodes(), g.get_num_nodes());
  // Tree should have n-1 arcs for n nodes (spanning tree)
  EXPECT_EQ(tree.get_num_arcs(), g.get_num_nodes() - 1);
}

// Test paint_min_paths_tree (Dijkstra mode - complete)
TEST_F(AStarDijkstraModeTest, PaintMinPathsTreePaintsAll)
{
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  astar.paint_min_paths_tree(g, nodes[0]);

  EXPECT_TRUE(astar.is_painted());
  EXPECT_TRUE(astar.has_computation());
  EXPECT_EQ(astar.get_start_node(), nodes[0]);

  // All nodes should be reachable
  for (auto node : nodes)
    {
      Path<SimpleGraph> path(g);
      auto dist = astar.get_min_path(node, path);
      EXPECT_LT(dist, std::numeric_limits<double>::max());
    }
}

// Test find_min_path (Dijkstra mode - no heuristic)
TEST_F(AStarDijkstraModeTest, FindMinPathMatchesDijkstra)
{
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;
  Dijkstra_Min_Paths<SimpleGraph, DoubleDistance> dijkstra;

  Path<SimpleGraph> astar_path(g);
  Path<SimpleGraph> dijkstra_path(g);

  auto astar_cost = astar.find_min_path(g, nodes[0], nodes[2], astar_path);
  auto dijkstra_cost = dijkstra.find_min_path(g, nodes[0], nodes[2], dijkstra_path);

  EXPECT_DOUBLE_EQ(astar_cost, dijkstra_cost);
  EXPECT_EQ(astar_path.size(), dijkstra_path.size());
}

// Test compute_partial_min_paths_tree (without heuristic)
TEST_F(AStarDijkstraModeTest, ComputePartialMinPathsTree)
{
  SimpleGraph tree;
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  astar.compute_partial_min_paths_tree(g, nodes[0], nodes[2], tree);

  // Tree should contain at least the path nodes
  EXPECT_GE(tree.get_num_nodes(), 2u);
  // But may not contain all nodes (partial)
  EXPECT_LE(tree.get_num_nodes(), g.get_num_nodes());
}

// Test paint_partial_min_paths_tree (without heuristic)
TEST_F(AStarDijkstraModeTest, PaintPartialMinPathsTree)
{
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  bool found = astar.paint_partial_min_paths_tree(g, nodes[0], nodes[2]);

  EXPECT_TRUE(found);
  EXPECT_TRUE(astar.is_painted());

  // Can extract path
  Path<SimpleGraph> path(g);
  auto cost = astar.get_min_path(nodes[2], path);
  EXPECT_EQ(cost, 3.0); // 0->1->2
}

// Test get_distance after painting
TEST_F(AStarDijkstraModeTest, GetDistanceAfterPainting)
{
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  astar.paint_min_paths_tree(g, nodes[0]);

  // Distance to node 0 (start) should be 0
  EXPECT_DOUBLE_EQ(astar.get_distance(nodes[0]), 0.0);

  // Distance to node 1 should be 1
  EXPECT_DOUBLE_EQ(astar.get_distance(nodes[1]), 1.0);

  // Distance to node 2 should be 3 (0->1->2)
  EXPECT_DOUBLE_EQ(astar.get_distance(nodes[2]), 3.0);

  // Distance to node 3 should be 4 (0->1->3)
  EXPECT_DOUBLE_EQ(astar.get_distance(nodes[3]), 4.0);
}

// Test copy_painted_min_paths_tree
TEST_F(AStarDijkstraModeTest, CopyPaintedMinPathsTree)
{
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  astar.paint_min_paths_tree(g, nodes[0]);

  SimpleGraph tree;
  auto total_dist = astar.copy_painted_min_paths_tree(g, tree);
  (void)total_dist;  // May be 0 depending on Paint_Filt implementation

  // Tree should have all nodes
  EXPECT_EQ(tree.get_num_nodes(), g.get_num_nodes());
  // Tree should have n-1 arcs
  EXPECT_EQ(tree.get_num_arcs(), g.get_num_nodes() - 1);
}

// Test operator() for Dijkstra mode (tree version)
TEST_F(AStarDijkstraModeTest, OperatorTreeVersion)
{
  SimpleGraph tree;
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  astar(g, nodes[0], tree);

  EXPECT_EQ(tree.get_num_nodes(), g.get_num_nodes());
}

// Test get_distance throws if not painted
TEST(AStarErrorCases, GetDistanceThrowsIfNotPainted)
{
  SimpleGraph g;
  auto node = g.insert_node(0);

  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  EXPECT_THROW(astar.get_distance(node), std::domain_error);
}

// Test copy_painted throws if not painted
TEST(AStarErrorCases, CopyPaintedThrowsIfNotPainted)
{
  SimpleGraph g;
  g.insert_node(0);

  SimpleGraph tree;
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  EXPECT_THROW(astar.copy_painted_min_paths_tree(g, tree), std::domain_error);
}

// Compare A* Dijkstra mode trees with actual Dijkstra trees
TEST_F(AStarDijkstraModeTest, TreesMatchDijkstra)
{
  SimpleGraph astar_tree, dijkstra_tree;

  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;
  Dijkstra_Min_Paths<SimpleGraph, DoubleDistance> dijkstra;

  astar.compute_min_paths_tree(g, nodes[0], astar_tree);
  dijkstra.compute_min_paths_tree(g, nodes[0], dijkstra_tree);

  // Same number of nodes and arcs
  EXPECT_EQ(astar_tree.get_num_nodes(), dijkstra_tree.get_num_nodes());
  EXPECT_EQ(astar_tree.get_num_arcs(), dijkstra_tree.get_num_arcs());
}

// Test disconnected graph
TEST(AStarDijkstraMode, DisconnectedGraph)
{
  SimpleGraph g;
  auto n0 = g.insert_node(0);
  auto n1 = g.insert_node(1);
  (void)g.insert_node(2);  // n2 is intentionally disconnected

  g.insert_arc(n0, n1, 1.0);

  SimpleGraph tree;
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  astar.compute_min_paths_tree(g, n0, tree);

  // Tree should only contain connected component
  EXPECT_EQ(tree.get_num_nodes(), 2u);
}

// Test state getters
TEST_F(AStarDijkstraModeTest, StateGetters)
{
  AStar_Min_Path<SimpleGraph, DoubleDistance> astar;

  // Before computation
  EXPECT_FALSE(astar.has_computation());
  EXPECT_FALSE(astar.is_painted());
  EXPECT_EQ(astar.get_start_node(), nullptr);
  EXPECT_EQ(astar.get_graph(), nullptr);

  astar.paint_min_paths_tree(g, nodes[0]);

  // After computation
  EXPECT_TRUE(astar.has_computation());
  EXPECT_TRUE(astar.is_painted());
  EXPECT_EQ(astar.get_start_node(), nodes[0]);
  EXPECT_EQ(astar.get_graph(), &g);
}

// ==================== Typed Tests for Both Heap Types ====================

template <typename HeapTag>
class AStarHeapTest : public ::testing::Test
{
protected:
  SimpleGraph g;
  std::vector<SimpleGraph::Node*> nodes;

  void SetUp() override
  {
    for (int i = 0; i < 5; ++i)
      nodes.push_back(g.insert_node(i));

    // Create graph: 0 -> 1 -> 2 -> 3 -> 4
    //                \---------^
    g.insert_arc(nodes[0], nodes[1], 1.0);
    g.insert_arc(nodes[1], nodes[2], 2.0);
    g.insert_arc(nodes[2], nodes[3], 3.0);
    g.insert_arc(nodes[3], nodes[4], 4.0);
    g.insert_arc(nodes[0], nodes[2], 10.0);  // Long path
  }
};

using HeapTypes = ::testing::Types<BinHeapTag, FibHeapTag>;
TYPED_TEST_SUITE(AStarHeapTest, HeapTypes);

// Test A* with both heap types - find_path (with heuristic)
TYPED_TEST(AStarHeapTest, FindPathWithHeuristic)
{
  using AStar = AStar_Min_Path<SimpleGraph, DoubleDistance,
                               Zero_Heuristic<SimpleGraph, DoubleDistance>,
                               Node_Arc_Iterator, Dft_Show_Arc<SimpleGraph>,
                               TypeParam::template Heap>;
  AStar astar;
  Path<SimpleGraph> path(this->g);

  auto cost = astar.find_path(this->g, this->nodes[0], this->nodes[4], path);

  EXPECT_EQ(cost, 10.0);  // 1+2+3+4
  EXPECT_FALSE(path.is_empty());
}

// Test A* with both heap types - compute_min_paths_tree (Dijkstra mode)
TYPED_TEST(AStarHeapTest, ComputeMinPathsTree)
{
  using AStar = AStar_Min_Path<SimpleGraph, DoubleDistance,
                               Zero_Heuristic<SimpleGraph, DoubleDistance>,
                               Node_Arc_Iterator, Dft_Show_Arc<SimpleGraph>,
                               TypeParam::template Heap>;
  AStar astar;
  SimpleGraph tree;

  auto root = astar.compute_min_paths_tree(this->g, this->nodes[0], tree);

  EXPECT_NE(root, nullptr);
  EXPECT_EQ(tree.get_num_nodes(), 5u);
  EXPECT_EQ(tree.get_num_arcs(), 4u);
}

// Test A* with both heap types - paint and get_distance
TYPED_TEST(AStarHeapTest, PaintAndGetDistance)
{
  using AStar = AStar_Min_Path<SimpleGraph, DoubleDistance,
                               Zero_Heuristic<SimpleGraph, DoubleDistance>,
                               Node_Arc_Iterator, Dft_Show_Arc<SimpleGraph>,
                               TypeParam::template Heap>;
  AStar astar;

  astar.paint_min_paths_tree(this->g, this->nodes[0]);

  EXPECT_EQ(astar.get_distance(this->nodes[0]), 0.0);
  EXPECT_EQ(astar.get_distance(this->nodes[1]), 1.0);
  EXPECT_EQ(astar.get_distance(this->nodes[2]), 3.0);  // 1+2
  EXPECT_EQ(astar.get_distance(this->nodes[3]), 6.0);  // 1+2+3
  EXPECT_EQ(astar.get_distance(this->nodes[4]), 10.0); // 1+2+3+4
}

// Test A* vs Dijkstra with both heap types
TYPED_TEST(AStarHeapTest, MatchesDijkstra)
{
  using AStar = AStar_Min_Path<SimpleGraph, DoubleDistance,
                               Zero_Heuristic<SimpleGraph, DoubleDistance>,
                               Node_Arc_Iterator, Dft_Show_Arc<SimpleGraph>,
                               TypeParam::template Heap>;
  using Dijkstra = Dijkstra_Min_Paths<SimpleGraph, DoubleDistance,
                                      Node_Arc_Iterator, Dft_Show_Arc<SimpleGraph>,
                                      TypeParam::template Heap>;

  AStar astar;
  Dijkstra dijkstra;

  Path<SimpleGraph> astar_path(this->g);
  Path<SimpleGraph> dijkstra_path(this->g);

  auto astar_cost = astar.find_min_path(this->g, this->nodes[0], this->nodes[4], astar_path);
  auto dijkstra_cost = dijkstra.find_min_path(this->g, this->nodes[0], this->nodes[4], dijkstra_path);

  EXPECT_DOUBLE_EQ(astar_cost, dijkstra_cost);
  EXPECT_EQ(astar_path.size(), dijkstra_path.size());
}

// ==================== Additional Edge Case Tests ====================

// Test with self-loop (arc from node to itself)
TEST(AStarEdgeCaseTest, SelfLoop)
{
  SimpleGraph g;
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);

  g.insert_arc(n1, n2, 5.0);
  g.insert_arc(n2, n2, 1.0);  // Self-loop

  using AStar = AStar_Min_Path<SimpleGraph, DoubleDistance>;
  AStar astar;
  Path<SimpleGraph> path(g);

  auto cost = astar.find_min_path(g, n1, n2, path);

  EXPECT_DOUBLE_EQ(cost, 5.0);
  EXPECT_EQ(path.size(), 2u);
}

// Test with multiple arcs between same nodes
TEST(AStarEdgeCaseTest, MultipleArcsBetweenNodes)
{
  SimpleGraph g;
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);

  g.insert_arc(n1, n2, 10.0);
  g.insert_arc(n1, n2, 5.0);   // Better path
  g.insert_arc(n1, n2, 15.0);

  using AStar = AStar_Min_Path<SimpleGraph, DoubleDistance>;
  AStar astar;
  Path<SimpleGraph> path(g);

  auto cost = astar.find_min_path(g, n1, n2, path);

  EXPECT_DOUBLE_EQ(cost, 5.0);  // Should find shortest
}

// Test with all arcs having same weight
TEST(AStarEdgeCaseTest, UniformWeights)
{
  SimpleGraph g;
  std::vector<SimpleGraph::Node*> nodes;

  for (int i = 0; i < 4; ++i)
    nodes.push_back(g.insert_node(i));

  // Create square graph with all edges weight 1.0
  g.insert_arc(nodes[0], nodes[1], 1.0);
  g.insert_arc(nodes[1], nodes[2], 1.0);
  g.insert_arc(nodes[2], nodes[3], 1.0);
  g.insert_arc(nodes[0], nodes[3], 1.0);

  using AStar = AStar_Min_Path<SimpleGraph, DoubleDistance>;
  AStar astar;
  Path<SimpleGraph> path(g);

  auto cost = astar.find_min_path(g, nodes[0], nodes[3], path);

  EXPECT_DOUBLE_EQ(cost, 1.0);  // Direct path
  EXPECT_EQ(path.size(), 2u);
}

// Test with very large weights (close to overflow)
TEST(AStarEdgeCaseTest, LargeWeights)
{
  SimpleGraph g;
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);

  double large = 1e100;
  g.insert_arc(n1, n2, large);
  g.insert_arc(n2, n3, large);

  using AStar = AStar_Min_Path<SimpleGraph, DoubleDistance>;
  AStar astar;
  Path<SimpleGraph> path(g);

  auto cost = astar.find_min_path(g, n1, n3, path);

  EXPECT_GT(cost, large);  // Should handle large values
  EXPECT_FALSE(path.is_empty());
}

// Test reusability: multiple searches on same object
TEST(AStarEdgeCaseTest, Reusability)
{
  SimpleGraph g;
  std::vector<SimpleGraph::Node*> nodes;

  for (int i = 0; i < 5; ++i)
    nodes.push_back(g.insert_node(i));

  g.insert_arc(nodes[0], nodes[1], 1.0);
  g.insert_arc(nodes[1], nodes[2], 2.0);
  g.insert_arc(nodes[2], nodes[3], 3.0);
  g.insert_arc(nodes[3], nodes[4], 4.0);

  using AStar = AStar_Min_Path<SimpleGraph, DoubleDistance>;
  AStar astar;  // Single instance

  // First search
  {
    Path<SimpleGraph> path1(g);
    auto cost1 = astar.find_min_path(g, nodes[0], nodes[2], path1);
    EXPECT_DOUBLE_EQ(cost1, 3.0);
  }

  // Second search (should reset state correctly)
  {
    Path<SimpleGraph> path2(g);
    auto cost2 = astar.find_min_path(g, nodes[1], nodes[4], path2);
    EXPECT_DOUBLE_EQ(cost2, 9.0);
  }

  // Third search with different graph structure
  {
    Path<SimpleGraph> path3(g);
    auto cost3 = astar.find_min_path(g, nodes[0], nodes[4], path3);
    EXPECT_DOUBLE_EQ(cost3, 10.0);
  }
}

// Test with zero-weight arcs
TEST(AStarEdgeCaseTest, ZeroWeightArcs)
{
  SimpleGraph g;
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);

  g.insert_arc(n1, n2, 0.0);  // Zero weight
  g.insert_arc(n2, n3, 5.0);

  using AStar = AStar_Min_Path<SimpleGraph, DoubleDistance>;
  AStar astar;
  Path<SimpleGraph> path(g);

  auto cost = astar.find_min_path(g, n1, n3, path);

  EXPECT_DOUBLE_EQ(cost, 5.0);
  EXPECT_EQ(path.size(), 3u);
}

// Test with inadmissible heuristic (should still find a path, but may be suboptimal)
TEST(AStarEdgeCaseTest, InadmissibleHeuristic)
{
  GridGraph g;
  auto n1 = g.insert_node(1);
  n1->x = 0; n1->y = 0;

  auto n2 = g.insert_node(2);
  n2->x = 1; n2->y = 0;

  auto n3 = g.insert_node(3);
  n3->x = 2; n3->y = 0;

  g.insert_arc(n1, n2, 1.0);
  g.insert_arc(n2, n3, 1.0);
  g.insert_arc(n1, n3, 10.0);  // Suboptimal direct path

  // Inadmissible heuristic that overestimates
  struct BadHeuristic
  {
    using Distance_Type = double;
    Distance_Type operator()(GridGraph::Node* from, GridGraph::Node* to) const
    {
      double dx = from->x - to->x;
      double dy = from->y - to->y;
      return 100.0 * std::sqrt(dx*dx + dy*dy);  // Massively overestimate
    }
  };

  using AStar = AStar_Min_Path<GridGraph, DoubleDistance, BadHeuristic>;
  AStar astar;
  Path<GridGraph> path(g);

  auto cost = astar.find_path(g, n1, n3, path);

  // With inadmissible heuristic, may get suboptimal result
  // But should still find SOME path
  EXPECT_GT(cost, 0.0);
  EXPECT_FALSE(path.is_empty());
}

// ==================== Distance policies and exceptions ====================

using IntGraph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;

// The policy of the report on 7.0.0: the weight of an arc times a factor.
struct Scaled_Distance
{
  using Distance_Type = int;

  int factor = 1;

  int operator()(IntGraph::Arc * a) const { return factor * a->get_info(); }
};

// Every method used a default-constructed distance instead of the one
// given to the constructor, so a factor of 3 was ignored.
TEST(AStarPolicyTest, UsesTheDistanceItWasGiven)
{
  IntGraph g;
  auto a = g.insert_node(0);
  auto b = g.insert_node(1);
  auto c = g.insert_node(2);
  g.insert_arc(a, b, 3);
  g.insert_arc(b, c, 4);
  g.insert_arc(a, c, 20);

  AStar_Min_Path<IntGraph, Scaled_Distance> astar(Scaled_Distance{3});
  Path<IntGraph> path(g);
  IntGraph tree;

  EXPECT_EQ(astar.find_path(g, a, c, path), 21);
  EXPECT_EQ(astar.find_min_path(g, a, c, path), 21);

  ASSERT_TRUE(astar.paint_partial_path(g, a, c));
  EXPECT_EQ(astar.get_min_path(c, path), 21);

  ASSERT_TRUE(astar.paint_partial_min_paths_tree(g, a, c));
  EXPECT_EQ(astar.get_min_path(c, path), 21);

  astar.paint_min_paths_tree(g, a);
  EXPECT_EQ(astar.get_distance(c), 21);
  IntGraph painted;
  EXPECT_EQ(astar.copy_painted_min_paths_tree(g, painted), 21);

  ASSERT_NE(astar.compute_partial_path(g, a, c, tree), nullptr);
  EXPECT_EQ(astar.get_min_path(tree, c, path), 21);

  astar.compute_min_paths_tree(g, a, tree);
  EXPECT_EQ(astar.get_min_path(tree, c, path), 21);

  astar.compute_partial_min_paths_tree(g, a, c, tree);
  EXPECT_EQ(astar.get_min_path(tree, c, path), 21);
}

using IntDigraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;

// A heuristic that reads h(v) from an array, by the info of v.
struct Array_Heuristic
{
  using Distance_Type = int;

  const int * h = nullptr;

  int operator()(IntDigraph::Node * from, IntDigraph::Node *) const
  {
    return h[from->get_info()];
  }
};

// A sum g + h beyond max() gave the arc the priority max(), the priority of
// s->a, whose g + h is max(): the heap could keep b->a, after which a->t did
// not fit, and the methods threw overflow_error, though s->a->t costs max().
// The heuristic is the distance to t, which does not overestimate.
TEST(AStarPolicyTest, FindsAPathOfMaxThroughAPriorityThatDoesNotFit)
{
  constexpr int M = std::numeric_limits<int>::max();
  IntDigraph g;
  auto s = g.insert_node(0);
  auto a = g.insert_node(1);
  auto b = g.insert_node(2);
  auto t = g.insert_node(3);
  g.insert_arc(s, b, 2);
  g.insert_arc(s, a, 1);
  g.insert_arc(b, a, 0);
  g.insert_arc(a, t, M - 1);
  const int h[] = {M, M - 1, M - 1, 0};

  AStar_Min_Path<IntDigraph, Dft_Dist<IntDigraph>, Array_Heuristic>
    astar(Dft_Dist<IntDigraph>(), Array_Heuristic{h});
  Path<IntDigraph> path(g);
  EXPECT_EQ(astar.find_path(g, s, t, path), M);
  EXPECT_EQ(path.size(), 3u);

  ASSERT_TRUE(astar.paint_partial_path(g, s, t));
  EXPECT_EQ(astar.get_min_path(t, path), M);

  IntDigraph tree;
  ASSERT_NE(astar.compute_partial_path(g, s, t, tree), nullptr);
  EXPECT_EQ(astar.get_min_path(tree, t, path), M);
}

// The weight of an arc times a factor, with no default constructor.
struct Factor_Only_Distance
{
  using Distance_Type = int;

  int factor;

  explicit Factor_Only_Distance(int f) noexcept : factor(f) {}

  int operator()(IntGraph::Arc * a) const { return factor * a->get_info(); }
};

// ArcHeap built its comparator by default, so such a distance did not
// compile with it.
TEST(AStarPolicyTest, TakesADistanceWithoutADefaultConstructor)
{
  IntGraph g;
  auto a = g.insert_node(0);
  auto b = g.insert_node(1);
  auto c = g.insert_node(2);
  g.insert_arc(a, b, 3);
  g.insert_arc(b, c, 4);
  g.insert_arc(a, c, 20);

  AStar_Min_Path<IntGraph, Factor_Only_Distance> astar(Factor_Only_Distance(3));
  Path<IntGraph> path(g);
  IntGraph tree;

  EXPECT_EQ(astar.find_path(g, a, c, path), 21);
  EXPECT_EQ(astar.find_min_path(g, a, c, path), 21);

  astar.paint_min_paths_tree(g, a);
  EXPECT_EQ(astar.get_distance(c), 21);
  IntGraph painted;
  EXPECT_EQ(astar.copy_painted_min_paths_tree(g, painted), 21);

  ASSERT_NE(astar.compute_partial_path(g, a, c, tree), nullptr);
  EXPECT_EQ(astar.get_min_path(tree, c, path), 21);

  astar.compute_min_paths_tree(g, a, tree);
  EXPECT_EQ(astar.get_min_path(tree, c, path), 21);
}

// Counts the calls of a distance or a heuristic and makes one of them throw.
struct Call_Failure
{
  long calls = 0;
  long fail_at = 0; // number of the call that throws; 0 for none

  void count()
  {
    if (++calls == fail_at)
      throw std::runtime_error("policy failed");
  }
};

struct Failing_Distance
{
  using Distance_Type = int;

  Call_Failure * failure = nullptr;

  int operator()(IntGraph::Arc * a) const
  {
    if (failure != nullptr)
      failure->count();
    return a->get_info();
  }
};

struct Failing_Heuristic
{
  using Distance_Type = int;

  Call_Failure * failure = nullptr;

  int operator()(IntGraph::Node *, IntGraph::Node *) const
  {
    if (failure != nullptr)
      failure->count();
    return 0;
  }
};

// The cookies were allocated at the start and freed at the end, but not
// when the algorithm threw: a distance or a heuristic that failed leaked
// them. Each call fails in turn; the same object, on the same graph, must
// then give the right costs. LeakSanitizer reports any cookie left.
TEST(AStarPolicyTest, DistanceOrHeuristicThatThrowsLeavesTheGraphReusable)
{
  // a 3 x 4 grid with weights from 1 to 9
  IntGraph g;
  std::vector<IntGraph::Node *> n;
  for (int i = 0; i < 12; ++i)
    n.push_back(g.insert_node(i));
  for (int r = 0; r < 3; ++r)
    for (int c = 0; c < 4; ++c)
      {
        const int i = 4 * r + c;
        if (c < 3)
          g.insert_arc(n[i], n[i + 1], 1 + (7 * i) % 9);
        if (r < 2)
          g.insert_arc(n[i], n[i + 4], 1 + (5 * i + 3) % 9);
      }

  const auto start = n[0];
  const auto end = n[11];
  Dijkstra_Min_Paths<IntGraph> dijkstra;
  Path<IntGraph> expected_path(g);
  const int expected = dijkstra.find_min_path(g, start, end, expected_path);
  ASSERT_GT(expected, 0);

  Call_Failure distance_failure;
  Call_Failure heuristic_failure;
  AStar_Min_Path<IntGraph, Failing_Distance, Failing_Heuristic>
    astar(Failing_Distance{&distance_failure},
          Failing_Heuristic{&heuristic_failure});
  IntGraph tree;

  const std::vector<std::function<void()>> methods = {
    [&] {
      Path<IntGraph> path(g);
      EXPECT_EQ(astar.find_path(g, start, end, path), expected);
    },
    [&] {
      ASSERT_NE(astar.compute_partial_path(g, start, end, tree), nullptr);
      Path<IntGraph> path(g);
      EXPECT_EQ(astar.get_min_path(tree, end, path), expected);
    },
    [&] {
      Path<IntGraph> path(g);
      EXPECT_EQ(astar.find_min_path(g, start, end, path), expected);
    },
    [&] {
      astar.paint_min_paths_tree(g, start);
      EXPECT_EQ(astar.get_distance(end), expected);
    },
    [&] {
      astar.compute_min_paths_tree(g, start, tree);
      Path<IntGraph> path(g);
      EXPECT_EQ(astar.get_min_path(tree, end, path), expected);
    },
    [&] {
      astar.compute_partial_min_paths_tree(g, start, end, tree);
      Path<IntGraph> path(g);
      EXPECT_EQ(astar.get_min_path(tree, end, path), expected);
    }
  };

  for (auto * failure : {&heuristic_failure, &distance_failure})
    for (size_t m = 0; m < methods.size(); ++m)
      {
        distance_failure = heuristic_failure = Call_Failure();
        methods[m]();
        const long calls = failure->calls;
        if (failure == &distance_failure)
          ASSERT_GT(calls, 0) << "method " << m;

        for (long k = 1; k <= calls; ++k)
          {
            distance_failure = heuristic_failure = Call_Failure();
            failure->fail_at = k;
            EXPECT_THROW(methods[m](), std::runtime_error)
              << "method " << m << ", call " << k;

            failure->fail_at = 0;
            methods[m]();
          }
      }
}

// ==================== Heuristics of coordinates ====================

namespace
{
  // A point of the plane whose coordinates are of type C
  template <class C>
  struct Plane_Point
  {
    C x;
    C y;
  };

  // A graph whose nodes are points of type C and whose arcs have distances of type D
  template <class C, class D>
  using Plane_Graph = List_Graph<Graph_Node<Plane_Point<C>>, Graph_Arc<D>>;

  // The heuristic H between (ax, ay) and (bx, by), and between (bx, by)
  // and (ax, ay), checked to be want
  template <template <class, class> class H, class C, class D>
  void expect_heuristic(C ax, C ay, C bx, C by, D want)
  {
    using G = Plane_Graph<C, D>;
    G g;
    auto a = g.insert_node(Plane_Point<C>{ax, ay});
    auto b = g.insert_node(Plane_Point<C>{bx, by});
    H<G, Dft_Dist<G>> h;
    if constexpr (std::is_floating_point_v<D>)
      {
        EXPECT_DOUBLE_EQ(double(h(a, b)), double(want));
        EXPECT_DOUBLE_EQ(double(h(b, a)), double(want));
      }
    else
      {
        EXPECT_EQ(h(a, b), want);
        EXPECT_EQ(h(b, a), want);
      }
  }
}

// The euclidean heuristic squared int coordinates in their type: two
// points in metres 46.341 km apart overflowed int
TEST(AStarHeuristicsTest, EuclideanOfCoordinatesThatSquaredLeaveTheirType)
{
  expect_heuristic<Euclidean_Heuristic, int, int>(0, 0, 3, 4, 5);
  expect_heuristic<Euclidean_Heuristic, int, int>(0, 0, 46340, 0, 46340); // its square fits
  expect_heuristic<Euclidean_Heuristic, int, int>(0, 0, 46341, 0, 46341); // it does not
  expect_heuristic<Euclidean_Heuristic, int, int>(0, 0, 0, 46341, 46341);
  expect_heuristic<Euclidean_Heuristic, int, int>(0, 0, 30000, 40000, 50000); // their sum does not
  expect_heuristic<Euclidean_Heuristic, int, int>(600000, 1000000, 630000, 1040000, 50000);
  expect_heuristic<Euclidean_Heuristic, int, int>(-1000000000, 0, 1000000000, 0, 2000000000);
  // a difference that does not fit in int
  expect_heuristic<Euclidean_Heuristic, int, double>(std::numeric_limits<int>::min(), 0,
                                                     std::numeric_limits<int>::max(), 0,
                                                     4294967295.0);
  // a difference of short that squared does not fit in int
  expect_heuristic<Euclidean_Heuristic, short, int>(-30000, 0, 30000, 0, 60000);
  // an unsigned difference wraps around, and its square too
  expect_heuristic<Euclidean_Heuristic, unsigned, int>(0, 0, 70000, 0, 70000);
  expect_heuristic<Euclidean_Heuristic, unsigned, int>(0, 0, 3, 4, 5);
  // a square that does not fit in long long
  expect_heuristic<Euclidean_Heuristic, long long, double>(0, 0, 4000000000LL, 0, 4e9);
  expect_heuristic<Euclidean_Heuristic, double, double>(0, 0, 3, 4, 5);
  expect_heuristic<Euclidean_Heuristic, float, double>(0, 0, 3, 4, 5);
  expect_heuristic<Euclidean_Heuristic, double, double>(0.5, 0, 0.5, 1e9, 1e9);
}

// The Manhattan heuristic added up int differences in int, and did not
// take unsigned coordinates
TEST(AStarHeuristicsTest, ManhattanOfCoordinatesWhoseSumLeavesTheirType)
{
  expect_heuristic<Manhattan_Heuristic, int, int>(0, 0, 3, 4, 7);
  expect_heuristic<Manhattan_Heuristic, int, long long>(-1000000000, -1000000000,
                                                        1000000000, 1000000000, 4000000000LL);
  expect_heuristic<Manhattan_Heuristic, int, long long>(std::numeric_limits<int>::min(), 0,
                                                        std::numeric_limits<int>::max(), 0,
                                                        4294967295LL);
  expect_heuristic<Manhattan_Heuristic, short, int>(-30000, -30000, 30000, 30000, 120000);
  expect_heuristic<Manhattan_Heuristic, unsigned, int>(0, 0, 3, 4, 7);
  expect_heuristic<Manhattan_Heuristic, long long, long long>(0, 0, 3000000000LL, 4000000000LL,
                                                              7000000000LL);
  expect_heuristic<Manhattan_Heuristic, double, double>(0, 0, 3, 4, 7);
  expect_heuristic<Manhattan_Heuristic, float, double>(0, 0, 3, 4, 7);
}

#ifdef __SIZEOF_INT128__
// Cut down to 64 bits, the difference of two coordinates of __int128, an
// integer type with the extensions of GNU, was 0 if they were 2^64 apart
TEST(AStarHeuristicsTest, DifferencesOfWideCoordinatesAreBounded)
{
  __extension__ typedef __int128 Wide;
  __extension__ typedef unsigned __int128 Unsigned_Wide;
  constexpr unsigned long long largest = ~0ULL;
  auto gap = [] (const Wide a, const Wide b) { return astar_detail::coordinate_gap<Wide, Unsigned_Wide>(a, b); };
  const Wide two_64 = Wide(1) << 64;
  const Wide top = ((Wide(1) << 126) - 1) * 2 + 1, bottom = -top - 1;
  for (const Wide at : {Wide(0), Wide(-3), -two_64, two_64 / 2, bottom, top - 2 * two_64})
    {
      EXPECT_EQ(gap(at, at), 0u);
      EXPECT_EQ(gap(at, at + 7), 7u);
      EXPECT_EQ(gap(at + 7, at), 7u);
      EXPECT_EQ(gap(at, at + two_64 - 2), largest - 1);
      for (const Wide beyond : {two_64 - 1, two_64, two_64 + 1})
        {
          EXPECT_EQ(gap(at, at + beyond), largest);
          EXPECT_EQ(gap(at + beyond, at), largest);
        }
    }
  EXPECT_EQ(gap(bottom, top), largest);
  EXPECT_EQ(gap(top, bottom), largest);

// The build of the library has no extensions, and neither the mathematics
// nor the traits of the library of MSVC, which clang-cl uses, take them
#if not defined(__STRICT_ANSI__) and not defined(_MSC_VER)
  expect_heuristic<Euclidean_Heuristic, Wide, long long>(0, 0, 200000000, 20000, 200000000);
  expect_heuristic<Euclidean_Heuristic, Unsigned_Wide, long long>(0, 0, 3, 4, 5);
  expect_heuristic<Euclidean_Heuristic, Wide, long long>(0, 0, two_64, 4, LLONG_MAX);
  expect_heuristic<Manhattan_Heuristic, Wide, long long>(0, 0, -3, 4, 7);
  expect_heuristic<Manhattan_Heuristic, Unsigned_Wide, long long>(3, 0, 0, 4, 7);
  expect_heuristic<Manhattan_Heuristic, Wide, unsigned long long>(0, 0, two_64, 4, largest);
  expect_heuristic<Manhattan_Heuristic, Wide, double>(0, 0, two_64, 0, 0x1p64);
#endif
}
#endif

// Two integer coordinates are subtracted exactly: subtracted in double,
// two of long long near 2^60, where one double is 256 from the next,
// were 0 or 256 apart instead of 1 or 2; in their type, those of 64 bits
// at the bounds did not fit, and Manhattan of unsigned long long did not
// compile
TEST(AStarHeuristicsTest, IntegerCoordinatesSubtractExactly)
{
  constexpr long long far = 1LL << 60;
  for (const long long y : {0LL, far, -far})
    {
      expect_heuristic<Euclidean_Heuristic, long long, long long>(far + 126, y, far + 127, y, 1);
      expect_heuristic<Euclidean_Heuristic, long long, long long>(far + 127, y, far + 129, y, 2);
      expect_heuristic<Euclidean_Heuristic, long long, long long>(y, far + 126, y, far + 129, 3);
      expect_heuristic<Manhattan_Heuristic, long long, long long>(far + 126, y, far + 127, y, 1);
      expect_heuristic<Manhattan_Heuristic, long long, long long>(far + 127, y, far + 129, y, 2);
      expect_heuristic<Manhattan_Heuristic, long long, long long>(far + 126, far + 1, far + 129,
                                                                  far + 5, 7);
    }
  constexpr long long lowest = std::numeric_limits<long long>::min();
  constexpr long long largest = std::numeric_limits<long long>::max();
  constexpr unsigned long long ularge = std::numeric_limits<unsigned long long>::max();
  const double span = static_cast<double>(ularge);
  expect_heuristic<Euclidean_Heuristic, long long, double>(lowest, 0, largest, 0, span);
  expect_heuristic<Manhattan_Heuristic, long long, double>(lowest, lowest, largest, largest,
                                                           2 * span);
  expect_heuristic<Euclidean_Heuristic, unsigned long long, double>(0, 0, ularge, 0, span);
  expect_heuristic<Euclidean_Heuristic, unsigned long long, double>(0, 0, 3, 4, 5);
  expect_heuristic<Manhattan_Heuristic, unsigned long long, double>(0, 0, ularge, ularge, 2 * span);
  expect_heuristic<Manhattan_Heuristic, unsigned long long, long long>(5, 9, 2, 5, 7);
  expect_heuristic<Manhattan_Heuristic, unsigned, long long>(0, 0, std::numeric_limits<unsigned>::max(),
                                                             std::numeric_limits<unsigned>::max(),
                                                             2 * 4294967295LL);
  expect_heuristic<Manhattan_Heuristic, signed char, int>(-128, -128, 127, 127, 510);
  expect_heuristic<Euclidean_Heuristic, unsigned char, int>(255, 0, 0, 0, 255);
}

// A* with either heuristic, among points of long long near 2^60, takes
// the path of two arcs of distances 1 and 2, and not the arc of 4, which
// the heuristics in double, with a bound of 256 from the middle point,
// took
TEST(AStarHeuristicsTest, CoordinatesNearTwoToTheSixtyFindWhatDijkstraFinds)
{
  using G = Plane_Graph<long long, long long>;
  constexpr long long far = 1LL << 60;
  G g;
  auto s = g.insert_node(Plane_Point<long long>{far + 126, 0});
  auto m = g.insert_node(Plane_Point<long long>{far + 127, 0});
  auto t = g.insert_node(Plane_Point<long long>{far + 129, 0});
  g.insert_arc(s, m, 1);
  g.insert_arc(m, t, 2);
  g.insert_arc(s, t, 4);
  Path<G> by_euclid(g), by_manhattan(g);
  AStar_Min_Path<G, Dft_Dist<G>, Euclidean_Heuristic<G>> euclid;
  AStar_Min_Path<G, Dft_Dist<G>, Manhattan_Heuristic<G>> manhattan;
  EXPECT_EQ(euclid.find_path(g, s, t, by_euclid), 3);
  EXPECT_EQ(manhattan.find_path(g, s, t, by_manhattan), 3);
  EXPECT_EQ(by_euclid.size(), 3u);
  EXPECT_EQ(by_manhattan.size(), 3u);
}

// A* with the euclidean heuristic, among points of long long near 2^60,
// finds the path of least cost: a heuristic below the floor of the
// distance by 2^-50 of it, but exact along an axis, was 1024 above at b,
// on the axis of t, than at a, a step aside, and A* did not take a again
// once it reached it through the arc of 10
TEST(AStarHeuristicsTest, AStepAsideNearTwoToTheSixtyFindsWhatDijkstraFinds)
{
  using G = Plane_Graph<long long, long long>;
  constexpr long long far = 1LL << 60;
  G g;
  auto s = g.insert_node(Plane_Point<long long>{far, 2});
  auto a = g.insert_node(Plane_Point<long long>{far, 1});
  auto b = g.insert_node(Plane_Point<long long>{far, 0});
  auto t = g.insert_node(Plane_Point<long long>{0, 0});
  g.insert_arc(s, a, 10);
  g.insert_arc(s, b, 2);
  g.insert_arc(b, a, 1);
  g.insert_arc(a, t, far + 1);
  Path<G> by_euclid(g), by_dijkstra(g);
  AStar_Min_Path<G, Dft_Dist<G>, Euclidean_Heuristic<G>> euclid;
  Dijkstra_Min_Paths<G> dijkstra;
  EXPECT_EQ(dijkstra.find_min_path(g, s, t, by_dijkstra), far + 4);
  EXPECT_EQ(euclid.find_path(g, s, t, by_euclid), far + 4);
  EXPECT_EQ(by_euclid.size(), 4u);
}

// With an integer distance, the euclidean heuristic is the floor of the
// distance, exact, and the largest number of the type for a distance
// beyond it: in double, (268447629, 23171), (1800000000, 60000) and
// (200000000, 20000), whose squares fit, gave one more than the floor,
// and a distance of LLONG_MAX - 5 along an axis came out of the range of
// long long; below the floor by 2^-50 of the distance, (3e9, 4e9) gave
// 4999999999. The Manhattan one adds up the differences exactly, and
// rounds them once: two in float, 2^24 + 3 and 3, gave 16777224 for
// 16777222
TEST(AStarHeuristicsTest, IntegerDistancesAreTheFloorOfTheDistance)
{
  expect_heuristic<Euclidean_Heuristic, long long, long long>(0, 0, 268447629, 23171, 268447629);
  expect_heuristic<Euclidean_Heuristic, long long, long long>(0, 0, 200000000, 20000, 200000000);
  expect_heuristic<Euclidean_Heuristic, int, int>(0, 0, 1800000000, 60000, 1800000000);
  expect_heuristic<Euclidean_Heuristic, int, int>(-5, 7, 5, -17, 26);
  // a sum of squares that fits, whose double is 2^64, and one that does not
  expect_heuristic<Euclidean_Heuristic, long long, long long>(0, 0, 4294967048LL, 1459556,
                                                              4294967295LL);
  expect_heuristic<Euclidean_Heuristic, long long, long long>(0, 0, 4294967295LL, 4294967295LL,
                                                              6074000998LL);
  constexpr long long largest = std::numeric_limits<long long>::max();
  constexpr unsigned long long ularge = std::numeric_limits<unsigned long long>::max();
  expect_heuristic<Euclidean_Heuristic, long long, long long>(0, 0, largest - 5, 0, largest - 5);
  expect_heuristic<Euclidean_Heuristic, long long, long long>(0, 0, 0, largest - 5, largest - 5);
  expect_heuristic<Euclidean_Heuristic, unsigned long long, unsigned long long>(0, 0, ularge - 5, 0,
                                                                               ularge - 5);
  expect_heuristic<Euclidean_Heuristic, long long, int>(0, 0, 1LL << 31, 0,
                                                        std::numeric_limits<int>::max());
  expect_heuristic<Euclidean_Heuristic, long long, long long>(std::numeric_limits<long long>::min(),
                                                              0, largest, largest, largest);
  expect_heuristic<Euclidean_Heuristic, long long, long long>(0, 0, 1LL << 62, 1LL << 62,
                                                              6521908912666391106LL);
  // squares beyond 64 bits: the floor from 128 bits, which a double
  // misses by up to 1472 in these, until it is beyond the type
  constexpr unsigned long long two_32 = 1ULL << 32;
  const unsigned long long beyond[][3] = {
    {3000000000ULL, 4000000000ULL, 5000000000ULL},
    {two_32, 1, two_32},
    {two_32, two_32, 6074000999ULL},
    {two_32 + 1, two_32 - 1, 6074000999ULL},
    {1ULL << 60, 1, 1ULL << 60},
    {(1ULL << 62) + 12345, (1ULL << 40) + 777, 4611686018427531321ULL},
    {1ULL << 63, 1ULL << 63, 13043817825332782212ULL},
    {10000000000000000000ULL, 1000000000000000000ULL, 10049875621120890270ULL},
    {12345678901234567ULL, 9876543210987654321ULL, 9876550927033883200ULL},
    {ularge - 1, 1, ularge - 1},
    {ularge, 1, ularge},
    {ularge - 1, 6074001000ULL, ularge}, // beyond the type, though the sum fits in 128 bits
    {ularge, ularge, ularge},
  };
  for (const auto & [dx, dy, floor] : beyond)
    {
      expect_heuristic<Euclidean_Heuristic, unsigned long long, unsigned long long>(0, 0, dx, dy,
                                                                                   floor);
      expect_heuristic<Euclidean_Heuristic, unsigned long long, unsigned long long>(0, 0, dy, dx,
                                                                                   floor);
    }
  {
    // a double distance from the exact sum of the squares: from the sum
    // of their doubles, it was one unit of the last place below
    using G = Plane_Graph<long long, double>;
    G g;
    auto a = g.insert_node(Plane_Point<long long>{0, 0});
    auto b = g.insert_node(Plane_Point<long long>{3037000477LL, 1000157LL});
    const unsigned long long sum = 3037000477ULL * 3037000477ULL + 1000157ULL * 1000157ULL;
    EXPECT_EQ(Euclidean_Heuristic<G>()(a, b), std::sqrt(static_cast<double>(sum)));
  }

  expect_heuristic<Manhattan_Heuristic, int, float>(0, 0, (1 << 24) + 3, 3, 16777222.0f);
  expect_heuristic<Manhattan_Heuristic, long long, double>(0, 0, (1LL << 53) + 3, 3,
                                                           9007199254740998.0);
  expect_heuristic<Manhattan_Heuristic, long long, int>(0, 0, 1LL << 31, 1LL << 31,
                                                        std::numeric_limits<int>::max());
  expect_heuristic<Manhattan_Heuristic, long long, long long>(std::numeric_limits<long long>::min(),
                                                              std::numeric_limits<long long>::min(),
                                                              largest, largest, largest);
}

namespace
{
  // A point whose coordinates are volatile
  struct Volatile_Point
  {
    volatile int x;
    volatile int y;
  };

  // A distance that an int and a double make, explicitly
  struct Measure
  {
    double value = 0;
    Measure() = default;
    explicit Measure(int v) : value(v) {}
    explicit Measure(double v) : value(v) {}
  };
}

// Volatile integer coordinates and a distance of a class that an int and
// a double make did not compile: the differences went by reference, and
// a sum in unsigned long long chose neither constructor
TEST(AStarHeuristicsTest, VolatileCoordinatesAndClassDistancesCompile)
{
  using V = List_Graph<Graph_Node<Volatile_Point>, Graph_Arc<int>>;
  V v;
  auto a = v.insert_node(Volatile_Point{0, 0});
  auto b = v.insert_node(Volatile_Point{3, 4});
  EXPECT_EQ(Euclidean_Heuristic<V>()(a, b), 5);
  EXPECT_EQ(Manhattan_Heuristic<V>()(a, b), 7);

  using M = List_Graph<Graph_Node<Plane_Point<int>>, Graph_Arc<Measure>>;
  static_assert(ArcDistance<Dft_Dist<M>, M>);
  M m;
  auto p = m.insert_node(Plane_Point<int>{0, 0});
  auto q = m.insert_node(Plane_Point<int>{3, 4});
  EXPECT_DOUBLE_EQ(Euclidean_Heuristic<M>()(p, q).value, 5.0);
  EXPECT_DOUBLE_EQ(Manhattan_Heuristic<M>()(p, q).value, 7.0);
}

namespace
{
  // A coordinate whose difference, a double, only an lvalue takes
  struct Lvalue_Coordinate
  {
    double value;
    double operator-(const Lvalue_Coordinate & other) const & { return value - other.value; }
    double operator-(const Lvalue_Coordinate & other) && = delete;
  };

  // A coordinate of an enumeration without scope, whose difference is an int
  enum Plain_Enum_Coordinate : int { };
}

// Coordinates that are not integers are subtracted as they were, without
// a conversion to their type: one of a class whose difference only an
// lvalue takes, or is of another type, and one of an enumeration, whose
// difference is an int, did not compile
TEST(AStarHeuristicsTest, OtherCoordinatesSubtractAsTheyDid)
{
  using L = Lvalue_Coordinate;
  expect_heuristic<Euclidean_Heuristic, L, double>(L{0}, L{0}, L{3}, L{4}, 5);
  expect_heuristic<Manhattan_Heuristic, L, double>(L{0}, L{0}, L{3}, L{4}, 7);
  using P = Plain_Enum_Coordinate;
  expect_heuristic<Euclidean_Heuristic, P, int>(P(0), P(0), P(3), P(4), 5);
  expect_heuristic<Manhattan_Heuristic, P, int>(P(0), P(0), P(3), P(4), 7);
}

// With UTM coordinates in metres in int, A* with the euclidean heuristic
// gave a longer path than Dijkstra in a quarter of the graphs of 100 km
// of side
TEST(AStarHeuristicsTest, EuclideanOverUtmCoordinatesFindsWhatDijkstraFinds)
{
  using G = Plane_Graph<int, int>;
  constexpr int side = 100000;
  for (unsigned seed = 0; seed < 40; ++seed)
    {
      std::mt19937 rng(seed);
      std::uniform_int_distribution<int> coordinate(0, side);
      G g;
      Array<G::Node *> nodes;
      for (int i = 0; i < 60; ++i)
        nodes.append(g.insert_node(Plane_Point<int>{600000 + coordinate(rng),
                                                    1000000 + coordinate(rng)}));
      for (size_t i = 0; i < nodes.size(); ++i)
        for (size_t j = i + 1; j < nodes.size(); ++j)
          {
            const auto & p = nodes(i)->get_info();
            const auto & q = nodes(j)->get_info();
            const double d = std::hypot(double(p.x) - q.x, double(p.y) - q.y);
            if (d < side * 0.35 and rng() % 3 == 0)
              g.insert_arc(nodes(i), nodes(j), int(std::ceil(d)));
          }

      AStar_Min_Path<G, Dft_Dist<G>, Euclidean_Heuristic<G>> astar;
      Dijkstra_Min_Paths<G> dijkstra;
      for (size_t k = 1; k < nodes.size(); ++k)
        {
          Path<G> by_astar(g), by_dijkstra(g);
          const int astar_cost = astar.find_path(g, nodes(0), nodes(k), by_astar);
          const int dijkstra_cost = dijkstra.find_min_path(g, nodes(0), nodes(k), by_dijkstra);
          ASSERT_EQ(astar_cost, dijkstra_cost) << "seed " << seed << ", node " << k;
        }
    }
}

namespace
{
  // A point whose coordinates have two types
  template <class X, class Y>
  struct Mixed_Point
  {
    X x;
    Y y;
  };

  // The heuristic H between two points with coordinates of two types
  template <template <class, class> class H, class D, class X, class Y>
  D mixed_heuristic(const Mixed_Point<X, Y> & a, const Mixed_Point<X, Y> & b)
  {
    using G = List_Graph<Graph_Node<Mixed_Point<X, Y>>, Graph_Arc<D>>;
    G g;
    auto p = g.insert_node(a), q = g.insert_node(b);
    const D there = H<G, Dft_Dist<G>>()(p, q);
    EXPECT_EQ(there, (H<G, Dft_Dist<G>>()(q, p)));
    return there;
  }
}

// Floating coordinates whose differences or squares are beyond their type,
// or below its least number: float ones 1e20 apart were at an infinite
// distance, and 1e-30 apart, at none
TEST(AStarHeuristicsTest, FloatingCoordinatesThatSquaredLeaveTheirType)
{
  constexpr float most = std::numeric_limits<float>::max();
  expect_heuristic<Euclidean_Heuristic, float, double>(0, 0, 3, 4, 5);
  expect_heuristic<Euclidean_Heuristic, float, double>(0, 0, 0x1p70f, 0, 0x1p70);
  expect_heuristic<Euclidean_Heuristic, float, double>(0, 0, 3*0x1p70f, 4*0x1p70f, 5*0x1p70);
  expect_heuristic<Euclidean_Heuristic, float, double>(-most, 0, most, 0, 2*double(most));
  expect_heuristic<Euclidean_Heuristic, float, double>(0, 0, 3*0x1p-90f, 4*0x1p-90f, 5*0x1p-90);
  expect_heuristic<Euclidean_Heuristic, float, float>(0, 0, 3*0x1p70f, 4*0x1p70f, 5*0x1p70f);
  expect_heuristic<Euclidean_Heuristic, float, int>(0, 0, 3, 4, 5);
  expect_heuristic<Manhattan_Heuristic, float, double>(-most, -most, most, most, 4*double(most));
  expect_heuristic<Manhattan_Heuristic, float, double>(1.5, 2, -1.5, 4, 5);

  expect_heuristic<Euclidean_Heuristic, double, double>(0, 0, 3*0x1p600, 4*0x1p600, 5*0x1p600);
  expect_heuristic<Euclidean_Heuristic, double, double>(0, 0, 3*0x1p-600, 4*0x1p-600, 5*0x1p-600);
  expect_heuristic<Euclidean_Heuristic, double, double>(0, 0, 3*0x1p-537, 4*0x1p-537, 5*0x1p-537);
  expect_heuristic<Euclidean_Heuristic, double, double>(7, 7, 7, 7, 0);
  expect_heuristic<Euclidean_Heuristic, long double, long double>(0, 0, 3*0x1p600L, 4*0x1p600L, 5*0x1p600L);

  // Coordinates of an integer type beside one of a floating type
  constexpr int least = std::numeric_limits<int>::min(), top = std::numeric_limits<int>::max();
  EXPECT_EQ((mixed_heuristic<Euclidean_Heuristic, double>(Mixed_Point<int, float>{least, 0},
                                                          Mixed_Point<int, float>{top, 0})), 4294967295.0);
  EXPECT_EQ((mixed_heuristic<Manhattan_Heuristic, double>(Mixed_Point<double, int>{0.5, least},
                                                          Mixed_Point<double, int>{0, top})), 4294967295.5);
  EXPECT_EQ((mixed_heuristic<Euclidean_Heuristic, double>(Mixed_Point<bool, float>{true, 0},
                                                          Mixed_Point<bool, float>{false, 0})), 1.0);

  // Integers next to each other of which a double makes the same number
  constexpr long long far = (1LL << 62) + 1;
  EXPECT_EQ((mixed_heuristic<Euclidean_Heuristic, double>(Mixed_Point<long long, float>{far, 0},
                                                          Mixed_Point<long long, float>{far - 1, 0})), 1.0);
  EXPECT_EQ((mixed_heuristic<Manhattan_Heuristic, double>(Mixed_Point<float, long long>{2, -far},
                                                          Mixed_Point<float, long long>{0, 1 - far})), 3.0);
}

namespace
{
  // A distance of a user that is made of a float, and of no double
  struct Float_Only
  {
    float value = 0;
    constexpr Float_Only() noexcept = default;
    constexpr explicit Float_Only(const float x) noexcept : value(x) {}
    Float_Only(double) = delete;
  };

  struct Float_Only_Distance
  {
    using Distance_Type = Float_Only;
    template <class Arc> Float_Only operator () (Arc *) const { return Float_Only(1.0f); }
  };
}

// A type of the user that takes no double gets the distance in the type of
// the coordinates, as before
TEST(AStarHeuristicsTest, ADistanceOfTheUserThatTakesNoDouble)
{
  using G = Plane_Graph<float, float>;
  G g;
  auto a = g.insert_node(Plane_Point<float>{0, 0}), b = g.insert_node(Plane_Point<float>{3, -4});
  EXPECT_EQ((Euclidean_Heuristic<G, Float_Only_Distance>()(a, b).value), 5.0f);
  EXPECT_EQ((Manhattan_Heuristic<G, Float_Only_Distance>()(a, b).value), 7.0f);
}

// With integer weights the distance is the floor of the exact one: that of
// (200000000, 20000), just below 200000001, came out as this number. The
// oracle is the distance of the same coordinates in integers
TEST(AStarHeuristicsTest, TheFloorOfFloatingCoordinatesIsExact)
{
  expect_heuristic<Euclidean_Heuristic, float, int>(0, 0, 200000000, 20000, 200000000);
  expect_heuristic<Euclidean_Heuristic, double, int>(0, 0, 20000, 200000000, 200000000);
  expect_heuristic<Euclidean_Heuristic, double, int>(0, 0, 0.6, 0.7, 0);
  expect_heuristic<Euclidean_Heuristic, double, int>(0, 0, 0.6, 0.8, 1);
  expect_heuristic<Euclidean_Heuristic, double, int>(0, 0, 1e-200, 1e-200, 0);
  expect_heuristic<Euclidean_Heuristic, double, long long>(0, 0, 0x1p62, 0, 1LL << 62);

  using G = Plane_Graph<double, long long>;
  using I = Plane_Graph<long long, long long>;
  G g;
  I exact;
  auto a = g.insert_node(Plane_Point<double>{0, 0}), b = g.insert_node(Plane_Point<double>{0, 0});
  auto p = exact.insert_node(Plane_Point<long long>{0, 0}), q = exact.insert_node(Plane_Point<long long>{0, 0});
  std::mt19937_64 rng(20261229);
  for (int bits = 1; bits <= 61; ++bits) // from 54 on, not every number is a double
    for (int i = 0; i < 300; ++i)
      {
        const long long x = static_cast<long long>(double(rng() >> (64 - bits)));
        // a side for which x^2 + y^2 is next to a square, or any other
        const long long next = static_cast<long long>(std::sqrt(2.0 * double(x))) + static_cast<long long>(rng() % 3) - 1;
        const long long y = static_cast<long long>(double(i % 2 == 0 ? std::max(next, 0LL)
                                                                     : static_cast<long long>(rng() >> (64 - bits))));
        b->get_info() = {double(x), double(y)};
        q->get_info() = {x, y};
        ASSERT_EQ((Euclidean_Heuristic<G>()(a, b)), (Euclidean_Heuristic<I>()(p, q))) << x << ' ' << y;
        ASSERT_EQ((Manhattan_Heuristic<G>()(a, b)), x + y);
      }
}

// Sides with a fraction, in quarters: the floor is that of the distance of
// the sides by four, over four
TEST(AStarHeuristicsTest, TheFloorOfSidesWithAFractionIsExact)
{
  using G = Plane_Graph<double, long long>;
  G g;
  auto a = g.insert_node(Plane_Point<double>{0, 0}), b = g.insert_node(Plane_Point<double>{0, 0});
  auto expect_floor = [&] (const unsigned long long x, const unsigned long long y)
    {
      b->get_info() = {double(x)/4, double(y)/4};
      const auto four = astar_detail::integer_distance(x, y); // floor(d)/4 has the floor of d/4
      ASSERT_EQ((Euclidean_Heuristic<G>()(a, b)), static_cast<long long>(four/4)) << x << ' ' << y;
      ASSERT_EQ((Manhattan_Heuristic<G>()(a, b)), static_cast<long long>((x + y)/4)) << x << ' ' << y;
    };
  for (unsigned x = 0; x < 200; ++x)
    for (unsigned y = 0; y < 200; ++y)
      expect_floor(x, y);
  std::mt19937_64 rng(29122026);
  for (int bits = 8; bits <= 53; ++bits)
    for (int i = 0; i < 300; ++i)
      {
        const unsigned long long x = rng() >> (64 - bits);
        // a second side next to those for which the length is whole
        const unsigned long long whole = 4*(rng() >> (64 - bits)) + 4*x;
        const double other = std::sqrt((double(whole) - double(x))*(double(whole) + double(x)));
        expect_floor(x, other < 0x1p52 ? static_cast<unsigned long long>(other) + rng() % 2 : 1);
      }
}

// The same with sides of any size, from below 1 up to 2^64, in units of 2^-k:
// the floor of the distance of the sides in those units, over 2^k, has the
// floor of the distance. A side has at most the 53 bits of a double
TEST(AStarHeuristicsTest, TheFloorOfSidesOfAnySizeIsExact)
{
  using astar_detail::whole_length;
  auto as_in_a_double = [] (const unsigned long long n) { return n >> 53 == 0 ? n : n & ~0ULL << (std::bit_width(n) - 53); };
  std::mt19937_64 rng(29122026);
  size_t rounded = 0; // those for which the floor of the rounded length is another
  for (int k = 0; k < 64; ++k)
    for (int i = 0; i < 3000; ++i)
      {
        const auto x = as_in_a_double(rng() >> (rng() % 64));
        // a second side for which the length is next to a multiple of 2^k
        const double whole = std::ldexp(std::floor(std::ldexp(double(x), -k)) + 1 + double(rng() % 4), k);
        const double other = std::sqrt((whole - double(x))*(whole + double(x)));
        const auto y = as_in_a_double(i % 3 == 0 or not (other < 0x1p63) ? rng() >> (rng() % 64)
                                                                        : static_cast<unsigned long long>(other) + rng() % 2);
        const auto d = astar_detail::integer_distance(x, y);
        if (d == ~0ULL)
          continue; // it may be beyond
        const double dx = std::ldexp(double(x), -k), dy = std::ldexp(double(y), -k);
        ASSERT_EQ(whole_length(dx, dy), d >> k) << x << ' ' << y << ' ' << k;
        ASSERT_EQ(whole_length(dy, dx), d >> k) << x << ' ' << y << ' ' << k;
        ASSERT_EQ((whole_length<long double>(dx, dy)), d >> k) << x << ' ' << y << ' ' << k;
        rounded += std::floor(std::hypot(dx, dy)) != double(d >> k);
      }
  EXPECT_GT(rounded, 1000u);

  // A side below 1/2, of which the square has bits below 2^-128, or is zero
  for (const double least : {0x1p-1074, 0x1p-70, 0x1.8p-60, 0x1p-30})
    {
      const double before_1 = std::nextafter(1.0, 0.0);
      EXPECT_EQ(whole_length(before_1, least), 0u) << least;
      EXPECT_EQ(whole_length(least, least), 0u) << least;
      EXPECT_EQ(whole_length(1.5, least), 1u) << least;
    }
  // before_1^2 = 1 - 2^-52 + 2^-106: its rest up to 1 needs a side of 2^-26
  EXPECT_EQ(whole_length(std::nextafter(1.0, 0.0), 0x1p-26), 1u);
  EXPECT_EQ(whole_length(std::nextafter(1.0, 0.0), std::nextafter(0x1p-26, 0.0)), 0u);
  EXPECT_EQ(whole_length(0x1p64, 0.5), ~0ULL);
  EXPECT_EQ(whole_length(0.5, 0x1.fffffffffffffp63), 0xFFFFFFFFFFFFF800ULL);
}

// With coordinates beyond 2^53 a double has not all the floors: A* took
// v by the arc of 3, as the distances of u and v to t were 4 apart, and
// then not by the two of 1
TEST(AStarHeuristicsTest, FarNodesAreAsFarApartAsTheyAre)
{
  auto expect_the_way_by_u = [] <template <class, class> class H> (const Plane_Point<double> u,
                                                                    const Plane_Point<double> v,
                                                                    const long long last)
    {
      using G = Plane_Graph<double, long long>;
      G g;
      auto s = g.insert_node(u), un = g.insert_node(u), vn = g.insert_node(v);
      auto t = g.insert_node(Plane_Point<double>{0, 0});
      g.insert_arc(s, vn, 3);
      g.insert_arc(s, un, 1);
      g.insert_arc(un, vn, 1);
      g.insert_arc(vn, t, last);
      Path<G> path(g);
      EXPECT_EQ((AStar_Min_Path<G, Dft_Dist<G>, H<G, Dft_Dist<G>>>().find_path(g, s, t, path)), last + 2);
      EXPECT_EQ(path.size(), 4u);
    };
  constexpr long long far = 1LL << 54;
  expect_the_way_by_u.operator()<Manhattan_Heuristic>({double(far), 4}, {double(far), 3}, far + 3);
  expect_the_way_by_u.operator()<Euclidean_Heuristic>({double(far), 0x1p29 + 1}, {double(far), 0x1p29}, far + 8);
  // u with a fraction: y^2 is 25 x, so that both floors are x + 12
  constexpr double x = 0x1p56, y = 0x1.4p30;
  expect_the_way_by_u.operator()<Euclidean_Heuristic>({x, y + 0.5}, {x, y}, (1LL << 56) + 13);
}

// The same with the sum of the sides, which a double rounds up to a whole
// number: 2^30 and the float before 1
TEST(AStarHeuristicsTest, TheFloorOfASumOfFloatsIsExact)
{
  const float before_1 = std::nextafter(1.0f, 0.0f);
  expect_heuristic<Manhattan_Heuristic, float, int>(0, 0, 0x1p30f, before_1, 1 << 30);
  expect_heuristic<Manhattan_Heuristic, float, int>(0, 0, before_1, 0x1p30f, 1 << 30);
  expect_heuristic<Manhattan_Heuristic, float, int>(0, 0, 0x1p20f, before_1, 1 << 20);
  expect_heuristic<Manhattan_Heuristic, float, int>(0, 0, 0x1p30f, 1, (1 << 30) + 1);
  expect_heuristic<Manhattan_Heuristic, float, int>(0, 0, 0.5f, 0.5f, 1);
  expect_heuristic<Manhattan_Heuristic, float, int>(0, 0, 1.5f, 2.25f, 3);
  expect_heuristic<Manhattan_Heuristic, double, int>(0, 0, 1.5, 0x1.8p-53, 1); // it rounds up, to no whole number
}

// The distance of double coordinates is that of before, to the last bit,
// where the squares fit
TEST(AStarHeuristicsTest, DoubleCoordinatesThatFitGiveWhatTheyGave)
{
  std::mt19937_64 rng(20261229);
  std::uniform_real_distribution<double> where(-1e6, 1e6);
  using G = Plane_Graph<double, double>;
  G g;
  auto a = g.insert_node(Plane_Point<double>{0, 0}), b = g.insert_node(Plane_Point<double>{0, 0});
  for (int i = 0; i < 10000; ++i)
    {
      const double ax = where(rng), ay = where(rng), bx = where(rng), by = where(rng);
      a->get_info() = {ax, ay};
      b->get_info() = {bx, by};
      const double dx = ax - bx, dy = ay - by;
      EXPECT_EQ((Euclidean_Heuristic<G>()(a, b)), std::sqrt(dx*dx + dy*dy));
      EXPECT_EQ((Manhattan_Heuristic<G>()(a, b)), std::abs(dx) + std::abs(dy));
    }
}

// Points of float coordinates 1e20 apart: with the Euclidean distance, A*
// gave the arc of 3e20 and not the two of 1.1e20
TEST(AStarHeuristicsTest, FarFloatCoordinatesFindWhatDijkstraFinds)
{
  using G = Plane_Graph<float, double>;
  G g;
  auto s = g.insert_node(Plane_Point<float>{2e20f, 0});
  auto m = g.insert_node(Plane_Point<float>{1e20f, 0});
  auto t = g.insert_node(Plane_Point<float>{0, 0});
  g.insert_arc(s, m, 1.1e20);
  g.insert_arc(m, t, 1.1e20);
  g.insert_arc(s, t, 3e20);
  Path<G> by_euclid(g), by_manhattan(g);
  EXPECT_EQ((AStar_Min_Path<G, Dft_Dist<G>, Euclidean_Heuristic<G>>().find_path(g, s, t, by_euclid)), 2.2e20);
  EXPECT_EQ((AStar_Min_Path<G, Dft_Dist<G>, Manhattan_Heuristic<G>>().find_path(g, s, t, by_manhattan)), 2.2e20);
  EXPECT_EQ(by_euclid.size(), 3u);
  EXPECT_EQ(by_manhattan.size(), 3u);
}

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}