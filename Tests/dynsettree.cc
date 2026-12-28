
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
 * @file dynsettree.cc
 * @brief Tests for Dynsettree
 */

#include <algorithm>
#include <bit>
#include <random>
#include <set>
#include <stdexcept>
#include <type_traits>
#include <vector>
#include <string>
#include <gtest/gtest.h>

#include <ah-comb.H>
#include <tpl_dynSetTree.H>

using namespace std;
using namespace Aleph;

// ============================================================================
// Typed Tests - Run same tests against ALL tree types
// ============================================================================

template <typename T>
class DynSetTreeTypedTest : public ::testing::Test
{
protected:
  T set;
};

using AllTreeTypes = ::testing::Types<
  DynSetBinTree<int>,
  DynSetAvlTree<int>,
  DynSetSplayTree<int>,
  DynSetRandTree<int>,
  DynSetTreap<int>,
  DynSetTreapRk<int>,
  DynSetRbTree<int>,
  DynSetSplayRkTree<int>
>;

TYPED_TEST_SUITE(DynSetTreeTypedTest, AllTreeTypes);

TYPED_TEST(DynSetTreeTypedTest, EmptySetProperties)
{
  EXPECT_TRUE(this->set.is_empty());
  EXPECT_EQ(this->set.size(), 0u);
  EXPECT_THROW(this->set.min(), domain_error);
  EXPECT_THROW(this->set.max(), domain_error);
  EXPECT_THROW(this->set.get_root(), domain_error);
  EXPECT_FALSE(this->set.contains(42));
  EXPECT_EQ(this->set.search(42), nullptr);
}

TYPED_TEST(DynSetTreeTypedTest, InsertAndSearch)
{
  for (int i : {5, 3, 7, 1, 9, 2, 8})
    {
      auto * p = this->set.insert(i);
      ASSERT_NE(p, nullptr);
      EXPECT_EQ(*p, i);
    }

  EXPECT_EQ(this->set.size(), 7u);
  EXPECT_EQ(this->set.min(), 1);
  EXPECT_EQ(this->set.max(), 9);

  for (int i : {1, 2, 3, 5, 7, 8, 9})
    EXPECT_TRUE(this->set.contains(i));

  EXPECT_FALSE(this->set.contains(4));
  EXPECT_FALSE(this->set.contains(6));
}

TYPED_TEST(DynSetTreeTypedTest, InsertRejectsDuplicates)
{
  auto * p1 = this->set.insert(42);
  ASSERT_NE(p1, nullptr);
  EXPECT_EQ(this->set.size(), 1u);

  auto * p2 = this->set.insert(42);
  EXPECT_EQ(p2, nullptr);
  EXPECT_EQ(this->set.size(), 1u);
}

TYPED_TEST(DynSetTreeTypedTest, RemoveOperations)
{
  for (int i : {5, 3, 7, 1, 9})
    this->set.insert(i);

  EXPECT_EQ(this->set.size(), 5u);

  this->set.remove(3);
  EXPECT_EQ(this->set.size(), 4u);
  EXPECT_FALSE(this->set.contains(3));
  EXPECT_TRUE(this->set.contains(5));
}

TYPED_TEST(DynSetTreeTypedTest, SearchOrInsert)
{
  auto * p1 = this->set.search_or_insert(42);
  ASSERT_NE(p1, nullptr);
  EXPECT_EQ(*p1, 42);
  EXPECT_EQ(this->set.size(), 1u);

  auto * p2 = this->set.search_or_insert(42);
  EXPECT_EQ(p1, p2);
  EXPECT_EQ(this->set.size(), 1u);
}

TYPED_TEST(DynSetTreeTypedTest, ContainsOrInsert)
{
  auto [p1, found1] = this->set.contains_or_insert(42);
  ASSERT_NE(p1, nullptr);
  EXPECT_FALSE(found1);
  EXPECT_EQ(this->set.size(), 1u);

  auto [p2, found2] = this->set.contains_or_insert(42);
  EXPECT_TRUE(found2);
  EXPECT_EQ(this->set.size(), 1u);
}

TYPED_TEST(DynSetTreeTypedTest, FindAndDel)
{
  this->set.insert(42);

  const auto & key = this->set.find(42);
  EXPECT_EQ(key, 42);

  EXPECT_THROW(this->set.find(99), domain_error);

  int removed = this->set.del(42);
  EXPECT_EQ(removed, 42);
  EXPECT_TRUE(this->set.is_empty());

  EXPECT_THROW(this->set.del(42), domain_error);
}

TYPED_TEST(DynSetTreeTypedTest, CopyConstructor)
{
  for (int i : {1, 2, 3, 4, 5})
    this->set.insert(i);

  TypeParam copy(this->set);

  EXPECT_EQ(copy.size(), 5u);
  for (int i : {1, 2, 3, 4, 5})
    EXPECT_TRUE(copy.contains(i));

  // Verify independence
  this->set.remove(3);
  EXPECT_FALSE(this->set.contains(3));
  EXPECT_TRUE(copy.contains(3));
}

TYPED_TEST(DynSetTreeTypedTest, MoveConstructor)
{
  for (int i : {1, 2, 3, 4, 5})
    this->set.insert(i);

  TypeParam moved(std::move(this->set));

  EXPECT_EQ(moved.size(), 5u);
  for (int i : {1, 2, 3, 4, 5})
    EXPECT_TRUE(moved.contains(i));

  EXPECT_TRUE(this->set.is_empty());
}

TYPED_TEST(DynSetTreeTypedTest, Swap)
{
  TypeParam set2;

  for (int i : {1, 2, 3})
    this->set.insert(i);
  for (int i : {10, 20})
    set2.insert(i);

  this->set.swap(set2);

  EXPECT_EQ(this->set.size(), 2u);
  EXPECT_TRUE(this->set.contains(10));
  EXPECT_EQ(set2.size(), 3u);
  EXPECT_TRUE(set2.contains(1));
}

TYPED_TEST(DynSetTreeTypedTest, EmptyMethod)
{
  for (int i = 0; i < 50; ++i)
    this->set.insert(i);

  EXPECT_EQ(this->set.size(), 50u);

  this->set.empty();

  EXPECT_TRUE(this->set.is_empty());
  EXPECT_EQ(this->set.size(), 0u);
}

TYPED_TEST(DynSetTreeTypedTest, IteratorInOrder)
{
  for (int i : {5, 3, 7, 1, 9})
    this->set.insert(i);

  vector<int> keys;
  for (typename TypeParam::Iterator it(this->set); it.has_curr(); it.next_ne())
    keys.push_back(it.get_curr());

  vector<int> expected = {1, 3, 5, 7, 9};
  EXPECT_EQ(keys, expected);
}

TYPED_TEST(DynSetTreeTypedTest, ForEachInorder)
{
  for (int i : {5, 3, 7, 1, 9})
    this->set.insert(i);

  vector<int> keys;
  this->set.for_each_inorder([&keys](const int & k) { keys.push_back(k); });

  vector<int> expected = {1, 3, 5, 7, 9};
  EXPECT_EQ(keys, expected);
}

TYPED_TEST(DynSetTreeTypedTest, Traverse)
{
  for (int i : {1, 2, 3, 4, 5})
    this->set.insert(i);

  int sum = 0;
  bool completed = this->set.traverse([&sum](const int & k) {
    sum += k;
    return true;
  });

  EXPECT_TRUE(completed);
  EXPECT_EQ(sum, 15);
}

TYPED_TEST(DynSetTreeTypedTest, Verify)
{
  for (int i : {5, 3, 7, 1, 9, 2, 8, 4, 6})
    this->set.insert(i);

  EXPECT_TRUE(this->set.verify());
}

TYPED_TEST(DynSetTreeTypedTest, StressTest)
{
  // Insert 500 elements
  for (int i = 0; i < 500; ++i)
    this->set.insert(i);

  EXPECT_EQ(this->set.size(), 500u);
  EXPECT_EQ(this->set.min(), 0);
  EXPECT_EQ(this->set.max(), 499);

  // Remove half
  for (int i = 0; i < 500; i += 2)
    this->set.remove(i);

  EXPECT_EQ(this->set.size(), 250u);

  // Verify correct ones remain
  for (int i = 1; i < 500; i += 2)
    EXPECT_TRUE(this->set.contains(i));
}

// ============================================================================
// Basic Operations Tests (applicable to all tree types)
// ============================================================================

#if 0

TEST(DynSetTree, EmptySetProperties)
{
  DynSetAvlTree<int> set;

  EXPECT_TRUE(set.is_empty());
  EXPECT_EQ(set.size(), 0u);
  EXPECT_THROW(set.min(), domain_error);
  EXPECT_THROW(set.max(), domain_error);
  EXPECT_THROW(set.get_root(), domain_error);
  EXPECT_THROW(set.get_item(), domain_error);
  EXPECT_FALSE(set.contains(42));
  EXPECT_EQ(set.search(42), nullptr);
}

TEST(DynSetTree, InsertSingleElement)
{
  DynSetAvlTree<int> set;

  auto * p = set.insert(42);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 42);
  EXPECT_FALSE(set.is_empty());
  EXPECT_EQ(set.size(), 1u);
  EXPECT_TRUE(set.contains(42));
  EXPECT_EQ(set.min(), 42);
  EXPECT_EQ(set.max(), 42);
  EXPECT_EQ(set.get_root(), 42);
}

TEST(DynSetTree, InsertMultipleElements)
{
  DynSetAvlTree<int> set;

  for (int i : {5, 3, 7, 1, 9, 2, 8})
    {
      auto * p = set.insert(i);
      ASSERT_NE(p, nullptr);
      EXPECT_EQ(*p, i);
    }

  EXPECT_EQ(set.size(), 7u);
  EXPECT_EQ(set.min(), 1);
  EXPECT_EQ(set.max(), 9);

  for (int i : {1, 2, 3, 5, 7, 8, 9})
    EXPECT_TRUE(set.contains(i));

  EXPECT_FALSE(set.contains(4));
  EXPECT_FALSE(set.contains(6));
}

TEST(DynSetTree, InsertRejectsDuplicates)
{
  DynSetAvlTree<int> set;

  auto * p1 = set.insert(42);
  ASSERT_NE(p1, nullptr);
  EXPECT_EQ(*p1, 42);
  EXPECT_EQ(set.size(), 1u);

  auto * p2 = set.insert(42);
  EXPECT_EQ(p2, nullptr);  // Duplicate rejected
  EXPECT_EQ(set.size(), 1u);  // Size unchanged
}

TEST(DynSetTree, InsertDupAllowsDuplicates)
{
  DynSetRbTree<int> set;

  auto * p1 = set.insert_dup(42);
  ASSERT_NE(p1, nullptr);
  EXPECT_EQ(*p1, 42);

  auto * p2 = set.insert_dup(42);
  ASSERT_NE(p2, nullptr);
  EXPECT_EQ(*p2, 42);

  EXPECT_EQ(set.size(), 2u);
}

TEST(DynSetTree, SearchFindsExistingKey)
{
  DynSetAvlTree<int> set;

  set.insert(10);
  set.insert(20);
  set.insert(30);

  auto * p = set.search(20);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 20);
}

TEST(DynSetTree, SearchReturnsNullForMissingKey)
{
  DynSetAvlTree<int> set;

  set.insert(10);
  set.insert(30);

  EXPECT_EQ(set.search(20), nullptr);
}

TEST(DynSetTree, SearchOrInsertBehavior)
{
  DynSetAvlTree<int> set;

  // First call: inserts
  auto * p1 = set.search_or_insert(42);
  ASSERT_NE(p1, nullptr);
  EXPECT_EQ(*p1, 42);
  EXPECT_EQ(set.size(), 1u);

  // Second call: returns existing
  auto * p2 = set.search_or_insert(42);
  ASSERT_NE(p2, nullptr);
  EXPECT_EQ(*p2, 42);
  EXPECT_EQ(set.size(), 1u);  // Size unchanged
  EXPECT_EQ(p1, p2);  // Same pointer
}

TEST(DynSetTree, ContainsOrInsertBehavior)
{
  DynSetAvlTree<int> set;

  // First call: inserts, returns false
  auto [p1, found1] = set.contains_or_insert(42);
  ASSERT_NE(p1, nullptr);
  EXPECT_EQ(*p1, 42);
  EXPECT_FALSE(found1);
  EXPECT_EQ(set.size(), 1u);

  // Second call: finds, returns true
  auto [p2, found2] = set.contains_or_insert(42);
  ASSERT_NE(p2, nullptr);
  EXPECT_EQ(*p2, 42);
  EXPECT_TRUE(found2);
  EXPECT_EQ(set.size(), 1u);
}

TEST(DynSetTree, FindReturnsReference)
{
  DynSetAvlTree<int> set;

  set.insert(42);

  const auto & key = set.find(42);
  EXPECT_EQ(key, 42);
}

TEST(DynSetTree, FindThrowsIfNotFound)
{
  DynSetAvlTree<int> set;

  set.insert(10);

  EXPECT_THROW(set.find(42), domain_error);
}

// ============================================================================
// Remove Tests
// ============================================================================

TEST(DynSetTree, RemoveExistingKey)
{
  DynSetAvlTree<int> set;

  set.insert(10);
  set.insert(20);
  set.insert(30);

  size_t new_size = set.remove(20);
  EXPECT_EQ(new_size, 2u);
  EXPECT_EQ(set.size(), 2u);
  EXPECT_FALSE(set.contains(20));
  EXPECT_TRUE(set.contains(10));
  EXPECT_TRUE(set.contains(30));
}

