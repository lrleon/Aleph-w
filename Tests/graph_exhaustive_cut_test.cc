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
 * @file graph_exhaustive_cut_test.cc
 * @brief Global minimum cuts on every small multigraph, against brute
 *        force.
 *
 * The weight of a minimum cut of a multigraph is the least, over the
 * splits of its nodes in two nonempty sides, of the weights of the arcs
 * between the sides; the oracle tries them all. Stoer-Wagner runs on
 * every multigraph of up to 3 nodes and 3 arcs, with every assignment of
 * the weights 0 to 2, and of 4 nodes with weights 1; Karger, which counts
 * arcs, on every multigraph of up to 4 nodes and 3 arcs and on random
 * graphs of up to 8 nodes: their cuts must be splits whose arcs
 * between the sides are those they give, of the least weight, or, for
 * Karger with few iterations, a weight that is not less.
 *
 * Stoer-Wagner runs too with arcs that must not be cut, of a weight that a
 * few of them do not add up within its type, or infinite: with every set of
 * the arcs of each graph of such a weight, the cut has the least number of
 * them, and then of the others, but with infinite ones, where every cut with
 * one of them weighs the same; and it throws overflow_error if its weight
 * does not fit in the type. And with the same object after a search that
 * an allocation stopped.
 *
 * The connectivities of tpl_kgraph.H, of arcs and of nodes, and the cut of
 * the former, run on multigraphs with loops and with parallel arcs, some
 * hidden by a filter, against the least number of arcs between two sides,
 * and the least number of nodes whose removal leaves the others apart.
 */

#include <algorithm>
#include <bit>
#include <limits>
#include <new>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <tpl_graph.H>
#include <Stoer_Wagner.H>
#include <Karger.H>
#include <tpl_kgraph.H>
#include <tpl_maxflow.H>

#include "allocation_failure.H"
#include "graph_filter_catalog.H"
#include "graph_harness.H"
#include "graph_oracles.H"

using namespace Aleph;
using namespace graph_harness;
namespace oracle = graph_oracles;
using graph_filters::Hide_Mask;
using graph_filters::Weight_Of;

namespace
{
  /// The weight of a minimum cut of s, with the weights w (1 each if w is
  /// empty), over every split of its nodes; for less than two nodes, 0
  long long min_cut(const Spec & s, const std::vector<long long> & w)
  {
    if (s.n < 2)
      return 0;
    long long best = std::numeric_limits<long long>::max();
    // Node 0 on the first side; the second side is not empty
    for (unsigned long side = 0; side < (1UL << (s.n - 1)); ++side)
      {
        if (side == (1UL << (s.n - 1)) - 1)
          continue;
        auto first = [&] (int x) { return x == 0 or ((side >> (x - 1)) & 1UL) != 0; };
        long long total = 0;
        for (size_t i = 0; i < s.arcs.size(); ++i)
          if (first(s.arcs[i][0]) != first(s.arcs[i][1]))
            total += w.empty() ? 1 : w[i];
        best = std::min(best, total);
      }
    return best;
  }

  /// What is wrong with vs, vt and cut as a cut of s of weight value: the
  /// sides split the nodes, nonempty, and the cut has the arcs between
  /// them, but those of the mask hidden, of that total weight; empty if
  /// nothing
  template <class GT>
  std::string cut_error(const Spec & s, const std::vector<long long> & w,
                        const DynList<typename GT::Node *> & vs,
                        const DynList<typename GT::Node *> & vt,
                        const DynList<typename GT::Arc *> & cut, long long value,
                        const unsigned long hidden = 0)
  {
    std::vector<int> side(size_t(s.n), -1);
    for (int k = 0; k < 2; ++k)
      for (auto it = (k == 0 ? vs : vt).get_it(); it.has_curr(); it.next_ne())
        {
          const int x = num(it.get_curr());
          if (x < 0 or x >= s.n or side[size_t(x)] != -1)
            return "a node is in both sides, or twice";
          side[size_t(x)] = k;
        }
    if (std::count(side.begin(), side.end(), -1) > 0 or vs.is_empty() or vt.is_empty())
      return "the sides do not split the nodes in two";
    std::multiset<int> want, got;
    long long total = 0;
    for (size_t i = 0; i < s.arcs.size(); ++i)
      if (((hidden >> i) & 1UL) == 0 and side[size_t(s.arcs[i][0])] != side[size_t(s.arcs[i][1])])
        {
          want.insert(int(i));
          total += w.empty() ? 1 : w[i];
        }
    for (auto it = cut.get_it(); it.has_curr(); it.next_ne())
      got.insert(num(it.get_curr()));
    if (got != want)
      return "the arcs of the cut are not those between the sides";
    if (total != value)
      return "it says " + std::to_string(value) + " for a cut of " + std::to_string(total);
    return "";
  }

  /// Calls f with each assignment to the arcs of s of weights from lo to
  /// hi
  template <class F>
  void for_each_weighting(Spec s, long long lo, long long hi, F && f)
  {
    s.w.assign(s.arcs.size(), lo);
    while (true)
      {
        f(static_cast<const Spec &>(s));
        size_t i = 0;
        while (i < s.w.size() and s.w[i] == hi)
          s.w[i++] = lo;
        if (i == s.w.size())
          return;
        ++s.w[i];
      }
  }
}

template <class GT>
class ExhaustiveCut : public ::testing::Test {};

TYPED_TEST_SUITE(ExhaustiveCut, Undirected_Kinds);

