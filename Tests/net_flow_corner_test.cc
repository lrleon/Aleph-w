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
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <random>
#include <string_view>

#include <tpl_dynArray.H>
#include <net_utils.H>
#include <tpl_maxflow.H>
#include <tpl_mincost.H>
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

// Sources, or sinks, whose arcs have no flow, part of it or all of it:
// the arc that joins each to the super node carries the flow out of it,
// or into it, so that the flow stays valid, with its value
TYPED_TEST(FlowCorners, TheSuperNodesKeepTheFlow)
{
  using F = TypeParam;
  for (const bool sinks : {false, true})
    for (int many = 1; many <= 3; ++many)
      for (int code = 0, codes = many == 1 ? 3 : many == 2 ? 9 : 27; code < codes; ++code)
        {
          Net_Of<F> net;
          auto hub = net.insert_node();
          F sum = 0;
          for (int i = 0, digit = code; i < many; ++i, digit /= 3)
            {
              const F flow = 2*(digit%3); // 0, 2 or 4 of 4
              auto p = net.insert_node();
              if (sinks)
                net.insert_arc(hub, p, 4, flow);
              else
                net.insert_arc(p, hub, 4, flow);
              sum += flow;
            }
          ASSERT_TRUE(net.check_network());
          ASSERT_EQ(net.flow_value(), sum);

          if (sinks)
            net.make_super_sink();
          else
            net.make_super_source();
          EXPECT_TRUE(net.check_network()) << sinks << ' ' << many << ' ' << code;
          EXPECT_EQ(net.flow_value(), sum) << sinks << ' ' << many << ' ' << code;

          // each arc of the super node, with the capacity and the flow of
          // its end; with one end, there is none
          EXPECT_EQ(net.vsize(), static_cast<size_t>(many + 1 + (many > 1)));
          auto super = sinks ? net.get_sink() : net.get_source();
          size_t arcs = 0;
          if (many > 1)
          for (typename Net_Of<F>::Node_Arc_Iterator it(super); it.has_curr(); it.next_ne(), ++arcs)
            {
              auto arc = it.get_curr();
              auto end = net.get_connected_node(arc, super);
              EXPECT_EQ(arc->flow, sinks ? net.get_in_flow(end) : net.get_out_flow(end));
              EXPECT_EQ(arc->cap, F(4));
            }
          EXPECT_EQ(arcs, many > 1 ? static_cast<size_t>(many) : 0u) << sinks << ' ' << many;

          // a maximum flow goes on from it, and unmaking the super node
          // keeps it
          EXPECT_EQ(dinic_maximum_flow(net), F(4*many)) << sinks << ' ' << many << ' ' << code;
          sinks ? net.unmake_super_sink() : net.unmake_super_source();
          EXPECT_TRUE(net.check_network());
          EXPECT_EQ(net.flow_value(), F(4*many));
        }
}

// A flow that is not a number is refused before anything is inserted: the
// auxiliary network of node capacities, made before, still maps to the
// network. With a single source or sink there is nothing to do, nor to
// refuse
TEST(FlowCornersDouble, TheSuperNodesRefuseANotANumberUntouched)
{
  for (const bool sink : {false, true})
    for (const bool both : {false, true})
      for (const int ends : {1, 2, 3})
        for (int bad = 0; bad < ends; ++bad)
          {
            Cap_Net_Of<double> net;
            auto x = net.insert_node();
            DynArray<Cap_Net_Of<double>::Arc *> arcs;
            for (int i = 0; i < ends; ++i)
              arcs.append(sink ? net.insert_arc(x, net.insert_node(), 3, 1)
                               : net.insert_arc(net.insert_node(), x, 3, 1));
            for (int i = 0; i < 2; ++i) // two of the other end, of right flows
              sink ? net.insert_arc(net.insert_node(), x, 3, ends / 2.0)
                   : net.insert_arc(x, net.insert_node(), 3, ends / 2.0);
            auto aux = net.compute_aux_net();
            const size_t nodes = net.vsize(), num_arcs = net.esize();
            arcs(bad)->flow = std::nan("");
            const auto make = [&] { both ? net.make_super_nodes() : sink ? net.make_super_sink() : net.make_super_source(); };
            if (ends > 1)
              {
                EXPECT_THROW(make(), std::overflow_error) << sink << both << ends << bad;
              }
            else
              {
                make(); // it makes the super node of the other end, if both
                EXPECT_EQ(net.with_super_source, both and sink);
                EXPECT_EQ(net.with_super_sink, both and not sink);
                if (both)
                  continue;
              }
            EXPECT_EQ(net.vsize(), nodes);
            EXPECT_EQ(net.esize(), num_arcs);
            EXPECT_FALSE(net.with_super_source or net.with_super_sink);
            arcs(bad)->flow = 1;
            EXPECT_EQ(net.get_aux_net(), aux);
            EXPECT_NO_THROW(net.update()) << sink << both << ends << bad;
            EXPECT_TRUE(net.check_network());
          }
}

// What a super node cannot take is refused before anything is inserted: a
// network without sinks, and flows that are negative or do not fit in the type
TEST(FlowCornersInt, TheSuperNodesRefuseBeforeTheyInsert)
{
  for (const bool sink : {false, true}) // a negative flow, set by hand
    for (const bool both : {false, true})
      {
        Cap_Net_Of<int> net;
        auto x = net.insert_node();
        Cap_Net_Of<int>::Arc * bad = nullptr;
        for (int i = 0; i < 2; ++i)
          bad = sink ? net.insert_arc(x, net.insert_node(), 3, 1) : net.insert_arc(net.insert_node(), x, 3, 1);
        sink ? net.insert_arc(net.insert_node(), x, 3, 2) : net.insert_arc(x, net.insert_node(), 3, 2);
        (void) net.compute_aux_net();
        const size_t nodes = net.vsize();
        bad->flow = -1;
        EXPECT_THROW(both ? net.make_super_nodes() : sink ? net.make_super_sink() : net.make_super_source(),
                     std::overflow_error) << sink << both;
        EXPECT_EQ(net.vsize(), nodes);
        bad->flow = 1;
        EXPECT_NO_THROW(net.update()) << sink << both;
      }
  {
    Cap_Net_Of<int> net;
    auto a = net.insert_node(), b = net.insert_node();
    net.insert_arc(a, b, 3, 0);
    net.insert_arc(b, a, 3, 0);
    for (int i = 0; i < 2; ++i)
      net.insert_arc(net.insert_node(), a, 3, 0);
    (void) net.compute_aux_net();
    EXPECT_THROW(net.make_super_nodes(), std::domain_error);
    EXPECT_NO_THROW(net.update());
  }
  using F = unsigned short;
  for (const bool sink : {false, true})
    for (const bool both : {false, true})
      {
        Cap_Net_Of<F> net;
        auto x = net.insert_node(), y = net.insert_node();
        for (const F flow : {F(1), F(0)}) // 2^15 twice: 0 in 16 bits
          sink ? net.insert_arc(y, x, F(32768), flow) : net.insert_arc(x, y, F(32768), flow);
        auto z = net.insert_node();
        sink ? net.insert_arc(y, z, F(3), F(1)) : net.insert_arc(z, y, F(3), F(1));
        auto w = net.insert_node();
        sink ? net.insert_arc(w, y, F(3), F(2)) : net.insert_arc(y, w, F(3), F(2));
        ASSERT_TRUE(net.check_network());
        // the arc of the super node takes the largest number for the sum
        both ? net.make_super_nodes() : sink ? net.make_super_sink() : net.make_super_source();
        EXPECT_TRUE(net.check_network()) << sink << both;
        size_t largest = 0;
        net.for_each_arc([&largest] (auto a) { largest += a->cap == F(65535) and a->flow == F(1); });
        EXPECT_EQ(largest, 1u) << sink << both;
      }

  // Each integer flow is looked at before it counts: the sum of two of
  // INT_MIN, or of the largest int, overflows, and that of 5 and -3 hides
  // the negative one
  constexpr int least = std::numeric_limits<int>::min(), most = std::numeric_limits<int>::max();
  for (const auto & [f1, f2] : {std::pair{least, least}, std::pair{most, most}, std::pair{5, -3}})
    for (const bool sink : {false, true})
      for (const bool both : {false, true})
        {
          Net_Of<int> net;
          auto x = net.insert_node(), y = net.insert_node(), z = net.insert_node();
          const int cap = f1 == most ? most : 10; // whose sum fits, but for the largest flows
          auto a1 = sink ? net.insert_arc(y, x, cap, 0) : net.insert_arc(x, y, cap, 0);
          auto a2 = sink ? net.insert_arc(y, x, cap, 0) : net.insert_arc(x, y, cap, 0);
          sink ? net.insert_arc(y, z, 3, 0) : net.insert_arc(z, y, 3, 0);
          a1->flow = f1;
          a2->flow = f2;
          const size_t nodes = net.vsize(), arcs = net.esize();
          EXPECT_THROW(both ? net.make_super_nodes() : sink ? net.make_super_sink() : net.make_super_source(),
                       std::overflow_error) << f1 << ' ' << f2 << ' ' << sink << both;
          EXPECT_EQ(net.vsize(), nodes) << f1 << ' ' << f2 << ' ' << sink << both;
          EXPECT_EQ(net.esize(), arcs) << f1 << ' ' << f2 << ' ' << sink << both;
          EXPECT_FALSE(net.with_super_source or net.with_super_sink);
        }
}

// The flows of the arcs of a node of a capacity are each looked at before
// compute_aux_net() adds them up: two of INT_MIN overflowed the sum, and
// a negative one beside a larger one hid itself
TEST(FlowCornersInt, ANegativeFlowDoesNotFitANode)
{
  constexpr int least = std::numeric_limits<int>::min();
  for (const auto & [f1, f2] : {std::pair{least, least}, std::pair{5, -3}})
    for (const bool out : {false, true})
      {
        Cap_Net_Of<int> net;
        auto p = net.insert_node(), q = net.insert_node();
        auto a1 = out ? net.insert_arc(p, q, 10, 0) : net.insert_arc(q, p, 10, 0);
        auto a2 = out ? net.insert_arc(p, q, 10, 0) : net.insert_arc(q, p, 10, 0);
        a1->flow = f1;
        a2->flow = f2;
        EXPECT_FALSE(net.check_node_capacities()) << f1 << ' ' << f2 << ' ' << out;
        EXPECT_THROW((void) net.compute_aux_net(), std::overflow_error) << f1 << ' ' << f2 << ' ' << out;
        EXPECT_EQ(net.get_aux_net(), nullptr);
      }
}