TEST(DynSetTree, RemoveReturnsCurrentSizeIfNotFound)
{
  DynSetAvlTree<int> set;

  set.insert(10);
  set.insert(30);

  size_t new_size = set.remove(20);
  EXPECT_EQ(new_size, 2u);
  EXPECT_EQ(set.size(), 2u);
}

TEST(DynSetTree, RemoveFromEmptySet)
{
  DynSetAvlTree<int> set;

  size_t new_size = set.remove(42);
  EXPECT_EQ(new_size, 0u);
  EXPECT_TRUE(set.is_empty());
}

TEST(DynSetTree, DelReturnsRemovedKey)
{
  DynSetAvlTree<int> set;

  set.insert(42);

  int removed = set.del(42);
  EXPECT_EQ(removed, 42);
  EXPECT_FALSE(set.contains(42));
  EXPECT_EQ(set.size(), 0u);
}

TEST(DynSetTree, DelThrowsIfNotFound)
{
  DynSetAvlTree<int> set;

  set.insert(10);

  EXPECT_THROW(set.del(42), domain_error);
}

TEST(DynSetTree, RemoveAllElements)
{
  DynSetAvlTree<int> set;

  for (int i = 0; i < 10; ++i)
    set.insert(i);

  EXPECT_EQ(set.size(), 10u);

  for (int i = 0; i < 10; ++i)
    set.remove(i);

  EXPECT_TRUE(set.is_empty());
  EXPECT_EQ(set.size(), 0u);
}

TEST(DynSetTree, EmptyMethod)
{
  DynSetAvlTree<int> set;

  for (int i = 0; i < 100; ++i)
    set.insert(i);

  EXPECT_EQ(set.size(), 100u);

  set.empty();

  EXPECT_TRUE(set.is_empty());
  EXPECT_EQ(set.size(), 0u);
}

// ============================================================================
// Copy/Move Semantics Tests
// ============================================================================

TEST(DynSetTree, CopyConstructor)
{
  DynSetAvlTree<int> set1;

  for (int i : {1, 2, 3, 4, 5})
    set1.insert(i);

  DynSetAvlTree<int> set2(set1);

  EXPECT_EQ(set2.size(), 5u);
  for (int i : {1, 2, 3, 4, 5})
    EXPECT_TRUE(set2.contains(i));

  // Verify independence
  set1.remove(3);
  EXPECT_FALSE(set1.contains(3));
  EXPECT_TRUE(set2.contains(3));
}

TEST(DynSetTree, CopyAssignment)
{
  DynSetAvlTree<int> set1, set2;

  for (int i : {1, 2, 3})
    set1.insert(i);

  for (int i : {10, 20})
    set2.insert(i);

  set2 = set1;

  EXPECT_EQ(set2.size(), 3u);
  for (int i : {1, 2, 3})
    EXPECT_TRUE(set2.contains(i));
  EXPECT_FALSE(set2.contains(10));
  EXPECT_FALSE(set2.contains(20));
}

TEST(DynSetTree, SelfAssignment)
{
  DynSetAvlTree<int> set;

  for (int i : {1, 2, 3})
    set.insert(i);

  set = set;

  EXPECT_EQ(set.size(), 3u);
  for (int i : {1, 2, 3})
    EXPECT_TRUE(set.contains(i));
}

TEST(DynSetTree, MoveConstructor)
{
  DynSetAvlTree<int> set1;

  for (int i : {1, 2, 3, 4, 5})
    set1.insert(i);

  DynSetAvlTree<int> set2(std::move(set1));

  EXPECT_EQ(set2.size(), 5u);
  for (int i : {1, 2, 3, 4, 5})
    EXPECT_TRUE(set2.contains(i));

  EXPECT_TRUE(set1.is_empty());
}

TEST(DynSetTree, MoveAssignment)
{
  DynSetAvlTree<int> set1, set2;

  for (int i : {1, 2, 3})
    set1.insert(i);

  for (int i : {10, 20})
    set2.insert(i);

  set2 = std::move(set1);

  EXPECT_EQ(set2.size(), 3u);
  for (int i : {1, 2, 3})
    EXPECT_TRUE(set2.contains(i));

  EXPECT_TRUE(set1.is_empty());
}

TEST(DynSetTree, Swap)
{
  DynSetAvlTree<int> set1, set2;

  for (int i : {1, 2, 3})
    set1.insert(i);

  for (int i : {10, 20})
    set2.insert(i);

  set1.swap(set2);

  EXPECT_EQ(set1.size(), 2u);
  EXPECT_TRUE(set1.contains(10));
  EXPECT_TRUE(set1.contains(20));

  EXPECT_EQ(set2.size(), 3u);
  EXPECT_TRUE(set2.contains(1));
  EXPECT_TRUE(set2.contains(2));
  EXPECT_TRUE(set2.contains(3));
}

// ============================================================================
// Iterator Tests
// ============================================================================

TEST(DynSetTree, IteratorEmptySet)
{
  DynSetAvlTree<int> set;

  DynSetAvlTree<int>::Iterator it(set);
  EXPECT_FALSE(it.has_curr());
}

TEST(DynSetTree, IteratorTraversesInOrder)
{
  DynSetAvlTree<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  vector<int> keys;
  for (DynSetAvlTree<int>::Iterator it(set); it.has_curr(); it.next_ne())
    keys.push_back(it.get_curr());

  vector<int> expected = {1, 3, 5, 7, 9};
  EXPECT_EQ(keys, expected);
}

TEST(DynSetTree, IteratorReset)
{
  DynSetAvlTree<int> set;

  for (int i : {1, 2, 3})
    set.insert(i);

  DynSetAvlTree<int>::Iterator it(set);

  ASSERT_TRUE(it.has_curr());
  EXPECT_EQ(it.get_curr(), 1);

  it.next_ne();
  EXPECT_EQ(it.get_curr(), 2);

  it.reset_first();
  EXPECT_EQ(it.get_curr(), 1);
}

// ============================================================================
// Traversal Tests (for_each_*)
// ============================================================================

TEST(DynSetTree, ForEachInorder)
{
  DynSetAvlTree<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  vector<int> keys;
  set.for_each_inorder([&keys](const int & k) { keys.push_back(k); });

  vector<int> expected = {1, 3, 5, 7, 9};
  EXPECT_EQ(keys, expected);
}

TEST(DynSetTree, ForEachPreorder)
{
  DynSetAvlTree<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  vector<int> keys;
  set.for_each_preorder([&keys](const int & k) { keys.push_back(k); });

  // Just verify we got all keys (order depends on tree structure)
  EXPECT_EQ(keys.size(), 5u);
  for (int i : {1, 3, 5, 7, 9})
    EXPECT_TRUE(find(keys.begin(), keys.end(), i) != keys.end());
}

TEST(DynSetTree, ForEachPostorder)
{
  DynSetAvlTree<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  vector<int> keys;
  set.for_each_postorder([&keys](const int & k) { keys.push_back(k); });

  // Just verify we got all keys
  EXPECT_EQ(keys.size(), 5u);
  for (int i : {1, 3, 5, 7, 9})
    EXPECT_TRUE(find(keys.begin(), keys.end(), i) != keys.end());
}

TEST(DynSetTree, Traverse)
{
  DynSetAvlTree<int> set;

  for (int i : {1, 2, 3, 4, 5})
    set.insert(i);

  int sum = 0;
  bool completed = set.traverse([&sum](const int & k) {
    sum += k;
    return true;
  });

  EXPECT_TRUE(completed);
  EXPECT_EQ(sum, 15);
}

TEST(DynSetTree, TraverseEarlyExit)
{
  DynSetAvlTree<int> set;

  for (int i : {1, 2, 3, 4, 5})
    set.insert(i);

  int count = 0;
  bool completed = set.traverse([&count](const int &) {
    ++count;
    return count < 3;  // Stop after 3 elements
  });

  EXPECT_FALSE(completed);
  EXPECT_EQ(count, 3);
}

#endif

// ============================================================================
// Range Operations Tests (only for trees with rank support)
// ============================================================================

TEST(DynSetTreapRk, SelectByPosition)
{
  DynSetTreapRk<int> set;

  for (int i : {5, 3, 7, 1, 9, 2, 8})
    set.insert(i);

  // Sorted order: 1, 2, 3, 5, 7, 8, 9
  EXPECT_EQ(set.select(0), 1);
  EXPECT_EQ(set.select(1), 2);
  EXPECT_EQ(set.select(2), 3);
  EXPECT_EQ(set.select(3), 5);
  EXPECT_EQ(set.select(6), 9);
}

TEST(DynSetTreapRk, Position)
{
  DynSetTreapRk<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  // Sorted order: 1, 3, 5, 7, 9
  EXPECT_EQ(set.position(1), 0);
  EXPECT_EQ(set.position(3), 1);
  EXPECT_EQ(set.position(5), 2);
  EXPECT_EQ(set.position(7), 3);
  EXPECT_EQ(set.position(9), 4);
  EXPECT_EQ(set.position(99), -1);  // Not found
}

TEST(DynSetTreapRk, FindPosition)
{
  DynSetTreapRk<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  auto [pos, key_ptr] = set.find_position(5);
  EXPECT_EQ(pos, 2);
  ASSERT_NE(key_ptr, nullptr);
  EXPECT_EQ(*key_ptr, 5);

  auto [pos2, key_ptr2] = set.find_position(6);  // Not found
  EXPECT_EQ(pos2, 3);  // Position where it would be
  ASSERT_NE(key_ptr2, nullptr);
  EXPECT_EQ(*key_ptr2, 7);  // the key at that position
}

TEST(DynSetTreapRk, RemovePos)
{
  DynSetTreapRk<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  // Remove element at position 2 (which is 5 in sorted order 1,3,5,7,9)
  int removed = set.remove_pos(2);
  EXPECT_EQ(removed, 5);
  EXPECT_EQ(set.size(), 4u);
  EXPECT_FALSE(set.contains(5));
}

TEST(DynSetTreapRk, OperatorParenthesis)
{
  DynSetTreapRk<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  // Sorted order: 1, 3, 5, 7, 9
  EXPECT_EQ(set(0), 1);
  EXPECT_EQ(set(2), 5);
  EXPECT_EQ(set(4), 9);
}

// ============================================================================
// Set Operations Tests (join, split)
// ============================================================================

TEST(DynSetTreapRk, SplitKey)
{
  DynSetTreapRk<int> set;

  // Insert even numbers only, so we can split on an odd number not in the tree
  for (int i : {2, 4, 6, 8, 10, 12, 14, 16, 18})
    set.insert(i);

  DynSetTreapRk<int> left, right;

  // Split on 11, which is not in the tree
  bool success = set.split_key(11, left, right);

  EXPECT_TRUE(success);
  EXPECT_TRUE(set.is_empty());

  // left should have {2, 4, 6, 8, 10} - keys < 11
  EXPECT_EQ(left.size(), 5u);
  for (int i : {2, 4, 6, 8, 10})
    EXPECT_TRUE(left.contains(i));

  // right should have {12, 14, 16, 18} - keys > 11
  EXPECT_EQ(right.size(), 4u);
  for (int i : {12, 14, 16, 18})
    EXPECT_TRUE(right.contains(i));

  // 11 is not in either (it was never inserted)
  EXPECT_FALSE(left.contains(11));
  EXPECT_FALSE(right.contains(11));
}

TEST(DynSetTreapRk, SplitKeyDup)
{
  DynSetTreapRk<int> set;

  for (int i : {1, 2, 3, 4, 5, 6, 7, 8, 9})
    set.insert(i);

  DynSetTreapRk<int> left, right;

  set.split_key_dup(5, left, right);

  EXPECT_TRUE(set.is_empty());

  // left should have {1, 2, 3, 4, 5} - keys <= 5
  EXPECT_EQ(left.size(), 5u);
  EXPECT_TRUE(left.contains(5));

  // right should have {6, 7, 8, 9} - keys > 5
  EXPECT_EQ(right.size(), 4u);
  EXPECT_FALSE(right.contains(5));
}

TEST(DynSetTreapRk, SplitPos)
{
  DynSetTreapRk<int> set;

  for (int i : {1, 2, 3, 4, 5, 6, 7, 8, 9})
    set.insert(i);

  DynSetTreapRk<int> left, right;

  set.split_pos(4, left, right);

  EXPECT_TRUE(set.is_empty());

  // left should have first 5 elements: {1, 2, 3, 4, 5}
  EXPECT_EQ(left.size(), 5u);
  for (int i : {1, 2, 3, 4, 5})
    EXPECT_TRUE(left.contains(i));

  // right should have rest: {6, 7, 8, 9}
  EXPECT_EQ(right.size(), 4u);
  for (int i : {6, 7, 8, 9})
    EXPECT_TRUE(right.contains(i));
}