TYPED_TEST(ExhaustiveCut, StoerWagnerFindsAMinimumCut)
{
  using GT = TypeParam;
  using Dist = Weight_Of<GT, long long>;
  Check cut("Stoer_Wagner_Min_Cut");
  Check weight("Stoer_Wagner_Min_Cut::min_cut_weight()");
  Check few("Stoer_Wagner_Min_Cut on less than two nodes");

  // Every weighting of the graphs of 3 nodes, and the weights 1 on 4
  auto run = [&] (const Spec & s)
        {
          Built<GT> b(s);
          Dist d;
          d.weights = &s.w;
          Stoer_Wagner_Min_Cut<GT, Dist> sw(d);
          const long long want = min_cut(s, s.w);

          if (s.n < 2)
            {
              few.run();
              DynList<typename GT::Node *> vs, vt;
              DynList<typename GT::Arc *> arcs;
              try
                {
                  (void) sw(b.g, vs, vt, arcs);
                  few.fail(s, "cuts a graph of less than two nodes");
                }
              catch (const std::domain_error &) {}
              if (sw.min_cut_weight(b.g) != 0)
                few.fail(s, "min_cut_weight() is not 0");
              return;
            }

          cut.run();
          DynList<typename GT::Node *> vs, vt;
          DynList<typename GT::Arc *> arcs;
          const long long got = sw(b.g, vs, vt, arcs);
          if (auto e = cut_error<GT>(s, s.w, vs, vt, arcs, got); not e.empty())
            cut.fail(s, e);
          else if (got != want)
            cut.fail(s, "a cut of " + std::to_string(got) + ", not " + std::to_string(want));

          weight.run();
          if (const long long w = sw.min_cut_weight(b.g); w != want)
            weight.fail(s, std::to_string(w) + ", not " + std::to_string(want));
        };
  for_each_spec(domain(3, 3), false, [&] (const Spec & spec)
    {
      for_each_weighting(spec, 0, 2, run);
    });
  for_each_spec(domain(4, 3), false, [&] (const Spec & spec)
    {
      for_each_weighting(spec, 1, 1, run);
    });

  cut.expect();
  weight.expect();
  few.expect();
}

namespace
{
  /// Whether Karger takes s: two nodes or more, an arc, no loop, and one
  /// component
  bool karger_takes(const Spec & s)
  {
    return s.n >= 2 and not s.arcs.empty() and not s.has_loop()
      and oracle::components(s) == 1;
  }

  struct Karger_Checks
  {
    Check rejects{"Karger_Min_Cut, what it does not take"};
    Check plain{"Karger_Min_Cut::operator()"};
    Check many{"Karger_Min_Cut::operator(), many iterations"};
    Check size{"Karger_Min_Cut::compute_min_cut_size()"};
    Check fast{"Karger_Min_Cut::fast()"};

    void expect() const
    {
      for (const Check * c : {&rejects, &plain, &many, &size, &fast})
        c->expect();
    }
  };

  template <class GT>
  void check_karger(Karger_Checks & c, const Spec & s)
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    Built<GT> b(s);
    Karger_Min_Cut<GT> karger(seed(735));
    const std::vector<long long> unit;

    if (not karger_takes(s))
      {
        c.rejects.run();
        DynList<Node *> vs, vt;
        DynList<Arc *> cut;
        try
          {
            (void) karger(b.g, vs, vt, cut);
            c.rejects.fail(s, "cuts a graph that it does not take");
          }
        catch (const std::domain_error &) {}
        return;
      }

    const long long want = min_cut(s, unit);

    // Its iterations by default may miss the minimum: the cut must be one
    c.plain.run();
    {
      DynList<Node *> vs, vt;
      DynList<Arc *> cut;
      const long long got = static_cast<long long>(karger(b.g, vs, vt, cut));
      if (auto e = cut_error<GT>(s, unit, vs, vt, cut, got); not e.empty())
        c.plain.fail(s, e);
      else if (got < want)
        c.plain.fail(s, "a cut of " + std::to_string(got) + " under the minimum");
    }

    // Each iteration finds a given minimum cut with a probability of
    // 2 / (n (n - 1)) at least, so that 12 n^2 of them miss it with one
    // under 1e-12 for n <= 8
    const size_t iterations = 12 * size_t(s.n) * size_t(s.n);
    c.many.run();
    {
      DynList<Node *> vs, vt;
      DynList<Arc *> cut;
      const long long got = static_cast<long long>(karger(b.g, vs, vt, cut, iterations));
      if (auto e = cut_error<GT>(s, unit, vs, vt, cut, got); not e.empty())
        c.many.fail(s, e);
      else if (got != want)
        c.many.fail(s, "a cut of " + std::to_string(got) + ", not " + std::to_string(want));
    }

    c.size.run();
    if (const long long got = static_cast<long long>(karger.compute_min_cut_size(b.g, iterations)); got != want)
      c.size.fail(s, std::to_string(got) + ", not " + std::to_string(want));

    c.fast.run();
    {
      DynList<Node *> vs, vt;
      DynList<Arc *> cut;
      const long long got = static_cast<long long>(karger.fast(b.g, vs, vt, cut, 40));
      if (auto e = cut_error<GT>(s, unit, vs, vt, cut, got); not e.empty())
        c.fast.fail(s, e);
      else if (got != want)
        c.fast.fail(s, "a cut of " + std::to_string(got) + ", not " + std::to_string(want));
    }
  }
}

