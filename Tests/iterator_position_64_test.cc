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

/** @file iterator_position_64_test.cc
 *  @brief Positions of the iterators that do not fit in 32 bits.
 *
 *  The iterators give their position in a `std::ptrdiff_t`. They gave it in
 *  a `long`, which has 32 bits on 64-bit Windows, where a container may
 *  hold 2^31 items or more. There, from 2^31 items on, `end()` gave a
 *  negative position and a traversal stopped at the item 2^31; a container
 *  of 2^32 items seemed empty, and one of 2^32 + 5 seemed to have five.
 *
 *  No test can hold 2^32 items in memory. These use the iterators whose
 *  container gives a size without the memory for it: that of DynArray,
 *  which allocates only the blocks that are written; that of BitArray,
 *  which sits on a DynArray of bytes; and Array_Iterator, which takes a
 *  pointer and the sizes that its caller gives, and reads nothing until
 *  it is dereferenced. To read through Array_Iterator at the far end, one
 *  test asks the system for the addresses of an array of 2^32 bytes and
 *  some more, without their memory: only the pages that it writes take
 *  any.
 *
 *  The dimensions, and the classes that cover each one:
 *
 *  - The count of items `n`, around the two thresholds of a position of 32
 *    bits, its sign and its wrap: 2^31 - 1, the last one that fits; 2^31;
 *    2^31 + 1; 2^32 - 1; 2^32; 2^32 + 1; and 2^32 + 5, which 32 bits leave
 *    as five. With 2^31 + 1 and 2^32 + 1 items the steps at the far end go
 *    through a threshold, forward and backward, with a current item on
 *    each side of it.
 *  - The iterator: that of DynArray and the one that a constant DynArray
 *    gives; that of BitArray; Array_Iterator over a plain array and over a
 *    circular region; and the adapters of the standard protocol over
 *    DynArray, which have random access.
 *  - The member: `reset_last()`, `end()`, `next()` and `prev()` at the far
 *    end, a traversal of the last three items, `set_pos()`, `get_it(pos)`,
 *    the steps, the arithmetic and the order of the adapters, the indices
 *    that the constructors of Array_Iterator take, and the position that
 *    the concept of the iterators with random access asks for.
 *  - What is read: an item written through the container at a far
 *    position is the one that the iterator gives there, and it is not the
 *    one of the position that 32 bits would leave, which holds another.
 *    With DynArray, and with Array_Iterator over the array of bytes
 *    without memory, plain and as a circular region whose first and last
 *    index are far.
 *
 *  Not covered, and why:
 *
 *  - The iterators of the containers that need their items in memory: the
 *    lists, the hash tables, the heaps, and Array, MemArray, the queues
 *    and the stacks over an array. 2^31 items of them do not fit in a
 *    test. Their positions have the same type, which
 *    `iterator_position_test.cc` checks for each one, and the last four
 *    use Array_Iterator.
 *  - The loops of `hashDry.H` over the buckets of an open table, for the
 *    same reason.
 *
 *  Where `long` has 64 bits, as on Linux and macOS, `std::ptrdiff_t` is the
 *  same type, and these tests passed before the change: there they were
 *  seen failing with the positions in an `int`.
 */

#include <cstddef>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include <ah-iterator.H>
#include <array_it.H>
#include <bitArray.H>
#include <tpl_dynArray.H>

// The last header: <windows.h> defines many macros
#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#else
#  include <sys/mman.h>
#endif

using namespace Aleph;

namespace
{
  constexpr size_t P31 = size_t(1) << 31;
  constexpr size_t P32 = size_t(1) << 32;

  /// The counts of items: the corners of the sign and of the wrap of 32 bits.
  constexpr size_t Sizes[] = {P31 - 1, P31, P31 + 1, P32 - 1, P32, P32 + 1, P32 + 5};

  /// A count as a position.
  constexpr std::ptrdiff_t pos_of(const size_t n) { return static_cast<std::ptrdiff_t>(n); }

  template <class It>
  concept Has_Is_Last = requires(const It it) { it.is_last(); };

  template <class It>
  concept Has_Set_Pos = requires(It it) { it.set_pos(0); };

  /// An iterator over an array that takes any index as the first and as
  /// the last one of a circular region: a parameter of fewer bits than
  /// `std::ptrdiff_t` would not take it between braces.
  template <class It>
  concept Takes_Every_Index = requires(char *p, size_t n, std::ptrdiff_t i) {
    It(p, n, n, {i}, {i});
    It(no_exception_ctor, p, n, n, {i}, {i});
  };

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
    char *get() const noexcept { return base; }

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

