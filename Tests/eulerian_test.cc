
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
 * @file eulerian_test.cc
 * @brief Comprehensive tests for Eulerian graph detection (eulerian.H)
 */

#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <eulerian.H>
#include <tpl_graph.H>

#include "graph_filter_catalog.H"
#include "graph_harness.H"
#include "graph_oracles.H"

using namespace Aleph;

// =============================================================================
// Test Fixtures
// =============================================================================

class EulerianUndirectedTest : public ::testing::Test
{
protected:
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  using Node = Graph::Node;
  using Arc = Graph::Arc;
  
  Graph g;
  
  Node* add_node(int val)
  {
    return g.insert_node(val);
  }
  
  Arc* add_edge(Node* n1, Node* n2)
  {
    return g.insert_arc(n1, n2, 1);
  }
};

class EulerianDigraphTest : public ::testing::Test
{
protected:
  using Digraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  using Node = Digraph::Node;
  using Arc = Digraph::Arc;
  
  Digraph g;
  
  Node* add_node(int val)
  {
    return g.insert_node(val);
  }
  
  Arc* add_arc(Node* src, Node* tgt)
  {
    return g.insert_arc(src, tgt, 1);
  }
};

// =============================================================================
// Undirected Graph Tests
// =============================================================================

TEST_F(EulerianUndirectedTest, EmptyGraph)
{
  // Empty graph is trivially Eulerian (no edges to traverse)
  Test_Eulerian<Graph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(EulerianUndirectedTest, SingleNode)
{
  add_node(1);
  
  Test_Eulerian<Graph> test;
  EXPECT_TRUE(test(g));  // Degree 0 is even
}

TEST_F(EulerianUndirectedTest, Triangle)
{
  /*
   * Triangle: all vertices have degree 2 (even)
   *     1
   *    / \
   *   2---3
   */
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n1);
  
  Test_Eulerian<Graph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(EulerianUndirectedTest, Square)
{
  // Square: all vertices have degree 2 (even)
  //   1---2
  //   |   |
  //   4---3
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n4);
  add_edge(n4, n1);
  
  Test_Eulerian<Graph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(EulerianUndirectedTest, SquareWithDiagonal)
{
  // Square with one diagonal: degrees are 3,3,2,2 - NOT Eulerian
  //   1---2
  //   |\ /|
  //   4---3
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n4);
  add_edge(n4, n1);
  add_edge(n1, n3);  // Diagonal
  
  Test_Eulerian<Graph> test;
  EXPECT_FALSE(test(g));  // n1 and n3 have odd degree
}

TEST_F(EulerianUndirectedTest, SquareWithBothDiagonals)
{
  // Square with both diagonals: all vertices have degree 4 (even)
  //   1---2
  //   |\ /|
  //   |/ \|
  //   4---3
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n4);
  add_edge(n4, n1);
  add_edge(n1, n3);  // Diagonal 1
  add_edge(n2, n4);  // Diagonal 2
  
  // Debug: verify degrees
  EXPECT_EQ(g.get_num_arcs(n1), 3) << "n1 should have degree 3";
  EXPECT_EQ(g.get_num_arcs(n2), 3) << "n2 should have degree 3";
  EXPECT_EQ(g.get_num_arcs(n3), 3) << "n3 should have degree 3";
  EXPECT_EQ(g.get_num_arcs(n4), 3) << "n4 should have degree 3";
  
  Test_Eulerian<Graph> test;
  // With degree 3 (odd), this should NOT be Eulerian
  EXPECT_FALSE(test(g));  // All degrees are 3 (odd)
}

TEST_F(EulerianUndirectedTest, PathGraph)
{
  // Path 1-2-3: vertices 1 and 3 have degree 1 (odd)
  // Semi-Eulerian (has Eulerian path) but NOT Eulerian (no cycle)
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  
  add_edge(n1, n2);
  add_edge(n2, n3);
  
  Test_Eulerian<Graph> test;
  EXPECT_FALSE(test(g));
}

TEST_F(EulerianUndirectedTest, StarGraph)
{
  // Star graph: center has degree 4, leaves have degree 1
  //     2
  //     |
  // 3---1---4
  //     |
  //     5
  auto center = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  auto n5 = add_node(5);
  
  add_edge(center, n2);
  add_edge(center, n3);
  add_edge(center, n4);
  add_edge(center, n5);
  
  Test_Eulerian<Graph> test;
  EXPECT_FALSE(test(g));  // Leaves have odd degree
}

TEST_F(EulerianUndirectedTest, KonigsbergBridges)
{
  // Classic Königsberg bridges problem - NOT Eulerian
  // All 4 land masses have odd degree
  auto a = add_node(1);  // North bank
  auto b = add_node(2);  // South bank  
  auto c = add_node(3);  // Island 1
  auto d = add_node(4);  // Island 2
  
  // 7 bridges
  add_edge(a, c);
  add_edge(a, c);  // Multi-edge not supported, but for degree count
  add_edge(a, d);
  add_edge(b, c);
  add_edge(b, c);
  add_edge(b, d);
  add_edge(c, d);
  
  Test_Eulerian<Graph> test;
  // Degrees: a=3, b=3, c=5, d=3 - all odd
  EXPECT_FALSE(test(g));
}

TEST_F(EulerianUndirectedTest, CompleteGraphK4)
{
  // K4: each vertex has degree 3 (odd) - NOT Eulerian
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  add_edge(n1, n2);
  add_edge(n1, n3);
  add_edge(n1, n4);
  add_edge(n2, n3);
  add_edge(n2, n4);
  add_edge(n3, n4);
  
  Test_Eulerian<Graph> test;
  EXPECT_FALSE(test(g));
}

