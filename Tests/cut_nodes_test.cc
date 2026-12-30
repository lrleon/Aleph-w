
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
 * @file cut_nodes_test.cc
 * @brief Tests for Cut Nodes
 */

#include <gtest/gtest.h>

#include <initializer_list>
#include <string>
#include <tpl_agraph.H>
#include <tpl_array.H>
#include <tpl_components.H>
#include <tpl_cut_nodes.H>
#include <tpl_dynSetTree.H>
#include <tpl_graph.H>
#include <tpl_graph_utils.H>
#include <tpl_sgraph.H>

using namespace Aleph;

namespace
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;

  Array<Graph::Node *> make_nodes(Graph & g, int n)
  {
    auto nodes = Array<Graph::Node *>::create(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
      nodes(static_cast<size_t>(i)) = g.insert_node(i);
    return nodes;
  }

  DynSetTree<int> cut_infos(const DynDlist<Graph::Node *> & list)
  {
    DynSetTree<int> s;
    for (auto it = list.get_it(); it.has_curr(); it.next_ne())
      s.insert(it.get_curr()->get_info());
    return s;
  }

  bool cut_infos_eq(const DynDlist<Graph::Node *> & list,
                    std::initializer_list<int> expected)
  {
    const auto got = cut_infos(list);
    if (got.size() != expected.size())
      return false;
    for (const int x : expected)
      if (not got.exist(x))
        return false;
    return true;
  }

  size_t count_nodes_with_color(const Graph & g, long color)
  {
    size_t n = 0;
    for (auto it = g.get_node_it(); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr();
        if (get_color<Graph>(p) == color)
          ++n;
      }
    return n;
  }

  size_t count_arcs_with_color(const Graph & g, long color)
  {
    size_t n = 0;
    for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr();
        if (get_color<Graph>(a) == color)
          ++n;
      }
    return n;
  }

  size_t count_cut_arcs(const Graph & g)
  {
    size_t n = 0;
    for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
      if (is_an_cut_arc<Graph>(it.get_curr()))
        ++n;
    return n;
  }

} // namespace

TEST(CutNodes, PathGraphHasInternalCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 4);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cut_infos_eq(cuts, {1, 2}));
}

TEST(CutNodes, CycleGraphHasNoCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 4);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);
  g.insert_arc(nodes[3], nodes[0], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cuts.is_empty());
}

TEST(CutNodes, StarGraphHasCenterAsCutNode)
{
  Graph g;
  auto nodes = make_nodes(g, 6);
  const int center = 0;
  for (int i = 1; i < 6; ++i)
    g.insert_arc(nodes[center], nodes[i], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[center], cuts);

  EXPECT_TRUE(cut_infos_eq(cuts, {0}));
}

TEST(CutNodes, PaintSubgraphsRequiresCutNodesComputed)
{
  Graph g;
  auto nodes = make_nodes(g, 2);
  g.insert_arc(nodes[0], nodes[1], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);

  EXPECT_THROW((void)alg.paint_subgraphs(), std::logic_error);
}

TEST(CutNodes, PaintSubgraphsAndMapCutGraphOnStar)
{
  Graph g;
  auto nodes = make_nodes(g, 5);
  for (int i = 1; i < 5; ++i)
    g.insert_arc(nodes[0], nodes[i], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  const long next_color = alg.paint_subgraphs();
  EXPECT_EQ(next_color, 5L); // 4 leaf blocks => colors 1..4, next=5

  EXPECT_TRUE(is_a_cut_node<Graph>(nodes[0]));
  EXPECT_EQ(get_color<Graph>(nodes[0]), 0L);
  for (int i = 1; i < 5; ++i)
    EXPECT_GT(get_color<Graph>(nodes[i]), 0L);

  Graph cut_graph;
  DynDlist<Graph::Arc *> cross;
  alg.map_cut_graph(cut_graph, cross);

  EXPECT_EQ(cut_graph.get_num_nodes(), 1U);
  EXPECT_EQ(cut_graph.get_num_arcs(), 0U);

  EXPECT_EQ(cross.size(), g.get_num_arcs());
  for (auto it = cross.get_it(); it.has_curr(); it.next_ne())
    EXPECT_TRUE(is_a_cross_arc<Graph>(it.get_curr()));
}

TEST(CutNodes, MapSubgraphMatchesColorCounts)
{
  Graph g;
  auto nodes = make_nodes(g, 5);
  for (int i = 1; i < 5; ++i)
    g.insert_arc(nodes[0], nodes[i], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  (void)alg.paint_subgraphs();

  // In this star, colors 1..4 correspond to single-node blocks.
  for (long color = 1; color <= 4; ++color)
    {
      Graph sg;
      alg.map_subgraph(sg, color);

      EXPECT_EQ(sg.get_num_nodes(), count_nodes_with_color(g, color));
      EXPECT_EQ(sg.get_num_arcs(), count_arcs_with_color(g, color));
    }
}

TEST(CutNodes, MapCutGraphMatchesCutArcCountOnPath)
{
  Graph g;
  auto nodes = make_nodes(g, 4);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  (void)alg.paint_subgraphs();

  Graph cut_graph;
  DynDlist<Graph::Arc *> cross;
  alg.map_cut_graph(cut_graph, cross);

  EXPECT_EQ(cut_graph.get_num_nodes(), cuts.size());
  EXPECT_EQ(cut_graph.get_num_arcs(), count_cut_arcs(g));
}

// ============================================================================
// Additional Graph Topologies
// ============================================================================

TEST(CutNodes, CompleteGraphHasNoCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 4);
  // Complete graph K4
  for (int i = 0; i < 4; ++i)
    for (int j = i + 1; j < 4; ++j)
      g.insert_arc(nodes[i], nodes[j], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cuts.is_empty());
}

TEST(CutNodes, TreeAllInternalNodesAreCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 7);
  /*
   *       0
   *      / \
   *     1   2
   *    /|   |\
   *   3 4   5 6
   */
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[0], nodes[2], 1);
  g.insert_arc(nodes[1], nodes[3], 1);
  g.insert_arc(nodes[1], nodes[4], 1);
  g.insert_arc(nodes[2], nodes[5], 1);
  g.insert_arc(nodes[2], nodes[6], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cut_infos_eq(cuts, {0, 1, 2}));
}

