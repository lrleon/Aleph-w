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
 * @file multicommodity_contract_test.cc
 * @brief What solve() and the checks of a multicommodity network promise.
 *
 * Small networks go against the enumeration of their integral flows, and
 * every solution through a check that uses nothing of the network class.
 * The rest covers the costs of each commodity, the network that changes
 * before it is solved, and the networks copied, moved and swapped.
 */

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

#include <tpl_array.H>
#include <tpl_multicommodity.H>

#include "allocation_failure.H"

using namespace Aleph;

namespace
{
  using Net = MCF_Graph<>;
  using Node = Net::Node;
  using Arc = Net::Arc;
  using Result = MCF_Result<double>;

  // An arc of a small network, with its data apart from the network
  struct Plain_Arc
  {
    int src, tgt, cap;
    int cost[2]; // of each commodity
    Arc * arc;
  };

  struct Plain_Commodity { int src, tgt, demand; };

  constexpr int No_Flow = std::numeric_limits<int>::max();

  // What a node must send out of a commodity
  int supply(const Plain_Commodity & c, const int node)
  {
    return (node == c.src ? c.demand : 0) - (node == c.tgt ? c.demand : 0);
  }

  // The least cost of an integral flow of one commodity, or No_Flow
  int least_cost(const Array<Plain_Arc> & arcs, const Plain_Commodity & c)
  {
    int flow[16] = {};
    int best = No_Flow;
    while (true)
      {
        int balance[3] = {}, cost = 0;
        for (size_t i = 0; i < arcs.size(); ++i)
          {
            balance[arcs(i).src] += flow[i];
            balance[arcs(i).tgt] -= flow[i];
            cost += flow[i]*arcs(i).cost[0];
          }
        if (balance[0] == supply(c, 0) and balance[1] == supply(c, 1) and balance[2] == supply(c, 2))
          best = std::min(best, cost);

        size_t i = 0;
        while (i < arcs.size() and flow[i] == arcs(i).cap)
          flow[i++] = 0;
        if (i == arcs.size())
          return best;
        ++flow[i];
      }
  }

  // Whether what the arcs have is a flow of those commodities, and its cost
  bool is_a_flow(const Array<Plain_Arc> & arcs, const Array<Plain_Commodity> & commodities,
                 const double total_cost)
  {
    constexpr double tiny = 1e-8;
    double cost = 0;
    for (size_t k = 0; k < commodities.size(); ++k)
      {
        double balance[3] = {};
        for (size_t i = 0; i < arcs.size(); ++i)
          {
            const double f = arcs(i).arc->flow(k);
            if (not (f >= -tiny))
              return false;
            balance[arcs(i).src] += f;
            balance[arcs(i).tgt] -= f;
            cost += f*arcs(i).cost[k];
          }
        for (int v = 0; v < 3; ++v)
          if (not (std::abs(balance[v] - supply(commodities(k), v)) < tiny))
            return false;
      }
    for (size_t i = 0; i < arcs.size(); ++i)
      {
        double total = 0;
        for (size_t k = 0; k < commodities.size(); ++k)
          total += arcs(i).arc->flow(k);
        if (not (total <= arcs(i).cap + tiny))
          return false;
      }
    return std::abs(cost - total_cost) < tiny;
  }

  // Solve and compare with the least cost; false at the first difference
  bool check(Net & net, const Array<Plain_Arc> & arcs, const Array<Plain_Commodity> & commodities,
             const int want)
  {
    const auto result = solve_multicommodity_flow(net);
    if (want == No_Flow)
      return result.status == Result::Infeasible;
    return result.is_optimal() and std::abs(result.total_cost - want) < 1e-8 and
      is_a_flow(arcs, commodities, result.total_cost) and
      result.commodity_costs.size() == commodities.size() and
      net.demands_satisfied() and net.capacities_respected();
  }
}

// Every digraph of 3 nodes, loops included: each one of its 9 arcs is out,
// or has capacity 1 and cost 1 or -1
TEST(MulticommoditySolver, EveryNetworkOfThreeNodes)
{
  for (int code = 0; code < 19683; ++code)
    {
      Net net;
      Node * n[3] = {net.insert_node(), net.insert_node(), net.insert_node()};
      Array<Plain_Arc> arcs;
      int digit = code;
      for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j, digit /= 3)
          if (const int cost = digit%3 == 1 ? 1 : -1; digit%3 != 0)
            arcs.append(Plain_Arc{i, j, 1, {cost, 0}, net.insert_arc(n[i], n[j], 1, cost)});
      net.add_commodity(n[0], n[2], 1);

      Array<Plain_Commodity> commodities;
      commodities.append(Plain_Commodity{0, 2, 1});
      ASSERT_TRUE(check(net, arcs, commodities, least_cost(arcs, commodities(0))))
        << "network " << code;
    }
}

// The path s -> m -> t, the arc s -> t and a loop at each node: out, or of
// capacity 1, 2 or 2 and cost 1, 1 or -1. The demand goes from 0 to more
// than what fits, and the source may be the sink
TEST(MulticommoditySolver, CapacitiesDemandsAndLoops)
{
  constexpr int ends[6][2] = {{0, 1}, {1, 2}, {0, 2}, {0, 0}, {1, 1}, {2, 2}};
  constexpr int cap[4] = {0, 1, 2, 2}, cost[4] = {0, 1, 1, -1};
  for (int code = 0; code < 4096; ++code)
    for (const auto & c : {Plain_Commodity{0, 2, 0}, Plain_Commodity{0, 2, 2},
                           Plain_Commodity{0, 2, 5}, Plain_Commodity{0, 0, 1}})
      {
        Net net;
        Node * n[3] = {net.insert_node(), net.insert_node(), net.insert_node()};
        Array<Plain_Arc> arcs;
        for (int i = 0, digit = code; i < 6; ++i, digit /= 4)
          if (const int d = digit%4; d != 0)
            arcs.append(Plain_Arc{ends[i][0], ends[i][1], cap[d], {cost[d], 0},
                                  net.insert_arc(n[ends[i][0]], n[ends[i][1]], cap[d], cost[d])});
        net.add_commodity(n[c.src], n[c.tgt], c.demand);

        Array<Plain_Commodity> commodities;
        commodities.append(c);
        ASSERT_TRUE(check(net, arcs, commodities, least_cost(arcs, c)))
          << "network " << code << ", from " << c.src << " to " << c.tgt << ", demand " << c.demand;
      }
}

// Two commodities share four parallel arcs of capacity 1, each one with its
// own cost, which is 1, 0 or -1 over a base cost of 7
TEST(MulticommoditySolver, TwoCommoditiesWithTheirOwnCosts)
{
  for (int code = 0; code < 81; ++code)
    for (int d = 0; d < 4; ++d)
      for (int e = 0; e < 4; ++e)
        {
          Net net;
          Node * s = net.insert_node();
          Node * t = net.insert_node();
          Array<Plain_Arc> arcs;
          for (int i = 0, digit = code; i < 4; ++i, digit /= 3)
            arcs.append(Plain_Arc{0, 1, 1, {digit%3 - 1, (digit + i)%3 - 1}, net.insert_arc(s, t, 1, 7)});

          // The costs of the first one go before the second one exists
          net.add_commodity(s, t, d);
          for (size_t i = 0; i < 4; ++i)
            arcs(i).arc->set_cost(0, arcs(i).cost[0]);
          net.add_commodity(s, t, e);
          for (size_t i = 0; i < 4; ++i)
            arcs(i).arc->set_cost(1, arcs(i).cost[1]);

          int want = No_Flow;
          for (int f = 0; f < 81; ++f) // each arc is out or of one of them
            {
              int used[2] = {}, total = 0;
              for (int i = 0, x = f; i < 4; ++i, x /= 3)
                if (x%3 != 0)
                  {
                    ++used[x%3 - 1];
                    total += arcs(i).cost[x%3 - 1];
                  }
              if (used[0] == d and used[1] == e)
                want = std::min(want, total);
            }

          Array<Plain_Commodity> commodities;
          commodities.append(Plain_Commodity{0, 1, d});
          commodities.append(Plain_Commodity{0, 1, e});
          ASSERT_TRUE(check(net, arcs, commodities, want))
            << "costs " << code << ", demands " << d << " and " << e;
        }
}

// Without arcs only a commodity that needs no flow is met, wherever it is
TEST(MulticommoditySolver, WithoutArcs)
{
  for (int code = 0; code < 64; ++code) // up to 3 commodities of 4 kinds
    for (int size = 0; size <= 3; ++size)
      {
        Net net;
        Node * s = net.insert_node();
        Node * t = net.insert_node();
        bool met = true;
        for (int k = 0, digit = code; k < size; ++k, digit /= 4)
          {
            const bool same = digit%2 == 1, demand = digit%4 >= 2;
            net.add_commodity(s, same ? s : t, demand ? 1 : 0);
            met = met and (same or not demand);
          }
        const auto result = solve_multicommodity_flow(net);
        EXPECT_EQ(result.status, met ? Result::Optimal : Result::Infeasible) << code << ' ' << size;
        EXPECT_EQ(result.commodity_costs.size(), met ? static_cast<size_t>(size) : 0u);
        EXPECT_EQ(net.demands_satisfied(), met) << code << ' ' << size;
      }
}

