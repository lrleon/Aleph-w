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

/** @file sort_index_64_test.cc
 *  @brief Indexes of the sorts and the searches that do not fit in 32 bits.
 *
 *  The sorts and the searches of tpl_sort_utils.H took and gave their
 *  indexes as `long`, which has 32 bits on 64-bit Windows: there a binary
 *  search over 2^31 items or more gave a wrong position without any
 *  error, and over 2^32 + 5 items it gave 5 for the item at
 *  4 294 967 298. They are `std::ptrdiff_t` now, of 64 bits on every
 *  64-bit system (see "Why the indexes are std::ptrdiff_t" in
 *  tpl_sort_utils.H).
 *
 *  No test can hold 2^32 items in memory. The searches over a container
 *  take any class template with `size()` and `operator()`, and
 *  `Computed_Seq` hands out items that it computes: a sequence of 2^32 + 5
 *  items takes no memory, and a binary search reads about 33 of them.
 *  `Computed_Ref_Seq` and `Computed_Ptr_Seq` hand them out by reference
 *  and through pointers, for the searches that give the address of what
 *  they find. With indexes of 32 bits a search can loop for ever, as
 *  `l = m + 1` wraps around: a sequence throws past a budget of reads, so
 *  that the test fails instead of hanging. The searches of an array read
 *  a block of 2^32 + 5 bytes of zeros that the system maps only for
 *  reading, and that takes memory, if any, only for the pages that a
 *  search reads.
 *
 *  Where `long` has 64 bits, as on Linux and macOS, `std::ptrdiff_t` is
 *  `long`, so that these tests pass with the headers before the change
 *  too. They fail with those headers on 64-bit Windows, and with a copy of
 *  the headers where the indexes are an `int`.
 *
 *  Classes:
 *  - size: around the limits of 32 bits, 2^31 - 1, 2^31, 2^31 + 1,
 *    2^32 - 1, 2^32, 2^32 + 1 and 2^32 + 5, which 32 bits leave as 5;
 *    and every size from 0 to 8, against a count of the smaller items;
 *  - where the key is: the first item, the middle one, the last one, and
 *    absent before the first, between the last two and after the last;
 *    in the array of zeros, before every item, equal to every one and
 *    after every one;
 *  - container: of items, handed out by value and by reference; of
 *    pointers to the items; and an array;
 *  - search: binary_search() with limits and without them, binindex(),
 *    and bsearch() of a container, of a constant one and of one of
 *    pointers; binindex_dup(), binary_search_dup() and bsearch_dup(), with
 *    a run of equal items at the far end and across 2^32; and
 *    binary_search() and binary_search_rec() of an array, from its first
 *    item and from a little before 2^32;
 *  - types: every public function of tpl_sort_utils.H that takes or gives
 *    an index takes it from a `std::ptrdiff_t` between braces, where a
 *    parameter of fewer bits is a narrowing conversion and does not
 *    compile, and gives it as a `std::ptrdiff_t`; and the sorts take
 *    their limits as an `int`, a `long`, a `std::ptrdiff_t` and a
 *    `size_t`.
 */

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

// The functions of tpl_sort_utils.H compare their signed indexes with the
// size_t thresholds Quicksort_Threshold and Insertion_Threshold only after
// converting them: a comparison of a signed and an unsigned integer, of
// which GCC and Clang warn with -Wsign-compare, is an error in all that
// these tests instantiate. The header goes before gtest, so that the error
// does not reach the headers of the tests.
#if defined(__GNUC__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic error "-Wsign-compare"
#endif
#include <tpl_sort_utils.H>
#if defined(__GNUC__)
#  pragma GCC diagnostic pop
#endif

#include <gtest/gtest.h>

// The block of zeros of the searches of an array, which the system maps
// for reading (Mapped_Zeros). After the headers of Aleph and of the tests,
// so that the macros of <windows.h> do not reach them.
#if defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#elif defined(__unix__) or defined(__APPLE__)
#  include <sys/mman.h>
#endif

namespace
{
  /// 2^31: from it on, an index does not fit in a signed 32-bit integer.
  constexpr size_t P31 = size_t(1) << 31;

  /// 2^32: from it on, an index does not fit in 32 bits at all.
  constexpr size_t P32 = size_t(1) << 32;