TEST(CutNodes, BridgeGraphHasMultipleCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 6);
  // Two triangles connected by a bridge (nodes[2]--nodes[3])
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[0], 1);
  g.insert_arc(nodes[2], nodes[3], 1); // bridge
  g.insert_arc(nodes[3], nodes[4], 1);
  g.insert_arc(nodes[4], nodes[5], 1);
  g.insert_arc(nodes[5], nodes[3], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cut_infos_eq(cuts, {2, 3}));
}

TEST(CutNodes, BiconnectedGraphHasNoCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 4);
  // 4-cycle (biconnected)
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);
  g.insert_arc(nodes[3], nodes[0], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cuts.is_empty());
}

TEST(CutNodes, ArticulationAtRootNode)
{
  Graph g;
  auto nodes = make_nodes(g, 5);
  // Root connects two separate components
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[0], nodes[2], 1);
  g.insert_arc(nodes[1], nodes[2], 1); // triangle
  g.insert_arc(nodes[0], nodes[3], 1);
  g.insert_arc(nodes[3], nodes[4], 1); // separate component

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  {
    const auto infos = cut_infos(cuts);
    EXPECT_TRUE(infos.exist(0));
    EXPECT_TRUE(infos.exist(3));
  }
}

// ============================================================================
// State Machine Tests
// ============================================================================

TEST(CutNodes, MapSubgraphWithoutPaintingThrows)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  Graph sg;
  EXPECT_THROW(alg.map_subgraph(sg, 1L), std::logic_error);
}

TEST(CutNodes, MapCutGraphWithoutPaintingThrows)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  Graph cg;
  DynDlist<Graph::Arc *> cross;
  EXPECT_THROW(alg.map_cut_graph(cg, cross), std::logic_error);
}

TEST(CutNodes, CorrectSequenceCutNodesPaintMap)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);

  // Step 1: compute cut nodes
  alg(nodes[0], cuts);
  EXPECT_FALSE(cuts.is_empty());

  // Step 2: paint
  long num_colors = alg.paint_subgraphs();
  EXPECT_GT(num_colors, 1L);

  // Step 3: map subgraph (should not throw)
  Graph sg;
  EXPECT_NO_THROW(alg.map_subgraph(sg, 1L));
}

TEST(CutNodes, MultipleCutNodesCallsReinitialize)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);

  Compute_Cut_Nodes<Graph> alg(g);

  DynDlist<Graph::Node *> cuts1;
  alg(nodes[0], cuts1);
  size_t first_count = cuts1.size();

  DynDlist<Graph::Node *> cuts2;
  alg(nodes[0], cuts2);

  EXPECT_EQ(cuts1.size(), cuts2.size());
  EXPECT_EQ(first_count, cuts2.size());
}

// ============================================================================
// Operator() Overload Tests
// ============================================================================

TEST(CutNodes, OperatorWithoutStartUsesFirstNode)
{
  Graph g;
  auto nodes = make_nodes(g, 4);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(cuts); // No start node specified

  EXPECT_TRUE(cut_infos_eq(cuts, {1, 2}));
}

TEST(CutNodes, OperatorWithSpecificStart)
{
  Graph g;
  auto nodes = make_nodes(g, 4);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[3], cuts); // Start from end

  EXPECT_TRUE(cut_infos_eq(cuts, {1, 2}));
}

// ============================================================================
// Painting Tests
// ============================================================================

TEST(CutNodes, PaintAssignsCorrectColors)
{
  Graph g;
  auto nodes = make_nodes(g, 5);
  // Star: center is cut node, leaves are separate blocks
  for (int i = 1; i < 5; ++i)
    g.insert_arc(nodes[0], nodes[i], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  long num_colors = alg.paint_subgraphs();
  EXPECT_GT(num_colors, 0);

  // Center (cut node) should have color 0
  EXPECT_EQ(get_color<Graph>(nodes[0]), 0L);

  // Each leaf should have a unique color > 0
  DynSetTree<long> leaf_colors;
  for (int i = 1; i < 5; ++i)
    {
      long c = get_color<Graph>(nodes[i]);
      EXPECT_GT(c, 0L);
      leaf_colors.insert(c);
    }
  EXPECT_EQ(leaf_colors.size(), 4U);
}

TEST(CutNodes, CrossArcsIdentifiedCorrectly)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1); // cross arc from cut node 1
  g.insert_arc(nodes[1], nodes[2], 1); // cross arc from cut node 1

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  alg.paint_subgraphs();

  // All arcs in this path should be cross arcs
  size_t cross_count = 0;
  for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
    if (is_a_cross_arc<Graph>(it.get_curr()))
      ++cross_count;

  EXPECT_EQ(cross_count, g.get_num_arcs());
}

