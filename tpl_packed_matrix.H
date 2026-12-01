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

/** @file tpl_packed_matrix.H
 *  @brief Matrix whose columns are bit fields sized from integer ranges.
 *
 *  `Aleph::Packed_Matrix` keeps one small integer per column in every row.
 *  The inclusive range of each column is part of the type, and from it the
 *  compiler works out how many bits the column takes and where they go:
 *
 *  @code
 *  using Book = Packed_Matrix<between(-1, 3), bits(4), between(0, 1000)>;
 *  static_assert(sizeof(Book::Row) == 4);  // 3 + 4 + 10 = 17 bits
 *
 *  Book m(1000);                           // 1000 rows
 *  m(7, 2) = 250;                          // unchecked
 *  m[7][2] = 250;                          // checked: indexes and value
 *  m(8) = Book::Row::make(-1, 15, 0);      // a whole row at once
 *  @endcode
 *
 *  A column that holds the integers of `[lo, hi]` takes
 *  `std::bit_width(hi - lo)` bits, the fewest that tell its values apart,
 *  and stores `v - lo` in them. A row is rounded up to one word of 8, 16,
 *  32 or 64 bits, or to several words of 64 bits when it needs more than
 *  64; a column never straddles two words. Every shift and mask is a
 *  compile-time constant, so reading a column whose index is a constant
 *  costs a load, a shift and a mask.
 *
 *  As in Aleph::Array, `operator()` does not check and `operator[]` does.
 *
 *  With many columns, Packed_Row_Of and Packed_Matrix_Of take them from a
 *  `std::array` of Bit_Column, which code can build:
 *
 *  @code
 *  constexpr auto columns = [] {
 *    std::array<Bit_Column, 300> c{};
 *    for (size_t j = 0; j < c.size(); ++j)
 *      c[j] = j % 3 == 0 ? bits(1) : j % 3 == 1 ? bits(8) : signed_bits(11);
 *    return c;
 *  }();
 *  using Wide = Packed_Matrix_Of<columns>;  // 300 columns
 *  @endcode
 *
 *  @see Packed_Row
 *  @see Packed_Matrix
 *  @see Packed_Row_Of
 *  @see Packed_Matrix_Of
 *  @ingroup Sequences
 */

#ifndef ALEPH_TPL_PACKED_MATRIX_H
#define ALEPH_TPL_PACKED_MATRIX_H

#include <array>
#include <bit>
#include <cassert>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>

#include <ah-errors.H>
#include <tpl_array.H>

namespace Aleph {

/** @brief Inclusive range of the integers that a column holds.
 *
 *  A structural type, so that its values can be template arguments of
 *  Packed_Row and Packed_Matrix. Build it with between(), bits() or
 *  signed_bits(), which validate their arguments.
 *
 *  @ingroup Sequences
 */
struct Bit_Column
{
  std::int64_t lo;  ///< Lowest value of the column.
  std::int64_t hi;  ///< Highest value of the column; not less than `lo`.
};

/** @brief Column that holds the integers of `[lo, hi]`.
 *
 *  It takes `std::bit_width(hi - lo)` bits: none if `lo == hi`, and 64 if
 *  the range spans every `std::int64_t`.
 *
 *  @param[in] lo Lowest value.
 *  @param[in] hi Highest value.
 *  @return The column.
 *  @throws std::domain_error if `lo > hi`. As a template argument, that is
 *          a compile-time error.
 *  @ingroup Sequences
 */
[[nodiscard]] constexpr Bit_Column between(const std::int64_t lo, const std::int64_t hi)
{
  ah_domain_error_if(lo > hi) << "between(" << lo << ", " << hi << "): the range is empty";
  return {lo, hi};
}

/** @brief Column of `n` bits without sign: the integers of `[0, 2^n - 1]`.
 *
 *  @param[in] n Number of bits, at most 63.
 *  @return The column.
 *  @throws std::domain_error if `n > 63`: the highest value would not fit
 *          in `std::int64_t`. As a template argument, that is a
 *          compile-time error.
 *  @ingroup Sequences
 */
[[nodiscard]] constexpr Bit_Column bits(const unsigned n)
{
  ah_domain_error_if(n > 63) << "bits(" << n << "): at most 63 bits";
  return {0, static_cast<std::int64_t>((std::uint64_t{1} << n) - 1)};
}

/** @brief Column of `n` bits with sign: the integers of
 *         `[-2^(n-1), 2^(n-1) - 1]`.
 *
 *  @param[in] n Number of bits, from 1 to 64.
 *  @return The column.
 *  @throws std::domain_error if `n` is 0 or greater than 64. As a template
 *          argument, that is a compile-time error.
 *  @ingroup Sequences
 */
[[nodiscard]] constexpr Bit_Column signed_bits(const unsigned n)
{
  ah_domain_error_if(n < 1 or n > 64) << "signed_bits(" << n << "): from 1 to 64 bits";
  const std::int64_t lo =
    n == 64 ? std::numeric_limits<std::int64_t>::min() : -(std::int64_t{1} << (n - 1));
  return {lo, -(lo + 1)};
}

/// @internal Implementation details; not a stable public interface.
namespace packed_matrix_detail {

/// Most columns of a row: Layout keeps the index of the word of a column in 16 bits.
inline constexpr size_t max_columns = 65535;

/** @brief Where every column of a row lives.
 *  @tparam N Number of columns.
 */
template <size_t N>
struct Layout
{
  std::array<std::int64_t, N> lo{};      ///< Lowest value of each column.
  std::array<std::int64_t, N> hi{};      ///< Highest value of each column.
  std::array<std::uint64_t, N> mask{};   ///< The low `width` bits of each column.
  std::array<unsigned char, N> width{};  ///< Bits of each column.
  std::array<unsigned char, N> shift{};  ///< Position of each column inside its word.
  std::array<unsigned short, N> word{};  ///< Word of the row that holds each column.
  unsigned bits = 0;                     ///< Sum of the widths.
  unsigned word_bits = 64;               ///< Bits of a word of the row: 8, 16, 32 or 64.
  unsigned words = 1;                    ///< Words of a row.
};

/** @brief Place the columns of a row.
 *
 *  Columns go from the most significant bit of the first word down, in
 *  their order, so that comparing the words of two rows compares their
 *  tuples of values. A column that does not fit in what is left of a word
 *  starts the next one.
 *
 *  @tparam N Number of columns.
 *  @param[in] cols Ranges of the columns, each with `lo <= hi`.
 *  @return The layout.
 */
template <size_t N>
[[nodiscard]] constexpr Layout<N> make_layout(const std::array<Bit_Column, N> &cols) noexcept
{
  Layout<N> l;
  for (size_t j = 0; j < N; ++j)
    {
      // In unsigned arithmetic: hi - lo overflows a std::int64_t when the
      // range spans more than half of its values
      const std::uint64_t span =
        static_cast<std::uint64_t>(cols[j].hi) - static_cast<std::uint64_t>(cols[j].lo);
      l.lo[j] = cols[j].lo;
      l.hi[j] = cols[j].hi;
      l.width[j] = static_cast<unsigned char>(std::bit_width(span));
      l.mask[j] = l.width[j] == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << l.width[j]) - 1;
      l.bits += l.width[j];
    }
  l.word_bits = l.bits <= 8 ? 8 : l.bits <= 16 ? 16 : l.bits <= 32 ? 32 : 64;

