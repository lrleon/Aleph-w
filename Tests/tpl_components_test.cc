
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
 * @file tpl_components_test.cc
 * @brief Tests for Tpl Components
 */

/**
 * Comprehensive test suite for tpl_components.H
 * 
 * Tests all aspects of connected components algorithms including:
 * - Build_Subgraph (subgraph construction from a node)
 * - Inconnected_Components (finding all connected components)
 * - All graph types: List_Graph, List_SGraph, Array_Graph (directed/undirected)
 * - Edge cases (empty graphs, single nodes, disconnected graphs)
 * - Node/arc mappings
 * - Error handling
 */

#include <gtest/gtest.h>
#include "allocation_failure.H"
#include <bit>
#include <optional>
#include <string>
#include <tpl_components.H>
#include <tpl_graph.H>
#include <tpl_sgraph.H>
#include <tpl_agraph.H>
#include <tpl_dynSetTree.H>
#include <tpl_graph_utils.H>

using namespace Aleph;

//==============================================================================
// Graph Type Definitions - All 6 combinations
//==============================================================================

// List-based graphs (tpl_graph.H)
using ListGraph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
using ListDigraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;

// Sparse graphs (tpl_sgraph.H)
using SparseGraph = List_SGraph<Graph_Snode<int>, Graph_Sarc<int>>;
using SparseDigraph = List_SDigraph<Graph_Snode<int>, Graph_Sarc<int>>;

// Array-based graphs (tpl_agraph.H)
using ArrayGraph = Array_Graph<Graph_Anode<int>, Graph_Aarc<int>>;
using ArrayDigraph = Array_Digraph<Graph_Anode<int>, Graph_Aarc<int>>;

//==============================================================================
// Test Fixtures
//==============================================================================

class BuildSubgraphTest : public ::testing::Test
{
protected:
  using Graph = ListGraph;
  Graph g;
  Graph sg;
};

class InconnectedComponentsTest : public ::testing::Test
{
protected:
  using Graph = ListGraph;
  Graph g;
};

//==============================================================================
// Build_Subgraph Basic Tests
//==============================================================================

TEST_F(BuildSubgraphTest, SingleNode)
{
  [[maybe_unused]] auto n1 = g.insert_node(1);
  g.reset_nodes();
  g.reset_arcs();
  
  Build_Subgraph<Graph> builder;
  builder(g, sg, n1);
  
  EXPECT_EQ(sg.get_num_nodes(), 1);
  EXPECT_EQ(sg.get_num_arcs(), 0);
}

TEST_F(BuildSubgraphTest, TwoNodesConnected)
{
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2);
  g.reset_nodes();
  g.reset_arcs();
  
  Build_Subgraph<Graph> builder;
  builder(g, sg, n1);
  
  EXPECT_EQ(sg.get_num_nodes(), 2);
  EXPECT_EQ(sg.get_num_arcs(), 1);
}

TEST_F(BuildSubgraphTest, TriangleGraph)
{
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  g.insert_arc(n1, n2);
  g.insert_arc(n2, n3);
  g.insert_arc(n3, n1);
  g.reset_nodes();
  g.reset_arcs();
  
  Build_Subgraph<Graph> builder;
  builder(g, sg, n1);
  
  EXPECT_EQ(sg.get_num_nodes(), 3);
  EXPECT_EQ(sg.get_num_arcs(), 3);
}

TEST_F(BuildSubgraphTest, DisconnectedGraph_BuildsOneComponent)
{
  // Create two disconnected components
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2);
  
  auto n3 = g.insert_node(3);
  auto n4 = g.insert_node(4);
  g.insert_arc(n3, n4);
  
  g.reset_nodes();
  g.reset_arcs();
  
  Build_Subgraph<Graph> builder;
  builder(g, sg, n1);
  
  // Should only build the component containing n1
  EXPECT_EQ(sg.get_num_nodes(), 2);
  EXPECT_EQ(sg.get_num_arcs(), 1);
}

