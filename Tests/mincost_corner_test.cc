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

/** @file mincost_corner_test.cc
 *  @brief Corner cases of the minimum cost flows: demands met node by
 *  node, a supply that changes, and sums of costs that do not fit the type
 *  of the flow.
 */

#include <gtest/gtest.h>
#include "allocation_failure.H"

#include <cmath>
#include <limits>
#include <random>
#include <utility>

#include <tpl_array.H>
#include <tpl_dynMapTree.H>
#include <tpl_mincost.H>
#include <tpl_netcost.H>

using namespace Aleph;

namespace
{
  template <class F>
  using Cost_Net = Net_Cost_Graph<Net_Cost_Node<Empty_Class>, Net_Cost_Arc<Empty_Class, F>>;

  // A small network at random, with the nodes in an array, and demands
  // that add up to 0: some nodes supply what others demand. The costs are
  // not negative, so that it has no cycle of negative cost
  template <class F>
  struct Random_Transshipment
  {
    Cost_Net<F> net;
    Array<typename Cost_Net<F>::Node *> nodes;
    Array<F> demand;

    explicit Random_Transshipment(std::mt19937 & rng)
    {
      const int n = std::uniform_int_distribution<int>(2, 7)(rng);
      std::uniform_int_distribution<int> node(0, n - 1), cap(0, 4), cost(0, 5), amount(1, 3);
      for (int i = 0; i < n; ++i)
        {
          nodes.append(net.insert_node());
          demand.append(F(0));
        }
      for (int i = 0, m = std::uniform_int_distribution<int>(0, 2*n)(rng); i < m; ++i)
        if (const int u = node(rng), v = node(rng); u != v)
          net.insert_arc(nodes(u), nodes(v), F(cap(rng)), F(cost(rng)));
      for (int i = 0, k = std::uniform_int_distribution<int>(0, n)(rng); i < k; ++i)
        {
          const F d = F(amount(rng));
          demand(node(rng)) += d;  // supplies it
          demand(node(rng)) -= d;  // demands it
        }
    }

    F demand_of(typename Cost_Net<F>::Node * p) const
    {
      for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes(i) == p)
          return demand(i);
      return F(0);
    }

    TransshipmentResult<F> solve()
    {
      return solve_transshipment(net, [this] (auto p) { return demand_of(p); });
    }

    // Some flow within the capacity of each arc, as one of other demands
    void scramble(std::mt19937 & rng)
    {
      for (Arc_Iterator<Cost_Net<F>> it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr_ne();
          a->flow = F(std::uniform_int_distribution<int>(0, int(a->cap))(rng));
        }
    }

    Array<F> flows() const
    {
      Array<F> ret;
      for (Arc_Iterator<Cost_Net<F>> it(net); it.has_curr(); it.next_ne())
        ret.append(it.get_curr_ne()->flow);
      return ret;
    }

    // Whether the flow of the arcs is one that r describes, for these
    // demands: within each capacity, of cost and value those of r, and
    // what each node ships out, between 0 and its supply, or what it
    // takes, between 0 and its demand, all of them if r is feasible. The
    // flow of least cost may not be unique: costs that tie break by the
    // order of the pointers
    ::testing::AssertionResult ships(const TransshipmentResult<F> & r) const
    {
      F cost{0}, shipped{0};
      for (Arc_Iterator<Cost_Net<F>> it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr_ne();
          if (a->flow < F(0) or a->flow > a->cap)
            return ::testing::AssertionFailure() << "flow " << a->flow << " of capacity " << a->cap;
          cost += a->flow * a->cost;
        }
      for (size_t i = 0; i < nodes.size(); ++i)
        {
          const F out = net.get_out_flow(nodes(i)) - net.get_in_flow(nodes(i)), d = demand(i);
          const bool ok = d >= F(0) ? F(0) <= out and out <= d : d <= out and out <= F(0);
          if (not ok or (r.feasible and out != d))
            return ::testing::AssertionFailure() << "node " << i << " ships " << out << " of " << d;
          if (d > F(0))
            shipped += out;
        }
      if (cost != r.total_cost or shipped != r.total_flow)
        return ::testing::AssertionFailure() << "cost " << cost << " and value " << shipped
                                             << ", not " << r.total_cost << " and " << r.total_flow;
      return ::testing::AssertionSuccess();
    }
  };
}

template <class F>
class MinCostCorners : public ::testing::Test
{};

using Flow_Types = ::testing::Types<int, double>;
TYPED_TEST_SUITE(MinCostCorners, Flow_Types);

// A second call ships the demands as the first, and a third with no
// demands leaves no flow: the flow of a call before does not count
TYPED_TEST(MinCostCorners, ASecondTransshipmentStartsFromZero)
{
  using F = TypeParam;
  Cost_Net<F> net;
  auto s = net.insert_node(), t = net.insert_node();
  auto a = net.insert_arc(s, t, F(2), F(3));
  F d = 1;
  auto demand = [&] (auto p) { return p == s ? d : p == t ? -d : F(0); };
  for (int run = 1; run <= 2; ++run)
    {
      const auto r = solve_transshipment(net, demand);
      EXPECT_TRUE(r.feasible) << "run " << run;
      EXPECT_EQ(r.total_flow, F(1)) << "run " << run;
      EXPECT_EQ(r.total_cost, F(3)) << "run " << run;
      EXPECT_EQ(a->flow, F(1)) << "run " << run;
    }

  d = 0;
  const auto r = solve_transshipment(net, demand);
  EXPECT_TRUE(r.feasible);
  EXPECT_EQ(r.total_flow, F(0));
  EXPECT_EQ(r.total_cost, F(0));
  EXPECT_EQ(a->flow, F(0));

  // nor when the demands do not balance
  a->flow = 2;
  const auto u = solve_transshipment(net, [&] (auto p) { return p == s ? F(1) : F(0); });
  EXPECT_FALSE(u.feasible);
  EXPECT_EQ(a->flow, F(0));
}

// Whatever flow the arcs have on entry, the result is that of the same
// network without flow, and the flow that is left is a solution of these
// demands, of the cost and value that the result gives
TYPED_TEST(MinCostCorners, TheFlowOfTheEntryDoesNotCount)
{
  using F = TypeParam;
  size_t feasible = 0, infeasible = 0;
  for (unsigned seed = 0; seed < 2000; ++seed)
    {
      std::mt19937 rng(seed), twin(seed);
      Random_Transshipment<F> fresh(rng), used(twin);
      const auto want = fresh.solve();
      used.scramble(twin);
      const auto got = used.solve();
      ASSERT_EQ(got.feasible, want.feasible) << "seed " << seed;
      ASSERT_EQ(got.total_flow, want.total_flow) << "seed " << seed;
      ASSERT_EQ(got.total_cost, want.total_cost) << "seed " << seed;
      ASSERT_TRUE(fresh.ships(want)) << "seed " << seed;
      ASSERT_TRUE(used.ships(got)) << "seed " << seed;
      ++(got.feasible ? feasible : infeasible);
    }
  EXPECT_GT(feasible, 200u);
  EXPECT_GT(infeasible, 200u);
}

// If it throws, the arcs have the flows of the entry, and the super nodes
// are gone: a cycle of negative cost, and each allocation that fails
TYPED_TEST(MinCostCorners, ATransshipmentThatThrowsKeepsTheFlows)
{
  using F = TypeParam;
  {
    Cost_Net<F> net;
    auto s = net.insert_node(), t = net.insert_node();
    auto u = net.insert_node(), v = net.insert_node();
    auto st = net.insert_arc(s, t, F(2), F(1));
    auto uv = net.insert_arc(u, v, F(1), F(-2));
    auto vu = net.insert_arc(v, u, F(1), F(1));
    st->flow = 2;
    uv->flow = 1;
    vu->flow = 0;
    EXPECT_THROW(solve_transshipment(net, [&] (auto p) { return p == s ? F(1) : p == t ? F(-1) : F(0); }),
                 std::domain_error);
    EXPECT_EQ(st->flow, F(2));
    EXPECT_EQ(uv->flow, F(1));
    EXPECT_EQ(vu->flow, F(0));
    EXPECT_EQ(net.get_num_nodes(), 4u);
    EXPECT_EQ(net.get_num_arcs(), 3u);
  }

#if ALEPH_ALLOCATION_FAILURE_UNDER_TSAN
  GTEST_SKIP() << "ThreadSanitizer replaces operator new";
#else
  std::mt19937 rng(7);
  size_t throws = 0;
  for (unsigned seed = 0; seed < 40; ++seed)
    {
      std::mt19937 one(seed);
      Random_Transshipment<F> b(one);
      for (size_t k = 1; ; ++k)
        {
          b.scramble(rng);
          const auto entry = b.flows();
          const size_t nodes = b.net.get_num_nodes(), arcs = b.net.get_num_arcs();
          bool threw = false;
          {
            Fail_At fail(k);
            try
              {
                (void) b.solve();
              }
            catch (const std::bad_alloc &)
              {
                threw = true;
              }
          }
          if (not threw)
            break;
          ++throws;
          const auto now = b.flows();
          ASSERT_EQ(now.size(), entry.size()) << "seed " << seed << ", allocation " << k;
          for (size_t i = 0; i < now.size(); ++i)
            ASSERT_EQ(now(i), entry(i)) << "seed " << seed << ", allocation " << k << ", arc " << i;
          ASSERT_EQ(b.net.get_num_nodes(), nodes) << "seed " << seed << ", allocation " << k;
          ASSERT_EQ(b.net.get_num_arcs(), arcs) << "seed " << seed << ", allocation " << k;
        }
    }
  EXPECT_GT(throws, 100u);
#endif
}

namespace
{
  // A network at random, in tenths for a double flow and in units of a
  // tenth for a long long one, the same: some capacities and amounts are
  // 1e9 times the others. The verdict of the double one, whose tenths
  // round, must be that of the exact one
  struct Tenths_Transshipment
  {
    Cost_Net<double> real;
    Cost_Net<long long> exact;
    Array<Cost_Net<double>::Node *> rnodes;
    Array<Cost_Net<long long>::Node *> enodes;
    Array<long long> demand;  // in tenths

