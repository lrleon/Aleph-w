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
 * @file net_flow_corner_test.cc
 * @brief Flows that a network already has, node capacities, infinite
 *        capacities and flows, and searches that did not end.
 */

#include <gtest/gtest.h>

#include "allocation_failure.H"

#include <cmath>
#include <limits>
#include <random>

#include <tpl_dynArray.H>
#include <tpl_maxflow.H>
#include <tpl_net.H>
#include <tpl_netcapgraph.H>

using namespace Aleph;

namespace
{
  template <class F>
  using Net_Of = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, F>>;

  template <class F>
  using Cap_Net_Of = Net_Cap_Graph<Net_Cap_Node<Empty_Class, F>, Net_Arc<Empty_Class, F>>;

  constexpr double inf = std::numeric_limits<double>::infinity();

  // Each maximum flow algorithm, called on n
  template <class N, class Op>
  void with_each_max_flow(Op op)
  {
    op("dinic", [] (N & n) { return dinic_maximum_flow(n); });
    op("capacity scaling", [] (N & n) { return capacity_scaling_maximum_flow(n); });
    op("edmonds-karp", [] (N & n) { return edmonds_karp_maximum_flow(n); });
    op("ford-fulkerson", [] (N & n) { return ford_fulkerson_maximum_flow(n); });
    op("hlpp", [] (N & n) { return hlpp_maximum_flow(n); });
    op("fifo preflow", [] (N & n) { return fifo_preflow_maximum_flow(n); });
    op("heap preflow", [] (N & n) { return heap_preflow_maximum_flow(n); });
    op("random preflow", [] (N & n) { return random_preflow_maximum_flow(n, 7); });
  }
}

template <class F>
class FlowCorners : public ::testing::Test
{};

using Flow_Types = ::testing::Types<int, double>;
TYPED_TEST_SUITE(FlowCorners, Flow_Types);

// Every digraph of 4 nodes: the height of each node that the search
// reaches is its distance to the sink, through the arcs in either
// direction
TEST(FlowCornersHeights, EveryDigraphOfFourNodes)
{
  using Net = Net_Of<int>;
  size_t networks = 0;
  for (int code = 1; code < (1 << 12); ++code)
    {
      Net net;
      Net::Node * p[4];
      for (auto & q : p)
        q = net.insert_node();
      for (int i = 0, bit = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
          if (i != j and (code >> bit++ & 1))
            net.insert_arc(p[i], p[j], 1);
      if (net.get_sink_nodes().is_empty())
        continue;
      ++networks;

      net.reset_nodes();
      net.reset_arcs();
      Net::Node * sink = net.get_sink();
      init_height_in_nodes(net);

      int distance[4] = {-1, -1, -1, -1};
      int index[4] = {0, 1, 2, 3};
      int queue[4], first = 0, last = 0;
      for (int i = 0; i < 4; ++i)
        if (p[i] == sink)
          distance[i] = 0, queue[last++] = i;
      while (first < last)
        {
          const int i = queue[first++];
          for (int j : index)
            if (distance[j] < 0 and (net.search_arc(p[i], p[j]) or net.search_arc(p[j], p[i])))
              distance[j] = distance[i] + 1, queue[last++] = j;
        }
      for (int i = 0; i < 4; ++i)
        EXPECT_TRUE(distance[i] < 0 or node_height<Net>(p[i]) == distance[i]) << code << ' ' << i;
    }
  EXPECT_GT(networks, 1000u);
}

// Each algorithm leaves the cookies of the arcs of the network that it
// solves as they were: the preflows cleared them, and update() of a
// Net_Cap_Graph, which follows those of its auxiliary network, crashed
TYPED_TEST(FlowCorners, TheCookiesOfTheArcsStay)
{
  using F = TypeParam;
  using Net = Net_Of<F>;
  with_each_max_flow<Net>([] (const char * name, auto max_flow)
    {
      Net net;
      typename Net::Node * p[4];
      for (auto & q : p)
        q = net.insert_node();
      net.insert_arc(p[0], p[1], 3, 0);
      net.insert_arc(p[0], p[2], 2, 0);
      net.insert_arc(p[1], p[2], 1, 0);
      net.insert_arc(p[1], p[3], 2, 0);
      net.insert_arc(p[2], p[3], 3, 0);
      net.for_each_arc([] (auto a) { ARC_COOKIE(a) = a; });
      EXPECT_EQ(max_flow(net), F(5)) << name;
      net.for_each_arc([&] (auto a) { EXPECT_EQ(ARC_COOKIE(a), a) << name; });
    });
}

