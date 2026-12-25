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
 * @file net_preflow_capacity_test.cc
 * @brief The preflow algorithms on networks whose capacities add up beyond
 *        the type of the flow, or are beside its limits.
 *
 * The first push fills the arcs out of the source, so that the excess of a
 * node may go far beyond the type of the flow though the maximum flow is
 * small. Each algorithm runs on every small network with capacities beside
 * the limits of each integer type, on named networks and on random ones,
 * against the least cut, enumerated and added up exactly (see
 * wide_sum.H); and with a floating flow, on every small network with huge
 * arcs and on named ones in every order of their arcs.
 */

#include <gtest/gtest.h>

#include "wide_sum.H"

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>

#include <tpl_dynDlist.H>
#include <tpl_dynSetTree.H>
#include <tpl_maxflow.H>
#include <tpl_net.H>
#include <tpl_netcost.H>

using namespace Aleph;
using wide_sum::Wide_Sum;
using wide_sum::Zero_Sum;

// A build with the address or thread sanitizer runs the smaller domains
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#  define ALEPH_PREFLOW_TEST_LIGHT 1
#elif defined(__has_feature)
#  if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#    define ALEPH_PREFLOW_TEST_LIGHT 1
#  endif
#endif
#if !defined(ALEPH_PREFLOW_TEST_LIGHT) && !defined(NDEBUG)
#  define ALEPH_PREFLOW_TEST_LIGHT 1
#endif
#ifndef ALEPH_PREFLOW_TEST_LIGHT
#  define ALEPH_PREFLOW_TEST_LIGHT 0
#endif

namespace
{
  constexpr bool Light = ALEPH_PREFLOW_TEST_LIGHT;

  template <class F>
  using Net_Of = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, F>>;

  template <class F>
  constexpr F Top = std::numeric_limits<F>::max();

  constexpr int Num_Algorithms = 4;
  const char *const Names[Num_Algorithms] = {"fifo", "heap", "random", "hlpp"};

  template <class Net>
  typename Net::Flow_Type solve(Net &net, int algorithm)
  {
    switch (algorithm)
      {
      case 0:
        return fifo_preflow_maximum_flow(net);
      case 1:
        return heap_preflow_maximum_flow(net);
      case 2:
        return random_preflow_maximum_flow(net, 7);
      default:
        return hlpp_maximum_flow(net);
      }
  }

  /// An arc from the node u to the node v
  template <class F>
  struct Link
  {
    int u, v;
    F cap;
    F flow = 0;
  };

  /// A network of the nodes 0, its source, to n - 1, its sink
  template <class F>
  struct Spec
  {
    int n = 0;
    Array<Link<F>> links;

    /// Whether 0 is the only source and n - 1 the only sink. A loop
    /// enters and leaves its node
    [[nodiscard]] bool single() const
    {
      for (int p = 0; p < n; ++p)
        {
          bool in = false, out = false;
          for (size_t i = 0; i < links.size(); ++i)
            {
              in = in or links(i).v == p;
              out = out or links(i).u == p;
            }
          if (in != (p != 0) or out != (p != n - 1))
            return false;
        }
      return true;
    }
  };

  template <class F>
  std::string text(const Spec<F> &spec)
  {
    std::ostringstream os;
    os.precision(17);
    os << spec.n << " nodes;";
    for (size_t i = 0; i < spec.links.size(); ++i)
      {
        const auto &l = spec.links(i);
        os << " " << l.u << ">" << l.v << ":" << +l.cap;
        if (l.flow != 0)
          os << " (flow " << +l.flow << ")";
      }
    return os.str();
  }

  /// The network of spec, with its arcs in that order or in the reverse one
  template <class F>
  struct Built
  {
    Net_Of<F> net;
    Array<typename Net_Of<F>::Node *> nodes;
    Array<typename Net_Of<F>::Arc *> arcs;  // as the links

    explicit Built(const Spec<F> &spec, bool reversed = false)
    {
      for (int i = 0; i < spec.n; ++i)
        nodes.append(net.insert_node());
      const size_t k = spec.links.size();
      for (size_t i = 0; i < k; ++i)
        arcs.append(nullptr);
      for (size_t j = 0; j < k; ++j)
        {
          const size_t i = reversed ? k - 1 - j : j;
          const auto &l = spec.links(i);
          arcs(i) = net.insert_arc(nodes(l.u), nodes(l.v), l.cap, l.flow);
        }
    }
  };

  /// Calls visit(in_cut) for each set of nodes with the source and without
  /// the sink, where in_cut(i) tells whether the i-th link crosses it
  template <class F, class Visit>
  void each_cut(const Spec<F> &spec, Visit visit)
  {
    for (int mask = 0; mask < (1 << (spec.n - 2)); ++mask)
      {
        const auto near = [&](int p)
          {
            return p == 0 or (p != spec.n - 1 and ((mask >> (p - 1)) & 1) != 0);
          };
        visit([&](size_t i)
          {
            return near(spec.links(i).u) and not near(spec.links(i).v);
          });
      }
  }

