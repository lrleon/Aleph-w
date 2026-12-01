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

/** @file packed_matrix_test.cc
 *  @brief Tests of Packed_Row and Packed_Matrix by classes of cases.
 *
 *  The oracle is a plain matrix of std::int64_t, which knows nothing of
 *  bits. The dimensions and what covers each one:
 *
 *  - Width of a column: 0, 1, 2 to 62, 63 and 64 bits, with and without
 *    sign. PackedRowWidths sweeps every width, between two guard columns
 *    and alone in its row.
 *  - Width of a row: one word of 8, 16, 32 or 64 bits, exactly full and
 *    one bit over, and several words. The schemas of the typed suite.
 *  - Place of a column: the first, the last, alone in its word, the one
 *    that opens a word because it did not fit, and columns without bits.
 *  - Value: the ends of the range, their neighbours and the middle; and
 *    the values just outside, which the checked paths must refuse.
 *  - Access path: every way of writing against every way of reading.
 *  - Index: the first and the last, and those out of range.
 *  - State of the matrix: built, copied, moved, assigned, swapped, filled,
 *    and without rows.
 *  - Order of the rows: every pair of rows of three small schemas.
 *  - Number of columns: up to eight in the schemas, and 257 in PackedRowWide
 *    and PackedMatrixWide, one more than the operands of a fold expression
 *    that Clang takes; the header walked the columns with folds, and such a
 *    row did not compile with Clang. Its columns take every width with every
 *    kind of range, so that a value in the column of another shows.
 *  - Columns given as an array (Packed_Row_Of, Packed_Matrix_Of): a
 *    variable, a call, an array written in place, a C array through
 *    std::to_array, one column, 257 columns; and what is refused: a C
 *    array, an array of no columns or of something else, one column alone
 *    and more than 65535 columns.
 */

#include <tpl_packed_matrix.H>

#include <gtest/gtest.h>

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include <tpl_array.H>

using namespace Aleph;
using std::int64_t;
using std::uint64_t;

namespace
{
  constexpr int64_t Min = std::numeric_limits<int64_t>::min();
  constexpr int64_t Max = std::numeric_limits<int64_t>::max();
  constexpr size_t No_Index = std::numeric_limits<size_t>::max();

  // ------------------------------------------------------------------
  // What the compiler works out from the ranges
  // ------------------------------------------------------------------

  using Book = Packed_Matrix<between(-1, 3), between(0, 15), between(0, 1000),
                             between(-500, 500), bits(1), between(0, 99999)>;

  static_assert(Book::Row::num_cols == 6 and Book::cols() == 6);
  static_assert(Book::Row::num_bits == 45 and sizeof(Book::Row) == 8);
  static_assert(Book::Row::column_bits(0) == 3 and Book::Row::column_bits(3) == 10);
  static_assert(Book::Row::column_min(3) == -500 and Book::Row::column_max(3) == 500);

  // A row is trivial, so that an array of rows does not touch the slots it
  // only reserves
  static_assert(std::is_trivially_default_constructible_v<Book::Row>);
  static_assert(std::is_trivially_copyable_v<Book::Row>);
  static_assert(std::is_trivially_default_constructible_v<Packed_Row<signed_bits(64), bits(2)>>);

  // The word of a row is the smallest that holds its bits
  static_assert(sizeof(Packed_Row<between(7, 7)>) == 1);        // 0 bits
  static_assert(sizeof(Packed_Row<bits(3), bits(2), bits(3)>) == 1);   // 8
  static_assert(sizeof(Packed_Row<bits(3), bits(3), bits(3)>) == 2);   // 9
  static_assert(sizeof(Packed_Row<bits(3), bits(10), bits(3)>) == 2);  // 16
  static_assert(sizeof(Packed_Row<bits(3), bits(11), bits(3)>) == 4);  // 17
  static_assert(sizeof(Packed_Row<bits(3), bits(26), bits(3)>) == 4);  // 32
  static_assert(sizeof(Packed_Row<bits(3), bits(27), bits(3)>) == 8);  // 33
  static_assert(sizeof(Packed_Row<bits(3), bits(58), bits(3)>) == 8);  // 64
  // Beyond 64 bits, words of 64, and a column never straddles two of them
  static_assert(sizeof(Packed_Row<bits(3), bits(59), bits(3)>) == 16); // 3 + 59 | 3
  static_assert(sizeof(Packed_Row<bits(3), bits(61), bits(3)>) == 16); // 3 + 61 | 3
  static_assert(sizeof(Packed_Row<bits(3), bits(62), bits(3)>) == 24); // 3 | 62 | 3
  static_assert(sizeof(Packed_Row<bits(40), bits(40), bits(20)>) == 16); // 40 | 40 + 20
  static_assert(sizeof(Packed_Row<bits(40), bits(40), bits(30)>) == 24); // 40 | 40 | 30
  static_assert(sizeof(Packed_Row<signed_bits(64), signed_bits(64)>) == 16);

  // One word of that size, not several smaller ones
  static_assert(alignof(Packed_Row<bits(3), bits(2), bits(3)>) == 1);
  static_assert(alignof(Packed_Row<bits(3), bits(3), bits(3)>) == 2);
  static_assert(alignof(Packed_Row<bits(3), bits(11), bits(3)>) == 4);
  static_assert(alignof(Packed_Row<bits(3), bits(27), bits(3)>) == 8);
  static_assert(alignof(Packed_Row<bits(3), bits(59), bits(3)>) == 8);

  // A column alone in its row, at the widths where the word changes
  static_assert(sizeof(Packed_Row<bits(8)>) == 1 and sizeof(Packed_Row<bits(9)>) == 2);
  static_assert(sizeof(Packed_Row<bits(16)>) == 2 and sizeof(Packed_Row<bits(17)>) == 4);
  static_assert(sizeof(Packed_Row<bits(32)>) == 4 and sizeof(Packed_Row<bits(33)>) == 8);
  static_assert(sizeof(Packed_Row<bits(63)>) == 8 and sizeof(Packed_Row<signed_bits(64)>) == 8);

  /** @brief Read and write a column without bits wherever it may fall in a word.
   *
   *  Evaluated by the compiler, which refuses a shift by the whole width of
   *  the word.
   *
   *  @return True if every column keeps its value.
   */
  constexpr bool columns_without_bits()
  {
    Packed_Row<between(7, 7), bits(40)> first{};            // at the start of a word of 64 bits
    first(0) = 7;
    first(1) = 5;
    Packed_Row<between(7, 7), signed_bits(64)> before_full{}; // before a column that fills the word
    before_full(1) = Min;
    before_full(0) = 7;
    Packed_Row<signed_bits(64), between(7, 7)> after_full{};  // after it
    after_full(0) = Max;
    after_full(1) = 7;
    Packed_Row<bits(64 - 1), bits(1), between(7, 7), bits(3)> between_words{}; // between two words
    between_words(1) = 1;
    between_words(2) = 7;
    between_words(3) = 5;
    Packed_Row<between(7, 7), between(-3, -3), between(0, 0)> nothing{}; // a row without bits
    nothing(1) = -3;
    return first(0) == 7 and first(1) == 5 and before_full(0) == 7 and before_full(1) == Min and
           after_full(0) == Max and after_full(1) == 7 and between_words(0) == 0 and
           between_words(1) == 1 and between_words(2) == 7 and between_words(3) == 5 and
           nothing(0) == 7 and nothing(1) == -3 and nothing(2) == 0 and
           first == Packed_Row<between(7, 7), bits(40)>::make(7, 5);
  }
  static_assert(columns_without_bits());

  // The bits of a column: the fewest that tell its values apart
  static_assert(Packed_Row<between(7, 7)>::column_bits(0) == 0);
  static_assert(Packed_Row<between(0, 1)>::column_bits(0) == 1);
  static_assert(Packed_Row<between(-1, 3)>::column_bits(0) == 3);      // 5 values
  static_assert(Packed_Row<between(-4, 3)>::column_bits(0) == 3);      // 8 values
  static_assert(Packed_Row<between(-4, 4)>::column_bits(0) == 4);      // 9 values
  static_assert(Packed_Row<between(-500, 500)>::column_bits(0) == 10); // 1001 values
  static_assert(Packed_Row<between(Min, -1)>::column_bits(0) == 63);
  static_assert(Packed_Row<between(0, Max)>::column_bits(0) == 63);
  static_assert(Packed_Row<between(-1, Max)>::column_bits(0) == 64);
  static_assert(Packed_Row<between(Min, Max)>::column_bits(0) == 64);

  // The builders of columns
  static_assert(bits(0).lo == 0 and bits(0).hi == 0);
  static_assert(bits(1).lo == 0 and bits(1).hi == 1);
  static_assert(bits(63).lo == 0 and bits(63).hi == Max);
  static_assert(signed_bits(1).lo == -1 and signed_bits(1).hi == 0);
  static_assert(signed_bits(8).lo == -128 and signed_bits(8).hi == 127);
  static_assert(signed_bits(64).lo == Min and signed_bits(64).hi == Max);
  static_assert(between(-3, 9).lo == -3 and between(-3, 9).hi == 9);

  /// Whether a row can be built with make() from values of the given types.
  template <class Row, class... Vs>
  concept Makes = requires (Vs... vs) { Row::make(vs...); };

  /// Whether a row can be built with fast_make() from values of the given types.
  template <class Row, class... Vs>
  concept Fast_Makes = requires (Vs... vs) { Row::fast_make(vs...); };

