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
 * @file random_source_test.cc
 * @brief SplitMix64_Rng against its reference, and Random_Source against
 * the generators that it draws from.
 *
 * The numbers of SplitMix64_Rng are compared with those that the
 * `SplittableRandom` of Java, the implementation of its authors, gives for
 * each seed. The draws of a Random_Source are compared with those of a twin
 * generator: a Gsl_Compatible_Rng, which ah_random_test compares with GSL,
 * or a SplitMix64_Rng through the method of each draw, written here as its
 * definition and not as the header writes it. The two methods that give an
 * integer below a bound are run with words of 8 and 16 bits on every
 * number: each integer must come from as many numbers.
 */

#include <gtest/gtest.h>
#include <ah-random.H>
#include <ah_init_guard.H>
#include <tpl_array.H>
#include <tpl_dynSetTree.H>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <random>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>

using namespace Aleph;

namespace
{
  using Engine = Random_Source::Engine;

  // The first numbers of `new SplittableRandom(seed).nextLong()` of Java
  // 21, for each seed
  struct Reference
  {
    std::uint64_t seed;
    std::uint64_t numbers[5];
  };

  constexpr Reference references[] = {
    {0ULL,
     {0xe220a8397b1dcdafULL, 0x6e789e6aa1b965f4ULL, 0x06c45d188009454fULL,
      0xf88bb8a8724c81ecULL, 0x1b39896a51a8749bULL}},
    {1ULL,
     {0x910a2dec89025cc1ULL, 0xbeeb8da1658eec67ULL, 0xf893a2eefb32555eULL,
      0x71c18690ee42c90bULL, 0x71bb54d8d101b5b9ULL}},
    {1234567ULL,
     {0x599ed017fb08fc85ULL, 0x2c73f08458540fa5ULL, 0x883ebce5a3f27c77ULL,
      0x3fbef740e9177b3fULL, 0xe3b8346708cb5ecdULL}},
    {0xffffffffffffffffULL, // the state wraps around in the first number
     {0xe4d971771b652c20ULL, 0xe99ff867dbf682c9ULL, 0x382ff84cb27281e9ULL,
      0x6d1db36ccba982d2ULL, 0xb4a0472e578069aeULL}},
  };

  // The seeds of the tests: 0, which GSL takes as 4357; the ends of the 32
  // bits, and one above them, of which GSL takes the low 32
  constexpr std::uint64_t seeds[] = {0ULL, 1ULL, 12345ULL, 0xfffffffeULL, 0xffffffffULL,
                                     0x100000005ULL, 0xffffffffffffffffULL};

  // The bounds up to 2^32 - 1: the least ones, powers of two and their
  // neighbors, those where half of the numbers are rejected, and the last
  constexpr std::uint64_t bounds[] = {1ULL, 2ULL, 3ULL, 5ULL, 7ULL, 10ULL, 1000ULL,
                                      65535ULL, 65536ULL, 65537ULL, 0x7fffffffULL,
                                      0x80000000ULL, 0x80000001ULL, 0xc0000000ULL,
                                      0xfffffffeULL, 0xffffffffULL};

  // The bounds above 2^32 - 1: the first ones, powers of two and their
  // neighbors, and the last
  constexpr std::uint64_t wide_bounds[] = {0x100000000ULL, 0x100000001ULL, 0x1ffffffffULL,
                                           0x200000000ULL, 0x10000003039ULL,
                                           0x8000000000000000ULL, 0x8000000000000001ULL,
                                           0xffffffffffffffffULL};

  // The number of 32 bits of a source on SplitMix64: the high half
  std::uint32_t high(SplitMix64_Rng & twin)
  {
    return static_cast<std::uint32_t>(twin() >> 32);
  }

  // The integer below n, up to 2^32 - 1, of a source on SplitMix64, as
  // the method of Lemire is defined: the high word of the product by n of
  // the first number whose product has a low word that is not below
  // 2^32 mod n
  std::uint64_t lemire(SplitMix64_Rng & twin, const std::uint64_t n)
  {
    const std::uint64_t rejected = (std::uint64_t{1} << 32) % n;
    while (true)
      {
        const std::uint64_t product = high(twin) * n;
        if ((product & 0xffffffffULL) >= rejected)
          return product >> 32;
      }
  }

  // The least mask of ones that covers n - 1, a bit at a time
  std::uint64_t mask_for(const std::uint64_t n)
  {
    std::uint64_t mask = 0;
    while (mask < n - 1)
      mask = (mask << 1) | 1;
    return mask;
  }

  // The integer below n, above 2^32 - 1: the first number of 64 bits that,
  // under the mask, is below n
  template <class Next64>
  std::uint64_t under_a_mask(Next64 next64, const std::uint64_t n)
  {
    const std::uint64_t mask = mask_for(n);
    while (true)
      if (const std::uint64_t k = next64() & mask; k < n)
        return k;
  }

  // A number of 64 bits of the Mersenne Twister: two of its numbers, the
  // high half first
  std::uint64_t two_words(Gsl_Compatible_Rng & twin)
  {
    const std::uint64_t first = twin();
    const std::uint64_t second = twin();
    return (first << 32) | second;
  }

  // What a method that gives an integer below n does with each number of
  // Word as its first one: how many numbers gave each integer at once,
  // how many were rejected, and how many calls took no number at all
  struct Tally
  {
    Array<size_t> kept;
    size_t rejected = 0;
    size_t without_a_number = 0;
    bool in_range = true;
  };