// What happens to the network between the construction of the solver and
// solve() counts: each change must give the solution of a new solver
TEST(MulticommoditySolver, TheNetworkMayChangeBeforeItIsSolved)
{
  enum Change { Sorted, Inserted, Removed, Commodity, Last };
  for (int change = Sorted; change < Last; ++change)
    {
      Net net;
      Node * s = net.insert_node();
      Node * t = net.insert_node();
      Arc * dear = net.insert_arc(s, t, 1, 10);
      Arc * closed = net.insert_arc(s, t, 0, 1);
      net.add_commodity(s, t, 1);
      MCF_LP_Solver<Net> solver(net);

      double want = 10;
      if (change == Sorted)
        net.sort_arcs([] (auto a, auto b) { return a->base_cost < b->base_cost; });
      else if (change == Inserted)
        {
          net.insert_arc(s, t, 1, 4);
          want = 4;
        }
      else if (change == Removed)
        net.remove_arc(closed);
      else
        {
          dear->capacity = 3;
          net.add_commodity(s, t, 2);
          want = 30;
        }

      const auto result = solver.solve();
      ASSERT_TRUE(result.is_optimal()) << change;
      EXPECT_DOUBLE_EQ(result.total_cost, want) << change;
      EXPECT_TRUE(net.demands_satisfied()) << change;
      EXPECT_TRUE(net.capacities_respected()) << change;
    }
}

// A result other than Optimal leaves the flows of the arcs as they were
TEST(MulticommoditySolver, WritesTheFlowsOnlyOfASolution)
{
  for (const double demand : {5.0, std::numeric_limits<double>::quiet_NaN()})
    {
      Net net;
      Node * s = net.insert_node();
      Node * t = net.insert_node();
      Arc * arc = net.insert_arc(s, t, 2, 1);
      net.add_commodity(s, t, demand);
      arc->set_flow(0, 1.5);
      const auto result = solve_multicommodity_flow(net);
      EXPECT_EQ(result.status, demand == 5.0 ? Result::Infeasible : Result::Error);
      EXPECT_EQ(arc->flow(0), 1.5);
      EXPECT_FALSE(net.demands_satisfied());
    }
}

template <class Flow>
struct MulticommodityFlowType : public ::testing::Test {};
using Flow_Types = ::testing::Types<float, double, long double>;
TYPED_TEST_SUITE(MulticommodityFlowType, Flow_Types);

// Amounts that are not exact, from the smallest to the largest: the
// rounding does not spoil a solution, and a wrong one is still seen
TYPED_TEST(MulticommodityFlowType, AmountsOfAnySize)
{
  using Flow = TypeParam;
  using G = MCF_Graph<Graph_Anode<Empty_Class>, MCF_Arc<Empty_Class, Flow>>;
  for (const Flow size : {Flow(0.1), Flow(1), Flow(1e3), Flow(1e6), Flow(1e9), Flow(1e15)})
    {
      G net;
      auto s = net.insert_node();
      auto a = net.insert_node();
      auto b = net.insert_node();
      auto t = net.insert_node();
      net.insert_arc(s, a, size, Flow(0.1));
      net.insert_arc(a, t, size/3, Flow(0.1));
      net.insert_arc(s, b, size, Flow(0.2));
      auto last = net.insert_arc(b, t, size, Flow(0.2));
      net.insert_arc(a, b, size, Flow(0.1));
      net.add_commodity(s, t, size*Flow(0.7));
      net.add_commodity(a, t, size/7);

      ASSERT_TRUE(solve_multicommodity_flow(net).is_optimal()) << static_cast<double>(size);
      EXPECT_TRUE(net.demands_satisfied()) << static_cast<double>(size);
      EXPECT_TRUE(net.capacities_respected()) << static_cast<double>(size);

      // One hundredth less at the sink, and one hundredth more than fits
      const Flow flow = last->flow(0);
      last->set_flow(0, flow - size/100);
      EXPECT_FALSE(net.demands_satisfied()) << static_cast<double>(size);
      last->set_flow(0, last->capacity - last->flow(1) + size/100);
      EXPECT_FALSE(net.capacities_respected()) << static_cast<double>(size);
    }
}

namespace
{
  template <class Flow>
  using Net_Of = MCF_Graph<Graph_Anode<Empty_Class>, MCF_Arc<Empty_Class, Flow>>;

  // Solves, and expects that the flows of an optimal result pass the checks
  // and have the costs that it says
  template <class G>
  auto solve_soundly(G & net)
  {
    const auto result = solve_multicommodity_flow(net);
    if (result.is_optimal())
      {
        EXPECT_TRUE(net.demands_satisfied());
        EXPECT_TRUE(net.capacities_respected());
        EXPECT_EQ(result.commodity_costs.size(), net.num_commodities());
        double sum = 0, size = 1;
        for (const auto cost : result.commodity_costs)
          {
            sum += static_cast<double>(cost);
            size += std::abs(static_cast<double>(cost));
          }
        EXPECT_NEAR(static_cast<double>(result.total_cost), sum, 1e-6*size);
        EXPECT_NEAR(static_cast<double>(net.total_cost()), sum, 1e-6*size);
      }
    return result.status;
  }

  // A network whose flows fit: its result is Optimal, or Error if the
  // rounding spoiled the solution
  template <class Status>
  void expect_optimal_or_error(const Status status)
  {
    using R = MCF_Result<double>;
    EXPECT_TRUE(static_cast<int>(status) == static_cast<int>(R::Optimal)
                or static_cast<int>(status) == static_cast<int>(R::Error)) << static_cast<int>(status);
  }
}

// A demand that nothing can carry is not met, whatever goes around in the
// loops of its ends, and whatever the size of it
TYPED_TEST(MulticommodityFlowType, TheLoopsDoNotHideALostDemand)
{
  using G = Net_Of<TypeParam>;
  for (const TypeParam size : {TypeParam(2e5), TypeParam(1e14), TypeParam(1e18)})
    for (const bool closed : {false, true})
      {
        G net;
        auto s = net.insert_node();
        auto t = net.insert_node();
        auto ss = net.insert_arc(s, s, size, -1);
        auto tt = net.insert_arc(t, t, size, -1);
        if (closed)
          net.insert_arc(s, t, 0, 1);
        net.add_commodity(s, t, 1);
        EXPECT_EQ(static_cast<int>(solve_soundly(net)), static_cast<int>(MCF_Result<TypeParam>::Infeasible));
        ss->set_flow(0, size);
        tt->set_flow(0, size);
        EXPECT_FALSE(net.demands_satisfied());
      }
}

// The same with a cycle of two arcs at each end, which the linear program
// does see, with and without an arc that only comes back
TYPED_TEST(MulticommodityFlowType, TheCyclesDoNotHideALostDemand)
{
  using G = Net_Of<TypeParam>;
  using R = MCF_Result<TypeParam>;
  const TypeParam size = 1/(8*std::numeric_limits<TypeParam>::epsilon());
  for (const bool back : {false, true})
    for (const int demand : {-1, 0, 1})
      {
        G net;
        auto s = net.insert_node();
        auto t = net.insert_node();
        for (auto v : {s, t})
          {
            auto u = net.insert_node();
            net.insert_arc(v, u, size, -0.125);
            net.insert_arc(u, v, size, -0.125);
          }
        if (back)
          net.insert_arc(t, s, 5, 1);
        net.add_commodity(s, t, demand);
        // a negative demand goes from the sink to the source
        const bool goes = demand == 0 or (demand < 0 and back);
        const auto status = solve_soundly(net);
        if (goes)
          expect_optimal_or_error(status);
        else
          { EXPECT_EQ(static_cast<int>(status), static_cast<int>(R::Infeasible)) << back << demand; }
      }
}

// A negative demand is a flow from the sink to the source
TYPED_TEST(MulticommodityFlowType, ANegativeDemandComesBack)
{
  Net_Of<TypeParam> net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(t, s, 3, 2);
  net.add_commodity(s, t, -2);
  EXPECT_EQ(static_cast<int>(solve_soundly(net)), static_cast<int>(MCF_Result<TypeParam>::Optimal));
  EXPECT_EQ(arc->flow(0), TypeParam(2));
}

// A demand split in two arcs is the same one from s to t, and, negative,
// from t to s: the rounding of its largest part does not spoil it
TYPED_TEST(MulticommodityFlowType, ANegativeDemandHasTheSameSlack)
{
  const TypeParam size = std::round(TypeParam(1e-4)/std::numeric_limits<TypeParam>::epsilon());
  const TypeParam little = TypeParam(0.1L);
  for (const bool negative : {false, true})
    {
      Net_Of<TypeParam> net;
      auto s = net.insert_node();
      auto t = net.insert_node();
      auto cheap = net.insert_arc(s, t, little, 1);
      auto dear = net.insert_arc(s, t, size, 2);
      net.add_commodity(negative ? t : s, negative ? s : t, negative ? -size : size);
      EXPECT_EQ(static_cast<int>(solve_soundly(net)), static_cast<int>(MCF_Result<TypeParam>::Optimal)) << negative;
      cheap->set_flow(0, little);
      dear->set_flow(0, size - little);
      EXPECT_TRUE(net.demands_satisfied()) << negative;
      dear->set_flow(0, size - little - size/100);
      EXPECT_FALSE(net.demands_satisfied()) << negative;
    }
}