  /// The least cut of spec: its maximum flow
  template <class F>
  Wide_Sum least_cut(const Spec<F> &spec)
  {
    Wide_Sum best;
    bool first = true;
    each_cut(spec, [&](auto in_cut)
      {
        Wide_Sum sum;
        for (size_t i = 0; i < spec.links.size(); ++i)
          if (in_cut(i))
            sum.add(spec.links(i).cap);
        if (first or sum < best)
          best = sum;
        first = false;
      });
    return best;
  }

  /// What is wrong with the flow of an algorithm on the integer network of
  /// spec, whose maximum flow is cut: nothing if it is empty
  template <class F>
  std::string wrong(const Spec<F> &spec, int algorithm, bool reversed, const Wide_Sum &cut)
  {
    Built<F> b(spec, reversed);
    const bool fits = cut <= Wide_Sum(Top<F>);
    bool threw = false;
    F value{0};
    try
      {
        value = solve(b.net, algorithm);
      }
    catch (const std::overflow_error &)
      {
        threw = true;
      }
    if (threw == fits)
      return threw ? "it threw overflow_error" : "it did not throw overflow_error";
    if (fits and Wide_Sum(value) != cut)
      return "its value is " + std::to_string(value);

    // The flow of the arcs, which is maximum also if its value does not fit
    Array<Wide_Sum> excess;
    for (int p = 0; p < spec.n; ++p)
      excess.append(Wide_Sum{});
    for (size_t i = 0; i < b.arcs.size(); ++i)
      {
        const F flow = b.arcs(i)->flow;
        if (b.arcs(i)->cap != spec.links(i).cap or flow < F{0} or flow > b.arcs(i)->cap)
          return "arc " + std::to_string(i) + " is beyond its capacity";
        excess(spec.links(i).v).add(flow);
        excess(spec.links(i).u).take(flow);
      }
    for (int p = 1; p < spec.n - 1; ++p)
      if (not excess(p).is_zero())
        return "node " + std::to_string(p) + " does not keep its flow";
    if (excess(spec.n - 1) != cut)
      return "the flow into the sink is not maximum";
    if (fits and not b.net.check_network())
      return "check_network() rejects it";
    return "";
  }

  /// Every algorithm on spec, in both orders of its arcs
  template <class F>
  void expect_maximum(const Spec<F> &spec)
  {
    ASSERT_TRUE(spec.single()) << text(spec);
    const Wide_Sum cut = least_cut(spec);
    for (const bool reversed : {false, true})
      for (int a = 0; a < Num_Algorithms; ++a)
        ASSERT_EQ(wrong(spec, a, reversed, cut), "")
          << Names[a] << (reversed ? ", reversed: " : ": ") << text(spec) << "; the least cut is " << cut;
  }

  /// Calls visit(spec) for every network of 2 to 4 nodes and up to
  /// max_arcs arcs, without loops, whose capacities are among caps
  template <class F, class Visit>
  void each_network(int max_arcs, const Array<F> &caps, Visit visit)
  {
    for (int n = 2; n <= 4; ++n)
      {
        Array<Link<F>> pairs;
        for (int u = 0; u < n - 1; ++u)
          for (int v = 1; v < n; ++v)
            if (u != v)
              pairs.append(Link<F>{u, v, F{0}});
        for (int k = 1; k <= max_arcs; ++k)
          {
            // The multisets of k pairs, as nondecreasing sequences
            Array<size_t> pick;
            for (int i = 0; i < k; ++i)
              pick.append(0);
            for (bool more = true; more;)
              {
                Spec<F> spec;
                spec.n = n;
                for (int i = 0; i < k; ++i)
                  spec.links.append(pairs(pick(i)));
                if (spec.single())
                  {
                    size_t codes = 1;
                    for (int i = 0; i < k; ++i)
                      codes *= caps.size();
                    for (size_t code = 0; code < codes; ++code)
                      {
                        size_t rest = code;
                        for (int i = 0; i < k; ++i, rest /= caps.size())
                          spec.links(i).cap = caps(rest % caps.size());
                        visit(spec);
                        if (::testing::Test::HasFatalFailure())
                          return;
                      }
                  }
                int j = k - 1;
                while (j >= 0 and pick(j) == pairs.size() - 1)
                  --j;
                more = j >= 0;
                if (more)
                  {
                    const size_t next = pick(j) + 1;
                    for (int i = j; i < k; ++i)
                      pick(i) = next;
                  }
              }
          }
      }
  }

  template <class F>
  struct IntegerPreflowTest : public ::testing::Test
  {
  };
  using Integer_Types = ::testing::Types<signed char, unsigned char, short, unsigned short, int, unsigned, long,
                                         unsigned long, long long, unsigned long long>;
  TYPED_TEST_SUITE(IntegerPreflowTest, Integer_Types);
}  // namespace