TYPED_TEST(ExhaustiveCut, KargerFindsAMinimumCut)
{
  Karger_Checks c;
  for_each_spec(domain(4, 3), false, [&] (const Spec & s) { check_karger<TypeParam>(c, s); });
  c.expect();
}

TYPED_TEST(ExhaustiveCut, KargerFindsAMinimumCutOfRandomGraphs)
{
  Karger_Checks c;
  std::mt19937 rng(seed(736));
  const int graphs = heavy() ? 1000 : 60;
  for (int k = 0; k < graphs; ++k)
    {
      const int n = 5 + int(rng() % 4);
      Spec s = random_spec(rng, n, n + int(rng() % unsigned(n)), false, false);
      check_karger<TypeParam>(c, s);
    }
  c.expect();
}

// =============================================================================
// Weights that a few arcs do not add up within their type
// =============================================================================

namespace
{
  /// A cut by its arcs: those of the great weight, and the others
  using Counts = std::pair<int, int>;

  /// The least cut of s, of two nodes or more, if an arc of the mask great
  /// weighs more than all the others together
  Counts least_counts(const Spec & s, const unsigned long great)
  {
    Counts best(std::numeric_limits<int>::max(), 0);
    for (unsigned long side = 1; side < (1UL << (s.n - 1)); ++side) // that of node 0 has the bit 0
      {
        Counts here(0, 0);
        for (size_t i = 0; i < s.arcs.size(); ++i)
          if (((side << 1) >> s.arcs[i][0] & 1UL) != ((side << 1) >> s.arcs[i][1] & 1UL))
            ++(((great >> i) & 1UL) != 0 ? here.first : here.second);
        best = std::min(best, here);
      }
    return best;
  }

  /// The arcs of s that are not loops: those of the mask great, and the others
  Counts all_counts(const Spec & s, const unsigned long great)
  {
    Counts r(0, 0);
    for (size_t i = 0; i < s.arcs.size(); ++i)
      if (s.arcs[i][0] != s.arcs[i][1])
        ++(((great >> i) & 1UL) != 0 ? r.first : r.second);
    return r;
  }

  /// The weight of some arcs, if it fits in W
  template <typename W>
  struct Weight_In
  {
    W value = W(0);   ///< the weight, if it fits
    bool fits = true; ///< whether it does
  };

  /// The weight of c, with arcs of weight much and arcs of weight little
  template <typename W>
  Weight_In<W> weight_of(const Counts & c, const W much, const W little)
  {
    Weight_In<W> r;
    if constexpr (std::numeric_limits<W>::has_infinity)
      r.value = c.first > 0 ? much : W(c.second) * little;
    else
      for (int i = 0; i < c.first + c.second and r.fits; ++i)
        {
          const W w = i < c.first ? much : little;
          r.fits = r.value <= std::numeric_limits<W>::max() - w;
          if (r.fits)
            r.value = static_cast<W>(r.value + w);
        }
    return r;
  }

  /// Checks the cuts of s, with every set of its arcs of the weight much,
  /// which must not be cut, and the others of the weight little
  template <class GT, typename W>
  void check_great_weights(Check & c, const Spec & s, const W much, const W little)
  {
    if (s.n < 2)
      return;
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    Built<GT> b(s);
    const std::vector<long long> unit; // std-interop: the oracle takes it
    for (unsigned long great = 0; great < (1UL << s.arcs.size()); ++great)
      {
        std::vector<W> w; // std-interop: Weight_Of reads one
        for (size_t i = 0; i < s.arcs.size(); ++i)
          w.push_back(((great >> i) & 1UL) != 0 ? much : little);
        Weight_Of<GT, W> d;
        d.weights = &w;

        // Integers of 64 bits have to add up, all of them, in their type
        const Counts least = least_counts(s, great);
        Weight_In<W> want = weight_of(least, much, little);
        if (std::is_integral_v<W> and sizeof(W) == sizeof(long long)
            and not weight_of(all_counts(s, great), much, little).fits)
          want.fits = false;

        c.run();
        const std::string which = " with the great weights " + std::to_string(great);
        Stoer_Wagner_Min_Cut<GT, Weight_Of<GT, W>> sw(d);
        DynList<Node *> vs, vt;
        DynList<Arc *> cut;
        vs.append(b.nodes[0]); // they have to go, also if it throws
        vt.append(b.nodes[0]);
        if (not b.arcs.empty())
          cut.append(b.arcs[0]);
        try
          {
            const W got = sw(b.g, vs, vt, cut);
            Counts in_cut(0, 0);
            for (auto it = cut.get_it(); it.has_curr(); it.next_ne())
              ++(((great >> num(it.get_curr())) & 1UL) != 0 ? in_cut.first : in_cut.second);
            // Of the cuts of an infinite weight, any one is of the least weight
            const bool any = std::numeric_limits<W>::has_infinity and least.first > 0 and in_cut.first > 0;
            if (not want.fits)
              c.fail(s, "a cut whose weight does not fit" + which);
            else if (got != want.value or (in_cut != least and not any))
              c.fail(s, "a cut of " + std::to_string(got) + ", not " + std::to_string(want.value) + which);
            else if (auto e = cut_error<GT>(s, unit, vs, vt, cut, static_cast<long long>(cut.size())); not e.empty())
              c.fail(s, e + which);
          }
        catch (const std::overflow_error &)
          {
            if (want.fits)
              c.fail(s, "it throws for a cut of " + std::to_string(want.value) + which);
            else if (not vs.is_empty() or not vt.is_empty() or not cut.is_empty())
              c.fail(s, "it throws and leaves a cut" + which);
          }

        try
          {
            if (const W got = sw.min_cut_weight(b.g); not want.fits or got != want.value)
              c.fail(s, "min_cut_weight() is " + std::to_string(got) + which);
          }
        catch (const std::overflow_error &)
          {
            if (want.fits)
              c.fail(s, "min_cut_weight() throws" + which);
          }
      }
  }

