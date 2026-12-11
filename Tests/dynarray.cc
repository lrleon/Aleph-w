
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
 * @file dynarray.cc
 * @brief Tests for Dynarray
 */

#include <gtest/gtest.h>

#include <tpl_dynArray.H>
#include <ah-unique.H>
#include <ahFunctional.H>

#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

using namespace Aleph;
using namespace std;

namespace {

TEST(DynArrayBasics, construction_and_size)
{
  DynArray<int> arr;
  EXPECT_TRUE(arr.is_empty());
  EXPECT_EQ(arr.size(), 0u);

  arr.append(42);
  EXPECT_EQ(arr.size(), 1u);
  EXPECT_FALSE(arr.is_empty());
  EXPECT_EQ(arr.access(0), 42);

  arr.append(7);
  EXPECT_EQ(arr.size(), 2u);
  EXPECT_EQ(arr.access(1), 7);
}

TEST(DynArrayFunctional, ToArrayPreservesOrder)
{
  DynArray<int> src;
  for (int v : {3, 6, 9})
    src.append(v);

  auto copy = src.to_array();

  ASSERT_EQ(copy.size(), src.size());
  for (size_t i = 0; i < copy.size(); ++i)
    EXPECT_EQ(copy(i), src(i));
}

TEST(DynArrayBasics, default_values_and_touch)
{
  DynArray<int> arr;
  arr.set_default_initial_value(123);

  arr.reserve(0, 3);
  ASSERT_EQ(arr.size(), 4u);
  for (size_t i = 0; i < arr.size(); ++i)
    EXPECT_EQ(arr.access(i), 123);

  arr.access(2) = 77;
  EXPECT_EQ(arr.access(2), 77);

  auto & ref = arr.touch(10);
  ref = 99;
  EXPECT_EQ(arr.size(), 11u);
  EXPECT_EQ(arr.access(10), 99);
}

TEST(DynArrayAlgorithms, InPlaceUnique)
{
  DynArray<int> arr;
  arr.append(1);
  arr.append(2);
  arr.append(1);
  arr.append(3);
  arr.append(2);
  arr.append(4);
  arr.append(4);

  in_place_unique(arr);

  ASSERT_EQ(arr.size(), 4u);
  EXPECT_EQ(arr.access(0), 1);
  EXPECT_EQ(arr.access(1), 2);
  EXPECT_EQ(arr.access(2), 3);
  EXPECT_EQ(arr.access(3), 4);
}

TEST(DynArrayErrors, stack_operations_on_empty)
{
  DynArray<int> arr;

  EXPECT_THROW(arr.pop(), std::underflow_error);
  EXPECT_THROW(arr.top(), std::underflow_error);
  EXPECT_THROW(arr.get_first(), std::underflow_error);
  EXPECT_THROW(arr.get_last(), std::underflow_error);

  int dummy = 0;
  EXPECT_THROW(arr.remove(dummy), std::underflow_error);
}

TEST(DynArrayReserve, invalid_range_throws)
{
  DynArray<int> arr;
  EXPECT_THROW(arr.reserve(5, 4), std::domain_error);
}

TEST(DynArrayReserve, reserve_and_access)
{
  DynArray<int> arr;
  arr.reserve(5);
  ASSERT_EQ(arr.size(), 5u);
  for (size_t i = 0; i < arr.size(); ++i)
    arr.access(i) = static_cast<int>(i * 2);
  for (size_t i = 0; i < arr.size(); ++i)
    EXPECT_EQ(arr.access(i), static_cast<int>(i * 2));
}

// The constructor refuses a dimension past Max_Dim_Allowed, but touch() and
// operator[] took an index past it, and reserve() and adjust() began to
// allocate every block up to it; with 2^61, the directory asked for 32 TiB
// before it failed. Now they refuse it as the constructor does, before
// anything grows, and the array is as it was
TEST(DynArrayReserve, an_index_past_the_limit_is_refused)
{
  constexpr size_t max = numeric_limits<size_t>::max();
  const size_t limit = DynArray<int>::Max_Dim_Allowed;
  for (const size_t i : {limit, limit + 1, size_t(1) << 61, max - 1, max})
    {
      SCOPED_TRACE(i);
      DynArray<int> arr;
      arr.append(5);
      arr.append(6);
      EXPECT_THROW(arr.reserve(i == max ? max : i + 1), length_error);
      EXPECT_THROW(arr.reserve(1, i), length_error);
      EXPECT_THROW((void) arr.touch(i), length_error);
      EXPECT_THROW(arr[i] = 7, length_error);
      EXPECT_THROW(arr.adjust(i == max ? max : i + 1), length_error);
      ASSERT_EQ(arr.size(), 2u);
      EXPECT_EQ(arr(0), 5);
      EXPECT_EQ(arr(1), 6);

      arr.append(7); // and it goes on
      EXPECT_EQ(arr.size(), 3u);
      EXPECT_EQ(arr(2), 7);
    }
  EXPECT_THROW(DynArray<int> too_big(limit + 1), length_error);
}

TEST(DynArrayIterator, get_it_position)
{
  DynArray<int> arr;
  for (int i = 0; i < 6; ++i)
    arr.append(i);

  auto it = arr.get_it(3);
  ASSERT_TRUE(it.has_curr());
  EXPECT_EQ(it.get_curr(), 3);
  it.next();
  EXPECT_EQ(it.get_curr(), 4);

  const auto & carr = arr;
  auto cit = carr.get_it(5);
  EXPECT_EQ(cit.get_curr(), 5);
  EXPECT_THROW(carr.get_it(6), std::out_of_range);
}

TEST(DynArrayIterator, IsLastRequiresCurrentItem)
{
  DynArray<int>::Iterator singular;
  EXPECT_FALSE(singular.is_last());
  singular.reset_last();
  EXPECT_FALSE(singular.has_curr());
  EXPECT_FALSE(singular.is_last());

  DynArray<int> empty;
  auto it = empty.get_it();
  it.reset_last();
  EXPECT_FALSE(it.has_curr());
  EXPECT_FALSE(it.is_last());

  empty.append(7);
  it.reset_last();
  EXPECT_TRUE(it.has_curr());
  EXPECT_TRUE(it.is_last());
  it.end();
  EXPECT_FALSE(it.is_last());
}

TEST(DynArrayIterator, CheckedAccessRejectsInvalidPositions)
{
  DynArray<int>::Iterator singular;
  EXPECT_THROW(singular.get_curr(), std::overflow_error);
  EXPECT_THROW(singular.next(), std::overflow_error);
  singular.reset_last();
  EXPECT_THROW(singular.get_curr(), std::underflow_error);
  EXPECT_THROW(singular.next(), std::overflow_error);

  DynArray<int> arr;
  auto it = arr.get_it();
  EXPECT_THROW(it.get_curr(), std::overflow_error);
  EXPECT_THROW(it.next(), std::overflow_error);
  it.reset_last();
  EXPECT_THROW(it.get_curr(), std::underflow_error);

  arr.append(42);
  it.reset_first();
  EXPECT_EQ(it.get_curr(), 42);
  it.next();
  EXPECT_THROW(it.get_curr(), std::overflow_error);
  EXPECT_THROW(it.next(), std::overflow_error);
  it.set_pos(-1);
  EXPECT_THROW(it.get_curr(), std::underflow_error);
  it.next();
  EXPECT_EQ(it.get_curr(), 42);
}

TEST(DynArrayReserve, adjust_and_cut)
{
  DynArray<int> arr;
  arr.adjust(10);
  EXPECT_EQ(arr.size(), 10u);
  arr.cut(3);
  EXPECT_EQ(arr.size(), 3u);
  arr.empty();
  EXPECT_TRUE(arr.is_empty());
  arr.append(1);
  arr.append(2);
  arr.cut(2);
  EXPECT_EQ(arr.size(), 2u);

  arr.clear();
  EXPECT_TRUE(arr.is_empty());
  EXPECT_EQ(arr.size(), 0u);

  arr.append(10);
  EXPECT_TRUE(arr.contains(10));
  EXPECT_FALSE(arr.contains(20));
}

TEST(DynArrayReserve, reserve_invalid_order)
{
  DynArray<int> arr;
  EXPECT_THROW(arr.reserve(4, 3), std::domain_error);
  EXPECT_EQ(arr.size(), 0u);
}

TEST(DynArrayReserve, reserve_touch_consistency)
{
  DynArray<int> arr;
  arr.reserve(2, 5);
  ASSERT_EQ(arr.size(), 6u);
  arr.touch(20) = 100;
  EXPECT_EQ(arr.size(), 21u);
  arr.cut(6);
  EXPECT_EQ(arr.size(), 6u);
}

// Default constructor that throws std::bad_alloc once `budget` constructions
// have succeeded. A negative budget never fails. Used to make a block
// allocation fail at a chosen point inside DynArray::reserve().
struct Fails_After_Budget
{
  static inline long budget = -1;
  int value = 0;

