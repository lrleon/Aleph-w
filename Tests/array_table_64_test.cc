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

/** @file array_table_64_test.cc
 *  @brief Counts, indexes and numbers of the arrays and of the tables that
 *         do not fit in 32 bits.
 *
 *  `open_gap()` and `close_gap()` counted in a `long`; `Pointer_Table`
 *  kept its indexes and its counts in one, and the pointer of
 *  `RingFileCache` took its moves in one; `next_prime()`, `is_prime()`,
 *  `next_prime_number_greater_than()`, their table and the table of
 *  `hashPars.H` took and gave an `unsigned long`. Those have 32 bits on
 *  64-bit Windows, where an array may hold 2^31 items or more and a table
 *  may have 2^32 entries or more. There the high bits went without an
 *  error: an array of 2^31 items threw for no reason, a position of 2^32
 *  + 1 reached the entry 1, and the prime of a table of 2^32 + 5 entries
 *  was 5.
 *
 *  None of these tests holds 2^31 items in memory:
 *
 *  - `open_gap()` takes anything with an `operator[]`: an array that gives
 *    a stand-in for each item, which records each move and holds nothing;
 *  - `close_gap()` takes a pointer: the addresses of an array of bytes,
 *    without their memory, of which only the pages that are written take
 *    any;
 *  - an index of 2^32 + 1 is wrong for a table of two pointers, and a move
 *    of 2^32 + 3 places is a move of 0 places in a ring of 7 entries;
 *  - the primes are numbers.
 *
 *  The dimensions, and the classes that cover each one:
 *
 *  - The count `n` of `open_gap()`: every one up to 8, and those around
 *    the thresholds of 32 bits, its sign and its wrap: 2^31 - 1, 2^31,
 *    2^31 + 5, 2^32 - 1, 2^32 and 2^32 + 5, with the gap at the end, so
 *    that only a few items move. For each `n` every place of the gap and
 *    every count of entries that it opens, from none to all that are left
 *    and one more, which throws; and counts and places past any array:
 *    2^31, 2^32, 2^32 + 1, 2^63 and the greatest `size_t`, which as a
 *    `long` were negative or small.
 *  - The same for `close_gap()` up to 8; and, past the thresholds, an
 *    array of 2^31 + 5 items whose first 2^31 - 1 are closed (a count of 32
 *    bits threw), one of 2^32 + 5 whose first 2^32 are closed, and one of
 *    2^32 + 5 closed at its end.
 *  - The index of `Pointer_Table`: 2^31, 2^31 + 1, 2^32, 2^32 + 1 and
 *    1 - 2^32, for `get_pointer()`, `verify_pointer()` and
 *    `remove_pointer()`: all of them are out of the range of a table of two
 *    pointers, and the last four would be 0 or 1 in 32 bits.
 *  - The move of a pointer of `RingFileCache`: no move; one place up and
 *    down; a whole turn; around 2^31 and 2^32, up and down; and the
 *    greatest and the least `std::ptrdiff_t`, from each end of the ring and
 *    from its middle, by each of the four operators. The least one could
 *    not be negated, as the move down did.
 *  - The primes: around 2^31, around 2^32 (the greatest prime of 32 bits,
 *    2^32 - 1, 2^32, 2^32 + 1 and 2^32 + 5), the last entry of the table
 *    and past it, and 2^40; against values of an independent tool.
 *  - The type of each function or member that changed, for the pattern:
 *    what it takes and what it gives.
 *
 *  The ring cache includes `<sys/time.h>`, and builds on POSIX systems
 *  only: there run its tests.
 *
 *  Not covered, and why:
 *
 *  - A `Pointer_Table` with 2^31 pointers, and a ring cache of 2^31
 *    entries: they need from 16 GB of memory or of disk (a table of 2^32 +
 *    1 entries that holds none takes some kB, and is tested). Their
 *    indexes, counts and moves are of the type that the test checks.
 *  - `DynArray::insert()` and `MemArray::insert()` over 2^31 items, which
 *    call `open_gap()` and `close_gap()`: they need the memory.
 *
 *  Where `long` has 64 bits, as on Linux and macOS, `std::ptrdiff_t` is the
 *  same type and `size_t` is `unsigned long`. There, before the change,
 *  only two tests failed: a count of 2^63 entries or more was a negative
 *  `long`, which passed the checks of `open_gap()` and `close_gap()`, and
 *  the move down negated the least `std::ptrdiff_t`. The others were seen
 *  failing with copies of the headers whose `long` is an `int`, as on
 *  Windows.
 */

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>