TEST(DynSetTreapRk, SplitPosEdgeCases)
{
  DynSetTreapRk<int> set;

  for (int i : {1, 2, 3, 4, 5})
    set.insert(i);

  // pos == 0 => left has {1}, right has {2,3,4,5}
  {
    DynSetTreapRk<int> tmp(set);
    DynSetTreapRk<int> left, right;
    tmp.split_pos(0, left, right);
    EXPECT_TRUE(tmp.is_empty());
    EXPECT_EQ(left.size(), 1u);
    EXPECT_EQ(right.size(), 4u);
    EXPECT_TRUE(left.contains(1));
    EXPECT_TRUE(right.contains(5));
  }

  // pos == size-1 => left has all, right empty
  {
    DynSetTreapRk<int> tmp(set);
    DynSetTreapRk<int> left, right;
    tmp.split_pos(tmp.size() - 1, left, right);
    EXPECT_TRUE(tmp.is_empty());
    EXPECT_EQ(left.size(), 5u);
    EXPECT_TRUE(right.is_empty());
  }

  // out of range
  {
    DynSetTreapRk<int> tmp(set);
    DynSetTreapRk<int> left, right;
    EXPECT_THROW(tmp.split_pos(tmp.size(), left, right), out_of_range);
    EXPECT_THROW(tmp.split_pos(tmp.size() + 10, left, right), out_of_range);
  }
}

TEST(DynSetTreapRk, RankOperationsOutOfRange)
{
  DynSetTreapRk<int> set;
  for (int i : {1, 2, 3})
    set.insert(i);

  EXPECT_THROW(set.select(3), out_of_range);
  EXPECT_THROW(set.remove_pos(3), out_of_range);

  // empty
  DynSetTreapRk<int> empty;
  EXPECT_THROW(empty.select(0), out_of_range);
  EXPECT_THROW(empty.remove_pos(0), out_of_range);
  DynSetTreapRk<int> left, right;
  EXPECT_THROW(empty.split_pos(0, left, right), out_of_range);
}

TEST(DynSetTreapRk, Join)
{
  DynSetTreapRk<int> set1, set2;

  for (int i : {1, 3, 5})
    set1.insert(i);

  for (int i : {2, 4, 6})
    set2.insert(i);

  DynSetTreapRk<int> dup;
  set1.join(set2, dup);

  EXPECT_TRUE(set2.is_empty());
  EXPECT_EQ(set1.size(), 6u);
  for (int i : {1, 2, 3, 4, 5, 6})
    EXPECT_TRUE(set1.contains(i));

  EXPECT_TRUE(dup.is_empty());
}

TEST(DynSetTreapRk, JoinWithDuplicates)
{
  DynSetTreapRk<int> set1, set2;

  for (int i : {1, 2, 3, 4, 5})
    set1.insert(i);

  for (int i : {3, 4, 5, 6, 7})
    set2.insert(i);

  DynSetTreapRk<int> dup;
  set1.join(set2, dup);

  EXPECT_TRUE(set2.is_empty());
  EXPECT_EQ(set1.size(), 7u);
  for (int i : {1, 2, 3, 4, 5, 6, 7})
    EXPECT_TRUE(set1.contains(i));

  EXPECT_EQ(dup.size(), 3u);
  for (int i : {3, 4, 5})
    EXPECT_TRUE(dup.contains(i));
}

TEST(DynSetTreapRk, JoinDup)
{
  DynSetTreapRk<int> set1, set2;

  for (int i : {1, 2, 3})
    set1.insert(i);

  for (int i : {3, 4, 5})
    set2.insert(i);

  set1.join_dup(set2);

  EXPECT_TRUE(set2.is_empty());
  EXPECT_EQ(set1.size(), 6u);  // Duplicates allowed (3 appears twice)
}

// =========================================================================
// insert_dup() Tests
// =========================================================================

template <typename T>
static void insert_dup_traversal_test()
{
  T set;
  set.insert_dup(42);
  set.insert_dup(42);
  set.insert_dup(7);

  EXPECT_EQ(set.size(), 3u);

  size_t count_42 = 0;
  for (typename T::Iterator it(set); it.has_curr(); it.next_ne())
    if (it.get_curr() == 42)
      ++count_42;

  EXPECT_EQ(count_42, 2u);
}

TEST(DynSetTree, InsertDupTraversesDuplicates)
{
  insert_dup_traversal_test<DynSetRbTree<int>>();
  insert_dup_traversal_test<DynSetTreap<int>>();
  insert_dup_traversal_test<DynSetTreapRk<int>>();
  insert_dup_traversal_test<DynSetSplayTree<int>>();
  insert_dup_traversal_test<DynSetRandTree<int>>();
  insert_dup_traversal_test<DynSetBinTree<int>>();
  insert_dup_traversal_test<DynSetAvlTree<int>>();
}

// =========================================================================
// Range APIs on non-rank trees must throw domain_error
// =========================================================================

template <typename T>
static void range_methods_throw_domain_error_test()
{
  T set;

  // On empty: must still report "unsupported" rather than pretending it works.
  EXPECT_THROW(set.position(1), domain_error);
  EXPECT_THROW(set.find_position(1), domain_error);
  EXPECT_THROW(set.select(0), domain_error);
  EXPECT_THROW(set.remove_pos(0), domain_error);
  T left, right;
  EXPECT_THROW(set.split_pos(0, left, right), domain_error);
}

TEST(DynSetTree, RangeMethodsThrowOnNonRankTrees)
{
  range_methods_throw_domain_error_test<DynSetAvlTree<int>>();
  range_methods_throw_domain_error_test<DynSetRbTree<int>>();
  range_methods_throw_domain_error_test<DynSetSplayTree<int>>();
  range_methods_throw_domain_error_test<DynSetTreap<int>>();
  range_methods_throw_domain_error_test<DynSetBinTree<int>>();
}

// ============================================================================
// Different Tree Types Tests
// ============================================================================

#if 0

TEST(DynSetBinTree, BasicOperations)
{
  DynSetBinTree<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  EXPECT_EQ(set.size(), 5u);
  EXPECT_TRUE(set.contains(3));
  EXPECT_FALSE(set.contains(4));
}

TEST(DynSetSplayTree, BasicOperations)
{
  DynSetSplayTree<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  EXPECT_EQ(set.size(), 5u);
  EXPECT_TRUE(set.contains(3));
}

TEST(DynSetRandTree, BasicOperations)
{
  DynSetRandTree<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  EXPECT_EQ(set.size(), 5u);
  EXPECT_TRUE(set.contains(3));
}

TEST(DynSetTreap, BasicOperations)
{
  DynSetTreap<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  EXPECT_EQ(set.size(), 5u);
  EXPECT_TRUE(set.contains(3));
}

#endif

// ============================================================================
// Custom Comparator Tests
// ============================================================================

TEST(DynSetTree, CustomComparatorGreater)
{
  DynSetTree<int, Avl_Tree, std::greater<int>> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  EXPECT_EQ(set.min(), 9);  // Max in normal order
  EXPECT_EQ(set.max(), 1);  // Min in normal order

  vector<int> keys;
  for (DynSetTree<int, Avl_Tree, std::greater<int>>::Iterator it(set); it.has_curr(); it.next_ne())
    keys.push_back(it.get_curr());

  vector<int> expected = {9, 7, 5, 3, 1};
  EXPECT_EQ(keys, expected);
}

// ============================================================================
// Operator[] Tests
// ============================================================================

TEST(DynSetTree, OperatorBracketConstThrows)
{
  const DynSetAvlTree<int> set;

  EXPECT_THROW(set[42], domain_error);
}

TEST(DynSetTree, OperatorBracketNonConstInserts)
{
  DynSetAvlTree<int> set;

  EXPECT_FALSE(set.contains(42));

  const int & ref = set[42];
  EXPECT_EQ(ref, 42);
  EXPECT_TRUE(set.contains(42));
  EXPECT_EQ(set.size(), 1u);
}

// ============================================================================
// Verify Tests
// ============================================================================

TEST(DynSetTree, VerifyValidTree)
{
  DynSetAvlTree<int> set;

  for (int i : {5, 3, 7, 1, 9, 2, 8, 4, 6})
    set.insert(i);

  EXPECT_TRUE(set.verify());
}

// ============================================================================
// Stress Tests
// ============================================================================

TEST(DynSetTree, LargeSetOperations)
{
  DynSetRbTree<int> set;

  // Insert 1000 elements
  for (int i = 0; i < 1000; ++i)
    set.insert(i);

  EXPECT_EQ(set.size(), 1000u);
  EXPECT_EQ(set.min(), 0);
  EXPECT_EQ(set.max(), 999);

  // Verify all present
  for (int i = 0; i < 1000; ++i)
    EXPECT_TRUE(set.contains(i));

  // Remove half
  for (int i = 0; i < 1000; i += 2)
    set.remove(i);

  EXPECT_EQ(set.size(), 500u);

  // Verify correct ones remain
  for (int i = 0; i < 1000; ++i)
    {
      if (i % 2 == 0)
        EXPECT_FALSE(set.contains(i));
      else
        EXPECT_TRUE(set.contains(i));
    }
}

TEST(DynSetTree, RandomInsertRemove)
{
  DynSetAvlTree<int> set;
  vector<int> inserted;

  // Random insertions
  for (int i = 0; i < 200; ++i)
    {
      if (int key = rand() % 500; set.insert(key) != nullptr)
        inserted.push_back(key);
    }

  // Verify all inserted keys are present
  for (int key : inserted)
    EXPECT_TRUE(set.contains(key));

  EXPECT_EQ(set.size(), inserted.size());

  // Random removals
  for (size_t i = 0; i < inserted.size() / 2; ++i)
    {
      int idx = rand() % inserted.size();
      set.remove(inserted[idx]);
      inserted.erase(inserted.begin() + idx);
    }

  EXPECT_EQ(set.size(), inserted.size());
  for (int key : inserted)
    EXPECT_TRUE(set.contains(key));
}

// ============================================================================
// String Key Tests
// ============================================================================