  /// Checks the cuts of s with each of its arcs of the least weight above 0
  /// of a double, of the greatest finite one or of an infinite one
  template <class GT>
  void check_far_weights(Check & c, const Spec & s)
  {
    if (s.n < 2)
      return;
    constexpr double least = std::numeric_limits<double>::denorm_min();
    constexpr double top = std::numeric_limits<double>::max();
    constexpr double inf = std::numeric_limits<double>::infinity();
    constexpr double weights[] = {inf, top, least};
    using Far = std::array<int, 3>; // the arcs of a cut of each of these weights

    Built<GT> b(s);
    unsigned choices = 1;
    for (size_t i = 0; i < s.arcs.size(); ++i)
      choices *= 3;
    for (unsigned choice = 0; choice < choices; ++choice)
      {
        std::vector<double> w; // std-interop: Weight_Of reads one
        std::vector<int> kind; // std-interop: beside it
        for (unsigned rest = choice; w.size() < s.arcs.size(); rest /= 3)
          {
            kind.push_back(int(rest % 3));
            w.push_back(weights[rest % 3]);
          }

        // An arc of a weight is worth more than all those of the next one
        Far fewest = {std::numeric_limits<int>::max(), 0, 0};
        for (unsigned long side = 1; side < (1UL << (s.n - 1)); ++side) // that of node 0 has the bit 0
          {
            Far here = {};
            for (size_t i = 0; i < s.arcs.size(); ++i)
              if (((side << 1) >> s.arcs[i][0] & 1UL) != ((side << 1) >> s.arcs[i][1] & 1UL))
                ++here[size_t(kind[i])];
            fewest = std::min(fewest, here);
          }
        const bool fits = fewest[0] > 0 or fewest[1] < 2;
        const double want = fewest[0] > 0 ? inf : fewest[1] > 0 ? top : fewest[2] * least;

        c.run();
        const std::string which = " with the weights " + std::to_string(choice);
        Weight_Of<GT, double> d;
        d.weights = &w;
        Stoer_Wagner_Min_Cut<GT, Weight_Of<GT, double>> sw(d);
        DynList<typename GT::Node *> vs, vt;
        DynList<typename GT::Arc *> cut;
        try
          {
            const double got = sw(b.g, vs, vt, cut);
            Far in_cut = {};
            for (auto it = cut.get_it(); it.has_curr(); it.next_ne())
              ++in_cut[size_t(kind[size_t(num(it.get_curr()))])];
            // Beside a greater weight, the others are within the rounding
            const bool same = fewest[0] > 0 ? in_cut[0] > 0
              : in_cut[0] == 0 and in_cut[1] == fewest[1] and (fewest[1] > 0 or in_cut[2] == fewest[2]);
            if (not fits)
              c.fail(s, "a cut whose weight does not fit" + which);
            else if (got != want or not same or sw.min_cut_weight(b.g) != want)
              c.fail(s, "a wrong cut" + which);
            else if (auto e = cut_error<GT>(s, {}, vs, vt, cut, static_cast<long long>(cut.size())); not e.empty())
              c.fail(s, e + which);
          }
        catch (const std::overflow_error &)
          {
            if (fits or not vs.is_empty() or not vt.is_empty() or not cut.is_empty())
              c.fail(s, "it throws" + which);
          }
      }
  }

  /// A number of a user, with what Stoer-Wagner asks of a weight, and
  /// without a numeric_limits
  struct Grams
  {
    long long value = 0; ///< how many

    Grams() = default;

    /// v grams
    explicit Grams(const long long v) : value(v) {}

    /// Adds g, which it asks as a variable
    Grams & operator += (Grams & g)
    {
      value += g.value;
      return *this;
    }

    /// Whether it is less than g
    bool operator < (const Grams & g) const { return value < g.value; }

    /// Whether it is greater than g
    bool operator > (const Grams & g) const { return value > g.value; }

    /// Whether it is g
    bool operator == (const Grams & g) const { return value == g.value; }
  };
}