// The slack is that of the largest of what enters a node and what leaves it,
// here 16 and a little less, at the two nodes of a cycle
TYPED_TEST(MulticommodityFlowType, TheSlackIsThatOfTheLargestSide)
{
  const TypeParam size = 1/std::numeric_limits<TypeParam>::epsilon();
  for (const bool swapped : {false, true})
    for (const int lost : {15, 16, 17, 18})
      {
        Net_Of<TypeParam> net;
        auto s = net.insert_node();
        auto t = net.insert_node();
        net.add_commodity(s, t, 0);
        net.insert_arc(s, t, size)->set_flow(0, swapped ? size - lost : size);
        net.insert_arc(t, s, size)->set_flow(0, swapped ? size : size - lost);
        EXPECT_EQ(net.demands_satisfied(), lost <= 16) << swapped << ' ' << lost;

        // and that of a demand, also if it is negative
        Net_Of<TypeParam> one;
        auto a = one.insert_node();
        auto b = one.insert_node();
        one.insert_arc(a, b, size);
        one.add_commodity(swapped ? b : a, swapped ? a : b, swapped ? -size : size);
        one.get_first_arc()->set_flow(0, size - lost);
        EXPECT_EQ(one.demands_satisfied(), lost <= 16) << swapped << ' ' << lost;
      }
}

// The order of the arcs does not change the slack either: what is lost in
// 4 times 3 beside a large flow would let this one pass
TYPED_TEST(MulticommodityFlowType, TheSlackDoesNotDependOnTheOrder)
{
  const TypeParam large = std::ldexp(TypeParam(1), std::max(53, std::numeric_limits<TypeParam>::digits));
  const TypeParam relative = 16*std::numeric_limits<TypeParam>::epsilon();
  Net_Of<TypeParam> net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  net.add_commodity(s, t, 0);
  const auto put = [&net] (auto a, auto b, const TypeParam f) { net.insert_arc(a, b, f)->set_flow(0, f); };
  put(s, t, large - relative*large);
  put(s, t, 12);
  put(t, s, large);
  for (int i = 0; i < 4; ++i)
    put(t, s, 3);
  put(t, s, 14*relative);
  EXPECT_FALSE(net.demands_satisfied());
  net.sort_arcs([] (auto a, auto b) { return a->capacity < b->capacity; });
  EXPECT_FALSE(net.demands_satisfied());
  net.sort_arcs([] (auto a, auto b) { return a->capacity > b->capacity; });
  EXPECT_FALSE(net.demands_satisfied());
}

// The cost goes down without end only if the demand can be met, also if it
// is by far the smallest amount
TYPED_TEST(MulticommodityFlowType, AnUnboundedCostNeedsAFlow)
{
  using R = MCF_Result<TypeParam>;
  constexpr TypeParam inf = std::numeric_limits<TypeParam>::infinity();
  for (const bool loop : {false, true})
    for (const int forth : {0, 1, 2}) // what fits from s to t
      for (const TypeParam back : {TypeParam(0), TypeParam(1), TypeParam(100000)})
        {
          Net_Of<TypeParam> net;
          auto s = net.insert_node();
          auto t = net.insert_node();
          auto u = net.insert_node();
          net.insert_arc(t, s, back, 1);
          net.insert_arc(s, t, forth, 1);
          if (loop)
            net.insert_arc(t, t, inf, -1);
          else
            {
              net.insert_arc(t, u, inf, -2);
              net.insert_arc(u, t, inf, 1);
            }
          net.add_commodity(s, t, 2);
          const auto status = solve_soundly(net);
          // the simplex may take the half of the demand for rounding beside
          // 100000, in float: then the check of the solution sees it
          if (forth == 1 and back > 1 and status == R::Error)
            continue;
          EXPECT_EQ(static_cast<int>(status), static_cast<int>(forth == 2 ? R::Unbounded : R::Infeasible))
            << loop << forth << static_cast<double>(back);
        }
}

// The largest number that counts the units, and 256 arcs of one: no unit is
// lost, wherever the large arc goes, before and after the arcs are sorted
TYPED_TEST(MulticommodityFlowType, NoUnitIsLostInASum)
{
  using G = Net_Of<TypeParam>;
  using R = MCF_Result<TypeParam>;
  const TypeParam size = 2/std::numeric_limits<TypeParam>::epsilon();
  for (const bool first : {false, true})
    for (const int sorted : {0, 1, 2})
      {
        G net;
        auto s = net.insert_node();
        auto t = net.insert_node();
        auto large = first ? net.insert_arc(s, t, size, 1) : nullptr;
        for (int i = 0; i < 256; ++i)
          net.insert_arc(s, t, 1, 2);
        if (not first)
          large = net.insert_arc(s, t, size, 1);
        net.add_commodity(s, t, size + 256);
        if (sorted == 1)
          net.sort_arcs([] (auto a, auto b) { return a->capacity < b->capacity; });
        if (sorted == 2)
          net.sort_arcs([] (auto a, auto b) { return a->capacity > b->capacity; });

        EXPECT_EQ(static_cast<int>(solve_soundly(net)), static_cast<int>(R::Optimal)) << first << sorted;
        for (typename G::Arc_Iterator it(net); it.has_curr(); it.next_ne())
          it.get_curr()->set_flow(0, it.get_curr()->capacity);
        EXPECT_TRUE(net.demands_satisfied()) << first << sorted;
        for (typename G::Arc_Iterator it(net); it.has_curr(); it.next_ne())
          if (it.get_curr() != large)
            it.get_curr()->set_flow(0, 0);
        EXPECT_FALSE(net.demands_satisfied()) << first << sorted;
      }
}

// The same units, of 64 commodities, in one arc
TYPED_TEST(MulticommodityFlowType, NoUnitIsLostInAnArc)
{
  const TypeParam size = 2/std::numeric_limits<TypeParam>::epsilon();
  for (const int large : {0, 32, 64})
    for (const int room : {0, 128, 192})
      {
        Net_Of<TypeParam> net;
        auto s = net.insert_node();
        auto t = net.insert_node();
        auto arc = net.insert_arc(s, t, size + room);
        for (int k = 0; k <= 64; ++k)
          net.add_commodity(s, t, k == large ? size : TypeParam(3));
        for (int k = 0; k <= 64; ++k)
          arc->set_flow(k, net.get_commodity(k).demand);
        EXPECT_EQ(arc->total_flow(), size + 192) << large;
        EXPECT_EQ(net.capacities_respected(), room == 192) << large << ' ' << room;
      }
}

// Numbers that cancel out leave the small one that came first
TYPED_TEST(MulticommodityFlowType, ASmallFlowBeforeALargeOneIsNotLost)
{
  const TypeParam size = 2/std::numeric_limits<TypeParam>::epsilon();
  MCF_Arc<Empty_Class, TypeParam> arc;
  arc.init_commodities(3);
  arc.set_flow(0, 255);
  arc.set_flow(1, size);
  arc.set_flow(2, -size);
  EXPECT_EQ(arc.total_flow(), TypeParam(255));
}

// Two cycles of the largest number through a node: what enters it has no
// number, and its balance does
TYPED_TEST(MulticommodityFlowType, CyclesOfTheLargestNumber)
{
  constexpr TypeParam most = std::numeric_limits<TypeParam>::max();
  Net_Of<TypeParam> net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  for (int i = 0; i < 2; ++i)
    {
      auto u = net.insert_node();
      net.insert_arc(s, u, most, -0.125);
      net.insert_arc(u, s, most, -0.125);
    }
  net.add_commodity(t, t, 0);
  const auto result = solve_multicommodity_flow(net);
  EXPECT_EQ(static_cast<int>(result.status), static_cast<int>(MCF_Result<TypeParam>::Optimal));
  EXPECT_EQ(result.total_cost, -most/2);
  EXPECT_TRUE(net.demands_satisfied());
}

// Two large costs that cancel out, and a loop that pays one: the total does
// not lose it, whatever commodity comes first
TYPED_TEST(MulticommodityFlowType, TheCostsThatCancelOut)
{
  const TypeParam size = 16/std::numeric_limits<TypeParam>::epsilon();
  for (const bool swapped : {false, true})
    {
      Net_Of<TypeParam> net;
      auto s = net.insert_node();
      auto r = net.insert_node();
      auto t = net.insert_node();
      net.insert_arc(s, t, size, 1);
      net.insert_arc(r, t, size, -1);
      auto loop = net.insert_arc(t, t, 1, 1);
      net.add_commodity(swapped ? r : s, t, size);
      net.add_commodity(swapped ? s : r, t, size);
      loop->set_cost(0, 1);
      loop->set_cost(1, -1);
      const auto result = solve_multicommodity_flow(net);
      ASSERT_TRUE(result.is_optimal());
      EXPECT_EQ(loop->flow(1), TypeParam(1));
      EXPECT_EQ(result.total_cost, TypeParam(-1)) << swapped;
    }
}