  unsigned word = 0, free = l.word_bits;
  for (size_t j = 0; j < N; ++j)
    {
      if (l.width[j] > free)
        {
          ++word;
          free = l.word_bits;
        }
      free -= l.width[j];
      l.word[j] = static_cast<unsigned short>(word);
      // A column without bits is read with a null mask: any shift below
      // the width of the word serves
      l.shift[j] = static_cast<unsigned char>(l.width[j] == 0 ? 0 : free);
    }
  l.words = word + 1;
  return l;
}

/** @brief Unsigned type of the given number of bits.
 *  @tparam Bits 8, 16, 32 or 64.
 */
template <unsigned Bits>
using Word_Of =
  std::conditional_t<Bits == 8, std::uint8_t,
                     std::conditional_t<Bits == 16, std::uint16_t,
                                        std::conditional_t<Bits == 32, std::uint32_t, std::uint64_t>>>;

/** @brief An integer type that make() and fast_make() take: at most 64 bits.
 *  @tparam V The type.
 */
template <class V>
concept Column_Integer = std::integral<V> and sizeof(V) <= sizeof(std::int64_t);

/** @brief Test whether every flag of an array is set.
 *
 *  It walks the columns of a row without a fold expression: Clang refuses
 *  a fold of more than 256 operands, and with it a row of more columns.
 *
 *  @tparam N Number of flags.
 *  @param[in] flags The flags.
 *  @return True if no flag is false; true for an empty array.
 */
template <size_t N>
[[nodiscard]] constexpr bool all_true(const std::array<bool, N> &flags) noexcept
{
  for (const bool f : flags)
    if (not f)
      return false;
  return true;
}

/** @brief Test whether make() and fast_make() take every type of a pack.
 *
 *  The same as a fold of Column_Integer over the pack, which Clang refuses
 *  beyond 256 types; a pack of constrained parameters, as in
 *  `Column_Integer... Vs`, is checked by such a fold.
 *
 *  @tparam Vs The types.
 */
template <class... Vs>
inline constexpr bool all_column_integers =
  all_true(std::array<bool, sizeof...(Vs)>{Column_Integer<Vs>...});

/** @brief Test whether an integer is a value of std::int64_t.
 *  @tparam V Its type.
 *  @param[in] v The integer.
 *  @return False only for an unsigned integer above the highest
 *          `std::int64_t`.
 */
template <Column_Integer V>
[[nodiscard]] constexpr bool fits_in_int64([[maybe_unused]] const V v) noexcept
{
  if constexpr (std::is_unsigned_v<V> and sizeof(V) == sizeof(std::int64_t))
    return v <= static_cast<V>(std::numeric_limits<std::int64_t>::max());
  else
    return true;
}

// The errors of the checked accesses, out of line: with its message built
// where the check is, an accessor is too big for Clang to inline it

/** @brief Report a column index that is out of range.
 *  @param[in] j The index.
 *  @param[in] num_cols Number of columns.
 *  @throws std::out_of_range always.
 */
[[noreturn, gnu::noinline, gnu::cold]] inline void throw_bad_column(const size_t j,
                                                                    const size_t num_cols)
{
  ah_out_of_range_error() << "Packed_Row: column " << j << " is out of range: there are "
                          << num_cols << " columns";
}

/** @brief Report a row index that is out of range.
 *  @param[in] i The index.
 *  @param[in] num_rows Number of rows.
 *  @throws std::out_of_range always.
 */
[[noreturn, gnu::noinline, gnu::cold]] inline void throw_bad_row(const size_t i, const size_t num_rows)
{
  ah_out_of_range_error() << "Packed_Matrix: row " << i << " is out of range: there are "
                          << num_rows << " rows";
}

/** @brief Report a value that is outside the range of its column.
 *  @param[in] j The column.
 *  @param[in] v The value.
 *  @param[in] lo Lowest value of the column.
 *  @param[in] hi Highest value of the column.
 *  @throws std::domain_error always.
 */
[[noreturn, gnu::noinline, gnu::cold]] inline void throw_bad_value(const size_t j,
                                                                   const std::int64_t v,
                                                                   const std::int64_t lo,
                                                                   const std::int64_t hi)
{
  ah_domain_error() << "Packed_Row: " << v << " is not in the range [" << lo << ", " << hi
                    << "] of column " << j;
}

/** @brief Report an unsigned value above the highest std::int64_t.
 *  @param[in] j The column.
 *  @param[in] v The value.
 *  @param[in] lo Lowest value of the column.
 *  @param[in] hi Highest value of the column.
 *  @throws std::domain_error always.
 */
[[noreturn, gnu::noinline, gnu::cold]] inline void throw_bad_value(const size_t j,
                                                                   const std::uint64_t v,
                                                                   const std::int64_t lo,
                                                                   const std::int64_t hi)
{
  ah_domain_error() << "Packed_Row: " << v << " is not in the range [" << lo << ", " << hi
                    << "] of column " << j;
}

}  // namespace packed_matrix_detail

