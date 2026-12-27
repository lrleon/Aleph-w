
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
 * @file hamiltonian_test.cc
 * @brief Comprehensive tests for Hamiltonian sufficiency testing (hamiltonian.H)
 * 
 * Tests Ore's theorem: For n ≥ 3, if deg(u) + deg(v) ≥ n for every pair
 * of non-adjacent vertices u and v, then the graph is Hamiltonian.
 */

#include <gtest/gtest.h>
#include <hamiltonian.H>
#include <tpl_graph.H>

#include "graph_filter_catalog.H"

using namespace Aleph;

// =============================================================================
// Test Fixtures
// =============================================================================

class HamiltonianUndirectedTest : public ::testing::Test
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
  
  // Build complete graph Kn
  void build_complete_graph(int n)
  {
    std::vector<Node*> nodes;
    for (int i = 0; i < n; ++i)
      nodes.push_back(add_node(i));
    
    for (int i = 0; i < n; ++i)
      for (int j = i + 1; j < n; ++j)
        add_edge(nodes[i], nodes[j]);
  }
};

class HamiltonianDigraphTest : public ::testing::Test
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
// Undirected Graph Tests - Ore's Theorem
// =============================================================================

TEST_F(HamiltonianUndirectedTest, CompleteGraphK3)
{
  // K3: Each vertex has degree 2, n=3
  // For non-adjacent pairs (none exist), condition trivially satisfied
  build_complete_graph(3);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(HamiltonianUndirectedTest, CompleteGraphK4)
{
  // K4: Each vertex has degree 3, n=4
  // No non-adjacent pairs, so Ore's condition satisfied
  build_complete_graph(4);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(HamiltonianUndirectedTest, CompleteGraphK5)
{
  // K5: Each vertex has degree 4, n=5
  build_complete_graph(5);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(HamiltonianUndirectedTest, CompleteGraphK10)
{
  // Larger complete graph
  build_complete_graph(10);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  EXPECT_TRUE(test(g));
}

TEST_F(HamiltonianUndirectedTest, CycleGraph)
{
  // Cycle C5: degrees are all 2, n=5
  // Non-adjacent pairs: deg sum = 4 < 5, fails Ore
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  auto n5 = add_node(5);
  
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n4);
  add_edge(n4, n5);
  add_edge(n5, n1);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  // Note: Graph IS Hamiltonian, but Ore's condition is NOT satisfied
  // This is expected - Ore gives sufficient but not necessary condition
  EXPECT_FALSE(test(g));
}

TEST_F(HamiltonianUndirectedTest, PathGraph)
{
  // Path P4: 1-2-3-4
  // degrees: 1,2,2,1
  // Non-adjacent (1,3): 1+2=3 < 4, fails
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n4);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  EXPECT_FALSE(test(g));
}

TEST_F(HamiltonianUndirectedTest, HighDegreeGraph)
{
  // Graph where each vertex has degree ≥ n/2
  // This satisfies Dirac's condition (stronger than Ore)
  // n=4, each vertex has degree 2 (= n/2)
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  // Make it "almost complete" - missing one edge
  add_edge(n1, n2);
  add_edge(n1, n3);
  add_edge(n2, n3);
  add_edge(n2, n4);
  add_edge(n3, n4);
  // Missing: n1-n4
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  // n1 and n4 non-adjacent: deg(n1)=2, deg(n4)=2, sum=4 ≥ n=4 ✓
  EXPECT_TRUE(test(g));
}

TEST_F(HamiltonianUndirectedTest, StarGraph)
{
  // Star graph: center connected to all, leaves not connected
  // Center degree = 4, leaf degree = 1
  // Non-adjacent leaves: 1+1=2 < 5, fails
  auto center = add_node(0);
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  add_edge(center, n1);
  add_edge(center, n2);
  add_edge(center, n3);
  add_edge(center, n4);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  EXPECT_FALSE(test(g));
}

TEST_F(HamiltonianUndirectedTest, PetersenGraphLike)
{
  // A non-Hamiltonian graph that also fails Ore
  // Simple 5-vertex graph with low connectivity
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  add_node(5);
  
  // Pentagon with some missing edges
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n4);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  EXPECT_FALSE(test(g));
}