#include <gtest/gtest.h>

#include <array_utils.H>
#include <hashPars.H>
#include <pointer_table.H>
#include <primes.H>
// The ring cache includes <sys/time.h>, which MSVC lacks: it builds, and
// its tests run, on POSIX systems only
#if __has_include(<sys/time.h>)
#  include <ringfilecache.H>
#  define ARRAY_TABLE_TEST_RING 1
#endif

// The last header: <windows.h> defines many macros
#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <process.h>
#  include <windows.h>
#else
#  include <sys/mman.h>
#  include <unistd.h>
#endif

using namespace Aleph;

namespace
{
  constexpr size_t P31 = size_t(1) << 31;
  constexpr size_t P32 = size_t(1) << 32;

  /// The counts past the thresholds of 32 bits.
  constexpr size_t Far_Counts[] = {P31 - 1, P31, P31 + 5, P32 - 1, P32, P32 + 5};

  /** An array of any count of items, without them: `operator[]` gives a
      stand-in for the item, whose move records the move, the first ones
      in order. */
  class Recording_Array
  {
  public:
    /// The place that a move writes and the place that it reads.
    struct Move
    {
      size_t to = 0;   ///< the place that the move writes
      size_t from = 0; ///< the place that the move reads
    };

    /// How many moves are kept, in order; the others are only counted.
    static constexpr size_t Kept = 16;

    /// The stand-in for the item at `index`.
    struct Item
    {
      Recording_Array *array; ///< the array that records the move
      size_t index;           ///< the place of the item

      /// Records the move of `other` to this place.
      Item & operator=(Item && other) noexcept
      {
        if (array->count_ < Kept)
          array->moves_[array->count_] = {index, other.index};
        ++array->count_;
        return *this;
      }
    };

  private:
    Move moves_[Kept];
    size_t count_ = 0;

  public:
    /// The stand-in for the item at `i`.
    Item operator[](const size_t i) noexcept { return {this, i}; }

    /// How many moves were made.
    [[nodiscard]] size_t count() const noexcept { return count_; }

    /// The move `k`, of the first `Kept`.
    [[nodiscard]] const Move & move(const size_t k) const noexcept { return moves_[k]; }
  };

  /** Checks that `open_gap(n, pos, entries)` moved, from the last one down,
      each item of [pos, n - entries) `entries` places up, and nothing else. */
  void expect_the_moves_of_open_gap(const Recording_Array & a, const size_t n,
                                    const size_t pos, const size_t entries)
  {
    const size_t moves = n - pos - entries;
    ASSERT_EQ(a.count(), moves);
    for (size_t k = 0; k < moves and k < Recording_Array::Kept; ++k)
      {
        // the move k writes the place n - 1 - k
        EXPECT_EQ(a.move(k).to, n - 1 - k) << "move " << k;
        EXPECT_EQ(a.move(k).from, n - 1 - k - entries) << "move " << k;
      }
  }

  /** The addresses of an array of `n` bytes, without their memory: only
      the pages that are written take any. */
  class Sparse_Bytes
  {
    char *base = nullptr;
    [[maybe_unused]] size_t len = 0; // munmap() asks for it

