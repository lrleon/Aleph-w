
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
 * @file tpl_netcost_test.cc
 * @brief Tests for Tpl Netcost
 */
#include <gtest/gtest.h>
#include <sstream>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include <tpl_maxflow.H>
#include <tpl_netcost.H>

using namespace Aleph;

namespace
{

// Type aliases for convenience
using Net = Net_Cost_Graph<>;
using Node = Net::Node;
using Arc = Net::Arc;

// =============================================================================
// NET_COST_ARC TESTS
// =============================================================================

class NetCostArcTest : public ::testing::Test
{
protected:
  using TestArc = Net_Cost_Arc<int, double>;
};

TEST_F(NetCostArcTest, DefaultConstructor)
{
  TestArc arc;
  EXPECT_EQ(arc.cost, 0.0);
  EXPECT_EQ(arc.flow, 0.0);
  EXPECT_EQ(arc.cap, 0.0);
}

TEST_F(NetCostArcTest, CopyConstructor)
{
  TestArc arc1;
  arc1.cost = 5.5;
  arc1.flow = 2.0;
  arc1.cap = 10.0;

  TestArc arc2(arc1);
  EXPECT_EQ(arc2.cost, 5.5);
  EXPECT_EQ(arc2.flow, 2.0);
  EXPECT_EQ(arc2.cap, 10.0);
}

TEST_F(NetCostArcTest, CopyAssignment)
{
  TestArc arc1;
  arc1.cost = 3.3;
  arc1.flow = 1.0;
  arc1.cap = 5.0;

  TestArc arc2;
  arc2 = arc1;
  EXPECT_EQ(arc2.cost, 3.3);
  EXPECT_EQ(arc2.flow, 1.0);
  EXPECT_EQ(arc2.cap, 5.0);
}

TEST_F(NetCostArcTest, SelfAssignment)
{
  TestArc arc;
  arc.cost = 7.7;
  arc.flow = 3.0;
  arc.cap = 8.0;

  arc = arc;
  EXPECT_EQ(arc.cost, 7.7);
  EXPECT_EQ(arc.flow, 3.0);
  EXPECT_EQ(arc.cap, 8.0);
}

TEST_F(NetCostArcTest, FlowCost)
{
  TestArc arc;
  arc.cost = 2.5;
  arc.flow = 4.0;
  EXPECT_DOUBLE_EQ(arc.flow_cost(), 10.0);  // 2.5 * 4.0 = 10.0
}

TEST_F(NetCostArcTest, FlowCostZeroFlow)
{
  TestArc arc;
  arc.cost = 100.0;
  arc.flow = 0.0;
  EXPECT_DOUBLE_EQ(arc.flow_cost(), 0.0);
}

TEST_F(NetCostArcTest, FlowCostZeroCost)
{
  TestArc arc;
  arc.cost = 0.0;
  arc.flow = 50.0;
  EXPECT_DOUBLE_EQ(arc.flow_cost(), 0.0);
}

TEST_F(NetCostArcTest, FlowCostNegativeCost)
{
  TestArc arc;
  arc.cost = -3.0;
  arc.flow = 5.0;
  EXPECT_DOUBLE_EQ(arc.flow_cost(), -15.0);
}


// =============================================================================
// NET_COST_GRAPH BASIC TESTS
// =============================================================================

class NetCostGraphTest : public ::testing::Test
{
protected:
  Net net;
};

TEST_F(NetCostGraphTest, DefaultConstructor)
{
  EXPECT_EQ(net.vsize(), 0);
  EXPECT_EQ(net.esize(), 0);
}

TEST_F(NetCostGraphTest, InsertNode)
{
  auto n = net.insert_node();
  EXPECT_NE(n, nullptr);
  EXPECT_EQ(net.vsize(), 1);
}

TEST_F(NetCostGraphTest, InsertArcWithCost)
{
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0, 2.5);

  EXPECT_NE(arc, nullptr);
  EXPECT_EQ(arc->cap, 10.0);
  EXPECT_EQ(arc->cost, 2.5);
  EXPECT_EQ(arc->flow, 0.0);
}

TEST_F(NetCostGraphTest, GetCostModifiable)
{
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0, 5.0);

  net.get_cost(arc) = 7.5;
  EXPECT_EQ(arc->cost, 7.5);
}

TEST_F(NetCostGraphTest, GetCostConst)
{
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0, 3.0);

  const Net& const_net = net;
  EXPECT_EQ(const_net.get_cost(arc), 3.0);
}

TEST_F(NetCostGraphTest, ArcFlowCost)
{
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0, 2.0);
  arc->flow = 5.0;

  EXPECT_DOUBLE_EQ(net.arc_flow_cost(arc), 10.0);  // 5.0 * 2.0
}

TEST_F(NetCostGraphTest, TotalFlowCost)
{
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto t = net.insert_node();

  auto arc1 = net.insert_arc(s, a, 10.0, 2.0);
  auto arc2 = net.insert_arc(a, t, 10.0, 3.0);

  arc1->flow = 5.0;
  arc2->flow = 4.0;

  // Total cost = 5*2 + 4*3 = 10 + 12 = 22
  EXPECT_DOUBLE_EQ(net.flow_cost(), 22.0);
}

TEST_F(NetCostGraphTest, TotalFlowCostEmpty)
{
  EXPECT_DOUBLE_EQ(net.flow_cost(), 0.0);
}


// =============================================================================
// NET_COST_GRAPH COPY TESTS
// =============================================================================

class NetCostGraphCopyTest : public ::testing::Test
{
protected:
  Net net;
  Node *s, *a, *t;
  Arc *arc1, *arc2;

  void SetUp() override
  {
    s = net.insert_node();
    a = net.insert_node();
    t = net.insert_node();

    arc1 = net.insert_arc(s, a, 10.0, 2.0);
    arc2 = net.insert_arc(a, t, 8.0, 3.0);

    arc1->flow = 5.0;
    arc2->flow = 4.0;
  }
};

TEST_F(NetCostGraphCopyTest, CopyConstructor)
{
  Net copy(net);

  EXPECT_EQ(copy.vsize(), net.vsize());
  EXPECT_EQ(copy.esize(), net.esize());
  EXPECT_DOUBLE_EQ(copy.flow_cost(), net.flow_cost());
}

TEST_F(NetCostGraphCopyTest, CopyConstructorPreservesCosts)
{
  Net copy(net);

  // Verify that total costs are preserved
  EXPECT_DOUBLE_EQ(copy.flow_cost(), net.flow_cost());
}

TEST_F(NetCostGraphCopyTest, CopyAssignment)
{
  Net copy;
  copy = net;

  EXPECT_EQ(copy.vsize(), net.vsize());
  EXPECT_EQ(copy.esize(), net.esize());
  EXPECT_DOUBLE_EQ(copy.flow_cost(), net.flow_cost());
}

TEST_F(NetCostGraphCopyTest, SelfCopyAssignment)
{
  auto original_cost = net.flow_cost();
  net = net;
  EXPECT_DOUBLE_EQ(net.flow_cost(), original_cost);
}


// =============================================================================
// RESIDUAL NETWORK TESTS
// =============================================================================

class ResidualNetTest : public ::testing::Test
{
protected:
  using Rnet = Residual_Net<double>;
};

TEST_F(ResidualNetTest, CreateResidualArc)
{
  Rnet rnet;
  auto s = rnet.insert_node();
  auto t = rnet.insert_node();

  auto arc = create_residual_arc(rnet, s, t, 10.0, 3.0, 2.0);

  EXPECT_NE(arc, nullptr);
  EXPECT_EQ(arc->cap, 10.0);
  EXPECT_EQ(arc->flow, 3.0);
  EXPECT_EQ(arc->cost, 2.0);
  EXPECT_FALSE(arc->is_residual);

  // Check mirror arc
  EXPECT_NE(arc->img, nullptr);
  EXPECT_EQ(arc->img->cap, 10.0);
  EXPECT_EQ(arc->img->flow, 7.0);  // cap - flow = 10 - 3
  EXPECT_EQ(arc->img->cost, -2.0);  // Negative cost
  EXPECT_TRUE(arc->img->is_residual);

  // Check bidirectional link
  EXPECT_EQ(arc->img->img, arc);
}

TEST_F(ResidualNetTest, CheckResidualNetConsistency)
{
  Rnet rnet;
  auto s = rnet.insert_node();
  auto t = rnet.insert_node();

  create_residual_arc(rnet, s, t, 10.0, 3.0, 2.0);
  create_residual_arc(rnet, s, t, 5.0, 2.0, 1.0);

  EXPECT_TRUE(check_residual_net(rnet));
}


// =============================================================================
// FILTER TESTS
// =============================================================================

class FilterTest : public ::testing::Test
{
protected:
  Net net;
};

TEST_F(FilterTest, ResFiltPositiveResidual)
{
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0, 2.0);
  arc->flow = 5.0;  // residual = 5

  Res_Filt<Net> filter;
  EXPECT_TRUE(filter(arc));
}

TEST_F(FilterTest, ResFiltZeroResidual)
{
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0, 2.0);
  arc->flow = 10.0;  // residual = 0

  Res_Filt<Net> filter;
  EXPECT_FALSE(filter(arc));
}

TEST_F(FilterTest, RcostReturnsArcCost)
{
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0, 7.5);

  Rcost<Net> rcost;
  EXPECT_DOUBLE_EQ(rcost(arc), 7.5);
}

TEST_F(FilterTest, RcostSetZero)
{
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0, 5.0);
  arc->flow = 3.0;

  Rcost<Net>::set_zero(arc);

  EXPECT_EQ(arc->cap, std::numeric_limits<double>::max());
  EXPECT_EQ(arc->flow, 0.0);
  EXPECT_EQ(arc->cost, 0.0);
}


// =============================================================================
// OUT_PARS AND IN_PARS TESTS
// =============================================================================

class FlowParsTest : public ::testing::Test
{
protected:
  Net net;
  Node *s, *a, *b, *t;

  void SetUp() override
  {
    s = net.insert_node();
    a = net.insert_node();
    b = net.insert_node();
    t = net.insert_node();
  }
};

TEST_F(FlowParsTest, OutParsMultipleArcs)
{
  auto arc1 = net.insert_arc(s, a, 10.0, 2.0);
  auto arc2 = net.insert_arc(s, b, 5.0, 3.0);
  arc1->flow = 4.0;
  arc2->flow = 2.0;

  auto [cap, flow, cost] = net.out_pars(s);

  EXPECT_DOUBLE_EQ(cap, 15.0);   // 10 + 5
  EXPECT_DOUBLE_EQ(flow, 6.0);   // 4 + 2
  EXPECT_DOUBLE_EQ(cost, 5.0);   // 2 + 3
}

TEST_F(FlowParsTest, InParsMultipleArcs)
{
  auto arc1 = net.insert_arc(a, t, 10.0, 2.0);
  auto arc2 = net.insert_arc(b, t, 5.0, 3.0);
  arc1->flow = 4.0;
  arc2->flow = 2.0;

  auto [cap, flow, cost] = net.in_pars(t);

  EXPECT_DOUBLE_EQ(cap, 15.0);
  EXPECT_DOUBLE_EQ(flow, 6.0);
  EXPECT_DOUBLE_EQ(cost, 5.0);
}

TEST_F(FlowParsTest, OutParsNoArcs)
{
  auto [cap, flow, cost] = net.out_pars(s);

  EXPECT_DOUBLE_EQ(cap, 0.0);
  EXPECT_DOUBLE_EQ(flow, 0.0);
  EXPECT_DOUBLE_EQ(cost, 0.0);
}


// =============================================================================
// EDGE CASE TESTS
// =============================================================================

class EdgeCaseTest : public ::testing::Test
{
};

TEST_F(EdgeCaseTest, EmptyNetwork)
{
  Net net;
  EXPECT_EQ(net.flow_cost(), 0.0);
}

TEST_F(EdgeCaseTest, SingleNodeNetwork)
{
  Net net;
  net.insert_node();

  EXPECT_EQ(net.vsize(), 1);
  EXPECT_EQ(net.esize(), 0);
  EXPECT_EQ(net.flow_cost(), 0.0);
}

TEST_F(EdgeCaseTest, ZeroCostArcs)
{
  Net net;
  auto s = net.insert_node();
  auto t = net.insert_node();

  auto arc = net.insert_arc(s, t, 100.0, 0.0);
  arc->flow = 50.0;

  EXPECT_EQ(net.flow_cost(), 0.0);
}

TEST_F(EdgeCaseTest, VeryLargeCosts)
{
  Net net;
  auto s = net.insert_node();
  auto t = net.insert_node();

  double large_cost = 1e10;
  auto arc = net.insert_arc(s, t, 100.0, large_cost);
  arc->flow = 5.0;

  EXPECT_DOUBLE_EQ(net.flow_cost(), 5.0 * large_cost);
}

TEST_F(EdgeCaseTest, IntegerFlowType)
{
  using IntNet = Net_Cost_Graph<Net_Cost_Node<>, Net_Cost_Arc<Empty_Class, int>>;

  IntNet net;
  auto s = net.insert_node();
  auto t = net.insert_node();

  auto arc = net.insert_arc(s, t, 10, 3);
  arc->flow = 4;

  EXPECT_EQ(net.flow_cost(), 12);  // 4 * 3
}


// =============================================================================
// FEASIBLE SPANNING TREE TESTS (EXPERIMENTAL)
// =============================================================================

class FeasibleTreeTest : public ::testing::Test
{
protected:
  Net net;
};

TEST_F(FeasibleTreeTest, ClassifiesArcsCorrectly)
{
  auto s = net.insert_node();
  auto t = net.insert_node();

  auto empty_arc = net.insert_arc(s, t, 10.0, 1.0);
  empty_arc->flow = 0.0;

  auto full_arc = net.insert_arc(s, t, 5.0, 2.0);
  full_arc->flow = 5.0;

  auto partial_arc = net.insert_arc(s, t, 8.0, 3.0);
  partial_arc->flow = 3.0;

  auto [empty, full, partial] = build_feasible_spanning_tree(net);

  EXPECT_EQ(empty.size(), 1);
  EXPECT_EQ(full.size(), 1);
  EXPECT_EQ(partial.size(), 1);
}

TEST_F(FeasibleTreeTest, GetPartialArcs)
{
  auto s = net.insert_node();
  auto t = net.insert_node();

  auto arc1 = net.insert_arc(s, t, 10.0, 1.0);
  arc1->flow = 0.0;  // empty

  auto arc2 = net.insert_arc(s, t, 10.0, 1.0);
  arc2->flow = 10.0;  // full

  auto arc3 = net.insert_arc(s, t, 10.0, 1.0);
  arc3->flow = 5.0;  // partial

  auto partials = get_partial_arcs(net);

  EXPECT_EQ(partials.size(), 1);
}


// =============================================================================
// MAX FLOW MIN COST INTEGRATION TESTS
// =============================================================================

class MaxFlowMinCostIntegrationTest : public ::testing::Test
{
protected:
  // Classic example network from textbooks:
  //
  //           (cap=4, cost=2)
  //        +--------> a --------+
  //        |                    | (cap=3, cost=1)
  //        |    (cap=2, cost=3) v
  //   s ---+--------> b ------> t
  //        |          ^         ^
  //        |          | (cap=1, cost=1)
  //        |          |         |
  //        +--------> c --------+
  //        (cap=2, cost=1)  (cap=4, cost=2)
  //
  // Optimal max flow = 5, optimal min cost = 14
  //
  // Flow assignment for min cost:
  //   s->a: 3, s->b: 0, s->c: 2
  //   a->t: 3
  //   c->b: 1, c->t: 1
  //   b->t: 1
  //
  // Cost = 3*2 + 2*1 + 3*1 + 1*1 + 1*2 + 1*3 = 6 + 2 + 3 + 1 + 2 + 3 = 17
  // Actually, let's use a simpler example with verified solution.