// ---------------------------------------------------------------------
// Integer flows

// Two arcs without a bound into a node that sends 1: the excess of the
// node, 2 * max(), was -2
TYPED_TEST(IntegerPreflowTest, ArcsWithoutABoundIntoOneNode)
{
  using F = TypeParam;
  const F top = Top<F>;
  for (int arcs = 2; arcs <= 5; ++arcs)
    {
      Spec<F> spec{3, {{1, 2, 1}}};
      for (int i = 0; i < arcs; ++i)
        spec.links.append(Link<F>{0, 1, top});
      ASSERT_NO_FATAL_FAILURE(expect_maximum(spec));
    }
}

// Every network of up to 4 nodes and 4 arcs, 5 in Release, with capacities
// beside the limits of the type, in two orders of its arcs. The networks go
// through the three ways of HLPP: what the source gives fits in the type; it
// does with each arc bounded by what enters the sink; and it does not
TYPED_TEST(IntegerPreflowTest, EverySmallNetworkBesideTheLimits)
{
  using F = TypeParam;
  const F top = Top<F>;
  size_t beyond = 0, fits = 0, bounded = 0, wide = 0;
  const auto visit = [&](const Spec<F> &spec)
    {
      expect_maximum(spec);
      const Built<F> b(spec);
      ++(least_cut(spec) > Wide_Sum(top) ? beyond : fits);
      if (net_detail::first_push_sum(b.net, top).above(top))
        ++(net_detail::first_push_sum(b.net, net_detail::sink_capacity(b.net)).above(top) ? wide : bounded);
    };
  each_network<F>(Light ? 3 : 4, {1, 2, static_cast<F>(top / 2 + 1), static_cast<F>(top - 1), top}, visit);
  if constexpr (std::is_same_v<F, int> or std::is_same_v<F, unsigned long long>)
    each_network<F>(Light ? 4 : 5, {1, static_cast<F>(top / 2 + 1), top}, visit);
  EXPECT_GT(beyond, 0u);
  EXPECT_GT(fits, 0u);
  EXPECT_GT(bounded, 0u);
  EXPECT_GT(wide, 0u);
}

// The networks that broke other ways of keeping the excess: with a flow
// already there, circulations, loops and arcs of capacity 0
TYPED_TEST(IntegerPreflowTest, NamedNetworks)
{
  using F = TypeParam;
  const F M = Top<F>, half = static_cast<F>(M / 2), over = static_cast<F>(M / 2 + 1), less = static_cast<F>(M - 1),
          part = static_cast<F>(M / 4), part1 = static_cast<F>(M / 4 + 1);
  const Array<Spec<F>> specs = {
    // the excess comes together away from the source
    {5, {{0, 1, M}, {0, 2, M}, {1, 3, M}, {2, 3, M}, {3, 4, M}}},
    {8, {{0, 1, M}, {0, 2, M}, {0, 3, M}, {0, 4, M}, {0, 5, M}, {1, 6, M}, {2, 6, M}, {3, 6, M}, {4, 6, M},
         {5, 6, M}, {6, 7, 3}}},
    {5, {{0, 1, M}, {0, 2, M}, {1, 3, 1}, {2, 3, 1}, {3, 4, M}, {3, 4, M}}},
    // a cycle that the algorithm fills
    {5, {{3, 1, M}, {2, 3, M}, {1, 2, M}, {0, 1, M}, {0, 1, M}, {1, 4, 1}}},
    // a maximum flow of max(), and of one more
    {5, {{0, 1, M}, {0, 2, M}, {1, 3, M}, {2, 3, 0}, {3, 4, M}, {3, 4, M}}},
    {5, {{0, 1, M}, {0, 2, M}, {1, 3, M}, {2, 3, 1}, {3, 4, M}, {3, 4, M}}},
    {4, {{0, 1, M}, {0, 2, 1}, {1, 3, M}, {2, 3, 1}}},
    {4, {{0, 1, half}, {0, 2, over}, {1, 3, M}, {2, 3, M}}},
    {4, {{0, 1, over}, {0, 2, over}, {1, 3, M}, {2, 3, M}}},
    // bounded, two arcs give max() + 1; and max()
    {4, {{0, 1, M}, {0, 2, M}, {1, 3, over}, {2, 3, 0}}},
    {4, {{0, 1, M}, {0, 2, half}, {1, 3, over}, {2, 3, 0}}},
    // arcs of capacity 0
    {3, {{0, 1, 0}, {0, 1, M}, {0, 1, M}, {1, 2, 0}}},
    {3, {{0, 1, 0}, {1, 2, M}, {0, 2, 0}}},
    // a flow already there: below the bound, equal to it and beside max()
    {3, {{0, 1, M, 5}, {0, 1, M}, {1, 2, 5, 5}}},
    {4, {{0, 1, M, M}, {1, 3, M, M}, {0, 2, M}, {2, 3, 1}}},
    {4, {{0, 1, M, less}, {1, 3, M, less}, {0, 2, M}, {2, 3, 0}}},
    {4, {{0, 1, M, 3}, {0, 1, M}, {1, 2, M, 3}, {2, 3, 9, 3}}},
    // a circulation already there, and a loop
    {4, {{1, 2, M, M}, {2, 1, M, M}, {0, 1, M}, {1, 3, 1}}},
    {4, {{0, 1, M}, {0, 1, M}, {1, 2, M, M}, {2, 1, M, M}, {1, 3, 2}}},
    {3, {{0, 1, M}, {0, 1, M}, {1, 1, M, M}, {1, 2, 2}}},
    {3, {{0, 1, M}, {0, 1, M}, {1, 1, M}, {1, 2, 2}}},
    {5, {{3, 2, M, M}, {3, 4, 2}, {1, 3, M, M}, {0, 1, M}, {2, 1, M, M}, {0, 1, over}}},
    {5, {{0, 3, 1}, {1, 2, M, M}, {2, 3, M, M}, {2, 4, less}, {0, 4, 1}, {0, 1, less}, {3, 1, M, M}}},
    {6, {{1, 3, 1, 1}, {0, 2, 2}, {1, 2, 2}, {0, 4, M}, {4, 3, over, part}, {2, 5, half}, {4, 1, 1, 1},
         {3, 4, less, part1}}},
  };
  for (size_t i = 0; i < specs.size(); ++i)
    ASSERT_NO_FATAL_FAILURE(expect_maximum(specs(i))) << "network " << i;
}