  /// A count or a position as the index type of the sorts and searches.
  constexpr std::ptrdiff_t pos(const size_t i) noexcept { return static_cast<std::ptrdiff_t>(i); }

  /** A sorted sequence of `n` items that it computes and does not keep,
      so that it takes no memory, whatever `n` is. Item `i` is
      `2 (i + 1)`, except in the run `[first, last]`, where every item is
      that of `first`; there is no run if `last < first`. */
  template <typename T>
  class Computed_Seq
  {
    size_t n;     ///< The count of items.
    size_t first; ///< The first position of the run of equal items.
    size_t last;  ///< The last position of the run of equal items.
    mutable size_t reads = 0; ///< The count of items read.

  public:
    /// A sequence of `num` items, with a run of equal items in
    /// `[run_first, run_last]`, or none if `run_last < run_first`.
    explicit Computed_Seq(const size_t num, const size_t run_first = 1,
                          const size_t run_last = 0) noexcept
      : n(num), first(run_first), last(run_last)
    {
      // empty
    }

    /// The count of items.
    [[nodiscard]] size_t size() const noexcept { return n; }

    /// The most items that a search may read from a sequence: a binary
    /// search reads two in each of its about 33 steps, and binindex_dup()
    /// a few more, those of its run.
    static constexpr size_t Read_Budget = 1000;

    /// The item at position `i`.
    /// @throw std::runtime_error past `Read_Budget` reads: a search that
    /// loops for ever.
    [[nodiscard]] T operator()(const size_t i) const
    {
      ah_runtime_error_if(++reads > Read_Budget)
        << "a search read more than " << Read_Budget << " items";
      const size_t j = first <= i and i <= last ? first : i;
      return static_cast<T>(2 * (j + 1));
    }
  };

  /** The last items that a computed sequence hands out by reference or
      through pointers, each in a slot of its own with its position, so
      that the test can tell where an item that a search gives is. A
      search keeps the address of the item that it finds, and of the
      others of its run, while it reads a few more items: the slots are
      many more than those. */
  template <typename T>
  class Slots
  {
    /// The count of slots.
    static constexpr size_t Count = 64;

    mutable T items[Count] = {};   ///< The last items handed out.
    mutable size_t at[Count] = {}; ///< The position of each one.
    mutable size_t next = 0;       ///< The count of items handed out.

  public:
    /// Puts `item`, the item at position `i`, in the next slot, and gives
    /// the slot.
    T *put(const T &item, const size_t i) const noexcept
    {
      const size_t k = next++ % Count;
      items[k] = item;
      at[k] = i;
      return &items[k];
    }

    /// The position of the item in slot `p`, or -3 if `p` is not a slot.
    [[nodiscard]] std::ptrdiff_t position_of(const T *p) const noexcept
    {
      for (size_t k = 0; k < Count; ++k)
        if (p == &items[k])
          return pos(at[k]);
      return -3;
    }
  };

  /** The items of a `Computed_Seq`, handed out by reference, as a
      container of items gives them: each call writes the item in a slot
      and gives it. */
  template <typename T>
  class Computed_Ref_Seq
  {
    Computed_Seq<T> seq; ///< The items.
    Slots<T> slots;      ///< The last items handed out.

  public:
    /// A sequence of `num` items, with a run of equal items in
    /// `[run_first, run_last]`, or none if `run_last < run_first`.
    explicit Computed_Ref_Seq(const size_t num, const size_t run_first = 1,
                              const size_t run_last = 0) noexcept
      : seq(num, run_first, run_last)
    {
      // empty
    }

    /// The count of items.
    [[nodiscard]] size_t size() const noexcept { return seq.size(); }

    /// The item at position `i`.
    /// @throw std::runtime_error past the budget of reads of the sequence.
    [[nodiscard]] T &operator()(const size_t i) { return *slots.put(seq(i), i); }

    /// The item at position `i`.
    /// @throw std::runtime_error past the budget of reads of the sequence.
    [[nodiscard]] const T &operator()(const size_t i) const { return *slots.put(seq(i), i); }

    /// The position of the item at `p`, or -3 if it is not one of the
    /// last items that this sequence handed out.
    [[nodiscard]] std::ptrdiff_t position_of(const T *p) const noexcept
    {
      return slots.position_of(p);
    }
  };

