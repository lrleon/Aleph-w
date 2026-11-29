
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
 * @file dynskiplist_test.cc
 * @brief Tests for Dynskiplist
 */
#include <gtest/gtest.h>
#include <ah-random.H>
#include <string>
#include <vector>
#include <algorithm>
#include <tpl_array.H>
#include <tpl_dynSkipList.H>

#include <limits>
#include <stdexcept>

using namespace Aleph;

namespace {

class DynSkipListTest : public ::testing::Test
{
protected:
  DynSkipList<int> sl;
};

// A key that counts the keys alive, and whose copy throws when a budget
// of copies runs out
struct Counted_Key
{
  static inline int alive = 0;
  static inline int copies_left = -1; // -1: no copy throws
  int value = 0;

  Counted_Key(const int v = 0) : value(v) { ++alive; }

  Counted_Key(const Counted_Key & other) : value(other.value)
  {
    if (copies_left == 0)
      throw std::runtime_error("the copy of a key");
    if (copies_left > 0)
      --copies_left;
    ++alive;
  }

  Counted_Key & operator = (const Counted_Key &) = default;

  ~Counted_Key() { --alive; }

  bool operator < (const Counted_Key & other) const { return value < other.value; }

  bool operator == (const Counted_Key & other) const { return value == other.value; }
};

// ============================================================================
// Construction Tests
// ============================================================================

TEST_F(DynSkipListTest, DefaultConstruction)
{
  EXPECT_TRUE(sl.is_empty());
  EXPECT_EQ(sl.size(), 0);
}

// Whatever copy of a key throws, a copy of a list, or a list built from a
// range or from an initializer list, frees what it took, and the
// exception reaches the caller
TEST(DynSkipList, ConstructorsFreeWhatTheyTookWhenACopyOfAKeyThrows)
{
  DynSkipList<Counted_Key> source;
  for (int i = 1; i <= 5; ++i)
    source.insert(Counted_Key(i));
  const std::vector<Counted_Key> keys = {5, 3, 1, 4, 2};
  const int before = Counted_Key::alive;

  size_t failures = 0;
  for (int k = 0; k < 100; ++k)
    {
      bool thrown = false;
      Counted_Key::copies_left = k;
      try
        {
          const DynSkipList<Counted_Key> copy(source);
          EXPECT_EQ(copy.size(), source.size());
        }
      catch (const std::runtime_error &)
        {
          thrown = true;
        }
      Counted_Key::copies_left = -1;
      EXPECT_EQ(Counted_Key::alive, before) << "the copy, at the copy " << k;
      if (not thrown)
        break;
      ++failures;
    }
  EXPECT_GE(failures, 5u);

  for (int k = 0; k < 5; ++k)
    {
      Counted_Key::copies_left = k;
      EXPECT_THROW([&] { const DynSkipList<Counted_Key> l(keys.begin(), keys.end()); }(),
                   std::runtime_error);
      EXPECT_EQ(Counted_Key::alive, before) << "the range, at the copy " << k;

      Counted_Key::copies_left = k;
      EXPECT_THROW(([&] { const DynSkipList<Counted_Key> l = {5, 3, 1, 4, 2}; }()),
                   std::runtime_error);
      EXPECT_EQ(Counted_Key::alive, before) << "the initializer list, at the copy " << k;
    }
  Counted_Key::copies_left = -1;
}

TEST_F(DynSkipListTest, InitializerListConstruction)
{
  DynSkipList<int> sl2({5, 2, 8, 1, 9});
  
  EXPECT_EQ(sl2.size(), 5);
  EXPECT_TRUE(sl2.has(1));
  EXPECT_TRUE(sl2.has(2));
  EXPECT_TRUE(sl2.has(5));
  EXPECT_TRUE(sl2.has(8));
  EXPECT_TRUE(sl2.has(9));
}

TEST_F(DynSkipListTest, ConstructorWithSeed)
{
  DynSkipList<int> sl2(42, 0.5);
  sl2.insert(1);
  sl2.insert(2);
  EXPECT_EQ(sl2.size(), 2);
}

TEST_F(DynSkipListTest, SetSeed)
{
  sl.set_seed(123);
  EXPECT_EQ(sl.random_source(), Random_Source(Random_Source::Engine::Mersenne_Twister, 123));
}

TEST_F(DynSkipListTest, TheGeneratorDrawsTheLevels)
{
  // inserting draws from the generator, and the same seed draws the same
  sl.set_seed(5);
  DynSkipList<int> other(5UL);
  EXPECT_EQ(sl.random_source(), other.random_source());
  for (int i = 0; i < 50; ++i)
    {
      sl.insert(i);
      other.insert(i);
    }
  EXPECT_EQ(sl.random_source(), other.random_source());
  EXPECT_FALSE(sl.random_source()
               == Random_Source(Random_Source::Engine::Mersenne_Twister, 5));
}

TEST_F(DynSkipListTest, CopyConstruction)
{
  sl.insert(1);
  sl.insert(2);
  sl.insert(3);
  
  DynSkipList<int> sl2(sl);
  
  EXPECT_EQ(sl2.size(), 3);
  EXPECT_TRUE(sl2.has(1));
  EXPECT_TRUE(sl2.has(2));
  EXPECT_TRUE(sl2.has(3));
  
  // Modify original, copy should be independent
  sl.insert(4);
  EXPECT_FALSE(sl2.has(4));
}

TEST_F(DynSkipListTest, MoveConstruction)
{
  sl.insert(1);
  sl.insert(2);
  sl.insert(3);
  
  DynSkipList<int> sl2(std::move(sl));
  
  EXPECT_EQ(sl2.size(), 3);
  EXPECT_TRUE(sl2.has(1));
  EXPECT_TRUE(sl2.has(2));
  EXPECT_TRUE(sl2.has(3));
  
  // Original should be empty
  EXPECT_TRUE(sl.is_empty());
}

// An order with a state, which can be copied and moved but assigned only
// by a move, as a lambda with a capture
struct Order
{
  bool descending = false;