/** @brief Tuple of small integers packed into the fewest whole words.
 *
 *  It is the struct of bit fields that one would write by hand for a row,
 *  with the shifts and masks made explicit and worked out by the compiler
 *  from the ranges of the columns. Column `j` holds an integer of
 *  `[Cols[j].lo, Cols[j].hi]` in `std::bit_width(hi - lo)` bits.
 *
 *  A row is a value: it can be copied, compared and sorted. Rows compare
 *  as their tuples of values do, column 0 first, at the cost of comparing
 *  their words.
 *
 *  As in Aleph::Array, `operator()` does not check and `operator[]` does:
 *
 *  | Access              | Checks                                  |
 *  |---------------------|-----------------------------------------|
 *  | `r(j)`, fast_read(), fast_write(), fast_make() | nothing; asserted in Debug builds |
 *  | `r[j]`, read(), write(), make() | the column, and the value on writing |
 *
 *  @tparam Cols Ranges of the columns, in order: values of Bit_Column
 *          built with between(), bits() or signed_bits().
 *
 *  @note The type is trivial on purpose, so that an array of rows does not
 *        write the slots it only reserves. As with an `int`, a row
 *        declared without an initializer has indeterminate bits:
 *        write `Row r{};` or use lowest() to get every column at its
 *        lowest value.
 *  @note On a row that is not const, `r(j)` and `r[j]` return a proxy:
 *        `auto x = r(j);` deduces the proxy, not an integer. Use
 *        fast_read() and read(), or name the type: `std::int64_t x = r(j);`.
 *        On a temporary row they return the value, which outlives it.
 *  @note Columns of 64 bits are supported; values above the highest
 *        `std::int64_t` are not.
 *  @note A row has from 1 to 65535 columns; with many of them,
 *        Packed_Row_Of takes them from an array that code can build. The
 *        compiler places them in a number of steps that grows with them:
 *        beyond some 13000 columns, Clang needs a larger budget of constant
 *        evaluation (`-fconstexpr-steps=`). make() and fast_make() take one
 *        argument per column, and with thousands of them a call compiles
 *        slowly (15 to 20 s with 2048 columns at `-O2`): write such a row
 *        column by column.
 *
 *  @see Packed_Matrix
 *  @see Packed_Row_Of
 *  @ingroup Sequences
 */
template <Bit_Column... Cols>
class Packed_Row
{
  static_assert(sizeof...(Cols) > 0, "Packed_Row needs at least one column");
  static_assert(sizeof...(Cols) <= packed_matrix_detail::max_columns, "Packed_Row: too many columns");
  static_assert(packed_matrix_detail::all_true(
                  std::array<bool, sizeof...(Cols)>{(Cols.lo <= Cols.hi)...}),
                "Packed_Row: a column has an empty range (lo > hi)");

  /// Where every column lives: widths, shifts and masks.
  static constexpr auto layout =
    packed_matrix_detail::make_layout(std::array<Bit_Column, sizeof...(Cols)>{Cols...});

  /// Unsigned type of a word of the row.
  using Word = packed_matrix_detail::Word_Of<layout.word_bits>;

  Word words[layout.words];  ///< The packed columns; the bits of no column are always zero.

  /** @brief Proxy of a column of a row that is not const.
   *  @tparam Checked Whether writing validates the value.
   */
  template <bool Checked>
  class Proxy
  {
    Packed_Row &row;  ///< The row.
    size_t j;         ///< The column; already validated if `Checked`.

  public:
    /** @brief Bind column `col` of `r`.
     *  @param[in] r The row.
     *  @param[in] col The column, less than num_cols.
     */
    constexpr Proxy(Packed_Row &r, const size_t col) noexcept : row(r), j(col)
    { /* empty */
    }

    /// Copying a proxy binds the same column of the same row.
    constexpr Proxy(const Proxy &) noexcept = default;

    /** @brief Read the column.
     *  @return Its value.
     */
    [[nodiscard]] constexpr operator std::int64_t() const noexcept
    {
      return row.fast_read(j);
    }

    /** @brief Write the column.
     *  @param[in] v The value.
     *  @return This proxy.
     *  @throws std::domain_error if `Checked` and `v` is outside the range
     *          of the column; the row does not change.
     */
    constexpr const Proxy &operator = (const std::int64_t v) const noexcept(not Checked)
    {
      if constexpr (Checked)
        row.check_value(j, v);
      row.fast_write(j, v);
      return *this;
    }

    /** @brief Write the column with the value of another one.
     *  @param[in] p Proxy of the column to read.
     *  @return This proxy.
     *  @throws std::domain_error if `Checked` and the value is outside the
     *          range of this column; the row does not change.
     */
    constexpr const Proxy &operator = (const Proxy &p) const noexcept(not Checked)
    {
      return *this = static_cast<std::int64_t>(p);
    }

    /** @brief Add `v` to the column.
     *  @param[in] v The addend.
     *  @return This proxy.
     *  @throws std::domain_error if `Checked` and the sum is outside the
     *          range of the column; the row does not change.
     *  @note The sum is computed modulo 2^64: on a column that holds every
     *        `std::int64_t` it wraps around.
     */
    constexpr const Proxy &operator += (const std::int64_t v) const noexcept(not Checked)
    {
      return *this = static_cast<std::int64_t>(static_cast<std::uint64_t>(row.fast_read(j)) +
                                               static_cast<std::uint64_t>(v));
    }