  /** The items of a `Computed_Seq`, handed out through pointers, as a
      container of pointers gives them: each call writes the item in a
      slot and gives its address. */
  template <typename P>
  class Computed_Ptr_Seq
  {
    using T = std::remove_pointer_t<P>; ///< The type of the items.

    Computed_Seq<T> seq; ///< The items.
    Slots<T> slots;      ///< The last items handed out.

  public:
    /// A sequence of `num` items, with a run of equal items in
    /// `[run_first, run_last]`, or none if `run_last < run_first`.
    explicit Computed_Ptr_Seq(const size_t num, const size_t run_first = 1,
                              const size_t run_last = 0) noexcept
      : seq(num, run_first, run_last)
    {
      // empty
    }

    /// The count of items.
    [[nodiscard]] size_t size() const noexcept { return seq.size(); }

    /// A pointer to the item at position `i`.
    /// @throw std::runtime_error past the budget of reads of the sequence.
    [[nodiscard]] P operator()(const size_t i) const { return slots.put(seq(i), i); }

    /// The position of the item at `p`, or -3 if it is not one of the
    /// last items that this sequence handed out.
    [[nodiscard]] std::ptrdiff_t position_of(const T *p) const noexcept
    {
      return slots.position_of(p);
    }
  };

  /// Where `x` is in a `Computed_Seq` of `n` items with no run, or where
  /// it would go: the count of its items smaller than `x`.
  std::ptrdiff_t smaller_items(const size_t n, const size_t x)
  {
    size_t count = 0;
    for (size_t i = 0; i < n and 2 * (i + 1) < x; ++i)
      ++count;
    return pos(count);
  }

  /// The positions of a list, as an array. A template, so that it also
  /// takes the list of another type of index that the headers before the
  /// change give where `long` has 32 bits, and the test can tell it wrong.
  template <typename I>
  Array<std::ptrdiff_t> positions(const DynList<I> &list)
  {
    Array<std::ptrdiff_t> ret;
    list.for_each([&ret](const I i) { ret.append(static_cast<std::ptrdiff_t>(i)); });
    return ret;
  }

  /// The positions from `first` to `last`, as an array.
  Array<std::ptrdiff_t> range(const size_t first, const size_t last)
  {
    Array<std::ptrdiff_t> ret;
    for (size_t i = first; i <= last; ++i)
      ret.append(pos(i));
    return ret;
  }

  /// Whether two arrays of positions hold the same ones, in the same order.
  bool same(const Array<std::ptrdiff_t> &a, const Array<std::ptrdiff_t> &b)
  {
    if (a.size() != b.size())
      return false;
    for (size_t i = 0; i < a.size(); ++i)
      if (a[i] != b[i])
        return false;
    return true;
  }

  /// What `search` gives, or -2 if it reads past the budget of reads of
  /// its sequence: a search that would loop for ever. Each search takes
  /// a sequence of its own, with the whole budget.
  template <class Search>
  std::ptrdiff_t guarded(Search search)
  {
    try
      {
        return search();
      }
    catch (const std::runtime_error &)
      {
        return -2;
      }
  }

  /// The positions that `search` gives, or the one position -2 if it
  /// reads past the budget of reads of its sequence.
  template <class Search>
  Array<std::ptrdiff_t> guarded_positions(Search search)
  {
    try
      {
        return positions(search());
      }
    catch (const std::runtime_error &)
      {
        Array<std::ptrdiff_t> ret;
        ret.append(-2);
        return ret;
      }
  }

  /// The position in `seq` of the item whose address `search` gives, -1
  /// if it gives none, or -2 if it reads past the budget of reads of
  /// `seq`.
  template <class Seq, class Search>
  std::ptrdiff_t guarded_found(const Seq &seq, Search search)
  {
    try
      {
        const auto p = search();
        return p == nullptr ? -1 : seq.position_of(p);
      }
    catch (const std::runtime_error &)
      {
        return -2;
      }
  }

  /// The positions in `seq` of the items whose addresses `search` gives,
  /// or the one position -2 if it reads past the budget of reads of `seq`.
  template <class Seq, class Search>
  Array<std::ptrdiff_t> guarded_found_all(const Seq &seq, Search search)
  {
    try
      {
        Array<std::ptrdiff_t> ret;
        search().for_each([&seq, &ret](const auto p) { ret.append(seq.position_of(p)); });
        return ret;
      }
    catch (const std::runtime_error &)
      {
        Array<std::ptrdiff_t> ret;
        ret.append(-2);
        return ret;
      }
  }