// Random networks of 3 to 7 nodes with cycles, parallel arcs and arcs of
// every size. Half of them start from a flow: the maximum one with other
// capacities below theirs, and a circulation of a pair of opposite arcs
TYPED_TEST(IntegerPreflowTest, RandomNetworks)
{
  using F = TypeParam;
  const F top = Top<F>;
  const Array<F> caps = {0, 1, 2, 3, 7, static_cast<F>(top / 2), static_cast<F>(top / 2 + 1), static_cast<F>(top - 1),
                         top, top, top};
  size_t runs = 0, with_flow = 0;
  for (unsigned seed = 0; seed < (Light ? 400u : 4000u); ++seed)
    {
      std::mt19937 random(seed);
      const auto below = [&random](size_t n)
        {
          return size_t(random()) % n;
        };
      Spec<F> spec;
      spec.n = 3 + int(below(5));
      const auto add = [&](int u, int v)
        {
          spec.links.append(Link<F>{u, v, caps(below(caps.size()))});
        };
      for (int p = 0; p < spec.n - 1; ++p)  // a path through every node
        add(p, p + 1);
      for (size_t extra = below(size_t(spec.n) + 3); extra > 0; --extra)
        if (const int u = int(below(size_t(spec.n) - 1)), v = 1 + int(below(size_t(spec.n) - 1));
            u != v or below(4) == 0)
          add(u, v);
      if (not spec.single())
        continue;

      if (seed % 2 == 1)
        {
          using Big = unsigned long long;
          Spec<Big> lower;
          lower.n = spec.n;
          for (size_t i = 0; i < spec.links.size(); ++i)
            {
              const auto &l = spec.links(i);
              lower.links.append(Link<Big>{l.u, l.v, Big(l.cap) / (spec.links.size() + 1)});
            }
          Built<Big> b(lower);
          edmonds_karp_maximum_flow(b.net);
          for (size_t i = 0; i < spec.links.size(); ++i)
            spec.links(i).flow = static_cast<F>(b.arcs(i)->flow);
          for (size_t i = 0; i < spec.links.size(); ++i)
            for (size_t j = 0; j < i; ++j)
              if (auto &x = spec.links(i), &y = spec.links(j); x.u == y.v and x.v == y.u and x.u != 0)
                {
                  const F more = std::min(static_cast<F>(x.cap - x.flow), static_cast<F>(y.cap - y.flow));
                  x.flow = static_cast<F>(x.flow + more);
                  y.flow = static_cast<F>(y.flow + more);
                }
          ++with_flow;
        }
      ASSERT_NO_FATAL_FAILURE(expect_maximum(spec)) << "seed " << seed;
      ++runs;
    }
  EXPECT_GT(runs, 100u);
  EXPECT_GT(with_flow, 50u);
}