  template <class Word, class Method>
  Tally tally(Method method, const Word n)
  {
    Tally t{Array<size_t>(static_cast<size_t>(n), size_t{0})};
    const std::uint32_t words = std::uint32_t{1} << std::numeric_limits<Word>::digits;
    for (std::uint32_t first = 0; first < words; ++first)
      {
        // were the first number rejected, the next ones are 0, 1, 2 ...,
        // of which both methods keep one of the first two
        size_t calls = 0;
        std::uint32_t later = 0;
        auto next = [&calls, &later, first] () -> Word
          {
            return static_cast<Word>(calls++ == 0 ? first : later++);
          };
        const Word k = method(next, n);
        if (k >= n)
          {
            t.in_range = false;
            continue;
          }
        if (calls == 0)
          ++t.without_a_number;
        else if (calls == 1)
          ++t.kept(k);
        else
          ++t.rejected;
      }
    return t;
  }

  template <class Word, class Wide>
  void expect_that_bounded_is_exact(const Word n)
  {
    const size_t words = size_t{1} << std::numeric_limits<Word>::digits;
    const Tally t = tally<Word>([] (auto & next, const Word m)
                                {
                                  return random_detail::bounded<Word, Wide>(next, m);
                                }, n);
    ASSERT_TRUE(t.in_range) << "n = " << +n;
    EXPECT_EQ(t.without_a_number, 0u) << "n = " << +n;
    // it rejects the 2^w mod n numbers that are left over, and no more
    EXPECT_EQ(t.rejected, words % n) << "n = " << +n;
    for (size_t k = 0; k < n; ++k)
      ASSERT_EQ(t.kept(k), words / n) << "n = " << +n << ", integer " << k;
  }

  template <class Word>
  void expect_that_masked_is_exact(const Word n)
  {
    const size_t words = size_t{1} << std::numeric_limits<Word>::digits;
    const Tally t = tally<Word>([] (auto & next, const Word m)
                                {
                                  return random_detail::masked<Word>(next, m);
                                }, n);
    ASSERT_TRUE(t.in_range) << "n = " << +n;
    if (n == 1)
      {
        EXPECT_EQ(t.without_a_number, words); // no bit to draw
        return;
      }

    size_t under_the_mask = 1; // the least power of two that is not below n
    while (under_the_mask < n)
      under_the_mask *= 2;
    EXPECT_EQ(t.without_a_number, 0u) << "n = " << +n;
    EXPECT_EQ(t.rejected, words - n * (words / under_the_mask)) << "n = " << +n;
    EXPECT_LT(2 * t.rejected, words) << "n = " << +n; // it keeps more than half
    for (size_t k = 0; k < n; ++k)
      ASSERT_EQ(t.kept(k), words / under_the_mask) << "n = " << +n << ", integer " << k;
  }

  // Whether the counts are those of as many draws among values that are
  // equally likely: their chi-square, which the transformation of Wilson
  // and Hilferty takes to a normal deviate (its cube root, for any number
  // of degrees of freedom), within 6 standard deviations of its mean,
  // which a right generator leaves once in 10^9 times
  ::testing::AssertionResult are_uniform(const Array<size_t> & counts, const size_t draws)
  {
    const double expected = static_cast<double>(draws) / static_cast<double>(counts.size());
    double chi2 = 0;
    for (size_t i = 0; i < counts.size(); ++i)
      {
        const double d = static_cast<double>(counts(i)) - expected;
        chi2 += d * d / expected;
      }
    const double freedom = static_cast<double>(counts.size() - 1);
    const double spread = 2 / (9 * freedom);
    const double deviate = (std::cbrt(chi2 / freedom) - (1 - spread)) / std::sqrt(spread);
    if (std::abs(deviate) <= 6)
      return ::testing::AssertionSuccess();
    return ::testing::AssertionFailure() << "chi-square " << chi2 << " with " << freedom
                                         << " degrees of freedom: " << deviate
                                         << " standard deviations";
  }

  // The state of SplitMix64 that gives a number: mix() undone, step by
  // step, with the inverses modulo 2^64 of its two multipliers
  std::uint64_t unmix(std::uint64_t z)
  {
    z = z ^ (z >> 31) ^ (z >> 62);
    z *= 0x319642b2d24d8ec3ULL; // the inverse of 0x94d049bb133111eb
    z = z ^ (z >> 27) ^ (z >> 54);
    z *= 0x96de1b173f119089ULL; // the inverse of 0xbf58476d1ce4e5b9
    return z ^ (z >> 30) ^ (z >> 60);
  }

  // The seed that the next source built without one takes, which is not
  // taken here: the number that follows, in the SplitMix64 of the process,
  // the one that this call spends. For tests of a thread alone
  std::uint64_t seed_of_the_next_source()
  {
    return SplitMix64_Rng::mix(unmix(random_detail::seed_of_its_own())
                               + SplitMix64_Rng::increment);
  }

  // A source with each engine and the seed s
  Random_Source source_of(const Engine engine, const std::uint64_t s)
  {
    return Random_Source(engine, s);
  }

  constexpr Engine engines[] = {Engine::SplitMix64, Engine::Mersenne_Twister};

  const char * name_of(const Engine engine)
  {
    return engine == Engine::SplitMix64 ? "SplitMix64" : "Mersenne Twister";
  }
} // namespace

// ---------------------------------------------------------------------------
// SplitMix64_Rng
// ---------------------------------------------------------------------------

TEST(SplitMix64Rng, TheNumbersOfItsReference)
{
  for (const Reference & reference : references)
    {
      SplitMix64_Rng g(reference.seed);
      for (const std::uint64_t number : reference.numbers)
        EXPECT_EQ(g(), number) << "seed " << reference.seed;
    }
}