  Fails_After_Budget()
  {
    if (budget == 0)
      throw std::bad_alloc();
    if (budget > 0)
      --budget;
  }
};

// Restores the unlimited budget even if an ASSERT leaves the test early.
struct Budget_Guard
{
  ~Budget_Guard() { Fails_After_Budget::budget = -1; }
};

TEST(DynArrayReserve, reserve_fills_missing_blocks_of_existing_segment)
{
  DynArray<int> arr(4, 2, 2);  // segments of 4 blocks of 4 entries
  arr.touch(0) = 7;            // segment 0 exists, but only its block 0
  ASSERT_EQ(arr.get_num_blocks(), 1u);

  arr.reserve(0, 15);  // must allocate blocks 1..3 of the existing segment
  EXPECT_EQ(arr.get_num_blocks(), 4u);
  EXPECT_EQ(arr.size(), 16u);
  for (size_t i = 0; i <= 15; ++i)
    EXPECT_TRUE(arr.exist(i)) << "entry " << i;
  EXPECT_EQ(arr.access(0), 7);  // existing data is preserved
}

TEST(DynArrayReserve, failed_reserve_releases_only_what_it_allocated)
{
  Budget_Guard guard;
  // 16 segments of 4 blocks of 4 entries: [0, 47] spans segments 0, 1 and 2.
  DynArray<Fails_After_Budget> arr(4, 2, 2);
  const size_t block = arr.get_block_size();
  ASSERT_EQ(block, 4u);

  arr.touch(0);  // segment 0 and its block 0 exist before the reserve
  ASSERT_EQ(arr.get_num_blocks(), 1u);

  // Blocks 1..3 of segment 0 and block 0 of segment 1 succeed; block 1 of
  // segment 1 fails, after a whole new segment has been allocated.
  Fails_After_Budget::budget = static_cast<long>(4 * block);
  EXPECT_THROW(arr.reserve(0, 47), std::bad_alloc);
  Fails_After_Budget::budget = -1;

  EXPECT_EQ(arr.get_num_blocks(), 1u);
  EXPECT_EQ(arr.size(), 1u);
  for (size_t i = 0; i < block; ++i)
    EXPECT_TRUE(arr.exist(i)) << "pre-existing entry " << i;
  for (size_t i = block; i <= 47; ++i)
    EXPECT_FALSE(arr.exist(i)) << "entry " << i << " was not rolled back";

  arr.reserve(0, 47);  // the array remains fully usable
  EXPECT_EQ(arr.get_num_blocks(), 12u);
  EXPECT_EQ(arr.size(), 48u);
  for (size_t i = 0; i <= 47; ++i)
    EXPECT_TRUE(arr.exist(i));
}

TEST(DynArrayReserve, failure_on_first_block_releases_new_segment)
{
  Budget_Guard guard;
  DynArray<Fails_After_Budget> arr(4, 2, 2);

  Fails_After_Budget::budget = 0;  // the very first block allocation fails
  EXPECT_THROW(arr.reserve(20, 40), std::bad_alloc);
  Fails_After_Budget::budget = -1;

  EXPECT_EQ(arr.get_num_blocks(), 0u);
  EXPECT_EQ(arr.size(), 0u);
  for (size_t i = 0; i <= 47; ++i)
    EXPECT_FALSE(arr.exist(i));
}

TEST(DynArrayReserve, reserve_of_existing_range_constructs_nothing)
{
  Budget_Guard guard;
  DynArray<Fails_After_Budget> arr(4, 2, 2);
  arr.reserve(0, 47);
  ASSERT_EQ(arr.get_num_blocks(), 12u);

  Fails_After_Budget::budget = 0;  // any element construction would throw
  EXPECT_NO_THROW(arr.reserve(0, 47));
  EXPECT_NO_THROW(arr.reserve(5, 30));
  EXPECT_EQ(arr.get_num_blocks(), 12u);
  EXPECT_EQ(arr.size(), 48u);
}

TEST(DynArrayQueueStack, push_pop_fifo_lifo)
{
  DynArray<int> arr;
  for (int i = 0; i < 5; ++i)
    arr.push(i);
  EXPECT_EQ(arr.get_first(), 0);
  EXPECT_EQ(arr.get_last(), 4);

  arr.insert(-1);
  EXPECT_EQ(arr.get_first(), -1);

  EXPECT_EQ(arr.pop(), 4);
  EXPECT_EQ(arr.size(), 5u);
  EXPECT_EQ(arr.top(), arr.get_last());
}

// An integer gives a lazy logical size only through explicit construction.
static_assert(std::is_constructible_v<DynArray<int>, size_t>);
static_assert(not std::is_convertible_v<int, DynArray<int>>);
static_assert(not std::is_convertible_v<size_t, DynArray<int>>);
static_assert(std::is_constructible_v<DynArray<int>, size_t, int>);

/// Aggregate whose DynArray member may be omitted from its initializer.
struct With_Dyn_Array_Member
{
  int key = 0;
  DynArray<int> values;
};

TEST(DynArrayCtors, DefaultConstructorIsNotExplicit)
{
  const DynArray<int> braced = {};
  EXPECT_TRUE(braced.is_empty());

  const With_Dyn_Array_Member aggregate{7};
  EXPECT_EQ(aggregate.key, 7);
  EXPECT_TRUE(aggregate.values.is_empty());
}

TEST(DynArrayCtors, LazySizeIsCoveredByTheDirectory)
{
  const size_t n = size_t{1} << 30;
  const DynArray<int> lazy(n);
  EXPECT_EQ(lazy.size(), n);
  EXPECT_GE(lazy.max_size(), lazy.size());
  EXPECT_EQ(lazy.get_num_blocks(), 0u);
  EXPECT_FALSE(lazy.exist(n - 1));

  EXPECT_THROW((void) DynArray<int>(DynArray<int>::Max_Dim_Allowed + 1),
               std::length_error);
}

TEST(DynArrayCtors, CountValueAllocatesEveryEntry)
{
  const DynArray<int> sevens(5, 7);
  ASSERT_EQ(sevens.size(), 5u);
  int sum = 0;
  sevens.for_each([&sum] (int x) { sum += x; });
  EXPECT_EQ(sum, 35);
  for (size_t i = 0; i < sevens.size(); ++i)
    {
      EXPECT_TRUE(sevens.exist(i));
      EXPECT_EQ(sevens.access(i), 7);
    }

  const DynArray<size_t> same_type(size_t{3}, size_t{8});
  ASSERT_EQ(same_type.size(), 3u);
  EXPECT_EQ(same_type.access(2), 8u);

  const DynArray<std::string> strings(2, "ab");
  ASSERT_EQ(strings.size(), 2u);
  EXPECT_EQ(strings.access(1), "ab");

  const DynArray<int> none(0, 7);
  EXPECT_TRUE(none.is_empty());
}

TEST(DynArrayCopy, CopyKeepsTheLazySizeAndItsOwnDefaultValue)
{
  const DynArray<int> lazy(10);
  const DynArray<int> lazy_copy(lazy);
  EXPECT_EQ(lazy_copy.size(), 10u);
  EXPECT_EQ(lazy_copy.get_num_blocks(), 0u);

  auto * src = new DynArray<int>;
  src->set_default_initial_value(42);
  src->touch(2) = 5;
  DynArray<int> copy(*src);
  delete src;  // the copy must not refer to the original's default value
  EXPECT_EQ(copy.access(2), 5);
  EXPECT_EQ(copy.touch(5000), 42);
}

TEST(DynArrayCopy, CopyAssignmentReplacesEverything)
{
  DynArray<int> dst;
  for (int i = 1; i <= 10; ++i)
    dst.append(i);

  DynArray<int> src(10);
  src.set_default_initial_value(42);
  dst = src;
  EXPECT_EQ(dst.size(), 10u);
  EXPECT_FALSE(dst.exist(0));  // no stale value from the previous contents
  EXPECT_EQ(dst.touch(5000), 42);

  const DynArray<int> & same = dst;
  dst = same;
  EXPECT_EQ(dst.size(), 5001u);
  EXPECT_EQ(dst.access(5000), 42);
}

/// Element that counts its live objects and whose copy assignment throws
/// when `budget` reaches zero (a negative budget never throws).
struct Copy_Bomb
{
  static inline long live = 0;
  static inline long budget = -1;
  int value = 0;

  Copy_Bomb() noexcept { ++live; }
  Copy_Bomb(const Copy_Bomb & other) noexcept : value(other.value) { ++live; }
  Copy_Bomb(Copy_Bomb && other) noexcept : value(other.value) { ++live; }
  ~Copy_Bomb() { --live; }

  Copy_Bomb & operator = (const Copy_Bomb & other)
  {
    if (budget >= 0 and budget-- == 0)
      throw std::runtime_error("Copy_Bomb: copy budget exhausted");
    value = other.value;
    return *this;
  }