TEST_F(BuildSubgraphTest, NodeMapping)
{
  [[maybe_unused]] auto n1 = g.insert_node(10);
  auto n2 = g.insert_node(20);
  g.insert_arc(n1, n2);
  g.reset_nodes();
  g.reset_arcs();
  
  Build_Subgraph<Graph> builder;
  builder(g, sg, n1);
  
  // Verify mappings
  auto sg_n1 = mapped_node<Graph>(n1);
  auto sg_n2 = mapped_node<Graph>(n2);
  
  EXPECT_NE(sg_n1, nullptr);
  EXPECT_NE(sg_n2, nullptr);
  EXPECT_EQ(sg_n1->get_info(), 10);
  EXPECT_EQ(sg_n2->get_info(), 20);
}

TEST_F(BuildSubgraphTest, ReturnSubgraph)
{
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  g.insert_arc(n1, n2);
  g.insert_arc(n2, n3);
  g.reset_nodes();
  g.reset_arcs();
  
  Build_Subgraph<Graph> builder;
  auto result = builder(g, n1);
  
  EXPECT_EQ(result.get_num_nodes(), 3);
  EXPECT_EQ(result.get_num_arcs(), 2);
}

TEST_F(BuildSubgraphTest, BuildNodeList)
{
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  g.insert_arc(n1, n2);
  g.insert_arc(n2, n3);
  g.reset_nodes();
  g.reset_arcs();
  
  DynList<Graph::Node*> node_list;
  Build_Subgraph<Graph> builder;
  builder(g, node_list, n1);
  
  EXPECT_EQ(node_list.size(), 3);
}

TEST_F(BuildSubgraphTest, IgnoresTheCookiesThatTheGraphHad)
{
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  auto a12 = g.insert_arc(n1, n2);
  auto a23 = g.insert_arc(n2, n3);
  auto a31 = g.insert_arc(n3, n1);

  // cookies toward a node and an arc of a graph that went, as those that
  // Tarjan leaves toward its blocks; the bits are clear
  {
    Graph other;
    auto o = other.insert_node(0);
    auto oa = other.insert_arc(o, o);
    for (auto p : {n1, n2, n3})
      NODE_COOKIE(p) = o;
    for (auto a : {a12, a23, a31})
      ARC_COOKIE(a) = oa;
  }

  Build_Subgraph<Graph>()(g, sg, n1);
  ASSERT_EQ(sg.get_num_nodes(), 3);
  ASSERT_EQ(sg.get_num_arcs(), 3);

  // each node and arc maps to its copy, and the copy to it
  for (auto p : {n1, n2, n3})
    {
      auto q = mapped_node<Graph>(p);
      ASSERT_NE(q, nullptr);
      EXPECT_EQ(q->get_info(), p->get_info());
      EXPECT_EQ(mapped_node<Graph>(q), p);
    }
  for (auto a : {a12, a23, a31})
    {
      auto b = mapped_arc<Graph>(a);
      ASSERT_NE(b, nullptr);
      EXPECT_EQ(mapped_arc<Graph>(b), a);
      auto s = mapped_node<Graph>(sg.get_src_node(b));
      auto t = mapped_node<Graph>(sg.get_tgt_node(b));
      EXPECT_TRUE((s == g.get_src_node(a) and t == g.get_tgt_node(a))
                  or (s == g.get_tgt_node(a) and t == g.get_src_node(a)));
    }
}

TEST_F(BuildSubgraphTest, NullptrThrows)
{
  [[maybe_unused]] auto n1 = g.insert_node(1);
  
  Build_Subgraph<Graph> builder;
  
  EXPECT_THROW(builder(g, sg, nullptr), std::invalid_argument);
}

//==============================================================================
// Inconnected_Components Basic Tests
//==============================================================================

TEST_F(InconnectedComponentsTest, SingleComponent)
{
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  g.insert_arc(n1, n2);
  g.insert_arc(n2, n3);
  
  DynList<Graph> components;
  Unconnected_Components<Graph> cc;
  cc(g, components);
  
  EXPECT_EQ(components.size(), 1);
  EXPECT_EQ(components.get_first().get_num_nodes(), 3);
}

TEST_F(InconnectedComponentsTest, TwoComponents)
{
  // Component 1
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2);
  
  // Component 2 (disconnected)
  auto n3 = g.insert_node(3);
  auto n4 = g.insert_node(4);
  g.insert_arc(n3, n4);
  
  DynList<Graph> components;
  Unconnected_Components<Graph> cc;
  cc(g, components);
  
  EXPECT_EQ(components.size(), 2);
  
  // Each component should have 2 nodes
  size_t total_nodes = 0;
  for (auto & comp : components)
    total_nodes += comp.get_num_nodes();
  EXPECT_EQ(total_nodes, 4);
}