  // make() takes one value per column, each convertible to std::int64_t
  using Three = Packed_Row<between(-1, 3), bits(2), signed_bits(2)>;
  static_assert(Makes<Three, int, int, int> and Makes<Three, short, long, unsigned char>);
  static_assert(not Makes<Three, int, int>);
  static_assert(not Makes<Three, int, int, int, int>);
  static_assert(not Makes<Three, int, int, std::nullptr_t>);
  static_assert(Fast_Makes<Three, int, int, int>);
  static_assert(not Fast_Makes<Three, int, int> and not Fast_Makes<Three, int, int, int, int>);

  /// A class whose value converts only from an rvalue.
  struct Rvalue_Only
  {
    /// @return One, from an rvalue only.
    operator int64_t() && { return 1; }
  };

  /// A class whose conversion may throw.
  struct Throws
  {
    /// @return Nothing: it throws.
    operator int64_t() const { throw std::runtime_error("conversion"); }
  };

  // Only integers of at most 64 bits: not a floating point number, which
  // could be out of the range of std::int64_t, nor a class, whose
  // conversion may need an rvalue, throw or give another value for a copy
  static_assert(Makes<Three, bool, char, uint64_t>);
  static_assert(Fast_Makes<Three, signed char, unsigned, long long>);
  static_assert(not Makes<Three, double, int, int> and not Fast_Makes<Three, int, float, int>);
  static_assert(not Makes<Three, Rvalue_Only, int, int>);
  static_assert(not Fast_Makes<Three, Rvalue_Only, int, int>);
  static_assert(not Makes<Three, Throws, int, int> and not Fast_Makes<Three, Throws, int, int>);
  static_assert(noexcept(Three::fast_make(uint64_t{0}, 0, 0)));

  // The unchecked accesses do not throw; the checked ones may
  static_assert(noexcept(std::declval<Three &>()(0) = 1));
  static_assert(noexcept(std::declval<Three &>().fast_write(0, 1)));
  static_assert(noexcept(std::declval<const Three &>()(0)));
  static_assert(not noexcept(std::declval<Three &>()[0] = 1));
  static_assert(not noexcept(std::declval<Three &>().write(0, 1)));
  static_assert(not noexcept(std::declval<const Three &>()[0]));

  // A proxy only for a row or a matrix that outlives it: on a temporary
  // one, the accesses give the value, and a row cannot be written
  static_assert(std::is_same_v<decltype(std::declval<Three &>()(0)), Three::Fast_Cell>);
  static_assert(std::is_same_v<decltype(std::declval<Three &>()[0]), Three::Cell>);
  static_assert(std::is_same_v<decltype(std::declval<const Three &>()(0)), int64_t>);
  static_assert(std::is_same_v<decltype(Three::lowest()(0)), int64_t>);
  static_assert(std::is_same_v<decltype(Three::lowest()[0]), int64_t>);
  static_assert(std::is_same_v<decltype(std::declval<Book &>()(0, 0)), Book::Row::Fast_Cell>);
  static_assert(std::is_same_v<decltype(std::declval<Book &>()(0)), Book::Row &>);
  static_assert(std::is_same_v<decltype(std::declval<Book &>()[0]), Book::Row &>);
  static_assert(std::is_same_v<decltype(std::declval<Book>()(0, 0)), int64_t>);
  static_assert(std::is_same_v<decltype(std::declval<Book>()(0)), Book::Row>);
  static_assert(std::is_same_v<decltype(std::declval<Book>()[0]), Book::Row>);
  static_assert(std::is_same_v<decltype(std::declval<const Book &>()(0)), const Book::Row &>);
  static_assert(std::is_same_v<decltype(std::declval<const Book &>()[0]), const Book::Row &>);
  static_assert(std::is_same_v<decltype(std::declval<Book>()(0)(0)), int64_t>);
  static_assert(std::is_same_v<decltype(std::declval<Book>()[0][0]), int64_t>);

  /** @brief Everything about a row that can be evaluated by the compiler.
   *  @return True if a row behaves as a value at compile time.
   */
  constexpr bool row_at_compile_time()
  {
    Packed_Row<between(-1, 3), between(0, 15), signed_bits(64), between(7, 7)> a{}, b{};
    if (a(0) != -1 or a(1) != 0 or a(2) != Min or a(3) != 7) // the lowest values
      return false;
    a(0) = 3;
    a[1] = 15;
    a.fast_write(2, Max);
    a.write(3, 7);
    if (a.fast_read(0) != 3 or a.read(1) != 15 or a[2] != Max or a(3) != 7)
      return false;
    a(2) = Min;
    a(2) += 5;
    --a(1);
    a(0) = 2;
    ++a[0]; // the checked steps, inside the range
    a[0] -= 1;
    a(0) += 1;
    return a(2) == Min + 5 and a(1) == 14 and a(0) == 3 and b < a and not (a == b);
  }

  // The lowest value of the column is the zero of its bits, and the first
  // column is the most significant
  constexpr auto low = Three::lowest();
  static_assert(low(0) == -1 and low(1) == 0 and low(2) == -2 and low == Three{});
  static_assert(Three::make(0, 0, -2) > Three::make(-1, 3, 1));
  static_assert(Three::make(0, 1, -2) > Three::make(0, 0, 1));
  static_assert(Three::make(0, 1, -1) > Three::make(0, 1, -2));
  static_assert(Three::make(3, 3, 1) == Three::fast_make(3, 3, 1));
  static_assert(Three::valid(0, -1) and Three::valid(0, 3));
  static_assert(not Three::valid(0, -2) and not Three::valid(0, 4));
  static_assert(not Three::valid(3, 0) and not Three::valid(No_Index, 0)); // no such column

  // ------------------------------------------------------------------
  // Helpers
  // ------------------------------------------------------------------

  /** @brief A number that the compiler cannot fold.
   *
   *  With the number of rows in sight, GCC 13 and 14 warn at -O2 about the
   *  copy of an empty Array of one-byte items (-Warray-bounds, in the copy
   *  constructor of MemArray; it happens with Array<unsigned char> too).
   *
   *  @param n The number.
   *  @return `n`.
   */
  [[gnu::noinline]] size_t opaque(const size_t n)
  {
    volatile size_t value = n;
    return value;
  }

  /** @brief The valid values of a column worth trying.
   *  @tparam Row Type of the row.
   *  @param j The column.
   *  @return The ends of its range, their neighbours and the middle.
   */
  template <class Row>
  Array<int64_t> corner_values(const size_t j)
  {
    const int64_t lo = Row::column_min(j), hi = Row::column_max(j);
    const uint64_t span = static_cast<uint64_t>(hi) - static_cast<uint64_t>(lo);
    Array<int64_t> values;
    values.append(lo);
    if (span >= 1)
      values.append(hi);
    if (span >= 2)
      {
        values.append(lo + 1);
        values.append(hi - 1);
      }
    if (span >= 4)
      values.append(static_cast<int64_t>(static_cast<uint64_t>(lo) + span/2));
    return values;
  }

  /** @brief The values just outside the range of a column, and far from it.
   *  @tparam Row Type of the row.
   *  @param j The column.
   *  @return The invalid values; none if the column spans every integer.
   */
  template <class Row>
  Array<int64_t> invalid_values(const size_t j)
  {
    const int64_t lo = Row::column_min(j), hi = Row::column_max(j);
    Array<int64_t> values;
    if (lo > Min)
      {
        values.append(lo - 1);
        if (lo - 1 > Min)
          values.append(Min);
      }
    if (hi < Max)
      {
        values.append(hi + 1);
        if (hi + 1 < Max)
          values.append(Max);
      }
    return values;
  }

  /** @brief Build a row from an array of values, one per column.
   *  @tparam Row Type of the row.
   *  @tparam I Indexes of the columns.
   *  @param v The values.
   *  @param checked Whether to use make() instead of fast_make().
   *  @return The row.
   */
  template <class Row, size_t... I>
  Row row_of(const int64_t * v, const bool checked, std::index_sequence<I...>)
  {
    return checked ? Row::make(v[I]...) : Row::fast_make(v[I]...);
  }

  /** @brief The oracle: a matrix of plain integers.
   *  @tparam M Type of the packed matrix that it shadows.
   */
  template <class M>
  struct Model
  {
    using Row = typename M::Row;

    size_t num_rows;        ///< Number of rows.
    Array<int64_t> values;  ///< Row after row.

    /** @brief Every entry at the lowest value of its column.
     *  @param n Number of rows.
     */
    explicit Model(const size_t n) : num_rows(n), values(n*Row::num_cols, int64_t{0})
    {
      for (size_t i = 0; i < n; ++i)
        for (size_t j = 0; j < Row::num_cols; ++j)
          at(i, j) = Row::column_min(j);
    }

    /** @brief An entry.
     *  @param i The row.
     *  @param j The column.
     *  @return A reference to it.
     */
    int64_t & at(const size_t i, const size_t j) { return values(i*Row::num_cols + j); }

    /** @brief Compare every entry of a packed matrix but one with this one.
     *  @param m The packed matrix.
     *  @param i The row of the entry left out.
     *  @param j The column of the entry left out.
     *  @param where What was being done, for the message.
     */
    void expect_equal_but(const M & m, const size_t i, const size_t j, const char * where)
    {
      for (size_t r = 0; r < num_rows; ++r)
        for (size_t c = 0; c < Row::num_cols; ++c)
          if (r != i or c != j)
            {
              ASSERT_EQ(m(r, c), at(r, c)) << where << ": (" << r << ", " << c << ")";
            }
    }