TEST(SplitMix64Rng, TheNumberIsTheMixOfTheStateAdvancedByTheIncrement)
{
  static_assert(SplitMix64_Rng::increment % 2 == 1,
                "an odd increment goes through the 2^64 states");
  for (const Reference & reference : references)
    {
      std::uint64_t state = reference.seed;
      for (const std::uint64_t number : reference.numbers)
        EXPECT_EQ(SplitMix64_Rng::mix(state += SplitMix64_Rng::increment), number);
    }
  EXPECT_EQ(SplitMix64_Rng::mix(0), 0u);
}

TEST(SplitMix64Rng, IsAConstantExpression)
{
  // built, seeded again, drawn from and compared at compile time
  constexpr auto third = [] (const std::uint64_t seed)
    {
      SplitMix64_Rng g;
      g.seed(seed);
      (void) g();
      (void) g();
      return g();
    };
  static_assert(third(0) == 0x06c45d188009454fULL);
  static_assert(third(1234567) == 0x883ebce5a3f27c77ULL);
  static_assert(SplitMix64_Rng() == SplitMix64_Rng(SplitMix64_Rng::default_seed));
  static_assert(not (SplitMix64_Rng(1) == SplitMix64_Rng(2)));
  static_assert(SplitMix64_Rng::min() == 0 and SplitMix64_Rng::max() == ~std::uint64_t{0});
  static_assert(noexcept(std::declval<SplitMix64_Rng &>()()));
  SUCCEED();
}

TEST(SplitMix64Rng, TheDefaultSeedIsZero)
{
  SplitMix64_Rng g, zero(0);
  for (int i = 0; i < 100; ++i)
    ASSERT_EQ(g(), zero());
}

TEST(SplitMix64Rng, SeedingAgainIsAsBuildingWithTheSeed)
{
  SplitMix64_Rng g(31);
  for (int i = 0; i < 100; ++i)
    (void) g();

  for (const Reference & reference : references)
    {
      g.seed(reference.seed);
      EXPECT_EQ(g, SplitMix64_Rng(reference.seed));
      for (const std::uint64_t number : reference.numbers)
        EXPECT_EQ(g(), number) << "seed " << reference.seed;
    }
}

TEST(SplitMix64Rng, ACopyGoesOnWithTheSameNumbers)
{
  SplitMix64_Rng g(31);
  for (int i = 0; i < 100; ++i)
    (void) g();

  SplitMix64_Rng c = g;
  EXPECT_EQ(c, g);
  for (int i = 0; i < 1000; ++i)
    ASSERT_EQ(c(), g());

  (void) c();
  EXPECT_FALSE(c == g);
}

TEST(SplitMix64Rng, FeedsTheStandardLibrary)
{
  static_assert(std::uniform_random_bit_generator<SplitMix64_Rng>);
  static_assert(sizeof(SplitMix64_Rng) == sizeof(std::uint64_t));
  static_assert(std::is_trivially_copyable_v<SplitMix64_Rng>);

  Array<int> v(100, 0), w(100, 0);
  std::iota(v.begin(), v.end(), 0);
  std::iota(w.begin(), w.end(), 0);
  SplitMix64_Rng a(5), b(5);
  std::shuffle(v.begin(), v.end(), a);
  std::shuffle(w.begin(), w.end(), b);
  EXPECT_TRUE(std::equal(v.begin(), v.end(), w.begin()));
  EXPECT_FALSE(std::is_sorted(v.begin(), v.end()));
}

TEST(SplitMix64Rng, ItsBitsAreBalanced)
{
  // each of the 64 bits is set in half of the numbers, within 6 standard
  // deviations: 100000 numbers of a sequence of consecutive seeds too
  const int n = 100000;
  for (const bool consecutive_seeds : {false, true})
    {
      Array<size_t> set(64, size_t{0});
      SplitMix64_Rng g(2026);
      for (int i = 0; i < n; ++i)
        {
          const std::uint64_t x = consecutive_seeds ? SplitMix64_Rng(i)() : g();
          for (int bit = 0; bit < 64; ++bit)
            set(bit) += (x >> bit) & 1;
        }
      for (int bit = 0; bit < 64; ++bit)
        EXPECT_NEAR(static_cast<double>(set(bit)), n / 2.0, 6 * std::sqrt(n / 4.0))
          << "bit " << bit << (consecutive_seeds ? ", consecutive seeds" : "");
    }
}

// ---------------------------------------------------------------------------
// The methods that give an integer below a bound
// ---------------------------------------------------------------------------

TEST(RandomDetail, BoundedIsExactWithEveryBoundOfWordsOf8Bits)
{
  for (unsigned n = 1; n < 256; ++n)
    expect_that_bounded_is_exact<std::uint8_t, std::uint16_t>(static_cast<std::uint8_t>(n));
}

TEST(RandomDetail, BoundedIsExactWithWordsOf16Bits)
{
  // the classes of the bounds: the least ones, powers of two and their
  // neighbors, those that reject near half of the numbers, and the last
  for (const unsigned n : {1u, 2u, 3u, 5u, 10u, 255u, 256u, 257u, 1000u, 32767u, 32768u,
                           32769u, 43691u, 49152u, 65534u, 65535u})
    expect_that_bounded_is_exact<std::uint16_t, std::uint32_t>(static_cast<std::uint16_t>(n));
}

TEST(RandomDetail, MaskedIsExactWithEveryBoundOfWordsOf8Bits)
{
  for (unsigned n = 1; n < 256; ++n)
    expect_that_masked_is_exact<std::uint8_t>(static_cast<std::uint8_t>(n));
}

