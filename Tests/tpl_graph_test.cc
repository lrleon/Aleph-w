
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
 * @file tpl_graph_test.cc
 * @brief Exhaustive tests for tpl_graph.H (List_Graph, List_Digraph, Path)
 *
 * These tests cover all major operations including:
 * - Node and arc insertion/removal
 * - Iterators (Node_Iterator, Arc_Iterator, Node_Arc_Iterator)
 * - Filtered iterators
 * - Path class operations
 * - Graph copy operations
 * - Directed graph operations
 * - Edge cases and error conditions
 */

#include <gtest/gtest.h>
#include <vector>
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <random>
#include <string>
#include <tpl_graph.H>
#include <tpl_agraph.H>
#include <tpl_sgraph.H>
#include <tpl_net.H>

using namespace std;
using namespace testing;
using namespace Aleph;

// =============================================================================
// Type Definitions
// =============================================================================

using Graph = List_Graph<Graph_Node<int>, Graph_Arc<double>>;
using TestDigraph = List_Digraph<Graph_Node<int>, Graph_Arc<double>>;
using StringGraph = List_Graph<Graph_Node<string>, Graph_Arc<string>>;

// =============================================================================
// Graph_Node Tests
// =============================================================================

TEST(GraphNodeTest, DefaultConstruction)
{
  Graph_Node<int> node;
  EXPECT_EQ(node.get_info(), 0);
  EXPECT_EQ(node.num_arcs, 0u);
}

TEST(GraphNodeTest, ConstructionWithInfo)
{
  Graph_Node<int> node(42);
  EXPECT_EQ(node.get_info(), 42);
}

TEST(GraphNodeTest, CopyConstruction)
{
  Graph_Node<int> node1(42);
  Graph_Node<int> node2(node1);
  EXPECT_EQ(node2.get_info(), 42);
}

TEST(GraphNodeTest, MoveConstruction)
{
  Graph_Node<string> node1(string("test"));
  Graph_Node<string> node2(std::move(node1));
  EXPECT_EQ(node2.get_info(), "test");
}

TEST(GraphNodeTest, CopyAssignment)
{
  Graph_Node<int> node1(42);
  Graph_Node<int> node2(100);
  node2 = node1;
  EXPECT_EQ(node2.get_info(), 42);
}

TEST(GraphNodeTest, SelfAssignment)
{
  Graph_Node<int> node(42);
  node = node;
  EXPECT_EQ(node.get_info(), 42);
}

TEST(GraphNodeTest, ConstructionFromPointer)
{
  Graph_Node<int> node1(42);
  Graph_Node<int> node2(&node1);
  EXPECT_EQ(node2.get_info(), 42);
}

// =============================================================================
// Graph_Arc Tests
// =============================================================================

TEST(GraphArcTest, DefaultConstruction)
{
  Graph_Arc<double> arc;
  EXPECT_EQ(arc.get_info(), 0.0);
}

TEST(GraphArcTest, ConstructionWithInfo)
{
  Graph_Arc<double> arc(3.14);
  EXPECT_EQ(arc.get_info(), 3.14);
}

TEST(GraphArcTest, CopyConstruction)
{
  Graph_Arc<double> arc1(3.14);
  Graph_Arc<double> arc2(arc1);
  EXPECT_EQ(arc2.get_info(), 3.14);
}

TEST(GraphArcTest, CopyAssignment)
{
  Graph_Arc<double> arc1(3.14);
  Graph_Arc<double> arc2(1.0);
  arc2 = arc1;
  EXPECT_EQ(arc2.get_info(), 3.14);
}

TEST(GraphArcTest, SelfAssignment)
{
  Graph_Arc<double> arc(3.14);
  arc = arc;
  EXPECT_EQ(arc.get_info(), 3.14);
}

// =============================================================================
// Basic Graph Construction Tests
// =============================================================================

class GraphBasicTest : public Test
{
protected:
  Graph g;
  TestDigraph dg;
};

TEST_F(GraphBasicTest, DefaultConstructorCreatesEmptyGraph)
{
  EXPECT_EQ(g.get_num_nodes(), 0);
  EXPECT_EQ(g.get_num_arcs(), 0);
  EXPECT_FALSE(g.is_digraph());
}

TEST_F(GraphBasicTest, DefaultConstructorCreatesEmptyDigraph)
{
  EXPECT_EQ(dg.get_num_nodes(), 0);
  EXPECT_EQ(dg.get_num_arcs(), 0);
  EXPECT_TRUE(dg.is_digraph());
}

TEST_F(GraphBasicTest, InsertSingleNode)
{
  auto n = g.insert_node(10);
  EXPECT_NE(n, nullptr);
  EXPECT_EQ(n->get_info(), 10);
  EXPECT_EQ(g.get_num_nodes(), 1);
  EXPECT_EQ(g.get_num_arcs(), 0);
}

TEST_F(GraphBasicTest, InsertMultipleNodes)
{
  vector<Graph::Node*> nodes;
  for (int i = 0; i < 100; ++i)
    nodes.push_back(g.insert_node(i));

  EXPECT_EQ(g.get_num_nodes(), 100);
  for (int i = 0; i < 100; ++i)
    EXPECT_EQ(nodes[i]->get_info(), i);
}

TEST_F(GraphBasicTest, InsertArcBetweenTwoNodes)
{
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto a = g.insert_arc(n1, n2, 1.5);

  EXPECT_NE(a, nullptr);
  EXPECT_EQ(a->get_info(), 1.5);
  EXPECT_EQ(g.get_num_arcs(), 1);
  EXPECT_EQ(g.get_src_node(a), n1);
  EXPECT_EQ(g.get_tgt_node(a), n2);
}

TEST_F(GraphBasicTest, InsertSelfLoop)
{
  auto n = g.insert_node(1);
  auto a = g.insert_arc(n, n, 0.0);

  EXPECT_NE(a, nullptr);
  EXPECT_EQ(g.get_num_arcs(), 1);
  EXPECT_EQ(g.get_src_node(a), n);
  EXPECT_EQ(g.get_tgt_node(a), n);
}

// =============================================================================
// Node Removal Tests
// =============================================================================

class GraphNodeRemovalTest : public Test
{
protected:
  Graph g;

  void SetUp() override
  {
    for (int i = 0; i < 5; ++i)
      g.insert_node(i);
  }
};

TEST_F(GraphNodeRemovalTest, RemoveSingleNode)
{
  auto n = g.get_first_node();
  g.remove_node(n);
  EXPECT_EQ(g.get_num_nodes(), 4);
}

TEST_F(GraphNodeRemovalTest, RemoveNodeWithArcs)
{
  vector<Graph::Node*> nodes;
  for (auto it = g.get_node_it(); it.has_curr(); it.next())
    nodes.push_back(it.get_curr());

  g.insert_arc(nodes[0], nodes[1], 1.0);
  g.insert_arc(nodes[0], nodes[2], 2.0);
  g.insert_arc(nodes[1], nodes[2], 3.0);

  EXPECT_EQ(g.get_num_arcs(), 3);
  g.remove_node(nodes[0]);
  EXPECT_EQ(g.get_num_nodes(), 4);
  EXPECT_EQ(g.get_num_arcs(), 1);
}