TEST(DynSetTree, StringKeys)
{
  DynSetAvlTree<string> set;

  set.insert("apple");
  set.insert("banana");
  set.insert("cherry");

  EXPECT_EQ(set.size(), 3u);
  EXPECT_TRUE(set.contains("apple"));
  EXPECT_TRUE(set.contains("banana"));
  EXPECT_FALSE(set.contains("date"));

  EXPECT_EQ(set.min(), "apple");
  EXPECT_EQ(set.max(), "cherry");
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST(DynSetTree, SingleElement)
{
  DynSetAvlTree<int> set;

  set.insert(42);

  EXPECT_EQ(set.min(), 42);
  EXPECT_EQ(set.max(), 42);
  EXPECT_EQ(set.get_root(), 42);
  EXPECT_EQ(set.size(), 1u);

  set.remove(42);
  EXPECT_TRUE(set.is_empty());
}

TEST(DynSetTree, InsertRemoveRepeated)
{
  DynSetAvlTree<int> set;

  for (int cycle = 0; cycle < 10; ++cycle)
    {
      for (int i = 0; i < 50; ++i)
        set.insert(i);

      EXPECT_EQ(set.size(), 50u);

      for (int i = 0; i < 50; ++i)
        set.remove(i);

      EXPECT_TRUE(set.is_empty());
    }
}

TEST(DynSetTree, AccessMethods)
{
  DynSetAvlTree<int> set;

  for (int i : {1, 2, 3, 4, 5})
    set.insert(i);

  EXPECT_EQ(set.get_first(), 1);
  EXPECT_EQ(set.get_last(), 5);
  EXPECT_EQ(set.get(), 5);
  EXPECT_NO_THROW(set.get_item());
}

namespace {

struct TrackedKey
{
  int v;
  inline static int alive = 0;

  TrackedKey() : v(0) { ++alive; }
  explicit TrackedKey(int vv) : v(vv) { ++alive; }
  TrackedKey(const TrackedKey & other) : v(other.v) { ++alive; }
  TrackedKey(TrackedKey && other) noexcept : v(other.v) { ++alive; }
  ~TrackedKey() { --alive; }
};

inline bool operator < (const TrackedKey & a, const TrackedKey & b)
{
  return a.v < b.v;
}

template <typename Key, class Compare>
class ThrowingSearchOrInsertTree
{
public:

  using Node = BinNode<Key>;

  inline static bool enabled = false;

  ThrowingSearchOrInsertTree(Compare c = Compare()) : cmp(c) { /* empty */ }

  Compare get_compare() const { return cmp; }

  Node *& getRoot() noexcept { return root; }
  Node * getRoot() const noexcept { return root; }

  void swap(ThrowingSearchOrInsertTree & other) noexcept
  {
    std::swap(root, other.root);
    std::swap(cmp, other.cmp);
  }

  // Stubs required by BSTPolicy concept. Only search_or_insert is exercised
  // by the exception-safety tests below; the rest are intentionally minimal
  // and not functionally correct tree operations.
  Node * search(const Key &) noexcept { return root; }

  Node * search_or_insert(Node * p)
  {
    if (enabled)
      throw std::runtime_error("search_or_insert failed");

    if (root == Node::NullPtr)
      return root = p;

    return root;
  }

  Node * insert_dup(Node * p) noexcept
  {
    if (root == Node::NullPtr)
      return root = p;
    return p;
  }

  Node * remove(const Key &) noexcept { return nullptr; }

  bool verify() const { return true; }

private:

  Node * root = Node::NullPtr;
  Compare cmp;
};

using ThrowingSet = DynSetTree<TrackedKey, ThrowingSearchOrInsertTree, Aleph::less<TrackedKey>>;

} // namespace

TEST(DynSetTreeHardening, InsertDoesNotLeakOnThrow)
{
  TrackedKey::alive = 0;
  ThrowingSearchOrInsertTree<TrackedKey, Aleph::less<TrackedKey>>::enabled = false;

  {
    ThrowingSet set;
    const int baseline = TrackedKey::alive;
    set.insert(TrackedKey(1));
    EXPECT_EQ(set.size(), 1u);
    EXPECT_EQ(TrackedKey::alive, baseline + 1);

    ThrowingSearchOrInsertTree<TrackedKey, Aleph::less<TrackedKey>>::enabled = true;
    EXPECT_THROW((void) set.insert(TrackedKey(2)), std::runtime_error);
    EXPECT_EQ(set.size(), 1u);
    EXPECT_EQ(TrackedKey::alive, baseline + 1);
  }

  ThrowingSearchOrInsertTree<TrackedKey, Aleph::less<TrackedKey>>::enabled = false;
  EXPECT_EQ(TrackedKey::alive, 0);
}

TEST(DynSetTreeHardening, SearchOrInsertDoesNotLeakOnThrow)
{
  TrackedKey::alive = 0;
  ThrowingSearchOrInsertTree<TrackedKey, Aleph::less<TrackedKey>>::enabled = false;

  {
    ThrowingSet set;
    const int baseline = TrackedKey::alive;
    set.insert(TrackedKey(1));
    EXPECT_EQ(set.size(), 1u);
    EXPECT_EQ(TrackedKey::alive, baseline + 1);

    ThrowingSearchOrInsertTree<TrackedKey, Aleph::less<TrackedKey>>::enabled = true;
    EXPECT_THROW((void) set.search_or_insert(TrackedKey(2)), std::runtime_error);
    EXPECT_EQ(set.size(), 1u);
    EXPECT_EQ(TrackedKey::alive, baseline + 1);
  }

  ThrowingSearchOrInsertTree<TrackedKey, Aleph::less<TrackedKey>>::enabled = false;
  EXPECT_EQ(TrackedKey::alive, 0);
}

TEST(DynSetTreeHardening, ContainsOrInsertDoesNotLeakOnThrow)
{
  TrackedKey::alive = 0;
  ThrowingSearchOrInsertTree<TrackedKey, Aleph::less<TrackedKey>>::enabled = false;

  {
    ThrowingSet set;
    const int baseline = TrackedKey::alive;
    set.insert(TrackedKey(1));
    EXPECT_EQ(set.size(), 1u);
    EXPECT_EQ(TrackedKey::alive, baseline + 1);

    ThrowingSearchOrInsertTree<TrackedKey, Aleph::less<TrackedKey>>::enabled = true;
    EXPECT_THROW((void) set.contains_or_insert(TrackedKey(2)), std::runtime_error);
    EXPECT_EQ(set.size(), 1u);
    EXPECT_EQ(TrackedKey::alive, baseline + 1);
  }

  ThrowingSearchOrInsertTree<TrackedKey, Aleph::less<TrackedKey>>::enabled = false;
  EXPECT_EQ(TrackedKey::alive, 0);
}

// ============================================================================
// Missing Coverage Tests - Append and Put Methods
// ============================================================================

TYPED_TEST(DynSetTreeTypedTest, AppendMethod)
{
  auto * p1 = this->set.append(10);
  ASSERT_NE(p1, nullptr);
  EXPECT_EQ(*p1, 10);
  EXPECT_EQ(this->set.size(), 1u);

  auto * p2 = this->set.append(20);
  ASSERT_NE(p2, nullptr);
  EXPECT_EQ(*p2, 20);
  EXPECT_EQ(this->set.size(), 2u);

  // Duplicate should fail
  auto * p3 = this->set.append(10);
  EXPECT_EQ(p3, nullptr);
  EXPECT_EQ(this->set.size(), 2u);
}

TYPED_TEST(DynSetTreeTypedTest, PutMethod)
{
  auto * p1 = this->set.put(10);
  ASSERT_NE(p1, nullptr);
  EXPECT_EQ(*p1, 10);
  EXPECT_EQ(this->set.size(), 1u);

  auto * p2 = this->set.put(20);
  ASSERT_NE(p2, nullptr);
  EXPECT_EQ(*p2, 20);
  EXPECT_EQ(this->set.size(), 2u);

  // Duplicate should fail (put is alias for insert)
  auto * p3 = this->set.put(10);
  EXPECT_EQ(p3, nullptr);
  EXPECT_EQ(this->set.size(), 2u);
}

// ============================================================================
// Missing Coverage Tests - Rvalue Insert Variants
// ============================================================================

TYPED_TEST(DynSetTreeTypedTest, InsertRvalue)
{
  string s = "test";
  // Using int for simplicity - rvalue path tested via move
  int val = 42;
  auto * p = this->set.insert(std::move(val));
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 42);
}

TYPED_TEST(DynSetTreeTypedTest, AppendRvalue)
{
  int val = 42;
  auto * p = this->set.append(std::move(val));
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 42);
}

TYPED_TEST(DynSetTreeTypedTest, PutRvalue)
{
  int val = 42;
  auto * p = this->set.put(std::move(val));
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 42);
}

TYPED_TEST(DynSetTreeTypedTest, SearchOrInsertRvalue)
{
  int val = 42;
  auto * p = this->set.search_or_insert(std::move(val));
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 42);
  EXPECT_EQ(this->set.size(), 1u);
}

TYPED_TEST(DynSetTreeTypedTest, ContainsOrInsertRvalue)
{
  int val = 42;
  auto [p, found] = this->set.contains_or_insert(std::move(val));
  ASSERT_NE(p, nullptr);
  EXPECT_FALSE(found);
  EXPECT_EQ(*p, 42);
}

TYPED_TEST(DynSetTreeTypedTest, InsertDupRvalue)
{
  int val1 = 42;
  auto * p1 = this->set.insert_dup(std::move(val1));
  ASSERT_NE(p1, nullptr);

  int val2 = 42;
  auto * p2 = this->set.insert_dup(std::move(val2));
  ASSERT_NE(p2, nullptr);

  EXPECT_EQ(this->set.size(), 2u);
}

// ============================================================================
// Missing Coverage Tests - Tree Metrics
// ============================================================================

TYPED_TEST(DynSetTreeTypedTest, Height)
{
  EXPECT_EQ(this->set.height(), 0u);

  this->set.insert(1);
  EXPECT_GE(this->set.height(), 1u);

  for (int i = 2; i <= 10; ++i)
    this->set.insert(i);

  size_t h = this->set.height();
  EXPECT_GE(h, 1u);
  EXPECT_LE(h, 10u);  // Should be balanced, much less than 10
}

TYPED_TEST(DynSetTreeTypedTest, InternalPathLength)
{
  // Empty tree
  EXPECT_EQ(this->set.internal_path_length(), 0u);

  this->set.insert(1);
  EXPECT_EQ(this->set.internal_path_length(), 0u);  // Root has depth 0

  this->set.insert(2);
  this->set.insert(3);
  EXPECT_GT(this->set.internal_path_length(), 0u);
}

TYPED_TEST(DynSetTreeTypedTest, GetRootNode)
{
  // Empty tree - root may be nullptr or a sentinel node depending on tree type
  // Just verify that after insert, the root is valid and different

  this->set.insert(42);
  auto * node = this->set.get_root_node();
  ASSERT_NE(node, nullptr);

  // Verify it's a real node with the key
  EXPECT_EQ(node->get_key(), 42);
}

// ============================================================================
// Missing Coverage Tests - Access Methods
// ============================================================================

TYPED_TEST(DynSetTreeTypedTest, GetFirstAndGetLast)
{
  for (int i : {5, 3, 7, 1, 9})
    this->set.insert(i);

  EXPECT_EQ(this->set.get_first(), 1);
  EXPECT_EQ(this->set.get_last(), 9);
}

TYPED_TEST(DynSetTreeTypedTest, GetMethod)
{
  for (int i : {5, 3, 7, 1, 9})
    this->set.insert(i);

  // get() is alias for max()
  EXPECT_EQ(this->set.get(), 9);
}

TYPED_TEST(DynSetTreeTypedTest, GetItem)
{
  this->set.insert(42);

  // get_item() returns any element (same as get_root())
  EXPECT_NO_THROW(this->set.get_item());
}

TYPED_TEST(DynSetTreeTypedTest, ExistHasContainsConsistency)
{
  this->set.insert(42);

  // All three should behave identically
  EXPECT_EQ(this->set.exist(42), this->set.has(42));
  EXPECT_EQ(this->set.has(42), this->set.contains(42));

  EXPECT_EQ(this->set.exist(99), this->set.has(99));
  EXPECT_EQ(this->set.has(99), this->set.contains(99));
}

// ============================================================================
// Missing Coverage Tests - Assignment Operators
// ============================================================================

TYPED_TEST(DynSetTreeTypedTest, CopyAssignment)
{
  TypeParam set2;

  for (int i : {1, 2, 3})
    this->set.insert(i);

  for (int i : {10, 20})
    set2.insert(i);

  set2 = this->set;

  EXPECT_EQ(set2.size(), 3u);
  for (int i : {1, 2, 3})
    EXPECT_TRUE(set2.contains(i));
  EXPECT_FALSE(set2.contains(10));
}

TYPED_TEST(DynSetTreeTypedTest, SelfCopyAssignment)
{
  for (int i : {1, 2, 3})
    this->set.insert(i);

  this->set = this->set;

  EXPECT_EQ(this->set.size(), 3u);
  for (int i : {1, 2, 3})
    EXPECT_TRUE(this->set.contains(i));
}

TYPED_TEST(DynSetTreeTypedTest, MoveAssignment)
{
  TypeParam set2;

  for (int i : {1, 2, 3})
    this->set.insert(i);

  for (int i : {10, 20})
    set2.insert(i);

  set2 = std::move(this->set);

  EXPECT_EQ(set2.size(), 3u);
  for (int i : {1, 2, 3})
    EXPECT_TRUE(set2.contains(i));

  EXPECT_TRUE(this->set.is_empty());
}

TYPED_TEST(DynSetTreeTypedTest, SelfMoveAssignment)
{
  for (int i : {1, 2, 3})
    this->set.insert(i);

  // Self move-assignment should be safe (no-op)
#if defined(__clang__)
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wself-move"
#elif defined(__GNUC__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wself-move"
#endif
  this->set = std::move(this->set);
#if defined(__clang__)
#  pragma clang diagnostic pop
#elif defined(__GNUC__)
#  pragma GCC diagnostic pop
#endif

  // After self-move, behavior is unspecified but should not crash
  // The set should still be in a valid state
}

// ============================================================================
// Missing Coverage Tests - Initializer List Construction
// ============================================================================

TEST(DynSetTree, InitializerListConstruction)
{
  DynSetAvlTree<int> set = {5, 3, 7, 1, 9};

  EXPECT_EQ(set.size(), 5u);
  for (int i : {1, 3, 5, 7, 9})
    EXPECT_TRUE(set.contains(i));
}

TEST(DynSetTree, InitializerListConstructionWithDuplicates)
{
  // Duplicates in initializer list should be ignored
  DynSetAvlTree<int> set = {1, 2, 3, 2, 1};

  EXPECT_EQ(set.size(), 3u);
}

TEST(DynSetTree, InitializerListEmpty)
{
  DynSetAvlTree<int> set = {};

  EXPECT_TRUE(set.is_empty());
}

// ============================================================================
// Missing Coverage Tests - Split Operations Edge Cases
// ============================================================================

TEST(DynSetTreapRk, SplitKeyWhenKeyExists)
{
  DynSetTreapRk<int> set;

  for (int i : {1, 2, 3, 4, 5})
    set.insert(i);

  DynSetTreapRk<int> left, right;

  // Split on existing key should fail
  bool success = set.split_key(3, left, right);

  EXPECT_FALSE(success);
  // Original set should be unchanged
  EXPECT_EQ(set.size(), 5u);
  EXPECT_TRUE(left.is_empty());
  EXPECT_TRUE(right.is_empty());
}

TEST(DynSetTreapRk, SplitKeyEmptySet)
{
  DynSetTreapRk<int> set;
  DynSetTreapRk<int> left, right;

  bool success = set.split_key(42, left, right);

  EXPECT_TRUE(success);
  EXPECT_TRUE(left.is_empty());
  EXPECT_TRUE(right.is_empty());
}

TEST(DynSetTreapRk, SplitKeyDupEmptySet)
{
  DynSetTreapRk<int> set;
  DynSetTreapRk<int> left, right;

  EXPECT_NO_THROW(set.split_key_dup(42, left, right));
  EXPECT_TRUE(left.is_empty());
  EXPECT_TRUE(right.is_empty());
}

// ============================================================================
// Missing Coverage Tests - Rank Operations on TreapRk
// ============================================================================

TEST(DynSetTreapRk, AccessMethod)
{
  DynSetTreapRk<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  // access() is alias for select()
  EXPECT_EQ(set.access(0), 1);
  EXPECT_EQ(set.access(2), 5);
  EXPECT_EQ(set.access(4), 9);
}

TEST(DynSetTreapRk, SelectOutOfRange)
{
  DynSetTreapRk<int> set;

  for (int i : {1, 2, 3})
    set.insert(i);

  EXPECT_THROW(set.select(3), out_of_range);
  EXPECT_THROW(set.select(100), out_of_range);
}