  public:
    /// Asks the system for the addresses; `get()` is null if it gives none.
    explicit Sparse_Bytes(const size_t n) noexcept : len(n)
    {
#ifdef _WIN32
      base = static_cast<char *>(VirtualAlloc(nullptr, n, MEM_RESERVE, PAGE_NOACCESS));
#else
      int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#  ifdef MAP_NORESERVE
      flags |= MAP_NORESERVE;
#  endif
      void *p = mmap(nullptr, n, PROT_READ | PROT_WRITE, flags, -1, 0);
      base = p == MAP_FAILED ? nullptr : static_cast<char *>(p);
#endif
    }

    Sparse_Bytes(const Sparse_Bytes &) = delete;
    Sparse_Bytes & operator=(const Sparse_Bytes &) = delete;

    ~Sparse_Bytes()
    {
      if (base == nullptr)
        return;
#ifdef _WIN32
      VirtualFree(base, 0, MEM_RELEASE);
#else
      munmap(base, len);
#endif
    }

    /// The first byte of the array.
    [[nodiscard]] char *get() const noexcept { return base; }

    /// The byte `i`, with memory for it.
    char & at(const size_t i) noexcept
    {
#ifdef _WIN32
      // its page takes memory; the others stay without any
      if (VirtualAlloc(base + i, 1, MEM_COMMIT, PAGE_READWRITE) == nullptr)
        std::abort();
#endif
      return base[i];
    }
  };

  /** Closes `entries` places from `pos` in an array of `n` bytes without
      memory, whose last bytes, from `pos + entries`, are 1, 2, 3...: they
      must end at `pos`, in the same order. */
  void close_a_far_gap(const size_t n, const size_t pos, const size_t entries)
  {
    SCOPED_TRACE("close_gap() of " + std::to_string(entries) + " entries at " + std::to_string(pos) +
                 " of " + std::to_string(n));
    Sparse_Bytes bytes(n);
    if (bytes.get() == nullptr)
      GTEST_SKIP() << "the system gives no addresses for " << n << " bytes";

    const size_t moved = n - pos - entries;
    ASSERT_LE(moved, size_t(16));
    for (size_t k = 0; k < moved; ++k)
      {
        bytes.at(pos + k) = 0;
        bytes.at(pos + entries + k) = static_cast<char>(k + 1);
      }

    EXPECT_NO_THROW(close_gap(bytes.get(), n, pos, entries));

    for (size_t k = 0; k < moved; ++k)
      EXPECT_EQ(bytes.at(pos + k), static_cast<char>(k + 1)) << "place " << pos + k;
  }

#ifdef ARRAY_TABLE_TEST_RING
  /// The process id, for the names of the files of a test.
  long long process_id() noexcept
  {
#ifdef _WIN32
    return static_cast<long long>(_getpid());
#else
    return static_cast<long long>(getpid());
#endif
  }

  /** The files of a ring cache of `dim` entries of `int`, which are
      removed with the object. */
  class Ring_Files
  {
    std::filesystem::path pars, cache;

  public:
    /// Makes the files, with names of this process and of `tag`.
    Ring_Files(const char *tag, const size_t dim)
    {
      const auto dir = std::filesystem::temp_directory_path() / "aleph_array_table_64_test";
      std::filesystem::create_directories(dir);
      const auto name = std::string(tag) + "_" + std::to_string(process_id());
      pars = dir / (name + ".pars");
      cache = dir / (name + ".cache");
      RingFileCache<int>::create(pars.string(), cache.string(), dim);
    }

    Ring_Files(const Ring_Files &) = delete;
    Ring_Files & operator=(const Ring_Files &) = delete;

    ~Ring_Files()
    {
      std::error_code ec;
      std::filesystem::remove(pars, ec);
      std::filesystem::remove(cache, ec);
    }

    /// The name of the file of the parameters, which opens the cache.
    [[nodiscard]] std::string pars_name() const { return pars.string(); }
  };

