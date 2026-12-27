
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

/** @file marked_numbers.H
    @brief Locales whose numbers have marks, for the tests of the formats.
*/

#ifndef MARKED_NUMBERS_H
#define MARKED_NUMBERS_H

#include <locale>
#include <string>

namespace marked_numbers
{
  /// Numbers with a mark for each thousand, and another one for the fraction
  class Marked_Numbers : public std::numpunct<char>
  {
    char thousand, fraction;

    char do_thousands_sep() const override { return thousand; }
    char do_decimal_point() const override { return fraction; }
    std::string do_grouping() const override { return "\3"; }

  public:
    /// With those marks
    Marked_Numbers(const char t, const char f) : thousand(t), fraction(f) {}
  };

  /// The classic locale, with those marks: 1.234,5 is that of (`.`, `,`)
  inline std::locale locale_with(const char thousand, const char fraction)
  {
    return {std::locale::classic(), new Marked_Numbers(thousand, fraction)};
  }

  /// The global locale, with those marks, while it lives
  class Global_Numbers
  {
    std::locale before;

  public:
    /// With those marks
    Global_Numbers(const char t, const char f) : before(std::locale::global(locale_with(t, f))) {}

    ~Global_Numbers() { std::locale::global(before); }

    Global_Numbers(const Global_Numbers &) = delete;
    Global_Numbers & operator = (const Global_Numbers &) = delete;
  };
} // namespace marked_numbers

#endif // MARKED_NUMBERS_H