TEST_F(InconnectedComponentsTest, ThreeComponents)
{
  // Three isolated nodes = three components
  g.insert_node(1);
  g.insert_node(2);
  g.insert_node(3);
  
  DynList<Graph> components;
  Unconnected_Components<Graph> cc;
  cc(g, components);
  
  EXPECT_EQ(components.size(), 3);
}

TEST_F(InconnectedComponentsTest, EmptyGraph)
{
  DynList<Graph> components;
  Unconnected_Components<Graph> cc;
  cc(g, components);
  
  EXPECT_EQ(components.size(), 0);
}

TEST_F(InconnectedComponentsTest, ComputeAsNodeLists)
{
  // Two components
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2);
  
  [[maybe_unused]] auto n3 = g.insert_node(3);
  
  DynList<DynList<Graph::Node*>> node_lists;
  Unconnected_Components<Graph> cc;
  cc(g, node_lists);
  
  EXPECT_EQ(node_lists.size(), 2);
}

TEST_F(InconnectedComponentsTest, CountComponents)
{
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2);
  
  g.insert_node(3);  // Isolated
  g.insert_node(4);  // Isolated
  
  Unconnected_Components<Graph> cc;
  
  EXPECT_EQ(cc.count_components(g), 3);
}

TEST_F(InconnectedComponentsTest, IsConnected_True)
{
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  g.insert_arc(n1, n2);
  g.insert_arc(n2, n3);
  
  Unconnected_Components<Graph> cc;
  
  EXPECT_TRUE(cc.is_connected(g));
}

TEST_F(InconnectedComponentsTest, IsConnected_False)
{
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2);
  
  g.insert_node(3);  // Isolated
  
  Unconnected_Components<Graph> cc;
  
  EXPECT_FALSE(cc.is_connected(g));
}

TEST_F(InconnectedComponentsTest, IsConnected_EmptyGraph)
{
  Unconnected_Components<Graph> cc;
  
  EXPECT_TRUE(cc.is_connected(g));  // Empty graph is considered connected
}

TEST_F(InconnectedComponentsTest, IsConnected_SingleNode)
{
  g.insert_node(1);
  
  Unconnected_Components<Graph> cc;
  
  EXPECT_TRUE(cc.is_connected(g));
}

//==============================================================================
// Stress Tests
//==============================================================================

TEST_F(InconnectedComponentsTest, ManyComponents)
{
  // Create 50 isolated nodes = 50 components
  for (int i = 0; i < 50; ++i)
    g.insert_node(i);
  
  Unconnected_Components<Graph> cc;
  
  EXPECT_EQ(cc.count_components(g), 50);
}

TEST_F(InconnectedComponentsTest, LargeConnectedGraph)
{
  const int N = 100;
  DynArray<Graph::Node*> nodes;
  
  for (int i = 0; i < N; ++i)
    nodes.append(g.insert_node(i));
  
  // Create a connected chain
  for (int i = 0; i < N - 1; ++i)
    g.insert_arc(nodes(i), nodes(i + 1));
  
  Unconnected_Components<Graph> cc;
  
  EXPECT_TRUE(cc.is_connected(g));
  EXPECT_EQ(cc.count_components(g), 1);
}

//==============================================================================
// Typed Tests for All Graph Types
//==============================================================================

template <typename GraphType>
class ComponentsAllGraphs : public ::testing::Test
{
protected:
  GraphType g;
};

using GraphTypes = ::testing::Types<
  ListGraph,
  ListDigraph,
  SparseGraph,
  SparseDigraph,
  ArrayGraph,
  ArrayDigraph
>;

TYPED_TEST_SUITE(ComponentsAllGraphs, GraphTypes);

// Undirected graphs only - for connectivity tests
// (Inconnected_Components is designed for undirected graphs)
template <typename GraphType>
class ComponentsUndirectedGraphs : public ::testing::Test
{
protected:
  GraphType g;
};

using UndirectedGraphTypes = ::testing::Types<
  ListGraph,
  SparseGraph,
  ArrayGraph
>;

TYPED_TEST_SUITE(ComponentsUndirectedGraphs, UndirectedGraphTypes);

template <typename GraphType>
class ComponentsDigraphs : public ::testing::Test
{
protected:
  GraphType g;
};