  constexpr std::ptrdiff_t Max = std::numeric_limits<std::ptrdiff_t>::max();
  constexpr std::ptrdiff_t Min = std::numeric_limits<std::ptrdiff_t>::min();
#endif

  constexpr std::ptrdiff_t D31 = std::ptrdiff_t(1) << 31;
  constexpr std::ptrdiff_t D32 = std::ptrdiff_t(1) << 32;

#ifdef ARRAY_TABLE_TEST_RING
  /// A move of a pointer of a ring of 7 entries, and where it ends.
  struct Ring_Move
  {
    size_t start;        ///< the place of the pointer before the move
    std::ptrdiff_t move; ///< how many places it moves
    size_t up;           ///< where `+=` and `+` leave it: (start + move) mod 7
    size_t down;         ///< where `-=` and `-` leave it: (start - move) mod 7
  };

  // Computed with Ruby, whose integers have no width: (start ± move) % 7
  constexpr Ring_Move Ring_Moves[] = {
    {0, 0, 0, 0}, {0, 1, 1, 6}, {0, -1, 6, 1}, {0, 7, 0, 0}, {0, -7, 0, 0},
    {0, D31 - 1, 1, 6}, {0, D31, 2, 5}, {0, -D31, 5, 2}, {0, -D31 - 1, 4, 3},
    {0, D32 - 1, 3, 4}, {0, D32, 4, 3}, {0, D32 + 3, 0, 0}, {0, -(D32 + 3), 0, 0},
    {0, Max, 0, 0},
    {3, 0, 3, 3}, {3, 1, 4, 2}, {3, -1, 2, 4}, {3, 7, 3, 3}, {3, -7, 3, 3},
    {3, D31 - 1, 4, 2}, {3, D31, 5, 1}, {3, -D31, 1, 5}, {3, -D31 - 1, 0, 6},
    {3, D32 - 1, 6, 0}, {3, D32, 0, 6}, {3, D32 + 3, 3, 3}, {3, -(D32 + 3), 3, 3},
    {3, Max, 3, 3},
    {6, 0, 6, 6}, {6, 1, 0, 5}, {6, -1, 5, 0}, {6, 7, 6, 6}, {6, -7, 6, 6},
    {6, D31 - 1, 0, 5}, {6, D31, 1, 4}, {6, -D31, 4, 1}, {6, -D31 - 1, 3, 2},
    {6, D32 - 1, 2, 3}, {6, D32, 3, 2}, {6, D32 + 3, 6, 6}, {6, -(D32 + 3), 6, 6},
    {6, Max, 6, 6},
  };

  // The least std::ptrdiff_t, apart: -Min overflows
  constexpr Ring_Move Ring_Moves_By_Min[] = {{0, Min, 6, 1}, {3, Min, 2, 4}, {6, Min, 5, 0}};

  /// Checks the four operators of the pointer for each move of `moves`.
  template <size_t N>
  void expect_the_ring_moves(const char *tag, const Ring_Move (&moves)[N])
  {
    Ring_Files files(tag, 7);
    RingFileCache<int> cache(files.pars_name());
    for (const Ring_Move & m : moves)
      {
        SCOPED_TRACE("from " + std::to_string(m.start) + " by " + std::to_string(m.move));
        const RingFileCache<int>::Pointer p(cache, m.start);
        ASSERT_EQ(p.get_pos(), m.start);

        EXPECT_EQ((p + m.move).get_pos(), m.up);
        EXPECT_EQ((p - m.move).get_pos(), m.down);
        EXPECT_EQ(p.get_pos(), m.start); // + and - leave it

        RingFileCache<int>::Pointer q = p;
        q += m.move;
        EXPECT_EQ(q.get_pos(), m.up);
        q = p;
        q -= m.move;
        EXPECT_EQ(q.get_pos(), m.down);
      }
  }

#endif