// The value that does not fit comes out of the functors, and HLPP returns
// the cookies of the nodes before it throws
TEST(PreflowOverflow, ItThrowsAndKeepsTheMaximumFlow)
{
  using Net = Net_Of<int>;
  const int top = Top<int>;
  const Spec<int> spec{4, {{0, 1, top}, {1, 3, top}, {0, 2, top}, {2, 3, 5}}};
  const auto run = [&](auto algorithm)
    {
      Built<int> b(spec);
      int marks[4];
      for (int i = 0; i < 4; ++i)
        NODE_COOKIE(b.nodes(i)) = &marks[i];
      EXPECT_THROW(algorithm(b.net), std::overflow_error);
      EXPECT_EQ(b.arcs(0)->flow, top);
      EXPECT_EQ(b.arcs(1)->flow, top);
      EXPECT_EQ(b.arcs(2)->flow, 5);
      EXPECT_EQ(b.arcs(3)->flow, 5);
      EXPECT_TRUE(b.net.check_network());
      if constexpr (std::is_same_v<decltype(algorithm), HLPP_Maximum_Flow<Net>>)
        {
          for (int i = 0; i < 4; ++i)
            EXPECT_EQ(NODE_COOKIE(b.nodes(i)), &marks[i]) << i;
        }
    };
  run(Fifo_Preflow_Maximum_Flow<Net>());
  run(Heap_Preflow_Maximum_Flow<Net>());
  run(Random_Preflow_Maximum_Flow<Net>());
  run(HLPP_Maximum_Flow<Net>());
}

// The cut of a flow that does not fit: min_cut() lets the exception out, and
// adds nothing to what it was given
TEST(PreflowOverflow, ItComesOutOfTheMinimumCut)
{
  using Net = Net_Of<int>;
  const int top = Top<int>;
  Built<int> b(Spec<int>{4, {{0, 1, top}, {1, 3, top}, {0, 2, top}, {2, 3, 1}}});
  DynSetTree<Net::Node *> near, far;
  DynList<Net::Arc *> cut, back;
  EXPECT_THROW((min_cut<Net, HLPP_Maximum_Flow>(b.net, near, far, cut, back)), std::overflow_error);
  EXPECT_THROW((Min_Cut<Net>()(b.net, near, far, cut, back)), std::overflow_error);
  EXPECT_TRUE(near.is_empty() and far.is_empty() and cut.is_empty() and back.is_empty());

  // One unit less, and it fits
  b.arcs(1)->cap = top - 1;
  b.net.reset();
  EXPECT_EQ((min_cut<Net, HLPP_Maximum_Flow>(b.net, near, far, cut, back)), top);
  EXPECT_EQ(cut.size(), 2u);
}

// And out of the cheapest maximum flows
TEST(PreflowOverflow, ItComesOutOfTheMinimumCosts)
{
  using Net = Net_Cost_Graph<Net_Cost_Node<Empty_Class>, Net_Cost_Arc<Empty_Class, long long>>;
  const long long top = Top<long long>;
  const auto run = [&](auto algorithm)
    {
      Net net;
      auto s = net.insert_node(), a = net.insert_node(), t = net.insert_node();
      auto sa = net.insert_arc(s, a, top, 1), at = net.insert_arc(a, t, top, 1), st = net.insert_arc(s, t, 7, 1);
      EXPECT_THROW(algorithm(net), std::overflow_error);
      EXPECT_EQ(sa->flow, top);
      EXPECT_EQ(at->flow, top);
      EXPECT_EQ(st->flow, 7);
    };
  run([](Net &net)
    {
      max_flow_min_cost_by_cycle_canceling<Net, Fifo_Preflow_Maximum_Flow>(net);
    });
  run([](Net &net)
    {
      max_flow_min_cost_by_network_simplex<Net, HLPP_Maximum_Flow>(net);
    });
}

namespace
{
  /// A numeric type of the user, without std::numeric_limits, that adds only with +=
  struct Amount
  {
    long long units = 0;

    Amount() = default;

    Amount(long long n) : units(n)
    {
      // empty
    }

    Amount operator - (const Amount &x) const { return units - x.units; }

    Amount & operator += (const Amount &x)
    {
      units += x.units;
      return *this;
    }

    Amount & operator -= (const Amount &x)
    {
      units -= x.units;
      return *this;
    }

    auto operator <=> (const Amount &) const = default;
  };
}  // namespace

// A type of flow of the user keeps its own arithmetic. The generic preflows
// check their flow in Debug with std::abs(), which it has not
TEST(PreflowOfAUserType, ItKeepsItsArithmetic)
{
  static_assert(not net_detail::exact_excess<Amount>);
  const auto run = [](auto algorithm)
    {
      Net_Of<Amount> net;
      auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, a, 5);
      net.insert_arc(s, b, 4);
      net.insert_arc(a, t, 3);
      net.insert_arc(b, t, 6);
      net.insert_arc(a, b, 1);
      EXPECT_EQ(algorithm(net).units, 8);
    };
#ifdef NDEBUG
  run(Fifo_Preflow_Maximum_Flow<Net_Of<Amount>>());
  run(Heap_Preflow_Maximum_Flow<Net_Of<Amount>>());
  run(Random_Preflow_Maximum_Flow<Net_Of<Amount>>());
#endif
  run(HLPP_Maximum_Flow<Net_Of<Amount>>());
}

