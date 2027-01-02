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

/** @file net_wide_sum_test.cc
 *  @brief The pieces with which a floating flow of minimum cost compares
 *  by its own numbers: the sums of costs in twice the precision, the
 *  margin of the rounding of a cost, the test that spares a sum of
 *  Bellman-Ford, and the cycle that is cancelled, closed or refused.
 */

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>

#include <Bellman_Ford.H>
#include <tpl_array.H>
#include <tpl_graph.H>
#include <tpl_mincost.H>
#include <tpl_net.H>
#include <tpl_netcost.H>

using namespace Aleph;
using netcost_detail::cost_with_margin;
using netcost_detail::Cycle_Fate;

namespace
{
  using Wide = netcost_detail::Wide_Sum<double>;

  constexpr double eps = std::numeric_limits<double>::epsilon();
  constexpr double inf = std::numeric_limits<double>::infinity();
  constexpr double largest = std::numeric_limits<double>::max();

  // What cancel_or_close() does with a cycle that a search of `level`
  // finds, and the most that it left in a mirror for a cycle of the flows
  // that the search leaves out
  double raised_by_the_last = 0;

  template <class Rnet>
  Cycle_Fate cancel_or_close(Rnet & rnet, const Path<Rnet> & path, const double level = inf)
  {
    raised_by_the_last = 0;
    return netcost_detail::cancel_or_close(rnet, path, level, raised_by_the_last);
  }


  // An integer of up to 62 bits as a sum in twice the precision of a
  // double, exactly: the nearest double, and what it leaves out
  Wide wide_of(const long long x)
  {
    const double hi = static_cast<double>(x);
    return Wide(hi, static_cast<double>(x - static_cast<long long>(hi)));
  }

  // The integer that a sum of integers is
  long long integer_of(const Wide & sum)
  {
    return static_cast<long long>(sum.hi) + static_cast<long long>(sum.lo);
  }

  // The integer flows get no state for their residual arcs, and the
  // floating ones do
  static_assert(std::is_empty_v<netcost_detail::Residual_State<long long>>);
  static_assert(std::is_empty_v<netcost_detail::Residual_State<int>>);
  static_assert(not std::is_empty_v<netcost_detail::Residual_State<double>>);
}

// A term beside one of a far magnitude is not rounded off, as it is in a
// double
TEST(WideSum, ASmallTermBesideAFarOneIsKept)
{
  const Wide sum = Wide(1e16) + Wide(1.0) + Wide(0.25);
  EXPECT_EQ(sum.hi, 1e16 + 2);  // 1e16 + 1.25, rounded
  EXPECT_EQ(sum.lo, -0.75);
  EXPECT_TRUE(sum - Wide(1e16) == Wide(1.25));
  EXPECT_NE(1e16 + 1.0 + 0.25 - 1e16, 1.25);  // the double lost it

  EXPECT_TRUE(Wide(1e16) + Wide(-1e16) == Wide());
  EXPECT_TRUE(Wide(0.5) - Wide(0.25) == Wide(0.25));
  EXPECT_TRUE(-sum == Wide(-1e16 - 2, 0.75));
  EXPECT_TRUE(Wide() == Wide(0.0));
}

// The sums of integers are those of the integers, with the terms in any
// order of magnitude
TEST(WideSum, TheSumsOfIntegersAreExact)
{
  std::mt19937 rng(11);
  for (int trial = 0; trial < 20000; ++trial)
    {
      long long total = 0;
      Wide sum;
      for (int k = 2 + static_cast<int>(rng() % 6); k > 0; --k)
        {
          const long long term = (static_cast<long long>(rng() % 2001) - 1000) << (rng() % 48);
          total += term;
          sum = rng() % 2 ? sum + wide_of(term) : sum - wide_of(-term);
        }
      ASSERT_EQ(integer_of(sum), total) << trial;
      ASSERT_TRUE(sum == wide_of(total)) << trial;  // one form for each number
    }
}

// Two sums compare by their rounded parts and, if these are equal, by
// what they leave out
TEST(WideSum, TheOrderIsThatOfTheNumbers)
{
  const Wide below(1e16, -1), at(1e16), above(1e16, 1), next(1e16 + 2);
  EXPECT_TRUE(below < at and at < above and above < next);
  EXPECT_TRUE(next > above and above > at and at > below);
  EXPECT_FALSE(at < at or at > at or above < at or at > above);
  EXPECT_TRUE(at == Wide(1e16, 0) and not (at == above));
  EXPECT_TRUE(Wide(-1.0) < Wide() and Wide() < Wide(0.0, 1e-300));
}

// A sum that does not fit, or of a term that is not finite, is that of the
// doubles: infinity or NaN, with nothing left out
TEST(WideSum, ASumThatIsNotFiniteIsThatOfTheDoubles)
{
  const Wide beyond = Wide(largest) + Wide(largest);
  EXPECT_EQ(beyond.hi, inf);
  EXPECT_EQ(beyond.lo, 0);
  const Wide infinite = Wide(inf) + Wide(1.0, 0.25);
  EXPECT_EQ(infinite.hi, inf);
  EXPECT_EQ(infinite.lo, 0);
  const Wide below = Wide(-largest) - Wide(largest);
  EXPECT_EQ(below.hi, -inf);
  EXPECT_EQ(below.lo, 0);
  const Wide neither = Wide(inf) - Wide(inf);
  EXPECT_TRUE(std::isnan(neither.hi));
  EXPECT_EQ(neither.lo, 0);
  EXPECT_TRUE(Wide(largest) < beyond and below < Wide(-largest));
}

// The limits of the sums are those of their rounded part: Bellman_Ford
// takes the largest for the distance of a node without one, and refuses
// a distance of -infinity of a type that has an infinity
TEST(WideSum, TheLimitsAreThoseOfTheRoundedPart)
{
  using Limits = std::numeric_limits<Wide>;
  static_assert(Limits::is_specialized and Limits::has_infinity);
  EXPECT_TRUE(Limits::max() == Wide(largest));
  EXPECT_TRUE(Limits::lowest() == Wide(-largest));
  EXPECT_TRUE(Limits::infinity() == Wide(inf));
  EXPECT_TRUE(Limits::max() < Limits::infinity() and -Limits::infinity() < Limits::lowest());

  using Narrow = netcost_detail::Wide_Sum<float>;
  EXPECT_TRUE(std::numeric_limits<Narrow>::max() == Narrow(std::numeric_limits<float>::max()));
  EXPECT_TRUE(Narrow(1e8f) + Narrow(1.0f) - Narrow(1e8f) == Narrow(1.0f));
  using Long = netcost_detail::Wide_Sum<long double>;
  EXPECT_TRUE(std::numeric_limits<Long>::lowest() == Long(std::numeric_limits<long double>::lowest()));
  EXPECT_TRUE(Long(1e30L) + Long(1.0L) - Long(1e30L) == Long(1.0L));
}

// Beside the largest number, a sum that fits is that of its terms, with
// what its rounded parts leave out, although a step of the addition does
// not fit on the way. It was NaN, or infinity with a low part of
// infinity, and Bellman_Ford refused a distance that fits; and then that
// of the rounded parts alone, half a unit off. A sum that does not fit
// is infinity, as that of the type
TEST(WideSum, ASumBesideTheLargestNumberIsThatOfItsTerms)
{
  // 1.5 units of the last place below the largest number: a step of the
  // addition goes beyond the type, in this order
  const Wide sum = Wide(-0x1.8p971) + Wide(largest);
  EXPECT_EQ(sum.hi, 0x1.ffffffffffffep+1023);
  EXPECT_EQ(sum.lo, -0x1p+970);
  const Wide swapped = Wide(largest) + Wide(-0x1.8p971);
  EXPECT_EQ(swapped.hi, 0x1.ffffffffffffep+1023);
  EXPECT_EQ(swapped.lo, -0x1p+970);
  EXPECT_TRUE(sum == swapped);
  const Wide opposite = Wide(0x1.8p971) + Wide(-largest);
  EXPECT_EQ(opposite.hi, -0x1.ffffffffffffep+1023);
  EXPECT_EQ(opposite.lo, 0x1p+970);
  const Wide of_parts = Wide(largest, 0x1p969) + Wide(-0x1.8p971, 0x1p917);
  EXPECT_EQ(of_parts.hi, 0x1.ffffffffffffep+1023);
  EXPECT_EQ(of_parts.lo, -0x1p+969 + 0x1p917);

  // The rounded parts add up to the largest number, and what they left
  // out takes their sum beyond it: three quarters of a unit more
  const Wide last = (Wide(0x1.ffffffffffffep1022) + Wide(0x1p969)) + (Wide(0x1p1023) + Wide(0x1p970));
  EXPECT_EQ(last.hi, inf);
  EXPECT_EQ(last.lo, 0);
  // and a quarter of a unit more is within it
  const Wide within = Wide(0x1.ffffffffffffep1022, 0x1p968) + Wide(0x1p1023);
  EXPECT_EQ(within.hi, largest);
  EXPECT_EQ(within.lo, 0x1p968);

  // The largest number and itself, and with its opposite
  EXPECT_EQ((Wide(largest) + Wide(largest)).hi, inf);
  EXPECT_EQ((Wide(largest) + Wide(largest)).lo, 0);
  EXPECT_TRUE(Wide(largest) + Wide(-largest) == Wide());

  // A sum above the largest number of its type, which is no limit of it
  const Wide above = Wide(largest) + Wide(0x1p969);
  EXPECT_EQ(above.hi, largest);
  EXPECT_EQ(above.lo, 0x1p969);
  EXPECT_TRUE(above > std::numeric_limits<Wide>::max());
}

// The sums in place are those of + and -
TEST(WideSum, AddsUpAndTakesAwayInPlace)
{
  Wide sum(1e16);
  sum += Wide(1.0);
  EXPECT_TRUE(sum == Wide(1e16, 1.0));
  EXPECT_TRUE((sum += Wide(0.5)) == Wide(1e16 + 2, -0.5));
  sum -= Wide(1e16);
  EXPECT_TRUE(sum == Wide(1.5));
  EXPECT_TRUE((sum -= Wide(0.5)) == Wide(1.0));
  Wide & same = (sum += Wide(2.0));
  EXPECT_EQ(&same, &sum);
  EXPECT_EQ(&(sum -= Wide(2.0)), &sum);
  EXPECT_TRUE(sum == Wide(1.0));
}