// The costs are added in the order of the arcs, loops among them, as
// total_cost() of the network does: large ones that cancel out in pairs, and
// two whose sum has no number
// The total cost of a result is that of total_cost(), whatever the order of
// the arcs, and nothing of it is lost in the type of the flows
TYPED_TEST(MulticommodityFlowType, TheTotalCostOfTheResultIsThatOfTheNetwork)
{
  for (const bool large_first : {true, false})
    {
      Net_Of<TypeParam> net;
      auto s = net.insert_node();
      auto t = net.insert_node();
      if (large_first)
        net.insert_arc(s, s, std::ldexp(TypeParam(1), 24), -1);
      for (int i = 0; i < 64; ++i)
        net.insert_arc(s, s, 3, -1);
      if (not large_first)
        net.insert_arc(s, s, std::ldexp(TypeParam(1), 24), -1);
      net.insert_arc(s, t, 1, 0);
      net.add_commodity(s, t, 1);
      const auto result = solve_multicommodity_flow(net);
      ASSERT_TRUE(result.is_optimal()) << large_first;
      EXPECT_EQ(result.total_cost, net.total_cost()) << large_first;
      EXPECT_EQ(result.total_cost, TypeParam(-16777408)) << large_first;
      EXPECT_EQ(result.commodity_costs[0], TypeParam(-16777408)) << large_first;
    }

  // The order tells: by arc, large - large - 1 is -1; by commodity, the 1 is
  // lost beside the large cost of the first one
  using Sum = std::common_type_t<TypeParam, double>;
  const TypeParam large = std::ldexp(TypeParam(1), std::numeric_limits<Sum>::digits);
  Net_Of<TypeParam> net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto a = net.insert_arc(s, t, 1, 0);
  auto b = net.insert_arc(s, s, 1, 0);
  auto c = net.insert_arc(s, s, 1, 0);
  net.add_commodity(t, t, 1);
  net.add_commodity(s, t, 1);
  a->set_cost(1, large);
  b->set_cost(0, -large);
  c->set_cost(0, -1);
  const auto result = solve_multicommodity_flow(net);
  ASSERT_TRUE(result.is_optimal());
  EXPECT_EQ(result.total_cost, TypeParam(-1));
  EXPECT_EQ(result.total_cost, net.total_cost());

  // A flow of 0 costs nothing, whatever its cost
  b->set_flow(0, 0);
  b->set_cost(0, std::numeric_limits<TypeParam>::infinity());
  EXPECT_EQ(net.total_cost(), static_cast<TypeParam>(static_cast<Sum>(large) - 1));
}

TYPED_TEST(MulticommodityFlowType, TheCostsGoInTheOrderOfTheArcs)
{
  const TypeParam root = std::ldexp(TypeParam(1), 17);
  {
    Net_Of<TypeParam> net;
    auto s = net.insert_node();
    auto t = net.insert_node();
    net.insert_arc(s, t, root*root*root, root);
    net.insert_arc(t, t, root*root*root, -root);
    net.insert_arc(s, t, root*root, 1);
    net.insert_arc(t, t, root*root, -1);
    net.insert_arc(t, t, 1, -1);
    net.add_commodity(s, t, root*root*root + root*root);
    const auto result = solve_multicommodity_flow(net);
    ASSERT_TRUE(result.is_optimal());
    EXPECT_EQ(result.total_cost, TypeParam(-1));
    EXPECT_EQ(result.commodity_costs[0], TypeParam(-1));
  }
  {
    const TypeParam most = std::ldexp(TypeParam(1), std::numeric_limits<TypeParam>::max_exponent - 1);
    Net_Of<TypeParam> net;
    auto s = net.insert_node();
    auto t = net.insert_node();
    net.insert_arc(s, t, 1, most);
    net.insert_arc(t, t, 1, -most);
    net.insert_arc(t, t, 1, -most);
    net.add_commodity(s, t, 1);
    const auto result = solve_multicommodity_flow(net);
    ASSERT_TRUE(result.is_optimal());
    EXPECT_EQ(result.total_cost, -most);
    EXPECT_EQ(result.commodity_costs[0], -most);
  }
}

// A demand just over the capacity of the cheap arc is never put there, and
// what is optimal passes the check in the type of the flows
TYPED_TEST(MulticommodityFlowType, NoSolutionIsAboveTheCapacity)
{
  constexpr TypeParam eps = std::numeric_limits<TypeParam>::epsilon();
  for (const TypeParam capacity : {TypeParam(1), TypeParam(1.046875), TypeParam(1.9375)})
    for (const TypeParam excess : {16*eps, TypeParam(16.25)*eps, TypeParam(16.625)*eps, TypeParam(31)*eps, 64*eps})
      for (const bool two : {false, true})
        {
          Net_Of<TypeParam> net;
          auto s = net.insert_node();
          auto t = net.insert_node();
          net.insert_arc(s, t, capacity, 1);
          net.insert_arc(s, t, 1, 2);
          net.add_commodity(s, t, two ? capacity : capacity + excess);
          if (two)
            net.add_commodity(s, t, excess);
          expect_optimal_or_error(solve_soundly(net));
        }
}

// A flow just below 1e-6 is nothing, in any type
TYPED_TEST(MulticommodityFlowType, TheSmallestSlack)
{
  Net_Of<TypeParam> net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 0);
  net.add_commodity(s, t, 0);
  arc->set_flow(0, std::nextafter(static_cast<TypeParam>(1e-6L), TypeParam(0)));
  EXPECT_TRUE(net.demands_satisfied());
  EXPECT_TRUE(net.capacities_respected());
  arc->set_flow(0, static_cast<TypeParam>(1.001e-6L));
  EXPECT_FALSE(net.demands_satisfied());
  EXPECT_FALSE(net.capacities_respected());
}

// The flow of s -> t is the demand and what comes back through two arcs
// that pay: their rounding, which the simplex gives as a negative flow,
// must not pass for a solution
TYPED_TEST(MulticommodityFlowType, AnOptimalResultIsThatOfItsFlows)
{
  using G = Net_Of<TypeParam>;
  for (const TypeParam size : {TypeParam(1e2), TypeParam(1e5), TypeParam(1e9), TypeParam(1e14)})
    for (const int code : {0, 1, 2, 3, 4, 5, 6, 7})
      {
        const int cost = code/2 == 0 ? -5 : code/2 - 2;
        G net;
        auto s = net.insert_node();
        auto t = net.insert_node();
        net.insert_arc(t, s, size - 1, cost);
        net.insert_arc(t, s, size - 1, cost);
        net.insert_arc(s, t, size, 4);
        net.add_commodity(s, t, 2);
        if (code%2 == 1)
          net.add_commodity(t, s, 1);
        expect_optimal_or_error(solve_soundly(net));
      }
}

// An arc without limit: with one that comes back, closed, with a limit or
// without it, in each order; and the demand cut by a closed arc
TYPED_TEST(MulticommodityFlowType, CapacitiesWithoutLimit)
{
  using G = Net_Of<TypeParam>;
  using R = MCF_Result<TypeParam>;
  constexpr TypeParam inf = std::numeric_limits<TypeParam>::infinity();
  for (const bool first : {true, false})
    for (const TypeParam back : {TypeParam(0), TypeParam(3), inf})
      {
        G net;
        auto s = net.insert_node();
        auto t = net.insert_node();
        if (first)
          net.insert_arc(s, t, inf, -2);
        net.insert_arc(t, s, back, 1);
        if (not first)
          net.insert_arc(s, t, inf, -2);
        net.add_commodity(s, t, 1);
        const auto result = solve_multicommodity_flow(net);
        EXPECT_EQ(static_cast<int>(result.status), static_cast<int>(back == inf ? R::Unbounded : R::Optimal));
        if (back != inf)
          { EXPECT_EQ(result.total_cost, -2 - back); }
        EXPECT_EQ(solve_soundly(net), result.status);
      }

  G cut;
  auto s = cut.insert_node();
  auto m = cut.insert_node();
  auto t = cut.insert_node();
  cut.insert_arc(s, m, inf, 1);
  cut.insert_arc(m, t, 0, 1);
  cut.add_commodity(s, t, 1);
  EXPECT_EQ(static_cast<int>(solve_soundly(cut)), static_cast<int>(R::Infeasible));

  for (const int cost : {-1, 0, 1}) // a loop alone
    {
      G loop;
      auto p = loop.insert_node();
      auto arc = loop.insert_arc(p, p, inf, cost);
      loop.add_commodity(p, p, 1);
      arc->set_flow(0, 4);
      EXPECT_EQ(static_cast<int>(solve_soundly(loop)), static_cast<int>(cost < 0 ? R::Unbounded : R::Optimal));
      EXPECT_EQ(arc->flow(0), cost < 0 ? 4 : 0); // only a solution is written
    }
}