    explicit Tenths_Transshipment(std::mt19937 & rng)
    {
      const int n = std::uniform_int_distribution<int>(2, 7)(rng);
      std::uniform_int_distribution<int> node(0, n - 1), cost(0, 5), coin(0, 2);
      std::uniform_int_distribution<long long> tenths(1, 40);
      auto amount = [&] { return tenths(rng) * (coin(rng) == 0 ? 1'000'000'000LL : 1LL); };
      for (int i = 0; i < n; ++i)
        {
          rnodes.append(real.insert_node());
          enodes.append(exact.insert_node());
          demand.append(0);
        }
      for (int i = 0, m = std::uniform_int_distribution<int>(0, 2*n)(rng); i < m; ++i)
        if (const int u = node(rng), v = node(rng); u != v)
          {
            const long long cap = amount();
            const int c = cost(rng);
            real.insert_arc(rnodes(u), rnodes(v), double(cap) / 10, double(c));
            exact.insert_arc(enodes(u), enodes(v), cap, c);
          }
      for (int i = 0, k = std::uniform_int_distribution<int>(1, n)(rng); i < k; ++i)
        {
          const long long d = amount();
          demand(node(rng)) += d;
          demand(node(rng)) -= d;
        }
    }

    template <class Net, class Nodes>
    static auto solve(Net & net, const Nodes & nodes, const Array<long long> & demand, double scale)
    {
      return solve_transshipment(net, [&] (auto p)
        {
          for (size_t i = 0; i < nodes.size(); ++i)
            if (nodes(i) == p)
              return typename Net::Flow_Type(double(demand(i)) / scale);
          return typename Net::Flow_Type(0);
        });
    }
  };
}

// A demand of 1 that nothing reaches, beside one of 1e10 that is met: the
// total that is shipped is within 1e-9 of that of the supplies, and still
// it is not feasible
TYPED_TEST(MinCostCorners, ADemandFarSmallerThanTheOthersCounts)
{
  using F = TypeParam;
  const F big = std::is_floating_point_v<F> ? F(1e10) : F(1'000'000);
  {
    Cost_Net<F> net;
    auto s = net.insert_node(), t = net.insert_node(), z = net.insert_node();
    net.insert_arc(s, t, big, F(1));
    const auto r = solve_transshipment(net, [&] (auto p) { return p == s ? big + 1 : p == t ? -big : F(-1); });
    EXPECT_FALSE(r.feasible);
    EXPECT_EQ(net.get_in_flow(z), F(0));
  }
  {
    // the same as a supply: one of 1 that nothing ships
    Cost_Net<F> net;
    auto s = net.insert_node(), t = net.insert_node();
    net.insert_node();  // it supplies 1
    net.insert_arc(s, t, big, F(1));
    const auto r = solve_transshipment(net, [&] (auto p) { return p == s ? big : p == t ? -(big + 1) : F(1); });
    EXPECT_FALSE(r.feasible);
  }
  {
    // nor beside an arc that carries nothing, of a capacity that stands
    // for one without a bound: it is no scale of rounding
    Cost_Net<F> net;
    auto s = net.insert_node(), t = net.insert_node(), z = net.insert_node(), w = net.insert_node();
    net.insert_arc(s, t, big, F(1));
    net.insert_arc(w, s, std::is_floating_point_v<F> ? F(1e18) : std::numeric_limits<F>::max() / 2, F(1));
    const auto r = solve_transshipment(net, [&] (auto p) { return p == s ? big + 1 : p == t ? -big : p == z ? F(-1) : F(0); });
    EXPECT_FALSE(r.feasible);
  }
  {
    // and one that is reached counts as met
    Cost_Net<F> net;
    auto s = net.insert_node(), t = net.insert_node(), z = net.insert_node();
    net.insert_arc(s, t, big, F(1));
    net.insert_arc(s, z, F(1), F(1));
    const auto r = solve_transshipment(net, [&] (auto p) { return p == s ? big + 1 : p == t ? -big : F(-1); });
    EXPECT_TRUE(r.feasible);
    EXPECT_EQ(net.get_in_flow(z), F(1));
  }
}

// Networks in tenths, with amounts of two scales 1e9 apart: a double flow
// says feasible exactly when the same network in units of a tenth does
TEST(MinCostCornersTenths, TheVerdictIsThatOfTheExactNetwork)
{
  size_t feasible = 0, infeasible = 0;
  for (unsigned seed = 0; seed < 3000; ++seed)
    {
      std::mt19937 rng(seed);
      Tenths_Transshipment t(rng);
      const auto want = Tenths_Transshipment::solve(t.exact, t.enodes, t.demand, 1);
      const auto got = Tenths_Transshipment::solve(t.real, t.rnodes, t.demand, 10);
      ASSERT_EQ(got.feasible, want.feasible) << "seed " << seed << ": exact " << want.total_flow << " at " << want.total_cost << ", double " << got.total_flow << " at " << got.total_cost;
      ++(want.feasible ? feasible : infeasible);
    }
  EXPECT_GT(feasible, 300u);
  EXPECT_GT(infeasible, 300u);
}

namespace
{
  // A network at random, the same with an int flow and with a long long
  // one, of a source, the first node, and a sink, the last one: costs from
  // 0 to 5, and some arcs of a cost of 1e9, which stand for forbidden ones,
  // that a flow of least cost takes only if it must
  struct Forbidden_Arcs
  {
    Cost_Net<int> narrow;
    Cost_Net<long long> wide;

    explicit Forbidden_Arcs(std::mt19937 & rng)
    {
      const int n = std::uniform_int_distribution<int>(2, 7)(rng);
      std::uniform_int_distribution<int> node(0, n - 1), cap(1, 4), cost(0, 5), coin(0, 3);
      Array<Cost_Net<int>::Node *> np;
      Array<Cost_Net<long long>::Node *> wp;
      for (int i = 0; i < n; ++i)
        {
          np.append(narrow.insert_node());
          wp.append(wide.insert_node());
        }
      auto arc = [&] (int u, int v)
        {
          const int k = cap(rng), c = coin(rng) == 0 ? 1'000'000'000 : cost(rng);
          narrow.insert_arc(np(u), np(v), k, c);
          wide.insert_arc(wp(u), wp(v), k, c);
        };

      // nothing into the source nor out of the sink; every other node with
      // arcs in and out, so that the source and the sink are the only ones
      for (int i = 0, m = std::uniform_int_distribution<int>(1, 3*n)(rng); i < m; ++i)
        if (const int u = node(rng), v = node(rng); u != v and u != n - 1 and v != 0)
          arc(u, v);
      for (int v = 1; v < n - 1; ++v)
        {
          if (narrow.get_in_degree(np(v)) == 0)
            arc(0, v);
          if (narrow.get_out_degree(np(v)) == 0)
            arc(v, n - 1);
        }
      if (narrow.get_out_degree(np(0)) == 0 or narrow.get_in_degree(np(n - 1)) == 0)
        arc(0, n - 1);
    }
  };

  // The cost of the flow of a network, in long long, where it fits
  template <class Net>
  long long cost_in_long_long(const Net & net)
  {
    long long cost = 0;
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      cost += static_cast<long long>(it.get_curr_ne()->flow) * it.get_curr_ne()->cost;
    return cost;
  }