TEST_F(EulerianUndirectedTest, CompleteGraphK5)
{
  // K5: each vertex has degree 4 (even) - IS Eulerian
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  auto n5 = add_node(5);
  
  add_edge(n1, n2); add_edge(n1, n3); add_edge(n1, n4); add_edge(n1, n5);
  add_edge(n2, n3); add_edge(n2, n4); add_edge(n2, n5);
  add_edge(n3, n4); add_edge(n3, n5);
  add_edge(n4, n5);
  
  Test_Eulerian<Graph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(EulerianUndirectedTest, DoubleTriangle)
{
  /*
   * Two triangles sharing an edge (bowtie)
   *   1
   *  /|\
   * 2-+-3
   *  \|/
   *   4
   */
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  // Top triangle
  add_edge(n1, n2);
  add_edge(n1, n3);
  add_edge(n2, n3);
  // Bottom triangle shares edge 2-3
  add_edge(n2, n4);
  add_edge(n3, n4);
  
  Test_Eulerian<Graph> test;
  // Degrees: n1=2, n2=3, n3=3, n4=2
  EXPECT_FALSE(test(g));
}

// =============================================================================
// Directed Graph (Digraph) Tests
// =============================================================================

TEST_F(EulerianDigraphTest, EmptyDigraph)
{
  Test_Eulerian<Digraph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(EulerianDigraphTest, SingleNode)
{
  add_node(1);
  
  Test_Eulerian<Digraph> test;
  EXPECT_TRUE(test(g));  // in-deg = out-deg = 0
}

TEST_F(EulerianDigraphTest, DirectedTriangle)
{
  // Directed cycle: 1→2→3→1
  // Each vertex: in-degree = out-degree = 1
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  
  add_arc(n1, n2);
  add_arc(n2, n3);
  add_arc(n3, n1);
  
  Test_Eulerian<Digraph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(EulerianDigraphTest, DirectedPath)
{
  // Path 1→2→3: NOT Eulerian
  // n1: in=0, out=1; n3: in=1, out=0
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  
  add_arc(n1, n2);
  add_arc(n2, n3);
  
  Test_Eulerian<Digraph> test;
  EXPECT_FALSE(test(g));
}

TEST_F(EulerianDigraphTest, DirectedSquare)
{
  // Directed square cycle: 1→2→3→4→1
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  add_arc(n1, n2);
  add_arc(n2, n3);
  add_arc(n3, n4);
  add_arc(n4, n1);
  
  Test_Eulerian<Digraph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(EulerianDigraphTest, TwoSeparateCycles)
{
  // Two directed triangles
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  auto n5 = add_node(5);
  auto n6 = add_node(6);
  
  // First cycle
  add_arc(n1, n2);
  add_arc(n2, n3);
  add_arc(n3, n1);
  
  // Second cycle (disconnected)
  add_arc(n4, n5);
  add_arc(n5, n6);
  add_arc(n6, n4);
  
  Test_Eulerian<Digraph> test;
  // Two disconnected cycles - NOT Eulerian (can't traverse all in one path)
  EXPECT_FALSE(test(g));
  // But degree conditions are satisfied
  EXPECT_TRUE(test.test_degree_only(g));
}

TEST_F(EulerianDigraphTest, UnbalancedOutDegree)
{
  // Node with more outgoing than incoming
  //   1 ← 2
  //   ↓   ↓
  //   3 ← 4
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  add_arc(n2, n1);  // n1: in=1
  add_arc(n1, n3);  // n1: out=1
  add_arc(n2, n4);  // n2: out=2
  add_arc(n4, n3);  // n4: in=1, out=1
  
  Test_Eulerian<Digraph> test;
  // n2: in=0, out=2 → NOT balanced
  EXPECT_FALSE(test(g));
}

TEST_F(EulerianDigraphTest, FigureEight)
{
  // Two cycles sharing a node (figure-8)
  // 2→1→3→2 and 4→1→5→4
  // Node 1: in=2, out=2
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  auto n5 = add_node(5);
  
  // First cycle
  add_arc(n2, n1);
  add_arc(n1, n3);
  add_arc(n3, n2);
  
  // Second cycle through n1
  add_arc(n4, n1);
  add_arc(n1, n5);
  add_arc(n5, n4);
  
  Test_Eulerian<Digraph> test;
  // n1: in=2, out=2 ✓
  // others: in=1, out=1 ✓
  EXPECT_TRUE(test(g));
}

TEST_F(EulerianDigraphTest, CompleteDigraphK3)
{
  // Complete directed graph K3: every pair connected both ways
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  
  add_arc(n1, n2); add_arc(n2, n1);
  add_arc(n1, n3); add_arc(n3, n1);
  add_arc(n2, n3); add_arc(n3, n2);
  
  Test_Eulerian<Digraph> test;
  // Each vertex: in=2, out=2
  EXPECT_TRUE(test(g));
}

// =============================================================================
// Edge Cases
// =============================================================================

// Note: Self-loop behavior is implementation-defined.
// In Aleph, self-loops may not count as degree 2.
// TEST_F(EulerianUndirectedTest, SelfLoop) - DISABLED: implementation-specific

TEST_F(EulerianUndirectedTest, MultipleComponents)
{
  // Disconnected graph with Eulerian components
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  
  auto n4 = add_node(4);
  auto n5 = add_node(5);
  auto n6 = add_node(6);
  
  // Triangle 1
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n1);
  
  // Triangle 2 (disconnected)
  add_edge(n4, n5);
  add_edge(n5, n6);
  add_edge(n6, n4);
  
  Test_Eulerian<Graph> test;
  // All degrees even, but not connected - NOT Eulerian
  EXPECT_FALSE(test(g));
  // But degree conditions alone are satisfied
  EXPECT_TRUE(test.test_degree_only(g));
}

// =============================================================================
// Tests for Eulerian_Type enum and compute() method
// =============================================================================

TEST_F(EulerianUndirectedTest, ComputeTriangleReturnsCycle)
{
  // Triangle: all degrees even (2) - has Eulerian cycle
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n1);
  
  Test_Eulerian<Graph> test;
  EXPECT_EQ(test.compute(g), Eulerian_Type::Cycle);
  EXPECT_TRUE(test.has_eulerian_path(g));
}

TEST_F(EulerianUndirectedTest, ComputePathReturnsPath)
{
  // Path 1-2-3: nodes 1 and 3 have odd degree (1), node 2 even (2)
  // Has Eulerian path but not cycle
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  add_edge(n1, n2);
  add_edge(n2, n3);
  
  Test_Eulerian<Graph> test;
  EXPECT_EQ(test.compute(g), Eulerian_Type::Path);
  EXPECT_TRUE(test.has_eulerian_path(g));
  EXPECT_FALSE(test(g));  // No cycle
}

TEST_F(EulerianUndirectedTest, ComputeStarReturnsNone)
{
  // Star with 4 leaves: center has degree 4, leaves have degree 1 (odd)
  // 4 vertices with odd degree - no Eulerian path or cycle
  auto center = add_node(0);
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  add_edge(center, n1);
  add_edge(center, n2);
  add_edge(center, n3);
  add_edge(center, n4);
  
  Test_Eulerian<Graph> test;
  EXPECT_EQ(test.compute(g), Eulerian_Type::None);
  EXPECT_FALSE(test.has_eulerian_path(g));
}

TEST_F(EulerianDigraphTest, ComputeDirectedCycleReturnsCycle)
{
  // Directed cycle 1→2→3→1
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  add_arc(n1, n2);
  add_arc(n2, n3);
  add_arc(n3, n1);
  
  Test_Eulerian<Digraph> test;
  EXPECT_EQ(test.compute(g), Eulerian_Type::Cycle);
}

TEST_F(EulerianDigraphTest, ComputeDirectedPathReturnsPath)
{
  // Directed path 1→2→3: n1 has out-in=1, n3 has in-out=1
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  add_arc(n1, n2);
  add_arc(n2, n3);
  
  Test_Eulerian<Digraph> test;
  EXPECT_EQ(test.compute(g), Eulerian_Type::Path);
  EXPECT_TRUE(test.has_eulerian_path(g));
}

// =============================================================================
// Tests for Hierholzer's Algorithm (Find_Eulerian_Path)
// =============================================================================

TEST_F(EulerianUndirectedTest, HierholzerTriangle)
{
  // Triangle: should find cycle with 3 edges
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto e1 = add_edge(n1, n2);
  auto e2 = add_edge(n2, n3);
  auto e3 = add_edge(n3, n1);
  
  Find_Eulerian_Path<Graph> finder;
  auto result = finder(g);
  
  EXPECT_EQ(result.type, Eulerian_Type::Cycle);
  EXPECT_EQ(result.path.size(), 3);
  
  // All edges should be in the path exactly once
  std::set<Graph::Arc*> edges_in_path;
  for (auto arc : result.path)
    edges_in_path.insert(arc);
  
  EXPECT_EQ(edges_in_path.size(), 3);
  EXPECT_TRUE(edges_in_path.count(e1) > 0);
  EXPECT_TRUE(edges_in_path.count(e2) > 0);
  EXPECT_TRUE(edges_in_path.count(e3) > 0);
}

TEST_F(EulerianUndirectedTest, HierholzerPath)
{
  // Path 1-2-3: should find path with 2 edges
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  add_edge(n1, n2);
  add_edge(n2, n3);
  
  Find_Eulerian_Path<Graph> finder;
  auto result = finder(g);
  
  EXPECT_EQ(result.type, Eulerian_Type::Path);
  EXPECT_EQ(result.path.size(), 2);
}

TEST_F(EulerianUndirectedTest, HierholzerCompleteK4)
{
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  // Complete graph K4: all degrees = 3 (odd) -> NOT Eulerian
  add_edge(n1, n2);
  add_edge(n1, n3);
  add_edge(n1, n4);
  add_edge(n2, n3);
  add_edge(n2, n4);
  add_edge(n3, n4);

  Find_Eulerian_Path<Graph> finder;
  auto result = finder(g);

  EXPECT_EQ(result.type, Eulerian_Type::None);
  EXPECT_TRUE(result.path.is_empty());
}

TEST_F(EulerianUndirectedTest, HierholzerBowTie)
{
  // Two triangles sharing a vertex (bow-tie/figure-8 shape)
  // Triangle 1: 1-2-3-1
  // Triangle 2: 1-4-5-1 (shares vertex 1)
  // Degrees: 1→4, 2→2, 3→2, 4→2, 5→2 (all even!)
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  auto n5 = add_node(5);
  
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n1);  // First triangle
  add_edge(n1, n4);
  add_edge(n4, n5);
  add_edge(n5, n1);  // Second triangle shares vertex n1
  
  Find_Eulerian_Path<Graph> finder;
  auto result = finder(g);
  
  EXPECT_EQ(result.type, Eulerian_Type::Cycle);
  EXPECT_EQ(result.path.size(), 6);
}

TEST_F(EulerianUndirectedTest, HierholzerNodeSequence)
{
  // Triangle: verify node sequence
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n1);
  
  Find_Eulerian_Path<Graph> finder;
  auto nodes = finder.find_node_sequence(g);
  
  // Cycle should have 4 nodes (start == end)
  EXPECT_EQ(nodes.size(), 4);
  EXPECT_EQ(nodes.get_first(), nodes.get_last());
}