namespace
{
  /// An arc with what FlowNetwork asks for, a capacity and a flow, and
  /// without the check of Net_Arc
  struct Bare_Arc : Net_Arc<Empty_Class, int>
  {
    using Net_Arc<Empty_Class, int>::Net_Arc;
    bool check_arc() const = delete;
  };
}  // namespace

// HLPP asks an arc only for its capacity and its flow
TEST(PreflowOfAUserType, HlppTakesAnArcWithoutACheck)
{
  using Net = Net_Graph<Net_Node<Empty_Class>, Bare_Arc>;
  static_assert(FlowNetwork<Net>);
  Net net;
  auto s = net.insert_node(), a = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, a, 5);
  net.insert_arc(a, t, 3);
  EXPECT_EQ(hlpp_maximum_flow(net), 3);
}

// ---------------------------------------------------------------------
// Floating flows

namespace
{
  const double Huge = Top<double>;                 // that of an arc without a bound
  const double Inf = std::numeric_limits<double>::infinity();
  const double Limit = std::sqrt(Top<double>);  // above it, an arc of the source is huge

  /// Whether a path with slack is left from the source to the sink
  bool slack_left(const Spec<double> &spec, const Built<double> &b)
  {
    Array<bool> reached;
    for (int p = 0; p < spec.n; ++p)
      reached.append(p == 0);
    for (int round = 0; round < spec.n; ++round)
      for (size_t i = 0; i < b.arcs.size(); ++i)
        {
          const int u = spec.links(i).u, v = spec.links(i).v;
          if (reached(u) and b.arcs(i)->flow < b.arcs(i)->cap)
            reached(v) = true;
          if (reached(v) and b.arcs(i)->flow > 0)
            reached(u) = true;
        }
    return reached(spec.n - 1);
  }

  /// What is wrong with the flow of an algorithm on a floating network whose
  /// maximum flow is best; exact, if every node must keep its flow exactly
  std::string wrong(const Spec<double> &spec, int algorithm, bool reversed, double best, bool exact)
  {
    Built<double> b(spec, reversed);
    const double value = solve(b.net, algorithm);
    if (value != best)
      return "its value is " + std::to_string(value);
    if (not b.net.check_network())
      return "check_network() rejects it";
    for (int p = 1; exact and p < spec.n - 1; ++p)
      {
        Zero_Sum excess;
        for (size_t i = 0; i < b.arcs.size(); ++i)
          {
            if (spec.links(i).v == p)
              excess.add(b.arcs(i)->flow);
            if (spec.links(i).u == p)
              excess.add(-b.arcs(i)->flow);
          }
        if (not excess.is_zero())
          return "node " + std::to_string(p) + " does not keep its flow";
      }
    if (exact and slack_left(spec, b))
      return "a path with slack is left";
    return "";
  }

  /// Every algorithm on spec, in every order of its arcs, or in 150 of them
  /// if they are more than 6
  void expect_maximum_in_every_order(const Spec<double> &spec, double best, bool exact = true)
  {
    ASSERT_TRUE(spec.single()) << text(spec);
    const size_t k = spec.links.size();
    Array<int> order;
    for (size_t i = 0; i < k; ++i)
      order.append(int(i));
    std::mt19937 random(20261224);
    size_t orders = 0;
    for (bool more = true; more; ++orders)
      {
        Spec<double> in_order;
        in_order.n = spec.n;
        for (size_t i = 0; i < k; ++i)
          in_order.links.append(spec.links(size_t(order(i))));
        for (int a = 0; a < Num_Algorithms; ++a)
          ASSERT_EQ(wrong(in_order, a, false, best, exact), "") << Names[a] << ": " << text(in_order);
        if (k <= 6)
          more = std::next_permutation(&order(0), &order(0) + k);
        else
          {
            std::shuffle(&order(0), &order(0) + k, random);
            more = orders < 149;
          }
      }
  }
}  // namespace

// Every network of up to 4 nodes and 4 arcs, 5 in Release, with capacities
// of 0.75, 1.5 and a huge one, also into the sink, whose least cut has no
// huge arc
TEST(HugePreflow, EverySmallNetwork)
{
  for (const double huge : {Huge, 1e300, std::nextafter(Limit, Inf)})
    {
      size_t runs = 0;
      each_network<double>(Light ? 4 : 5, {0.75, 1.5, huge}, [&](const Spec<double> &spec)
        {
          double best = Inf;
          each_cut(spec, [&](auto in_cut)
            {
              double sum = 0;
              for (size_t i = 0; i < spec.links.size(); ++i)
                if (in_cut(i))
                  sum += spec.links(i).cap;
              best = std::min(best, sum);
            });
          if (best > 1e9)
            return;
          ++runs;
          for (const bool reversed : {false, true})
            for (int a = 0; a < Num_Algorithms; ++a)
              ASSERT_EQ(wrong(spec, a, reversed, best, true), "")
                << Names[a] << (reversed ? ", reversed: " : ": ") << text(spec);
        });
      EXPECT_GT(runs, 1000u) << huge;
    }
}