  template <class Net>
  bool without_flow(const Net & net)
  {
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      if (it.get_curr_ne()->flow != 0)
        return false;
    return true;
  }
}

// With an int flow, the potentials and the distances of a path of arcs of
// cost 1e9 overflowed: the paths of least cost did not end, and the
// network simplex took the expensive arcs, or threw. Both give the flow
// of least cost of the same network in long long; the paths, which give
// its cost in the type of the flow, overflow_error if it does not fit in
// an int, with the flows of the entry
TEST(MinCostCornersWide, ForbiddenArcsCostWhatTheyCostInLongLong)
{
  size_t fits = 0, overflows = 0;
  for (unsigned seed = 0; seed < 1000; ++seed)
    {
      std::mt19937 rng(seed);
      Forbidden_Arcs ssp(rng);
      const auto [flow, cost] = successive_shortest_paths(ssp.wide);
      if (cost <= std::numeric_limits<int>::max())
        {
          const auto [nflow, ncost] = successive_shortest_paths(ssp.narrow);
          ASSERT_EQ(nflow, flow) << "seed " << seed;
          ASSERT_EQ(ncost, cost) << "seed " << seed;
          ASSERT_EQ(cost_in_long_long(ssp.narrow), cost) << "seed " << seed;
          ++fits;
        }
      else
        {
          ASSERT_THROW(successive_shortest_paths(ssp.narrow), std::overflow_error) << "seed " << seed;
          ASSERT_TRUE(without_flow(ssp.narrow)) << "seed " << seed;
          ++overflows;
        }

      std::mt19937 twin(seed);
      Forbidden_Arcs simplex(twin);
      max_flow_min_cost_by_network_simplex(simplex.narrow);
      ASSERT_EQ(simplex.narrow.flow_value(), flow) << "seed " << seed;
      ASSERT_EQ(cost_in_long_long(simplex.narrow), cost) << "seed " << seed;
    }
  EXPECT_GT(fits, 200u);
  EXPECT_GT(overflows, 20u);
}

// A long long flow sums its costs in its own type: a product or a sum
// beyond it throws overflow_error, with the flows of the entry; one at
// its bounds does not
TEST(MinCostCornersWide, TheCostOfALongLongFlowIsChecked)
{
  constexpr long long half = std::numeric_limits<long long>::max() / 2;  // 2^62 - 1
  struct Case
  {
    long long cap1, cost1, cap2, cost2;
    bool fits;
  };
  for (const auto & [k1, c1, k2, c2, fits] : {Case{2, half, 0, 0, true}, Case{3, half, 0, 0, false},
                                              Case{2, -half, 0, 0, true}, Case{3, -half, 0, 0, false},
                                              Case{1, half, 1, half, true}, Case{1, half, 1, half + 2, false},
                                              Case{1, -half, 1, -half - 2, true},
                                              Case{1, -half, 1, -half - 3, false}})
    {
      Cost_Net<long long> net;
      auto s = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, t, k1, c1);
      if (k2 > 0)
        net.insert_arc(s, t, k2, c2);
      if (fits)
        {
          const auto [flow, cost] = successive_shortest_paths(net);
          EXPECT_EQ(flow, k1 + k2) << c1 << ' ' << c2;
          EXPECT_EQ(cost, k1 * c1 + k2 * c2) << c1 << ' ' << c2;
        }
      else
        {
          EXPECT_THROW(successive_shortest_paths(net), std::overflow_error) << c1 << ' ' << c2;
          EXPECT_TRUE(without_flow(net)) << c1 << ' ' << c2;
        }
    }
}

// A cycle of negative cost apart from the paths: one of -1.1e9 in an int,
// whose potentials went below INT_MIN, and one of -2^62 in a long long,
// below LLONG_MIN, saturated, and the cycle passed. The first is a
// negative cycle; the sums of the second do not fit in its type. The
// flows stay those of the entry
TEST(MinCostCornersWide, ALargeNegativeCycleIsSeen)
{
  {
    Cost_Net<int> net;
    auto s = net.insert_node(), t = net.insert_node(), u = net.insert_node(), v = net.insert_node();
    net.insert_arc(s, t, 1, 1);
    net.insert_arc(u, v, 1, -1'100'000'000);
    net.insert_arc(v, u, 1, 0);
    EXPECT_THROW(successive_shortest_paths(net), std::domain_error);
    EXPECT_TRUE(without_flow(net));
  }
  {
    constexpr long long half = std::numeric_limits<long long>::max() / 2;
    Cost_Net<long long> net;
    auto s = net.insert_node(), t = net.insert_node(), u = net.insert_node(), v = net.insert_node();
    net.insert_arc(s, t, 1, 1);
    net.insert_arc(u, v, 1, -half);
    net.insert_arc(v, u, 1, 0);
    EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
    EXPECT_TRUE(without_flow(net));
  }
}

// The distances of the paths, sums of costs, do not saturate: one beyond
// the type throws overflow_error, and one within it is taken. A distance
// that saturated to max() was taken for a node that the source does not
// reach, and the flow of a path of 2^63 was 0. A cycle apart, whose
// potentials are those of nodes not reached, above the type, does not
// throw
TEST(MinCostCornersWide, TheDistancesOfThePathsAreChecked)
{
  constexpr long long quarter = std::numeric_limits<long long>::max() / 4 + 1;  // 2^61
  for (const int arcs : {3, 4, 5})
    {
      // a chain of arcs of 2^61, or of -2^61, from the source to the sink:
      // 3 add up to 1.5 2^62, 4 to 2^63, beyond the type, and 5 more
      for (const long long sign : {1LL, -1LL})
        {
          Cost_Net<long long> net;
          auto p = net.insert_node();
          {
            auto z = net.insert_node(), w = net.insert_node();  // apart
            net.insert_arc(z, w, 1, 1);
            net.insert_arc(w, z, 1, 1);
          }
          for (int i = 0; i < arcs; ++i)
            {
              auto q = net.insert_node();
              net.insert_arc(p, q, 1, sign * quarter);
              p = q;
            }
          if (arcs == 3)
            {
              const auto [flow, cost] = successive_shortest_paths(net);
              EXPECT_EQ(flow, 1) << sign;
              EXPECT_EQ(cost, sign * 3 * quarter) << sign;
            }
          else if (sign > 0 or arcs > 4)
            {
              EXPECT_THROW(successive_shortest_paths(net), std::overflow_error) << arcs << ' ' << sign;
              EXPECT_TRUE(without_flow(net)) << arcs << ' ' << sign;
            }
          else
            {
              // -2^63 is the least long long
              const auto [flow, cost] = successive_shortest_paths(net);
              EXPECT_EQ(flow, 1);
              EXPECT_EQ(cost, std::numeric_limits<long long>::min());
            }
        }
    }
}

// ssp_init_potentials() and ssp_shortest_path(), public, add up in the
// type of the flow as before: a sum beyond it stops at the bound that it
// passes, and they do not throw. The field in_tree marks the nodes that
// the paths reach, as its documentation says; it was always false
TEST(MinCostCornersWide, ThePublicHelpersSaturateAsBefore)
{
  using Net = Cost_Net<long long>;
  constexpr long long half = std::numeric_limits<long long>::max() / 2;
  constexpr long long quarter = std::numeric_limits<long long>::max() / 4 + 1;
  Net net;
  auto s = net.insert_node(), t = net.insert_node(), u = net.insert_node(), v = net.insert_node();
  net.insert_arc(s, t, 1, 1);
  net.insert_arc(u, v, 1, -half);
  net.insert_arc(v, u, 1, 0);
  // the residual of an arc with flow lowers w below the least number
  auto w = net.insert_node();
  net.insert_arc(w, v, 1, half)->flow = 1;
  Array<SSP_Node_Info<long long>> info(net.vsize(), SSP_Node_Info<long long>{});
  size_t i = 0;
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    NODE_COOKIE(it.get_curr_ne()) = &info(i++);

  EXPECT_NO_THROW(ssp_init_potentials(net, s));
  EXPECT_EQ(ssp_info<Net>(v).potential, std::numeric_limits<long long>::min());
  EXPECT_EQ(ssp_info<Net>(w).potential, std::numeric_limits<long long>::min());

  // a chain of four arcs of 2^61 from s, with the potentials at 0: the
  // distance of its end, 2^63, stops at the largest number, as that of a
  // node not reached
  auto p = s;
  for (int k = 0; k < 4; ++k)
    {
      auto q = net.insert_node();
      net.insert_arc(p, q, 1, quarter);
      p = q;
    }
  Array<SSP_Node_Info<long long>> more(net.vsize(), SSP_Node_Info<long long>{});
  i = 0;
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    NODE_COOKIE(it.get_curr_ne()) = &more(i++);
  bool reached = true;
  EXPECT_NO_THROW(reached = ssp_shortest_path(net, s, p));
  EXPECT_FALSE(reached);
  EXPECT_EQ(ssp_info<Net>(p).distance, std::numeric_limits<long long>::max());
  EXPECT_TRUE(ssp_info<Net>(s).in_tree);
  EXPECT_TRUE(ssp_info<Net>(t).in_tree);
  EXPECT_FALSE(ssp_info<Net>(p).in_tree);

  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    NODE_COOKIE(it.get_curr_ne()) = nullptr;
}

// A distance at the largest number is one, as a node is reached when it
// is in the tree: a path whose costs add up to it exactly takes its flow,
// as an arc of cost LLONG_MAX alone, or of DBL_MAX with a double flow,
// which had none; one beyond it, which alone reaches the sink, throws;
// and beside a cheaper path to the same node it is not taken, and does
// not throw, as two parallel arcs of costs 0 and LLONG_MAX did
TEST(MinCostCornersWide, ADistanceAtTheLargestNumberIsOne)
{
  constexpr long long most = std::numeric_limits<long long>::max();
  constexpr long long half = most / 2;  // 2^62 - 1
  for (const long long last : {half, half + 1, half + 2})
    {
      Cost_Net<long long> net;
      auto s = net.insert_node(), m = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, m, 1, half);
      net.insert_arc(m, t, 1, last);
      if (last == half + 2)
        {
          EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
          EXPECT_TRUE(without_flow(net));
          continue;
        }
      const auto [flow, cost] = successive_shortest_paths(net);
      EXPECT_EQ(flow, 1) << last;
      EXPECT_EQ(cost, half + last) << last;
    }

  {
    Cost_Net<long long> net;
    net.insert_arc(net.insert_node(), net.insert_node(), 1, most);
    const auto [flow, cost] = successive_shortest_paths(net);
    EXPECT_EQ(flow, 1);
    EXPECT_EQ(cost, most);
  }

  // the arc of LLONG_MAX first, and second
  for (const bool expensive_first : {true, false})
    {
      Cost_Net<long long> net;
      auto s = net.insert_node(), m = net.insert_node(), t = net.insert_node();
      if (expensive_first)
        net.insert_arc(s, m, 1, most);
      net.insert_arc(s, m, 1, 0);
      if (not expensive_first)
        net.insert_arc(s, m, 1, most);
      net.insert_arc(m, t, 1, 0);
      const auto [flow, cost] = successive_shortest_paths(net);
      EXPECT_EQ(flow, 1) << expensive_first;
      EXPECT_EQ(cost, 0) << expensive_first;
    }

  // a path beyond the type to a node that a cheaper one reaches, before
  // and after the flow
  {
    Cost_Net<long long> net;
    auto s = net.insert_node(), a = net.insert_node(), m = net.insert_node(), t = net.insert_node();
    net.insert_arc(s, a, 1, half + 1);
    net.insert_arc(a, m, 1, half + 1);
    net.insert_arc(s, m, 1, 3);
    net.insert_arc(s, m, 1, 4);
    net.insert_arc(m, t, 1, 0);
    const auto [flow, cost] = successive_shortest_paths(net);
    EXPECT_EQ(flow, 1);
    EXPECT_EQ(cost, 3);
  }

  constexpr double dbl_most = std::numeric_limits<double>::max();
  const auto a = solve_assignment<double>({{dbl_most}});
  EXPECT_TRUE(a.feasible);
  EXPECT_EQ(a.total_cost, dbl_most);
  const auto t = solve_transportation<double>({1}, {1}, {{dbl_most}});
  EXPECT_TRUE(t.feasible);
  EXPECT_EQ(t.total_cost, dbl_most);
  const auto b = solve_assignment<long long>({{most}});
  EXPECT_TRUE(b.feasible);
  EXPECT_EQ(b.total_cost, most);
}

// A path beyond the type that reaches a node first, before the cheaper
// path that reaches it later, does not take it: m, beyond the type
// through a, and at half + 2 through b, which Dijkstra takes after a
TEST(MinCostCornersWide, APathBeyondTheTypeThatComesFirstTakesNoNode)
{
  constexpr long long half = std::numeric_limits<long long>::max() / 2;
  Cost_Net<long long> net;
  auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node();
  auto m = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, a, 1, half + 1);
  net.insert_arc(s, b, 1, half + 2);
  net.insert_arc(a, m, 1, half + 1);
  net.insert_arc(b, m, 1, 0);
  net.insert_arc(m, t, 1, 0);
  const auto [flow, cost] = successive_shortest_paths(net);
  EXPECT_EQ(flow, 1);
  EXPECT_EQ(cost, half + 2);
}