TEST(RandomDetail, MaskedIsExactWithWordsOf16Bits)
{
  for (const unsigned n : {1u, 2u, 3u, 5u, 10u, 255u, 256u, 257u, 1000u, 32767u, 32768u,
                           32769u, 43691u, 49152u, 65534u, 65535u})
    expect_that_masked_is_exact<std::uint16_t>(static_cast<std::uint16_t>(n));
}

TEST(RandomDetail, TheSeedsOfTheirOwnAreNumbersOfOneSplitMix64)
{
  // each one is the next number of a SplitMix64 of the process: the
  // difference of the states of two consecutive ones is the increment
  // (mix() is a bijection, which unmix() undoes by its definition)
  ASSERT_EQ(0x94d049bb133111ebULL * 0x319642b2d24d8ec3ULL, 1u);
  ASSERT_EQ(0xbf58476d1ce4e5b9ULL * 0x96de1b173f119089ULL, 1u);
  for (const Reference & reference : references)
    ASSERT_EQ(unmix(reference.numbers[0]), reference.seed + SplitMix64_Rng::increment);

  std::uint64_t before = unmix(random_detail::seed_of_its_own());
  for (int i = 0; i < 1000; ++i)
    {
      const std::uint64_t state = unmix(random_detail::seed_of_its_own());
      ASSERT_EQ(state - before, SplitMix64_Rng::increment) << "at " << i;
      before = state;
    }
}

TEST(RandomDetail, WhatSeedsTheSplitMix64OfTheProcessChangesWithTheClocks)
{
  // asked again and again, it changes as soon as a clock ticks: so does
  // it from a run of the program to another
  const std::uint64_t first = random_detail::entropy_of_the_run();
  bool changed = false;
  for (long i = 0; i < 100000000L and not changed; ++i)
    changed = random_detail::entropy_of_the_run() != first;
  EXPECT_TRUE(changed);
}

TEST(RandomDetail, TheSplitMix64OfTheProcessDoesNotStartFromAFixedState)
{
  // were it seeded with 0, its state would be the increment times the
  // few seeds that the program has taken; a right one is that near to 0
  // once in 10^9 runs
  const std::uint64_t inverse = 0xf1de83e19937733dULL; // of the increment, modulo 2^64
  ASSERT_EQ(SplitMix64_Rng::increment * inverse, 1u);
  const std::uint64_t steps_from_zero = unmix(random_detail::seed_of_its_own()) * inverse;
  EXPECT_GT(steps_from_zero, std::uint64_t{1} << 32);
}

// ---------------------------------------------------------------------------
// Random_Source
// ---------------------------------------------------------------------------

TEST(RandomSource, WhatCannotThrowIsNoexceptAndItIsNotCopied)
{
  static_assert(std::uniform_random_bit_generator<Random_Source>);
  static_assert(Random_Source::min() == 0 and Random_Source::max() == 0xffffffffu);
  static_assert(std::is_nothrow_default_constructible_v<Random_Source>);
  static_assert((std::is_nothrow_constructible_v<Random_Source, std::uint64_t>));
  static_assert(std::is_nothrow_move_constructible_v<Random_Source>);
  static_assert(std::is_nothrow_move_assignable_v<Random_Source>);
  static_assert(std::is_nothrow_swappable_v<Random_Source>);
  static_assert(not std::is_copy_constructible_v<Random_Source>);
  static_assert(not std::is_copy_assignable_v<Random_Source>);
  // a seed alone is not taken for a source without saying so
  static_assert(not std::is_convertible_v<std::uint64_t, Random_Source>);

  Random_Source s;
  static_assert(noexcept(s()) and noexcept(s.get()) and noexcept(s.uniform()));
  static_assert(noexcept(s.uniform_int_ne(1)) and noexcept(s.swap(s)));
  static_assert(noexcept(s.seed(1)) and noexcept(s.engine()));
  // what may make the Mersenne Twister may throw std::bad_alloc, and
  // uniform_int() rejects 0
  static_assert(not noexcept(Random_Source(Engine::Mersenne_Twister, 1)));
  static_assert(not noexcept(s.seed(Engine::Mersenne_Twister, 1)));
  static_assert(not noexcept(s.mersenne_twister()));
  static_assert(not noexcept(s.uniform_int(1)));

  // a word for the state of SplitMix64, and a pointer
  EXPECT_LE(sizeof(Random_Source), 2 * sizeof(std::uint64_t));
}

TEST(RandomSource, ByDefaultItDrawsFromASplitMix64WithASeedOfItsOwn)
{
  Random_Source a, b;
  EXPECT_EQ(a.engine(), Engine::SplitMix64);
  EXPECT_EQ(b.engine(), Engine::SplitMix64);
  EXPECT_FALSE(a == b);

  // each one takes a number of the SplitMix64 of the process as its
  // seed, and one alone
  for (int i = 0; i < 100; ++i)
    {
      const std::uint64_t seed = seed_of_the_next_source();
      Random_Source c;
      ASSERT_EQ(c, Random_Source(seed));
      const std::uint64_t next = seed_of_the_next_source();
      ASSERT_EQ(unmix(next) - unmix(seed), 2 * SplitMix64_Rng::increment);
    }

  // one built with a seed takes none
  const std::uint64_t seed = seed_of_the_next_source();
  Random_Source d(5), e(Engine::SplitMix64, 5), f(Engine::Mersenne_Twister, 5);
  EXPECT_EQ(Random_Source(), Random_Source(seed));
}