  /// The keys that the tests look for in a sequence of `n` items with no
  /// run, each with where it is or would go: the first item, the middle
  /// one, the last one, and absent before the first, between the last two
  /// and after the last.
  Array<std::pair<size_t, std::ptrdiff_t>> keys(const size_t n)
  {
    Array<std::pair<size_t, std::ptrdiff_t>> ret;
    ret.append({2, 0});
    ret.append({2 * (n / 2 + 1), pos(n / 2)});
    ret.append({2 * n, pos(n) - 1});
    ret.append({1, 0});
    ret.append({2 * n - 1, pos(n) - 1});
    ret.append({2 * n + 1, pos(n)});
    return ret;
  }

  /// The sizes around the limits of 32 bits; 32 bits leave 2^32 + 5 as 5.
  const size_t Huge_Sizes[] = {P31 - 1, P31, P31 + 1, P32 - 1, P32, P32 + 1, P32 + 5};
} // namespace

TEST(SortIndex64, TheSearchesFindEveryKeyOfAHugeSequence)
{
  using Seq = Computed_Seq<size_t>;
  using Ref_Seq = Computed_Ref_Seq<size_t>;
  for (const size_t n : Huge_Sizes)
    for (const auto &key : keys(n))
      {
        // Not a structured binding: Clang 14, that of the CI, does not let
        // a lambda capture one
        const size_t x = key.first;
        const std::ptrdiff_t at = key.second;
        const std::ptrdiff_t found = x % 2 == 0 ? at : -1; // the items are even
        SCOPED_TRACE("n = " + std::to_string(n) + ", x = " + std::to_string(x));
        EXPECT_EQ(guarded([&] { return Aleph::binary_search(Seq(n), x); }), at);
        EXPECT_EQ(guarded([&] { return Aleph::binary_search(Seq(n), x, 0, pos(n) - 1); }), at);
        EXPECT_EQ(guarded([&] { return Aleph::binindex(Seq(n), x); }), at);
        Ref_Seq items(n);
        EXPECT_EQ(guarded_found(items, [&] { return Aleph::bsearch(items, x); }), found);
        const Ref_Seq const_items(n);
        EXPECT_EQ(guarded_found(const_items, [&] { return Aleph::bsearch(const_items, x); }),
                  found);
      }
}

TEST(SortIndex64, TheSearchesFindEveryKeyOfAHugeSequenceOfPointers)
{
  using Seq = Computed_Ptr_Seq<size_t *>;
  for (const size_t n : Huge_Sizes)
    for (const auto &key : keys(n))
      {
        const size_t x = key.first; // not a structured binding, as above
        const std::ptrdiff_t at = key.second;
        const std::ptrdiff_t found = x % 2 == 0 ? at : -1; // the items are even
        SCOPED_TRACE("n = " + std::to_string(n) + ", x = " + std::to_string(x));
        EXPECT_EQ(guarded([&] { return Aleph::binary_search(Seq(n), x); }), at);
        EXPECT_EQ(guarded([&] { return Aleph::binary_search(Seq(n), x, 0, pos(n) - 1); }), at);
        const Seq items(n);
        EXPECT_EQ(guarded_found(items, [&] { return Aleph::bsearch(items, x); }), found);
      }
}

namespace
{
  /// Checks that each search for all the items equal to a key finds the
  /// run `[first, last]` of a sequence of `n` items, over each container
  /// that it takes.
  void expect_run(const size_t n, const size_t first, const size_t last)
  {
    using Seq = Computed_Seq<size_t>;
    using Ref_Seq = Computed_Ref_Seq<size_t>;
    using Ptr_Seq = Computed_Ptr_Seq<size_t *>;
    SCOPED_TRACE("run [" + std::to_string(first) + ", " + std::to_string(last) + "]");
    const size_t x = 2 * (first + 1); // the item of the run
    const Array<std::ptrdiff_t> run = range(first, last);
    EXPECT_TRUE(
      same(guarded_positions([&] { return Aleph::binindex_dup(Seq(n, first, last), x); }), run));
    EXPECT_TRUE(same(
      guarded_positions([&] { return Aleph::binindex_dup(Ptr_Seq(n, first, last), x); }), run));
    EXPECT_TRUE(same(
      guarded_positions([&] { return Aleph::binary_search_dup(Seq(n, first, last), x); }), run));
    Ref_Seq items(n, first, last);
    EXPECT_TRUE(same(guarded_found_all(items, [&] { return Aleph::bsearch_dup(items, x); }), run));
    const Ref_Seq const_items(n, first, last);
    EXPECT_TRUE(same(
      guarded_found_all(const_items, [&] { return Aleph::bsearch_dup(const_items, x); }), run));
    const Ptr_Seq pointers(n, first, last);
    EXPECT_TRUE(
      same(guarded_found_all(pointers, [&] { return Aleph::bsearch_dup(pointers, x); }), run));
  }