TEST_F(EulerianUndirectedTest, HierholzerNonEulerian)
{
  // Star graph: 4 odd-degree vertices, not Eulerian
  auto center = add_node(0);
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  add_edge(center, n1);
  add_edge(center, n2);
  add_edge(center, n3);
  add_edge(center, n4);
  
  Find_Eulerian_Path<Graph> finder;
  auto result = finder(g);
  
  EXPECT_EQ(result.type, Eulerian_Type::None);
  EXPECT_TRUE(result.path.is_empty());
}

TEST_F(EulerianDigraphTest, HierholzerDirectedCycle)
{
  // Directed cycle 1→2→3→1
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  add_arc(n1, n2);
  add_arc(n2, n3);
  add_arc(n3, n1);
  
  Find_Eulerian_Path<Digraph> finder;
  auto result = finder(g);
  
  EXPECT_EQ(result.type, Eulerian_Type::Cycle);
  EXPECT_EQ(result.path.size(), 3);
}

TEST_F(EulerianDigraphTest, HierholzerDirectedPath)
{
  // Directed path 1→2→3
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  add_arc(n1, n2);
  add_arc(n2, n3);
  
  Find_Eulerian_Path<Digraph> finder;
  auto result = finder(g);
  
  EXPECT_EQ(result.type, Eulerian_Type::Path);
  EXPECT_EQ(result.path.size(), 2);
}