    /** @brief Subtract `v` from the column.
     *  @param[in] v The subtrahend.
     *  @return This proxy.
     *  @throws std::domain_error if `Checked` and the difference is outside
     *          the range of the column; the row does not change.
     *  @note The difference is computed modulo 2^64: on a column that holds
     *        every `std::int64_t` it wraps around.
     */
    constexpr const Proxy &operator -= (const std::int64_t v) const noexcept(not Checked)
    {
      return *this = static_cast<std::int64_t>(static_cast<std::uint64_t>(row.fast_read(j)) -
                                               static_cast<std::uint64_t>(v));
    }

    /** @brief Add one to the column.
     *  @return This proxy.
     *  @throws std::domain_error if `Checked` and the column is at its
     *          highest value; the row does not change.
     *  @note A column that holds every `std::int64_t` wraps around.
     */
    constexpr const Proxy &operator ++ () const noexcept(not Checked)
    {
      return *this += 1;
    }

    /** @brief Subtract one from the column.
     *  @return This proxy.
     *  @throws std::domain_error if `Checked` and the column is at its
     *          lowest value; the row does not change.
     *  @note A column that holds every `std::int64_t` wraps around.
     */
    constexpr const Proxy &operator -- () const noexcept(not Checked)
    {
      return *this -= 1;
    }
  };

  /** @brief Validate a value for a column.
   *  @param[in] j The column, less than num_cols.
   *  @param[in] v The value.
   *  @throws std::domain_error if `v` is outside the range of column `j`.
   */
  [[gnu::always_inline]] static constexpr void check_value(const size_t j, const std::int64_t v)
  {
    if (not valid(j, v)) [[unlikely]]
      packed_matrix_detail::throw_bad_value(j, v, layout.lo[j], layout.hi[j]);
  }

  /** @brief Validate an argument of make() for a column.
   *  @tparam V Its type.
   *  @param[in] j The column, less than num_cols.
   *  @param[in] v The argument.
   *  @throws std::domain_error if `v` is outside the range of column `j`,
   *          also if it is an unsigned integer above the highest
   *          `std::int64_t`, which it would wrap to.
   */
  template <packed_matrix_detail::Column_Integer V>
  [[gnu::always_inline]] static constexpr void check_argument(const size_t j, const V v)
  {
    if (not packed_matrix_detail::fits_in_int64(v)) [[unlikely]]
      packed_matrix_detail::throw_bad_value(j, static_cast<std::uint64_t>(v), layout.lo[j],
                                            layout.hi[j]);
    check_value(j, static_cast<std::int64_t>(v));
  }

  /** @brief Validate a column index.
   *  @param[in] j The index.
   *  @throws std::out_of_range if `j >= num_cols`.
   */
  [[gnu::always_inline]] static constexpr void check_column(const size_t j)
  {
    if (j >= num_cols) [[unlikely]]
      packed_matrix_detail::throw_bad_column(j, num_cols);
  }

  /** @brief The bits of a column that stand for a value, in their place.
   *  @param[in] j The column, less than num_cols.
   *  @param[in] v The value.
   *  @return The word that has those bits and no other.
   */
  [[nodiscard]] static constexpr std::uint64_t field(const size_t j, const std::int64_t v) noexcept
  {
    const std::uint64_t offset =
      static_cast<std::uint64_t>(v) - static_cast<std::uint64_t>(layout.lo[j]);
    return (offset & layout.mask[j]) << layout.shift[j];
  }

public:
  /// Number of columns.
  static constexpr size_t num_cols = sizeof...(Cols);

  /// Sum of the bits of the columns; `8*sizeof(Packed_Row)` rounds it up.
  static constexpr size_t num_bits = layout.bits;

  /// What `r(j)` returns on a row that is not const: writing does not check.
  using Fast_Cell = Proxy<false>;

  /// What `r[j]` returns on a row that is not const: writing validates the value.
  using Cell = Proxy<true>;

  /** @brief Lowest value of a column.
   *  @param[in] j The column; must be less than num_cols (asserted in
   *             Debug builds).
   *  @return The lowest value that column `j` holds.
   */
  [[nodiscard]] static constexpr std::int64_t column_min(const size_t j) noexcept
  {
    assert(j < num_cols);
    return layout.lo[j];
  }

  /** @brief Highest value of a column.
   *  @param[in] j The column; must be less than num_cols (asserted in
   *             Debug builds).
   *  @return The highest value that column `j` holds.
   */
  [[nodiscard]] static constexpr std::int64_t column_max(const size_t j) noexcept
  {
    assert(j < num_cols);
    return layout.hi[j];
  }

  /** @brief Bits that a column takes.
   *  @param[in] j The column; must be less than num_cols (asserted in
   *             Debug builds).
   *  @return `std::bit_width(column_max(j) - column_min(j))`, from 0 to 64.
   */
  [[nodiscard]] static constexpr unsigned column_bits(const size_t j) noexcept
  {
    assert(j < num_cols);
    return layout.width[j];
  }

  /** @brief Test whether a column can hold a value.
   *  @param[in] j The column.
   *  @param[in] v The value.
   *  @return True if `j < num_cols` and `v` is in the range of column `j`.
   */
  [[nodiscard]] static constexpr bool valid(const size_t j, const std::int64_t v) noexcept
  {
    // One comparison for both ends: below lo, the difference wraps around
    return j < num_cols and
      static_cast<std::uint64_t>(v) - static_cast<std::uint64_t>(layout.lo[j]) <=
      static_cast<std::uint64_t>(layout.hi[j]) - static_cast<std::uint64_t>(layout.lo[j]);
  }

  /** @brief The row whose columns are all at their lowest value.
   *  @return That row; all its bits are zero. The same as `Packed_Row{}`.
   */
  [[nodiscard]] static constexpr Packed_Row lowest() noexcept
  {
    return Packed_Row{};
  }