  Order() = default;
  explicit Order(const bool d) noexcept : descending(d) {}
  Order(const Order &) = default;
  Order(Order &&) = default;
  Order & operator = (const Order &) = delete;
  Order & operator = (Order &&) = default;

  bool operator () (const int a, const int b) const noexcept
  {
    return descending ? b < a : a < b;
  }
};

// The move constructs the comparison of the destination from that of the
// source, which keeps it: it needs no copy assignment of it
TEST(DynSkipList, MoveConstructsTheComparisonFromThatOfTheSource)
{
  DynSkipList<int, Order> src(1UL);
  src.get_compare() = Order(true);
  for (int i = 0; i < 5; ++i)
    src.insert(i);

  DynSkipList<int, Order> dst(std::move(src));
  EXPECT_TRUE(dst.get_compare().descending);
  EXPECT_TRUE(src.get_compare().descending);
  EXPECT_TRUE(src.is_empty());
  Array<int> keys;
  dst.for_each([&keys] (const int k) { keys.append(k); });
  ASSERT_EQ(keys.size(), 5u);
  for (size_t i = 0; i < keys.size(); ++i)
    EXPECT_EQ(keys(i), 4 - static_cast<int>(i));

  // the source goes on with its comparison
  src.insert(1);
  src.insert(2);
  EXPECT_EQ(src.get_first(), 2);

  DynSkipList<int, Order> other(2UL);
  other = std::move(dst);
  EXPECT_EQ(other.size(), 5u);
  EXPECT_EQ(other.get_first(), 4);
}

// A comparison that can only be moved
struct Move_Only_Less
{
  Move_Only_Less() = default;
  Move_Only_Less(const Move_Only_Less &) = delete;
  Move_Only_Less & operator = (const Move_Only_Less &) = delete;
  Move_Only_Less(Move_Only_Less &&) noexcept = default;
  Move_Only_Less & operator = (Move_Only_Less &&) noexcept = default;