// With a double flow, a distance at DBL_MAX is one, and one beyond it is
// infinity: a path of two arcs of cost DBL_MAX, which alone reaches the
// sink, throws; and a node at a distance of DBL_MAX exactly, v, is
// reached, and its potential goes up by it: in the second path, the arc
// from v to t has a reduced cost of 0.5 DBL_MAX, and the path through w,
// of 0.75 DBL_MAX, is not taken
TEST(MinCostCornersWide, ADistanceAtTheLargestDoubleIsOne)
{
  constexpr double most = std::numeric_limits<double>::max();
  {
    Cost_Net<double> net;
    auto s = net.insert_node(), m = net.insert_node(), t = net.insert_node();
    net.insert_arc(s, m, 1.0, most);
    net.insert_arc(m, t, 1.0, most);
    EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
    EXPECT_TRUE(without_flow(net));
  }
  {
    Cost_Net<double> net;
    auto s = net.insert_node(), v = net.insert_node(), w = net.insert_node();
    auto t = net.insert_node(), z = net.insert_node();
    net.insert_arc(s, t, 1.0, 0.0);
    net.insert_arc(s, v, 1.0, most);
    net.insert_arc(v, t, 1.0, -most / 2);
    net.insert_arc(s, w, 1.0, 0.75 * most);
    net.insert_arc(w, t, 1.0, 0.0);
    net.insert_arc(t, z, 2.0, 0.0);
    const auto [flow, cost] = successive_shortest_paths(net);
    EXPECT_EQ(flow, 2.0);
    EXPECT_EQ(cost, most / 2);
  }
}

namespace
{
  /// The networks of AReducedCostTakesTheOrderOfItsSumsThatFits in T,
  /// where `half` is half the range of T and `unit` its least step
  /// there: 2^62 and 1 in a long long, and 2^1023 and 2^971 in a double,
  /// whose sums of multiples of 2^971 are exact up to DBL_MAX, and go
  /// beyond it, to infinity, where those of a long long overflow.
  template <typename T>
  void expect_the_order_of_the_sums_that_fits(const T half, const T unit)
  {
    {
      Cost_Net<T> net;
      auto s = net.insert_node(), u = net.insert_node(), v = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, u, 1, -(half + 5 * unit));
      net.insert_arc(s, v, 1, -half);
      net.insert_arc(u, v, 1, half + unit);
      net.insert_arc(v, t, 1, 0);
      const auto [flow, cost] = successive_shortest_paths(net);
      EXPECT_EQ(flow, 1);
      EXPECT_EQ(cost, -half);
    }
    struct Backward { T to_u, u_to_v, to_w, cost; };
    for (const auto & [to_u, u_to_v, to_w, want] : {Backward{-half, unit, half, unit},
                                                    Backward{2 * unit, -(half + 2 * unit), half - unit, -unit}})
      {
        Cost_Net<T> net;
        auto s = net.insert_node(), u = net.insert_node(), v = net.insert_node();
        auto w = net.insert_node(), t = net.insert_node();
        net.insert_arc(s, u, 2, to_u);
        net.insert_arc(u, v, 1, u_to_v);
        net.insert_arc(v, t, 2, 0);
        net.insert_arc(s, w, 2, to_w);
        net.insert_arc(w, v, 2, 0);
        const auto [flow, cost] = successive_shortest_paths(net);
        EXPECT_EQ(flow, 2) << to_u;
        EXPECT_EQ(cost, want) << to_u;
      }
  }
}

// A reduced cost is computed in the order of its sums that fits, when
// the other does not: forward, cost + pi_u - pi_v, beside cost - pi_v,
// which does not fit; and backward, through the residual of an arc u -> v
// with flow when v has got the potential of a second path, through w,
// pi_v - cost - pi_u beside pi_v - pi_u, and pi_v - pi_u - cost beside
// pi_v - cost, which do not fit. The potentials of Bellman-Ford are at
// most 0. In a double, the same networks, where a sum beyond the type is
// infinity, and one of costs of 0.75 DBL_MAX, where the reduced cost of
// u -> v, after the first path, was infinity in its first order, and the
// node v, which only it reached, threw
TEST(MinCostCornersWide, AReducedCostTakesTheOrderOfItsSumsThatFits)
{
  expect_the_order_of_the_sums_that_fits<long long>(1LL << 62, 1);
  expect_the_order_of_the_sums_that_fits<double>(0x1p1023, 0x1p971);
  {
    const double big = std::numeric_limits<double>::max() * 0.75;
    Cost_Net<double> net;
    auto s = net.insert_node(), u = net.insert_node(), v = net.insert_node(), t = net.insert_node();
    net.insert_arc(s, v, 1, big);
    net.insert_arc(s, u, 1, big);
    net.insert_arc(u, v, 1, big);
    net.insert_arc(v, t, 1, -big);
    const auto [flow, cost] = successive_shortest_paths(net);
    EXPECT_EQ(flow, 1);
    EXPECT_EQ(cost, 0);
  }

  // Backward in a double, where a reduced cost beyond the type, as that
  // of 0 -> 1 here, is that of a path beyond it, and does not throw at
  // once, as in a long long: in the last search, the residual of 2 -> 1,
  // whose reduced cost fits only in its second order, reaches 2, which
  // threw as a node that only paths beyond the type reach. The flow is of
  // least cost: with 1 through 2 -> 1, and not 0, whose cost, 4 quarters
  // and 12 units, is beyond the type
  {
    const double quarter = 0x1p1022, unit = 0x1p971;
    Cost_Net<double> net;
    auto n0 = net.insert_node(), n1 = net.insert_node(), n2 = net.insert_node(), n3 = net.insert_node();
    net.insert_arc(n1, n3, 2, 3 * unit);
    net.insert_arc(n2, n1, 1, -(2 * quarter + unit));
    net.insert_arc(n0, n1, 2, 2 * quarter + 2 * unit);
    net.insert_arc(n0, n2, 2, -quarter + unit);
    net.insert_arc(n2, n3, 1, quarter + unit);
    const auto [flow, cost] = successive_shortest_paths(net);
    EXPECT_EQ(flow, 3);
    EXPECT_EQ(cost, -quarter + 10 * unit);
  }
}

// A potential beyond the type throws, as that of a node that only paths
// beyond it reach, though its reduced distance fits: p, which the second
// path reaches only through q, or back through t and x, at 2^63, in a long
// long; and in a double, at 1.25 DBL_MAX, back through t and x, which was
// infinity: its reduced costs, inf - inf, were NaN
TEST(MinCostCornersWide, APotentialBeyondTheTypeThrows)
{
  constexpr long long e62 = 1LL << 62;
  {
    Cost_Net<long long> net;
    auto s = net.insert_node(), p = net.insert_node(), x = net.insert_node(), t = net.insert_node();
    auto q = net.insert_node(), r = net.insert_node();
    net.insert_arc(s, t, 1, 5);
    net.insert_arc(s, p, 1, e62 + 10);
    net.insert_arc(p, x, 1, -e62);
    net.insert_arc(x, t, 1, 0);
    net.insert_arc(s, q, 1, e62);
    net.insert_arc(q, p, 1, e62);
    net.insert_arc(s, r, 1, e62);
    net.insert_arc(r, t, 1, 0);
    EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
    EXPECT_TRUE(without_flow(net));
  }
  {
    constexpr double most = std::numeric_limits<double>::max();
    Cost_Net<double> net;
    auto s = net.insert_node(), p = net.insert_node(), x = net.insert_node();
    auto t = net.insert_node(), r = net.insert_node();
    net.insert_arc(s, p, 1.0, most / 2);
    net.insert_arc(p, x, 1.0, -most / 2);
    net.insert_arc(x, t, 1.0, 0.0);
    net.insert_arc(s, r, 1.0, 0.75 * most);
    net.insert_arc(r, t, 1.0, 0.0);
    EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
    EXPECT_TRUE(without_flow(net));
  }
}

namespace
{
  // Two networks with costs of a quarter of the largest number of F
  template <typename F>
  void paths_beside_the_largest_number()
  {
    constexpr F quarter = std::numeric_limits<F>::max() / 4;
    {
      // once the arc from s to v is full, v is at -3 quarters and u at 3:
      // their difference, 6, is beyond the type, and not the reduced cost
      // of the arc between them, 2
      Cost_Net<F> net;
      auto s = net.insert_node(), u = net.insert_node(), v = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, v, 1, -3 * quarter);
      net.insert_arc(s, u, 1, 3 * quarter);
      net.insert_arc(u, v, 1, -4 * quarter);
      net.insert_arc(v, t, 2, 0);
      const auto [flow, cost] = successive_shortest_paths(net);
      EXPECT_EQ(flow, 2);
      EXPECT_EQ(cost, -4 * quarter);
    }
    {
      // a node at 6 quarters is beyond the type, though no path goes on
      // from it to the sink
      Cost_Net<F> net;
      auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, a, 1, 3 * quarter);
      net.insert_arc(a, b, 1, 3 * quarter);
      net.insert_arc(b, t, 0, 0);
      EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
      EXPECT_TRUE(without_flow(net));
    }
  }
}

// Beside the largest number of the type, a reduced cost that fits is
// taken, though the difference of its potentials does not, and the
// distance of a node that does not fit throws, though the sink is not
// reached; with an integer flow, and with a floating one
TEST(MinCostCornersWide, TheReducedCostsAndTheDistancesBesideTheLargestNumber)
{
  paths_beside_the_largest_number<long long>();
  paths_beside_the_largest_number<double>();
  paths_beside_the_largest_number<long double>();
}