  /** @brief Build a row from the values of its columns, without checking.
   *
   *  The fastest way of writing a whole row: the columns are packed in
   *  registers and the row is stored once.
   *
   *  @tparam Vs Types of the values, one per column: integer types of at
   *          most 64 bits.
   *  @param[in] vs Values of the columns, in order. Each must be in the
   *             range of its column (asserted in Debug builds).
   *  @return The row.
   *  @note A value outside its range leaves an unspecified value in its
   *        column and does not touch the others.
   */
  template <class... Vs>
    requires(sizeof...(Vs) == sizeof...(Cols) and packed_matrix_detail::all_column_integers<Vs...>)
  [[nodiscard]] static constexpr Packed_Row fast_make(const Vs... vs) noexcept
  {
    Packed_Row r{};
    size_t j = 0;
    // A braced list, evaluated in order as a fold of commas would be; Clang
    // refuses a fold of more than 256 operands
    [[maybe_unused]] const bool in_order[] = {
      (assert(packed_matrix_detail::fits_in_int64(vs) and valid(j, static_cast<std::int64_t>(vs))),
       r.words[layout.word[j]] =
         static_cast<Word>(r.words[layout.word[j]] | field(j, static_cast<std::int64_t>(vs))),
       ++j, true)...};
    return r;
  }

  /** @brief Build a row from the values of its columns.
   *
   *  @tparam Vs Types of the values, one per column: integer types of at
   *          most 64 bits.
   *  @param[in] vs Values of the columns, in order.
   *  @return The row.
   *  @throws std::domain_error if a value is outside the range of its
   *          column, also an unsigned one above the highest
   *          `std::int64_t`.
   */
  template <class... Vs>
    requires(sizeof...(Vs) == sizeof...(Cols) and packed_matrix_detail::all_column_integers<Vs...>)
  [[nodiscard]] static constexpr Packed_Row make(const Vs... vs)
  {
    size_t j = 0;
    [[maybe_unused]] const bool in_order[] = {(check_argument(j++, vs), true)...};
    return fast_make(vs...);
  }

  /** @brief Read a column without checking.
   *  @param[in] j The column; must be less than num_cols (asserted in
   *             Debug builds).
   *  @return The value of column `j`.
   */
  [[nodiscard]] constexpr std::int64_t fast_read(const size_t j) const noexcept
  {
    assert(j < num_cols);
    // In unsigned arithmetic: lo plus the stored difference may pass
    // through values that do not fit in a std::int64_t
    return static_cast<std::int64_t>(
      static_cast<std::uint64_t>(layout.lo[j]) +
      ((static_cast<std::uint64_t>(words[layout.word[j]]) >> layout.shift[j]) & layout.mask[j]));
  }

  /** @brief Write a column without checking.
   *  @param[in] j The column; must be less than num_cols (asserted in
   *             Debug builds).
   *  @param[in] v The value; must be in the range of column `j` (asserted
   *             in Debug builds).
   *  @note A value outside the range leaves an unspecified value in
   *        column `j` and does not touch the others.
   */
  constexpr void fast_write(const size_t j, const std::int64_t v) noexcept
  {
    assert(j < num_cols);
    assert(valid(j, v));
    Word &w = words[layout.word[j]];
    const std::uint64_t m = layout.mask[j] << layout.shift[j];
    // Masked merge: the bits of the column come from the value, the rest
    // from the word
    w = static_cast<Word>(w ^ ((w ^ field(j, v)) & m));
  }

  /** @brief Read a column.
   *  @param[in] j The column.
   *  @return The value of column `j`.
   *  @throws std::out_of_range if `j >= num_cols`.
   */
  [[nodiscard, gnu::always_inline]] constexpr std::int64_t read(const size_t j) const
  {
    check_column(j);
    return fast_read(j);
  }

  /** @brief Write a column.
   *  @param[in] j The column.
   *  @param[in] v The value.
   *  @throws std::out_of_range if `j >= num_cols`.
   *  @throws std::domain_error if `v` is outside the range of column `j`.
   *  @note If it throws, the row does not change.
   */
  [[gnu::always_inline]] constexpr void write(const size_t j, const std::int64_t v)
  {
    check_column(j);
    check_value(j, v);
    fast_write(j, v);
  }

  /** @brief Read a column without checking.
   *  @param[in] j The column; must be less than num_cols (asserted in
   *             Debug builds).
   *  @return The value of column `j`.
   *  @note It is also the access to a column of a temporary row, so that
   *        no proxy outlives the row.
   */
  [[nodiscard]] constexpr std::int64_t operator () (const size_t j) const & noexcept
  {
    return fast_read(j);
  }

  /** @brief Access a column without checking.
   *  @param[in] j The column; must be less than num_cols (asserted in
   *             Debug builds).
   *  @return A proxy that reads the column and writes it as fast_write().
   */
  [[nodiscard]] constexpr Fast_Cell operator () (const size_t j) & noexcept
  {
    assert(j < num_cols);
    return Fast_Cell(*this, j);
  }

  /** @brief Read a column.
   *  @param[in] j The column.
   *  @return The value of column `j`.
   *  @throws std::out_of_range if `j >= num_cols`.
   *  @note It is also the access to a column of a temporary row, so that
   *        no proxy outlives the row.
   */
  [[nodiscard, gnu::always_inline]] constexpr std::int64_t operator [] (const size_t j) const &
  {
    return read(j);
  }

  /** @brief Access a column.
   *  @param[in] j The column.
   *  @return A proxy that reads the column and writes it as write().
   *  @throws std::out_of_range if `j >= num_cols`.
   */
  [[nodiscard, gnu::always_inline]] constexpr Cell operator [] (const size_t j) &
  {
    check_column(j);
    return Cell(*this, j);
  }

  /** @brief Test whether two rows hold the same values.
   *  @param[in] a A row.
   *  @param[in] b Another row.
   *  @return True if every column of `a` equals that of `b`.
   */
  [[nodiscard]] friend constexpr bool operator == (const Packed_Row &a, const Packed_Row &b) noexcept
  {
    for (size_t k = 0; k < layout.words; ++k)
      if (a.words[k] != b.words[k])
        return false;
    return true;
  }