TEST(RandomSource, EachOneBuiltByDefaultHasItsOwnNumbersFromEveryThread)
{
  // the first 64 bits of 16000 sources built by 8 threads at once: all
  // different, unless two took the same seed (two right ones coincide
  // once in 10^11 runs)
  constexpr size_t threads = 8, each = 2000;
  Array<std::uint64_t> firsts(threads * each, std::uint64_t{0});
  {
    std::thread pool[threads];
    // joins those that started, also if starting another one throws
    Init_Guard join_them([&pool]
      {
        for (std::thread & th : pool)
          if (th.joinable())
            th.join();
      });
    for (size_t t = 0; t < threads; ++t)
      pool[t] = std::thread([&firsts, t]
        {
          for (size_t i = 0; i < each; ++i)
            {
              Random_Source s;
              const std::uint64_t first = s();
              firsts(t * each + i) = (first << 32) | s();
            }
        });
  }

  DynSetTree<std::uint64_t> seen;
  for (size_t i = 0; i < firsts.size(); ++i)
    ASSERT_NE(seen.insert(firsts(i)), nullptr) << "source " << i << " repeats another";
}

TEST(RandomSource, TheFirstNumbersOfSourcesSeededAsByDefaultAreUniform)
{
  // A source built by default takes as its seed the next number of the
  // SplitMix64 of the process (ByDefaultItDrawsFromASplitMix64WithASeedOfItsOwn
  // checks it). Sources seeded so, from a fixed state, so that a failure
  // can be reproduced: the high byte and the low byte of the first number
  // of 64000 of them
  const size_t n = 64000;
  SplitMix64_Rng process(2026);
  Array<size_t> high_bytes(256, size_t{0}), low_bytes(256, size_t{0});
  for (size_t i = 0; i < n; ++i)
    {
      Random_Source s(process());
      const std::uint32_t x = s();
      ++high_bytes(x >> 24);
      ++low_bytes(x & 0xff);
    }
  EXPECT_TRUE(are_uniform(high_bytes, n));
  EXPECT_TRUE(are_uniform(low_bytes, n));
}

TEST(RandomSource, WithASeedAloneEveryDrawIsThatOfSplitMix64)
{
  // the draws of a source and those of a twin SplitMix64_Rng through the
  // definition of each draw, in an order that another generator picks, so
  // that a draw that took a number more or less would show in the next
  for (const std::uint64_t seed : seeds)
    for (const bool by_the_engine : {false, true})
      {
        Random_Source s = by_the_engine ? Random_Source(Engine::SplitMix64, seed)
                                        : Random_Source(seed);
        ASSERT_EQ(s.engine(), Engine::SplitMix64);
        SplitMix64_Rng twin(seed), pick(seed ^ 0x5eedULL);
        for (int i = 0; i < 20000; ++i)
          {
            const std::uint64_t n = bounds[pick() % std::size(bounds)];
            switch (pick() % 5)
              {
              case 0:
                ASSERT_EQ(s(), high(twin)) << "seed " << seed << ", draw " << i;
                break;
              case 1:
                ASSERT_EQ(s.get(), high(twin)) << "seed " << seed << ", draw " << i;
                break;
              case 2:
                // the high 53 bits, divided by 2^53
                ASSERT_EQ(s.uniform(), std::ldexp(static_cast<double>(twin() >> 11), -53))
                  << "seed " << seed << ", draw " << i;
                break;
              case 3:
                ASSERT_EQ(s.uniform_int(n), lemire(twin, n))
                  << "seed " << seed << ", draw " << i << ", n " << n;
                break;
              default:
                ASSERT_EQ(s.uniform_int_ne(n), lemire(twin, n))
                  << "seed " << seed << ", draw " << i << ", n " << n;
              }
          }
        EXPECT_EQ(s.engine(), Engine::SplitMix64);
      }
}

TEST(RandomSource, WithTheMersenneTwisterEveryDrawIsThatOfGslCompatibleRng)
{
  // as above, with a twin Gsl_Compatible_Rng, whose draws are those of GSL
  for (const std::uint64_t seed : seeds)
    {
      Random_Source s(Engine::Mersenne_Twister, seed);
      ASSERT_EQ(s.engine(), Engine::Mersenne_Twister);
      Gsl_Compatible_Rng twin(static_cast<unsigned long>(seed));
      SplitMix64_Rng pick(seed ^ 0x5eedULL);
      for (int i = 0; i < 20000; ++i)
        {
          const auto n = static_cast<unsigned long>(bounds[pick() % std::size(bounds)]);
          switch (pick() % 5)
            {
            case 0:
              ASSERT_EQ(s(), twin()) << "seed " << seed << ", draw " << i;
              break;
            case 1:
              ASSERT_EQ(s.get(), twin.get()) << "seed " << seed << ", draw " << i;
              break;
            case 2:
              ASSERT_EQ(s.uniform(), twin.uniform()) << "seed " << seed << ", draw " << i;
              break;
            case 3:
              ASSERT_EQ(s.uniform_int(n), twin.uniform_int(n))
                << "seed " << seed << ", draw " << i << ", n " << n;
              break;
            default:
              ASSERT_EQ(s.uniform_int_ne(n), twin.uniform_int(n))
                << "seed " << seed << ", draw " << i << ", n " << n;
            }
        }
      EXPECT_EQ(s.mersenne_twister(), twin);
    }
}