TEST(CutNodes, CutArcsIdentifiedInBridge)
{
  Graph g;
  auto nodes = make_nodes(g, 6);
  // Two triangles with a bridge
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[0], 1);
  auto bridge = g.insert_arc(nodes[2], nodes[3], 1);
  g.insert_arc(nodes[3], nodes[4], 1);
  g.insert_arc(nodes[4], nodes[5], 1);
  g.insert_arc(nodes[5], nodes[3], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  alg.paint_subgraphs();

  EXPECT_TRUE(is_an_cut_arc<Graph>(bridge));
}

TEST(CutNodes, NumberOfColorsMatchesComponents)
{
  Graph g;
  auto nodes = make_nodes(g, 7);
  // Tree with 4 leaf components
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[0], nodes[2], 1);
  g.insert_arc(nodes[1], nodes[3], 1);
  g.insert_arc(nodes[1], nodes[4], 1);
  g.insert_arc(nodes[2], nodes[5], 1);
  g.insert_arc(nodes[2], nodes[6], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  long num_colors = alg.paint_subgraphs();

  // 4 leaves, each a separate block
  EXPECT_EQ(num_colors, 5L); // colors 1-4 used, next is 5
}

// ============================================================================
// Subgraph Mapping Tests
// ============================================================================

TEST(CutNodes, MapSubgraphWithInvalidColorThrows)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  alg.paint_subgraphs();

  Graph sg;
  EXPECT_THROW(alg.map_subgraph(sg, 999L), std::domain_error);
}

TEST(CutNodes, MappedSubgraphIsCorrect)
{
  Graph g;
  auto nodes = make_nodes(g, 5);
  for (int i = 1; i < 5; ++i)
    g.insert_arc(nodes[0], nodes[i], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  alg.paint_subgraphs();

  // Each leaf is a single-node component
  for (long color = 1; color <= 4; ++color)
    {
      Graph sg;
      alg.map_subgraph(sg, color);

      EXPECT_EQ(sg.get_num_nodes(), 1U);
      EXPECT_EQ(sg.get_num_arcs(), 0U);
    }
}

TEST(CutNodes, BidirectionalMappingEstablished)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  alg.paint_subgraphs();

  Graph sg;
  alg.map_subgraph(sg, 1L);

  // Verify nodes are mapped
  for (auto it = sg.get_node_it(); it.has_curr(); it.next_ne())
    {
      auto sg_node = it.get_curr();
      auto orig_node = mapped_node<Graph>(sg_node);
      EXPECT_NE(orig_node, nullptr);
    }
}

// ============================================================================
// Cut Graph Tests
// ============================================================================

TEST(CutNodes, CutGraphContainsOnlyCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 5);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);
  g.insert_arc(nodes[3], nodes[4], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  alg.paint_subgraphs();

  Graph cg;
  DynDlist<Graph::Arc *> cross;
  alg.map_cut_graph(cg, cross);

  EXPECT_EQ(cg.get_num_nodes(), cuts.size());
}

TEST(CutNodes, CrossArcsListMatchesGraph)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  alg.paint_subgraphs();

  Graph cg;
  DynDlist<Graph::Arc *> cross;
  alg.map_cut_graph(cg, cross);

  // Count cross arcs in original graph
  size_t expected_cross = 0;
  for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
    if (is_a_cross_arc<Graph>(it.get_curr()))
      ++expected_cross;

  EXPECT_EQ(cross.size(), expected_cross);
}

// ============================================================================
// compute_blocks() Tests
// ============================================================================

TEST(CutNodes, ComputeBlocksWithoutCutNodesThrows)
{
  Graph g;
  auto nodes = make_nodes(g, 2);
  g.insert_arc(nodes[0], nodes[1], 1);

  Compute_Cut_Nodes<Graph> alg(g);

  DynDlist<Graph> blocks;
  Graph cg;
  DynDlist<Graph::Arc *> cross;

  EXPECT_THROW(alg.compute_blocks(blocks, cg, cross), std::logic_error);
}

TEST(CutNodes, ComputeBlocksAutoPaints)
{
  Graph g;
  auto nodes = make_nodes(g, 5);
  for (int i = 1; i < 5; ++i)
    g.insert_arc(nodes[0], nodes[i], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  DynDlist<Graph> blocks;
  Graph cg;
  DynDlist<Graph::Arc *> cross;

  // compute_blocks should auto-paint
  EXPECT_NO_THROW(alg.compute_blocks(blocks, cg, cross));
  EXPECT_EQ(blocks.size(), 4U); // the 4 leaves; an empty block followed them
}

TEST(CutNodes, ComputeBlocksGeneratesAllBlocks)
{
  Graph g;
  auto nodes = make_nodes(g, 7);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[0], nodes[2], 1);
  g.insert_arc(nodes[1], nodes[3], 1);
  g.insert_arc(nodes[1], nodes[4], 1);
  g.insert_arc(nodes[2], nodes[5], 1);
  g.insert_arc(nodes[2], nodes[6], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  DynDlist<Graph> blocks;
  Graph cg;
  DynDlist<Graph::Arc *> cross;
  alg.compute_blocks(blocks, cg, cross);

  EXPECT_EQ(blocks.size(), 4U); // the 4 leaves; an empty block followed them
}

TEST(CutNodes, ComputeBlocksGeneratesCutGraph)
{
  Graph g;
  auto nodes = make_nodes(g, 5);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);
  g.insert_arc(nodes[3], nodes[4], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  DynDlist<Graph> blocks;
  Graph cg;
  DynDlist<Graph::Arc *> cross;
  alg.compute_blocks(blocks, cg, cross);

  EXPECT_EQ(cg.get_num_nodes(), cuts.size());
}

TEST(CutNodes, ComputeBlocksGeneratesCrossArcList)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  DynDlist<Graph> blocks;
  Graph cg;
  DynDlist<Graph::Arc *> cross;
  alg.compute_blocks(blocks, cg, cross);

  EXPECT_FALSE(cross.is_empty());
}