// The cost with margin is the cost plus 4 epsilons of its absolute value,
// exactly. A cost below the least one whose margin is exact, zero too,
// has the margin of that one: its own was rounded, to zero for the least
// numbers, and a cycle of them below zero by less than its margin was
// taken for negative. A cost whose margin does not fit has none
TEST(CostWithMargin, TheMarginIsFourEpsilonsOfTheCost)
{
  constexpr double least = netcost_detail::least_cost_with_margin<double>;
  EXPECT_EQ(least, 0x1p-970);
  EXPECT_EQ(netcost_detail::least_cost_with_margin<float>,
            std::numeric_limits<float>::min() / std::numeric_limits<float>::epsilon());
  const double above = std::nextafter(least, 1.0), tiniest = std::numeric_limits<double>::denorm_min();
  for (const double cost : {0.1, -0.3, 1.0, -1e13, least, -least, above, -above, 1e-290, -1e300})
    {
      const Wide with_margin = cost_with_margin(cost);
      EXPECT_TRUE(with_margin - Wide(cost) == Wide(4 * eps * std::abs(cost))) << cost;
      EXPECT_TRUE(Wide(cost) < with_margin) << cost;
    }
  for (const double cost : {0.0, tiniest, -tiniest, 1e-300, -1e-300, std::nextafter(least, 0.0), -0x1p-971})
    {
      const Wide with_margin = cost_with_margin(cost);
      EXPECT_TRUE(with_margin - Wide(cost) == Wide(0x1p-1020)) << cost;
      EXPECT_TRUE(Wide(cost) < with_margin) << cost;
    }
  EXPECT_EQ(netcost_detail::cost_margin<double>, 4 * eps);
  EXPECT_EQ(netcost_detail::cost_margin<float>, 4 * std::numeric_limits<float>::epsilon());

  EXPECT_TRUE(cost_with_margin(inf) == Wide(inf));
  EXPECT_TRUE(cost_with_margin(-inf) == Wide(-inf));
  // one that does not fit with its margin goes without it
  EXPECT_TRUE(cost_with_margin(largest) == Wide(largest));
  EXPECT_TRUE(cost_with_margin(std::nextafter(largest, 0.0)) == Wide(std::nextafter(largest, 0.0)));
  constexpr double fits = largest * (1 - 8 * eps);
  EXPECT_TRUE(cost_with_margin(fits) - Wide(fits) == Wide(4 * eps * fits));
  EXPECT_TRUE(cost_with_margin(-largest) - Wide(-largest) == Wide(4 * eps * largest));
  const Wide not_a_number = cost_with_margin(std::numeric_limits<double>::quiet_NaN());
  EXPECT_TRUE(std::isnan(not_a_number.hi));
  EXPECT_EQ(not_a_number.lo, 0);
}

// With their margins, the costs of a cycle that add up to zero but for
// their rounding do not add up below zero, whichever way it goes: tenths,
// and an arc with its residual
TEST(CostWithMargin, ACycleOfCostZeroIsNotNegative)
{
  const Wide zero;
  EXPECT_LT(-0.1 - 0.2 + 0.3, 0);  // as doubles, one way is below zero
  EXPECT_TRUE(cost_with_margin(0.1) + cost_with_margin(0.2) + cost_with_margin(-0.3) > zero);
  EXPECT_TRUE(cost_with_margin(-0.1) + cost_with_margin(-0.2) + cost_with_margin(0.3) > zero);
  for (const double cost : {0.1, 1e13, 1e-300, 7.0})
    EXPECT_TRUE(cost_with_margin(cost) + cost_with_margin(-cost) > zero) << cost;

  // And one that lowers the cost by more than its margin is negative,
  // beside a far cost that the cycle does not have
  EXPECT_TRUE(cost_with_margin(1e13) + cost_with_margin(-1e13) + cost_with_margin(-0.1) + cost_with_margin(0.1 - 1e-15)
              + cost_with_margin(1e13) + cost_with_margin(-1e13) > zero);  // through the far cost, it is within
  EXPECT_TRUE(cost_with_margin(-0.1) + cost_with_margin(0.1 - 1e-15) < zero);
}

// The test that spares a sum: true only if a + b is not below c, which
// the rounded parts tell if they are apart by more than their rounding
TEST(WideSum, TheTestBeforeASumNeverHidesOneThatIsBelow)
{
  EXPECT_TRUE(sum_is_not_below(Wide(1.0), Wide(1.0), Wide(1.0)));
  EXPECT_FALSE(sum_is_not_below(Wide(1.0), Wide(1.0), Wide(3.0)));
  EXPECT_FALSE(sum_is_not_below(Wide(1.0), Wide(1.0), Wide(2.0)));  // equal: the sum tells
  EXPECT_TRUE(sum_is_not_below(Wide(1e16), Wide(1e3), Wide(1e16)));
  EXPECT_TRUE(sum_is_not_below(Wide(), Wide(1e-300), Wide()));

  // The rounded parts add up, rounded, to 2 above that of c, but the sum
  // is 0.5 below c: within their rounding, the sum tells
  const Wide a(1e16 + 2, -1), b(1.0), c(1e16 + 2, 0.5);
  EXPECT_GT(a.hi + b.hi - c.hi, 0);
  EXPECT_TRUE(a + b < c);
  EXPECT_FALSE(sum_is_not_below(a, b, c));

  // What is not finite is left to the sum, but a sum of infinity, which
  // is not below a number
  EXPECT_FALSE(sum_is_not_below(Wide(inf), Wide(1.0), Wide(inf)));
  EXPECT_FALSE(sum_is_not_below(Wide(-inf), Wide(1.0), Wide(1.0)));
  EXPECT_FALSE(sum_is_not_below(Wide(1.0), Wide(1.0), Wide(-inf)));
  EXPECT_FALSE(sum_is_not_below(Wide(std::nan("")), Wide(1.0), Wide(1.0)));
  EXPECT_FALSE(sum_is_not_below(Wide(1.0), Wide(1.0), Wide(std::nan(""))));
  EXPECT_FALSE(sum_is_not_below(Wide(1.0), Wide(1.0), Wide(largest)));

  // At random, with numbers whose rounded parts are close
  std::mt19937 rng(5);
  size_t spared = 0, below = 0;
  for (int trial = 0; trial < 200000; ++trial)
    {
      auto number = [&rng] { return (static_cast<long long>(rng() % 4) << 55) + static_cast<long long>(rng() % 64) - 32; };
      const Wide x = wide_of(number()), y = wide_of(number() >> (rng() % 56)), z = wide_of(number());
      const bool is_below = integer_of(x) + integer_of(y) < integer_of(z);
      ASSERT_EQ(x + y < z, is_below) << trial;
      if (sum_is_not_below(x, y, z))
        {
          ASSERT_FALSE(is_below) << trial;
          ++spared;
        }
      below += is_below;
    }
  EXPECT_GT(spared, 50000u);
  EXPECT_GT(below, 50000u);
}

// The potential of a node of the tree of the simplex adds up the costs
// with their signs, and apart how far that sum may be from theirs: 4
// squares of an epsilon of the rounded parts of the terms of each sum
TEST(TreePotential, AddsUpTheCostsAndWhatTheirSumMayBeOff)
{
  using Potential = netcost_detail::Tree_Potential<double>;
  using netcost_detail::noise_of_sum;
  constexpr double noise = netcost_detail::sum_noise<double>;
  EXPECT_EQ(noise, 0x1p-102);
  EXPECT_EQ(netcost_detail::sum_noise<float>, 0x1p-44f);
  EXPECT_EQ(netcost_detail::sum_noise<long double>,
            4 * std::numeric_limits<long double>::epsilon() * std::numeric_limits<long double>::epsilon());
  EXPECT_EQ(noise_of_sum(-3.0, 0.5), noise * 3.5);
  EXPECT_EQ(noise_of_sum(0.25, -8.0), noise * 8.25);
  EXPECT_EQ(noise_of_sum(0.0, 0.0), 0);
  // each part apart: the largest numbers do not take it beyond the type
  EXPECT_EQ(noise_of_sum(largest, -largest), 2 * (noise * largest));

  const Potential root;
  EXPECT_TRUE(root.sum == Wide());
  EXPECT_EQ(root.noise, 0);
  const Potential child = root - 0.5, grandchild = child + -0.25, other = child + 1e16;
  EXPECT_TRUE(child.sum == Wide(-0.5));
  EXPECT_EQ(child.noise, noise * 0.5);
  EXPECT_TRUE(grandchild.sum == Wide(-0.75));
  EXPECT_EQ(grandchild.noise, noise * 1.25);  // 0.5, and 0.5 + 0.25
  EXPECT_TRUE(other.sum == Wide(1e16, -0.5));
  EXPECT_EQ(other.noise, noise * 0.5 + (noise * 0.5 + noise * 1e16));
  const Potential back = other - 1e16;
  EXPECT_TRUE(back.sum == Wide(-0.5));  // the far cost left nothing
  EXPECT_EQ(back.noise, other.noise + (noise * 1e16 + noise * 1e16));  // but in what the sum may be off
  EXPECT_TRUE(Potential(3.0).sum == Wide(3.0));
  EXPECT_EQ(Potential(3.0).noise, 0);
  const Potential given(Wide(2.0, 0x1p-60), 0.125);
  EXPECT_TRUE(given.sum == Wide(2.0, 0x1p-60));
  EXPECT_EQ(given.noise, 0.125);
}

namespace
{
  using Rnet = Residual_Net<double>;

  // The capacity, the flow and the cost of an arc
  struct Arc_Data
  {
    double cap, flow, cost;
  };

  // A residual network of the nodes a, b and c with the arcs a -> b,
  // b -> c and c -> a, and their mirrors, each with the cost with margin
  // that the cycle canceling gives it
  struct Triangle
  {
    Rnet rnet;
    Rnet::Node *a = rnet.insert_node(), *b = rnet.insert_node(), *c = rnet.insert_node();
    Rnet::Arc *ab, *bc, *ca;

    Triangle(const Arc_Data & x, const Arc_Data & y, const Arc_Data & z)
      : ab(create_residual_arc(rnet, a, b, x.cap, x.flow, x.cost)),
        bc(create_residual_arc(rnet, b, c, y.cap, y.flow, y.cost)),
        ca(create_residual_arc(rnet, c, a, z.cap, z.flow, z.cost))
    {
      for (Rnet::Arc_Iterator it(rnet); it.has_curr(); it.next_ne())
        netcost_detail::Margin_Cost<Rnet>::prepare(it.get_curr());
    }