// Infinite flows go to the super source; a flow that is not a number is
// refused, and the network stays as it was
TEST(FlowCornersDouble, TheSuperNodesWithInfiniteAndNotANumberFlows)
{
  Net_Of<double> net;
  auto t = net.insert_node();
  auto a = net.insert_node();
  auto b = net.insert_node();
  net.insert_arc(a, t, inf, inf);
  net.insert_arc(b, t, 3, 1);
  net.make_super_source();
  EXPECT_TRUE(net.check_network());
  EXPECT_EQ(net.flow_value(), inf);
  net.unmake_super_source();

  for (const bool sink : {false, true})
    {
      Net_Of<double> other;
      auto x = other.insert_node();
      auto y = other.insert_node();
      auto z = other.insert_node();
      auto arc = sink ? other.insert_arc(x, y, 3, 0) : other.insert_arc(y, x, 3, 0);
      sink ? other.insert_arc(x, z, 3, 1) : other.insert_arc(z, x, 3, 1);
      arc->flow = std::nan("");
      const size_t nodes = other.vsize(), arcs = other.esize();
      if (sink)
        EXPECT_THROW(other.make_super_sink(), std::overflow_error);
      else
        EXPECT_THROW(other.make_super_source(), std::overflow_error);
      EXPECT_EQ(other.vsize(), nodes);
      EXPECT_EQ(other.esize(), arcs);
      EXPECT_FALSE(other.with_super_source or other.with_super_sink);
      EXPECT_EQ((sink ? other.get_sink_nodes() : other.get_src_nodes()).size(), 2u);
    }

  // A floating flow is judged by its sum, which takes a residue of
  // rounding below zero on one of the arcs
  for (const bool sink : {false, true})
    {
      Net_Of<double> other;
      auto x = other.insert_node(), y = other.insert_node(), z = other.insert_node();
      sink ? other.insert_arc(y, x, 3, 2) : other.insert_arc(x, y, 3, 2);
      auto dust = sink ? other.insert_arc(y, x, 3, 0) : other.insert_arc(x, y, 3, 0);
      sink ? other.insert_arc(y, z, 3, 1) : other.insert_arc(z, y, 3, 1);
      dust->flow = -1e-17;
      if (sink)
        EXPECT_NO_THROW(other.make_super_sink());
      else
        EXPECT_NO_THROW(other.make_super_source());
      EXPECT_TRUE(sink ? other.with_super_sink : other.with_super_source);
    }

  // and a sum below zero is refused before anything is inserted: the
  // auxiliary network of node capacities, made before, still maps to the
  // network
  for (const bool sink : {false, true})
    {
      Cap_Net_Of<double> other;
      auto x = other.insert_node(), y = other.insert_node(), z = other.insert_node();
      sink ? other.insert_arc(y, x, 3, 0) : other.insert_arc(x, y, 3, 0);
      auto below = sink ? other.insert_arc(y, x, 3, 0) : other.insert_arc(x, y, 3, 0);
      sink ? other.insert_arc(y, z, 3, 1) : other.insert_arc(z, y, 3, 1);
      auto aux = other.compute_aux_net();
      below->flow = -1;
      const size_t nodes = other.vsize(), arcs = other.esize();
      if (sink)
        EXPECT_THROW(other.make_super_sink(), std::overflow_error);
      else
        EXPECT_THROW(other.make_super_source(), std::overflow_error);
      EXPECT_EQ(other.vsize(), nodes);
      EXPECT_EQ(other.esize(), arcs);
      EXPECT_FALSE(other.with_super_source or other.with_super_sink);
      below->flow = 0;
      EXPECT_EQ(other.get_aux_net(), aux);
      EXPECT_NO_THROW(other.update()) << sink;
    }
}

// The flow through a node, of each kind, below, at and above its
// capacity, set in its arcs: the fields that update() writes are not
// read
TYPED_TEST(FlowCorners, CheckNodeCapacitiesReadsTheArcs)
{
  using F = TypeParam;
  for (const int where : {0, 1, 2}) // the source, a node between, the sink
    for (int cap = 0; cap <= 3; ++cap)
      for (int flow = 0; flow <= 3; ++flow)
        for (const int fields : {0, 1, 2}) // as the arcs, 0, 1000
          {
            Cap_Net_Of<F> net;
            typename Cap_Net_Of<F>::Node * p[3];
            for (int i = 0; i < 3; ++i)
              p[i] = net.insert_node(i == where ? F(cap) : F(10));
            net.insert_arc(p[0], p[1], 5, flow);
            net.insert_arc(p[1], p[2], 5, flow);
            const F field = fields == 0 ? F(flow) : fields == 1 ? F(0) : F(1000);
            p[where]->in_flow = p[where]->out_flow = field;
            EXPECT_EQ(net.check_node_capacities(), flow <= cap)
              << where << ' ' << cap << ' ' << flow << ' ' << fields;
          }
}

// Flows whose sum does not fit in their type, on each side of the node:
// they do not wrap into its capacity
TEST(FlowCornersInt, TheSumOfTheFlowsOfANodeMayNotFit)
{
  {
    Cap_Net_Of<int> net; // a negative capacity, set by hand, in a node alone
    net.insert_node()->max_cap = -1;
    EXPECT_FALSE(net.check_node_capacities());
  }
  const auto check = [] (auto flow, const int arcs, const bool fits)
    {
      using F = decltype(flow);
      for (const int where : {0, 1, 2})
        {
          Cap_Net_Of<F> net;
          typename Cap_Net_Of<F>::Node * p[3];
          for (int i = 0; i < 3; ++i)
            p[i] = net.insert_node(i == where ? F(3) : std::numeric_limits<F>::max());
          for (int i = 0; i < arcs; ++i)
            {
              net.insert_arc(p[0], p[1], where == 2 ? F(0) : flow, where == 2 ? F(0) : flow);
              net.insert_arc(p[1], p[2], where == 0 ? F(0) : flow, where == 0 ? F(0) : flow);
            }
          EXPECT_EQ(net.check_node_capacities(), fits) << where << ' ' << arcs << ' ' << +flow;
          if (not fits)
            {
              EXPECT_THROW((void) net.compute_aux_net(), std::overflow_error);
            }
        }
    };
  check(static_cast<unsigned>(1u << 31), 2, false); // the sum wraps to 0
  check(static_cast<unsigned short>(1u << 15), 2, false);
  check(static_cast<short>(16384), 4, false);
  check(static_cast<unsigned>(1), 3, true);
  check(static_cast<unsigned>(1), 4, false);
}

// Flows and capacities that are not finite, on each side of the node
TEST(FlowCornersDouble, CheckNodeCapacitiesOfNotFiniteFlows)
{
  const double nan = std::nan("");
  struct Case
  {
    double cap, in, out;
    bool fits;
  };
  for (const auto & [cap, in, out, fits] : {
         Case{0, inf, inf, false}, {5, inf, inf, false}, {inf, inf, inf, true}, {inf, 1, 1, true},
         {5, inf, 1, false}, {5, 1, inf, false}, {1, nan, 4, false}, {1, 4, nan, false},
         {5, nan, 1, false}, {5, 1, nan, false}, {inf, nan, 1, false}, {nan, 1, 1, false},
         {5, -inf, 1, false}, {5, 1, -inf, false}, {inf, -inf, 1, false}, {inf, inf, 1, true},
         {-inf, 0, 0, false}, {-1, 0, 0, false}})
    {
      Cap_Net_Of<double> net;
      auto s = net.insert_node();
      auto m = net.insert_node(7.0);
      auto t = net.insert_node();
      auto a = net.insert_arc(s, m, inf, 0);
      auto b = net.insert_arc(m, t, inf, 0);
      a->flow = in;
      b->flow = out;
      m->max_cap = cap;
      EXPECT_EQ(net.check_node_capacities(), fits) << cap << ' ' << in << ' ' << out;
      if (not fits)
        {
          EXPECT_THROW((void) net.compute_aux_net(), std::overflow_error) << cap << ' ' << in << ' ' << out;
        }
    }
}

// A floating flow above the capacity by rounding, within the tolerance
// of check_node(), and beyond it; an infinite capacity
TEST(FlowCornersDouble, CheckNodeCapacitiesWithItsTolerance)
{
  for (const double over : {0.0, 1e-12, 1e-6})
    {
      Cap_Net_Of<double> net;
      auto a = net.insert_node();
      auto b = net.insert_node(1.0);
      auto t = net.insert_node();
      net.insert_arc(a, b, 5, 1 + over);
      net.insert_arc(b, t, 5, 1 + over);
      EXPECT_EQ(net.check_node_capacities(), over < 1e-9) << over;
    }

  Cap_Net_Of<double> net;
  auto a = net.insert_node();
  auto t = net.insert_node();
  net.insert_arc(a, t, inf, inf);
  EXPECT_TRUE(net.check_node_capacities());
}

// Solve a network of node capacities, update it, free the auxiliary
// network and solve it again, as it was, after a node gets more
// capacity, or from a flow that it had: each algorithm
TYPED_TEST(FlowCorners, TheAuxiliaryNetworkGoesOnFromTheFlow)
{
  using F = TypeParam;
  using Aux = typename Cap_Net_Of<F>::Aux_Net;
  with_each_max_flow<Aux>([] (const char * name, auto max_flow)
    {
      const auto solve = [&] (Cap_Net_Of<F> & net)
        {
          auto aux = net.compute_aux_net();
          const F value = max_flow(*aux);
          net.update();
          net.free_aux_net();
          EXPECT_TRUE(net.check_network()) << name;
          EXPECT_TRUE(net.check_node_capacities()) << name;
          return value;
        };

      {
        Cap_Net_Of<F> net;
        auto s = net.insert_node(F(5));
        auto t = net.insert_node(F(5));
        net.insert_arc(s, t, 5, 0);
        EXPECT_EQ(solve(net), F(5)) << name;
        EXPECT_EQ(solve(net), F(5)) << name << ", again";
      }
      {
        Cap_Net_Of<F> net;
        auto s = net.insert_node(F(100));
        auto m = net.insert_node(F(3));
        auto t = net.insert_node(F(100));
        net.insert_arc(s, m, 10, 0);
        net.insert_arc(m, t, 10, 0);
        EXPECT_EQ(solve(net), F(3)) << name;
        net.set_node_cap(m, F(8));
        EXPECT_EQ(solve(net), F(8)) << name << ", with more capacity";
      }
      {
        Cap_Net_Of<F> net;
        auto s = net.insert_node(F(5));
        auto m = net.insert_node(F(5));
        auto t = net.insert_node(F(5));
        net.insert_arc(s, m, 5, 2);
        net.insert_arc(m, t, 5, 2);
        EXPECT_EQ(solve(net), F(5)) << name << ", from a flow of 2";
      }
    });
}

// Random networks of node capacities, solved, with a node that gets
// another capacity, not below its flow, and solved again: the value of a
// network with the same capacities and no flow
TYPED_TEST(FlowCorners, TheAuxiliaryNetworkAgainstAFreshOne)
{
  using F = TypeParam;
  using Net = Cap_Net_Of<F>;
  std::mt19937 random(2026);
  const auto number = [&] (int n) { return static_cast<int>(random() % static_cast<unsigned>(n)); };

  for (int round = 0; round < 300; ++round)
    {
      const int n = 3 + number(4);
      DynArray<int> node_cap;
      DynArray<int> from, to, arc_cap;
      for (int i = 0; i < n; ++i)
        node_cap.append(number(5));
      for (int i = 1; i + 1 < n; ++i) // every node between the two ends
        {
          from.append(0), to.append(i), arc_cap.append(number(5));
          from.append(i), to.append(n - 1), arc_cap.append(number(5));
        }
      for (int k = number(5); k > 0; --k)
        if (const int i = 1 + number(n - 2), j = 1 + number(n - 2); i < j)
          from.append(i), to.append(j), arc_cap.append(number(5));

      const auto build = [&] (Net & net, DynArray<typename Net::Node *> & p)
        {
          for (int i = 0; i < n; ++i)
            p.append(net.insert_node(F(node_cap(i))));
          for (size_t k = 0; k < from.size(); ++k)
            net.insert_arc(p(from(k)), p(to(k)), F(arc_cap(k)), 0);
        };
      const auto solve = [] (Net & net)
        {
          auto aux = net.compute_aux_net();
          const F value = dinic_maximum_flow(*aux);
          net.update();
          net.free_aux_net();
          return value;
        };

      Net net;
      DynArray<typename Net::Node *> p;
      build(net, p);
      (void) solve(net);
      const int changed = number(n);
      const F through = std::max(net.get_in_flow(p(changed)), net.get_out_flow(p(changed)));
      node_cap(changed) = std::max(static_cast<int>(through), number(6));
      net.set_node_cap(p(changed), F(node_cap(changed)));

      Net fresh;
      DynArray<typename Net::Node *> q;
      build(fresh, q);
      EXPECT_EQ(solve(net), solve(fresh)) << round;
      EXPECT_TRUE(net.check_network() or net.esize() == 0) << round;
      EXPECT_TRUE(net.check_node_capacities()) << round;
    }
}

// A flow through a node above its capacity is refused, and the network
// stays as it was, with its cookies; one above it only by rounding takes
// the capacity
TYPED_TEST(FlowCorners, AFlowAboveTheCapacityOfANode)
{
  using F = TypeParam;
  Cap_Net_Of<F> net;
  auto s = net.insert_node();
  auto m = net.insert_node();
  auto t = net.insert_node();
  auto a = net.insert_arc(s, m, 5, 2);
  auto b = net.insert_arc(m, t, 5, 2);
  m->max_cap = 1; // after its arcs got their flow
  for (auto p : {s, m, t})
    NODE_COOKIE(p) = p;
  ARC_COOKIE(a) = a;
  ARC_COOKIE(b) = b;
  EXPECT_THROW((void) net.compute_aux_net(), std::overflow_error);
  EXPECT_FALSE(net.has_aux_net());
  for (auto p : {s, m, t})
    EXPECT_EQ(NODE_COOKIE(p), p);
  EXPECT_EQ(ARC_COOKIE(a), a);
  EXPECT_EQ(ARC_COOKIE(b), b);

  net.reset_flows();
  auto aux = net.compute_aux_net();
  EXPECT_EQ(dinic_maximum_flow(*aux), F(1));
}