  /// A position that converts to a `std::ptrdiff_t` and to no other type
  /// of integer.
  struct Wide_Position
  {
    operator std::ptrdiff_t() const noexcept { return 0; }
    operator int() const = delete;
  };

  /// An iterator that gives and takes its position in a `std::ptrdiff_t`
  /// only: a concept that asked for it in a type of fewer bits would not
  /// take it.
  struct Wide_Iterator
  {
    using aleph_random_access_iterator = Wide_Iterator;
    Wide_Position get_pos() const noexcept { return {}; }
    void set_pos(std::ptrdiff_t) noexcept {}
    void set_pos(int) = delete;
    void prev() noexcept {}
  };

  /** Follows `it`, an iterator over `n` items, at the far end of them and
      back at the first one. It never reads an item. */
  template <class It>
  void follow_the_far_end(It it, const size_t n, const std::string & what)
  {
    SCOPED_TRACE(what + " of " + std::to_string(n) + " items");
    const std::ptrdiff_t count = pos_of(n);

    EXPECT_EQ(it.get_pos(), 0);
    EXPECT_TRUE(it.has_curr());

    it.reset_last();
    EXPECT_EQ(it.get_pos(), count - 1);
    EXPECT_TRUE(it.has_curr());
    if constexpr (Has_Is_Last<It>)
      {
        EXPECT_TRUE(it.is_last());
      }

    it.next();
    EXPECT_EQ(it.get_pos(), count);
    EXPECT_FALSE(it.has_curr());
    EXPECT_THROW(it.next(), std::overflow_error);
    EXPECT_EQ(it.get_pos(), count);

    it.prev();
    EXPECT_EQ(it.get_pos(), count - 1);
    EXPECT_TRUE(it.has_curr());
    it.prev_ne();
    it.prev_ne();
    EXPECT_EQ(it.get_pos(), count - 3);
    if constexpr (Has_Is_Last<It>)
      {
        EXPECT_FALSE(it.is_last());
      }

    size_t seen = 0; // the last three items, and no more
    for (; it.has_curr() and seen < 8; it.next_ne())
      ++seen;
    EXPECT_EQ(seen, 3u);
    EXPECT_EQ(it.get_pos(), count);

    it.reset_first();
    EXPECT_EQ(it.get_pos(), 0);
    it.end();
    EXPECT_EQ(it.get_pos(), count);
    EXPECT_FALSE(it.has_curr());

    if constexpr (Has_Set_Pos<It>)
      for (const size_t k : {size_t(0), size_t(5), P31 - 1, P31, P31 + 1, P32 - 1, P32, P32 + 4, n - 1, n})
        if (k <= n)
          {
            it.set_pos(pos_of(k));
            EXPECT_EQ(it.get_pos(), pos_of(k)) << "set_pos(" << k << ")";
            EXPECT_EQ(it.has_curr(), k < n) << "set_pos(" << k << ")";
          }
  }

  TEST(Iterator_Position_64, DynArrayFollowsItsFarEnd)
  {
    for (const size_t n : Sizes)
      {
        DynArray<char> a(n); // no entry has memory
        follow_the_far_end(a.get_it(), n, "the iterator of DynArray");
        follow_the_far_end(std::as_const(a).get_it(), n, "the iterator of a constant DynArray");
        EXPECT_EQ(a.get_it(n - 1).get_pos(), pos_of(n) - 1) << n;
        EXPECT_EQ(std::as_const(a).get_it(n - 1).get_pos(), pos_of(n) - 1) << n;
      }
  }