    // The cycle a -> b -> c -> a
    Path<Rnet> forward() const
    {
      Path<Rnet> path(rnet, a);
      path.append(ab);
      path.append(bc);
      path.append(ca);
      return path;
    }

    // The cycle a -> c -> b -> a, through the mirrors
    Path<Rnet> backward() const
    {
      Path<Rnet> path(rnet, a);
      path.append(ca->img);
      path.append(bc->img);
      path.append(ab->img);
      return path;
    }

    bool none_is_closed() const
    {
      return rnet.all_arcs([](Rnet::Arc *arc) { return not arc->closed; });
    }
  };

  // Which arcs of a triangle are closed, a 1 for each: a -> b, its mirror,
  // b -> c, its mirror, c -> a and its mirror
  std::string closed_of(const Triangle & t)
  {
    std::string closed;
    for (const Rnet::Arc *arc : {t.ab, t.ab->img, t.bc, t.bc->img, t.ca, t.ca->img})
      closed += arc->closed ? '1' : '0';
    return closed;
  }

  // And which wait, as a cycle closed them
  std::string waiting_of(const Triangle & t)
  {
    std::string waiting;
    for (const Rnet::Arc *arc : {t.ab, t.ab->img, t.bc, t.bc->img, t.ca, t.ca->img})
      waiting += arc->waits ? '1' : '0';
    return waiting;
  }
}

// Each arc of the residual network gets its cost with margin: a mirror,
// that of the opposite of the cost of its image
TEST(CancelOrClose, EachArcGetsItsCostWithMargin)
{
  Triangle t({1, 0.5, 0.1}, {1, 0.5, -0.2}, {1, 0.5, 1e13});
  EXPECT_TRUE(t.ab->margin_cost == cost_with_margin(0.1));
  EXPECT_TRUE(t.ab->img->margin_cost == cost_with_margin(-0.1));
  EXPECT_TRUE(t.bc->margin_cost == cost_with_margin(-0.2));
  EXPECT_TRUE(t.bc->img->margin_cost == cost_with_margin(0.2));
  EXPECT_TRUE(t.ca->img->margin_cost == cost_with_margin(-1e13));
  EXPECT_TRUE(t.none_is_closed());
  const netcost_detail::Margin_Cost<Rnet> cost;
  EXPECT_TRUE(cost(t.ca) == cost_with_margin(1e13));
}

// A negative cycle with slack is cancelled: the slack goes along it, the
// arc that it fills is closed, and the mirrors, which get it, open
TEST(CancelOrClose, ANegativeCycleWithSlackIsCancelled)
{
  Triangle t({1, 0.25, -1}, {1, 0.5, -1}, {1, 0, -1});
  t.bc->img->closed = t.ca->img->closed = true;
  EXPECT_EQ(cancel_or_close(t.rnet, t.forward()), Cycle_Fate::Cancelled);
  EXPECT_EQ(t.ab->flow, 0.75);
  EXPECT_EQ(t.bc->flow, 1);
  EXPECT_EQ(t.ca->flow, 0.5);
  EXPECT_EQ(net_detail::residual_room(t.ab->img), 0.75);
  EXPECT_EQ(net_detail::residual_room(t.bc->img), 1);
  EXPECT_TRUE(t.bc->closed);  // it has nothing left
  EXPECT_FALSE(t.ab->closed or t.ca->closed);
  EXPECT_FALSE(t.ab->img->closed or t.bc->img->closed or t.ca->img->closed);

  // And back, through the mirrors, whose costs are the opposite ones: the
  // flows of 1 and of 0.5 bound it, and the arcs that it empties open
  Triangle u({1, 1, 1}, {1, 0.5, 1}, {1, 0.75, 1});
  u.bc->closed = true;
  EXPECT_EQ(cancel_or_close(u.rnet, u.backward()), Cycle_Fate::Cancelled);
  EXPECT_EQ(u.ab->flow, 0.5);
  EXPECT_EQ(u.bc->flow, 0);
  EXPECT_EQ(u.ca->flow, 0.25);
  EXPECT_TRUE(u.bc->img->closed);
  EXPECT_FALSE(u.ab->img->closed or u.ca->img->closed);
  EXPECT_FALSE(u.ab->closed or u.bc->closed or u.ca->closed);
}

// A cycle whose costs do not add up below zero, with their margins, is
// refused: no flow moves, and its arc with the least left is closed, and
// waits, so that the next search does not find the cycle again
TEST(CancelOrClose, ACycleThatIsNotNegativeIsRefused)
{
  for (const double sign : {1.0, -1.0})
    {
      // a -> b has 0.5 left, b -> c 0.25 and c -> a 0.75; their mirrors,
      // 0.5, 0.75 and 0.25
      Triangle t({1, 0.5, sign * 0.1}, {1, 0.75, sign * 0.2}, {1, 0.25, sign * -0.3});
      EXPECT_EQ(cancel_or_close(t.rnet, t.forward()), Cycle_Fate::Refused) << sign;
      EXPECT_EQ(closed_of(t), "001000") << sign;
      EXPECT_EQ(waiting_of(t), "001000") << sign;
      EXPECT_EQ(cancel_or_close(t.rnet, t.backward()), Cycle_Fate::Refused) << sign;
      EXPECT_EQ(closed_of(t), "001001") << sign;
      EXPECT_EQ(waiting_of(t), "001001") << sign;
      EXPECT_TRUE(t.ab->flow == 0.5 and t.bc->flow == 0.75 and t.ca->flow == 0.25);

      // An arc and its mirror
      Path<Rnet> there_and_back(t.rnet, t.a);
      there_and_back.append(t.ab);
      there_and_back.append(t.ab->img);
      EXPECT_EQ(cancel_or_close(t.rnet, there_and_back), Cycle_Fate::Refused) << sign;
      EXPECT_EQ(closed_of(t), "101001") << sign;  // the first of the two, which have as much left
      EXPECT_EQ(waiting_of(t), "101001") << sign;
      EXPECT_EQ(t.ab->flow, 0.5);
    }
  Triangle positive({1, 0.5, 1}, {1, 0.5, 1}, {1, 0.75, 1});
  EXPECT_EQ(cancel_or_close(positive.rnet, positive.forward()), Cycle_Fate::Refused);
  EXPECT_EQ(closed_of(positive), "000010");
  EXPECT_EQ(waiting_of(positive), "000010");
}

// The margin is that of the costs of the cycle: 4 epsilons of 0.6 are
// 9.6 units of the last place of 0.3, and the costs -0.1, -0.2 and 0.3
// add up to half a unit below zero
TEST(CancelOrClose, TheMarginIsThatOfTheCostsOfTheCycle)
{
  constexpr double unit = 0x1p-54;
  Triangle within({1, 0, -0.1}, {1, 0, -0.2}, {1, 0, 0.3 - 9 * unit});
  EXPECT_EQ(cancel_or_close(within.rnet, within.forward()), Cycle_Fate::Refused);
  EXPECT_EQ(within.ab->flow, 0);

  Triangle beyond({1, 0, -0.1}, {1, 0, -0.2}, {1, 0, 0.3 - 10 * unit});
  EXPECT_EQ(cancel_or_close(beyond.rnet, beyond.forward()), Cycle_Fate::Cancelled);
  EXPECT_EQ(beyond.ab->flow, 1);
}

// The least slack that is pushed is above 4 epsilons of the largest flow
// of the arcs of the cycle, here the 1 of a -> b: at it, nothing moves,
// and the arc that has no more left is closed
TEST(CancelOrClose, ASlackWithinTheRoundingOfTheFlowsClosesItsArc)
{
  EXPECT_EQ(netcost_detail::least_push(1.0), 4 * eps);
  EXPECT_EQ(netcost_detail::least_push(0.0), 0);
  EXPECT_EQ(netcost_detail::least_push(1e13), 4 * eps * 1e13);

  Triangle at({1e6, 1, -1}, {4 * eps, 0, -1}, {1, 0, -1});
  at.bc->img->closed = true;
  EXPECT_EQ(cancel_or_close(at.rnet, at.forward()), Cycle_Fate::Closed);
  EXPECT_TRUE(at.ab->flow == 1 and at.bc->flow == 0 and at.ca->flow == 0);
  EXPECT_TRUE(at.bc->closed);
  EXPECT_FALSE(at.ab->closed or at.ca->closed);
  EXPECT_TRUE(at.bc->img->closed);  // nothing was pushed: it got nothing
  EXPECT_FALSE(at.ab->img->closed or at.ca->img->closed);
  EXPECT_EQ(waiting_of(at), "001000");  // the arc that the cycle closed waits

  const double above_it = std::nextafter(4 * eps, 1.0);
  Triangle above({1e6, 1, -1}, {above_it, 0, -1}, {1, 0, -1});
  above.bc->img->closed = above.bc->img->waits = true;
  EXPECT_EQ(cancel_or_close(above.rnet, above.forward()), Cycle_Fate::Cancelled);
  EXPECT_EQ(above.bc->flow, above_it);
  EXPECT_EQ(above.ca->flow, above_it);
  EXPECT_GT(above.ab->flow, 1);
  EXPECT_TRUE(above.bc->closed);
  EXPECT_FALSE(above.bc->img->closed);
  EXPECT_EQ(waiting_of(above), "001000");  // and no other, nor the mirror that got the push

  // Through the mirrors, the flows are those of their images: a flow of
  // 2 epsilons beside two of 1 is not pushed back
  Triangle back({1, 1, 1}, {2 * eps, 2 * eps, 1}, {1, 1, 1});
  EXPECT_EQ(cancel_or_close(back.rnet, back.backward()), Cycle_Fate::Closed);
  EXPECT_TRUE(back.ab->flow == 1 and back.bc->flow == 2 * eps and back.ca->flow == 1);
  EXPECT_TRUE(back.bc->img->closed);
  EXPECT_FALSE(back.ab->img->closed or back.ca->img->closed);

  // And alone, with no other flow in its cycle, it is
  Triangle alone({1, 1e-300, 1}, {1, 1e-300, 1}, {1, 1e-300, 1});
  EXPECT_EQ(cancel_or_close(alone.rnet, alone.backward()), Cycle_Fate::Cancelled);
  EXPECT_TRUE(alone.ab->flow == 0 and alone.bc->flow == 0 and alone.ca->flow == 0);
}