// Three arcs of weight 1e9 add up beyond an int: the cut could be another
// one, of weight 0 or of a negative one. If every cut had an arc of infinite
// weight, that of the minimum one was the greatest finite number, and a side
// was empty
TYPED_TEST(ExhaustiveCut, StoerWagnerDoesNotCutArcsOfAGreatWeight)
{
  using GT = TypeParam;
  Check ints("Stoer_Wagner_Min_Cut in int"), unsigneds("Stoer_Wagner_Min_Cut in unsigned"),
    shorts("Stoer_Wagner_Min_Cut in short"), longs("Stoer_Wagner_Min_Cut in long long"),
    unsigned_longs("Stoer_Wagner_Min_Cut in unsigned long long"), doubles("Stoer_Wagner_Min_Cut in double");
  auto run = [&] (const Spec & s)
    {
      check_great_weights<GT, int>(ints, s, 1000000000, 7);
      check_great_weights<GT, unsigned>(unsigneds, s, 3000000000U, 7);
      check_great_weights<GT, short>(shorts, s, 20000, 7);
      check_great_weights<GT, long long>(longs, s, 4000000000000000000LL, 7);
      check_great_weights<GT, unsigned long long>(unsigned_longs, s, 8000000000000000000ULL, 7);
      check_great_weights<GT, double>(doubles, s, std::numeric_limits<double>::infinity(), 7);
    };
  Domain d = domain(4, 4);
  d.directions = false; // the end from which an arc goes in, and their order, are
  d.reversed = false;   // in the test of the weights that do fit
  for_each_spec(d, false, run);
  // Two triangles, joined by two arcs, and the complete graph of 4 nodes
  run(Spec{6, {{0, 1}, {1, 2}, {2, 0}, {3, 4}, {4, 5}, {5, 3}, {0, 3}, {1, 4}}, {}});
  run(Spec{4, {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}}, {}});
  std::mt19937 rng(seed(738));
  for (int k = heavy() ? 60 : 6; k > 0; --k)
    run(random_spec(rng, 5 + int(rng() % 2), 8, false, false, true));

  for (const Check * c : {&ints, &unsigneds, &shorts, &longs, &unsigned_longs, &doubles})
    c->expect();
}

// Weights of both ends of a double in one graph: divided so that the sums of
// the greatest ones fit, the least ones were 0, and the cut could be another
// one
TYPED_TEST(ExhaustiveCut, StoerWagnerTakesTheLeastWeightsBesideTheGreatestOnes)
{
  Check c("Stoer_Wagner_Min_Cut with weights far apart");
  Domain d = domain(4, 4);
  d.directions = false;
  d.reversed = false;
  for_each_spec(d, false, [&] (const Spec & s) { check_far_weights<TypeParam>(c, s); });
  c.expect();
}

// The first cut was compared with the greatest number of the type, which is
// 0 for a type without a numeric_limits: the cut was always 0
TYPED_TEST(ExhaustiveCut, StoerWagnerTakesAWeightOfAUser)
{
  using GT = TypeParam;
  Check c("Stoer_Wagner_Min_Cut with a weight of a user");
  for_each_spec(domain(3, 3), false, [&] (const Spec & spec)
    {
      if (spec.n < 2)
        return;
      for_each_weighting(spec, 1, 2, [&] (const Spec & s)
        {
          Built<GT> b(s);
          std::vector<Grams> w; // std-interop: Weight_Of reads one
          for (const long long x : s.w)
            w.emplace_back(x);
          Weight_Of<GT, Grams> d;
          d.weights = &w;
          Stoer_Wagner_Min_Cut<GT, Weight_Of<GT, Grams>> sw(d);
          DynList<typename GT::Node *> vs, vt;
          DynList<typename GT::Arc *> cut;
          c.run();
          const long long got = sw(b.g, vs, vt, cut).value;
          if (auto e = cut_error<GT>(s, s.w, vs, vt, cut, got); not e.empty())
            c.fail(s, e);
          else if (got != min_cut(s, s.w) or sw.min_cut_weight(b.g).value != got)
            c.fail(s, "a cut of " + std::to_string(got));
        });
    });
  c.expect();
}

namespace
{
  /// The reading of a scale: 1 as a weight, and another number in another
  /// type
  struct Reading
  {
    /// As a weight
    operator int() const { return 1; }

    /// In another type
    explicit operator long long() const { return 7; }
  };

  /// Weighs each arc with a Reading
  template <class GT>
  struct Scale
  {
    using Distance_Type = int; ///< that of the weights

    /// The weight of an arc
    Reading operator () (typename GT::Arc *) const { return {}; }
  };
}