// The named networks, in every order of their arcs
TEST(HugePreflow, NamedNetworksInEveryOrder)
{
  const double p53 = std::ldexp(1.0, 53);
  const auto check = [](const Spec<double> &spec, double best, bool exact = true)
    {
      ASSERT_NO_FATAL_FAILURE(expect_maximum_in_every_order(spec, best, exact));
    };
  // the network of the record of the defect
  check({3, {{0, 1, Huge}, {0, 1, Huge}, {1, 2, 1}}}, 1);
  // a cycle of huge arcs, with two of them out of the source, and with one
  check({4, {{0, 1, Huge}, {0, 2, Huge}, {2, 1, Huge}, {1, 2, Huge}, {1, 3, 0.75}, {2, 3, 1.5}}}, 2.25);
  check({4, {{0, 1, Huge}, {0, 2, 3}, {1, 2, Huge}, {2, 1, Huge}, {1, 3, 5}, {2, 3, 7}}}, 12);
  check({5, {{0, 1, 1e300}, {0, 2, 1e300}, {1, 3, 1e300}, {2, 3, 1e300}, {3, 1, 1e300}, {3, 4, 3}, {1, 4, 0.5}}},
        3.5);
  // a maximum flow of a quarter of DBL_MAX, which was already there
  check({4, {{0, 1, Huge, Huge / 4}, {0, 2, Huge}, {1, 3, Huge / 4, Huge / 4}, {1, 2, 0}, {2, 1, Huge}}}, Huge / 4);
  // small flows beside large ones: with the bound itself, and not twice it,
  // the small ones did not reach the sink
  check({6, {{0, 1, Huge}, {0, 2, Huge}, {2, 5, 0}, {1, 5, p53}, {1, 3, 1}, {1, 4, 1}, {3, 5, 1}, {4, 5, 1}}},
        p53 + 2);
  check({7, {{0, 1, Huge}, {0, 2, Huge}, {2, 6, 0}, {1, 3, 1e300}, {3, 6, p53}, {3, 4, 1}, {3, 5, 1}, {4, 6, 1},
             {5, 6, 1}}},
        p53 + 2);
  // an ordinary arc of 2^53 beside the huge one, into a node with a cycle:
  // filled, the flow out of the source came out 2
  check({4, {{0, 1, p53}, {1, 3, 1}, {0, 1, 1e300}, {2, 1, p53}, {1, 2, p53 - 1}}}, 1);
  // an infinite arc that leads nowhere beside an ordinary one
  check({4, {{0, 1, Inf}, {1, 3, 0}, {0, 2, 1e16}, {2, 3, 1e15}, {2, 3, 0.05}}}, 1e15 + 0.05, false);
  // an arc that takes all of its capacity
  check({4, {{0, 1, Huge}, {1, 3, Huge}, {0, 2, 2.5}, {2, 3, 2.5}}}, Huge, false);
}

// A huge arc into the sink, which bounds nothing: the cut is that of the
// nodes that the huge arcs reach
TEST(HugePreflow, AHugeArcIntoTheSink)
{
  ASSERT_NO_FATAL_FAILURE(
    expect_maximum_in_every_order({4, {{0, 1, Huge}, {0, 1, Huge}, {1, 2, 0.75}, {2, 3, Huge}}}, 0.75));
  ASSERT_NO_FATAL_FAILURE(expect_maximum_in_every_order(
    {5, {{0, 1, Huge}, {0, 2, 1e300}, {1, 2, Huge}, {2, 3, 1.5}, {1, 3, 3}, {3, 4, Huge}}}, 4.5));
}

// The minimum cut of a small flow beside a large one: the sink stayed on
// the side of the source with the bound itself
TEST(HugePreflow, TheMinimumCut)
{
  const double p53 = std::ldexp(1.0, 53);
  const Spec<double> spec{
    6, {{0, 1, Huge}, {0, 2, Huge}, {2, 5, 0}, {1, 5, p53}, {1, 3, 1}, {1, 4, 1}, {3, 5, 1}, {4, 5, 1}}};
  const auto run = [&](auto cut_of)
    {
      Built<double> b(spec);
      DynSetTree<Net_Of<double>::Node *> near, far;
      DynList<Net_Of<double>::Arc *> cut, back;
      EXPECT_EQ(cut_of(b.net, near, far, cut, back), p53 + 2);
      EXPECT_TRUE(far.contains(b.nodes(5)));
      double sum = 0;
      for (auto it = cut.get_it(); it.has_curr(); it.next_ne())
        sum += it.get_curr()->cap;
      EXPECT_EQ(sum, p53 + 2);
    };
  run(Min_Cut<Net_Of<double>, Fifo_Preflow_Maximum_Flow>());
  run(Min_Cut<Net_Of<double>>());
  run(Min_Cut<Net_Of<double>, HLPP_Maximum_Flow>());
}