  /// Whether `T` is the type of the value, without its `const`.
  template <typename T, typename U>
  constexpr bool is_of_type(const U &) noexcept { return std::is_same_v<T, U>; }
}

// ---------------------------------------------------------------- open_gap()

TEST(OpenGap, MovesEachItemOfEverySmallArrayFromTheLastOneDown)
{
  for (size_t n = 1; n <= 8; ++n)
    for (size_t pos = 0; pos <= n; ++pos)
      for (size_t entries = 0; entries <= n - pos + 1; ++entries)
        {
          SCOPED_TRACE("n " + std::to_string(n) + ", pos " + std::to_string(pos) + ", entries " +
                       std::to_string(entries));
          Recording_Array a;
          if (pos == n or entries > n - pos)
            {
              EXPECT_THROW(open_gap(a, n, pos, entries), std::out_of_range);
              EXPECT_EQ(a.count(), 0u);
              continue;
            }
          ASSERT_NO_THROW(open_gap(a, n, pos, entries));
          expect_the_moves_of_open_gap(a, n, pos, entries);
        }
}

TEST(OpenGap, MovesTheLastItemsOfAnArrayPast32Bits)
{
  for (const size_t n : Far_Counts)
    for (size_t pos = n - 3; pos < n; ++pos)
      for (size_t entries = 0; entries <= n - pos + 1; ++entries)
        {
          SCOPED_TRACE("n " + std::to_string(n) + ", pos " + std::to_string(pos) + ", entries " +
                       std::to_string(entries));
          Recording_Array a;
          if (entries > n - pos)
            {
              EXPECT_THROW(open_gap(a, n, pos, entries), std::out_of_range);
              continue;
            }
          ASSERT_NO_THROW(open_gap(a, n, pos, entries));
          expect_the_moves_of_open_gap(a, n, pos, entries);
        }
}

TEST(OpenGap, ThrowsForAGapAtOrPastTheEndOfAnArrayPast32Bits)
{
  for (const size_t n : Far_Counts)
    {
      Recording_Array a;
      EXPECT_THROW(open_gap(a, n, n, 0), std::out_of_range) << n;
      EXPECT_THROW(open_gap(a, n, n + 1, 1), std::out_of_range) << n;
      EXPECT_THROW(open_gap(a, n, 0, n + 1), std::out_of_range) << n;
      EXPECT_EQ(a.count(), 0u);
    }
}

TEST(OpenGapAndCloseGap, ThrowForACountOrAPlacePastAnySmallArray)
{
  // As a long, 2^63 and SIZE_MAX were negative, and passed the check of the
  // count; as a 32-bit long, 2^32 + 1 was 1
  constexpr size_t Huge[] = {P31, P32, P32 + 1, size_t(1) << 63,
                             std::numeric_limits<size_t>::max()};
  for (size_t n = 1; n <= 8; ++n)
    for (size_t pos = 0; pos < n; ++pos)
      for (const size_t entries : Huge)
        {
          SCOPED_TRACE("n " + std::to_string(n) + ", pos " + std::to_string(pos) + ", entries " +
                       std::to_string(entries));
          Recording_Array r;
          EXPECT_THROW(open_gap(r, n, pos, entries), std::out_of_range);
          EXPECT_EQ(r.count(), 0u);

          int a[8];
          for (size_t i = 0; i < n; ++i)
            a[i] = static_cast<int>(i);
          EXPECT_THROW(close_gap(a, n, pos, entries), std::out_of_range);
          for (size_t i = 0; i < n; ++i)
            EXPECT_EQ(a[i], static_cast<int>(i));
        }

  for (size_t n = 1; n <= 8; ++n)
    for (const size_t pos : Huge)
      {
        Recording_Array r;
        EXPECT_THROW(open_gap(r, n, pos, 1), std::out_of_range) << n << " " << pos;
        EXPECT_EQ(r.count(), 0u);
        int a[8] = {};
        EXPECT_THROW(close_gap(a, n, pos, 1), std::out_of_range) << n << " " << pos;
      }
}

