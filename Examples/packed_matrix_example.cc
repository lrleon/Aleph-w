/*
  Aleph-w: Data structures & Algorithms
  Copyright (c) 2026 Leandro Rabindranath Leon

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

/** @file packed_matrix_example.cc
 *  @brief A matrix whose columns are bit fields sized from integer ranges.
 *
 *  Build: cmake --build build --target packed_matrix_example
 *  Run:   ./build/Examples/packed_matrix_example
 *
 *  Declares a matrix of six columns from the range of each one, shows the
 *  bits that the compiler gives to each column, and reads and writes it
 *  through the unchecked and the checked accesses. Then it writes whole
 *  rows and sorts them: rows compare as their tuples of values do.
 */

#include <tpl_packed_matrix.H>
#include <tpl_sort_utils.H>

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>

using namespace Aleph;

namespace
{
  /// Names of the columns, in the order of the ranges below.
  enum Col : size_t { side, level, qty, delta, live, price };

  /// The six columns take 3 + 4 + 10 + 10 + 1 + 17 = 45 bits: a row of 8 bytes.
  using Book = Packed_Matrix<between(-1, 3),      // side:  5 values, 3 bits
                             between(0, 15),      // level: 4 bits
                             between(0, 1000),    // qty:   1001 values, 10 bits
                             between(-500, 500),  // delta: 1001 values, 10 bits
                             bits(1),             // live
                             between(0, 99999)>;  // price: 17 bits

  static_assert(sizeof(Book::Row) == 8);

  /** @brief Print the values of a row.
   *  @param row The row.
   */
  void print(const Book::Row & row)
  {
    std::cout << "  (";
    for (size_t j = 0; j < Book::cols(); ++j)
      std::cout << (j == 0 ? "" : ", ") << row(j);
    std::cout << ")\n";
  }
}

int main()
{
  std::cout << "The layout that the compiler worked out\n";
  for (size_t j = 0; j < Book::cols(); ++j)
    std::cout << "  column " << j << ": [" << Book::Row::column_min(j) << ", "
              << Book::Row::column_max(j) << "], width " << Book::Row::column_bits(j) << "\n";
  std::cout << "  a row: " << Book::Row::num_bits << " bits in " << sizeof(Book::Row)
            << " bytes\n\n";

  Book m(4); // every column starts at its lowest value

  std::cout << "Reading and writing an entry\n";
  m(0, qty) = 250;             // unchecked, as Array::operator()
  m(0, price) += 42;
  m[0][delta] = -17;           // checked: the indexes and the value
  m.write(0, level, 9);        // the same check, without a proxy
  const std::int64_t q = m(0, qty);
  std::cout << "  qty " << q << ", price " << m.fast_read(0, price) << ", delta "
            << m.read(0, delta) << "\n";

  try
    {
      m[0][level] = 16; // out of [0, 15]
    }
  catch (const std::domain_error & e)
    {
      std::cout << "  refused: " << e.what() << "\n";
    }
  try
    {
      m[4][level] = 1; // there are four rows
    }
  catch (const std::out_of_range & e)
    {
      std::cout << "  refused: " << e.what() << "\n";
    }

  std::cout << "\nWhole rows\n";
  m(1) = Book::Row::make(3, 2, 100, 0, 1, 500);       // validated
  m(2) = Book::Row::fast_make(-1, 15, 7, 500, 0, 9);  // not validated: the fastest write
  Book::Row row = m(1);                                // a row is a value
  row(side) = 0;
  m(3) = row;
  for (const Book::Row & r : m)
    print(r);

  std::cout << "\nSorted: rows compare as their tuples do, at the cost of comparing a word\n";
  introsort(m.begin(), m.end());
  for (const Book::Row & r : m)
    print(r);

  // What must have come out
  const bool sorted = m(0) < m(1) and m(1) < m(2) and m(2) < m(3);
  const bool expected =
    q == 250 and m(0)(side) == -1 and m(3) == Book::Row::make(3, 2, 100, 0, 1, 500);
  return sorted and expected ? 0 : 1;
}