// What a loop pays counts, however little by unit, and however much it has;
// it goes to the commodity that it pays the most
TYPED_TEST(MulticommodityFlowType, TheLoopsTakeAllThatPays)
{
  using G = Net_Of<TypeParam>;
  for (const int e : {0, 18, 46, 58})
    {
      G net;
      auto s = net.insert_node();
      auto t = net.insert_node();
      net.insert_arc(s, t, 1, 1);
      auto loop = net.insert_arc(t, t, std::ldexp(TypeParam(1), e), -std::ldexp(TypeParam(1), -e));
      net.add_commodity(s, t, 1);
      EXPECT_EQ(static_cast<int>(solve_soundly(net)), static_cast<int>(MCF_Result<TypeParam>::Optimal));
      EXPECT_EQ(net.total_cost(), 0) << e;
      EXPECT_EQ(loop->flow(0), loop->capacity);
    }

  constexpr TypeParam most = std::numeric_limits<TypeParam>::max();
  G net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  net.insert_arc(s, t, 1, 0);
  net.insert_arc(t, t, most, TypeParam(-0.25));
  auto loop = net.insert_arc(t, t, most, TypeParam(-0.25));
  net.add_commodity(s, t, 1);
  const auto result = solve_multicommodity_flow(net);
  EXPECT_TRUE(result.is_optimal());
  EXPECT_EQ(result.total_cost, -most/2);
  EXPECT_TRUE(net.demands_satisfied());

  net.add_commodity(s, t, 0);
  net.add_commodity(s, t, 0);
  loop->capacity = 5;
  loop->set_cost(1, -3);
  loop->set_cost(2, -2);
  ASSERT_TRUE(solve_multicommodity_flow(net).is_optimal());
  EXPECT_EQ(loop->flow(0), 0);
  EXPECT_EQ(loop->flow(1), 5);
  EXPECT_EQ(loop->flow(2), 0);
}

// A closed arc, before or after the one that is used, changes nothing
TYPED_TEST(MulticommodityFlowType, AClosedArcChangesNothing)
{
  using G = Net_Of<TypeParam>;
  for (int where = 0; where < 4; ++where)
    {
      G net;
      auto s = net.insert_node();
      auto t = net.insert_node();
      if (where & 1)
        net.insert_arc(s, t, 0, 0);
      auto used = net.insert_arc(s, t, 1, 1);
      if (where & 2)
        net.insert_arc(s, t, 0, 0);
      const TypeParam demand = std::ldexp(TypeParam(1), -17);
      net.add_commodity(s, t, demand);
      EXPECT_EQ(static_cast<int>(solve_soundly(net)), static_cast<int>(MCF_Result<TypeParam>::Optimal)) << where;
      EXPECT_EQ(used->flow(0), demand) << where;
    }
}

// The checks add in double what is less precise: 2^24 and 5000 times 3, in
// parallel arcs and in the commodities of one arc
TYPED_TEST(MulticommodityFlowType, TheSumsDoNotDependOnTheOrder)
{
  using G = Net_Of<TypeParam>;
  constexpr size_t n = 5001;
  for (const bool large_first : {true, false})
    {
      const TypeParam large = std::ldexp(TypeParam(1), 24), all = large + 3*TypeParam(n - 1);
      const auto flow = [=] (const size_t i) { return i == (large_first ? 0 : n - 1) ? large : TypeParam(3); };
      G parallel;
      auto s = parallel.insert_node();
      auto t = parallel.insert_node();
      parallel.add_commodity(s, t, all);
      for (size_t i = 0; i < n; ++i)
        parallel.insert_arc(s, t, flow(i))->set_flow(0, flow(i));
      EXPECT_TRUE(parallel.demands_satisfied());

      G shared;
      auto arc = shared.insert_arc(shared.insert_node(), shared.insert_node(), all);
      for (size_t i = 0; i < n; ++i)
        arc->set_flow(i, flow(i));
      EXPECT_EQ(arc->total_flow(), all);
      EXPECT_TRUE(shared.capacities_respected());
      arc->capacity = all - 100;
      EXPECT_FALSE(shared.capacities_respected());
    }
}

// The slack of the checks is 16 epsilons of the amount: here 0.16, less than
// the unit that the former slack of 1e-9, or of 1024 epsilons, let pass
TYPED_TEST(MulticommodityFlowType, TheSlackIsThatOfTheRounding)
{
  const TypeParam size = std::round(TypeParam(1e-2)/std::numeric_limits<TypeParam>::epsilon());
  Net_Of<TypeParam> net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, size);
  net.add_commodity(s, t, size);
  for (const auto & [excess, good] : {std::pair<double, bool>{0, true}, {0.125, true}, {0.25, false}, {1, false}})
    {
      arc->set_flow(0, size + static_cast<TypeParam>(excess));
      EXPECT_EQ(net.demands_satisfied(), good) << excess;
      EXPECT_EQ(net.capacities_respected(), good) << excess;
      arc->set_flow(0, size - static_cast<TypeParam>(excess));
      EXPECT_EQ(net.demands_satisfied(), good) << -excess;
      EXPECT_TRUE(net.capacities_respected()) << -excess;
    }
}

// Near the largest number and beyond it, the checks still see what is lost
TYPED_TEST(MulticommodityFlowType, AmountsWithoutEnd)
{
  constexpr TypeParam inf = std::numeric_limits<TypeParam>::infinity();
  constexpr TypeParam most = std::numeric_limits<TypeParam>::max();
  struct Case { TypeParam demand, flow, capacity; bool met, fits; };
  for (const Case & c : {Case{1, inf, inf, false, true}, Case{1, inf, 10, false, false},
                         Case{inf, 0, 1, false, true}, Case{inf, inf, inf, false, true},
                         Case{most*TypeParam(0.75), most/2, most, false, true},
                         Case{most, most, most/2, true, false}, Case{most, most, inf, true, true}})
    {
      Net_Of<TypeParam> net;
      auto s = net.insert_node();
      auto t = net.insert_node();
      auto arc = net.insert_arc(s, t, c.capacity);
      net.add_commodity(s, t, c.demand);
      arc->set_flow(0, c.flow);
      EXPECT_EQ(net.demands_satisfied(), c.met) << static_cast<double>(c.demand) << ' ' << static_cast<double>(c.flow);
      EXPECT_EQ(net.capacities_respected(), c.fits) << static_cast<double>(c.flow) << ' ' << static_cast<double>(c.capacity);
    }
}

// A solution has the cost of each commodity, and, if there are arcs and
// commodities, leaves the index of the nodes built
TEST(MulticommoditySolver, TheCostsAndTheNodeIndexOfASolution)
{
  Net net;
  Node * s = net.insert_node();
  Node * t = net.insert_node();
  net.insert_arc(s, t, 10, 7);
  net.insert_arc(t, s, 10, 1);
  net.add_commodity(s, t, 1);
  net.add_commodity(t, s, 2);
  const auto result = solve_multicommodity_flow(net);
  ASSERT_TRUE(result.is_optimal());
  ASSERT_EQ(result.commodity_costs.size(), 2u);
  EXPECT_DOUBLE_EQ(result.commodity_costs[0], 7);
  EXPECT_DOUBLE_EQ(result.commodity_costs[1], 2);
  EXPECT_DOUBLE_EQ(result.total_cost, 9);
  EXPECT_GT(result.iterations, 0u);
  EXPECT_EQ(net.get_node_index(s), 0u);
  EXPECT_EQ(net.get_node_index(t), 1u);
}

// The path of a demand is found whatever the order of its arcs
TEST(MulticommoditySolver, APathInAnyOrder)
{
  for (const int order : {0, 1, 2})
    {
      Net net;
      Node * p[5];
      for (Node *& node : p)
        node = net.insert_node();
      for (int i = 0; i < 4; ++i)
        {
          const int from = order == 0 ? i : order == 1 ? 3 - i : (2*i + 1)%4 - (i >= 2);
          net.insert_arc(p[from], p[from + 1], 2, 1);
        }
      net.add_commodity(p[0], p[4], 2);
      const auto result = solve_multicommodity_flow(net);
      ASSERT_TRUE(result.is_optimal()) << order;
      EXPECT_DOUBLE_EQ(result.total_cost, 8);
    }
}

// A commodity whose ends are of another network: a demand between them has
// nowhere to go, and the check says that the source is not of this one
TEST(MulticommoditySolver, TheEndsOfAnotherNetwork)
{
  Net other;
  Node * far[2] = {other.insert_node(), other.insert_node()};
  for (int which = 1; which < 4; ++which) // the source, the sink, both
    for (const bool arcs : {false, true})
      for (const int demand : {0, 1})
        {
          Net net;
          Node * s = net.insert_node();
          Node * t = net.insert_node();
          if (arcs)
            net.insert_arc(s, t, 10, 1);
          net.add_commodity(which & 1 ? far[0] : s, which & 2 ? far[1] : t, demand);
          EXPECT_EQ(solve_multicommodity_flow(net).status, demand == 0 ? Result::Optimal : Result::Infeasible)
            << which << arcs << demand;
          if (which & 1)
            EXPECT_THROW((void) net.demands_satisfied(), std::domain_error);
          else
            EXPECT_EQ(net.demands_satisfied(), demand == 0);
        }

  // from a node to itself nothing has to go, wherever the node is
  for (const bool arcs : {false, true})
    {
      Net net;
      Node * s = net.insert_node();
      if (arcs)
        net.insert_arc(s, net.insert_node(), 10, 1);
      net.add_commodity(far[0], far[0], 1);
      EXPECT_EQ(solve_multicommodity_flow(net).status, Result::Optimal) << arcs;
    }
}