// The filter of the searches leaves out an arc that is closed, and one
// with nothing left
TEST(CancelOrClose, ASearchLeavesOutTheClosedArcs)
{
  Triangle t({1, 0.5, 1}, {1, 1, 1}, {1, 0, 1});
  const netcost_detail::Open_Filt<Rnet> open(t.a);
  EXPECT_TRUE(open(t.ab) and open(t.ab->img));
  EXPECT_FALSE(open(t.bc));  // full
  EXPECT_TRUE(open(t.bc->img));
  EXPECT_TRUE(open(t.ca));
  EXPECT_FALSE(open(t.ca->img));  // its image has no flow
  t.ab->closed = t.bc->img->closed = true;
  EXPECT_FALSE(open(t.ab) or open(t.bc->img));
  EXPECT_TRUE(open(t.ab->img));
  EXPECT_FALSE(netcost_detail::Open_Filt<Rnet>()(t.ab));
}

namespace
{
  // Those arcs after open_below() of `level`, all of them open before,
  // or all closed by a cycle
  std::string closed_below(Triangle & t, const double level, const bool before = false)
  {
    for (Rnet::Arc *arc : {t.ab, t.ab->img, t.bc, t.bc->img, t.ca, t.ca->img})
      arc->closed = arc->waits = before;
    netcost_detail::open_below(t.rnet, level);
    return closed_of(t);
  }
}

// A search of the canceling among the flows that do not round a push of
// `level` leaves out the arcs beside a flow that rounds it, and those
// with no more left than the rounding of their own flow; the others are
// open, but for those that were closed and have less than `level` left
TEST(CancelOrClose, ASearchByLevelsOpensTheArcsOfTheSmallerFlows)
{
  // a -> b without flow, with 1 left, whose mirror has nothing; b -> c
  // with a flow of 2, which rounds 8 epsilons, and 1.5 left; c -> a with
  // a flow of 2^50, which rounds 1, and 2 left
  Triangle t({1, 0, 1}, {3.5, 2, 1}, {0x1p50 + 2, 0x1p50, 1});
  EXPECT_EQ(closed_of(t), "000000");  // an arc is born open
  EXPECT_EQ(netcost_detail::flow_beside(t.bc), 2);
  EXPECT_EQ(netcost_detail::flow_beside(t.bc->img), 2);
  EXPECT_EQ(netcost_detail::flow_beside(t.ab->img), 0);
  EXPECT_EQ(netcost_detail::flow_beside(t.ca->img), 0x1p50);

  EXPECT_EQ(closed_below(t, inf), "010000");
  EXPECT_EQ(closed_below(t, 2.0), "010000");
  EXPECT_EQ(closed_below(t, std::nextafter(1.0, 2.0)), "010000");
  EXPECT_EQ(closed_below(t, 1.0), "010011");
  EXPECT_EQ(closed_below(t, 0.5), "010011");
  EXPECT_EQ(closed_below(t, std::nextafter(8 * eps, 1.0)), "010011");
  EXPECT_EQ(closed_below(t, 8 * eps), "011111");
  EXPECT_EQ(closed_below(t, 1e-300), "011111");

  // An arc that was closed waits for the level of what it has left: 1
  // in a -> b, 1.5 in b -> c, and 2 in its mirror and in c -> a
  EXPECT_EQ(closed_below(t, inf, true), "111111");
  EXPECT_EQ(closed_below(t, std::nextafter(2.0, 3.0), true), "111110");
  EXPECT_EQ(closed_below(t, 2.0, true), "111000");
  EXPECT_EQ(closed_below(t, std::nextafter(1.5, 2.0), true), "111000");
  EXPECT_EQ(closed_below(t, 1.5, true), "110000");
  EXPECT_EQ(closed_below(t, std::nextafter(1.0, 2.0), true), "110000");
  EXPECT_EQ(closed_below(t, 1.0, true), "010011");
  EXPECT_EQ(closed_below(t, 8 * eps, true), "011111");
  EXPECT_EQ(waiting_of(t), "111111");  // the marks stay

  // Those that a level closes for their flows do not wait: they are open
  // again in a search of a level above. One that waits is open in a
  // search of a level of no more than what it has left, and closed again
  // in one above
  EXPECT_EQ(closed_below(t, 8 * eps), "011111");
  EXPECT_EQ(waiting_of(t), "000000");
  netcost_detail::open_below(t.rnet, inf);
  EXPECT_EQ(closed_of(t), "010000");
  t.bc->waits = true;
  netcost_detail::open_below(t.rnet, 0.5);
  EXPECT_EQ(closed_of(t), "010011");  // b -> c has 1.5 left
  netcost_detail::open_below(t.rnet, std::nextafter(1.5, 2.0));
  EXPECT_EQ(closed_of(t), "011000");
  netcost_detail::open_below(t.rnet, 1.5);
  EXPECT_EQ(closed_of(t), "010000");
  netcost_detail::open_below(t.rnet, inf);
  EXPECT_EQ(closed_of(t), "011000");
  EXPECT_EQ(waiting_of(t), "001000");

  // With no more left than the rounding of its flow, an arc is closed at
  // every level; with a place more, it is not
  Triangle residue({1, 0, 1}, {3.5, 2, 1}, {0x1p50 + 1, 0x1p50, 1});
  EXPECT_EQ(closed_below(residue, inf), "010010");
  Triangle more({1, 0, 1}, {3.5, 2, 1}, {0x1p50 + 1.25, 0x1p50, 1});
  EXPECT_EQ(closed_below(more, inf), "010000");
}

// Whether a flow of the network rounds a push between two others, both
// of them included: here the flows are 0, 2 and 2^50, which round 0, 8
// epsilons and 1
TEST(CancelOrClose, AFlowRoundsAPushBetweenTwoOthers)
{
  using netcost_detail::has_flow_that_rounds;
  Triangle t({1, 0, 1}, {3.5, 2, 1}, {0x1p50 + 2, 0x1p50, 1});
  EXPECT_TRUE(has_flow_that_rounds(t.rnet, 0.0, 0.0));
  EXPECT_FALSE(has_flow_that_rounds(t.rnet, std::nextafter(0.0, 1.0), std::nextafter(8 * eps, 0.0)));
  EXPECT_TRUE(has_flow_that_rounds(t.rnet, 8 * eps, 8 * eps));
  EXPECT_TRUE(has_flow_that_rounds(t.rnet, std::nextafter(0.0, 1.0), 8 * eps));
  EXPECT_TRUE(has_flow_that_rounds(t.rnet, 8 * eps, 0.5));
  EXPECT_FALSE(has_flow_that_rounds(t.rnet, std::nextafter(8 * eps, 1.0), std::nextafter(1.0, 0.0)));
  EXPECT_TRUE(has_flow_that_rounds(t.rnet, 0.5, 1.0));
  EXPECT_TRUE(has_flow_that_rounds(t.rnet, 1.0, inf));
  EXPECT_FALSE(has_flow_that_rounds(t.rnet, std::nextafter(1.0, 2.0), inf));
}

namespace
{
  // What a push of 4 along a triangle whose arcs had a flow of `had`
  // does, in a search of `level`, beside a flow of `far` in another arc,
  // if it is not zero: which arcs wait after it, and the level that it
  // asks for. The mirrors had `had` left, and have 4 more; b -> c has
  // nothing left, and waits; the other two arcs have 8
  std::pair<std::string, double> after_a_push(const double level, const double far, const double had = 0)
  {
    Triangle t({12 + had, had, -1}, {4 + had, had, -1}, {12 + had, had, -1});
    if (far > 0)
      create_residual_arc(t.rnet, t.a, t.b, 0x1p60, far, 1.0);
    EXPECT_EQ(cancel_or_close(t.rnet, t.forward(), level), Cycle_Fate::Cancelled);
    EXPECT_EQ(t.bc->flow, 4 + had);
    EXPECT_EQ(closed_of(t), "001000") << level << ' ' << far;  // a mirror that waits has as much left as the level
    return {waiting_of(t), raised_by_the_last};
  }

  const std::pair<std::string, double> no_search_above{"001000", 0};
}

// A search by levels leaves out the flows that round a push of its
// level, and a push of it may open the way of a cycle through them,
// which no search of a lower level finds. Through a mirror that gets
// more than the level, if a flow rounds something between what the
// mirror had and what it has: a cycle through that flow could not pass.
// The mirror waits then, and the push asks for a search of the level of
// what it has
TEST(CancelOrClose, APushOpensAMirrorToACycleOfLargerFlows)
{
  const std::pair<std::string, double> of_4{"011101", 4}, of_6{"011101", 6};

  // The mirrors had nothing, and have 4: a flow of 2^49 rounds 0.5, and
  // one of 2^52, 4
  EXPECT_EQ(after_a_push(0.5, 0), no_search_above);  // no flow rounds as much
  EXPECT_EQ(after_a_push(0.5, std::nextafter(0x1p49, 0.0)), no_search_above);  // it is of the search
  EXPECT_EQ(after_a_push(0.5, 0x1p49), of_4);
  EXPECT_EQ(after_a_push(0.5, 0x1p50), of_4);
  EXPECT_EQ(after_a_push(0.5, 0x1p52), of_4);
  EXPECT_EQ(after_a_push(0.5, std::nextafter(0x1p52, inf)), no_search_above);  // it rounds what the mirror has

  // A mirror with no more than the level is of the search itself: it
  // waits, as the flows that the search leaves out round what it has
  const std::pair<std::string, double> of_none{"011101", 0};
  EXPECT_EQ(after_a_push(4.0, 0x1p52), of_none);
  EXPECT_EQ(after_a_push(std::nextafter(4.0, 0.0), 0x1p52), of_4);
  EXPECT_EQ(after_a_push(inf, 0x1p50), no_search_above);  // which leaves no flow out

  // The mirrors had 2, and have 6: a cycle through a flow that rounds
  // less than 2 could pass before. What they had is taken a rounding of
  // what they have below, 24 epsilons: 2^51 - 6 rounds that
  EXPECT_EQ(after_a_push(0.5, 0x1p50, 2), no_search_above);
  EXPECT_EQ(after_a_push(0.5, 0x1p51 - 8, 2), no_search_above);
  EXPECT_EQ(after_a_push(0.5, 0x1p51 - 6, 2), of_6);
  EXPECT_EQ(after_a_push(0.5, 0x1p51, 2), of_6);
  EXPECT_EQ(after_a_push(0.5, 0x3p51, 2), of_6);
  EXPECT_EQ(after_a_push(0.5, std::nextafter(0x3p51, inf), 2), no_search_above);
}