    /** @brief Compare a packed matrix with this one, through every way of reading.
     *  @param m The packed matrix.
     *  @param where What was being done, for the message.
     */
    void expect_equal(M & m, const char * where)
    {
      const M & cm = m;
      ASSERT_EQ(cm.rows(), num_rows) << where;
      for (size_t i = 0; i < num_rows; ++i)
        for (size_t j = 0; j < Row::num_cols; ++j)
          {
            const int64_t expected = at(i, j);
            ASSERT_EQ(cm(i, j), expected) << where << ": (" << i << ", " << j << ")";
            ASSERT_EQ(cm.fast_read(i, j), expected) << where;
            ASSERT_EQ(cm.read(i, j), expected) << where;
            ASSERT_EQ(cm[i][j], expected) << where;
            ASSERT_EQ(cm(i)(j), expected) << where;
            ASSERT_EQ(cm(i).fast_read(j), expected) << where;
            ASSERT_EQ(cm[i].read(j), expected) << where;
            ASSERT_EQ(static_cast<int64_t>(m(i, j)), expected) << where;  // through the proxies
            ASSERT_EQ(static_cast<int64_t>(m[i][j]), expected) << where;
          }
    }
  };

  // The ways of writing an entry
  enum class Path
  {
    fast_write, write, call, subscript, row_call, row_subscript, row_fast_write, row_write,
    row_copy, last
  };

  /** @brief Write an entry through one of the ways of writing.
   *  @tparam M Type of the matrix.
   *  @param m The matrix.
   *  @param path The way.
   *  @param i The row.
   *  @param j The column.
   *  @param v The value.
   */
  template <class M>
  void write_through(M & m, const Path path, const size_t i, const size_t j, const int64_t v)
  {
    switch (path)
      {
      case Path::fast_write: m.fast_write(i, j, v); break;
      case Path::write: m.write(i, j, v); break;
      case Path::call: m(i, j) = v; break;
      case Path::subscript: m[i][j] = v; break;
      case Path::row_call: m(i)(j) = v; break;
      case Path::row_subscript: m(i)[j] = v; break;
      case Path::row_fast_write: m(i).fast_write(j, v); break;
      case Path::row_write: m[i].write(j, v); break;
      case Path::row_copy:
        {
          typename M::Row r = m(i);
          r(j) = v;
          m[i] = r;
          break;
        }
      case Path::last: break;
      }
  }

  // ------------------------------------------------------------------
  // The typed suite: one schema per class of row
  // ------------------------------------------------------------------

  template <class M>
  class PackedMatrixSchemas : public ::testing::Test {};

  using Schemas = ::testing::Types<
    Packed_Matrix<between(-1, 3), bits(4), bits(1)>,             // 8 bits: a full byte
    Packed_Matrix<between(-1, 3), bits(4), bits(2)>,             // 9 bits
    Packed_Matrix<bits(7), signed_bits(9)>,                      // 16 bits, full
    Packed_Matrix<bits(7), signed_bits(9), bits(1)>,             // 17 bits
    Packed_Matrix<bits(20), between(0, 1000), signed_bits(2)>,   // 32 bits, full
    Packed_Matrix<bits(20), between(0, 1000), signed_bits(3)>,   // 33 bits
    Book,                                                        // 45 bits
    Packed_Matrix<bits(63), bits(1)>,                            // 64 bits, full
    Packed_Matrix<signed_bits(64)>,                              // one column of 64 bits
    Packed_Matrix<between(Min, Max), between(-1, Max)>,          // two of 64 bits
    Packed_Matrix<bits(63), bits(2)>,                            // 65 bits: the second opens a word
    Packed_Matrix<signed_bits(64), bits(1), between(7, 7), bits(63), signed_bits(1),
                  between(Min, -1), bits(33), bits(31)>,         // four words
    Packed_Matrix<between(7, 7)>,                                // no bits at all
    Packed_Matrix<between(-5, -5), bits(3), between(9, 9)>>;     // columns without bits at the ends
  TYPED_TEST_SUITE(PackedMatrixSchemas, Schemas);

  TYPED_TEST(PackedMatrixSchemas, StartsAtTheLowestValues)
  {
    using M = TypeParam;
    for (const size_t n : {size_t{0}, size_t{1}, size_t{5}})
      {
        M m(n);
        Model<M> model(n);
        model.expect_equal(m, "built");
        for (const auto & row : m)
          {
            EXPECT_TRUE(row == M::Row::lowest());
            EXPECT_TRUE(row == typename M::Row{});
          }
      }
  }

  TYPED_TEST(PackedMatrixSchemas, EveryWayOfReadingSeesEveryWayOfWriting)
  {
    using M = TypeParam;
    using Row = typename M::Row;
    for (int p = 0; p < static_cast<int>(Path::last); ++p)
      {
        const Path path = static_cast<Path>(p);
        M m(3);
        Model<M> model(3);
        // Every column goes through its corners in the middle row, twice
        // over, so that each value is also written over each other one;
        // the whole matrix is compared after each write: a write that
        // spilled into another column or row would show
        for (int round = 0; round < 2; ++round)
          for (size_t j = 0; j < Row::num_cols; ++j)
            {
              const Array<int64_t> values = corner_values<Row>(j);
              for (size_t k = 0; k < values.size(); ++k)
                {
                  write_through(m, path, 1, j, values(k));
                  model.at(1, j) = values(k);
                  model.expect_equal(m, "after a write");
                }
            }
        // The other rows, at the highest values this time
        for (const size_t i : {size_t{0}, size_t{2}})
          for (size_t j = 0; j < Row::num_cols; ++j)
            {
              write_through(m, path, i, j, Row::column_max(j));
              model.at(i, j) = Row::column_max(j);
            }
        model.expect_equal(m, "all rows");
      }
  }

  TYPED_TEST(PackedMatrixSchemas, CheckedWritesRefuseValuesOutOfRange)
  {
    using M = TypeParam;
    using Row = typename M::Row;
    M m(2);
    Model<M> model(2);
    for (size_t j = 0; j < Row::num_cols; ++j) // away from the lowest values
      {
        m(1, j) = Row::column_max(j);
        model.at(1, j) = Row::column_max(j);
      }
    for (size_t j = 0; j < Row::num_cols; ++j)
      {
        const Array<int64_t> bad = invalid_values<Row>(j);
        for (size_t k = 0; k < bad.size(); ++k)
          {
            const int64_t v = bad(k);
            EXPECT_FALSE(Row::valid(j, v));
            for (const size_t i : {size_t{0}, size_t{1}})
              {
                EXPECT_THROW(m.write(i, j, v), std::domain_error);
                EXPECT_THROW(m[i][j] = v, std::domain_error);
                EXPECT_THROW(m[i].write(j, v), std::domain_error);
                EXPECT_THROW(m(i)[j] = v, std::domain_error);
              }
            // A whole row with that one value wrong
            int64_t values[Row::num_cols];
            for (size_t c = 0; c < Row::num_cols; ++c)
              values[c] = Row::column_max(c);
            values[j] = v;
            const auto columns = std::make_index_sequence<Row::num_cols>();
            EXPECT_THROW((void) row_of<Row>(values, true, columns), std::domain_error);
          }
        const Array<int64_t> good = corner_values<Row>(j);
        for (size_t k = 0; k < good.size(); ++k)
          EXPECT_TRUE(Row::valid(j, good(k)));
      }
    model.expect_equal(m, "after the refused writes"); // nothing changed
  }

  TYPED_TEST(PackedMatrixSchemas, CheckedAccessesRefuseIndexesOutOfRange)
  {
    using M = TypeParam;
    using Row = typename M::Row;
    for (const size_t n : {size_t{0}, size_t{1}, size_t{4}})
      {
        M m(n);
        const M & cm = m;
        Model<M> model(n);
        const int64_t v = Row::column_min(0);
        for (const size_t i : {n, n + 1, No_Index})
          {
            EXPECT_THROW((void) cm.read(i, 0), std::out_of_range);
            EXPECT_THROW(m.write(i, 0, v), std::out_of_range);
            EXPECT_THROW((void) cm[i], std::out_of_range);
            EXPECT_THROW((void) m[i], std::out_of_range);
            EXPECT_THROW(m[i][0] = v, std::out_of_range);
          }
        for (const size_t j : {Row::num_cols, Row::num_cols + 1, No_Index})
          {
            EXPECT_FALSE(Row::valid(j, v));
            EXPECT_THROW((void) cm.read(n, j), std::out_of_range); // both wrong
            if (n == 0)
              continue;
            EXPECT_THROW((void) cm.read(n - 1, j), std::out_of_range);
            EXPECT_THROW(m.write(n - 1, j, v), std::out_of_range);
            EXPECT_THROW((void) cm[n - 1][j], std::out_of_range);
            EXPECT_THROW(m[n - 1][j] = v, std::out_of_range);
            EXPECT_THROW((void) cm(n - 1)[j], std::out_of_range);
            EXPECT_THROW((void) cm(n - 1).read(j), std::out_of_range);
            EXPECT_THROW(m(n - 1).write(j, v), std::out_of_range);
          }
        model.expect_equal(m, "after the refused accesses");
      }
  }

