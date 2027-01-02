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

/** @file net_far_magnitude_test.cc
 *  @brief The minimum cost flows of a floating type beside an arc of a far
 *  magnitude: each comparison is by the numbers that it compares, and not
 *  within a tolerance of the largest cost or capacity of the network.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <tpl_array.H>
#include <tpl_maxflow.H>
#include <tpl_mincost.H>
#include <tpl_net.H>
#include <tpl_netcost.H>

using namespace Aleph;

namespace
{
  template <class F>
  using Cost_Net = Net_Cost_Graph<Net_Cost_Node<Empty_Class>, Net_Cost_Arc<Empty_Class, F>>;

  using Net = Cost_Net<double>;

  constexpr double eps = std::numeric_limits<double>::epsilon();

  // The far magnitudes of a cost or of a capacity: the tolerances of the
  // whole network hid an arc of cost 1 beside one of 1e12
  constexpr double magnitudes[] = {1e3, 1e6, 1e9, 1e11, 2e11, 5e11, 1e12, 5e12,
                                   1e13, 5e13, 1e14, 2e14, 5e14, 1e15, 1e16};

  // The nodes between the source and the choice: none, and those of a
  // network of 100 nodes, whose tolerances were larger
  constexpr size_t chains[] = {0, 97};

  // The algorithms that give a maximum flow of minimum cost
  enum class Algo { Simplex, Canceling_Ford_Fulkerson, Canceling_Edmonds_Karp, Shortest_Paths };

  constexpr Algo algorithms[] = {Algo::Simplex, Algo::Canceling_Ford_Fulkerson,
                                 Algo::Canceling_Edmonds_Karp, Algo::Shortest_Paths};

  const char * name_of(const Algo algo)
  {
    switch (algo)
      {
      case Algo::Simplex: return "network simplex";
      case Algo::Canceling_Ford_Fulkerson: return "cycle canceling after Ford-Fulkerson";
      case Algo::Canceling_Edmonds_Karp: return "cycle canceling after Edmonds-Karp";
      default: return "successive shortest paths";
      }
  }

  template <class Net>
  void minimize(Net & net, const Algo algo)
  {
    switch (algo)
      {
      case Algo::Simplex:
        Ford_Fulkerson_Maximum_Flow<Net>()(net);
        Network_Simplex<Net>(net).run();
        break;
      case Algo::Canceling_Ford_Fulkerson:
        max_flow_min_cost_by_cycle_canceling(net);
        break;
      case Algo::Canceling_Edmonds_Karp:
        max_flow_min_cost_by_cycle_canceling<Net, Edmonds_Karp_Maximum_Flow>(net);
        break;
      default:
        successive_shortest_paths(net);
      }
  }

  // The source, a chain of `extra` nodes through arcs of capacity 1 and
  // cost 0, a node more, and from it to the sink an arc for each capacity
  // and cost of `choice`: the flow, 1, takes the cheapest. The nodes are in
  // the order of the path
  template <class F>
  struct Choice_Net
  {
    Cost_Net<F> net;
    Array<typename Cost_Net<F>::Node *> nodes;

    Choice_Net(const size_t extra, const Array<std::pair<F, F>> & choice)
    {
      for (size_t i = 0; i < extra + 3; ++i)
        nodes.append(net.insert_node());
      for (size_t i = 0; i <= extra; ++i)
        net.insert_arc(nodes(i), nodes(i + 1), F(1), F(0));
      for (size_t i = 0; i < choice.size(); ++i)
        net.insert_arc(nodes(extra + 1), nodes(extra + 2), choice(i).first, choice(i).second);
    }
  };
}

template <class F>
class FarMagnitude : public ::testing::Test
{
};

using Flow_Types = ::testing::Types<double, long double, long long>;
TYPED_TEST_SUITE(FarMagnitude, Flow_Types);

template <class F>
class FarMagnitudeFloating : public ::testing::Test
{
};

using Floating_Types = ::testing::Types<double, long double>;
TYPED_TEST_SUITE(FarMagnitudeFloating, Floating_Types);

// The acceptance cases of the far magnitudes. Beside an arc of a far cost,
// which the flow does not take, the cheapest of two arcs of costs -1 and
// -2 is taken: the tolerances of the largest cost took them for equal
TYPED_TEST(FarMagnitude, TheCheapestArcIsTakenBesideAFarCost)
{
  using F = TypeParam;
  for (const double far : magnitudes)
    for (const size_t extra : chains)
      for (const Algo algo : algorithms)
        {
          SCOPED_TRACE(testing::Message() << name_of(algo) << ", a cost of " << far << ", " << extra + 3 << " nodes");
          Choice_Net<F> choice(extra, {{F(1), F(-1)}, {F(1), F(-2)}, {F(1), F(far)}});
          minimize(choice.net, algo);
          EXPECT_EQ(choice.net.flow_value(), F(1));
          EXPECT_EQ(choice.net.flow_cost(), F(-2));
        }
}

// And beside an arc apart, from the source to the sink, of a far capacity
// and cost 0, whose flow the tolerances of the largest flow counted
TYPED_TEST(FarMagnitude, TheCheapestArcIsTakenBesideAFarCapacity)
{
  using F = TypeParam;
  for (const double far : magnitudes)
    for (const size_t extra : chains)
      for (const Algo algo : algorithms)
        {
          SCOPED_TRACE(testing::Message() << name_of(algo) << ", a capacity of " << far << ", " << extra + 3
                                          << " nodes");
          Choice_Net<F> choice(extra, {{F(1), F(-1)}, {F(1), F(-2)}});
          choice.net.insert_arc(choice.nodes(0), choice.nodes(extra + 2), F(far), F(0));
          minimize(choice.net, algo);
          EXPECT_EQ(choice.net.flow_value(), F(1) + F(far));
          EXPECT_EQ(choice.net.flow_cost(), F(-2));
        }
}

// The same with costs in tenths, which are not exact in binary
TYPED_TEST(FarMagnitudeFloating, TheCheapestTenthIsTakenBesideAFarCost)
{
  using F = TypeParam;
  const F tenth = F(1) / F(10);
  for (const double far : magnitudes)
    for (const size_t extra : chains)
      for (const Algo algo : algorithms)
        {
          SCOPED_TRACE(testing::Message() << name_of(algo) << ", a cost of " << far << ", " << extra + 3 << " nodes");
          Choice_Net<F> choice(extra, {{F(1), 3 * tenth}, {F(1), tenth}, {F(1), F(far)}});
          minimize(choice.net, algo);
          EXPECT_EQ(choice.net.flow_value(), F(1));
          EXPECT_EQ(choice.net.flow_cost(), tenth);
        }
}

namespace
{
  // The least total of one cost of each row of the square matrix `costs`,
  // each of another column, from the row `row` on and without the columns
  // of the bits of `taken`: every way is tried
  long long cheapest_assignment(const Array<Array<long long>> & costs, const size_t row = 0,
                                const unsigned taken = 0)
  {
    if (row == costs.size())
      return 0;
    long long best = std::numeric_limits<long long>::max();
    for (size_t j = 0; j < costs.size(); ++j)
      if ((taken >> j & 1u) == 0)
        best = std::min(best, costs(row)(j) + cheapest_assignment(costs, row + 1, taken | 1u << j));
    return best;
  }
}

// solve_assignment() with a large penalty for the pairs that are not
// allowed, beside costs in tenths, some negative: the pairs that it gives
// cost, exactly, what the cheapest of all the assignments does. A pair
// with itself is allowed, so that the cheapest one has no penalty
TEST(FarMagnitudeAssignment, ALargePenaltyDoesNotHideTheCheapestPairs)
{
  constexpr long long penalties[] = {1000LL, 1000000LL, 1000000000LL, 1000000000000LL, 10000000000000LL,
                                     100000000000000LL, 1000000000000000LL, 10000000000000000LL};
  std::mt19937 rng(20261231);
  size_t forbidden = 0;
  for (size_t trial = 0; trial < 240; ++trial)
    {
      const size_t n = 2 + trial % 5;
      const long long penalty = penalties[trial / 5 % 8];
      Array<Array<long long>> tenths;  // the costs by ten, which are exact
      std::vector<std::vector<double>> costs(n, std::vector<double>(n));  // std-interop: solve_assignment() takes vectors
      for (size_t i = 0; i < n; ++i)
        {
          tenths.append(Array<long long>());
          for (size_t j = 0; j < n; ++j)
            {
              const bool allowed = i == j or rng() % 3 != 0;
              forbidden += not allowed;
              tenths(i).append(allowed ? static_cast<long long>(rng() % 41) - 20 : 10 * penalty);
              costs[i][j] = static_cast<double>(tenths(i)(j)) / 10;
            }
        }

      const auto result = solve_assignment(costs);

      SCOPED_TRACE(testing::Message() << "trial " << trial << ": " << n << " workers, a penalty of " << penalty);
      ASSERT_TRUE(result.feasible);
      long long total = 0;
      unsigned workers = 0, tasks = 0;
      result.assignments.for_each([&tenths, &total, &workers, &tasks](const std::pair<size_t, size_t> & pair)
                                    {
                                      total += tenths(pair.first)(pair.second);
                                      workers |= 1u << pair.first;
                                      tasks |= 1u << pair.second;
                                    });
      EXPECT_EQ(workers, (1u << n) - 1);
      EXPECT_EQ(tasks, (1u << n) - 1);
      EXPECT_EQ(total, cheapest_assignment(tenths));
      EXPECT_NEAR(result.total_cost, static_cast<double>(total) / 10, 1e-9);
    }
  EXPECT_GT(forbidden, 500u);  // the penalties are there
}

// And so with 50 workers, a network of 102 nodes: the pairs cost, in
// tenths, what those of the same costs by ten cost, which are integers
// and compare exactly
TEST(FarMagnitudeAssignment, ALargePenaltyDoesNotHideTheCheapestPairsOfFiftyWorkers)
{
  constexpr long long penalties[] = {1000LL, 1000000LL, 1000000000LL, 1000000000000LL, 10000000000000LL,
                                     100000000000000LL, 1000000000000000LL, 10000000000000000LL};
  constexpr size_t n = 50;
  std::mt19937 rng(20270102);
  for (const long long penalty : penalties)
    {
      std::vector<std::vector<long long>> tenths(n, std::vector<long long>(n));  // std-interop: solve_assignment() takes vectors
      std::vector<std::vector<double>> costs(n, std::vector<double>(n));  // std-interop: solve_assignment() takes vectors
      for (size_t i = 0; i < n; ++i)
        for (size_t j = 0; j < n; ++j)
          {
            tenths[i][j] = i == j or rng() % 3 != 0 ? static_cast<long long>(rng() % 41) - 20 : 10 * penalty;
            costs[i][j] = static_cast<double>(tenths[i][j]) / 10;
          }

      const auto exact = solve_assignment(tenths);
      const auto result = solve_assignment(costs);

      SCOPED_TRACE(penalty);
      ASSERT_TRUE(exact.feasible);
      ASSERT_TRUE(result.feasible);
      long long total = 0;
      Array<size_t> workers(n, size_t(0)), tasks(n, size_t(0));
      result.assignments.for_each([&tenths, &total, &workers, &tasks](const std::pair<size_t, size_t> & pair)
                                    {
                                      total += tenths[pair.first][pair.second];
                                      ++workers(pair.first);
                                      ++tasks(pair.second);
                                    });
      EXPECT_TRUE(workers.all([](const size_t times) { return times == 1; }));
      EXPECT_TRUE(tasks.all([](const size_t times) { return times == 1; }));
      EXPECT_EQ(total, exact.total_cost);
      EXPECT_LT(total, 0);  // no penalty is in it
    }
}

namespace
{
  // An arc of a network in tenths: its ends, and its capacity and its
  // cost by ten, which are integers
  struct Tenths_Arc
  {
    size_t src, tgt;
    long long cap, cost;
  };

  // The network of those arcs with a flow of type F, whose capacities and
  // costs are those integers over `scale`: 10 for the tenths as doubles,
  // and 1 for the integers, which are exact
  template <class F>
  struct Tenths_Net
  {
    Cost_Net<F> net;
    Array<typename Cost_Net<F>::Arc *> arcs;

    Tenths_Net(const size_t n, const Array<Tenths_Arc> & specs, const F scale)
    {
      Array<typename Cost_Net<F>::Node *> nodes;
      for (size_t i = 0; i < n; ++i)
        nodes.append(net.insert_node());
      for (size_t i = 0; i < specs.size(); ++i)
        arcs.append(net.insert_arc(nodes(specs(i).src), nodes(specs(i).tgt), F(specs(i).cap) / scale,
                                   F(specs(i).cost) / scale));
    }
  };

  // What is wrong with the flows of `tenths` after an algorithm, or
  // nothing: by ten, they are integers within the capacities, that each
  // node between the first and the last conserves, of the value of the
  // flow of `exact`, which is maximum, and, if `least`, of its cost, which
  // is the least. If `rounded`, a flow of the far magnitude went through
  // the network, and rounded the small ones that shared its arcs, as a
  // double does: the value alone is compared, within that rounding
  std::string wrong_flow(const Tenths_Net<double> & tenths, const Tenths_Net<long long> & exact, const size_t n,
                         const Array<Tenths_Arc> & specs, const bool least, const bool rounded)
  {
    if (rounded)
      {
        const double value = 10 * tenths.net.flow_value(), exact_value = static_cast<double>(exact.net.flow_value());
        return std::abs(value - exact_value) <= 1e-9 * exact_value ? "" :
          "the value of the flow is " + std::to_string(value) + " tenths and not " + std::to_string(exact_value);
      }
    Array<long long> balance(n, 0LL);
    long long cost = 0, exact_cost = 0;
    for (size_t i = 0; i < specs.size(); ++i)
      {
        const double by_ten = tenths.arcs(i)->flow * 10, whole = std::nearbyint(by_ten);
        if (not (std::abs(by_ten - whole) <= 1e-6 * std::max(1.0, std::abs(whole))))
          return "the flow of the arc " + std::to_string(i) + " is not in tenths";
        const long long flow = static_cast<long long>(whole);
        if (flow < 0 or flow > specs(i).cap)
          return "the flow of the arc " + std::to_string(i) + " is not within its capacity";
        balance(specs(i).src) -= flow;
        balance(specs(i).tgt) += flow;
        cost += flow * specs(i).cost;
        exact_cost += exact.arcs(i)->flow * specs(i).cost;
      }
    for (size_t i = 1; i + 1 < n; ++i)
      if (balance(i) != 0)
        return "the node " + std::to_string(i) + " does not conserve its flow";
    if (balance(n - 1) != exact.net.flow_value())
      return "the value of the flow is " + std::to_string(balance(n - 1)) + " tenths and not "
        + std::to_string(exact.net.flow_value());
    if (least and cost != exact_cost)
      return "the cost of the flow is " + std::to_string(cost) + " hundredths and not " + std::to_string(exact_cost);
    return "";
  }
}

// Networks at random in tenths, some arcs with a far cost and others with
// a far capacity, against the same network in integers, which compares
// exactly. An arc goes from a node to a later one, so that no cycle is
// there, and the costs may be negative. The flows are those of the exact
// network in value; and in cost, exactly, where the least cost takes no
// arc of far cost: where it has to take one, an improvement among the
// small costs is within the rounding of the far ones, but for the network
// simplex, whose sums of costs are exact. Where a flow of the far
// magnitude goes through, the value is that of the exact network within
// its rounding
TEST(FarMagnitudeRandom, BesideTheFarArcsTheCostIsThatOfTheExactNetwork)
{
  constexpr long long fars[] = {1000000000LL, 1000000000000LL, 10000000000000LL, 100000000000000LL};
  std::mt19937 rng(20270101);
  auto pick = [&rng](const size_t lo, const size_t hi) { return lo + rng() % (hi - lo + 1); };
  size_t beside = 0, through = 0, rounded = 0;
  for (size_t trial = 0; trial < 600; ++trial)
    {
      const size_t n = pick(3, 9);
      const long long far = 10 * fars[trial % 4];  // by ten, as the other numbers
      Array<Tenths_Arc> specs;
      auto arc = [&specs, &pick, far](const size_t src, const size_t tgt)
        {
          Tenths_Arc a{src, tgt, static_cast<long long>(pick(1, 40)), static_cast<long long>(pick(0, 40)) - 20};
          if (const size_t kind = pick(0, 11); kind == 0)
            a.cost = far;
          else if (kind == 1)
            {
              a.cap = far;
              a.cost = std::abs(a.cost);
            }
          specs.append(a);
        };
      for (size_t i = 1; i + 1 < n; ++i)
        {
          arc(pick(0, i - 1), i);
          arc(i, pick(i + 1, n - 1));
        }
      for (size_t k = pick(1, 2 * n); k > 0; --k)
        if (const size_t src = pick(0, n - 2), tgt = pick(1, n - 1); src < tgt)
          arc(src, tgt);

      Tenths_Net<long long> exact(n, specs, 1);
      successive_shortest_paths(exact.net);
      bool takes_far_cost = false, far_flow = false;
      for (size_t i = 0; i < specs.size(); ++i)
        {
          takes_far_cost = takes_far_cost or (specs(i).cost == far and exact.arcs(i)->flow > 0);
          far_flow = far_flow or exact.arcs(i)->flow >= far / 2;
        }
      ++(far_flow ? rounded : takes_far_cost ? through : beside);

      for (const Algo algo : algorithms)
        {
          // The cycle canceling takes cycles in a number of the order of
          // the flow: not with a flow of the far magnitude
          if (far_flow and algo != Algo::Simplex and algo != Algo::Shortest_Paths)
            continue;
          Tenths_Net<double> tenths(n, specs, 10);
          minimize(tenths.net, algo);
          EXPECT_EQ(wrong_flow(tenths, exact, n, specs, not takes_far_cost or algo == Algo::Simplex, far_flow), "")
            << name_of(algo) << ", trial " << trial << ", " << n << " nodes, far " << far;
        }
    }
  // Each class is there
  RecordProperty("beside", static_cast<int>(beside));
  RecordProperty("through", static_cast<int>(through));
  RecordProperty("rounded", static_cast<int>(rounded));
  EXPECT_GT(beside, 300u) << beside;
  EXPECT_GT(through, 150u) << through;
  EXPECT_GT(rounded, 25u) << rounded;
}

namespace
{
  // What the cycle canceling takes for the algorithm of maximum flow in
  // these tests: the flow that the arcs have, from which it cancels
  template <class Net>
  struct Flow_As_It_Is
  {
    void operator ()(Net &) const noexcept {}
  };

  size_t cancel_from_its_flow(Net & net)
  {
    return std::get<0>(max_flow_min_cost_by_cycle_canceling<Net, Flow_As_It_Is>(net));
  }

  // What the last place of a double from 0.25 up to 0.5 is worth
  constexpr double ulp_of_0_3 = 0x1p-54;

  // s -> a through `first`, of cost `first_cost` and full with a flow of
  // 1, and from a to t two arcs of capacity 2: `dear`, with that flow, of
  // cost 0.3 and `ulps` units of its last place, and `cheap`, of cost 0.3,
  // without flow. Moving the flow to `cheap` lowers the cost by those
  // units; the margin of the rounding of the two costs, 4 epsilons of
  // their sum, is 9.6 of them
  struct Fork
  {
    Net net;
    Net::Arc *first, *dear, *cheap;

    Fork(const double first_cost, const int ulps)
    {
      auto s = net.insert_node(), a = net.insert_node(), t = net.insert_node();
      first = net.insert_arc(s, a, 1.0, first_cost);
      dear = net.insert_arc(a, t, 2.0, 0.3 + ulps * ulp_of_0_3);
      cheap = net.insert_arc(a, t, 2.0, 0.3);
      first->flow = dear->flow = 1;
    }
  };

  // The costs of the arc before the fork: none, a far one, and one beside
  // which the sums in twice the precision of the simplex leave the sign
  // of a unit of the last place of 0.3 in doubt
  constexpr double first_costs[] = {0, 1e13, 0x1p47};
}

// A cycle is negative, and cancelled, if it lowers the cost by more than
// the margin of the rounding of its own costs, whatever the cost of
// another arc is; and it is not if it lowers it by less
TEST(FarMagnitudeThresholds, TheCancelingTakesACycleBeyondTheMarginOfItsOwnCosts)
{
  for (const double first_cost : first_costs)
    {
      SCOPED_TRACE(first_cost);
      Fork beyond(first_cost, 10);
      EXPECT_EQ(cancel_from_its_flow(beyond.net), 1u);
      EXPECT_EQ(beyond.dear->flow, 0);
      EXPECT_EQ(beyond.cheap->flow, 1);

      Fork within(first_cost, 9);
      EXPECT_EQ(cancel_from_its_flow(within.net), 0u);
      EXPECT_EQ(within.dear->flow, 1);
      EXPECT_EQ(within.cheap->flow, 0);
    }
}

// The network simplex adds up the costs of the cycle of an arc as the
// numbers that they are: an arc that lowers the cost by a unit of the
// last place of its costs enters the tree, and one that does not lower
// it, or raises it by that unit, does not; with a far cost in the tree
// above the fork, the costs of the cycle alone are added up
TEST(FarMagnitudeThresholds, TheSimplexTakesTheLeastImprovementOfItsCycle)
{
  for (const double first_cost : first_costs)
    {
      SCOPED_TRACE(first_cost);
      Fork least(first_cost, 1);
      Network_Simplex<Net> improved(least.net);
      EXPECT_EQ(improved.run(), 1u);
      EXPECT_EQ(least.dear->flow, 0);
      EXPECT_EQ(least.cheap->flow, 1);
      EXPECT_TRUE(improved.verify_tree_reduced_costs());
      EXPECT_TRUE(improved.verify_tree_integrity());

      for (const int ulps : {0, -1})
        {
          Fork none(first_cost, ulps);
          Network_Simplex<Net> kept(none.net);
          EXPECT_EQ(kept.run(), 0u) << ulps;
          EXPECT_EQ(none.dear->flow, 1) << ulps;
          EXPECT_EQ(none.cheap->flow, 0) << ulps;
          EXPECT_TRUE(kept.verify_tree_reduced_costs()) << ulps;
        }
    }
}

namespace
{
  // s -> p -> a through arcs of costs 1e30 and a third of 1e14, full with
  // a flow of 1, and from a to t the path a -> b -> t, of two arcs of
  // cost `half`, and the arc `direct`, of cost twice `half` plus `more`,
  // each of capacity 2. The flow is in the path, or in `direct`. Below
  // those two costs, a potential keeps the places down to 2^-8 alone,
  // and the reduced costs of the arcs out of the tree are their rounding
  struct Deep_Fork
  {
    Net net;
    Net::Arc *first, *second, *direct;

    Deep_Fork(const double half, const double more, const bool in_the_path)
    {
      auto s = net.insert_node(), p = net.insert_node(), a = net.insert_node(), b = net.insert_node(),
        t = net.insert_node();
      net.insert_arc(s, p, 1.0, 1e30)->flow = 1;
      net.insert_arc(p, a, 1.0, 1e14 / 3)->flow = 1;
      first = net.insert_arc(a, b, 2.0, half);
      second = net.insert_arc(b, t, 2.0, half);
      direct = net.insert_arc(a, t, 2.0, 2 * half + more);
      first->flow = second->flow = in_the_path ? 1 : 0;
      direct->flow = in_the_path ? 0 : 1;
    }

    // Whether the flow is in the path, and not in `direct`
    bool is_in_the_path() const { return first->flow == 1 and second->flow == 1 and direct->flow == 0; }

    // Whether the flow is in `direct`, and not in the path
    bool is_in_direct() const { return first->flow == 0 and second->flow == 0 and direct->flow == 1; }
  };
}

// Where the sums of the costs of the tree leave the sign of a reduced
// cost in doubt, the simplex adds up the costs of the cycle of the arc
// alone: one that adds up to zero is no improvement, whatever the
// rounding of those sums says, and one that lowers the cost is, although
// it is within that rounding. The halves are 76.3 and 76.7 times 2^-8, so
// that two of them round one way and their double the other: the reduced
// cost of an arc of the path out of the tree is 2^-8 below zero with the
// first, and above it with the second, where the costs add up to zero
TEST(FarMagnitudeThresholds, TheSimplexAddsUpTheCycleAloneWhereTheTreeLeavesItsSignInDoubt)
{
  for (const double half : {76.3 / 256, 76.7 / 256})
    for (const bool in_the_path : {true, false})
      {
        SCOPED_TRACE(testing::Message() << half << (in_the_path ? ", the flow in the path" : ", the flow in the arc"));
        Deep_Fork same(half, 0, in_the_path);
        Network_Simplex<Net> kept(same.net);
        kept.run();
        EXPECT_TRUE(in_the_path ? same.is_in_the_path() : same.is_in_direct());
        EXPECT_TRUE(kept.verify_tree_reduced_costs());

        // a quarter less in the arc, or more: the flow goes to the cheaper
        for (const double more : {-0.25, 0.25})
          {
            Deep_Fork fork(half, more, in_the_path);
            Network_Simplex<Net> simplex(fork.net);
            simplex.run();
            EXPECT_TRUE(more < 0 ? fork.is_in_direct() : fork.is_in_the_path()) << more;
            EXPECT_TRUE(simplex.verify_tree_reduced_costs()) << more;
            EXPECT_TRUE(simplex.verify_tree_integrity()) << more;
          }

        // 2^-10 more where the flow is not, which is below the rounding
        // of the sums of the tree, 2^-8: the reduced cost may say that
        // the dearer lowers the cost, and the flow stays in the cheaper
        Deep_Fork cheaper(half, in_the_path ? 0x1p-10 : -0x1p-10, in_the_path);
        Network_Simplex<Net>(cheaper.net).run();
        EXPECT_TRUE(in_the_path ? cheaper.is_in_the_path() : cheaper.is_in_direct());

        // And 2^-10 less where the flow is not: the reduced cost may say
        // that it is no improvement, and the flow goes there
        Deep_Fork dearer(half, in_the_path ? -0x1p-10 : 0x1p-10, in_the_path);
        Network_Simplex<Net>(dearer.net).run();
        EXPECT_TRUE(in_the_path ? dearer.is_in_direct() : dearer.is_in_the_path());
      }
}

// The check of the tree tells a cost that changed after the run, above
// what it was or below it, by a place of it: the potentials are no
// longer those of the costs
TEST(FarMagnitudeThresholds, TheCheckOfTheTreeTellsACostThatChangedUpOrDown)
{
  for (const double to : {0.0, 1.0})
    {
      Net net;
      auto s = net.insert_node(), t = net.insert_node();
      auto arc = net.insert_arc(s, t, 1.0, 0.3);
      arc->flow = 1;
      Network_Simplex<Net> simplex(net);
      simplex.run();
      EXPECT_TRUE(simplex.verify_tree_reduced_costs());
      arc->cost = std::nextafter(0.3, to);
      EXPECT_FALSE(simplex.verify_tree_reduced_costs()) << to;
    }
}

// An improvement that the reduced cost of its arc does not show: the
// costs of the tree round it to zero, or to a NaN. Of two parallel arcs
// at the end of a chain of four arcs of a far cost and one of 2, the
// flow goes to the cheaper one, by a unit of the last place of 1, or by
// 9; from the other one, which is full, or from both, half full
TEST(FarMagnitudeThresholds, TheSimplexTakesAnImprovementThatItsReducedCostDoesNotShow)
{
  constexpr double largest = std::numeric_limits<double>::max();
  for (const double far : {1.0, 0x1p52, 0x1p80, 1e35, 1e300, 0.75 * largest, -0.75 * largest})
    for (const double dear_cost : {1 + eps, 10.0})
      for (const double in_the_cheap : {0.0, 0.5})
        for (const bool cheap_first : {false, true})
          {
            SCOPED_TRACE(testing::Message() << far << ", " << dear_cost << ", " << in_the_cheap << ", " << cheap_first);
            Net net;
            auto p = net.insert_node();
            for (size_t i = 0; i < 5; ++i)
              {
                auto q = net.insert_node();
                net.insert_arc(p, q, 1.0, i == 4 ? 2 : far)->flow = 1;
                p = q;
              }
            auto t = net.insert_node();
            auto cheap = cheap_first ? net.insert_arc(p, t, 1.0, 1.0) : nullptr;
            auto dear = net.insert_arc(p, t, 1.0, dear_cost);
            if (not cheap_first)
              cheap = net.insert_arc(p, t, 1.0, 1.0);
            cheap->flow = in_the_cheap;
            dear->flow = 1 - in_the_cheap;

            Network_Simplex<Net> simplex(net);
            simplex.run();
            EXPECT_EQ(cheap->flow, 1);
            EXPECT_EQ(dear->flow, 0);
            EXPECT_TRUE(simplex.verify_tree_integrity());
            // potentials beyond the type are not those of a tree
            EXPECT_EQ(simplex.verify_tree_reduced_costs(), std::abs(far) < 1e305);
          }
}

// Below far costs, whatever they are, the simplex gives the least cost
// of the other arcs. Two networks of a few nodes, with small costs in
// quarters, some below zero, and cycles, hang from the source and go to
// the sink through arcs of far costs, or hang from one without flow:
// each far arc is a bridge, in no cycle, so that the cost of the others
// is that of the same network with bridges of cost zero, in integers
TEST(FarMagnitudeRandom, BelowFarBridgesTheSimplexGivesTheCostOfTheNetworkWithoutThem)
{
  using Exact = Cost_Net<long long>;
  constexpr double largest = std::numeric_limits<double>::max();
  constexpr std::pair<double, double> fars[] = {{0x1p52, 0x1p52}, {1e30, 1e14 / 3}, {1e35, 1e19 / 3},
                                                {-1e35, 1e19 / 3}, {1e200, -1e180 / 3}, {0.75 * largest, 0.75 * largest}};
  std::mt19937_64 rng(2027);
  auto upto = [&rng](const int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
  for (const auto & [first, second] : fars)
    for (int trial = 0; trial < 150; ++trial)
      {
        SCOPED_TRACE(testing::Message() << first << ", " << second << ", network " << trial);
        Net net;
        Exact exact;
        Array<Net::Node *> nodes;
        Array<Exact::Node *> exact_nodes;
        auto new_node = [&]
          {
            nodes.append(net.insert_node());
            exact_nodes.append(exact.insert_node());
            return nodes.size() - 1;
          };
        Array<std::pair<Net::Arc *, Exact::Arc *>> arcs;  // those of small costs
        auto bridge = [&](const size_t p, const size_t q, const int cap, const double cost)
          {
            net.insert_arc(nodes(p), nodes(q), cap, cost);
            exact.insert_arc(exact_nodes(p), exact_nodes(q), cap, 0LL);
          };
        // a network of 4 to 7 nodes, from its first one to its last one
        auto small_network = [&]
          {
            const int n = 4 + upto(4);
            const size_t base = nodes.size();
            for (int i = 0; i < n; ++i)
              new_node();
            auto insert = [&](const int p, const int q, const int quarters)
              {
                const int cap = 1 + upto(4);
                arcs.append(std::make_pair(net.insert_arc(nodes(base + p), nodes(base + q), cap, quarters / 4.0),
                                           exact.insert_arc(exact_nodes(base + p), exact_nodes(base + q), cap, static_cast<long long>(quarters))));
              };
            for (int i = 1; i < n; ++i)
              insert(i - 1, i, upto(40));
            for (int i = 0; i < 2 * n; ++i)
              if (const int p = upto(n - 1), q = 1 + upto(n - 1); p != q)
                insert(p, q, upto(60) - 20);
            return std::make_pair(base, nodes.size() - 1);
          };

        const size_t source = new_node(), on_the_way = new_node();
        bridge(source, on_the_way, 3, first);
        const auto [a, b] = small_network();
        bridge(on_the_way, a, 3, second);
        const size_t aside = new_node();
        bridge(a, aside, 2, first);  // it goes nowhere but to the next one
        const auto [c, d] = small_network();
        bridge(aside, c, 2, second);
        const size_t sink = new_node();
        bridge(b, sink, 4, second);
        bridge(d, sink, 0, first);  // no flow goes through the second one

        max_flow_min_cost_by_network_simplex(net);
        max_flow_min_cost_by_network_simplex(exact);
        EXPECT_EQ(net.flow_value(), static_cast<double>(exact.flow_value()));
        double cost = 0, least = 0;  // in quarters, exact
        arcs.for_each([&cost, &least](const auto & pair)
                        {
                          cost += 4 * pair.first->cost * pair.first->flow;
                          least += static_cast<double>(pair.second->cost * pair.second->flow);
                        });
        EXPECT_EQ(cost, least);
      }
}

// The sum of the costs of a cycle, in twice the precision, has a rounding
// of its own: beside costs of 2^100 and 2^30, a cycle of tenths that adds
// up to zero gives some 2^-23, which is no improvement. From a to t, the
// arc `direct`, of cost 0, and a path of costs 2^100, z, 1.1 * 2^30, z,
// and their opposites, the last one of both tenths; a flow of 1 fills
// the path or the arc, and stays where it is
TEST(FarMagnitudeThresholds, TheSimplexDoesNotTakeTheRoundingOfTheSumOfACycleForAnImprovement)
{
  constexpr double far = 0x1p100, middle = 1.1 * 0x1p30;
  for (const double z : {0.1, 0.7, 0.3, 0.9})
    for (const bool direct_first : {false, true})
      for (const double in_path : {0.0, 1.0})
        {
          SCOPED_TRACE(testing::Message() << z << (direct_first ? ", the arc first, " : ", the path first, ") << in_path);
          const double costs[] = {far, z, middle, z, -far, -middle, -2 * z};
          Net net;
          auto s = net.insert_node(), a = net.insert_node();
          net.insert_arc(s, a, 1.0, 0.0)->flow = 1;
          Array<Net::Node *> nodes;
          nodes.append(a);
          for (size_t i = 0; i < 7; ++i)
            nodes.append(net.insert_node());
          Array<Net::Arc *> path;
          Net::Arc *direct = direct_first ? net.insert_arc(a, nodes(7), 1.0, 0.0) : nullptr;
          for (size_t i = 0; i < 7; ++i)
            path.append(net.insert_arc(nodes(i), nodes(i + 1), 1.0, costs[i]));
          if (not direct_first)
            direct = net.insert_arc(a, nodes(7), 1.0, 0.0);
          path.for_each([in_path](Net::Arc *arc) { arc->flow = in_path; });
          direct->flow = 1 - in_path;

          Network_Simplex<Net> simplex(net);
          simplex.run();
          EXPECT_EQ(direct->flow, 1 - in_path);
          EXPECT_TRUE(path.all([in_path](const Net::Arc *arc) { return arc->flow == in_path; }));
          EXPECT_TRUE(simplex.verify_tree_reduced_costs());
          EXPECT_TRUE(simplex.verify_tree_integrity());
        }
}

namespace
{
  // s -> a full with a flow of 1, and from a to t two arcs of capacity 1:
  // `dear`, of cost 1, with the flow `left`, and `free`, of cost 0, with
  // the rest. Moving `left` to `free` lowers the cost
  struct Residue
  {
    Net net;
    Net::Arc *dear, *free;

    explicit Residue(const double left)
    {
      auto s = net.insert_node(), a = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, a, 1.0, 0.0)->flow = 1;
      dear = net.insert_arc(a, t, 1.0, 1.0);
      free = net.insert_arc(a, t, 1.0, 0.0);
      dear->flow = left;
      free->flow = 1 - left;
    }
  };
}

// The slack of a negative cycle is pushed if it is more than 4 epsilons
// of the largest flow of the cycle: a smaller one is a residue of rounding
// beside that flow, which stays, and the canceling ends. The tolerance of
// the largest flow of the network left a thousand epsilons
TEST(FarMagnitudeThresholds, TheCancelingPushesASlackAboveTheRoundingOfItsFlows)
{
  Residue pushed(8 * eps);
  EXPECT_EQ(cancel_from_its_flow(pushed.net), 1u);
  EXPECT_EQ(pushed.dear->flow, 0);
  EXPECT_EQ(pushed.free->flow, 1);

  Residue kept(2 * eps);
  EXPECT_EQ(cancel_from_its_flow(kept.net), 0u);
  EXPECT_EQ(kept.dear->flow, 2 * eps);
  EXPECT_EQ(kept.free->flow, 1 - 2 * eps);
}

// The predicates of the bounds of the simplex compare exactly: within a
// tolerance of the largest flow, an arc with a small flow beside it was
// at its lower bound, and one that lacked it, at the upper one
TEST(FarMagnitudeThresholds, TheBoundsOfAnArcOfTheSimplexAreExact)
{
  Net net;
  auto s = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, t, 1e6, 0.0);
  auto small = net.insert_arc(s, t, 1.0, 1.0);
  Ford_Fulkerson_Maximum_Flow<Net>()(net);
  Network_Simplex<Net> simplex(net);
  simplex.run();
  ASSERT_EQ(small->flow, 1);
  EXPECT_TRUE(simplex.is_at_upper_bound(small));
  EXPECT_FALSE(simplex.is_at_lower_bound(small));

  small->flow = 1 - 1e-9;
  EXPECT_FALSE(simplex.is_at_upper_bound(small));
  small->flow = 1e-9;
  EXPECT_FALSE(simplex.is_at_lower_bound(small));
  small->flow = 0;
  EXPECT_TRUE(simplex.is_at_lower_bound(small));
  EXPECT_FALSE(simplex.is_at_upper_bound(small));
}

namespace
{
  // s -> a -> t of cost 0, and at a the cycle a -> b -> c -> a of costs
  // 0.1, 0.2 and -0.3 by `sign`: as doubles, they add up to 2.8e-17 by it
  struct Tenths_Cycle
  {
    Net net;
    Net::Arc *ab, *bc, *ca;

    explicit Tenths_Cycle(const double sign)
    {
      auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), c = net.insert_node(),
        t = net.insert_node();
      net.insert_arc(s, a, 1.0, 0.0);
      net.insert_arc(a, t, 1.0, 0.0);
      ab = net.insert_arc(a, b, 1.0, sign * 0.1);
      bc = net.insert_arc(b, c, 1.0, sign * 0.2);
      ca = net.insert_arc(c, a, 1.0, sign * -0.3);
    }

    bool cycle_is_empty() const { return ab->flow == 0 and bc->flow == 0 and ca->flow == 0; }
  };
}

// A cycle of tenths that add up to zero, but for their rounding, is not
// negative, whichever way the rounding goes: the cycle canceling and the
// successive shortest paths move no flow around it, and these do not
// refuse the network. The network simplex adds up the costs as the
// numbers that they are: around the cycle whose doubles add up below
// zero it moves the flow, to another of the same cost in tenths
TEST(FarMagnitudeThresholds, ACycleOfTenthsThatAddUpToZeroIsNotNegative)
{
  for (const double sign : {1.0, -1.0})
    for (const Algo algo : algorithms)
      {
        SCOPED_TRACE(testing::Message() << name_of(algo) << ", sign " << sign);
        Tenths_Cycle cycle(sign);
        ASSERT_NO_THROW(minimize(cycle.net, algo));
        EXPECT_EQ(cycle.net.flow_value(), 1);
        if (algo == Algo::Simplex and sign < 0)
          EXPECT_TRUE(cycle.ab->flow == 1 and cycle.bc->flow == 1 and cycle.ca->flow == 1);
        else
          EXPECT_TRUE(cycle.cycle_is_empty());
      }
}

// The successive shortest paths refuse a cycle of negative cost; the
// tolerance of a far cost, of an arc that is not of the cycle, hid it.
// With the opposite of the far cost, the potentials of the cycle are at
// that magnitude, where a double has no place for a cost of 1
TEST(FarMagnitudeShortestPaths, ANegativeCycleIsRefusedBesideAFarCost)
{
  for (const double far : magnitudes)
    for (const double sign : {1.0, -1.0})
      {
        Net net;
        auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), t = net.insert_node();
        net.insert_arc(s, a, 1.0, sign * far);
        auto ab = net.insert_arc(a, b, 1.0, -1.0);
        auto ba = net.insert_arc(b, a, 1.0, 0.5);
        net.insert_arc(b, t, 1.0, 0.0);
        EXPECT_THROW(successive_shortest_paths(net), std::domain_error) << sign * far;
        EXPECT_EQ(ab->flow, 0);
        EXPECT_EQ(ba->flow, 0);
      }
}

// The first potentials take as many passes over the arcs as nodes are
// there, less one: a path of negative costs whose arcs were inserted from
// the last one, so that a pass lowers one node more, is not a negative
// cycle
TEST(FarMagnitudeShortestPaths, APathOfNegativeCostsTakesEveryPass)
{
  for (const size_t length : {size_t(1), size_t(2), size_t(3), size_t(40)})
    {
      Net net;
      Array<Net::Node *> nodes;
      for (size_t i = 0; i <= length; ++i)
        nodes.append(net.insert_node());
      for (size_t i = length; i > 0; --i)
        net.insert_arc(nodes(i - 1), nodes(i), 1.0, -0.1);
      ASSERT_NO_THROW(successive_shortest_paths(net)) << length;
      EXPECT_EQ(net.flow_value(), 1) << length;
      EXPECT_NEAR(net.flow_cost(), -0.1 * static_cast<double>(length), 1e-12) << length;
    }
}

// Costs more than 2^53 times apart are beyond the precision of the sums:
// below a potential of -2^100 and 1.5 * 2^43, the costs 0.1, 0.2 and -0.3
// of a cycle are rounded to 51, 102 and -154 times 2^-9, and Bellman-Ford
// finds it negative. The canceling adds up the costs of the cycle alone,
// which are not below zero, refuses it, and ends
TEST(FarMagnitudeThresholds, ACycleFoundBeyondThePrecisionOfTheSumsIsRefused)
{
  Net net;
  auto s = net.insert_node(), p = net.insert_node(), a = net.insert_node(), b = net.insert_node(),
    c = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, p, 2.0, -0x1p100);
  net.insert_arc(p, a, 2.0, 0x1.8p43);
  net.insert_arc(a, t, 1.0, 0.0);
  auto ab = net.insert_arc(a, b, 1.0, 0.1);
  auto bc = net.insert_arc(b, c, 1.0, 0.2);
  auto ca = net.insert_arc(c, a, 1.0, -0.3);
  EXPECT_EQ(std::get<0>(max_flow_min_cost_by_cycle_canceling(net)), 0u);
  EXPECT_EQ(net.flow_value(), 1);
  EXPECT_TRUE(ab->flow == 0 and bc->flow == 0 and ca->flow == 0);
}

// A cycle that is refused is not the end of the search. Below a cost of
// -2^49, the sums of Bellman-Ford take the cycle b -> x -> b for
// negative: its costs, -1 - 8 epsilons and 1, add up with their margins
// to 32 squares of an epsilon above zero, less than those sums keep
// there. Apart from it, the cycle u -> v -> u, of costs -1000 and 1, is
// negative: the canceling refused the first one, ended, and left it
TEST(FarMagnitudeThresholds, ACycleThatIsRefusedIsNotTheEndOfTheSearch)
{
  for (const bool x_first : {true, false})
    {
      Net net;
      auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), first = net.insert_node(),
        t = net.insert_node(), second = net.insert_node(), v = net.insert_node();
      auto x = x_first ? first : second, u = x_first ? second : first;
      net.insert_arc(s, a, 2.0, -0x1p49);
      net.insert_arc(a, b, 2.0, -(0.1 + 0.2));
      net.insert_arc(b, t, 1.0, 0.0);
      auto bx = net.insert_arc(b, x, 1.0, -1 - 8 * eps);
      auto xb = net.insert_arc(x, b, 1.0, 1.0);
      auto uv = net.insert_arc(u, v, 1.0, -1000.0);
      auto vu = net.insert_arc(v, u, 1.0, 1.0);
      net.insert_arc(u, t, 1.0, 0.0);
      EXPECT_EQ(std::get<0>(max_flow_min_cost_by_cycle_canceling(net)), 1u) << x_first;
      EXPECT_EQ(net.flow_value(), 1) << x_first;
      EXPECT_TRUE(bx->flow == 0 and xb->flow == 0) << x_first;
      EXPECT_TRUE(uv->flow == 1 and vu->flow == 1) << x_first;
    }
}

// A cost that is not finite is refused as it was: the cycle canceling
// throws for one of infinity whose arc takes flow, through the sums of
// Bellman-Ford, which are not of a floating type now
TEST(FarMagnitudeNotFinite, TheCancelingRefusesAnInfiniteCostAsBefore)
{
  for (const double capacity : {1.0, 2.0})
    {
      Net net;
      auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), m = net.insert_node(),
        t = net.insert_node();
      net.insert_arc(s, a, 1.0, std::numeric_limits<double>::infinity());
      net.insert_arc(a, m, 1.0, 0.1);
      net.insert_arc(s, b, 1.0, 0.3);
      net.insert_arc(b, m, 1.0, 0.2);
      net.insert_arc(m, t, capacity, 0.1);
      EXPECT_THROW(max_flow_min_cost_by_cycle_canceling(net), std::domain_error) << capacity;
    }
}

// A cycle of cost below zero among nodes that two arcs of a far cost,
// without flow, join to the tree of the simplex: the costs of the cycle
// that its arc closes with the tree go through those two, and within a
// margin of them the improvement was not seen. Their sum, as the numbers
// that they are, is that of the small cycle. The cycle canceling finds it
TEST(FarMagnitudeThresholds, ACycleBelowTwoFarArcsOfTheTreeIsTaken)
{
  constexpr std::pair<double, double> cases[] = {{4.0, 0x1p-40}, {1024.0, 0x1p-40}, {0x1p50, 1.0}};
  for (const auto & [far, below] : cases)
    for (const Algo algo : {Algo::Simplex, Algo::Canceling_Ford_Fulkerson, Algo::Canceling_Edmonds_Karp})
      {
        SCOPED_TRACE(testing::Message() << name_of(algo) << ", far " << far);
        Net net;
        auto s = net.insert_node(), m = net.insert_node(), u = net.insert_node(), v = net.insert_node(),
          t = net.insert_node();
        net.insert_arc(s, m, 1.0, 0.0);
        net.insert_arc(m, t, 1.0, 0.0);
        auto su = net.insert_arc(s, u, 1.0, far);
        auto sv = net.insert_arc(s, v, 1.0, far + 1);
        net.insert_arc(u, m, 1.0, 0.0);
        net.insert_arc(v, m, 1.0, 0.0);
        auto uv = net.insert_arc(u, v, 1.0, 1.0);
        auto vu = net.insert_arc(v, u, 1.0, -1 - below);
        minimize(net, algo);
        EXPECT_EQ(net.flow_value(), 1);
        EXPECT_TRUE(su->flow == 0 and sv->flow == 0);
        EXPECT_TRUE(uv->flow == 1 and vu->flow == 1);
      }
}

// Costs beside the largest number of the type: what the simplex adds up
// to tell whether a sum is beyond its rounding did not fit, and the
// dearer arc kept the flow
TEST(FarMagnitudeThresholds, CostsBesideTheLargestNumberAreCompared)
{
  constexpr double largest = std::numeric_limits<double>::max();
  for (const bool cheap_first : {false, true})
    for (int way = 0; way < 6; ++way)
      {
        SCOPED_TRACE(testing::Message() << "way " << way << (cheap_first ? ", the cheap arc first" : ", the dear arc first"));
        Net net;
        auto s = net.insert_node(), u = net.insert_node(), t = net.insert_node();
        auto trunk = net.insert_arc(s, u, 1.0, 0.0);
        Net::Arc *cheap = cheap_first ? net.insert_arc(u, t, 2.0, 0.75 * largest) : nullptr;
        auto dear = net.insert_arc(u, t, 1.0, 0.875 * largest);
        if (not cheap_first)
          cheap = net.insert_arc(u, t, 2.0, 0.75 * largest);
        if (way < 4)
          minimize(net, algorithms[way]);
        else
          {
            // from the flow in the dear arc
            trunk->flow = dear->flow = 1;
            if (way == 4)
              Network_Simplex<Net>(net).run();
            else
              EXPECT_EQ(cancel_from_its_flow(net), 1u);
          }
        EXPECT_EQ(cheap->flow, 1);
        EXPECT_EQ(dear->flow, 0);
      }

  // A path of costs -0.75, 1 and -0.75 of the largest number, which add
  // up to half of it below zero, against an arc of cost 0 with the flow
  Net net;
  auto s = net.insert_node(), u = net.insert_node(), v = net.insert_node(), w = net.insert_node(),
    t = net.insert_node();
  net.insert_arc(s, u, 1.0, 0.0)->flow = 1;
  auto direct = net.insert_arc(u, t, 1.0, 0.0);
  direct->flow = 1;
  net.insert_arc(u, v, 1.0, -0.75 * largest);
  auto middle = net.insert_arc(v, w, 1.0, largest);
  net.insert_arc(w, t, 1.0, -0.75 * largest);
  Network_Simplex<Net> simplex(net);
  simplex.run();
  EXPECT_EQ(direct->flow, 0);
  EXPECT_EQ(middle->flow, 1);
  EXPECT_TRUE(simplex.verify_tree_integrity());
}

// A path through an arc of the largest cost is taken if it is the
// cheaper one: the margin of that cost does not fit in the type, and the
// cost goes without it. From s to t, the path through a costs 0.1 of the
// largest number, and the arc, half of it
TEST(FarMagnitudeThresholds, ThePathThroughAnArcOfTheLargestCostIsTaken)
{
  constexpr double largest = std::numeric_limits<double>::max();
  for (const Algo algo : algorithms)
    for (const bool dear_first : {false, true})
      {
        SCOPED_TRACE(testing::Message() << name_of(algo) << (dear_first ? ", the dear arc first" : ", the dear arc last"));
        Net net;
        auto s = net.insert_node(), a = net.insert_node(), t = net.insert_node(), sink = net.insert_node();
        auto dear = dear_first ? net.insert_arc(s, t, 1.0, 0.5 * largest) : nullptr;
        auto through = net.insert_arc(s, a, 1.0, largest);
        net.insert_arc(a, t, 1.0, -0.9 * largest);
        if (not dear_first)
          dear = net.insert_arc(s, t, 1.0, 0.5 * largest);
        net.insert_arc(t, sink, 1.0, 0.0);
        minimize(net, algo);
        EXPECT_EQ(through->flow, 1);
        EXPECT_EQ(dear->flow, 0);
      }
}

// Costs within a place of the largest number: two paths of costs 1.5 and
// 1.25 units of its last place, and then its opposite, which no double
// tells apart. The sum of the first one, in twice the precision, took a
// step beyond the type on the way, and kept the rounded parts alone,
// half a unit off: the reduced cost of the cheaper path was a quarter of
// a unit above zero, and not below it, and the dearer one kept the flow
TEST(FarMagnitudeThresholds, TheSimplexAddsUpCostsWithinAPlaceOfTheLargestNumber)
{
  constexpr double largest = std::numeric_limits<double>::max(), unit = 0x1p971;
  for (int start = 0; start < 3; ++start)
    {
      SCOPED_TRACE(start);
      Net net;
      auto s = net.insert_node(), a = net.insert_node(), c = net.insert_node(), y = net.insert_node(),
        t = net.insert_node();
      auto dear = net.insert_arc(s, a, 1.0, 1.5 * unit);
      auto after_dear = net.insert_arc(a, y, 1.0, -largest);
      auto cheap = net.insert_arc(s, c, 1.0, 1.25 * unit);
      auto after_cheap = net.insert_arc(c, y, 1.0, -largest);
      auto last = net.insert_arc(y, t, 1.0, 0.0);
      if (start == 0)
        Ford_Fulkerson_Maximum_Flow<Net>()(net);
      else if (start == 1)
        dear->flow = after_dear->flow = last->flow = 1;
      else
        cheap->flow = after_cheap->flow = last->flow = 1;
      Network_Simplex<Net> simplex(net);
      simplex.run();
      EXPECT_EQ(net.flow_value(), 1);
      EXPECT_TRUE(cheap->flow == 1 and after_cheap->flow == 1);
      EXPECT_TRUE(dear->flow == 0 and after_dear->flow == 0);
      EXPECT_TRUE(simplex.verify_tree_integrity());
    }
}

// The same step beyond the type, in the sums of the tree and in that of
// the cycle alone: 3.5 units of the last place, and then the opposite of
// the largest number, down the tree; and the 1.5 units of the last arc of
// the cheaper path, with that opposite, around its cycle. That path has
// more arcs, so that the last one starts out of the tree
TEST(FarMagnitudeThresholds, TheSimplexAddsUpACycleWithinAPlaceOfTheLargestNumber)
{
  constexpr double largest = std::numeric_limits<double>::max(), unit = 0x1p971;
  Net net;
  auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), y = net.insert_node(),
    t = net.insert_node();
  auto dear = net.insert_arc(s, a, 1.0, 3.5 * unit);
  auto down = net.insert_arc(a, b, 1.0, -largest);
  auto up = net.insert_arc(b, y, 1.0, largest);
  auto c = net.insert_node(), d = net.insert_node(), e = net.insert_node();
  net.insert_arc(s, c, 1.0, 0.0);
  net.insert_arc(c, d, 1.0, 0.0);
  net.insert_arc(d, e, 1.0, 0.0);
  auto cheap = net.insert_arc(e, y, 1.0, 1.5 * unit);
  auto last = net.insert_arc(y, t, 1.0, 0.0);
  dear->flow = down->flow = up->flow = last->flow = 1;
  Network_Simplex<Net> simplex(net);
  simplex.run();
  EXPECT_EQ(net.flow_value(), 1);
  EXPECT_EQ(cheap->flow, 1);
  EXPECT_TRUE(dear->flow == 0 and down->flow == 0 and up->flow == 0);
  EXPECT_TRUE(simplex.verify_tree_integrity());
}

// The least costs: the simplex adds them up as the numbers that they are,
// at whatever scale. Two arcs whose costs are the least positive number
// apart, and a cycle of four arcs that adds up to that number below zero,
// within the margins of its costs, which the cycle canceling and the
// successive shortest paths do not take for negative: the margin of a
// cost below 2^-970 is that of 2^-970, where its own rounded to zero, and
// the shortest paths refused the network
TEST(FarMagnitudeThresholds, TheLeastCostsAreComparedAtTheirScale)
{
  const double least = std::numeric_limits<double>::denorm_min();
  for (const int scale : {0, 1022})
    {
      SCOPED_TRACE(scale);
      const double unit = std::ldexp(least, scale), cost = std::ldexp(3 * unit, 48);
      for (const bool from_dear : {false, true})
        {
          Net net;
          auto s = net.insert_node(), u = net.insert_node(), t = net.insert_node();
          auto trunk = net.insert_arc(s, u, 1.0, 0.0);
          auto dear = net.insert_arc(u, t, 1.0, cost + 2 * unit);
          auto cheap = net.insert_arc(u, t, 1.0, cost);
          if (from_dear)
            {
              trunk->flow = dear->flow = 1;
              Network_Simplex<Net>(net).run();
            }
          else
            minimize(net, Algo::Simplex);
          EXPECT_EQ(cheap->flow, 1) << from_dear;
          EXPECT_EQ(dear->flow, 0) << from_dear;
        }

      for (const Algo algo : algorithms)
        {
          SCOPED_TRACE(name_of(algo));
          Net net;
          auto s = net.insert_node(), t = net.insert_node(), u = net.insert_node(), v = net.insert_node(),
            w = net.insert_node(), z = net.insert_node();
          net.insert_arc(s, u, 1.0, 0.0);
          net.insert_arc(u, t, 1.0, 0.0);
          auto uv = net.insert_arc(u, v, 1.0, cost / 2);
          net.insert_arc(v, w, 1.0, -cost / 2);
          net.insert_arc(w, z, 1.0, cost / 2);
          net.insert_arc(z, u, 1.0, -cost / 2 - unit);
          ASSERT_NO_THROW(minimize(net, algo));
          EXPECT_EQ(net.flow_value(), 1);
          EXPECT_EQ(uv->flow, algo == Algo::Simplex ? 1 : 0);
        }
    }
}

// An arc that a cycle of far flows closed, with a slack that is rounding
// beside them, is the way of a cycle of small flows, which can take it:
// the canceling ended without it, in any order of the arcs. From u to t,
// an arc of cost 0 without flow and capacity 1, one of cost 1 with a flow
// of 2, and one of cost 2 with a flow of 2^50, beside which a push of 1
// is rounding
TEST(FarMagnitudeThresholds, AnArcClosedBesideAFarFlowIsOpenAmongTheSmallOnes)
{
  constexpr double far = 0x1p50;
  constexpr double caps[] = {1, 2, far}, costs[] = {0, 1, 2}, flows[] = {0, 2, far};
  constexpr int orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
  for (const auto & order : orders)
    {
      SCOPED_TRACE(testing::Message() << order[0] << order[1] << order[2]);
      Net net;
      auto s = net.insert_node(), u = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, u, far + 2, 0.0)->flow = far + 2;
      Net::Arc *arcs[3];
      for (const int i : order)
        {
          arcs[i] = net.insert_arc(u, t, caps[i], costs[i]);
          arcs[i]->flow = flows[i];
        }
      EXPECT_EQ(cancel_from_its_flow(net), 1u);
      EXPECT_EQ(arcs[0]->flow, 1);
      EXPECT_EQ(arcs[1]->flow, 1);
      EXPECT_EQ(arcs[2]->flow, far);
    }
}

// A cycle of far flows is cancelled after others whose slack is rounding
// beside them, which close their arcs and are not the end of the search:
// from u to t, two arcs of cost 0 with 1 left, one of cost 3 with a flow
// of 2^50, and one of cost 1 without flow, which takes it all
TEST(FarMagnitudeThresholds, ACycleOfFarFlowsIsCancelledAfterOnesThatCloseTheirArcs)
{
  constexpr double far = 0x1p50;
  constexpr double caps[] = {1, 1, far, far}, costs[] = {0, 0, 3, 1}, flows[] = {0, 0, far, 0};
  constexpr int orders[6][4] = {{0, 1, 2, 3}, {3, 2, 1, 0}, {2, 0, 3, 1}, {0, 2, 1, 3}, {2, 3, 0, 1}, {3, 0, 1, 2}};
  for (const auto & order : orders)
    {
      SCOPED_TRACE(testing::Message() << order[0] << order[1] << order[2] << order[3]);
      Net net;
      auto s = net.insert_node(), u = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, u, far, 0.0)->flow = far;
      Net::Arc *arcs[4];
      for (const int i : order)
        {
          arcs[i] = net.insert_arc(u, t, caps[i], costs[i]);
          arcs[i]->flow = flows[i];
        }
      EXPECT_EQ(cancel_from_its_flow(net), 1u);
      EXPECT_EQ(arcs[0]->flow, 0);
      EXPECT_EQ(arcs[1]->flow, 0);
      EXPECT_EQ(arcs[2]->flow, 0);
      EXPECT_EQ(arcs[3]->flow, far);
    }
}

// A cycle of far flows is cancelled after one of small flows gives its
// arc more. From s to u, an arc of cost 1 with a flow of 2^50, one of
// cost 0 with a flow of 1 and 0.75 left, and one of cost -1 and capacity
// 0.75 without flow. What the second has left is rounding beside the far
// flow, whose cycle closes it; the third takes 0.75 from it, among the
// small flows, which leaves it 1.5, and the far flow gives them. The
// searches went down the levels and not back: the canceling ended after
// the first of the two cycles, and another call found the second
TEST(FarMagnitudeThresholds, ACycleOfFarFlowsIsCancelledAfterOneOfSmallFlowsGivesItsArcMore)
{
  constexpr double far = 0x1p50;
  constexpr double caps[] = {far, 1.75, 0.75}, costs[] = {1, 0, -1}, flows[] = {far, 1, 0};
  constexpr int orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
  for (const auto & order : orders)
    {
      SCOPED_TRACE(testing::Message() << order[0] << order[1] << order[2]);
      Net net;
      auto s = net.insert_node(), u = net.insert_node(), t = net.insert_node();
      Net::Arc *arcs[3];
      for (const int i : order)
        {
          arcs[i] = net.insert_arc(s, u, caps[i], costs[i]);
          arcs[i]->flow = flows[i];
        }
      net.insert_arc(u, t, far + 1, 0.0)->flow = far + 1;
      EXPECT_EQ(cancel_from_its_flow(net), 2u);
      EXPECT_EQ(arcs[0]->flow, far - 1.5);
      EXPECT_EQ(arcs[1]->flow, 1.75);
      EXPECT_EQ(arcs[2]->flow, 0.75);
      EXPECT_EQ(cancel_from_its_flow(net), 0u);  // nothing is left for another call
    }
}

// And so through three magnitudes of flows: 2^50, 2^26 and 2. Two arcs
// without flow, with 1 and 2^-30 left, are closed beside the first; the
// search among the flows that do not round 1 fills the first of them, and
// closes the second beside the flow of 2^26, which rounds 2^-30; and the
// search among those that do not round 2^-30 fills it from the flow of 2
TEST(FarMagnitudeThresholds, TheCancelingSearchesAmongTheFlowsOfEachMagnitude)
{
  constexpr double far = 0x1p50, middle = 0x1p26, tiny = 0x1p-30;
  constexpr double caps[] = {1, tiny, 2, middle, far}, costs[] = {0, 0, 1, 2, 3}, flows[] = {0, 0, 2, middle, far};
  constexpr int orders[4][5] = {{0, 1, 2, 3, 4}, {4, 3, 2, 1, 0}, {2, 4, 0, 3, 1}, {1, 3, 0, 4, 2}};
  for (const auto & order : orders)
    {
      SCOPED_TRACE(testing::Message() << order[0] << order[1] << order[2] << order[3] << order[4]);
      Net net;
      auto s = net.insert_node(), u = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, u, far + middle + 2, 0.0)->flow = far + middle + 2;
      Net::Arc *arcs[5];
      for (const int i : order)
        {
          arcs[i] = net.insert_arc(u, t, caps[i], costs[i]);
          arcs[i]->flow = flows[i];
        }
      EXPECT_GE(cancel_from_its_flow(net), 2u);
      EXPECT_EQ(arcs[0]->flow, 1);
      EXPECT_EQ(arcs[1]->flow, tiny);
      // from the flow of 2, which may get it back from that of 2^26, where it is rounding
      EXPECT_TRUE(arcs[2]->flow == 2 - tiny or arcs[2]->flow == 2) << arcs[2]->flow;
      EXPECT_EQ(arcs[3]->flow, middle - 1);
      EXPECT_EQ(arcs[4]->flow, far);
    }
}

namespace
{
  // A cycle of cost zero but for the rounding of its costs, apart from
  // the other arcs: 0.3, -0.2 and -0.1, whose doubles add up to
  // -2.8e-17. The passes of the first potentials over the costs do not
  // settle around it
  void insert_a_cycle_of_rounding(Net & net)
  {
    auto x = net.insert_node(), y = net.insert_node(), z = net.insert_node();
    net.insert_arc(x, y, 1.0, 0.3);
    net.insert_arc(y, z, 1.0, -0.2);
    net.insert_arc(z, x, 1.0, -0.1);
  }

  // What ssp_init_potentials() tells of the network
  bool has_first_potentials(Net & net)
  {
    Array<SSP_Node_Info<double>> infos(net.vsize(), SSP_Node_Info<double>{});
    size_t i = 0;
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      NODE_COOKIE(it.get_curr_ne()) = &infos(i++);
    const bool found = ssp_init_potentials(net, net.get_source());
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      NODE_COOKIE(it.get_curr_ne()) = nullptr;
    return found;
  }
}

// After an arc of a cost below zero, a chain of arcs of cost 1, a little
// more for half of them and as much less for the others, against an arc
// of the cost of them all and a little more: the flow takes the chain.
// With the least costs with their margins as first potentials, the
// reduced costs of the chain were below zero, where Dijkstra takes them
// as zero, or above it by the rounding of the potentials, which added up
// along the chain to more than the arc was dearer. With a cycle of
// rounding apart, whose arcs go before the other ones or after them, the
// potentials were the sums that the passes left, which were no sums down
// a tree either: their rounding added up along the chain to what the arc
// was dearer, and the order of the arcs told which one took the flow
TEST(FarMagnitudeShortestPaths, AChainIsTakenAgainstADearerArcAfterACostBelowZero)
{
  for (const int cycle : {0, 1, 2})  // a cycle of rounding apart: none, before the other arcs, after them
    for (const size_t length : {size_t(8), size_t(12), size_t(16)})
      for (const double first_cost : {0.0, -1024.0, -0x1p50})
        {
          SCOPED_TRACE(testing::Message() << length << " arcs after a cost of " << first_cost << ", cycle " << cycle);
          const double place = first_cost == -1024.0 ? 0x1p-43 : 0.125;
          Net net;
          if (cycle == 1)
            insert_a_cycle_of_rounding(net);
          auto s = net.insert_node(), u = net.insert_node(), t = net.insert_node();
          net.insert_arc(s, u, 1.0, first_cost);
          Array<Net::Arc *> chain;
          auto last = u;
          for (size_t i = 0; i < length; ++i)
            {
              auto next = i + 1 == length ? t : net.insert_node();
              chain.append(net.insert_arc(last, next, 1.0, i % 4 < 2 ? 1 + 3 * place / 8 : 1 - 3 * place / 8));
              last = next;
            }
          auto direct = net.insert_arc(u, t, 1.0, static_cast<double>(length) + 2 * place);
          if (cycle == 2)
            insert_a_cycle_of_rounding(net);
          successive_shortest_paths(net);
          EXPECT_EQ(direct->flow, 0);
          EXPECT_TRUE(chain.all([](const Net::Arc *arc) { return arc->flow == 1; }));
        }
}

// After a detour of far costs, the cheapest arc is taken. From p to q,
// an arc of cost 0 and a detour whose costs, 4.5, -h and h - 2.5, add up
// to 2; from q to t, an arc of cost 2 and one of cost 1. The least paths
// from every node, which the first potentials are, reach q at -2.5,
// through the last two arcs of the detour, and t at -1.5. They were
// added up down a tree of the least paths with the margins of their
// rounding, 1 for each far cost: q hung from the detour, at -2.5, but
// not t from q, as -0.5 + 1 is not below zero. The reduced costs of the
// two arcs to t were below zero, where Dijkstra takes them as zero, and
// the first of them took the flow; from that flow, another call found a
// negative cycle. With a cycle of rounding apart, the tree is that one,
// and what is added up down it is each cost with its margin: q is at
// -0.5, and the two arcs to t are above zero
TEST(FarMagnitudeShortestPaths, TheCheapestArcIsTakenAfterADetourOfFarCosts)
{
  for (const int cycle : {0, 1, 2})  // a cycle of rounding apart: none, before the other arcs, after them
    for (const double far : {0x1p30, 0x1p40, 0x1p50})
      for (const bool dear_first : {true, false})
        {
          SCOPED_TRACE(testing::Message() << far << (dear_first ? ", the dear arc first" : ", the cheap arc first")
                       << ", cycle " << cycle);
          Net net;
          if (cycle == 1)
            insert_a_cycle_of_rounding(net);
          auto s = net.insert_node(), p = net.insert_node(), d = net.insert_node(), e = net.insert_node(),
            q = net.insert_node(), t = net.insert_node();
          net.insert_arc(s, p, 1.0, 0.0);
          auto direct = net.insert_arc(p, q, 1.0, 0.0);
          net.insert_arc(p, d, 1.0, 4.5);
          net.insert_arc(d, e, 1.0, -far);
          net.insert_arc(e, q, 1.0, far - 2.5);
          auto first = net.insert_arc(q, t, 1.0, dear_first ? 2.0 : 1.0);
          auto second = net.insert_arc(q, t, 1.0, dear_first ? 1.0 : 2.0);
          auto dear = dear_first ? first : second, cheap = dear_first ? second : first;
          if (cycle == 2)
            insert_a_cycle_of_rounding(net);
          for (int call = 0; call < 2; ++call)  // the second one, from the flow of the first
            {
              ASSERT_NO_THROW(successive_shortest_paths(net)) << call;
              EXPECT_EQ(net.flow_value(), 1) << call;
              EXPECT_EQ(net.flow_cost(), 1) << call;
              EXPECT_TRUE(direct->flow == 1 and cheap->flow == 1 and dear->flow == 0) << call;
            }
        }
}

// The margins of a detour of far costs do not hide the cheaper path
// through the node after it. To q, an arc from p of cost -2 and a
// detour whose costs, 4.5, -2^50 and 2^50 - 2.5, add up to 2; to t, an
// arc from q of cost 1 and one from p of cost 0: the least path goes
// through q, at -1. The least paths from every node, which the first
// potentials are, reach q at -2.5, down the last two arcs of the
// detour, and t at -1.5. If each cost went into those sums with its
// margin, 1 for each far one, q would be at -0.5 and t at 0.5: the arcs
// from p to q and from p to t would be below zero, where Dijkstra takes
// them as zero, and the order of the arcs would tell which one took the
// flow. With a cycle of rounding apart, the tree is that of the costs
// with their margins, where q hangs from p, and no far margin goes
// into the sums of q and of t
TEST(FarMagnitudeShortestPaths, TheMarginsOfADetourOfFarCostsDoNotHideTheCheaperPathAfterIt)
{
  constexpr double far = 0x1p50;
  for (const int cycle : {0, 1, 2})  // a cycle of rounding apart: none, before the other arcs, after them
    for (const bool dear_first : {true, false})
      {
        SCOPED_TRACE(testing::Message() << (dear_first ? "the dear arc first" : "the dear arc last") << ", cycle "
                     << cycle);
        Net net;
        if (cycle == 1)
          insert_a_cycle_of_rounding(net);
        auto s = net.insert_node(), p = net.insert_node(), d = net.insert_node(), e = net.insert_node(),
          q = net.insert_node(), t = net.insert_node();
        net.insert_arc(s, p, 1.0, 0.0);
        Net::Arc *dear = dear_first ? net.insert_arc(p, t, 1.0, 0.0) : nullptr;
        auto pq = net.insert_arc(p, q, 1.0, -2.0);
        net.insert_arc(p, d, 1.0, 4.5);
        net.insert_arc(d, e, 1.0, -far);
        net.insert_arc(e, q, 1.0, far - 2.5);
        auto qt = net.insert_arc(q, t, 1.0, 1.0);
        if (not dear_first)
          dear = net.insert_arc(p, t, 1.0, 0.0);
        if (cycle == 2)
          insert_a_cycle_of_rounding(net);
        ASSERT_NO_THROW(successive_shortest_paths(net));
        EXPECT_EQ(net.flow_value(), 1);
        EXPECT_EQ(net.flow_cost(), -1);
        EXPECT_TRUE(pq->flow == 1 and qt->flow == 1 and dear->flow == 0);
      }
}

// A cycle of rounding of far costs does not hide the cheaper of two
// paths of small costs after it. Round q, r and p the costs are
// -(1e13 + 0.3), 0.3 and 1e13: the first one rounds to 0.00078 more, so
// that the cycle adds up to -0.00078, within the margins of its far
// costs. From q to b, two arcs of cost -0.5 against one of cost
// -0.9999. The first potentials were those that the passes over the
// costs left: each pass lowered the nodes of the cycle by 0.00078, and a
// and b with q or a pass later, by the order of the arcs; an arc of the
// cheaper path was then below zero by that, where Dijkstra takes it as
// zero, and in two of the four orders the dearer arc took the flow. In
// 7.12.1 it took it in two of them too, by its tolerance of the largest
// cost
TEST(FarMagnitudeShortestPaths, ACycleOfRoundingOfFarCostsDoesNotHideTheCheaperPathAfterIt)
{
  constexpr double far = 1e13;
  ASSERT_LT(-(far + 0.3) + far + 0.3, -0.00078);  // the cycle, by the rounding of its first cost
  for (int order = 0; order < 4; ++order)
    {
      SCOPED_TRACE(order);
      Net net;
      auto s = net.insert_node(), q = net.insert_node(), r = net.insert_node(), p = net.insert_node(),
        a = net.insert_node(), b = net.insert_node(), t = net.insert_node();
      Net::Arc *qa = nullptr, *ab = nullptr, *qb = nullptr;
      auto cheaper = [&] { qa = net.insert_arc(q, a, 1.0, -0.5); ab = net.insert_arc(a, b, 1.0, -0.5); };
      auto dearer = [&] { qb = net.insert_arc(q, b, 1.0, -0.9999); };
      auto cycle = [&]
        {
          net.insert_arc(q, r, 1.0, -(far + 0.3));
          net.insert_arc(r, p, 1.0, 0.3);
          net.insert_arc(p, q, 1.0, far);
        };
      net.insert_arc(s, q, 1.0, 0.0);
      switch (order)
        {
        case 0: cheaper(); cycle(); dearer(); break;
        case 1: dearer(); cycle(); cheaper(); break;
        case 2: cycle(); cheaper(); dearer(); break;
        default: dearer(); cheaper(); cycle(); break;
        }
      net.insert_arc(b, t, 1.0, 0.0);
      for (int call = 0; call < 2; ++call)  // the second one, from the flow of the first
        {
          ASSERT_NO_THROW(successive_shortest_paths(net)) << call;
          EXPECT_EQ(net.flow_value(), 1) << call;
          EXPECT_EQ(net.flow_cost(), -1) << call;
          EXPECT_TRUE(qa->flow == 1 and ab->flow == 1 and qb->flow == 0) << call;
        }
    }
}

// A cycle of cost zero, as an arc and its residual, of costs c and -c, is
// not negative below a far cost: -2^53 before costs of thousandths. The
// sums in twice the precision round beside it, and lowered a node once
// around the cycle, by 2^-50 or less: the passes settled, with no tree of
// least paths, and the network was refused for a negative cycle. The
// cycle goes through an arc with a partial flow, or through two arcs
TEST(FarMagnitudeShortestPaths, ACycleOfCostZeroBelowAFarCostIsNotNegative)
{
  auto decimals = [](const int thousandths) { return thousandths / 1000.0; };
  std::mt19937_64 rng(316);
  for (int trial = 0; trial < 400; ++trial)
    {
      const double near = trial == 0 ? 0.999 : decimals(1 + static_cast<int>(rng() % 10000));
      const double cost = trial == 0 ? 8.1603 : decimals(2000 + static_cast<int>(rng() % 100000));
      for (const bool residual : {true, false})
        {
          SCOPED_TRACE(testing::Message() << near << ", " << cost << (residual ? ", with its residual" : ", with an arc back"));
          Net net;
          auto s = net.insert_node(), p = net.insert_node(), x = net.insert_node(), y = net.insert_node(),
            t = net.insert_node();
          const double had = residual ? 0.5 : 0;
          net.insert_arc(s, p, 2.0, -0x1p53)->flow = had;
          net.insert_arc(p, x, 2.0, -near)->flow = had;
          net.insert_arc(x, y, 2.0, -cost)->flow = had;
          if (not residual)
            net.insert_arc(y, x, 2.0, cost);
          net.insert_arc(y, t, 2.0, 0.0)->flow = had;
          EXPECT_TRUE(has_first_potentials(net));
          ASSERT_NO_THROW(successive_shortest_paths(net));
          EXPECT_EQ(net.flow_value(), 2);
        }
    }
}

// Beside far costs that no flow goes through, the path of least cost is
// taken, and a second call finds no negative cycle. From s to t, a path
// of cost 3 through v and an arc of cost 10; the least path to v, as the
// first potentials are, comes from x, where no flow does: two costs of
// -(2^51 + 1), twenty of 0.5, which the sum of those in the type does not
// see, as they are half a unit of its last place, and two that take it
// back to -1. Added up in the type, v was at -11, the reduced cost of its
// arc to t was -9, which Dijkstra takes as zero, and the flow took the
// arc of cost 10
TEST(FarMagnitudeShortestPaths, SmallCostsAfterFarOnesCountInThePotentials)
{
  constexpr double big = 0x1p51 + 1;
  for (const bool dear_first : {true, false})
    for (const bool reached : {true, false})  // whether s reaches x, through an arc of a penalty cost
      {
        SCOPED_TRACE(testing::Message() << (dear_first ? "the dear arc first" : "the cheap path first") << ", " << reached);
        Net net;
        auto s = net.insert_node(), x = net.insert_node(), y = net.insert_node(), v = net.insert_node(),
          t = net.insert_node(), sink = net.insert_node();
        Net::Arc *dear = nullptr;
        if (dear_first)
          dear = net.insert_arc(s, t, 1.0, 10.0);
        net.insert_arc(s, x, reached ? 1.0 : 0.0, 1e12);
        net.insert_arc(x, y, 1.0, -big);
        auto last = net.insert_node();
        net.insert_arc(y, last, 1.0, -big);
        for (int i = 0; i < 20; ++i)
          {
            auto next = net.insert_node();
            net.insert_arc(last, next, 1.0, 0.5);
            last = next;
          }
        auto w = net.insert_node();
        net.insert_arc(last, w, 1.0, big);
        net.insert_arc(w, v, 1.0, big - 11);
        auto cheap = net.insert_arc(s, v, 1.0, 1.0);
        net.insert_arc(v, t, 1.0, 2.0);
        if (not dear_first)
          dear = net.insert_arc(s, t, 1.0, 10.0);
        net.insert_arc(t, sink, 1.0, 0.0);
        for (int call = 0; call < 2; ++call)
          {
            ASSERT_NO_THROW(successive_shortest_paths(net)) << call;
            EXPECT_EQ(cheap->flow, 1);
            EXPECT_EQ(dear->flow, 0);
          }
      }
}

// Two paths whose costs add up to the same number of the type, 1, and
// not to the same sum: one of 1 and 2^-60 and one of 1 and 0. The second
// one is taken, though Dijkstra reaches their last node through the
// first one before, and the rounded parts of the two distances are the
// same
TEST(FarMagnitudeShortestPaths, TwoPathsWhoseSumsRoundAlikeAreToldApart)
{
  for (const bool cheap_first : {true, false})
    {
      Net net;
      auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), v = net.insert_node(),
        t = net.insert_node();
      Net::Arc *cheap = nullptr;
      if (cheap_first)
        cheap = net.insert_arc(s, b, 1.0, 1.0);
      auto dear = net.insert_arc(s, a, 1.0, 0x1p-60);
      net.insert_arc(a, v, 1.0, 1.0);
      if (not cheap_first)
        cheap = net.insert_arc(s, b, 1.0, 1.0);
      net.insert_arc(b, v, 1.0, 0.0);
      net.insert_arc(v, t, 1.0, 0.0);
      successive_shortest_paths(net);
      EXPECT_EQ(cheap->flow, 1) << cheap_first;
      EXPECT_EQ(dear->flow, 0) << cheap_first;
    }
}

// Dijkstra reaches v by an arc of cost 7, and then finds the path through
// u, of cost 6.75. Both nodes have potentials of some -2^53, from arcs
// that no flow goes through, whose rounded parts are some units away from
// them: added up alone, they tell that the path is the dearer one, by
// less than their rounding
TEST(FarMagnitudeShortestPaths, ACheaperPathIsNotHiddenByTheRoundedPartsOfItsSums)
{
  for (const double far : {0x1p53, 0x1p54})
    for (int of_u = 0; of_u < 12; ++of_u)
      for (int of_v = 0; of_v < 12; ++of_v)
        {
          SCOPED_TRACE(testing::Message() << far << ", " << of_u << ", " << of_v);
          Net net;
          auto s = net.insert_node(), w = net.insert_node(), u = net.insert_node(), v = net.insert_node(),
            t = net.insert_node(), x = net.insert_node();
          net.insert_arc(s, w, 1.0, 0.0);
          net.insert_arc(s, x, 0.0, 0.0);
          auto y = net.insert_node(), z = net.insert_node();  // the far costs, and the small ones, which they do not hold
          net.insert_arc(x, y, 1.0, -far);
          net.insert_arc(y, u, 1.0, -of_u / 4.0);
          net.insert_arc(x, z, 1.0, -far);
          net.insert_arc(z, v, 1.0, -of_v / 4.0);
          auto cheap = net.insert_arc(w, u, 1.0, 1.5);
          net.insert_arc(u, v, 1.0, 5.25);
          auto dear = net.insert_arc(w, v, 1.0, 7.0);
          net.insert_arc(v, t, 1.0, 0.0);
          successive_shortest_paths(net);
          EXPECT_EQ(cheap->flow, 1);
          EXPECT_EQ(dear->flow, 0);
        }
}

// With a cycle of rounding apart, a second call finds no negative cycle
// in the flow of the first one. From u to t, an arc of cost 0 and a path
// of costs -a and a, less some units of its last place. The reduced costs
// were sums in the type of costs with their margins, and the cheaper path
// was left for the arc by more than those margins: the residual arcs had
// a negative cycle, and the second call threw
TEST(FarMagnitudeShortestPaths, BesideACycleOfRoundingASecondCallFindsNoNegativeCycle)
{
  constexpr double epsilon = std::numeric_limits<double>::epsilon();
  for (int i = 1; i <= 250; ++i)
    for (int units = 1; units <= 16; ++units)
      for (const bool direct_first : {false, true})
        {
          SCOPED_TRACE(testing::Message() << i << ", " << units << ", " << direct_first);
          const double a = i / 125.0;
          Net net;
          auto s = net.insert_node(), u = net.insert_node(), v = net.insert_node(), t = net.insert_node();
          net.insert_arc(s, u, 1.0, 0.0);
          if (direct_first)
            net.insert_arc(u, t, 1.0, 0.0);
          net.insert_arc(u, v, 1.0, -a);
          net.insert_arc(v, t, 1.0, a * (1 - units * epsilon));
          if (not direct_first)
            net.insert_arc(u, t, 1.0, 0.0);
          auto x = net.insert_node(), y = net.insert_node(), z = net.insert_node();
          net.insert_arc(u, x, 1.0, 5.0);
          net.insert_arc(z, t, 1.0, 50.0);
          net.insert_arc(x, y, 1.0, 0.3);
          net.insert_arc(y, z, 1.0, -0.2);
          net.insert_arc(z, x, 1.0, -0.1);
          ASSERT_NO_THROW(successive_shortest_paths(net));
          ASSERT_NO_THROW(successive_shortest_paths(net));
          EXPECT_EQ(net.flow_value(), 1);
        }
}

// Beside arcs of far costs, below zero and above it, the flow is of least
// cost. Networks of 8 to 15 nodes without cycles, some of whose arcs cost
// the far number and a few quarters more, or the opposite: their costs
// are exact, and so are they in integers, where the simplex gives the
// least cost
TEST(FarMagnitudeRandom, AmongFarArcsTheShortestPathsGiveTheLeastCost)
{
  using Exact = Cost_Net<long long>;
  std::mt19937_64 rng(2027);
  auto upto = [&rng](const int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
  for (const long long far : {1LL << 30, 1LL << 46, 1LL << 50, 1LL << 52})  // in quarters
    for (int trial = 0; trial < 300; ++trial)
      {
        SCOPED_TRACE(testing::Message() << far << ", network " << trial);
        const int n = 8 + upto(8);
        Net net;
        Exact exact;
        Array<Net::Node *> nodes;
        Array<Exact::Node *> exact_nodes;
        for (int i = 0; i < n; ++i)
          {
            nodes.append(net.insert_node());
            exact_nodes.append(exact.insert_node());
          }
        Array<std::pair<Net::Arc *, Exact::Arc *>> arcs;
        auto insert = [&](const int p, const int q, const long long quarters)
          {
            const int cap = 1 + upto(3);
            arcs.append(std::make_pair(net.insert_arc(nodes(p), nodes(q), cap, static_cast<double>(quarters) / 4),
                                       exact.insert_arc(exact_nodes(p), exact_nodes(q), cap, quarters)));
          };
        for (int i = 1; i < n; ++i)
          insert(i - 1, i, 1 + upto(40));
        for (int i = 0; i < 2 * n; ++i)
          {
            const int p = upto(n - 1), q = p + 1 + upto(n - 1 - p), kind = upto(6);
            const long long few = upto(40);
            insert(p, q, kind == 0 ? -far - few : kind == 1 ? far + few : 1 + few);
          }

        for (int call = 0; call < 2; ++call)
          {
            ASSERT_NO_THROW(successive_shortest_paths(net)) << call;
            max_flow_min_cost_by_network_simplex(exact);
            EXPECT_EQ(net.flow_value(), static_cast<double>(exact.flow_value()));
            long long cost = 0, least = 0;
            arcs.for_each([&cost, &least](const auto & pair)
                            {
                              cost += static_cast<long long>(pair.first->flow) * pair.second->cost;
                              least += pair.second->flow * pair.second->cost;
                            });
            EXPECT_EQ(cost, least) << call;
          }
      }
}

// A negative cycle whose sums go beyond the type is refused as one whose
// sums fit: the first potentials of its nodes went to minus infinity,
// where nothing is below them, and the network was accepted
TEST(FarMagnitudeShortestPaths, ANegativeCycleBeyondTheTypeIsRefused)
{
  for (const double scale : {1.0, 0x1p1023})
    {
      Net net;
      auto s = net.insert_node(), t = net.insert_node(), u = net.insert_node(), v = net.insert_node(),
        w = net.insert_node();
      net.insert_arc(s, t, 1.0, 0.0);
      net.insert_arc(s, v, 0.0, 0.0);
      net.insert_arc(v, u, 1.0, 0.25 * scale);
      net.insert_arc(u, v, 1.0, -1.5 * scale);
      net.insert_arc(u, w, 1.0, 0.0);
      net.insert_arc(w, t, 1.0, 0.0);
      EXPECT_FALSE(has_first_potentials(net)) << scale;
      EXPECT_THROW(successive_shortest_paths(net), std::domain_error) << scale;
    }
}

// A path whose costs add up beyond the type has no potential, and below
// minus infinity nothing is: a negative cycle after it was not seen, and
// the network was accepted. The successive shortest paths refuse it, as
// they do with an integer flow whose sums do not fit. The source does
// not reach the path: its first arc has no capacity
TEST(FarMagnitudeShortestPaths, APathOfCostsBeyondTheTypeIsRefused)
{
  constexpr double largest = std::numeric_limits<double>::max();
  Net net;
  auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), c = net.insert_node(),
    d = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, t, 1.0, 0.0);
  net.insert_arc(s, a, 0.0, 0.0);
  net.insert_arc(a, b, 1.0, -0.75 * largest);
  net.insert_arc(b, c, 1.0, -0.75 * largest);
  net.insert_arc(c, d, 1.0, 1.0);
  net.insert_arc(d, c, 1.0, -2.0);
  net.insert_arc(c, t, 0.0, 0.0);
  EXPECT_THROW(successive_shortest_paths(net), std::overflow_error);

  // one that goes through every node is not taken for a cycle
  Net chain;
  s = chain.insert_node(), a = chain.insert_node(), t = chain.insert_node();
  chain.insert_arc(s, a, 1.0, -0.75 * largest);
  chain.insert_arc(a, t, 1.0, -0.75 * largest);
  EXPECT_THROW(successive_shortest_paths(chain), std::overflow_error);

  // and one that fits is not refused
  Net fits;
  s = fits.insert_node(), a = fits.insert_node(), b = fits.insert_node(), c = fits.insert_node(),
    t = fits.insert_node();
  fits.insert_arc(s, t, 1.0, 0.0);
  fits.insert_arc(s, a, 1.0, 0.0);
  fits.insert_arc(a, b, 1.0, -0.5 * largest);
  fits.insert_arc(b, c, 1.0, -0.25 * largest);
  fits.insert_arc(c, t, 1.0, 0.0);
  ASSERT_NO_THROW(successive_shortest_paths(fits));
  EXPECT_EQ(fits.flow_value(), 2);
  EXPECT_EQ(fits.flow_cost(), -0.75 * largest);
}