  bool operator () (const int a, const int b) const noexcept { return a < b; }
};

// The move takes a comparison that cannot be copied: it moves it, and the
// source is left empty and usable, with the one moved from
TEST(DynSkipList, MoveTakesAComparisonThatCanOnlyBeMoved)
{
  DynSkipList<int, Move_Only_Less> src(1UL);
  for (const int i : {5, 1, 3})
    src.insert(i);

  DynSkipList<int, Move_Only_Less> dst(std::move(src));
  EXPECT_EQ(dst.size(), 3u);
  EXPECT_TRUE(src.is_empty());
  EXPECT_EQ(dst.get_first(), 1);
  EXPECT_NE(dst.search(3), nullptr);

  src.insert(2);
  EXPECT_EQ(src.size(), 1u);
  EXPECT_EQ(src.get_first(), 2);

  DynSkipList<int, Move_Only_Less> other(2UL);
  other = std::move(dst);
  EXPECT_EQ(other.size(), 3u);
}

// ============================================================================
// Insert Tests
// ============================================================================

TEST_F(DynSkipListTest, InsertSingle)
{
  int * result = sl.insert(42);
  
  ASSERT_NE(result, nullptr);
  EXPECT_EQ(*result, 42);
  EXPECT_EQ(sl.size(), 1);
  EXPECT_TRUE(sl.has(42));
}

TEST_F(DynSkipListTest, InsertDuplicate)
{
  sl.insert(42);
  int * result = sl.insert(42);
  
  EXPECT_EQ(result, nullptr);  // Duplicate not inserted
  EXPECT_EQ(sl.size(), 1);
}

TEST_F(DynSkipListTest, InsertMultiple)
{
  for (int i = 1; i <= 10; ++i)
    sl.insert(i);
  
  EXPECT_EQ(sl.size(), 10);
  
  for (int i = 1; i <= 10; ++i)
    EXPECT_TRUE(sl.has(i));
}

TEST_F(DynSkipListTest, InsertDescending)
{
  for (int i = 10; i >= 1; --i)
    sl.insert(i);
  
  EXPECT_EQ(sl.size(), 10);
  EXPECT_EQ(sl.min(), 1);
  EXPECT_EQ(sl.max(), 10);
}

TEST_F(DynSkipListTest, InsertRvalue)
{
  std::string str = "hello";
  DynSkipList<std::string> sl_str;
  
  sl_str.insert(std::move(str));
  
  EXPECT_EQ(sl_str.size(), 1);
  EXPECT_TRUE(sl_str.has("hello"));
}

// ============================================================================
// Search Tests
// ============================================================================

TEST_F(DynSkipListTest, SearchEmpty)
{
  EXPECT_EQ(sl.search(42), nullptr);
}

TEST_F(DynSkipListTest, SearchExisting)
{
  sl.insert(42);
  
  int * result = sl.search(42);
  ASSERT_NE(result, nullptr);
  EXPECT_EQ(*result, 42);
}

TEST_F(DynSkipListTest, SearchNonExisting)
{
  sl.insert(42);
  
  EXPECT_EQ(sl.search(41), nullptr);
  EXPECT_EQ(sl.search(43), nullptr);
}

TEST_F(DynSkipListTest, HasContainsExist)
{
  sl.insert(42);
  
  EXPECT_TRUE(sl.has(42));
  EXPECT_TRUE(sl.contains(42));
  EXPECT_TRUE(sl.exist(42));
  
  EXPECT_FALSE(sl.has(43));
  EXPECT_FALSE(sl.contains(43));
  EXPECT_FALSE(sl.exist(43));
}

TEST_F(DynSkipListTest, Find)
{
  sl.insert(42);
  
  EXPECT_EQ(sl.find(42), 42);
  
  EXPECT_THROW((void)sl.find(43), std::domain_error);
}

TEST_F(DynSkipListTest, AppendOfARepeatedKeyReturnsTheKeyInTheSet)
{
  // append(Key &&) used to throw for a key already in the set, while
  // append(const Key &) returned it: `s.append(1); s.append(1);` threw.
  const int & first = sl.append(1);
  EXPECT_EQ(&sl.append(1), &first);  // repeated, as an rvalue

  const int one = 1;
  EXPECT_EQ(&sl.append(one), &first);  // repeated, as an lvalue

  EXPECT_EQ(sl.size(), 1u);
  EXPECT_EQ(sl.append(2), 2);
  EXPECT_EQ(sl.size(), 2u);
}

TEST_F(DynSkipListTest, FindOnConstantList)
{
  // The constant find() used to store the const Key * of search() in a
  // Key *, which did not compile.
  sl.insert(42);
  const auto & csl = sl;

  EXPECT_EQ(csl.find(42), 42);
  EXPECT_THROW((void) csl.find(43), std::domain_error);
}

// ============================================================================
// Remove Tests
// ============================================================================

TEST_F(DynSkipListTest, RemoveExisting)
{
  sl.insert(1);
  sl.insert(2);
  sl.insert(3);
  
  size_t removed = sl.remove(2);
  
  EXPECT_EQ(removed, 1);  // 1 element was removed
  EXPECT_EQ(sl.size(), 2);
  EXPECT_FALSE(sl.has(2));
  EXPECT_TRUE(sl.has(1));
  EXPECT_TRUE(sl.has(3));
}

TEST_F(DynSkipListTest, RemoveNonExisting)
{
  sl.insert(1);
  sl.insert(2);
  
  size_t removed = sl.remove(99);
  
  EXPECT_EQ(removed, 0);  // Nothing was removed
  EXPECT_EQ(sl.size(), 2);
}

TEST_F(DynSkipListTest, RemoveFirst)
{
  sl.insert(1);
  sl.insert(2);
  sl.insert(3);
  
  sl.remove(1);
  
  EXPECT_EQ(sl.min(), 2);
}

TEST_F(DynSkipListTest, RemoveLast)
{
  sl.insert(1);
  sl.insert(2);
  sl.insert(3);
  
  sl.remove(3);
  
  EXPECT_EQ(sl.max(), 2);
}

TEST_F(DynSkipListTest, RemoveAll)
{
  for (int i = 1; i <= 5; ++i)
    sl.insert(i);
  
  for (int i = 1; i <= 5; ++i)
    sl.remove(i);
  
  EXPECT_TRUE(sl.is_empty());
}

TEST_F(DynSkipListTest, Del)
{
  sl.insert(42);
  
  int deleted = sl.del(42);
  
  EXPECT_EQ(deleted, 42);
  EXPECT_FALSE(sl.has(42));
  
  EXPECT_THROW(sl.del(42), std::domain_error);
}

// ============================================================================
// Min/Max Tests
// ============================================================================

TEST_F(DynSkipListTest, MinMax)
{
  sl.insert(5);
  sl.insert(2);
  sl.insert(8);
  sl.insert(1);
  sl.insert(9);
  
  EXPECT_EQ(sl.min(), 1);
  EXPECT_EQ(sl.get_first(), 1);
  EXPECT_EQ(sl.max(), 9);
  EXPECT_EQ(sl.get_last(), 9);
}

TEST_F(DynSkipListTest, MinMaxEmpty)
{
  EXPECT_THROW((void)sl.min(), std::domain_error);
  EXPECT_THROW((void)sl.max(), std::domain_error);
}

// ============================================================================
// Iterator Tests
// ============================================================================

TEST_F(DynSkipListTest, IteratorEmpty)
{
  DynSkipList<int>::Iterator it(sl);
  EXPECT_FALSE(it.has_curr());
}

TEST_F(DynSkipListTest, IteratorTraverse)
{
  for (int i = 1; i <= 5; ++i)
    sl.insert(i);
  
  int expected = 1;
  for (DynSkipList<int>::Iterator it(sl); it.has_curr(); it.next())
    {
      EXPECT_EQ(it.get_curr(), expected);
      ++expected;
    }
  EXPECT_EQ(expected, 6);
}

TEST_F(DynSkipListTest, IteratorRangeBased)
{
  sl.insert(3);
  sl.insert(1);
  sl.insert(2);
  
  std::vector<int> result;
  for (const auto & key : sl)
    result.push_back(key);
  
  EXPECT_EQ(result.size(), 3);
  EXPECT_EQ(result[0], 1);
  EXPECT_EQ(result[1], 2);
  EXPECT_EQ(result[2], 3);
}

TEST_F(DynSkipListTest, IteratorOperators)
{
  sl.insert(1);
  sl.insert(2);
  sl.insert(3);
  
  auto it = sl.begin();
  EXPECT_EQ(*it, 1);
  
  ++it;
  EXPECT_EQ(*it, 2);
  
  it++;
  EXPECT_EQ(*it, 3);
  
  ++it;
  EXPECT_EQ(it, sl.end());
}

// ============================================================================
// Assignment Tests
// ============================================================================

TEST_F(DynSkipListTest, CopyAssignment)
{
  sl.insert(1);
  sl.insert(2);
  
  DynSkipList<int> sl2;
  sl2.insert(99);
  
  sl2 = sl;
  
  EXPECT_EQ(sl2.size(), 2);
  EXPECT_TRUE(sl2.has(1));
  EXPECT_TRUE(sl2.has(2));
  EXPECT_FALSE(sl2.has(99));
}

TEST_F(DynSkipListTest, MoveAssignment)
{
  sl.insert(1);
  sl.insert(2);
  
  DynSkipList<int> sl2;
  sl2.insert(99);
  
  sl2 = std::move(sl);
  
  EXPECT_EQ(sl2.size(), 2);
  EXPECT_TRUE(sl2.has(1));
  EXPECT_TRUE(sl.is_empty());
}

TEST_F(DynSkipListTest, SelfAssignment)
{
  sl.insert(1);
  sl.insert(2);
  
  sl = sl;
  
  EXPECT_EQ(sl.size(), 2);
}

// ============================================================================
// Empty/Swap Tests
// ============================================================================

TEST_F(DynSkipListTest, Empty)
{
  sl.insert(1);
  sl.insert(2);
  sl.insert(3);
  
  sl.empty();
  
  EXPECT_TRUE(sl.is_empty());
  EXPECT_EQ(sl.size(), 0);
}

TEST_F(DynSkipListTest, Swap)
{
  sl.insert(1);
  sl.insert(2);
  
  DynSkipList<int> sl2;
  sl2.insert(10);
  sl2.insert(20);
  sl2.insert(30);
  
  sl.swap(sl2);
  
  EXPECT_EQ(sl.size(), 3);
  EXPECT_TRUE(sl.has(10));
  
  EXPECT_EQ(sl2.size(), 2);
  EXPECT_TRUE(sl2.has(1));
}

// ============================================================================
// Functional Tests
// ============================================================================

TEST_F(DynSkipListTest, ForEach)
{
  sl.insert(1);
  sl.insert(2);
  sl.insert(3);
  
  int sum = 0;
  sl.for_each([&sum](int x) { sum += x; });
  
  EXPECT_EQ(sum, 6);
}

TEST_F(DynSkipListTest, All)
{
  sl.insert(2);
  sl.insert(4);
  sl.insert(6);
  
  EXPECT_TRUE(sl.all([](int x) { return x % 2 == 0; }));
  
  sl.insert(3);
  EXPECT_FALSE(sl.all([](int x) { return x % 2 == 0; }));
}

TEST_F(DynSkipListTest, Exists)
{
  sl.insert(1);
  sl.insert(2);
  sl.insert(3);
  
  EXPECT_TRUE(sl.exists([](int x) { return x > 2; }));
  EXPECT_FALSE(sl.exists([](int x) { return x > 10; }));
}

TEST_F(DynSkipListTest, Traverse)
{
  sl.insert(1);
  sl.insert(2);
  sl.insert(3);
  sl.insert(4);
  sl.insert(5);
  
  // Traverse until we find 3
  int count = 0;
  bool completed = sl.traverse([&count](int x) {
    ++count;
    return x != 3;  // Stop when we find 3
  });
  
  EXPECT_FALSE(completed);
  EXPECT_EQ(count, 3);
}

// ============================================================================
// Large Scale Tests
// ============================================================================

TEST_F(DynSkipListTest, LargeScale)
{
  const int N = 1000;
  
  for (int i = 0; i < N; ++i)
    sl.insert(i);
  
  EXPECT_EQ(sl.size(), N);
  
  for (int i = 0; i < N; ++i)
    EXPECT_TRUE(sl.has(i));
  
  for (int i = 0; i < N; i += 2)
    sl.remove(i);
  
  EXPECT_EQ(sl.size(), N / 2);
  
  for (int i = 0; i < N; ++i)
    {
      if (i % 2 == 0)
        EXPECT_FALSE(sl.has(i));
      else
        EXPECT_TRUE(sl.has(i));
    }
}

// ============================================================================
// String Key Tests
// ============================================================================

TEST(DynSkipListStringTest, StringKeys)
{
  DynSkipList<std::string> sl;
  
  sl.insert("banana");
  sl.insert("apple");
  sl.insert("cherry");
  
  EXPECT_EQ(sl.size(), 3);
  EXPECT_EQ(sl.min(), "apple");
  EXPECT_EQ(sl.max(), "cherry");
  
  EXPECT_TRUE(sl.has("banana"));
  EXPECT_FALSE(sl.has("date"));
}

// ============================================================================
// SearchOrInsert Tests
// ============================================================================

TEST_F(DynSkipListTest, SearchOrInsertNew)
{
  int * result = sl.search_or_insert(42);
  
  ASSERT_NE(result, nullptr);
  EXPECT_EQ(*result, 42);
  EXPECT_EQ(sl.size(), 1);
}

TEST_F(DynSkipListTest, SearchOrInsertExisting)
{
  sl.insert(42);
  
  int * result = sl.search_or_insert(42);
  
  ASSERT_NE(result, nullptr);
  EXPECT_EQ(*result, 42);
  EXPECT_EQ(sl.size(), 1);  // No new insertion
}

} // anonymous namespace