// An infinite flow through nodes without a limit, by default or by an
// infinite capacity: the auxiliary network has it, and gives it back
TEST(FlowCornersDouble, AnInfiniteFlowThroughNodesWithoutALimit)
{
  for (const bool by_default : {false, true})
    with_each_max_flow<Cap_Net_Of<double>::Aux_Net>([by_default] (const char * name, auto max_flow)
      {
        Cap_Net_Of<double> net;
        auto s = net.insert_node();
        auto m = by_default ? net.insert_node() : net.insert_node(inf);
        auto t = net.insert_node();
        auto a = net.insert_arc(s, m, inf, inf);
        auto b = net.insert_arc(m, t, inf, inf);
        ASSERT_TRUE(net.check_network() and net.check_node_capacities());
        auto aux = net.compute_aux_net();
        EXPECT_TRUE(aux->check_network()) << name;
        EXPECT_EQ(max_flow(*aux), inf) << name;
        net.update();
        EXPECT_EQ(a->flow, inf) << name;
        EXPECT_EQ(b->flow, inf) << name;
        EXPECT_EQ(m->in_flow, inf) << name;
        EXPECT_TRUE(net.check_network()) << name;
      });
}

TEST(FlowCornersDouble, AFlowAboveTheCapacityOfANodeByRounding)
{
  Cap_Net_Of<double> net;
  auto s = net.insert_node();
  auto m = net.insert_node(1.0);
  auto t = net.insert_node();
  net.insert_arc(s, m, 5, 1 + 1e-12);
  net.insert_arc(m, t, 5, 1 + 1e-12);
  ASSERT_NE(net.compute_aux_net(), nullptr);
  auto node_arc = static_cast<Cap_Net_Of<double>::Aux_Net::Arc *>(NODE_COOKIE(m));
  EXPECT_EQ(node_arc->flow, 1.0);
  EXPECT_EQ(node_arc->cap, 1.0);
}

// The flow of the node is the larger of its two sides, which rounding may
// leave apart
TEST(FlowCornersDouble, TheFlowOfANodeIsThatOfItsLargerSide)
{
  for (const bool larger_in : {false, true})
    {
      Cap_Net_Of<double> net;
      auto m = net.insert_node(3.0);
      net.insert_arc(net.insert_node(), m, 5, larger_in ? 1 + 1e-12 : 1.0);
      net.insert_arc(m, net.insert_node(), 5, larger_in ? 1.0 : 1 + 1e-12);
      (void) net.compute_aux_net();
      EXPECT_EQ(static_cast<Cap_Net_Of<double>::Aux_Net::Arc *>(NODE_COOKIE(m))->flow, 1 + 1e-12) << larger_in;
    }
}

// Nodes without a limit do not limit the auxiliary network, whatever flow
// the network has: neither by their capacity, nor by a sum that is above
// the largest number
TEST(FlowCornersDouble, ANodeWithoutALimitHasAnInfiniteArc)
{
  using Net = Cap_Net_Of<double>;
  with_each_max_flow<Net::Aux_Net>([] (const char * name, auto max_flow)
      {
        for (const double flow : {0.0, 1.0})
          {
            Net net;
            auto s = net.insert_node();
            auto t = net.insert_node();
            auto a = net.insert_arc(s, t, inf, flow);
            auto aux = net.compute_aux_net();
            EXPECT_EQ(static_cast<Net::Aux_Net::Arc *>(NODE_COOKIE(s))->cap, inf);
            EXPECT_EQ(s->max_cap, std::numeric_limits<double>::max());
            EXPECT_EQ(max_flow(*aux), inf) << name << ' ' << flow;
            net.update();
            EXPECT_EQ(a->flow, inf) << name << ' ' << flow;
            EXPECT_NO_THROW(net.set_node_cap(s, s->max_cap)); // no limit still
            EXPECT_THROW(net.set_node_cap(s, 1e300), std::overflow_error);
          }
        for (const double flow : {0.0, 1.0}) // two infinite arcs meet in m
          {
            Net net;
            auto s = net.insert_node();
            auto m = net.insert_node();
            auto t = net.insert_node();
            for (int i = 0; i < 2; ++i)
              {
                auto x = net.insert_node();
                net.insert_arc(s, x, inf, flow);
                net.insert_arc(x, m, inf, flow);
              }
            auto out = net.insert_arc(m, t, 3, 2 * flow);
            auto aux = net.compute_aux_net();
            EXPECT_EQ(max_flow(*aux), 3) << name << ' ' << flow;
            net.update();
            EXPECT_EQ(out->flow, 3) << name << ' ' << flow;
            EXPECT_TRUE(net.check_network()) << name << ' ' << flow;
          }
      });
}

// Each allocation fails, with all those after it, also those of what
// cleans: there is no auxiliary network, and another call makes one
TEST(FlowCornersAux, ACompute_aux_netWithoutMemoryLeavesNone)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  size_t failures = 0;
  for (bool thrown = true; thrown; )
    {
      Cap_Net_Of<double> net;
      auto s = net.insert_node();
      auto m = net.insert_node(2.0);
      auto t = net.insert_node();
      net.insert_arc(s, m, 5, 1);
      net.insert_arc(m, t, 5, 1);
      net.insert_arc(s, t, 5, 1);
      NODE_COOKIE(m) = &failures;
      thrown = false;
      try
        {
          const Fail_From fail(failures + 1);
          (void) net.compute_aux_net();
        }
      catch (const std::bad_alloc &)
        {
          thrown = true;
          ++failures;
        }
      if (not thrown)
        break;
      EXPECT_FALSE(net.has_aux_net()) << failures;
      EXPECT_EQ(NODE_COOKIE(m), &failures) << failures;
      if (not net.has_aux_net())
        {
          EXPECT_NO_THROW((void) net.compute_aux_net()) << failures;
        }
    }
  EXPECT_GE(failures, 10u);
}

// A compute_aux_net() that fails at each of its allocations leaves the
// cookies of the network as they were; one that ends maps each node to
// the arc of its capacity and each arc to its image, and back
TEST(FlowCornersAux, TheCookiesOfACompute_aux_netThatFails)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  for (const int size : {1, 3, 8})
    {
      size_t failure = 1;
      for (;; ++failure)
        {
          Cap_Net_Of<double> net;
          DynArray<Cap_Net_Of<double>::Node *> p;
          DynArray<Cap_Net_Of<double>::Arc *> arcs;
          for (int i = 0; i <= size; ++i)
            p.append(net.insert_node(4.0));
          for (int i = 0; i < size; ++i)
            arcs.append(net.insert_arc(p(i), p(i + 1), 5, 1));
          p.for_each([] (auto q) { NODE_COOKIE(q) = q; });
          arcs.for_each([] (auto a) { ARC_COOKIE(a) = a; });

          Cap_Net_Of<double>::Aux_Net * aux = nullptr;
          try
            {
              Fail_At fail(failure);
              aux = net.compute_aux_net();
            }
          catch (const std::bad_alloc &)
            {
              EXPECT_FALSE(net.has_aux_net());
              p.for_each([&] (auto q) { EXPECT_EQ(NODE_COOKIE(q), q) << size << ' ' << failure; });
              arcs.for_each([&] (auto a) { EXPECT_EQ(ARC_COOKIE(a), a) << size << ' ' << failure; });
              continue;
            }

          using Aux_Arc = Cap_Net_Of<double>::Aux_Net::Arc;
          p.for_each([&] (auto q)
            {
              auto arc = static_cast<Aux_Arc *>(NODE_COOKIE(q));
              EXPECT_TRUE(arc->get_info());
              EXPECT_EQ(ARC_COOKIE(arc), q);
              EXPECT_EQ(arc->flow, 1.0);
              EXPECT_EQ(NODE_COOKIE(aux->get_src_node(arc)), nullptr);
            });
          arcs.for_each([&] (auto a)
            {
              auto arc = static_cast<Aux_Arc *>(ARC_COOKIE(a));
              EXPECT_FALSE(arc->get_info());
              EXPECT_EQ(ARC_COOKIE(arc), a);
              EXPECT_EQ(arc->flow, 1.0);
            });
          break;
        }
      EXPECT_GT(failure, static_cast<size_t>(3*size)) << size;
    }
}

namespace
{
  /// A network of a user: a graph with its own source and sink, without the
  /// sets of sources and sinks, nor the residual arcs, of those of Aleph
  struct Own_Net : public Array_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, double>>
  {
    using Flow_Type = double;
    Node * s = insert_node();
    Node * t = insert_node();
    Node * get_source() const { return s; }
    Node * get_sink() const { return t; }
    bool is_single_source() const { return true; }
    bool is_single_sink() const { return true; }
    double flow_value() const { return search_arc(s, t)->flow; }
  };
  static_assert(FlowNetwork<Own_Net>);

  /// The same with the sets of its source and sink, and no get_out_flow()
  struct Own_Net_With_Sets : public Own_Net
  {
    DynList<Node *> sources, sinks;
    Own_Net_With_Sets() { sources.append(s); sinks.append(t); }
    const DynList<Node *> & get_src_nodes() const { return sources; }
    const DynList<Node *> & get_sink_nodes() const { return sinks; }
  };
  static_assert(FlowNetwork<Own_Net_With_Sets>);

  /// An arc of a user whose is_residual() is no condition
  struct Own_Arc : public Net_Arc<Empty_Class, double>
  {
    using Net_Arc<Empty_Class, double>::Net_Arc;
    enum class State { No, Yes, Unknown };
    State is_residual() const { return State::Yes; }
    Own_Arc * dup = nullptr;
  };
}

TEST(FlowCornersDouble, TheStatisticsOfANetworkOfAUser)
{
  Own_Net net;
  auto a = net.insert_arc(net.s, net.t);
  a->cap = 2;
  a->flow = 1;
  const auto stats = compute_flow_statistics(net);
  EXPECT_EQ(stats.total_flow, 1);
  EXPECT_EQ(stats.utilization, 0.5);

  Own_Net_With_Sets other;
  auto b = other.insert_arc(other.s, other.t);
  b->cap = 2;
  b->flow = 1;
  EXPECT_EQ(compute_flow_statistics(other).total_flow, 1);
}

// A flow of two sources, or to two sinks, that has not reached the sinks
// yet: what leaves the sources
TYPED_TEST(FlowCorners, TheStatisticsOfAFlowThatIsNotComplete)
{
  using F = TypeParam;
  for (const bool sinks : {false, true})
    {
      Net_Of<F> net;
      auto m = net.insert_node();
      net.insert_arc(net.insert_node(), m, 2, 1);
      if (not sinks)
        net.insert_arc(net.insert_node(), m, 2, 1);
      net.insert_arc(m, net.insert_node(), 4, 0);
      if (sinks)
        net.insert_arc(m, net.insert_node(), 4, 0);
      EXPECT_FALSE(net.check_network());
      EXPECT_EQ(compute_flow_statistics(net).total_flow, sinks ? F(1) : F(2));
    }
}

// A sink without a source: a cycle with an arc to it, of no flow
TYPED_TEST(FlowCorners, TheStatisticsWithoutASource)
{
  using F = TypeParam;
  Net_Of<F> net;
  auto x = net.insert_node();
  auto y = net.insert_node();
  net.insert_arc(x, y, 2, 1);
  net.insert_arc(y, x, 2, 1);
  net.insert_arc(y, net.insert_node(), 2, 0);
  ASSERT_TRUE(net.get_src_nodes().is_empty());
  EXPECT_EQ(compute_flow_statistics(net).total_flow, F(0));
}