// Without cut nodes nothing is painted, and compute_blocks() read out of its
// array of blocks with the color of the nodes, 0
TEST(CutNodes, ComputeBlocksOfAGraphWithoutCutNodesGivesTheGraph)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 2);
  g.insert_arc(nodes[2], nodes[0], 3);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  ASSERT_TRUE(cuts.is_empty());

  DynDlist<Graph> blocks;
  Graph cg;
  DynDlist<Graph::Arc *> cross;
  alg.compute_blocks(blocks, cg, cross);

  ASSERT_EQ(blocks.size(), 1U);
  const Graph & block = blocks.get_first();
  EXPECT_EQ(block.get_num_nodes(), 3U);
  EXPECT_EQ(block.get_num_arcs(), 3U);
  for (Graph::Node_Iterator it(block); it.has_curr(); it.next_ne())
    {
      auto p = static_cast<Graph::Node *>(NODE_COOKIE(it.get_curr()));
      EXPECT_EQ(NODE_COOKIE(p), it.get_curr()); // mapped to g
    }
  EXPECT_EQ(cg.get_num_nodes(), 0U);
  EXPECT_TRUE(cross.is_empty());
}

// The nodes of a component that the computation of the cut nodes did not
// reach have color 0 too
TEST(CutNodes, ComputeBlocksLeavesOutTheComponentsNotReached)
{
  Graph g;
  auto nodes = make_nodes(g, 6);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 2);
  g.insert_arc(nodes[2], nodes[0], 3);
  g.insert_arc(nodes[2], nodes[3], 4); // nodes[2] is a cut node
  g.insert_arc(nodes[4], nodes[5], 5); // another component

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  ASSERT_EQ(cuts.size(), 1U);

  DynDlist<Graph> blocks;
  Graph cg;
  DynDlist<Graph::Arc *> cross;
  alg.compute_blocks(blocks, cg, cross);

  ASSERT_EQ(blocks.size(), 2U);
  size_t block_nodes = 0;
  for (auto it = blocks.get_it(); it.has_curr(); it.next_ne())
    block_nodes += it.get_curr().get_num_nodes();
  EXPECT_EQ(block_nodes, 3U); // nodes[0], nodes[1] and nodes[3]
  EXPECT_EQ(cg.get_num_nodes(), 1U);
  EXPECT_EQ(cross.size(), 3U);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST(CutNodes, SingleNodeHasNoCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cuts.is_empty());
}

TEST(CutNodes, TwoNodesWithArcNoCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 2);
  g.insert_arc(nodes[0], nodes[1], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cuts.is_empty());
}

TEST(CutNodes, TriangleNoCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[0], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cuts.is_empty());
}

TEST(CutNodes, SelfLoopDoesNotAffectCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[1], nodes[1], 99); // self-loop

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cut_infos_eq(cuts, {1}));
}

TEST(CutNodes, ParallelArcsDoNotAffectCutNodes)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[0], nodes[1], 2); // parallel arc
  g.insert_arc(nodes[1], nodes[2], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_TRUE(cut_infos_eq(cuts, {1}));
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST(CutNodes, CompleteWorkflowDetectPaintMapAll)
{
  Graph g;
  auto nodes = make_nodes(g, 5);
  for (int i = 1; i < 5; ++i)
    g.insert_arc(nodes[0], nodes[i], 1);

  Compute_Cut_Nodes<Graph> alg(g);

  // Step 1: Detect cut nodes
  DynDlist<Graph::Node *> cuts;
  alg(nodes[0], cuts);
  EXPECT_FALSE(cuts.is_empty());

  // Step 2: Paint
  long num_colors = alg.paint_subgraphs();
  EXPECT_GT(num_colors, 1L);

  // Step 3: Map all subgraphs
  for (long color = 1; color < num_colors; ++color)
    {
      Graph sg;
      EXPECT_NO_THROW(alg.map_subgraph(sg, color));
    }

  // Step 4: Map cut graph
  Graph cg;
  DynDlist<Graph::Arc *> cross;
  EXPECT_NO_THROW(alg.map_cut_graph(cg, cross));
}

TEST(CutNodes, MultipleIterationsOnSameGraph)
{
  Graph g;
  auto nodes = make_nodes(g, 4);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);

  Compute_Cut_Nodes<Graph> alg(g);

  for (int iter = 0; iter < 3; ++iter)
    {
      DynDlist<Graph::Node *> cuts;
      alg(nodes[0], cuts);
      EXPECT_TRUE(cut_infos_eq(cuts, {1, 2}));
    }
}

TEST(CutNodes, LargeGraphStressTest)
{
  Graph g;
  const int N = 100;
  auto nodes = make_nodes(g, N);

  // Create a path graph with N-2 cut nodes
  for (int i = 0; i < N - 1; ++i)
    g.insert_arc(nodes[i], nodes[i + 1], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);

  EXPECT_EQ(cuts.size(), static_cast<size_t>(N - 2));
}