  /** @brief Compare two rows as their tuples of values, column 0 first.
   *  @param[in] a A row.
   *  @param[in] b Another row.
   *  @return The order of the first column where they differ, or equal.
   */
  [[nodiscard]] friend constexpr std::strong_ordering operator <=> (const Packed_Row &a,
                                                                    const Packed_Row &b) noexcept
  {
    // The first column is in the most significant bits of the first word,
    // and v - lo keeps the order of v
    for (size_t k = 0; k < layout.words; ++k)
      if (a.words[k] != b.words[k])
        return a.words[k] <=> b.words[k];
    return std::strong_ordering::equal;
  }
};

/** @brief Matrix whose columns are bit fields: an Aleph::Array of Packed_Row.
 *
 *  The number of rows is given at construction; the columns and the
 *  integers that each one holds are part of the type. A row takes
 *  `sizeof(Row)` bytes: one word of 1, 2, 4 or 8 bytes when its columns
 *  fit in 64 bits, and words of 8 bytes otherwise. A column that does not
 *  fit in what is left of a word starts the next one, and leaves the rest
 *  of that word unused: `Packed_Row<bits(3), bits(62), bits(3)>` takes 24
 *  bytes, not 16.
 *
 *  As in Aleph::Array, `operator()` does not check and `operator[]` does:
 *
 *  | Access              | Checks                                  |
 *  |---------------------|-----------------------------------------|
 *  | `m(i, j)`, `m(i)`, fast_read(), fast_write() | nothing; asserted in Debug builds |
 *  | `m[i][j]`, `m[i]`, read(), write() | the indexes, and the value on writing |
 *
 *  @par Writing several columns of a row
 *  Build the row with Row::make() or Row::fast_make() and store it, or
 *  work on a copy (`Row r = m(i); ...; m(i) = r;`). Writing the columns
 *  one by one through the matrix loads and stores the row once per column.
 *
 *  @par Matrices that do not fit in the cache
 *  Every access to a row that is not in the cache waits for it, and that
 *  wait dwarfs the shifts and masks. If the rows of a pass are known some
 *  steps ahead, call prefetch() on each one before reaching it.
 *
 *  @par Example
 *  @code
 *  enum Col : size_t { side, level, qty };
 *  using Book = Packed_Matrix<between(-1, 1), bits(4), between(0, 1000)>;
 *
 *  Book m(1000);                          // every column at its lowest value
 *  m(7, qty) = 250;                       // unchecked
 *  m[7][level] = 9;                       // checked
 *  m(8) = Book::Row::make(1, 3, 999);     // a whole row
 *  const std::int64_t q = m(7, qty);
 *  @endcode
 *
 *  @tparam Cols Ranges of the columns, in order: values of Bit_Column
 *          built with between(), bits() or signed_bits().
 *
 *  @note The rows live in an Aleph::Array, which reserves the next power
 *        of two of slots. The slots beyond rows() are never written.
 *  @note Two threads may write different rows at the same time: every row
 *        has its own words.
 *
 *  @see Packed_Row
 *  @see Packed_Matrix_Of
 *  @ingroup Sequences
 */
template <Bit_Column... Cols>
class Packed_Matrix
{
public:
  /// Type of a row.
  using Row = Packed_Row<Cols...>;

private:
  static_assert(std::is_trivially_default_constructible_v<Row> and std::is_trivially_copyable_v<Row>,
                "Packed_Row must be trivial: Array would write the slots that it only reserves");

  Array<Row> rows_;  ///< The rows.

  /** @brief Validate a row index.
   *  @param[in] i The index.
   *  @throws std::out_of_range if `i >= rows()`.
   */
  [[gnu::always_inline]] void check_row(const size_t i) const
  {
    if (i >= rows_.size()) [[unlikely]]
      packed_matrix_detail::throw_bad_row(i, rows_.size());
  }

public:
  /** @brief Build a matrix whose columns are all at their lowest value.
   *  @param[in] num_rows Number of rows.
   *  @throws std::bad_alloc if there is not enough memory.
   *  @throws std::overflow_error if the size of the rows does not fit in
   *          `size_t`.
   *  @note O(num_rows).
   */
  explicit Packed_Matrix(const size_t num_rows = 0) : rows_(num_rows, Row{})
  { /* empty */
  }

  /** @brief Build a matrix whose rows are all equal to a given one.
   *  @param[in] num_rows Number of rows.
   *  @param[in] row The row to copy.
   *  @throws std::bad_alloc if there is not enough memory.
   *  @throws std::overflow_error if the size of the rows does not fit in
   *          `size_t`.
   *  @note O(num_rows).
   */
  Packed_Matrix(const size_t num_rows, const Row &row) : rows_(num_rows, row)
  { /* empty */
  }

  /** @brief Number of rows.
   *  @return The number of rows.
   */
  [[nodiscard]] size_t rows() const noexcept
  {
    return rows_.size();
  }

  /** @brief Number of columns.
   *  @return `Row::num_cols`.
   */
  [[nodiscard]] static constexpr size_t cols() noexcept
  {
    return Row::num_cols;
  }

  /** @brief Access a row without checking.
   *  @param[in] i The row; must be less than rows() (asserted in Debug
   *             builds).
   *  @return The row.
   */
  [[nodiscard]] Row &operator () (const size_t i) & noexcept
  {
    return rows_(i);
  }

  /** @brief Read a row without checking.
   *  @param[in] i The row; must be less than rows() (asserted in Debug
   *             builds).
   *  @return The row.
   */
  [[nodiscard]] const Row &operator () (const size_t i) const & noexcept
  {
    return rows_(i);
  }

  /** @brief Copy a row of a temporary matrix, without checking.
   *  @param[in] i The row; must be less than rows() (asserted in Debug
   *             builds).
   *  @return A copy of the row, which outlives the matrix.
   */
  [[nodiscard]] Row operator () (const size_t i) && noexcept
  {
    return rows_(i);
  }