// A commodity whose source is its sink needs no flow, whatever its demand
TYPED_TEST(MulticommodityFlowType, ADemandFromANodeToItself)
{
  constexpr TypeParam inf = std::numeric_limits<TypeParam>::infinity();
  constexpr TypeParam nan = std::numeric_limits<TypeParam>::quiet_NaN();
  for (const TypeParam demand : {TypeParam(0), TypeParam(3), TypeParam(-3), inf, nan})
    for (const int arcs : {0, 1, 2, 3}) // none, a loop, a closed one, an open one
      {
        Net_Of<TypeParam> net;
        auto s = net.insert_node();
        auto t = net.insert_node();
        if (arcs > 0)
          net.insert_arc(s, arcs == 1 ? s : t, arcs == 2 ? 0 : 1, 1);
        net.add_commodity(s, s, demand);
        EXPECT_EQ(static_cast<int>(solve_soundly(net)), static_cast<int>(MCF_Result<TypeParam>::Optimal))
          << static_cast<double>(demand) << ' ' << arcs;
      }
}

namespace
{
  // Arcs of a user: one adds its flows in another type, and the capacity of
  // the other is a whole number
  struct Wide_Arc : public MCF_Arc<>
  {
    using MCF_Arc<>::MCF_Arc;
    Wide_Arc() = default;
    long double total_flow() const { return MCF_Arc<>::total_flow(); }
  };

  struct Whole_Arc : public MCF_Arc<>
  {
    int capacity = 0;
    using MCF_Arc<>::MCF_Arc;
    Whole_Arc() = default;
  };

  // A network of a user, whose get_src_node() hides that of the graph
  struct Own_Net : public MCF_Graph<>
  {
    using MCF_Graph<>::Node;
    Node * get_src_node() const { return nullptr; }
  };

  // Arcs whose cost() is not const, and whose flow() is another function
  struct Counted_Arc : public MCF_Arc<>
  {
    using MCF_Arc<>::MCF_Arc;
    Counted_Arc() = default;
    int reads = 0, writes = 0;
    double cost(size_t k) { ++reads; return MCF_Arc<>::cost(k); }
    void set_flow(size_t k, double f) { ++writes; MCF_Arc<>::set_flow(k, f); }
  };

  struct Channel : public MCF_Arc<>
  {
    using MCF_Arc<>::MCF_Arc;
    Channel() = default;
    double flow() const { return total_flow(); }
  };

  // An arc that takes its flow by reference
  struct By_Reference : public MCF_Arc<>
  {
    using MCF_Arc<>::MCF_Arc;
    By_Reference() = default;
    void set_flow(size_t k, double & f) { MCF_Arc<>::set_flow(k, f); }
  };

  // A network that gives the ends of its commodities as nodes of a base class
  struct Depot : public Graph_Anode<Empty_Class>
  {
    using Graph_Anode<Empty_Class>::Graph_Anode;
  };

  struct Depots : public MCF_Graph<Depot>
  {
    Commodity<Graph_Anode<Empty_Class>> get_commodity(size_t k) const
    {
      const auto & c = MCF_Graph<Depot>::get_commodity(k);
      return {c.id, c.source, c.sink, c.demand, c.name};
    }
  };

  // A network of a user whose commodities have no public name
  struct Closed_Net : public MCF_Graph<>
  {
  private:
    using CommodityType = int;
  };

  template <class G>
  void expect_three(G & net)
  {
    auto s = net.insert_node();
    auto t = net.insert_node();
    net.insert_arc(s, t, 4, 2);
    net.add_commodity(s, t, 1.5);
    const auto result = solve_multicommodity_flow(net);
    ASSERT_TRUE(result.is_optimal());
    EXPECT_DOUBLE_EQ(result.total_cost, 3);
    if constexpr (requires (typename G::Arc a) { a.flow(size_t(0)); })
      {
        EXPECT_TRUE(net.demands_satisfied());
        EXPECT_TRUE(net.capacities_respected());
      }
  }
}

TEST(MulticommoditySolver, ArcsAndNetworksOfAUser)
{
  MCF_Graph<Graph_Anode<Empty_Class>, Wide_Arc> wide;
  expect_three(wide);
  MCF_Graph<Graph_Anode<Empty_Class>, Whole_Arc> whole;
  expect_three(whole);
  Own_Net own;
  expect_three(own);
  MCF_Graph<Graph_Anode<Empty_Class>, Counted_Arc> counted;
  expect_three(counted);
  EXPECT_EQ(counted.get_first_arc()->writes, 1); // each flow is written once
  MCF_Graph<Graph_Anode<Empty_Class>, Channel> channel;
  expect_three(channel);
  Closed_Net closed;
  expect_three(closed);
  MCF_Graph<Graph_Anode<Empty_Class>, By_Reference> by_reference;
  expect_three(by_reference);
  Depots depots;
  expect_three(depots);
}

// A flow put by hand that appears or disappears on its way does not meet
// the demand: at each node of s -> a -> t, and for each commodity
TEST(MulticommodityDemands, EveryNodeCounts)
{
  for (size_t k = 0; k < 2; ++k)
    {
      Net net;
      Node * s = net.insert_node();
      Node * a = net.insert_node();
      Node * t = net.insert_node();
      Arc * sa = net.insert_arc(s, a, 10);
      Arc * at = net.insert_arc(a, t, 10);
      Arc * aa = net.insert_arc(a, a, 10);
      net.add_commodity(s, t, 2);
      net.add_commodity(s, t, 3);
      for (Arc * arc : {sa, at})
        {
          arc->set_flow(0, 2);
          arc->set_flow(1, 3);
        }
      aa->set_flow(k, 4); // a loop enters and leaves
      EXPECT_TRUE(net.demands_satisfied());

      const double flow = at->flow(k);
      for (const double wrong : {flow - 1, flow + 1, flow + 2e-6, 0.0,
                                 std::numeric_limits<double>::quiet_NaN()})
        {
          at->set_flow(k, wrong); // right at s, and not at a nor at t
          EXPECT_FALSE(net.demands_satisfied()) << k << ' ' << wrong;
        }
      at->set_flow(k, flow + 5e-7);
      EXPECT_TRUE(net.demands_satisfied());
    }
}

// More than fits, by little and by much
TEST(MulticommodityDemands, CapacitiesWithTheirSlack)
{
  Net net;
  Arc * arc = net.insert_arc(net.insert_node(), net.insert_node(), 10);
  for (const auto & [flow, respected] :
         {std::pair<double, bool>{0, true}, {10, true}, {10 + 5e-7, true}, {10 + 2e-6, false},
          {11, false}, {std::numeric_limits<double>::infinity(), false},
          {std::numeric_limits<double>::quiet_NaN(), false}})
    {
      arc->set_flow(0, flow);
      EXPECT_EQ(net.capacities_respected(), respected) << flow;
    }
}

// Every sequence of 4 costs among the base one, 0 and another, with a
// commodity added before each one: the last cost is the one that counts
TEST(MulticommodityCosts, EverySequence)
{
  constexpr double base = 7;
  for (int code = 0; code < 81; ++code)
    for (int when = 0; when < 16; ++when)
      {
        Net net;
        Node * s = net.insert_node();
        Node * t = net.insert_node();
        Arc * arc = net.insert_arc(s, t, 10, base);
        double want = base;
        for (int i = 0, digit = code; i < 4; ++i, digit /= 3)
          {
            if (when >> i & 1)
              net.add_commodity(s, t, 1);
            want = digit%3 == 0 ? base : digit%3 == 1 ? 0 : 3;
            arc->set_cost(1, want); // also before there are two commodities
            EXPECT_EQ(arc->cost(1), want);
          }
        net.add_commodity(s, t, 1);
        EXPECT_EQ(arc->cost(1), want) << code << ' ' << when;
        EXPECT_EQ(arc->cost(0), base); // it has none of its own
        EXPECT_EQ(arc->cost(2), base);
      }
}

// A commodity that was free and has a cost again is no longer free: a 0 in
// its vector is the base cost
TEST(MulticommodityCosts, NoLongerFree)
{
  Net net;
  Node * s = net.insert_node();
  Arc * arc = net.insert_arc(s, net.insert_node(), 10, 7);
  net.add_commodity(s, s, 0);
  arc->set_cost(0, 0);
  EXPECT_EQ(arc->cost(0), 0);
  arc->set_cost(0, 5);
  EXPECT_EQ(arc->cost(0), 5);
  arc->commodity_cost[0] = 0;
  EXPECT_EQ(arc->cost(0), 7);
}