TEST(DynSetTreapRk, SelectOnEmptySet)
{
  DynSetTreapRk<int> set;

  EXPECT_THROW(set.select(0), out_of_range);
}

TEST(DynSetTreapRk, RemovePosOutOfRange)
{
  DynSetTreapRk<int> set;

  for (int i : {1, 2, 3})
    set.insert(i);

  EXPECT_THROW(set.remove_pos(3), out_of_range);
  EXPECT_THROW(set.remove_pos(100), out_of_range);
}

TEST(DynSetTreapRk, FindPositionOnEmptySet)
{
  DynSetTreapRk<int> set;

  auto [pos, ptr] = set.find_position(42);
  EXPECT_EQ(pos, 0);
  EXPECT_EQ(ptr, nullptr);
}

TEST(DynSetTreapRk, PositionNotFound)
{
  DynSetTreapRk<int> set;

  for (int i : {1, 3, 5, 7, 9})
    set.insert(i);

  // Position of non-existent key
  EXPECT_EQ(set.position(2), -1);
  EXPECT_EQ(set.position(4), -1);
  EXPECT_EQ(set.position(100), -1);
}

TEST(DynSetTreapRk, ConstSelect)
{
  DynSetTreapRk<int> set;

  for (int i : {5, 3, 7, 1, 9})
    set.insert(i);

  const auto & const_set = set;

  EXPECT_EQ(const_set.select(0), 1);
  EXPECT_EQ(const_set.select(4), 9);
}

// ============================================================================
// Missing Coverage Tests - Iterator Edge Cases
// ============================================================================

TYPED_TEST(DynSetTreeTypedTest, IteratorOnEmptySet)
{
  typename TypeParam::Iterator it(this->set);

  EXPECT_FALSE(it.has_curr());
}

TYPED_TEST(DynSetTreeTypedTest, IteratorResetFirst)
{
  for (int i : {1, 2, 3})
    this->set.insert(i);

  typename TypeParam::Iterator it(this->set);

  // Advance to end
  while (it.has_curr())
    it.next_ne();

  it.reset_first();
  EXPECT_TRUE(it.has_curr());
  EXPECT_EQ(it.get_curr(), 1);
}

TYPED_TEST(DynSetTreeTypedTest, IteratorResetLast)
{
  for (int i : {1, 2, 3})
    this->set.insert(i);

  typename TypeParam::Iterator it(this->set);

  it.reset_last();
  EXPECT_TRUE(it.has_curr());
  EXPECT_EQ(it.get_curr(), 3);
}

// ============================================================================
// Missing Coverage Tests - Traverse Early Exit
// ============================================================================

TYPED_TEST(DynSetTreeTypedTest, TraverseEarlyExit)
{
  for (int i : {1, 2, 3, 4, 5})
    this->set.insert(i);

  int count = 0;
  bool completed = this->set.traverse([&count](const int &) {
    ++count;
    return count < 3;  // Stop after 3 elements
  });

  EXPECT_FALSE(completed);
  EXPECT_EQ(count, 3);
}

TYPED_TEST(DynSetTreeTypedTest, TraverseConst)
{
  for (int i : {1, 2, 3, 4, 5})
    this->set.insert(i);

  const auto & const_set = this->set;

  int sum = 0;
  bool completed = const_set.traverse([&sum](const int & k) {
    sum += k;
    return true;
  });

  EXPECT_TRUE(completed);
  EXPECT_EQ(sum, 15);
}

// ============================================================================
// Missing Coverage Tests - operator() for Non-Rank Trees
// ============================================================================

TEST(DynSetTree, OperatorParenthesisOnNonRankTreeThrows)
{
  DynSetAvlTree<int> set;

  for (int i : {1, 2, 3})
    set.insert(i);

  // operator() calls select(), which should throw on non-rank trees
  EXPECT_THROW(set(0), domain_error);
}

// ============================================================================
// Missing Coverage Tests - Join Edge Cases
// ============================================================================

TEST(DynSetTreapRk, JoinEmptySets)
{
  DynSetTreapRk<int> set1, set2;
  DynSetTreapRk<int> dup;

  set1.join(set2, dup);

  EXPECT_TRUE(set1.is_empty());
  EXPECT_TRUE(set2.is_empty());
  EXPECT_TRUE(dup.is_empty());
}

TEST(DynSetTreapRk, JoinWithEmptySet)
{
  DynSetTreapRk<int> set1, set2;
  DynSetTreapRk<int> dup;

  for (int i : {1, 2, 3})
    set1.insert(i);

  set1.join(set2, dup);

  EXPECT_EQ(set1.size(), 3u);
  EXPECT_TRUE(set2.is_empty());
  EXPECT_TRUE(dup.is_empty());
}

TEST(DynSetTreapRk, JoinDupEmptySets)
{
  DynSetTreapRk<int> set1, set2;

  set1.join_dup(set2);

  EXPECT_TRUE(set1.is_empty());
  EXPECT_TRUE(set2.is_empty());
}

// ============================================================================
// Missing Coverage Tests - Verify on Empty and Single Element
// ============================================================================

TYPED_TEST(DynSetTreeTypedTest, VerifyEmptyTree)
{
  EXPECT_TRUE(this->set.verify());
}

TYPED_TEST(DynSetTreeTypedTest, VerifySingleElement)
{
  this->set.insert(42);
  EXPECT_TRUE(this->set.verify());
}

// ============================================================================
// Missing Coverage Tests - String Type with Rvalues
// ============================================================================

TEST(DynSetTree, StringRvalueInsert)
{
  DynSetAvlTree<string> set;

  string s = "hello";
  auto * p = set.insert(std::move(s));

  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, "hello");
  EXPECT_EQ(set.size(), 1u);
}

TEST(DynSetTree, StringRvalueSearchOrInsert)
{
  DynSetAvlTree<string> set;

  string s1 = "hello";
  auto * p1 = set.search_or_insert(std::move(s1));
  ASSERT_NE(p1, nullptr);
  EXPECT_EQ(*p1, "hello");

  string s2 = "hello";
  auto * p2 = set.search_or_insert(std::move(s2));
  EXPECT_EQ(p1, p2);  // Same pointer (found existing)
}

// ============================================================================
// Missing Coverage Tests - All Tree Type Aliases
// ============================================================================

TEST(DynSetTreeAliases, DynSetBinTreeWorks)
{
  DynSetBinTree<int> set;
  set.insert(1);
  set.insert(2);
  EXPECT_EQ(set.size(), 2u);
  EXPECT_TRUE(set.verify());
}

TEST(DynSetTreeAliases, DynSetAvlTreeWorks)
{
  DynSetAvlTree<int> set;
  set.insert(1);
  set.insert(2);
  EXPECT_EQ(set.size(), 2u);
  EXPECT_TRUE(set.verify());
}

TEST(DynSetTreeAliases, DynSetSplayTreeWorks)
{
  DynSetSplayTree<int> set;
  set.insert(1);
  set.insert(2);
  EXPECT_EQ(set.size(), 2u);
  EXPECT_TRUE(set.verify());
}

TEST(DynSetTreeAliases, DynSetRandTreeWorks)
{
  DynSetRandTree<int> set;
  set.insert(1);
  set.insert(2);
  EXPECT_EQ(set.size(), 2u);
  EXPECT_TRUE(set.verify());
}

TEST(DynSetTreeAliases, DynSetTreapWorks)
{
  DynSetTreap<int> set;
  set.insert(1);
  set.insert(2);
  EXPECT_EQ(set.size(), 2u);
  EXPECT_TRUE(set.verify());
}

TEST(DynSetTreeAliases, DynSetTreapRkWorks)
{
  DynSetTreapRk<int> set;
  set.insert(1);
  set.insert(2);
  EXPECT_EQ(set.size(), 2u);
  EXPECT_TRUE(set.verify());
}

TEST(DynSetTreeAliases, DynSetRbTreeWorks)
{
  DynSetRbTree<int> set;
  set.insert(1);
  set.insert(2);
  EXPECT_EQ(set.size(), 2u);
  EXPECT_TRUE(set.verify());
}

// ============================================================================
// Stress and Fuzz Tests
// ============================================================================

TYPED_TEST(DynSetTreeTypedTest, Stress_AscendingInsertion)
{
  const int N = 5000;
  for (int k = 0; k < N; ++k)
    this->set.insert(k);
  
  EXPECT_EQ(this->set.size(), static_cast<size_t>(N));
  EXPECT_TRUE(this->set.verify());
  EXPECT_EQ(this->set.min(), 0);
  EXPECT_EQ(this->set.max(), N - 1);
}

TYPED_TEST(DynSetTreeTypedTest, Stress_DescendingInsertion)
{
  const int N = 5000;
  for (int k = N - 1; k >= 0; --k)
    this->set.insert(k);
  
  EXPECT_EQ(this->set.size(), static_cast<size_t>(N));
  EXPECT_TRUE(this->set.verify());
}

TYPED_TEST(DynSetTreeTypedTest, Stress_BulkInsertBulkRemove)
{
  const int N = 3000;
  
  for (int k = 0; k < N; ++k)
    this->set.insert(k);
  
  EXPECT_EQ(this->set.size(), static_cast<size_t>(N));
  
  // Remove all
  for (int k = 0; k < N; ++k)
    this->set.remove(k);
  
  EXPECT_TRUE(this->set.is_empty());
}

TYPED_TEST(DynSetTreeTypedTest, Fuzz_RandomOperations)
{
  std::set<int> oracle;
  std::mt19937 gen(12345);
  std::uniform_int_distribution<> key_dist(0, 1000);
  std::uniform_int_distribution<> op_dist(0, 2);
  
  for (int iter = 0; iter < 5000; ++iter)
    {
      int key = key_dist(gen);
      int op = op_dist(gen);
      
      if (op == 0)  // insert
        {
          if (this->set.insert(key) != nullptr)
            oracle.insert(key);
        }
      else if (op == 1 && !oracle.empty())  // remove
        {
          auto it = oracle.begin();
          std::advance(it, gen() % oracle.size());
          int k = *it;
          
          this->set.remove(k);
          oracle.erase(k);
        }
      else  // search
        {
          bool in_set = this->set.contains(key);
          bool in_oracle = oracle.count(key) > 0;
          EXPECT_EQ(in_set, in_oracle);
        }
      
      EXPECT_EQ(this->set.size(), oracle.size());
    }
  
  EXPECT_TRUE(this->set.verify());
}

TYPED_TEST(DynSetTreeTypedTest, Stress_AlternatingInsertRemove)
{
  std::set<int> oracle;
  std::mt19937 gen(54321);
  std::uniform_int_distribution<> key_dist(0, 500);
  
  for (int iter = 0; iter < 3000; ++iter)
    {
      int key = key_dist(gen);
      
      if (iter % 2 == 0)  // insert
        {
          if (this->set.insert(key) != nullptr)
            oracle.insert(key);
        }
      else if (!oracle.empty())  // remove random existing
        {
          auto it = oracle.begin();
          std::advance(it, gen() % oracle.size());
          int k = *it;
          
          this->set.remove(k);
          oracle.erase(k);
        }
      
      EXPECT_EQ(this->set.size(), oracle.size());
    }
  
  EXPECT_TRUE(this->set.verify());
}

TEST(DynSetTreeStress, AllTypesLargeScale)
{
  // Test each tree type with larger data
  auto test_tree = [](auto & tree) {
    std::set<int> oracle;
    std::mt19937 gen(99999);
    std::uniform_int_distribution<> key_dist(0, 10000);
    std::uniform_int_distribution<> op_dist(0, 2);
    
    for (int iter = 0; iter < 10000; ++iter)
      {
        int key = key_dist(gen);
        int op = op_dist(gen);
        
        if (op == 0)
          {
            if (tree.insert(key) != nullptr)
              oracle.insert(key);
          }
        else if (op == 1 && !oracle.empty())
          {
            auto it = oracle.begin();
            std::advance(it, gen() % oracle.size());
            int k = *it;
            tree.remove(k);
            oracle.erase(k);
          }
        else
          {
            EXPECT_EQ(tree.contains(key), oracle.count(key) > 0);
          }
      }
    
    EXPECT_EQ(tree.size(), oracle.size());
    EXPECT_TRUE(tree.verify());
  };
  
  {
    DynSetAvlTree<int> tree;
    test_tree(tree);
  }
  {
    DynSetRbTree<int> tree;
    test_tree(tree);
  }
  {
    DynSetTreap<int> tree;
    test_tree(tree);
  }
  {
    DynSetSplayTree<int> tree;
    test_tree(tree);
  }
}

// ============================================================================
// Copies carry the comparison criteria; degenerate trees
// ============================================================================

namespace
{
  // Orders ascending or descending according to its state.
  struct Switchable_Order
  {
    bool descending = false;

    bool operator () (const int a, const int b) const noexcept
    {
      return descending ? b < a : a < b;
    }
  };

  // Key that moves freely but whose copies throw on demand.
  struct Throwing_Copy_Key
  {
    static inline bool fail = false;

    int value = 0;

    Throwing_Copy_Key() = default;
    Throwing_Copy_Key(const int v) : value(v) {}
    Throwing_Copy_Key(const Throwing_Copy_Key & key) : value(key.value)
    {
      if (fail)
        throw std::runtime_error("copy of key");
    }
    Throwing_Copy_Key(Throwing_Copy_Key &&) noexcept = default;
    Throwing_Copy_Key & operator = (const Throwing_Copy_Key &) = default;
    Throwing_Copy_Key & operator = (Throwing_Copy_Key &&) noexcept = default;