  Copy_Bomb & operator = (Copy_Bomb && other) noexcept
  {
    value = other.value;
    return *this;
  }
};

// The copy constructor delegates to the geometry constructor, so when copying
// an entry throws, the destructor releases every segment and block allocated
// so far. The count of live elements shows any block that leaked.
TEST(DynArrayCopy, ThrowingCopyLeaksNothing)
{
  DynArray<Copy_Bomb> src;
  src.touch(10).value = 1;       // first block
  src.touch(9000).value = 2;     // a later block, leaving a gap
  src.touch(1100000).value = 3;  // another segment
  ASSERT_EQ(src.get_num_blocks(), 3u);

  const long live_before = Copy_Bomb::live;
  const long block = static_cast<long>(src.get_block_size());

  // The first assignment copies the default value itself, and each block
  // costs `block` more: each of its entries is assigned once, from its
  // source. The last one is the assignment 3 * block
  for (const long at : {0L, 1L, block - 1, block, block + 1, block + 5, 2 * block + 7,
                        3 * block - 1, 3 * block})
    {
      Copy_Bomb::budget = at;
      EXPECT_THROW(DynArray<Copy_Bomb> copy(src), std::runtime_error)
        << "copy did not throw at assignment " << at;
      Copy_Bomb::budget = -1;
      EXPECT_EQ(Copy_Bomb::live, live_before)
        << "elements leaked when throwing at assignment " << at;
    }

  // With one assignment more allowed the copy is whole, and it has used
  // them all: no entry is assigned twice
  Copy_Bomb::budget = 3 * block + 1;
  {
    const DynArray<Copy_Bomb> copy(src);
    EXPECT_EQ(Copy_Bomb::budget, 0);
    Copy_Bomb::budget = -1;
    EXPECT_EQ(copy.get_num_blocks(), 3u);
    EXPECT_EQ(copy.access(9000).value, 2);
  }
  EXPECT_EQ(Copy_Bomb::live, live_before);

  // Copy assignment gives the strong guarantee: the target is unchanged.
  DynArray<Copy_Bomb> dst;
  dst.touch(3).value = 7;
  const long live_with_dst = Copy_Bomb::live;
  Copy_Bomb::budget = block + 3;
  EXPECT_THROW(dst = src, std::runtime_error);
  Copy_Bomb::budget = -1;
  EXPECT_EQ(Copy_Bomb::live, live_with_dst);
  ASSERT_EQ(dst.size(), 4u);
  EXPECT_EQ(dst.read(3).value, 7);
}

// A block is filled with the default value before the array takes it: if a
// copy of that value throws, the array is as it was. It used to keep the
// block of a segment that existed, half filled, and to lose that of a new
// segment, with its items alive. Every writer of an entry goes through it:
// touch(), reserve() and the three ways of writing through a[i]
TEST(DynArrayBlocks, ABlockThatCannotBeFilledLeavesTheArrayAsItWas)
{
  struct Unlimited
  {
    ~Unlimited() { Copy_Bomb::budget = -1; }
  } unlimited; // even if an ASSERT leaves the test early

  using Writer = void (*)(DynArray<Copy_Bomb> &, size_t);
  const Writer writers[] = {
    [] (DynArray<Copy_Bomb> & a, const size_t i) { a.touch(i); },
    [] (DynArray<Copy_Bomb> & a, const size_t i) { a.reserve(i, i); },
    [] (DynArray<Copy_Bomb> & a, const size_t i) { a[i] = Copy_Bomb(); },
    [] (DynArray<Copy_Bomb> & a, const size_t i) { a[i]->value = 1; },
    [] (DynArray<Copy_Bomb> & a, const size_t i) { a[i] = a[0]; }};

  Copy_Bomb seven;
  seven.value = 7;
  size_t w = 0;
  for (const Writer write : writers)
    {
      // An entry of an array without segments, of a segment that exists
      // and of a new one, and each copy of the filling of its block
      for (const size_t first : {size_t{0}, size_t{4}, size_t{16}})
        for (long at = 0; at < 4; ++at)
          {
            SCOPED_TRACE(testing::Message() << "writer " << w << ", entry " << first << ", copy " << at);
            DynArray<Copy_Bomb> a(4, 2, 2); // segments of 4 blocks of 4 entries
            a.set_default_initial_value(seven);
            if (first != 0)
              a.touch(0);
            const size_t blocks = a.get_num_blocks(), size = a.size();
            const long live = Copy_Bomb::live;

            Copy_Bomb::budget = at;
            EXPECT_THROW(write(a, first), std::runtime_error);
            Copy_Bomb::budget = -1;
            EXPECT_EQ(a.get_num_blocks(), blocks);
            EXPECT_EQ(a.size(), size);
            EXPECT_EQ(Copy_Bomb::live, live);
            EXPECT_FALSE(a.exist(first));

            write(a, first); // with every copy allowed, the block is whole
            EXPECT_EQ(a.get_num_blocks(), blocks + 1);
            for (size_t i = first + 1; i < first + 4; ++i)
              EXPECT_EQ(a.access(i).value, 7) << "entry " << i;
          }
      ++w;
    }
}

// --- Blocks: how they are filled, copied and released

// A class that is copied as its bytes are and that is not built as they
// come: its default constructor writes. The bytes of a BitArray are such
struct Small_Class
{
  unsigned char value = 3;
};

// Three words: an entry that does not fit in a register
struct Wide
{
  long a = 1, b = 2, c = 3;
};

static_assert(std::is_trivially_copyable_v<Small_Class>
              and not std::is_trivially_default_constructible_v<Small_Class>);
static_assert(std::is_trivially_copyable_v<Wide>);
static_assert(not std::is_trivially_copyable_v<Copy_Bomb>);
static_assert(not std::is_trivially_copyable_v<std::string>);

// How the tests of blocks make an entry of each type from a number below
// 256, and read the number back
template <class T> struct Entry_Of
{
  static T make(const long v) { return static_cast<T>(v); }
  static long number(const T & x) { return static_cast<long>(x); }
};

template <> struct Entry_Of<Small_Class>
{
  static Small_Class make(const long v) { return Small_Class{static_cast<unsigned char>(v)}; }
  static long number(const Small_Class & x) { return x.value; }
};

template <> struct Entry_Of<Wide>
{
  static Wide make(const long v) { return Wide{v, v + 1000, v + 2000}; }
  static long number(const Wide & x) { return x.b == x.a + 1000 and x.c == x.a + 2000 ? x.a : -1; }
};

template <> struct Entry_Of<Copy_Bomb>
{
  static Copy_Bomb make(const long v)
  {
    Copy_Bomb x;
    x.value = static_cast<int>(v);
    return x;
  }
  static long number(const Copy_Bomb & x) { return x.value; }
};

// Long enough to need memory of its own
template <> struct Entry_Of<std::string>
{
  static std::string make(const long v) { return std::string(40, 'x') + std::to_string(v); }
  static long number(const std::string & x)
  {
    return x.size() > 40 and x.compare(0, 40, std::string(40, 'x')) == 0 ? std::stol(x.substr(40)) : -1;
  }
};

// The default value of the arrays of these tests, and what the entry `e`
// has when it is written
constexpr long Default_Number = 7;
constexpr long written_number(const size_t e) { return 100 + static_cast<long>(e % 150); }

// Whether the set `blocks` has the block `b`: bit b
constexpr bool has_block(const unsigned long blocks, const size_t b) { return (blocks >> b) & 1; }

// The offset, in the block `b`, of the entry that write_blocks() writes
// with touch(), and of that which it leaves unwritten. The others it
// writes with access(), which does not count them in the size
constexpr size_t touched_in(const size_t b, const size_t block_size) { return b % block_size; }
constexpr size_t unwritten_in(const size_t b, const size_t block_size) { return (b + 1) % block_size; }

// Give to an empty array the blocks of the set `blocks`, each with a
// number of its own in every entry but one
template <class T> void write_blocks(DynArray<T> & a, const unsigned long blocks)
{
  const size_t bs = a.get_block_size(), slots = a.get_dir_size() * a.get_seg_size();
  for (size_t b = 0; b < slots; ++b)
    if (has_block(blocks, b))
      {
        const size_t touched = b * bs + touched_in(b, bs);
        a.touch(touched) = Entry_Of<T>::make(written_number(touched));
        for (size_t k = 0; k < bs; ++k)
          if (k != touched_in(b, bs) and k != unwritten_in(b, bs))
            a.access(b * bs + k) = Entry_Of<T>::make(written_number(b * bs + k));
      }
}

// That an array has what write_blocks() gives: those blocks and no other,
// each entry with its number or with the default value, and the size that
// its last touch() left
template <class T> void expect_blocks(const DynArray<T> & a, const unsigned long blocks)
{
  const size_t bs = a.get_block_size(), slots = a.get_dir_size() * a.get_seg_size();
  size_t count = 0, size = 0;
  for (size_t b = 0; b < slots; ++b)
    {
      ASSERT_EQ(a.exist(b * bs), has_block(blocks, b)) << "block " << b;
      if (not has_block(blocks, b))
        continue;
      ++count;
      size = b * bs + touched_in(b, bs) + 1;
      for (size_t k = 0; k < bs; ++k)
        ASSERT_EQ(Entry_Of<T>::number(a.access(b * bs + k)),
                  k == unwritten_in(b, bs) ? Default_Number : written_number(b * bs + k))
          << "block " << b << ", entry " << k;
    }
  ASSERT_EQ(a.get_num_blocks(), count);
  ASSERT_EQ(a.size(), size);
  for (size_t b = 0; b * bs < size; ++b)  // a block that is missing reads as the default value
    if (not has_block(blocks, b))
      {
        ASSERT_EQ(Entry_Of<T>::number(a.read(b * bs)), Default_Number) << "missing block " << b;
      }
}

// The live items of Copy_Bomb that `arrays` arrays hold, with `blocks`
// blocks among them all: the default value of each, and its blocks
constexpr long live_in(const long arrays, const long blocks, const size_t block_size)
{
  return arrays + blocks * static_cast<long>(block_size);
}

constexpr long count_blocks(unsigned long blocks)
{
  long n = 0;
  for (; blocks != 0; blocks &= blocks - 1)
    ++n;
  return n;
}

// Every set of blocks that an array of that geometry may have: copied,
// assigned over an array that has the other blocks, and emptied.
// `thorough` adds what does not depend on which blocks there are
template <class T>
void check_every_set_of_blocks(const size_t pow_dir, const size_t pow_seg, const size_t pow_block,
                               const bool thorough = true)
{
  const size_t slots = size_t{1} << (pow_dir + pow_seg), bs = size_t{1} << pow_block;
  const unsigned long all = (1ul << slots) - 1;
  const bool counted = std::is_same_v<T, Copy_Bomb>;
  const long live_at_start = Copy_Bomb::live;
  const T seven = Entry_Of<T>::make(Default_Number);

  for (unsigned long blocks = 0; blocks <= all; ++blocks)
    {
      {
        DynArray<T> src(pow_dir, pow_seg, pow_block);
        src.set_default_initial_value(seven);
        write_blocks(src, blocks);

        DynArray<T> copy(src);
        expect_blocks(copy, blocks);
        if (testing::Test::HasFatalFailure())
          FAIL() << "the copy of the blocks " << blocks;

        // The blocks of the copy are its own: writing them all does not
        // reach the source
        for (size_t b = 0; b < slots; ++b)
          if (has_block(blocks, b))
            for (size_t k = 0; k < bs; ++k)
              copy.access(b * bs + k) = Entry_Of<T>::make(250);
        expect_blocks(src, blocks);
        if (testing::Test::HasFatalFailure())
          FAIL() << "the source of the blocks " << blocks << ", after writing its copy";

        // Emptied, the copy releases all its blocks, and takes others
        copy.cut(0);
        ASSERT_EQ(copy.get_num_blocks(), 0u);
        if (counted)  // the 1 is `seven`
          {
            ASSERT_EQ(Copy_Bomb::live, live_at_start + 1 + live_in(2, count_blocks(blocks), bs))
              << "blocks " << blocks;
          }
        copy.touch(bs + 1) = Entry_Of<T>::make(9);
        ASSERT_EQ(copy.get_num_blocks(), 1u);
        ASSERT_EQ(Entry_Of<T>::number(copy.access(bs)), Default_Number);
        ASSERT_EQ(Entry_Of<T>::number(copy.access(bs + 1)), 9);

        if (thorough)
          {
            // Assigned over an array that has just the other blocks
            DynArray<T> other(pow_dir, pow_seg, pow_block);
            write_blocks(other, all & ~blocks);
            other = src;
            expect_blocks(other, blocks);
            if (testing::Test::HasFatalFailure())
              FAIL() << "the assignment of the blocks " << blocks;
            if (counted)
              {
                ASSERT_EQ(Copy_Bomb::live, live_at_start + 1 + live_in(3, 2 * count_blocks(blocks) + 1, bs));
              }

            // A copy of the copy, and the default value, which is copied too
            const DynArray<T> again(other);
            expect_blocks(again, blocks);
            if (testing::Test::HasFatalFailure())
              FAIL() << "the copy of the copy of the blocks " << blocks;
          }
      }
      if (counted)
        {
          ASSERT_EQ(Copy_Bomb::live, live_at_start + 1) << "blocks " << blocks;
        }
    }
}

// The walks of a copy and of a release stop at the last segment and at the
// last block that the array has: every set of blocks, with its holes, of
// two geometries of 8 blocks, for every kind of entry
TEST(DynArrayBlocks, every_set_of_blocks_is_copied_assigned_and_released)
{
  {
    SCOPED_TRACE("unsigned char");
    check_every_set_of_blocks<unsigned char>(1, 2, 2);
    check_every_set_of_blocks<unsigned char>(2, 1, 1);
  }
  {
    SCOPED_TRACE("long");
    check_every_set_of_blocks<long>(1, 2, 2);
    check_every_set_of_blocks<long>(2, 1, 1);
  }
  {
    SCOPED_TRACE("Small_Class");
    check_every_set_of_blocks<Small_Class>(1, 2, 2);
    check_every_set_of_blocks<Small_Class>(2, 1, 1);
  }
  {
    SCOPED_TRACE("Wide");
    check_every_set_of_blocks<Wide>(1, 2, 2);
    check_every_set_of_blocks<Wide>(2, 1, 1);
  }
  {
    SCOPED_TRACE("Copy_Bomb");
    check_every_set_of_blocks<Copy_Bomb>(1, 2, 2);
    check_every_set_of_blocks<Copy_Bomb>(2, 1, 1);
  }
  {
    SCOPED_TRACE("std::string");
    check_every_set_of_blocks<std::string>(1, 2, 2);
    check_every_set_of_blocks<std::string>(2, 1, 1);
  }
}

// The 65,536 sets of blocks of 4 segments of 4 blocks, whose holes may be
// in every segment at once
TEST(DynArrayBlocks, every_set_of_blocks_of_four_segments_is_copied_and_released)
{
  check_every_set_of_blocks<long>(2, 2, 1, false);
}

// A copy that fails at any of its assignments leaves no block behind, and
// one that is assigned leaves its target as it was. Every set of blocks of
// 2 segments of 4 blocks of 2 entries, and every assignment: the first one
// copies the default value, and then each entry is assigned once
TEST(DynArrayBlocks, a_copy_that_fails_at_any_assignment_releases_what_it_took)
{
  struct Unlimited
  {
    ~Unlimited() { Copy_Bomb::budget = -1; }
  } unlimited; // even if an ASSERT leaves the test early

  const unsigned long all = 0xff, kept = 0x24; // the blocks of the target of the assignments
  Copy_Bomb seven;
  seven.value = Default_Number;
  for (unsigned long blocks = 0; blocks <= all; ++blocks)
    {
      SCOPED_TRACE(testing::Message() << "blocks " << blocks);
      DynArray<Copy_Bomb> src(1, 2, 1);
      src.set_default_initial_value(seven);
      write_blocks(src, blocks);
      DynArray<Copy_Bomb> dst(1, 2, 1);
      dst.set_default_initial_value(seven);
      write_blocks(dst, kept);
      const long live = Copy_Bomb::live, assignments = 1 + 2 * count_blocks(blocks);

      for (long at = 0; at < assignments; ++at)
        {
          Copy_Bomb::budget = at;
          EXPECT_THROW(DynArray<Copy_Bomb> copy(src), std::runtime_error) << "assignment " << at;
          Copy_Bomb::budget = at;
          EXPECT_THROW(dst = src, std::runtime_error) << "assignment " << at;
          Copy_Bomb::budget = -1;
          ASSERT_EQ(Copy_Bomb::live, live) << "assignment " << at;
        }
      expect_blocks(src, blocks);
      expect_blocks(dst, kept);
      if (HasFatalFailure())
        return;

      Copy_Bomb::budget = assignments; // just what a copy needs
      {
        const DynArray<Copy_Bomb> copy(src);
        ASSERT_EQ(Copy_Bomb::budget, 0);
        Copy_Bomb::budget = -1;
        expect_blocks(copy, blocks);
      }
      ASSERT_EQ(Copy_Bomb::live, live);
    }
}

// An array that has segments and no block: a cut leaves the segment of the
// last entry that it keeps, also when that segment had blocks only above.
// And one that has a directory and nothing else: cut to nothing
TEST(DynArrayBlocks, an_array_without_blocks_is_copied_and_released)
{
  const long live_at_start = Copy_Bomb::live;
  {
    DynArray<Copy_Bomb> src(2, 2, 2); // 4 segments of 4 blocks of 4 entries
    src.touch(16 + 13).value = 5;     // the last block of the second segment
    src.touch(48 + 2).value = 6;      // the first block of the last segment
    ASSERT_EQ(src.get_num_blocks(), 2u);
    src.cut(16 + 3); // the first block of the second segment, which does not exist
    ASSERT_EQ(src.get_num_blocks(), 0u);
    ASSERT_EQ(src.size(), 19u);
    EXPECT_EQ(Copy_Bomb::live, live_at_start + 1);

    DynArray<Copy_Bomb> copy(src);
    EXPECT_EQ(copy.get_num_blocks(), 0u);
    EXPECT_EQ(copy.size(), 19u);
    EXPECT_EQ(Copy_Bomb::live, live_at_start + 2);
    copy.touch(16 + 13).value = 8; // in the segment that the copy took without blocks
    EXPECT_EQ(copy.get_num_blocks(), 1u);
    EXPECT_FALSE(src.exist(16 + 13));

    src.cut(0); // a directory and nothing else
    ASSERT_EQ(src.size(), 0u);
    DynArray<Copy_Bomb> bare(src);
    EXPECT_EQ(bare.get_num_blocks(), 0u);
    EXPECT_EQ(bare.size(), 0u);
    bare.touch(63).value = 9;
    EXPECT_EQ(bare.get_num_blocks(), 1u);
    src = bare;
    EXPECT_EQ(src.read(63).value, 9);
    EXPECT_EQ(Copy_Bomb::live, live_at_start + 3 + 3 * 4);
  }
  EXPECT_EQ(Copy_Bomb::live, live_at_start);
}

// A block that a write allocates has, in every entry but the written one,
// the default value that the array has then: each way of writing, each
// entry of the block and each kind of entry
template <class T> void check_new_blocks_have_the_default_value()
{
  using Writer = void (*)(DynArray<T> &, size_t, const T &);
  const Writer writers[] = {
    [] (DynArray<T> & a, const size_t i, const T & x) { a.touch(i) = x; },
    [] (DynArray<T> & a, const size_t i, const T & x) { a.reserve(i, i); a.access(i) = x; },
    [] (DynArray<T> & a, const size_t i, const T & x) { a[i] = x; }};
  const T seven = Entry_Of<T>::make(Default_Number), nine = Entry_Of<T>::make(9);

  size_t w = 0;
  for (const Writer write : writers)
    {
      for (size_t k = 0; k < 8; ++k)
        {
          SCOPED_TRACE(testing::Message() << "writer " << w << ", entry " << k);
          DynArray<T> a(2, 2, 3); // blocks of 8 entries
          a.set_default_initial_value(seven);
          write(a, 8 + k, Entry_Of<T>::make(50));
          a.set_default_initial_value(nine);
          write(a, 24 + k, Entry_Of<T>::make(60));

          ASSERT_EQ(a.get_num_blocks(), 2u);
          EXPECT_FALSE(a.exist(0));
          EXPECT_FALSE(a.exist(16));
          for (size_t j = 0; j < 8; ++j)
            {
              EXPECT_EQ(Entry_Of<T>::number(a.access(8 + j)), j == k ? 50 : Default_Number) << "entry " << 8 + j;
              EXPECT_EQ(Entry_Of<T>::number(a.access(24 + j)), j == k ? 60 : 9) << "entry " << 24 + j;
            }
        }
      ++w;
    }
}

TEST(DynArrayBlocks, a_new_block_has_the_default_value_in_every_entry)
{
  {
    SCOPED_TRACE("unsigned char");
    check_new_blocks_have_the_default_value<unsigned char>();
  }
  {
    SCOPED_TRACE("long");
    check_new_blocks_have_the_default_value<long>();
  }
  {
    SCOPED_TRACE("Small_Class");
    check_new_blocks_have_the_default_value<Small_Class>();
  }
  {
    SCOPED_TRACE("Wide");
    check_new_blocks_have_the_default_value<Wide>();
  }
  {
    SCOPED_TRACE("Copy_Bomb");
    check_new_blocks_have_the_default_value<Copy_Bomb>();
  }
  {
    SCOPED_TRACE("std::string");
    check_new_blocks_have_the_default_value<std::string>();
  }
}

// Reading an entry that was never written yields the default value and never
// allocates memory; a constant array reads through const T &, not a proxy.
static_assert(std::is_same_v<decltype(std::declval<const DynArray<int> &>()[0]),
                             const int &>);

TEST(DynArrayLazyReads, ReadingUnwrittenEntriesAllocatesNothing)
{
  DynArray<int> lazy(10);
  const DynArray<int> & view = lazy;

  EXPECT_EQ(lazy.read(3), 0);
  EXPECT_EQ(view[3], 0);

  int sum = 0;
  lazy.for_each([&sum] (int x) { sum += x; });
  for (const int x : view)
    sum += x;
  EXPECT_EQ(sum, 0);

  EXPECT_EQ(lazy, DynArray<int>(10, 0));
  EXPECT_EQ(lazy.to_array().size(), 10u);
  EXPECT_EQ(lazy.get_num_blocks(), 0u);

  EXPECT_THROW((void) lazy.read(10), std::out_of_range);
  EXPECT_THROW((void) view[10], std::out_of_range);
}

TEST(DynArrayLazyReads, ReadsUseTheDefaultValue)
{
  DynArray<int> lazy(5);
  lazy.set_default_initial_value(7);
  EXPECT_EQ(lazy.read(4), 7);

  int sum = 0;
  lazy.for_each([&sum] (int x) { sum += x; });
  EXPECT_EQ(sum, 35);
  EXPECT_EQ(lazy.get_num_blocks(), 0u);
}

TEST(DynArrayLazyReads, TraversalVisitsGapsBetweenWrittenBlocks)
{
  DynArray<int> sparse;
  sparse.touch(10000) = 1;
  ASSERT_EQ(sparse.size(), 10001u);

  size_t visited = 0;
  int sum = 0;
  sparse.for_each([&] (int x) { ++visited; sum += x; });
  EXPECT_EQ(visited, 10001u);
  EXPECT_EQ(sum, 1);
}

TEST(DynArrayLazyReads, ModifiableAccessAllocatesTheBlock)
{
  DynArray<int> lazy(10);
  lazy[3] += 1;
  EXPECT_EQ(lazy.read(3), 1);
  EXPECT_EQ(lazy.get_num_blocks(), 1u);

  DynArray<int> other(10);
  other[0] = other[5];  // an unwritten right-hand entry reads as the default
  EXPECT_EQ(other.read(0), 0);

  DynArray<int> queue(3);
  EXPECT_EQ(queue.get_last(), 0);
  queue.get_first() = 4;
  EXPECT_EQ(queue.read(0), 4);
  EXPECT_EQ(queue.top(), 0);
}

TEST(DynArrayLazyReads, WritesThroughModifiableTraversalsReachTheArray)
{
  // A modifiable traversal or iterator hands out modifiable references, so
  // the block of an entry never written is allocated first, as a[i] does:
  // what the operation writes stays in the array. These writes used to go
  // to a short-lived copy and were lost.
  DynArray<int> lazy(3);
  lazy.traverse([] (int & x) { x = 5; return true; });
  EXPECT_EQ(lazy.read(0), 5);
  EXPECT_EQ(lazy.read(2), 5);
  EXPECT_EQ(lazy.get_num_blocks(), 1u);

  DynArray<int> ranged(3);
  for (auto & x : ranged)
    x = 6;
  EXPECT_EQ(ranged.read(1), 6);

  DynArray<int> mutated(3);
  mutated.mutable_for_each([] (int & x) { x = 7; });
  EXPECT_EQ(mutated.read(2), 7);

  DynArray<int> iterated(3);
  for (auto it = iterated.get_it(); it.has_curr(); it.next_ne())
    it.get_curr_ne() = 8;
  EXPECT_EQ(iterated.read(0), 8);

  DynArray<int> sliced(5);
  sliced.each(1, 2, [] (int & x) { x = 9; });
  EXPECT_EQ(sliced.read(0), 0);
  EXPECT_EQ(sliced.read(1), 9);
  EXPECT_EQ(sliced.read(3), 9);

  DynArray<int> written(3, 1);  // real entries are modified in place
  written.traverse([] (int & x) { x = 5; return true; });
  EXPECT_EQ(written.read(2), 5);
}

TEST(DynArrayLazyReads, ConstantTraversalsNeverAllocate)
{
  DynArray<int> lazy(3);
  lazy.set_default_initial_value(4);
  const DynArray<int> & clazy = lazy;

  int sum = 0;
  clazy.traverse([&sum] (const int & x) { sum += x; return true; });
  for (const auto & x : clazy)
    sum += x;
  for (auto it = clazy.get_it(); it.has_curr(); it.next_ne())
    sum += it.get_curr_ne();
  lazy.for_each([&sum] (int x) { sum += x; });  // a query traverses the constant array
  clazy.each(0, 1, [&sum] (int x) { sum += x; });
  EXPECT_EQ(sum, 4 * 3 * 5);
  EXPECT_EQ(lazy.get_num_blocks(), 0u);
}

TEST(DynArrayLazyReads, StackAndQueueOperationsOnLazyEntries)
{
  DynArray<int> lazy(3);
  lazy.insert(9);
  ASSERT_EQ(lazy.size(), 4u);
  EXPECT_EQ(lazy.read(0), 9);
  EXPECT_EQ(lazy.read(3), 0);

  DynArray<int> popped(3);
  EXPECT_EQ(popped.pop(), 0);
  EXPECT_EQ(popped.size(), 2u);
}

TEST(DynArrayLazyReads, CutDropsTheEntriesItRemoves)
{
  DynArray<int> arr;
  for (int i = 1; i <= 10; ++i)
    arr.append(i);

  arr.cut(5);
  arr.touch(9) = 99;

  int expected[] = {1, 2, 3, 4, 5, 0, 0, 0, 0, 99};
  ASSERT_EQ(arr.size(), 10u);
  for (size_t i = 0; i < arr.size(); ++i)
    EXPECT_EQ(arr.read(i), expected[i]) << "at index " << i;
}

TEST(DynArrayMovedFrom, StaysEmptyAndReusable)
{
  DynArray<int> source;
  source.append(1);
  DynArray<int> target(std::move(source));
  ASSERT_EQ(target.read(0), 1);

  EXPECT_TRUE(source.is_empty());
  EXPECT_FALSE(source.exist(0));
  EXPECT_EQ(source.test(0), nullptr);
  EXPECT_TRUE(DynArray<int>(source).is_empty());

  size_t visited = 0;
  source.for_each([&visited] (int) { ++visited; });
  EXPECT_EQ(visited, 0u);
  source.empty();
  EXPECT_THROW((void) source.read(0), std::out_of_range);

  source.append(2);
  EXPECT_EQ(source.read(0), 2);

  DynArray<int> by_index(std::move(target));
  target[4] = 7;
  EXPECT_EQ(target.size(), 5u);
  EXPECT_EQ(target.read(4), 7);

  DynArray<int> by_reserve(std::move(by_index));
  by_index.reserve(3);
  EXPECT_EQ(by_index.size(), 3u);
  by_index = by_reserve;
  EXPECT_EQ(by_index.read(0), 1);
}


// An array that was built and has not written yet has no directory, as
// one that was moved from: the first write makes it. Whatever built it, an
// array of size `dim` without a directory reads the default value without
// allocating a block, is copied, and then writes
void expect_an_array_that_never_wrote(DynArray<int> & a, const size_t dim, const char * how)
{
  SCOPED_TRACE(how);
  const DynArray<int> & c = a;
  EXPECT_EQ(c.size(), dim);
  EXPECT_EQ(c.is_empty(), dim == 0);
  EXPECT_EQ(c.get_num_blocks(), 0u);
  EXPECT_FALSE(c.exist(0));
  EXPECT_EQ(c.test(0), nullptr);
  EXPECT_THROW((void) c.read(dim), std::out_of_range);
  if (dim > 0)
    {
      EXPECT_EQ(c.read(0), 0);
      EXPECT_EQ(c.read(dim - 1), 0);
      EXPECT_EQ(c.nth_ne(dim - 1), 0);
    }
  size_t visited = 0;
  c.for_each([&visited] (const int & item)
             {
               EXPECT_EQ(item, 0);
               ++visited;
             });
  EXPECT_EQ(visited, dim);
  EXPECT_EQ(c.get_num_blocks(), 0u) << "a reader allocated a block";

  const DynArray<int> copy(c);
  EXPECT_EQ(copy.size(), dim);
  EXPECT_EQ(copy.get_num_blocks(), 0u);

  a.touch(dim) = 7; // the first write
  EXPECT_EQ(a.size(), dim + 1);
  EXPECT_EQ(c.read(dim), 7);
  EXPECT_EQ(a.get_num_blocks(), 1u);
  if (dim > 0)
    EXPECT_EQ(c.read(0), 0);
  EXPECT_EQ(copy.size(), dim) << "the copy shares nothing with the array";
}

TEST(DynArrayNeverWritten, EveryWayOfBuildingOneLeavesItUsable)
{
  DynArray<int> by_default;
  expect_an_array_that_never_wrote(by_default, 0, "built by default");

  DynArray<int> empty(size_t{0});
  expect_an_array_that_never_wrote(empty, 0, "built with size 0");

  DynArray<int> lazy(size_t{5});
  expect_an_array_that_never_wrote(lazy, 5, "built with a size");

  // a size past the default geometry: its directory, when it is made, is
  // larger. Its entries are too many to visit them all here
  const size_t big = by_default.max_size() + 3;
  DynArray<int> large(big);
  EXPECT_EQ(large.size(), big);
  EXPECT_GE(large.max_size(), big);
  EXPECT_EQ(std::as_const(large).read(big - 1), 0);
  EXPECT_EQ(DynArray<int>(large).size(), big);
  EXPECT_EQ(large.get_num_blocks(), 0u);
  large.touch(big - 1) = 9;
  EXPECT_EQ(std::as_const(large).read(big - 1), 9);
  EXPECT_EQ(std::as_const(large).read(0), 0);
  EXPECT_EQ(large.get_num_blocks(), 1u);

  DynArray<int> with_geometry(4, 4, 4);
  expect_an_array_that_never_wrote(with_geometry, 0, "built with a geometry");

  const DynArray<int> source(size_t{5});
  DynArray<int> copied(source);
  expect_an_array_that_never_wrote(copied, 5, "copied from one that never wrote");

  DynArray<int> assigned;
  assigned.append(1);
  assigned = source;
  expect_an_array_that_never_wrote(assigned, 5, "assigned one that never wrote");

  DynArray<int> moved_from(size_t{5});
  DynArray<int> taken(std::move(moved_from));
  expect_an_array_that_never_wrote(taken, 5, "moved from one that never wrote");
  expect_an_array_that_never_wrote(moved_from, 0, "that was moved from without having written");

  DynArray<int> cut_down(size_t{5});
  cut_down.cut(2);
  expect_an_array_that_never_wrote(cut_down, 2, "cut without having written");
  DynArray<int> emptied(size_t{5});
  emptied.empty();
  expect_an_array_that_never_wrote(emptied, 0, "emptied without having written");
}

// The first write of an array, by each writer
TEST(DynArrayNeverWritten, EachWriterMakesTheDirectory)
{
  DynArray<int> by_append;
  by_append.append(1);
  by_append.append(2);
  EXPECT_EQ(by_append.size(), 2u);
  EXPECT_EQ(by_append.read(1), 2);

  DynArray<int> by_index;
  by_index[3] = 4;
  EXPECT_EQ(by_index.size(), 4u);
  EXPECT_EQ(by_index.read(3), 4);
  EXPECT_EQ(by_index.read(0), 0);

  DynArray<int> by_reserve;
  by_reserve.reserve(10);
  EXPECT_EQ(by_reserve.size(), 10u);
  EXPECT_TRUE(by_reserve.exist(9));
  by_reserve.access(9) = 5;
  EXPECT_EQ(by_reserve.read(9), 5);

  DynArray<int> by_push;
  by_push.push(6);
  EXPECT_EQ(by_push.top(), 6);
  EXPECT_EQ(by_push.pop(), 6);
  EXPECT_TRUE(by_push.is_empty());

  // far from the default geometry: the directory is made and grown at once
  DynArray<int> far;
  const size_t index = far.max_size() + 7;
  far.touch(index) = 8;
  EXPECT_EQ(far.size(), index + 1);
  EXPECT_EQ(far.read(index), 8);
  EXPECT_EQ(far.read(0), 0);

  // the default value that is set before the first write
  DynArray<int> with_default(size_t{3});
  with_default.set_default_initial_value(42);
  EXPECT_EQ(std::as_const(with_default).read(2), 42);
  with_default.touch(1) = 1;
  EXPECT_EQ(with_default.read(0), 42);
  EXPECT_EQ(with_default.read(1), 1);
}

// Two arrays swap what they have: the one that never wrote takes the
// entries of the other, which is left without a directory, and writes again
TEST(DynArrayNeverWritten, SwapsWithOneThatWrote)
{
  DynArray<int> written;
  for (int i = 0; i < 10; ++i)
    written.append(i);
  DynArray<int> never(size_t{3});
  never.swap(written);
  EXPECT_EQ(never.size(), 10u);
  EXPECT_EQ(never.read(9), 9);
  expect_an_array_that_never_wrote(written, 3, "after the swap");

  DynArray<int> a, b(size_t{2});
  a.swap(b);
  expect_an_array_that_never_wrote(a, 2, "of two that never wrote, the first");
  expect_an_array_that_never_wrote(b, 0, "of two that never wrote, the second");
}

/// @brief A string too long for the small-string buffer.
std::string long_string(const char c)
{
  return std::string(40, c);
}

/// @brief Element whose default construction, that of every entry of a new
/// block, can fail as an allocation does.
struct Failing_Slot
{
  static inline int constructions_left = -1;
  std::string value;