TEST_F(HamiltonianUndirectedTest, NearlyCompleteGraph)
{
  // K5 minus one edge
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  auto n5 = add_node(5);
  
  // All edges except n1-n2
  add_edge(n1, n3); add_edge(n1, n4); add_edge(n1, n5);
  add_edge(n2, n3); add_edge(n2, n4); add_edge(n2, n5);
  add_edge(n3, n4); add_edge(n3, n5);
  add_edge(n4, n5);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  // n1 and n2 non-adjacent: deg(n1)=3, deg(n2)=3, sum=6 ≥ n=5 ✓
  EXPECT_TRUE(test(g));
}

TEST_F(HamiltonianUndirectedTest, BipartiteK33)
{
  // Complete bipartite K3,3: IS Hamiltonian
  // Each vertex has degree 3, n=6
  // Non-adjacent pairs within same partition: 3+3=6 ≥ 6 ✓
  auto a1 = add_node(1);
  auto a2 = add_node(2);
  auto a3 = add_node(3);
  auto b1 = add_node(4);
  auto b2 = add_node(5);
  auto b3 = add_node(6);
  
  // Connect all a's to all b's
  add_edge(a1, b1); add_edge(a1, b2); add_edge(a1, b3);
  add_edge(a2, b1); add_edge(a2, b2); add_edge(a2, b3);
  add_edge(a3, b1); add_edge(a3, b2); add_edge(a3, b3);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  // Non-adjacent in same partition: 3+3=6 ≥ 6 ✓
  EXPECT_TRUE(test(g));
}

// =============================================================================
// Directed Graph Tests
// =============================================================================

TEST_F(HamiltonianDigraphTest, CompleteDigraph)
{
  // Complete directed graph: every pair has arcs in both directions
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  
  add_arc(n1, n2); add_arc(n2, n1);
  add_arc(n1, n3); add_arc(n3, n1);
  add_arc(n2, n3); add_arc(n3, n2);
  
  Test_Hamiltonian_Sufficiency<Digraph> test;
  // out-deg + in-deg = 4 for each, n=3
  // For digraph Ore: out(u) + in(v) ≥ n when no arc u→v
  EXPECT_TRUE(test(g));
}

TEST_F(HamiltonianDigraphTest, DirectedCycle)
{
  // Simple directed cycle 1→2→3→1
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  
  add_arc(n1, n2);
  add_arc(n2, n3);
  add_arc(n3, n1);
  
  Test_Hamiltonian_Sufficiency<Digraph> test;
  // out=1, in=1 for each
  // For pair without arc: out(u) + in(v) = 1+1 = 2 < n=3
  EXPECT_FALSE(test(g));
}

TEST_F(HamiltonianDigraphTest, DirectedPath)
{
  // Path 1→2→3
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  
  add_arc(n1, n2);
  add_arc(n2, n3);
  
  Test_Hamiltonian_Sufficiency<Digraph> test;
  EXPECT_FALSE(test(g));
}