TEST_F(GraphNodeRemovalTest, RemoveAllNodes)
{
  while (g.get_num_nodes() > 0)
    g.remove_node(g.get_first_node());

  EXPECT_EQ(g.get_num_nodes(), 0);
  EXPECT_EQ(g.get_num_arcs(), 0);
}

// =============================================================================
// Arc Removal Tests
// =============================================================================

class GraphArcRemovalTest : public Test
{
protected:
  Graph g;
  Graph::Node *n1, *n2, *n3;
  Graph::Arc *a1, *a2, *a3;

  void SetUp() override
  {
    n1 = g.insert_node(1);
    n2 = g.insert_node(2);
    n3 = g.insert_node(3);
    a1 = g.insert_arc(n1, n2, 1.0);
    a2 = g.insert_arc(n2, n3, 2.0);
    a3 = g.insert_arc(n1, n3, 3.0);
  }
};

TEST_F(GraphArcRemovalTest, RemoveSingleArc)
{
  g.remove_arc(a1);
  EXPECT_EQ(g.get_num_arcs(), 2);
  EXPECT_EQ(g.get_num_nodes(), 3);
}

TEST_F(GraphArcRemovalTest, RemoveAllArcs)
{
  g.remove_arc(a1);
  g.remove_arc(a2);
  g.remove_arc(a3);
  EXPECT_EQ(g.get_num_arcs(), 0);
  EXPECT_EQ(g.get_num_nodes(), 3);
}

TEST_F(GraphArcRemovalTest, DisconnectAndReconnectArc)
{
  g.disconnect_arc(a1);
  EXPECT_EQ(g.get_num_arcs(), 2);

  g.connect_arc(a1);
  EXPECT_EQ(g.get_num_arcs(), 3);
  // Note: do not delete a1 here - the graph destructor will handle it
}

// =============================================================================
// Iterator Tests
// =============================================================================

class GraphIteratorTest : public Test
{
protected:
  Graph g;
  vector<Graph::Node*> nodes;
  vector<Graph::Arc*> arcs;

  void SetUp() override
  {
    for (int i = 0; i < 5; ++i)
      nodes.push_back(g.insert_node(i * 10));

    arcs.push_back(g.insert_arc(nodes[0], nodes[1], 0.1));
    arcs.push_back(g.insert_arc(nodes[1], nodes[2], 0.2));
    arcs.push_back(g.insert_arc(nodes[2], nodes[3], 0.3));
    arcs.push_back(g.insert_arc(nodes[3], nodes[4], 0.4));
    arcs.push_back(g.insert_arc(nodes[4], nodes[0], 0.5));
  }
};

TEST_F(GraphIteratorTest, NodeIteratorTraversesAllNodes)
{
  size_t count = 0;
  for (auto it = g.get_node_it(); it.has_curr(); it.next())
    ++count;

  EXPECT_EQ(count, 5);
}

TEST_F(GraphIteratorTest, ArcIteratorTraversesAllArcs)
{
  size_t count = 0;
  for (auto it = g.get_arc_it(); it.has_curr(); it.next())
    ++count;

  EXPECT_EQ(count, 5);
}

TEST_F(GraphIteratorTest, NodeArcIteratorTraversesAdjacentArcs)
{
  size_t count = 0;
  for (auto it = g.get_arc_it(nodes[0]); it.has_curr(); it.next())
    ++count;

  EXPECT_EQ(count, 2);
}

TEST_F(GraphIteratorTest, IteratorResetFirst)
{
  auto it = g.get_node_it();
  it.next();
  it.next();
  it.reset_first();
  EXPECT_TRUE(it.has_curr());
}

TEST_F(GraphIteratorTest, IteratorResetLast)
{
  auto it = g.get_node_it();
  it.reset_last();
  EXPECT_TRUE(it.has_curr());
}

// =============================================================================
// Filtered Iterator Tests
// =============================================================================

struct EvenNodeFilter
{
  bool operator()(Graph::Node *n) const noexcept
  {
    return n->get_info() % 20 == 0;
  }
};

struct HighWeightArcFilter
{
  bool operator()(Graph::Arc *a) const noexcept
  {
    return a->get_info() > 0.25;
  }
};

TEST_F(GraphIteratorTest, FilteredNodeIterator)
{
  size_t count = 0;
  for (Node_Iterator<Graph, EvenNodeFilter> it(g); it.has_curr(); it.next())
    ++count;

  EXPECT_EQ(count, 3);
}

TEST_F(GraphIteratorTest, FilteredArcIterator)
{
  size_t count = 0;
  for (Arc_Iterator<Graph, HighWeightArcFilter> it(g); it.has_curr(); it.next())
    ++count;

  EXPECT_EQ(count, 3);
}

// =============================================================================
// Search Tests
// =============================================================================

TEST_F(GraphIteratorTest, SearchArcBetweenNodes)
{
  auto arc = search_arc(g, nodes[0], nodes[1]);
  EXPECT_NE(arc, nullptr);
  EXPECT_EQ(arc->get_info(), 0.1);
}

TEST_F(GraphIteratorTest, SearchArcNotFound)
{
  auto arc = search_arc(g, nodes[0], nodes[2]);
  EXPECT_EQ(arc, nullptr);
}

TEST_F(GraphIteratorTest, SearchDirectedArc)
{
  auto arc = search_directed_arc(g, nodes[0], nodes[1]);
  EXPECT_NE(arc, nullptr);
}

// =============================================================================
// Graph Move Tests (Copy tests removed due to linker dependencies)
// =============================================================================

class GraphMoveTest : public Test
{
protected:
  Graph g;

  void SetUp() override
  {
    auto n1 = g.insert_node(1);
    auto n2 = g.insert_node(2);
    auto n3 = g.insert_node(3);
    g.insert_arc(n1, n2, 1.0);
    g.insert_arc(n2, n3, 2.0);
  }
};

TEST_F(GraphMoveTest, MoveConstructor)
{
  size_t orig_nodes = g.get_num_nodes();
  size_t orig_arcs = g.get_num_arcs();

  Graph moved(std::move(g));
  EXPECT_EQ(moved.get_num_nodes(), orig_nodes);
  EXPECT_EQ(moved.get_num_arcs(), orig_arcs);
  EXPECT_EQ(g.get_num_nodes(), 0);
  EXPECT_EQ(g.get_num_arcs(), 0);
}

TEST_F(GraphMoveTest, MoveAssignment)
{
  size_t orig_nodes = g.get_num_nodes();
  size_t orig_arcs = g.get_num_arcs();

  Graph moved;
  moved = std::move(g);
  EXPECT_EQ(moved.get_num_nodes(), orig_nodes);
  EXPECT_EQ(moved.get_num_arcs(), orig_arcs);
}