// The probability was not validated: with p >= 1 every node got the
// maximum level and with p <= 0 level 1, both degrading to linear time.
TEST(DynSkipListProbability, MustBeBetweenZeroAndOne)
{
  EXPECT_THROW(DynSkipList<int>(1, 0.0), std::domain_error);
  EXPECT_THROW(DynSkipList<int>(1, 1.0), std::domain_error);
  EXPECT_THROW(DynSkipList<int>(1, -0.5), std::domain_error);
  EXPECT_THROW(DynSkipList<int>(1, 7.0), std::domain_error);
  EXPECT_THROW(DynSkipList<int>(1, std::numeric_limits<double>::quiet_NaN()), std::domain_error);

  // and so does the constructor without a seed, which checks it by itself
  EXPECT_THROW(DynSkipList<int>(0.0), std::domain_error);
  EXPECT_THROW(DynSkipList<int>(1.0), std::domain_error);
  EXPECT_THROW(DynSkipList<int>(-0.5), std::domain_error);
  EXPECT_THROW(DynSkipList<int>(7.0), std::domain_error);
  // through a variable: with the call as its argument, the statement
  // would declare a function
  const double not_a_number = std::numeric_limits<double>::quiet_NaN();
  EXPECT_THROW((void) DynSkipList<int>(not_a_number), std::domain_error);
  EXPECT_NO_THROW(DynSkipList<int>(0.25));
  EXPECT_EQ(DynSkipList<int>(0.25).random_source().engine(), Random_Source::Engine::SplitMix64);
  EXPECT_THROW(DynSkipList<int>(1.5), std::domain_error);
  EXPECT_NO_THROW(DynSkipList<int>(1, 0.25));
  EXPECT_NO_THROW(DynSkipList<int>(0.75));
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