// What the first push leaves in each class of arc
TEST(FirstPush, EachClassOfArc)
{
  Built<double> b(Spec<double>{4, {{0, 1, Limit}, {0, 1, std::nextafter(Limit, Inf)}, {0, 1, Huge}, {0, 1, Inf},
                                   {0, 1, 1e160, 1e159}, {0, 1, Inf, 50}, {1, 3, 4}, {1, 2, 1}, {2, 3, 6}}});
  net_detail::First_Push<Net_Of<double>> first_push(b.net);
  EXPECT_EQ(first_push.top, Limit);
  EXPECT_EQ(first_push(b.arcs(0)), 20);     // not above the limit, but beside one that is
  EXPECT_EQ(first_push(b.arcs(1)), 20);     // twice what enters the sink
  EXPECT_EQ(first_push(b.arcs(2)), 20);
  EXPECT_EQ(first_push(b.arcs(3)), 10);     // what enters the sink
  EXPECT_EQ(first_push(b.arcs(4)), 1e159);  // never less than its flow
  EXPECT_EQ(first_push(b.arcs(5)), 50);
}

// An arc of an ordinary capacity is filled, but for one beside a huge one,
// wherever that one is; an infinite one is not one of them
TEST(FirstPush, AnOrdinaryArcBesideEachClassOfArc)
{
  for (const auto &[other, want] : {std::pair<double, double>{7, 1000}, {Limit, 1000}, {Inf, 1000},
                                    {std::nextafter(Limit, Inf), 20}, {Huge, 20}})
    for (const bool first : {false, true})
      {
        Built<double> b(Spec<double>{4, {{0, 1, first ? other : 1000}, {0, 2, first ? 1000 : other},
                                         {1, 3, 4}, {2, 3, 6}, {0, 1, 3}}});
        net_detail::First_Push<Net_Of<double>> first_push(b.net);
        EXPECT_EQ(first_push(b.arcs(first ? 1 : 0)), want) << other << ", first " << first;
        EXPECT_EQ(first_push(b.arcs(4)), 3) << other << ", below twice the bound";
      }
}

// The cut of the huge arcs when one of them enters the sink
TEST(FirstPush, TheCutOfTheHugeArcs)
{
  using Push = net_detail::First_Push<Net_Of<double>>;
  // 0 => 1 -> 2 => 3, where => is huge: the ordinary arcs add up to 5
  Built<double> b(Spec<double>{4, {{0, 1, Huge}, {0, 1, Inf}, {1, 2, 2}, {1, 3, 3}, {2, 3, Huge}}});
  EXPECT_EQ(Push(b.net)(b.arcs(0)), 10);
  EXPECT_EQ(Push(b.net)(b.arcs(1)), Huge);  // an infinite one, as before
  b.arcs(4)->cap = Inf;                     // the finite capacities, a bound of about DBL_MAX, are not used
  EXPECT_EQ(Push(b.net)(b.arcs(0)), 10);
  b.arcs(2)->cap = 1e200;                   // a huge path: the arc is filled
  EXPECT_EQ(Push(b.net)(b.arcs(0)), Huge);
  b.arcs(4)->cap = 1e200;  // all of it ends at an arc of 1e200: twice what enters the sink
  EXPECT_EQ(Push(b.net)(b.arcs(0)), 2 * (1e200 + 3));
  // An arc below twice the bound is filled
  b.arcs(0)->cap = 1.5e200;
  EXPECT_EQ(Push(b.net)(b.arcs(0)), 1.5e200);
}

// The arcs of an ordinary capacity, and the infinite ones, start as before
TEST(HugePreflow, OrdinaryAndInfiniteArcs)
{
  ASSERT_NO_FATAL_FAILURE(
    expect_maximum_in_every_order({4, {{0, 1, 4}, {0, 2, 5}, {1, 3, 3}, {2, 3, 4}, {1, 2, 2}}}, 7));
  ASSERT_NO_FATAL_FAILURE(
    expect_maximum_in_every_order({4, {{0, 1, Inf}, {1, 3, 2.5}, {0, 2, 1.5}, {2, 3, Inf}}}, 4));
  ASSERT_NO_FATAL_FAILURE(expect_maximum_in_every_order({3, {{0, 1, Inf}, {0, 1, Huge}, {1, 2, 5}}}, 5));
}

// The same defect with long double
TEST(HugePreflow, LongDouble)
{
  const long double huge = Top<long double>;
  for (int a = 0; a < Num_Algorithms; ++a)
    {
      Built<long double> b(Spec<long double>{3, {{0, 1, huge}, {0, 1, huge}, {1, 2, 1}}});
      EXPECT_EQ(solve(b.net, a), 1) << Names[a];
      EXPECT_TRUE(b.net.check_network()) << Names[a];
    }
}