TEST_F(GraphMoveTest, SwapGraphs)
{
  Graph g2;
  auto n = g2.insert_node(100);
  g2.insert_arc(n, n, 0.5);

  size_t g1_nodes = g.get_num_nodes();
  size_t g2_nodes = g2.get_num_nodes();

  g.swap(g2);

  EXPECT_EQ(g.get_num_nodes(), g2_nodes);
  EXPECT_EQ(g2.get_num_nodes(), g1_nodes);
}

TEST_F(GraphMoveTest, SelfAssignment)
{
  size_t orig_nodes = g.get_num_nodes();
  size_t orig_arcs = g.get_num_arcs();

  g = g;  // Self-assignment should be safe

  EXPECT_EQ(g.get_num_nodes(), orig_nodes);
  EXPECT_EQ(g.get_num_arcs(), orig_arcs);
}

TEST_F(GraphMoveTest, CopyConstruction)
{
  Graph copy(g);

  EXPECT_EQ(copy.get_num_nodes(), g.get_num_nodes());
  EXPECT_EQ(copy.get_num_arcs(), g.get_num_arcs());

  // Verify deep copy: modifying copy doesn't affect original
  auto n = copy.insert_node(999);
  copy.insert_arc(n, n, 99.0);
  EXPECT_NE(copy.get_num_nodes(), g.get_num_nodes());
  EXPECT_NE(copy.get_num_arcs(), g.get_num_arcs());
}

TEST_F(GraphMoveTest, CopyAssignment)
{
  Graph copy;
  copy = g;

  EXPECT_EQ(copy.get_num_nodes(), g.get_num_nodes());
  EXPECT_EQ(copy.get_num_arcs(), g.get_num_arcs());
}

TEST_F(GraphMoveTest, CopyToNonEmptyGraph)
{
  // Create a non-empty target graph
  Graph target;
  for (int i = 0; i < 10; ++i)
    target.insert_node(i * 100);

  size_t orig_nodes = g.get_num_nodes();
  size_t orig_arcs = g.get_num_arcs();

  // Copy should replace contents, not append
  target = g;

  EXPECT_EQ(target.get_num_nodes(), orig_nodes);
  EXPECT_EQ(target.get_num_arcs(), orig_arcs);
}

// =============================================================================
// Path Tests
// =============================================================================

class PathTest : public Test
{
protected:
  Graph g;
  vector<Graph::Node*> nodes;
  vector<Graph::Arc*> arcs;

  void SetUp() override
  {
    for (int i = 0; i < 5; ++i)
      nodes.push_back(g.insert_node(i));

    arcs.push_back(g.insert_arc(nodes[0], nodes[1], 0.1));
    arcs.push_back(g.insert_arc(nodes[1], nodes[2], 0.2));
    arcs.push_back(g.insert_arc(nodes[2], nodes[3], 0.3));
    arcs.push_back(g.insert_arc(nodes[3], nodes[4], 0.4));
  }
};

TEST_F(PathTest, EmptyPathConstruction)
{
  Path<Graph> path(g);
  EXPECT_TRUE(path.is_empty());
  EXPECT_EQ(path.size(), 0);
}

TEST_F(PathTest, PathWithSingleNode)
{
  Path<Graph> path(g, nodes[0]);
  EXPECT_FALSE(path.is_empty());
  EXPECT_EQ(path.size(), 1);
  EXPECT_EQ(path.get_first_node(), nodes[0]);
  EXPECT_EQ(path.get_last_node(), nodes[0]);
}

TEST_F(PathTest, AppendArcToPath)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  EXPECT_EQ(path.size(), 2);
  EXPECT_EQ(path.get_first_node(), nodes[0]);
  EXPECT_EQ(path.get_last_node(), nodes[1]);
}

TEST_F(PathTest, AppendNodeToPath)
{
  Path<Graph> path(g, nodes[0]);
  path.append(nodes[1]);
  EXPECT_EQ(path.size(), 2);
  EXPECT_EQ(path.get_last_node(), nodes[1]);
}

TEST_F(PathTest, InsertArcToPath)
{
  Path<Graph> path(g, nodes[1]);
  path.insert(arcs[0]);
  EXPECT_EQ(path.size(), 2);
  EXPECT_EQ(path.get_first_node(), nodes[0]);
}

TEST_F(PathTest, InsertNodeToPath)
{
  Path<Graph> path(g, nodes[1]);
  path.insert(nodes[0]);
  EXPECT_EQ(path.size(), 2);
  EXPECT_EQ(path.get_first_node(), nodes[0]);
}

TEST_F(PathTest, BuildFullPath)
{
  Path<Graph> path(g, nodes[0]);
  for (size_t i = 0; i < arcs.size(); ++i)
    path.append(arcs[i]);

  EXPECT_EQ(path.size(), 5);
  EXPECT_EQ(path.get_first_node(), nodes[0]);
  EXPECT_EQ(path.get_last_node(), nodes[4]);
}

TEST_F(PathTest, FirstAndLastArc)
{
  Path<Graph> path(g, nodes[0]);
  EXPECT_THROW(path.get_last_arc(), std::domain_error);

  for (size_t i = 0; i < arcs.size(); ++i)
    path.append(arcs[i]);

  const Path<Graph> & cpath = path;
  EXPECT_EQ(cpath.get_first_arc(), arcs[0]);
  EXPECT_EQ(cpath.get_last_arc(), arcs[3]);
}

TEST_F(PathTest, PathContainsNode)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  EXPECT_TRUE(path.contains_node(nodes[0]));
  EXPECT_TRUE(path.contains_node(nodes[1]));
  EXPECT_TRUE(path.contains_node(nodes[2]));
  EXPECT_FALSE(path.contains_node(nodes[3]));
}

TEST_F(PathTest, PathContainsArc)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  EXPECT_TRUE(path.contains_arc(arcs[0]));
  EXPECT_TRUE(path.contains_arc(arcs[1]));
  EXPECT_FALSE(path.contains_arc(arcs[2]));
}

TEST_F(PathTest, PathIterator)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  size_t node_count = 0;
  for (typename Path<Graph>::Iterator it(path); it.has_current_node(); it.next())
    ++node_count;

  EXPECT_EQ(node_count, 3);
}

// On the last node both threw overflow_error, instead of giving no arc
TEST_F(PathTest, PairsAndTuplesOfEachNode)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  Path<Graph>::Iterator it(path);
  for (size_t i = 0; i < 3; ++i, it.next())
    {
      SCOPED_TRACE(testing::Message() << "node " << i);
      Graph::Arc * const arc = i < 2 ? arcs[i] : nullptr;
      EXPECT_EQ(it.get_pair(), std::make_pair(nodes[i], arc));
      EXPECT_EQ(it.get_tuple(), std::make_tuple(nodes[i], arc));
      EXPECT_EQ(it.get_tuple_ne(), it.get_tuple());
    }
  EXPECT_THROW((void) it.get_pair(), std::overflow_error);
  EXPECT_THROW((void) it.get_tuple(), std::overflow_error);

  const Path<Graph> empty(g);
  EXPECT_THROW((void) Path<Graph>::Iterator(empty).get_pair(), std::overflow_error);
  EXPECT_THROW((void) Path<Graph>::Iterator(empty).get_tuple(), std::overflow_error);
}