// A sum of finite weights that overflows is infinite, and not the weight of
// a cut; and the weights are of the type that the distance says, before they
// add up in another one
TYPED_TEST(ExhaustiveCut, StoerWagnerTellsAnInfiniteWeightFromAnOverflow)
{
  using GT = TypeParam;
  using Dist = Weight_Of<GT, double>;
  constexpr double top = std::numeric_limits<double>::max();
  constexpr double inf = std::numeric_limits<double>::infinity();
  struct Case
  {
    Spec s;
    std::vector<double> w; // std-interop: Weight_Of reads one
    double want;           // of the cut, or 0 if it does not fit
  };
  const Case cases[] = {
    {Spec{2, {{0, 1}, {0, 1}}, {}}, {top, top}, 0},
    {Spec{3, {{0, 1}, {1, 2}, {2, 0}}, {}}, {top, top, top}, 0},
    {Spec{3, {{0, 1}, {0, 1}, {1, 2}}, {}}, {top, top, 1}, 1}, // out of the cut
    {Spec{2, {{0, 1}}, {}}, {top}, top},
    {Spec{2, {{0, 1}, {0, 1}}, {}}, {top, inf}, inf},
    {Spec{3, {{0, 1}, {0, 1}, {1, 2}}, {}}, {top, top, inf}, 0}, // the least cut is not that of the infinite arc
    {Spec{3, {{0, 1}, {0, 1}, {1, 2}}, {}}, {top / 2, top / 2, inf}, top},
    {Spec{3, {{0, 1}, {0, 1}, {1, 2}}, {}}, {top / 2, top / 4, inf}, top / 2 + top / 4},
    {Spec{2, {{0, 0}, {0, 1}, {0, 1}}, {}}, {inf, top, top}, 0} // a loop is in no cut
  };
  for (const Case & c : cases)
    {
      SCOPED_TRACE(c.s.str());
      Built<GT> b(c.s);
      Dist d;
      d.weights = &c.w;
      Stoer_Wagner_Min_Cut<GT, Dist> sw(d);
      DynList<typename GT::Node *> vs, vt;
      DynList<typename GT::Arc *> cut;
      if (c.want == 0)
        {
          EXPECT_THROW((void) sw(b.g, vs, vt, cut), std::overflow_error);
          EXPECT_TRUE(vs.is_empty() and vt.is_empty() and cut.is_empty());
          EXPECT_THROW((void) sw.min_cut_weight(b.g), std::overflow_error);
          continue;
        }
      EXPECT_EQ(sw(b.g, vs, vt, cut), c.want);
      EXPECT_EQ(cut_error<GT>(c.s, {}, vs, vt, cut, static_cast<long long>(cut.size())), "");
      EXPECT_EQ(sw.min_cut_weight(b.g), c.want);
    }

  Built<GT> b(Spec{2, {{0, 1}}, {}});
  EXPECT_EQ((Stoer_Wagner_Min_Cut<GT, Scale<GT>>().min_cut_weight(b.g)), 1);

  // Three weights that add up to the greatest number, beside an infinite
  // one: in an order, which the graph can change, the rounding of a sum goes
  // beyond it. The cut may not fit then, but it is not that of the infinite
  // one
  const Spec three{3, {{0, 1}, {0, 1}, {0, 1}, {1, 2}}, {}};
  const double parts[] = {0x1.0000000000001p+1023, 0x1.0000000000001p+1022, 0x1.ffffffffffff6p+1021};
  for (const auto & [i, j, k] : {std::array{0, 1, 2}, std::array{2, 1, 0}, std::array{1, 2, 0}})
    {
      const std::vector<double> w = {parts[i], parts[j], parts[k], inf}; // std-interop: Weight_Of reads one
      Dist d;
      d.weights = &w;
      Built<GT> graph(three);
      Stoer_Wagner_Min_Cut<GT, Dist> sw(d);
      DynList<typename GT::Node *> vs, vt;
      DynList<typename GT::Arc *> cut;
      try
        {
          const double got = sw(graph.g, vs, vt, cut);
          EXPECT_TRUE(got <= top and got > 0x1.ffffffffffffcp+1023) << got; // but for rounding
          EXPECT_EQ(cut.size(), 3u);
        }
      catch (const std::overflow_error &)
        {
          EXPECT_TRUE(vs.is_empty() and vt.is_empty() and cut.is_empty());
        }
    }

  // The least weights with an object whose last search divided the greatest
  // ones, for a cut that does not fit and for an infinite one: they add up as
  // they are
  constexpr double least = std::numeric_limits<double>::denorm_min();
  std::vector<double> w; // std-interop: Weight_Of reads one
  Dist d;
  d.weights = &w;
  Stoer_Wagner_Min_Cut<GT, Dist> sw(d);
  Built<GT> path(Spec{3, {{0, 1}, {0, 1}, {1, 2}}, {}});
  for (const double other : {top, inf})
    {
      w = {top, other, inf};
      if (other == inf)
        EXPECT_EQ(sw.min_cut_weight(path.g), inf);
      else
        EXPECT_THROW((void) sw.min_cut_weight(path.g), std::overflow_error);
      w = {least, least, 3 * least};
      EXPECT_EQ(sw.min_cut_weight(path.g), 2 * least);
    }
}

// The sum of a cut rounds by the order in which the nodes join a phase. With
// the weights as they are, infinite sums tie, and every cut may be infinite;
// divided, they do not, and another order may give a cut that fits: its side is
// the one that this second search finds, and not that of the first one. Here
// only the cut of node 3 may fit, and in some orders of the nodes it does
TYPED_TEST(ExhaustiveCut, StoerWagnerTakesTheSideOfTheSearchThatFindsTheCut)
{
  using GT = TypeParam;
  using Dist = Weight_Of<GT, double>;
  constexpr double top = std::numeric_limits<double>::max();
  constexpr double part = 0x1p+969; // top + part + part is top, but part + part + top is infinite
  const std::vector<double> w = {top, top, top, top / 2, top, top, top, part, part}; // std-interop: Weight_Of reads one
  Dist d;
  d.weights = &w;
  size_t found = 0;
  std::array<int, 5> name = {0, 1, 2, 3, 4};
  do
    {
      Spec s{5, {{0, 1}, {0, 1}, {0, 2}, {0, 2}, {1, 4}, {1, 4}, {1, 3}, {0, 3}, {2, 3}}, {}};
      for (auto & a : s.arcs)
        a = {name[size_t(a[0])], name[size_t(a[1])]};
      SCOPED_TRACE(s.str());
      Built<GT> b(s);
      Stoer_Wagner_Min_Cut<GT, Dist> sw(d);
      DynList<typename GT::Node *> vs, vt;
      DynList<typename GT::Arc *> cut;
      try
        {
          EXPECT_EQ(sw(b.g, vs, vt, cut), top);
          EXPECT_EQ(cut_error<GT>(s, {}, vs, vt, cut, 3), "");
          ++found;
        }
      catch (const std::overflow_error &)
        {
          EXPECT_TRUE(vs.is_empty() and vt.is_empty() and cut.is_empty());
        }
    }
  while (std::next_permutation(name.begin(), name.end()));
  EXPECT_GT(found, 0u);
}