  TYPED_TEST(PackedMatrixSchemas, CompoundOperatorsStayInsideTheColumn)
  {
    using M = TypeParam;
    using Row = typename M::Row;
    M m(2);
    Model<M> model(2);
    for (size_t j = 0; j < Row::num_cols; ++j)
      {
        const int64_t lo = Row::column_min(j), hi = Row::column_max(j);
        if (lo == Min and hi == Max)
          {
            // The column holds every std::int64_t: the steps wrap around
            --m[1][j];
            EXPECT_EQ(m.read(1, j), Max);
            ++m[1][j];
            EXPECT_EQ(m.read(1, j), Min);
            m(1, j) = hi;
          }
        else
          {
            // At the ends, the checked operators refuse to leave the range
            EXPECT_THROW(--m[1][j], std::domain_error);
            EXPECT_THROW(m[1][j] -= 1, std::domain_error);
            EXPECT_EQ(m.read(1, j), lo);
            m(1, j) = hi;
            EXPECT_THROW(++m[1][j], std::domain_error);
            EXPECT_THROW(m[1][j] += 1, std::domain_error);
          }
        model.at(1, j) = hi;
        model.expect_equal(m, "after the refused steps");
        if (lo == hi)
          continue;
        // One step down and up again, through each of the proxies
        --m(1, j);
        EXPECT_EQ(m.read(1, j), hi - 1);
        ++m[1][j];
        EXPECT_EQ(m.read(1, j), hi);
        m[1][j] -= 1;
        m(1, j) += 1;
        EXPECT_EQ(m.read(1, j), hi);
        // The whole range in one step, in unsigned arithmetic
        const uint64_t span = static_cast<uint64_t>(hi) - static_cast<uint64_t>(lo);
        if (span <= static_cast<uint64_t>(Max))
          {
            m(1, j) -= static_cast<int64_t>(span);
            EXPECT_EQ(m.read(1, j), lo);
            m[1][j] += static_cast<int64_t>(span);
          }
        // A column assigned from another entry of the same column
        m(0, j) = m(1, j);
        m[0][j] = m[1][j];
        model.at(0, j) = hi;
        model.expect_equal(m, "after the steps");
      }
  }

  TYPED_TEST(PackedMatrixSchemas, RowsAreValues)
  {
    using M = TypeParam;
    using Row = typename M::Row;
    constexpr size_t n = Row::num_cols;
    const auto columns = std::make_index_sequence<Row::num_cols>();

    // Rows whose columns are all at the same corner, and rows with one
    // column apart from the others
    Array<Row> rows;
    Array<Array<int64_t>> tuples;
    auto add = [&] (const int64_t * values)
    {
      const Row checked = row_of<Row>(values, true, columns);
      const Row fast = row_of<Row>(values, false, columns);
      ASSERT_TRUE(checked == fast);
      Array<int64_t> tuple;
      for (size_t j = 0; j < n; ++j)
        {
          ASSERT_EQ(checked(j), values[j]);
          ASSERT_EQ(checked[j], values[j]);
          tuple.append(values[j]);
        }
      rows.append(checked);
      tuples.append(tuple);
    };
    int64_t values[Row::num_cols];
    for (int corner = 0; corner < 5; ++corner)
      {
        for (size_t j = 0; j < n; ++j)
          {
            const Array<int64_t> c = corner_values<Row>(j);
            values[j] = c(static_cast<size_t>(corner) % c.size());
          }
        add(values);
        for (size_t j = 0; j < n; ++j) // column j at its lowest, the rest as they are
          {
            const int64_t kept = values[j];
            values[j] = Row::column_min(j);
            add(values);
            values[j] = kept;
          }
      }

    // Rows compare as their tuples do
    for (size_t a = 0; a < rows.size(); ++a)
      for (size_t b = 0; b < rows.size(); ++b)
        {
          std::strong_ordering expected = std::strong_ordering::equal;
          for (size_t j = 0; j < n and expected == 0; ++j)
            expected = tuples(a)(j) <=> tuples(b)(j);
          ASSERT_TRUE((rows(a) <=> rows(b)) == expected) << a << " against " << b;
          ASSERT_EQ(rows(a) == rows(b), expected == 0);
          ASSERT_EQ(rows(a) < rows(b), expected < 0);
        }

    // A copy is independent of its origin
    Row copy = rows(0);
    for (size_t j = 0; j < n; ++j)
      copy(j) = Row::column_max(j);
    for (size_t j = 0; j < n; ++j)
      EXPECT_EQ(rows(0)(j), tuples(0)(j));
  }

  TYPED_TEST(PackedMatrixSchemas, CopiesMovesSwapsAndFills)
  {
    using M = TypeParam;
    using Row = typename M::Row;
    const size_t n = 6;
    M m(n);
    Model<M> model(n);
    for (size_t i = 0; i < n; ++i)
      for (size_t j = 0; j < Row::num_cols; ++j)
        {
          const Array<int64_t> c = corner_values<Row>(j);
          m(i, j) = c((i + j) % c.size());
          model.at(i, j) = c((i + j) % c.size());
        }

    M copy(m);
    EXPECT_TRUE(copy == m);
    model.expect_equal(copy, "copy");

    // The copy does not share its rows
    Model<M> lowest(n);
    copy.fill(Row::lowest());
    lowest.expect_equal(copy, "filled copy");
    model.expect_equal(m, "origin of the copy");
    const bool all_alike = Row::num_bits == 0; // a schema without bits has one row only
    EXPECT_EQ(copy == m, all_alike);

    // Two matrices that differ in one entry only, whichever its row
    for (size_t j = 0; j < Row::num_cols; ++j)
      {
        if (Row::column_min(j) == Row::column_max(j))
          continue;
        for (const size_t i : {size_t{0}, n/2, n - 1})
          {
            M changed(m);
            EXPECT_TRUE(changed == m);
            changed(i, j) = m(i, j) == Row::column_min(j) ? Row::column_max(j) : Row::column_min(j);
            EXPECT_FALSE(changed == m) << "row " << i << ", column " << j;
            EXPECT_TRUE(changed != m);
            EXPECT_FALSE(m == changed);
          }
      }

    M assigned(1);
    assigned = m;
    model.expect_equal(assigned, "assigned");

    M moved(std::move(assigned));
    model.expect_equal(moved, "moved");

    M target;
    EXPECT_EQ(target.rows(), 0u);
    target = std::move(moved);
    model.expect_equal(target, "move-assigned");

    M other(2, target(n - 1)); // every row equal to a given one
    EXPECT_EQ(other.rows(), 2u);
    EXPECT_TRUE(other(0) == target(n - 1) and other(1) == target(n - 1));
    other.swap(target);
    model.expect_equal(other, "swapped");
    EXPECT_EQ(target.rows(), 2u);
    EXPECT_FALSE(other == target); // not as many rows

    // The rows are contiguous and in order
    const M & cm = other;
    ASSERT_EQ(cm.end() - cm.begin(), static_cast<std::ptrdiff_t>(n));
    EXPECT_EQ(cm.data(), cm.begin());
    EXPECT_EQ(other.data(), other.begin());
    size_t i = 0;
    for (const Row & row : cm)
      {
        EXPECT_EQ(&row, &cm(i));
        EXPECT_TRUE(row == cm[i]);
        ++i;
      }
    EXPECT_EQ(i, n);
    for (size_t k = 0; k < n; ++k) // a hint: it changes nothing
      cm.prefetch(k);
    model.expect_equal(other, "prefetched");
    for (Row & row : other) // and can be written in place
      row = Row::lowest();
    lowest.expect_equal(other, "written through the range");
  }

  TYPED_TEST(PackedMatrixSchemas, RandomWritesAgainstAPlainMatrix)
  {
    using M = TypeParam;
    using Row = typename M::Row;
    for (const unsigned seed : {1u, 2u, 3u})
      {
        std::mt19937_64 rng(seed);
        const size_t n = 17;
        M m(n);
        Model<M> model(n);
        for (int step = 0; step < 3000; ++step)
          {
            const size_t i = rng() % n, j = rng() % Row::num_cols;
            const int64_t lo = Row::column_min(j), hi = Row::column_max(j);
            const uint64_t span = static_cast<uint64_t>(hi) - static_cast<uint64_t>(lo);
            const uint64_t whole = std::numeric_limits<uint64_t>::max();
            const uint64_t offset = span == whole ? rng() : rng() % (span + 1);
            const int64_t v = static_cast<int64_t>(static_cast<uint64_t>(lo) + offset);
            const Path path = static_cast<Path>(rng() % static_cast<unsigned>(Path::last));
            write_through(m, path, i, j, v);
            model.at(i, j) = v;
            // The row that was written, and its neighbours in the array
            for (const size_t r : {i, (i + 1) % n, (i + n - 1) % n})
              for (size_t c = 0; c < Row::num_cols; ++c)
                ASSERT_EQ(m.read(r, c), model.at(r, c)) << "seed " << seed << ", step " << step;
          }
        model.expect_equal(m, "after the random writes");
      }
  }

  TYPED_TEST(PackedMatrixSchemas, AMatrixWithoutRows)
  {
    using M = TypeParam;
    M m, also_empty(opaque(0));
    const M & cm = m;
    EXPECT_EQ(m.rows(), 0u);
    EXPECT_EQ(m.begin(), m.end());
    EXPECT_EQ(cm.begin(), cm.end());
    EXPECT_EQ(m.data(), nullptr);
    EXPECT_EQ(cm.data(), nullptr);
    EXPECT_TRUE(m == also_empty);
    m.fill(M::Row::lowest()); // nothing to fill
    M copy(also_empty);
    EXPECT_EQ(copy.rows(), 0u);
    EXPECT_TRUE(copy == m);
    M one(1);
    EXPECT_FALSE(one == m);
    m.swap(one);
    EXPECT_EQ(m.rows(), 1u);
    EXPECT_EQ(one.rows(), 0u);
  }

  // ------------------------------------------------------------------
  // Every width of a column, between two guards
  // ------------------------------------------------------------------