TEST(CutNodes, ExceptionDuringMapSubgraphClearsGraph)
{
  Graph g;
  auto nodes = make_nodes(g, 3);
  g.insert_arc(nodes[0], nodes[1], 1);

  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  alg.paint_subgraphs();

  Graph sg;
  // Attempt with invalid color should throw and clear sg
  try
    {
      alg.map_subgraph(sg, 999L);
    }
  catch (const std::domain_error &)
    {
      // Graph should be cleared on exception
      EXPECT_EQ(sg.get_num_nodes(), 0U);
      EXPECT_EQ(sg.get_num_arcs(), 0U);
    }
}

// ============================================================================
// Bridges (Compute_Bridges / find_bridges)
// ============================================================================

namespace
{
  // Collect bridge arcs into a set for easy membership testing.
  DynSetTree<Graph::Arc *> bridge_set(const DynList<Graph::Arc *> & lst)
  {
    DynSetTree<Graph::Arc *> s;
    for (auto it = lst.get_it(); it.has_curr(); it.next_ne())
      s.insert(it.get_curr());
    return s;
  }
} // namespace

TEST(Bridges, PathGraphAllEdgesAreBridges)
{
  // 0 -- 1 -- 2 -- 3 : all 3 arcs are bridges
  Graph g;
  auto nodes = make_nodes(g, 4);
  auto a01 = g.insert_arc(nodes[0], nodes[1], 1);
  auto a12 = g.insert_arc(nodes[1], nodes[2], 1);
  auto a23 = g.insert_arc(nodes[2], nodes[3], 1);

  Compute_Bridges<Graph> cb(g);
  auto bridges = cb.find_bridges(nodes[0]);

  auto bs = bridge_set(bridges);
  EXPECT_EQ(bs.size(), 3U);
  EXPECT_TRUE(bs.exist(a01));
  EXPECT_TRUE(bs.exist(a12));
  EXPECT_TRUE(bs.exist(a23));
}

TEST(Bridges, CycleHasNoBridges)
{
  // 0 -- 1 -- 2 -- 3 -- 0 : no bridges
  Graph g;
  auto nodes = make_nodes(g, 4);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);
  g.insert_arc(nodes[3], nodes[0], 1);

  auto bridges = find_bridges(g);
  EXPECT_TRUE(bridges.is_empty());
}

TEST(Bridges, TwoTrianglesOneBridge)
{
  // Triangles 0-1-2-0 and 3-4-5-3, connected by bridge 2--3
  Graph g;
  auto nodes = make_nodes(g, 6);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[0], 1);
  auto bridge = g.insert_arc(nodes[2], nodes[3], 1); // bridge
  g.insert_arc(nodes[3], nodes[4], 1);
  g.insert_arc(nodes[4], nodes[5], 1);
  g.insert_arc(nodes[5], nodes[3], 1);

  auto bridges = find_bridges(g, nodes[0]);
  EXPECT_EQ(bridges.size(), 1U);
  EXPECT_TRUE(bridge_set(bridges).exist(bridge));
}

TEST(Bridges, TreeAllEdgesAreBridges)
{
  /*
   *       0
   *      / \
   *     1   2
   *    / \
   *   3   4
   */
  Graph g;
  auto nodes = make_nodes(g, 5);
  auto a01 = g.insert_arc(nodes[0], nodes[1], 1);
  auto a02 = g.insert_arc(nodes[0], nodes[2], 1);
  auto a13 = g.insert_arc(nodes[1], nodes[3], 1);
  auto a14 = g.insert_arc(nodes[1], nodes[4], 1);

  auto bridges = find_bridges(g);
  auto bs = bridge_set(bridges);
  EXPECT_EQ(bs.size(), 4U);
  EXPECT_TRUE(bs.exist(a01));
  EXPECT_TRUE(bs.exist(a02));
  EXPECT_TRUE(bs.exist(a13));
  EXPECT_TRUE(bs.exist(a14));
}

TEST(Bridges, CompleteK4NoBridges)
{
  Graph g;
  auto nodes = make_nodes(g, 4);
  for (int i = 0; i < 4; ++i)
    for (int j = i + 1; j < 4; ++j)
      g.insert_arc(nodes[i], nodes[j], 1);

  auto bridges = find_bridges(g);
  EXPECT_TRUE(bridges.is_empty());
}

TEST(Bridges, SingleNodeNoBridges)
{
  Graph g;
  auto nodes = make_nodes(g, 1);
  auto bridges = find_bridges(g, nodes[0]);
  EXPECT_TRUE(bridges.is_empty());
}

TEST(Bridges, TwoNodesOneBridge)
{
  Graph g;
  auto nodes = make_nodes(g, 2);
  auto b = g.insert_arc(nodes[0], nodes[1], 1);

  auto bridges = find_bridges(g);
  EXPECT_EQ(bridges.size(), 1U);
  EXPECT_TRUE(bridge_set(bridges).exist(b));
}

TEST(Bridges, ParallelArcsNotBridges)
{
  // Two parallel arcs between nodes 0 and 1: neither is a bridge
  Graph g;
  auto nodes = make_nodes(g, 2);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[0], nodes[1], 2); // parallel arc

  auto bridges = find_bridges(g);
  EXPECT_TRUE(bridges.is_empty());
}

TEST(Bridges, FreeFunctionConsistentWithClass)
{
  // Triangle + pendant edge: only pendant is a bridge
  Graph g;
  auto nodes = make_nodes(g, 4);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[0], 1);
  auto pend = g.insert_arc(nodes[2], nodes[3], 1); // bridge

  Compute_Bridges<Graph> cb(g);
  auto b_class = cb.find_bridges(nodes[0]);
  auto b_free  = find_bridges(g, nodes[0]);

  EXPECT_EQ(b_class.size(), b_free.size());
  EXPECT_EQ(b_class.size(), 1U);
  EXPECT_TRUE(bridge_set(b_class).exist(pend));
}

