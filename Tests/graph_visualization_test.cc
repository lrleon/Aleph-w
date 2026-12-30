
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
 * @file graph_visualization_test.cc
 * @brief Tests for graph visualization utilities
 *
 * Tests for:
 * - generate_graph.H (Graphviz DOT generation)
 * - graph_to_tree.H (Graph to Tree_Node conversion)
 * - generate_spanning_tree_picture.H (Spanning tree shading)
 */

#include <gtest/gtest.h>
#include <cctype>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <algorithm>
#include <iomanip>
#include <locale>

#include <tpl_graph.H>
#include <tpl_graph_utils.H>
#include <generate_graph.H>
#include <graph_to_tree.H>
#include <generate_spanning_tree_picture.H>
#include <generate_tree.H>
#include <tpl_tree_node.H>
#include <ahSort.H>
#include <tpl_dynMapTree.H>

#include "allocation_failure.H"
#include "graph_harness.H"
#include "marked_numbers.H"

using namespace std;
using namespace testing;
using namespace Aleph;

// ============================================================================
// Test Fixtures
// ============================================================================

/// Simple graph for testing
class SimpleGraphTest : public Test
{
protected:
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  using Node = Graph::Node;
  using Arc = Graph::Arc;

  Graph g;
  Node* n1;
  Node* n2;
  Node* n3;

  void SetUp() override
  {
    n1 = g.insert_node(1);
    n2 = g.insert_node(2);
    n3 = g.insert_node(3);
    g.insert_arc(n1, n2, 10);
    g.insert_arc(n2, n3, 20);
    g.insert_arc(n1, n3, 30);
  }
};

/// Simple digraph for testing
class SimpleDigraphTest : public Test
{
protected:
  using Digraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  using Node = Digraph::Node;
  using Arc = Digraph::Arc;

  Digraph g;
  Node* n1;
  Node* n2;
  Node* n3;

  void SetUp() override
  {
    n1 = g.insert_node(1);
    n2 = g.insert_node(2);
    n3 = g.insert_node(3);
    g.insert_arc(n1, n2, 10);
    g.insert_arc(n2, n3, 20);
    g.insert_arc(n1, n3, 30);
  }
};

/// Tree graph for graph_to_tree conversion testing
class TreeGraphTest : public Test
{
protected:
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  using Node = Graph::Node;
  using Arc = Graph::Arc;

  Graph tree;
  Node* root;
  Node* child1;
  Node* child2;
  Node* grandchild;

  void SetUp() override
  {
    // Create a simple tree:
    //       root(1)
    //      /       |
    //   child1(2)  child2(3)
    //      |
    //   grandchild(4)
    root = tree.insert_node(1);
    child1 = tree.insert_node(2);
    child2 = tree.insert_node(3);
    grandchild = tree.insert_node(4);

    tree.insert_arc(root, child1, 0);
    tree.insert_arc(root, child2, 0);
    tree.insert_arc(child1, grandchild, 0);
  }
};

// ============================================================================
// generate_graph.H Tests - Graphviz DOT generation
// ============================================================================

TEST_F(SimpleGraphTest, GenerateGraphvizContainsGraphKeyword)
{
  ostringstream out;
  To_Graphviz<Graph>()(g, out);
  string result = out.str();

  // Should contain "graph {" for undirected graphs
  EXPECT_NE(result.find("graph {"), string::npos);
  // Should NOT contain "digraph"
  EXPECT_EQ(result.find("digraph {"), string::npos);
}

TEST_F(SimpleDigraphTest, GenerateGraphvizContainsDigraphKeyword)
{
  ostringstream out;
  To_Graphviz<Digraph>()(g, out);
  string result = out.str();

  // Should contain "digraph {" for directed graphs
  EXPECT_NE(result.find("digraph {"), string::npos);
}

TEST_F(SimpleGraphTest, GenerateGraphvizContainsAllNodes)
{
  ostringstream out;
  To_Graphviz<Graph>()(g, out);
  string result = out.str();

  // Should contain labels for all nodes
  EXPECT_NE(result.find("label = \"1\""), string::npos);
  EXPECT_NE(result.find("label = \"2\""), string::npos);
  EXPECT_NE(result.find("label = \"3\""), string::npos);
}

TEST_F(SimpleGraphTest, GenerateGraphvizContainsArcs)
{
  ostringstream out;
  To_Graphviz<Graph>()(g, out);
  string result = out.str();

  // Should contain "--" for undirected graph arcs
  EXPECT_NE(result.find("--"), string::npos);
}

TEST_F(SimpleDigraphTest, GenerateGraphvizContainsDirectedArcs)
{
  ostringstream out;
  To_Graphviz<Digraph>()(g, out);
  string result = out.str();

  // Should contain "->" for directed graph arcs
  EXPECT_NE(result.find("->"), string::npos);
}

TEST_F(SimpleGraphTest, GenerateGraphvizRespectRankdir)
{
  ostringstream out;
  To_Graphviz<Graph>()(g, out, Dft_Node_Attr<Graph>(), Dft_Arc_Attr<Graph>(), "TB");
  string result = out.str();

  EXPECT_NE(result.find("rankdir = TB"), string::npos);
}

TEST_F(SimpleGraphTest, GenerateGraphvizClosesWithBrace)
{
  ostringstream out;
  To_Graphviz<Graph>()(g, out);
  string result = out.str();

  // Should end with closing brace
  size_t lastBrace = result.rfind('}');
  EXPECT_NE(lastBrace, string::npos);
}

// Test default attribute functors
TEST_F(SimpleGraphTest, DftNodeAttrOutputsLabel)
{
  ostringstream out;
  Dft_Node_Attr<Graph>()(g, n1, out);
  string result = out.str();

  EXPECT_NE(result.find("label"), string::npos);
  EXPECT_NE(result.find("1"), string::npos);
}

TEST_F(SimpleGraphTest, DftArcAttrOutputsLabel)
{
  auto arc = g.get_first_arc();
  ostringstream out;
  Dft_Arc_Attr<Graph>()(g, arc, out);
  string result = out.str();

  EXPECT_NE(result.find("label"), string::npos);
}

namespace
{
  /// A number that is written between quotes
  struct Quoted
  {
    double value; ///< the number

    /// Writes it
    friend ostream & operator << (ostream & out, const Quoted & q) { return out << '"' << q.value << '"'; }
  };

  /// A thing with an id, that converts to it, and is written by its name
  struct Thing
  {
    /// Its id
    operator string_view() const { return "id"; }

    /// Writes its name
    friend ostream & operator << (ostream & out, const Thing &) { return out << "name"; }
  };

  /// What cannot be written
  struct Unwritable
  {
    /// Fails
    friend ostream & operator << (ostream & out, const Unwritable &)
    {
      out << "part";
      out.setstate(ios::failbit);
      return out;
    }
  };

  /// A number that is written with two decimals, as those that follow it
  struct Rounded
  {
    double value; ///< the number

    /// Writes it
    friend ostream & operator << (ostream & out, const Rounded & r)
    {
      return out << fixed << setprecision(2) << r.value;
    }
  };

  /// What changes when it is written
  struct Counted
  {
    int times = 0; ///< how many times it was written

    /// Writes them, with this one
    friend ostream & operator << (ostream & out, Counted & c) { return out << ++c.times; }
  };
}

// A quote in an info ended the label, and Graphviz rejected the rest. In
// every text of up to six characters of a quote, a backslash and a letter
TEST(GraphvizLabel, AQuoteOfAnInfoDoesNotEndIt)
{
  using Graph = List_Graph<Graph_Node<string>, Graph_Arc<string>>;
  Graph g;
  auto p = g.insert_node("");
  auto a = g.insert_arc(p, p, "");

  auto label_of = [&] (const string & info)
    {
      p->get_info() = info;
      a->get_info() = info;
      ostringstream node, arc;
      Dft_Node_Attr<Graph>()(g, p, node);
      Dft_Arc_Attr<Graph>()(g, a, arc);
      EXPECT_EQ(node.str(), arc.str());
      return node.str();
    };

  EXPECT_EQ(label_of("a\"b"), "label = \"a\\\"b\"");
  EXPECT_EQ(label_of("a\\\"b"), "label = \"a\\\"b\"");          // escaped already
  EXPECT_EQ(label_of("a\\nb\\l"), "label = \"a\\nb\\l\"");       // escapes of DOT
  EXPECT_EQ(label_of("a\\\\\"b"), "label = \"a\\\\\\\"b\"");     // a backslash, escaped, and a quote
  EXPECT_EQ(label_of("a\\"), "label = \"a\\\\\"");

  // Another info is written by its operator <<, with the format of the stream
  ostringstream out;
  out << fixed << setprecision(2);
  graphviz_detail::write_in_label(out, Quoted{1.5});
  graphviz_detail::write_in_label(out, 2.25);
  graphviz_detail::write_in_label(out, '"');
  EXPECT_EQ(out.str(), "\\\"1.50\\\"2.25\\\"");

  ostringstream name;
  graphviz_detail::write_in_label(name, Thing());
  EXPECT_EQ(name.str(), "name");
  EXPECT_TRUE(name.good());
  graphviz_detail::write_in_label(name, Unwritable());
  EXPECT_TRUE(name.fail());

  // A stream that throws for its state throws, and keeps the state: its
  // caller found it as if the info had been written
  for (const auto throws : {ios::failbit, ios::badbit | ios::failbit, ios::badbit})
    {
      ostringstream strict;
      strict.exceptions(throws);
      const bool fails = (throws & ios::failbit) != 0;
      if (fails)
        EXPECT_THROW(graphviz_detail::write_in_label(strict, Unwritable()), ios::failure) << throws;
      else
        EXPECT_NO_THROW(graphviz_detail::write_in_label(strict, Unwritable())) << throws;
      EXPECT_TRUE(strict.fail() and not strict.bad()) << throws;
      EXPECT_EQ(strict.exceptions(), throws);
      EXPECT_EQ(strict.str(), "part") << throws;
    }

  ostringstream left;
  graphviz_detail::write_in_label(left, Rounded{2.0 / 3});
  graphviz_detail::write_in_label(left, 1.0 / 3);
  EXPECT_EQ(left.str(), "0.670.33"); // the operator leaves the format, as before

  // and may take the info by reference
  using Counting = List_Graph<Graph_Node<Counted>, Graph_Arc<Counted>>;
  Counting h;
  auto q = h.insert_node(Counted());
  auto b = h.insert_arc(q, q, Counted());
  ostringstream counts;
  Dft_Node_Attr<Counting>()(h, q, counts);
  Dft_Arc_Attr<Counting>()(h, b, counts);
  EXPECT_EQ(counts.str(), "label = \"1\"label = \"1\"");

  string text;
  size_t texts = 0;
  auto check = [&] (auto && self) -> void
    {
      ++texts;
      // The label as Graphviz reads it: up to the first quote that no
      // backslash escapes, which is the last character
      const string label = label_of(text);
      size_t end = string("label = \"").size();
      while (end < label.size() and label[end] != '"')
        end += label[end] == '\\' ? 2 : 1;
      EXPECT_EQ(end, label.size() - 1) << text << " gives " << label;

      // and without the backslashes it has the characters of the text
      auto bare = [] (string s) { s.erase(remove(s.begin(), s.end(), '\\'), s.end()); return s; };
      EXPECT_EQ(bare(label), "label = \"" + bare(text) + "\"");

      if (text.size() == 6)
        return;
      for (const char c : {'"', '\\', 'n'})
        {
          text.push_back(c);
          self(self);
          text.pop_back();
        }
    };
  check(check);
  EXPECT_EQ(texts, 1093u);
}