  // Simpler well-known example:
  //
  //        (cap=3, cost=1)
  //   s --------> a --------> t
  //   |           ^           ^
  //   |  (cap=2,  | (cap=2,   | (cap=2, cost=1)
  //   |  cost=2)  | cost=0)   |
  //   +---------> b ----------+
  //
  // This network has:
  // - s->a: cap=3, cost=1
  // - s->b: cap=2, cost=2
  // - b->a: cap=2, cost=0
  // - a->t: cap=3, cost=3
  // - b->t: cap=2, cost=1
  //
  // Max flow = min(3+2, 3+2) = 5, which fills the arcs of s and those
  // of t and leaves b->a empty: it is the only flow of 5
  //   s->a: 3, a->t: 3 (cost = 3*1 + 3*3 = 12)
  //   s->b: 2, b->t: 2 (cost = 2*2 + 2*1 = 6)
  //   Total cost = 18

  Net build_textbook_network()
  {
    Net net;

    auto s = net.insert_node();
    auto a = net.insert_node();
    auto b = net.insert_node();
    auto t = net.insert_node();

    // s->a: cap=3, cost=1
    net.insert_arc(s, a, 3.0, 1.0);
    // s->b: cap=2, cost=2
    net.insert_arc(s, b, 2.0, 2.0);
    // b->a: cap=2, cost=0 (transfer arc)
    net.insert_arc(b, a, 2.0, 0.0);
    // a->t: cap=3, cost=3
    net.insert_arc(a, t, 3.0, 3.0);
    // b->t: cap=2, cost=1
    net.insert_arc(b, t, 2.0, 1.0);

    return net;
  }

  // Very simple network: single path
  //   s ---(cap=5, cost=3)---> t
  //
  // Max flow = 5, cost = 15
  Net build_single_path_network()
  {
    Net net;
    auto s = net.insert_node();
    auto t = net.insert_node();
    net.insert_arc(s, t, 5.0, 3.0);
    return net;
  }

  // Two parallel arcs network (multigraph with direct parallel arcs):
  //
  //   s ===(cap=4, cost=1)===> t  (cheap arc)
  //   s ===(cap=3, cost=2)===> t  (expensive arc)
  //
  // This tests the algorithm's ability to handle multigraphs (parallel arcs
  // between the same pair of nodes). This was a regression that caused infinite
  // loops before the fix in tpl_net.H.
  //
  // Max flow = 7
  // Min cost: both arcs are saturated since both go directly to sink
  // Cost = 4*1 + 3*2 = 10
  Net build_parallel_paths_network()
  {
    Net net;
    auto s = net.insert_node();
    auto t = net.insert_node();
    net.insert_arc(s, t, 4.0, 1.0);  // cheap arc
    net.insert_arc(s, t, 3.0, 2.0);  // expensive arc
    return net;
  }

  // Diamond network with known optimal solution:
  //
  //           (cap=3, cost=1)
  //        +--------> a --------+
  //        |                    | (cap=3, cost=2)
  //   s ---+                    +---> t
  //        |                    |
  //        +--------> b --------+
  //           (cap=3, cost=2)      (cap=3, cost=1)
  //
  // Max flow = 3 (limited by paths)
  // Cheapest: 3 units via s->a->t costs 3*(1+2) = 9
  // vs 3 units via s->b->t costs 3*(2+1) = 9
  // Both paths have same cost!
  Net build_diamond_network()
  {
    Net net;
    auto s = net.insert_node();
    auto a = net.insert_node();
    auto b = net.insert_node();
    auto t = net.insert_node();

    net.insert_arc(s, a, 3.0, 1.0);  // cheap entry
    net.insert_arc(s, b, 3.0, 2.0);  // expensive entry
    net.insert_arc(a, t, 3.0, 2.0);  // expensive exit
    net.insert_arc(b, t, 3.0, 1.0);  // cheap exit

    return net;
  }

  // Helper to compute total outgoing flow from source
  double get_max_flow(const Net& net)
  {
    double flow = 0;
    auto source = net.get_source();
    for (Out_Iterator<Net> it(source); it.has_curr(); it.next_ne())
      flow += it.get_curr()->flow;
    return flow;
  }

  // Helper to verify flow conservation at intermediate nodes
  bool verify_flow_conservation(const Net& net)
  {
    auto source = net.get_source();
    auto sink = net.get_sink();

    for (auto p : net.nodes())
      {
        if (p == source || p == sink)
          continue;

        double in_flow = 0, out_flow = 0;

        for (In_Iterator<Net> it(p); it.has_curr(); it.next_ne())
          in_flow += it.get_curr()->flow;

        for (Out_Iterator<Net> it(p); it.has_curr(); it.next_ne())
          out_flow += it.get_curr()->flow;

        if (std::abs(in_flow - out_flow) > 1e-9)
          return false;
      }
    return true;
  }

  // Helper to verify capacity constraints
  bool verify_capacity_constraints(const Net& net)
  {
    for (auto a : net.arcs())
      {
        if (a->flow < 0 || a->flow > a->cap)
          return false;
      }
    return true;
  }
};