// An arc of cost LLONG_MIN: alone, its flow costs that, and its reduced
// cost, LLONG_MIN + 0 - LLONG_MIN, does not overflow on the way; with a
// flow of the entry, its residual, of cost -LLONG_MIN, overflowed; and in
// a cycle apart, the residual gives a potential beyond the largest
// number, which does not improve any and does not throw; a reduced cost
// beyond the type throws
TEST(MinCostCornersWide, AnArcOfTheLeastCost)
{
  using Net = Cost_Net<long long>;
  constexpr long long least = std::numeric_limits<long long>::min();
  {
    Net net;
    net.insert_arc(net.insert_node(), net.insert_node(), 1, least);
    const auto [flow, cost] = successive_shortest_paths(net);
    EXPECT_EQ(flow, 1);
    EXPECT_EQ(cost, least);
  }
  {
    // the cost of the whole flow, LLONG_MIN - 2, does not fit
    Net net;
    auto s = net.insert_node(), x = net.insert_node(), y = net.insert_node(), t = net.insert_node();
    net.insert_arc(s, y, 1, -2);
    net.insert_arc(s, x, 1, 0)->flow = 1;
    net.insert_arc(x, y, 1, least)->flow = 1;
    net.insert_arc(y, t, 2, 0)->flow = 1;
    Array<long long> before;
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      before.append(it.get_curr_ne()->flow);
    EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
    size_t i = 0;
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      EXPECT_EQ(it.get_curr_ne()->flow, before(i++));
  }
  {
    Net net;
    auto s = net.insert_node(), t = net.insert_node(), x = net.insert_node(), y = net.insert_node();
    net.insert_arc(s, t, 1, 1);
    net.insert_arc(x, y, 1, least)->flow = 1;
    net.insert_arc(y, x, 1, 0)->flow = 1;
    const auto [flow, cost] = successive_shortest_paths(net);
    EXPECT_EQ(flow, 1);
    EXPECT_EQ(cost, least + 1);
  }
  {
    // the reduced cost of a -> t, 0 + 0 - LLONG_MIN, does not fit: it
    // throws, though the cost of the flow, LLONG_MIN, fits, as the sums
    // within must fit too
    Net net;
    auto s = net.insert_node(), a = net.insert_node(), c = net.insert_node(), t = net.insert_node();
    net.insert_arc(s, a, 1, 0);
    net.insert_arc(a, t, 1, 0);
    net.insert_arc(s, c, 1, least);
    net.insert_arc(c, t, 1, 0);
    EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
    EXPECT_TRUE(without_flow(net));
  }
}

namespace
{
  // An acyclic network of int, and the same of long long: no cycle of
  // negative cost is there before a flow, so that the successive shortest
  // paths take it. Costs of 0 to 5, of 1e9 with probability 1/4 and of
  // INT_MIN with probability 1/8, whose opposite overflowed an int
  struct Least_Costs
  {
    Cost_Net<int> narrow;
    Cost_Net<long long> wide;

    explicit Least_Costs(std::mt19937 & rng)
    {
      const int n = std::uniform_int_distribution<int>(2, 7)(rng);
      std::uniform_int_distribution<int> cap(1, 4), cost(0, 5), coin(0, 7);
      Array<Cost_Net<int>::Node *> np;
      Array<Cost_Net<long long>::Node *> wp;
      for (int i = 0; i < n; ++i)
        {
          np.append(narrow.insert_node());
          wp.append(wide.insert_node());
        }
      auto arc = [&] (int u, int v)
        {
          const int k = cap(rng), toss = coin(rng);
          const int c = toss == 0 ? std::numeric_limits<int>::min()
                                  : toss <= 2 ? 1'000'000'000 : cost(rng);
          narrow.insert_arc(np(u), np(v), k, c);
          wide.insert_arc(wp(u), wp(v), k, c);
        };

      // from a node to a later one; every node between with arcs in and
      // out, so that the first and the last are the source and the sink
      for (int i = 0, m = std::uniform_int_distribution<int>(1, 3*n)(rng); i < m; ++i)
        {
          const int u = std::uniform_int_distribution<int>(0, n - 2)(rng);
          arc(u, std::uniform_int_distribution<int>(u + 1, n - 1)(rng));
        }
      for (int v = 1; v < n - 1; ++v)
        {
          if (narrow.get_in_degree(np(v)) == 0)
            arc(0, v);
          if (narrow.get_out_degree(np(v)) == 0)
            arc(v, n - 1);
        }
      if (narrow.get_out_degree(np(0)) == 0 or narrow.get_in_degree(np(n - 1)) == 0)
        arc(0, n - 1);
    }
  };
}

// With an int flow, an arc of cost INT_MIN: its opposite, the cost of its
// residual, overflowed the residual network of the cycle canceling, and
// the sums of its Bellman-Ford overflowed with arcs of 1e9. The three
// algorithms give the value and the cost, in long long, of the
// successive shortest paths over the same network of long long
TEST(MinCostCornersWide, TheLeastCostAndItsOpposite)
{
  int least_used = 0;
  for (unsigned seed = 0; seed < 1000; ++seed)
    {
      std::mt19937 rng(seed);
      Least_Costs nets(rng);
      Least_Costs again(rng = std::mt19937(seed));
      Least_Costs third(rng = std::mt19937(seed));

      const auto [value, cost] = successive_shortest_paths(nets.wide);
      for (Arc_Iterator<Cost_Net<long long>> it(nets.wide); it.has_curr(); it.next_ne())
        if (it.get_curr_ne()->flow > 0 and it.get_curr_ne()->cost == std::numeric_limits<int>::min())
          {
            ++least_used;
            break;
          }

      (void) max_flow_min_cost_by_cycle_canceling(nets.narrow);
      EXPECT_EQ(nets.narrow.flow_value(), value) << seed;
      EXPECT_EQ(cost_in_long_long(nets.narrow), cost) << seed;

      (void) max_flow_min_cost_by_network_simplex(again.narrow);
      EXPECT_EQ(again.narrow.flow_value(), value) << seed;
      EXPECT_EQ(cost_in_long_long(again.narrow), cost) << seed;

      // the cost may not fit in an int: then it throws, with no flow
      try
        {
          const auto [v, c] = successive_shortest_paths(third.narrow);
          EXPECT_EQ(v, value) << seed;
          EXPECT_EQ(c, cost) << seed;
        }
      catch (const std::overflow_error &)
        {
          EXPECT_TRUE(cost < std::numeric_limits<int>::min() or cost > std::numeric_limits<int>::max()) << seed;
          EXPECT_TRUE(without_flow(third.narrow)) << seed;
        }
    }
  EXPECT_GT(least_used, 100);
}

// With a long long flow, the opposite of LLONG_MIN does not fit in any
// type: the cycle canceling refuses such a cost before it changes
// anything
TEST(MinCostCornersWide, TheCycleCancelingRefusesTheLeastLongLong)
{
  Cost_Net<long long> net;
  auto s = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, t, 1, std::numeric_limits<long long>::min());
  EXPECT_THROW(max_flow_min_cost_by_cycle_canceling(net), std::overflow_error);
  EXPECT_TRUE(without_flow(net));
}

// Two paths of cost INT_MIN: the cycle through them, with the residual
// of one, costs 0, and the cycle canceling leaves it. Read as the
// largest int, the cost of each residual made both ways of the cycle
// cost -1, and the canceling did not end
TEST(MinCostCornersWide, TwoPathsOfTheLeastIntCost)
{
  constexpr int least = std::numeric_limits<int>::min();
  Cost_Net<int> net;
  auto s = net.insert_node(), x = net.insert_node(), a = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, x, 1, 0);
  net.insert_arc(x, t, 1, least);
  net.insert_arc(x, a, 1, least);
  net.insert_arc(a, t, 1, 0);
  const auto [cycles, factor] = max_flow_min_cost_by_cycle_canceling(net);
  (void) factor;
  EXPECT_EQ(net.flow_value(), 1);
  EXPECT_EQ(cost_in_long_long(net), least);
  EXPECT_LE(cycles, 1u);
}

// A cost of INT_MAX is a cost, and not the distance of a node not
// reached: the flow through such an arc is 1, and an assignment or a
// transportation of that cost is feasible. One whose total does not fit
// in an int throws overflow_error
TEST(MinCostCornersWide, TheLargestIntIsACost)
{
  constexpr int most = std::numeric_limits<int>::max();
  {
    Cost_Net<int> net;
    net.insert_arc(net.insert_node(), net.insert_node(), 1, most);
    const auto [flow, cost] = successive_shortest_paths(net);
    EXPECT_EQ(flow, 1);
    EXPECT_EQ(cost, most);
  }
  for (const int c : {most, most - 1})
    {
      const auto a = solve_assignment<int>({{c}});
      EXPECT_TRUE(a.feasible) << c;
      EXPECT_EQ(a.total_cost, c);
      ASSERT_EQ(a.assignments.size(), 1u);
      EXPECT_EQ(a.assignments.get_first(), std::make_pair(size_t{0}, size_t{0}));

      const auto t = solve_transportation<int>({1}, {1}, {{c}});
      EXPECT_TRUE(t.feasible) << c;
      EXPECT_EQ(t.total_cost, c);
    }

  // two assignments of INT_MAX, or of 2^30 each, add up beyond an int;
  // one of 2^30 and one of 2^30 - 1 add up to INT_MAX
  EXPECT_THROW((void) solve_assignment<int>({{most, most}, {most, most}}), std::overflow_error);
  EXPECT_THROW((void) solve_assignment<int>({{1 << 30, most}, {most, 1 << 30}}), std::overflow_error);
  const auto fits = solve_assignment<int>({{1 << 30, most}, {most, (1 << 30) - 1}});
  EXPECT_TRUE(fits.feasible);
  EXPECT_EQ(fits.total_cost, most);
  EXPECT_THROW((void) solve_transportation<int>({2}, {2}, {{most}}), std::overflow_error);
}

// The public helpers of the successive shortest paths read an
namespace
{
  // What ssp_init_potentials() says of a network of `nodes` nodes, with a
  // loop of cost `loop` at the first one if `looped`
  template <typename F>
  bool has_no_negative_cycle(const size_t nodes, const bool looped = false, const F loop = 0)
  {
    using Net = Cost_Net<F>;
    Net net;
    for (size_t i = 0; i < nodes; ++i)
      net.insert_node();
    if (looped)
      net.insert_arc(net.get_first_node(), net.get_first_node(), 1, loop);
    Array<SSP_Node_Info<F>> info(nodes, SSP_Node_Info<F>{});
    size_t i = 0;
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      NODE_COOKIE(it.get_curr_ne()) = &info(i++);
    return ssp_init_potentials(net, nullptr);
  }

  template <typename F>
  void expect_the_smallest_networks_are_told()
  {
    for (const size_t nodes : {0u, 1u, 2u})
      EXPECT_TRUE(has_no_negative_cycle<F>(nodes)) << nodes;
    for (const size_t nodes : {1u, 2u})
      {
        EXPECT_TRUE(has_no_negative_cycle<F>(nodes, true, 1)) << nodes;
        EXPECT_TRUE(has_no_negative_cycle<F>(nodes, true, 0)) << nodes;
        EXPECT_FALSE(has_no_negative_cycle<F>(nodes, true, -1)) << nodes;
      }
  }
}