  /** @brief Access an entry without checking.
   *  @param[in] i The row; must be less than rows() (asserted in Debug
   *             builds).
   *  @param[in] j The column; must be less than cols() (asserted in Debug
   *             builds).
   *  @return A proxy that reads the entry and writes it as fast_write().
   */
  [[nodiscard]] typename Row::Fast_Cell operator () (const size_t i, const size_t j) & noexcept
  {
    return rows_(i)(j);
  }

  /** @brief Read an entry without checking.
   *  @param[in] i The row; must be less than rows() (asserted in Debug
   *             builds).
   *  @param[in] j The column; must be less than cols() (asserted in Debug
   *             builds).
   *  @return The value of the entry.
   *  @note It is also the access to an entry of a temporary matrix, so that
   *        no proxy outlives the matrix.
   */
  [[nodiscard]] std::int64_t operator () (const size_t i, const size_t j) const & noexcept
  {
    return rows_(i).fast_read(j);
  }

  /** @brief Read an entry without checking.
   *  @param[in] i The row; must be less than rows() (asserted in Debug
   *             builds).
   *  @param[in] j The column; must be less than cols() (asserted in Debug
   *             builds).
   *  @return The value of the entry.
   */
  [[nodiscard]] std::int64_t fast_read(const size_t i, const size_t j) const noexcept
  {
    return rows_(i).fast_read(j);
  }

  /** @brief Write an entry without checking.
   *  @param[in] i The row; must be less than rows() (asserted in Debug
   *             builds).
   *  @param[in] j The column; must be less than cols() (asserted in Debug
   *             builds).
   *  @param[in] v The value; must be in the range of column `j` (asserted
   *             in Debug builds).
   *  @note A value outside the range leaves an unspecified value in the
   *        entry and does not touch the others.
   */
  void fast_write(const size_t i, const size_t j, const std::int64_t v) noexcept
  {
    rows_(i).fast_write(j, v);
  }

  /** @brief Access a row.
   *  @param[in] i The row.
   *  @return The row; its `operator[]` checks the column, and the value on
   *          writing.
   *  @throws std::out_of_range if `i >= rows()`.
   */
  [[nodiscard, gnu::always_inline]] Row &operator [] (const size_t i) &
  {
    check_row(i);
    return rows_(i);
  }

  /** @brief Read a row.
   *  @param[in] i The row.
   *  @return The row; its `operator[]` checks the column.
   *  @throws std::out_of_range if `i >= rows()`.
   */
  [[nodiscard, gnu::always_inline]] const Row &operator [] (const size_t i) const &
  {
    check_row(i);
    return rows_(i);
  }

  /** @brief Copy a row of a temporary matrix.
   *  @param[in] i The row.
   *  @return A copy of the row, which outlives the matrix; its
   *          `operator[]` checks the column.
   *  @throws std::out_of_range if `i >= rows()`.
   */
  [[nodiscard, gnu::always_inline]] Row operator [] (const size_t i) &&
  {
    check_row(i);
    return rows_(i);
  }

  /** @brief Read an entry.
   *  @param[in] i The row.
   *  @param[in] j The column.
   *  @return The value of the entry.
   *  @throws std::out_of_range if `i >= rows()` or `j >= cols()`.
   */
  [[nodiscard, gnu::always_inline]] std::int64_t read(const size_t i, const size_t j) const
  {
    check_row(i);
    return rows_(i).read(j);
  }

  /** @brief Write an entry.
   *  @param[in] i The row.
   *  @param[in] j The column.
   *  @param[in] v The value.
   *  @throws std::out_of_range if `i >= rows()` or `j >= cols()`.
   *  @throws std::domain_error if `v` is outside the range of column `j`.
   *  @note If it throws, the matrix does not change.
   */
  [[gnu::always_inline]] void write(const size_t i, const size_t j, const std::int64_t v)
  {
    check_row(i);
    rows_(i).write(j, v);
  }

  /** @brief Set every row to a given one.
   *  @param[in] row The row to copy.
   *  @note O(rows()).
   */
  void fill(const Row &row) noexcept
  {
    for (Row &r : *this)
      r = row;
  }

  /** @brief Exchange the rows of two matrices in constant time.
   *  @param[in,out] m The other matrix.
   */
  void swap(Packed_Matrix &m) noexcept
  {
    rows_.swap(m.rows_);
  }

  /** @brief Hint the processor to bring a row into the cache.
   *
   *  On a matrix that does not fit in the cache, the first access to a
   *  row waits for main memory. When the rows of a pass are known some
   *  steps before they are used, hinting each one that many steps ahead
   *  lets its wait overlap the work on the rows before it:
   *
   *  @code
   *  for (size_t k = 0; k < n; ++k)
   *    {
   *      if (k + 16 < n)
   *        m.prefetch(index[k + 16]);
   *      use(m(index[k]));
   *    }
   *  @endcode
   *
   *  @param[in] i The row; must be less than rows() (asserted in Debug
   *             builds).
   *  @note It reads nothing and changes nothing. Where the compiler has no
   *        such hint, it does nothing.
   */
  void prefetch(const size_t i) const noexcept
  {
    const Row *row = &rows_(i);
    __builtin_prefetch(row);
    // A row of one word lies within a cache line; one of several words
    // may reach the next ones
    if constexpr (sizeof(Row) > sizeof(std::uint64_t))
      {
        const auto first = static_cast<const char *>(static_cast<const void *>(row));
        for (size_t offset = 64; offset < sizeof(Row); offset += 64)
          __builtin_prefetch(first + offset);
        __builtin_prefetch(first + sizeof(Row) - 1);
      }
  }

  /** @brief The rows as a contiguous array.
   *  @return A pointer to row 0, or null if there are no rows. Rows are
   *          trivially copyable: `rows()*sizeof(Row)` bytes from here hold
   *          the whole matrix, in the byte order of the machine.
   */
  [[nodiscard]] Row *data() noexcept
  {
    return rows_.is_empty() ? nullptr : &rows_(0);
  }