TEST_F(HamiltonianDigraphTest, TournamentGraph)
{
  // Tournament: directed complete graph (one arc between each pair)
  // 1→2, 1→3, 2→3
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  
  add_arc(n1, n2);
  add_arc(n1, n3);
  add_arc(n2, n3);
  
  Test_Hamiltonian_Sufficiency<Digraph> test;
  // This tournament has Hamiltonian path but may not satisfy Ore
  // n1: out=2, in=0; n2: out=1, in=1; n3: out=0, in=2
  // Pair without arc 2→1: out(n2)+in(n1) = 1+0 = 1 < 3
  EXPECT_FALSE(test(g));
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST_F(HamiltonianUndirectedTest, TwoNodes)
{
  // n=2: Ore's theorem requires n >= 3
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  add_edge(n1, n2);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  // Ore's theorem doesn't apply for n < 3
  EXPECT_FALSE(test(g));
}

TEST_F(HamiltonianUndirectedTest, TwoNodesDisconnected)
{
  // n=2, disconnected: fails Ore (no edges)
  add_node(1);
  add_node(2);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  // deg(n1)=deg(n2)=0, 0+0=0 < 2
  EXPECT_FALSE(test(g));
}

TEST_F(HamiltonianUndirectedTest, LargeCompleteGraph)
{
  // Performance test with larger graph
  build_complete_graph(20);
  
  Test_Hamiltonian_Sufficiency<Graph> test;
  EXPECT_TRUE(test(g));
}

// =============================================================================
// Tests for Dirac's Condition
// =============================================================================

TEST_F(HamiltonianUndirectedTest, DiracCompleteGraphK4)
{
  // K4: each vertex has degree 3, n=4, need deg >= 2
  // 3 >= 2 ✓
  build_complete_graph(4);
  
  Test_Dirac_Condition<Graph> test;
  EXPECT_TRUE(test(g));
  EXPECT_EQ(test.min_required_degree(g), 2);
}

TEST_F(HamiltonianUndirectedTest, DiracCompleteGraphK5)
{
  // K5: each vertex has degree 4, n=5, need deg >= 3
  // 4 >= 3 ✓
  build_complete_graph(5);
  
  Test_Dirac_Condition<Graph> test;
  EXPECT_TRUE(test(g));
  EXPECT_EQ(test.min_required_degree(g), 3);
}

TEST_F(HamiltonianUndirectedTest, DiracCycleFails)
{
  // Cycle C5: each vertex has degree 2, n=5, need deg >= 3
  // 2 < 3 ✗
  const int n = 5;
  std::vector<Graph::Node*> nodes;
  for (int i = 0; i < n; ++i)
    nodes.push_back(add_node(i));
  
  for (int i = 0; i < n; ++i)
    add_edge(nodes[i], nodes[(i+1) % n]);
  
  Test_Dirac_Condition<Graph> test;
  EXPECT_FALSE(test(g));
  
  auto [min_deg, min_node] = test.find_min_degree_vertex(g);
  EXPECT_EQ(min_deg, 2);
}

TEST_F(HamiltonianUndirectedTest, DiracVsOre)
{
  // Graph where Ore passes but Dirac fails
  // Example: Path P4 with some extra edges
  // n=4, Ore needs deg(u)+deg(v) >= 4 for non-adjacent
  // Dirac needs deg(v) >= 2 for all
  
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  auto n3 = add_node(3);
  auto n4 = add_node(4);
  
  // Build a cycle (satisfies Dirac for n=4, need deg >= 2)
  add_edge(n1, n2);
  add_edge(n2, n3);
  add_edge(n3, n4);
  add_edge(n4, n1);
  
  Test_Dirac_Condition<Graph> dirac;
  Test_Hamiltonian_Sufficiency<Graph> ore;
  
  // Both should pass for a cycle of length 4
  EXPECT_TRUE(dirac(g));
  EXPECT_TRUE(ore(g));
}

TEST_F(HamiltonianUndirectedTest, DiracTwoNodes)
{
  // n=2: Dirac requires n >= 3
  auto n1 = add_node(1);
  auto n2 = add_node(2);
  add_edge(n1, n2);
  
  Test_Dirac_Condition<Graph> test;
  EXPECT_FALSE(test(g));
}

TEST_F(HamiltonianUndirectedTest, DiracImpliesOre)
{
  // If Dirac passes, Ore should also pass
  // Test with K6
  build_complete_graph(6);
  
  Test_Dirac_Condition<Graph> dirac;
  Test_Hamiltonian_Sufficiency<Graph> ore;
  
  // Dirac: deg = 5 >= 3 (n/2 = 3) ✓
  EXPECT_TRUE(dirac(g));
  // Ore should also pass (it's less restrictive)
  EXPECT_TRUE(ore(g));
}

// Dirac for Digraphs
TEST_F(HamiltonianDigraphTest, DiracCompleteTournament)
{
  // Complete digraph K4 (tournament)
  // Each vertex: in=out=3, n=4, need >= 2
  const int n = 4;
  std::vector<Digraph::Node*> nodes;
  for (int i = 0; i < n; ++i)
    nodes.push_back(add_node(i));
  
  // Add all directed edges (both directions)
  for (int i = 0; i < n; ++i)
    for (int j = 0; j < n; ++j)
      if (i != j)
        add_arc(nodes[i], nodes[j]);
  
  Test_Dirac_Condition<Digraph> test;
  EXPECT_TRUE(test(g));
}

// =============================================================================
// Main
// =============================================================================

// =============================================================================
// A filter of the nodes: the conditions are those of the subgraph of the nodes
// that it shows and of the arcs between them, whose nodes n counts (T09)
// =============================================================================

namespace
{
  /// Shows the nodes whose numbers are below a bound
  template <class GT>
  struct Nodes_Below
  {
    int bound = 0;

    bool operator () (typename GT::Node * p) const noexcept { return p->get_info() < bound; }
  };
} // namespace

// K3,4 with only its part of three nodes shown: the subgraph is three nodes
// without arcs, and no condition holds. With n = 7 and the degrees of the
// whole graph, both held, though no Hamilton cycle has a part of 3 nodes
// beside one of 4
TEST_F(HamiltonianUndirectedTest, AFilterOfTheNodesTakesTheirSubgraph)
{
  Node * p[7];
  for (int i = 0; i < 7; ++i)
    p[i] = add_node(i);
  for (int i = 0; i < 3; ++i)
    for (int j = 3; j < 7; ++j)
      add_edge(p[i], p[j]);

  using Filter = Nodes_Below<Graph>;
  EXPECT_FALSE((Test_Hamiltonian_Sufficiency<Graph, Filter>(Filter{3})(g)));
  EXPECT_FALSE((Test_Dirac_Condition<Graph, Filter>(Filter{3})(g)));
  Test_Dirac_Condition<Graph, Filter> dirac(Filter{3});
  const auto [degree, node] = dirac.find_min_degree_vertex(g);
  EXPECT_EQ(degree, 0u);
  ASSERT_NE(node, nullptr);
  EXPECT_LT(node->get_info(), 3);

  EXPECT_FALSE(Test_Hamiltonian_Sufficiency<Graph>()(g));
  EXPECT_FALSE(Test_Dirac_Condition<Graph>()(g));
}

// A triangle beside three hidden nodes without arcs: the conditions hold on
// the triangle, of n = 3, whose least degree is 2; with n = 6, Dirac failed
TEST_F(HamiltonianUndirectedTest, HiddenNodesDoNotCountInN)
{
  build_complete_graph(3);
  for (int i = 3; i < 6; ++i)
    add_node(i);

  using Filter = Nodes_Below<Graph>;
  EXPECT_TRUE((Test_Hamiltonian_Sufficiency<Graph, Filter>(Filter{3})(g)));
  EXPECT_TRUE((Test_Dirac_Condition<Graph, Filter>(Filter{3})(g)));
  EXPECT_EQ((Test_Dirac_Condition<Graph, Filter>(Filter{3}).min_required_degree(g)), 2u);
  EXPECT_EQ((Test_Dirac_Condition<Graph, Filter>(Filter{0}).min_required_degree(g)), 0u);
  EXPECT_FALSE(Test_Dirac_Condition<Graph>()(g));
  EXPECT_EQ(Test_Dirac_Condition<Graph>().min_required_degree(g), 3u);
}

// The complete digraph of three nodes beside two hidden ones: Ghouila-Houri
// holds on it, of n = 3; with n = 5, it failed
TEST_F(HamiltonianDigraphTest, HiddenNodesDoNotCountInN)
{
  Node * p[5];
  for (int i = 0; i < 5; ++i)
    p[i] = add_node(i);
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      if (i != j)
        add_arc(p[i], p[j]);

  using Filter = Nodes_Below<Digraph>;
  EXPECT_TRUE((Test_Dirac_Condition<Digraph, Filter>(Filter{3})(g)));
  EXPECT_TRUE((Test_Hamiltonian_Sufficiency<Digraph, Filter>(Filter{3})(g)));
  EXPECT_FALSE(Test_Dirac_Condition<Digraph>()(g));
}

// Three shown nodes without arcs between them, each with arcs to and from
// four hidden ones: the subgraph has no arc, and neither Woodall nor
// Ghouila-Houri holds; with the arcs to the hidden nodes, both held
TEST_F(HamiltonianDigraphTest, ArcsToHiddenNodesDoNotCount)
{
  Node * p[7];
  for (int i = 0; i < 7; ++i)
    p[i] = add_node(i);
  for (int i = 0; i < 3; ++i)
    for (int j = 3; j < 7; ++j)
      {
        add_arc(p[i], p[j]);
        add_arc(p[j], p[i]);
      }

  using Filter = Nodes_Below<Digraph>;
  EXPECT_FALSE((Test_Hamiltonian_Sufficiency<Digraph, Filter>(Filter{3})(g)));
  EXPECT_FALSE((Test_Dirac_Condition<Digraph, Filter>(Filter{3})(g)));
  const auto [degree, node] = Test_Dirac_Condition<Digraph, Filter>(Filter{3}).find_min_degree_vertex(g);
  EXPECT_EQ(degree, 0u);
  ASSERT_NE(node, nullptr);
  EXPECT_LT(node->get_info(), 3);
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

  /// The complete graph or digraph of the nodes 0, 1 and 2 and of a hidden
  /// node of label -1, inserted second, so that it is the source of some
  /// arcs and the target of others; the arcs are shown but for that from 0
  /// to 1 if hide_01
  template <class GT>
  void complete_with_a_hidden_node(GT & g, bool hide_01)
  {
    const int label[4] = {0, -1, 1, 2};
    typename GT::Node * p[4];
    for (int i = 0; i < 4; ++i)
      p[i] = g.insert_node(label[i]);
    for (int i = 0; i < 4; ++i)
      for (int j = g.is_digraph() ? 0 : i + 1; j < 4; ++j)
        if (i != j)
          g.insert_arc(p[i], p[j], hide_01 and label[i] == 0 and label[j] == 1 ? 0 : 1);
  }

  /// The cycle of the nodes 0, 1, 2 and 3, both ways in a digraph, and a
  /// hidden node of label -1 joined to 0 and to 2 both ways
  template <class GT>
  void cycle_of_four_with_a_hidden_node(GT & g)
  {
    typename GT::Node * p[4];
    for (int i = 0; i < 4; ++i)
      p[i] = g.insert_node(i);
    auto h = g.insert_node(-1);
    for (int i = 0; i < 4; ++i)
      {
        g.insert_arc(p[i], p[(i + 1) % 4], 1);
        if (g.is_digraph())
          g.insert_arc(p[(i + 1) % 4], p[i], 1);
      }
    for (int i : {0, 2})
      {
        g.insert_arc(h, p[i], 1);
        g.insert_arc(p[i], h, 1);
      }
  }
} // namespace

// A cycle of four shown nodes meets the bounds of Ore and Dirac, or of
// Woodall and Ghouila-Houri, which n = 5 would break: the pairs that no arc
// joins have degrees of sum 4, and each degree is 2. The arcs to the hidden
// node do not count either
TEST(HamiltonianShownNodes, ACycleOfFourMeetsTheBoundsBesideAHiddenNode)
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  using Digraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  using SN = Verdict_On_Nodes<Graph>;
  using DSN = Verdict_On_Nodes<Digraph>;

  Graph g;
  cycle_of_four_with_a_hidden_node(g);
  EXPECT_TRUE((Test_Hamiltonian_Sufficiency<Graph, SN>()(g)));
  EXPECT_TRUE((Test_Dirac_Condition<Graph, SN>()(g)));
  EXPECT_EQ((Test_Dirac_Condition<Graph, SN>().min_required_degree(g)), 2u);
  EXPECT_EQ((Test_Dirac_Condition<Graph, SN>().find_min_degree_vertex(g).first), 2u);

  Digraph d;
  cycle_of_four_with_a_hidden_node(d);
  EXPECT_TRUE((Test_Hamiltonian_Sufficiency<Digraph, DSN>()(d)));
  EXPECT_TRUE((Test_Dirac_Condition<Digraph, DSN>()(d)));
  EXPECT_EQ((Test_Dirac_Condition<Digraph, DSN>().find_min_degree_vertex(d).first), 2u);
}

