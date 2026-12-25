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
 * @file net_excess_test.cc
 * @brief The exact excess of a node of a network, whose sums go beyond the
 *        type of the flow, and the checks of a flow that use it.
 */

#include <gtest/gtest.h>

#include "wide_sum.H"

#include <cstdint>
#include <limits>
#include <type_traits>

#include <tpl_dynDlist.H>
#include <tpl_maxflow.H>
#include <tpl_net.H>

using namespace Aleph;
using wide_sum::Wide_Sum;

namespace
{
  template <class F>
  using Net_Of = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, F>>;

  template <class F>
  constexpr F Top = std::numeric_limits<F>::max();

  using Integer_Types =
    ::testing::Types<signed char, unsigned char, short, unsigned short, int, unsigned, long, unsigned long,
                     long long, unsigned long long>;

  /// Numbers beside the limits of a word and of the type F, none of them
  /// negative
  template <class F>
  Array<F> corner_flows()
  {
    const F top = Top<F>;
    return {F{0}, F{1}, F{2}, static_cast<F>(top / 2), static_cast<F>(top / 2 + 1), static_cast<F>(top - 1), top};
  }

  template <class F>
  struct ExcessTest : public ::testing::Test
  {
  };
  TYPED_TEST_SUITE(ExcessTest, Integer_Types);

  template <class F>
  struct CarryTest : public ::testing::Test
  {
  };
  TYPED_TEST_SUITE(CarryTest, Integer_Types);

  template <class F>
  struct CheckNodeTest : public ::testing::Test
  {
  };
  TYPED_TEST_SUITE(CheckNodeTest, Integer_Types);

  /// The network s -> a -> t, with the flows of its arcs, parallel ones
  /// included: those of in enter a, those of out leave it
  template <class F>
  struct Middle
  {
    Net_Of<F> net;
    typename Net_Of<F>::Node *s, *a, *t;

    Middle(const Array<F> &in, const Array<F> &out)
      : s(net.insert_node()), a(net.insert_node()), t(net.insert_node())
    {
      for (size_t i = 0; i < in.size(); ++i)
        net.insert_arc(s, a, in(i) < F{0} ? F{0} : in(i))->flow = in(i);
      for (size_t i = 0; i < out.size(); ++i)
        net.insert_arc(a, t, out(i) < F{0} ? F{0} : out(i))->flow = out(i);
    }
  };
}  // namespace

// Every sequence of three sums and subtractions of the corner numbers, on
// an excess that goes above and below zero, against exact sums
TYPED_TEST(ExcessTest, ItIsExactBeyondTheTypeOfTheFlow)
{
  using F = TypeParam;
  const Array<F> flows = corner_flows<F>();
  const size_t n = flows.size();
  for (size_t code = 0; code < 8 * n * n * n; ++code)
    {
      net_detail::Excess<F> excess;
      Wide_Sum sum;
      size_t rest = code;
      for (int step = 0; step < 3; ++step)
        {
          const bool adds = rest % 2 == 0;
          const F flow = flows(rest / 2 % n);
          rest /= 2 * n;
          if (adds)
            {
              excess.add(flow);
              sum.add(flow);
            }
          else
            {
              excess.take(flow);
              sum.take(flow);
            }
          ASSERT_EQ(excess.positive(), sum > Wide_Sum{}) << "code " << code << ", step " << step << ": " << sum;
          ASSERT_EQ(excess == net_detail::Excess<F>{}, sum.is_zero())
            << "code " << code << ", step " << step << ": " << sum;
          for (size_t i = 0; i < n; ++i)
            {
              const Wide_Sum top(flows(i));
              ASSERT_EQ(excess.above(flows(i)), sum > top) << "code " << code << ", step " << step << ": " << sum;
              if (sum > Wide_Sum{})
                {
                  ASSERT_EQ(Wide_Sum(excess.upto(flows(i))), sum < top ? sum : top)
                    << "code " << code << ", step " << step << ": " << sum;
                }
            }
        }
    }
}