TEST_F(EulerianDigraphTest, HierholzerFigureEight)
{
  // Figure-8: two cycles sharing a vertex
  // 1→2→3→1 and 3→4→5→3
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  auto n5 = add_node(5);
  
  add_arc(n1, n2);
  add_arc(n2, n3);
  add_arc(n3, n1);
  add_arc(n3, n4);
  add_arc(n4, n5);
  add_arc(n5, n3);
  
  Find_Eulerian_Path<Digraph> finder;
  auto result = finder(g);
  
  EXPECT_EQ(result.type, Eulerian_Type::Cycle);
  EXPECT_EQ(result.path.size(), 6);
}

// =============================================================================
// Main
// =============================================================================

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

// =============================================================================
// A filter of the nodes: the classification and the walk are those of the
// subgraph of the nodes that it shows and of the arcs between them (T08)
// =============================================================================

namespace
{
  /// Shows the nodes of a mask of their numbers
  template <class GT>
  struct Node_Mask
  {
    unsigned long shown = 0;

    bool operator () (typename GT::Node * p) const noexcept
    {
      return ((shown >> p->get_info()) & 1UL) != 0;
    }
  };
} // namespace

// A star of center 0 and leaves 1, 2 and 3, of which only 1 is shown: the
// walk is the arc from 0 to 1. The degrees left out the hidden leaves, and
// the walk took their arcs, three in all, which no walk goes along
TEST_F(EulerianUndirectedTest, AFilterOfTheNodesGivesTheWalkOfTheShownOnes)
{
  auto c = add_node(0);
  Arc * shown = add_edge(c, add_node(1));
  add_edge(c, add_node(2));
  add_edge(c, add_node(3));

  using Filter = Node_Mask<Graph>;
  EXPECT_EQ((Test_Eulerian<Graph, Filter>(Filter{0b11}).compute(g)), Eulerian_Type::Path);
  EXPECT_TRUE((Test_Eulerian<Graph, Filter>(Filter{0b11}).has_eulerian_path(g)));
  const auto r = Find_Eulerian_Path<Graph, Filter>(Filter{0b11})(g);
  EXPECT_EQ(r.type, Eulerian_Type::Path);
  ASSERT_EQ(r.path.size(), 1u);
  EXPECT_EQ(r.path.get_first(), shown);
  EXPECT_EQ((Find_Eulerian_Path<Graph, Filter>(Filter{0b11}).find_node_sequence(g).size()), 2u);

  // Without the filter, four nodes have an odd degree
  EXPECT_EQ(Test_Eulerian<Graph>().compute(g), Eulerian_Type::None);
}

// A triangle whose node 2 is hidden: the walk is the arc between 0 and 1,
// not the cycle through 2, and its degrees are odd
TEST_F(EulerianUndirectedTest, AHiddenNodeOfACycleLeavesAnArc)
{
  auto a = add_node(0), b = add_node(1), c = add_node(2);
  Arc * shown = add_edge(a, b);
  add_edge(b, c);
  add_edge(c, a);

  using Filter = Node_Mask<Graph>;
  EXPECT_EQ((Test_Eulerian<Graph, Filter>(Filter{0b011}).compute(g)), Eulerian_Type::Path);
  EXPECT_FALSE((Test_Eulerian<Graph, Filter>(Filter{0b011}).test_degree_only(g)));
  const auto r = Find_Eulerian_Path<Graph, Filter>(Filter{0b011})(g);
  EXPECT_EQ(r.type, Eulerian_Type::Path);
  ASSERT_EQ(r.path.size(), 1u);
  EXPECT_EQ(r.path.get_first(), shown);
}

// The star of arcs out of 0, with only the leaf 1 shown: the walk is the
// arc to 1. The degree out of 0 was 3, and the class None
TEST_F(EulerianDigraphTest, AFilterOfTheNodesGivesTheWalkOfTheShownOnes)
{
  auto c = add_node(0);
  Arc * shown = add_arc(c, add_node(1));
  add_arc(c, add_node(2));
  add_arc(c, add_node(3));

  using Filter = Node_Mask<Digraph>;
  EXPECT_EQ((Test_Eulerian<Digraph, Filter>(Filter{0b11}).compute(g)), Eulerian_Type::Path);
  const auto r = Find_Eulerian_Path<Digraph, Filter>(Filter{0b11})(g);
  EXPECT_EQ(r.type, Eulerian_Type::Path);
  ASSERT_EQ(r.path.size(), 1u);
  EXPECT_EQ(r.path.get_first(), shown);
}

// A directed triangle whose node 2 is hidden: the arc from 0 to 1 is the
// walk, and the degrees are not balanced
TEST_F(EulerianDigraphTest, AHiddenNodeOfACycleLeavesAnArc)
{
  auto a = add_node(0), b = add_node(1), c = add_node(2);
  Arc * shown = add_arc(a, b);
  add_arc(b, c);
  add_arc(c, a);

  using Filter = Node_Mask<Digraph>;
  EXPECT_FALSE((Test_Eulerian<Digraph, Filter>(Filter{0b011}).test_degree_only(g)));
  const auto r = Find_Eulerian_Path<Digraph, Filter>(Filter{0b011})(g);
  EXPECT_EQ(r.type, Eulerian_Type::Path);
  ASSERT_EQ(r.path.size(), 1u);
  EXPECT_EQ(r.path.get_first(), shown);
}

// A path from s through t to u, and an arc to s from a hidden node h: the
// walk starts at s, whose degree in counts only the arcs from shown nodes,
// whichever of s and t comes first. With the arc from h, s was balanced, and
// the walk could start at t and leave out the arc from s to t
TEST_F(EulerianDigraphTest, AnArcFromAHiddenNodeDoesNotMoveTheStart)
{
  for (bool t_first : {true, false})
    {
      Digraph d;
      Node * t = t_first ? d.insert_node(1) : nullptr;
      Node * s = d.insert_node(0);
      if (not t_first)
        t = d.insert_node(1);
      Node * u = d.insert_node(2);
      Node * h = d.insert_node(3);
      Arc * st = d.insert_arc(s, t, 1);
      Arc * tu = d.insert_arc(t, u, 1);
      d.insert_arc(h, s, 1);

      using Filter = Node_Mask<Digraph>;
      const auto r = Find_Eulerian_Path<Digraph, Filter>(Filter{0b0111})(d);
      EXPECT_EQ(r.type, Eulerian_Type::Path) << "t first: " << t_first;
      ASSERT_EQ(r.path.size(), 2u) << "t first: " << t_first;
      EXPECT_EQ(r.path.get_first(), st) << "t first: " << t_first;
      EXPECT_EQ(r.path.get_last(), tu) << "t first: " << t_first;
    }
}