namespace
{
  /// The copies of its filter of the nodes that each function of the tests
  /// of Hamilton makes on a cycle of n nodes, both ways, as text
  template <class GT>
  std::string copies_on_a_cycle(int n)
  {
    using SN = graph_filters::Counts_Its_Copies;
    GT g;
    Array<typename GT::Node *> p;
    for (int i = 0; i < n; ++i)
      p.append(g.insert_node(i));
    for (int i = 0; i < n; ++i)
      {
        auto next = p(size_t((i + 1) % n));
        g.insert_arc(p(size_t(i)), next, 1);
        if (g.is_digraph())
          g.insert_arc(next, p(size_t(i)), 1);
      }

    Test_Hamiltonian_Sufficiency<GT, SN> ore;
    Test_Dirac_Condition<GT, SN> dirac;
    using graph_filters::copies_in;
    std::string s = std::to_string(copies_in([&] { (void) ore(g); }));
    s += ' ' + std::to_string(copies_in([&] { (void) dirac(g); }));
    s += ' ' + std::to_string(copies_in([&] { (void) dirac.min_required_degree(g); }));
    s += ' ' + std::to_string(copies_in([&] { (void) dirac.find_min_degree_vertex(g); }));
    return s;
  }
} // namespace

// The iterators of the arcs of each node copied the filter of the nodes,
// which can hold a set of them
TEST(HamiltonianShownNodes, TheFilterOfTheNodesIsNotCopiedForEachNode)
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  using Digraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  EXPECT_EQ(copies_on_a_cycle<Graph>(100), copies_on_a_cycle<Graph>(10));
  EXPECT_EQ(copies_on_a_cycle<Digraph>(100), copies_on_a_cycle<Digraph>(10));
}