// The passes of Bellman-Ford are as many as the nodes: without nodes
// there is none, and no cycle either; with one, a loop is a cycle
TEST(MinCostCornersWide, TheSmallestNetworksHaveANegativeCycleOnlyWithALoopBelowZero)
{
  expect_the_smallest_networks_are_told<int>();
  expect_the_smallest_networks_are_told<long long>();
  expect_the_smallest_networks_are_told<double>();
  expect_the_smallest_networks_are_told<long double>();
}

// SSP_Node_Info in the cookie of each node: one without it, as in a new
// network, or after successive_shortest_paths(), which clears them, is a
// domain_error, where it read a null pointer
TEST(MinCostCornersWide, TheHelpersRefuseANodeWithoutItsInfo)
{
  using Net = Cost_Net<int>;
  Net net;
  auto s = net.insert_node(), m = net.insert_node(), t = net.insert_node();
  auto a = net.insert_arc(s, m, 1, 2);
  auto b = net.insert_arc(m, t, 1, 3);
  for (const bool after : {false, true})
    {
      if (after)
        (void) successive_shortest_paths(net);
      EXPECT_THROW((void) ssp_init_potentials(net, s), std::domain_error) << after;
      EXPECT_THROW((void) ssp_shortest_path(net, s, t), std::domain_error) << after;
      EXPECT_THROW((void) reduced_cost(net, a, true), std::domain_error) << after;
    }

  // with one node without it, the others with theirs; the flows of the
  // successive shortest paths taken back
  for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    it.get_curr_ne()->flow = 0;
  Array<SSP_Node_Info<int>> info(net.vsize(), SSP_Node_Info<int>{});
  size_t i = 0;
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    NODE_COOKIE(it.get_curr_ne()) = &info(i++);
  EXPECT_TRUE(ssp_init_potentials(net, s));
  EXPECT_TRUE(ssp_shortest_path(net, s, t));
  EXPECT_EQ(reduced_cost(net, a, true), 2 + ssp_info<Net>(s).potential - ssp_info<Net>(m).potential);
  NODE_COOKIE(m) = nullptr;
  EXPECT_THROW((void) ssp_init_potentials(net, s), std::domain_error);
  EXPECT_THROW((void) ssp_shortest_path(net, s, t), std::domain_error);
  EXPECT_THROW((void) reduced_cost(net, a, true), std::domain_error);
  EXPECT_THROW((void) reduced_cost(net, a, false), std::domain_error);
  EXPECT_THROW((void) reduced_cost(net, b, true), std::domain_error);
  EXPECT_THROW((void) reduced_cost(net, b, false), std::domain_error);
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    NODE_COOKIE(it.get_curr_ne()) = nullptr;
}

// The cost of the flow does not hang on the order of the arcs: costs of
// 3e18, 3e18, -3e18 and -3e18 along a path of flow 2, in that order and
// interleaved, and 10 times 1e18 beside 10 times -1e18, cost 0 in 128
// bits; in long long, where the compiler has no integers of 128 bits,
// those whose product or sum on the way does not fit throw, and the
// interleaved ones, whose sums fit, do not. A cost that
// does not fit throws everywhere. A floating one beyond the type is
// infinity
TEST(MinCostCornersWide, TheCostOfTheFlowDoesNotHangOnTheOrder)
{
  constexpr long long e18 = 1'000'000'000'000'000'000LL;
  auto solve = [] (Cost_Net<long long> & net, long long want_flow, bool fits_in_order)
    {
      if (ALEPH_MINCOST_INT128 or fits_in_order)
        {
          const auto [flow, cost] = successive_shortest_paths(net);
          EXPECT_EQ(flow, want_flow);
          EXPECT_EQ(cost, 0);
          return;
        }
      EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
      EXPECT_TRUE(without_flow(net));
    };
  for (const bool interleaved : {false, true})
    {
      Cost_Net<long long> net;
      auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(),
        c = net.insert_node(), t = net.insert_node();
      if (interleaved)
        {
          net.insert_arc(s, a, 2, 3 * e18);
          net.insert_arc(b, c, 2, -3 * e18);
          net.insert_arc(a, b, 2, 3 * e18);
          net.insert_arc(c, t, 2, -3 * e18);
        }
      else
        {
          net.insert_arc(s, a, 2, 3 * e18);
          net.insert_arc(a, b, 2, 3 * e18);
          net.insert_arc(b, c, 2, -3 * e18);
          net.insert_arc(c, t, 2, -3 * e18);
        }
      solve(net, 2, interleaved);
    }
  {
    Cost_Net<long long> net;
    auto s = net.insert_node(), a = net.insert_node(), t = net.insert_node();
    net.insert_arc(s, a, 10, e18);
    net.insert_arc(a, t, 10, -e18);
    solve(net, 10, false);
  }
  // A sum beyond 128 bits on the way: along a path of 64 arcs of flow
  // 2^60, of costs 2^62 and -2^62 in turn, the 32 of 2^62 first added up
  // to 2^127, and threw, and not interleaved; in long long, their
  // products do not fit
  for (const bool interleaved : {false, true})
    {
      constexpr int length = 64;
      Cost_Net<long long> net;
      Array<Cost_Net<long long>::Node *> nodes;
      for (int i = 0; i <= length; ++i)
        nodes.append(net.insert_node());
      auto insert = [&] (int i)
        {
          net.insert_arc(nodes(i), nodes(i + 1), 1LL << 60, i % 2 == 0 ? 1LL << 62 : -(1LL << 62));
        };
      if (interleaved)
        for (int i = 0; i < length; ++i)
          insert(i);
      else
        {
          for (int i = 0; i < length; i += 2)
            insert(i);
          for (int i = 1; i < length; i += 2)
            insert(i);
        }
      solve(net, 1LL << 60, false);
    }
  {
    Cost_Net<long long> net;
    net.insert_arc(net.insert_node(), net.insert_node(), 10, e18);
    EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
    EXPECT_TRUE(without_flow(net));
  }
  {
    Cost_Net<double> net;
    net.insert_arc(net.insert_node(), net.insert_node(), 10, 1e308);
    const auto [flow, cost] = successive_shortest_paths(net);
    EXPECT_EQ(flow, 10);
    EXPECT_EQ(cost, std::numeric_limits<double>::infinity());
  }
}

// A cost that wraps around 128 bits once, and comes back within the type,
// does not fit: a cycle of the entry flow, saturated and of a negative cost,
// which leaves no cycle of negative cost in the residual network, of 16 arcs
// of cost -2^62 and one of 1, all with a flow of 2^62, costs -2^128 + 2^62,
// which is 2^62 modulo 2^128, and was taken for it
TEST(MinCostCornersWide, ACostThatWrapsAroundOnceDoesNotFit)
{
  using Net = Cost_Net<long long>;
  constexpr long long q = 1LL << 62;
  constexpr int length = 17;
  Net net;
  auto s = net.insert_node(), t = net.insert_node();
  auto st = net.insert_arc(s, t, 1, 0);
  Array<Net::Node *> cycle;
  for (int i = 0; i < length; ++i)
    cycle.append(net.insert_node());
  Array<Net::Arc *> arcs;
  for (int i = 0; i < length; ++i)
    {
      auto a = net.insert_arc(cycle(i), cycle((i + 1) % length), q, i + 1 < length ? -q : 1);
      a->flow = q;
      arcs.append(a);
    }
  EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);
  EXPECT_EQ(st->flow, 0);
  for (int i = 0; i < length; ++i)
    EXPECT_EQ(arcs(i)->flow, q) << i;
}

// An unsigned cost of 64 bits that does not fit throws overflow_error, and
// one that fits is exact: with a sign, the product of a flow and a cost of
// 2^64 - 1 overflowed 128 bits, and in the type it wrapped around to 1
TEST(MinCostCornersWide, AnUnsignedCostOf64BitsFitsOrThrows)
{
  using Net = Cost_Net<unsigned long long>;
  constexpr unsigned long long largest = std::numeric_limits<unsigned long long>::max();
  for (const unsigned long long q : {largest, 1ULL << 63, 1ULL << 32})
    {
      Net net;
      net.insert_arc(net.insert_node(), net.insert_node(), q, q);
      EXPECT_THROW(successive_shortest_paths(net), std::overflow_error) << q;
      EXPECT_TRUE(without_flow(net)) << q;
    }
  Net net;
  net.insert_arc(net.insert_node(), net.insert_node(), 1ULL << 32, (1ULL << 32) - 1);
  const auto [flow, cost] = successive_shortest_paths(net);
  EXPECT_EQ(flow, 1ULL << 32);
  EXPECT_EQ(cost, (1ULL << 32) * ((1ULL << 32) - 1));
}

namespace
{
  /// A network of the user with a member all_arcs() of its own, without
  /// arguments, as FlowNetwork lets it have.
  class Net_With_Its_Own_All_Arcs
    : public Net_Cost_Graph<Net_Cost_Node<Empty_Class>, Net_Cost_Arc<Empty_Class, long long>>
  {
  public:
    /// The number of arcs, under a name that the library also takes.
    size_t all_arcs() const noexcept { return get_num_arcs(); }
  };
}

namespace
{
  /// A network of the user whose Node_Arc_Iterator is its own: a facade
  /// of that of the network, with what the library reads of it, but
  /// without an Item_Type.
  class Net_With_Its_Own_Arc_Iterator
    : public Net_Cost_Graph<Net_Cost_Node<int>, Net_Cost_Arc<int, int>>
  {
    /// The network that it wraps
    using Base = Net_Cost_Graph<Net_Cost_Node<int>, Net_Cost_Arc<int, int>>;

  public:
    /// The arcs of a node, through the iterator of the network
    class Node_Arc_Iterator
    {
      Base::Node_Arc_Iterator it;  ///< The iterator of the network

    public:
      /// An iterator over the arcs of `p`
      explicit Node_Arc_Iterator(Node * p) : it(p) {}

      /// Whether there is a current arc
      bool has_curr() const { return it.has_curr(); }

      /// The current arc
      Arc * get_curr() const { return it.get_curr(); }

      /// The current arc, which there is
      Arc * get_curr_ne() const noexcept { return it.get_curr_ne(); }

      /// Moves to the next arc
      void next_ne() noexcept { it.next_ne(); }
    };
  };
}