// A thousand of the largest number of the type, which fill the low word
// many times with a type of 64 bits
TYPED_TEST(ExcessTest, ItCountsAThousandLargestFlows)
{
  using F = TypeParam;
  net_detail::Excess<F> excess;
  Wide_Sum sum;
  for (int i = 0; i < 1000; ++i)
    {
      excess.add(Top<F>);
      sum.add(Top<F>);
      ASSERT_TRUE(excess.positive());
      ASSERT_EQ(excess.above(Top<F>), sum > Wide_Sum(Top<F>)) << i;
      ASSERT_EQ(excess.upto(Top<F>), Top<F>) << i;
    }
  for (int i = 0; i < 1000; ++i)
    {
      ASSERT_TRUE(excess.positive()) << i;
      excess.take(Top<F>);
    }
  EXPECT_TRUE(excess == net_detail::Excess<F>{});
}

// The excess of every type of one byte, by every pair of its numbers
TEST(ExcessOfAByte, EveryPairOfFlows)
{
  for (int a = 0; a <= 127; ++a)
    for (int b = 0; b <= 127; ++b)
      {
        net_detail::Excess<signed char> excess;
        excess.add(static_cast<signed char>(a));
        excess.take(static_cast<signed char>(b));
        ASSERT_EQ(excess.positive(), a > b) << a << " " << b;
        excess.add(static_cast<signed char>(b));
        ASSERT_EQ(excess.upto(127), a) << a << " " << b;
      }
}

// What the preflows take as a type with an exact excess
TEST(ExactExcess, TheIntegersOf64BitsOrFewer)
{
  static_assert(net_detail::exact_excess<signed char> and net_detail::exact_excess<unsigned long long>);
  static_assert(not net_detail::exact_excess<bool>);
  static_assert(not net_detail::exact_excess<double> and not net_detail::exact_excess<Empty_Class>);
}

// Every number with up to three wraps, and every step on it that a push
// makes, against the number itself
TYPED_TEST(CarryTest, EveryStepBesideTheLimits)
{
  using F = TypeParam;
  const Array<F> flows = corner_flows<F>();
  const auto number = [](const F &digit, std::uint64_t wraps)
    {
      Wide_Sum sum(digit);
      for (std::uint64_t i = 0; i < wraps; ++i)
        sum.add(Top<F>).add(1);
      return sum;
    };
  for (std::uint64_t wraps = 0; wraps < 4; ++wraps)
    for (size_t i = 0; i < flows.size(); ++i)
      for (size_t j = 0; j < flows.size(); ++j)
        {
          const F delta = flows(j);
          F digit = flows(i);
          std::uint64_t w = wraps;
          const Wide_Sum before = number(digit, w);

          net_detail::carry_add(digit, w, delta);
          ASSERT_GE(digit, F{0});
          ASSERT_EQ(number(digit, w), Wide_Sum(before).add(delta))
            << +flows(i) << " with " << wraps << " wraps, plus " << +delta;

          net_detail::carry_take(digit, w, delta);
          ASSERT_EQ(digit, flows(i)) << +delta;
          ASSERT_EQ(w, wraps) << +delta;

          if (before < Wide_Sum(delta))
            continue;
          net_detail::carry_take(digit, w, delta);
          ASSERT_GE(digit, F{0});
          ASSERT_EQ(number(digit, w), Wide_Sum(before).take(delta))
            << +flows(i) << " with " << wraps << " wraps, less " << +delta;
        }
}

// Two flows into a node and two out of it, of every corner: the node keeps
// its flow if and only if the exact sums are the same
TYPED_TEST(CheckNodeTest, ItComparesTheExactSums)
{
  using F = TypeParam;
  const Array<F> flows = corner_flows<F>();
  const size_t n = flows.size();
  size_t kept = 0;
  for (size_t code = 0; code < n * n * n * n; ++code)
    {
      const F in1 = flows(code % n), in2 = flows(code / n % n), out1 = flows(code / n / n % n),
              out2 = flows(code / n / n / n);
      Middle<F> m({in1, in2}, {out1, out2});
      Wide_Sum sum;
      sum.add(in1).add(in2).take(out1).take(out2);
      ASSERT_EQ(m.net.check_node(m.a), sum.is_zero()) << code;
      ASSERT_EQ(net_detail::keeps_a_flow(m.net, m.s, m.t), sum.is_zero()) << code;
      ASSERT_EQ(net_detail::not_short(m.net, m.a), sum > Wide_Sum{}) << code;
      ASSERT_EQ(net_detail::node_excess(m.net, m.a).positive(), sum > Wide_Sum{}) << code;
      kept += sum.is_zero();
    }
  EXPECT_GE(kept, 2 * n * n - n);
}