// A search that an allocation stops leaves nodes merged in its object: the
// next one must begin without them, or a side has a node twice
TYPED_TEST(ExhaustiveCut, StoerWagnerSearchesAgainAfterOneWithoutMemory)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";

  using GT = TypeParam;
  using Dist = Weight_Of<GT, long long>;
  // A path of 5 nodes, with its least arc in the middle
  const Spec s{5, {{0, 1}, {1, 2}, {2, 3}, {3, 4}}, {5, 1, 4, 3}};
  Built<GT> b(s);
  Dist d;
  d.weights = &s.w;
  size_t failed = 0;
  for (size_t k = 1; ; ++k)
    {
      ASSERT_LT(k, 100000U) << "it never ends";
      SCOPED_TRACE(testing::Message() << "allocation " << k);
      Stoer_Wagner_Min_Cut<GT, Dist> sw(d);
      DynList<typename GT::Node *> vs, vt;
      DynList<typename GT::Arc *> cut;
      bool thrown = false;
      {
        const Fail_At failing(k);
        try
          {
            (void) sw(b.g, vs, vt, cut);
          }
        catch (const std::bad_alloc &)
          {
            thrown = true;
          }
      }
      const long long got = sw(b.g, vs, vt, cut);
      EXPECT_EQ(got, 1);
      EXPECT_EQ(cut_error<GT>(s, s.w, vs, vt, cut, got), "");
      if (not thrown)
        break;
      ++failed;
    }
  EXPECT_GT(failed, 0U);
}

// =============================================================================
// The connectivities of arcs and of nodes
// =============================================================================

namespace
{
  /// The least number of nodes of s whose removal leaves two or more, and
  /// some without a path between them, over every set of nodes; if no
  /// removal does, the nodes less one, and 0 for less than two nodes
  int node_cut(const Spec & s)
  {
    if (s.n < 2)
      return 0;
    const unsigned long all = (1UL << s.n) - 1;
    int best = s.n - 1;
    for (unsigned long gone = 0; gone < all; ++gone)
      {
        const unsigned long left = all & ~gone;
        const int size = std::popcount(gone);
        if (size >= best or s.n - size < 2)
          continue;
        unsigned long reached = left & (~left + 1); // one of them, and those that it reaches
        for (bool grows = true; grows; )
          {
            grows = false;
            for (const auto & a : s.arcs)
              {
                const unsigned long ends = (1UL << a[0]) | (1UL << a[1]);
                if ((ends & left) == ends and (ends & reached) != 0 and (ends & reached) != ends)
                  {
                    reached |= ends;
                    grows = true;
                  }
              }
          }
        if (reached != left)
          best = size;
      }
    return best;
  }

  struct Connectivity_Checks
  {
    Check arcs{"edge_connectivity()"};
    Check cut{"compute_min_cut()"};
    Check nodes{"vertex_connectivity()"};

    void expect() const
    {
      for (const Check * c : {&arcs, &cut, &nodes})
        c->expect();
    }
  };

  /// Checks the connectivities of s with a filter that hides the arcs of
  /// the mask hidden
  template <class GT>
  void check_connectivities(Connectivity_Checks & c, const Spec & s, const unsigned long hidden = 0)
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    using SA = Hide_Mask<GT>;
    const SA sa{hidden};
    const std::vector<long long> unit; // std-interop: the oracle takes it
    std::vector<int> orig;             // std-interop: without() fills it
    const Spec seen = oracle::without(s, hidden, orig);
    const long long arcs = min_cut(seen, unit);
    const long long nodes = node_cut(seen);
    const std::string which = hidden == 0 ? "" : " with the hidden arcs " + std::to_string(hidden);
    Built<GT> b(s);

    auto run = [&] (Check & check, auto && f)
      {
        check.run();
        try
          {
            f();
          }
        catch (const std::exception & e)
          {
            check.fail(s, std::string("it throws ") + e.what() + which);
          }
      };

    run(c.arcs, [&]
      {
        for (const long long k : {edge_connectivity<GT, Random_Preflow_Maximum_Flow, SA>(b.g, sa),
                                  edge_connectivity<GT, Ford_Fulkerson_Maximum_Flow, SA>(b.g, sa)})
          if (k != arcs)
            c.arcs.fail(s, std::to_string(k) + ", not " + std::to_string(arcs) + which);
      });
    run(c.nodes, [&]
      {
        for (const long long k : {vertex_connectivity<GT, Random_Preflow_Maximum_Flow, SA>(b.g, sa),
                                  vertex_connectivity<GT, Ford_Fulkerson_Maximum_Flow, SA>(b.g, sa)})
          if (k != nodes)
            c.nodes.fail(s, std::to_string(k) + ", not " + std::to_string(nodes) + which);
      });
    run(c.cut, [&]
      {
        DynSetTree<Node *> l, r;
        DynDlist<Arc *> cut;
        const long long k = compute_min_cut<GT, Heap_Preflow_Maximum_Flow, SA>(b.g, l, r, cut, sa);
        DynList<Node *> vs, vt;
        DynList<Arc *> between;
        for (auto it = l.get_it(); it.has_curr(); it.next_ne())
          vs.append(it.get_curr());
        for (auto it = r.get_it(); it.has_curr(); it.next_ne())
          vt.append(it.get_curr());
        for (auto it = cut.get_it(); it.has_curr(); it.next_ne())
          between.append(it.get_curr());
        if (k != arcs)
          c.cut.fail(s, "a cut of " + std::to_string(k) + ", not " + std::to_string(arcs) + which);
        else if (s.n < 2)
          {
            if (vs.size() != size_t(s.n) or not vt.is_empty() or not between.is_empty())
              c.cut.fail(s, "it cuts a graph of less than two nodes" + which);
          }
        else if (auto e = cut_error<GT>(s, unit, vs, vt, between, k, hidden); not e.empty())
          c.cut.fail(s, e + which);
      });
  }

  /// s with m arcs more, each one parallel to one of s or a loop
  Spec with_repeated(std::mt19937 & rng, Spec s, const int m)
  {
    const size_t before = s.arcs.size();
    for (int i = 0; i < m and s.n > 0; ++i)
      if (before > 0 and rng() % 3 != 0)
        {
          auto a = s.arcs[rng() % before];
          if (rng() % 2 == 1)
            std::swap(a[0], a[1]);
          s.arcs.push_back(a);
        }
      else
        {
          const int x = int(rng() % unsigned(s.n));
          s.arcs.push_back({x, x});
        }
    return s;
  }
}