  /** A block of `n` bytes of zeros that the system maps only for reading:
      it takes memory, if any, only for the pages that are read, so that
      `n` can be far more than the memory. */
  class Mapped_Zeros
  {
    size_t n;                 ///< The count of bytes.
    signed char *p = nullptr; ///< The first one, or null if they are not mapped.

  public:
    /// Maps `num` bytes of zeros, if the system can.
    explicit Mapped_Zeros(const size_t num) noexcept : n(num)
    {
#if defined(_WIN32)
      p = static_cast<signed char *>(
        VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READONLY));
#elif defined(__unix__) or defined(__APPLE__)
      int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#  if defined(MAP_NORESERVE)
      flags |= MAP_NORESERVE;
#  endif
      void *const m = mmap(nullptr, n, PROT_READ, flags, -1, 0);
      if (m != MAP_FAILED)
        p = static_cast<signed char *>(m);
#endif
    }

    /// Unmaps the bytes.
    ~Mapped_Zeros()
    {
      if (p == nullptr)
        return;
#if defined(_WIN32)
      VirtualFree(p, 0, MEM_RELEASE);
#elif defined(__unix__) or defined(__APPLE__)
      munmap(p, n);
#endif
    }

    Mapped_Zeros(const Mapped_Zeros &) = delete;            ///< Not copied.
    Mapped_Zeros &operator=(const Mapped_Zeros &) = delete; ///< Not copied.

    /// The first byte, or null if they are not mapped. The searches only
    /// read them: a write would fault.
    [[nodiscard]] signed char *data() const noexcept { return p; }
  };
} // namespace

TEST(SortIndex64, TheDupSearchesFindARunAtTheFarEndAndAcross2To32)
{
  for (const size_t n : Huge_Sizes)
    {
      SCOPED_TRACE("n = " + std::to_string(n));
      expect_run(n, n - 3, n - 1);
      if (n >= P32 + 2)
        expect_run(n, P32 - 2, P32 + 1);
    }
}

TEST(SortIndex64, TheSearchesOfAnArrayFindEveryKeyOfAHugeArray)
{
  const Mapped_Zeros zeros(P32 + 5);
  signed char *const a = zeros.data();
  if (a == nullptr)
    GTEST_SKIP() << "the system did not map " << P32 + 5 << " bytes";

  const signed char before = -1, zero = 0, after = 1;
  for (const size_t n : Huge_Sizes)
    for (const size_t l : {size_t(0), P32 - 2}) // from the first item, and near 2^32
      {
        if (l >= n)
          continue;
        SCOPED_TRACE("n = " + std::to_string(n) + ", l = " + std::to_string(l));
        const std::ptrdiff_t first = pos(l);
        const std::ptrdiff_t last = pos(n) - 1;
        EXPECT_EQ(Aleph::binary_search(a, before, first, last), first);
        EXPECT_EQ(Aleph::binary_search(a, after, first, last), last + 1);
        EXPECT_EQ(Aleph::binary_search_rec(a, before, first, last), first);
        EXPECT_EQ(Aleph::binary_search_rec(a, after, first, last), last + 1);
        const std::ptrdiff_t i = Aleph::binary_search(a, zero, first, last);
        const std::ptrdiff_t j = Aleph::binary_search_rec(a, zero, first, last);
        EXPECT_TRUE(first <= i and i <= last) << "i = " << i;
        EXPECT_TRUE(first <= j and j <= last) << "j = " << j;
      }
}