// The mirror of an arc with no bound has no bound before the push either:
// it opens the way of no cycle. A push of 4 along the mirrors of the
// triangle, beside a flow that rounds 1: that of a -> b, whose capacity
// is infinity, asked for a search of all the flows again. The others had
// 8 left, which no flow rounds
TEST(CancelOrClose, APushAgainstAnArcWithNoBoundOpensNoWay)
{
  for (const double cap : {12.0, inf})
    {
      Triangle t({cap, 4, 1}, {12, 4, 1}, {12, 4, 1});
      create_residual_arc(t.rnet, t.a, t.b, 0x1p60, 0x1p50, 1.0);
      EXPECT_EQ(cancel_or_close(t.rnet, t.backward(), 0.5), Cycle_Fate::Cancelled) << cap;
      EXPECT_EQ(t.ab->flow, 0) << cap;
      EXPECT_EQ(waiting_of(t), "010101") << cap;  // the arcs of the cycle have nothing left
      EXPECT_EQ(raised_by_the_last, 0) << cap;
    }
}

// And through an arc whose flow the push takes among those that the
// search leaves out: a -> b, from 2^50 - 2, which rounds less than 1, to
// 2^50, which rounds it. The arc and its mirror are closed, as the
// search does with such a flow, and the push asks for a search of a
// level above that rounding. No mirror waits: none had less than a flow
// rounds
TEST(CancelOrClose, APushTakesAFlowOutOfItsSearch)
{
  for (const double level : {0.5, 1.0, std::nextafter(1.0, 2.0), 4.0, inf})
    {
      Triangle t({0x1p50 + 10, 0x1p50 - 2, -1}, {12, 10, -1}, {20, 10, -1});
      EXPECT_EQ(cancel_or_close(t.rnet, t.forward(), level), Cycle_Fate::Cancelled) << level;
      EXPECT_EQ(t.ab->flow, 0x1p50) << level;
      EXPECT_EQ(waiting_of(t), "001000") << level;  // b -> c has nothing left
      EXPECT_EQ(closed_of(t), level <= 1 ? "111000" : "001000") << level;
      EXPECT_EQ(raised_by_the_last, level <= 1 ? 1 + 4 * eps : 0) << level;
    }
}

// The level that a push asks for is the largest of those that its arcs
// ask for, whatever their order in the cycle. The mirror of a -> b, the
// first one, has 10 after a push of 4, and a flow that rounds 8 could
// not pass through the 6 that it had; the other two mirrors have 4, and
// a flow rounds 1
TEST(CancelOrClose, APushAsksForTheLargestLevelOfItsArcs)
{
  {
    Triangle t({18, 6, -1}, {4, 0, -1}, {12, 0, -1});
    create_residual_arc(t.rnet, t.a, t.b, 0x1p60, 0x1p53, 1.0);
    create_residual_arc(t.rnet, t.a, t.b, 0x1p60, 0x1p50, 1.0);
    EXPECT_EQ(cancel_or_close(t.rnet, t.forward(), 0.5), Cycle_Fate::Cancelled);
    EXPECT_EQ(waiting_of(t), "011101");
    EXPECT_EQ(closed_of(t), "001000");
    EXPECT_EQ(raised_by_the_last, 10);
  }

  // And c -> a, the last arc, goes from 2^50 - 4, which rounds less than
  // 1, to 2^50: it asks for a level above 1, and the mirror of a -> b,
  // for 10. The mirror of b -> c waits by that flow, which rounds 1
  Triangle t({18, 6, -1}, {4, 0, -1}, {0x1p50 + 10, 0x1p50 - 4, -1});
  create_residual_arc(t.rnet, t.a, t.b, 0x1p60, 0x1p53, 1.0);
  EXPECT_EQ(cancel_or_close(t.rnet, t.forward(), 1.0), Cycle_Fate::Cancelled);
  EXPECT_EQ(t.ca->flow, 0x1p50);
  EXPECT_EQ(waiting_of(t), "011100");
  EXPECT_EQ(closed_of(t), "001011");
  EXPECT_EQ(raised_by_the_last, 10);
}

// After a push of a search by levels, an arc or a mirror of the cycle
// with no more left than the level waits: the flows that the search
// leaves out round it, and a cycle through one of them would only close
// it. With less than the level, it is closed, until the search of what
// it has left. Here a -> b and c -> a are left with 2, b -> c with
// nothing, and each mirror with 4
TEST(CancelOrClose, AfterAPushOfALevelTheArcsWithNoMoreLeftWait)
{
  struct Case
  {
    double level;
    const char *waiting, *closed;
  };
  for (const auto & [level, waiting, closed] :
       {Case{0.5, "001000", "001000"}, Case{std::nextafter(2.0, 0.0), "001000", "001000"},
        Case{2.0, "101010", "001000"}, Case{std::nextafter(2.0, 3.0), "101010", "101010"},
        Case{std::nextafter(4.0, 0.0), "101010", "101010"}, Case{4.0, "111111", "101010"},
        Case{std::nextafter(4.0, 5.0), "111111", "111111"},
        Case{inf, "001000", "001000"}})  // which leaves no flow out
    {
      Triangle t({6, 0, -1}, {4, 0, -1}, {6, 0, -1});
      EXPECT_EQ(cancel_or_close(t.rnet, t.forward(), level), Cycle_Fate::Cancelled) << level;
      EXPECT_EQ(waiting_of(t), waiting) << level;
      EXPECT_EQ(closed_of(t), closed) << level;
      EXPECT_EQ(raised_by_the_last, 0) << level;
    }

  // Without a push, no arc waits for the level: b -> c has 4 epsilons
  // left, beside a flow of 1, and waits; c -> a, with 1 left, stays open
  // in a search of 2
  Triangle t({1e6, 1, -1}, {4 * eps, 0, -1}, {1, 0, -1});
  EXPECT_EQ(cancel_or_close(t.rnet, t.forward(), 2.0), Cycle_Fate::Closed);
  EXPECT_EQ(waiting_of(t), "001000");
  EXPECT_EQ(closed_of(t), "001000");
  EXPECT_EQ(raised_by_the_last, 0);
}

// An arc that waits keeps its mark when a cycle through it is cancelled,
// or closes other arcs: it is closed again if it has less than the level
// left, and if not, by a search of a level above. A mirror that waited
// and gets the push, to more than the level, loses it
TEST(CancelOrClose, AnArcOfTheCycleThatWaitsKeepsItsMark)
{
  for (const double level : {0.5, 1.0})
    {
      Triangle t({6, 0, -1}, {4, 0, -1}, {6, 0, -1});
      t.ca->waits = t.ab->img->waits = t.ab->img->closed = true;
      EXPECT_EQ(cancel_or_close(t.rnet, t.forward(), level), Cycle_Fate::Cancelled) << level;
      EXPECT_EQ(waiting_of(t), "001010") << level;
      EXPECT_EQ(closed_of(t), "001000") << level;  // c -> a has 2 left
      EXPECT_EQ(raised_by_the_last, 0) << level;
    }

  // Nothing is pushed: b -> c has 4 epsilons left, beside a flow of 1
  for (const double level : {0.5, 1.0, std::nextafter(1.0, 2.0)})
    {
      Triangle t({1e6, 1, -1}, {4 * eps, 0, -1}, {1, 0, -1});
      t.ca->waits = t.bc->img->waits = t.bc->img->closed = true;
      EXPECT_EQ(cancel_or_close(t.rnet, t.forward(), level), Cycle_Fate::Closed) << level;
      EXPECT_EQ(waiting_of(t), "001110") << level;
      EXPECT_EQ(closed_of(t), level <= 1 ? "001100" : "001110") << level;  // c -> a has 1 left
      EXPECT_EQ(raised_by_the_last, 0) << level;
    }
}

// What the search of the next level is for: the most that is left, below
// this level, in an arc that waits, with more left than the rounding of
// its flow
TEST(CancelOrClose, TheNextLevelIsTheMostLeftInAnArcThatACycleClosed)
{
  using netcost_detail::largest_waiting_room;
  Triangle t({1, 0, 1}, {3.5, 2, 1}, {0x1p50 + 2, 0x1p50, 1});
  EXPECT_EQ(closed_below(t, inf), "010000");
  EXPECT_EQ(largest_waiting_room(t.rnet, inf), 0);  // the mirror of a -> b is closed, and does not wait
  EXPECT_EQ(closed_below(t, 8 * eps), "011111");
  EXPECT_EQ(largest_waiting_room(t.rnet, inf), 0);  // nor those that a level closes for their flows

  t.ab->waits = t.bc->waits = t.ca->waits = true;  // with 1, 1.5 and 2 left
  EXPECT_EQ(largest_waiting_room(t.rnet, inf), 2);
  EXPECT_EQ(largest_waiting_room(t.rnet, std::nextafter(2.0, 3.0)), 2);
  EXPECT_EQ(largest_waiting_room(t.rnet, 2.0), 1.5);
  EXPECT_EQ(largest_waiting_room(t.rnet, std::nextafter(1.5, 2.0)), 1.5);
  EXPECT_EQ(largest_waiting_room(t.rnet, 1.5), 1);
  EXPECT_EQ(largest_waiting_room(t.rnet, std::nextafter(1.0, 2.0)), 1);
  EXPECT_EQ(largest_waiting_room(t.rnet, 1.0), 0);
  t.ab->waits = false;
  EXPECT_EQ(largest_waiting_room(t.rnet, 1.5), 0);
  EXPECT_EQ(largest_waiting_room(t.rnet, 2.0), 1.5);
  t.bc->waits = false;
  t.bc->img->waits = true;  // with a flow of 2 to give back
  EXPECT_EQ(largest_waiting_room(t.rnet, 2.0), 0);
  EXPECT_EQ(largest_waiting_room(t.rnet, 3.0), 2);

  // An arc with no more left than the rounding of its flow gives no level
  Triangle residue({1, 0, 1}, {3.5, 2, 1}, {0x1p50 + 1, 0x1p50, 1});
  EXPECT_EQ(closed_below(residue, inf), "010010");
  residue.ca->waits = true;
  EXPECT_EQ(largest_waiting_room(residue.rnet, inf), 0);
}