TEST(Bridges, OperatorCallConsistentWithMethod)
{
  Graph g;
  auto nodes = make_nodes(g, 4);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);

  Compute_Bridges<Graph> cb(g);
  auto b1 = cb.find_bridges();
  auto b2 = cb(); // operator()()

  EXPECT_EQ(b1.size(), b2.size());
  EXPECT_EQ(b1.size(), 3U);
}

TEST(Bridges, MultipleCallsSameResult)
{
  // Two triangles joined by a single bridge
  Graph g;
  auto nodes = make_nodes(g, 6);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[0], 1);
  g.insert_arc(nodes[2], nodes[3], 1); // bridge
  g.insert_arc(nodes[3], nodes[4], 1);
  g.insert_arc(nodes[4], nodes[5], 1);
  g.insert_arc(nodes[5], nodes[3], 1);

  Compute_Bridges<Graph> cb(g);
  auto b1 = cb.find_bridges();
  auto b2 = cb.find_bridges();

  EXPECT_EQ(b1.size(), 1U);
  EXPECT_EQ(b2.size(), 1U);
}

TEST(Bridges, StressTestPathGraph)
{
  // Path of 100 nodes: all 99 edges are bridges
  Graph g;
  const int N = 100;
  auto nodes = make_nodes(g, N);
  for (int i = 0; i < N - 1; ++i)
    g.insert_arc(nodes[i], nodes[i + 1], 1);

  auto bridges = find_bridges(g);
  EXPECT_EQ(bridges.size(), static_cast<size_t>(N - 1));
}

TEST(Bridges, ConsistentWithCutArcOnPathGraph)
{
  // Path 0-1-2-3: every edge is also a "cut arc" after compute_cut_nodes+paint
  Graph g;
  auto nodes = make_nodes(g, 4);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[3], 1);

  // Bridges via Compute_Bridges
  auto bridges = find_bridges(g, nodes[0]);
  EXPECT_EQ(bridges.size(), 3U);

  // Articulation points via Compute_Cut_Nodes: nodes 1 and 2
  DynDlist<Graph::Node *> cuts;
  Compute_Cut_Nodes<Graph> alg(g);
  alg(nodes[0], cuts);
  EXPECT_EQ(cuts.size(), 2U); // nodes 1 and 2
}

TEST(Bridges, StarGraphAllEdgesBridges)
{
  // Star: center (0) -- leaves 1..4; all 4 arcs are bridges
  Graph g;
  auto nodes = make_nodes(g, 5);
  DynList<Graph::Arc *> arcs;
  for (int i = 1; i < 5; ++i)
    arcs.append(g.insert_arc(nodes[0], nodes[i], 1));

  auto bridges = find_bridges(g, nodes[0]);
  auto bs = bridge_set(bridges);
  EXPECT_EQ(bs.size(), 4U);
  arcs.for_each([&](Graph::Arc * a) { EXPECT_TRUE(bs.exist(a)); });
}

TEST(Bridges, SelfLoopDoesNotAffectBridges)
{
  // Path 0-1-2 with a self-loop on node 1: bridges are still 0-1 and 1-2
  Graph g;
  auto nodes = make_nodes(g, 3);
  auto a01 = g.insert_arc(nodes[0], nodes[1], 1);
  auto a12 = g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[1], nodes[1], 99); // self-loop on 1

  auto bridges = find_bridges(g, nodes[0]);
  auto bs = bridge_set(bridges);
  EXPECT_EQ(bs.size(), 2U);
  EXPECT_TRUE(bs.exist(a01));
  EXPECT_TRUE(bs.exist(a12));
}

TEST(Bridges, ResultIsIndependentOfStartNode)
{
  // Two triangles connected by a bridge (2--3).
  // Regardless of where the DFS starts, only that arc is a bridge.
  Graph g;
  auto nodes = make_nodes(g, 6);
  g.insert_arc(nodes[0], nodes[1], 1);
  g.insert_arc(nodes[1], nodes[2], 1);
  g.insert_arc(nodes[2], nodes[0], 1);
  auto bridge = g.insert_arc(nodes[2], nodes[3], 1);
  g.insert_arc(nodes[3], nodes[4], 1);
  g.insert_arc(nodes[4], nodes[5], 1);
  g.insert_arc(nodes[5], nodes[3], 1);

  for (int start = 0; start < 6; ++start)
    {
      auto bridges = find_bridges(g, nodes[start]);
      auto bs = bridge_set(bridges);
      EXPECT_EQ(bs.size(), 1U) << "start=" << start;
      EXPECT_TRUE(bs.exist(bridge)) << "start=" << start;
    }
}

TEST(Bridges, NonBridgeEdgesAbsentFromList)
{
  // Triangle 0-1-2-0 + pendant 2-3.
  // The 3 triangle arcs must NOT appear; only the pendant is a bridge.
  Graph g;
  auto nodes = make_nodes(g, 4);
  auto t01 = g.insert_arc(nodes[0], nodes[1], 1); // triangle, not bridge
  auto t12 = g.insert_arc(nodes[1], nodes[2], 1); // triangle, not bridge
  auto t20 = g.insert_arc(nodes[2], nodes[0], 1); // triangle, not bridge
  auto pend = g.insert_arc(nodes[2], nodes[3], 1); // bridge

  auto bridges = find_bridges(g);
  auto bs = bridge_set(bridges);

  EXPECT_EQ(bs.size(), 1U);
  EXPECT_TRUE(bs.exist(pend));
  EXPECT_FALSE(bs.exist(t01));
  EXPECT_FALSE(bs.exist(t12));
  EXPECT_FALSE(bs.exist(t20));
}