  /// @brief Fail at the configured default construction.
  Failing_Slot()
  {
    if (constructions_left == 0)
      throw std::bad_alloc();
    if (constructions_left > 0)
      --constructions_left;
  }

  /// @brief Build an element that holds `v`.
  explicit Failing_Slot(std::string v) : value(std::move(v)) {}
};

// The argument of insert() may be an entry of the array itself. The gap
// that insert() opens used to overwrite it before it was read.

TEST(DynArrayInsert, OwnEntryKeepsItsValue)
{
  DynArray<int> a;
  for (int i : {10, 20, 30})
    a.append(i);

  EXPECT_EQ(a.insert(a.access(1)), 20);
  ASSERT_EQ(a.size(), 4u);
  const int expected[] = {20, 10, 20, 30};
  for (size_t i = 0; i < 4; ++i)
    EXPECT_EQ(a.read(i), expected[i]);
}

TEST(DynArrayInsert, OwnMovedEntryKeepsItsValue)
{
  DynArray<string> a;
  for (char c : {'a', 'b', 'c'})
    a.append(long_string(c));

  EXPECT_EQ(a.insert(std::move(a.access(2))), long_string('c'));
  ASSERT_EQ(a.size(), 4u);
  EXPECT_EQ(a.read(1), long_string('a'));
  EXPECT_EQ(a.read(2), long_string('b'));
}

TEST(DynArrayInsert, FailedAllocationLeavesTheArrayAndTheArgumentUntouched)
{
  DynArray<Failing_Slot> a(2, 2, 2);  // blocks of four entries
  for (char c : {'a', 'b', 'c', 'd'})
    a.append(Failing_Slot(long_string(c)));
  ASSERT_EQ(a.size(), a.get_block_size());  // the next entry needs a block

  Failing_Slot x(long_string('x'));
  Failing_Slot::constructions_left = 0;  // the new block cannot be built
  EXPECT_THROW(a.insert(x), std::bad_alloc);
  EXPECT_THROW(a.insert(std::move(x)), std::bad_alloc);
  Failing_Slot::constructions_left = -1;

  EXPECT_EQ(x.value, long_string('x'));
  ASSERT_EQ(a.size(), 4u);
  for (size_t i = 0; i < 4; ++i)
    EXPECT_EQ(a.read(i).value, long_string(static_cast<char>('a' + i)));

  EXPECT_EQ(a.insert(std::move(x)).value, long_string('x'));
  EXPECT_EQ(a.read(1).value, long_string('a'));
}


// The geometry helpers were noexcept, so the overflow_error documented by
// the geometry constructor called std::terminate.
static_assert(not noexcept(DynArray<int>::compute_sizes(size_t{})));

TEST(DynArrayGeometry, OversizedGeometryThrowsOverflowError)
{
  // 2^(40 + 20 + 10) entries do not fit in a size_t.
  EXPECT_THROW((DynArray<int>(40, 20, 10)), std::overflow_error);
  EXPECT_THROW((void) DynArray<int>::compute_sizes(numeric_limits<size_t>::max()),
               std::overflow_error);

  // 2^63 is the largest dimension that a geometry can hold.
  const auto [d, s, b] = DynArray<int>::compute_sizes(size_t(1) << 63);
  EXPECT_EQ(d + s + b, 63u);
}


/// Element that counts its default constructions; the next one fails
/// while `failing` is set.
struct Counted_Default
{
  static inline long defaults = 0;
  static inline bool failing = false;
  int value = 0;