namespace
{
  using Weighted = List_Digraph<Graph_Node<int>, Graph_Arc<long long>>;

  // The weight of an arc as a sum in twice the precision
  struct Wide_Weight
  {
    using Distance_Type = Wide;
    Wide operator ()(Weighted::Arc *arc) const noexcept { return wide_of(arc->get_info()); }
  };

  using Exact_Paths = Bellman_Ford<Weighted>;
  using Wide_Paths = Bellman_Ford<Weighted, Wide_Weight>;

  // The distance of each node of g from start, after `paint` of a
  // Bellman_Ford of type BF, as an integer; -1 for a node without a path
  template <class BF>
  Array<long long> distances(Weighted & g, Weighted::Node *start, bool (BF::*paint)(Weighted::Node *))
  {
    BF paths(g);
    EXPECT_FALSE((paths.*paint)(start));
    Array<long long> result;
    for (Weighted::Node_Iterator it(g); it.has_curr(); it.next_ne())
      try
        {
          if constexpr (std::is_same_v<BF, Wide_Paths>)
            result.append(integer_of(paths.get_distance(it.get_curr())));
          else
            result.append(paths.get_distance(it.get_curr()));
        }
      catch (const std::domain_error &)
        {
          result.append(-1LL);
        }
    return result;
  }
}

// Bellman_Ford over sums in twice the precision, which asks them before
// each sum whether it can relax, gives the distances that it gives over
// the integers: weights of magnitudes 2^55 apart, whose rounded parts tie
TEST(WideSum, BellmanFordGivesTheDistancesOfTheIntegers)
{
  std::mt19937 rng(3);
  size_t reached = 0;
  for (int trial = 0; trial < 300; ++trial)
    {
      Weighted g;
      Array<Weighted::Node *> nodes;
      const size_t n = 2 + rng() % 8;
      for (size_t i = 0; i < n; ++i)
        nodes.append(g.insert_node(static_cast<int>(i)));
      for (size_t k = n + rng() % (3 * n); k > 0; --k)
        if (const size_t src = rng() % n, tgt = rng() % n; src != tgt)
          g.insert_arc(nodes(src), nodes(tgt), (static_cast<long long>(rng() % 3) << 55) + 1 + rng() % 40);

      const auto exact = distances<Exact_Paths>(g, nodes(0), &Exact_Paths::paint_spanning_tree);
      EXPECT_EQ(distances<Wide_Paths>(g, nodes(0), &Wide_Paths::paint_spanning_tree), exact) << trial;
      EXPECT_EQ(distances<Wide_Paths>(g, nodes(0), &Wide_Paths::faster_paint_spanning_tree), exact) << trial;
      exact.for_each([&reached](const long long distance) { reached += distance > 0; });
    }
  EXPECT_GT(reached, 500u);
}

namespace
{
  // A class of distances with what Bellman_Ford asked of one before it
  // refused the distances that are not finite, and no more: the sum,
  // also in place, the order, the equality and the limits of a number,
  // with an infinity. With its opposite too if Opposite
  template <bool Opposite>
  struct Plain_Distance
  {
    double value = 0;

    constexpr Plain_Distance(const double v = 0) noexcept : value(v) {}
    constexpr Plain_Distance operator -() const noexcept requires Opposite { return -value; }
    Plain_Distance & operator +=(const Plain_Distance & d) noexcept
    {
      value += d.value;
      return *this;
    }
    friend constexpr Plain_Distance operator +(const Plain_Distance & a, const Plain_Distance & b) noexcept
    {
      return a.value + b.value;
    }
    friend constexpr bool operator <(const Plain_Distance & a, const Plain_Distance & b) noexcept
    {
      return a.value < b.value;
    }
    friend constexpr bool operator ==(const Plain_Distance & a, const Plain_Distance & b) noexcept
    {
      return a.value == b.value;
    }
  };

  // The weight of an arc of a graph G as a distance of that class
  template <class G, bool Opposite>
  struct Plain_Weight
  {
    using Distance_Type = Plain_Distance<Opposite>;
    Distance_Type operator ()(typename G::Arc *arc) const noexcept { return static_cast<double>(arc->get_info()); }
  };

  template <typename T> concept Has_Opposite = requires (const T & d) { -d; };
  template <typename T> concept Has_Above = requires (const T & d) { d > d; };
}

// The limits of Plain_Distance: those of a double
template <bool Opposite>
struct std::numeric_limits<Plain_Distance<Opposite>> : std::numeric_limits<double>
{
  static constexpr Plain_Distance<Opposite> max() noexcept { return std::numeric_limits<double>::max(); }
  static constexpr Plain_Distance<Opposite> lowest() noexcept { return std::numeric_limits<double>::lowest(); }
  static constexpr Plain_Distance<Opposite> infinity() noexcept { return std::numeric_limits<double>::infinity(); }
};

namespace
{
  // A graph of 2 to 8 nodes in which a path from the first node, which
  // it gives first, reaches every one, with weights from 1 to 40, of
  // magnitudes 2^55 apart if `far`; one in four is below zero if
  // `negative`
  Array<Weighted::Node *> random_weighted(Weighted & g, std::mt19937 & rng, const bool far, const bool negative)
  {
    Array<Weighted::Node *> nodes;
    const size_t n = 2 + rng() % 7;
    auto weight = [&rng, far, negative]
      {
        const long long positive = (static_cast<long long>(far ? rng() % 3 : 0) << 55) + 1 + rng() % 40;
        return negative and rng() % 4 == 0 ? -positive : positive;
      };
    for (size_t i = 0; i < n; ++i)
      nodes.append(g.insert_node(static_cast<int>(i)));
    for (size_t i = 0; i + 1 < n; ++i)
      g.insert_arc(nodes(i), nodes(i + 1), weight());
    for (size_t k = rng() % (2 * n); k > 0; --k)
      if (const size_t src = rng() % n, tgt = rng() % n; src != tgt)
        g.insert_arc(nodes(src), nodes(tgt), weight());
    return nodes;
  }

  // What every public member of the Bellman_Ford of the weights Distance
  // says of g from start, as text. Over the integers and over their sums
  // in twice the precision, which are exact, the comparisons are the
  // same, and so is what each member gives
  template <class Distance>
  std::string all_of(Weighted & g, Weighted::Node *start)
  {
    using BF = Bellman_Ford<Weighted, Distance>;
    std::string out;
    auto add = [&out](const char *name, const long long value)
      {
        out += name;
        out += '=';
        out += std::to_string(value);
        out += ' ';
      };
    auto integer = [](const typename Distance::Distance_Type & distance)
      {
        if constexpr (std::is_same_v<typename Distance::Distance_Type, Wide>)
          return integer_of(distance);
        else if constexpr (requires { distance.value; })
          return static_cast<long long>(distance.value);
        else
          return distance;
      };
    auto add_path = [&add](const char *name, const Path<Weighted> & path)
      {
        long long weight = 0;
        path.for_each_arc([&weight](Weighted::Arc *arc) { weight += arc->get_info(); });
        add(name, weight);
        add("of", static_cast<long long>(path.size()));
      };

    add("has from", BF(g).has_negative_cycle(start));
    add("has", BF(g).has_negative_cycle());
    Path<Weighted> cycle(g);
    add("test from", BF(g).test_negative_cycle(start, cycle));
    add_path("cycle", cycle);
    add("test", BF(g).test_negative_cycle(cycle));
    add_path("cycle", cycle);
    add_path("tested from", BF(g).test_negative_cycle(start));
    add_path("tested", BF(g).test_negative_cycle());
    add_path("searched from", BF(g).search_negative_cycle(start));
    add_path("searched", BF(g).search_negative_cycle());
    add_path("searched by steps from", std::get<0>(BF(g).search_negative_cycle(start, 0.4, 1)));
    add_path("searched by steps", std::get<0>(BF(g).search_negative_cycle(0.4, 1)));
    add("functor", Bellman_Ford_Negative_Cycle<Weighted, Distance>()(g, cycle));
    add_path("cycle", cycle);
    add("functor from", Bellman_Ford_Negative_Cycle<Weighted, Distance>()(g, start, cycle));
    add_path("cycle", cycle);

    try
      {
        long long sum = 0;
        BF(g).compute_nodes_weights().for_each([&sum, &integer](const auto & pair) { sum += integer(pair.second); });
        add("weights", sum);
      }
    catch (const std::domain_error &)
      {
        out += "weights throw ";
      }

    for (const bool faster : {false, true})
      {
        BF paths(g);
        const bool negative = faster ? paths.faster_paint_spanning_tree(start) : paths.paint_spanning_tree(start);
        add("painted", negative);
        if (negative)
          continue;
        add("arcs of the tree", static_cast<long long>(paths.extract_min_spanning_tree().size()));
        for (Weighted::Node_Iterator it(g); it.has_curr(); it.next_ne())
          {
            add("distance", integer(paths.get_distance(it.get_curr())));
            if (it.get_curr() == start)
              continue;
            Path<Weighted> path(g);
            add("by path", integer(paths.get_min_path(it.get_curr(), path)));
            add_path("path", path);
          }
        Weighted tree;
        paths.build_tree(tree);
        add("nodes of the tree", static_cast<long long>(tree.get_num_nodes()));
        add("arcs of the tree", static_cast<long long>(tree.get_num_arcs()));
      }
    return out;
  }
}

// Every public member of Bellman_Ford takes the sums in twice the
// precision, and gives what it gives over the integers: the path to a
// node, which adds up its weights in place, did not compile. A path from
// the first node reaches every node; a third of the graphs have weights
// below zero
TEST(WideSum, EveryMemberOfBellmanFordGivesWhatItGivesOverTheIntegers)
{
  std::mt19937 rng(7);
  size_t with_cycle = 0, without = 0;
  for (int trial = 0; trial < 240; ++trial)
    {
      Weighted g;
      const auto nodes = random_weighted(g, rng, true, trial % 3 == 0);
      const std::string exact = all_of<Dft_Dist<Weighted>>(g, nodes(0));
      EXPECT_EQ(all_of<Wide_Weight>(g, nodes(0)), exact) << trial;
      ++(exact.find("painted=1") == std::string::npos ? without : with_cycle);
    }
  EXPECT_GT(with_cycle, 20u) << with_cycle;
  EXPECT_GT(without, 150u) << without;
}

