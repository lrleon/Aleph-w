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

#include <limits>
#include <random>
#include <utility>

#include <tpl_array.H>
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
    auto s = net.insert_node(), t = net.insert_node(), z = net.insert_node();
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