// --------------------------------------------------------------- close_gap()

TEST(CloseGap, ClosesEveryGapOfEverySmallArray)
{
  for (size_t n = 1; n <= 8; ++n)
    for (size_t pos = 0; pos <= n; ++pos)
      for (size_t entries = 0; entries <= n - pos + 1; ++entries)
        {
          SCOPED_TRACE("n " + std::to_string(n) + ", pos " + std::to_string(pos) + ", entries " +
                       std::to_string(entries));
          int a[8];
          for (size_t i = 0; i < n; ++i)
            a[i] = static_cast<int>(i);

          if (pos == n or entries > n - pos)
            {
              EXPECT_THROW(close_gap(a, n, pos, entries), std::out_of_range);
              for (size_t i = 0; i < n; ++i)
                EXPECT_EQ(a[i], static_cast<int>(i));
              continue;
            }

          ASSERT_NO_THROW(close_gap(a, n, pos, entries));
          // the items before pos stay, and from pos on are those that were
          // entries places further, while there are such
          for (size_t i = 0; i < n - entries; ++i)
            EXPECT_EQ(a[i], static_cast<int>(i < pos ? i : i + entries)) << "place " << i;
        }
}

TEST(CloseGap, ClosesTheFirst2To31Minus1ItemsOfAnArrayOf2To31Plus5)
{
  // A count of 32 bits saw 2^31 + 5 items as fewer than 2^31 - 1 and threw
  close_a_far_gap(P31 + 5, 0, P31 - 1);
}

TEST(CloseGap, ClosesTheFirst2To32ItemsOfAnArrayOf2To32Plus5)
{
  close_a_far_gap(P32 + 5, 0, P32);
}

TEST(CloseGap, ClosesAGapAtTheEndOfAnArrayOf2To32Plus5)
{
  close_a_far_gap(P32 + 5, P32 + 1, 2);
}

TEST(CloseGap, ThrowsForAGapPastTheItemsOfAnArrayPast32Bits)
{
  for (const size_t n : Far_Counts)
    {
      char byte = 0;
      EXPECT_THROW(close_gap(&byte, n, n, 0), std::out_of_range) << n;
      EXPECT_THROW(close_gap(&byte, n, 0, n + 1), std::out_of_range) << n;
      EXPECT_THROW(close_gap(&byte, n, n - 1, 2), std::out_of_range) << n;
    }
}

// ------------------------------------------------------------ Pointer_Table

TEST(PointerTable, AnIndexPast32BitsIsNotThatOfItsLowBits)
{
  Pointer_Table table;
  int a = 0, b = 0;
  ASSERT_EQ(table.insert_pointer(&a), 0);
  ASSERT_EQ(table.insert_pointer(&b), 1);

  for (const std::ptrdiff_t i : {D31, D31 + 1, D32, D32 + 1, 1 - D32})
    {
      SCOPED_TRACE("index " + std::to_string(i));
      EXPECT_THROW(table.get_pointer(i), std::range_error);
      EXPECT_THROW(table.verify_pointer(i, &a), std::range_error);
      EXPECT_THROW(table.verify_pointer(i, &b), std::range_error);
      EXPECT_THROW(table.remove_pointer(i), std::range_error);
    }

  EXPECT_EQ(table.busies(), 2);
  EXPECT_EQ(table.get_pointer(0), &a);
  EXPECT_EQ(table.get_pointer(1), &b);
}