  /** @brief Check a column of a given range between two columns of 3 bits.
   *  @tparam C The column.
   *  @param width The bits that it must take.
   */
  template <Bit_Column C>
  void check_between_guards(const unsigned width)
  {
    using Row = Packed_Row<bits(3), C, bits(3)>;
    ASSERT_EQ(Row::column_bits(1), width);
    ASSERT_EQ(Row::num_bits, 6u + width);
    ASSERT_EQ(Row::column_min(1), C.lo);
    ASSERT_EQ(Row::column_max(1), C.hi);
    const Array<int64_t> values = corner_values<Row>(1);
    for (const int64_t guard : {int64_t{0}, int64_t{7}, int64_t{5}})
      for (size_t k = 0; k < values.size(); ++k)
        {
          Row r = Row::lowest();
          r(0) = guard;
          r(2) = 7 - guard;
          r(1) = values(k);
          ASSERT_EQ(r(1), values(k)) << "width " << width;
          ASSERT_EQ(r(0), guard) << "width " << width;
          ASSERT_EQ(r(2), 7 - guard) << "width " << width;
          ASSERT_TRUE(r == Row::make(guard, values(k), 7 - guard));
          // The guards written after the column, at both ends of theirs
          r(0) = 7 - guard;
          r(2) = guard;
          ASSERT_EQ(r(1), values(k)) << "width " << width;
          r[1] = Row::column_min(1); // and the column cleared under them
          ASSERT_EQ(r(0), 7 - guard);
          ASSERT_EQ(r(2), guard);
          ASSERT_EQ(r(1), Row::column_min(1));
        }
    const Array<int64_t> bad = invalid_values<Row>(1);
    for (size_t k = 0; k < bad.size(); ++k)
      {
        ASSERT_FALSE(Row::valid(1, bad(k)));
        ASSERT_THROW((void) Row::make(0, bad(k), 0), std::domain_error);
      }
  }

  /** @brief Check a column of a given range alone in its row.
   *  @tparam C The column.
   *  @param width The bits that it must take.
   */
  template <Bit_Column C>
  void check_alone(const unsigned width)
  {
    using Row = Packed_Row<C>;
    ASSERT_EQ(Row::num_bits, width);
    const size_t bytes = width <= 8 ? 1 : width <= 16 ? 2 : width <= 32 ? 4 : 8;
    ASSERT_EQ(sizeof(Row), bytes) << "width " << width;
    ASSERT_EQ(alignof(Row), sizeof(Row));
    const Array<int64_t> values = corner_values<Row>(0);
    Row r = Row::lowest();
    ASSERT_EQ(r(0), C.lo);
    for (size_t k = 0; k < values.size(); ++k)
      for (size_t over = 0; over < values.size(); ++over) // each value over each other one
        {
          r(0) = values(over);
          r[0] = values(k);
          ASSERT_EQ(r(0), values(k)) << "width " << width;
          ASSERT_TRUE(r == Row::make(values(k)));
          ASSERT_TRUE(r == Row::fast_make(values(k)));
        }
  }

  /** @brief Check the columns of every width in a pack of widths.
   *  @tparam W The widths.
   */
  template <size_t... W>
  void check_every_width(std::index_sequence<W...>)
  {
    (check_between_guards<bits(W)>(W), ...);            // 0 to 63 bits, from zero
    (check_between_guards<signed_bits(W + 1)>(W + 1), ...); // 1 to 64 bits, around zero
    (check_alone<bits(W)>(W), ...);
    (check_alone<signed_bits(W + 1)>(W + 1), ...);
  }

  TEST(PackedRowWidths, EveryWidthBetweenTwoGuards)
  {
    check_every_width(std::make_index_sequence<64>());
  }

  TEST(PackedRowWidths, RangesThatAreNotPowersOfTwo)
  {
    check_between_guards<between(-1, 3)>(3);
    check_between_guards<between(5, 6)>(1);
    check_between_guards<between(-500, 500)>(10);
    check_between_guards<between(1000000, 1000255)>(8);
    check_between_guards<between(Min, Min + 2)>(2);
    check_between_guards<between(Max - 2, Max)>(2);
    check_between_guards<between(Min, -1)>(63);
    check_between_guards<between(Min + 1, Max)>(64);
    check_between_guards<between(Min, Max - 1)>(64);
    check_between_guards<between(-1, Max)>(64);
    check_between_guards<between(42, 42)>(0);
    check_between_guards<between(Min, Min)>(0);
    check_between_guards<between(Max, Max)>(0);
  }

  // ------------------------------------------------------------------
  // The order of the rows, pair by pair
  // ------------------------------------------------------------------

  /** @brief Compare every pair of the rows built from some values per column.
   *  @tparam Row Type of the row, of three columns.
   *  @param a Values of column 0.
   *  @param b Values of column 1.
   *  @param c Values of column 2.
   *  @return The number of rows built.
   */
  template <class Row>
  size_t check_order_of_every_pair(const Array<int64_t> & a, const Array<int64_t> & b,
                                   const Array<int64_t> & c)
  {
    struct Entry
    {
      Row row;
      int64_t tuple[3];
    };
    Array<Entry> entries;
    for (size_t i = 0; i < a.size(); ++i)
      for (size_t j = 0; j < b.size(); ++j)
        for (size_t k = 0; k < c.size(); ++k)
          entries.append(Entry{Row::make(a(i), b(j), c(k)), {a(i), b(j), c(k)}});
    for (size_t x = 0; x < entries.size(); ++x)
      for (size_t y = 0; y < entries.size(); ++y)
        {
          std::strong_ordering expected = std::strong_ordering::equal;
          for (size_t j = 0; j < 3 and expected == 0; ++j)
            expected = entries(x).tuple[j] <=> entries(y).tuple[j];
          EXPECT_TRUE((entries(x).row <=> entries(y).row) == expected);
          EXPECT_EQ(entries(x).row == entries(y).row, expected == 0);
          EXPECT_EQ(entries(x).row != entries(y).row, expected != 0);
          EXPECT_EQ(entries(x).row < entries(y).row, expected < 0);
          EXPECT_EQ(entries(x).row >= entries(y).row, expected >= 0);
        }
    return entries.size();
  }

  /** @brief Every value of a range.
   *  @param lo The lowest.
   *  @param hi The highest.
   *  @return The values from `lo` to `hi`.
   */
  Array<int64_t> all_of(const int64_t lo, const int64_t hi)
  {
    Array<int64_t> values;
    for (int64_t v = lo; v <= hi; ++v)
      values.append(v);
    return values;
  }

  TEST(PackedRowOrder, EveryPairOfRowsOfOneWord)
  {
    // Every row of the schema: 5*4*4 tuples
    using Row = Packed_Row<between(-1, 3), bits(2), signed_bits(2)>;
    EXPECT_EQ(check_order_of_every_pair<Row>(all_of(-1, 3), all_of(0, 3), all_of(-2, 1)), 80u);
  }

  TEST(PackedRowOrder, EveryPairOfRowsOfSeveralWords)
  {
    // Three words; the corners of each column
    using Row = Packed_Row<signed_bits(64), bits(63), between(-1, 1)>;
    const size_t n =
      check_order_of_every_pair<Row>(corner_values<Row>(0), corner_values<Row>(1), all_of(-1, 1));
    EXPECT_EQ(n, 5u*5u*3u);
  }

  TEST(PackedRowOrder, EveryPairOfRowsWithColumnsThatShareAWord)
  {
    // 40 | 40 + 20: the last two columns share the second word
    using Row = Packed_Row<bits(40), signed_bits(40), bits(20)>;
    const size_t n = check_order_of_every_pair<Row>(corner_values<Row>(0), corner_values<Row>(1),
                                                    corner_values<Row>(2));
    EXPECT_EQ(n, 125u);
  }

  // ------------------------------------------------------------------
  // The builders of columns, at run time
  // ------------------------------------------------------------------

  /** @brief Call between() with arguments that the compiler cannot fold.
   *  @param lo The lowest value.
   *  @param hi The highest value.
   *  @return The column.
   */
  [[gnu::noinline]] Bit_Column between_at_run_time(const int64_t lo, const int64_t hi)
  {
    return between(lo, hi);
  }

  TEST(PackedColumns, TheBuildersValidateTheirArguments)
  {
    EXPECT_THROW((void) between_at_run_time(3, -1), std::domain_error);
    EXPECT_THROW((void) between_at_run_time(Max, Min), std::domain_error);
    EXPECT_THROW((void) between_at_run_time(1, 0), std::domain_error);
    EXPECT_NO_THROW((void) between_at_run_time(0, 0));
    EXPECT_NO_THROW((void) between_at_run_time(Min, Max));
    volatile unsigned n = 64;
    EXPECT_THROW((void) bits(n), std::domain_error);
    n = 65;
    EXPECT_THROW((void) signed_bits(n), std::domain_error);
    n = 0;
    EXPECT_THROW((void) signed_bits(n), std::domain_error);
    EXPECT_NO_THROW((void) bits(n));
    n = 63;
    EXPECT_EQ(bits(n).hi, Max);
    n = 64;
    EXPECT_EQ(signed_bits(n).lo, Min);
    EXPECT_EQ(signed_bits(n).hi, Max);
    for (unsigned width = 1; width <= 62; ++width)
      {
        n = width;
        EXPECT_EQ(bits(n).lo, 0);
        EXPECT_EQ(bits(n).hi, (int64_t{1} << width) - 1);
        EXPECT_EQ(signed_bits(n + 1).lo, -(int64_t{1} << width));
        EXPECT_EQ(signed_bits(n + 1).hi, (int64_t{1} << width) - 1);
      }
  }