// solve_transshipment() reads the arcs of the super nodes with the
// Node_Arc_Iterator of the network: through Out_Iterator and In_Iterator,
// which need its Item_Type, a network of the user with an iterator of its
// own did not compile
TEST(MinCostCornersWide, ANetWithAnArcIteratorOfItsOwnShips)
{
  using Net = Net_With_Its_Own_Arc_Iterator;
  Net net;
  auto s = net.insert_node(1), t = net.insert_node(-1);
  net.insert_arc(s, t, 1, 3);
  const auto r = solve_transshipment(net, [] (Net::Node * p) { return p->get_info(); });
  EXPECT_TRUE(r.feasible);
  EXPECT_EQ(r.total_flow, 1);
  EXPECT_EQ(r.total_cost, 3);
}

// The cycle canceling reads the costs with Arc_Iterator: a network of the
// user whose all_arcs() takes no predicate, which FlowNetwork lets it
// have, still compiles, refuses a cost of LLONG_MIN and ships its flow
TEST(MinCostCornersWide, TheCycleCancelingTakesANetWithItsOwnAllArcs)
{
  static_assert(FlowNetwork<Net_With_Its_Own_All_Arcs>);
  {
    Net_With_Its_Own_All_Arcs net;
    auto s = net.insert_node(), t = net.insert_node();
    auto a = net.insert_arc(s, t, 2, 3);
    (void) max_flow_min_cost_by_cycle_canceling(net);
    EXPECT_EQ(a->flow, 2);
    EXPECT_EQ(net.all_arcs(), 1u);
  }
  {
    Net_With_Its_Own_All_Arcs net;
    auto s = net.insert_node(), t = net.insert_node();
    net.insert_arc(s, t, 1, 0);
    net.insert_arc(s, t, 1, std::numeric_limits<long long>::min());
    EXPECT_THROW(max_flow_min_cost_by_cycle_canceling(net), std::overflow_error);
    EXPECT_TRUE(without_flow(net));
  }
}

// The transshipment reads the demand of each node once, before the flows
// go to zero: a function that takes them from the flow of an arc of the
// entry, 2, ships 2 from zero. It read them again once the flows were
// zero, as 0: the super nodes had arcs of capacity 0, and nothing was
// shipped, though the balance had been taken with 2
TYPED_TEST(MinCostCorners, TheTransshipmentReadsEachDemandOnce)
{
  using F = TypeParam;
  Cost_Net<F> net;
  auto s = net.insert_node(), t = net.insert_node();
  net.insert_node();  // without a demand
  auto a = net.insert_arc(s, t, F(5), F(1));
  a->flow = F(2);
  size_t reads = 0;
  const auto r = solve_transshipment(net, [&] (auto p)
    {
      ++reads;
      return p == s ? a->flow : p == t ? -a->flow : F(0);
    });
  EXPECT_EQ(reads, 3u);
  EXPECT_TRUE(r.feasible);
  EXPECT_EQ(r.total_flow, F(2));
  EXPECT_EQ(r.total_cost, F(2));
  EXPECT_EQ(a->flow, F(2));
}

namespace
{
  // The least number of F is no demand of the transshipment, before
  // anything changes; one above it is, against a supply of the largest
  template <class F>
  void the_least_demand_of()
  {
    constexpr F least = std::numeric_limits<F>::min(), most = std::numeric_limits<F>::max();
    for (const F d : {least, F(least + 1)})
      {
        Cost_Net<F> net;
        auto s = net.insert_node(), t = net.insert_node();
        auto a = net.insert_arc(s, t, most, F(1));
        a->flow = F(3);
        auto demand = [&] (auto p) { return p == s ? most : p == t ? d : F(0); };
        if (d == least)
          {
            EXPECT_THROW((void) solve_transshipment(net, demand), std::range_error);
            EXPECT_EQ(a->flow, F(3));
            EXPECT_EQ(net.get_num_nodes(), 2u);
            EXPECT_EQ(net.get_num_arcs(), 1u);
            continue;
          }
        const auto r = solve_transshipment(net, demand);
        EXPECT_TRUE(r.feasible);
        EXPECT_EQ(r.total_flow, most);
        EXPECT_EQ(r.total_cost, most);
      }
  }
}

// The least number of a signed integer type, as INT_MIN, is no demand:
// its negation, the capacity of its arc to the super sink, does not fit.
// The transshipment refuses it with range_error before anything changes;
// one above it, as INT_MIN + 1, ships against a supply of INT_MAX. In a
// short, the negation went through an int, and came back as SHRT_MIN
TEST(MinCostCornersWide, TheTransshipmentRefusesTheLeastDemand)
{
  the_least_demand_of<int>();
  the_least_demand_of<short>();
  the_least_demand_of<long long>();
}

// The tolerance of the network, of its largest flow, about 22 with one of
// 1e14, forgives at most a thousandth of the capacity of an arc: a demand
// of 1 that nothing reaches, beside a flow of 1e14, is not met, nor are
// 5000 supplies and 5000 demands of 21 without arcs, which it took as met.
// Ten sources of 1e10 + 0.3, 1e10 + 0.29999924 in binary, that send 1e10
// each to a sink of its own and what is left to one sink, meet a demand
// of 3 there, short of 7.6e-6; one of 3.01, they do not
TEST(MinCostCornersRounding, TheNetworkForgivesAThousandthOfAnArcAtMost)
{
  constexpr double large = 1e14;
  {
    Cost_Net<double> net;
    auto s = net.insert_node(), t = net.insert_node(), alone = net.insert_node();
    net.insert_arc(s, t, large, 0.0);
    const auto r = solve_transshipment(net, [&] (auto p)
      {
        return p == s ? large + 1 : p == alone ? -1.0 : -large;
      });
    EXPECT_FALSE(r.feasible);
  }
  {
    Cost_Net<double> net;
    DynMapTree<Cost_Net<double>::Node *, double> demand;
    auto s = net.insert_node(), t = net.insert_node();
    net.insert_arc(s, t, large, 0.0);
    demand[s] = large;
    demand[t] = -large;
    for (int i = 0; i < 5000; ++i)
      {
        demand[net.insert_node()] = 21.0;
        demand[net.insert_node()] = -21.0;
      }
    const auto r = solve_transshipment(net, [&] (auto p) { return demand.find(p); });
    EXPECT_FALSE(r.feasible);
  }
  for (const double need : {3.0, 3.01})
    {
      Cost_Net<double> net;
      auto t = net.insert_node();
      DynMapTree<Cost_Net<double>::Node *, double> demand;
      demand[t] = -need;
      for (int i = 0; i < 10; ++i)
        {
          auto s = net.insert_node(), x = net.insert_node();
          net.insert_arc(s, x, 1e10, 0.0);
          net.insert_arc(s, t, 1.0, 1.0);
          demand[s] = 1e10 + 0.3;
          demand[x] = -1e10;
        }
      const auto r = solve_transshipment(net, [&] (auto p) { return demand.find(p); });
      EXPECT_EQ(r.feasible, need == 3.0) << need;
    }
}

// The tolerance of a node, 1e-9 of its flows, forgives the rounding of
// many paths, beyond that of the network: a supply of 1024 that ships
// 1024 through b, and then 3000 paths of 1.49 ulps of 1024 through w,
// each of which comes out an ulp in the flow of its arc from the
// super-source, which ends 1470 ulps short, beyond the 1000 of the
// network
TEST(MinCostCornersRounding, TheToleranceOfANodeForgivesTheRoundingOfManyPaths)
{
  constexpr int paths = 3000;
  const double d = 1.49 * std::ldexp(1.0, -42);  // an ulp of 1024 is 2^-42
  double small = 0;
  for (int i = 0; i < paths; ++i)
    small += d;
  Cost_Net<double> net;
  auto s = net.insert_node(), b = net.insert_node(), w = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, b, 2048.0, 0.0);
  net.insert_arc(s, w, 1.0, 0.0);
  for (int i = 0; i < paths; ++i)
    net.insert_arc(w, t, d, 1.0);
  const auto r = solve_transshipment(net, [&] (auto p)
    {
      return p == s ? 1024.0 + small : p == b ? -1024.0 : p == t ? -small : 0.0;
    });
  EXPECT_TRUE(r.feasible);
}

// What a pair lacks, 1 in 1000, is a deficit whatever ships in a part of
// the network that nothing joins to it: 5e12 there took it as rounding. A
// lack of the supply, of the demand or of the arc between them is the same
TEST(MinCostCornersRounding, ADeficitIsNoRoundingOfAPartApart)
{
  auto ships = [] (double supply, double need, double cap, double other)
    {
      Cost_Net<double> net;
      auto s = net.insert_node(), t = net.insert_node(), u = net.insert_node(), v = net.insert_node();
      net.insert_arc(s, t, cap, 1.0);
      net.insert_arc(u, v, other, 1.0);
      return solve_transshipment(net, [&] (auto p)
        {
          return p == s ? supply : p == t ? -need : p == u ? other : -other;
        }).feasible;
    };
  for (const double other : {1.0, 5e12})
    {
      EXPECT_TRUE(ships(1000, 1000, 1000, other)) << other;
      EXPECT_FALSE(ships(1000, 1000, 999, other)) << other;
      EXPECT_FALSE(ships(999, 1000, 1000, other)) << other;
      EXPECT_FALSE(ships(1000, 999, 1000, other)) << other;
    }
}

namespace
{
  // Without supplies, the arcs of a network with a flow of 1 each on entry:
  // a cycle of cost negative throws, and leaves them; else nothing ships
  template <class F>
  void check_without_supplies()
  {
    struct Case
    {
      F cap, forth, back; // of the two opposite arcs, their capacity and costs
      bool ends;          // whether a source and a sink are beside them
      bool negative;
    };
    for (const Case c : {Case{2, -3, 1, false, true}, Case{2, -3, 1, true, true}, Case{2, 1, 1, false, false},
                         Case{2, -1, 1, false, false}, Case{0, -3, 1, false, false}, Case{2, 1, -1, true, false}})
      {
        Cost_Net<F> net;
        auto p = net.insert_node(), q = net.insert_node();
        auto a = net.insert_arc(p, q, c.cap, c.forth), b = net.insert_arc(q, p, c.cap, c.back);
        if (c.ends)
          {
            net.insert_arc(net.insert_node(), p, 3, 1);
            net.insert_arc(q, net.insert_node(), 3, 1);
          }
        a->flow = b->flow = c.cap / 2;
        const size_t nodes = net.get_num_nodes(), arcs = net.get_num_arcs();
        auto none = [] (auto) { return F(0); };
        if (c.negative)
          {
            EXPECT_THROW((void) solve_transshipment(net, none), std::domain_error);
          }
        else
          {
            const auto r = solve_transshipment(net, none);
            EXPECT_TRUE(r.feasible);
            EXPECT_EQ(r.total_cost, F(0));
            EXPECT_EQ(r.total_flow, F(0));
          }
        EXPECT_EQ(a->flow, c.negative ? c.cap / 2 : F(0));
        EXPECT_EQ(b->flow, c.negative ? c.cap / 2 : F(0));
        EXPECT_EQ(net.get_num_nodes(), nodes);
        EXPECT_EQ(net.get_num_arcs(), arcs);
      }

    Cost_Net<F> net; // without nodes, and with one alone
    EXPECT_TRUE(solve_transshipment(net, [] (auto) { return F(0); }).feasible);
    net.insert_node();
    EXPECT_TRUE(solve_transshipment(net, [] (auto) { return F(0); }).feasible);
    EXPECT_EQ(net.get_num_nodes(), 1u);
  }
}