// The statistics of a network of several sources or sinks, of one of
// each, and of cycles alone
TYPED_TEST(FlowCorners, TheStatisticsOfAnyNetwork)
{
  using F = TypeParam;
  {
    Net_Of<F> net;
    auto a = net.insert_node();
    auto b = net.insert_node();
    auto t = net.insert_node();
    net.insert_arc(a, t, 3, 2);
    net.insert_arc(b, t, 5, 1);
    const auto stats = compute_flow_statistics(net);
    EXPECT_EQ(stats.total_flow, F(3));
    EXPECT_DOUBLE_EQ(stats.utilization, 3.0/8);
  }
  {
    Net_Of<F> net;
    auto s = net.insert_node();
    auto a = net.insert_node();
    auto b = net.insert_node();
    net.insert_arc(s, a, 3, 2);
    net.insert_arc(s, b, 5, 1);
    const auto stats = compute_flow_statistics(net);
    EXPECT_EQ(stats.total_flow, F(3));
  }
  {
    Net_Of<F> net;
    auto s = net.insert_node();
    auto t = net.insert_node();
    net.insert_arc(s, t, 4, 1);
    EXPECT_EQ(compute_flow_statistics(net).total_flow, F(1));
  }
  {
    Net_Of<F> net; // a source, and no sink: it feeds a cycle
    auto s = net.insert_node();
    auto a = net.insert_node();
    auto b = net.insert_node();
    net.insert_arc(s, a, 2, 1);
    net.insert_arc(a, b, 2, 1);
    net.insert_arc(b, a, 2, 1);
    EXPECT_EQ(compute_flow_statistics(net).total_flow, F(0));
  }
  {
    Net_Of<F> net; // no source, no sink
    auto a = net.insert_node();
    auto b = net.insert_node();
    net.insert_arc(a, b, 2, 1);
    net.insert_arc(b, a, 2, 1);
    EXPECT_EQ(compute_flow_statistics(net).total_flow, F(0));
  }
}

TEST(FlowCornersDouble, TheResidualFilterOfANetworkOfAUser)
{
  Own_Net net;
  auto a = net.insert_arc(net.s, net.t);
  a->cap = 2;
  for (const double flow : {0.0, 1.0, 2.0})
    {
      a->flow = flow;
      EXPECT_EQ(Res_F<Own_Net>()(a), flow < 2);
    }

  using Net = Net_Graph<Net_Node<Empty_Class>, Own_Arc>;
  Net other;
  auto s = other.insert_node(), t = other.insert_node();
  auto b = other.insert_arc(s, t, 2, 2);
  b->dup = other.insert_arc(t, s, 2, 1);
  EXPECT_FALSE(Res_F<Net>()(b)); // by its own capacity and flow
  EXPECT_TRUE(Res_F<Net>()(b->dup));
}

// An arc of a residual network that is not the reverse one goes by its own
// slack, whatever its `dup` carries
TEST(FlowCornersDouble, TheResidualFilterOfAnArcWithDup)
{
  using Rnet = PP_Res_Net<Net_Of<double>>;
  Net_Of<double> net;
  auto image = net.insert_arc(net.insert_node(), net.insert_node(), 2, 1);
  Rnet rnet;
  auto s = rnet.insert_node(), t = rnet.insert_node();
  auto a = rnet.insert_arc(s, t);
  auto dup = rnet.insert_arc(t, s);
  a->img = image;
  a->cap = dup->cap = 2;
  a->dup = dup;
  dup->dup = a;
  for (const double flow : {0.0, 1.0, 2.0})
    for (const double other : {0.0, 1.0})
      {
        a->flow = flow;
        dup->flow = other;
        EXPECT_EQ(Res_F<Rnet>()(a), flow < 2) << other;
        EXPECT_EQ(Res_F<Rnet>()(dup), flow > 0) << other;
      }
}

// The reverse arc of the residual network of the preflows has what its
// arc carries, also for an infinite capacity; the arc, what it has left
TYPED_TEST(FlowCorners, TheResidualFilterOfThePreflows)
{
  using F = TypeParam;
  using Net = Net_Of<F>;
  using Rnet = PP_Res_Net<Net>;
  DynArray<std::pair<F, F>> arcs;
  for (const int flow : {0, 1, 3})
    arcs.append({F(3), F(flow)});
  if constexpr (std::numeric_limits<F>::has_infinity)
    for (const F flow : {F(0), F(1), std::numeric_limits<F>::infinity()})
      arcs.append({std::numeric_limits<F>::infinity(), flow});

  for (const auto & [cap, flow] : arcs)
    {
      Net net;
      auto s = net.insert_node();
      auto t = net.insert_node();
      net.insert_arc(s, t, cap, flow);
      auto [rnet, rs, rt] = preflow_create_residual_net(net);
      Res_F<Rnet> filter;
      size_t seen = 0;
      for (typename Rnet::Arc_Iterator it(rnet); it.has_curr(); it.next_ne())
        {
          auto r = it.get_curr();
          ++seen;
          if (r->is_residual())
            EXPECT_EQ(filter(r), flow > F(0)) << cap << ' ' << flow;
          else
            EXPECT_EQ(filter(r), cap > flow) << cap << ' ' << flow;
        }
      EXPECT_EQ(seen, 2u);
      (void) rs, (void) rt;
    }
}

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

// A network whose source is its sink, a node without arcs, beside a
// node with a loop or alone: each algorithm ends with no flow
TYPED_TEST(FlowCorners, TheSourceIsTheSink)
{
  using F = TypeParam;
  using Net = Net_Of<F>;
  with_each_max_flow<Net>([] (const char * name, auto max_flow)
    {
      for (const bool loop : {false, true})
        {
          Net net;
          net.insert_node();
          if (loop)
            {
              auto b = net.insert_node();
              net.insert_arc(b, b, 1, 0);
            }
          ASSERT_EQ(net.get_source(), net.get_sink());
          EXPECT_EQ(max_flow(net), F(0)) << name << ' ' << loop;
        }
    });
}

// An infinite flow taken back by an infinite slack is zero, and by a finite
// one stays infinite: a path backwards, a decrementing path, and an
// augmenting one that is undone
TEST(FlowCornersDouble, AnInfiniteFlowGoesBack)
{
  for (const double slack : {inf, 3.0})
    {
      Net_Of<double> net;
      auto s = net.insert_node();
      auto t = net.insert_node();
      auto a = net.insert_arc(s, t, inf, inf);
      const double left = slack == inf ? 0 : inf;

      net.Infinity = slack == inf ? std::numeric_limits<double>::max() : slack;
      Path<Net_Of<double>> back(net, t);
      back.append(a);
      EXPECT_EQ(increase_flow(net, back), slack);
      EXPECT_EQ(a->flow, left);

      a->flow = inf;
      DynList<Parc<Net_Of<double>>> semi;
      semi.append(std::make_tuple(a, false));
      increase_flow(net, semi, slack);
      EXPECT_EQ(a->flow, left);

      a->flow = inf;
      DynList<Parc<Net_Of<double>>> forward;
      forward.append(std::make_tuple(a, true));
      decrease_flow(net, forward, slack);
      EXPECT_EQ(a->flow, left);
    }
}

// Networks of infinite capacities whose augmenting paths go back through an
// arc: with an infinite circulation before, or without any flow. The
// preflows do not take an infinite flow before
TEST(FlowCornersDouble, AugmentingBackThroughInfiniteArcs)
{
  using Net = Net_Of<double>;
  for (const int kind : {0, 1, 2, 3})
    with_each_max_flow<Net>([kind] (const char * name, auto max_flow)
      {
        const std::string_view algorithm(name);
        if (kind != 3 and (algorithm == "hlpp" or algorithm.ends_with("preflow")))
          return;
        Net net;
        auto s = net.insert_node();
        auto t = net.insert_node();
        auto x = net.insert_node();
        auto y = net.insert_node();
        if (kind == 3) // two routes that cross
          {
            auto w = net.insert_node();
            auto z = net.insert_node();
            net.insert_arc(s, x, inf, 0);
            net.insert_arc(x, y, inf, 0);
            net.insert_arc(y, t, inf, 0);
            net.insert_arc(s, w, inf, 0);
            net.insert_arc(w, y, inf, 0);
            net.insert_arc(x, z, inf, 0);
            net.insert_arc(z, t, inf, 0);
          }
        else
          {
            const double cap = kind == 2 ? 3 : inf;
            net.insert_arc(s, x, cap, 0);
            net.insert_arc(y, x, inf, inf);
            net.insert_arc(x, y, inf, inf);
            if (kind == 1)
              net.insert_arc(x, y, inf, 0);
            net.insert_arc(y, t, cap, 0);
          }
        ASSERT_TRUE(net.check_network());
        EXPECT_EQ(max_flow(net), kind == 2 ? 3 : inf) << name << ' ' << kind;
        EXPECT_TRUE(net.check_network()) << name << ' ' << kind;
      });
}

// An arc of infinite capacity has an infinite slack, which is not the
// largest number: the searches of a semi-path and increase_flow() give
// it, unless a finite arc bounds it, or the network bounds it by its
// Infinity
TEST(FlowCornersDouble, AnInfiniteSlack)
{
  for (const bool depth : {false, true})
    for (const double other : {inf, 3.0})
      {
        Net_Of<double> net;
        auto s = net.insert_node();
        auto m = net.insert_node();
        auto t = net.insert_node();
        net.insert_arc(s, m, inf, 0);
        net.insert_arc(m, t, other, 0);
        for (const double slack : {0.0, 3.0, inf})
          {
            auto path = depth ? find_aumenting_semi_path_dfs(net, slack)
                              : find_aumenting_semi_path_bfs(net, slack);
            EXPECT_EQ(std::get<0>(path), slack <= other) << depth << ' ' << other << ' ' << slack;
            EXPECT_TRUE(not std::get<0>(path) or std::get<1>(path) == other)
              << depth << ' ' << other << ' ' << slack << ' ' << std::get<1>(path);
          }
      }

  for (const double bound : {std::numeric_limits<double>::max(), 10.0})
    for (const double other : {inf, 3.0})
      {
        Net_Of<double> net;
        auto s = net.insert_node();
        auto m = net.insert_node();
        auto t = net.insert_node();
        auto a = net.insert_arc(s, m, inf, 0);
        auto b = net.insert_arc(m, t, other, 0);
        net.Infinity = bound;
        Path<Net_Of<double>> path(net, s);
        path.append(a);
        path.append(b);
        const double expected = std::min(other, bound == 10.0 ? 10.0 : inf);
        EXPECT_EQ(increase_flow(net, path), expected) << bound << ' ' << other;
        EXPECT_EQ(a->flow, expected);
        EXPECT_EQ(b->flow, expected);
      }
}

// An integer flow has no infinity: its largest number is the bound
TEST(FlowCornersInt, TheLargestNumberIsTheSlack)
{
  constexpr int max = std::numeric_limits<int>::max();
  Net_Of<int> net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto a = net.insert_arc(s, t, max, 0);
  auto found = find_aumenting_semi_path_bfs(net, max);
  EXPECT_TRUE(std::get<0>(found));
  EXPECT_EQ(std::get<1>(found), max);
  Path<Net_Of<int>> path(net, s);
  path.append(a);
  EXPECT_EQ(increase_flow(net, path), max);
}

// A cycle of infinite flow apart from the path, of one arc or two, or on
// the path; a path of infinite flow; and a finite cycle: the
// decomposition ends, with each of them
TEST(FlowCornersDouble, TheDecompositionOfInfiniteFlows)
{
  struct Case
  {
    int kind;
    size_t paths, cycles;
    double path_flow, cycle_flow;
  };
  for (const Case c : {Case{0, 1, 1, 1, inf}, Case{1, 1, 1, 1, inf}, Case{2, 1, 1, 1, inf},
                       Case{3, 1, 0, inf, 0}, Case{4, 1, 1, 1, 2}})
    {
      Net_Of<double> net;
      auto s = net.insert_node();
      auto a = net.insert_node();
      auto t = net.insert_node();
      net.insert_arc(s, a, c.kind == 3 ? inf : 1, c.kind == 3 ? inf : 1);
      net.insert_arc(a, t, c.kind == 3 ? inf : 1, c.kind == 3 ? inf : 1);
      if (c.kind == 0) // a loop apart
        {
          auto x = net.insert_node();
          net.insert_arc(x, x, inf, inf);
        }
      else if (c.kind == 1 or c.kind == 4) // two arcs apart
        {
          auto x = net.insert_node();
          auto y = net.insert_node();
          const double flow = c.kind == 1 ? inf : 2;
          net.insert_arc(x, y, flow, flow);
          net.insert_arc(y, x, flow, flow);
        }
      else if (c.kind == 2) // on the path
        {
          auto x = net.insert_node();
          net.insert_arc(a, x, inf, inf);
          net.insert_arc(x, a, inf, inf);
        }

      const auto result = decompose_flow(net);
      ASSERT_EQ(result.paths.size(), c.paths) << c.kind;
      ASSERT_EQ(result.cycles.size(), c.cycles) << c.kind;
      EXPECT_EQ(result.paths.get_first().flow, c.path_flow) << c.kind;
      EXPECT_TRUE(c.cycles == 0 or result.cycles.get_first().flow == c.cycle_flow) << c.kind;
    }
}