  TEST(PackedRowMake, UnsignedValuesAboveTheHighestInt64AreRefused)
  {
    using Wide = Packed_Row<signed_bits(64)>;
    constexpr uint64_t above = uint64_t{1} << 63; // the lowest that does not fit
    // they would wrap to a value of the column
    EXPECT_THROW((void) Wide::make(std::numeric_limits<uint64_t>::max()), std::domain_error);
    EXPECT_THROW((void) Wide::make(above), std::domain_error);
    EXPECT_EQ(Wide::make(above - 1)(0), Max);
    EXPECT_EQ(Wide::make(uint64_t{0})(0), 0);

    using Small = Packed_Row<between(0, 100), bits(1)>;
    EXPECT_EQ(Small::make(uint64_t{42}, true)(0), 42);
    EXPECT_EQ(Small::make(42u, false)(1), 0);
    EXPECT_THROW((void) Small::make(uint64_t{101}, true), std::domain_error);
    EXPECT_THROW((void) Small::make(std::numeric_limits<uint64_t>::max(), true), std::domain_error);
    EXPECT_THROW((void) Small::make(-1, true), std::domain_error);
  }

  TEST(PackedRowTemporaries, TheAccessesOfATemporaryGiveValues)
  {
    // the value outlives the temporary row or matrix that it comes from
    auto a = Three::make(3, 2, 1)(0);
    auto b = Three::make(3, 2, 1)[1];
    auto c = Book(4, Book::Row::make(3, 15, 7, -500, 1, 99999))(2, 3);
    auto d = Book(4, Book::Row::make(3, 15, 7, -500, 1, 99999))[3][5];
    static_assert(std::is_same_v<decltype(a), int64_t> and std::is_same_v<decltype(b), int64_t>);
    static_assert(std::is_same_v<decltype(c), int64_t> and std::is_same_v<decltype(d), int64_t>);
    EXPECT_EQ(a, 3);
    EXPECT_EQ(b, 2);
    EXPECT_EQ(c, -500);
    EXPECT_EQ(d, 99999);

    // A row of a temporary matrix is a copy, which a reference keeps alive
    // after the matrix is gone (AddressSanitizer saw a reference to the
    // freed rows when it was not)
    const auto & row = Book(3, Book::Row::make(-1, 4, 999, 0, 0, 7))[2];
    const auto & unchecked = Book(3, Book::Row::make(2, 5, 1, -1, 1, 8))(1);
    EXPECT_EQ(row[0], -1);
    EXPECT_EQ(row(2), 999);
    EXPECT_EQ(row(5), 7);
    EXPECT_EQ(unchecked(0), 2);
    EXPECT_EQ(unchecked[3], -1);
    EXPECT_THROW((void) Book(3)[3], std::out_of_range);

    // the proxies of a row or a matrix that is not temporary still write
    Three r = Three::lowest();
    r(0) = 3;
    r[1] = 2;
    EXPECT_TRUE(r == Three::make(3, 2, -2));
    Book m(2);
    m(1, 3) = 7;
    m[0][2] = 8;
    m(1)(4) = 1;
    m[0][5] += 9;
    EXPECT_EQ(m(1, 3), 7);
    EXPECT_EQ(m(0, 2), 8);
    EXPECT_EQ(m(1, 4), 1);
    EXPECT_EQ(m(0, 5), 9);
  }

  TEST(PackedColumns, AConstantExpressionOfARow)
  {
    static_assert(row_at_compile_time());
    EXPECT_TRUE(row_at_compile_time()); // and the same at run time
  }

  // ------------------------------------------------------------------
  // Rows of more columns than the operands of a fold that Clang takes
  // ------------------------------------------------------------------

  /** @brief Column `j` of the wide rows.
   *
   *  It takes `j % 65` bits, from 0 to 64, and its kind of range is
   *  `j % 3`: with sign, from zero, or away from zero and not a power of
   *  two. As 65 and 3 have no common factor, the first 195 columns hold
   *  every width with every kind. A column without bits holds `j` alone.
   *
   *  @param j The column.
   *  @return Its range.
   */
  constexpr Bit_Column wide_column(const size_t j)
  {
    const unsigned w = static_cast<unsigned>(j % 65);
    const int64_t k = static_cast<int64_t>(j);
    if (w == 0)
      return between(k, k);
    switch (j % 3)
      {
      case 0: return signed_bits(w);
      case 1: return w == 64 ? between(Min, Max) : bits(w);
      default: return w == 64 ? between(-1, Max) : between(-k, -k + (int64_t{1} << (w - 1)));
      }
  }

  /** @brief The wide row and matrix whose columns are given by their indexes.
   *  @tparam S A std::index_sequence of the indexes.
   */
  template <class S>
  struct Wide_Of;

  /** @brief The wide row and matrix of the columns `wide_column(J)...`.
   *  @tparam J The indexes of the columns.
   */
  template <size_t... J>
  struct Wide_Of<std::index_sequence<J...>>
  {
    using Row = Packed_Row<wide_column(J)...>;        ///< The row.
    using Matrix = Packed_Matrix<wide_column(J)...>;  ///< The matrix.
  };

  /// One column more than the operands of a fold that Clang takes.
  constexpr size_t Wide_Cols = 257;

  /// Indexes of the columns of the wide row.
  constexpr auto wide_indexes = std::make_index_sequence<Wide_Cols>();

  using Wide = Wide_Of<std::make_index_sequence<Wide_Cols>>::Row;
  using Wide_Matrix = Wide_Of<std::make_index_sequence<Wide_Cols>>::Matrix;

  static_assert(Wide::num_cols == Wide_Cols and Wide_Matrix::cols() == Wide_Cols);
  static_assert(std::is_same_v<Wide_Matrix::Row, Wide>);
  static_assert(std::is_trivially_default_constructible_v<Wide>);
  static_assert(std::is_trivially_copyable_v<Wide>);

  /** @brief Words of 64 bits of the wide row, worked out apart from the header.
   *
   *  A column that does not fit in what is left of a word opens the next one.
   *
   *  @return The number of words.
   */
  constexpr size_t wide_words()
  {
    size_t words = 1, free = 64;
    for (size_t j = 0; j < Wide_Cols; ++j)
      {
        const size_t width = j % 65;
        if (width > free)
          {
            ++words;
            free = 64;
          }
        free -= width;
      }
    return words;
  }
  static_assert(sizeof(Wide) == 8*wide_words());

  /// The type `int` whatever the index: a pack of them as long as a pack of indexes.
  template <size_t>
  using Int = int;

  /** @brief Whether make() and fast_make() of the wide row both take as many `int` as indexes.
   *  @tparam I The indexes.
   *  @return True if both take them.
   */
  template <size_t... I>
  constexpr bool wide_takes(std::index_sequence<I...>)
  {
    return Makes<Wide, Int<I>...> and Fast_Makes<Wide, Int<I>...>;
  }

  /** @brief Whether make() or fast_make() of the wide row take as many `int` as indexes.
   *  @tparam I The indexes.
   *  @return True if one of them takes them.
   */
  template <size_t... I>
  constexpr bool wide_takes_any(std::index_sequence<I...>)
  {
    return Makes<Wide, Int<I>...> or Fast_Makes<Wide, Int<I>...>;
  }

  // One value per column, neither one less nor one more
  static_assert(wide_takes(std::make_index_sequence<Wide_Cols>()));
  static_assert(not wide_takes_any(std::make_index_sequence<Wide_Cols - 1>()));
  static_assert(not wide_takes_any(std::make_index_sequence<Wide_Cols + 1>()));

  /** @brief Whether make() of the wide row takes `T` in column `K` and `int` elsewhere.
   *  @tparam K The column.
   *  @tparam T The type.
   *  @tparam I The indexes of the columns.
   *  @return True if it takes them.
   */
  template <size_t K, class T, size_t... I>
  constexpr bool wide_makes(std::index_sequence<I...>)
  {
    return Makes<Wide, std::conditional_t<I == K, T, int>...>;
  }

  /** @brief Whether fast_make() of the wide row takes `T` in column `K` and `int` elsewhere.
   *  @tparam K The column.
   *  @tparam T The type.
   *  @tparam I The indexes of the columns.
   *  @return True if it takes them.
   */
  template <size_t K, class T, size_t... I>
  constexpr bool wide_fast_makes(std::index_sequence<I...>)
  {
    return Fast_Makes<Wide, std::conditional_t<I == K, T, int>...>;
  }

  /** @brief Whether make() and fast_make() refuse a `double` in every column.
   *  @tparam K The columns.
   *  @return True if both refuse it in each of them.
   */
  template <size_t... K>
  constexpr bool wide_refuses_a_double_anywhere(std::index_sequence<K...>)
  {
    const bool refused[] = {(not wide_makes<K, double>(wide_indexes) and
                             not wide_fast_makes<K, double>(wide_indexes))...};
    for (const bool r : refused)
      if (not r)
        return false;
    return true;
  }

  // Any integer of at most 64 bits in any column, the last ones included...
  static_assert(wide_makes<0, bool>(wide_indexes) and wide_fast_makes<0, uint64_t>(wide_indexes));
  static_assert(wide_makes<256, uint64_t>(wide_indexes));
  static_assert(wide_fast_makes<256, signed char>(wide_indexes));
  // ... and nothing else in any of them
  static_assert(wide_refuses_a_double_anywhere(wide_indexes));
  static_assert(not wide_makes<1, float>(wide_indexes) and not wide_fast_makes<1, float>(wide_indexes));
  static_assert(not wide_makes<255, Rvalue_Only>(wide_indexes));
  static_assert(not wide_fast_makes<255, Rvalue_Only>(wide_indexes));
  static_assert(not wide_makes<256, Throws>(wide_indexes));
  static_assert(not wide_fast_makes<256, Throws>(wide_indexes));
  static_assert(not wide_makes<256, std::nullptr_t>(wide_indexes));