using DigraphTypes = ::testing::Types<
  ListDigraph,
  SparseDigraph,
  ArrayDigraph
>;

TYPED_TEST_SUITE(ComponentsDigraphs, DigraphTypes);

// Following the arcs that leave each node, a -> b, c -> b with a first gave
// {a, b} and {c}, and the copy of c -> b, in the subgraph of c, pointed to
// the image of b in that of a: every operation rejects a digraph
TYPED_TEST(ComponentsDigraphs, EveryOperationRejectsADigraph)
{
  using Graph = TypeParam;
  Graph & g = this->g;
  auto * a = g.insert_node(0);
  auto * b = g.insert_node(1);
  auto * c = g.insert_node(2);
  g.insert_arc(a, b, 10);
  g.insert_arc(c, b, 20);

  Unconnected_Components<Graph> cc;
  DynList<Graph> blocks;
  DynList<DynList<typename Graph::Node *>> lists;
  EXPECT_THROW(cc(g, blocks), std::domain_error);
  EXPECT_THROW(cc(g, lists), std::domain_error);
  EXPECT_THROW((void) cc.count_components(g), std::domain_error);
  EXPECT_THROW((void) cc.is_connected(g), std::domain_error);
  EXPECT_TRUE(blocks.is_empty());
  EXPECT_TRUE(lists.is_empty());

  Graph one;
  one.insert_node(0);
  EXPECT_THROW((void) cc.is_connected(one), std::domain_error);
}

TYPED_TEST(ComponentsAllGraphs, BuildSubgraphSingleNode)
{
  using Graph = TypeParam;
  Graph & g = this->g;
  
  [[maybe_unused]] auto n1 = g.insert_node(1);
  g.reset_nodes();
  g.reset_arcs();
  
  Graph sg;
  Build_Subgraph<Graph> builder;
  builder(g, sg, n1);
  
  EXPECT_EQ(sg.get_num_nodes(), 1);
  EXPECT_EQ(sg.get_num_arcs(), 0);
}

TYPED_TEST(ComponentsAllGraphs, BuildSubgraphTriangle)
{
  using Graph = TypeParam;
  Graph & g = this->g;
  
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  g.insert_arc(n1, n2);
  g.insert_arc(n2, n3);
  g.insert_arc(n3, n1);
  g.reset_nodes();
  g.reset_arcs();
  
  Graph sg;
  Build_Subgraph<Graph> builder;
  builder(g, sg, n1);
  
  EXPECT_EQ(sg.get_num_nodes(), 3);
  EXPECT_EQ(sg.get_num_arcs(), 3);
}

TYPED_TEST(ComponentsAllGraphs, BuildSubgraphNullptrThrows)
{
  using Graph = TypeParam;
  Graph & g = this->g;
  
  [[maybe_unused]] auto n1 = g.insert_node(1);
  
  Graph sg;
  Build_Subgraph<Graph> builder;
  
  EXPECT_THROW(builder(g, sg, nullptr), std::invalid_argument);
}

TYPED_TEST(ComponentsUndirectedGraphs, SingleComponent)
{
  using Graph = TypeParam;
  Graph & g = this->g;
  
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);
  g.insert_arc(n1, n2);
  g.insert_arc(n2, n3);
  
  DynList<Graph> components;
  Unconnected_Components<Graph> cc;
  cc(g, components);
  
  EXPECT_EQ(components.size(), 1);
}

TYPED_TEST(ComponentsUndirectedGraphs, TwoComponents)
{
  using Graph = TypeParam;
  Graph & g = this->g;
  
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2);
  
  auto n3 = g.insert_node(3);
  auto n4 = g.insert_node(4);
  g.insert_arc(n3, n4);
  
  DynList<Graph> components;
  Unconnected_Components<Graph> cc;
  cc(g, components);
  
  EXPECT_EQ(components.size(), 2);
}

TYPED_TEST(ComponentsUndirectedGraphs, CountComponents)
{
  using Graph = TypeParam;
  Graph & g = this->g;
  
  g.insert_node(1);
  g.insert_node(2);
  g.insert_node(3);
  
  Unconnected_Components<Graph> cc;
  
  EXPECT_EQ(cc.count_components(g), 3);
}