// The triangle of the shown nodes satisfies Ore and Dirac, and with its arc
// from 0 to 1 hidden it does not: degrees and n of the shown subgraph,
// through filters of verdicts
TEST_F(HamiltonianUndirectedTest, FiltersOfVerdictsTakeTheShownSubgraph)
{
  using SN = Verdict_On_Nodes<Graph>;
  using SA = Verdict_On_Arcs<Graph>;
  static_assert(NodeFilter<SN, Graph> and ArcFilter<SA, Graph>);
  for (bool hide_01 : {false, true})
    {
      Graph k;
      complete_with_a_hidden_node(k, hide_01);
      EXPECT_EQ((Test_Hamiltonian_Sufficiency<Graph, SN, SA>()(k)), not hide_01) << hide_01;
      EXPECT_EQ((Test_Dirac_Condition<Graph, SN, SA>()(k)), not hide_01) << hide_01;
      EXPECT_EQ((Test_Dirac_Condition<Graph, SN, SA>().min_required_degree(k)), 2u);
      const auto [degree, node] = Test_Dirac_Condition<Graph, SN, SA>().find_min_degree_vertex(k);
      EXPECT_EQ(degree, hide_01 ? 1u : 2u);
      ASSERT_NE(node, nullptr);
      EXPECT_GE(node->get_info(), 0);
    }
}