// A cycle of negative cost is refused without supplies, as with them: it
// answered a cost of 0, and the least one is -4 with both arcs of 2 full
TEST(MinCostCorners, ANegativeCycleIsRefusedWithoutSupplies)
{
  check_without_supplies<int>();
  check_without_supplies<double>();
}

// Without memory to judge what a node lacks, the flows of the entry stay
TEST(MinCostCornersRounding, TheJudgmentWithoutMemoryKeepsTheFlows)
{
#if ALEPH_ALLOCATION_FAILURE_UNDER_TSAN
  GTEST_SKIP() << "ThreadSanitizer replaces operator new";
#else
  bool threw = true;
  size_t throws = 0;
  for (size_t k = 1; threw; ++k)
    {
      Cost_Net<double> net;
      auto s = net.insert_node(), t = net.insert_node();
      auto a = net.insert_arc(s, t, 999.0, 1.0);
      a->flow = 7;
      threw = false;
      {
        Fail_At fail(k);
        try
          {
            EXPECT_FALSE(solve_transshipment(net, [&] (auto p) { return p == s ? 1000.0 : -1000.0; }).feasible);
          }
        catch (const std::bad_alloc &)
          {
            threw = true;
          }
      }
      throws += threw;
      EXPECT_EQ(a->flow, threw ? 7 : 999) << k;
      EXPECT_EQ(a->cap, 999) << k;
      EXPECT_EQ(net.get_num_nodes(), 2u) << k;
      EXPECT_EQ(net.get_num_arcs(), 1u) << k;
    }
  EXPECT_GT(throws, 2u);
#endif
}

// A supply that the user adds up from the demands of 200 customers, the
// same but one of 0.1, rounds far more than one number, 17 epsilons of it
// here. The one of 0.1 may lack that, wherever it is; but not a hundredth
// of what it needs
TEST(MinCostCornersRounding, ASupplyThatTheUserAddsUpShips)
{
  constexpr int customers = 200;
  for (const double cap : {1.0, 0.099})
    for (int k = 1; k <= 30; ++k)
      {
        Cost_Net<double> net;
        DynMapTree<Cost_Net<double>::Node *, double> demand;
        auto s = net.insert_node(), center = net.insert_node();
        demand[center] = 0;
        double sum = 0;
        for (int i = 0; i < customers; ++i)
          {
            const bool small = i == (k % 2 == 0 ? 0 : customers - 1);
            const double d = small ? 0.1 : (1e5 * k + k % 9 + 1) / 10;
            sum += d;
            auto t = net.insert_node();
            demand[t] = -d;
            net.insert_arc(center, t, small ? cap : 2 * d, 1.0);
          }
        demand[s] = sum;
        net.insert_arc(s, center, 2 * sum, 1.0);
        const auto r = solve_transshipment(net, [&] (auto p) { return demand.find(p); });
        EXPECT_EQ(r.feasible, cap == 1.0) << k;
      }
}

// A transshipment in tenths, with amounts of up to 1e8 beside others of a
// few units, ships exactly when the one in units of a tenth does. The
// numbers come from the generator alone, the same in each platform
TEST(MinCostCornersRounding, AShipmentInTenthsIsThatOfTheExactOne)
{
  struct Way { size_t from, to; long long cap, cost; };
  size_t feasible = 0, infeasible = 0;
  for (unsigned seed = 0; seed < 400; ++seed)
    {
      std::mt19937 rng(seed);
      const size_t n = 2 + rng() % 7;
      Array<long long> supply;
      for (size_t i = 0; i < n; ++i)
        supply.append(0);
      Array<Way> ways;
      for (size_t i = 0, m = rng() % (3*n + 1); i < m; ++i)
        {
          const size_t from = rng() % n, to = rng() % n;
          const long long flow = rng() % 3 == 0 ? 1 + rng() % 1'000'000'000 : rng() % 50;
          supply(from) += flow;
          supply(to) -= flow;
          ways.append(Way{from, to, flow + (rng() % 2 == 0 ? 0 : (long long) (rng() % 5)), (long long) (rng() % 9)});
        }
      // Half of them change in a few units, and may not ship any more
      if (const long long few = 1 + rng() % 3; rng() % 2 == 0)
        {
          supply(rng() % n) += few;
          supply(rng() % n) -= few;
        }
      auto ships = [&] (auto unit)
        {
          using F = decltype(unit);
          Cost_Net<F> net;
          DynMapTree<typename Cost_Net<F>::Node *, F> of;
          Array<typename Cost_Net<F>::Node *> nodes;
          for (size_t i = 0; i < n; ++i)
            {
              nodes.append(net.insert_node());
              of[nodes(i)] = F(supply(i)) / unit;
            }
          for (size_t i = 0; i < ways.size(); ++i)
            net.insert_arc(nodes(ways(i).from), nodes(ways(i).to), F(ways(i).cap) / unit, F(ways(i).cost));
          return solve_transshipment(net, [&] (auto p) { return of.find(p); }).feasible;
        };
      const bool want = ships(1LL);
      ASSERT_EQ(ships(10.0), want) << "seed " << seed;
      ++(want ? feasible : infeasible);
    }
  EXPECT_GT(feasible, 50u);
  EXPECT_GT(infeasible, 50u);
}

namespace
{
  // How many of add_fits(), portable_add_fits(), sub_fits(),
  // portable_sub_fits() and mul_fits() of a and b, numbers of T, disagree
  // with the exact result, in E: whether it fits in T, and then the
  // number, or else `r` as it was
  template <class T, class E>
  size_t wrong_checks_on(const E a, const E b)
  {
    const E lo = E(std::numeric_limits<T>::min()), hi = E(std::numeric_limits<T>::max());
    size_t wrong = 0;
    auto check = [&] (bool (*fits)(const T &, const T &, T &), const E exact)
      {
        const T before = T(77);
        T r = before;
        const bool expected = exact >= lo and exact <= hi;
        const bool got = fits(T(a), T(b), r);
        if (got != expected or (got ? r != T(exact) : r != before))
          ++wrong;
      };
    check(netcost_detail::add_fits<T>, a + b);
    check(netcost_detail::portable_add_fits<T>, a + b);
    check(netcost_detail::sub_fits<T>, a - b);
    check(netcost_detail::portable_sub_fits<T>, a - b);
    check(netcost_detail::mul_fits<T>, a * b);
    return wrong;
  }

  // For every pair of numbers of T, a type of 8 bits
  template <class T>
  size_t wrong_checks_of_all()
  {
    size_t wrong = 0;
    for (int a = std::numeric_limits<T>::min(); a <= std::numeric_limits<T>::max(); ++a)
      for (int b = std::numeric_limits<T>::min(); b <= std::numeric_limits<T>::max(); ++b)
        wrong += wrong_checks_on<T, int>(a, b);
    return wrong;
  }
}

// The checks of a sum and of a difference, as GCC and Clang do them with
// their builtin and as other compilers do with the bounds, and that of a
// product, give what the exact result says for every pair of numbers of a
// type of 8 bits, signed or not; and, where the compiler has integers of
// 128 bits, for the corners of a long long. The comparisons with the
// bounds run with GCC and Clang only here
TEST(MinCostCornersWide, TheChecksOfASumAreExact)
{
  EXPECT_EQ(wrong_checks_of_all<signed char>(), 0u);
  EXPECT_EQ(wrong_checks_of_all<unsigned char>(), 0u);
#if ALEPH_MINCOST_INT128
  __extension__ typedef __int128 Exact;
  constexpr long long lo = std::numeric_limits<long long>::min(), hi = std::numeric_limits<long long>::max();
  size_t wrong = 0;
  for (const long long a : {lo, lo + 1, lo / 2, -3LL, -2LL, -1LL, 0LL, 1LL, 2LL, 3LL, hi / 2, hi - 1, hi})
    for (const long long b : {lo, lo + 1, lo / 2, -3LL, -2LL, -1LL, 0LL, 1LL, 2LL, 3LL, hi / 2, hi - 1, hi})
      wrong += wrong_checks_on<long long, Exact>(a, b);
  EXPECT_EQ(wrong, 0u);
#endif
}

namespace
{
  // Costs 0 for a single matching, that of j = 3 i + 1 modulo n, which is one
  // as 3 does not divide n, and 1 elsewhere
  template <class F>
  void expect_the_only_free_assignment(const size_t n)
  {
    ASSERT_NE(n%3, 0u);
    std::vector<std::vector<F>> costs(n, std::vector<F>(n, F(1))); // std-interop: solve_assignment() takes it
    for (size_t i = 0; i < n; ++i)
      costs[i][(3*i + 1)%n] = F(0);
    const auto result = solve_assignment(costs);
    EXPECT_TRUE(result.feasible) << n;
    EXPECT_EQ(result.total_cost, F(0)) << n;
    EXPECT_EQ(result.assignments.size(), n);
    for (const auto & [i, j] : result.assignments)
      EXPECT_EQ(j, (3*i + 1)%n) << i << " of " << n;
  }
}

// The number of pairs of an assignment is not of the type of the costs,
// which may not hold it
TEST(MinCostCornersAssignment, MorePairsThanTheTypeOfTheCostsHas)
{
  for (const size_t n : {1u, 2u, 127u, 128u})
    expect_the_only_free_assignment<signed char>(n);
  expect_the_only_free_assignment<int>(128);
}