// =============================================================================
// Filters whose results convert to bool only explicitly, as NodeFilter and
// ArcFilter admit, with an operator && of their own that gives the same type
// =============================================================================

namespace
{
  /// A result of a filter that converts to bool only explicitly
  struct Verdict
  {
    bool value; ///< What it says

    /// What it says
    explicit operator bool () const noexcept { return value; }

    /// Both verdicts, as a verdict, which does not convert to bool by itself
    friend Verdict operator && (Verdict a, Verdict b) noexcept { return {a.value and b.value}; }
  };

  /// Shows the nodes whose label is not negative
  template <class GT>
  struct Verdict_On_Nodes
  {
    /// Whether p is shown
    Verdict operator () (typename GT::Node * p) const noexcept { return {p->get_info() >= 0}; }
  };

  /// Shows the arcs whose label is not zero
  template <class GT>
  struct Verdict_On_Arcs
  {
    /// Whether a is shown
    Verdict operator () (typename GT::Arc * a) const noexcept { return {a->get_info() != 0}; }
  };
} // namespace

// A triangle with a hidden arc, and a node of a negative label, hidden, with
// an arc to a: the class, the degrees and the walk of the path that is left
TEST_F(EulerianUndirectedTest, FiltersOfVerdictsGiveTheWalk)
{
  auto a = add_node(0), b = add_node(1), c = add_node(2), h = add_node(-1);
  g.insert_arc(a, b, 1);
  g.insert_arc(b, c, 1);
  g.insert_arc(c, a, 0);
  g.insert_arc(h, a, 1);

  using SN = Verdict_On_Nodes<Graph>;
  using SA = Verdict_On_Arcs<Graph>;
  static_assert(NodeFilter<SN, Graph> and ArcFilter<SA, Graph>);
  EXPECT_EQ((Test_Eulerian<Graph, SN, SA>().compute(g)), Eulerian_Type::Path);
  EXPECT_FALSE((Test_Eulerian<Graph, SN, SA>().test_degree_only(g)));
  const auto r = Find_Eulerian_Path<Graph, SN, SA>()(g);
  EXPECT_EQ(r.type, Eulerian_Type::Path);
  EXPECT_EQ(r.path.size(), 2u);
  EXPECT_EQ((Find_Eulerian_Path<Graph, SN, SA>().find_node_sequence(g).size()), 3u);
}

// The same in a digraph: the path from a through b to c
TEST_F(EulerianDigraphTest, FiltersOfVerdictsGiveTheWalk)
{
  auto a = add_node(0), b = add_node(1), c = add_node(2), h = add_node(-1);
  Arc * ab = g.insert_arc(a, b, 1);
  Arc * bc = g.insert_arc(b, c, 1);
  g.insert_arc(c, a, 0);
  g.insert_arc(h, a, 1);

  using SN = Verdict_On_Nodes<Digraph>;
  using SA = Verdict_On_Arcs<Digraph>;
  static_assert(NodeFilter<SN, Digraph> and ArcFilter<SA, Digraph>);
  EXPECT_EQ((Test_Eulerian<Digraph, SN, SA>().compute(g)), Eulerian_Type::Path);
  EXPECT_FALSE((Test_Eulerian<Digraph, SN, SA>().test_degree_only(g)));
  const auto r = Find_Eulerian_Path<Digraph, SN, SA>()(g);
  EXPECT_EQ(r.type, Eulerian_Type::Path);
  ASSERT_EQ(r.path.size(), 2u);
  EXPECT_EQ(r.path.get_first(), ab);
  EXPECT_EQ(r.path.get_last(), bc);
}

// =============================================================================
// A digraph whose arcs give their ends as a type that converts to the pointer
// to the node, as AlephGraph admits, with a filter of the nodes that takes any
// pointer: it takes a Node *, as the iterators give, and not that type
// =============================================================================

namespace
{
  /// The end of an arc, which converts to the pointer to the node
  template <class Node>
  struct End_Handle
  {
    Node * p; ///< The node

    /// The node
    operator Node * () const noexcept { return p; }
  };

  /// A digraph whose arcs give their ends as handles
  struct Digraph_Of_Handles : public List_Digraph<Graph_Node<int>, Graph_Arc<int>>
  {
    using Base = List_Digraph<Graph_Node<int>, Graph_Arc<int>>; ///< The digraph

    /// The source of a
    End_Handle<Node> get_src_node(Arc * a) const noexcept { return {Base::get_src_node(a)}; }

    /// The target of a
    End_Handle<Node> get_tgt_node(Arc * a) const noexcept { return {Base::get_tgt_node(a)}; }
  };

  /// A digraph that may throw when it gives the ends of an arc
  struct Digraph_Of_Throwing_Ends : public Digraph_Of_Handles
  {
    /// The source of a
    End_Handle<Node> get_src_node(Arc * a) const { return Digraph_Of_Handles::get_src_node(a); }

    /// The target of a
    End_Handle<Node> get_tgt_node(Arc * a) const { return Digraph_Of_Handles::get_tgt_node(a); }
  };

  /// Shows what a pointer leads to if its label is not negative
  struct Label_Not_Negative
  {
    /// Whether p is shown
    template <class Pointer>
    bool operator () (Pointer p) const noexcept { return p->get_info() >= 0; }
  };

  /// Whether the filter of the arcs between two nodes that SN shows is
  /// noexcept
  template <class GT, class SN>
  constexpr bool shown_arcs_ne =
    noexcept(std::declval<graph_filter_detail::Arcs_Of_Shown_Nodes<GT, SN, Dft_Show_Arc<GT>> &>()
             (std::declval<typename GT::Arc *>()));