TEST_F(PathTest, PathNodesList)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  auto node_list = path.nodes();
  EXPECT_EQ(node_list.size(), 3);
}

TEST_F(PathTest, PathArcsList)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  auto arc_list = path.arcs();
  EXPECT_EQ(arc_list.size(), 2);
}

TEST_F(PathTest, PathCopyConstruction)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  Path<Graph> copy(path);
  EXPECT_EQ(copy.size(), path.size());
}

// On a path with nodes it added another one, without an arc to it
TEST_F(PathTest, InitLeavesThePathWithItsFirstNodeAlone)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.init(nodes[2]);
  EXPECT_TRUE(path.check());
  EXPECT_EQ(path.size(), 1u);
  EXPECT_EQ(path.get_first_node(), nodes[2]);
  path.append(arcs[2]);
  EXPECT_TRUE(path.check());
  EXPECT_EQ(path.get_last_node(), nodes[3]);
}

// A path without a graph, as an attribute that gets one later, threw
// domain_error when it was assigned one
TEST_F(PathTest, AssignmentToAPathWithoutAGraph)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);

  Path<Graph> copy;
  copy = path;
  EXPECT_TRUE(copy.inside_graph(g));
  EXPECT_TRUE(copy == path);

  const Path<Graph> & same = copy;
  copy = same;
  EXPECT_TRUE(copy == path);

  const Path<Graph> none;
  copy = none;
  EXPECT_TRUE(copy.is_empty());
  copy = path;
  EXPECT_TRUE(copy == path);
}

TEST_F(PathTest, PathMoveConstruction)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  size_t orig_size = path.size();
  Path<Graph> moved(std::move(path));
  EXPECT_EQ(moved.size(), orig_size);
}

TEST_F(PathTest, RemoveLastNode)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  auto removed = path.remove_last_node();
  EXPECT_EQ(removed, nodes[2]);
  EXPECT_EQ(path.size(), 2);
}

// Removing the only node threw underflow_error, after it was removed
TEST_F(PathTest, RemoveTheOnlyNode)
{
  Path<Graph> path(g, nodes[0]);

  EXPECT_EQ(path.remove_last_node(), nodes[0]);
  EXPECT_TRUE(path.is_empty());
  EXPECT_THROW(path.remove_last_node(), std::underflow_error);
}

TEST_F(PathTest, RemoveFirstNode)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  auto removed = path.remove_first_node();
  EXPECT_EQ(removed, nodes[0]);
  EXPECT_EQ(path.size(), 2);
}

TEST_F(PathTest, IsCycle)
{
  auto loop_arc = g.insert_arc(nodes[4], nodes[0], 0.5);

  Path<Graph> path(g, nodes[0]);
  for (auto a : arcs)
    path.append(a);
  path.append(loop_arc);

  EXPECT_TRUE(path.is_cycle());
}

TEST_F(PathTest, IsNotCycle)
{
  Path<Graph> path(g, nodes[0]);
  path.append(arcs[0]);
  path.append(arcs[1]);

  EXPECT_FALSE(path.is_cycle());
}

// A path built without a graph takes one, empty or from a node, and so does
// one whose node init() set without a graph, which is emptied; a path with
// nodes is emptied when it takes another graph. set_graph() threw that the
// graph had not been specified, so that a path built without a graph could
// never take one
TEST_F(PathTest, APathWithoutAGraphTakesOne)
{
  Path<Graph> path;
  EXPECT_NO_THROW(path.set_graph(g));
  EXPECT_TRUE(path.inside_graph(g));
  EXPECT_TRUE(path.is_empty());

  Path<Graph> from_a_node;
  EXPECT_NO_THROW(from_a_node.set_graph(g, nodes[0]));
  EXPECT_TRUE(from_a_node.inside_graph(g));
  ASSERT_EQ(from_a_node.size(), 1u);
  EXPECT_EQ(from_a_node.get_first_node(), nodes[0]);
  from_a_node.append(arcs[0]);
  EXPECT_EQ(from_a_node.get_last_node(), nodes[1]);

  Path<Graph> started;
  started.init(nodes[2]);
  EXPECT_NO_THROW(started.set_graph(g));
  EXPECT_TRUE(started.inside_graph(g));
  EXPECT_TRUE(started.is_empty());

  Graph other;
  auto p = other.insert_node(7);
  from_a_node.set_graph(other, p);
  EXPECT_TRUE(from_a_node.inside_graph(other));
  ASSERT_EQ(from_a_node.size(), 1u);
  EXPECT_EQ(from_a_node.get_first_node(), p);
}

// =============================================================================
// Directed Path Tests
// =============================================================================

class DirectedPathTest : public Test
{
protected:
  TestDigraph dg;
  vector<TestDigraph::Node*> nodes;
  vector<TestDigraph::Arc*> arcs;

  void SetUp() override
  {
    for (int i = 0; i < 5; ++i)
      nodes.push_back(dg.insert_node(i));

    arcs.push_back(dg.insert_arc(nodes[0], nodes[1], 0.1));
    arcs.push_back(dg.insert_arc(nodes[1], nodes[2], 0.2));
    arcs.push_back(dg.insert_arc(nodes[2], nodes[3], 0.3));
    arcs.push_back(dg.insert_arc(nodes[3], nodes[4], 0.4));
  }
};

TEST_F(DirectedPathTest, AppendDirectedNode)
{
  Path<TestDigraph> path(dg, nodes[0]);
  path.append_directed(nodes[1]);
  EXPECT_EQ(path.size(), 2);
  EXPECT_EQ(path.get_last_node(), nodes[1]);
}

TEST_F(DirectedPathTest, AppendDirectedArc)
{
  Path<TestDigraph> path(dg, nodes[0]);
  path.append_directed(arcs[0]);
  EXPECT_EQ(path.size(), 2);
  EXPECT_EQ(path.get_last_node(), nodes[1]);
}

TEST_F(DirectedPathTest, InsertDirectedNode)
{
  Path<TestDigraph> path(dg, nodes[1]);
  path.insert_directed(nodes[0]);
  EXPECT_EQ(path.size(), 2);
  EXPECT_EQ(path.get_first_node(), nodes[0]);
}

TEST_F(DirectedPathTest, InsertDirectedArc)
{
  Path<TestDigraph> path(dg, nodes[1]);
  path.insert_directed(arcs[0]);
  EXPECT_EQ(path.size(), 2);
  EXPECT_EQ(path.get_first_node(), nodes[0]);
}

// =============================================================================
// Exception Tests
// =============================================================================

class GraphExceptionTest : public Test
{
protected:
  Graph g;
};