TYPED_TEST(ComponentsUndirectedGraphs, IsConnectedTrue)
{
  using Graph = TypeParam;
  Graph & g = this->g;
  
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2);
  
  Unconnected_Components<Graph> cc;
  
  EXPECT_TRUE(cc.is_connected(g));
}

TYPED_TEST(ComponentsUndirectedGraphs, IsConnectedFalse)
{
  using Graph = TypeParam;
  Graph & g = this->g;
  
  [[maybe_unused]] auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  g.insert_arc(n1, n2);
  
  g.insert_node(3);
  
  Unconnected_Components<Graph> cc;
  
  EXPECT_FALSE(cc.is_connected(g));
}

TYPED_TEST(ComponentsUndirectedGraphs, EmptyGraphIsConnected)
{
  using Graph = TypeParam;
  Graph & g = this->g;
  
  Unconnected_Components<Graph> cc;
  
  EXPECT_TRUE(cc.is_connected(g));
}

namespace
{
  // The digraph of n nodes whose arc from i to j is the bit n*i + j of arcs
  template <class Graph>
  DynArray<typename Graph::Node *> build_digraph(Graph & g, const unsigned n, const unsigned long arcs)
  {
    DynArray<typename Graph::Node *> nodes;
    for (unsigned i = 0; i < n; ++i)
      nodes.append(g.insert_node(int(i)));
    for (unsigned i = 0; i < n; ++i)
      for (unsigned j = 0; j < n; ++j)
        if (((arcs >> (n*i + j)) & 1) != 0)
          g.insert_arc(nodes(i), nodes(j), int(n*i + j));
    g.reset_nodes();
    g.reset_arcs();
    return nodes;
  }

  // Adds to visited the nodes that start reaches without going through one
  // visited before, as a build visits them
  void visit(const unsigned n, const unsigned long arcs, const unsigned start, unsigned & visited)
  {
    if (((visited >> start) & 1) != 0)
      return;
    visited |= 1u << start;
    for (unsigned j = 0; j < n; ++j)
      if (((arcs >> (n*start + j)) & 1) != 0)
        visit(n, arcs, j, visited);
  }

  // Checks sg against the nodes that a build visited: it has their arcs,
  // the nodes at both ends, and nothing else, each with a map to the
  // original, and from it if the build visited it. maps has the maps of the
  // others, which stay
  template <class Graph>
  void expect_subgraph(const DynArray<typename Graph::Node *> & nodes, const Graph & sg, const unsigned n,
                       const unsigned long arcs, const unsigned visited, const std::string & what,
                       const Array<void *> & maps = Array<void *>())
  {
    unsigned with_image = visited;
    unsigned long copied = 0;
    for (unsigned i = 0; i < n; ++i)
      for (unsigned j = 0; j < n; ++j)
        if (((visited >> i) & 1) != 0 and ((arcs >> (n*i + j)) & 1) != 0)
          {
            with_image |= 1u << j;
            copied |= 1ul << (n*i + j);
          }

    DynSetTree<const void *> own;
    unsigned got_nodes = 0;
    for (typename Graph::Node_Iterator it(sg); it.has_curr(); it.next_ne())
      {
        auto q = it.get_curr();
        const int i = q->get_info();
        own.insert(q);
        EXPECT_EQ((got_nodes >> i) & 1, 0u) << what << ": two images of " << i;
        got_nodes |= 1u << i;
        EXPECT_EQ(NODE_COOKIE(q), nodes(i)) << what;
        EXPECT_EQ(NODE_COOKIE(nodes(i)), ((visited >> i) & 1) != 0 ? q : maps(i)) << what;
      }
    for (unsigned i = 0; i < n; ++i)
      EXPECT_FALSE(NODE_BITS(nodes(i)).copied_now) << what << ": a mark that stays";
    EXPECT_EQ(got_nodes, with_image) << what;

    unsigned long got_arcs = 0;
    for (typename Graph::Arc_Iterator it(sg); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr();
        auto src = sg.get_src_node(a), tgt = sg.get_tgt_node(a);
        ASSERT_TRUE(own.contains(src) and own.contains(tgt)) << what << ": an end in another graph";
        EXPECT_EQ(a->get_info(), int(n)*src->get_info() + tgt->get_info()) << what;
        got_arcs |= 1ul << a->get_info();
      }
    EXPECT_EQ(got_arcs, copied) << what;
    EXPECT_EQ(sg.get_num_arcs(), size_t(std::popcount(copied))) << what;
  }