  Counted_Default()
  {
    if (failing)
      throw std::bad_alloc();
    ++defaults;
  }
  explicit Counted_Default(int v) noexcept : value(v) {}
};

TEST(DynArrayIterator, CreatingIteratorsConstructsNoItem)
{
  // The iterator kept a default-constructed T for unwritten entries, and
  // its constructors were noexcept: a throwing default constructor called
  // std::terminate. The copy is now built only when an unwritten entry is
  // read.
  static_assert(std::is_nothrow_default_constructible_v<DynArray<Counted_Default>::Iterator>);
  DynArray<Counted_Default> a;
  a.append(Counted_Default(1));
  a.append(Counted_Default(2));

  const long before = Counted_Default::defaults;
  Counted_Default::failing = true;
  {
    auto it = a.get_it();
    EXPECT_TRUE(it.has_curr());
    EXPECT_EQ(it.get_curr().value, 1);
    DynArray<Counted_Default>::Iterator end;
    EXPECT_FALSE(end.has_curr());
    int sum = 0;
    for (const auto & item : a)
      sum += item.value;
    EXPECT_EQ(sum, 3);
  }
  Counted_Default::failing = false;
  EXPECT_EQ(Counted_Default::defaults, before);
}

TEST(DynArrayIterator, UnwrittenEntryOnConstantAndModifiableArrays)
{
  DynArray<int> a(2, 2, 2);  // blocks of four entries
  a.set_default_initial_value(7);
  a.touch(9) = 3;            // entries 0 to 7 are in blocks never allocated

  // On a constant array the iterator never allocates: an entry never
  // written is the default value, at an address that stays valid.
  const DynArray<int> & ca = a;
  auto cit = ca.get_it();
  const int & first = cit.get_curr();
  EXPECT_EQ(first, 7);
  cit.next();
  EXPECT_EQ(&cit.get_curr(), &first);
  EXPECT_EQ(a.test(0), nullptr);

  // On a modifiable array get_curr() hands out the entry itself, allocating
  // its block as a[i] does, so writing through it writes the array.
  auto it = a.get_it();
  int & entry = it.get_curr();
  EXPECT_EQ(&entry, a.test(0));
  entry = 100;
  EXPECT_EQ(a.read(0), 100);
  it.next();
  EXPECT_EQ(it.get_curr(), 7);  // same block, filled with the default value
  EXPECT_EQ(a.size(), 10u);
}


/// Array with blocks of four entries whose entries 0 to 7, in blocks never
/// allocated, read as the default value 7. Entry 9 holds 0.
DynArray<int> array_with_unwritten_blocks()
{
  DynArray<int> a(2, 2, 2);
  a.set_default_initial_value(7);
  a.touch(9) = 0;
  return a;
}

// The traversal hands out an entry never written as a short-lived copy of
// the default value. nth(), nth_ne() and find_ptr(), inherited from
// LocateFunctions, kept its address: they returned a dangling reference.

TEST(DynArrayLocate, NthOfAnUnwrittenEntryIsTheEntry)
{
  DynArray<int> a = array_with_unwritten_blocks();
  const DynArray<int> & ca = a;

  EXPECT_EQ(ca.nth(1), 7);        // a constant read allocates nothing
  EXPECT_EQ(ca.nth_ne(5), 7);
  EXPECT_EQ(a.test(1), nullptr);
  EXPECT_EQ(a.test(5), nullptr);
  EXPECT_THROW((void) ca.nth(10), std::out_of_range);

  int & x = a.nth(3);             // a modifiable access allocates, as a[i]
  EXPECT_EQ(&x, a.test(3));
  EXPECT_EQ(x, 7);
  x = 30;
  EXPECT_EQ(a.read(3), 30);

  int & y = a.nth_ne(6);
  EXPECT_EQ(&y, a.test(6));
  EXPECT_EQ(y, 7);
  EXPECT_THROW((void) a.nth(10), std::out_of_range);
  EXPECT_EQ(a.size(), 10u);
}

TEST(DynArrayLocate, FindPtrOfAnUnwrittenEntryPointsIntoTheArray)
{
  DynArray<int> a = array_with_unwritten_blocks();
  const DynArray<int> & ca = a;
  auto is_seven = [] (int i) { return i == 7; };

  const int * c = ca.find_ptr(is_seven);  // entry 0, never written
  ASSERT_NE(c, nullptr);
  EXPECT_EQ(*c, 7);
  EXPECT_EQ(a.test(0), nullptr);          // a constant search allocates nothing

  int * p = a.find_ptr(is_seven);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(p, a.test(0));                // the entry itself, now allocated
  *p = 1;
  EXPECT_EQ(a.read(0), 1);

  EXPECT_EQ(a.find_ptr([] (int i) { return i == 42; }), nullptr);
  EXPECT_EQ(ca.find_ptr([] (int i) { return i == 42; }), nullptr);
  EXPECT_EQ(*a.find_ptr([] (int i) { return i == 0; }), 0);  // entry 9
}

/// Whether `a.find_item(op)` compiles for an array `A` and a criterion `Op`.
template <class A, class Op>
constexpr bool can_find_item = requires (A & a, Op & op) { a.find_item(op); };

/// A criterion that only reads the entry.
constexpr auto is_seven_criterion = [] (const int & i) { return i == 7; };

TEST(DynArrayLocate, FindItemOfAnUnwrittenEntryCopiesTheDefaultValue)
{
  DynArray<int> a = array_with_unwritten_blocks();
  const auto [found, item] = a.find_item([] (int i) { return i == 7; });
  EXPECT_TRUE(found);
  EXPECT_EQ(item, 7);
  EXPECT_EQ(a.test(0), nullptr);  // find_item() returns a copy: no allocation

  // find_item() is a query: its criterion receives each entry as a
  // constant reference, so a criterion that modifies it does not compile.
  auto scribble = [] (int & i) { const bool match = i == 7; i = -1; return match; };
  static_assert(not can_find_item<DynArray<int>, decltype(scribble)>);
  static_assert(can_find_item<DynArray<int>, decltype(is_seven_criterion)>);

  const auto [missing, dflt] = std::as_const(a).find_item([] (int i) { return i == 42; });
  EXPECT_FALSE(missing);
  EXPECT_EQ(dflt, 0);
}

// G1: the traversal and the iterator handed out short-lived copies of the
// entries never written, and these functions kept their addresses. The
// constant ones now point to the default value, which lives as long as the
// array; the modifiable ones to the entries themselves, now allocated.
TEST(DynArrayLocate, AddressesOfUnwrittenEntriesStayValid)
{
  DynArray<int> a = array_with_unwritten_blocks();  // entries 0 to 7 never written
  const DynArray<int> & ca = a;

  // Entries 0 to 7 read as the default value; entry 8 shares the block of
  // entry 9, allocated and filled with the default value.
  const auto ptrs = ca.ptr_filter([] (int x) { return x == 7; });
  ASSERT_EQ(ptrs.size(), 9u);
  size_t i = 0;
  ptrs.for_each([&ca, &a, &i] (const int * p)
    {
      EXPECT_EQ(*p, 7);
      EXPECT_EQ(p, i < 8 ? &ca.read(0) : a.test(8));
      ++i;
    });

  const int * lo = Aleph::min_ptr(ca);
  const int * hi = Aleph::max_ptr(ca);
  ASSERT_NE(lo, nullptr);
  ASSERT_NE(hi, nullptr);
  EXPECT_EQ(*lo, 0);  // entry 9
  EXPECT_EQ(*hi, 7);
  const auto [mn, mx] = Aleph::minmax_ptr(ca);
  EXPECT_EQ(*mn, 0);
  EXPECT_EQ(*mx, 7);

  int sum = 0;
  Aleph::pointers_list(ca).for_each([&sum] (const int * p) { sum += *p; });
  EXPECT_EQ(sum, 9 * 7 + 0);
  EXPECT_EQ(a.test(0), nullptr);  // the constant reads allocated nothing

  // Modifiable pointers refer to the entries, whose blocks are allocated
  auto seven = [] (int x) { return x == 7; };
  int * p = Aleph::find_ptr(a, seven);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(p, a.test(0));
  const auto mutable_ptrs = Aleph::pointers_list(a);
  EXPECT_EQ(mutable_ptrs.get_first(), a.test(0));
  *mutable_ptrs.get_last() = 42;  // entry 9
  EXPECT_EQ(a.read(9), 42);
}

// F4: these members were noexcept although they copy, swap or
// default-construct a T, which may throw.
struct Throwing_Copy
{
  int value = 0;
  Throwing_Copy() = default;
  Throwing_Copy(const Throwing_Copy & o) : value(o.value) {}
  Throwing_Copy(Throwing_Copy && o) : value(o.value) {}
  Throwing_Copy & operator = (const Throwing_Copy & o) { value = o.value; return *this; }
  Throwing_Copy & operator = (Throwing_Copy && o) { value = o.value; return *this; }
};

TEST(DynArrayNoexcept, DependsOnT)
{
  static_assert(std::is_nothrow_move_constructible_v<DynArray<int>>);
  static_assert(std::is_nothrow_move_assignable_v<DynArray<int>>);
  static_assert(std::is_nothrow_swappable_v<DynArray<int>>);
  static_assert(noexcept(std::declval<DynArray<int> &>().set_default_initial_value(0)));

  static_assert(not std::is_nothrow_move_constructible_v<DynArray<Throwing_Copy>>);
  static_assert(not std::is_nothrow_move_assignable_v<DynArray<Throwing_Copy>>);
  static_assert(not noexcept(std::declval<DynArray<Throwing_Copy> &>().swap(
                               std::declval<DynArray<Throwing_Copy> &>())));
  static_assert(not noexcept(std::declval<DynArray<Throwing_Copy> &>().set_default_initial_value(
                               std::declval<const Throwing_Copy &>())));

  DynArray<Throwing_Copy> a, b;
  a.append(Throwing_Copy());
  a.swap(b);
  EXPECT_EQ(b.size(), 1u);
}

// cut() resets the entries that leave the last kept block, which assigns a
// T and may throw. A cut that fails must leave the array as it was: it used
// to release the blocks above first and keep the old dimension.
struct Assignment_Throws
{
  static inline int assignments_left = -1;  // negative: never throws