TEST_F(GraphExceptionTest, GetFirstNodeOnEmptyGraphThrows)
{
  EXPECT_THROW(g.get_first_node(), std::range_error);
}

TEST_F(GraphExceptionTest, GetFirstArcOnEmptyGraphThrows)
{
  g.insert_node(1);
  EXPECT_THROW(g.get_first_arc(), std::range_error);
}

TEST_F(GraphExceptionTest, PathAppendOnEmptyPathThrows)
{
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto a = g.insert_arc(n1, n2, 1.0);

  Path<Graph> path(g);
  EXPECT_THROW(path.append(a), std::domain_error);
}

TEST_F(GraphExceptionTest, PathAppendInvalidArcThrows)
{
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  auto a = g.insert_arc(n2, n3, 1.0);

  Path<Graph> path(g, n1);
  EXPECT_THROW(path.append(a), std::invalid_argument);
}

TEST_F(GraphExceptionTest, PathInsertOnEmptyPathThrows)
{
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto a = g.insert_arc(n1, n2, 1.0);

  Path<Graph> path(g);
  EXPECT_THROW(path.insert(a), std::domain_error);
}

// =============================================================================
// Digraph-specific Tests
// =============================================================================

class DigraphTest : public Test
{
protected:
  TestDigraph dg;
  vector<TestDigraph::Node*> nodes;
  vector<TestDigraph::Arc*> arcs;

  void SetUp() override
  {
    for (int i = 0; i < 4; ++i)
      nodes.push_back(dg.insert_node(i));

    arcs.push_back(dg.insert_arc(nodes[0], nodes[1], 1.0));
    arcs.push_back(dg.insert_arc(nodes[1], nodes[2], 2.0));
    arcs.push_back(dg.insert_arc(nodes[2], nodes[3], 3.0));
    arcs.push_back(dg.insert_arc(nodes[0], nodes[2], 4.0));
  }
};

TEST_F(DigraphTest, NodeDegrees)
{
  // Count outgoing arcs manually
  size_t out_count_0 = 0;
  for (auto it = dg.get_arc_it(nodes[0]); it.has_curr(); it.next())
    if (dg.get_src_node(it.get_curr()) == nodes[0])
      ++out_count_0;
  EXPECT_EQ(out_count_0, 2);

  // Node 3 has no outgoing arcs
  size_t out_count_3 = 0;
  for (auto it = dg.get_arc_it(nodes[3]); it.has_curr(); it.next())
    if (dg.get_src_node(it.get_curr()) == nodes[3])
      ++out_count_3;
  EXPECT_EQ(out_count_3, 0);
}

TEST_F(DigraphTest, TraverseArcsFromNode)
{
  size_t count = 0;
  for (auto it = dg.get_arc_it(nodes[0]); it.has_curr(); it.next())
    ++count;

  EXPECT_EQ(count, 2);
}

TEST_F(DigraphTest, ArcDirection)
{
  // Verify arc direction
  EXPECT_EQ(dg.get_src_node(arcs[0]), nodes[0]);
  EXPECT_EQ(dg.get_tgt_node(arcs[0]), nodes[1]);
}

// =============================================================================
// Functional Operations Tests
// =============================================================================

class GraphFunctionalTest : public Test
{
protected:
  Graph g;
  vector<Graph::Node*> nodes;

  void SetUp() override
  {
    for (int i = 1; i <= 5; ++i)
      nodes.push_back(g.insert_node(i * 10));

    g.insert_arc(nodes[0], nodes[1], 1.0);
    g.insert_arc(nodes[1], nodes[2], 2.0);
    g.insert_arc(nodes[2], nodes[3], 3.0);
    g.insert_arc(nodes[3], nodes[4], 4.0);
  }
};

TEST_F(GraphFunctionalTest, ForEachNode)
{
  int sum = 0;
  for_each_node<Graph>(g, [&sum](Graph::Node *n) { sum += n->get_info(); });
  EXPECT_EQ(sum, 150);
}

TEST_F(GraphFunctionalTest, ForEachArc)
{
  double sum = 0;
  for_each_arc<Graph>(g, [&sum](Graph::Arc *a) { sum += a->get_info(); });
  EXPECT_EQ(sum, 10.0);
}

TEST_F(GraphFunctionalTest, ForallNode)
{
  bool all_positive = forall_node<Graph>(g, [](Graph::Node *n) {
    return n->get_info() > 0;
  });
  EXPECT_TRUE(all_positive);
}

TEST_F(GraphFunctionalTest, ForallArc)
{
  bool all_positive = forall_arc<Graph>(g, [](Graph::Arc *a) {
    return a->get_info() > 0;
  });
  EXPECT_TRUE(all_positive);
}

TEST_F(GraphFunctionalTest, FoldlNodes)
{
  int sum = foldl_nodes<Graph, int>(g, 0, [](const int & acc, Graph::Node *n) {
    return acc + n->get_info();
  });
  EXPECT_EQ(sum, 150);
}

TEST_F(GraphFunctionalTest, FoldlArcs)
{
  double sum = foldl_arcs<Graph, double>(g, 0.0, [](const double & acc, Graph::Arc *a) {
    return acc + a->get_info();
  });
  EXPECT_EQ(sum, 10.0);
}

// =============================================================================
// Find Path Tests
// =============================================================================

TEST_F(GraphFunctionalTest, FindPathDepthFirst)
{
  auto path = find_path_depth_first(g, nodes[0], nodes[4]);
  EXPECT_FALSE(path.is_empty());
  EXPECT_EQ(path.get_first_node(), nodes[0]);
  EXPECT_EQ(path.get_last_node(), nodes[4]);
}

TEST_F(GraphFunctionalTest, FindPathDepthFirstNotFound)
{
  Graph g2;
  auto n1 = g2.insert_node(1);
  auto n2 = g2.insert_node(2);

  auto path = find_path_depth_first(g2, n1, n2);
  EXPECT_TRUE(path.is_empty());
}

// =============================================================================
// Stress Tests
// =============================================================================

class GraphStressTest : public Test
{
protected:
  Graph g;
  static constexpr size_t NUM_NODES = 1000;
  static constexpr size_t NUM_ARCS = 5000;
};

TEST_F(GraphStressTest, InsertManyNodes)
{
  for (size_t i = 0; i < NUM_NODES; ++i)
    g.insert_node(static_cast<int>(i));

  EXPECT_EQ(g.get_num_nodes(), NUM_NODES);
}

TEST_F(GraphStressTest, InsertManyArcs)
{
  vector<Graph::Node*> nodes;
  for (size_t i = 0; i < NUM_NODES; ++i)
    nodes.push_back(g.insert_node(static_cast<int>(i)));

  std::mt19937 rng(42);
  std::uniform_int_distribution<size_t> dist(0, NUM_NODES - 1);

  for (size_t i = 0; i < NUM_ARCS; ++i)
  {
    size_t src = dist(rng);
    size_t tgt = dist(rng);
    g.insert_arc(nodes[src], nodes[tgt], static_cast<double>(i));
  }

  EXPECT_EQ(g.get_num_arcs(), NUM_ARCS);
}