TEST(PointerTable, ATableOf2To32Plus1EntriesKeepsItsSizeAndItsThreshold)
{
  // The array of the pointers takes memory only for the blocks that are
  // written: a table of 2^32 + 1 entries takes some kB
  Pointer_Table table(P32 + 1);
  EXPECT_EQ(table.size(), D32 + 1);
  EXPECT_EQ(table.get_threshold(), D32 + 1);
  EXPECT_EQ(table.busies(), 0);

  int a = 0;
  ASSERT_EQ(table.insert_pointer(&a), 0);
  EXPECT_EQ(table.get_pointer(0), &a);
  for (const std::ptrdiff_t i : {D31, D32, D32 + 1})
    EXPECT_THROW(table.get_pointer(i), std::range_error) << i;

  // it does not shrink below its threshold
  table.remove_pointer(0);
  EXPECT_EQ(table.size(), D32 + 1);
  EXPECT_EQ(table.get_threshold(), D32 + 1);
  EXPECT_TRUE(table.is_empty());
}

TEST(PointerTable, IndexesAndCountsAreStdPtrdiffT)
{
  Pointer_Table table;
  int item = 0;
  EXPECT_TRUE(is_of_type<std::ptrdiff_t>(Pointer_Table::Null_Index));
  EXPECT_TRUE(is_of_type<std::ptrdiff_t>(table.insert_pointer(&item)));
  EXPECT_TRUE(is_of_type<std::ptrdiff_t>(table.size()));
  EXPECT_TRUE(is_of_type<std::ptrdiff_t>(table.busies()));
  EXPECT_TRUE(is_of_type<std::ptrdiff_t>(table.frees()));
  EXPECT_TRUE(is_of_type<std::ptrdiff_t>(table.get_heap_index()));
  EXPECT_TRUE(is_of_type<std::ptrdiff_t>(table.get_threshold()));
  EXPECT_TRUE((std::is_same_v<decltype(&Pointer_Table::remove_pointer), void (Pointer_Table::*)(std::ptrdiff_t)>));
  EXPECT_TRUE((std::is_same_v<decltype(&Pointer_Table::get_pointer),
                              void *(Pointer_Table::*)(std::ptrdiff_t) const>));
  EXPECT_TRUE((std::is_same_v<decltype(&Pointer_Table::verify_pointer),
                              void *(Pointer_Table::*)(std::ptrdiff_t, void *) const>));
}

#ifdef ARRAY_TABLE_TEST_RING
// ------------------------------------------------------ RingFileCache::Pointer

TEST(RingFileCachePointer, MovesByAnyCountOfPlaces)
{
  expect_the_ring_moves("moves", Ring_Moves);
}

TEST(RingFileCachePointer, MovesByTheLeastStdPtrdiffT)
{
  expect_the_ring_moves("least", Ring_Moves_By_Min);
}

TEST(RingFileCachePointer, MovesAreStdPtrdiffT)
{
  using Pointer = RingFileCache<int>::Pointer;
  EXPECT_TRUE((std::is_same_v<decltype(&Pointer::operator+=), Pointer & (Pointer::*)(std::ptrdiff_t) noexcept>));
  EXPECT_TRUE((std::is_same_v<decltype(&Pointer::operator-=), Pointer & (Pointer::*)(std::ptrdiff_t) noexcept>));
  EXPECT_TRUE((std::is_same_v<decltype(&Pointer::operator+), Pointer (Pointer::*)(std::ptrdiff_t) const noexcept>));
  EXPECT_TRUE((std::is_same_v<decltype(&Pointer::operator-), Pointer (Pointer::*)(std::ptrdiff_t) const noexcept>));
}
#endif

// ------------------------------------------------------------------ Primes

TEST(Primes, NextPrimePast32Bits)
{
  // Values of Ruby's Prime, whose integers have no width
  EXPECT_EQ(Primes::next_prime(P32 - 5), P32 - 5);  // the greatest prime of 32 bits
  EXPECT_EQ(Primes::next_prime(P32 - 1), size_t(4294967311u));
  EXPECT_EQ(Primes::next_prime(P32), size_t(4294967311u));
  EXPECT_EQ(Primes::next_prime(P32 + 1), size_t(4294967311u));
  EXPECT_EQ(Primes::next_prime(P32 + 5), size_t(4294967311u));
  EXPECT_EQ(Primes::next_prime(size_t(1) << 40), size_t(1099511627791u));
}