// The lists of the arcs and of the nodes next to a node allocate: they
// let a failure out, which their noexcept turned into the end of the
// program
TEST(FlowCornersLists, TheListsOfANodeMayFail)
{
  using Net = Net_Of<double>;
  Net net;
  auto s = net.insert_node();
  auto m = net.insert_node();
  auto t = net.insert_node();
  net.insert_arc(s, m, 1, 0);
  net.insert_arc(m, t, 1, 0);
  EXPECT_FALSE(noexcept(net.out_arcs(m)));
  EXPECT_FALSE(noexcept(net.in_arcs(m)));
  EXPECT_FALSE(noexcept(net.out_nodes(m)));
  EXPECT_FALSE(noexcept(net.in_nodes(m)));

  EXPECT_EQ(net.out_arcs(m).size(), 1u);
  EXPECT_EQ(net.in_arcs(m).size(), 1u);
  EXPECT_EQ(net.out_nodes(m).get_first(), t);
  EXPECT_EQ(net.in_nodes(m).get_first(), s);

  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  {
    Fail_At fail(1);
    EXPECT_THROW((void) net.out_arcs(m), std::bad_alloc);
  }
  {
    Fail_At fail(1);
    EXPECT_THROW((void) net.in_nodes(m), std::bad_alloc);
  }
}

// A chain of 8 nodes whose flow fills it, with an empty arc inserted before
// it and two after it: HLPP goes on from that flow to the maximum one, that
// of the least of the 64 cuts. It counted a full arc of the chain as open,
// and not the way back through it, so that 10 networks lost a unit
TYPED_TEST(FlowCorners, HlppGoesOnFromTheFlowOfAChain)
{
  using Net = Net_Of<TypeParam>;
  constexpr int n = 8;
  DynArray<std::pair<int, int>> ahead; // the arcs that go forward
  for (int i = 0; i < n - 1; ++i)
    for (int j = i + 1; j < n; ++j)
      ahead.append({i, j});

  for (size_t x = 0; x < ahead.size(); ++x)
    for (size_t y = 0; y < ahead.size(); ++y)
      for (size_t z = y + 1; z < ahead.size(); ++z)
        {
          Net net;
          typename Net::Node * p[n];
          for (auto & q : p)
            q = net.insert_node();
          net.insert_arc(p[ahead(x).first], p[ahead(x).second], 1);
          for (int i = n - 2; i >= 0; --i)
            net.insert_arc(p[i], p[i + 1], 1, 1);
          for (const size_t a : {y, z})
            net.insert_arc(p[ahead(a).first], p[ahead(a).second], 1);

          int least = n * n;
          for (int code = 0; code < 1 << (n - 2); ++code)
            {
              const int side = 1 | code << 1; // the nodes with the source
              auto crosses = [&] (const std::pair<int, int> & a) -> int
                { return (side >> a.first & 1) and not (side >> a.second & 1); };
              int cut = crosses(ahead(x)) + crosses(ahead(y)) + crosses(ahead(z));
              for (int i = 0; i < n - 1; ++i)
                cut += crosses({i, i + 1});
              least = std::min(least, cut);
            }
          ASSERT_EQ(hlpp_maximum_flow(net), TypeParam(least)) << x << ' ' << y << ' ' << z;
          ASSERT_TRUE(net.check_network());
        }
}

namespace
{
  // Checks the cut that min_cut() gives with an algorithm: it sets the
  // source and the sink apart, its lists are those of the arcs between the
  // two sides, and the flow fills those that go and leaves empty those that
  // come back
  template <template <class> class Maxflow, class N>
  void check_cut(N & net, const double value)
  {
    DynSetTree<typename N::Node *> vs, vt;
    DynList<typename N::Arc *> cuts, cutt;
    const double got = (min_cut<N, Maxflow>(net, vs, vt, cuts, cutt));
    ASSERT_TRUE(vs.contains(net.get_source()) and vt.contains(net.get_sink()));
    ASSERT_EQ(vs.size() + vt.size(), net.get_num_nodes());

    double capacity = 0;
    size_t go = 0, come = 0;
    for (Arc_Iterator<N> it(net); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr_ne();
        const bool from = vs.contains(net.get_src_node(a)), to = vs.contains(net.get_tgt_node(a));
        if (from and not to)
          {
            ++go;
            capacity += a->cap;
            EXPECT_EQ(a->flow, a->cap);
          }
        else if (to and not from)
          {
            ++come;
            EXPECT_EQ(a->flow, 0);
          }
      }
    EXPECT_EQ(cuts.size(), go);
    EXPECT_EQ(cutt.size(), come);
    if (value == inf)
      {
        EXPECT_EQ(got, inf);
        EXPECT_EQ(capacity, inf);
        return;
      }
    EXPECT_NEAR(got, value, 1e-12);
    EXPECT_NEAR(capacity, value, 1e-12);
  }

  // The networks of 4 nodes, of one source and one sink, whose six arcs
  // are absent, or have a capacity of 0.1, 0.4 or infinity: the cut of an
  // algorithm in each one, against the least of the four cuts
  template <template <class> class Maxflow>
  void check_every_cut()
  {
    using Net = Net_Of<double>;
    constexpr int from[] = {0, 0, 0, 1, 1, 2}, to[] = {1, 2, 3, 2, 3, 3};
    constexpr double caps[] = {0, 0.1, 0.4, inf};
    size_t networks = 0, infinite = 0;
    for (int code = 0; code < 1 << 12; ++code)
      {
        double cap[6];
        int in[4] = {0, 0, 0, 0}, out[4] = {0, 0, 0, 0};
        for (int i = 0; i < 6; ++i)
          if ((cap[i] = caps[code >> 2 * i & 3]) > 0)
            {
              ++out[from[i]];
              ++in[to[i]];
            }
        if (out[0] * in[1] * out[1] * in[2] * out[2] * in[3] == 0)
          continue; // another source, or another sink

        double least = inf;
        for (int side = 1; side < 8; side += 2)
          {
            double cut = 0;
            for (int i = 0; i < 6; ++i)
              if ((side >> from[i] & 1) and not (side >> to[i] & 1))
                cut += cap[i];
            least = std::min(least, cut);
          }

        Net net;
        Net::Node * p[4];
        for (auto & q : p)
          q = net.insert_node();
        for (int i = 0; i < 6; ++i)
          if (cap[i] > 0)
            net.insert_arc(p[from[i]], p[to[i]], cap[i]);
        ++networks;
        infinite += least == inf;
        SCOPED_TRACE(code);
        check_cut<Maxflow>(net, least);
        if (::testing::Test::HasFailure())
          return;
      }
    EXPECT_GT(networks, 1000u);
    EXPECT_GT(infinite, 100u);
  }
}

// With an infinite maximum flow the preflows fill one path only, and with
// a finite one they leave 0.5 - 0.4, an ulp below 0.1, in an arc of 0.1:
// the sink was then on the side of the source, and the cut had no arcs
TEST(FlowCornersCuts, TheHeapPreflowSetsTheEndsApart) { check_every_cut<Heap_Preflow_Maximum_Flow>(); }
TEST(FlowCornersCuts, TheFifoPreflowSetsTheEndsApart) { check_every_cut<Fifo_Preflow_Maximum_Flow>(); }
TEST(FlowCornersCuts, TheRandomPreflowSetsTheEndsApart) { check_every_cut<Random_Preflow_Maximum_Flow>(); }
TEST(FlowCornersCuts, HlppSetsTheEndsApart) { check_every_cut<HLPP_Maximum_Flow>(); }
TEST(FlowCornersCuts, TheShortestPathsSetTheEndsApart) { check_every_cut<Edmonds_Karp_Maximum_Flow>(); }
TEST(FlowCornersCuts, DinicSetsTheEndsApart) { check_every_cut<Dinic_Maximum_Flow>(); }

namespace
{
  template <template <class> class Maxflow>
  void check_the_cut_goes_back()
  {
    Cap_Net_Of<double> net;
    auto s = net.insert_node(), t = net.insert_node();
    auto a = net.insert_arc(s, t, 0.4), b = net.insert_arc(s, t, 0.1);
    check_cut<Maxflow>(*net.compute_aux_net(), 0.5);
    net.update();
    EXPECT_EQ(a->flow, 0.4);
    EXPECT_EQ(b->flow, 0.1);
    EXPECT_EQ(s->out_flow, 0.5);
    EXPECT_EQ(t->in_flow, 0.5);
  }
}

// The same cut in the auxiliary network of one without limits in its nodes,
// whose arcs of the nodes are infinite: its flow goes back to the network.
// The search of the cut erased the cookies that lead there
TEST(FlowCornersCuts, TheCutOfAnAuxiliaryNetworkGoesBack)
{
  check_the_cut_goes_back<Heap_Preflow_Maximum_Flow>();
  check_the_cut_goes_back<Fifo_Preflow_Maximum_Flow>();
  check_the_cut_goes_back<Random_Preflow_Maximum_Flow>();
  check_the_cut_goes_back<HLPP_Maximum_Flow>();
  check_the_cut_goes_back<Edmonds_Karp_Maximum_Flow>();
  check_the_cut_goes_back<Dinic_Maximum_Flow>();
}

namespace
{
  template <template <class> class Maxflow>
  void check_the_cut_forgets()
  {
    using Net = Net_Of<int>;
    Net net;
    auto s = net.insert_node(), m = net.insert_node(), p = net.insert_node();
    auto q = net.insert_node(), t = net.insert_node();
    net.insert_arc(s, m, 9);
    auto a = net.insert_arc(m, p, 5), b = net.insert_arc(p, q, 3);
    auto c = net.insert_arc(p, m, 1), d = net.insert_arc(q, p, 1); // they come back
    net.insert_arc(q, t, 9);
    DynSetTree<Net::Node *> vs, vt;
    DynList<Net::Arc *> cuts, cutt;
    for (const int cap : {5, 2, 2, 5})
      {
        net.reset();
        net.set_cap(a, cap);
        EXPECT_EQ((min_cut<Net, Maxflow>(net, vs, vt, cuts, cutt)), std::min(cap, 3));
        const bool last = cap == 5; // whether p is with the source
        EXPECT_TRUE(vs.contains(s) and vs.contains(m) and vt.contains(q) and vt.contains(t));
        EXPECT_EQ(vs.size(), last ? 3u : 2u);
        EXPECT_EQ(vt.size(), last ? 2u : 3u);
        EXPECT_EQ(vs.contains(p), last);
        ASSERT_EQ(cuts.size(), 1u);
        EXPECT_EQ(cuts.get_first(), last ? b : a);
        ASSERT_EQ(cutt.size(), 1u);
        EXPECT_EQ(cutt.get_first(), last ? d : c);
      }
  }
}

// The sets and the lists of a cut are used again for another one, of other
// capacities: they kept the nodes of the last one, on its sides
TEST(FlowCornersCuts, TheCutForgetsTheLastOne)
{
  check_the_cut_forgets<Heap_Preflow_Maximum_Flow>();
  check_the_cut_forgets<Fifo_Preflow_Maximum_Flow>();
  check_the_cut_forgets<Random_Preflow_Maximum_Flow>();
  check_the_cut_forgets<HLPP_Maximum_Flow>();
  check_the_cut_forgets<Edmonds_Karp_Maximum_Flow>();
  check_the_cut_forgets<Dinic_Maximum_Flow>();
}