    bool operator < (const Throwing_Copy_Key & key) const noexcept
    {
      return value < key.value;
    }
  };

  template <class Set>
  vector<int> keys_in_order(const Set & s)
  {
    vector<int> keys;
    for (auto it = s.get_it(); it.has_curr(); it.next_ne())
      keys.push_back(it.get_curr());
    return keys;
  }

  // A set that received the keys of a descending set must order, search and
  // grow as that set does, whatever the criteria it had before.
  template <class Set>
  void expect_descending(Set & s, const char * how)
  {
    SCOPED_TRACE(how);
    EXPECT_EQ(keys_in_order(s), (vector<int>{5, 4, 3, 2, 1}));
    EXPECT_TRUE(s.verify());
    for (const int k : {1, 2, 3, 4, 5})
      EXPECT_TRUE(s.contains(k)) << "key " << k;
    EXPECT_FALSE(s.contains(0));

    s.insert(0);
    s.insert(6);
    EXPECT_EQ(keys_in_order(s), (vector<int>{6, 5, 4, 3, 2, 1, 0}));
    EXPECT_TRUE(s.verify());
  }

  template <template <typename, class> class Tree>
  void check_that_copies_carry_the_order(const char * tree_name)
  {
    SCOPED_TRACE(tree_name);
    using Set = DynSetTree<int, Tree, Switchable_Order>;

    Set source(Switchable_Order{true});
    for (const int k : {3, 1, 5, 2, 4})
      source.insert(k);
    ASSERT_EQ(keys_in_order(source), (vector<int>{5, 4, 3, 2, 1}));

    Set assigned(Switchable_Order{false});
    for (const int k : {10, 20})
      assigned.insert(k);
    assigned = source;
    expect_descending(assigned, "copy assignment");

    Set copied(source);
    expect_descending(copied, "copy construction");

    Set to_move(source);
    Set moved(std::move(to_move));
    expect_descending(moved, "move construction");

    Set move_assigned(Switchable_Order{false});
    move_assigned.insert(10);
    move_assigned = Set(source);
    expect_descending(move_assigned, "move assignment");

    Set swapped(Switchable_Order{false});
    swapped.insert(10);
    Set other(source);
    swapped.swap(other);
    expect_descending(swapped, "swap");
    EXPECT_EQ(keys_in_order(other), (vector<int>{10}));

    // the source did not change
    EXPECT_EQ(keys_in_order(source), (vector<int>{5, 4, 3, 2, 1}));
    EXPECT_TRUE(source.verify());
  }
} // namespace

TEST(DynSetTree, CopiesAssignmentsAndSwapsCarryAStatefulComparator)
{
  check_that_copies_carry_the_order<BinTree>("BinTree");
  check_that_copies_carry_the_order<Avl_Tree>("Avl_Tree");
  check_that_copies_carry_the_order<Splay_Tree>("Splay_Tree");
  check_that_copies_carry_the_order<Rand_Tree>("Rand_Tree");
  check_that_copies_carry_the_order<Treap>("Treap");
  check_that_copies_carry_the_order<Treap_Rk>("Treap_Rk");
  check_that_copies_carry_the_order<Rb_Tree>("Rb_Tree");
}

TEST(DynSetTree, CopyAssignmentThatThrowsLeavesTheTargetUntouched)
{
  DynSetTree<Throwing_Copy_Key> source, target;
  for (const int k : {1, 2, 3, 4, 5})
    source.insert(Throwing_Copy_Key(k));
  for (const int k : {10, 20})
    target.insert(Throwing_Copy_Key(k));

  Throwing_Copy_Key::fail = true;
  EXPECT_THROW(target = source, std::runtime_error);
  Throwing_Copy_Key::fail = false;

  EXPECT_EQ(target.size(), 2u);
  EXPECT_TRUE(target.contains(Throwing_Copy_Key(10)));
  EXPECT_TRUE(target.contains(Throwing_Copy_Key(20)));
  EXPECT_TRUE(target.verify());

  target = source;
  EXPECT_EQ(target.size(), 5u);
  EXPECT_TRUE(target.contains(Throwing_Copy_Key(3)));
}

// The copy allocates with new. A target that kept its arena would later
// release those nodes as if they belonged to the arena.
TEST(DynSetTree, CopyAssignmentToASetWithArenaLeavesItWithoutArena)
{
  DynSetTree<int> target(static_cast<size_t>(1) << 16);
  for (const int k : {1, 2, 3})
    target.insert(k);
  ASSERT_TRUE(target.uses_arena());

  DynSetTree<int> source;
  for (const int k : {10, 20, 30, 40})
    source.insert(k);

  target = source;

  EXPECT_FALSE(target.uses_arena());
  EXPECT_EQ(keys_in_order(target), (vector<int>{10, 20, 30, 40}));
  target.remove(10);
  target.insert(50);
  EXPECT_EQ(keys_in_order(target), (vector<int>{20, 30, 40, 50}));
  EXPECT_TRUE(target.verify());
}

namespace
{
  // A tree of the user that can be copied, and whose copy shares the nodes
  // of the other tree, as a copy member by member of a tree that does not
  // own its nodes does. It has no move of its own: std::move() of it
  // copies it
  template <typename Key, class Compare>
  struct Shared_Copy_Tree : public BinTree<Key, Compare>
  {
    using Base = BinTree<Key, Compare>;
    using Base::Base;

    Shared_Copy_Tree() = default;

    Shared_Copy_Tree(const Shared_Copy_Tree & other)
      : Base(const_cast<Shared_Copy_Tree &>(other).key_comp())
    {
      this->getRoot() = const_cast<Shared_Copy_Tree &>(other).getRoot();
    }
  };
} // namespace

// The move of a set takes the tree of the other set with the move of the
// tree, when the tree cannot be copied, as those of the library. On a tree
// that can be copied, whose "move" may be such a copy, it builds an empty
// tree and swaps the two sets, as it did before 7.9.0: the nodes go to one
// set alone, which frees each of them once
TEST(DynSetTree, AMoveOnATreeThatCanBeCopiedLeavesTheNodesInOneSet)
{
  using Set = DynSetTree<int, Shared_Copy_Tree>;
  static_assert(std::is_copy_constructible_v<Shared_Copy_Tree<int, Aleph::less<int>>>);

  Set source;
  for (const int k : {5, 3, 8, 1, 4})
    source.insert(k);
  Set target(std::move(source));
  EXPECT_EQ(target.size(), 5u);
  for (const int k : {1, 3, 4, 5, 8})
    EXPECT_TRUE(target.contains(k)) << k;
  EXPECT_TRUE(source.is_empty());
  EXPECT_EQ(source.search(5), nullptr) << "the two sets hold the same nodes";
  EXPECT_TRUE(target.verify());

  // each set takes keys of its own
  source.insert(2);
  target.insert(9);
  EXPECT_EQ(source.size(), 1u);
  EXPECT_TRUE(source.contains(2));
  EXPECT_FALSE(source.contains(9));
  EXPECT_EQ(target.size(), 6u);
  EXPECT_TRUE(target.contains(9));
  EXPECT_FALSE(target.contains(2));
  EXPECT_TRUE(source.verify());
  EXPECT_TRUE(target.verify());
}

// A move takes the arena of the other set with the nodes that it holds:
// the set that took them goes on allocating in it, and the one that was
// moved from has none, and allocates with new. A set that took the nodes
// and not the arena would release them with delete
TEST(DynSetTree, AMoveTakesTheArenaWithItsNodes)
{
  DynSetTree<int> source(static_cast<size_t>(1) << 16);
  for (const int k : {1, 2, 3})
    source.insert(k);
  ASSERT_TRUE(source.uses_arena());

  DynSetTree<int> target(std::move(source));
  EXPECT_TRUE(target.uses_arena());
  EXPECT_FALSE(source.uses_arena());
  EXPECT_EQ(target.size(), 3u);
  EXPECT_TRUE(source.is_empty());

  target.remove(2); // released to the arena
  target.insert(4); // and allocated in it
  EXPECT_EQ(target.size(), 3u);
  EXPECT_TRUE(target.contains(1));
  EXPECT_TRUE(target.contains(3));
  EXPECT_TRUE(target.contains(4));
  EXPECT_TRUE(target.verify());

  source.insert(7); // with new
  source.insert(8);
  EXPECT_EQ(source.size(), 2u);
  EXPECT_TRUE(source.contains(7));
  EXPECT_TRUE(source.verify());
}

// Keys inserted in order leave a splay tree as a chain as tall as its size.
// Destroying, copying or measuring it by a recursion as deep as the tree
// exhausted the call stack.
TEST(DynSetTree, DegenerateSplayTreeIsCopiedMeasuredAndDestroyed)
{
  constexpr long n = 1'000'000;
  DynSetTree<long, Splay_Tree> set;
  for (long i = 0; i < n; ++i)
    set.insert(i);
  ASSERT_EQ(set.size(), static_cast<size_t>(n));
  EXPECT_EQ(set.height(), static_cast<size_t>(n));

  DynSetTree<long, Splay_Tree> copied(set);
  EXPECT_EQ(copied.size(), static_cast<size_t>(n));
  EXPECT_EQ(copied.height(), static_cast<size_t>(n));

  DynSetTree<long, Splay_Tree> assigned;
  assigned.insert(-1);
  assigned = set;
  EXPECT_EQ(assigned.size(), static_cast<size_t>(n));
  EXPECT_EQ(assigned.min(), 0);
  EXPECT_EQ(assigned.max(), n - 1);

  assigned.empty();
  EXPECT_TRUE(assigned.is_empty());
} // the three sets are destroyed here

// ---------------------------------------------------------------------------
// A set with an arena reuses the memory of the nodes that it releases
// ---------------------------------------------------------------------------

namespace
{

template <class Set>
class DynSetTreeArena : public ::testing::Test {};

using ArenaTreeTypes = ::testing::Types<
  DynSetTree<int, Avl_Tree>, DynSetTree<int, Rb_Tree>,
  DynSetTree<int, Splay_Tree>, DynSetTree<int, Treap>,
  DynSetTree<int, Treap_Rk>, DynSetTree<int, Rand_Tree>>;

TYPED_TEST_SUITE(DynSetTreeArena, ArenaTreeTypes);

constexpr size_t Arena_Bytes = 4096;
constexpr int Arena_Rounds = 2000;

TYPED_TEST(DynSetTreeArena, EmptyReleasesTheWholeArena)
{
  TypeParam set(Arena_Bytes);
  for (int round = 0; round < Arena_Rounds; ++round)
    {
      for (int i = 0; i < 10; ++i)
        ASSERT_NO_THROW(set.insert(i)) << "round " << round;
      if (round % 2 == 0)
        set.empty();
      else
        set.clear();
      ASSERT_EQ(set.size(), 0u);
      ASSERT_EQ(set.arena_allocated_size(), 0u);
    }
}

// The node that leaves is the oldest one, never the last one allocated
TYPED_TEST(DynSetTreeArena, RemovalsInTheOrderOfInsertionDoNotExhaustTheArena)
{
  TypeParam set(Arena_Bytes);
  for (int i = 0; i < 8; ++i)
    set.insert(i);
  for (int i = 8; i < Arena_Rounds; ++i)
    {
      ASSERT_NO_THROW(set.insert(i)) << "insertion " << i;
      set.remove(i - 8);
      ASSERT_EQ(set.size(), 8u);
      ASSERT_EQ(set.min(), i - 7);
      ASSERT_EQ(set.max(), i);
    }
  EXPECT_TRUE(set.verify());
}

// Every presence or absence of 8 keys is walked in the order of a Gray
// code, which inserts and removes in mixed orders
TYPED_TEST(DynSetTreeArena, InsertionsAndRemovalsInMixedOrders)
{
  TypeParam set(Arena_Bytes);
  unsigned present = 0;
  for (int step = 1; step < 4096; ++step)
    {
      const int key = std::countr_zero(static_cast<unsigned>(step)) % 8;
      if (present & (1u << key))
        set.remove(key);
      else
        ASSERT_NE(set.insert(key), nullptr) << "step " << step;
      present ^= 1u << key;
      for (int k = 0; k < 8; ++k)
        ASSERT_EQ(set.contains(k), (present >> k & 1u) != 0) << "step " << step;
    }
}

TYPED_TEST(DynSetTreeArena, AFullArenaTakesAsManyKeysAfterRemovingThem)
{
  TypeParam set(Arena_Bytes);
  const auto fill = [&set]
  {
    int count = 0;
    try
      {
        while (true)
          {
            set.insert(count);
            ++count;
          }
      }
    catch (const std::bad_alloc &) {}
    return count;
  };

  const int capacity = fill();
  ASSERT_GT(capacity, 1);
  for (int turn = 0; turn < 3; ++turn)
    {
      for (int i = 0; i < capacity; ++i)
        set.remove(i);
      ASSERT_EQ(set.size(), 0u);
      ASSERT_EQ(fill(), capacity) << "turn " << turn;
    }
  set.empty();
  EXPECT_EQ(fill(), capacity);
}

TYPED_TEST(DynSetTreeArena, ARepeatedKeyTakesNoRoom)
{
  TypeParam set(Arena_Bytes);
  set.insert(1);
  set.insert(2);
  for (int i = 0; i < Arena_Rounds; ++i)
    ASSERT_NO_THROW(set.insert(1)) << "attempt " << i;
  EXPECT_EQ(set.size(), 2u);
}

// A key that owns memory, and whose copy throws when told to
struct Arena_Key
{
  static inline bool fail = false;
  std::string text;