// Test Dummy_Attr always returns false
TEST_F(SimpleGraphTest, DummyAttrReturnsFalse)
{
  Dummy_Attr<Graph> dummy;
  EXPECT_FALSE(dummy(n1));
  EXPECT_FALSE(dummy(g.get_first_arc()));
}

// ============================================================================
// generate_spanning_tree_picture.H Tests
// ============================================================================

TEST_F(SimpleGraphTest, ShadeSpanNodeReturnsEmptyForNullCookie)
{
  NODE_COOKIE(n1) = nullptr;
  Shade_Span_Node<Graph> shader;
  EXPECT_EQ(shader(n1), "");
}

TEST_F(SimpleGraphTest, ShadeSpanNodeReturnsShadowForNonNullCookie)
{
  NODE_COOKIE(n1) = n2; // non-null cookie
  Shade_Span_Node<Graph> shader;
  EXPECT_EQ(shader(n1), "SHADOW-NODE");
}

TEST_F(SimpleGraphTest, ShadeSpanArcReturnsArcForNullCookie)
{
  auto arc = g.get_first_arc();
  ARC_COOKIE(arc) = nullptr;
  Shade_Span_Arc<Graph> shader;
  EXPECT_EQ(shader(arc), "ARC");
}

TEST_F(SimpleGraphTest, ShadeSpanArcReturnsShadowForNonNullCookie)
{
  auto arc = g.get_first_arc();
  ARC_COOKIE(arc) = n1; // non-null cookie
  Shade_Span_Arc<Graph> shader;
  EXPECT_EQ(shader(arc), "SHADOW-ARC");
}

// ============================================================================
// graph_to_tree.H Tests
// ============================================================================

/// Converter from Graph::Node to int for Tree_Node
struct IntConvert
{
  using GraphNode = List_Graph<Graph_Node<int>, Graph_Arc<int>>::Node;
  void operator()(GraphNode* gnode, Tree_Node<int>* tnode)
  {
    tnode->get_key() = gnode->get_info();
  }
};

TEST_F(TreeGraphTest, GraphToTreeNodeCreatesRoot)
{
  Tree_Node<int>* treeRoot = 
    Graph_To_Tree_Node<Graph, int, IntConvert>()(tree, root);

  ASSERT_NE(treeRoot, nullptr);
  EXPECT_EQ(treeRoot->get_key(), 1);

  destroy_tree(treeRoot);
}

TEST_F(TreeGraphTest, GraphToTreeNodeCreatesChildren)
{
  Tree_Node<int>* treeRoot = 
    Graph_To_Tree_Node<Graph, int, IntConvert>()(tree, root);

  // Root should have children
  auto* firstChild = treeRoot->get_left_child();
  ASSERT_NE(firstChild, nullptr);

  // Count children
  int childCount = 0;
  for (auto* child = firstChild; child != nullptr; 
       child = child->get_right_sibling())
    childCount++;

  EXPECT_EQ(childCount, 2); // child1 and child2

  destroy_tree(treeRoot);
}

TEST_F(TreeGraphTest, GraphToTreeNodePreservesStructure)
{
  Tree_Node<int>* treeRoot = 
    Graph_To_Tree_Node<Graph, int, IntConvert>()(tree, root);

  // Find all node values
  set<int> values;
  function<void(Tree_Node<int>*)> collectValues = [&](Tree_Node<int>* node) {
    if (node == nullptr) return;
    values.insert(node->get_key());
    for (auto* child = node->get_left_child(); child != nullptr;
         child = child->get_right_sibling())
      collectValues(child);
  };

  collectValues(treeRoot);

  // Should contain all original values
  EXPECT_TRUE(values.count(1) > 0);
  EXPECT_TRUE(values.count(2) > 0);
  EXPECT_TRUE(values.count(3) > 0);
  EXPECT_TRUE(values.count(4) > 0);
  EXPECT_EQ(values.size(), 4u);

  destroy_tree(treeRoot);
}

TEST_F(TreeGraphTest, GraphToTreeNodeThrowsOnCyclicGraph)
{
  // Add an arc to create a cycle
  tree.insert_arc(grandchild, root, 0);

  using Converter = Graph_To_Tree_Node<Graph, int, IntConvert>;
  EXPECT_THROW(Converter()(tree, root), std::domain_error);
}

// A conversion marked the arcs, so that the next one on the same graph
// stopped at the root
TEST_F(TreeGraphTest, GraphToTreeNodeConvertsTheSameGraphAgain)
{
  for (int i = 0; i < 4; ++i)
    {
      SCOPED_TRACE(i);
      Tree_Node<int> * t = i < 2
        ? Graph_To_Tree_Node<Graph, int, IntConvert>()(tree, root)
        : graph_to_tree_node<Graph, int, IntConvert>(tree, root);
      size_t nodes = 0;
      t->traverse([&nodes](auto) { ++nodes; return true; });
      EXPECT_EQ(nodes, 4u);
      destroy_tree(t);
    }
}

namespace
{
  // A key that counts the keys that live
  struct Counted_Key
  {
    static inline long live = 0;
    int value = 0;

    Counted_Key() { ++live; }
    Counted_Key(const Counted_Key & k) : value(k.value) { ++live; }
    Counted_Key & operator = (const Counted_Key &) = default;
    ~Counted_Key() { --live; }
  };

  // Converts the first two nodes, and throws on the third
  struct Failing_Convert
  {
    static inline int calls = 0;

    void operator()(List_Graph<Graph_Node<int>, Graph_Arc<int>>::Node * gnode,
                    Tree_Node<Counted_Key> * tnode) const
    {
      if (++calls == 3)
        throw std::runtime_error("conversion");
      tnode->get_key().value = gnode->get_info();
    }
  };
}

// If the conversion threw, the tree built so far was lost
TEST_F(TreeGraphTest, GraphToTreeNodeFreesTheTreeIfTheConversionThrows)
{
  Failing_Convert::calls = 0;
  EXPECT_THROW((Graph_To_Tree_Node<Graph, Counted_Key, Failing_Convert>()(tree, root)),
               std::runtime_error);
  EXPECT_EQ(Counted_Key::live, 0);

  Failing_Convert::calls = 0;
  EXPECT_THROW((graph_to_tree_node<Graph, Counted_Key, Failing_Convert>(tree, root)),
               std::runtime_error);
  EXPECT_EQ(Counted_Key::live, 0);
}

// ============================================================================
// generate_tree.H Tests (additional to existing tests)
// ============================================================================

TEST_F(TreeGraphTest, GenerateTreeOutputsRoot)
{
  Tree_Node<int>* treeRoot = 
    Graph_To_Tree_Node<Graph, int, IntConvert>()(tree, root);

  ostringstream out;
  generate_tree(treeRoot, out);
  string result = out.str();

  // Should start with Root
  EXPECT_EQ(result.find("Root"), 0u);

  destroy_tree(treeRoot);
}

TEST_F(TreeGraphTest, GenerateTreeOutputsDeweyNotation)
{
  Tree_Node<int>* treeRoot = 
    Graph_To_Tree_Node<Graph, int, IntConvert>()(tree, root);

  ostringstream out;
  generate_tree(treeRoot, out);
  string result = out.str();

  // Should contain Node entries with Dewey notation
  EXPECT_NE(result.find("Node "), string::npos);

  destroy_tree(treeRoot);
}