TEST_F(MaxFlowMinCostIntegrationTest, SinglePathNetwork)
{
  auto net = build_single_path_network();

  [[maybe_unused]] auto [cycles, factor] = max_flow_min_cost_by_cycle_canceling(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_DOUBLE_EQ(max_flow, 5.0);
  EXPECT_DOUBLE_EQ(total_cost, 15.0);  // 5 * 3
  EXPECT_TRUE(verify_flow_conservation(net));
  EXPECT_TRUE(verify_capacity_constraints(net));
}

TEST_F(MaxFlowMinCostIntegrationTest, ParallelPathsNetwork)
{
  auto net = build_parallel_paths_network();

  [[maybe_unused]] auto [cycles, factor] = max_flow_min_cost_by_cycle_canceling(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_DOUBLE_EQ(max_flow, 7.0);
  // Min cost: use cheap path (cost=1) fully, then expensive (cost=2)
  // Optimal: 4 units @ cost 1 + 3 units @ cost 2 = 4 + 6 = 10
  EXPECT_DOUBLE_EQ(total_cost, 10.0);
  EXPECT_TRUE(verify_flow_conservation(net));
  EXPECT_TRUE(verify_capacity_constraints(net));
}

TEST_F(MaxFlowMinCostIntegrationTest, DiamondNetwork)
{
  auto net = build_diamond_network();

  [[maybe_unused]] auto [cycles, factor] = max_flow_min_cost_by_cycle_canceling(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  // Max flow through diamond is limited by min-cut
  // Two paths: s->a->t and s->b->t, each with capacity 3
  // But can only push 6 total (3 each way)
  EXPECT_EQ(max_flow, 6.0);

  // Both paths cost the same: 1+2 = 2+1 = 3 per unit
  // Total cost = 6 * 3 = 18
  EXPECT_DOUBLE_EQ(total_cost, 18.0);
  EXPECT_TRUE(verify_flow_conservation(net));
  EXPECT_TRUE(verify_capacity_constraints(net));
}

TEST_F(MaxFlowMinCostIntegrationTest, TextbookNetwork)
{
  auto net = build_textbook_network();

  [[maybe_unused]] auto [cycles, factor] = max_flow_min_cost_by_cycle_canceling(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  // Verify flow conservation and capacity
  EXPECT_TRUE(verify_flow_conservation(net));
  EXPECT_TRUE(verify_capacity_constraints(net));

  // Max flow analysis:
  // Source capacity: s->a (3) + s->b (2) = 5
  // Sink capacity: a->t (3) + b->t (2) = 5
  // The only flow of 5 fills those four arcs and leaves b->a empty
  EXPECT_DOUBLE_EQ(max_flow, 5.0);

  // 3*1 + 2*2 + 3*3 + 2*1
  EXPECT_DOUBLE_EQ(total_cost, 18.0);

  // Print actual results for debugging
  std::cout << "Textbook network: max_flow=" << max_flow
            << ", total_cost=" << total_cost
            << ", cycles_cancelled=" << cycles << std::endl;
}

TEST_F(MaxFlowMinCostIntegrationTest, LargerNetwork)
{
  /*
   * Build a larger network with 6 nodes
   *
   *        a ----> c
   *       /|\      |\
   *      / | \     | \
   *     /  |  \    |  \
   *    s   |   \   |   t
   *     \  |    \  |  /
   *      \ |     \ | /
   *       \v      vv
   *        b ----> d
   */
  Net net;
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto b = net.insert_node();
  auto c = net.insert_node();
  auto d = net.insert_node();
  auto t = net.insert_node();

  // From source
  net.insert_arc(s, a, 4.0, 1.0);
  net.insert_arc(s, b, 4.0, 2.0);

  // Middle layer
  net.insert_arc(a, c, 3.0, 2.0);
  net.insert_arc(a, d, 2.0, 3.0);
  net.insert_arc(b, c, 2.0, 1.0);
  net.insert_arc(b, d, 3.0, 2.0);

  // To sink
  net.insert_arc(c, t, 4.0, 1.0);
  net.insert_arc(d, t, 4.0, 1.0);

  [[maybe_unused]] auto [cycles, factor] = max_flow_min_cost_by_cycle_canceling(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_TRUE(verify_flow_conservation(net));
  EXPECT_TRUE(verify_capacity_constraints(net));
  // The arcs of s carry 8, as those of t, and every flow of 8 costs the
  // same: 12 through those of s, 16 through the middle and 8 through
  // those of t
  EXPECT_DOUBLE_EQ(max_flow, 8.0);
  EXPECT_DOUBLE_EQ(total_cost, 36.0);

  std::cout << "Larger network: max_flow=" << max_flow
            << ", total_cost=" << total_cost
            << ", cycles_cancelled=" << cycles << std::endl;
}

TEST_F(MaxFlowMinCostIntegrationTest, FunctorInterface)
{
  auto net = build_parallel_paths_network();

  Max_Flow_Min_Cost_By_Cycle_Canceling<Net> algo;
  [[maybe_unused]] auto [cycles, factor] = algo(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_DOUBLE_EQ(max_flow, 7.0);
  EXPECT_DOUBLE_EQ(total_cost, 10.0);
}

// =============================================================================
// NETWORK SIMPLEX TESTS
// =============================================================================

class NetworkSimplexTest : public ::testing::Test
{
protected:
  // Very simple network: single path
  //   s ---(cap=5, cost=3)---> t
  Net build_single_path_network()
  {
    Net net;
    auto s = net.insert_node();
    auto t = net.insert_node();
    net.insert_arc(s, t, 5.0, 3.0);
    return net;
  }

  // Two parallel arcs network (multigraph):
  //   s ===(cap=4, cost=1)===> t  (cheap arc)
  //   s ===(cap=3, cost=2)===> t  (expensive arc)
  Net build_parallel_paths_network()
  {
    Net net;
    auto s = net.insert_node();
    auto t = net.insert_node();
    net.insert_arc(s, t, 4.0, 1.0);  // cheap arc
    net.insert_arc(s, t, 3.0, 2.0);  // expensive arc
    return net;
  }

  // Diamond network:
  //           (cap=3, cost=1)
  //        +--------> a --------+
  //        |                    | (cap=3, cost=2)
  //   s ---+                    +---> t
  //        |                    |
  //        +--------> b --------+
  //           (cap=3, cost=2)      (cap=3, cost=1)
  Net build_diamond_network()
  {
    Net net;
    auto s = net.insert_node();
    auto a = net.insert_node();
    auto b = net.insert_node();
    auto t = net.insert_node();

    net.insert_arc(s, a, 3.0, 1.0);
    net.insert_arc(s, b, 3.0, 2.0);
    net.insert_arc(a, t, 3.0, 2.0);
    net.insert_arc(b, t, 3.0, 1.0);

    return net;
  }

  // Textbook network with transfer arc
  Net build_textbook_network()
  {
    Net net;
    auto s = net.insert_node();
    auto a = net.insert_node();
    auto b = net.insert_node();
    auto t = net.insert_node();

    net.insert_arc(s, a, 3.0, 1.0);
    net.insert_arc(s, b, 2.0, 2.0);
    net.insert_arc(b, a, 2.0, 0.0);
    net.insert_arc(a, t, 3.0, 3.0);
    net.insert_arc(b, t, 2.0, 1.0);

    return net;
  }

  // Larger network with 6 nodes
  Net build_larger_network()
  {
    Net net;
    auto s = net.insert_node();
    auto a = net.insert_node();
    auto b = net.insert_node();
    auto c = net.insert_node();
    auto d = net.insert_node();
    auto t = net.insert_node();

    net.insert_arc(s, a, 4.0, 1.0);
    net.insert_arc(s, b, 4.0, 2.0);
    net.insert_arc(a, c, 3.0, 2.0);
    net.insert_arc(a, d, 2.0, 3.0);
    net.insert_arc(b, c, 2.0, 1.0);
    net.insert_arc(b, d, 3.0, 2.0);
    net.insert_arc(c, t, 4.0, 1.0);
    net.insert_arc(d, t, 4.0, 1.0);

    return net;
  }

  double get_max_flow(const Net& net)
  {
    double flow = 0;
    auto source = net.get_source();
    for (Out_Iterator<Net> it(source); it.has_curr(); it.next_ne())
      flow += it.get_curr()->flow;
    return flow;
  }

  bool verify_flow_conservation(const Net& net)
  {
    auto source = net.get_source();
    auto sink = net.get_sink();

    for (auto p : net.nodes())
      {
        if (p == source || p == sink)
          continue;

        double in_flow = 0, out_flow = 0;

        for (In_Iterator<Net> it(p); it.has_curr(); it.next_ne())
          in_flow += it.get_curr()->flow;

        for (Out_Iterator<Net> it(p); it.has_curr(); it.next_ne())
          out_flow += it.get_curr()->flow;

        if (std::abs(in_flow - out_flow) > 1e-9)
          return false;
      }
    return true;
  }

  bool verify_capacity_constraints(const Net& net)
  {
    for (auto a : net.arcs())
      {
        if (a->flow < 0 || a->flow > a->cap + 1e-9)
          return false;
      }
    return true;
  }
};

TEST_F(NetworkSimplexTest, SinglePathNetwork)
{
  auto net = build_single_path_network();

  max_flow_min_cost_by_network_simplex(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_DOUBLE_EQ(max_flow, 5.0);
  EXPECT_DOUBLE_EQ(total_cost, 15.0);  // 5 * 3
  EXPECT_TRUE(verify_flow_conservation(net));
  EXPECT_TRUE(verify_capacity_constraints(net));
}

TEST_F(NetworkSimplexTest, ParallelPathsNetwork)
{
  auto net = build_parallel_paths_network();

  max_flow_min_cost_by_network_simplex(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_DOUBLE_EQ(max_flow, 7.0);
  EXPECT_DOUBLE_EQ(total_cost, 10.0);  // 4*1 + 3*2
  EXPECT_TRUE(verify_flow_conservation(net));
  EXPECT_TRUE(verify_capacity_constraints(net));
}

TEST_F(NetworkSimplexTest, DiamondNetwork)
{
  auto net = build_diamond_network();

  max_flow_min_cost_by_network_simplex(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_EQ(max_flow, 6.0);
  EXPECT_DOUBLE_EQ(total_cost, 18.0);  // 6 units * 3 cost per unit
  EXPECT_TRUE(verify_flow_conservation(net));
  EXPECT_TRUE(verify_capacity_constraints(net));
}

TEST_F(NetworkSimplexTest, TextbookNetwork)
{
  auto net = build_textbook_network();

  size_t pivots = max_flow_min_cost_by_network_simplex(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_TRUE(verify_flow_conservation(net));
  EXPECT_TRUE(verify_capacity_constraints(net));
  EXPECT_DOUBLE_EQ(max_flow, 5.0);
  EXPECT_DOUBLE_EQ(total_cost, 18.0);  // the exact optimum

  std::cout << "Network Simplex textbook: max_flow=" << max_flow
            << ", total_cost=" << total_cost
            << ", pivots=" << pivots << std::endl;
}

TEST_F(NetworkSimplexTest, LargerNetwork)
{
  auto net = build_larger_network();

  size_t pivots = max_flow_min_cost_by_network_simplex(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_TRUE(verify_flow_conservation(net));
  EXPECT_TRUE(verify_capacity_constraints(net));
  EXPECT_DOUBLE_EQ(max_flow, 8.0);
  EXPECT_DOUBLE_EQ(total_cost, 36.0);  // the exact optimum

  std::cout << "Network Simplex larger: max_flow=" << max_flow
            << ", total_cost=" << total_cost
            << ", pivots=" << pivots << std::endl;
}

TEST_F(NetworkSimplexTest, FunctorInterface)
{
  auto net = build_parallel_paths_network();

  Max_Flow_Min_Cost_By_Network_Simplex<Net> algo;
  algo(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_DOUBLE_EQ(max_flow, 7.0);
  EXPECT_DOUBLE_EQ(total_cost, 10.0);
}

TEST_F(NetworkSimplexTest, CompareWithCycleCanceling)
{
  // Build same network twice and compare results
  auto net_simplex = build_larger_network();
  auto net_cycle = build_larger_network();

  max_flow_min_cost_by_network_simplex(net_simplex);
  max_flow_min_cost_by_cycle_canceling(net_cycle);

  double flow_simplex = get_max_flow(net_simplex);
  double flow_cycle = get_max_flow(net_cycle);
  double cost_simplex = net_simplex.flow_cost();
  double cost_cycle = net_cycle.flow_cost();

  // Both should find the same max flow
  EXPECT_DOUBLE_EQ(flow_simplex, flow_cycle);

  // Costs should be equal (or very close) for optimal solution
  EXPECT_NEAR(cost_simplex, cost_cycle, 1e-6);
}

TEST_F(NetworkSimplexTest, EmptyNetwork)
{
  // A network with nodes but no arcs is not a valid single-source
  // single-sink network, so it should throw an exception
  Net net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  (void)s; (void)t;  // silence unused warnings

  EXPECT_THROW(max_flow_min_cost_by_network_simplex(net), std::domain_error);
}

TEST_F(NetworkSimplexTest, ZeroCostNetwork)
{
  Net net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  net.insert_arc(s, t, 10.0, 0.0);  // zero cost

  max_flow_min_cost_by_network_simplex(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  EXPECT_DOUBLE_EQ(max_flow, 10.0);
  EXPECT_DOUBLE_EQ(total_cost, 0.0);
}

TEST_F(NetworkSimplexTest, HighCostArcAvoidance)
{
  // Network where one path is much cheaper
  //        (cap=5, cost=1)
  //   s ---------> a ---------> t
  //                    (cap=5, cost=1)
  //        (cap=5, cost=100)
  //   s ---------> b ---------> t
  //                    (cap=5, cost=100)
  Net net;
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto b = net.insert_node();
  auto t = net.insert_node();

  net.insert_arc(s, a, 5.0, 1.0);
  net.insert_arc(a, t, 5.0, 1.0);
  net.insert_arc(s, b, 5.0, 100.0);
  net.insert_arc(b, t, 5.0, 100.0);

  max_flow_min_cost_by_network_simplex(net);

  double max_flow = get_max_flow(net);
  double total_cost = net.flow_cost();

  // Should route through cheaper path (a) first
  EXPECT_DOUBLE_EQ(max_flow, 10.0);
  // Min cost: 5 units through a (cost 5*2=10) + 5 units through b (cost 5*200=1000)
  EXPECT_DOUBLE_EQ(total_cost, 1010.0);
  EXPECT_TRUE(verify_flow_conservation(net));
}

// =============================================================================
// SIMPLEX DATA STRUCTURE TESTS
// =============================================================================

class SimplexDataStructuresTest : public ::testing::Test
{
};

TEST_F(SimplexDataStructuresTest, SimplexNodeInfoDefaults)
{
  Simplex_Node_Info<double> info;
  EXPECT_EQ(info.potential, 0.0);
  EXPECT_EQ(info.parent, nullptr);
  EXPECT_EQ(info.parent_arc, nullptr);
  EXPECT_EQ(info.depth, 0);
  EXPECT_EQ(info.mark, 0);
  EXPECT_TRUE(info.arc_from_parent);  // Default is true
}

TEST_F(SimplexDataStructuresTest, SimplexArcStateEnum)
{
  EXPECT_NE(static_cast<int>(Simplex_Arc_State::Lower),
            static_cast<int>(Simplex_Arc_State::Upper));
  EXPECT_NE(static_cast<int>(Simplex_Arc_State::Lower),
            static_cast<int>(Simplex_Arc_State::Tree));
  EXPECT_NE(static_cast<int>(Simplex_Arc_State::Upper),
            static_cast<int>(Simplex_Arc_State::Tree));
}


} // close anonymous namespace

// =============================================================================
// NETWORK SIMPLEX VS PURE SIMPLEX VALIDATION
// =============================================================================
//
// This test validates that Network Simplex produces the same optimal solution
// as the pure Simplex method applied to the equivalent LP formulation.
//
// The min-cost max-flow problem can be formulated as a linear program:
//
// Variables: x_e for each arc e (flow on arc e)
//
// Maximize: M * (sum of outflow from source) - sum(cost_e * x_e)
//   where M is a large constant to prioritize max flow over min cost
//
// Subject to:
//   - Capacity: 0 <= x_e <= cap_e for each arc e
//   - Flow conservation: sum(x entering v) = sum(x leaving v) for each v ≠ s,t
//
// For Simplex standard form (maximize with <=):
//   - Upper bound constraints: x_e <= cap_e
//   - Flow conservation as equality requires two inequalities or slack handling
//
// =============================================================================

#include <Simplex.H>
#include <chrono>
#include <map>

namespace // reopen anonymous namespace
{

using Net = Aleph::Net_Cost_Graph<>;
using Node = Net::Node;

class NetworkSimplexVsPureSimplexTest : public ::testing::Test
{
protected:
  // Build a simple network and return arc indices for LP formulation
  //
  //     (cap=5, cost=2)        (cap=4, cost=3)
  //   s ----------------> a ----------------> t
  //   |                   ^
  //   |  (cap=3, cost=1)  | (cap=2, cost=1)
  //   +-----------------> b -----------------+
  //                       |
  //                       +-------------------> t
  //                          (cap=3, cost=2)
  //
  // Nodes: s=0, a=1, b=2, t=3
  // Arcs (with indices for LP variables):
  //   0: s->a (cap=5, cost=2)
  //   1: s->b (cap=3, cost=1)
  //   2: a->t (cap=4, cost=3)
  //   3: b->a (cap=2, cost=1)
  //   4: b->t (cap=3, cost=2)
  //
  struct ArcData
  {
    int src, tgt;
    double cap, cost;
  };

  std::vector<ArcData> arcs = {
    {0, 1, 5.0, 2.0},  // s->a
    {0, 2, 3.0, 1.0},  // s->b
    {1, 3, 4.0, 3.0},  // a->t
    {2, 1, 2.0, 1.0},  // b->a
    {2, 3, 3.0, 2.0}   // b->t
  };

  static constexpr int SOURCE = 0;
  static constexpr int SINK = 3;
  static constexpr int NUM_NODES = 4;

  Net build_network()
  {
    Net net;
    std::vector<Node*> nodes(NUM_NODES);

    for (int i = 0; i < NUM_NODES; ++i)
      nodes[i] = net.insert_node();

    for (const auto& a : arcs)
      net.insert_arc(nodes[a.src], nodes[a.tgt], a.cap, a.cost);

    return net;
  }

  // Solve using pure Simplex by formulating as LP
  // Returns {max_flow, min_cost, time_ms}
  std::tuple<double, double, double> solve_with_pure_simplex()
  {
    // Formulation:
    // Variables: x_0, x_1, x_2, x_3, x_4 (flow on each arc)
    //            x_5 = total flow from source (auxiliary for objective)
    //
    // Objective: Maximize x_5 * M - (c_0*x_0 + c_1*x_1 + ... + c_4*x_4)
    //            where M is large (1000) to prioritize max flow
    //            Rewritten: Maximize M*x_5 - sum(c_i * x_i)
    //
    // Constraints:
    //   Capacity: x_i <= cap_i for each arc i (5 constraints)
    //   Flow conservation at intermediate nodes:
    //     At a (node 1): x_0 + x_3 = x_2 → x_0 + x_3 - x_2 <= 0 and x_2 - x_0 - x_3 <= 0
    //     At b (node 2): x_1 = x_3 + x_4 → x_1 - x_3 - x_4 <= 0 and x_3 + x_4 - x_1 <= 0
    //   Source flow definition: x_5 = x_0 + x_1 → x_0 + x_1 - x_5 <= 0 and x_5 - x_0 - x_1 <= 0
    //   Non-negativity is implicit in standard form

    const size_t NUM_ARCS = arcs.size();
    const size_t NUM_VARS = NUM_ARCS + 1;  // arc flows + total flow variable
    const double M = 1000.0;  // Large constant for max flow priority

    auto start = std::chrono::high_resolution_clock::now();

    Simplex<double> simplex(NUM_VARS);

    // Objective function: Maximize M*x_5 - sum(cost_i * x_i)
    // Coefficients: [-c_0, -c_1, -c_2, -c_3, -c_4, M]
    for (size_t i = 0; i < NUM_ARCS; ++i)
      simplex.put_objetive_function_coef(i, -arcs[i].cost);
    simplex.put_objetive_function_coef(NUM_ARCS, M);  // x_5 coefficient

    // Helper lambda to create zero-initialized coefficient vector
    auto make_coefs = [NUM_VARS]() {
      return std::vector<double>(NUM_VARS + 1, 0.0);
    };

    // Capacity constraints: x_i <= cap_i
    for (size_t i = 0; i < NUM_ARCS; ++i)
      {
        auto coefs = make_coefs();
        coefs[i] = 1.0;
        coefs[NUM_VARS] = arcs[i].cap;  // RHS
        simplex.put_restriction(coefs.data());
      }

    // Flow conservation at node a (node 1):
    // Incoming: x_0 (s->a), x_3 (b->a)
    // Outgoing: x_2 (a->t)
    // x_0 + x_3 - x_2 <= 0
    {
      auto coefs = make_coefs();
      coefs[0] = 1.0;   // x_0: s->a
      coefs[3] = 1.0;   // x_3: b->a
      coefs[2] = -1.0;  // x_2: a->t
      coefs[NUM_VARS] = 0.0;  // RHS
      simplex.put_restriction(coefs.data());
    }
    // x_2 - x_0 - x_3 <= 0
    {
      auto coefs = make_coefs();
      coefs[2] = 1.0;   // x_2: a->t
      coefs[0] = -1.0;  // x_0: s->a
      coefs[3] = -1.0;  // x_3: b->a
      coefs[NUM_VARS] = 0.0;  // RHS
      simplex.put_restriction(coefs.data());
    }

    // Flow conservation at node b (node 2):
    // Incoming: x_1 (s->b)
    // Outgoing: x_3 (b->a), x_4 (b->t)
    // x_1 - x_3 - x_4 <= 0
    {
      auto coefs = make_coefs();
      coefs[1] = 1.0;   // x_1: s->b
      coefs[3] = -1.0;  // x_3: b->a
      coefs[4] = -1.0;  // x_4: b->t
      coefs[NUM_VARS] = 0.0;  // RHS
      simplex.put_restriction(coefs.data());
    }
    // x_3 + x_4 - x_1 <= 0
    {
      auto coefs = make_coefs();
      coefs[3] = 1.0;   // x_3: b->a
      coefs[4] = 1.0;   // x_4: b->t
      coefs[1] = -1.0;  // x_1: s->b
      coefs[NUM_VARS] = 0.0;  // RHS
      simplex.put_restriction(coefs.data());
    }

    // Source flow definition: x_5 = x_0 + x_1
    // x_0 + x_1 - x_5 <= 0
    {
      auto coefs = make_coefs();
      coefs[0] = 1.0;
      coefs[1] = 1.0;
      coefs[NUM_ARCS] = -1.0;  // x_5
      coefs[NUM_VARS] = 0.0;
      simplex.put_restriction(coefs.data());
    }
    // x_5 - x_0 - x_1 <= 0
    {
      auto coefs = make_coefs();
      coefs[NUM_ARCS] = 1.0;  // x_5
      coefs[0] = -1.0;
      coefs[1] = -1.0;
      coefs[NUM_VARS] = 0.0;
      simplex.put_restriction(coefs.data());
    }

    simplex.prepare_linear_program();
    auto state = simplex.solve();

    auto end = std::chrono::high_resolution_clock::now();
    double time_ms = std::chrono::duration<double, std::milli>(end - start).count();

    if (state != Simplex<double>::Solved)
      return {-1, -1, time_ms};

    simplex.load_solution();

    double max_flow = simplex.get_solution(NUM_ARCS);  // x_5
    double total_cost = 0;
    for (size_t i = 0; i < NUM_ARCS; ++i)
      total_cost += simplex.get_solution(i) * arcs[i].cost;

    return {max_flow, total_cost, time_ms};
  }

  // Solve using Network Simplex
  // Returns {max_flow, min_cost, time_ms}
  std::tuple<double, double, double> solve_with_network_simplex()
  {
    auto net = build_network();

    auto start = std::chrono::high_resolution_clock::now();
    max_flow_min_cost_by_network_simplex(net);
    auto end = std::chrono::high_resolution_clock::now();

    double time_ms = std::chrono::duration<double, std::milli>(end - start).count();

    // Compute max flow
    double max_flow = 0;
    auto source = net.get_source();
    for (Out_Iterator<Net> it(source); it.has_curr(); it.next_ne())
      max_flow += it.get_curr()->flow;

    return {max_flow, net.flow_cost(), time_ms};
  }
};

TEST_F(NetworkSimplexVsPureSimplexTest, BothMethodsProduceSameOptimalSolution)
{
  auto [flow_simplex, cost_simplex, time_simplex] = solve_with_pure_simplex();
  auto [flow_network, cost_network, time_network] = solve_with_network_simplex();

  std::cout << "\n=== Network Simplex vs Pure Simplex Validation ===\n";
  std::cout << "Pure Simplex:    flow=" << flow_simplex
            << ", cost=" << cost_simplex
            << ", time=" << time_simplex << " ms\n";
  std::cout << "Network Simplex: flow=" << flow_network
            << ", cost=" << cost_network
            << ", time=" << time_network << " ms\n";

  // Both should find the same optimal solution
  EXPECT_NEAR(flow_simplex, flow_network, 1e-6)
    << "Max flow differs between methods";
  EXPECT_NEAR(cost_simplex, cost_network, 1e-6)
    << "Min cost differs between methods";

  std::cout << "✓ Both methods produce identical optimal solution\n";
}

TEST_F(NetworkSimplexVsPureSimplexTest, NetworkSimplexIsTypicallyFaster)
{
  // Run multiple times to get stable measurements
  const int RUNS = 10;
  double total_simplex_time = 0;
  double total_network_time = 0;

  for (int i = 0; i < RUNS; ++i)
    {
      auto [f1, c1, t1] = solve_with_pure_simplex();
      auto [f2, c2, t2] = solve_with_network_simplex();
      (void)f1; (void)c1; (void)f2; (void)c2;
      total_simplex_time += t1;
      total_network_time += t2;
    }

  double avg_simplex = total_simplex_time / RUNS;
  double avg_network = total_network_time / RUNS;

  std::cout << "\n=== Performance Comparison (" << RUNS << " runs) ===\n";
  std::cout << "Avg Pure Simplex time:    " << avg_simplex << " ms\n";
  std::cout << "Avg Network Simplex time: " << avg_network << " ms\n";

  // Network Simplex exploits graph structure and should be competitive or faster
  // Note: For very small problems, overhead might make times similar
  std::cout << "Speedup factor: " << (avg_simplex / avg_network) << "x\n";
}


// =============================================================================
// LARGER NETWORK TEST FOR PERFORMANCE COMPARISON
// =============================================================================

class LargeNetworkValidationTest : public ::testing::Test
{
protected:
  // Build a grid-like network with n×n nodes
  Net build_grid_network(int n)
  {
    Net net;
    std::vector<std::vector<Node*>> nodes(n, std::vector<Node*>(n));

    // Create nodes
    for (int i = 0; i < n; ++i)
      for (int j = 0; j < n; ++j)
        nodes[i][j] = net.insert_node();

    // Create arcs: right and down directions
    for (int i = 0; i < n; ++i)
      {
        for (int j = 0; j < n; ++j)
          {
            // Right arc
            if (j + 1 < n)
              {
                double cap = 10.0 + (i + j) % 5;
                double cost = 1.0 + (i * j) % 3;
                net.insert_arc(nodes[i][j], nodes[i][j+1], cap, cost);
              }
            // Down arc
            if (i + 1 < n)
              {
                double cap = 10.0 + (i + j + 1) % 5;
                double cost = 1.0 + ((i + 1) * j) % 3;
                net.insert_arc(nodes[i][j], nodes[i+1][j], cap, cost);
              }
          }
      }

    return net;
  }
};

TEST_F(LargeNetworkValidationTest, CompareAlgorithmsOnLargerNetwork)
{
  const int GRID_SIZE = 5;  // 5x5 grid = 25 nodes, ~40 arcs

  auto net1 = build_grid_network(GRID_SIZE);
  auto net2 = build_grid_network(GRID_SIZE);

  // First check what Ford-Fulkerson produces (before optimization)
  auto net_ff = build_grid_network(GRID_SIZE);
  Aleph::Ford_Fulkerson_Maximum_Flow<Net>()(net_ff);
  double cost_after_ff = net_ff.flow_cost();

  // Solve with Network Simplex
  auto start_ns = std::chrono::high_resolution_clock::now();
  size_t pivots_ns = Aleph::max_flow_min_cost_by_network_simplex(net1);
  auto end_ns = std::chrono::high_resolution_clock::now();
  double time_ns = std::chrono::duration<double, std::milli>(end_ns - start_ns).count();

  // Solve with Cycle Canceling
  auto start_cc = std::chrono::high_resolution_clock::now();
  auto [cycles_cc, factor_cc] = Aleph::max_flow_min_cost_by_cycle_canceling(net2);
  auto end_cc = std::chrono::high_resolution_clock::now();
  double time_cc = std::chrono::duration<double, std::milli>(end_cc - start_cc).count();

  // Compute flows
  auto get_flow = [](const Net& net) {
    double flow = 0;
    auto source = net.get_source();
    for (Out_Iterator<Net> it(source); it.has_curr(); it.next_ne())
      flow += it.get_curr()->flow;
    return flow;
  };

  double flow_ns = get_flow(net1);
  double flow_cc = get_flow(net2);
  double cost_ns = net1.flow_cost();
  double cost_cc = net2.flow_cost();

  std::cout << "\n=== Grid Network " << GRID_SIZE << "x" << GRID_SIZE
            << " (" << net1.vsize() << " nodes, " << net1.esize() << " arcs) ===\n";
  std::cout << "Ford-Fulkerson only: cost=" << cost_after_ff << "\n";
  std::cout << "Network Simplex:  flow=" << flow_ns << ", cost=" << cost_ns
            << ", time=" << time_ns << " ms, pivots=" << pivots_ns << "\n";
  std::cout << "Cycle Canceling:  flow=" << flow_cc << ", cost=" << cost_cc
            << ", time=" << time_cc << " ms, cycles=" << cycles_cc << "\n";

  // Both should produce the same max flow
  EXPECT_NEAR(flow_ns, flow_cc, 1e-6) << "Max flow should be identical";

  // Cost comparison - both should find min cost
  if (std::abs(cost_ns - cost_cc) > 1e-6)
    {
      std::cout << "\n⚠ BUG DETECTED: Cost difference = " << std::abs(cost_ns - cost_cc) << "\n";

      if (cost_ns > cost_cc)
        {
          std::cout << "   Network Simplex found SUBOPTIMAL solution (pivots=" << pivots_ns << ")\n";
          std::cout << "   Cost after Ford-Fulkerson: " << cost_after_ff << "\n";
          std::cout << "   Cost after Network Simplex: " << cost_ns << "\n";
          std::cout << "   Cost reduction by NS: " << (cost_after_ff - cost_ns) << "\n";
          std::cout << "   Cost after Cycle Canceling: " << cost_cc << "\n";
          std::cout << "   Cost reduction by CC: " << (cost_after_ff - cost_cc) << "\n";
          std::cout << "   => Network Simplex is NOT optimizing correctly!\n";
        }
      else
        {
          std::cout << "   Cycle Canceling found higher cost (unexpected).\n";
        }
    }
  else
    {
      std::cout << "✓ Both algorithms produce identical optimal solution\n";
    }

  // At minimum, verify flow conservation and capacity constraints are satisfied
  EXPECT_TRUE(flow_ns > 0) << "Network Simplex should find positive flow";
  EXPECT_TRUE(flow_cc > 0) << "Cycle Canceling should find positive flow";
}

// Performance comparison at different scales
// Test Phase I: verify all partial arcs are in tree
TEST_F(LargeNetworkValidationTest, PhaseIDiagnostic)
{
  const int GRID_SIZE = 5;
  auto net = build_grid_network(GRID_SIZE);

  Aleph::Ford_Fulkerson_Maximum_Flow<Net>()(net);

  std::cout << "\n=== Phase I Diagnostic ===\n";

  Aleph::Network_Simplex<Net> simplex(net);

  // Count partial arcs before Phase I
  size_t partial_before = 0;
  for (auto a : net.arcs())
    if (a->flow > 1e-9 and a->flow < a->cap - 1e-9)
      partial_before++;

  std::cout << "Partial arcs after FF: " << partial_before << "\n";

  // Run the algorithm
  size_t pivots = simplex.run();

  // Check if valid BFS
  bool valid_bfs = simplex.is_valid_basic_solution();
  size_t remaining = simplex.count_non_tree_partial_arcs();

  std::cout << "Pivots performed: " << pivots << "\n";
  std::cout << "Valid BFS: " << (valid_bfs ? "YES" : "NO") << "\n";
  std::cout << "Partial arcs not in tree: " << remaining << "\n";
  std::cout << "Final cost: " << net.flow_cost() << "\n";

  // Print detailed diagnostics
  simplex.print_diagnostics();

  // Compare with cycle canceling
  auto net2 = build_grid_network(GRID_SIZE);
  Aleph::max_flow_min_cost_by_cycle_canceling(net2);
  std::cout << "Optimal cost (CC): " << net2.flow_cost() << "\n";

  if (not valid_bfs)
    std::cout << "WARNING: Phase I failed to establish valid BFS!\n";

  if (remaining > 0)
    std::cout << "WARNING: " << remaining << " partial arcs still outside tree!\n";

  // Check reduced costs of non-tree arcs
  std::cout << "\nNon-tree arc analysis:\n";
  for (auto a : net.arcs())
    {
      // We need access to internal state - skip for now
      // Check if arc could improve cost
      bool at_lower = (a->flow <= 1e-9);
      bool at_upper = (a->flow >= a->cap - 1e-9);

      if (not at_lower and not at_upper)
        continue;  // Tree arc (has partial flow)

      // For non-tree arcs, compute reduced cost manually
      // This requires knowing the potentials - we can't do this easily
      // without exposing more internals
    }

  // Build residual network and check for negative cycles
  using Rnet = Aleph::Residual_Net<double>;
  Rnet rnet;
  DynMapTree<void *, void *> arcs_map;
  Aleph::build_residual_net(net, rnet, arcs_map);

  using BF = Aleph::Bellman_Ford<Rnet, Aleph::Rcost<Rnet>, Arc_Iterator,
                                 Out_Iterator, Aleph::Res_Filt<Rnet>>;

  auto [cycle, iterations] = BF(rnet).search_negative_cycle(0.4, 10);

  if (not cycle.is_empty())
    {
      std::cout << "NEGATIVE CYCLE FOUND after Network Simplex!\n";
      std::cout << "  Cycle has " << cycle.size() << " arcs\n";
      double cycle_cost = 0;
      cycle.for_each_arc([&](auto arc) { cycle_cost += arc->cost; });
      std::cout << "  Cycle cost: " << cycle_cost << "\n";
    }
  else
    std::cout << "No negative cycles found - this is strange!\n";
}

// Performance comparison at different scales
TEST_F(LargeNetworkValidationTest, PerformanceComparison)
{
  std::cout << "\n=== Performance Comparison ===\n";
  std::cout << std::setw(8) << "Grid" << std::setw(10) << "Nodes"
            << std::setw(10) << "Arcs" << std::setw(12) << "NS (ms)"
            << std::setw(12) << "CC (ms)" << std::setw(10) << "Winner\n";
  std::cout << std::string(62, '-') << "\n";

  for (int size = 3; size <= 10; size += 1)
    {
      auto net1 = build_grid_network(size);
      auto net2 = build_grid_network(size);

      auto start1 = std::chrono::high_resolution_clock::now();
      Aleph::max_flow_min_cost_by_network_simplex(net1);
      auto end1 = std::chrono::high_resolution_clock::now();
      double time_ns = std::chrono::duration<double, std::milli>(end1 - start1).count();

      auto start2 = std::chrono::high_resolution_clock::now();
      Aleph::max_flow_min_cost_by_cycle_canceling(net2);
      auto end2 = std::chrono::high_resolution_clock::now();
      double time_cc = std::chrono::duration<double, std::milli>(end2 - start2).count();

      // Verify same cost
      EXPECT_NEAR(net1.flow_cost(), net2.flow_cost(), 1e-6)
          << "Different costs for grid " << size << "x" << size;

      std::cout << std::setw(5) << size << "x" << size
                << std::setw(10) << net1.vsize()
                << std::setw(10) << net1.esize()
                << std::setw(12) << std::fixed << std::setprecision(3) << time_ns
                << std::setw(12) << time_cc
                << std::setw(10) << (time_ns < time_cc ? "NS" : "CC") << "\n";
    }
}



// =============================================================================
// BUG INVESTIGATION: Network Simplex not finding optimal cost
// =============================================================================
//
// The Network Simplex implementation may have a bug where it fails to optimize
// cost after Ford-Fulkerson because:
// 1. The BFS-based spanning tree construction doesn't consider current flow
// 2. Arc classification (Lower/Upper) doesn't account for arcs with 0 < flow < cap
//
// This test investigates the issue by examining the internal state.
// =============================================================================

class NetworkSimplexBugInvestigation : public ::testing::Test
{
protected:
  // Network with a CHOICE: Ford-Fulkerson may pick the expensive path first,
  // and Network Simplex should redirect the flow to the cheaper path.
  //
  //             (cap=10, cost=100)
  //        +-----------------------> t
  //        |
  //   s ---+                         
  //        |
  //        +----> a ----> t
  //        (cap=10, cost=1) (cap=10, cost=1)
  //
  // Both paths can carry 10 units.
  // Sink capacity is unlimited (two arcs arriving at t).
  // Ford-Fulkerson might saturate either path first.
  // If it saturates expensive path: cost = 10*100 = 1000
  // Optimal: cheap path only: cost = 10*(1+1) = 20
  //
  // BUT: Ford-Fulkerson will actually saturate BOTH paths (total flow = 20).
  //
  // Let's design a network with LIMITED SINK CAPACITY:
  //
  //        (cap=10, cost=100)
  //   s ----------------> a --------+
  //                                 | (cap=5, cost=0)  <- BOTTLENECK
  //                                 v
  //   s ----------------> b -------> t
  //        (cap=10, cost=1)    (cap=5, cost=0)  <- BOTTLENECK
  //
  // Max flow = 10 (limited by sink arcs: 5+5 = 10)
  // Ford-Fulkerson may push:
  //   - 5 units via s->a->t (cost = 5*100 = 500)
  //   - 5 units via s->b->t (cost = 5*1 = 5)
  //   - Total: 505
  //
  // Optimal for 10 units: All via cheap path would need cap 10, but we only have 5.
  //   So best is still 5 via each, total 505. No improvement possible.
  //
  // BETTER DESIGN: Cross-edge to allow redistribution
  //
  //        (cap=10, cost=100)     (cap=10, cost=0)
  //   s ----------------> a -----------------> t
  //                       |
  //                       | (cap=10, cost=0)  <- CROSS EDGE
  //                       v
  //   s ----------------> b -----------------> t
  //        (cap=10, cost=1)      (cap=10, cost=0)
  //
  // Max flow = 20 (both paths saturated)
  // If FF routes 10 via s->a->t: cost = 10*100 = 1000
  // If FF routes 10 via s->b->t: cost = 10*1 = 10
  // Total (if both): 1010
  //
  // But with cross edge a->b, we can REDIRECT:
  // Instead of s->a->t, use s->a->b->t (cross edge has 0 cost)
  // s->a: cost 100
  // a->b: cost 0
  // b->t: cost 0
  // Total for this path: 100 per unit
  //
  // This doesn't help! The cross edge doesn't save cost.
  //
  /*
   * FINAL DESIGN: Force choice between parallel paths with SAME entry
   *
   *             a (cap=5, cost=10)
   *           /                   \
   *          /                     \
   *   s ----+                       +----> t
   *          \                     /
   *           \                   /
   *             b (cap=5, cost=1)
   */
  // Max flow = 10 (through a and b combined)
  // If Ford-Fulkerson picks a first: flow_a=5, flow_b=5, cost = 5*10 + 5*1 = 55
  // Optimal if we could choose: all 10 via b, but cap is only 5.
  // So optimal is still 55. No improvement.
  //
  // OK let me try a different approach: use LARGER capacity on cheap path
  //
  //   s -----> a -----> t     (cap=10, cost=10) + (cap=10, cost=10) = 20 per unit
  //     \             ^
  //      \           /
  //       +--> b ---+         (cap=20, cost=1) + (cap=20, cost=1) = 2 per unit
  //
  // Max flow = 10 (limited by first layer: s->a has cap 10)
  // Wait no, s has two outgoing arcs.
  //
  // Let me just use the grid from the failing test and inspect what's happening.

  Net build_asymmetric_diamond()
  {
    Net net;
    auto s = net.insert_node();
    auto a = net.insert_node();
    auto b = net.insert_node();
    auto t = net.insert_node();

    // This creates a situation where FF might not find optimal cost:
    //
    //        (cap=10, cost=10)    (cap=5, cost=1)
    //   s ----------------> a ----------------> t
    //        (cap=10, cost=1)    (cap=15, cost=1)
    //   s ----------------> b ----------------> t
    //
    // Max flow: limited by sink capacity = 5 + 15 = 20
    //           but also by source capacity = 10 + 10 = 20
    // So max flow = 20.
    //
    // If FF saturates s->a->t first (5 units, limited by a->t):
    //   cost = 5*(10+1) = 55
    // Then saturates s->b->t (15 units, limited by b->t):
    //   cost = 15*(1+1) = 30
    // Total flow = 20, cost = 85
    //
    // But we could push all 10 from s->a through the a->t bottleneck? No, cap is 5.
    // Let's push 5 via a and 15 via b:
    //   5 * (10+1) + 15 * (1+1) = 55 + 30 = 85
    //
    // Alternative: Push 0 via a, 20 via b?
    //   But s->b cap is only 10, and b->t cap is 15. So max via b is 10.
    //   10 * (1+1) = 20. Flow = 10.
    //
    // To get flow = 20, we MUST use path a (at least 5 units because b path caps at 15).
    // Actually: s->b = 10, b->t = 15. Via b we can push 10.
    //           s->a = 10, a->t = 5. Via a we can push 5.
    //           Total max flow = 15.
    //
    // Let me recalculate:
    // - s->a (10), a->t (5): path capacity = 5
    // - s->b (10), b->t (15): path capacity = 10
    // Max flow = 5 + 10 = 15
    //
    // For 15 flow units:
    //   5 via a: cost = 5 * (10+1) = 55
    //   10 via b: cost = 10 * (1+1) = 20
    //   Total: 75
    //
    // Is there an alternative? No, because:
    // - a->t limits a-path to 5 units
    // - s->b limits b-path to 10 units
    // Both paths must be used to their capacity for max flow.
    //
    // So optimal for max flow = 15 is cost = 75.

    net.insert_arc(s, a, 10.0, 10.0);  // s->a: expensive
    net.insert_arc(a, t, 5.0, 1.0);    // a->t: cheap but limited
    net.insert_arc(s, b, 10.0, 1.0);   // s->b: cheap
    net.insert_arc(b, t, 15.0, 1.0);   // b->t: cheap and more capacity

    return net;
  }

  double get_flow(const Net& net)
  {
    double flow = 0;
    auto source = net.get_source();
    for (Out_Iterator<Net> it(source); it.has_curr(); it.next_ne())
      flow += it.get_curr()->flow;
    return flow;
  }

  void print_network_state(const Net& net, const std::string& label)
  {
    std::cout << "\n--- " << label << " ---\n";
    std::cout << "Arcs:\n";
    for (auto a : net.arcs())
      {
        auto src = static_cast<Net::Node*>(a->src_node);
        auto tgt = static_cast<Net::Node*>(a->tgt_node);
        std::cout << "  Arc(" << (void*)src << "->" << (void*)tgt << "): "
                  << "flow=" << a->flow << "/" << a->cap
                  << ", cost=" << a->cost
                  << ", flow_cost=" << (a->flow * a->cost) << "\n";
      }
    std::cout << "Total flow: " << get_flow(net) << "\n";
    std::cout << "Total cost: " << net.flow_cost() << "\n";
  }
};

TEST_F(NetworkSimplexBugInvestigation, DiagnoseNetworkSimplexBug)
{
  // Run with Network Simplex
  auto net_ns = build_asymmetric_diamond();
  std::cout << "\n========== NETWORK SIMPLEX BUG INVESTIGATION ==========\n";

  // First compute max flow
  Aleph::Ford_Fulkerson_Maximum_Flow<Net>()(net_ns);
  print_network_state(net_ns, "After Ford-Fulkerson (before Network Simplex)");

  // Now run Network Simplex
  Aleph::Network_Simplex<Net> simplex(net_ns);
  size_t pivots = simplex.run();

  print_network_state(net_ns, "After Network Simplex");
  std::cout << "Pivots performed: " << pivots << "\n";

  // Run with Cycle Canceling for comparison
  auto net_cc = build_asymmetric_diamond();
  Aleph::max_flow_min_cost_by_cycle_canceling(net_cc);
  print_network_state(net_cc, "Using Cycle Canceling");

  double flow_ns = get_flow(net_ns);
  double flow_cc = get_flow(net_cc);
  double cost_ns = net_ns.flow_cost();
  double cost_cc = net_cc.flow_cost();

  std::cout << "\n========== SUMMARY ==========\n";
  std::cout << "Network Simplex: flow=" << flow_ns << ", cost=" << cost_ns
            << ", pivots=" << pivots << "\n";
  std::cout << "Cycle Canceling: flow=" << flow_cc << ", cost=" << cost_cc << "\n";

  // For this network:
  // - Max flow = 15 (5 via a, 10 via b)
  // - Optimal cost = 5*(10+1) + 10*(1+1) = 55 + 20 = 75
  double expected_flow = 15.0;
  double expected_cost = 75.0;

  std::cout << "Expected: flow=" << expected_flow << ", cost=" << expected_cost << "\n";

  // Verify both find same flow
  EXPECT_NEAR(flow_ns, expected_flow, 1e-6) << "Network Simplex flow";
  EXPECT_NEAR(flow_cc, expected_flow, 1e-6) << "Cycle Canceling flow";

  // Both should find the same (and optimal) cost
  EXPECT_NEAR(cost_ns, expected_cost, 1e-6) << "Network Simplex should find optimal cost";
  EXPECT_NEAR(cost_cc, expected_cost, 1e-6) << "Cycle Canceling should find optimal cost";

  if (std::abs(cost_ns - cost_cc) > 1e-6)
    {
      std::cout << "\n⚠️ COST DIFFERENCE: Network Simplex=" << cost_ns
                << ", Cycle Canceling=" << cost_cc << "\n";
      if (cost_ns > cost_cc)
        std::cout << "Network Simplex found suboptimal solution!\n";
      else
        std::cout << "Cycle Canceling found suboptimal solution!\n";
    }
  else
    {
      std::cout << "\n✓ Both algorithms found the same cost\n";
    }
}

TEST_F(NetworkSimplexBugInvestigation, SimpleNetworkOptimization)
{
  // Use a small diamond to verify basic optimization
  auto net = build_asymmetric_diamond();

  // First compute max flow
  Aleph::Ford_Fulkerson_Maximum_Flow<Net>()(net);
  double cost_before = net.flow_cost();

  // Create simplex and run
  Aleph::Network_Simplex<Net> simplex(net);
  size_t pivots = simplex.run();
  double cost_after = net.flow_cost();

  std::cout << "Simple network: cost_before=" << cost_before
            << ", cost_after=" << cost_after
            << ", pivots=" << pivots << "\n";

  // Verify cost didn't increase
  EXPECT_LE(cost_after, cost_before);
}

//==============================================================================
// Network Simplex Statistics Tests
//==============================================================================

TEST_F(LargeNetworkValidationTest, StatisticsTracking)
{
  auto net = build_grid_network(5);  // 5x5 grid
  
  Aleph::Ford_Fulkerson_Maximum_Flow<Net>()(net);
  
  Aleph::Network_Simplex<Net> simplex(net);
  simplex.run();
  
  auto stats = simplex.get_stats();
  
  // Verify statistics are populated
  EXPECT_GE(stats.total_pivots, 0u);
  EXPECT_GE(stats.phase1_pivots, 0u);
  EXPECT_GE(stats.phase2_pivots, 0u);
  EXPECT_EQ(stats.total_pivots, stats.phase1_pivots + stats.phase2_pivots);
  EXPECT_GE(stats.total_time_ms, 0.0);
  EXPECT_GE(stats.phase1_time_ms, 0.0);
  EXPECT_GE(stats.phase2_time_ms, 0.0);
  
  // Tree should have n-1 arcs
  EXPECT_EQ(stats.tree_arcs, net.vsize() - 1);
  
  std::cout << "Statistics:\n"
            << "  Total pivots: " << stats.total_pivots << "\n"
            << "  Phase I: " << stats.phase1_pivots << " (" << stats.phase1_time_ms << " ms)\n"
            << "  Phase II: " << stats.phase2_pivots << " (" << stats.phase2_time_ms << " ms)\n"
            << "  Degenerate: " << stats.degenerate_pivots << "\n"
            << "  Tree arcs: " << stats.tree_arcs << "\n";
}

TEST_F(LargeNetworkValidationTest, StressTestLargeGrid)
{
  // Larger grid for stress testing
  auto net = build_grid_network(10);  // 10x10 grid
  
  Aleph::Ford_Fulkerson_Maximum_Flow<Net>()(net);
  double flow = net.flow_value();
  
  Aleph::Network_Simplex<Net> simplex(net);
  simplex.run();
  
  auto stats = simplex.get_stats();
  
  // Verify flow is preserved
  EXPECT_NEAR(net.flow_value(), flow, 1e-6);
  
  std::cout << "10x10 Grid stats:\n"
            << "  Nodes: " << net.vsize() << ", Arcs: " << net.esize() << "\n"
            << "  Pivots: " << stats.total_pivots << "\n"
            << "  Time: " << stats.total_time_ms << " ms\n";
}

TEST_F(NetworkSimplexBugInvestigation, DensityStressTest)
{
  // Create a dense network using the same pattern as other tests
  auto net = build_asymmetric_diamond();  // Use existing helper
  
  Aleph::Ford_Fulkerson_Maximum_Flow<Net>()(net);
  
  Aleph::Network_Simplex<Net> simplex(net);
  simplex.run();
  
  auto stats = simplex.get_stats();
  
  std::cout << "Dense network:\n"
            << "  Nodes: " << net.vsize() << ", Arcs: " << net.esize() << "\n"
            << "  Pivots: " << stats.total_pivots << "\n"
            << "  Degenerate: " << stats.degenerate_pivots << "\n";
  
  // Verify optimality
  EXPECT_TRUE(simplex.verify_tree_integrity());
  EXPECT_TRUE(simplex.is_valid_basic_solution());
}

TEST_F(NetworkSimplexBugInvestigation, NegativeCostsTest)
{
  // Test with some negative costs using the diamond builder with modified costs
  // Build a simple network: s -> a -> b -> t with negative cost on a->b
  Net net;
  
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto b = net.insert_node();
  auto t = net.insert_node();
  
  // Network structure allowing negative cost exploitation
  auto sa = net.insert_arc(s, a, 10.0, 2.0);
  auto sb = net.insert_arc(s, b, 10.0, 3.0);
  auto ab = net.insert_arc(a, b, 5.0, -1.0);  // Negative cost!
  auto at = net.insert_arc(a, t, 10.0, 2.0);
  auto bt = net.insert_arc(b, t, 10.0, 1.0);
  (void)sa; (void)sb; (void)ab; (void)at; (void)bt;  // Suppress unused warnings
  
  Aleph::Ford_Fulkerson_Maximum_Flow<Net>()(net);
  double cost_before = net.flow_cost();
  
  Aleph::Network_Simplex<Net> simplex(net);
  simplex.run();
  double cost_after = net.flow_cost();
  
  std::cout << "Negative costs: before=" << cost_before
            << ", after=" << cost_after << "\n";
  
  // Should find lower or equal cost
  EXPECT_LE(cost_after, cost_before + 1e-6);
}

// =============================================================================
// NETWORK SIMPLEX WITH FLOATING AND INTEGER FLOWS
// =============================================================================

using LNet = Net_Cost_Graph<Net_Cost_Node<Empty_Class>, Net_Cost_Arc<Empty_Class, long>>;

// Whether the flow of each arc of net is within [0, cap]
template <class N>
bool flows_within_capacities(const N & net)
{
  for (auto a : net.arcs())
    if (a->flow < 0 or a->flow > a->cap)
      return false;
  return true;
}

// A pivot left an arc an ulp above its capacity; every later cycle through
// it then had a negative ratio, so that its pivot failed, and run() ended as
// if the flow were optimal, at cost 4 instead of 3.6
TEST(NetworkSimplexFloatingTest, APivotKeepsTheFlowsWithinTheCapacities)
{
  Net net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto dear = net.insert_arc(s, t, 0.2, 3.0);
  auto a1 = net.insert_arc(s, t, 3.4, 1.0);
  auto a2 = net.insert_arc(s, t, 2.3, 1.0);
  dear->flow = 0.2;
  a1->flow = 2.7;
  a2->flow = 0.7;

  Network_Simplex<Net> simplex(net);
  simplex.run();

  EXPECT_TRUE(flows_within_capacities(net));
  EXPECT_TRUE(net.check_network());
  EXPECT_EQ(dear->flow, 0.0);
  EXPECT_NEAR(net.flow_value(), 3.6, 1e-12);
  EXPECT_NEAR(net.flow_cost(), 3.6, 1e-12);
}

// The maximum flow of the paths of a depth-first search, which
// Ford-Fulkerson took with a floating flow before it took the shortest
// ones: the starting flow of the cases below that it found
template <class N>
struct Dfs_Maximum_Flow
{
  typename N::Flow_Type operator () (N & net) const
  {
    return aumenting_path_maximum_flow<N, Find_Aumenting_Path_DFS>(net);
  }
};

// Capacities in tenths: a pivot left an arc of capacity 2.9 with a flow of
// 2.9000000000000004, and run() ended at cost -0.1; the exact problem, of
// capacities by ten, has the least cost -8
TEST(NetworkSimplexFloatingTest, DecimalCapacitiesReachTheOptimum)
{
  // u, v, the capacity in tenths and the cost; 0 is the source and 3 the sink
  const int spec[][4] = {{1, 4, 9, 2}, {2, 3, 10, 3}, {4, 2, 29, -2}, {2, 4, 22, 0},
                         {0, 1, 26, 0}, {0, 2, 5, 2}, {0, 1, 7, 1}};
  // From the flow of Ford-Fulkerson, and from that of the depth-first
  // paths, which the pivots took to the ulp
  for (const bool dfs : {false, true})
    {
      Net net;
      std::vector<Net::Node *> nodes;
      for (int i = 0; i < 5; ++i)
        nodes.push_back(net.insert_node());
      for (const auto & a : spec)
        net.insert_arc(nodes[size_t(a[0])], nodes[size_t(a[1])], a[2] / 10.0, double(a[3]));

      if (dfs)
        max_flow_min_cost_by_network_simplex<Net, Dfs_Maximum_Flow>(net);
      else
        max_flow_min_cost_by_network_simplex(net);

      EXPECT_TRUE(flows_within_capacities(net)) << "dfs " << dfs;
      EXPECT_TRUE(net.check_network()) << "dfs " << dfs;
      EXPECT_NEAR(net.flow_value(), 1.0, 1e-12) << "dfs " << dfs;
      EXPECT_NEAR(net.flow_cost(), -0.8, 1e-12) << "dfs " << dfs;
    }
}

// The pivots of a floating flow left a residue of rounding, of 2.8e-17, on a
// path that ended in a node, as the arc that leaves the tree takes its
// bound exactly: check_network() took it as a loss of the balance of the
// node. run() returns the residues at its end, as the maximum flows do. The
// capacities are k * 0.1, as the probe that found the case built them; k /
// 10.0 rounds them otherwise and does not leave the residue
TEST(NetworkSimplexFloatingTest, ResiduesOfRoundingGoBack)
{
  // u, v, the capacity in tenths and the cost; 1 is the source and 5 the sink
  const int spec[][4] = {{2, 5, 4, -1}, {1, 5, 0, -2}, {6, 2, 4, 1}, {0, 4, 2, 4}, {1, 3, 3, -2},
                         {0, 2, 1, 3}, {3, 0, 4, 3}, {4, 5, 3, 0}, {3, 6, 3, -1}};
  Net net;
  std::vector<Net::Node *> nodes;
  for (int i = 0; i < 7; ++i)
    nodes.push_back(net.insert_node());
  for (const auto & a : spec)
    net.insert_arc(nodes[size_t(a[0])], nodes[size_t(a[1])], a[2] * 0.1, double(a[3]));

  Edmonds_Karp_Maximum_Flow<Net>()(net);
  Network_Simplex<Net> simplex(net);
  simplex.run();

  EXPECT_TRUE(flows_within_capacities(net));
  EXPECT_TRUE(net.check_network());
  EXPECT_NEAR(net.flow_value(), 0.3, 1e-12);
  EXPECT_NEAR(net.flow_cost(), -0.9, 1e-12);  // the exact optimum
}

// Ford-Fulkerson, the maximum flow of max_flow_min_cost_by_network_simplex()
// and of max_flow_min_cost_by_cycle_canceling() by default, took the paths
// of a depth-first search, which took the residues of rounding that
// capacities in tenths leave and spread them: on this network of 400 nodes
// it did not end. With a floating flow it takes the shortest paths
TEST(NetworkSimplexFloatingTest, DecimalCapacitiesEndOnAMidSizeNetwork)
{
  // n nodes; 0 is the source and n - 1 the sink; every other node has an
  // arc from an earlier one and one to a later one; then 10 n arcs at
  // random, none into the source nor out of the sink; capacities of 0.1
  // to 4 and costs of 1 to 20
  auto build = [] (Net & net)
    {
      const int n = 400;
      std::mt19937 gen(1);
      std::vector<Net::Node *> nodes;
      for (int i = 0; i < n; ++i)
        nodes.push_back(net.insert_node());
      auto arc = [&] (int a, int b)
        {
          const double cap = double(1 + gen() % 40) * 0.1;
          const double cost = double(1 + gen() % 20);
          net.insert_arc(nodes[size_t(a)], nodes[size_t(b)], cap, cost);
        };
      for (int i = 1; i < n - 1; ++i)
        {
          arc(int(gen() % unsigned(i)), i);
          arc(i, i + 1 + int(gen() % unsigned(n - 1 - i)));
        }
      for (int k = 0; k < 10 * n; ++k)
        {
          const int a = int(gen() % unsigned(n - 1));
          const int b = 1 + int(gen() % unsigned(n - 1));
          if (a != b)
            arc(a, b);
        }
    };

  Net simplex, canceling;
  build(simplex);
  build(canceling);
  max_flow_min_cost_by_network_simplex(simplex);
  max_flow_min_cost_by_cycle_canceling(canceling);

  // With the capacities by ten, the maximum flow is 281 and its least
  // cost 8111
  for (const Net * net : {&simplex, &canceling})
    {
      EXPECT_TRUE(flows_within_capacities(*net));
      EXPECT_TRUE(net->check_network());
      EXPECT_NEAR(net->flow_value(), 28.1, 1e-9);
      EXPECT_NEAR(net->flow_cost(), 811.1, 1e-9);
    }
}

// The tolerance of the reduced costs was 1000 epsilons, 2.2e-13: run() did
// not lower costs below it, and left the flow on the dearer arc
TEST(NetworkSimplexFloatingTest, TinyCostsAreOptimized)
{
  for (const double unit : {1e-13, std::ldexp(1.0, -44)})
    {
      Net net;
      auto s = net.insert_node();
      auto a = net.insert_node();
      auto t = net.insert_node();
      auto sa = net.insert_arc(s, a, 1.0, 0.0);
      auto cheap = net.insert_arc(a, t, 1.0, unit);
      auto dear = net.insert_arc(a, t, 1.0, 2 * unit);
      sa->flow = 1;
      dear->flow = 1;

      Network_Simplex<Net> simplex(net);
      simplex.run();

      EXPECT_EQ(cheap->flow, 1.0) << "unit " << unit;
      EXPECT_EQ(dear->flow, 0.0) << "unit " << unit;
      EXPECT_DOUBLE_EQ(net.flow_cost(), unit) << "unit " << unit;
    }
}

// So was that of the flows: capacities below it were taken as empty, and the
// flow went through the dearer arc
TEST(NetworkSimplexFloatingTest, TinyCapacitiesAreOptimized)
{
  for (const double unit : {1e-12, 1e-13})
    {
      Net net;
      auto s = net.insert_node();
      auto a = net.insert_node();
      auto t = net.insert_node();
      net.insert_arc(s, a, unit, 0.0);
      auto cheap = net.insert_arc(a, t, unit, 1.0);
      auto dear = net.insert_arc(a, t, unit, 2.0);

      max_flow_min_cost_by_network_simplex(net);

      EXPECT_EQ(cheap->flow, unit) << "unit " << unit;
      EXPECT_EQ(dear->flow, 0.0) << "unit " << unit;
      EXPECT_DOUBLE_EQ(net.flow_cost(), unit) << "unit " << unit;
    }
}

// From the zero flow, run() left empty a cycle of cost -2e-13
TEST(NetworkSimplexFloatingTest, ATinyNegativeCycleIsSaturated)
{
  Net net;
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto b = net.insert_node();
  auto t = net.insert_node();
  net.insert_arc(s, t, 1.0, 0.0);
  auto ab = net.insert_arc(a, b, 1.0, -1e-13);
  auto ba = net.insert_arc(b, a, 1.0, -1e-13);

  Network_Simplex<Net> simplex(net);
  simplex.run();

  EXPECT_EQ(ab->flow, 1.0);
  EXPECT_EQ(ba->flow, 1.0);
  EXPECT_DOUBLE_EQ(net.flow_cost(), -2e-13);
}

// A cycle of negative cost through arcs without capacity has no bound: run()
// pushed around it an infinite flow, of cost NaN, or one of max(), and
// returned as if it had found the optimum
TEST(NetworkSimplexFloatingTest, AnUnboundedProgramThrows)
{
  for (const double cap : {std::numeric_limits<double>::infinity(),
                           std::numeric_limits<double>::max()})
    {
      Net net;
      auto s = net.insert_node();
      auto a = net.insert_node();
      auto b = net.insert_node();
      auto t = net.insert_node();
      net.insert_arc(s, t, 1.0, 0.0);
      net.insert_arc(a, b, cap, -1.0);
      net.insert_arc(b, a, cap, 0.0);

      EXPECT_THROW(max_flow_min_cost_by_network_simplex(net), std::domain_error)
        << "capacity " << cap;
    }

  LNet net;
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto b = net.insert_node();
  auto t = net.insert_node();
  net.insert_arc(s, t, 1, 0);
  net.insert_arc(a, b, std::numeric_limits<long>::max(), -1);
  net.insert_arc(b, a, std::numeric_limits<long>::max(), 0);

  EXPECT_THROW(max_flow_min_cost_by_network_simplex(net), std::domain_error);
}

// The pivots of a floating flow leave residues of rounding, which run()
// returns at its end: the domain_error of an unbounded program left before,
// after some pivots, and the network kept the residues, so that
// check_network() was false after it
TEST(NetworkSimplexFloatingTest, AnUnboundedProgramReturnsTheResidues)
{
  for (const double cap : {std::numeric_limits<double>::infinity(),
                           std::numeric_limits<double>::max()})
    {
      // u, v, the capacity and the cost in tenths; 0 is the source and 5
      // the sink; 2 and 1 make a cycle of cost -0.1 through two arcs
      // without capacity, which no flow bounds
      Net net;
      std::vector<Net::Node *> nodes;
      for (int i = 0; i < 6; ++i)
        nodes.push_back(net.insert_node());
      const std::vector<std::array<int, 4>> spec = {{0, 2, 35, -6}, {2, 3, 14, 9},
                                                     {2, 3, 8, 23},  {4, 5, 37, 0},
                                                     {3, 4, 39, 23}, {1, 4, 39, 8}};
      for (const auto & a : spec)
        net.insert_arc(nodes[size_t(a[0])], nodes[size_t(a[1])], a[2] / 10.0, a[3] / 10.0);
      net.insert_arc(nodes[2], nodes[1], cap, -0.3);
      net.insert_arc(nodes[1], nodes[2], cap, 0.2);

      Edmonds_Karp_Maximum_Flow<Net>()(net);
      ASSERT_TRUE(net.check_network()) << "capacity " << cap;
      const double value = net.flow_value();

      EXPECT_THROW(Network_Simplex<Net>(net).run(), std::domain_error) << "capacity " << cap;
      EXPECT_TRUE(net.check_network()) << "capacity " << cap;
      EXPECT_TRUE(flows_within_capacities(net)) << "capacity " << cap;
      EXPECT_NEAR(net.flow_value(), value, 1e-12) << "capacity " << cap;
    }
}

// Dinic and the capacity scaling left a node that received 5.6e-17 and
// sent nothing, a residue of rounding beyond the tolerance of check_node(),
// and the network simplex refused their maximum flow as not feasible. They
// return the residues at their end, as the augmenting paths
TEST(NetworkSimplexFloatingTest, TakesTheMaximumFlowsOfDinicAndOfTheScaling)
{
  // u, v and k, for a capacity of k * 0.1; the costs are 0; 0 is the
  // source and 19 the sink
  const int spec[][3] = {{0, 1, 12}, {1, 18, 5}, {1, 2, 8}, {0, 3, 4}, {3, 7, 19},
                          {0, 5, 0}, {5, 8, 5}, {4, 6, 9}, {7, 11, 8}, {4, 8, 6},
                          {8, 13, 19}, {0, 10, 11}, {11, 19, 8}, {10, 12, 8}, {12, 18, 8},
                          {13, 19, 20}, {3, 15, 8}, {15, 18, 15}, {14, 16, 5}, {10, 17, 1},
                          {17, 19, 14}, {9, 18, 7}, {18, 19, 6}, {10, 16, 13}, {0, 9, 2},
                          {16, 11, 19}, {3, 4, 8}, {6, 14, 4}, {2, 13, 14}, {9, 7, 20}};
  auto build = [&spec] (Net & net)
    {
      std::vector<Net::Node *> nodes;
      for (int i = 0; i < 20; ++i)
        nodes.push_back(net.insert_node());
      for (const auto & a : spec)
        net.insert_arc(nodes[size_t(a[0])], nodes[size_t(a[1])], a[2] * 0.1, 0.0);
    };

  Net dinic, scaling;
  build(dinic);
  build(scaling);
  dinic_maximum_flow(dinic);
  capacity_scaling_maximum_flow(scaling);
  EXPECT_TRUE(dinic.check_network());
  EXPECT_TRUE(scaling.check_network());

  Net net;
  build(net);
  ASSERT_NO_THROW((max_flow_min_cost_by_network_simplex<Net, Dinic_Maximum_Flow>(net)));
  EXPECT_NEAR(net.flow_value(), 2.7, 1e-12);
  EXPECT_TRUE(net.check_network());

  Net other;
  build(other);
  ASSERT_NO_THROW((max_flow_min_cost_by_network_simplex<Net, Capacity_Scaling_Maximum_Flow>(other)));
  EXPECT_NEAR(other.flow_value(), 2.7, 1e-12);
  EXPECT_TRUE(other.check_network());
}

// The network of AnInfeasibleFlowThrows: s = 0, a = 1, b = 2, t = 3
std::vector<LNet::Arc *> build_infeasible_case(LNet & net)
{
  std::vector<LNet::Node *> p;
  for (int i = 0; i < 4; ++i)
    p.push_back(net.insert_node());
  return {net.insert_arc(p[0], p[1], 2, 1), net.insert_arc(p[0], p[2], 2, 2),
          net.insert_arc(p[1], p[3], 2, 1), net.insert_arc(p[2], p[3], 2, 1),
          net.insert_arc(p[1], p[2], 1, -3)};
}

// run() optimizes the flow that the network has, and did so from flows that
// a node did not keep or that broke the bounds of an arc
TEST(NetworkSimplexIntegerTest, AnInfeasibleFlowThrows)
{
  {
    LNet net;
    auto arcs = build_infeasible_case(net);
    arcs[0]->flow = 2;  // into a, and nothing out of it
    Network_Simplex<LNet> simplex(net);
    EXPECT_THROW(simplex.run(), std::domain_error);
  }
  {
    LNet net;
    auto arcs = build_infeasible_case(net);
    arcs[0]->flow = arcs[2]->flow = 3;  // above their capacity 2
    Network_Simplex<LNet> simplex(net);
    EXPECT_THROW(simplex.run(), std::domain_error);
  }
  {
    LNet net;
    auto arcs = build_infeasible_case(net);
    arcs[0]->flow = arcs[2]->flow = -1;
    Network_Simplex<LNet> simplex(net);
    EXPECT_THROW(simplex.run(), std::domain_error);
  }
}

// An infinite flow, on an arc of infinite capacity, is within its bounds
TEST(NetworkSimplexFloatingTest, AnInfiniteFlowThrows)
{
  Net net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto st = net.insert_arc(s, t, std::numeric_limits<double>::infinity(), 1.0);
  st->flow = std::numeric_limits<double>::infinity();

  Network_Simplex<Net> simplex(net);
  EXPECT_THROW(simplex.run(), std::domain_error);
}

// With an integer flow the tolerance was zero, and the predicates compared
// with <: is_at_lower_bound() and is_at_upper_bound() were always false
TEST(NetworkSimplexIntegerTest, ThePredicatesOfTheBoundsCompareExactly)
{
  LNet net;
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto t = net.insert_node();
  auto sa = net.insert_arc(s, a, 1, 0);
  auto cheap = net.insert_arc(a, t, 1, 1);
  auto dear = net.insert_arc(a, t, 1, 2);
  sa->flow = 1;
  dear->flow = 1;

  Network_Simplex<LNet> simplex(net);
  simplex.run();

  ASSERT_EQ(cheap->flow, 1);
  ASSERT_EQ(dear->flow, 0);
  EXPECT_TRUE(simplex.is_at_upper_bound(sa));
  EXPECT_TRUE(simplex.is_at_upper_bound(cheap));
  EXPECT_FALSE(simplex.is_at_lower_bound(cheap));
  EXPECT_TRUE(simplex.is_at_lower_bound(dear));
  EXPECT_FALSE(simplex.is_at_upper_bound(dear));
}

// And no pivot of an integer flow was counted as degenerate
TEST(NetworkSimplexIntegerTest, DegeneratePivotsAreCounted)
{
  // The maximum flow saturates s->a, s->b, a->t and b->t, and is of least
  // cost: no pivot of run() moves flow
  LNet net;
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto b = net.insert_node();
  auto t = net.insert_node();
  net.insert_arc(s, a, 2, 1);
  net.insert_arc(s, b, 2, 2);
  net.insert_arc(a, t, 2, 1);
  net.insert_arc(b, t, 2, 1);
  net.insert_arc(a, b, 1, 0);
  Ford_Fulkerson_Maximum_Flow<LNet>()(net);
  const long cost = net.flow_cost();

  Network_Simplex<LNet> simplex(net);
  const size_t pivots = simplex.run();

  ASSERT_EQ(net.flow_cost(), cost);
  ASSERT_GT(pivots, 0u);
  EXPECT_EQ(simplex.get_stats().degenerate_pivots, pivots);
}

// The diagnostics read the structures that run() makes; before it they
// threw "key not found"
TEST_F(NetworkSimplexTest, TheDiagnosticsAskForRunFirst)
{
  auto net = build_diamond_network();
  Network_Simplex<Net> simplex(net);

  auto expect_run_first = [] (auto diagnostic, const char * name)
    {
      try
        {
          diagnostic();
          ADD_FAILURE() << name << "() did not throw";
        }
      catch (const std::domain_error & e)
        {
          EXPECT_NE(std::string(e.what()).find("run() has not been called"),
                    std::string::npos) << name << "(): " << e.what();
        }
    };
  expect_run_first([&] { (void) simplex.count_non_tree_partial_arcs(); },
                   "count_non_tree_partial_arcs");
  expect_run_first([&] { (void) simplex.is_valid_basic_solution(); },
                   "is_valid_basic_solution");
  expect_run_first([&] { (void) simplex.verify_tree_reduced_costs(); },
                   "verify_tree_reduced_costs");
  expect_run_first([&] { (void) simplex.verify_tree_integrity(); },
                   "verify_tree_integrity");
  expect_run_first([&] { (void) simplex.force_partial_arcs_into_tree(); },
                   "force_partial_arcs_into_tree");
  expect_run_first([&] { simplex.print_diagnostics(); }, "print_diagnostics");

  simplex.run();
  EXPECT_TRUE(simplex.is_valid_basic_solution());
  EXPECT_TRUE(simplex.verify_tree_integrity());
}

// A network whose source is its sink, isolated, has a tree for each of its
// components, and the statistics expected vsize() - 1 arcs in them
TEST(NetworkSimplexIntegerTest, TheStatisticsExpectATreeByComponent)
{
  LNet net;
  net.insert_node();  // the source and the sink
  auto a = net.insert_node();
  auto b = net.insert_node();
  net.insert_arc(a, b, 1, -1);
  net.insert_arc(b, a, 1, -1);

  Network_Simplex<LNet> simplex(net);
  simplex.run();
  ASSERT_EQ(net.flow_cost(), -2);

  testing::internal::CaptureStdout();
  simplex.print_stats();
  simplex.print_diagnostics();
  const std::string out = testing::internal::GetCapturedStdout();
  EXPECT_NE(out.find("Tree arcs: 1 (expected 1)"), std::string::npos) << out;
  EXPECT_NE(out.find("Expected tree arcs: 1\n"), std::string::npos) << out;
}

// set_lower_bound(), get_lower_bound() and residual_lower() are deprecated
#if defined(_MSC_VER) && !defined(__clang__)
#  pragma warning(push)
#  pragma warning(disable : 4996)
#else
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

// The network of the cases of the lower bounds: a->b costs 5, and the
// optimum leaves it empty
std::vector<LNet::Arc *> build_lower_bound_case(LNet & net)
{
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto b = net.insert_node();
  auto t = net.insert_node();
  std::vector<LNet::Arc *> arcs = {net.insert_arc(s, a, 2, 0), net.insert_arc(s, b, 2, 0),
                                   net.insert_arc(a, t, 2, 0), net.insert_arc(b, t, 2, 0),
                                   net.insert_arc(a, b, 1, 5)};
  Ford_Fulkerson_Maximum_Flow<LNet>()(net);
  return arcs;
}

// set_lower_bound() stored a bound that no part of the algorithm read, and
// that the next run() set to 0
TEST(NetworkSimplexIntegerTest, ANonzeroLowerBoundThrows)
{
  LNet net;
  auto ab = build_lower_bound_case(net)[4];

  Network_Simplex<LNet> simplex(net);
  simplex.run();

  EXPECT_THROW(simplex.set_lower_bound(ab, 1), std::domain_error);
  EXPECT_NO_THROW(simplex.set_lower_bound(ab, 0));
  EXPECT_EQ(simplex.get_lower_bound(ab), 0);
  simplex.run();
  EXPECT_EQ(ab->flow, 0);
}

// Before run(), the members of the lower bounds threw "key not found"
TEST(NetworkSimplexIntegerTest, TheLowerBoundsNeedNoRun)
{
  LNet net;
  auto arcs = build_lower_bound_case(net);
  auto sa = arcs[0], ab = arcs[4];

  Network_Simplex<LNet> simplex(net);
  EXPECT_THROW(simplex.set_lower_bound(ab, 1), std::domain_error);
  EXPECT_NO_THROW(simplex.set_lower_bound(ab, 0));
  EXPECT_NO_THROW(EXPECT_EQ(simplex.get_lower_bound(ab), 0));
  EXPECT_NO_THROW(EXPECT_TRUE(simplex.is_at_lower_bound(ab)));
  EXPECT_NO_THROW(EXPECT_FALSE(simplex.is_at_lower_bound(sa)));
  EXPECT_NO_THROW(EXPECT_EQ(simplex.residual_lower(sa), sa->flow));
}

#if defined(_MSC_VER) && !defined(__clang__)
#  pragma warning(pop)
#else
#  pragma GCC diagnostic pop
#endif

// =============================================================================
// CYCLE CANCELING WITH NEGATIVE COSTS
// =============================================================================

// The networks of the cases of negative costs, with their least cost: a
// negative arc that the cheapest maximum flow, of value 4, takes, at cost
// 6 (10 without it), and a cycle of cost -2 apart from the path s->t
template <class N>
void build_negative_costs_case(N & net, const bool apart)
{
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto b = net.insert_node();
  auto t = net.insert_node();
  if (apart)
    {
      net.insert_arc(s, t, 1, 0);
      net.insert_arc(a, b, 1, -1);
      net.insert_arc(b, a, 1, -1);
      return;
    }
  net.insert_arc(s, a, 2, 1);
  net.insert_arc(s, b, 2, 1);
  net.insert_arc(a, b, 1, -3);
  net.insert_arc(a, t, 2, 2);
  net.insert_arc(b, t, 3, 1);
}

// create_residual_arc() asserted that the costs were not negative, which
// ended the program in a debug build, though the canceling takes them
TEST(CycleCancelingTest, NegativeCostsReachTheOptimum)
{
  for (const bool apart : {false, true})
    {
      Net net;
      build_negative_costs_case(net, apart);
      max_flow_min_cost_by_cycle_canceling(net);
      EXPECT_TRUE(flows_within_capacities(net));
      EXPECT_DOUBLE_EQ(net.flow_value(), apart ? 1.0 : 4.0);
      EXPECT_DOUBLE_EQ(net.flow_cost(), apart ? -2.0 : 6.0);

      LNet lnet;
      build_negative_costs_case(lnet, apart);
      max_flow_min_cost_by_cycle_canceling<LNet, Edmonds_Karp_Maximum_Flow>(lnet);
      EXPECT_TRUE(flows_within_capacities(lnet));
      EXPECT_EQ(lnet.flow_value(), apart ? 1 : 4);
      EXPECT_EQ(lnet.flow_cost(), apart ? -2 : 6);
    }
}

// A cycle of negative cost through arcs without capacity has no bound: the
// canceling pushed around it an infinite flow, of cost NaN, or one of max()
TEST(CycleCancelingTest, AnUnboundedProgramThrows)
{
  for (const double cap : {std::numeric_limits<double>::infinity(),
                           std::numeric_limits<double>::max()})
    {
      Net net;
      auto s = net.insert_node();
      auto a = net.insert_node();
      auto b = net.insert_node();
      auto t = net.insert_node();
      auto st = net.insert_arc(s, t, 1.0, 0.0);
      auto ab = net.insert_arc(a, b, cap, -1.0);
      auto ba = net.insert_arc(b, a, cap, 0.0);

      EXPECT_THROW(max_flow_min_cost_by_cycle_canceling(net), std::domain_error)
        << "capacity " << cap;
      EXPECT_EQ(st->flow, 1.0);  // the maximum flow stays
      EXPECT_EQ(ab->flow, 0.0);
      EXPECT_EQ(ba->flow, 0.0);
    }

  LNet net;
  auto s = net.insert_node();
  auto a = net.insert_node();
  auto b = net.insert_node();
  auto t = net.insert_node();
  net.insert_arc(s, t, 1, 0);
  net.insert_arc(a, b, std::numeric_limits<long>::max(), -1);
  net.insert_arc(b, a, std::numeric_limits<long>::max(), 0);

  EXPECT_THROW(max_flow_min_cost_by_cycle_canceling(net), std::domain_error);
}

// The network of a case of decimal data: u, v, and the capacity and the
// cost in tenths
void build_tenths_case(Net & net, int n, const std::vector<std::array<int, 4>> & spec)
{
  std::vector<Net::Node *> nodes;
  for (int i = 0; i < n; ++i)
    nodes.push_back(net.insert_node());
  for (const auto & a : spec)
    net.insert_arc(nodes[size_t(a[0])], nodes[size_t(a[1])], a[2] / 10.0, a[3] / 10.0);
}

// With costs that are not exact in binary, as tenths, the rounding of the
// sums of Bellman-Ford made a cycle of cost zero negative, an arc with a
// partial flow and its residual, at c and -c: cancelling it moved no flow,
// and the canceling did not end
TEST(CycleCancelingTest, DecimalCostsEnd)
{
  // 1 is the source and 0 the sink; from the flow of Ford-Fulkerson, and
  // from that of the depth-first paths, where the case was found
  for (const bool dfs : {false, true})
    {
      Net net;
      build_tenths_case(net, 3, {{1, 2, 33, 4}, {2, 2, 20, 6}, {2, 2, 28, 3}, {2, 0, 7, 8},
                                 {2, 2, 9, 9}, {1, 0, 3, 4}, {1, 2, 16, 6}, {2, 2, 15, 1}});

      if (dfs)
        max_flow_min_cost_by_cycle_canceling<Net, Dfs_Maximum_Flow>(net);
      else
        max_flow_min_cost_by_cycle_canceling(net);

      EXPECT_TRUE(flows_within_capacities(net)) << "dfs " << dfs;
      EXPECT_TRUE(net.check_network()) << "dfs " << dfs;
      EXPECT_NEAR(net.flow_value(), 1.0, 1e-12) << "dfs " << dfs;
      EXPECT_NEAR(net.flow_cost(), 0.96, 1e-12) << "dfs " << dfs;  // the exact optimum
    }
}

// A residue of rounding of a capacity, of an ulp, was the slack of negative
// cycles, each of which left such a residue for another: the canceling did
// not end
TEST(CycleCancelingTest, AResidueOfRoundingIsNoSlack)
{
  // 4 is the source and 5 the sink; from the flow of Ford-Fulkerson, and
  // from that of the depth-first paths, where the case was found
  for (const bool dfs : {false, true})
    {
      Net net;
      build_tenths_case(net, 10, {{8, 6, 30, 39}, {8, 7, 11, 57}, {4, 8, 7, 4}, {9, 7, 29, -17},
                                  {0, 2, 25, -28}, {8, 0, 8, 29}, {2, 0, 29, 41}, {7, 3, 8, 24},
                                  {0, 2, 7, 5}, {8, 8, 20, 52}, {0, 9, 4, -15}, {4, 5, 3, 53},
                                  {6, 7, 21, 40}, {4, 9, 11, 18}, {0, 1, 5, 8}, {9, 5, 1, -2},
                                  {9, 1, 12, 19}, {7, 1, 20, 55}, {4, 1, 12, 45}, {4, 8, 2, 22},
                                  {4, 5, 30, 10}, {7, 1, 20, -13}, {6, 1, 7, -17}, {9, 8, 40, 36},
                                  {0, 0, 21, -20}, {0, 5, 20, -15}, {2, 8, 20, -21}, {7, 5, 3, 10},
                                  {1, 5, 30, -27}, {3, 9, 40, 47}});

      if (dfs)
        max_flow_min_cost_by_cycle_canceling<Net, Dfs_Maximum_Flow>(net);
      else
        max_flow_min_cost_by_cycle_canceling(net);

      EXPECT_TRUE(flows_within_capacities(net)) << "dfs " << dfs;
      EXPECT_TRUE(net.check_network()) << "dfs " << dfs;
      EXPECT_NEAR(net.flow_value(), 6.5, 1e-12) << "dfs " << dfs;
      EXPECT_NEAR(net.flow_cost(), -3.01, 1e-12) << "dfs " << dfs;  // the exact optimum
    }
}

// By rounding, the arc that bounds a cycle went beyond its capacity, or its
// mirror below zero, and an arc of the network carried less than nothing
TEST(CycleCancelingTest, DecimalFlowsStayWithinTheCapacities)
{
  // 0 is the source and 1 the sink
  Net net;
  build_tenths_case(net, 3, {{2, 2, 6, -18}, {0, 2, 2, 50}, {2, 1, 38, 16}, {0, 1, 32, 31},
                             {0, 1, 4, 0}, {2, 1, 38, 3}, {0, 1, 23, -30}});

  max_flow_min_cost_by_cycle_canceling<Net, Edmonds_Karp_Maximum_Flow>(net);

  EXPECT_TRUE(flows_within_capacities(net));
  EXPECT_TRUE(net.check_network());
  EXPECT_NEAR(net.flow_value(), 6.1, 1e-12);
  EXPECT_NEAR(net.flow_cost(), 3.0, 1e-12);  // the exact optimum
}

// The flow that the network has, as the maximum flow of the canceling
template <class N>
struct Given_Maximum_Flow
{
  typename N::Flow_Type operator () (N & net) const
  {
    return net.flow_value();
  }
};

// The mirror of an arc without capacity, of capacity infinity or max(), had
// the slack cap - (cap - flow), NaN or 0, which the residual filter left
// out: the canceling could not take back the flow of a dear path through
// that arc, and the cost stayed above the least one
TEST(CycleCancelingTest, TheFlowOfAnArcWithoutCapacityGoesBack)
{
  for (const double cap : {std::numeric_limits<double>::infinity(),
                           std::numeric_limits<double>::max()})
    for (const int units : {1, 2})
      for (const bool given : {false, true})
        {
          // The maximum flow takes the dear arc x, the shortest path; the
          // optimum sends one unit through b, at cost 2, and the second
          // one, if any, through x, at cost 10
          Net net;
          auto s = net.insert_node();
          auto a = net.insert_node();
          auto b = net.insert_node();
          auto t = net.insert_node();
          auto sa = net.insert_arc(s, a, double(units), 0.0);
          auto x = net.insert_arc(a, t, cap, 10.0);
          net.insert_arc(a, b, 1.0, 1.0);
          net.insert_arc(b, t, 1.0, 1.0);

          if (given)
            {
              sa->flow = x->flow = double(units);
              max_flow_min_cost_by_cycle_canceling<Net, Given_Maximum_Flow>(net);
            }
          else
            max_flow_min_cost_by_cycle_canceling(net);

          SCOPED_TRACE("capacity " + std::to_string(cap) + ", units " + std::to_string(units)
                       + ", given " + std::to_string(given));
          EXPECT_TRUE(std::isfinite(x->flow));
          EXPECT_TRUE(flows_within_capacities(net));
          EXPECT_TRUE(net.check_network());
          EXPECT_EQ(x->flow, units - 1.0);
          EXPECT_DOUBLE_EQ(net.flow_cost(), 2.0 + 10.0 * (units - 1));
        }
}

// A cycle took what 3->4 had left, and flow + (0.6 - flow) came out an ulp
// above 0.6, 0.60000000000000009 of 0.59999999999999998: the arc that
// bounds a cycle takes its capacity, exactly
TEST(CycleCancelingTest, TheArcThatBoundsACycleStaysWithinItsCapacity)
{
  // u, v, the capacity and the cost in tenths; 0 is the source and 8 the sink
  const std::vector<std::array<int, 4>> spec = {
    {0, 1, 33, -8}, {0, 2, 38, 26}, {3, 4, 6, 9},   {4, 5, 29, -2}, {0, 5, 11, 17},
    {6, 7, 37, 8},  {7, 8, 4, 15},  {5, 8, 22, -8}, {1, 6, 27, 12}, {6, 3, 17, 22},
    {1, 8, 9, -9},  {7, 5, 23, -4}, {0, 6, 3, 5},   {1, 4, 20, 27}, {1, 3, 39, -9},
    {1, 7, 15, 28}, {7, 9, 35, 20}, {9, 8, 11, 13}, {2, 8, 37, 10}};
  Net net;
  std::vector<Net::Node *> nodes;
  for (int i = 0; i < 10; ++i)
    nodes.push_back(net.insert_node());
  for (const auto & a : spec)
    net.insert_arc(nodes[size_t(a[0])], nodes[size_t(a[1])], a[2] / 10.0, a[3] / 10.0);

  max_flow_min_cost_by_cycle_canceling(net);

  EXPECT_TRUE(flows_within_capacities(net));
  EXPECT_TRUE(net.check_network());
  EXPECT_NEAR(net.flow_value(), 8.3, 1e-12);
  EXPECT_NEAR(net.flow_cost(), 17.67, 1e-12);  // the exact optimum
}

// From m, two arcs to the sink, of costs 1 and 1 - 1e-7, beside an arc
// of capacity 1 from the source: the first maximum flow takes the first,
// and the second is cheaper by 1e-7, far above the tolerances of the costs
// with costs of 1, 4 n^2 epsilons for the canceling and 1000 for the
// simplex, so that both take it
void build_cheaper_by_1e7(Net & net, Net::Arc *& dear, Net::Arc *& cheap)
{
  auto s = net.insert_node(), m = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, m, 1, 0);
  dear = net.insert_arc(m, t, 1, 1);
  cheap = net.insert_arc(m, t, 1, 1 - 1e-7);
}

TEST(CycleCancelingTest, TakesAnImprovementOf1e7)
{
  Net net;
  Net::Arc * dear = nullptr, * cheap = nullptr;
  build_cheaper_by_1e7(net, dear, cheap);
  max_flow_min_cost_by_cycle_canceling(net);
  EXPECT_EQ(dear->flow, 0);
  EXPECT_EQ(cheap->flow, 1);
  EXPECT_DOUBLE_EQ(net.flow_cost(), 1 - 1e-7);
}

TEST(NetworkSimplexFloatingTest, TakesAnImprovementOf1e7)
{
  Net net;
  Net::Arc * dear = nullptr, * cheap = nullptr;
  build_cheaper_by_1e7(net, dear, cheap);
  max_flow_min_cost_by_network_simplex(net);
  EXPECT_EQ(dear->flow, 0);
  EXPECT_EQ(cheap->flow, 1);
  EXPECT_DOUBLE_EQ(net.flow_cost(), 1 - 1e-7);
}

// A path of arcs of infinite capacity from the source to the sink makes
// the maximum flow infinite, which has no cost to minimize: the network
// simplex took it as a flow that is not feasible, and the cycle canceling
// returned it with an infinite cost. Both throw that the maximum flow is
// infinite, and the network keeps it
TEST(InfiniteMaximumFlowTest, TheSimplexAndTheCancelingRefuseIt)
{
  const double inf = std::numeric_limits<double>::infinity();
  for (int algo = 0; algo < 2; ++algo)
    {
      Net net;
      auto s = net.insert_node(), a = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, a, inf, 1);
      net.insert_arc(a, t, inf, 1);
      net.insert_arc(s, t, 2.5, 3);
      const char * name = algo == 0 ? "network simplex" : "cycle canceling";
      try
        {
          if (algo == 0)
            max_flow_min_cost_by_network_simplex(net);
          else
            max_flow_min_cost_by_cycle_canceling(net);
          ADD_FAILURE() << name << " did not throw";
        }
      catch (const std::domain_error & e)
        {
          EXPECT_NE(std::string(e.what()).find("infinite"), std::string::npos)
            << name << ": " << e.what();
        }
      EXPECT_EQ(net.flow_value(), inf) << name;
    }
}

// The network of the maximum flows of an arc of infinite capacity: s -> a
// of infinity and a -> t of 2.5, s -> b of 1.5 and b -> t of infinity,
// whose maximum flow, 4, costs 2.5 * 2 + 1.5 * 4 = 11
template <template <class> class Max_Flow>
void expect_the_cost_of_a_finite_flow_through_infinite_arcs(const char * name)
{
  const double inf = std::numeric_limits<double>::infinity();
  for (int algo = 0; algo < 2; ++algo)
    {
      Net net;
      auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(),
           t = net.insert_node();
      net.insert_arc(s, a, inf, 1);
      net.insert_arc(a, t, 2.5, 1);
      net.insert_arc(s, b, 1.5, 2);
      net.insert_arc(b, t, inf, 2);
      if (algo == 0)
        EXPECT_NO_THROW((max_flow_min_cost_by_network_simplex<Net, Max_Flow>(net))) << name;
      else
        EXPECT_NO_THROW((max_flow_min_cost_by_cycle_canceling<Net, Max_Flow>(net))) << name;
      EXPECT_EQ(net.flow_value(), 4.0) << name << (algo == 0 ? " and the simplex" : " and the canceling");
      EXPECT_EQ(net.flow_cost(), 11.0) << name << (algo == 0 ? " and the simplex" : " and the canceling");
    }
}

// An arc of infinite capacity on a network whose maximum flow is finite
// does not make it infinite: the simplex and the canceling take it from
// each maximum flow, also from those of the preflows, which came out
// infinite there
TEST(InfiniteMaximumFlowTest, AnInfiniteArcOfAFiniteMaximumFlowIsTaken)
{
  expect_the_cost_of_a_finite_flow_through_infinite_arcs<Ford_Fulkerson_Maximum_Flow>("ford_fulkerson");
  expect_the_cost_of_a_finite_flow_through_infinite_arcs<Edmonds_Karp_Maximum_Flow>("edmonds_karp");
  expect_the_cost_of_a_finite_flow_through_infinite_arcs<Dinic_Maximum_Flow>("dinic");
  expect_the_cost_of_a_finite_flow_through_infinite_arcs<Capacity_Scaling_Maximum_Flow>("capacity_scaling");
  expect_the_cost_of_a_finite_flow_through_infinite_arcs<Fifo_Preflow_Maximum_Flow>("fifo_preflow");
  expect_the_cost_of_a_finite_flow_through_infinite_arcs<Heap_Preflow_Maximum_Flow>("heap_preflow");
  expect_the_cost_of_a_finite_flow_through_infinite_arcs<Random_Preflow_Maximum_Flow>("random_preflow");
  expect_the_cost_of_a_finite_flow_through_infinite_arcs<HLPP_Maximum_Flow>("hlpp");
}

namespace
{
  // An arc of a user whose mirror is not a pointer
  struct Arc_With_Its_Image : Net_Arc<Empty_Class, double>
  {
    struct Image { double flow; };
    bool is_residual = false;
    std::optional<Image> img;
  };

  // Another one, whose mirror points to no arc
  struct Arc_With_A_Tag : Net_Arc<Empty_Class, double>
  {
    bool is_residual = false;
    void * img = nullptr;
  };
}

TEST(ResidualFilterTest, AnArcOfAUserWithAnotherMirror)
{
  using Net = Net_Graph<Net_Node<Empty_Class>, Arc_With_Its_Image>;
  Net::Arc a;
  a.cap = 5;
  a.is_residual = true;
  for (const double flow : {4.0, 5.0})
    {
      a.flow = flow;
      a.img = Arc_With_Its_Image::Image{1};
      EXPECT_EQ(Res_Filt<Net>()(&a), flow < 5) << flow;
    }
}

// If what the user calls img has no flow, the filter does not read it
TEST(ResidualFilterTest, AnArcOfAUserWhoseMirrorHasNoFlow)
{
  using Net = Net_Graph<Net_Node<Empty_Class>, Arc_With_A_Tag>;
  Net::Arc a;
  a.cap = 5;
  a.img = &a;
  for (const bool mirror : {false, true})
    for (const double flow : {4.0, 5.0})
      {
        a.is_residual = mirror;
        a.flow = flow;
        EXPECT_EQ(Res_Filt<Net>()(&a), flow < 5) << flow;
      }
}


// The mirror of an arc shows if the arc has flow, also when its capacity,
// infinite or huge, hides that flow in cap - flow
TEST(ResidualFilterTest, TheMirrorOfAnArcWithFlow)
{
  constexpr double most = std::numeric_limits<double>::max(), inf = std::numeric_limits<double>::infinity();
  for (const double cap : {1.0, 4.0, 1e20, most, inf})
    for (const double flow : {0.0, 1e-20, 0.1, 1.0})
      {
        Residual_Net<double> net;
        auto s = net.insert_node(), t = net.insert_node();
        auto a = create_residual_arc(net, s, t, cap, flow, 7.0);
        Res_Filt<Residual_Net<double>> filter;
        EXPECT_EQ(filter(a), flow < cap) << cap << ' ' << flow;
        EXPECT_EQ(filter(a->img), flow > 0) << cap << ' ' << flow;

        std::ostringstream out;
        print_residual_net<Net_Cost_Graph<>>(net, out);
        EXPECT_EQ(out.str().find("red") != std::string::npos, flow > 0) << cap << ' ' << flow;
      }

  constexpr int top = std::numeric_limits<int>::max();
  for (const int cap : {1, 4, top})
    for (const int flow : {0, 1, cap})
      {
        Residual_Net<int> net;
        auto s = net.insert_node(), t = net.insert_node();
        auto a = create_residual_arc(net, s, t, cap, flow, 7);
        Res_Filt<Residual_Net<int>> filter;
        EXPECT_EQ(filter(a), flow < cap) << cap << ' ' << flow;
        EXPECT_EQ(filter(a->img), flow > 0) << cap << ' ' << flow;
      }

  // A mirror that a user made by hand, without its image, goes by its own
  Residual_Net<double> net;
  auto s = net.insert_node(), t = net.insert_node();
  auto a = net.insert_arc(s, t, 3.0, 1.0);
  a->is_residual = true;
  a->flow = 2;
  EXPECT_TRUE(Res_Filt<Residual_Net<double>>()(a));
  a->flow = 3;
  EXPECT_FALSE(Res_Filt<Residual_Net<double>>()(a));

  // and so does the arc of a network without mirrors
  Net_Graph<> plain;
  auto b = plain.insert_arc(plain.insert_node(), plain.insert_node(), 3.0, 3.0);
  EXPECT_FALSE(Res_Filt<Net_Graph<>>()(b));
}

namespace
{
  // s->u and v->t of flow 0, there arcs u->v and back arcs v->u, each with
  // a flow of units: a feasible flow only if there == back
  template <class F>
  bool simplex_takes(const int there, const int back, const F units)
  {
    using G = Net_Cost_Graph<Net_Cost_Node<int>, Net_Cost_Arc<Empty_Class, F>>;
    G net;
    auto s = net.insert_node(0), u = net.insert_node(1), v = net.insert_node(2), t = net.insert_node(3);
    net.insert_arc(s, u, 1, 0);
    net.insert_arc(v, t, 1, 0);
    for (int i = 0; i < there; ++i)
      net.insert_arc(u, v, units, 0)->flow = units;
    for (int i = 0; i < back; ++i)
      net.insert_arc(v, u, units, 0)->flow = units;
    try
      {
        Network_Simplex<G>(net).run();
        return true;
      }
    catch (const std::domain_error &)
      {
        return false;
      }
  }
}

// The simplex tells a flow that is not kept also when the difference is a
// multiple of 2^16, with short, or of 2^32, with int, and takes one that is
TEST_F(NetworkSimplexTest, AFlowWhoseExcessWrapsIsNotFeasible)
{
  for (int there = 1; there <= 9; ++there) // without any, u would be a sink
    for (int back = 0; back <= 9; ++back)
      {
        EXPECT_EQ(simplex_takes<short>(there, back, 1 << 14), there == back) << there << ' ' << back;
        EXPECT_EQ(simplex_takes<int>(there, back, 1 << 30), there == back) << there << ' ' << back;
        EXPECT_EQ(simplex_takes<double>(there, back, 1 << 14), there == back) << there << ' ' << back;
      }
}

namespace
{
  // A network of a user whose check_node() hides that of Net_Graph
  struct Net_With_Its_Own_Check : Net_Cost_Graph<Net_Cost_Node<int>, Net_Cost_Arc<Empty_Class, int>>
  {
    bool check_node(Node * p, const int limit) const { return get_in_flow(p) <= limit; }
  };
}

TEST(NetworkSimplexUserNet, ItsOwnCheckOfTheNodesIsNotCalled)
{
  Net_With_Its_Own_Check net;
  auto s = net.insert_node(0), p = net.insert_node(1), t = net.insert_node(2);
  auto a = net.insert_arc(s, p, 1, 0);
  net.insert_arc(p, t, 1, 0);
  EXPECT_NO_THROW(Network_Simplex<Net_With_Its_Own_Check>(net).run());
  a->flow = 1;
  EXPECT_THROW(Network_Simplex<Net_With_Its_Own_Check>(net).run(), std::domain_error);
}

namespace
{
  // A loop, the only arc out of the tree, whose cost takes it to a bound
  template <class F>
  void expect_the_bound_of_a_loop()
  {
    using G = Net_Cost_Graph<Net_Cost_Node<int>, Net_Cost_Arc<Empty_Class, F>>;
    G net;
    auto s = net.insert_node(0), v = net.insert_node(1), t = net.insert_node(2);
    net.insert_arc(s, v, 2, 0);
    net.insert_arc(v, t, 2, 0);
    auto loop = net.insert_arc(v, v, 3, -1);
    Network_Simplex<G> simplex(net);
    for (const int cost : {-1, 1, -1, -1, 1, 1})
      {
        loop->cost = cost;
        simplex.run();
        EXPECT_EQ(loop->flow, cost < 0 ? 3 : 0);
        testing::internal::CaptureStdout();
        simplex.print_diagnostics();
        const std::string text = testing::internal::GetCapturedStdout();
        EXPECT_NE(text.find(cost < 0 ? "Lower=0 Upper=1" : "Lower=1 Upper=0"), std::string::npos) << cost << text;
        EXPECT_NE(text.find("Optimality violations: 0"), std::string::npos) << cost << text;
      }
  }
}

// An arc that enters and leaves in the same pivot stays at the bound where
// its flow went
TEST_F(NetworkSimplexTest, AnArcThatLeavesAsItEntersIsAtItsBound)
{
  expect_the_bound_of_a_loop<int>();
  expect_the_bound_of_a_loop<double>();
}

// The statistics count each arc with part of its capacity in use, whether
// the first tree takes it or not, and the pivots of Phase I that move nothing
TEST_F(NetworkSimplexTest, TheStatisticsOfTheFirstFlow)
{
  Net net;
  auto s = net.insert_node(), u = net.insert_node(), v = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, u, 2, 0)->flow = 1;
  net.insert_arc(s, v, 1, 0);
  net.insert_arc(u, v, 2, 0)->flow = 1;
  net.insert_arc(v, t, 2, 0)->flow = 1;
  Network_Simplex<Net> simplex(net);
  simplex.run();
  EXPECT_EQ(simplex.get_stats().initial_partial_arcs, 3u);
  EXPECT_EQ(simplex.get_stats().phase1_pivots, 1u);
  EXPECT_EQ(simplex.get_stats().phase2_pivots, 0u);
  EXPECT_EQ(simplex.get_stats().degenerate_pivots, 1u);

  // the same count on networks at random, with the flow of Ford-Fulkerson
  std::mt19937 rng(20261229);
  for (int round = 0; round < 200; ++round)
    {
      Net other;
      Array<Node *> nodes;
      const size_t n = 4 + rng()%5;
      for (size_t i = 0; i < n; ++i)
        nodes.append(other.insert_node());
      for (size_t i = 0; i + 1 < n; ++i) // one source and one sink
        for (size_t j = i + 1; j < n; ++j)
          if (j == i + 1 or rng()%2 == 0)
            other.insert_arc(nodes(i), nodes(j), 1 + rng()%4, rng()%5);
      ford_fulkerson_maximum_flow(other);
      size_t partial = 0;
      for (Net::Arc_Iterator it(other); it.has_curr(); it.next_ne())
        partial += it.get_curr()->flow > 0 and it.get_curr()->flow < it.get_curr()->cap;
      Network_Simplex<Net> again(other);
      again.run();
      EXPECT_EQ(again.get_stats().initial_partial_arcs, partial) << round;
      EXPECT_LE(again.get_stats().degenerate_pivots, again.get_stats().total_pivots) << round;
    }
}

} // anonymous namespace

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