  /// Patterns of values that wide_values() gives.
  constexpr size_t Wide_Patterns = 7;

  /** @brief Values of every column of the wide row.
   *  @param pattern From 0 to 4, corner `pattern + j` of column `j`, so
   *         that neighbours differ; 5, every column at its lowest value; 6,
   *         at its highest.
   *  @param[out] v The values, one per column.
   */
  void wide_values(const size_t pattern, int64_t (&v)[Wide_Cols])
  {
    for (size_t j = 0; j < Wide_Cols; ++j)
      if (pattern == 5)
        v[j] = Wide::column_min(j);
      else if (pattern == 6)
        v[j] = Wide::column_max(j);
      else
        {
          const Array<int64_t> c = corner_values<Wide>(j);
          v[j] = c((pattern + j) % c.size());
        }
  }

  TEST(PackedRowWide, EveryColumnHasItsRangeAndItsBits)
  {
    size_t bits_of_the_row = 0;
    for (size_t j = 0; j < Wide_Cols; ++j)
      {
        EXPECT_EQ(Wide::column_bits(j), j % 65) << "column " << j;
        EXPECT_EQ(Wide::column_min(j), wide_column(j).lo) << "column " << j;
        EXPECT_EQ(Wide::column_max(j), wide_column(j).hi) << "column " << j;
        EXPECT_EQ(Wide::lowest()(j), wide_column(j).lo) << "column " << j;
        bits_of_the_row += j % 65;
      }
    EXPECT_EQ(Wide::num_bits, bits_of_the_row);
    EXPECT_EQ(sizeof(Wide), 8*wide_words());
    EXPECT_TRUE(Wide{} == Wide::lowest());
  }

  TEST(PackedRowWide, MakeAndFastMakePlaceEveryValueInItsColumn)
  {
    int64_t v[Wide_Cols];
    for (size_t pattern = 0; pattern < Wide_Patterns; ++pattern)
      {
        wide_values(pattern, v);
        const Wide checked = row_of<Wide>(v, true, wide_indexes);
        const Wide fast = row_of<Wide>(v, false, wide_indexes);
        Wide one_by_one = Wide::lowest(); // the columns written one at a time
        for (size_t j = 0; j < Wide_Cols; ++j)
          one_by_one(j) = v[j];
        ASSERT_TRUE(checked == fast) << "pattern " << pattern;
        ASSERT_TRUE(checked == one_by_one) << "pattern " << pattern;
        for (size_t j = 0; j < Wide_Cols; ++j)
          {
            ASSERT_EQ(checked(j), v[j]) << "pattern " << pattern << ", column " << j;
            ASSERT_EQ(checked[j], v[j]) << "pattern " << pattern << ", column " << j;
          }
      }
  }

  TEST(PackedRowWide, MakeChecksEveryValueAgainstItsOwnColumn)
  {
    int64_t v[Wide_Cols];
    wide_values(6, v); // every column at its highest value
    size_t refused = 0;
    for (size_t j = 0; j < Wide_Cols; ++j)
      {
        const Array<int64_t> bad = invalid_values<Wide>(j);
        for (size_t k = 0; k < bad.size(); ++k)
          {
            const int64_t kept = v[j];
            v[j] = bad(k);
            try
              {
                (void) row_of<Wide>(v, true, wide_indexes);
                ADD_FAILURE() << "column " << j << " took " << bad(k);
              }
            catch (const std::domain_error & e)
              {
                // The column whose range the value is out of, not another
                const std::string what = e.what();
                EXPECT_TRUE(what.ends_with(" of column " + std::to_string(j))) << what;
                ++refused;
              }
            v[j] = kept;
          }
      }
    EXPECT_GT(refused, 3*Wide_Cols); // nearly every column has four values to refuse

    // With two values out of range, make() reports the first one
    const std::pair<size_t, size_t> pairs[] = {{0, 256}, {255, 256}, {3, 200}};
    for (const auto & [first, second] : pairs)
      {
        const int64_t kept_first = v[first], kept_second = v[second];
        v[first] = invalid_values<Wide>(first)(0);
        v[second] = invalid_values<Wide>(second)(0);
        try
          {
            (void) row_of<Wide>(v, true, wide_indexes);
            ADD_FAILURE() << "columns " << first << " and " << second;
          }
        catch (const std::domain_error & e)
          {
            const std::string what = e.what();
            EXPECT_TRUE(what.ends_with(" of column " + std::to_string(first))) << what;
          }
        v[first] = kept_first;
        v[second] = kept_second;
      }
  }

  /** @brief A value of column `j` of the wide row: its highest on odd
   *         columns, its lowest on even ones.
   *  @param j The column.
   *  @return The value.
   */
  constexpr int64_t wide_end(const size_t j)
  {
    return j % 2 == 1 ? wide_column(j).hi : wide_column(j).lo;
  }

  /** @brief Build the wide row with make() and fast_make() and read it back.
   *  @tparam J The indexes of the columns.
   *  @return True if both rows are equal and hold their values.
   */
  template <size_t... J>
  constexpr bool wide_row_at_compile_time(std::index_sequence<J...>)
  {
    const Wide checked = Wide::make(wide_end(J)...);
    if (not (checked == Wide::fast_make(wide_end(J)...)))
      return false;
    for (size_t j = 0; j < Wide_Cols; ++j)
      if (checked(j) != wide_end(j))
        return false;
    return true;
  }

  TEST(PackedRowWide, AConstantExpressionOfAWideRow)
  {
    static_assert(wide_row_at_compile_time(wide_indexes));
    EXPECT_TRUE(wide_row_at_compile_time(wide_indexes)); // and the same at run time
  }

  TEST(PackedRowWide, RowsCompareAsTheirTuplesWhereverTheyDiffer)
  {
    // Two rows that agree up to column j and differ there: the one with the
    // lower value there is the lower row, whatever the columns after it
    int64_t middle[Wide_Cols];
    wide_values(2, middle);
    size_t compared = 0;
    for (size_t j = 0; j < Wide_Cols; ++j)
      {
        if (Wide::column_min(j) == Wide::column_max(j))
          continue;
        Wide low = row_of<Wide>(middle, false, wide_indexes), high = low;
        low(j) = Wide::column_min(j);
        high(j) = Wide::column_max(j);
        for (size_t c = j + 1; c < Wide_Cols; ++c)
          {
            low(c) = Wide::column_max(c);
            high(c) = Wide::column_min(c);
          }
        ASSERT_TRUE(low < high) << "column " << j;
        ASSERT_TRUE((low <=> high) == std::strong_ordering::less) << "column " << j;
        ASSERT_TRUE((high <=> low) == std::strong_ordering::greater) << "column " << j;
        ASSERT_FALSE(low == high) << "column " << j;
        ASSERT_TRUE((low <=> low) == std::strong_ordering::equal) << "column " << j;
        ++compared;
      }
    EXPECT_EQ(compared, Wide_Cols - 4); // all but the four columns without bits
  }

  TEST(PackedMatrixWide, EveryWayOfWritingAgainstAPlainMatrix)
  {
    std::mt19937_64 rng(Wide_Cols);
    const size_t n = 5;
    Wide_Matrix m(n);
    Model<Wide_Matrix> model(n);
    model.expect_equal(m, "built");
    for (int step = 0; step < 3000; ++step)
      {
        const size_t i = rng() % n, j = rng() % Wide_Cols;
        const int64_t lo = Wide::column_min(j), hi = Wide::column_max(j);
        const uint64_t span = static_cast<uint64_t>(hi) - static_cast<uint64_t>(lo);
        const uint64_t whole = std::numeric_limits<uint64_t>::max();
        const uint64_t offset = span == whole ? rng() : rng() % (span + 1);
        const int64_t v = static_cast<int64_t>(static_cast<uint64_t>(lo) + offset);
        const Path path = static_cast<Path>(rng() % static_cast<unsigned>(Path::last));
        write_through(m, path, i, j, v);
        model.at(i, j) = v;
        for (size_t c = 0; c < Wide_Cols; ++c) // the row that was written
          ASSERT_EQ(m.read(i, c), model.at(i, c)) << "step " << step << ", column " << c;
      }
    model.expect_equal(m, "after the random writes");

    // Whole rows, built with make() and fast_make()
    int64_t v[Wide_Cols];
    for (size_t pattern = 0; pattern < Wide_Patterns; ++pattern)
      {
        wide_values(pattern, v);
        const size_t i = pattern % n;
        m(i) = row_of<Wide>(v, pattern % 2 == 0, wide_indexes);
        for (size_t j = 0; j < Wide_Cols; ++j)
          model.at(i, j) = v[j];
        model.expect_equal(m, "after a whole row");
      }

    for (size_t i = 0; i < n; ++i) // a row of many cache lines: the hint changes nothing
      m.prefetch(i);
    model.expect_equal(m, "prefetched");

    Wide_Matrix copy(m);
    EXPECT_TRUE(copy == m);
    copy(n - 1, Wide_Cols - 1) = m(n - 1, Wide_Cols - 1) == 0 ? 1 : 0;
    EXPECT_FALSE(copy == m);
  }