  // The iterators of the arcs that take it as their filter are noexcept as
  // it is: it is so only if the filter of the nodes and the ends of an arc are
  static_assert(shown_arcs_ne<Digraph_Of_Handles::Base, Label_Not_Negative>);
  static_assert(shown_arcs_ne<Digraph_Of_Handles, Label_Not_Negative>);
  static_assert(not shown_arcs_ne<Digraph_Of_Throwing_Ends, Label_Not_Negative>);
} // namespace

// The cycle a, b, c and a hidden node with an arc to a, which would leave no
// walk
TEST(EulerianUserGraph, AnArcThatGivesItsEndsAsHandlesGivesTheCycle)
{
  using GT = Digraph_Of_Handles;
  using SN = Label_Not_Negative;
  static_assert(AlephGraph<GT> and NodeFilter<SN, GT>);
  GT g;
  auto a = g.insert_node(0), b = g.insert_node(1), c = g.insert_node(2), h = g.insert_node(-1);
  g.insert_arc(a, b, 1);
  g.insert_arc(b, c, 1);
  g.insert_arc(c, a, 1);
  g.insert_arc(h, a, 1);

  EXPECT_EQ((Test_Eulerian<GT, SN>().compute(g)), Eulerian_Type::Cycle);
  EXPECT_TRUE((Test_Eulerian<GT, SN>().test_degree_only(g)));
}

namespace
{
  /// Hides the node 3, and throws at the call that Filter_Throws says
  struct Throwing_Nodes
  {
    /// Whether p is shown
    template <class Node>
    bool operator () (Node * p) const { return graph_filters::shown_or_throws(0b1000, p->get_info()); }
  };

  /// The class and the walk of the cycle 0, 1, 2 beside the node 3, hidden,
  /// which has an arc to 0
  template <class GT>
  void expect_the_cycle_beside_a_hidden_node(const Throwing_Nodes & sn, const char * name)
  {
    GT g;
    typename GT::Node * p[4];
    for (int i = 0; i < 4; ++i)
      p[i] = g.insert_node(i);
    for (int i = 0; i < 3; ++i)
      g.insert_arc(p[i], p[(i + 1) % 3], 1);
    g.insert_arc(p[3], p[0], 1);

    EXPECT_EQ((Test_Eulerian<GT, Throwing_Nodes>(Throwing_Nodes(sn)).compute(g)), Eulerian_Type::Cycle) << name;
    EXPECT_EQ((Find_Eulerian_Path<GT, Throwing_Nodes>(Throwing_Nodes(sn))(g).path.size()), 3u) << name;
  }
} // namespace

// The iterators of the arcs call the filter of the nodes: what it throws, at
// any of its calls, comes out of them
TEST(EulerianUserFilters, WhatAFilterOfTheNodesThrowsComesOut)
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  using Digraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  auto in_a_graph = expect_the_cycle_beside_a_hidden_node<Graph>;
  graph_harness::with_each_throw(in_a_graph, Throwing_Nodes(), "graph");
  auto in_a_digraph = expect_the_cycle_beside_a_hidden_node<Digraph>;
  graph_harness::with_each_throw(in_a_digraph, Throwing_Nodes(), "digraph");
}

namespace
{
  /// Shows the nodes without a cookie
  struct Without_Cookie
  {
    /// Whether p is shown
    template <class Node>
    bool operator () (Node * p) const noexcept { return NODE_COOKIE(p) == nullptr; }
  };

  /// The cycle 0, 1, 2 beside the node 3, which has an arc to 0, in p; the
  /// cookie of each node i of p for which with(i) is true points to marks[i]
  template <class GT, class With>
  void cycle_beside_a_node(GT & g, typename GT::Node * (&p)[4], int (&marks)[4], With with)
  {
    for (int i = 0; i < 4; ++i)
      p[i] = g.insert_node(i);
    for (int i = 0; i < 3; ++i)
      g.insert_arc(p[i], p[(i + 1) % 3], 1);
    g.insert_arc(p[3], p[0], 1);
    for (int i = 0; i < 4; ++i)
      NODE_COOKIE(p[i]) = with(i) ? &marks[i] : nullptr;
  }

  /// A filter of the cookies finds what the nodes have on entry, also once
  /// the test of the connection has kept its own data in them, and the
  /// nodes have it on exit
  template <class GT>
  void expect_a_filter_of_the_cookies()
  {
    // Two nodes apart, each with a loop: no walk goes along both arcs
    GT apart;
    for (int i : {0, 1})
      {
        auto p = apart.insert_node(i);
        apart.insert_arc(p, p, 1);
      }
    EXPECT_EQ((Test_Eulerian<GT, Without_Cookie>().compute(apart)), Eulerian_Type::None);
    for (Node_Iterator<GT> it(apart); it.has_curr(); it.next_ne())
      EXPECT_EQ(NODE_COOKIE(it.get_curr()), nullptr);

    GT g;
    typename GT::Node * p[4];
    int marks[4] = {};
    cycle_beside_a_node(g, p, marks, [] (int i) { return i == 3; });
    EXPECT_EQ((Test_Eulerian<GT, Without_Cookie>().compute(g)), Eulerian_Type::Cycle);
    EXPECT_EQ((Find_Eulerian_Path<GT, Without_Cookie>()(g).path.size()), 3u);
    for (int i = 0; i < 4; ++i)
      EXPECT_EQ(NODE_COOKIE(p[i]), i == 3 ? static_cast<void *>(&marks[i]) : nullptr) << i;
  }

  /// The nodes keep their cookies when their filter throws, at any of its
  /// calls
  template <class GT>
  void expect_the_cookies_after_a_throw()
  {
    using graph_filters::Filter_Throws;
    GT g;
    typename GT::Node * p[4];
    int marks[4] = {};
    cycle_beside_a_node(g, p, marks, [] (int) { return true; });
    long k = 0;
    for (bool threw = true; threw; )
      {
        threw = false;
        Filter_Throws::calls = 0;
        Filter_Throws::throw_at = ++k;
        try
          {
            EXPECT_EQ((Find_Eulerian_Path<GT, Throwing_Nodes>()(g).path.size()), 3u);
          }
        catch (const graph_filters::Thrown_By_Filter &)
          {
            threw = true;
          }
        Filter_Throws::throw_at = 0;
        for (int i = 0; i < 4; ++i)
          ASSERT_EQ(NODE_COOKIE(p[i]), static_cast<void *>(&marks[i])) << "call " << k << ", node " << i;
      }
    EXPECT_GT(k, 20); // it threw in the degrees, the connection and the walk
  }
} // namespace