TEST(RandomSource, TheNumbersOfTheMersenneTwisterAreThoseOfTheStandard)
{
  // the 10000th number of the Mersenne Twister with its default seed,
  // which the standard gives for std::mt19937
  Random_Source s(Engine::Mersenne_Twister, 5489);
  std::uint32_t x = 0;
  for (int i = 0; i < 10000; ++i)
    x = s();
  EXPECT_EQ(x, 4123659995u);
}

TEST(RandomSource, AnIntegerBelowABoundAboveThe32BitsIsANumberOf64BitsUnderAMask)
{
  for (const std::uint64_t seed : seeds)
    {
      Random_Source small(seed), big(Engine::Mersenne_Twister, seed);
      SplitMix64_Rng small_twin(seed), pick(seed ^ 0x5eedULL);
      Gsl_Compatible_Rng big_twin(static_cast<unsigned long>(seed));
      for (int i = 0; i < 4000; ++i)
        {
          const std::uint64_t n = wide_bounds[pick() % std::size(wide_bounds)];
          const std::uint64_t k = small.uniform_int(n);
          ASSERT_LT(k, n);
          ASSERT_EQ(k, under_a_mask([&small_twin] { return small_twin(); }, n))
            << "seed " << seed << ", draw " << i << ", n " << n;
          ASSERT_EQ(big.uniform_int_ne(n),
                    under_a_mask([&big_twin] { return two_words(big_twin); }, n))
            << "seed " << seed << ", draw " << i << ", n " << n;
        }
      // neither took a number more or less
      EXPECT_EQ(small(), high(small_twin));
      EXPECT_EQ(big(), big_twin());
    }
}

TEST(RandomSource, TheIntegersBelowABoundAreUniform)
{
  // with each engine: every integer below a small bound, and 64 ranges of
  // the same length below a large one
  const size_t draws = 200000;
  for (const Engine engine : engines)
    {
      Random_Source s = source_of(engine, 2026);
      for (const std::uint64_t n : {2ULL, 3ULL, 10ULL, 1000ULL})
        {
          Array<size_t> counts(n, size_t{0});
          for (size_t i = 0; i < draws; ++i)
            ++counts(s.uniform_int(n));
          EXPECT_TRUE(are_uniform(counts, draws)) << name_of(engine) << ", n " << n;
        }
      for (const std::uint64_t n : {0xc0000000ULL, 0x100000000ULL, 0xc000000000ULL,
                                    0xc000000000000000ULL})
        {
          Array<size_t> counts(64, size_t{0});
          for (size_t i = 0; i < draws; ++i)
            ++counts(s.uniform_int(n) / (n / 64));
          EXPECT_TRUE(are_uniform(counts, draws)) << name_of(engine) << ", n " << n;
        }
    }
}

TEST(RandomSource, TheRealsAreUniformInTheUnitInterval)
{
  const size_t draws = 200000;
  for (const Engine engine : engines)
    {
      Random_Source s = source_of(engine, 7);
      Array<size_t> counts(100, size_t{0});
      bool finer_than_32_bits = false;
      for (size_t i = 0; i < draws; ++i)
        {
          const double u = s.uniform();
          ASSERT_GE(u, 0.0);
          ASSERT_LT(u, 1.0);
          ++counts(static_cast<size_t>(u * 100));
          const double scaled = std::ldexp(u, 32);
          finer_than_32_bits = finer_than_32_bits or scaled != std::floor(scaled);
        }
      EXPECT_TRUE(are_uniform(counts, draws)) << name_of(engine);
      // those of SplitMix64 have 53 bits; those of GSL, 32
      EXPECT_EQ(finer_than_32_bits, engine == Engine::SplitMix64);
    }
}

TEST(RandomSource, AnIntegerBelowZeroValuesIsRejectedAndTakesNoNumber)
{
  for (const Engine engine : engines)
    {
      Random_Source s = source_of(engine, 9);
      EXPECT_THROW((void) s.uniform_int(0), std::domain_error) << name_of(engine);
      EXPECT_EQ(s, source_of(engine, 9)) << name_of(engine);
    }
}

TEST(RandomSource, TheIntegerBelowOneValueIsZero)
{
  for (const Engine engine : engines)
    {
      Random_Source s = source_of(engine, 9);
      for (int i = 0; i < 1000; ++i)
        {
          ASSERT_EQ(s.uniform_int(1), 0u) << name_of(engine);
          ASSERT_EQ(s.uniform_int_ne(1), 0u) << name_of(engine);
        }
    }
}

TEST(RandomSource, ASeedOfTheMersenneTwisterGivesTheSameNumbersOnEveryPlatform)
{
  // 0 is 4357, as for GSL; another seed, by its low 32 bits, 0 among them,
  // as GSL takes an unsigned long of 64 bits. The numbers are those of
  // std::mt19937 for that word, which the standard fixes: whatever the bits
  // of unsigned long, which on Windows has 32 and made 4357 of a seed whose
  // low 32 bits are 0
  struct Case
  {
    std::uint64_t seed;
    std::uint32_t word;
  };
  const Case cases[] = {{0, 4357}, {1, 1}, {4357, 4357}, {0xffffffffULL, 0xffffffffu},
                        {0x100000000ULL, 0}, {0x100000005ULL, 5},
                        {0xffffffff00000000ULL, 0}, {0xffffffffffffffffULL, 0xffffffffu}};
  for (const Case & c : cases)
    for (int how = 0; how < 3; ++how)
      {
        // built with it; seeded from SplitMix64; and seeded again where its
        // Mersenne Twister is
        Random_Source s = how == 0 ? Random_Source(Engine::Mersenne_Twister, c.seed)
                        : how == 1 ? Random_Source(9)
                                   : Random_Source(Engine::Mersenne_Twister, 9);
        const Gsl_Compatible_Rng * const before = how == 2 ? &s.mersenne_twister() : nullptr;
        if (how != 0)
          s.seed(Engine::Mersenne_Twister, c.seed);
        ASSERT_EQ(s.engine(), Engine::Mersenne_Twister);
        if (before != nullptr)
          EXPECT_EQ(&s.mersenne_twister(), before);

        std::mt19937 twin(c.word);
        for (int i = 0; i < 1000; ++i)
          ASSERT_EQ(s(), twin()) << "seed " << c.seed << ", way " << how << ", number " << i;
      }
}

