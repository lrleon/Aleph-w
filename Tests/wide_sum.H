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
 * @file wide_sum.H
 * @brief Exact sums for the tests of the networks: of integers of 64 bits or
 *        fewer, and of doubles, without the code that they test.
 */

#ifndef ALEPH_TESTS_WIDE_SUM_H
#define ALEPH_TESTS_WIDE_SUM_H

#include <cmath>
#include <compare>
#include <cstdint>
#include <ostream>
#include <type_traits>

#include <tpl_array.H>

namespace wide_sum
{
  /// An exact sum of up to 2^31 integers of 64 bits or fewer: high * 2^32 +
  /// low, with low from 0 to 2^32 - 1. Each half of a number is summed
  /// apart, in 64 bits, which they do not fill
  class Wide_Sum
  {
    std::int64_t high = 0;
    std::int64_t low = 0;

    static constexpr std::int64_t Base = std::int64_t{1} << 32;

    void carry() noexcept
    {
      std::int64_t over = low / Base;
      low %= Base;
      if (low < 0)
        {
          low += Base;
          --over;
        }
      high += over;
    }

    void add_halves(std::uint64_t size, bool negative) noexcept
    {
      const auto h = static_cast<std::int64_t>(size >> 32);
      const auto l = static_cast<std::int64_t>(size & 0xffffffffU);
      high += negative ? -h : h;
      low += negative ? -l : l;
      carry();
    }

  public:
    Wide_Sum() = default;

    /// The number x
    template <typename F>
      requires std::is_integral_v<F>
    explicit Wide_Sum(F x) noexcept
    {
      add(x);
    }

    /// Adds x
    template <typename F>
    Wide_Sum & add(F x) noexcept
    {
      const bool negative = x < F{0};
      const auto bits = static_cast<std::uint64_t>(x);
      add_halves(negative ? std::uint64_t{0} - bits : bits, negative);
      return *this;
    }

    /// Takes x
    template <typename F>
    Wide_Sum & take(F x) noexcept
    {
      const bool negative = x < F{0};
      const auto bits = static_cast<std::uint64_t>(x);
      add_halves(negative ? std::uint64_t{0} - bits : bits, not negative);
      return *this;
    }

    [[nodiscard]] bool is_zero() const noexcept { return high == 0 and low == 0; }

    [[nodiscard]] bool operator == (const Wide_Sum &) const = default;

    /// The order of the numbers, as the low half is never negative
    [[nodiscard]] std::strong_ordering operator <=> (const Wide_Sum &) const = default;

    friend std::ostream & operator << (std::ostream & os, const Wide_Sum & x)
    {
      return os << x.high << " * 2^32 + " << x.low;
    }
  };

  /// Whether finite doubles add up to exactly zero, by the partial sums of
  /// Shewchuk, which do not overlap. They are scaled down so that a sum of
  /// up to 2^10 of them stays finite; so none of them may be below 2^-1000
  class Zero_Sum
  {
    Aleph::Array<double> partials;

  public:
    /// Adds x
    void add(double x)
    {
      x = std::ldexp(x, -10);
      Aleph::Array<double> next;
      for (size_t i = 0; i < partials.size(); ++i)
        {
          double y = partials(i);
          if (std::abs(x) < std::abs(y))
            std::swap(x, y);
          const double sum = x + y, lost = y - (sum - x);
          if (lost != 0)
            next.append(lost);
          x = sum;
        }
      next.append(x);
      partials = std::move(next);
    }

    [[nodiscard]] bool is_zero() const
    {
      for (size_t i = 0; i < partials.size(); ++i)
        if (partials(i) != 0)
          return false;
      return true;
    }
  };
}  // namespace wide_sum

#endif  // ALEPH_TESTS_WIDE_SUM_H