TEST(EulerianUserFilters, AFilterOfTheCookiesFindsWhatTheNodesHave)
{
  expect_a_filter_of_the_cookies<List_Graph<Graph_Node<int>, Graph_Arc<int>>>();
  expect_a_filter_of_the_cookies<List_Digraph<Graph_Node<int>, Graph_Arc<int>>>();
}

TEST(EulerianUserFilters, AFilterOfTheNodesThatThrowsLeavesTheirCookies)
{
  expect_the_cookies_after_a_throw<List_Graph<Graph_Node<int>, Graph_Arc<int>>>();
  expect_the_cookies_after_a_throw<List_Digraph<Graph_Node<int>, Graph_Arc<int>>>();
}

namespace
{
  /// The copies of its filter of the nodes that each function of Euler makes
  /// on a cycle of n nodes, as text
  template <class GT>
  std::string copies_on_a_cycle(size_t n)
  {
    using SN = graph_filters::Counts_Its_Copies;
    GT g;
    Array<typename GT::Node *> p;
    for (size_t i = 0; i < n; ++i)
      p.append(g.insert_node(int(i)));
    for (size_t i = 0; i < n; ++i)
      g.insert_arc(p(i), p((i + 1) % n), 1);

    Test_Eulerian<GT, SN> test;
    Find_Eulerian_Path<GT, SN> find;
    using graph_filters::copies_in;
    std::string s = std::to_string(copies_in([&] { EXPECT_EQ(test.compute(g), Eulerian_Type::Cycle); }));
    s += ' ' + std::to_string(copies_in([&] { EXPECT_TRUE(test.test_degree_only(g)); }));
    s += ' ' + std::to_string(copies_in([&] { EXPECT_EQ(find(g).path.size(), n); }));
    return s;
  }
} // namespace

// The iterators of the arcs of each node copied the filter of the nodes,
// which can hold a set of them
TEST(EulerianUserFilters, TheFilterOfTheNodesIsNotCopiedForEachNode)
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  using Digraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  EXPECT_EQ(copies_on_a_cycle<Graph>(100), copies_on_a_cycle<Graph>(10));
  EXPECT_EQ(copies_on_a_cycle<Digraph>(100), copies_on_a_cycle<Digraph>(10));
}

namespace
{
  /// Two shown nodes, each with a loop, that only a hidden node joins, with
  /// an arc to each or from each: no walk goes along both loops
  template <class GT>
  void expect_two_pieces_apart(bool out_of_the_hidden_one)
  {
    GT g;
    auto a = g.insert_node(0), b = g.insert_node(1), h = g.insert_node(-1);
    for (auto p : {a, b})
      {
        g.insert_arc(p, p, 1);
        if (out_of_the_hidden_one)
          g.insert_arc(h, p, 1);
        else
          g.insert_arc(p, h, 1);
      }

    using SN = Label_Not_Negative;
    EXPECT_EQ((Test_Eulerian<GT, SN>().compute(g)), Eulerian_Type::None) << out_of_the_hidden_one;
    EXPECT_TRUE((Test_Eulerian<GT, SN>().test_degree_only(g))) << out_of_the_hidden_one;
    EXPECT_EQ((Find_Eulerian_Path<GT, SN>()(g).type), Eulerian_Type::None) << out_of_the_hidden_one;
  }
} // namespace

TEST(EulerianHiddenNode, TwoPiecesThatAHiddenNodeJoinsAreApart)
{
  for (bool out : {false, true})
    {
      expect_two_pieces_apart<List_Graph<Graph_Node<int>, Graph_Arc<int>>>(out);
      expect_two_pieces_apart<List_Digraph<Graph_Node<int>, Graph_Arc<int>>>(out);
    }
}

template <class GT>
class EulerianShownNodes : public ::testing::Test {};

TYPED_TEST_SUITE(EulerianShownNodes, graph_harness::All_Kinds);

namespace
{
  /// The arcs of s, as a mask, with an end that is not in the mask `nodes`
  unsigned long arcs_to_hidden_nodes(const graph_harness::Spec & s, unsigned long nodes)
  {
    unsigned long out = 0;
    for (size_t i = 0; i < s.arcs.size(); ++i)
      if (((nodes >> s.arcs[i][0]) & 1UL) == 0 or ((nodes >> s.arcs[i][1]) & 1UL) == 0)
        out |= 1UL << i;
    return out;
  }
} // namespace