// A class of distances of the user needs no more than Bellman_Ford asked
// of one before it refused the distances that are not finite: with the
// sum, the order and the equality alone, every public member compiles,
// and gives what it gives over the integers. To refuse those distances
// it asked for `>` and for the opposite, and such a class did not
// compile. The weights are small, so that the doubles add them up
// without rounding
TEST(WideSum, EveryMemberOfBellmanFordTakesAClassWithTheSumAndTheOrderAlone)
{
  static_assert(not Has_Opposite<Plain_Distance<false>> and Has_Opposite<Plain_Distance<true>>);
  static_assert(not Has_Above<Plain_Distance<false>> and not Has_Above<Plain_Distance<true>>);
  std::mt19937 rng(11);
  size_t with_cycle = 0, without = 0;
  for (int trial = 0; trial < 120; ++trial)
    {
      Weighted g;
      const auto nodes = random_weighted(g, rng, false, trial % 3 == 0);
      const std::string exact = all_of<Dft_Dist<Weighted>>(g, nodes(0));
      EXPECT_EQ((all_of<Plain_Weight<Weighted, false>>(g, nodes(0))), exact) << trial;
      EXPECT_EQ((all_of<Plain_Weight<Weighted, true>>(g, nodes(0))), exact) << trial;
      ++(exact.find("painted=1") == std::string::npos ? without : with_cycle);
    }
  EXPECT_GT(with_cycle, 10u) << with_cycle;
  EXPECT_GT(without, 75u) << without;
}

namespace
{
  using Floating = List_Digraph<Graph_Node<int>, Graph_Arc<double>>;

  // The weight of an arc, a double, as a sum in twice the precision
  struct Wide_Double
  {
    using Distance_Type = Wide;
    Wide operator ()(Floating::Arc *arc) const noexcept { return Wide(arc->get_info()); }
  };
}

// A distance of -infinity is refused over the sums in twice the
// precision as over the doubles: below it nothing relaxes, and a
// negative cycle beyond it would not be seen. So is one of a class of
// the user with an infinity, if the class has the opposite to compare
// it with; of a class without it nothing more is asked, and its
// distances are not looked at, as before
TEST(WideSum, BellmanFordRefusesADistanceOfMinusInfinity)
{
  Floating g;
  auto s = g.insert_node(0), a = g.insert_node(1), b = g.insert_node(2);
  g.insert_arc(s, a, -inf);
  g.insert_arc(a, b, 1.0);
  g.insert_arc(b, a, -2.0);
  EXPECT_THROW(Bellman_Ford<Floating>(g).has_negative_cycle(s), std::domain_error);
  EXPECT_THROW((Bellman_Ford<Floating, Wide_Double>(g).has_negative_cycle(s)), std::domain_error);
  EXPECT_THROW((Bellman_Ford<Floating, Wide_Double>(g).paint_spanning_tree(s)), std::domain_error);

  using With_Opposite = Bellman_Ford<Floating, Plain_Weight<Floating, true>>;
  using Without = Bellman_Ford<Floating, Plain_Weight<Floating, false>>;
  EXPECT_THROW(With_Opposite(g).has_negative_cycle(s), std::domain_error);
  EXPECT_THROW(With_Opposite(g).has_negative_cycle(), std::domain_error);
  EXPECT_THROW(With_Opposite(g).paint_spanning_tree(s), std::domain_error);
  EXPECT_THROW(With_Opposite(g).faster_paint_spanning_tree(s), std::domain_error);
  EXPECT_NO_THROW(Without(g).has_negative_cycle(s));
  EXPECT_NO_THROW(Without(g).has_negative_cycle());
  EXPECT_NO_THROW(Without(g).paint_spanning_tree(s));
  EXPECT_NO_THROW(Without(g).faster_paint_spanning_tree(s));
}

namespace
{
  using Paths_Net = Net_Cost_Graph<Net_Cost_Node<Empty_Class>, Net_Cost_Arc<Empty_Class, double>>;

  // The infos of the nodes of a network, each with values of its own in
  // every field, as the caller of ssp_init_potentials() may have them
  template <class Net>
  struct Node_Infos
  {
    Net & net;
    Array<SSP_Node_Info<double>> infos;

    explicit Node_Infos(Net & network) : net(network), infos(net.vsize(), SSP_Node_Info<double>{})
    {
      size_t i = 0;
      for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        {
          auto & info = infos(i);
          info.potential = 3;
          info.distance = 7.5 + static_cast<double>(i);
          info.in_tree = i % 2 == 0;
          info.parent_arc = &infos;
          info.parent_node = &info;
          info.forward = i % 2 == 1;
          NODE_COOKIE(it.get_curr_ne()) = &infos(i++);
        }
    }

    ~Node_Infos()
    {
      for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        NODE_COOKIE(it.get_curr_ne()) = nullptr;
    }

    // Whether each info has what it got, but for its potential; and that
    // too, if `potentials`
    bool are_as_given(const bool potentials) const
    {
      for (size_t i = 0; i < infos.size(); ++i)
        {
          const auto & info = infos(i);
          if (info.distance != 7.5 + static_cast<double>(i) or info.in_tree != (i % 2 == 0)
              or info.parent_arc != &infos or info.parent_node != &info or info.forward != (i % 2 == 1)
              or (potentials and info.potential != 3))
            return false;
        }
      return true;
    }
  };
}

// The first potentials of the successive shortest paths, for a floating
// flow, are the plain sums of the costs down the tree of the least
// paths: the reduced cost of each arc of that tree is zero, exactly.
// They were the least costs with their margins, by which those reduced
// costs were below zero: Dijkstra takes them as zero, and lost what they
// added up to along a path. Nor are they the sums in twice the
// precision, rounded: down to w, -0.1, -0.2 and -0.3 add up to
// -0.6000000000000001 one after another, and to -0.6 at once, a place
// above, by which the reduced cost of the last arc was not zero. Each
// node keeps what its info had, where the search keeps its own while it
// runs
TEST(WideSum, TheFirstPotentialsArePlainSumsDownTheLeastPaths)
{
  Paths_Net net;
  auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), t = net.insert_node();
  auto sa = net.insert_arc(s, a, 1.0, -0.1);
  auto ab = net.insert_arc(a, b, 1.0, -0.2);
  auto sb = net.insert_arc(s, b, 1.0, 1e13);
  auto bt = net.insert_arc(b, t, 1.0, 0.7);
  // the residual of an arc with flow lowers w
  auto w = net.insert_node();
  auto wb = net.insert_arc(w, b, 1.0, 0.3);
  wb->flow = 1;
  Node_Infos<Paths_Net> infos(net);

  EXPECT_TRUE(ssp_init_potentials(net, s));

  EXPECT_TRUE(infos.are_as_given(false));
  // s and t are at 0, as each node starts there: nothing lowers them
  EXPECT_EQ(ssp_info<Paths_Net>(s).potential, 0);
  EXPECT_EQ(ssp_info<Paths_Net>(t).potential, 0);
  EXPECT_EQ(ssp_info<Paths_Net>(a).potential, -0.1);
  EXPECT_EQ(ssp_info<Paths_Net>(b).potential, -0.1 + -0.2);
  EXPECT_EQ(ssp_info<Paths_Net>(w).potential, -0.1 + -0.2 - 0.3);
  EXPECT_EQ(ssp_info<Paths_Net>(w).potential, -0.6000000000000001);
  EXPECT_EQ((Wide(-0.1) + Wide(-0.2) + Wide(-0.3)).hi, -0.6);
  EXPECT_EQ(reduced_cost(net, sa, true), 0);
  EXPECT_EQ(reduced_cost(net, ab, true), 0);
  EXPECT_EQ(reduced_cost(net, wb, false), 0);
  EXPECT_GT(reduced_cost(net, sb, true), 0);
  EXPECT_GT(reduced_cost(net, bt, true), 0);
}

// The tree is that of the least paths of the costs as they are, and not
// with the margins of their rounding, which beside far costs are as
// large as the small ones. From d to q through e, the costs -2^50 and
// 2^50 - 2.5 add up to -2.5, and with their margins, 1 each, to -0.5: t,
// after an arc of cost 1 from q, hangs from it at -1.5, and by the
// margins it did not, as -0.5 + 1 is not below zero. It stayed at 0,
// with q at -2.5: the reduced costs of the two arcs from q to t were
// -1.5 and -0.5
TEST(WideSum, TheFirstPotentialsAreTheLeastPathsOfTheCostsAsTheyAre)
{
  constexpr double far = 0x1p50;
  Paths_Net net;
  auto p = net.insert_node(), d = net.insert_node(), e = net.insert_node(), q = net.insert_node(),
    t = net.insert_node();
  auto pq = net.insert_arc(p, q, 1.0, 0.0);
  auto pd = net.insert_arc(p, d, 1.0, 4.5);
  auto de = net.insert_arc(d, e, 1.0, -far);
  auto eq = net.insert_arc(e, q, 1.0, far - 2.5);
  auto dear = net.insert_arc(q, t, 1.0, 2.0);
  auto cheap = net.insert_arc(q, t, 1.0, 1.0);
  Node_Infos<Paths_Net> infos(net);

  EXPECT_TRUE(ssp_init_potentials(net, p));

  EXPECT_TRUE(infos.are_as_given(false));
  EXPECT_EQ(ssp_info<Paths_Net>(p).potential, 0);
  EXPECT_EQ(ssp_info<Paths_Net>(d).potential, 0);
  EXPECT_EQ(ssp_info<Paths_Net>(e).potential, -far);
  EXPECT_EQ(ssp_info<Paths_Net>(q).potential, -2.5);
  EXPECT_EQ(ssp_info<Paths_Net>(t).potential, -1.5);
  EXPECT_EQ(reduced_cost(net, de, true), 0);
  EXPECT_EQ(reduced_cost(net, eq, true), 0);
  EXPECT_EQ(reduced_cost(net, cheap, true), 0);
  EXPECT_EQ(reduced_cost(net, dear, true), 1);
  EXPECT_EQ(reduced_cost(net, pq, true), 2.5);
  EXPECT_EQ(reduced_cost(net, pd, true), 4.5);
}