namespace
{
  /// How many flows Counted_Flow has computed
  size_t flows = 0;

  /// A maximum flow that counts its calls
  template <class Net>
  struct Counted_Flow
  {
    /// The maximum flow of net
    typename Net::Flow_Type operator () (Net & net) const
    {
      ++flows;
      return Heap_Preflow_Maximum_Flow<Net>()(net);
    }
  };

  /// The complete graph of n nodes, and another one joined to one of them
  /// by an arc, if tail
  Spec complete(const int n, const bool tail)
  {
    Spec s;
    s.n = tail ? n + 1 : n;
    for (int i = 0; i < n; ++i)
      for (int j = i + 1; j < n; ++j)
        s.arcs.push_back({i, j});
    if (tail)
      s.arcs.push_back({0, n});
    return s;
  }
}

// The sources that are tried are as many as the nodes of the least cut that
// is known, and not all the nodes: the first two of a cycle, with each later
// node that is not a neighbor
TYPED_TEST(ExhaustiveCut, VertexConnectivityTriesFewSources)
{
  using GT = TypeParam;
  auto flows_of = [] (const Spec & s, const long want)
    {
      Built<GT> b(s);
      flows = 0;
      EXPECT_EQ((vertex_connectivity<GT, Counted_Flow>(b.g)), want) << s.str();
      return flows;
    };
  for (int n = 4; n < 10; ++n)
    {
      Spec cycle;
      cycle.n = n;
      for (int i = 0; i < n; ++i)
        cycle.arcs.push_back({i, (i + 1) % n});
      // One pair is of both if they are not neighbors, which hangs on the
      // order in which the graph gives its nodes
      const size_t tried = flows_of(cycle, 2), most = 2 * size_t(n - 3);
      EXPECT_TRUE(tried == most or tried + 1 == most) << tried << " with " << n << " nodes";
      EXPECT_EQ(flows_of(complete(n, false), n - 1), 0u) << n;
      EXPECT_EQ(flows_of(complete(n, true), 1), 0u) << n;
    }
}

// With a node of one neighbor the answer is known before the neighbors of
// each node are listed, which takes the memory of the arcs
TYPED_TEST(ExhaustiveCut, VertexConnectivityOfALeafDoesNotListTheArcs)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";

  using GT = TypeParam;
  const Spec s = complete(40, true); // 781 arcs
  Built<GT> b(s);
  const size_t before = allocations;
  EXPECT_EQ(vertex_connectivity(b.g), 1);
  EXPECT_LT(allocations - before, 100u);
}

// vertex_connectivity() took a parallel arc and a loop for one neighbor
// more, and threw domain_error with some; and a node with loops had arcs
// that separate it
TYPED_TEST(ExhaustiveCut, TheConnectivitiesMatchBruteForce)
{
  using GT = TypeParam;
  Connectivity_Checks c;
  for_each_spec(domain(3, 4), false, [&] (const Spec & s) { check_connectivities<GT>(c, s); });

  std::mt19937 rng(seed(737));
  auto each_way = [&] (const Spec & s)
    {
      check_connectivities<GT>(c, s);
      const Spec more = with_repeated(rng, s, 1 + int(rng() % 6));
      check_connectivities<GT>(c, more);
      if (s.n < 2)
        return;
      // The arcs from here on do not exist for the filter
      Spec hidden = more;
      for (int i = 0; i < 3; ++i)
        hidden.arcs.push_back({int(rng() % unsigned(s.n)), int(rng() % unsigned(s.n))});
      check_connectivities<GT>(c, hidden, 7UL << more.arcs.size());
    };
  for_each_simple_graph(0, mode() == Mode::light ? 4 : 5, false, each_way);
  // Graphs that few nodes separate, all of them before the others: two
  // triangles with a node in common, and two complete graphs of 4 nodes
  // with two in common
  each_way(Spec{5, {{0, 1}, {1, 2}, {2, 0}, {0, 3}, {3, 4}, {4, 0}}, {}});
  each_way(Spec{6, {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}, {0, 4}, {0, 5}, {1, 4}, {1, 5}, {4, 5}}, {}});
  for (int k = heavy() ? 500 : 40; k > 0; --k)
    {
      const int n = 6 + int(rng() % 3);
      each_way(random_spec(rng, n, n + int(rng() % unsigned(n)), false, false, false));
    }
  c.expect();
}