  /** @brief The rows as a contiguous array.
   *  @return A pointer to row 0, or null if there are no rows.
   */
  [[nodiscard]] const Row *data() const noexcept
  {
    return rows_.is_empty() ? nullptr : &rows_(0);
  }

  /** @brief Start of the rows, for a range-based `for`.
   *  @return A pointer to row 0; equal to end() if there are no rows.
   */
  [[nodiscard]] Row *begin() noexcept
  {
    return data();
  }

  /** @brief Start of the rows, for a range-based `for`.
   *  @return A pointer to row 0; equal to end() if there are no rows.
   */
  [[nodiscard]] const Row *begin() const noexcept
  {
    return data();
  }

  /** @brief End of the rows.
   *  @return A pointer past the last row.
   */
  [[nodiscard]] Row *end() noexcept
  {
    return rows_.is_empty() ? nullptr : data() + rows_.size();
  }

  /** @brief End of the rows.
   *  @return A pointer past the last row.
   */
  [[nodiscard]] const Row *end() const noexcept
  {
    return rows_.is_empty() ? nullptr : data() + rows_.size();
  }

  /** @brief Test whether two matrices hold the same rows.
   *  @param[in] a A matrix.
   *  @param[in] b Another matrix.
   *  @return True if they have as many rows and every row of `a` equals
   *          that of `b`.
   *  @note O(rows()).
   */
  [[nodiscard]] friend bool operator == (const Packed_Matrix &a, const Packed_Matrix &b) noexcept
  {
    if (a.rows() != b.rows())
      return false;
    for (size_t i = 0; i < a.rows(); ++i)
      if (not (a.rows_(i) == b.rows_(i)))
        return false;
    return true;
  }
};

/// @internal Implementation details; not a stable public interface.
namespace packed_matrix_detail {

/** @brief Test whether a type is an array of columns that a row can take.
 *  @tparam T The type.
 */
template <class T>
inline constexpr bool is_column_array = false;

/** @brief A `std::array` of Bit_Column is one if it has from 1 to max_columns entries.
 *  @tparam N Number of entries.
 */
template <size_t N>
inline constexpr bool is_column_array<std::array<Bit_Column, N>> = N >= 1 and N <= max_columns;

/** @brief An array of columns that Packed_Row_Of and Packed_Matrix_Of take.
 *  @tparam T The type.
 */
template <class T>
concept Column_Array = is_column_array<std::remove_cv_t<T>>;

/** @brief The row and the matrix of the columns of an array, by their indexes.
 *
 *  Empty unless `Columns` is an array of columns: MSVC works out
 *  Packed_Row_Of and Packed_Matrix_Of before it checks their constraint,
 *  and would build a row of the values of any array.
 *
 *  @tparam Columns The array.
 *  @tparam Indexes A `std::index_sequence` of its indexes.
 *  @tparam Valid Whether `Columns` is an array of columns.
 */
template <auto Columns, class Indexes, bool Valid = Column_Array<decltype(Columns)>>
struct Columns_At {};

/** @brief The row and the matrix of the columns `Columns[J]...`.
 *  @tparam Columns The array of columns.
 *  @tparam J Its indexes.
 */
template <auto Columns, size_t... J>
struct Columns_At<Columns, std::index_sequence<J...>, true>
{
  using Row = Packed_Row<Columns[J]...>;        ///< The row.
  using Matrix = Packed_Matrix<Columns[J]...>;  ///< The matrix.
};

}  // namespace packed_matrix_detail

/** @brief Packed_Row whose columns are the entries of an array.
 *
 *  The same type as `Packed_Row<Columns[0], Columns[1], ...>`. A row of
 *  many columns is easier to describe with code than with one template
 *  argument per column:
 *
 *  @code
 *  constexpr auto columns = [] {
 *    std::array<Bit_Column, 300> c{};
 *    for (size_t j = 0; j < c.size(); ++j)
 *      c[j] = j % 3 == 0 ? bits(1) : j % 3 == 1 ? bits(8) : signed_bits(11);
 *    return c;
 *  }();
 *  using Row = Packed_Row_Of<columns>;  // 300 columns
 *  @endcode
 *
 *  Two arrays with the same columns give the same type, whatever their
 *  names. A few columns can be written in place:
 *  `Packed_Row_Of<std::array{bits(1), bits(8), signed_bits(11)}>`.
 *
 *  @tparam Columns A `std::array<Bit_Column, N>`, with N from 1 to 65535,
 *          given by any constant expression. A C array decays to a pointer,
 *          which is refused: pass `std::to_array(columns)`.
 *
 *  @see Packed_Row
 *  @see Packed_Matrix_Of
 *  @ingroup Sequences
 */
template <packed_matrix_detail::Column_Array auto Columns>
using Packed_Row_Of =
  typename packed_matrix_detail::Columns_At<Columns,
                                            std::make_index_sequence<Columns.size()>>::Row;

/** @brief Packed_Matrix whose columns are the entries of an array.
 *
 *  The same type as `Packed_Matrix<Columns[0], Columns[1], ...>`; see
 *  Packed_Row_Of for the array. A whole row of many columns is best
 *  written on a copy, column by column:
 *
 *  @code
 *  using Wide = Packed_Matrix_Of<columns>;
 *  Wide m(1000);
 *  Wide::Row r{};  // every column at its lowest value
 *  for (size_t j = 0; j < Wide::cols(); ++j)
 *    r(j) = value_of(j);
 *  m(7) = r;
 *  @endcode
 *
 *  @tparam Columns A `std::array<Bit_Column, N>`, with N from 1 to 65535,
 *          given by any constant expression.
 *
 *  @see Packed_Matrix
 *  @see Packed_Row_Of
 *  @ingroup Sequences
 */
template <packed_matrix_detail::Column_Array auto Columns>
using Packed_Matrix_Of =
  typename packed_matrix_detail::Columns_At<Columns,
                                            std::make_index_sequence<Columns.size()>>::Matrix;

}  // namespace Aleph

#endif  // ALEPH_TPL_PACKED_MATRIX_H