  Arena_Key() = default;
  Arena_Key(const int i) : text(std::string(40, 'k') + std::to_string(1000 + i)) {}
  Arena_Key(const Arena_Key & other) : text(other.text)
  {
    if (fail)
      throw std::runtime_error("copy");
  }
  Arena_Key(Arena_Key &&) = default;
  Arena_Key & operator = (const Arena_Key &) = default;
  Arena_Key & operator = (Arena_Key &&) = default;
  bool operator < (const Arena_Key & other) const { return text < other.text; }
};

TEST(DynSetTreeArenaKeys, AKeyWhoseCopyThrowsTakesNoRoom)
{
  DynSetTree<Arena_Key> set(Arena_Bytes);
  const Arena_Key first(1), second(2);
  set.insert(first);

  Arena_Key::fail = true;
  for (int i = 0; i < Arena_Rounds; ++i)
    ASSERT_THROW(set.insert(second), std::runtime_error) << "attempt " << i;
  Arena_Key::fail = false;

  ASSERT_NO_THROW(set.insert(second));
  EXPECT_EQ(set.size(), 2u);
}

TEST(DynSetTreeArenaKeys, KeysThatOwnMemoryAreReleasedAndTheirRoomReused)
{
  DynSetTree<Arena_Key> set(Arena_Bytes);
  for (int i = 0; i < 500; ++i)
    {
      ASSERT_NO_THROW(set.insert(Arena_Key(i)));
      if (i >= 4)
        set.remove(Arena_Key(i - 4));
      if (i % 50 == 49)
        {
          set.empty();
          ASSERT_EQ(set.arena_allocated_size(), 0u);
        }
    }
}

TEST(DynSetTreeArenaKeys, AnExternalBufferIsReused)
{
  alignas(std::max_align_t) static char buffer[Arena_Bytes];
  DynSetTree<int> set(buffer + 1, Arena_Bytes - 1); // not aligned
  for (int i = 0; i < Arena_Rounds; ++i)
    {
      ASSERT_NO_THROW(set.insert(i));
      if (i >= 8)
        set.remove(i - 8);
    }
  set.empty();
  EXPECT_EQ(set.arena_allocated_size(), 0u);
}

// After a set has given its nodes to another one, emptying it and inserting
// again must not write over them. The sets that receive them have an arena
// too, and are destroyed before the set whose arena holds the nodes
template <class Set, class Transfer>
void check_given_nodes_survive(Transfer && transfer)
{
  constexpr size_t bytes = 1 << 16;
  Set lender(bytes), first(bytes), second(bytes);
  for (int i = 0; i < 10; ++i)
    lender.insert(i);

  transfer(lender, first, second);
  ASSERT_EQ(lender.size(), 0u);
  ASSERT_EQ(first.size() + second.size(), 10u);

  const auto reuse = [&lender]
  {
    for (int turn = 0; turn < 3; ++turn)
      {
        lender.empty();
        for (int i = 100; i < 120; ++i)
          lender.insert(i);
        for (int i = 100; i < 120; ++i)
          lender.remove(i);
        for (int i = 200; i < 220; ++i)
          lender.insert(i);
      }
  };
  const auto check = [&first, &second]
  {
    for (int i = 0; i < 10; ++i)
      ASSERT_TRUE(first.contains(i) or second.contains(i)) << "key " << i;
    ASSERT_TRUE(first.verify());
    ASSERT_TRUE(second.verify());
  };

  reuse();
  check();

  // A receiver that removes a node that is not its own must not reuse it
  for (Set * receiver : {&first, &second})
    if (not receiver->is_empty())
      {
        const int key = receiver->min();
        receiver->remove(key);
        receiver->insert(1000);
        lender.insert(300);
        EXPECT_TRUE(receiver->contains(1000));
        receiver->remove(1000);
        receiver->insert(key);
        lender.remove(300);
      }
  reuse();
  check();
}

// A receiver that has removed every node that it received no longer needs
// the set that gave them: its new nodes must be in its own arena
TEST(DynSetTreeArenaSplitPos, AReceiverDoesNotBuildInTheArenaOfAnother)
{
  using Set = DynSetTree<int, Treap_Rk>;
  constexpr size_t bytes = 1 << 16;
  Set first(bytes), second(bytes);
  {
    Set lender(bytes);
    for (int i = 0; i < 10; ++i)
      lender.insert(i);
    lender.split_pos(4, first, second);
    for (int i = 0; i < 10; ++i)
      (i < 5 ? first : second).remove(i);
    for (int i = 0; i < 20; ++i)
      first.insert(100 + i);
  } // the lender and its arena are destroyed here

  for (int i = 0; i < 20; ++i)
    EXPECT_TRUE(first.contains(100 + i));
  EXPECT_TRUE(first.verify());
}

// A join keeps every node and counts them right, also if dup already has a
// key that both sets hold, or if a set has it twice: with BinTree the node was
// lost, and the size counted it. Over every sequence of up to two insertions
// of the keys 0..2 in each of the three sets: 13 * 13 * 13 cases.
template <class Set>
class DynSetTreeJoins : public ::testing::Test {};

using JoinableTreeTypes = ::testing::Types<
  DynSetTree<int, BinTree>, DynSetTree<int, Treap>, DynSetTree<int, Treap_Rk>,
  DynSetTree<int, Rand_Tree>>;

TYPED_TEST_SUITE(DynSetTreeJoins, JoinableTreeTypes);

TYPED_TEST(DynSetTreeJoins, NoNodeIsLostWithRepeatedKeys)
{
  // the sequence of number s: the empty one, three of one key and nine of two
  const auto fill = [] (TypeParam & set, const int s, int (& times)[3])
  {
    const auto add = [&] (const int key)
    {
      set.insert_dup(key);
      ++times[key];
    };
    if (s >= 1 and s < 4)
      add(s - 1);
    else if (s >= 4)
      {
        add((s - 4) / 3);
        add((s - 4) % 3);
      }
  };
  const auto count = [] (const TypeParam & set, int (& times)[3])
  {
    size_t n = 0;
    set.for_each([&] (const int & key) { ++times[key]; ++n; });
    return n;
  };

  for (int a = 0; a < 13; ++a)
    for (int b = 0; b < 13; ++b)
      for (int d = 0; d < 13; ++d)
        {
          TypeParam set, other, dup;
          int united[3] = {0, 0, 0}, in_dup[3] = {0, 0, 0};
          fill(set, a, united);
          fill(other, b, united);
          fill(dup, d, in_dup);

          set.join(other, dup);

          int joined[3] = {0, 0, 0}, left[3] = {0, 0, 0};
          ASSERT_EQ(set.size(), count(set, joined)) << a << ' ' << b << ' ' << d;
          ASSERT_EQ(dup.size(), count(dup, left)) << a << ' ' << b << ' ' << d;
          ASSERT_TRUE(other.is_empty());
          for (int k = 0; k < 3; ++k)
            {
              ASSERT_EQ(joined[k] + left[k], united[k] + in_dup[k]) << a << ' ' << b << ' ' << d;
              ASSERT_EQ(joined[k] > 0, united[k] > 0) << a << ' ' << b << ' ' << d;
            }
        }
}

// join() and split_key() exist only on the randomized trees
template <class Set>
class DynSetTreeArenaJoins : public ::testing::Test {};

using JoinableArenaTreeTypes = ::testing::Types<
  DynSetTree<int, Treap>, DynSetTree<int, Treap_Rk>,
  DynSetTree<int, Rand_Tree>>;

TYPED_TEST_SUITE(DynSetTreeArenaJoins, JoinableArenaTreeTypes);

TYPED_TEST(DynSetTreeArenaJoins, GivenNodesSurviveAJoin)
{
  check_given_nodes_survive<TypeParam>(
    [] (auto & lender, auto & first, auto & second)
    { first.join(lender, second); });
}

// In a join(t, dup) of two sets with keys in common, the node of such a
// key that goes to dup may be the one of this, as Treap, Treap_Rk and
// Rand_Tree do: emptying this and filling it again must leave it in dup.
// The three sets are destroyed in the reverse order of their declaration,
// dup first
TYPED_TEST(DynSetTreeArenaJoins, TheDuplicatesSurviveWhenTheJoinedSetIsEmptied)
{
  constexpr size_t bytes = 1 << 16;
  TypeParam joined(bytes), other(bytes), dup(bytes);
  for (int i = 0; i < 10; ++i)
    joined.insert(i);
  for (int i = 5; i < 15; ++i)
    other.insert(i);
  joined.join(other, dup);
  ASSERT_EQ(joined.size(), 15u);
  ASSERT_EQ(dup.size(), 5u);

  for (int turn = 0; turn < 3; ++turn)
    {
      joined.empty();
      for (int i = 100; i < 140; ++i)
        joined.insert(i);
    }

  size_t count = 0;
  dup.for_each([&count] (const int & key)
               {
                 ++count;
                 EXPECT_TRUE(key >= 5 and key < 10) << "key " << key;
               });
  EXPECT_EQ(count, 5u);
  for (int i = 5; i < 10; ++i)
    EXPECT_TRUE(dup.contains(i)) << "key " << i;
  EXPECT_TRUE(dup.verify());
}

// A join without keys in common pins only the arena of t: emptying this
// gives its whole arena back
TYPED_TEST(DynSetTreeArenaJoins, AJoinWithoutDuplicatesLeavesTheArenaOfThisFree)
{
  constexpr size_t bytes = 1 << 16;
  TypeParam joined(bytes), other(bytes), dup(bytes);
  for (int i = 0; i < 10; ++i)
    joined.insert(i);
  for (int i = 10; i < 20; ++i)
    other.insert(i);
  joined.join(other, dup);
  ASSERT_EQ(joined.size(), 20u);
  ASSERT_EQ(dup.size(), 0u);

  joined.empty();
  EXPECT_EQ(joined.arena_allocated_size(), 0u);
}

TYPED_TEST(DynSetTreeArenaJoins, GivenNodesSurviveAJoinWithRepetitions)
{
  check_given_nodes_survive<TypeParam>(
    [] (auto & lender, auto & first, auto &) { first.join_dup(lender); });
}

// One set for the two parts of a split keeps one of them only, and its size is
// that of what it keeps. The arena has the nodes that no tree has any more
TYPED_TEST(DynSetTreeArenaJoins, OneSetForBothPartsOfASplitHasTheSizeOfItsTree)
{
  static constexpr size_t bytes = 1 << 16;
  const auto check = [] (const auto & split)
  {
    TypeParam whole(bytes), both(bytes);
    for (int i = 0; i < 10; ++i)
      whole.insert(2 * i);
    split(whole, both);
    size_t count = 0;
    both.for_each([&count] (const int &) { ++count; });
    EXPECT_EQ(both.size(), count);
    EXPECT_EQ(whole.size(), 0u);
  };

  check([] (auto & whole, auto & both) { EXPECT_TRUE(whole.split_key(5, both, both)); });
  check([] (auto & whole, auto & both) { whole.split_key_dup(5, both, both); });
  if constexpr (not std::is_same_v<TypeParam, DynSetTree<int, Treap>>) // it has no split_pos()
    check([] (auto & whole, auto & both) { whole.split_pos(2, both, both); });
}

TYPED_TEST(DynSetTreeArenaJoins, GivenNodesSurviveASplitByKey)
{
  check_given_nodes_survive<TypeParam>(
    [] (auto & lender, auto & l, auto & r)
    {
      lender.remove(5);
      ASSERT_TRUE(lender.split_key(5, l, r));
      r.insert(5);
    });
}

TYPED_TEST(DynSetTreeArenaJoins, GivenNodesSurviveASplitByKeyWithRepetitions)
{
  check_given_nodes_survive<TypeParam>(
    [] (auto & lender, auto & l, auto & r)
    { lender.split_key_dup(5, l, r); });
}

// split_pos() needs the ranks of the nodes
TEST(DynSetTreeArenaSplitPos, GivenNodesSurviveASplitByPosition)
{
  const auto split = [] (auto & lender, auto & l, auto & r)
  { lender.split_pos(4, l, r); };
  check_given_nodes_survive<DynSetTree<int, Treap_Rk>>(split);
  check_given_nodes_survive<DynSetTree<int, Rand_Tree>>(split);
}

} // namespace

// ============================================================================
// Operations by position over every set on a ranked tree
// ============================================================================

// position() and find_position() of DynSetSplayRkTree threw
// std::domain_error ("not supported by underlying tree") always, and so
// did select() of a constant one: the set called those members of its tree
// through a reference to const, and those of the splay tree are not const,
// since they splay.
namespace
{

// What a set of some of the keys 0, 2, ..., 10 must answer. The odd numbers
// from -1 to 11, and the even ones that the set does not have, are absent
// keys at every place of its order.
struct Ranked_Model
{
  static constexpr size_t Max_Keys = 6;

  bool in[Max_Keys] = {};
  int * addr[Max_Keys] = {}; // addr[k / 2]: where the set keeps k

  template <class Set>
  void insert(Set & set, const size_t j)
  {
    addr[j] = set.insert(static_cast<int>(2 * j));
    in[j] = true;
  }