namespace
{
  // Checks that the paths and the cycles of a flow give back that of each arc
  template <class N>
  void check_decomposition(const N & net, const double paths)
  {
    DynMapTree<typename N::Arc *, double> left;
    for (Arc_Iterator<N> it(net); it.has_curr(); it.next_ne())
      left.insert(it.get_curr_ne(), static_cast<double>(it.get_curr_ne()->flow));

    const auto pieces = decompose_flow(net);
    double sent = 0;
    auto take = [&left] (const auto & piece)
      {
        EXPECT_GT(piece.flow, 0);
        EXPECT_EQ(piece.nodes.size(), piece.arcs.size() + 1);
        for (auto it = piece.arcs.get_it(); it.has_curr(); it.next_ne())
          left.find(it.get_curr_ne()) -= static_cast<double>(piece.flow);
      };
    for (auto it = pieces.paths.get_it(); it.has_curr(); it.next_ne())
      {
        take(it.get_curr_ne());
        sent += static_cast<double>(it.get_curr_ne().flow);
      }
    for (auto it = pieces.cycles.get_it(); it.has_curr(); it.next_ne())
      take(it.get_curr_ne());

    EXPECT_NEAR(sent, paths, 1e-9);
    for (Arc_Iterator<N> it(net); it.has_curr(); it.next_ne())
      EXPECT_NEAR(left.find(it.get_curr_ne()), 0, 1e-9) << it.get_curr_ne()->flow;
  }
}

// Two nodes that send all that they receive, 0.9, in three arcs, and 5 that
// go round between them: (0.9 - 0.2) - 0.2 is an ulp below 0.5, and the
// cycle, behind that residue, was lost
TEST(FlowCornersDouble, TheDecompositionKeepsACycleBehindAResidue)
{
  Net_Of<double> net;
  auto s = net.insert_node(), u = net.insert_node(), v = net.insert_node(), t = net.insert_node();
  for (auto p : {u, v})
    {
      net.insert_arc(s, p, 0.9, 0.9);
      for (const double flow : {0.2, 0.2, 0.5})
        net.insert_arc(p, t, flow, flow);
    }
  net.insert_arc(u, v, 5, 5);
  net.insert_arc(v, u, 5, 5);
  check_decomposition(net, 1.8);
}

// Flows at random, sums of paths and of cycles, in units or in tenths, that
// round: their pieces give back the flow of each arc
TYPED_TEST(FlowCorners, TheDecompositionGivesBackEachFlow)
{
  using Net = Net_Of<TypeParam>;
  constexpr TypeParam unit = std::is_integral_v<TypeParam> ? 1 : 10;
  for (unsigned seed = 1; seed <= 1500; ++seed)
    {
      std::mt19937 gen(seed);
      auto random = [&gen] (const int least, const int most)
        { return std::uniform_int_distribution<int>(least, most)(gen); };
      const int n = random(3, 6);
      int flow[6][6] = {};
      int paths = 0;
      for (int walks = random(1, 8); walks > 0; --walks)
        { // a walk without repeated nodes, from the source to the sink, or back to its first node
          int order[6];
          for (int i = 0; i < n; ++i)
            order[i] = i;
          std::shuffle(order + 1, order + n - 1, gen);
          const int amount = random(1, 9), inner = random(0, n - 2);
          if (random(0, 1) == 0)
            {
              paths += amount;
              int last = 0;
              for (int i = 1; i <= inner; ++i)
                {
                  flow[last][order[i]] += amount;
                  last = order[i];
                }
              flow[last][n - 1] += amount;
            }
          else if (inner >= 1)
            for (int i = 1; i <= inner; ++i)
              flow[order[i]][order[i == inner ? 1 : i + 1]] += amount;
        }

      Net net;
      typename Net::Node * p[6];
      for (int i = 0; i < n; ++i)
        p[i] = net.insert_node();
      for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
          if (flow[i][j] > 0)
            net.insert_arc(p[i], p[j], TypeParam(flow[i][j]) / unit, TypeParam(flow[i][j]) / unit);
      for (int i = 1; i < n - 1; ++i)
        { // the inner nodes that no walk takes are no source nor sink
          net.insert_arc(p[0], p[i], 1, 0);
          net.insert_arc(p[i], p[n - 1], 1, 0);
        }
      net.insert_arc(p[0], p[n - 1], 1, 0);
      SCOPED_TRACE(seed);
      check_decomposition(net, static_cast<double>(paths) / static_cast<double>(unit));
      if (this->HasFailure())
        return;
    }
}

// Beside the paths, a flow that goes nowhere makes no cycle, nor stops the search
TYPED_TEST(FlowCorners, TheDecompositionOfAFlowThatStops)
{
  Net_Of<TypeParam> net;
  auto s = net.insert_node(), u = net.insert_node(), v = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, u, 3, 0);
  net.insert_arc(u, t, 3, 2);
  net.insert_arc(u, v, 3, 1);
  net.insert_arc(v, u, 3, 1);
  net.insert_arc(v, t, 3, 3);
  const auto pieces = decompose_flow(net);
  EXPECT_TRUE(pieces.paths.is_empty());
  ASSERT_EQ(pieces.cycles.size(), 1u);
  EXPECT_EQ(pieces.cycles.get_first().flow, TypeParam(1));
}

// The copy of a residual network goes on when the flows of the first one
// change, or when it goes away: its reverse arcs read the flow of the other
// network
TYPED_TEST(FlowCorners, TheCopyOfAResidualNetworkStandsAlone)
{
  using Net = Net_Of<TypeParam>;
  using Rnet = PP_Res_Net<Net>;
  for (const int flow : {0, 2, 5})
    {
      Net net;
      auto s = net.insert_node(), t = net.insert_node();
      auto image = net.insert_arc(s, t, 5, flow);
      Rnet copy, assigned;
      {
        auto made = preflow_create_residual_net(net);
        Rnet & rnet = std::get<0>(made);
        auto a = rnet.get_first_arc();
        auto same = a; // an arc keeps its pair if it is assigned to itself
        *a = *same;
        ASSERT_NE(a->dup, nullptr);
        EXPECT_EQ(typename Rnet::Arc(*a).dup, nullptr);
        copy_graph(copy, rnet, false);
        assigned = rnet;
        for (typename Rnet::Arc_Iterator it(rnet); it.has_curr(); it.next_ne())
          it.get_curr_ne()->flow = it.get_curr_ne()->is_residual() ? 5 : 0;
      }
      for (Rnet * r : {&copy, &assigned})
        {
          size_t seen = 0;
          for (typename Rnet::Arc_Iterator it(*r); it.has_curr(); it.next_ne(), ++seen)
            {
              auto a = it.get_curr_ne();
              EXPECT_EQ(a->dup, nullptr);
              EXPECT_TRUE(a->is_residual() or a->img == image);
              EXPECT_EQ(Res_F<Rnet>()(a), a->is_residual() ? flow > 0 : flow < 5) << flow;
            }
          EXPECT_EQ(seen, 2u);
        }
      const typename Rnet::Arc one(*copy.get_first_arc());
      EXPECT_EQ(one.dup, nullptr);
      EXPECT_EQ(one.img, copy.get_first_arc()->img);
      EXPECT_EQ(one.cap, TypeParam(5));
    }
}

// What a reverse arc has left, the flow of its pair, does not come back
// from cap - flow if the capacity is infinite, or so large that it rounds
// the flow away: 1e18 - (1e18 - 1) is 0. Its copy has it left all the same
TEST(FlowCornersOfDoubles, TheCopyOfAReverseArcKeepsWhatItHasLeft)
{
  using Net = Net_Graph<>;
  using Rnet = PP_Res_Net<Net>;
  for (const double cap : {5.0, 1e16, 1e18, std::numeric_limits<double>::infinity()})
    for (const double flow : {0.0, 1.0, 3.0})
      {
        SCOPED_TRACE(testing::Message() << flow << " of " << cap);
        Net net;
        auto s = net.insert_node(), t = net.insert_node();
        net.insert_arc(s, t, cap, flow);
        auto made = preflow_create_residual_net(net);
        const Rnet & rnet = std::get<0>(made);
        Rnet copy(rnet), assigned, again;
        assigned = rnet;
        again = copy; // the copy of a copy
        for (Rnet * r : {&copy, &assigned, &again})
          {
            size_t reverse = 0;
            for (Rnet::Arc_Iterator it(*r); it.has_curr(); it.next_ne())
              if (auto a = it.get_curr_ne(); a->is_residual())
                {
                  ++reverse;
                  EXPECT_EQ(Res_F<Rnet>()(a), flow > 0);
                  EXPECT_EQ(a->cap - a->flow > 0, flow > 0);
                }
              else
                {
                  EXPECT_EQ(a->cap, cap);
                  EXPECT_EQ(a->flow, flow);
                }
            EXPECT_EQ(reverse, 1u);
          }
        for (Rnet::Arc_Iterator it(rnet); it.has_curr(); it.next_ne())
          {
            auto a = it.get_curr_ne();
            const double other = a->dup->flow;
            if (not a->is_residual())
              a->dup->flow = 0; // an arc that is not reverse asks nothing of its pair
            Rnet::Arc made_from(*a), one;
            one = *a;
            a->dup->flow = other;
            for (Rnet::Arc * c : {&made_from, &one})
              if (a->is_residual())
                EXPECT_EQ(Res_F<Rnet>()(c), flow > 0);
              else
                {
                  EXPECT_EQ(c->cap, cap);
                  EXPECT_EQ(c->flow, flow);
                }
          }
      }
}

// The copy of a network keeps the most that a path may take
TYPED_TEST(FlowCorners, TheCopyKeepsTheBoundOfAPath)
{
  using Net = Net_Of<TypeParam>;
  Net net;
  auto s = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, t, 10, 0);
  EXPECT_EQ(Net(net).Infinity, std::numeric_limits<TypeParam>::max());
  net.Infinity = 2;
  Net copy(net), assigned;
  assigned = net;
  for (Net * p : {&net, &copy, &assigned})
    {
      Path<Net> path(*p, p->get_source());
      path.append(p->get_first_arc());
      EXPECT_EQ(increase_flow(*p, path), TypeParam(2));
      EXPECT_EQ(p->get_first_arc()->flow, TypeParam(2));
    }
}

// The copy of a network whose nodes have a limit keeps it, with the flows
// through each node, by copy_graph() too; the one of Copy_Graph, which
// leaves the flows of the arcs out, leaves those of the nodes at 0
TYPED_TEST(FlowCorners, TheCopiesOfTheLimitsOfTheNodes)
{
  using Net = Cap_Net_Of<TypeParam>;
  Net net;
  typename Net::Node * p[3];
  for (int i = 0; i < 3; ++i)
    {
      p[i] = net.insert_node();
      p[i]->max_cap = i == 1 ? 3 : 9;
      p[i]->in_flow = i;
      p[i]->out_flow = i + 1;
    }
  net.insert_arc(p[0], p[1], 9, 1);
  net.insert_arc(p[1], p[2], 9, 1);

  auto check = [&net] (Net & copy, const bool flows)
    {
      ASSERT_EQ(copy.get_num_nodes(), 3u);
      ASSERT_EQ(copy.get_num_arcs(), 2u);
      Node_Iterator<Net> it(copy);
      for (Node_Iterator<Net> jt(net); jt.has_curr(); it.next_ne(), jt.next_ne())
        {
          auto q = it.get_curr_ne();
          auto r = jt.get_curr_ne();
          EXPECT_EQ(q->max_cap, r->max_cap);
          EXPECT_EQ(q->in_flow, flows ? r->in_flow : TypeParam(0));
          EXPECT_EQ(q->out_flow, flows ? r->out_flow : TypeParam(0));
        }
    };
  for (const bool mapped : {false, true})
    {
      Net copy;
      copy_graph(copy, net, mapped);
      check(copy, true);
      if (mapped)
        {
          EXPECT_EQ(mapped_node<Net>(p[1])->max_cap, TypeParam(3));
        }
      for (Arc_Iterator<Net> it(copy); it.has_curr(); it.next_ne())
        it.get_curr_ne()->flow = 0;
      EXPECT_EQ(dinic_maximum_flow(*copy.compute_aux_net()), TypeParam(3));
    }
  Net copy(net), assigned;
  assigned = net;
  check(copy, true);
  check(assigned, true);

  Net shown;
  Copy_Graph<Net>()(shown, net, false);
  check(shown, false);

  const typename Net::Node one(p[1]);
  EXPECT_EQ(one.max_cap, TypeParam(3));
  EXPECT_EQ(one.in_flow, TypeParam(0));
  EXPECT_EQ(one.out_flow, TypeParam(0));
}