  // An item written at a far position is the one that the iterator gives
  // there. The position that 32 bits would leave holds another item.
  TEST(Iterator_Position_64, DynArrayGivesTheItemOfAFarPosition)
  {
    for (const size_t n : Sizes)
      {
        SCOPED_TRACE(std::to_string(n) + " items");
        DynArray<char> a(n);
        const size_t distant = n - 2;
        a.touch(distant) = 'x';
        if (distant >= P32)
          a.touch(distant - P32) = 'w'; // where a position of 32 bits would look
        const DynArray<char> & ca = a;

        auto it = a.get_it(distant);
        EXPECT_EQ(it.get_pos(), pos_of(distant));
        EXPECT_EQ(it.get_curr(), 'x');
        EXPECT_EQ(ca.get_it(distant).get_curr(), 'x');

        auto back = a.get_it();
        back.reset_last();
        back.prev();
        EXPECT_EQ(back.get_curr(), 'x');
        auto cback = ca.get_it();
        cback.end();
        cback.prev();
        cback.prev();
        EXPECT_EQ(cback.get_curr(), 'x');
        cback.set_pos(pos_of(distant));
        EXPECT_EQ(cback.get_curr_ne(), 'x');

        // the adapters of the standard protocol, which have random access
        EXPECT_EQ(a.end() - a.begin(), pos_of(n));
        EXPECT_EQ(ca.end() - ca.begin(), pos_of(n));
        auto sit = a.begin();
        sit += pos_of(distant);
        EXPECT_EQ(*sit, 'x');
        EXPECT_EQ(a.end() - sit, 2);
        EXPECT_EQ(a.begin()[pos_of(distant)], 'x');
        EXPECT_EQ(*(a.end() - 2), 'x');
        EXPECT_EQ(*(ca.begin() + pos_of(distant)), 'x');
        sit -= pos_of(distant);
        EXPECT_TRUE(sit == a.begin());
        EXPECT_TRUE(a.begin() + pos_of(distant) < a.end());
        EXPECT_TRUE((a.begin() + pos_of(distant) <=> a.begin() + (pos_of(distant) + 1)) < 0);
        EXPECT_TRUE((ca.begin() + pos_of(distant) <=> ca.begin()) > 0);

        auto step = a.begin() + (pos_of(distant) + 1); // the last item
        --step;
        EXPECT_EQ(*step, 'x');
        EXPECT_EQ(step - a.begin(), pos_of(distant));
        ++step;
        ++step;
        EXPECT_TRUE(step == a.end());
        EXPECT_EQ(step - a.begin(), pos_of(n));
        auto cstep = ca.end();
        --cstep;
        --cstep;
        EXPECT_EQ(*cstep, 'x');
        EXPECT_EQ(ca.end() - cstep, 2);
      }
  }

  TEST(Iterator_Position_64, BitArrayFollowsItsFarEnd)
  {
    for (const size_t n : Sizes)
      {
        SCOPED_TRACE(std::to_string(n) + " bits");
        BitArray b(n); // no byte has memory
        follow_the_far_end(BitArray::Iterator(b), n, "the iterator of BitArray");

        b.write_bit(n - 2, 1);
        BitArray::Iterator it(b);
        it.reset_last();
        EXPECT_EQ(it.get_curr(), 0u);
        it.prev();
        EXPECT_EQ(it.get_pos(), pos_of(n) - 2);
        EXPECT_EQ(it.get_curr(), 1u);
        it.prev();
        EXPECT_EQ(it.get_curr(), 0u);
      }
  }

  TEST(Iterator_Position_64, ArrayIteratorFollowsItsFarEnd)
  {
    char room[4] = {}; // nothing is read beyond it: the iterator is never dereferenced
    for (const size_t n : Sizes)
      {
        follow_the_far_end(Array_Iterator<char>(room, n, n), n, "Array_Iterator");
        follow_the_far_end(Array_Iterator<char>(no_exception_ctor, room, n, n), n,
                           "Array_Iterator built without checks");
      }
  }

  /** Whether the current item of `it` is the byte `i` of the array `a` and
      holds `value`. The address is checked first: a byte that is not the
      expected one is not read, as it may have no memory. */
  ::testing::AssertionResult is_at_byte(const Array_Iterator<char> & it, const char *a, const size_t i,
                                        const char value)
  {
    const char *p = std::addressof(it.get_curr_ne());
    if (p != a + i)
      return ::testing::AssertionFailure()
             << "the current item is at " << static_cast<const void *>(p) << ", and the byte " << i << " at "
             << static_cast<const void *>(a + i);
    if (it.get_curr() != value)
      return ::testing::AssertionFailure() << "the byte " << i << " holds " << int(*p) << ", not " << int(value);
    return ::testing::AssertionSuccess();
  }