// A node that receives 2^w more than it sends, w the bits of the type: its
// sums in that type were equal
TYPED_TEST(CheckNodeTest, AWholeWrapIsNotAFlowThatIsKept)
{
  using F = TypeParam;
  const F top = Top<F>;
  Middle<F> m(std::is_signed_v<F> ? Array<F>{top, top, 2} : Array<F>{top, 1}, {0});
  EXPECT_FALSE(m.net.check_node(m.a));
  EXPECT_FALSE(net_detail::keeps_a_flow(m.net, m.s, m.t));
  EXPECT_TRUE(net_detail::not_short(m.net, m.a));

  Middle<F> back({0}, std::is_signed_v<F> ? Array<F>{top, top, 2} : Array<F>{top, 1});
  EXPECT_FALSE(back.net.check_node(back.a));
  EXPECT_FALSE(net_detail::not_short(back.net, back.a));
}

// A flow that goes around a cycle beside another: the sums of the node go
// beyond the type, and every arc is within its capacity
TYPED_TEST(CheckNodeTest, ALargeCirculationIsAFlowThatIsKept)
{
  using F = TypeParam;
  const F top = Top<F>;
  Net_Of<F> net;
  auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, a, top, top);
  net.insert_arc(a, b, top, top);
  net.insert_arc(b, a, top, top);
  auto last = net.insert_arc(a, t, top, top);
  net.insert_arc(b, b, top, top);  // a loop
  EXPECT_TRUE(net.check_node(a));
  EXPECT_TRUE(net.check_node(b));
  EXPECT_TRUE(net.check_network());
  EXPECT_TRUE(net_detail::keeps_a_flow(net, s, t));

  last->flow = static_cast<F>(top - 1);
  EXPECT_FALSE(net.check_node(a));
  EXPECT_FALSE(net.check_network());
  EXPECT_FALSE(net_detail::keeps_a_flow(net, s, t));

  // An arc beyond its capacity, with every node balanced
  last->flow = top;
  last->cap = 1;
  EXPECT_FALSE(net.check_network());
  EXPECT_FALSE(net_detail::keeps_a_flow(net, s, t));
}

// The ends of the network: nothing enters a source nor leaves a sink, and a
// node without arcs is not a node of a flow
TYPED_TEST(CheckNodeTest, TheEndsAndANodeWithoutArcs)
{
  using F = TypeParam;
  Middle<F> m({Top<F>}, {Top<F>});
  EXPECT_TRUE(m.net.check_node(m.s));
  EXPECT_TRUE(m.net.check_node(m.t));
  EXPECT_FALSE(m.net.check_node(m.net.insert_node()));

  // Also if what leaves the source, and enters the sink, does not fit
  Middle<F> twice({Top<F>, Top<F>}, {Top<F>, Top<F>});
  EXPECT_TRUE(twice.net.check_node(twice.s));
  EXPECT_TRUE(twice.net.check_node(twice.t));
  EXPECT_TRUE(twice.net.check_network());
  Middle<F> thrice({Top<F>, Top<F>, 2}, {Top<F>, Top<F>, 2});  // a sum of 0 in an unsigned type
  EXPECT_TRUE(thrice.net.check_network());
}