TEST(GenerateTreeGraphvizTest, EscapesSpecialCharactersInLabels)
{
  struct RawWriter
  {
    string operator()(Tree_Node<string> * p) { return p->get_key(); }
  };

  auto * root = new Tree_Node<string>;
  root->get_key() = "say \"hi\"\npath\\leaf";

  ostringstream out;
  generate_tree_graphviz<Tree_Node<string>, RawWriter>(root, out);
  const string result = out.str();

  EXPECT_NE(result.find("label=\"say \\\"hi\\\"\\npath\\\\leaf\""), string::npos);
  EXPECT_EQ(result.find("label=\"say \"hi\""), string::npos);

  delete root;
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST_F(TreeGraphTest, FullPipelineGraphToTreeToOutput)
{
  // Convert graph to tree
  Tree_Node<int>* treeRoot = 
    Graph_To_Tree_Node<Graph, int, IntConvert>()(tree, root);

  // Generate tree output
  ostringstream out;
  generate_tree(treeRoot, out);
  string result = out.str();

  // Verify output is non-empty and has expected structure
  EXPECT_FALSE(result.empty());
  EXPECT_NE(result.find("Root"), string::npos);
  EXPECT_NE(result.find("\"1\""), string::npos); // Root value

  destroy_tree(treeRoot);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST(EmptyGraphTest, GenerateGraphvizHandlesEmptyGraph)
{
  List_Graph<Graph_Node<int>, Graph_Arc<int>> emptyGraph;

  ostringstream out;
  To_Graphviz<List_Graph<Graph_Node<int>, Graph_Arc<int>>>()(emptyGraph, out);
  string result = out.str();

  // Should still produce valid DOT structure
  EXPECT_NE(result.find("graph {"), string::npos);
  EXPECT_NE(result.find("}"), string::npos);
}

TEST(SingleNodeGraphTest, GenerateGraphvizHandlesSingleNode)
{
  List_Graph<Graph_Node<int>, Graph_Arc<int>> g;
  g.insert_node(42);

  ostringstream out;
  To_Graphviz<List_Graph<Graph_Node<int>, Graph_Arc<int>>>()(g, out);
  string result = out.str();

  EXPECT_NE(result.find("42"), string::npos);
}

TEST(SingleNodeTreeTest, GraphToTreeNodeHandlesSingleNode)
{
  List_Graph<Graph_Node<int>, Graph_Arc<int>> g;
  auto* node = g.insert_node(42);

  struct Conv {
    void operator()(decltype(node) gn, Tree_Node<int>* tn) {
      tn->get_key() = gn->get_info();
    }
  };

  Tree_Node<int>* treeRoot = 
    Graph_To_Tree_Node<List_Graph<Graph_Node<int>, Graph_Arc<int>>, int, Conv>()(g, node);

  ASSERT_NE(treeRoot, nullptr);
  EXPECT_EQ(treeRoot->get_key(), 42);
  EXPECT_EQ(treeRoot->get_left_child(), nullptr);

  destroy_tree(treeRoot);
}

// ============================================================================
// Type Traits Tests
// ============================================================================

TEST(TypeTraitsTest, DftWriteConvertsToString)
{
  Tree_Node<int> node;
  node.get_key() = 123;

  Dft_Write<Tree_Node<int>> writer;
  string result = writer(&node);

  EXPECT_EQ(result, "123");
}

// ============================================================================
// Additional generate_graph.H Tests
// ============================================================================

// Test digraph_graphviz() - always outputs digraph format
TEST_F(SimpleGraphTest, DigraphGraphvizForcesDigraphFormat)
{
  // Custom functors for digraph_graphviz
  struct NodeAttr {
    void operator()(const Graph&, Node* n, ostream& out) {
      out << "label=\"" << n->get_info() << "\"";
    }
  };
  struct ArcAttr {
    void operator()(const Graph&, Arc* a, ostream& out) {
      out << "label=\"" << a->get_info() << "\"";
    }
  };

  ostringstream out;
  digraph_graphviz<Graph, NodeAttr, ArcAttr, Dft_Show_Node<Graph>, Dft_Show_Arc<Graph>>
    (g, out);
  string result = out.str();

  // Should contain "digraph {" even for undirected graph
  EXPECT_NE(result.find("digraph {"), string::npos);
  EXPECT_NE(result.find("->"), string::npos);
}

// Test Generate_Graphviz struct
TEST_F(SimpleGraphTest, GenerateGraphvizStructWorks)
{
  struct WriteNode {
    string operator()(Node* n) const { return to_string(n->get_info()); }
  };
  struct WriteArc {
    string operator()(Arc* a) const { return to_string(a->get_info()); }
  };

  ostringstream out;
  Generate_Graphviz<Graph, WriteNode, WriteArc>()(g, out);
  string result = out.str();

  EXPECT_NE(result.find("graph {"), string::npos);
  EXPECT_NE(result.find("rankdir = TB"), string::npos);
}

// Test custom rankdir values
TEST_F(SimpleGraphTest, GenerateGraphvizDifferentRankdirs)
{
  const vector<string> rankdirs = {"TB", "BT", "LR", "RL"};

  for (const auto& dir : rankdirs) {
    ostringstream out;
    To_Graphviz<Graph>()(g, out, Dft_Node_Attr<Graph>(), Dft_Arc_Attr<Graph>(), dir);
    string result = out.str();
    EXPECT_NE(result.find("rankdir = " + dir), string::npos) 
      << "Failed for rankdir: " << dir;
  }
}

// Test with string node info
TEST(StringNodeGraphTest, GenerateGraphvizWithStringNodes)
{
  using SGraph = List_Graph<Graph_Node<string>, Graph_Arc<int>>;
  SGraph g;
  auto* a = g.insert_node("Alpha");
  auto* b = g.insert_node("Beta");
  g.insert_arc(a, b, 1);

  ostringstream out;
  To_Graphviz<SGraph>()(g, out);
  string result = out.str();

  EXPECT_NE(result.find("Alpha"), string::npos);
  EXPECT_NE(result.find("Beta"), string::npos);
}

// Test with double arc weights
TEST(DoubleArcGraphTest, GenerateGraphvizWithDoubleArcs)
{
  using DGraph = List_Graph<Graph_Node<int>, Graph_Arc<double>>;
  DGraph g;
  auto* a = g.insert_node(1);
  auto* b = g.insert_node(2);
  g.insert_arc(a, b, 3.14159);

  ostringstream out;
  To_Graphviz<DGraph>()(g, out);
  string result = out.str();

  EXPECT_NE(result.find("3.14"), string::npos);
}

// Test DAG with rank_graphviz
TEST(DAGTest, RankGraphvizCreatesSubgraphs)
{
  using DAG = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  DAG g;
  
  // Create a simple DAG: 1 -> 2 -> 3
  auto* n1 = g.insert_node(1);
  auto* n2 = g.insert_node(2);
  auto* n3 = g.insert_node(3);
  g.insert_arc(n1, n2, 0);
  g.insert_arc(n2, n3, 0);

  struct NodeAttr {
    void operator()(const DAG&, DAG::Node* n, ostream& out) {
      out << "label=\"" << n->get_info() << "\"";
    }
  };
  struct ArcAttr {
    void operator()(const DAG&, DAG::Arc*, ostream& out) {
      out << "";
    }
  };

  ostringstream out;
  size_t numRanks = rank_graphviz<DAG, NodeAttr, ArcAttr, 
                                   Dft_Show_Node<DAG>, Dft_Show_Arc<DAG>>(g, out);

  string result = out.str();

  // Should have multiple ranks
  EXPECT_GE(numRanks, 1u);
  // Should contain subgraph declarations
  EXPECT_NE(result.find("subgraph"), string::npos);
  EXPECT_NE(result.find("rank"), string::npos);
}

// ============================================================================
// Additional generate_tree.H Tests
// ============================================================================

// Test generate_forest with multiple trees
TEST(ForestTest, GenerateForestOutputsMultipleTrees)
{
  // Create a forest of 3 single-node trees as siblings
  Tree_Node<int>* tree1 = new Tree_Node<int>;
  Tree_Node<int>* tree2 = new Tree_Node<int>;
  Tree_Node<int>* tree3 = new Tree_Node<int>;

  tree1->get_key() = 100;
  tree2->get_key() = 200;
  tree3->get_key() = 300;

  // Link as siblings
  tree1->insert_right_sibling(tree2);
  tree2->insert_right_sibling(tree3);

  ostringstream out;
  generate_forest(tree1, out);
  string result = out.str();

  // Should contain all three roots
  EXPECT_NE(result.find("100"), string::npos);
  EXPECT_NE(result.find("200"), string::npos);
  EXPECT_NE(result.find("300"), string::npos);

  // Should have multiple "Root" entries
  size_t firstRoot = result.find("Root");
  size_t secondRoot = result.find("Root", firstRoot + 1);
  size_t thirdRoot = result.find("Root", secondRoot + 1);
  
  EXPECT_NE(firstRoot, string::npos);
  EXPECT_NE(secondRoot, string::npos);
  EXPECT_NE(thirdRoot, string::npos);

  // Clean up - siblings are not automatically deleted
  delete tree1;
  delete tree2;
  delete tree3;
}

// Test custom Write functor
TEST(CustomWriteTest, GenerateTreeWithCustomWriter)
{
  struct HexWriter {
    string operator()(Tree_Node<int>* p) {
      ostringstream ss;
      ss << "0x" << hex << p->get_key();
      return ss.str();
    }
  };

  Tree_Node<int>* root = new Tree_Node<int>;
  root->get_key() = 255;

  ostringstream out;
  generate_tree<Tree_Node<int>, HexWriter>(root, out);
  string result = out.str();

  EXPECT_NE(result.find("0xff"), string::npos);

  delete root;
}

// Test deep tree (many levels)
TEST(DeepTreeTest, GenerateTreeHandlesDeepTree)
{
  const int DEPTH = 10;
  Tree_Node<int>* root = new Tree_Node<int>;
  root->get_key() = 0;

  Tree_Node<int>* current = root;
  for (int i = 1; i < DEPTH; ++i) {
    Tree_Node<int>* child = new Tree_Node<int>;
    child->get_key() = i;
    current->insert_leftmost_child(child);
    current = child;
  }

  ostringstream out;
  generate_tree(root, out);
  string result = out.str();

  // Should contain all nodes
  for (int i = 0; i < DEPTH; ++i) {
    EXPECT_NE(result.find("\"" + to_string(i) + "\""), string::npos)
      << "Missing node " << i;
  }

  // Should have deep Dewey notation like "0.0.0.0..."
  // The deepest node would have 9 dots in its Dewey number
  EXPECT_NE(result.find("Node 0.0.0.0"), string::npos);

  destroy_tree(root);
}

// Test wide tree (many siblings)
TEST(WideTreeTest, GenerateTreeHandlesWideTree)
{
  const int WIDTH = 10;
  Tree_Node<int>* root = new Tree_Node<int>;
  root->get_key() = 0;

  for (int i = 1; i <= WIDTH; ++i) {
    Tree_Node<int>* child = new Tree_Node<int>;
    child->get_key() = i;
    root->insert_rightmost_child(child);
  }

  ostringstream out;
  generate_tree(root, out);
  string result = out.str();

  // Should contain all children
  for (int i = 1; i <= WIDTH; ++i) {
    EXPECT_NE(result.find("\"" + to_string(i) + "\""), string::npos)
      << "Missing child " << i;
  }

  destroy_tree(root);
}

// ============================================================================
// graph_to_tree.H Additional Tests  
// ============================================================================

// Test free function graph_to_tree_node (not just the class)
TEST_F(TreeGraphTest, FreeFunctionGraphToTreeNodeWorks)
{
  Tree_Node<int>* treeRoot = 
    graph_to_tree_node<Graph, int, IntConvert, Dft_Show_Arc<Graph>>(tree, root);

  ASSERT_NE(treeRoot, nullptr);
  EXPECT_EQ(treeRoot->get_key(), 1);

  destroy_tree(treeRoot);
}

// Test with different starting nodes
TEST_F(TreeGraphTest, GraphToTreeNodeFromDifferentRoot)
{
  // Start from child1 instead of root
  Tree_Node<int>* treeRoot = 
    Graph_To_Tree_Node<Graph, int, IntConvert>()(tree, child1);

  ASSERT_NE(treeRoot, nullptr);
  EXPECT_EQ(treeRoot->get_key(), 2); // child1's value

  // Should have grandchild as child (and root as parent via traversal)
  auto* firstChild = treeRoot->get_left_child();
  ASSERT_NE(firstChild, nullptr);

  destroy_tree(treeRoot);
}

// Test converter that transforms data
TEST_F(TreeGraphTest, GraphToTreeNodeWithTransformingConverter)
{
  struct DoubleConvert {
    using GNode = List_Graph<Graph_Node<int>, Graph_Arc<int>>::Node;
    void operator()(GNode* gnode, Tree_Node<int>* tnode) {
      tnode->get_key() = gnode->get_info() * 2; // Double the value
    }
  };

  Tree_Node<int>* treeRoot = 
    Graph_To_Tree_Node<Graph, int, DoubleConvert>()(tree, root);

  EXPECT_EQ(treeRoot->get_key(), 2); // 1 * 2 = 2

  destroy_tree(treeRoot);
}

// Test with string keys in tree
TEST_F(TreeGraphTest, GraphToTreeNodeWithStringKeys)
{
  struct StringConvert {
    using GNode = List_Graph<Graph_Node<int>, Graph_Arc<int>>::Node;
    void operator()(GNode* gnode, Tree_Node<string>* tnode) {
      tnode->get_key() = "Node_" + to_string(gnode->get_info());
    }
  };

  Tree_Node<string>* treeRoot = 
    Graph_To_Tree_Node<Graph, string, StringConvert>()(tree, root);

  EXPECT_EQ(treeRoot->get_key(), "Node_1");

  destroy_tree(treeRoot);
}

// ============================================================================
// Custom Filter Tests
// ============================================================================

// Custom arc filter that only shows arcs with weight > threshold
template <typename GT>
struct WeightFilter
{
  int threshold = 15;
  
  bool operator()(typename GT::Arc* a) const {
    return a->get_info() > threshold;
  }
};

TEST_F(SimpleGraphTest, GenerateGraphvizWithArcFilter)
{
  // Our graph has arcs with weights 10, 20, 30
  // Filter should only show arcs > 15 (so 20 and 30)
  
  struct NodeAttr {
    void operator()(const Graph&, Node* n, ostream& out) {
      out << "label=\"" << n->get_info() << "\"";
    }
  };
  struct ArcAttr {
    void operator()(const Graph&, Arc* a, ostream& out) {
      out << "label=\"" << a->get_info() << "\"";
    }
  };

  ostringstream out;
  generate_graphviz<Graph, NodeAttr, ArcAttr, Dft_Show_Node<Graph>, WeightFilter<Graph>>
    (g, out, NodeAttr(), ArcAttr(), "LR");
  string result = out.str();

  // Should contain arcs with weight 20 and 30
  EXPECT_NE(result.find("20"), string::npos);
  EXPECT_NE(result.find("30"), string::npos);
  // Should NOT contain arc with weight 10
  EXPECT_EQ(result.find("\"10\""), string::npos);
}

// ============================================================================
// Stress Tests
// ============================================================================

TEST(LargeGraphTest, GenerateGraphvizHandlesLargeGraph)
{
  using LGraph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  LGraph g;
  
  const int NUM_NODES = 100;
  vector<LGraph::Node*> nodes;
  
  // Create nodes
  for (int i = 0; i < NUM_NODES; ++i) {
    nodes.push_back(g.insert_node(i));
  }
  
  // Create a path
  for (int i = 0; i < NUM_NODES - 1; ++i) {
    g.insert_arc(nodes[i], nodes[i + 1], i);
  }

  ostringstream out;
  To_Graphviz<LGraph>()(g, out);
  string result = out.str();

  // Should produce valid output
  EXPECT_NE(result.find("graph {"), string::npos);
  EXPECT_NE(result.find("}"), string::npos);
  
  // Should contain first and last nodes
  EXPECT_NE(result.find("\"0\""), string::npos);
  EXPECT_NE(result.find("\"99\""), string::npos);
}

TEST(LargeTreeTest, GraphToTreeNodeHandlesLargeTree)
{
  using LGraph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  LGraph tree;
  
  const int NUM_NODES = 100;
  vector<LGraph::Node*> nodes;
  
  // Create nodes
  for (int i = 0; i < NUM_NODES; ++i) {
    nodes.push_back(tree.insert_node(i));
  }
  
  // Create a binary-ish tree structure
  for (int i = 1; i < NUM_NODES; ++i) {
    int parent = (i - 1) / 2;
    tree.insert_arc(nodes[parent], nodes[i], 0);
  }

  struct Conv {
    void operator()(LGraph::Node* gn, Tree_Node<int>* tn) {
      tn->get_key() = gn->get_info();
    }
  };

  Tree_Node<int>* treeRoot = 
    Graph_To_Tree_Node<LGraph, int, Conv>()(tree, nodes[0]);

  ASSERT_NE(treeRoot, nullptr);
  EXPECT_EQ(treeRoot->get_key(), 0);

  // Count all nodes
  int count = 0;
  function<void(Tree_Node<int>*)> countNodes = [&](Tree_Node<int>* node) {
    if (node == nullptr) return;
    count++;
    for (auto* child = node->get_left_child(); child != nullptr;
         child = child->get_right_sibling())
      countNodes(child);
  };
  countNodes(treeRoot);

  EXPECT_EQ(count, NUM_NODES);

  destroy_tree(treeRoot);
}

// ============================================================================
// A filter of the nodes: the writers leave out the hidden nodes and the arcs
// that lead to them (V1)
// ============================================================================

namespace
{
  using Named_Digraph = List_Digraph<Graph_Node<string>, Graph_Arc<int>>;
  using Named_Graph = List_Graph<Graph_Node<string>, Graph_Arc<int>>;

  /// Hides the nodes named "hidden"
  template <class GT>
  struct Not_Hidden
  {
    bool operator () (typename GT::Node * p) const { return p->get_info() != "hidden"; }
  };

  /// The name of a node, as Generate_Graphviz writes it
  template <class GT>
  struct Name_Of
  {
    string operator () (typename GT::Node * p) const { return p->get_info(); }
  };

  /// The label of an arc, as Generate_Graphviz writes it
  template <class GT>
  struct Label_Of
  {
    string operator () (typename GT::Arc * a) const { return to_string(a->get_info()); }
  };

  /// What a writer writes, or what it throws
  template <class Write>
  string written(Write write)
  {
    ostringstream out;
    try
      {
        write(out);
      }
    catch (const exception & e)
      {
        return string("throws ") + e.what();
      }
    return out.str();
  }

  /// Whether a writer wrote the node "visible" alone, without arcs
  bool visible_alone(const string & s)
  {
    return s.find("\"visible\"") != string::npos and s.find("hidden") == string::npos
      and s.find("->") == string::npos and s.find("--") == string::npos and s.find("-1") == string::npos;
  }

  /// The arc from "visible" to "hidden", in a graph or a digraph
  template <class GT>
  void visible_to_hidden(GT & g)
  {
    g.insert_arc(g.insert_node("visible"), g.insert_node("hidden"), 7);
  }
} // namespace

// An arc from a shown node to a hidden one: every writer writes the shown
// node alone. To_Graphviz threw "key not found" on its two first writers and
// wrote the hidden node among the ranks, and Generate_Graphviz wrote an arc
// to a node -1
TEST(GraphvizNodeFilter, AnArcToAHiddenNodeIsNotWritten)
{
  Named_Digraph d;
  visible_to_hidden(d);
  To_Graphviz<Named_Digraph, Dft_Node_Attr<Named_Digraph>, Dft_Arc_Attr<Named_Digraph>,
              Not_Hidden<Named_Digraph>> to_dot;
  EXPECT_TRUE(visible_alone(written([&] (ostream & out) { to_dot(d, out); }))) << "operator ()";
  EXPECT_TRUE(visible_alone(written([&] (ostream & out) { to_dot.digraph(d, out); }))) << "digraph";
  EXPECT_TRUE(visible_alone(written([&] (ostream & out) { to_dot.ranks(d, out); }))) << "ranks";
  Generate_Graphviz<Named_Digraph, Name_Of<Named_Digraph>, Label_Of<Named_Digraph>,
                    Dummy_Attr<Named_Digraph>, Dummy_Attr<Named_Digraph>,
                    Dummy_Attr<Named_Digraph>, Dummy_Attr<Named_Digraph>,
                    Dft_Show_Arc<Named_Digraph>, Not_Hidden<Named_Digraph>> generate;
  EXPECT_TRUE(visible_alone(written([&] (ostream & out) { generate(d, out); })))
    << "Generate_Graphviz";

  Named_Graph g;
  visible_to_hidden(g);
  To_Graphviz<Named_Graph, Dft_Node_Attr<Named_Graph>, Dft_Arc_Attr<Named_Graph>,
              Not_Hidden<Named_Graph>> graph_to_dot;
  EXPECT_TRUE(visible_alone(written([&] (ostream & out) { graph_to_dot(g, out); })))
    << "operator () of a graph";
}

// Without a shown node, the ranks are none
TEST(GraphvizNodeFilter, RanksOfNoShownNodeAreNone)
{
  Named_Digraph d;
  d.insert_arc(d.insert_node("hidden"), d.insert_node("hidden"), 1);
  ostringstream out;
  const size_t ranks = rank_graphviz<Named_Digraph, Dft_Node_Attr<Named_Digraph>,
                                     Dft_Arc_Attr<Named_Digraph>, Not_Hidden<Named_Digraph>,
                                     Dft_Show_Arc<Named_Digraph>>(d, out);
  EXPECT_EQ(ranks, 0u);
  EXPECT_EQ(out.str().find("subgraph"), string::npos);
}

namespace
{
  /// Shows the nodes of a mask of their numbers; the writers build it by
  /// default, so that the mask is that of the case that runs
  template <class GT>
  struct Shown_By_Mask
  {
    static inline unsigned long shown = 0;

    bool operator () (typename GT::Node * p) const noexcept
    {
      return ((shown >> p->get_info()) & 1UL) != 0;
    }
  };

  /// The label of an arc, by its number
  template <class GT>
  struct Number_Of_Arc
  {
    string operator () (typename GT::Arc * a) const { return to_string(a->get_info()); }
  };

  /// The label of a node, by its number
  template <class GT>
  struct Number_Of_Node
  {
    string operator () (typename GT::Node * p) const { return to_string(p->get_info()); }
  };

  /// Where the digits of s from i end
  size_t end_of_digits(const string & s, size_t i)
  {
    while (i < s.size() and isdigit(static_cast<unsigned char>(s[i])))
      ++i;
    return i;
  }

  /// What a writer wrote, without its empty lines, with each node by its
  /// label and its rank, not by its number, and the lines sorted: the same
  /// text for two graphs that give their nodes in other orders, as a sparse
  /// graph does, which keeps them by their addresses
  string canonical(const string & text)
  {
    DynMapTree<string, string> label; // of each number
    DynList<string> lines;
    string rank, line;
    istringstream in(text);
    while (getline(in, line))
      {
        if (line.empty())
          continue;
        const size_t e = end_of_digits(line, 0);
        const size_t i = e == 0 ? string::npos : line.find_first_not_of(' ', e);
        if (line.rfind("subgraph rank_", 0) == 0)
          rank = line.substr(14);
        else if (i != string::npos and line[i] == '[') // a node: i [ ... label = "x" ... ]
          {
            const size_t l = line.find("label = \"", i);
            const size_t b = l == string::npos ? i : l + 9;
            label.insert(line.substr(0, e), line.substr(b, line.find('"', b) - b));
            line = "node " + line.substr(i) + " rank " + rank;
          }
        else if (i != string::npos and (line.compare(i, 2, "->") == 0 or line.compare(i, 2, "--") == 0))
          { // an arc: i -> j [ ... ]
            const size_t j = line.find_first_not_of(' ', i + 2);
            const size_t k = end_of_digits(line, j == string::npos ? line.size() : j);
            if (j != string::npos and k > j and label.has(line.substr(0, e))
                and label.has(line.substr(j, k - j)))
              line = "arc " + label.find(line.substr(0, e)) + line.substr(i, 2)
                     + label.find(line.substr(j, k - j)) + line.substr(k);
          }
        lines.append(line);
      }
    string s;
    Aleph::sort(lines).for_each([&s] (const string & l) { s += l + "\n"; });
    return s;
  }
} // namespace

template <class GT>
class GraphvizShownNodes : public ::testing::Test {};

TYPED_TEST_SUITE(GraphvizShownNodes, graph_harness::All_Kinds);

// Every multigraph of the domain with every set of shown nodes: each writer
// writes, or throws, what it writes of the subgraph of the shown nodes and
// of the arcs between them, built apart with them in the same order, the
// nodes by their labels
TYPED_TEST(GraphvizShownNodes, EachWriterWritesTheSubgraph)
{
  using GT = TypeParam;
  using namespace graph_harness;
  using Mask = Shown_By_Mask<GT>;
  const bool digraph = GT().is_digraph();
  Check check("the writers of generate_graph.H, with a filter of the nodes");

  for_each_spec(domain(3, 3), digraph, [&] (const Spec & s)
    {
      Built<GT> b(s);
      for (unsigned long shown = 0; shown < (1UL << s.n); ++shown)
        {
          GT sub;
          typename GT::Node * in_sub[8] = {};
          for (int i = 0; i < s.n; ++i)
            if (((shown >> i) & 1UL) != 0)
              in_sub[i] = sub.insert_node(i);
          for (size_t i = 0; i < s.arcs.size(); ++i)
            if (in_sub[s.arcs[i][0]] != nullptr and in_sub[s.arcs[i][1]] != nullptr)
              sub.insert_arc(in_sub[s.arcs[i][0]], in_sub[s.arcs[i][1]], int(i));

          Mask::shown = shown;
          To_Graphviz<GT, Dft_Node_Attr<GT>, Dft_Arc_Attr<GT>, Mask> filtered;
          To_Graphviz<GT> whole;
          Generate_Graphviz<GT, Number_Of_Node<GT>, Number_Of_Arc<GT>, Dummy_Attr<GT>,
                            Dummy_Attr<GT>, Dummy_Attr<GT>, Dummy_Attr<GT>,
                            Dft_Show_Arc<GT>, Mask> filtered_by_names;
          Generate_Graphviz<GT, Number_Of_Node<GT>, Number_Of_Arc<GT>> whole_by_names;
          const string at = "nodes " + to_string(shown) + ": ";

          auto differ = [] (auto write_filtered, auto write_sub)
            {
              const string a = written(write_filtered), b = written(write_sub);
              return a != b and canonical(a) != canonical(b);
            };
          check.run();
          if (differ([&] (ostream & o) { filtered(b.g, o); }, [&] (ostream & o) { whole(sub, o); }))
            check.fail(s, at + "operator ()");
          if (differ([&] (ostream & o) { filtered.digraph(b.g, o); },
                     [&] (ostream & o) { whole.digraph(sub, o); }))
            check.fail(s, at + "digraph()");
          if (digraph and differ([&] (ostream & o) { filtered.ranks(b.g, o); },
                                 [&] (ostream & o) { whole.ranks(sub, o); }))
            check.fail(s, at + "ranks()");
          if (differ([&] (ostream & o) { filtered_by_names(b.g, o); },
                     [&] (ostream & o) { whole_by_names(sub, o); }))
            check.fail(s, at + "Generate_Graphviz");
        }
    });

  check.expect();
}

// ============================================================================
// Filters of the user that the writers took before 7.11.2: results that
// convert to bool only explicitly, a pointer taken only as a temporary, as
// the iterators give it, a const filter of the nodes, which the writers
// build by value, and a filter of the arcs by const reference or without
// the operator &
// ============================================================================

namespace
{
  using Labeled_Digraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;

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
  struct Verdict_On_Nodes
  {
    /// Whether p is shown
    Verdict operator () (Labeled_Digraph::Node * p) const noexcept { return {p->get_info() >= 0}; }
  };

  /// Shows the arcs whose label is not zero
  struct Verdict_On_Arcs
  {
    /// Whether a is shown
    Verdict operator () (Labeled_Digraph::Arc * a) const noexcept { return {a->get_info() != 0}; }
  };

  /// Shows the nodes whose label is not negative, given by a temporary
  struct Temporary_Nodes
  {
    /// Whether p is shown
    bool operator () (Labeled_Digraph::Node *&& p) const noexcept { return p->get_info() >= 0; }
  };

  /// Shows the arcs whose label is not zero, given by a temporary
  struct Temporary_Arcs
  {
    /// Whether a is shown
    bool operator () (Labeled_Digraph::Arc *&& a) const noexcept { return a->get_info() != 0; }
  };

  /// Shows the nodes whose label reaches min, which a value-initialized
  /// filter takes as 0
  struct At_Least
  {
    int min; ///< The least label shown

    /// Whether p is shown
    bool operator () (Labeled_Digraph::Node * p) const noexcept { return p->get_info() >= min; }
  };

  /// Shows the arcs whose label is positive
  struct Positive_Arcs
  {
    /// Whether a is shown
    bool operator () (Labeled_Digraph::Arc * a) const noexcept { return a->get_info() > 0; }
  };

  /// Shows the arcs whose label is positive, without the operator &
  struct Positive_Arcs_Without_Address
  {
    /// Whether a is shown
    bool operator () (Labeled_Digraph::Arc * a) const noexcept { return a->get_info() > 0; }

    /// No address of the filter
    Positive_Arcs_Without_Address * operator & () = delete;
  };

  /// The text of a node or of an arc: its label
  struct Label_Text
  {
    /// The label of p
    string operator () (Labeled_Digraph::Node * p) const { return to_string(p->get_info()); }

    /// The label of a
    string operator () (Labeled_Digraph::Arc * a) const { return to_string(a->get_info()); }
  };

  /// The arcs that a writer wrote, or -1 if it threw
  long long arrows_in(const string & s)
  {
    if (s.rfind("throws", 0) == 0)
      return -1;
    long long n = 0;
    for (size_t pos = s.find("->"); pos != string::npos; pos = s.find("->", pos + 2))
      ++n;
    return n;
  }

  /// The arcs that each writer of SN and sa writes on g, those of the
  /// ranks only if with_ranks; a reference sa must outlive the call
  template <class SN, class SA, bool with_ranks>
  Array<long long> arrows_of_each_writer(Labeled_Digraph & g, SA sa)
  {
    using GT = Labeled_Digraph;
    Array<long long> arrows;
    To_Graphviz<GT, Dft_Node_Attr<GT>, Dft_Arc_Attr<GT>, SN, SA> to(sa);
    arrows.append(arrows_in(written([&] (ostream & out) { to(g, out); })));
    arrows.append(arrows_in(written([&] (ostream & out) { to.digraph(g, out); })));
    if constexpr (with_ranks)
      arrows.append(arrows_in(written([&] (ostream & out) { to.ranks(g, out); })));
    Generate_Graphviz<GT, Label_Text, Label_Text, Dummy_Attr<GT>, Dummy_Attr<GT>,
                      Dummy_Attr<GT>, Dummy_Attr<GT>, SA, SN> generate(sa);
    arrows.append(arrows_in(written([&] (ostream & out) { generate(g, out); })));
    return arrows;
  }

  /// The arrows of each writer, as text
  string text_of(const Array<long long> & arrows)
  {
    string s;
    for (size_t i = 0; i < arrows.size(); ++i)
      s += (i == 0 ? "" : " ") + to_string(arrows[i]);
    return s;
  }

  /// A path a, b, c of shown arcs, a hidden arc from a to c, another one
  /// from c to a, which would close a cycle, and an arc to a node of a
  /// negative label: every writer of SN and SA writes the two arcs of the
  /// path, and the ranks are three
  template <class SN, class SA>
  void expect_the_path_of_three_nodes()
  {
    using GT = Labeled_Digraph;
    static_assert(NodeFilter<SN, GT> and ArcFilter<SA, GT>);
    GT g;
    auto a = g.insert_node(0), b = g.insert_node(1), c = g.insert_node(2), h = g.insert_node(-1);
    g.insert_arc(a, b, 1);
    g.insert_arc(b, c, 1);
    g.insert_arc(a, c, 0);
    g.insert_arc(c, a, 0);
    g.insert_arc(c, h, 1);

    EXPECT_EQ(text_of(arrows_of_each_writer<SN, SA, true>(g, SA())), "2 2 2 2");
    ostringstream out;
    EXPECT_EQ((rank_graphviz<GT, Dft_Node_Attr<GT>, Dft_Arc_Attr<GT>, SN, SA>(g, out)), 3u);
  }
} // namespace

TEST(GraphvizUserFilters, FiltersOfVerdictsGiveTheSubgraph)
{
  expect_the_path_of_three_nodes<Verdict_On_Nodes, Verdict_On_Arcs>();
}

TEST(GraphvizUserFilters, FiltersOfTemporaryPointersGiveTheSubgraph)
{
  expect_the_path_of_three_nodes<Temporary_Nodes, Temporary_Arcs>();
}

// The ranks copied the filter of the nodes, which can hold a set of them,
// for the arcs of each node
TEST(GraphvizUserFilters, TheFilterOfTheNodesIsNotCopiedForEachNode)
{
  using GT = Labeled_Digraph;
  using SN = graph_filters::Counts_Its_Copies;
  using graph_filters::copies_in;
  auto copies_on_a_path = [] (int n)
    {
      GT g;
      auto last = g.insert_node(0);
      for (int i = 1; i < n; ++i)
        {
          auto p = g.insert_node(i);
          g.insert_arc(last, p, 1);
          last = p;
        }
      To_Graphviz<GT, Dft_Node_Attr<GT>, Dft_Arc_Attr<GT>, SN> to;
      ostringstream out;
      string s = to_string(copies_in([&] { to(g, out); }));
      s += ' ' + to_string(copies_in([&] { to.digraph(g, out); }));
      return s + ' ' + to_string(copies_in([&] { to.ranks(g, out); }));
    };
  EXPECT_EQ(copies_on_a_path(100), copies_on_a_path(10));
}

// A const filter of the nodes, which the writers build by value: its least
// label is 0, and the node of a negative label is not written
TEST(GraphvizUserFilters, AConstFilterOfTheNodesIsValueInitialized)
{
  using GT = Labeled_Digraph;
  static_assert(NodeFilter<const At_Least, GT>);
  GT g;
  auto a = g.insert_node(0), b = g.insert_node(1);
  g.insert_node(-1);
  g.insert_arc(a, b, 1);

  EXPECT_EQ(text_of(arrows_of_each_writer<const At_Least, Dft_Show_Arc<GT>, true>(g, Dft_Show_Arc<GT>())),
            "1 1 1 1");
  ostringstream out;
  To_Graphviz<GT, Dft_Node_Attr<GT>, Dft_Arc_Attr<GT>, const At_Least> to;
  to(g, out);
  EXPECT_EQ(out.str().find("-1"), string::npos);
}

// A filter of the arcs by const reference, and one without the operator &:
// the arc back, hidden, is not written. The ranks did not take them before
// 7.11.2: the topological sort kept the filter through its address
TEST(GraphvizUserFilters, FiltersOfTheArcsByReferenceOrWithoutAddress)
{
  using GT = Labeled_Digraph;
  static_assert(ArcFilter<const Positive_Arcs &, GT> and ArcFilter<Positive_Arcs_Without_Address, GT>);
  GT g;
  auto a = g.insert_node(0), b = g.insert_node(1);
  g.insert_arc(a, b, 1);
  g.insert_arc(b, a, 0);

  const Positive_Arcs filter;
  EXPECT_EQ(text_of(arrows_of_each_writer<Dft_Show_Node<GT>, const Positive_Arcs &, false>(g, filter)),
            "1 1 1");
  EXPECT_EQ(text_of(arrows_of_each_writer<Dft_Show_Node<GT>, Positive_Arcs_Without_Address, false>(g, Positive_Arcs_Without_Address())),
            "1 1 1");
}

namespace
{
  /// Shows the first three nodes that it is asked for, as a sample does, and
  /// counts the questions
  struct First_Three
  {
    static inline size_t asked = 0;
    size_t shown = 0;

    bool operator () (Labeled_Digraph::Node *) { ++asked; return shown++ < 3; }
  };

  /// What each writer writes of a digraph with a filter of the nodes
  template <class SN>
  DynList<string> texts_of_each_writer(Labeled_Digraph & g)
  {
    using GT = Labeled_Digraph;
    To_Graphviz<GT, Dft_Node_Attr<GT>, Dft_Arc_Attr<GT>, SN> to;
    Generate_Graphviz<GT, Number_Of_Node<GT>, Number_Of_Arc<GT>, Dummy_Attr<GT>, Dummy_Attr<GT>,
                      Dummy_Attr<GT>, Dummy_Attr<GT>, Dft_Show_Arc<GT>, SN> generate;
    return {written([&] (ostream & out) { to(g, out); }),
            written([&] (ostream & out) { to.digraph(g, out); }),
            written([&] (ostream & out) { to.ranks(g, out); }),
            written([&] (ostream & out) { generate(g, out); })};
  }

  /// How many times a text has another one
  size_t times_in(const string & text, const string & what)
  {
    size_t n = 0;
    for (size_t i = text.find(what); i != string::npos; i = text.find(what, i + 1))
      ++n;
    return n;
  }
} // namespace

// A filter of the nodes whose answers change, as one that takes a sample:
// it was asked again at each arc, and the arcs of the nodes shown were gone.
// In the ranks, so were the nodes
TEST(GraphvizNodeFilter, IsAskedOnceForEachNode)
{
  Labeled_Digraph g;
  DynArray<Labeled_Digraph::Node *> p;
  for (int i = 0; i < 5; ++i)
    p[i] = g.insert_node(i);
  g.insert_arc(p[0], p[1], 10);
  g.insert_arc(p[1], p[2], 11);
  g.insert_arc(p[0], p[2], 12);
  g.insert_arc(p[2], p[3], 13);
  g.insert_arc(p[3], p[4], 14);

  First_Three::asked = 0;
  for (const string & text : texts_of_each_writer<First_Three>(g))
    {
      SCOPED_TRACE(text);
      EXPECT_EQ(times_in(text, "->"), 3u);
      for (const char * label : {"label = \"0\"", "label = \"1\"", "label = \"2\"", "\"10\"", "\"11\"", "\"12\""})
        EXPECT_EQ(times_in(text, label), 1u) << label;
      for (const char * label : {"\"3\"", "\"4\"", "\"13\"", "\"14\""})
        EXPECT_EQ(times_in(text, label), 0u) << label;
    }
  EXPECT_EQ(First_Three::asked, 4u * 5u);

  // A star, whose center was asked for at each of its arcs
  for (int i = 5; i < 100; ++i)
    g.insert_arc(p[0], g.insert_node(i), i);
  First_Three::asked = 0;
  (void) texts_of_each_writer<First_Three>(g);
  EXPECT_EQ(First_Three::asked, 4u * 100u);
}

// A number of DOT has no exponent: 1e-05 made a node, e, and another, -05
TEST(GraphvizNumbers, OneWithAnExponentGoesBetweenQuotes)
{
  using GT = Labeled_Digraph;
  GT g;
  g.insert_node(0);
  auto text_of = [&g] (const double ranksep, const double nodesep)
    {
      return written([&] (ostream & out)
                     { generate_graphviz<GT, Number_Of_Node<GT>, Number_Of_Arc<GT>, Dummy_Attr<GT>, Dummy_Attr<GT>,
                                         Dummy_Attr<GT>, Dummy_Attr<GT>, Dft_Show_Arc<GT>, Dft_Show_Node<GT>>
                         (g, out, "LR", ranksep, nodesep); });
    };
  EXPECT_EQ(times_in(text_of(1e-5, 2e-7), "ranksep = \"1e-05\"\nnodesep = \"2e-07\"\n"), 1u);
  EXPECT_EQ(times_in(text_of(0.25, 1e6), "ranksep = 0.25\nnodesep = \"1e+06\"\n"), 1u);
}

// The ranks of a digraph with a cycle are not of all its nodes: it throws,
// but not if the cycle is hidden
TEST(GraphvizNodeFilter, RanksOfACycleThrowIfItIsShown)
{
  Labeled_Digraph g;
  DynArray<Labeled_Digraph::Node *> p;
  for (int i = 0; i < 5; ++i)
    p[i] = g.insert_node(i);
  g.insert_arc(p[0], p[1], 1);
  g.insert_arc(p[3], p[4], 1);
  g.insert_arc(p[4], p[3], 1);
  ostringstream out;
  To_Graphviz<Labeled_Digraph> all;
  EXPECT_THROW(all.ranks(g, out), std::domain_error);
  To_Graphviz<Labeled_Digraph, Dft_Node_Attr<Labeled_Digraph>, Dft_Arc_Attr<Labeled_Digraph>, First_Three> some;
  EXPECT_NO_THROW(some.ranks(g, out));
}

// The numbers of the format followed the locale of the stream: DOT reads
// 0->1,000 as two arcs, and does not read 0,4. A number in a label is text,
// and it does follow it
TEST(GraphvizNumbers, AreThoseOfTheFormatInAnyRegion)
{
  using GT = List_Digraph<Graph_Node<int>, Graph_Arc<double>>;
  GT g;
  auto first = g.insert_node(0), last = first;
  for (int i = 1; i <= 1000; ++i)
    last = g.insert_node(i);
  g.insert_arc(first, last, 2.5);

  To_Graphviz<GT> to;
  struct No_Text
  {
    string operator () (GT::Node *) const { return ""; }
    string operator () (GT::Arc *) const { return ""; }
  };
  Generate_Graphviz<GT, No_Text, No_Text> generate;
  using Command = No_Text;
  auto text_in = [&] (const std::locale & region, auto write)
    {
      ostringstream out;
      out.imbue(region);
      write(out);
      return out.str();
    };
  const auto plain = std::locale::classic(), marked = marked_numbers::locale_with('.', ',');

  for (const string & text : {text_in(marked, [&] (ostream & out) { to(g, out); }),
                              text_in(marked, [&] (ostream & out) { to.digraph(g, out); }),
                              text_in(marked, [&] (ostream & out) { to.ranks(g, out); })})
    {
      EXPECT_EQ(times_in(text, "0->1000 [label = \"2,5\"]\n"), 1u);
      EXPECT_EQ(times_in(text, "\n1000 [ label = \"1.000\"]\n"), 1u);
    }

  auto generated = [&] (ostream & out) { generate(g, out); };
  const string text = text_in(marked, generated);
  EXPECT_EQ(text, text_in(plain, generated));
  EXPECT_EQ(times_in(text, "ranksep = 0.4\nnodesep = 0.4\n"), 1u);

  auto cross = [&] (ostream & out) { generate_cross_graph<GT, No_Text, No_Text, Command, Command>(g, 1000, 1234.5, 0.5, out); };
  EXPECT_EQ(text_in(marked, cross), text_in(plain, cross));
  EXPECT_EQ(text_in(plain, cross).find("cross-net-digraph 1001 1000 1234.5 0.5\n"), 0u);

  struct Some_Text
  {
    string operator () (GT::Node *) const { return "x"; }
  };
  auto net = [&] (ostream & out) { generate_net_graph<GT, Some_Text, No_Text, Command, Command>(g, 1000, 1234.5, 0.5, out); };
  EXPECT_EQ(text_in(marked, net), text_in(plain, net));
  EXPECT_EQ(text_in(plain, net).find("net-digraph 1001 1000 1234.5 0.5\n"), 0u);
  EXPECT_EQ(times_in(text_in(plain, net), "\nNODE-TEXT 1000 \"x\" 0 0\n"), 1u);

  // The rank and the Dewey number of more than a thousand
  GT chain;
  last = chain.insert_node(0);
  auto * root = new Tree_Node<int>(0);
  for (int i = 1; i <= 1001; ++i)
    {
      auto p = chain.insert_node(i);
      chain.insert_arc(last, p, 0.5);
      last = p;
      root->insert_rightmost_child(new Tree_Node<int>(i));
    }
  static_cast<Tree_Node<int> *>(root->get_right_child())->insert_leftmost_child(new Tree_Node<int>(-1));
  EXPECT_EQ(times_in(text_in(marked, [&] (ostream & out) { to.ranks(chain, out); }),
                     "subgraph rank_1001\n{\nlabel = \"rank 1001\"\n1001 [ "), 1u);
  EXPECT_EQ(times_in(text_in(marked, [&] (ostream & out) { generate_tree<Tree_Node<int>>(root, out); }),
                     "Node 0.1000 \"-1\""), 1u); // the child has the number of its parent
  destroy_tree(root);
}

namespace
{
  /// The text that a node or an arc has
  struct Its_Text
  {
    /// It
    template <class P> string operator () (P * p) const { return p->get_info(); }
  };
}

// Generate_Graphviz wrote the text of the user between quotes as it is: a
// quote ended the label
TEST(GraphvizLabel, AQuoteOfAWriterDoesNotEndIt)
{
  using GT = List_Digraph<Graph_Node<string>, Graph_Arc<string>>;
  GT g;
  auto a = g.insert_node("El \"sur\""), b = g.insert_node("two\\nlines \\\"escaped\\\"");
  g.insert_arc(a, b, "c\"d");
  g.insert_arc(b, a, "back\\");
  ostringstream out;
  Generate_Graphviz<GT, Its_Text, Its_Text>()(g, out);
  const string text = out.str();
  EXPECT_EQ(times_in(text, "0 [ label = \"El \\\"sur\\\"\"]\n"), 1u) << text;
  EXPECT_EQ(times_in(text, "1 [ label = \"two\\nlines \\\"escaped\\\"\"]\n"), 1u) << text;
  EXPECT_EQ(times_in(text, "0 -> 1 [label = \"c\\\"d\"]\n"), 1u) << text;
  EXPECT_EQ(times_in(text, "1 -> 0 [label = \"back\\\\\"]\n"), 1u) << text;
}

namespace
{
  // The text of a node or of an arc of strings
  struct Raw_Text
  {
    template <class Item> string operator()(Item * p) { return p->get_info(); }
    string operator()(Tree_Node<string> * p) { return p->get_key(); }
  };

  struct No_Shade
  {
    template <class Item> string operator()(Item *) { return ""; }
  };

  // Things of a user that a stream writes, and that are also a string_view:
  // any of them, and only one that is about to go
  struct Formatted
  {
    operator string_view() const { return "raw"; }
    friend ostream & operator<<(ostream & out, const Formatted &) { return out << "\"formatted\""; }
  };

  struct Only_Once
  {
    operator string_view() && { return "raw"; }
    friend ostream & operator<<(ostream & out, Only_Once &&) { return out << "o\"nce"; }
  };

  struct Only_In_An_Ostream // and in no other stream, although it is one
  {
    friend ostream & operator<<(ostream & out, const Only_In_An_Ostream &) { return out << "any"; }
    friend ostream & operator<<(ostringstream &, const Only_In_An_Ostream &) = delete;
  };

  struct Leaves_Hexadecimal
  {
    friend ostream & operator<<(ostream & out, const Leaves_Hexadecimal &) { return out << hex << 255; }
  };

  struct Fails
  {
    friend ostream & operator<<(ostream & out, const Fails &)
    {
      out.setstate(ios_base::failbit);
      return out;
    }
  };

  // Fails, and then there is no memory for the exception of the stream when
  // its mask goes back
  struct Fails_Without_Memory
  {
    friend ostream & operator<<(ostream & out, const Fails_Without_Memory &)
    {
      try
        {
          out.setstate(ios_base::failbit);
        }
      catch (const ios_base::failure &)
        {
          fail_allocations = true;
          throw;
        }
      return out;
    }
  };

  // Writes over what it wrote
  struct Writes_Again
  {
    friend ostream & operator<<(ostream & out, const Writes_Again &)
    {
      const auto start = out.tellp();
      out << "???\"";
      out.seekp(start);
      out << "\"ab";
      return out.seekp(0, ios_base::end);
    }
  };

  // A buffer that writes in capitals in a region that has this facet
  struct Capitals : locale::facet
  {
    inline static locale::id id;
  };

  struct In_Capitals : streambuf
  {
    string text;

    int_type overflow(const int_type c) override
    {
      if (traits_type::eq_int_type(c, traits_type::eof()))
        return traits_type::not_eof(c);
      text += char(has_facet<Capitals>(getloc()) ? toupper(c) : c);
      return c;
    }
  };

  struct Clears_The_State
  {
    friend ostream & operator<<(ostream & out, const Clears_The_State &)
    {
      out.clear();
      out.seekp(out.tellp());
      out.clear();
      return out << "text";
    }
  };

  struct Changes_The_Region
  {
    friend ostream & operator<<(ostream & out, const Changes_The_Region &)
    {
      out.imbue(locale(out.getloc(), new Capitals));
      return out << "text";
    }
  };

  struct Throws
  {
    friend ostream & operator<<(ostream & out, const Throws &)
    {
      out << "be\"fore";
      throw runtime_error("a writer");
    }
  };

  template <class Thing>
  struct Write_Thing
  {
    Thing operator()(Tree_Node<string> *) { return Thing(); }
  };

  struct Write_Quote
  {
    char operator()(Tree_Node<string> *) { return '"'; }
  };

  struct Raw_Number // a writer whose text is not a string
  {
    int operator()(Tree_Node<string> * p) { return int(p->get_key().size()); }
  };
}

// graphpic and ntreepic take a double quote for the end of the text,
// wherever it is: `El "sur"` ended after `El `
TEST(QuotesOfALabel, GraphpicAndNtreepicGetSingleOnes)
{
  using QGraph = List_Digraph<Graph_Node<string>, Graph_Arc<string>>;
  const DynList<pair<string, string>> texts = {{"El \"sur\"", "El 'sur'"}, {"\"", "'"}, {"\"\"\"", "'''"},
                                               {"it's", "it's"}, {"a\\\"b", "a\\'b"}, {"plain", "plain"}};
  for (const auto & [text, want] : texts)
    {
      QGraph g;
      auto a = g.insert_node(text), b = g.insert_node(text);
      g.insert_arc(a, b, text);
      ostringstream out;
      generate_graphpic<QGraph, Raw_Text, Raw_Text, No_Shade, No_Shade, Dft_Show_Arc<QGraph>>(g, 1.0, 1.0, out);
      EXPECT_NE(out.str().find("NODE-TEXT 0 \"" + want + "\" 0 0\n"), string::npos) << out.str();
      EXPECT_NE(out.str().find("NODE-TEXT 1 \"" + want + "\" 0 0\n"), string::npos) << out.str();
      EXPECT_NE(out.str().find("ARC-TEXT 0 1 \"" + want + "\" 0 0 \n"), string::npos) << out.str();

      auto * root = new Tree_Node<string>(text);
      root->insert_rightmost_child(new Tree_Node<string>(text));
      ostringstream tree;
      generate_tree<Tree_Node<string>, Raw_Text>(root, tree);
      EXPECT_EQ(tree.str(), "Root \"" + want + "\" \nNode 0 \"" + want + "\" \n");

      ostringstream numbers;
      generate_tree<Tree_Node<string>, Raw_Number>(root, numbers);
      const string size = to_string(text.size());
      EXPECT_EQ(numbers.str(), "Root \"" + size + "\" \nNode 0 \"" + size + "\" \n");
      destroy_tree(root);
    }
}

// What a writer gives is written as the stream writes it, of whatever type
TEST(QuotesOfALabel, AWriterMayGiveWhatAStreamTakes)
{
  Tree_Node<string> root("x");
  ostringstream out;
  generate_tree<Tree_Node<string>, Write_Thing<Formatted>>(&root, out);
  generate_tree<Tree_Node<string>, Write_Thing<Only_Once>>(&root, out);
  generate_tree<Tree_Node<string>, Write_Quote>(&root, out);
  EXPECT_EQ(out.str(), "Root \"'formatted'\" \nRoot \"o'nce\" \nRoot \"'\" \n");

  ostringstream other;
  generate_tree<Tree_Node<string>, Write_Thing<Only_In_An_Ostream>>(&root, other);
  EXPECT_EQ(other.str(), "Root \"any\" \n");

  // The format of the stream holds, and what a writer changes of it stays
  ostringstream numbers;
  write_between_quotes(numbers, Leaves_Hexadecimal());
  write_between_quotes(numbers, 254);
  numbers << 253;
  EXPECT_EQ(numbers.str(), "\"ff\"\"fe\"fd");
}

// A writer that fails, or that throws, leaves the stream as it did
TEST(QuotesOfALabel, TheStateOfTheStreamIsThatOfTheWriter)
{
  Tree_Node<string> root("x");
  for (const bool mask : {false, true})
    {
      ostringstream out;
      if (mask)
        out.exceptions(ios_base::failbit);
      auto write = [&] { generate_tree<Tree_Node<string>, Write_Thing<Fails>>(&root, out); };
      if (mask)
        EXPECT_THROW(write(), ios_base::failure);
      else
        EXPECT_NO_THROW(write());
      EXPECT_TRUE(out.fail());
      EXPECT_EQ(out.str(), "Root \"");
      EXPECT_EQ(out.exceptions(), mask ? ios_base::failbit : ios_base::goodbit);
      out.exceptions(ios_base::goodbit);
      out.clear();
      out << "a\"b"; // the quotes are again its own
      EXPECT_EQ(out.str(), "Root \"a\"b");
    }

  // The state is that of the writer, and no other. It is looked at before
  // anything else is written, which with MSVC would make bad a stream that
  // failed
  const auto good = ios_base::goodbit, fail = ios_base::failbit, eof = ios_base::eofbit, bad = ios_base::badbit;
  for (const ios_base::iostate state : {good, fail, eof, bad, fail | eof, fail | bad})
    {
      ostringstream some;
      {
        Single_Quotes single(some);
        some.setstate(state);
      }
      EXPECT_EQ(some.rdstate(), state);
    }

  ostringstream out;
  EXPECT_THROW((generate_tree<Tree_Node<string>, Write_Thing<Throws>>(&root, out)), runtime_error);
  out << '"';
  EXPECT_EQ(out.str(), "Root \"be'fore\"");

  ostream nowhere(nullptr);
  EXPECT_NO_THROW((generate_tree<Tree_Node<string>, Raw_Text>(&root, nowhere)));
  EXPECT_TRUE(nowhere.bad());
  EXPECT_EQ(nowhere.rdbuf(), nullptr);
}

// Without memory for the exception that puts back the mask of the stream, the
// writer's goes on
TEST(QuotesOfALabel, AWriterThatFailsWithoutMemory)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  Tree_Node<string> root("x");
  ostringstream out;
  out.exceptions(ios_base::failbit);
  bool caught = false;
  try
    {
      generate_tree<Tree_Node<string>, Write_Thing<Fails_Without_Memory>>(&root, out);
    }
  catch (const ios_base::failure &)
    {
      caught = true;
    }
  fail_allocations = false;
  EXPECT_TRUE(caught);
  EXPECT_TRUE(out.fail());
  EXPECT_EQ(out.exceptions(), ios_base::failbit);
}

// A writer can go back in the stream and change its region
TEST(QuotesOfALabel, AWriterMayMoveInTheStream)
{
  Tree_Node<string> root("x");
  ostringstream out;
  generate_tree<Tree_Node<string>, Write_Thing<Writes_Again>>(&root, out);
  EXPECT_TRUE(out.good());
  EXPECT_EQ(out.str(), "Root \"'ab'\" \n");

  In_Capitals buffer;
  ostream capitals(&buffer);
  generate_tree<Tree_Node<string>, Write_Thing<Changes_The_Region>>(&root, capitals);
  EXPECT_EQ(buffer.text, "Root \"TEXT\" \n");

  ostream nowhere(nullptr);
  EXPECT_NO_THROW((generate_tree<Tree_Node<string>, Write_Thing<Writes_Again>>(&root, nowhere)));
  EXPECT_NO_THROW((generate_tree<Tree_Node<string>, Write_Thing<Changes_The_Region>>(&root, nowhere)));
  EXPECT_NO_THROW((generate_tree<Tree_Node<string>, Write_Thing<Clears_The_State>>(&root, nowhere)));
  EXPECT_TRUE(nowhere.bad());
}

// A NUL character in a text was copied to the file, which Graphviz could
// not read
TEST(NulInALabel, NoDotFileHasOne)
{
  const string nul("a\0z", 3);
  EXPECT_THROW((void) escape_dot_label(nul), domain_error);
  ostringstream out;
  EXPECT_THROW(graphviz_detail::write_text_in_label(out, nul), domain_error);
  EXPECT_THROW(graphviz_detail::write_text_in_label(out, string(1, '\0')), domain_error);
  EXPECT_THROW(write_dot_id(out, nul), domain_error);
  EXPECT_EQ(out.str(), "") << "it is refused before it writes";

  using QGraph = List_Digraph<Graph_Node<string>, Graph_Arc<string>>;
  for (const bool in_a_node : {true, false})
    {
      QGraph g;
      auto a = g.insert_node(in_a_node ? nul : "a");
      g.insert_arc(a, a, in_a_node ? "a" : nul);
      EXPECT_THROW((To_Graphviz<QGraph>().digraph(g, out)), domain_error) << in_a_node;
    }

  Tree_Node<string> root(nul);
  EXPECT_THROW((generate_tree_graphviz<Tree_Node<string>, Raw_Text>(&root, out)), domain_error);
}