TEST_F(GraphStressTest, InsertAndRemoveManyNodes)
{
  vector<Graph::Node*> nodes;
  for (size_t i = 0; i < 100; ++i)
    nodes.push_back(g.insert_node(static_cast<int>(i)));

  EXPECT_EQ(g.get_num_nodes(), 100);

  // Remove half
  for (size_t i = 0; i < 50; ++i)
    g.remove_node(nodes[i]);

  EXPECT_EQ(g.get_num_nodes(), 50);
}

// =============================================================================
// Sorting Tests
// =============================================================================

TEST_F(GraphFunctionalTest, SortNodes)
{
  g.sort_nodes([](Graph::Node *a, Graph::Node *b) {
    return a->get_info() > b->get_info();
  });

  auto it = g.get_node_it();
  int prev = it.get_curr()->get_info();
  it.next();

  while (it.has_curr())
  {
    EXPECT_GE(prev, it.get_curr()->get_info());
    prev = it.get_curr()->get_info();
    it.next();
  }
}

TEST_F(GraphFunctionalTest, SortArcs)
{
  g.sort_arcs([](Graph::Arc *a, Graph::Arc *b) {
    return a->get_info() > b->get_info();
  });

  auto it = g.get_arc_it();
  double prev = it.get_curr()->get_info();
  it.next();

  while (it.has_curr())
  {
    EXPECT_GE(prev, it.get_curr()->get_info());
    prev = it.get_curr()->get_info();
    it.next();
  }
}

namespace
{
  // A comparison of arcs that throws at its call number fail_at
  struct Failing_Arc_Cmp
  {
    int * calls;
    int fail_at;

    bool operator()(Graph::Arc *a, Graph::Arc *b) const
    {
      if (++*calls == fail_at)
        throw std::runtime_error("comparison failed");
      return a->get_info() < b->get_info();
    }
  };

  struct Nothrow_Arc_Cmp
  {
    bool operator()(Graph::Arc *a, Graph::Arc *b) const noexcept
    {
      return a->get_info() < b->get_info();
    }
  };
}

// sort_nodes() and sort_arcs() were noexcept, so a comparison that threw
// ended the program; mergesort() of a list leaves its elements spread over
// lists of its own when the comparison throws, so the graph lost its arcs
TEST_F(GraphFunctionalTest, SortArcsKeepsEveryArcIfTheComparisonThrows)
{
  std::vector<Graph::Arc *> arcs;
  for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
    arcs.push_back(it.get_curr());
  ASSERT_GE(arcs.size(), 4u);
  std::sort(arcs.begin(), arcs.end());

  int calls = 0;
  g.sort_arcs(Failing_Arc_Cmp{&calls, 0});
  const int total = calls;
  for (int k = 1; k <= total; ++k)
    {
      calls = 0;
      EXPECT_THROW(g.sort_arcs(Failing_Arc_Cmp{&calls, k}), std::runtime_error);
      std::vector<Graph::Arc *> now;
      for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
        now.push_back(it.get_curr());
      std::sort(now.begin(), now.end());
      EXPECT_EQ(now, arcs) << "call " << k;
      EXPECT_EQ(g.get_num_arcs(), arcs.size());
    }

  g.sort_arcs(Nothrow_Arc_Cmp());
  double prev = -1;
  for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
    {
      EXPECT_LE(prev, it.get_curr()->get_info());
      prev = it.get_curr()->get_info();
    }

  Failing_Arc_Cmp failing{&calls, 0};
  Nothrow_Arc_Cmp nothrow;
  static_assert(not noexcept(g.sort_arcs(failing)));
  static_assert(noexcept(g.sort_arcs(nothrow)));
}

// get_control_bits() of a node returned what reset() returns, void, so it
// did not compile, and it would have cleared the bits
TEST(GraphCommonTest, GetControlBitsOfANode)
{
  Graph g;
  auto p = g.insert_node(1);
  NODE_BITS(p).set_bit(Aleph::Depth_First, true);
  Bit_Fields & bits = g.get_control_bits(p);
  EXPECT_TRUE(bits.get_bit(Aleph::Depth_First));
  bits.set_bit(Aleph::Breadth_First, true);
  EXPECT_TRUE(IS_NODE_VISITED(p, Aleph::Breadth_First));
  EXPECT_TRUE(IS_NODE_VISITED(p, Aleph::Depth_First));
}

namespace
{
  // A payload that its constructor takes by moving a unique_ptr
  struct Owned
  {
    std::unique_ptr<int> value;
    Owned() = default;
    explicit Owned(std::unique_ptr<int> v) noexcept : value(std::move(v)) {}
    Owned(Owned &&) noexcept = default;
    Owned & operator=(Owned &&) noexcept = default;
    Owned(const Owned & o) : value(o.value ? std::make_unique<int>(*o.value) : nullptr) {}
    Owned & operator=(const Owned & o)
    {
      value = o.value ? std::make_unique<int>(*o.value) : nullptr;
      return *this;
    }
  };

  // A payload whose copy throws on demand
  struct Fragile
  {
    static inline bool fail = false;
    int value = 0;
    Fragile() = default;
    explicit Fragile(int v) noexcept : value(v) {}
    Fragile(const Fragile & f) : value(f.value)
    {
      if (fail)
        throw std::runtime_error("copy failed");
    }
    Fragile & operator=(const Fragile &) = default;
  };
}

// emplace_node() and emplace_arc() gave their arguments as lvalues, so an
// argument that can only be moved, as a unique_ptr, did not compile
TEST(GraphCommonTest, EmplaceForwardsItsArguments)
{
  List_Graph<Graph_Node<Owned>, Graph_Arc<Owned>> g;
  auto a = g.emplace_node(std::make_unique<int>(1));
  auto b = g.emplace_node(std::make_unique<int>(2));
  auto arc = g.emplace_arc(a, b, std::make_unique<int>(3));
  EXPECT_EQ(*a->get_info().value, 1);
  EXPECT_EQ(*b->get_info().value, 2);
  EXPECT_EQ(*arc->get_info().value, 3);
}

// The constructors of nodes and arcs that copy their data were noexcept, so
// a copy that threw ended the program
TEST(GraphNodeTest, ACopyOfTheDataThatThrowsReachesTheCaller)
{
  static_assert(std::is_nothrow_constructible_v<Graph_Node<int>, const int &>);
  static_assert(std::is_nothrow_constructible_v<Graph_Arc<int>, const int &>);
  static_assert(not std::is_nothrow_constructible_v<Graph_Node<Fragile>,
                                                     const Fragile &>);
  static_assert(not std::is_nothrow_constructible_v<Graph_Arc<Fragile>,
                                                     const Fragile &>);

  List_Graph<Graph_Node<Fragile>, Graph_Arc<Fragile>> g;
  const Fragile one(1), two(2);
  auto a = g.insert_node(one);
  auto b = g.insert_node(two);
  Fragile::fail = true;
  EXPECT_THROW(g.insert_node(one), std::runtime_error);
  EXPECT_THROW(g.insert_arc(a, b, two), std::runtime_error);
  Fragile::fail = false;
  EXPECT_EQ(g.get_num_nodes(), 2u);
  EXPECT_EQ(g.get_num_arcs(), 0u);
}