TEST(Bridges, EmptyGraphNoArgReturnsEmpty)
{
  // Empty graph: find_bridges() must return empty list without throwing.
  Graph g;
  EXPECT_TRUE(find_bridges(g).is_empty());
}

TEST(Bridges, DisconnectedGraphBridgesFromAllComponents)
{
  // Component A: path 0-1-2 (both arcs are bridges).
  // Component B: path 3-4-5 (both arcs are bridges).
  // The two components are not connected, so there are 4 bridges total.
  Graph g;
  auto nodes = make_nodes(g, 6);
  auto a01 = g.insert_arc(nodes[0], nodes[1], 1);
  auto a12 = g.insert_arc(nodes[1], nodes[2], 1);
  auto a34 = g.insert_arc(nodes[3], nodes[4], 1);
  auto a45 = g.insert_arc(nodes[4], nodes[5], 1);

  // Start from a node in component A; component B must still be covered.
  auto bridges = find_bridges(g, nodes[0]);
  auto bs = bridge_set(bridges);
  EXPECT_EQ(bs.size(), 4U);
  EXPECT_TRUE(bs.exist(a01));
  EXPECT_TRUE(bs.exist(a12));
  EXPECT_TRUE(bs.exist(a34));
  EXPECT_TRUE(bs.exist(a45));
}

// The lists that the caller gives take the answer of the last call alone:
// the blocks and the cross arcs of a former one, some of whose arcs may be
// gone, stayed before it
TEST(CutNodes, TheListsForgetTheAnswerOfBefore)
{
  Graph g;
  auto nodes = make_nodes(g, 5);
  Array<Graph::Arc *> arcs;
  for (int i = 1; i < 5; ++i)
    arcs.append(g.insert_arc(nodes[0], nodes[i], 1));

  DynDlist<Graph> blocks;
  Graph cg;
  DynDlist<Graph::Arc *> cross;
  for (size_t leaves = 4; leaves > 1; --leaves)
    {
      DynDlist<Graph::Node *> cuts;
      Compute_Cut_Nodes<Graph> alg(g);
      alg(nodes[0], cuts);
      alg.compute_blocks(blocks, cg, cross);
      EXPECT_EQ(blocks.size(), leaves);
      EXPECT_EQ(cross.size(), leaves);
      alg.map_cut_graph(cg, cross);
      EXPECT_EQ(cross.size(), leaves);
      EXPECT_EQ(cg.get_num_nodes(), 1u);
      g.remove_node(nodes[static_cast<int>(leaves)]);
    }
}

template <class GT>
class CutNodesOfADigraph : public ::testing::Test
{};

using Digraph_Kinds = ::testing::Types<List_Digraph<Graph_Node<int>, Graph_Arc<int>>,
                                       List_SDigraph<Graph_Snode<int>, Graph_Sarc<int>>,
                                       Array_Digraph<Graph_Anode<int>, Graph_Aarc<int>>>;
TYPED_TEST_SUITE(CutNodesOfADigraph, Digraph_Kinds);

// The class gave an answer for a digraph, which depended on the start: from
// 0, the path 0 -> 1 -> 2 has the cut node 1, and from 1, none. Now it
// rejects it, as compute_cut_nodes() and the bridges do, and touches neither
// the digraph nor the list
TYPED_TEST(CutNodesOfADigraph, IsRejectedAndNothingIsTouched)
{
  using GT = TypeParam;
  using Node = typename GT::Node;

  // the arcs of the path 0 -> 1 -> 2, of the cycle of 3 nodes and of a node alone
  for (const int num_arcs : {2, 3, 0})
    {
      SCOPED_TRACE(num_arcs);
      GT g;
      const int n = num_arcs == 0 ? 1 : 3;
      Array<Node *> nodes;
      for (int i = 0; i < n; ++i)
        nodes.append(g.insert_node(i));
      for (int i = 0; i < num_arcs; ++i)
        g.insert_arc(nodes(i), nodes((i + 1)%n), i);

      int mark = 0; // its address is the cookie of all
      g.for_each_node([&mark](auto p)
                      {
                        NODE_COOKIE(p) = &mark;
                        NODE_COUNTER(p) = 7;
                        NODE_BITS(p).set_bit(Depth_First, true);
                      });
      g.for_each_arc([&mark](auto a)
                     {
                       ARC_COOKIE(a) = &mark;
                       ARC_COUNTER(a) = 7;
                       ARC_BITS(a).set_bit(Depth_First, true);
                     });

      Compute_Cut_Nodes<GT> alg(g);
      DynDlist<Node *> list = {nodes(0)}; // with something of before, which stays
      auto expect_rejected = [&](auto call)
        {
          EXPECT_THROW(call(), std::domain_error);
          ASSERT_EQ(list.size(), 1u);
          EXPECT_EQ(list.get_first(), nodes(0));
          g.for_each_node([&mark](auto p)
                          {
                            EXPECT_EQ(NODE_COOKIE(p), &mark);
                            EXPECT_EQ(NODE_COUNTER(p), 7);
                            EXPECT_TRUE(IS_NODE_VISITED(p, Depth_First));
                            EXPECT_FALSE(IS_NODE_VISITED(p, Cut));
                          });
          g.for_each_arc([&mark](auto a)
                         {
                           EXPECT_EQ(ARC_COOKIE(a), &mark);
                           EXPECT_EQ(ARC_COUNTER(a), 7);
                           EXPECT_TRUE(IS_ARC_VISITED(a, Depth_First));
                           EXPECT_FALSE(IS_ARC_VISITED(a, Cut));
                         });
          EXPECT_THROW((void) alg.paint_subgraphs(), std::logic_error); // nothing was computed
        };

      for (int i = 0; i < n; ++i)
        {
          expect_rejected([&] { alg.cut_nodes(nodes(i), list); });
          expect_rejected([&] { alg(nodes(i), list); });
        }
      expect_rejected([&] { alg(list); });
      expect_rejected([&] { (void) compute_cut_nodes(g, nodes(0)); });
    }
}