// A flow below zero, which no valid flow has, is judged as before: it
// counts with its sign
TEST(CheckNodeWithANegativeFlow, ItCountsWithItsSign)
{
  const long long top = Top<long long>, low = std::numeric_limits<long long>::lowest();
  EXPECT_TRUE(Middle<int>({5, -2}, {3}).net.check_network() == false);  // an arc below zero
  const auto keeps = [](const Array<long long> &in, const Array<long long> &out)
    {
      Middle<long long> m(in, out);
      return m.net.check_node(m.a);
    };
  EXPECT_TRUE(keeps({5, -2}, {3}));
  EXPECT_TRUE(keeps({3}, {5, -2}));
  EXPECT_TRUE(keeps({-4}, {-1, -3}));
  EXPECT_FALSE(keeps({5, -2}, {7}));
  EXPECT_FALSE(keeps({-4}, {4}));
  EXPECT_TRUE(keeps({low, top, 1}, {0}));
  EXPECT_TRUE(keeps({low}, {low}));
  EXPECT_FALSE(keeps({low}, {0}));
  EXPECT_FALSE(keeps({low, low}, {0}));  // 2^64 below zero

  // And no flow has an arc below zero, though every node keeps its own
  Middle<long long> balanced({-5}, {-5});
  EXPECT_TRUE(balanced.net.check_node(balanced.a));
  EXPECT_FALSE(net_detail::keeps_a_flow(balanced.net, balanced.s, balanced.t));

  // The ends: nothing goes the other way, and the sum is not below zero
  Middle<long long> below({-5}, {-5});
  EXPECT_FALSE(below.net.check_node(below.s));
  EXPECT_FALSE(below.net.check_node(below.t));
  Middle<long long> even({-5, 5}, {5, -5});
  EXPECT_TRUE(even.net.check_node(even.s));
  EXPECT_TRUE(even.net.check_node(even.t));
}

// The value of a flow, summed exactly
TYPED_TEST(ExcessTest, TheValueOfAFlowFitsOrThrows)
{
  using F = TypeParam;
  const F top = Top<F>;
  const F half = static_cast<F>(top / 2), rest = static_cast<F>(top - half);
  Middle<F> all({half, rest}, {top});
  EXPECT_EQ(net_detail::preflow_value(all.net, all.s), top);
  Middle<F> one_more({half, rest, 1}, {top, 1});
  EXPECT_THROW(net_detail::preflow_value(one_more.net, one_more.s), std::overflow_error);
  Middle<F> twice({top, top}, {top, top});
  EXPECT_THROW(net_detail::preflow_value(twice.net, twice.s), std::overflow_error);
}

// The bounds of the first push of HLPP
TYPED_TEST(ExcessTest, TheBoundOfTheFirstPushOfHlpp)
{
  using F = TypeParam;
  const F top = Top<F>;
  const F half = static_cast<F>(top / 2), rest = static_cast<F>(top - half);

  EXPECT_EQ(net_detail::sink_capacity(Middle<F>({1}, {half, rest}).net), top);
  EXPECT_EQ(net_detail::sink_capacity(Middle<F>({1}, {half, static_cast<F>(rest - 1)}).net), top - 1);
  EXPECT_EQ(net_detail::sink_capacity(Middle<F>({1}, {rest, rest}).net), top);
  EXPECT_EQ(net_detail::sink_capacity(Middle<F>({1}, {top, top}).net), top);
  EXPECT_EQ(net_detail::sink_capacity(Middle<F>({1}, {2, 3}).net), F{5});

  Net_Of<F> net;
  auto s = net.insert_node(), t = net.insert_node();
  auto arc = net.insert_arc(s, t, top);
  EXPECT_EQ(net_detail::bounded_preflow(arc, F{5}), F{5});
  EXPECT_EQ(net_detail::bounded_preflow(arc, top), top);
  arc->flow = 7;  // it never goes down
  EXPECT_EQ(net_detail::bounded_preflow(arc, F{5}), F{7});
  EXPECT_EQ(net_detail::bounded_preflow(arc, F{9}), F{9});
  arc->cap = 8;
  EXPECT_EQ(net_detail::bounded_preflow(arc, F{9}), F{8});

  net.insert_arc(s, t, top);
  arc->cap = top;
  EXPECT_FALSE(net_detail::first_push_sum(net, F{9}).above(11));  // 2 and 9
  EXPECT_TRUE(net_detail::first_push_sum(net, F{9}).above(10));
  EXPECT_TRUE(net_detail::first_push_sum(net, top).above(top));
}

// What the user of the public pieces of HLPP sees of their types
TEST(HlppNodeInfo, ItsTypesAreThoseOfAlways)
{
  using Net = Net_Of<int>;
  static_assert(std::is_same_v<decltype(hlpp_excess<Net>(nullptr)), int &>);
  static_assert(std::is_same_v<decltype(hlpp_height<Net>(nullptr)), long &>);
  static_assert(sizeof(HLPP_Node_Info<int>) == 2 * sizeof(long));
}