  // A real array of n bytes: the iterator gives its last ones, and not
  // those that an index of 32 bits would reach, which hold other values.
  TEST(Iterator_Position_64, ArrayIteratorGivesTheItemsOfTheFarEndOfAHugeArray)
  {
    Sparse_Bytes bytes(P32 + 5);
    if (bytes.get() == nullptr)
      GTEST_SKIP() << "the system gives no addresses for an array of 2^32 bytes";
    char *const a = bytes.get();
    for (const size_t n : Sizes)
      for (const bool checked : {true, false})
        {
          SCOPED_TRACE(std::to_string(n) + " bytes" + (checked ? "" : ", built without checks"));
          for (const size_t i : {size_t(0), size_t(1), size_t(2), size_t(3), size_t(4)})
            bytes.at(i) = '.'; // where an index of 32 bits falls from 2^32 on
          bytes.at(n - 3) = 'x';
          bytes.at(n - 2) = 'y';
          bytes.at(n - 1) = 'z';

          auto it = checked ? Array_Iterator<char>(a, n, n) : Array_Iterator<char>(no_exception_ctor, a, n, n);
          it.reset_last();
          EXPECT_TRUE(is_at_byte(it, a, n - 1, 'z'));
          EXPECT_TRUE(it.is_last());
          it.prev();
          EXPECT_TRUE(is_at_byte(it, a, n - 2, 'y'));
          it.next();
          EXPECT_TRUE(is_at_byte(it, a, n - 1, 'z'));
          it.end();
          it.prev();
          it.prev_ne();
          it.prev_ne();
          EXPECT_TRUE(is_at_byte(it, a, n - 3, 'x'));
          it.set_pos(pos_of(n) - 2);
          EXPECT_TRUE(is_at_byte(it, a, n - 2, 'y'));
          it.next_ne();
          it.next_ne();
          EXPECT_FALSE(it.has_curr());
          it.reset_first();
          EXPECT_TRUE(is_at_byte(it, a, 0, '.'));

          // the whole array as a circular region that starts at its entry
          // n - 2: its first and its last index are far
          const std::ptrdiff_t first = pos_of(n) - 2;
          auto around = checked ? Array_Iterator<char>(a, n, n, first, first - 1) :
                                  Array_Iterator<char>(no_exception_ctor, a, n, n, first, first - 1);
          EXPECT_TRUE(is_at_byte(around, a, n - 2, 'y'));
          around.next();
          EXPECT_TRUE(is_at_byte(around, a, n - 1, 'z'));
          around.next(); // around the end of the array, to its first entry
          EXPECT_TRUE(is_at_byte(around, a, 0, '.'));
          EXPECT_EQ(around.get_pos(), 2);
          around.prev();
          EXPECT_TRUE(is_at_byte(around, a, n - 1, 'z'));
          around.reset_last();
          EXPECT_TRUE(is_at_byte(around, a, n - 3, 'x'));
          EXPECT_EQ(around.get_pos(), pos_of(n) - 1);
          EXPECT_TRUE(around.is_last());
          around.set_pos(1);
          EXPECT_TRUE(is_at_byte(around, a, n - 1, 'z'));
          around.set_pos(pos_of(n) - 1);
          EXPECT_TRUE(is_at_byte(around, a, n - 3, 'x'));
          around.reset_first();
          EXPECT_TRUE(is_at_byte(around, a, n - 2, 'y'));
        }
  }

  TEST(Iterator_Position_64, ArrayIteratorTakesItsIndicesInAPtrdiff)
  {
    EXPECT_TRUE(Takes_Every_Index<Array_Iterator<char>>);
  }

  TEST(Iterator_Position_64, TheConceptOfRandomAccessAsksThePositionInAPtrdiff)
  {
    EXPECT_TRUE(AlephRandomAccessItor<Wide_Iterator>);
  }

  // A circular region of eight items that starts six entries before the end
  // of an array of n entries: its first index does not fit in 32 bits, and
  // its last two items are the first two entries of the array, the only
  // ones that are read.
  TEST(Iterator_Position_64, ArrayIteratorGoesAroundTheEndOfAHugeArray)
  {
    char room[2] = {'a', 'b'};
    for (const size_t n : Sizes)
      for (const bool checked : {true, false})
        {
          SCOPED_TRACE(std::to_string(n) + " entries" + (checked ? "" : ", built without checks"));
          const std::ptrdiff_t first = pos_of(n) - 6;
          auto it = checked ? Array_Iterator<char>(room, n, 8, first, 1) :
                              Array_Iterator<char>(no_exception_ctor, room, n, 8, first, 1);
          EXPECT_EQ(it.get_pos(), 0);
          for (int i = 0; i < 6; ++i)
            it.next_ne();
          EXPECT_EQ(it.get_pos(), 6);
          ASSERT_EQ(std::addressof(it.get_curr_ne()), room);
          EXPECT_EQ(it.get_curr(), 'a');
          it.next();
          ASSERT_EQ(std::addressof(it.get_curr_ne()), room + 1);
          EXPECT_TRUE(it.is_last());
          it.next();
          EXPECT_FALSE(it.has_curr());
          EXPECT_EQ(it.get_pos(), 8);

          it.reset_last();
          ASSERT_EQ(std::addressof(it.get_curr_ne()), room + 1);
          it.prev();
          ASSERT_EQ(std::addressof(it.get_curr_ne()), room);
          it.prev(); // to the last entry of the array, which is not read
          EXPECT_EQ(it.get_pos(), 5);
          it.next();
          ASSERT_EQ(std::addressof(it.get_curr_ne()), room);

          it.set_pos(7);
          ASSERT_EQ(std::addressof(it.get_curr_ne()), room + 1);
          it.set_pos(0);
          it.set_pos(6);
          ASSERT_EQ(std::addressof(it.get_curr_ne()), room);
        }
  }
} // namespace