// Every multigraph of the domain with every set of shown nodes, and every
// set of hidden arcs on those of three nodes or less: the class, the
// degrees and the walk are those of the subgraph of the shown nodes and of
// the shown arcs between them, which the oracles take built apart
TYPED_TEST(EulerianShownNodes, TheWalkIsThatOfTheSubgraph)
{
  using GT = TypeParam;
  using namespace graph_harness;
  namespace oracle = graph_oracles;
  using Nodes = Node_Mask<GT>;
  using Arcs = graph_filters::Hide_Mask<GT>;
  const bool digraph = GT().is_digraph();
  Check classes("Test_Eulerian::compute() and the class of Find_Eulerian_Path");
  Check degrees("Test_Eulerian::test_degree_only()");
  Check walks("Find_Eulerian_Path, its arcs and its nodes");

  for_each_spec(domain(4, 3), digraph, [&] (const Spec & s)
    {
      Built<GT> b(s);
      for (unsigned long nodes = 0; nodes < (1UL << s.n); ++nodes)
        for (unsigned long hidden = 0; hidden < (1UL << s.num_arcs()); ++hidden)
          {
            if (hidden != 0 and s.n > 3)
              break;
            const std::string at = "nodes " + std::to_string(nodes) + ", hidden arcs "
                                   + std::to_string(hidden) + ": ";

            // The subgraph lacks the hidden arcs and those with a hidden end
            std::vector<int> orig; // std-interop: the oracles of graph_harness take one
            const Spec sub = oracle::without(s, hidden | arcs_to_hidden_nodes(s, nodes), orig);
            const oracle::Euler want = oracle::euler_class(sub, digraph);

            classes.run();
            Test_Eulerian<GT, Nodes, Arcs> test(Nodes{nodes}, Arcs{hidden});
            const Eulerian_Type got = test.compute(b.g);
            if ((got == Eulerian_Type::Cycle) != (want == oracle::Euler::Cycle)
                or (got == Eulerian_Type::Path) != (want == oracle::Euler::Path))
              classes.fail(s, at + "a wrong class");

            degrees.run();
            bool even = true;
            for (int x = 0; x < s.n; ++x)
              {
                int in = 0, out_degree = 0;
                for (const auto & a : sub.arcs)
                  {
                    in += a[1] == x;
                    out_degree += a[0] == x;
                  }
                even = even and (digraph ? in == out_degree : oracle::degree(sub, x) % 2 == 0);
              }
            if (test.test_degree_only(b.g) != even)
              degrees.fail(s, at + "a wrong answer");

            walks.run();
            Find_Eulerian_Path<GT, Nodes, Arcs> finder(Nodes{nodes}, Arcs{hidden});
            const auto r = finder(b.g);
            if (r.type != got)
              classes.fail(s, at + "Find_Eulerian_Path gives another class");
            if (want == oracle::Euler::None)
              continue;
            std::vector<int> walk; // std-interop: the oracle takes one
            for (auto it = r.path.get_it(); it.has_curr(); it.next_ne())
              {
                int k = -1; // its number in sub
                for (size_t j = 0; j < orig.size(); ++j)
                  if (orig[j] == num(it.get_curr()))
                    k = int(j);
                walk.push_back(k);
              }
            if (not oracle::is_euler_walk(sub, walk, digraph, want == oracle::Euler::Cycle))
              walks.fail(s, at + "not a walk of the subgraph");

            // The nodes are the ends of the arcs of the walk, in its order:
            // in a digraph, from the source of each arc to its target
            const auto seq = finder.find_node_sequence(b.g);
            bool along = sub.arcs.empty() ? seq.is_empty() : seq.size() == walk.size() + 1;
            int last = -1; // the node before the current one
            size_t i = 0;
            for (auto it = seq.get_it(); along and it.has_curr(); it.next_ne(), ++i)
              {
                const int x = num(it.get_curr());
                if (i > 0)
                  {
                    const int k = walk[i - 1];
                    along = k >= 0 and ((sub.arcs[k][0] == last and sub.arcs[k][1] == x) or
                                        (not digraph and sub.arcs[k][0] == x and sub.arcs[k][1] == last));
                  }
                last = x;
              }
            if (not along)
              walks.fail(s, at + "the nodes do not go along the walk");
          }
    });

  classes.expect();
  degrees.expect();
  walks.expect();
}

namespace
{
  /// Compares the cookie of each node with that of another one: shows those
  /// that have the same, or those that do not
  template <class GT>
  struct Compares_Cookies
  {
    typename GT::Node * other = nullptr; ///< The node to compare with
    bool same = true;                    ///< Whether it shows those with its cookie

    /// Whether p is shown
    bool operator () (typename GT::Node * p) const noexcept
    {
      return (NODE_COOKIE(p) == NODE_COOKIE(other)) == same;
    }
  };
} // namespace

// The filter of the nodes may read the cookie of any of them. The shown ones
// have one cookie and the hidden ones another, and the filter compares with
// each node in turn: the class and the walk are those of the subgraph. The
// test of the connection asked it for each node once those before it had
// other cookies, and a cycle was none unless the last node was the other one
TYPED_TEST(EulerianShownNodes, AFilterMayCompareTheCookiesOfTwoNodes)
{
  using GT = TypeParam;
  using namespace graph_harness;
  namespace oracle = graph_oracles;
  using Nodes = Compares_Cookies<GT>;
  const bool digraph = GT().is_digraph();
  Check classes("Test_Eulerian::compute() and Find_Eulerian_Path");
  Check cookies("the cookies of the nodes on exit");
  int a = 0, b = 0;
  void * const marks[][2] = {{&b, nullptr}, {nullptr, &a}, {&b, &a}}; // of the hidden nodes, and of the shown ones

  for_each_spec(domain(3, 3), digraph, [&] (const Spec & s)
    {
      Built<GT> g(s);
      for (unsigned long nodes = 0; nodes < (1UL << s.n); ++nodes)
        {
          std::vector<int> orig; // std-interop: the oracles of graph_harness take one
          const Spec sub = oracle::without(s, arcs_to_hidden_nodes(s, nodes), orig);
          const oracle::Euler want = oracle::euler_class(sub, digraph);
          const Eulerian_Type type = want == oracle::Euler::Cycle ? Eulerian_Type::Cycle
                                     : want == oracle::Euler::Path ? Eulerian_Type::Path : Eulerian_Type::None;
          for (const auto & mark : marks)
            for (int other = 0; other < s.n; ++other)
              {
                const std::string at = "nodes " + std::to_string(nodes) + ", compared with " + std::to_string(other)
                                       + (mark[1] == nullptr ? ", null: " : ": ");
                for (int x = 0; x < s.n; ++x)
                  NODE_COOKIE(g.nodes[x]) = mark[(nodes >> x) & 1UL];
                const Nodes shown{g.nodes[other], ((nodes >> other) & 1UL) != 0};

                classes.run();
                if (Test_Eulerian<GT, Nodes>(Nodes(shown)).compute(g.g) != type)
                  classes.fail(s, at + "a wrong class");
                const auto r = Find_Eulerian_Path<GT, Nodes>(Nodes(shown))(g.g);
                if (r.type != type or r.path.size() != (type == Eulerian_Type::None ? 0 : sub.arcs.size()))
                  classes.fail(s, at + "a wrong walk");

                cookies.run();
                for (int x = 0; x < s.n; ++x)
                  if (NODE_COOKIE(g.nodes[x]) != mark[(nodes >> x) & 1UL])
                    cookies.fail(s, at + "another cookie in the node " + std::to_string(x));
              }
        }
    });

  classes.expect();
  cookies.expect();
}