TEST(RandomSource, ASeedChoosesTheEngine)
{
  for (const std::uint64_t seed : seeds)
    {
      // from SplitMix64 to the Mersenne Twister, as built with it: GSL's on
      // every platform, since no seed here but 0 has its low 32 bits at 0
      Random_Source s;
      s.seed(Engine::Mersenne_Twister, seed);
      EXPECT_EQ(s.engine(), Engine::Mersenne_Twister);
      EXPECT_EQ(s, Random_Source(Engine::Mersenne_Twister, seed));
      EXPECT_EQ(s.mersenne_twister(), Gsl_Compatible_Rng(static_cast<unsigned long>(seed)));

      // seeded again where it is: a reference to it sees the new seed. Its
      // twister is not GSL's of seed + 1 where unsigned long has 32 bits:
      // there 0xffffffff + 1 would be 0, which GSL takes for 4357
      Gsl_Compatible_Rng & mt = s.mersenne_twister();
      (void) s();
      s.seed(Engine::Mersenne_Twister, seed + 1);
      EXPECT_EQ(&s.mersenne_twister(), &mt);
      EXPECT_EQ(mt, Random_Source(Engine::Mersenne_Twister, seed + 1).mersenne_twister());

      // and back to SplitMix64, with a seed alone or with the engine
      s.seed(seed);
      EXPECT_EQ(s.engine(), Engine::SplitMix64);
      EXPECT_EQ(s, Random_Source(seed));
      s.seed(Engine::Mersenne_Twister, seed);
      s.seed(Engine::SplitMix64, seed + 1);
      EXPECT_EQ(s.engine(), Engine::SplitMix64);
      EXPECT_EQ(s, Random_Source(seed + 1));

      // on SplitMix64, a seed starts its numbers again
      (void) s();
      EXPECT_FALSE(s == Random_Source(seed + 1));
      s.seed(seed + 1);
      EXPECT_EQ(s, Random_Source(seed + 1));
    }
}

TEST(RandomSource, ItsMersenneTwisterIsSeededWithTheNextNumberOfItsSplitMix64)
{
  for (const std::uint64_t seed : seeds)
    {
      Random_Source s(seed);
      SplitMix64_Rng twin(seed);
      for (int i = 0; i < 3; ++i)
        ASSERT_EQ(s(), high(twin));

      Gsl_Compatible_Rng & mt = s.mersenne_twister();
      EXPECT_EQ(s.engine(), Engine::Mersenne_Twister);
      Gsl_Compatible_Rng mt_twin(high(twin));
      EXPECT_EQ(mt, mt_twin);

      // it is the generator of the source from then on, and one alone
      EXPECT_EQ(&s.mersenne_twister(), &mt);
      for (int i = 0; i < 100; ++i)
        {
          ASSERT_EQ(s(), mt_twin());
          ASSERT_EQ(mt(), mt_twin()); // a draw through it is one of the source
          ASSERT_EQ(s.uniform_int(1000), mt_twin.uniform_int(1000));
        }
      mt.seed(77); // and so is a seed given through it
      EXPECT_EQ(s, Random_Source(Engine::Mersenne_Twister, 77));
    }

  // two sources built by default make different ones
  Random_Source a, b;
  EXPECT_FALSE(a.mersenne_twister() == b.mersenne_twister());
}

TEST(RandomSource, AMoveTakesTheGeneratorAndLeavesASplitMix64WithASeedOfItsOwn)
{
  for (const Engine engine : engines)
    for (const bool by_assignment : {false, true})
      for (const Engine engine_of_the_target : engines)
        {
          Random_Source from = source_of(engine, 5), twin = source_of(engine, 5);
          for (int i = 0; i < 10; ++i)
            ASSERT_EQ(from(), twin());
          const Gsl_Compatible_Rng * const mt =
            engine == Engine::Mersenne_Twister ? &from.mersenne_twister() : nullptr;

          // the target: built from the source, or one of each engine that
          // is assigned from it
          Random_Source assigned = source_of(engine_of_the_target, 6);
          std::optional<Random_Source> built;
          const std::uint64_t seed_of_the_source_moved_from = seed_of_the_next_source();
          if (by_assignment)
            assigned = std::move(from);
          else
            built.emplace(std::move(from));
          Random_Source & to = by_assignment ? assigned : *built;

          // the target goes on with the numbers, with the same Mersenne
          // Twister where it was
          EXPECT_EQ(to.engine(), engine);
          EXPECT_EQ(to, twin);
          if (mt != nullptr)
            EXPECT_EQ(&to.mersenne_twister(), mt);
          for (int i = 0; i < 100; ++i)
            ASSERT_EQ(to(), twin());

          // the source is another one, of SplitMix64, with the seed that
          // one built now would take, and it draws the numbers of that seed
          EXPECT_EQ(from.engine(), Engine::SplitMix64);
          EXPECT_FALSE(from == to);
          Random_Source twin_of_the_source(seed_of_the_source_moved_from);
          EXPECT_EQ(from, twin_of_the_source);
          for (int i = 0; i < 100; ++i)
            ASSERT_EQ(from.uniform_int(16), twin_of_the_source.uniform_int(16))
              << "the source took the seed " << seed_of_the_source_moved_from;
        }

  // two sources moved from the same one, one after the other, differ
  Random_Source a(5);
  Random_Source b(std::move(a));
  Random_Source c(std::move(b));
  EXPECT_FALSE(a == b);
  EXPECT_EQ(c, Random_Source(5));
}