  // Builds the subgraph of g from p in sg, by the function or by the class
  template <class Graph>
  void build(const bool by_class, const Graph & g, Graph & sg, typename Graph::Node * p, size_t & count)
  {
    by_class ? Build_Subgraph<Graph>()(g, sg, p) : build_subgraph(g, sg, p, count);
  }
}

// Two builds of a digraph that reach the same node: an arc of the second
// one kept its target in the subgraph of the first, or in freed memory if
// that one was gone. Every digraph of three nodes, and every pair of starts
TYPED_TEST(ComponentsDigraphs, TwoBuildsInTwoSubgraphs)
{
  using Graph = TypeParam;
  constexpr unsigned n = 3;
  for (const bool by_class : {false, true})
    for (const bool first_dies : {false, true})
      for (unsigned long arcs = 0; arcs < (1ul << n*n); ++arcs)
        for (unsigned a = 0; a < n; ++a)
          for (unsigned b = 0; b < n; ++b)
            {
              Graph g;
              const auto nodes = build_digraph(g, n, arcs);
              const std::string what = std::to_string(arcs) + ' ' + std::to_string(a) + std::to_string(b);
              unsigned before = 0;
              visit(n, arcs, a, before);
              unsigned after = before;
              visit(n, arcs, b, after);

              size_t count = 0;
              std::optional<Graph> first(std::in_place);
              build(by_class, g, *first, nodes(a), count);
              expect_subgraph(nodes, *first, n, arcs, before, what);
              Array<void *> maps;
              for (unsigned i = 0; i < n; ++i)
                maps.append(NODE_COOKIE(nodes(i)));
              if (first_dies)
                first.reset();

              Graph second;
              build(by_class, g, second, nodes(b), count);
              expect_subgraph(nodes, second, n, arcs, after & ~before, what, maps);
              if (not by_class)
                {
                  EXPECT_EQ(count, size_t(std::popcount(after))) << what;
                }
              if (this->HasFatalFailure())
                return;
            }
}

// A build in a second subgraph leaves the maps to the first one, where
// another build goes on
TYPED_TEST(ComponentsDigraphs, ABuildInAnotherSubgraphBetweenTwo)
{
  using Graph = TypeParam;
  for (const bool by_class : {false, true})
    {
      Graph g, first, second;
      const auto nodes = build_digraph(g, 3, 0b001'001'000); // 1 -> 0 and 2 -> 0
      size_t count = 0;
      build(by_class, g, first, nodes(0), count);
      build(by_class, g, second, nodes(1), count);
      build(by_class, g, first, nodes(2), count);
      expect_subgraph(nodes, first, 3, 0b001'000'000, 0b101, "the first one");
      EXPECT_EQ(second.get_num_nodes(), 2u);
      ASSERT_EQ(second.get_num_arcs(), 1u);
      EXPECT_EQ(second.get_tgt_node(second.get_first_arc())->get_info(), 0);
      EXPECT_NE(second.get_tgt_node(second.get_first_arc()), NODE_COOKIE(nodes(0)));
    }
}

namespace
{
  // A graph of a user whose iterator of nodes goes nowhere
  using Plain_Digraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;

  struct Graph_Without_Walk : Plain_Digraph
  {
    struct Node_Iterator : Plain_Digraph::Node_Iterator
    {
      using Plain_Digraph::Node_Iterator::Node_Iterator;
      Node * get_curr() const = delete;
      Node * get_curr_ne() const = delete;
      void next() = delete;
      void next_ne() = delete;
    };
  };

  // Two builds that reach the same node, with the function and the class
  template <class Graph>
  void expect_two_builds()
  {
    for (const bool by_class : {false, true})
      {
        Graph g, first, second;
        auto x = g.insert_node(0), y = g.insert_node(1);
        g.insert_arc(y, x, 7);
        size_t count = 0;
        build(by_class, g, first, x, count);
        build(by_class, g, second, y, count);
        EXPECT_EQ(first.get_num_nodes(), 1u);
        EXPECT_EQ(second.get_num_nodes(), 2u);
        EXPECT_EQ(second.get_num_arcs(), 1u);
        EXPECT_FALSE(NODE_BITS(x).copied_now or NODE_BITS(y).copied_now);
      }
  }
}