TEST(Primes, NextPrimeAroundTheEndOfItsTable)
{
  // The entries of the table around 2^31 are 2141250029 and 2148250001
  // (read from primes.C with Ruby)
  EXPECT_EQ(Primes::next_prime(P31 - 1), size_t(2148250001u));
  EXPECT_EQ(Primes::next_prime(P31), size_t(2148250001u));
  EXPECT_EQ(Primes::next_prime(3972250003u), size_t(3972250003u));  // its last entry
  EXPECT_EQ(Primes::next_prime(3972250004u), size_t(3972250019u));
}

TEST(Primes, IsPrimePast32Bits)
{
  EXPECT_TRUE(Primes::is_prime(P31 - 1));
  EXPECT_FALSE(Primes::is_prime(P31));
  EXPECT_TRUE(Primes::is_prime(P32 - 5));
  EXPECT_FALSE(Primes::is_prime(P32));
  EXPECT_FALSE(Primes::is_prime(P32 + 1));  // 641 * 6700417
  EXPECT_TRUE(Primes::is_prime(size_t(4294967311u)));
  EXPECT_TRUE(Primes::is_prime(size_t(1099511627791u)));
}

TEST(Primes, NextPrimeNumberGreaterThanPast32Bits)
{
  EXPECT_EQ(Primes::next_prime_number_greater_than(P31 - 1), size_t(2147483659u));
  EXPECT_EQ(Primes::next_prime_number_greater_than(P32 - 5), size_t(4294967311u));
  EXPECT_EQ(Primes::next_prime_number_greater_than(P32), size_t(4294967311u));
  EXPECT_EQ(Primes::next_prime_number_greater_than(P32 + 5), size_t(4294967311u));
  EXPECT_THROW(Primes::next_prime_number_greater_than(std::numeric_limits<size_t>::max() - 2),
               std::domain_error);
}

TEST(Primes, NumbersAreSizeT)
{
  EXPECT_TRUE((std::is_same_v<decltype(&Primes::next_prime), size_t (*)(size_t)>));
  EXPECT_TRUE((std::is_same_v<decltype(&Primes::is_prime), bool (*)(size_t)>));
  EXPECT_TRUE((std::is_same_v<decltype(&Primes::next_prime_number_greater_than), size_t (*)(size_t)>));
  EXPECT_TRUE(is_of_type<size_t>(Primes::primeList[0]));
  EXPECT_TRUE(is_of_type<size_t>(Primes::DefaultPrime));
}

// ---------------------------------------------------------- HashParameters

TEST(HashParameters, NoPrimeOfTheTableIsPastALengthOf2To32OrMore)
{
  // Past the last prime of the table, 4294967291, both give -1, as they do
  // where the length has 64 bits; with 32 bits they took its low bits and
  // gave 0 or 1
  for (const size_t n : {P32, P32 + 5, P32 + 60})
    {
      EXPECT_EQ(HashParameters::nextPrimeIndex(n), -1) << n;
      EXPECT_EQ(HashParameters::prevPrimeIndex(n), -1) << n;
    }
  EXPECT_EQ(HashParameters::nextPrimeIndex(P32 - 6), 27);
}

TEST(HashParameters, NumbersAreSizeT)
{
  EXPECT_TRUE((std::is_same_v<decltype(&HashParameters::nextPrimeIndex), int (*)(size_t)>));
  EXPECT_TRUE((std::is_same_v<decltype(&HashParameters::prevPrimeIndex), int (*)(size_t)>));
  EXPECT_TRUE(is_of_type<size_t>(HashParameters::primeList[0]));
  EXPECT_TRUE(is_of_type<size_t>(HashParameters::DefaultPrime));
}