// A node is active if it receives more than it sends, not if it sends more
TYPED_TEST(FlowCorners, ANodeThatLacksFlowIsNotActive)
{
  using Net = Net_Of<TypeParam>;
  using Rnet = PP_Res_Net<Net>;
  for (const int in : {0, 1, 2})
    for (const int out : {0, 1, 2})
      {
        Net net;
        auto s = net.insert_node(), m = net.insert_node(), t = net.insert_node();
        net.insert_arc(s, m, 2, in);
        net.insert_arc(m, t, 2, out);
        EXPECT_EQ(is_node_active<Net>(net, m), in > out) << in << ' ' << out;

        typename Rnet::Node r;
        r.in_flow = in;
        r.out_flow = out;
        EXPECT_EQ(is_node_active<Rnet>(&r), in > out) << in << ' ' << out;
      }
}

namespace
{
  // What a network is, to tell whether an operation left it as it was
  template <class N>
  std::string shape_of(const N & net)
  {
    std::ostringstream out;
    out << net.vsize() << " nodes, " << net.esize() << " arcs, " << net.get_src_nodes().size() << " sources, "
        << net.get_sink_nodes().size() << " sinks";
    return out.str();
  }

  // Pairs of nodes, each with an arc of capacity 2, 3, 4...
  template <class N>
  void append_pairs(N & net, DynArray<typename N::Arc *> & arcs, const size_t many)
  {
    for (size_t i = 0; i < many; ++i)
      {
        auto s = net.insert_node(), t = net.insert_node();
        arcs.append(net.insert_arc(s, t, static_cast<typename N::Flow_Type>(2 + arcs.size())));
      }
  }

  template <class N>
  void make_super(N & net, const int side)
  {
    side == 0 ? net.make_super_source() : side == 1 ? net.make_super_sink() : net.make_super_nodes();
  }
}

// Terminals that come after the super nodes are joined to them, whatever
// the number of them, of calls, and the flow in between: the maximum flow
// is that of all the pairs, and one unmake gives back the network
TYPED_TEST(FlowCorners, TheSuperNodesTakeTheTerminalsThatComeLater)
{
  using F = TypeParam;
  for (int side = 0; side < 3; ++side) // source, sink, both
    for (size_t first = 1; first <= 3; ++first)
      for (size_t second = 0; second <= 2; ++second)
        for (size_t third = 0; third <= 2; ++third)
          for (const bool with_flow : {false, true})
            {
              Net_Of<F> net;
              DynArray<typename Net_Of<F>::Arc *> arcs;
              append_pairs(net, arcs, first);
              make_super(net, side);
              for (const size_t more : {second, third})
                {
                  if (with_flow and side == 2)
                    (void) dinic_maximum_flow(net);
                  append_pairs(net, arcs, more);
                  make_super(net, side);
                  EXPECT_TRUE(net.check_network());
                }

              F all = 0;
              for (size_t i = 0; i < arcs.size(); ++i)
                all += arcs(i)->cap;
              const size_t many = arcs.size(), supers = many == 1 ? 0 : side == 2 ? 2 : 1;
              EXPECT_EQ(net.vsize(), 2*many + supers) << side << ' ' << first << second << third;
              EXPECT_EQ(net.esize(), many + supers*many) << side << ' ' << first << second << third;
              if (side == 2)
                {
                  EXPECT_EQ(dinic_maximum_flow(net), all) << first << second << third;
                }

              net.unmake_super_nodes();
              EXPECT_EQ(net.vsize(), 2*many);
              EXPECT_EQ(net.esize(), many);
              EXPECT_EQ(net.get_src_nodes().size(), many);
              EXPECT_EQ(net.get_sink_nodes().size(), many);
              EXPECT_FALSE(net.with_super_source or net.with_super_sink);

              // with the super nodes gone, a capacity that grew counts
              net.reset();
              arcs(0)->cap += 5;
              net.make_super_nodes();
              EXPECT_EQ(dinic_maximum_flow(net), all + 5) << side << ' ' << first << second << third;
            }
}

// A super node that got an arc that makes it a node as any other is left as
// one: another takes the terminals, and goes alone
TYPED_TEST(FlowCorners, ASuperNodeThatIsNoTerminalAnyMore)
{
  using F = TypeParam;
  for (const bool sink : {false, true})
    {
      Net_Of<F> net;
      DynArray<typename Net_Of<F>::Arc *> arcs;
      append_pairs(net, arcs, 2);
      make_super(net, sink);
      auto super = sink ? net.get_sink() : net.get_source();
      auto end = net.insert_node();
      sink ? net.insert_arc(super, end, F(1)) : net.insert_arc(end, super, F(1));
      append_pairs(net, arcs, 1);
      const std::string before = shape_of(net);

      make_super(net, sink);
      EXPECT_EQ(net.vsize(), 9u);
      EXPECT_NE(sink ? net.get_sink() : net.get_source(), super);
      EXPECT_TRUE(sink ? net.is_single_sink() : net.is_single_source());
      net.unmake_super_nodes();
      EXPECT_EQ(shape_of(net), before) << sink;
    }
}

// Without memory at any point, the second call leaves the network as the
// first one did
TEST(FlowCornersInt, TheSecondSuperNodesWithoutMemory)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  for (int side = 0; side < 3; ++side)
    {
      size_t failures = 0;
      for (bool thrown = true; thrown; )
        {
          Net_Of<int> net;
          DynArray<Net_Of<int>::Arc *> arcs;
          append_pairs(net, arcs, 2);
          make_super(net, side);
          append_pairs(net, arcs, 2);
          const std::string before = shape_of(net);
          thrown = false;
          try
            {
              const Fail_At fail(failures + 1);
              make_super(net, side);
            }
          catch (const std::bad_alloc &)
            {
              thrown = true;
              ++failures;
            }
          if (not thrown)
            break;
          EXPECT_EQ(shape_of(net), before) << side << ' ' << failures;
          EXPECT_TRUE(net.check_network()) << side << ' ' << failures;
          EXPECT_NO_THROW(make_super(net, side)) << side << ' ' << failures;
          net.unmake_super_nodes();
          EXPECT_EQ(net.vsize(), 8u) << side << ' ' << failures;
          EXPECT_EQ(net.esize(), 4u) << side << ' ' << failures;
        }
      EXPECT_GE(failures, side == 2 ? 8u : 4u) << side;
    }
}

// The super node of a former call is not looked at, as it gets no arc: its
// capacity and its flow, the sums of those of the terminals, may not fit in
// the type
TEST(FlowCornersInt, TheCapacityOfASuperNodeMayNotFit)
{
  constexpr int most = std::numeric_limits<int>::max();
  for (const bool sink : {false, true})
    for (const bool full : {false, true})
      {
        Net_Of<int> net;
        auto one = net.insert_node();
        auto pair = [&] (const int cap)
          {
            auto other = net.insert_node();
            const int flow = full ? cap : 0;
            sink ? net.insert_arc(one, other, cap, flow) : net.insert_arc(other, one, cap, flow);
          };
        pair(most);
        pair(1);
        make_super(net, sink);
        pair(1);
        EXPECT_NO_THROW(make_super(net, sink)) << sink << full;
        EXPECT_TRUE(sink ? net.is_single_sink() : net.is_single_source());
        net.unmake_super_nodes();
        EXPECT_EQ(shape_of(net), sink ? "4 nodes, 3 arcs, 1 sources, 3 sinks" : "4 nodes, 3 arcs, 3 sources, 1 sinks");
      }
}

// A call without memory does not make the network forget a super node of
// before that is a terminal no longer: to unmake it gives the same
TEST(FlowCornersInt, AFormerSuperNodeAfterACallWithoutMemory)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  auto prepare = [] (Net_Of<int> & net)
    {
      DynArray<Net_Of<int>::Arc *> arcs;
      append_pairs(net, arcs, 2);
      net.make_super_nodes();
      net.insert_arc(net.insert_node(), net.get_source(), 1);
      net.insert_arc(net.get_sink(), net.insert_node(), 1);
      append_pairs(net, arcs, 1);
    };
  Net_Of<int> other;
  prepare(other);
  other.unmake_super_nodes();
  const std::string expected = shape_of(other);

  size_t failures = 0;
  for (bool thrown = true; thrown; )
    {
      Net_Of<int> net;
      prepare(net);
      thrown = false;
      try
        {
          const Fail_At fail(failures + 1);
          net.make_super_nodes();
        }
      catch (const std::bad_alloc &)
        {
          thrown = true;
          ++failures;
        }
      net.unmake_super_nodes();
      if (thrown)
        {
          EXPECT_EQ(shape_of(net), expected) << failures;
        }
      else
        {
          EXPECT_EQ(net.vsize(), 10u); // the former ones stay, as any node
        }
    }
  EXPECT_GE(failures, 8u);
}

// A node that receives more than it sends is refused, also if what it
// receives comes from a cycle and not from the source: every flow of 0 to 3
// on the arcs of a <-> b, with or without a way from the source to them
TYPED_TEST(FlowCorners, TheDecompositionRefusesAnExcessInACycle)
{
  using F = TypeParam;
  for (const bool joined : {false, true})
    for (const int there : {0, 1, 2, 3})
      for (const int back : {0, 1, 2, 3})
        for (const bool b_first : {false, true}) // the search starts at each
          {
            Net_Of<F> net;
            auto s = net.insert_node();
            auto p = net.insert_node(), q = net.insert_node();
            auto t = net.insert_node();
            auto a = b_first ? q : p, b = b_first ? p : q;
            net.insert_arc(s, t, 2, 2);
            if (joined)
              {
                net.insert_arc(s, a, 2, 0);
                net.insert_arc(b, t, 2, 0);
              }
            net.insert_arc(a, b, 3, there);
            net.insert_arc(b, a, 3, back);
            if (there != back)
              {
                EXPECT_THROW((void) decompose_flow(net), std::domain_error) << joined << there << back << b_first;
                continue;
              }
            const auto pieces = decompose_flow(net);
            EXPECT_EQ(pieces.paths.size(), 1u);
            EXPECT_EQ(pieces.cycles.size(), there > 0 ? 1u : 0u);
          }
}

// The excess counts exactly, also when the flow into the node does not fit
// in its type: two arcs into a node were 2^32 - 2, -2 for an int. A negative
// flow, which no feasible network has, counts with its sign
template <class F>
void expect_the_exact_excess()
{
  constexpr F most = std::numeric_limits<F>::max();
  for (const bool from_source : {false, true})
    for (const F back : {F(0), F(1), most})
      {
        Net_Of<F> net;
        auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), t = net.insert_node();
        net.insert_arc(s, t, 1, 1);
        net.insert_arc(s, a, most, from_source ? most : F(0));
        net.insert_arc(a, b, most, most);
        net.insert_arc(a, b, most, most);
        net.insert_arc(b, a, most, back);
        net.insert_arc(b, t, 1, 0);
        EXPECT_THROW((void) decompose_flow(net), std::domain_error) << from_source << ' ' << +back;
      }

  if constexpr (std::is_signed_v<F>)
    for (const F least : {F(-1), std::numeric_limits<F>::min()})
      {
        Net_Of<F> net;
        auto s = net.insert_node(), a = net.insert_node(), t = net.insert_node();
        net.insert_arc(s, a, 2, 1);
        net.insert_arc(a, t, 2, 0)->flow = least;
        EXPECT_THROW((void) decompose_flow(net), std::domain_error) << +least;
      }
}

TEST(FlowCornersInt, TheDecompositionCountsTheExcessExactly)
{
  expect_the_exact_excess<signed char>();
  expect_the_exact_excess<short>();
  expect_the_exact_excess<int>();
  expect_the_exact_excess<unsigned>();
  expect_the_exact_excess<long long>();
}