// A build does not go through the nodes of a graph with its iterator, which
// one of the user may have without all its functions, or with one that throws
TEST(ComponentsUserGraph, ABuildUsesNoIteratorOfNodes)
{
  expect_two_builds<Graph_Without_Walk>();
}

// No node keeps the mark of a build, of however many nodes it is: they are
// kept in blocks of 120. A node that has it gets no image in the next build
TYPED_TEST(ComponentsDigraphs, TheMarksOfALongPathGoAway)
{
  using Graph = TypeParam;
  for (const bool by_class : {false, true})
    for (const size_t n : {1u, 119u, 120u, 121u, 240u, 241u, 500u})
      {
        Graph g;
        Array<typename Graph::Node *> nodes;
        for (size_t i = 0; i < n; ++i)
          nodes.append(g.insert_node(int(i)));
        for (size_t i = 1; i < n; ++i)
          g.insert_arc(nodes(i - 1), nodes(i), int(i));
        Graph first, second;
        size_t count = 0;
        build(by_class, g, first, nodes(0), count);
        EXPECT_EQ(first.get_num_nodes(), n);
        size_t marked = 0;
        for (size_t i = 0; i < n; ++i)
          marked += NODE_BITS(nodes(i)).copied_now;
        EXPECT_EQ(marked, 0u) << n;

        auto last = g.insert_node(int(n)); // reaches all those of the first build, by one arc
        g.insert_arc(last, nodes(n - 1), int(n));
        build(by_class, g, second, last, count);
        EXPECT_EQ(second.get_num_nodes(), 2u) << n;
        EXPECT_NE(second.get_tgt_node(second.get_first_arc()), NODE_COOKIE(nodes(n - 1))) << n;
      }
}

// Several builds in a single subgraph share the images of the nodes
TYPED_TEST(ComponentsDigraphs, TwoBuildsInOneSubgraph)
{
  using Graph = TypeParam;
  constexpr unsigned n = 3;
  for (const bool by_class : {false, true})
    for (unsigned long arcs = 0; arcs < (1ul << n*n); ++arcs)
      for (unsigned a = 0; a < n; ++a)
        for (unsigned b = 0; b < n; ++b)
          {
            Graph g, both;
            const auto nodes = build_digraph(g, n, arcs);
            unsigned visited = 0;
            visit(n, arcs, a, visited);
            visit(n, arcs, b, visited);
            size_t count = 0;
            build(by_class, g, both, nodes(a), count);
            build(by_class, g, both, nodes(b), count);
            expect_subgraph(nodes, both, n, arcs, visited,
                            std::to_string(arcs) + ' ' + std::to_string(a) + std::to_string(b));
            if (this->HasFatalFailure())
              return;
          }
}

// A build without memory at any point leaves a map between each node that
// got its image and that image, and no other cookie changed
TYPED_TEST(ComponentsDigraphs, ABuildWithoutMemoryLeavesTheMap)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  using Graph = TypeParam;
  constexpr unsigned n = 4;
  for (const bool by_class : {false, true})
    {
      size_t failures = 0;
      for (bool thrown = true; thrown; )
        {
          Graph g, sg;
          const auto nodes = build_digraph(g, n, 0xffff);
          int mark = 0;
          for (unsigned i = 0; i < n; ++i)
            NODE_COOKIE(nodes(i)) = &mark;
          size_t count = 0;
          thrown = false;
          try
            {
              const Fail_At fail(failures + 1);
              build(by_class, g, sg, nodes(0), count);
            }
          catch (const std::bad_alloc &)
            {
              thrown = true;
              ++failures;
            }
          DynSetTree<const void *> images;
          for (typename Graph::Node_Iterator it(sg); it.has_curr(); it.next_ne())
            {
              images.insert(it.get_curr());
              EXPECT_EQ(NODE_COOKIE(it.get_curr()), nodes(it.get_curr()->get_info())) << failures;
            }
          for (unsigned i = 0; i < n; ++i)
            {
              EXPECT_TRUE(NODE_COOKIE(nodes(i)) == &mark or images.contains(NODE_COOKIE(nodes(i)))) << failures;
              EXPECT_FALSE(NODE_BITS(nodes(i)).copied_now) << failures;
            }
          EXPECT_EQ(images.size(), sg.get_num_nodes());
        }
      EXPECT_GE(failures, n);
    }
}

// Main
int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