  int value = 0;

  Assignment_Throws() = default;
  Assignment_Throws(const int v) : value(v) {}
  Assignment_Throws(const Assignment_Throws &) = default;
  Assignment_Throws & operator = (const Assignment_Throws & o)
  {
    if (assignments_left == 0)
      throw std::runtime_error("assignment");
    if (assignments_left > 0)
      --assignments_left;
    value = o.value;
    return *this;
  }
};

TEST(DynArrayCut, a_cut_that_fails_releases_nothing_and_keeps_the_dimension)
{
  DynArray<Assignment_Throws> a(4, 4, 2);  // blocks of four entries
  for (int i = 0; i < 12; ++i)
    a.touch(i) = Assignment_Throws(i + 1);

  // cut(6) resets the entries 6 and 7 of the second block and releases the
  // third one; the second reset throws.
  Assignment_Throws::assignments_left = 1;
  EXPECT_THROW(a.cut(6), std::runtime_error);
  Assignment_Throws::assignments_left = -1;

  EXPECT_EQ(a.size(), 12u);
  for (size_t i = 0; i < 12; ++i)
    ASSERT_TRUE(a.exist(i)) << i;  // no block was released
  for (int i = 0; i < 6; ++i)
    EXPECT_EQ(a.access(i).value, i + 1);
  for (int i = 8; i < 12; ++i)
    EXPECT_EQ(a.access(i).value, i + 1);  // the third block is intact

  // The cut can be retried, and growing again shows unwritten entries.
  a.cut(6);
  EXPECT_EQ(a.size(), 6u);
  EXPECT_FALSE(a.exist(8));
  for (int i = 0; i < 6; ++i)
    EXPECT_EQ(a.access(i).value, i + 1);
  a.touch(11);
  EXPECT_EQ(a.size(), 12u);
  for (size_t i = 6; i < 12; ++i)
    EXPECT_EQ(a.read(i).value, 0) << i;

  // A cut inside one block has nothing to release.
  Assignment_Throws::assignments_left = 0;
  EXPECT_THROW(a.cut(10), std::runtime_error);
  Assignment_Throws::assignments_left = -1;
  EXPECT_EQ(a.size(), 12u);
  EXPECT_TRUE(a.exist(11));
}

// pop() and remove() take one entry out through the same code. The entry is
// reset only when its block stays, and a block is released only when nothing
// is reset, so a reset that throws leaves the dimension and the blocks as
// they were, whatever the position of the last entry in its block.
TEST(DynArrayCut, a_pop_or_a_remove_that_fails_keeps_the_dimension)
{
  const auto make = [] (const int n)
  {
    DynArray<Assignment_Throws> a(4, 4, 2);  // blocks of four entries
    for (int i = 0; i < n; ++i)
      a.touch(i) = Assignment_Throws(i + 1);
    return a;
  };

  for (int n = 5; n <= 12; ++n)
    {
      // The last entry is reset unless it is the first one of its block,
      // whose block is released instead.
      const bool resets = (n - 1) % 4 != 0;
      const auto size_after = static_cast<size_t>(resets ? n : n - 1);

      auto a = make(n);
      Assignment_Throws::assignments_left = 0;
      if (resets)
        EXPECT_THROW((void) a.pop(), std::runtime_error) << n;
      else
        EXPECT_EQ(a.pop().value, n);
      Assignment_Throws::assignments_left = -1;

      ASSERT_EQ(a.size(), size_after) << n;
      for (size_t i = 0; i < a.size(); ++i)
        {
          ASSERT_TRUE(a.exist(i)) << n << " " << i;
          EXPECT_EQ(a.access(i).value, static_cast<int>(i) + 1) << n;
        }

      // remove() swaps the entry with the last one, which assigns twice, and
      // then shrinks: the swap is done when the reset throws.
      auto b = make(n);
      Assignment_Throws::assignments_left = 2;
      if (resets)
        EXPECT_THROW(b.remove(b.access(0)), std::runtime_error) << n;
      else
        EXPECT_NO_THROW(b.remove(b.access(0))) << n;
      Assignment_Throws::assignments_left = -1;

      ASSERT_EQ(b.size(), size_after) << n;
      for (size_t i = 0; i < b.size(); ++i)
        ASSERT_TRUE(b.exist(i)) << n << " " << i;
      EXPECT_EQ(b.access(0).value, n);
      if (resets)
        EXPECT_EQ(b.access(b.size() - 1).value, 1) << n;  // pop() completes the removal
    }
}

} // namespace