// The start by omission is the first node, which an empty digraph has not:
// it is rejected before looking for it, with the same exception in each kind
TYPED_TEST(CutNodesOfADigraph, AnEmptyOneIsRejectedToo)
{
  using GT = TypeParam;

  GT g;
  DynDlist<typename GT::Node *> list = {nullptr};
  Compute_Cut_Nodes<GT> alg(g);
  try
    {
      alg(list);
      FAIL() << "it threw nothing";
    }
  catch (const std::domain_error & e)
    { // the search for the first node of a List_SDigraph throws this type too
      EXPECT_NE(std::string(e.what()).find("digraph"), std::string::npos) << e.what();
    }
  EXPECT_THROW(alg.cut_nodes(nullptr, list), std::domain_error);
  EXPECT_EQ(list.size(), 1u);
}

namespace
{
  // The graph of four nodes whose arcs are the bits of arcs
  Array<Graph::Node *> graph_of_four(Graph & g, const unsigned arcs)
  {
    auto nodes = make_nodes(g, 4);
    unsigned bit = 0;
    for (size_t i = 0; i < 4; ++i)
      for (size_t j = i + 1; j < 4; ++j, ++bit)
        if (((arcs >> bit) & 1) != 0)
          g.insert_arc(nodes(i), nodes(j), int(bit));
    return nodes;
  }

  // The information of the nodes and of the arcs of a graph, as bits
  std::string contents(const Graph & g)
  {
    unsigned nodes = 0, arcs = 0;
    g.for_each_node([&nodes] (auto p) { nodes |= 1u << p->get_info(); });
    g.for_each_arc([&arcs] (auto a) { arcs |= 1u << a->get_info(); });
    return std::to_string(nodes) + '/' + std::to_string(arcs) + '/' + std::to_string(g.get_num_nodes())
           + '/' + std::to_string(g.get_num_arcs()) + ' ';
  }

  // What the copies of the blocks give, after the marks that leave is
  // given are left: all at once, or color by color
  template <class Leave>
  std::string blocks_after(const unsigned arcs, const bool all, Leave leave)
  {
    Graph g;
    const auto nodes = graph_of_four(g, arcs);
    Compute_Cut_Nodes<Graph> alg(g);
    DynDlist<Graph::Node *> list;
    alg.cut_nodes(nodes(0), list);
    const long colors = alg.paint_subgraphs();
    std::string got;
    for (int twice = 0; twice < 2; ++twice)
      {
        if (all)
          {
            leave(g, nodes);
            DynDlist<Graph> blocks;
            Graph cut_graph;
            DynDlist<Graph::Arc *> cross;
            alg.compute_blocks(blocks, cut_graph, cross);
            for (auto it = blocks.get_it(); it.has_curr(); it.next_ne())
              got += contents(it.get_curr());
            got += contents(cut_graph);
          }
        else
          for (long color = list.is_empty() ? 0 : 1; color < (list.is_empty() ? 1 : colors); ++color)
            {
              leave(g, nodes);
              Graph sg;
              try
                {
                  alg.map_subgraph(sg, color);
                }
              catch (const std::domain_error &) {} // no node has it
              got += contents(sg);
            }
      }
    return got;
  }
}

// The blocks of a graph are the same whatever nodes and arcs another
// algorithm left with the mark Build_Subtree between the painting and the
// copy: the nodes with it were in no block. Every graph of four nodes
TEST(CutNodes, TheBlocksDoNotDependOnTheMarksOfOthers)
{
  for (unsigned arcs = 0; arcs < 64; ++arcs)
    for (const bool all : {false, true})
      {
        const auto clean = blocks_after(arcs, all, [] (Graph & g, const auto &)
                                          {
                                            g.reset_bit_nodes(Build_Subtree);
                                            g.reset_bit_arcs(Build_Subtree);
                                          });
        for (unsigned marked = 0; marked < 16; ++marked)
          for (const bool arcs_too : {false, true})
            EXPECT_EQ(blocks_after(arcs, all, [marked, arcs_too] (Graph & g, const auto & nodes)
                                     {
                                       for (size_t i = 0; i < 4; ++i)
                                         NODE_BITS(nodes(i)).set_bit(Build_Subtree, (marked >> i) & 1);
                                       g.for_each_arc([arcs_too] (auto a)
                                                        { ARC_BITS(a).set_bit(Build_Subtree, arcs_too); });
                                     }), clean) << arcs << ' ' << all << ' ' << marked << ' ' << arcs_too;

        EXPECT_EQ(blocks_after(arcs, all, [] (Graph & g, const auto & nodes)
                                 {
                                   g.reset_bit_nodes(Build_Subtree);
                                   g.reset_bit_arcs(Build_Subtree);
                                   DynList<Graph::Node *> list;
                                   Build_Subgraph<Graph>()(g, list, nodes(0));
                                 }), clean) << arcs << ' ' << all;
      }
}