// The capacity of a terminal may not fit in its type: the arc of the super
// node got it modulo 2^32, 0 for UINT_MAX and 1, which closed it
template <class F>
void expect_the_terminal_stays_open()
{
  constexpr F most = std::numeric_limits<F>::max();
  for (const bool sink : {false, true})
    for (const bool later : {false, true}) // whether a super node is there
      for (const F more : {F(1), F(2), most})
        {
          Net_Of<F> net;
          auto s = net.insert_node(), t = net.insert_node();
          auto arc = [&] (auto a, auto b, const F cap) { sink ? net.insert_arc(b, a, cap) : net.insert_arc(a, b, cap); };
          arc(s, t, 3);
          arc(net.insert_node(), t, 4);
          if (later)
            make_super(net, sink);
          auto wide = net.insert_node(), a = net.insert_node(), b = net.insert_node(), neck = net.insert_node();
          arc(a, neck, 3);
          arc(b, neck, 2);
          arc(neck, t, 5);
          arc(wide, a, most);
          arc(wide, b, more);
          make_super(net, sink);
          net.for_each_arc([&] (auto x)
                             {
                               const auto end = sink ? net.get_src_node(x) : net.get_tgt_node(x);
                               EXPECT_TRUE(end != wide or x->cap == most) << +x->cap;
                             });
          EXPECT_EQ(dinic_maximum_flow(net), more == F(1) ? F(11) : F(12)) << sink << later << +more;
        }
}

TEST(FlowCornersInt, TheCapacityOfATerminalMayNotFit)
{
  expect_the_terminal_stays_open<signed char>();
  expect_the_terminal_stays_open<unsigned char>();
  expect_the_terminal_stays_open<short>();
  expect_the_terminal_stays_open<int>();
  expect_the_terminal_stays_open<unsigned>();
  expect_the_terminal_stays_open<unsigned long long>();
}

// An infinite flow into a node that sends a finite one is not conserved,
// though the tolerance, relative to it, is infinite too
TEST(FlowCornersInf, TheDecompositionRefusesAnInfiniteExcess)
{
  constexpr double inf = std::numeric_limits<double>::infinity();
  for (const bool cycle : {false, true})
    for (const double out : {0.0, 1.0, 1e300, inf})
      {
        Net_Of<double> net;
        auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), t = net.insert_node();
        net.insert_arc(s, t, 1, 1);
        net.insert_arc(s, a, inf, cycle ? 0 : inf);
        net.insert_arc(a, b, inf, inf);
        net.insert_arc(b, cycle ? a : t, inf, out);
        net.insert_arc(b, t, inf, 0);
        if (out == inf)
          {
            const auto got = decompose_flow(net);
            EXPECT_EQ(got.cycles.size(), cycle ? 1u : 0u);
            EXPECT_EQ(got.paths.size(), cycle ? 1u : 2u);
          }
        else
          {
            EXPECT_THROW((void) decompose_flow(net), std::domain_error) << cycle << ' ' << out;
          }
      }
}

// A node that receives and sends an infinite flow conserves it, whatever
// else it receives: the path of the infinite flow takes all that the node
// sends, and the finite arc has then nowhere to go
TEST(FlowCornersInf, TheDecompositionTakesAFiniteFlowBesideAnInfiniteOne)
{
  constexpr double inf = std::numeric_limits<double>::infinity();
  for (const bool finite_first : {false, true})
    {
      Net_Of<double> net;
      auto s = net.insert_node(), a = net.insert_node(), t = net.insert_node();
      if (finite_first)
        net.insert_arc(s, a, 1, 1);
      net.insert_arc(s, a, inf, inf);
      if (not finite_first)
        net.insert_arc(s, a, 1, 1);
      net.insert_arc(a, t, inf, inf);
      FlowDecomposition<Net_Of<double>> got;
      ASSERT_NO_THROW(got = decompose_flow(net)) << finite_first;
      EXPECT_TRUE(got.cycles.is_empty());
      EXPECT_EQ(got.paths.get_last().flow, inf) << finite_first;
    }
}

namespace
{
  // An amount of a user whose assignment may throw, and that a stream takes
  // only if it is not const
  struct Amount
  {
    int value = 0;
    static inline size_t left = 0; // the assignment that throws; 0 for none

    constexpr Amount(const int x = 0) noexcept : value(x) {}
    Amount(const Amount &) = default;

    Amount & operator = (const Amount & other)
    {
      if (left > 0 and --left == 0)
        throw std::bad_alloc();
      value = other.value;
      return *this;
    }

    Amount & operator += (const Amount & other) noexcept
    {
      value += other.value;
      return *this;
    }

    friend auto operator <=> (const Amount &, const Amount &) = default;
    friend std::ostream & operator << (std::ostream & out, Amount & a) { return out << a.value; }
  };

  // Runs act with an assignment that throws, the first, the second..., until
  // it ends. The network has the shape of before after each exception
  template <class N, class Act>
  void expect_nothing_is_left(N & net, const size_t least, Act act)
  {
    const std::string before = shape_of(net);
    size_t failures = 0;
    for (bool thrown = true; thrown; )
      {
        thrown = false;
        Amount::left = failures + 1;
        try
          {
            act();
          }
        catch (const std::bad_alloc &)
          {
            thrown = true;
            ++failures;
            EXPECT_EQ(shape_of(net), before) << failures;
          }
        Amount::left = 0;
      }
    EXPECT_GE(failures, least);
  }
}

// An arc whose numbers cannot be stored does not stay in the network: it
// stayed, with capacity zero, and a node lost its place among the sources
TEST(FlowCornersInt, AnAssignmentOfTheUserThatThrows)
{
  for (int side = 0; side < 3; ++side)
    {
      Net_Of<Amount> net;
      DynArray<Net_Of<Amount>::Arc *> arcs;
      append_pairs(net, arcs, 2);
      auto s = net.insert_node(), t = net.insert_node();
      expect_nothing_is_left(net, 2, [&] { net.insert_arc(s, t, 13, 5); });

      expect_nothing_is_left(net, 6, [&] { make_super(net, side); }); // a new super node
      append_pairs(net, arcs, 2);
      expect_nothing_is_left(net, 4, [&] { make_super(net, side); }); // the same one
      EXPECT_TRUE(side == 1 or net.is_single_source());
      EXPECT_TRUE(side == 0 or net.is_single_sink());
      net.for_each_arc([] (auto a) { EXPECT_GT(a->cap, Amount(0)); });
    }
}

// The type of the user goes to its stream as it is in the arc
TEST(FlowCornersPrint, AFlowWhoseStreamTakesItMutable)
{
  Net_Of<Amount> net;
  auto s = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, t, 90, 65);
  const std::string file = testing::TempDir() + "a_flow_whose_stream_takes_it_mutable";
  export_network_to_dot(net, file + ".dot");
  export_network_to_json(net, file + ".json");
  for (const char * kind : {".dot", ".json"})
    {
      std::stringstream text;
      text << std::ifstream(file + kind).rdbuf();
      EXPECT_NE(text.str().find("65"), std::string::npos) << text.str();
      EXPECT_NE(text.str().find("90"), std::string::npos) << text.str();
      std::remove((file + kind).c_str());
    }
}

namespace
{
  // A network of a user whose iterator gives its arc only with get_curr()
  struct Net_With_Its_Iterator : Net_Of<int>
  {
    struct Node_Arc_Iterator : Net_Of<int>::Node_Arc_Iterator
    {
      using Net_Of<int>::Node_Arc_Iterator::Node_Arc_Iterator;
      Arc * get_curr_ne() const = delete;
    };
  };
}

// The decomposition asks of the iterators no more than it did
TEST(FlowCornersInt, TheDecompositionOfANetworkWithItsIterator)
{
  Net_With_Its_Iterator net;
  auto s = net.insert_node(), p = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, p, 3, 2);
  net.insert_arc(p, t, 3, 2);
  const auto parts = decompose_flow(net);
  ASSERT_EQ(parts.paths.size(), 1u);
  EXPECT_EQ(parts.paths.get_first().flow, 2);
  EXPECT_TRUE(parts.cycles.is_empty());
}

// A flow that a node sends without receiving it ends at the sink, which
// receives more than it sends and is not to blame: it is left out
TYPED_TEST(FlowCorners, TheDecompositionLeavesOutAFlowFromNowhere)
{
  Net_Of<TypeParam> net;
  auto s = net.insert_node(), a = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, a, 2, 0);
  net.insert_arc(a, t, 2, 1);
  const auto pieces = decompose_flow(net);
  EXPECT_TRUE(pieces.paths.is_empty());
  EXPECT_TRUE(pieces.cycles.is_empty());
}

// The same, into a node with a loop that has already sent all its flow: the
// loop comes in and goes out, so that the node receives no more than it sends
TYPED_TEST(FlowCorners, ALoopIsNoExcess)
{
  Net_Of<TypeParam> net;
  auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, t, 1, 1);
  net.insert_arc(a, a, 2, 2);
  net.insert_arc(a, t, 1, 1);
  net.insert_arc(b, a, 1, 1); // of a node that is after a, and that receives nothing
  net.insert_arc(s, b, 1, 0);
  FlowDecomposition<Net_Of<TypeParam>> pieces;
  ASSERT_NO_THROW(pieces = decompose_flow(net));
  EXPECT_EQ(pieces.paths.size(), 1u);
  EXPECT_EQ(pieces.cycles.size(), 1u);
  EXPECT_EQ(pieces.cycles.get_first().flow, TypeParam(2));
}

namespace
{
  // Whether 65 and 90, which are A and Z, are in text as numbers
  void expect_numbers(const std::string & text, const std::string & what)
  {
    EXPECT_NE(text.find("65"), std::string::npos) << what << ": " << text;
    EXPECT_NE(text.find("90"), std::string::npos) << what << ": " << text;
  }

  template <class F>
  void expect_the_flows_as_numbers()
  {
    using Net = Net_Cost_Graph<Net_Cost_Node<int>, Net_Cost_Arc<Empty_Class, F>>;
    Net net;
    auto s = net.insert_node(1), t = net.insert_node(2);
    auto arc = net.insert_arc(s, t, F(90), F(0));
    arc->flow = F(65);

    expect_numbers(compute_flow_statistics(net).to_string(), "the statistics");

    testing::internal::CaptureStdout();
    print_benchmark_results<F>({{F(65), 1, "one"}, {F(90), 1, "other"}});
    expect_numbers(testing::internal::GetCapturedStdout(), "the table of times");

    MinCostFlowStats<F> stats;
    stats.max_flow = F(65);
    stats.min_cost = F(90);
    testing::internal::CaptureStdout();
    stats.print();
    expect_numbers(testing::internal::GetCapturedStdout(), "the statistics of the costs");

    DynList<Parc<Net>> semi_path;
    semi_path.append(Parc<Net>(arc, true));
    testing::internal::CaptureStdout();
    print<Net>(semi_path);
    expect_numbers(testing::internal::GetCapturedStdout(), "a semi-path");

    std::ostringstream out;
    print_net_cost(net, out);
    expect_numbers(out.str(), "the drawing of the costs");

    using Plain = Net_Graph<Net_Node<int>, Net_Arc<Empty_Class, F>>;
    Plain plain;
    auto u = plain.insert_node(1), v = plain.insert_node(2);
    auto a = plain.insert_arc(u, v, F(90), F(65));
    Path<Plain> path(plain, u);
    path.append(a);
    std::ostringstream text;
    text << path;
    expect_numbers(text.str(), "a path");

    Residual_Net<F> residual;
    auto x = residual.insert_node(), y = residual.insert_node();
    (void) create_residual_arc(residual, x, y, F(90), F(65), F(0));
    std::ostringstream drawing;
    print_residual_net<Net>(residual, drawing);
    expect_numbers(drawing.str(), "the residual drawing");
  }
}

// A flow of 8 bits is a number wherever it is printed
TEST(FlowCornersPrint, AFlowOf8BitsIsANumber)
{
  expect_the_flows_as_numbers<std::int8_t>();
  expect_the_flows_as_numbers<std::uint8_t>();
  expect_the_flows_as_numbers<char>();
  expect_the_flows_as_numbers<short>();
  expect_the_flows_as_numbers<int>();
  expect_the_flows_as_numbers<double>();
}