// The same in a digraph: Woodall and Ghouila-Houri on the complete digraph
// of the shown nodes
TEST_F(HamiltonianDigraphTest, FiltersOfVerdictsTakeTheShownSubgraph)
{
  using SN = Verdict_On_Nodes<Digraph>;
  using SA = Verdict_On_Arcs<Digraph>;
  static_assert(NodeFilter<SN, Digraph> and ArcFilter<SA, Digraph>);
  for (bool hide_01 : {false, true})
    {
      Digraph k;
      complete_with_a_hidden_node(k, hide_01);
      EXPECT_EQ((Test_Hamiltonian_Sufficiency<Digraph, SN, SA>()(k)), not hide_01) << hide_01;
      EXPECT_EQ((Test_Dirac_Condition<Digraph, SN, SA>()(k)), not hide_01) << hide_01;
      const auto [degree, node] = Test_Dirac_Condition<Digraph, SN, SA>().find_min_degree_vertex(k);
      EXPECT_EQ(degree, hide_01 ? 1u : 2u);
      ASSERT_NE(node, nullptr);
      EXPECT_GE(node->get_info(), 0);
    }
}

// The threshold of Dirac does not copy the filter, which may own what cannot
// be copied
TEST(DiracThreshold, OfAFilterThatIsNotCopied)
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  struct Even
  {
    std::unique_ptr<int> divisor = std::make_unique<int>(2);

    bool operator()(Graph::Node * p) const { return p->get_info() % *divisor == 0; }
  };
  Graph g;
  for (int i = 0; i < 9; ++i)
    g.insert_node(i);
  EXPECT_EQ((Test_Dirac_Condition<Graph, Even>(Even{}).min_required_degree(g)), 3u); // of 5 nodes
  EXPECT_EQ(Test_Dirac_Condition<Graph>().min_required_degree(g), 5u); // of 9
}

// With one or two nodes there is no cycle, however many arcs: none is looked at
TEST(HamiltonianConditions, TwoNodesNeedNoLookAtTheirArcs)
{
  auto check = [] <class GT> (GT g)
    {
      static size_t calls;
      calls = 0;
      struct Count
      {
        bool operator()(typename GT::Arc *) const { ++calls; return true; }
      };
      for (int n = 0; n < 3; ++n)
        {
          EXPECT_FALSE((Test_Hamiltonian_Sufficiency<GT, Dft_Show_Node<GT>, Count>()(g))) << n;
          EXPECT_FALSE((Test_Dirac_Condition<GT, Dft_Show_Node<GT>, Count>()(g))) << n;
          EXPECT_EQ(calls, 0u) << n;
          auto p = g.insert_node(n);
          for (int i = 0; i < 10; ++i)
            {
              g.insert_arc(g.get_first_node(), p, i);
              g.insert_arc(p, g.get_first_node(), i);
            }
        }
      EXPECT_FALSE((Test_Dirac_Condition<GT, Dft_Show_Node<GT>, Count>()(g)) and calls == 0u); // three are looked at
      EXPECT_GT(calls, 0u);
    };
  check(List_Graph<Graph_Node<int>, Graph_Arc<int>>());
  check(List_Digraph<Graph_Node<int>, Graph_Arc<int>>());
}

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