  template <class Set>
  void remove(Set & set, const size_t j)
  {
    set.remove(static_cast<int>(2 * j));
    in[j] = false;
    addr[j] = nullptr;
  }

  // The addresses of the keys in another set with the same keys
  template <class Set>
  void readdress(Set & set)
  {
    for (size_t j = 0; j < Max_Keys; ++j)
      addr[j] = in[j] ? &set.find(static_cast<int>(2 * j)) : nullptr;
  }

  long size() const
  {
    long n = 0;
    for (const bool b : in)
      n += b;
    return n;
  }

  bool has(const int k) const
  {
    return k >= 0 and k % 2 == 0 and k < static_cast<int>(2 * Max_Keys)
           and in[k / 2];
  }

  // The number of keys of the set that go before `k` in its order
  template <class Compare>
  long rank(const Compare & cmp, const int k) const
  {
    long r = 0;
    for (size_t j = 0; j < Max_Keys; ++j)
      if (in[j] and cmp(static_cast<int>(2 * j), k))
        ++r;
    return r;
  }

  // Where the set keeps the key whose rank is `r`
  template <class Compare>
  const int * at_rank(const Compare & cmp, const long r) const
  {
    for (size_t j = 0; j < Max_Keys; ++j)
      if (in[j] and rank(cmp, static_cast<int>(2 * j)) == r)
        return addr[j];
    return nullptr;
  }
};

// Checks position(), find_position() and select() of `s`, a set or a
// constant one, for every key and every gap, against the model `m`
template <class S>
void check_ranked_ops(S & s, const Ranked_Model & m, const std::string & ctx)
{
  const auto cmp = s.key_comp();
  const long n = m.size();
  for (int k = -1; k <= static_cast<int>(2 * Ranked_Model::Max_Keys); ++k)
    {
      const long lt = m.rank(cmp, k);
      const auto [pos, p] = s.find_position(k);
      if (m.has(k))
        {
          EXPECT_EQ(s.position(k), lt) << ctx << ", key " << k;
          EXPECT_EQ(pos, lt) << ctx << ", key " << k;
          EXPECT_EQ(p, m.addr[k / 2]) << ctx << ", key " << k;
          EXPECT_EQ(&s.select(static_cast<size_t>(lt)), m.addr[k / 2])
            << ctx << ", rank " << lt;
          continue;
        }

      EXPECT_EQ(s.position(k), -1) << ctx << ", absent " << k;
      if (n == 0)
        {
          EXPECT_EQ(pos, 0) << ctx << ", absent " << k;
          EXPECT_EQ(p, nullptr) << ctx << ", absent " << k;
          continue;
        }

      // The position that it would have, its rank, and the key at that
      // position, the first one after it; before every key, -1 and the
      // first key, and after every key, the number of keys and the last
      // one. What the shape of the tree is does not change it
      EXPECT_EQ(pos, lt == 0 ? -1 : lt) << ctx << ", absent " << k;
      EXPECT_EQ(p, m.at_rank(cmp, lt < n ? lt : n - 1))
        << ctx << ", absent " << k << ": "
        << (p == nullptr ? std::string("no key") : std::to_string(*p));
    }
  EXPECT_THROW(s.select(static_cast<size_t>(n)), std::out_of_range) << ctx;
  EXPECT_EQ(s.size(), static_cast<size_t>(n)) << ctx;
  EXPECT_TRUE(s.verify()) << ctx;
}

template <class Set>
class DynSetRankedOps : public ::testing::Test
{
};

using RankedSetTypes = ::testing::Types<
  DynSetAvlRkTree<int>,
  DynSetRbRkTree<int>,
  DynSetTdRbRkTree<int>,
  DynSetHtdRbRkTree<int>,
  DynSetTreapRk<int>,
  DynSetRandTree<int>,
  DynSetSplayRkTree<int>,
  DynSetAvlRkTree<int, Aleph::greater<int>>,
  DynSetSplayRkTree<int, Aleph::greater<int>>>;
TYPED_TEST_SUITE(DynSetRankedOps, RankedSetTypes);

std::string order_text(const Array<size_t> & order)
{
  std::string s = "order";
  for (size_t i = 0; i < order.size(); ++i)
    s += " " + std::to_string(2 * order(i));
  return s;
}

// Every order of insertion of up to six keys, and then each removal in
// that order, with the operations on the set and on the constant set
// after each change. Over a splay tree each operation changes the shape
// of the tree, so that the next one runs on another shape.
TYPED_TEST(DynSetRankedOps, EveryInsertionOrderOfUpToSixKeys)
{
  for (size_t n = 0; n <= Ranked_Model::Max_Keys; ++n)
    {
      Array<size_t> order;
      for (size_t i = 0; i < n; ++i)
        order.append(i);
      size_t orders = 0, expected = 1;
      for (size_t i = 2; i <= n; ++i)
        expected *= i;
      do
        {
          ++orders;
          TypeParam set;
          const TypeParam & const_set = set;
          Ranked_Model m;
          const std::string ctx = order_text(order);
          for (size_t i = 0; i < n; ++i)
            m.insert(set, order(i));
          check_ranked_ops(set, m, ctx);
          check_ranked_ops(const_set, m, "constant, " + ctx);
          for (size_t i = 0; i < n; ++i)
            {
              m.remove(set, order(i));
              const std::string less = ctx + ", without "
                                       + std::to_string(2 * order(i));
              check_ranked_ops(set, m, less);
              check_ranked_ops(const_set, m, "constant, " + less);
            }
          if (::testing::Test::HasFailure())
            return;
        }
      while (next_permutation(order, Aleph::less<size_t>(), false));
      EXPECT_EQ(orders, expected) << n << " keys";
    }
}

// The operations answer on a set that was copied, assigned, moved, emptied
// and filled again
TYPED_TEST(DynSetRankedOps, OnCopiedMovedEmptiedAndRefilledSets)
{
  TypeParam set;
  Ranked_Model m;
  for (const size_t j : {3, 0, 5, 1, 4, 2})
    m.insert(set, j);
  m.remove(set, 4);
  check_ranked_ops(set, m, "original");

  TypeParam copy(set);
  Ranked_Model mc = m;
  mc.readdress(copy);
  check_ranked_ops(copy, mc, "copy");
  check_ranked_ops(set, m, "original after the copy");

  TypeParam assigned;
  assigned = copy;
  Ranked_Model ma = m;
  ma.readdress(assigned);
  check_ranked_ops(std::as_const(assigned), ma, "assigned");

  TypeParam moved(std::move(set));
  check_ranked_ops(moved, m, "moved"); // the nodes move with the tree
  check_ranked_ops(set, Ranked_Model(), "moved from");

  moved.empty();
  check_ranked_ops(moved, Ranked_Model(), "emptied");
  Ranked_Model mr;
  for (const size_t j : {2, 5, 0})
    mr.insert(moved, j);
  check_ranked_ops(moved, mr, "filled again");
  check_ranked_ops(std::as_const(moved), mr, "constant, filled again");
}

// A traversal visits every key in its order although each operation by
// position between two steps changes, over a splay tree, the shape of the
// tree
TYPED_TEST(DynSetRankedOps, ATraversalWithOperationsAtEachStep)
{
  TypeParam set;
  Ranked_Model m;
  for (const size_t j : {3, 0, 5, 1, 4, 2})
    m.insert(set, j);
  const auto cmp = set.key_comp();

  long i = 0;
  for (typename TypeParam::Iterator it(set); it.has_curr(); it.next(), ++i)
    {
      const int k = it.get_curr();
      EXPECT_EQ(m.rank(cmp, k), i) << "key " << k;
      EXPECT_EQ(set.position(k), i) << "key " << k;
      EXPECT_NE(std::as_const(set).find_position(k + 1).second, nullptr)
        << "key " << k;
      EXPECT_EQ(std::as_const(set).select(static_cast<size_t>(i)), k);
    }
  EXPECT_EQ(i, m.size());
}

// Every named set answers each operation by position that its tree has, on
// a set and on a constant one, and throws std::domain_error for each one
// that its tree does not have
template <class Set>
void check_the_ranked_ops_of_the_tree(const char * name)
{
  using Tree = typename Set::Tree_Type;
  constexpr bool has_select = requires (Tree & t) { t.select(size_t(0)); };
  constexpr bool has_position = requires (Tree & t, const int & k)
  { t.position(k); };
  constexpr bool has_find_position = requires (Tree & t, const int & k)
  { t.find_position(k); };
  constexpr bool has_remove_pos = requires (Tree & t)
  { t.remove_pos(size_t(0)); };
  constexpr bool has_split_pos = requires (Tree & t, Tree & l, Tree & r)
  { t.split_pos(size_t(0), l, r); };

  Set set;
  const Set & const_set = set;
  for (const int k : {20, 10, 30})
    set.insert(k);

  if constexpr (has_position)
    {
      EXPECT_EQ(set.position(20), 1) << name;
      EXPECT_EQ(const_set.position(30), 2) << name;
    }
  else
    {
      EXPECT_THROW(set.position(20), std::domain_error) << name;
      EXPECT_THROW(const_set.position(20), std::domain_error) << name;
    }

  if constexpr (has_find_position)
    {
      EXPECT_EQ(set.find_position(20).first, 1) << name;
      EXPECT_EQ(*const_set.find_position(30).second, 30) << name;
    }
  else
    {
      EXPECT_THROW(set.find_position(20), std::domain_error) << name;
      EXPECT_THROW(const_set.find_position(20), std::domain_error) << name;
    }

  if constexpr (has_select)
    {
      EXPECT_EQ(set.select(1), 20) << name;
      EXPECT_EQ(const_set.select(2), 30) << name;
    }
  else
    {
      EXPECT_THROW(set.select(1), std::domain_error) << name;
      EXPECT_THROW(const_set.select(1), std::domain_error) << name;
    }

  if constexpr (has_remove_pos)
    {
      EXPECT_EQ(set.remove_pos(1), 20) << name;
      set.insert(20);
    }
  else
    EXPECT_THROW(set.remove_pos(1), std::domain_error) << name;

  Set l, r;
  if constexpr (has_split_pos)
    {
      set.split_pos(0, l, r);
      EXPECT_EQ(l.size(), 1u) << name;
      EXPECT_EQ(r.size(), 2u) << name;
    }
  else
    EXPECT_THROW(set.split_pos(0, l, r), std::domain_error) << name;
}

TEST(DynSetTree, EveryNamedSetAnswersTheRankedOpsOfItsTree)
{
  check_the_ranked_ops_of_the_tree<DynSetBinTree<int>>("DynSetBinTree");
  check_the_ranked_ops_of_the_tree<DynSetAvlTree<int>>("DynSetAvlTree");
  check_the_ranked_ops_of_the_tree<DynSetSplayTree<int>>("DynSetSplayTree");
  check_the_ranked_ops_of_the_tree<DynSetSplayRkTree<int>>("DynSetSplayRkTree");
  check_the_ranked_ops_of_the_tree<DynSetRandTree<int>>("DynSetRandTree");
  check_the_ranked_ops_of_the_tree<DynSetTreap<int>>("DynSetTreap");
  check_the_ranked_ops_of_the_tree<DynSetTreapRk<int>>("DynSetTreapRk");
  check_the_ranked_ops_of_the_tree<DynSetAvlRkTree<int>>("DynSetAvlRkTree");
  check_the_ranked_ops_of_the_tree<DynSetRbTree<int>>("DynSetRbTree");
  check_the_ranked_ops_of_the_tree<DynSetTdRbTree<int>>("DynSetTdRbTree");
  check_the_ranked_ops_of_the_tree<DynSetRbRkTree<int>>("DynSetRbRkTree");
  check_the_ranked_ops_of_the_tree<DynSetTdRbRkTree<int>>("DynSetTdRbRkTree");
  check_the_ranked_ops_of_the_tree<DynSetHtdRbTree<int>>("DynSetHtdRbTree");
  check_the_ranked_ops_of_the_tree<DynSetHtdRbRkTree<int>>("DynSetHtdRbRkTree");
}

// A ranked tree with both forms of the operations by position, whose forms
// that are not const answer wrong: the set calls the const ones, as it did
// before it called those of the splay tree
template <typename Key, class Compare>
class Both_Forms_Rk_Tree : public Avl_Tree_Rk<Key, Compare>
{
  using Base = Avl_Tree_Rk<Key, Compare>;

public:
  using Base::Base;
  using typename Base::Node;
  using Base::position;
  using Base::find_position;
  using Base::select;

  std::pair<long, Node *> position(const Key &) { return {-2, nullptr}; }

  std::pair<long, Node *> find_position(const Key &) { return {-2, nullptr}; }

  Node * select(const size_t) { return std::as_const(*this).select(0); }
};

TEST(DynSetTree, CallsTheConstFormOfATreeThatHasBoth)
{
  DynSetTree<int, Both_Forms_Rk_Tree> set;
  for (const int k : {20, 10, 30})
    set.insert(k);
  const auto & const_set = set;

  EXPECT_EQ(set.position(30), 2);
  EXPECT_EQ(const_set.position(30), 2);
  EXPECT_EQ(set.find_position(30).first, 2);
  EXPECT_EQ(const_set.find_position(10).first, 0);
  EXPECT_EQ(const_set.select(2), 30);
}

} // namespace

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