TEST(RandomSource, AnAssignmentToItselfLeavesItAsItWas)
{
  for (const Engine engine : engines)
    {
      Random_Source s = source_of(engine, 5);
      Random_Source & itself = s;
      s = std::move(itself);
      EXPECT_EQ(s, source_of(engine, 5)) << name_of(engine);
    }
}

TEST(RandomSource, ASwapExchangesTheGeneratorsWithTheirStates)
{
  for (const Engine first : engines)
    for (const Engine second : engines)
      {
        Random_Source a = source_of(first, 5), b = source_of(second, 6);
        (void) a();
        (void) b.uniform();
        Random_Source a_twin = source_of(first, 5), b_twin = source_of(second, 6);
        (void) a_twin();
        (void) b_twin.uniform();

        a.swap(b);
        EXPECT_EQ(a.engine(), second);
        EXPECT_EQ(b.engine(), first);
        EXPECT_EQ(a, b_twin);
        EXPECT_EQ(b, a_twin);

        using std::swap;
        swap(a, b); // that of the standard, by three moves
        EXPECT_EQ(a, a_twin);
        EXPECT_EQ(b, b_twin);
      }
}

TEST(RandomSource, TwoAreEqualWhenTheyGiveTheSameNumbersFromNowOn)
{
  for (const Engine engine : engines)
    {
      Random_Source a = source_of(engine, 5), b = source_of(engine, 5);
      EXPECT_TRUE(a == b);
      (void) a();
      EXPECT_FALSE(a == b);
      (void) b();
      EXPECT_TRUE(a == b);
      EXPECT_FALSE(a == source_of(engine, 6));
    }
  // one of each engine with the same seed are not: their numbers differ
  EXPECT_FALSE(Random_Source(5) == Random_Source(Engine::Mersenne_Twister, 5));
  EXPECT_FALSE(Random_Source(Engine::Mersenne_Twister, 5) == Random_Source(5));
  // 0 is 4357 for the Mersenne Twister, as for GSL, and the low 32 bits
  // of a seed count; SplitMix64 takes the 64
  EXPECT_TRUE(Random_Source(Engine::Mersenne_Twister, 0)
              == Random_Source(Engine::Mersenne_Twister, 4357));
  EXPECT_TRUE(Random_Source(Engine::Mersenne_Twister, 0x100000005ULL)
              == Random_Source(Engine::Mersenne_Twister, 5));
  EXPECT_FALSE(Random_Source(0x100000005ULL) == Random_Source(5));
}

TEST(RandomSource, FeedsTheStandardLibrary)
{
  for (const Engine engine : engines)
    {
      Array<int> v(100, 0), w(100, 0);
      std::iota(v.begin(), v.end(), 0);
      std::iota(w.begin(), w.end(), 0);
      Random_Source a = source_of(engine, 5), b = source_of(engine, 5);
      std::shuffle(v.begin(), v.end(), a);
      std::shuffle(w.begin(), w.end(), b);
      EXPECT_TRUE(std::equal(v.begin(), v.end(), w.begin())) << name_of(engine);
      EXPECT_FALSE(std::is_sorted(v.begin(), v.end())) << name_of(engine);

      std::uniform_real_distribution<double> d(0.0, 1.0);
      const double x = d(a);
      EXPECT_GE(x, 0.0);
      EXPECT_LT(x, 1.0);
    }
}

#if ALEPH_WITH_GSL
TEST(RandomSource, ItsGslRngActsOnItsMersenneTwister)
{
  // a source on SplitMix64 makes its Mersenne Twister for it
  Random_Source s(5);
  SplitMix64_Rng twin(5);
  gsl_rng * r = s.gsl();
  ASSERT_NE(r, nullptr);
  EXPECT_EQ(s.engine(), Engine::Mersenne_Twister);
  EXPECT_EQ(gsl_rng_state(r), static_cast<void *>(&s.mersenne_twister()));
  EXPECT_EQ(s.gsl(), r); // made once

  Gsl_Compatible_Rng mt_twin(high(twin));
  for (int i = 0; i < 100; ++i)
    {
      ASSERT_EQ(gsl_rng_get(r), mt_twin.get());
      ASSERT_EQ(s(), mt_twin());
    }

  // it follows the generator through a move and a swap, and a seed of the
  // Mersenne Twister keeps it
  Random_Source moved(std::move(s));
  ASSERT_EQ(gsl_rng_get(r), mt_twin.get());
  EXPECT_EQ(moved.mersenne_twister(), mt_twin);
  Random_Source other;
  other.swap(moved);
  moved.seed(3);
  other.seed(Engine::Mersenne_Twister, 8);
  EXPECT_EQ(other.gsl(), r);
  EXPECT_EQ(gsl_rng_get(r), Gsl_Compatible_Rng(8).get());
}
#else
TEST(RandomSource, ItsGslRngActsOnItsMersenneTwister)
{
  GTEST_SKIP() << "without GSL (ALEPH_WITH_GSL is 0)";
}
#endif