// Costs given from the last commodity to the first one, and each of them
// free or not: none changes the others
TEST(MulticommodityCosts, InAnyOrder)
{
  for (int free = 0; free < 8; ++free)
    for (const bool backwards : {true, false})
      {
        Net net;
        Arc * arc = net.insert_arc(net.insert_node(), net.insert_node(), 10, 7);
        for (int i = 0; i < 3; ++i)
          {
            const int k = backwards ? 2 - i : i;
            arc->set_cost(k, free >> k & 1 ? 0 : k + 1);
          }
        for (int k = 0; k < 3; ++k)
          EXPECT_EQ(arc->cost(k), free >> k & 1 ? 0 : k + 1) << free << backwards;
      }
}

// The costs of a commodity may be written in its vector, where 0 is the base
// cost for one to which set_cost() did not give 0
TEST(MulticommodityCosts, WrittenInTheVector)
{
  Net net;
  Node * s = net.insert_node();
  Node * t = net.insert_node();
  Arc * arc = net.insert_arc(s, t, 10, 7);
  net.add_commodity(s, t, 1);
  net.add_commodity(s, t, 1);
  ASSERT_EQ(arc->commodity_cost.size(), 2u);
  ASSERT_EQ(arc->commodity_flow.size(), 2u);
  EXPECT_EQ(arc->cost(1), 7);
  arc->commodity_cost[1] = 4;
  EXPECT_EQ(arc->cost(1), 4);
  arc->commodity_cost[1] = 0;
  EXPECT_EQ(arc->cost(1), 7);
  // a 0 written in the vector does not undo set_cost(k, 0); another cost does
  arc->set_cost(1, 0);
  arc->commodity_cost[1] = 0;
  EXPECT_EQ(arc->cost(1), 0);
  arc->set_cost(1, arc->base_cost);
  EXPECT_EQ(arc->cost(1), 7);
}

// A set_cost() that fails at any of its allocations leaves the costs, and
// the sizes of their vectors, as they were
TEST(MulticommodityCosts, ASetCostThatFailsLeavesTheCosts)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  size_t failures = 0;
  for (bool thrown = true; thrown; )
    {
      Net net;
      Arc * arc = net.insert_arc(net.insert_node(), net.insert_node(), 10, 7);
      arc->set_cost(1, 3);
      const size_t costs = arc->commodity_cost.size(), free = arc->is_free.size();
      thrown = false;
      try
        {
          const Fail_At fail(failures + 1);
          arc->set_cost(5, 0);
        }
      catch (const std::bad_alloc &)
        {
          thrown = true;
          ++failures;
          EXPECT_EQ(arc->commodity_cost.size(), costs) << failures;
          EXPECT_EQ(arc->is_free.size(), free) << failures;
          EXPECT_EQ(arc->cost(5), 7) << failures;
          EXPECT_EQ(arc->cost(1), 3) << failures;
        }
      if (not thrown)
        EXPECT_EQ(arc->cost(5), 0);
    }
  EXPECT_EQ(failures, 2u); // the vector of the costs, then that of the free ones
}

// A commodity that comes sets the flows to 0, as before
TEST(MulticommodityCosts, ANewCommoditySetsTheFlowsToZero)
{
  Net net;
  Node * s = net.insert_node();
  Node * t = net.insert_node();
  Arc * arc = net.insert_arc(s, t, 10, 7);
  net.add_commodity(s, t, 1);
  arc->set_flow(0, 1);
  net.add_commodity(s, t, 1);
  EXPECT_EQ(arc->flow(0), 0);
  EXPECT_EQ(arc->total_flow(), 0);
}

namespace
{
  // An arc of a user, with its own init_commodities()
  struct Own_Arc : public MCF_Arc<>
  {
    size_t told = 0;

    using MCF_Arc<>::MCF_Arc;
    Own_Arc() = default;

    void init_commodities(const size_t K)
    {
      told = K;
      MCF_Arc<>::init_commodities(K);
    }
  };

  // s -> a -> t of cost 1 and 0, and s -> t of cost 5, with two commodities;
  // only s -> a is dear for the second one
  struct Sample
  {
    Net net;
    Node * s, * a, * t;

    explicit Sample(const bool with_index = false)
    {
      s = net.insert_node();
      a = net.insert_node();
      t = net.insert_node();
      Arc * sa = net.insert_arc(s, a, 4, 1);
      net.insert_arc(a, t, 4, 0);
      net.insert_arc(s, t, 4, 5);
      net.add_commodity(s, t, 2, "first");
      net.add_commodity(a, t, 1, "second");
      sa->set_cost(0, 0);
      if (with_index)
        net.build_node_index();
    }
  };

  // The place of a node in the list of its network, or -1
  int place(const Net & net, const Node * p)
  {
    int i = 0;
    for (Net::Node_Iterator it(net); it.has_curr(); it.next_ne(), ++i)
      if (it.get_curr() == p)
        return i;
    return -1;
  }

  // Whether `net` is a sample: each commodity between its own nodes, and
  // the solution
  void expect_sample(Net & net)
  {
    ASSERT_EQ(net.vsize(), 3u);
    ASSERT_EQ(net.esize(), 3u);
    ASSERT_EQ(net.num_commodities(), 2u);
    EXPECT_EQ(place(net, net.get_commodity(0).source), 0);
    EXPECT_EQ(place(net, net.get_commodity(0).sink), 2);
    EXPECT_EQ(place(net, net.get_commodity(1).source), 1);
    EXPECT_EQ(place(net, net.get_commodity(1).sink), 2);
    EXPECT_EQ(net.get_commodity(0).name, "first");
    EXPECT_EQ(net.get_commodity(1).name, "second");
    const auto result = solve_multicommodity_flow(net);
    ASSERT_TRUE(result.is_optimal());
    EXPECT_DOUBLE_EQ(result.total_cost, 0);
    EXPECT_TRUE(net.demands_satisfied());
  }

  void expect_empty(const Net & net)
  {
    EXPECT_EQ(net.vsize(), 0u);
    EXPECT_EQ(net.esize(), 0u);
    EXPECT_EQ(net.num_commodities(), 0u);
  }
}

TEST(MulticommodityCosts, TheArcOfAUserIsToldOfEachCommodity)
{
  MCF_Graph<Graph_Anode<Empty_Class>, Own_Arc> net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10, 7);
  for (size_t k = 1; k <= 3; ++k)
    {
      net.add_commodity(s, t, 1);
      EXPECT_EQ(arc->told, k);
    }
}

TEST(MulticommodityCopies, EachCommodityGoesBetweenTheNodesOfItsNetwork)
{
  { // the copy outlives the original
    auto * sample = new Sample;
    Net copy(sample->net);
    delete sample;
    expect_sample(copy);
  }
  { // over a network with its own nodes and commodities
    Net target;
    {
      Sample sample, other;
      target = other.net;
      target.add_commodity(target.get_first_node(), target.get_first_node(), 1);
      int mine;
      target.get_cookie() = &mine;
      target = sample.net;
      EXPECT_EQ(target.get_cookie(), &mine);
      expect_sample(sample.net);
    }
    expect_sample(target);
    Net & same = target;
    target = same;
    expect_sample(target);
  }
  { // moved
    Sample sample;
    Net taken(std::move(sample.net));
    expect_sample(taken);
    expect_empty(sample.net);
    Net target;
    target = std::move(taken);
    expect_sample(target);
    expect_empty(taken);
  }
  // swapped, in the two ways
  for (const bool member : {true, false})
    {
      Net other;
      Sample sample;
      if (member)
        sample.net.swap(other);
      else
        std::swap(sample.net, other);
      expect_sample(other);
      expect_empty(sample.net);
    }
  { // without commodities there is nothing to change
    Net net;
    net.insert_node();
    const Net copy(net);
    EXPECT_EQ(copy.vsize(), 1u);
    EXPECT_EQ(copy.num_commodities(), 0u);
  }
}

// The index of the nodes goes with them, if it was built
TEST(MulticommodityCopies, TheNodeIndex)
{
  Sample sample(true);
  Net copy(sample.net);
  size_t i = 0;
  for (Net::Node_Iterator it(copy); it.has_curr(); it.next_ne())
    EXPECT_EQ(copy.get_node_index(it.get_curr()), i++);
  EXPECT_ANY_THROW((void) copy.get_node_index(sample.s));

  Net other;
  other.swap(copy);
  EXPECT_EQ(other.get_node_index(other.get_first_node()), 0u);

  Sample plain;
  Net without(plain.net);
  EXPECT_ANY_THROW((void) without.get_node_index(without.get_first_node()));

  // and without commodities
  Net alone;
  alone.insert_node();
  alone.build_node_index();
  Net alone_copy(alone);
  EXPECT_EQ(alone_copy.get_node_index(alone_copy.get_first_node()), 0u);
}

// An end that is not a node of the network stays as it was
TEST(MulticommodityCopies, AnEndThatIsNotOfTheNetwork)
{
  Net net;
  Node * s = net.insert_node();
  net.add_commodity(s, nullptr, 0);
  Net copy(net);
  EXPECT_EQ(copy.get_commodity(0).source, copy.get_first_node());
  EXPECT_EQ(copy.get_commodity(0).sink, nullptr);

  Net other;
  Node * far = other.insert_node();
  net.add_commodity(s, far, 0);
  Net another(net);
  EXPECT_EQ(another.get_commodity(1).source, another.get_first_node());
  EXPECT_EQ(another.get_commodity(1).sink, far);
}