  // ------------------------------------------------------------------
  // Columns given as an array
  // ------------------------------------------------------------------

  /** @brief The columns of the wide row, as an array.
   *  @return `wide_column(j)` for each column `j`.
   */
  constexpr std::array<Bit_Column, Wide_Cols> wide_columns_array()
  {
    std::array<Bit_Column, Wide_Cols> columns{};
    for (size_t j = 0; j < Wide_Cols; ++j)
      columns[j] = wide_column(j);
    return columns;
  }

  /// The columns of the wide row.
  constexpr auto wide_columns = wide_columns_array();

  // The same types as with one template argument per column, from a
  // variable or from a call, and more columns than a fold takes
  static_assert(std::is_same_v<Packed_Row_Of<wide_columns>, Wide>);
  static_assert(std::is_same_v<Packed_Matrix_Of<wide_columns>, Wide_Matrix>);
  static_assert(std::is_same_v<Packed_Row_Of<wide_columns_array()>, Wide>);

  /// Columns of every kind, from 0 to 64 bits.
  using Mixed = Packed_Matrix<bits(1), bits(8), bits(11), signed_bits(16), between(-1, 3),
                              between(7, 7), signed_bits(64), bits(0)>;

  /// The columns of Mixed, as an array whose size is deduced.
  constexpr std::array mixed_columns{bits(1),        bits(8),       bits(11),
                                     signed_bits(16), between(-1, 3), between(7, 7),
                                     signed_bits(64), bits(0)};

  /// The columns of Mixed, as a C array.
  constexpr Bit_Column mixed_c_array[] = {bits(1),        bits(8),       bits(11),
                                          signed_bits(16), between(-1, 3), between(7, 7),
                                          signed_bits(64), bits(0)};

  static_assert(std::is_same_v<Packed_Matrix_Of<mixed_columns>, Mixed>);
  static_assert(std::is_same_v<Packed_Row_Of<mixed_columns>, Mixed::Row>);
  static_assert(std::is_same_v<Packed_Matrix_Of<std::to_array(mixed_c_array)>, Mixed>);
  static_assert(std::is_same_v<Packed_Matrix_Of<std::array{bits(1), bits(8), bits(11),
                                                           signed_bits(16), between(-1, 3),
                                                           between(7, 7), signed_bits(64),
                                                           bits(0)}>,
                               Mixed>); // written in place
  static_assert(std::is_same_v<Packed_Matrix_Of<std::array{signed_bits(64)}>,
                               Packed_Matrix<signed_bits(64)>>); // one column

  // Two arrays with the same columns give the same type; in another order,
  // another type
  constexpr auto mixed_copy = mixed_columns;
  static_assert(std::is_same_v<Packed_Matrix_Of<mixed_copy>, Packed_Matrix_Of<mixed_columns>>);
  static_assert(not std::is_same_v<Packed_Matrix_Of<std::array{bits(8), bits(1)}>,
                                   Packed_Matrix_Of<std::array{bits(1), bits(8)}>>);

  /// Whether Packed_Row_Of takes a value as its columns.
  template <auto Columns>
  concept Row_Of_Takes = requires { typename Packed_Row_Of<Columns>; };

  /// Whether Packed_Matrix_Of takes a value as its columns.
  template <auto Columns>
  concept Matrix_Of_Takes = requires { typename Packed_Matrix_Of<Columns>; };

  // Only a std::array of Bit_Column, of 1 to 65535 of them
  static_assert(Row_Of_Takes<mixed_columns> and Matrix_Of_Takes<mixed_columns>);
  static_assert(not Row_Of_Takes<mixed_c_array> and not Matrix_Of_Takes<mixed_c_array>); // a pointer
  static_assert(not Row_Of_Takes<std::array<Bit_Column, 0>{}>);
  static_assert(not Matrix_Of_Takes<std::array<Bit_Column, 0>{}>);
  static_assert(not Matrix_Of_Takes<std::array{1, 2, 3}>);
  static_assert(not Matrix_Of_Takes<bits(3)> and not Matrix_Of_Takes<42>);
  static_assert(packed_matrix_detail::Column_Array<std::array<Bit_Column, 1>>);
  static_assert(packed_matrix_detail::Column_Array<std::array<Bit_Column, 65535>>);
  static_assert(not packed_matrix_detail::Column_Array<std::array<Bit_Column, 65536>>);
  static_assert(packed_matrix_detail::Column_Array<const std::array<Bit_Column, 3>>);

  /** @brief Whether Columns_At gives a row for a value, with no constraint in front of it.
   *
   *  MSVC works out Packed_Row_Of and Packed_Matrix_Of before it checks
   *  their constraint, so it reaches Columns_At with an array of anything:
   *  Columns_At must give no row for it, and not fail to compile.
   *
   *  @tparam Columns The value.
   *  @tparam N The number of its entries.
   */
  template <auto Columns, size_t N>
  concept Columns_At_Gives_A_Row = requires {
    typename packed_matrix_detail::Columns_At<Columns, std::make_index_sequence<N>>::Row;
  };

  static_assert(Columns_At_Gives_A_Row<mixed_columns, 8>);
  static_assert(not Columns_At_Gives_A_Row<std::array{1, 2, 3}, 3>);
  static_assert(not Columns_At_Gives_A_Row<std::array<Bit_Column, 0>{}, 0>);
  static_assert(not Columns_At_Gives_A_Row<mixed_c_array, 8>); // a pointer, which [] would take
  static_assert(not Columns_At_Gives_A_Row<bits(3), 1>);

  /** @brief Columns of 1 to 16 bits, mixed, every fourth one with sign.
   *  @tparam N Number of columns.
   *  @return The columns.
   */
  template <size_t N>
  constexpr std::array<Bit_Column, N> small_columns()
  {
    std::array<Bit_Column, N> columns{};
    for (size_t j = 0; j < N; ++j)
      {
        const unsigned width = 1 + static_cast<unsigned>((j*7 + j/3) % 16);
        columns[j] = j % 4 == 3 ? signed_bits(width) : bits(width);
      }
    return columns;
  }

  TEST(PackedMatrixOf, ManySmallColumnsBuiltByCode)
  {
    constexpr auto columns = small_columns<300>();
    using M = Packed_Matrix_Of<columns>;
    using Row = M::Row;
    static_assert(M::cols() == 300 and Row::num_cols == 300);
    for (size_t j = 0; j < M::cols(); ++j)
      {
        ASSERT_EQ(Row::column_min(j), columns[j].lo) << "column " << j;
        ASSERT_EQ(Row::column_max(j), columns[j].hi) << "column " << j;
      }

    M m(3);
    Model<M> model(3);
    for (size_t j = 0; j < M::cols(); ++j) // one entry at a time
      {
        m[1][j] = columns[j].hi;
        model.at(1, j) = columns[j].hi;
      }
    model.expect_equal(m, "the middle row at its highest values");

    Row r{}; // a whole row, written on a copy
    for (size_t j = 0; j < M::cols(); ++j)
      {
        const int64_t v = j % 2 == 1 ? columns[j].hi : columns[j].lo + 1;
        r(j) = v;
        model.at(2, j) = v;
      }
    m(2) = r;
    model.expect_equal(m, "a row written on a copy");
  }

  // ------------------------------------------------------------------
  // What the unchecked writes do with a value out of range
  // ------------------------------------------------------------------

# ifdef NDEBUG
  // Without assertions, the value is masked: its column is left with an
  // unspecified value and no other column changes
  TEST(PackedMatrixUnchecked, AValueOutOfRangeStaysInItsColumn)
  {
    Book m(3);
    Model<Book> model(3);
    for (size_t i = 0; i < 3; ++i)
      for (size_t j = 0; j < Book::cols(); ++j)
        {
          m(i, j) = Book::Row::column_max(j);
          model.at(i, j) = Book::Row::column_max(j);
        }
    for (size_t j = 0; j < Book::cols(); ++j)
      {
        const Array<int64_t> bad = invalid_values<Book::Row>(j);
        for (size_t k = 0; k < bad.size(); ++k)
          {
            m.fast_write(1, j, bad(k));
            model.expect_equal_but(m, 1, j, "after an invalid fast_write()");
            m(1, j) = bad(k);
            model.expect_equal_but(m, 1, j, "after an invalid write through the proxy");
            m(1, j) = Book::Row::column_max(j); // a valid value puts it right again
            model.expect_equal(m, "after an invalid unchecked write");

            int64_t values[6];
            for (size_t c = 0; c < 6; ++c)
              values[c] = Book::Row::column_max(c);
            values[j] = bad(k);
            const Book::Row row = row_of<Book::Row>(values, false, std::make_index_sequence<6>());
            for (size_t c = 0; c < 6; ++c)
              if (c != j)
                {
                  EXPECT_EQ(row(c), values[c]);
                }
          }
      }
  }
# else
  // With assertions, the unchecked accesses stop at a wrong argument
  TEST(PackedMatrixUncheckedDeathTest, AssertionsCatchWrongArguments)
  {
    Book m(2);
    const Book & cm = m;
    EXPECT_DEATH(m(0, 1) = 16, "valid");                                      // a value
    EXPECT_DEATH((void) Book::Row::fast_make(0, 0, 1001, 0, 0, 0), "valid"); // a value of a row
    EXPECT_DEATH((void) cm(0).fast_read(6), "num_cols");                     // a column
    EXPECT_DEATH((void) Packed_Row<signed_bits(64)>::fast_make(std::numeric_limits<uint64_t>::max()),
                 "fits_in_int64");                                           // not an int64_t
  }
# endif
}