TEST(SortIndex64, SmallSequencesGiveTheCountOfTheSmallerItems)
{
  using Seq = Computed_Seq<size_t>;
  using Ptr_Seq = Computed_Ptr_Seq<size_t *>;
  for (size_t n = 0; n <= 8; ++n)
    for (size_t x = 0; x <= 2 * n + 2; ++x)
      {
        SCOPED_TRACE("n = " + std::to_string(n) + ", x = " + std::to_string(x));
        const std::ptrdiff_t at = smaller_items(n, x);
        EXPECT_EQ(guarded([&] { return Aleph::binary_search(Seq(n), x); }), at);
        EXPECT_EQ(guarded([&] { return Aleph::binary_search(Seq(n), x, 0, pos(n) - 1); }), at);
        EXPECT_EQ(guarded([&] { return Aleph::binindex(Seq(n), x); }), at);
        EXPECT_EQ(guarded([&] { return Aleph::binary_search(Ptr_Seq(n), x); }), at);
        EXPECT_EQ(guarded([&] { return Aleph::binary_search(Ptr_Seq(n), x, 0, pos(n) - 1); }), at);
      }
}

namespace
{
  /// The searches over an array take their indexes from a
  /// `std::ptrdiff_t` and give them as one.
  template <typename T>
  concept Array_Searches_Are_Wide = requires(T *p, const T &x, std::ptrdiff_t i) {
    { Aleph::sequential_search(p, x, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
    { Aleph::search_extreme(p, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
    { Aleph::search_min(p, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
    { Aleph::search_max(p, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
    { Aleph::random_search(p, x, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
    { Aleph::binary_search(p, x, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
    { Aleph::binary_search_rec(p, x, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
  };

  /// The searches over a `DynArray` take their indexes from a
  /// `std::ptrdiff_t` and give them as one.
  template <typename T>
  concept DynArray_Searches_Are_Wide =
    requires(const DynArray<T> &c, DynArray<T> &d, const T &x, std::ptrdiff_t i) {
      { Aleph::sequential_search(c, x, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::search_extreme(c, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::search_max(c, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::random_search(d, x, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
    };

  /// The binary searches over a container of items, and of pointers to
  /// them, take their limits from a `std::ptrdiff_t` and give an index as
  /// one.
  template <typename T>
  concept Container_Searches_Are_Wide =
    requires(const DynArray<T> &c, const DynArray<T *> &p, const T &x, std::ptrdiff_t i) {
      { Aleph::binary_search(c, x, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::binary_search(c, x) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::binary_search(p, x, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::binary_search(p, x) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::binindex(c, x) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::binindex_dup(c, x) } -> std::same_as<DynList<std::ptrdiff_t>>;
      { Aleph::binindex_dup(p, x) } -> std::same_as<DynList<std::ptrdiff_t>>;
    };

  /// The partitions and the selections of a pivot take their limits from
  /// a `std::ptrdiff_t` and give the position of the pivot as one.
  template <typename T>
  concept Partitions_Are_Wide =
    requires(T *p, DynArray<T> &d, const DynArray<T> &cd, Array<T> &a, const Array<T> &ca,
             std::ptrdiff_t i) {
      { Aleph::select_pivot(p, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::partition(p, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::partition(d, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::select_pivot_op(cd, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::select_pivot_op(ca, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::partition_op(d, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      { Aleph::partition_op(a, {i}, {i}) } -> std::same_as<std::ptrdiff_t>;
      // Its type, and not a call with {i}: of a call to a function that is
      // not a template, Clang warns of the braces around a scalar
      requires std::same_as<decltype(Aleph::back_index),
                            std::ptrdiff_t(std::ptrdiff_t) noexcept>;
    };

  /// The sorts of an array take their limits from a `std::ptrdiff_t`.
  template <typename T>
  concept Array_Sorts_Are_Wide =
    requires(T *p, Array<T> &buf, const Aleph::less<T> &cmp, std::ptrdiff_t i, size_t depth) {
      Aleph::insertion_sort(p, {i}, {i});
      Aleph::merge(p, {i}, {i}, {i}, buf);
      Aleph::merge(p, {i}, {i}, {i});
      Aleph::mergesort(p, {i}, {i}, buf, cmp);
      Aleph::mergesort(p, {i}, {i});
      Aleph::quicksort_rec(p, {i}, {i});
      Aleph::quicksort_no_tail(p, {i}, {i});
      Aleph::quicksort_rec_min(p, {i}, {i});
      Aleph::quicksort(p, {i}, {i});
      Aleph::introsort_loop(p, {i}, {i}, depth, cmp);
      Aleph::introsort(p, {i}, {i});
      Aleph::quicksort_insertion(p, {i}, {i});
      Aleph::timsort(p, {i}, {i});
      Aleph::random_select(p, {i}, {i}, cmp);
    };

  /// The sorts of a `DynArray` and of an `Array`, and the steps of their
  /// heaps, take their limits from a `std::ptrdiff_t`.
  template <typename T>
  concept Container_Sorts_Are_Wide =
    requires(DynArray<T> &d, Array<T> &a, const Aleph::less<T> &cmp, std::ptrdiff_t i,
             size_t depth) {
      Aleph::insertion_sort(d, {i}, {i});
      Aleph::quicksort_rec(d, {i}, {i});
      Aleph::introsort_loop(d, {i}, {i}, depth, cmp);
      Aleph::random_select(d, {i});
      Aleph::random_select(a, {i});
      Aleph::sift_up(d, {i}, cmp);
      Aleph::sift_down(d, {i}, {i}, cmp);
      Aleph::sift_down(d, {i}, cmp);
      Aleph::sift_down_subrange(d, {i}, {i}, {i}, cmp);
      Aleph::heapsort_subrange(d, {i}, {i}, cmp);
    };

  /// Whether the `n` items of `a` are in ascending order.
  bool ascending(const int *a, const size_t n)
  {
    for (size_t i = 1; i < n; ++i)
      if (a[i] < a[i - 1])
        return false;
    return true;
  }

  /// Sorts copies of an array with `sort`, whose limits it gives as an
  /// `int`, a `long`, a `std::ptrdiff_t` and a `size_t`, and tells whether
  /// each copy ends sorted.
  template <class Sort>
  bool sorts_with_every_limit(Sort sort)
  {
    int a[] = {5, 3, 1, 4, 2, 0, 6};
    int b[] = {5, 3, 1, 4, 2, 0, 6};
    int c[] = {5, 3, 1, 4, 2, 0, 6};
    int d[] = {5, 3, 1, 4, 2, 0, 6};
    sort(a, 0, 6);
    sort(b, 0L, 6L);
    sort(c, std::ptrdiff_t(0), std::ptrdiff_t(6));
    sort(d, size_t(0), size_t(6));
    return ascending(a, 7) and ascending(b, 7) and ascending(c, 7) and ascending(d, 7);
  }
} // namespace

TEST(SortIndex64, TheIndexesAreStdPtrdiffT)
{
  EXPECT_TRUE(Array_Searches_Are_Wide<int>);
  EXPECT_TRUE(DynArray_Searches_Are_Wide<int>);
  EXPECT_TRUE(Container_Searches_Are_Wide<int>);
  EXPECT_TRUE(Partitions_Are_Wide<int>);
  EXPECT_TRUE(Array_Sorts_Are_Wide<int>);
  EXPECT_TRUE(Container_Sorts_Are_Wide<int>);
}

TEST(SortIndex64, TheSortsTakeLimitsOfEveryIntegerType)
{
  EXPECT_TRUE(sorts_with_every_limit([](int *a, auto l, auto r) { Aleph::quicksort(a, l, r); }));
  EXPECT_TRUE(sorts_with_every_limit([](int *a, auto l, auto r) { Aleph::introsort(a, l, r); }));
  EXPECT_TRUE(sorts_with_every_limit([](int *a, auto l, auto r) { Aleph::mergesort(a, l, r); }));
  EXPECT_TRUE(
    sorts_with_every_limit([](int *a, auto l, auto r) { Aleph::insertion_sort(a, l, r); }));
  EXPECT_TRUE(
    sorts_with_every_limit([](int *a, auto l, auto r) { Aleph::quicksort_insertion(a, l, r); }));
  EXPECT_TRUE(sorts_with_every_limit([](int *a, auto l, auto r) { Aleph::timsort(a, l, r); }));

  int sorted[] = {0, 1, 2, 3, 4, 5, 6};
  EXPECT_EQ(Aleph::binary_search(sorted, 4, 0, 6), 4);
  EXPECT_EQ(Aleph::binary_search(sorted, 4, 0L, 6L), 4);
  EXPECT_EQ(Aleph::binary_search(sorted, 4, std::ptrdiff_t(0), std::ptrdiff_t(6)), 4);
  EXPECT_EQ(Aleph::binary_search(sorted, 4, size_t(0), size_t(6)), 4);
}