namespace
{
  struct Not_Three
  {
    bool operator()(Graph::Node * p) const noexcept { return p->get_info() != 3; }
  };

  struct Not_One
  {
    bool operator()(Graph::Arc * a) const noexcept { return a->get_info() != 1; }
  };

  template <class G>
  std::vector<double> arc_infos(const G & g)
  {
    std::vector<double> infos;
    for (typename G::Arc_Iterator it(g); it.has_curr(); it.next_ne())
      infos.push_back(it.get_curr()->get_info());
    std::sort(infos.begin(), infos.end());
    return infos;
  }
}

// Copy_Graph copied every arc that the arc filter shows: an arc to a node
// that the node filter hides took a null image, and the copy aborted. It
// copies the arcs between the nodes that it shows.
TEST(CopyGraphTest, CopiesTheArcsBetweenTheNodesThatItShows)
{
  Graph g;
  auto a = g.insert_node(1);
  auto b = g.insert_node(2);
  auto c = g.insert_node(3);
  g.insert_arc(a, b, 1);
  g.insert_arc(b, c, 2);
  g.insert_arc(c, a, 3);
  g.insert_arc(a, a, 4);

  Graph tgt;
  Copy_Graph<Graph, Not_Three>(Dft_Show_Arc<Graph>(), Not_Three())(tgt, g);
  EXPECT_EQ(tgt.get_num_nodes(), 2u);
  EXPECT_EQ(arc_infos(tgt), (std::vector<double>{1, 4}));
  EXPECT_EQ(mapped_node<Graph>(a)->get_info(), 1);
  EXPECT_EQ(mapped_node<Graph>(b)->get_info(), 2);
  EXPECT_EQ(mapped_node<Graph>(c), nullptr);

  Copy_Graph<Graph, Not_Three, Not_One>(Not_One(), Not_Three())(tgt, g, false);
  EXPECT_EQ(tgt.get_num_nodes(), 2u);
  EXPECT_EQ(arc_infos(tgt), (std::vector<double>{4}));

  // a digraph keeps the sense of the arcs
  TestDigraph dg;
  auto x = dg.insert_node(1);
  auto y = dg.insert_node(2);
  auto z = dg.insert_node(3);
  dg.insert_arc(y, x, 1);
  dg.insert_arc(x, z, 2);
  dg.insert_arc(z, y, 3);
  struct Digraph_Not_Three
  {
    bool operator()(TestDigraph::Node * p) const noexcept { return p->get_info() != 3; }
  };
  TestDigraph dtgt;
  Copy_Graph<TestDigraph, Digraph_Not_Three>(Dft_Show_Arc<TestDigraph>(),
                                             Digraph_Not_Three())(dtgt, dg);
  ASSERT_EQ(dtgt.get_num_arcs(), 1u);
  auto arc = dtgt.get_first_arc();
  EXPECT_EQ(dtgt.get_src_node(arc)->get_info(), 2);
  EXPECT_EQ(dtgt.get_tgt_node(arc)->get_info(), 1);
}

namespace
{
  template <class A, class B>
  constexpr bool can_swap = requires (A & a, B & b) { a.swap(b); };

  template <class A, class B>
  constexpr bool can_move_to = requires (A & a, B && b) { a = std::move(b); };

  /// A class that is only declared
  struct Unknown;
}

// A digraph took the swap of its base graph, which also takes an undirected
// graph: the digraph was left with the arcs and the flag of the other one
TEST(DigraphSwap, SwapsOnlyWithADigraph)
{
  static_assert(can_swap<TestDigraph, TestDigraph>);
  static_assert(not can_swap<TestDigraph, Graph>);
  static_assert(can_swap<Graph, Graph>);

  TestDigraph a, b;
  auto p = a.insert_node(1);
  auto q = a.insert_node(2);
  a.insert_arc(p, q, 1.0);
  b.insert_node(3);

  a.swap(b);
  EXPECT_TRUE(a.is_digraph());
  EXPECT_TRUE(b.is_digraph());
  EXPECT_EQ(a.get_num_nodes(), 1u);
  EXPECT_EQ(b.get_num_nodes(), 2u);
  EXPECT_EQ(b.get_num_arcs(), 1u);
  EXPECT_EQ(b.get_num_arcs(p), 1u);
  EXPECT_EQ(b.get_num_arcs(q), 0u); // a directed arc is only in its source

  TestDigraph moved(std::move(b));
  EXPECT_TRUE(moved.is_digraph());
  EXPECT_EQ(moved.get_num_arcs(), 1u);
}

// A graph of an undirected type that set_digraph() marks as directed, as
// Random_Digraph does with its graph, links its arcs as a digraph, so its
// flag goes with them: a move from such a graph aborted, on an assertion
// that both graphs of a swap had the same flag
template <class G>
struct DirectedFlag : public ::testing::Test {};

using Undirected_Graph_Kinds =
  ::testing::Types<List_Graph<Graph_Node<int>, Graph_Arc<int>>,
                   List_SGraph<Graph_Snode<int>, Graph_Sarc<int>>,
                   Array_Graph<Graph_Anode<int>, Graph_Aarc<int>>>;
TYPED_TEST_SUITE(DirectedFlag, Undirected_Graph_Kinds);

TYPED_TEST(DirectedFlag, GoesWithTheArcs)
{
  using G = TypeParam;
  G g;
  g.set_digraph(true);
  auto p = g.insert_node(1);
  auto q = g.insert_node(2);
  auto pq = g.insert_arc(p, q, 0);
  ASSERT_EQ(g.get_num_arcs(q), 0u); // a directed arc is only in its source

  G moved(std::move(g));
  EXPECT_TRUE(moved.is_digraph());
  EXPECT_EQ(moved.get_num_arcs(), 1u);
  EXPECT_EQ(g.get_num_nodes(), 0u);

  G other;
  other.insert_node(3);
  other = std::move(moved);
  EXPECT_TRUE(other.is_digraph());
  EXPECT_FALSE(moved.is_digraph()); // it has what other had
  EXPECT_EQ(moved.get_num_nodes(), 1u);

  G undirected;
  auto r = undirected.insert_node(4);
  auto s = undirected.insert_node(5);
  auto rs = undirected.insert_arc(r, s, 0);
  undirected.swap(other);
  ASSERT_TRUE(undirected.is_digraph());
  ASSERT_FALSE(other.is_digraph());
  EXPECT_EQ(other.get_num_arcs(s), 1u); // an undirected arc is in both nodes

  // each one removes its arc as its flag says
  undirected.remove_arc(pq);
  other.remove_arc(rs);
  EXPECT_EQ(undirected.get_num_arcs(), 0u);
  EXPECT_EQ(undirected.get_num_arcs(p), 0u);
  EXPECT_EQ(other.get_num_arcs(), 0u);
  EXPECT_EQ(other.get_num_arcs(r), 0u);
  EXPECT_EQ(other.get_num_arcs(s), 0u);
}