// A cycle whose costs add up below zero by their rounding alone is not
// negative: 0.3, -0.2 and -0.1, whose doubles add up to -2.8e-17. The
// passes over the costs do not settle around it, each one lowers its
// nodes by that, and the costs have no tree of least paths: the tree is
// that of the costs with their margins, with which the cycle adds up
// above zero, and the potential of each node, the sum down it of each
// cost with its margin. The reduced cost of an arc of the tree is below
// zero by the margin of its cost, and that of another arc is above it.
// A full arc leaves its mirror alone, from w to m: m hangs from w, at
// the opposite of its cost with the margin of that. The potentials were
// those that the passes left: b, which no arc lowers but round the
// cycle, was at -3 * 2^-55
TEST(WideSum, TheFirstPotentialsAroundACycleOfRoundingAreTheSumsOfTheCostsWithTheirMargins)
{
  Paths_Net net;
  auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), c = net.insert_node(),
    t = net.insert_node(), m = net.insert_node(), w = net.insert_node();
  auto sa = net.insert_arc(s, a, 1.0, 1.0);
  auto ab = net.insert_arc(a, b, 1.0, 0.3);
  auto bc = net.insert_arc(b, c, 1.0, -0.2);
  auto ca = net.insert_arc(c, a, 1.0, -0.1);
  auto ct = net.insert_arc(c, t, 1.0, -1.0);
  auto mw = net.insert_arc(m, w, 1.0, 0.7);
  mw->flow = 1.0;
  Node_Infos<Paths_Net> infos(net);

  EXPECT_TRUE(ssp_init_potentials(net, s));

  EXPECT_TRUE(infos.are_as_given(false));
  auto potential = [](Paths_Net::Node *p) { return ssp_info<Paths_Net>(p).potential; };
  auto with_margin = [](const double cost) { return cost_with_margin(cost).hi; };
  EXPECT_EQ(potential(s), 0);
  EXPECT_EQ(potential(b), 0);  // 0.3 with its margin takes the cycle above zero: nothing goes round it
  EXPECT_EQ(potential(c), with_margin(-0.2));
  EXPECT_EQ(potential(a), with_margin(-0.2) + with_margin(-0.1));
  EXPECT_EQ(potential(t), with_margin(-0.2) + with_margin(-1.0));
  EXPECT_EQ(potential(w), 0);
  EXPECT_EQ(potential(m), with_margin(-0.7));
  for (auto arc : {bc, ca, ct, mw})  // those of the tree; twice the margin, for the rounding of the sums
    {
      const double reduced = reduced_cost(net, arc, arc != mw);
      EXPECT_LE(reduced, 0) << arc->cost;
      EXPECT_GE(reduced, -8 * eps * std::abs(arc->cost)) << arc->cost;
    }
  EXPECT_LT(reduced_cost(net, bc, true), 0);
  EXPECT_GT(reduced_cost(net, sa, true), 0);
  EXPECT_GT(reduced_cost(net, ab, true), 0);
}

// Beside such a cycle, the potentials of the other nodes are the sums
// of the costs with their margins too, which for a far cost of 2^50 is
// 1. The way to q through the far costs adds up to -2.5 and, with their
// margins, to -0.5: q hangs from p, at -2 with its margin. No reduced
// cost is below zero by more than the margin of its own cost: those of
// the tree, by it, and the first far arc, by 1. Down that tree, the
// plain sums of the costs left the arcs out of it below zero by the
// margins of the far ones, and the sums that the passes left were no
// sums down a tree
TEST(WideSum, BesideACycleOfRoundingNoReducedCostIsBelowZeroByMoreThanTheMarginOfItsCost)
{
  constexpr double far = 0x1p50;
  Paths_Net net;
  auto p = net.insert_node(), d = net.insert_node(), e = net.insert_node(), q = net.insert_node(),
    t = net.insert_node(), x = net.insert_node(), y = net.insert_node(), z = net.insert_node();
  auto pq = net.insert_arc(p, q, 1.0, -2.0);
  auto pd = net.insert_arc(p, d, 1.0, 4.5);
  auto de = net.insert_arc(d, e, 1.0, -far);
  auto eq = net.insert_arc(e, q, 1.0, far - 2.5);
  auto dear = net.insert_arc(q, t, 1.0, 2.0);
  auto cheap = net.insert_arc(q, t, 1.0, 1.0);
  net.insert_arc(x, y, 1.0, 0.3);
  net.insert_arc(y, z, 1.0, -0.2);
  net.insert_arc(z, x, 1.0, -0.1);
  Node_Infos<Paths_Net> infos(net);

  EXPECT_TRUE(ssp_init_potentials(net, p));

  EXPECT_TRUE(infos.are_as_given(false));
  auto potential = [](Paths_Net::Node *node) { return ssp_info<Paths_Net>(node).potential; };
  EXPECT_EQ(potential(p), 0);
  EXPECT_EQ(potential(d), 0);
  EXPECT_EQ(potential(e), -far + 1);
  EXPECT_EQ(potential(q), -2 + 0x1p-49);
  EXPECT_EQ(potential(t), -1 + 3 * 0x1p-50);
  EXPECT_EQ(potential(y), 0);  // nothing goes round the cycle
  EXPECT_EQ(potential(z), cost_with_margin(-0.2).hi);
  EXPECT_EQ(potential(x), cost_with_margin(-0.2).hi + cost_with_margin(-0.1).hi);
  EXPECT_EQ(reduced_cost(net, de, true), -1);
  EXPECT_EQ(reduced_cost(net, pq, true), -0x1p-49);
  EXPECT_EQ(reduced_cost(net, cheap, true), -0x1p-50);
  EXPECT_EQ(reduced_cost(net, eq, true), 0.5 - 0x1p-49);
  EXPECT_EQ(reduced_cost(net, dear, true), 1 - 0x1p-50);
  EXPECT_EQ(reduced_cost(net, pd, true), 4.5);
}

// The least paths of a chain of n nodes take n - 1 passes when a pass
// sees its arcs from the last one to the first: each pass leaves one
// node more at its least path. A pass fewer left the last node above
// it, which the pass that tells a cycle below zero took for one
TEST(WideSum, TheFirstPotentialsOfAChainTakeAllThePasses)
{
  constexpr size_t n = 6;
  for (const bool last_first : {false, true})
    {
      Paths_Net net;
      Paths_Net::Node *nodes[n];
      for (auto & p : nodes)
        p = net.insert_node();
      for (size_t k = 0; k + 1 < n; ++k)
        {
          const size_t i = last_first ? n - 2 - k : k;
          net.insert_arc(nodes[i], nodes[i + 1], 1.0, -0.1);
        }
      Node_Infos<Paths_Net> infos(net);

      ASSERT_TRUE(ssp_init_potentials(net, nodes[0])) << last_first;

      EXPECT_TRUE(infos.are_as_given(false)) << last_first;
      double sum = 0;
      for (size_t i = 0; i < n; ++i, sum += -0.1)
        EXPECT_EQ(ssp_info<Paths_Net>(nodes[i]).potential, sum) << last_first << ' ' << i;
    }
}

// A negative cycle, also one that only the residual of an arc with flow
// closes, is no tree: the first potentials say so, and each node keeps
// the potential that it had
TEST(WideSum, TheFirstPotentialsOfANegativeCycleAreNotGiven)
{
  for (const bool through_a_residual : {false, true})
    {
      Paths_Net net;
      auto s = net.insert_node(), a = net.insert_node(), b = net.insert_node(), t = net.insert_node();
      net.insert_arc(s, a, 1.0, 0.0);
      net.insert_arc(a, b, 1.0, 0.3);
      if (through_a_residual)
        net.insert_arc(a, b, 1.0, 0.4)->flow = 1;  // b -> a at -0.4
      else
        net.insert_arc(b, a, 1.0, -0.4);
      net.insert_arc(b, t, 1.0, 0.0);
      Node_Infos<Paths_Net> infos(net);
      EXPECT_FALSE(ssp_init_potentials(net, s)) << through_a_residual;
      EXPECT_TRUE(infos.are_as_given(true)) << through_a_residual;
    }

  // A cycle that the pass after the last one alone tells: the arcs of
  // the cycle x -> y -> x, of costs 1 and -2, are read before those of
  // the path that lowers x in each pass, c -> d -> x of costs -10, so
  // that x keeps its arc of the path, and the arcs of the nodes make no
  // cycle
  Paths_Net net;
  auto c = net.insert_node(), d = net.insert_node(), x = net.insert_node(), y = net.insert_node();
  net.insert_arc(y, x, 1.0, -2.0);
  net.insert_arc(x, y, 1.0, 1.0);
  net.insert_arc(d, x, 1.0, -10.0);
  net.insert_arc(c, d, 1.0, -10.0);
  Node_Infos<Paths_Net> infos(net);
  EXPECT_FALSE(ssp_init_potentials(net, c));
  EXPECT_TRUE(infos.are_as_given(true));
}

// A path whose costs add up beyond the type gives a potential that is
// not finite, as that of an integer flow is the bound that it passes:
// ssp_init_potentials() gives it, and successive_shortest_paths() throws
TEST(WideSum, TheFirstPotentialsBeyondTheTypeAreNotFinite)
{
  Paths_Net net;
  auto a = net.insert_node(), b = net.insert_node(), c = net.insert_node();
  net.insert_arc(a, b, 1.0, -0.75 * largest);
  net.insert_arc(b, c, 1.0, -0.75 * largest);
  Node_Infos<Paths_Net> infos(net);
  EXPECT_TRUE(ssp_init_potentials(net, a));
  EXPECT_TRUE(infos.are_as_given(false));
  EXPECT_EQ(ssp_info<Paths_Net>(a).potential, 0);
  EXPECT_EQ(ssp_info<Paths_Net>(b).potential, -0.75 * largest);
  EXPECT_EQ(ssp_info<Paths_Net>(c).potential, -inf);
}

namespace
{
  // A network whose arcs give no source
  struct No_Source : Paths_Net
  {
    Node * get_src_node(Arc *) const
    {
      ah_runtime_error() << "this network gives no source";
      return nullptr;
    }
  };
}

// If something throws while the first potentials are worked out, each
// node has what its info had: the distances stayed at zero
TEST(WideSum, TheFirstPotentialsLeaveTheNodesAsTheyWereIfSomethingThrows)
{
  No_Source net;
  auto s = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, t, 1.0, -1.0);
  Node_Infos<No_Source> infos(net);
  EXPECT_THROW(ssp_init_potentials(net, s), std::runtime_error);
  EXPECT_TRUE(infos.are_as_given(true));
}