// An assignment that fails at any of its allocations leaves the target and
// the original as they were
TEST(MulticommodityCopies, AnAssignmentThatFailsChangesNothing)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";
  Sample original(true);
  size_t failures = 0;
  for (bool thrown = true; thrown;)
    {
      Net target;
      Node * p = target.insert_node();
      target.add_commodity(p, p, 3, "mine");
      thrown = false;
      try
        {
          const Fail_At fail(failures + 1);
          target = original.net;
        }
      catch (const std::bad_alloc &)
        {
          thrown = true;
          ++failures;
        }
      if (not thrown)
        {
          expect_sample(target);
          continue;
        }
      ASSERT_EQ(target.vsize(), 1u);
      ASSERT_EQ(target.num_commodities(), 1u);
      EXPECT_EQ(target.get_commodity(0).source, p);
      EXPECT_EQ(target.get_commodity(0).name, "mine");
    }
  EXPECT_GE(failures, 12u); // the nodes, the arcs, the maps and the commodities
  expect_sample(original.net);
}

static_assert(std::is_nothrow_move_constructible_v<Net>);
static_assert(std::is_nothrow_move_assignable_v<Net>);
static_assert(noexcept(std::declval<Net &>().swap(std::declval<Net &>())));

int main(int argc, char ** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

namespace
{
  template <class Flow>
  class MulticommodityIntegers : public ::testing::Test
  {};
}

using Integer_Types = ::testing::Types<signed char, unsigned char, short, unsigned short, int, unsigned, long long>;
TYPED_TEST_SUITE(MulticommodityIntegers, Integer_Types);

// The flow of a commodity between two nodes, by an arc that goes and one
// that comes back, of any amounts of a grid that reaches the largest number
// of the type: the demand is met if and only if the difference is it. The
// difference was one of the type: 60000 that come back met a demand of
// 5536 that goes in uint16_t
TYPED_TEST(MulticommodityIntegers, WhatComesBackDoesNotMeetTheDemand)
{
  using Flow = TypeParam;
  constexpr long long max = std::numeric_limits<Flow>::max();
  constexpr long long amounts[] = {0, 1, 5536 % (max / 2), max / 3, max / 2, max / 2 + 1, max - 1, max};
  size_t met = 0;
  for (const long long go : amounts)
    for (const long long come : amounts)
      for (const long long demand : amounts)
        {
          Net_Of<Flow> net;
          auto s = net.insert_node(), t = net.insert_node();
          auto a = net.insert_arc(s, t, Flow(max)), b = net.insert_arc(t, s, Flow(max));
          net.add_commodity(s, t, Flow(demand));
          a->set_flow(0, Flow(go));
          b->set_flow(0, Flow(come));
          met += go - come == demand;
          EXPECT_EQ(net.demands_satisfied(), go - come == demand) << go << ' ' << come << ' ' << demand;
        }
  EXPECT_GT(met, 5u);
}

// The flows of two commodities in one arc, or of three, whose sum may be
// beyond the type: 35000 and 35000 fitted in 60000
TYPED_TEST(MulticommodityIntegers, CommoditiesBeyondTheTypeDoNotFit)
{
  using Flow = TypeParam;
  constexpr long long max = std::numeric_limits<Flow>::max();
  if constexpr (sizeof(Flow) == sizeof(long long))
    GTEST_SKIP() << "no wider type adds them";
  else
    {
      constexpr long long amounts[] = {0, 1, max / 3, max / 2, max / 2 + 1, max};
      for (const long long x : amounts)
        for (const long long y : amounts)
          for (const long long z : amounts)
            for (const long long capacity : amounts)
              {
                Net_Of<Flow> net;
                auto s = net.insert_node(), t = net.insert_node();
                auto a = net.insert_arc(s, t, Flow(capacity));
                size_t k = 0;
                for (const long long flow : {x, y, z})
                  {
                    net.add_commodity(s, t, Flow(flow));
                    ++k;
                  }
                k = 0;
                for (const long long flow : {x, y, z})
                  a->set_flow(k++, Flow(flow));
                EXPECT_TRUE(net.demands_satisfied());
                EXPECT_EQ(net.capacities_respected(), x + y + z <= capacity) << x << ' ' << y << ' ' << z << ' ' << capacity;
              }
    }
}

namespace
{
  // An arc of a user with a traffic of its own, that total_flow() counts
  struct Busy_Arc : public MCF_Arc<Empty_Class, short>
  {
    using MCF_Arc<Empty_Class, short>::MCF_Arc;
    Busy_Arc() = default;
    short busy = 0;
    short total_flow() const { return short(MCF_Arc<Empty_Class, short>::total_flow() + busy); }
  };
}

// The total_flow() of the arc of a user counts, beside the sum of the flows
TEST(MulticommodityDemands, TheTotalOfTheArcOfAUserCounts)
{
  MCF_Graph<Graph_Anode<Empty_Class>, Busy_Arc> net;
  auto s = net.insert_node(), t = net.insert_node();
  auto a = net.insert_arc(s, t, 10);
  net.add_commodity(s, t, 6);
  a->set_flow(0, 6);
  for (const short busy : {0, 4, 5})
    {
      a->busy = busy;
      EXPECT_EQ(net.capacities_respected(), busy <= 4) << busy;
    }
}

namespace
{
  // An arc of integers whose flow() hides that of a commodity
  struct Whole_Channel : public MCF_Arc<Empty_Class, int>
  {
    using MCF_Arc<Empty_Class, int>::MCF_Arc;
    Whole_Channel() = default;
    int flow() const { return total_flow(); }
  };
}

// Without the flow of each commodity, total_flow() tells: it compiled in
// 7.11.1
TEST(MulticommodityDemands, AnArcWithoutTheFlowOfACommodityIsJudgedByItsTotal)
{
  MCF_Graph<Graph_Anode<Empty_Class>, Whole_Channel> net;
  auto s = net.insert_node(), t = net.insert_node();
  auto a = net.insert_arc(s, t, 10);
  net.add_commodity(s, t, 6);
  net.add_commodity(s, t, 5);
  a->set_flow(0, 6);
  for (const int flow : {3, 4, 5})
    {
      a->set_flow(1, flow);
      EXPECT_EQ(net.capacities_respected(), flow <= 4) << flow;
    }
}

// Costs of 1e16, 1 and -1e16, in every order of the arcs, in two
// commodities: the total is 1, in the network and in the result. It was 0
// if the 1 was between the others
TEST(MulticommodityCosts, TheTotalIsThatOfAnyOrder)
{
  int order[] = {0, 1, 2};
  do
    {
      MCF_Graph<> net;
      auto s = net.insert_node(), m = net.insert_node(), t = net.insert_node();
      auto p = net.insert_node(), q = net.insert_node();
      for (const int i : order)
        if (i == 0)
          net.insert_arc(s, m, 1e8, 1e8);
        else if (i == 1)
          net.insert_arc(p, q, 1, 1);
        else
          net.insert_arc(m, t, 1e8, -1e8);
      net.add_commodity(s, t, 1e8);
      net.add_commodity(p, q, 1);
      const auto result = solve_multicommodity_flow(net);
      ASSERT_TRUE(result.is_optimal());
      EXPECT_EQ(result.total_cost, 1) << order[0] << order[1] << order[2];
      EXPECT_EQ(net.total_cost(), 1) << order[0] << order[1] << order[2];
      EXPECT_EQ(result.commodity_costs.at(0), 0);
      EXPECT_EQ(result.commodity_costs.at(1), 1);
    }
  while (std::next_permutation(order, order + 3));
}

// The costs of one commodity along a path, 1e16, 1 and -1e16 in every order
TEST(MulticommodityCosts, TheCostOfACommodityIsThatOfAnyOrder)
{
  double costs[] = {-1e8, 1e-8, 1e8};
  do
    {
      MCF_Graph<> net;
      auto p = net.insert_node();
      const auto s = p;
      for (const double cost : costs)
        {
          auto q = net.insert_node();
          net.insert_arc(p, q, 1e8, cost);
          p = q;
        }
      net.add_commodity(s, p, 1e8);
      const auto result = solve_multicommodity_flow(net);
      ASSERT_TRUE(result.is_optimal());
      EXPECT_EQ(result.commodity_costs.at(0), 1) << costs[0] << ' ' << costs[1] << ' ' << costs[2];
      EXPECT_EQ(result.total_cost, 1);
      EXPECT_EQ(net.total_cost(), 1);
    }
  while (std::next_permutation(costs, costs + 3));
}

// The linear program takes any floating type, and an integer one with a
// warning, which the pragmas silence here: this asks what the solver asks
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
TEST(MulticommodityCosts, TheTypesOfTheLinearProgram)
{
  using multicommodity_detail::program_type_ok;
  static_assert(program_type_ok(static_cast<const double *>(nullptr)));
  static_assert(program_type_ok(static_cast<const long double *>(nullptr)));
  static_assert(program_type_ok(static_cast<const int *>(nullptr)));
  static_assert(program_type_ok(static_cast<const unsigned char *>(nullptr)));
  SUCCEED();
}
#pragma GCC diagnostic pop