// A graph swapped with a digraph, which was left saying that it was not
// directed, and its next arcs went in the lists of both ends; and so was one
// that was moved to a graph. Now the swap does not compile, and the digraph
// is left empty, and directed
TYPED_TEST(DirectedFlag, StaysWithTheDigraph)
{
  using G = TypeParam;
  using D = Digraph<G>;
  struct Derived : D {};
  static_assert(can_swap<G, G> and can_swap<D, D>);
  static_assert(not can_swap<G, D> and not can_swap<D, G>);
  static_assert(not can_swap<G, Derived>);

  // The digraph that is moved is one that the graph can reach
  struct Hidden : private D {};
  static_assert(can_move_to<G, G> and can_move_to<G, D> and can_move_to<G, Derived> and can_move_to<G, const D>);
  static_assert(not can_move_to<G, Hidden> and not can_move_to<G, Unknown> and not can_move_to<G, int>);

  auto fill = [] (D & d)
    {
      auto p = d.insert_node(1);
      auto q = d.insert_node(2);
      d.insert_arc(p, q, 1);
      EXPECT_EQ(d.get_num_arcs(p), 1u);
      EXPECT_EQ(d.get_num_arcs(q), 0u); // a directed arc is only in its source
    };
  auto expect_moved = [&fill] (G & g, D & d)
    {
      EXPECT_TRUE(g.is_digraph()); // as its arcs are
      EXPECT_EQ(g.get_num_nodes(), 2u);
      EXPECT_EQ(g.get_num_arcs(), 1u);
      EXPECT_TRUE(d.is_digraph());
      EXPECT_EQ(d.get_num_nodes(), 0u);
      EXPECT_EQ(d.get_num_arcs(), 0u);
      fill(d);
    };

  D d;
  fill(d);
  G g(std::move(d));
  expect_moved(g, d);

  G h;
  auto loop = h.insert_node(3);
  h.insert_arc(loop, loop, 1);
  h = std::move(d);
  expect_moved(h, d);

  G & same = h;
  h = std::move(same);
  EXPECT_EQ(h.get_num_nodes(), 2u);
  EXPECT_EQ(h.get_num_arcs(), 1u);

  // A digraph that does not change is copied, as before
  const D fixed(std::move(d));
  for (const bool directed : {false, true})
    {
      G copy;
      copy.set_digraph(directed);
      copy.get_cookie() = &copy;
      copy = std::move(fixed);
      EXPECT_EQ(copy.is_digraph(), directed); // as it was
      EXPECT_EQ(copy.get_cookie(), &copy);
      EXPECT_EQ(copy.get_num_arcs(), 1u);
      EXPECT_EQ(fixed.get_num_arcs(), 1u);
    }
}

// A graph that a class takes as its base does not give it a constructor
// from a digraph: a network has to count the arcs of its nodes
TEST(DigraphSwap, ANetworkIsNotBuiltFromADigraph)
{
  using Net = Net_Graph<Net_Node<int>, Net_Arc<int, int>>;
  using Net_Digraph = Digraph<Array_Graph<Net_Node<int>, Net_Arc<int, int>>>;
  static_assert(not std::is_constructible_v<Net, Net_Digraph>);
  static_assert(not std::is_assignable_v<Net &, Net_Digraph>);
  static_assert(std::is_move_constructible_v<Net>);
}

// =============================================================================
// Clear Graph Tests
// =============================================================================

TEST_F(GraphFunctionalTest, ClearGraph)
{
  clear_graph(g);
  EXPECT_EQ(g.get_num_nodes(), 0);
  EXPECT_EQ(g.get_num_arcs(), 0);
}

// =============================================================================
// C++20 Concepts Tests
// =============================================================================

// Compile-time verification that iterators satisfy concepts
static_assert(BasicGraphIterator<Graph::Node_Iterator>,
              "Node_Iterator must satisfy BasicGraphIterator");
static_assert(BasicGraphIterator<Graph::Arc_Iterator>,
              "Arc_Iterator must satisfy BasicGraphIterator");
static_assert(GraphNodeIterator<Graph::Node_Iterator, Graph::Node>,
              "Node_Iterator must satisfy GraphNodeIterator");
static_assert(GraphArcIterator<Graph::Arc_Iterator, Graph::Arc>,
              "Arc_Iterator must satisfy GraphArcIterator");

// Also verify for digraph
static_assert(BasicGraphIterator<TestDigraph::Node_Iterator>,
              "Digraph::Node_Iterator must satisfy BasicGraphIterator");
static_assert(BasicGraphIterator<TestDigraph::Arc_Iterator>,
              "Digraph::Arc_Iterator must satisfy BasicGraphIterator");

TEST(ConceptsTest, NodeIteratorSatisfiesConcept)
{
  Graph g;
  g.insert_node(1);
  g.insert_node(2);
  
  auto it = g.get_node_it();
  
  // Verify the interface works as expected by the concept
  EXPECT_TRUE(it.has_curr());
  EXPECT_NE(it.get_curr(), nullptr);
  it.next();
  EXPECT_TRUE(it.has_curr());
  it.next();
  EXPECT_FALSE(it.has_curr());
}

TEST(ConceptsTest, ArcIteratorSatisfiesConcept)
{
  Graph g;
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2, 1.0);
  
  auto it = g.get_arc_it();
  
  EXPECT_TRUE(it.has_curr());
  EXPECT_NE(it.get_curr(), nullptr);
  it.next();
  EXPECT_FALSE(it.has_curr());
}

TEST(ConceptsTest, NodeArcIteratorSatisfiesConcept)
{
  Graph g;
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2, 1.0);
  
  auto it = g.get_arc_it(n1);
  
  EXPECT_TRUE(it.has_curr());
  auto* arc = it.get_curr();
  EXPECT_NE(arc, nullptr);
  
  // Node arc iterator should provide get_tgt_node
  auto* tgt = it.get_tgt_node();
  EXPECT_EQ(tgt, n2);
}

// Test that concepts work with constrained template functions
template <BasicGraphIterator It>
size_t count_elements(It it)
{
  size_t count = 0;
  for (; it.has_curr(); it.next())
    ++count;
  return count;
}

TEST(ConceptsTest, ConceptConstrainedFunction)
{
  Graph g;
  g.insert_node(1);
  g.insert_node(2);
  g.insert_node(3);
  
  auto node_it = g.get_node_it();
  EXPECT_EQ(count_elements(node_it), 3u);
}

// =============================================================================
// Main
// =============================================================================

int main(int argc, char **argv)
{
  InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
