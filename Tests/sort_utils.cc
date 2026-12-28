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
 * @file sort_utils.cc
 * @brief Tests for Sort Utils
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>
#include <array>

#include <tpl_sort_utils.H>
#include <tpl_dynArray.H>
#include <tpl_array.H>
#include <tpl_dynList.H>
#include <tpl_dynDlist.H>
#include <tpl_dnode.H>

using namespace Aleph;
using namespace std;

namespace {

static_assert(CountingSortable<int>);
static_assert(CountingSortable<unsigned long long>);
static_assert(not CountingSortable<bool>);
static_assert(RadixSortable<int>);
static_assert(RadixSortable<unsigned long long>);
static_assert(not RadixSortable<bool>);

/**
 * @brief Constructs a DynArray<int> from an initializer list.
 *
 * @param xs Initializer list of integers to populate the DynArray, in the same order.
 * @return DynArray<int> A DynArray containing the elements of `xs` in the same order.
 */
static DynArray<int> make_dynarray(std::initializer_list<int> xs)
{
  DynArray<int> a;
  a.reserve(xs.size());
  size_t i = 0;
  for (const int x : xs)
    a(i++) = x;
  return a;
}

template <class Compare>
std::vector<size_t> stable_index_reference(const std::vector<int> &values,
                                           const Compare &cmp)
{
  std::vector<size_t> ref(values.size());
  for (size_t i = 0; i < ref.size(); ++i)
    ref[i] = i;

  std::stable_sort(ref.begin(), ref.end(),
                   [&values, &cmp](const size_t i, const size_t j)
  {
    return cmp(values[i], values[j]);
  });

  return ref;
}

template <class Index>
void expect_index_matches_reference(const Index &idx,
                                    const std::vector<size_t> &ref)
{
  ASSERT_EQ(idx.size(), ref.size());
  for (size_t i = 0; i < ref.size(); ++i)
    EXPECT_EQ(idx(i), ref[i]) << "position " << i;
}

template <class Compare>
void expect_stable_build_index_matches_reference_exhaustively(const Compare &cmp)
{
  constexpr size_t max_n = 7;
  constexpr size_t alphabet = 3;

  for (size_t n = 0; n <= max_n; ++n)
    {
      size_t cases = 1;
      for (size_t i = 0; i < n; ++i)
        cases *= alphabet;

      for (size_t code = 0; code < cases; ++code)
        {
          std::vector<int> values(n);
          size_t x = code;
          for (size_t i = 0; i < n; ++i)
            {
              values[i] = static_cast<int>(x % alphabet);
              x /= alphabet;
            }

          const auto idx = stable_build_index(values, cmp);
          const auto ref = stable_index_reference(values, cmp);
          expect_index_matches_reference(idx, ref);
        }
    }
}

static DynList<int> make_dynlist(std::initializer_list<int> xs)
{
  DynList<int> l;
  for (int x : xs)
    l.append(x);
  return l;
}

static DynDlist<int> make_dyndlist(std::initializer_list<int> xs)
{
  DynDlist<int> l;
  for (int x : xs)
    l.append(x);
  return l;
}

static Dnode<int> make_dnode_list(std::initializer_list<int> xs)
{
  Dnode<int> h;
  for (int x : xs)
    h.append(new Dnode<int>(x));
  return h;
}

/**
 * @brief Deletes every node in the Dnode<int> list referenced by `h`.
 *
 * Repeatedly removes the first element from `h` and deallocates it until `h` becomes empty.
 *
 * @param h Head of the Dnode<int> list to clear; becomes empty after the call.
 */
static void delete_all_nodes(Dnode<int> & h)
{
  while (not h.is_empty())
    delete h.remove_first_ne();
}

/**
 * @brief Sorts the elements of the DynArray in non-decreasing order in-place.
 *
 * @tparam T Element type stored in the DynArray.
 * @param a The DynArray to sort.
 */
template <typename T>
static void sort_dynarray(DynArray<T> & a)
{
  quicksort(a);
}

/**
 * @brief Verifies two DynArray instances have the same size and identical elements.
 *
 * Asserts that the arrays' sizes are equal, then checks element-wise equality for each index.
 *
 * @tparam T Element type stored in the DynArray.
 * @param a First array to compare.
 * @param b Second array to compare.
 *
 * @note If the sizes differ, the `ASSERT_EQ` will fail and abort the current test; element mismatches are reported with `EXPECT_EQ` for each differing index.
 */
template <typename T>
static void expect_same_dynarray(const DynArray<T> & a, const DynArray<T> & b)
{
  EXPECT_EQ(a.size(), b.size());
  if (a.size() != b.size())
    return;
  for (size_t i = 0; i < a.size(); ++i)
    EXPECT_EQ(a(i), b(i));
}

/**
 * @brief Collects the raw memory addresses of all nodes in a DynList and returns them in sorted order.
 *
 * @tparam T Element type stored in the list.
 * @param l The list whose node addresses will be collected.
 * @return DynArray<uintptr_t> A DynArray containing the node pointer values cast to `uintptr_t`, sorted in ascending order.
 */
template <typename T>
static DynArray<uintptr_t> dynlist_node_addresses(const DynList<T> & l)
{
  DynArray<uintptr_t> ret;
  ret.reserve(l.size());
  size_t i = 0;
  for (HTList::Iterator it(l); it.has_curr(); it.next())
    ret(i++) = reinterpret_cast<uintptr_t>(it.get_curr());
  sort_dynarray(ret);
  return ret;
}

/**
 * @brief Collects and returns the memory addresses of all nodes in a DynDlist.
 *
 * Traverses the list, captures each node pointer as an integer address, sorts the
 * collected addresses in ascending order, and returns them in a DynArray.
 *
 * @tparam T Element type stored in the list.
 * @param l The DynDlist to inspect.
 * @return DynArray<uintptr_t> Sorted array of node addresses contained in `l`.
 */
template <typename T>
static DynArray<uintptr_t> dyndlist_node_addresses(const DynDlist<T> & l)
{
  DynArray<uintptr_t> ret;
  ret.reserve(l.size());
  size_t i = 0;
  for (typename Dnode<T>::Iterator it(l); it.has_curr(); it.next())
    ret(i++) = reinterpret_cast<uintptr_t>(it.get_curr());
  sort_dynarray(ret);
  return ret;
}

TEST(SortUtilsSortedness, allows_equal)
{
  DynList<int> l = make_dynlist({1, 1, 2, 2, 3});
  EXPECT_TRUE(is_sorted(l));
  EXPECT_TRUE(test_sorted(l).first);
  EXPECT_TRUE(search_inversion(l).first);
}

TEST(SortUtilsSortedness, detects_inversion)
{
  DynList<int> l = make_dynlist({1, 3, 2, 4});
  EXPECT_FALSE(is_sorted(l));
  auto inv = search_inversion(l);
  EXPECT_FALSE(inv.first);
  EXPECT_EQ(inv.second, 2u);
}

TEST(SortUtilsSortedness, inversely_sorted)
{
  DynList<int> l = make_dynlist({5, 4, 4, 2, 1});
  EXPECT_TRUE(is_inversely_sorted(l));
  EXPECT_FALSE(is_sorted(l));
}

TEST(SortUtilsArraySorts, selection_sort_empty_and_single)
{
  int a0[1] = {0};
  selection_sort(a0, 0);
  selection_sort(a0, 1);
  EXPECT_EQ(a0[0], 0);
}

TEST(SortUtilsArraySorts, selection_sort_basic)
{
  int a[] = {3, 1, 2, 1, 0};
  selection_sort(a, sizeof(a) / sizeof(a[0]));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, insertion_sort_subrange)
{
  auto a = make_dynarray({10, 9, 3, 2, 1, 8, 7});
  // sort only [2..4] (3,2,1)
  insertion_sort(a, 2, 4);
  EXPECT_EQ(a(0), 10);
  EXPECT_EQ(a(1), 9);
  EXPECT_EQ(a(2), 1);
  EXPECT_EQ(a(3), 2);
  EXPECT_EQ(a(4), 3);
  EXPECT_EQ(a(5), 8);
  EXPECT_EQ(a(6), 7);
}

TEST(SortUtilsArraySorts, selection_sort_dynarray)
{
  auto a = make_dynarray({3, 1, 2, 1, 0});
  selection_sort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsArraySorts, selection_sort_dynarray_custom_compare_desc)
{
  auto a = make_dynarray({3, 1, 2, 1, 0});
  selection_sort(a, Aleph::greater<int>());
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_GE(a(i - 1), a(i));
}

TEST(SortUtilsArraySorts, bubble_sort_dynarray)
{
  auto a = make_dynarray({3, 1, 2, 1, 0});
  bubble_sort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsArraySorts, bubble_sort_dynarray_already_sorted_with_duplicates)
{
  auto a = make_dynarray({0, 0, 1, 1, 2, 2});
  bubble_sort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
  EXPECT_EQ(a(0), 0);
  EXPECT_EQ(a(5), 2);
}

static bool is_min_heap(const DynArray<int> & a, size_t n)
{
  if (n <= 1)
    return true;

  for (size_t child = 2; child <= n; ++child)
    {
      size_t parent = child / 2;
      if (a(parent - 1) > a(child - 1))
        return false;
    }
  return true;
}

TEST(SortUtilsHelpers, select_pivot_op_dynarray_median_of_three)
{
  auto a = make_dynarray({5, 99, 0, 99, 99, 3, 99});
  // l=0 => 5, m=3 => 99, r=6 => 99 => median is 99 => either m or r
  std::ptrdiff_t p = select_pivot_op<int>(a, 0, 6);
  EXPECT_TRUE(p == 3 || p == 6);

  auto b = make_dynarray({10, 99, 5, 99, 99, 99, 0});
  // l=0 => 10, m=3 => 99, r=6 => 0 => median is 10 => l
  EXPECT_EQ(select_pivot_op<int>(b, 0, 6), 0);

  auto c = make_dynarray({0, 99, 99, 5, 99, 99, 10});
  // l=0 => 0, m=3 => 5, r=6 => 10 => median is 5 => m
  EXPECT_EQ(select_pivot_op<int>(c, 0, 6), 3);
}

TEST(SortUtilsHelpers, select_pivot_op_array_small_range_returns_r)
{
  Array<int> a;
  for (int x : {5, 4, 3, 2, 1, 0})
    a.append(x);

  // r - l <= 5 => returns r
  EXPECT_EQ(select_pivot_op<int>(a, 0, 5), 5);
}

TEST(SortUtilsHelpers, partition_op_dynarray_invariants)
{
  auto a = make_dynarray({4, 1, 3, 2, 0, 2});
  std::vector<int> before;
  before.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    before.push_back(a(i));

  std::ptrdiff_t p = partition_op<int>(a, 0, static_cast<std::ptrdiff_t>(a.size() - 1));
  ASSERT_GE(p, 0);
  ASSERT_LT(static_cast<size_t>(p), a.size());

  const int pivot = a(p);
  for (std::ptrdiff_t i = 0; i < p; ++i)
    ASSERT_FALSE(Aleph::less<int>()(pivot, a(i)));
  for (std::ptrdiff_t i = p + 1; i < static_cast<std::ptrdiff_t>(a.size()); ++i)
    ASSERT_FALSE(Aleph::less<int>()(a(i), pivot));

  std::vector<int> after;
  after.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    after.push_back(a(i));
  std::sort(before.begin(), before.end());
  std::sort(after.begin(), after.end());
  EXPECT_EQ(before, after);
}

TEST(SortUtilsHelpers, partition_op_array_invariants)
{
  Array<int> a;
  for (int x : {4, 1, 3, 2, 0, 2})
    a.append(x);

  std::vector<int> before;
  before.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    before.push_back(a(i));

  std::ptrdiff_t p = partition_op<int>(a, 0, static_cast<std::ptrdiff_t>(a.size() - 1));
  ASSERT_GE(p, 0);
  ASSERT_LT(static_cast<size_t>(p), a.size());

  const int pivot = a(p);
  for (std::ptrdiff_t i = 0; i < p; ++i)
    ASSERT_FALSE(Aleph::less<int>()(pivot, a(i)));
  for (std::ptrdiff_t i = p + 1; i < static_cast<std::ptrdiff_t>(a.size()); ++i)
    ASSERT_FALSE(Aleph::less<int>()(a(i), pivot));

  std::vector<int> after;
  after.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    after.push_back(a(i));
  std::sort(before.begin(), before.end());
  std::sort(after.begin(), after.end());
  EXPECT_EQ(before, after);
}

TEST(SortUtilsHelpers, __random_select_dynarray_and_array)
{
  {
    auto a = make_dynarray({4, 1, 3, 2, 0, 2});
    auto expected = std::vector<int>{4, 1, 3, 2, 0, 2};
    std::sort(expected.begin(), expected.end());
    EXPECT_EQ((Aleph::__random_select<int, Aleph::less<int>>(a, 0, 0, 5)), expected[0]);
    EXPECT_EQ((Aleph::__random_select<int, Aleph::less<int>>(a, 3, 0, 5)), expected[3]);
    EXPECT_EQ((Aleph::__random_select<int, Aleph::less<int>>(a, 5, 0, 5)), expected[5]);
  }

  {
    Array<int> a;
    for (int x : {4, 1, 3, 2, 0, 2})
      a.append(x);
    auto expected = std::vector<int>{4, 1, 3, 2, 0, 2};
    std::sort(expected.begin(), expected.end());
    EXPECT_EQ((Aleph::__random_select<int, Aleph::less<int>>(a, 0, 0, 5)), expected[0]);
    EXPECT_EQ((Aleph::__random_select<int, Aleph::less<int>>(a, 3, 0, 5)), expected[3]);
    EXPECT_EQ((Aleph::__random_select<int, Aleph::less<int>>(a, 5, 0, 5)), expected[5]);
  }
}

TEST(SortUtilsHelpers, back_index_and_negate_compare)
{
  EXPECT_EQ(back_index(10), 9);

  auto nc = Negate_Compare<int, Aleph::less<int>>(Aleph::less<int>());
  EXPECT_TRUE(nc(2, 1));
  EXPECT_FALSE(nc(1, 2));
}

TEST(SortUtilsHelpers, select_pivot_and_partition_raw)
{
  int a[] = {4, 1, 3, 2, 0, 2};
  Aleph::less<int> cmp;
  std::ptrdiff_t p = select_pivot<int, Aleph::less<int>>(a, 0, 5, cmp);
  EXPECT_GE(p, 0);
  EXPECT_LE(p, 5);

  std::ptrdiff_t q = partition<int, Aleph::less<int>>(a, 0, 5, cmp);
  EXPECT_GE(q, 0);
  EXPECT_LE(q, 5);
}

TEST(SortUtilsHelpers, merge_raw_partitions)
{
  // [0..2] and [3..5] are already sorted
  int a[] = {0, 2, 4, 1, 3, 5};
  merge(a, 0, 2, 5, Aleph::less<int>());
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsHelpers, push2_fixedstack)
{
  FixedStack<int> st(10);
  push2(st, 1, 2);
  EXPECT_EQ(st.pop(), 1);
  EXPECT_EQ(st.pop(), 2);
  EXPECT_TRUE(st.is_empty());
}

TEST(SortUtilsHelpers, quicksort_no_tail_pointer)
{
  int a[] = {5, 4, 3, 2, 1, 0, 0, 9};
  quicksort_no_tail(a, 0, static_cast<int>((sizeof(a) / sizeof(a[0])) - 1));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsHelpers, compare_tnode_direct)
{
  Snodenc<int> n1(1), n2(2);
  auto cmp = Compare_Tnode<Slinknc, Snodenc, int, Aleph::less<int>>(Aleph::less<int>());
  EXPECT_TRUE(cmp(static_cast<Slinknc *>(&n1), static_cast<Slinknc *>(&n2)));
  EXPECT_TRUE(cmp(static_cast<Slinknc *>(&n1), 5));
}

TEST(SortUtilsHelpers, insert_sorted_dlink_and_list_insertion_sort)
{
  Dnode<int> h;
  Dlink & base = static_cast<Dlink &>(h);

  auto * n2 = new Dnode<int>(2);
  auto * n0 = new Dnode<int>(0);
  auto * n1 = new Dnode<int>(1);

  using Cmp = Compare_Dnode<int, Aleph::less<int>>;
  Cmp cmp{Aleph::less<int>()};

  insert_sorted<Cmp>(base, n2, cmp);
  insert_sorted<Cmp>(base, n0, cmp);
  insert_sorted<Cmp>(base, n1, cmp);
  EXPECT_EQ(search_extreme<int>(h, Aleph::less<int>())->get_data(), 0);

  // list_insertion_sort on Dlink
  Dnode<int> h2 = make_dnode_list({3, 1, 2, 0});
  Dlink & base2 = static_cast<Dlink &>(h2);
  list_insertion_sort<Dlink, Cmp>(base2, cmp);
  EXPECT_EQ(search_extreme<int>(h2, Aleph::less<int>())->get_data(), 0);

  delete_all_nodes(h);
  delete_all_nodes(h2);
}

TEST(SortUtilsHelpers, insert_sorted_htlist_and_list_insertion_sort)
{
  DynList<int> l;
  l.append(0);
  l.append(2);

  auto * node = new Snodenc<int>(1);
  Compare_Snodenc<int, Aleph::less<int>> cmp{Aleph::less<int>()};
  insert_sorted(l, static_cast<Slinknc *>(node), cmp);
  EXPECT_TRUE(is_sorted(l));

  DynList<int> l2;
  for (int x : {3, 1, 2, 0})
    l2.append(x);
  list_insertion_sort<HTList, Compare_Snodenc<int, Aleph::less<int>>>(
    static_cast<HTList &>(l2), cmp);
  EXPECT_TRUE(is_sorted(l2));
}

TEST(SortUtilsHelpers, dlink_random_search_and_dlink_random_select)
{
  auto h = make_dnode_list({4, 1, 3, 2, 0, 2});
  Dlink & base = static_cast<Dlink &>(h);

  using Cmp = Compare_Dnode<int, Aleph::less<int>>;
  Cmp cmp{Aleph::less<int>()};

  auto * found = dlink_random_search(base, 3, cmp);
  ASSERT_NE(found, nullptr);
  EXPECT_EQ(found->get_data(), 3);

  auto * sel = dlink_random_select(base, 0, cmp);
  ASSERT_NE(sel, nullptr);
  EXPECT_EQ(static_cast<Dnode<int> *>(sel)->get_data(), 0);

  delete_all_nodes(h);
}

TEST(SortUtilsHelpers, binindex_explicit)
{
  const auto a = make_dynarray({0, 1, 1, 1, 2, 3});
  EXPECT_EQ(binindex(a, 2), 4);
}

TEST(SortUtilsHelpers, __random_select_raw_pointer)
{
  int a[] = {4, 1, 3, 2, 0, 2};
  std::vector<int> expected(std::begin(a), std::end(a));
  std::sort(expected.begin(), expected.end());

  Aleph::less<int> cmp;
  EXPECT_EQ((Aleph::__random_select<int, Aleph::less<int>>(a, 0, 0, 5, cmp)), expected[0]);
  EXPECT_EQ((Aleph::__random_select<int, Aleph::less<int>>(a, 3, 0, 5, cmp)), expected[3]);
  EXPECT_EQ((Aleph::__random_select<int, Aleph::less<int>>(a, 5, 0, 5, cmp)), expected[5]);
}

TEST(SortUtilsHelpers, sift_up_and_sift_down_restore_min_heap)
{
  Aleph::less<int> cmp;

  // sift_up: insert new element at end and bubble up
  {
    DynArray<int> a;
    a.reserve(4);
    a(0) = 1;
    a(1) = 3;
    a(2) = 5;
    a(3) = 0;
    sift_up<int, Aleph::less<int>>(a, 4, cmp);
    EXPECT_TRUE(is_min_heap(a, 4));
  }

  // sift_down: restore heap after root replaced
  {
    DynArray<int> a;
    a.reserve(4);
    a(0) = 3;
    a(1) = 1;
    a(2) = 2;
    a(3) = 0; // outside heap when n=3
    sift_down<int, Aleph::less<int>>(a, 3, cmp);
    EXPECT_TRUE(is_min_heap(a, 3));
  }
}

TEST(SortUtilsArraySorts, mergesort_pointer)
{
  int a[] = {5, 4, 3, 2, 1, 0, 0, 9};
  mergesort(a, 0, static_cast<int>((sizeof(a) / sizeof(a[0])) - 1));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, quicksort_pointer)
{
  int a[] = {5, 4, 3, 2, 1, 0, 0, 9};
  quicksort(a, 0, static_cast<int>((sizeof(a) / sizeof(a[0])) - 1));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, quicksort_rec_pointer)
{
  int a[] = {5, 4, 3, 2, 1, 0, 0, 9};
  quicksort_rec(a, 0, static_cast<int>((sizeof(a) / sizeof(a[0])) - 1));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, quicksort_rec_min_pointer)
{
  int a[] = {5, 4, 3, 2, 1, 0, 0, 9};
  quicksort_rec_min(a, 0, static_cast<int>((sizeof(a) / sizeof(a[0])) - 1));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, quicksort_insertion_pointer)
{
  int a[] = {9, 1, 8, 2, 7, 3, 6, 4, 5, 0};
  quicksort_insertion(a, 0, static_cast<int>((sizeof(a) / sizeof(a[0])) - 1));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));

  int b[] = {2, 1};
  quicksort_insertion(b, 0, 1);
  EXPECT_TRUE(std::is_sorted(std::begin(b), std::end(b)));
}

// Introsort tests - hybrid algorithm with O(n log n) guaranteed
TEST(SortUtilsArraySorts, introsort_pointer_basic)
{
  int a[] = {5, 4, 3, 2, 1, 0, 0, 9};
  introsort(a, 0L, static_cast<long>((sizeof(a) / sizeof(a[0])) - 1));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, introsort_pointer_convenience)
{
  int a[] = {9, 1, 8, 2, 7, 3, 6, 4, 5, 0};
  introsort(a, sizeof(a) / sizeof(a[0]));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, introsort_pointer_custom_compare)
{
  int a[] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  introsort(a, 0L, 8L, std::greater<int>());
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a), std::greater<int>()));
}

TEST(SortUtilsArraySorts, introsort_dynarray)
{
  auto a = make_dynarray({4, 1, 3, 2, 0, 2});
  introsort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsArraySorts, introsort_empty_and_single)
{
  // Empty array
  int empty[] = {0};
  introsort(empty, 0);
  EXPECT_EQ(empty[0], 0);

  // Single element
  int single[] = {42};
  introsort(single, 1);
  EXPECT_EQ(single[0], 42);

  // Empty DynArray
  DynArray<int> da;
  EXPECT_NO_THROW(introsort(da));
}

TEST(SortUtilsArraySorts, introsort_already_sorted)
{
  int a[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
  introsort(a, sizeof(a) / sizeof(a[0]));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, introsort_reverse_sorted)
{
  int a[] = {10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
  introsort(a, sizeof(a) / sizeof(a[0]));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, introsort_all_equal)
{
  int a[] = {5, 5, 5, 5, 5, 5, 5, 5, 5, 5};
  introsort(a, sizeof(a) / sizeof(a[0]));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, introsort_large_array_forces_heapsort)
{
  // Create an array large enough that might trigger heapsort fallback
  // This tests the depth limit mechanism
  const size_t n = 10000;
  std::vector<int> v(n);
  for (size_t i = 0; i < n; ++i)
    v[i] = static_cast<int>(n - i); // Reverse sorted (worst case for quicksort)

  introsort(v.data(), n);
  EXPECT_TRUE(std::is_sorted(v.begin(), v.end()));
}

TEST(SortUtilsArraySorts, introsort_dynarray_large)
{
  // Test with larger DynArray
  const size_t n = 5000;
  DynArray<int> a;
  a.reserve(n);
  for (size_t i = 0; i < n; ++i)
    a(i) = static_cast<int>(n - i); // Reverse sorted

  introsort(a);
  for (size_t i = 1; i < n; ++i)
    ASSERT_LE(a(i - 1), a(i)) << "Failed at index " << i;
}

// Introsort with STL-style pointer interface (begin, end)
TEST(SortUtilsArraySorts, introsort_pointer_begin_end)
{
  int a[] = {9, 1, 8, 2, 7, 3, 6, 4, 5, 0};
  introsort(a, a + 10);  // STL-style: introsort(begin, end)
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsArraySorts, introsort_pointer_begin_end_partial)
{
  int a[] = {9, 1, 8, 2, 7, 3, 6, 4, 5, 0};
  // Sort only middle portion [2, 7)
  introsort(a + 2, a + 7);
  // Elements 0,1 unchanged, 2-6 sorted, 7-9 unchanged
  EXPECT_EQ(a[0], 9);
  EXPECT_EQ(a[1], 1);
  EXPECT_TRUE(std::is_sorted(a + 2, a + 7));
  EXPECT_EQ(a[7], 4);
}

TEST(SortUtilsArraySorts, introsort_pointer_begin_end_custom_compare)
{
  int a[] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  introsort(a, a + 9, std::greater<int>());
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a), std::greater<int>()));
}

TEST(SortUtilsArraySorts, introsort_pointer_begin_end_empty)
{
  int a[] = {42};
  // Empty range - should not crash
  introsort(a, a);
  EXPECT_EQ(a[0], 42);  // Unchanged
}

// Introsort for Array<T> container
TEST(SortUtilsArraySorts, introsort_array_container)
{
  Array<int> arr;
  arr.append(5);
  arr.append(2);
  arr.append(8);
  arr.append(1);
  arr.append(9);
  arr.append(3);

  introsort(arr);

  for (size_t i = 1; i < arr.size(); ++i)
    ASSERT_LE(arr(i - 1), arr(i));
}

TEST(SortUtilsArraySorts, introsort_array_container_custom_compare)
{
  Array<int> arr;
  for (int i = 1; i <= 10; ++i)
    arr.append(i);

  introsort(arr, std::greater<int>());

  for (size_t i = 1; i < arr.size(); ++i)
    ASSERT_GE(arr(i - 1), arr(i));  // Descending order
}

TEST(SortUtilsArraySorts, introsort_array_container_empty)
{
  Array<int> arr;
  EXPECT_NO_THROW(introsort(arr));
  EXPECT_TRUE(arr.is_empty());
}

TEST(SortUtilsArraySorts, introsort_array_container_single)
{
  Array<int> arr;
  arr.append(42);
  introsort(arr);
  EXPECT_EQ(arr.size(), 1u);
  EXPECT_EQ(arr(0), 42);
}

TEST(SortUtilsArraySorts, introsort_array_container_large)
{
  const size_t n = 5000;
  auto arr = Array<int>::create_reserved(n);
  for (size_t i = 0; i < n; ++i)
    arr.append(static_cast<int>(n - i));  // Reverse sorted

  introsort(arr);

  for (size_t i = 1; i < n; ++i)
    ASSERT_LE(arr(i - 1), arr(i)) << "Failed at index " << i;
}

// introsort() is pattern-defeating quicksort. These tests cover the
// patterns that it detects, the sizes around its thresholds (24 items,
// blocks of 64, 128 for the median of nine), its two partitions, its two
// ways of reading the pivot (a copy of a trivially copyable item, and a
// reference to the others), and what a comparison that throws leaves

namespace
{
  // n keys with the named pattern
  vector<int> pdq_keys(const string & pattern, const size_t n, const unsigned seed)
  {
    mt19937 rng(seed);
    vector<int> keys(n);
    const int m = static_cast<int>(n);
    for (int i = 0; i < m; ++i)
      if (pattern == "random")
        keys[i] = static_cast<int>(rng() % (n + 1));
      else if (pattern == "few")
        keys[i] = static_cast<int>(rng() % 4);
      else if (pattern == "equal")
        keys[i] = 7;
      else if (pattern == "reversed")
        keys[i] = m - i;
      else if (pattern == "organ")
        keys[i] = i < m / 2 ? i : m - i;
      else if (pattern == "sawtooth")
        keys[i] = i % 17;
      else  // sorted, or nearly
        keys[i] = i;
    if (pattern == "nearly")  // sorted, with a few items swapped
      for (size_t k = 0; n > 1 and k < n / 50 + 1; ++k)
        {
          const size_t x = rng() % n;
          const size_t y = rng() % n;
          std::swap(keys[x], keys[y]);
        }
    return keys;
  }

  const vector<string> pdq_patterns = {"random", "few", "equal", "sorted", "reversed",
                                       "organ", "sawtooth", "nearly"};

  const vector<size_t> pdq_sizes = {0, 1, 2, 3, 5, 23, 24, 25, 63, 64, 65, 127, 128, 129,
                                    130, 200, 1000, 5000, 40000};

  // The comparison throws at each of the comparisons of a sort of items,
  // in steps, and the items must stay in the array
  template <typename T>
  void introsort_keeps_the_items(const vector<T> & items)
  {
    size_t total = 0;  // the comparisons of a sort that does not throw
    {
      auto a = items;
      introsort(a.data(), a.size(), [&total](const T & x, const T & y)
        {
          ++total;
          return x < y;
        });
    }
    auto expected = items;
    std::sort(expected.begin(), expected.end());
    for (size_t k = 1; k <= total; k += std::max<size_t>(1, total / 400))
      {
        auto a = items;
        size_t count = 0;
        auto cmp = [&count, k](const T & x, const T & y)
        {
          if (++count == k)
            throw runtime_error("comparison failed");
          return x < y;
        };
        EXPECT_THROW(introsort(a.data(), a.size(), cmp), runtime_error);
        std::sort(a.begin(), a.end());
        ASSERT_EQ(a, expected) << "at comparison " << k;
      }
  }
}

TEST(SortUtilsArraySorts, introsort_gives_the_order_of_std_sort_on_every_pattern)
{
  for (const auto & pattern : pdq_patterns)
    for (const size_t n : pdq_sizes)
      {
        auto a = pdq_keys(pattern, n, 1);
        auto expected = a;
        std::sort(expected.begin(), expected.end());
        introsort(a.data(), n);
        ASSERT_EQ(a, expected) << pattern << ", " << n << " items";

        auto d = pdq_keys(pattern, n, 1);
        std::sort(expected.begin(), expected.end(), std::greater<int>());
        introsort(d.data(), n, std::greater<int>());
        ASSERT_EQ(d, expected) << pattern << ", " << n << " items, descending";
      }
}

TEST(SortUtilsArraySorts, introsort_sorts_pointers_by_their_targets)
{
  for (const auto & pattern : pdq_patterns)
    for (const size_t n : pdq_sizes)
      {
        const auto keys = pdq_keys(pattern, n, 2);
        vector<const int *> p(n);
        for (size_t i = 0; i < n; ++i)
          p[i] = &keys[i];
        introsort(p.data(), n, [](const int * x, const int * y) { return *x < *y; });

        auto expected = keys;
        std::sort(expected.begin(), expected.end());
        for (size_t i = 0; i < n; ++i)
          ASSERT_EQ(*p[i], expected[i]) << pattern << ", " << n << " items";
        std::sort(p.begin(), p.end());  // by address: each key once
        for (size_t i = 0; i < n; ++i)
          ASSERT_EQ(p[i], &keys[i]) << pattern << ", " << n << " items";
      }
}

TEST(SortUtilsArraySorts, introsort_sorts_strings)
{
  for (const auto & pattern : pdq_patterns)
    for (const size_t n : {size_t(0), size_t(1), size_t(24), size_t(129), size_t(1000),
                           size_t(5000)})
      {
        vector<string> a;
        for (const int k : pdq_keys(pattern, n, 3))
          a.push_back(to_string(k));  // in the order of strings, not of numbers
        auto expected = a;
        std::sort(expected.begin(), expected.end());
        introsort(a.data(), n);
        ASSERT_EQ(a, expected) << pattern << ", " << n << " items";
      }
}

TEST(SortUtilsArraySorts, introsort_sorts_items_that_can_only_move)
{
  vector<unique_ptr<int>> a;
  vector<int *> items;
  for (const int k : pdq_keys("random", 3000, 4))
    {
      a.push_back(make_unique<int>(k));
      items.push_back(a.back().get());
    }
  introsort(a.data(), a.size(),
            [](const unique_ptr<int> & x, const unique_ptr<int> & y) { return *x < *y; });
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(*a[i - 1], *a[i]);

  vector<int *> sorted_items;
  for (const auto & p : a)
    sorted_items.push_back(p.get());
  std::sort(items.begin(), items.end());
  std::sort(sorted_items.begin(), sorted_items.end());
  EXPECT_EQ(sorted_items, items);
}

TEST(SortUtilsArraySorts, introsort_sorts_only_its_range)
{
  for (const size_t n : {size_t(24), size_t(200), size_t(5000)})
    {
      auto keys = pdq_keys("random", n, 5);
      vector<int> a(n + 20, numeric_limits<int>::max());  // the items before the range
      for (size_t i = n + 10; i < n + 20; ++i)
        a[i] = numeric_limits<int>::min();  // and those after it
      std::copy(keys.begin(), keys.end(), a.begin() + 10);
      introsort(a.data(), 10L, static_cast<long>(n + 9));

      std::sort(keys.begin(), keys.end());
      EXPECT_TRUE(std::equal(keys.begin(), keys.end(), a.begin() + 10)) << n << " items";
      for (size_t i = 0; i < 10; ++i)
        {
          EXPECT_EQ(a[i], numeric_limits<int>::max());
          EXPECT_EQ(a[n + 10 + i], numeric_limits<int>::min());
        }
    }
}

// A sorted range, one in descending order and one of equal items take a
// linear number of comparisons
TEST(SortUtilsArraySorts, introsort_takes_linear_comparisons_on_ordered_ranges)
{
  const size_t n = 100000;
  for (const string pattern : {"sorted", "reversed", "equal"})
    {
      auto a = pdq_keys(pattern, n, 6);
      size_t comparisons = 0;
      introsort(a.data(), n, [&comparisons](const int x, const int y)
        {
          ++comparisons;
          return x < y;
        });
      EXPECT_TRUE(std::is_sorted(a.begin(), a.end())) << pattern;
      EXPECT_LE(comparisons, 4 * n) << pattern;
    }
}

// McIlroy's adversary ("A Killer Adversary for Quicksort", 1999) gives the
// items their values while the sort compares them, so that each partition
// is as unbalanced as it can be: a plain quicksort takes a quadratic
// number of comparisons, and introsort() must stay in O(n log n)
TEST(SortUtilsArraySorts, introsort_bounds_the_comparisons_of_a_killer_adversary)
{
  const int n = 20000;
  const int gas = n;  // the value of an item not frozen yet, above all others
  vector<int> value(n, gas);
  int frozen = 0, candidate = 0;
  size_t comparisons = 0;
  auto cmp = [&](const int x, const int y)
  {
    ++comparisons;
    if (value[x] == gas and value[y] == gas)
      value[x == candidate ? x : y] = frozen++;
    if (value[x] == gas)
      candidate = x;
    else if (value[y] == gas)
      candidate = y;
    return value[x] < value[y];
  };
  vector<int> items(n);
  for (int i = 0; i < n; ++i)
    items[i] = i;
  introsort(items.data(), items.size(), cmp);

  for (int i = 1; i < n; ++i)
    ASSERT_LE(value[items[i - 1]], value[items[i]]);
  EXPECT_LE(comparisons, static_cast<size_t>(3 * n * std::log2(n)));
}

// If a comparison throws, the array keeps its items: those read through a
// copy of the pivot (int) and those read through a reference (string)
TEST(SortUtilsArraySorts, introsort_keeps_the_items_if_the_comparison_throws)
{
  for (const string pattern : {"random", "few", "sorted", "reversed", "organ", "nearly"})
    {
      const auto keys = pdq_keys(pattern, 600, 7);
      introsort_keeps_the_items(keys);
      vector<string> strings;
      for (const int k : keys)
        strings.push_back(to_string(k));
      introsort_keeps_the_items(strings);
    }
}

// The heapsorts compare through Inversed_Compare, whose call was noexcept:
// a comparator that threw ended the program, also in the heapsort to which
// introsort() falls back. McIlroy's adversary ("A killer adversary for
// quicksort", 1999) decides the values as the sort compares them, so that
// the pivot is always among the least items and introsort() reaches its
// heapsort; the comparison throws at each of its comparisons, in steps
TEST(SortUtilsArraySorts, heapsorts_let_a_throwing_comparison_through)
{
  constexpr size_t n = 600;
  size_t count = 0, fail_at = 0;
  auto tick = [&count, &fail_at]
  {
    if (++count == fail_at)
      throw runtime_error("comparison failed");
  };

  vector<int> val;
  int solid = 0, candidate = 0;
  const int gas = static_cast<int>(n);
  auto adversary = [&](const int x, const int y)
  {
    tick();
    if (val[x] == gas and val[y] == gas)
      val[x == candidate ? x : y] = solid++;
    if (val[x] == gas)
      candidate = x;
    else if (val[y] == gas)
      candidate = y;
    return val[x] < val[y];
  };
  auto sort_against_the_adversary = [&](const size_t k)
  {
    count = 0;
    fail_at = k;
    val.assign(n, gas);
    solid = candidate = 0;
    vector<int> a(n);
    for (size_t i = 0; i < n; ++i)
      a[i] = static_cast<int>(i);
    try
      {
        introsort(a.data(), a.size(), adversary);
      }
    catch (const runtime_error &)
      {
        std::sort(a.begin(), a.end());
        for (size_t i = 0; i < n; ++i)
          if (a[i] != static_cast<int>(i))
            return false;
        return true;
      }
    return false;
  };

  (void) sort_against_the_adversary(0);
  const size_t total = count;
  for (size_t k = 1; k <= total; k += std::max<size_t>(1, total / 2000))
    ASSERT_TRUE(sort_against_the_adversary(k)) << "at comparison " << k << " of " << total;

  auto throwing_less = [&tick](const int x, const int y)
  {
    tick();
    return x < y;
  };
  for (auto sort : {+[](int * a, size_t m, const decltype(throwing_less) & c) { heapsort(a, m, c); },
                    +[](int * a, size_t m, const decltype(throwing_less) & c) { faster_heapsort(a, m, c); }})
    for (const size_t k : {size_t(1), size_t(50), size_t(500)})
      {
        vector<int> a = pdq_keys("random", 200, 3);
        count = 0;
        fail_at = k;
        EXPECT_THROW(sort(a.data(), a.size(), throwing_less), runtime_error) << "at comparison " << k;
      }
}

TEST(SortUtilsArraySorts, heapsort_dynarray)
{
  auto a = make_dynarray({4, 1, 3, 2, 0, 2});
  heapsort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsArraySorts, quicksort_op_dynarray)
{
  auto a = make_dynarray({4, 1, 3, 2, 0, 2});
  quicksort_op(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsArraySorts, quicksort_op_empty)
{
  DynArray<int> a;
  EXPECT_NO_THROW(quicksort_op(a));
  EXPECT_TRUE(a.is_empty());
}

TEST(SortUtilsArraySorts, shellsort_dynarray)
{
  auto a = make_dynarray({9, 1, 8, 2, 7, 3, 6, 4, 5, 0});
  shellsort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsArraySorts, quicksort_dynarray)
{
  auto a = make_dynarray({4, 1, 3, 2, 0, 2});
  quicksort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsArraySorts, quicksort_rec_dynarray)
{
  auto a = make_dynarray({4, 1, 3, 2, 0, 2});
  quicksort_rec(a, 0, static_cast<long>(a.size() - 1));
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

// The sorts of a DynArray take as their pivot the median of the first,
// the middle and the last items: with the last item alone, a sorted or a
// reversed array made quicksort() and quicksort_rec() quadratic and sent
// introsort() to heapsort, and quicksort_op(), which moved the median
// alone to the last place, was quadratic on a reversed array

namespace
{
  DynArray<int> dynarray_keys(const string & pattern, const size_t n)
  {
    mt19937 rng(10);
    DynArray<int> a;
    const int m = static_cast<int>(n);
    for (int i = 0; i < m; ++i)
      if (pattern == "random")
        a.append(static_cast<int>(rng() % (n + 1)));
      else if (pattern == "few")
        a.append(static_cast<int>(rng() % 4));
      else if (pattern == "reversed")
        a.append(m - i);
      else if (pattern == "organ")
        a.append(i < m / 2 ? i : m - i);
      else  // sorted
        a.append(i);
    return a;
  }

  // Sorts the keys of pattern with sort, checks that it gives the order
  // of std::sort, and returns the comparisons that it made
  template <class Sort>
  size_t sort_dynarray(const string & pattern, const size_t n, Sort sort)
  {
    auto a = dynarray_keys(pattern, n);
    vector<int> expected;
    for (size_t i = 0; i < n; ++i)
      expected.push_back(a(i));
    std::sort(expected.begin(), expected.end());

    size_t comparisons = 0;
    sort(a, [&comparisons](const int x, const int y)
      {
        ++comparisons;
        return x < y;
      });

    bool same = a.size() == n;
    for (size_t i = 0; same and i < n; ++i)
      same = a(i) == expected[i];
    EXPECT_TRUE(same) << pattern << ", " << n << " items";
    return comparisons;
  }

  auto dynarray_introsort = [](DynArray<int> & a, const auto & cmp) { introsort(a, cmp); };
  auto dynarray_quicksort = [](DynArray<int> & a, const auto & cmp) { quicksort(a, cmp); };
  auto dynarray_quicksort_rec = [](DynArray<int> & a, const auto & cmp)
  {
    quicksort_rec(a, 0L, static_cast<long>(a.size()) - 1, cmp);
  };
  auto dynarray_quicksort_op = [](DynArray<int> & a, const auto & cmp) { quicksort_op(a, cmp); };
}

TEST(SortUtilsArraySorts, sorts_of_a_dynarray_give_the_order_of_std_sort)
{
  for (const string pattern : {"random", "few", "sorted", "reversed", "organ"})
    for (const size_t n : {size_t(0), size_t(1), size_t(2), size_t(3), size_t(39), size_t(40),
                           size_t(41), size_t(100), size_t(1000), size_t(3000)})
      {
        sort_dynarray(pattern, n, dynarray_introsort);
        sort_dynarray(pattern, n, dynarray_quicksort);
        sort_dynarray(pattern, n, dynarray_quicksort_rec);
        sort_dynarray(pattern, n, dynarray_quicksort_op);
      }
}

TEST(SortUtilsArraySorts, sorts_of_a_dynarray_split_sorted_and_reversed_input_in_halves)
{
  const size_t n = 20000;
  const auto bound = static_cast<size_t>(2 * n * std::log2(n));
  for (const string pattern : {"sorted", "reversed"})
    {
      EXPECT_LE(sort_dynarray(pattern, n, dynarray_introsort), bound) << pattern;
      EXPECT_LE(sort_dynarray(pattern, n, dynarray_quicksort), bound) << pattern;
      EXPECT_LE(sort_dynarray(pattern, n, dynarray_quicksort_rec), bound) << pattern;
      EXPECT_LE(sort_dynarray(pattern, n, dynarray_quicksort_op), bound) << pattern;
    }
}

TEST(SortUtilsListSorts, mergesort_dynlist)
{
  DynList<int> l = make_dynlist({4, 1, 3, 2, 0, 2});
  mergesort(l);
  EXPECT_TRUE(is_sorted(l));
}

TEST(SortUtilsListSorts, mergeinsertsort_dynlist)
{
  DynList<int> l = make_dynlist({9, 8, 7, 6, 5, 4, 3, 2, 1, 0});
  mergeinsertsort(l, Aleph::less<int>(), 3);
  EXPECT_TRUE(is_sorted(l));
}

TEST(SortUtilsListSorts, insertion_sort_dynlist_rvalue)
{
  DynList<int> l = make_dynlist({4, 1, 3, 2, 0, 2});
  DynList<int> sorted = insertion_sort(std::move(l));
  EXPECT_TRUE(is_sorted(sorted));
  EXPECT_TRUE(l.is_empty());
}

TEST(SortUtilsListSorts, mergesort_dynlist_rvalue)
{
  DynList<int> l = make_dynlist({4, 1, 3, 2, 0, 2});
  DynList<int> sorted = mergesort(std::move(l));
  EXPECT_TRUE(is_sorted(sorted));
  EXPECT_TRUE(l.is_empty());
}

TEST(SortUtilsListSorts, quicksort_dynlist)
{
  DynList<int> l = make_dynlist({4, 1, 3, 2, 0, 2});
  quicksort(l);
  EXPECT_TRUE(is_sorted(l));
  EXPECT_EQ(l.get_first(), 0);
  EXPECT_EQ(l.get_last(), 4);
}

TEST(SortUtilsListSorts, merge_lists_dynlist)
{
  DynList<int> l1 = make_dynlist({0, 2, 4});
  DynList<int> l2 = make_dynlist({1, 3, 5});
  DynList<int> out;

  merge_lists(l1, l2, out, Aleph::less<int>());
  EXPECT_TRUE(l1.is_empty());
  EXPECT_TRUE(l2.is_empty());
  EXPECT_TRUE(is_sorted(out));
  EXPECT_EQ(out.size(), 6u);
  EXPECT_EQ(out.get_first(), 0);
  EXPECT_EQ(out.get_last(), 5);
}

TEST(SortUtilsListSorts, merge_lists_dnode)
{
  auto l1 = make_dnode_list({0, 2, 4});
  auto l2 = make_dnode_list({1, 3, 5});
  Dnode<int> out;

  merge_lists(l1, l2, out, Aleph::less<int>());

  EXPECT_TRUE(l1.is_empty());
  EXPECT_TRUE(l2.is_empty());
  EXPECT_FALSE(out.is_empty());

  int expected = 0;
  for (Dnode<int>::Iterator it(out); it.has_curr(); it.next_ne(), ++expected)
    EXPECT_EQ(it.get_curr_ne()->get_data(), expected);
  EXPECT_EQ(expected, 6);

  delete_all_nodes(out);
}

TEST(SortUtilsDyndlistSorts, mergesort_dyndlist)
{
  DynDlist<int> l = make_dyndlist({4, 1, 3, 2, 0, 2});
  mergesort(l);
  EXPECT_TRUE(is_sorted(l));
}

namespace
{
  // An item whose order is that of its key alone; seq tells where it was
  struct Keyed { int key; int seq; };

  struct By_Key
  {
    bool operator()(const Keyed & a, const Keyed & b) const noexcept
    {
      return a.key < b.key;
    }
  };

  // Equal keys keep the order of their seq
  template <class Container>
  bool keeps_order_of_equals(const Container & c)
  {
    const Keyed * prev = nullptr;
    for (const Keyed & x : c)
      {
        if (prev != nullptr and prev->key == x.key and prev->seq > x.seq)
          return false;
        prev = &x;
      }
    return true;
  }

  // The keys do not decrease
  template <class Container>
  bool sorted_by_key(const Container & c)
  {
    const Keyed * prev = nullptr;
    for (const Keyed & x : c)
      {
        if (prev != nullptr and By_Key()(x, *prev))
          return false;
        prev = &x;
      }
    return true;
  }
}

// mergesort() is documented as stable, but, with equal keys, its merges
// took first the item of the second half, on lists and on arrays
TEST(SortUtilsStability, mergesort_keeps_the_order_of_equal_items)
{
  std::mt19937 gen(3);
  for (int round = 0; round < 50; ++round)
    {
      SCOPED_TRACE(round);
      std::vector<Keyed> items;
      const int n = 2 + int(gen() % 300);
      for (int i = 0; i < n; ++i)
        items.push_back({int(gen() % 7), i});

      DynList<Keyed> list;
      DynDlist<Keyed> dlist;
      for (const Keyed & x : items)
        {
          list.append(x);
          dlist.append(x);
        }
      mergesort(list, By_Key());
      mergesort(dlist, By_Key());
      EXPECT_TRUE(sorted_by_key(list));
      EXPECT_TRUE(sorted_by_key(dlist));
      EXPECT_TRUE(keeps_order_of_equals(list));
      EXPECT_TRUE(keeps_order_of_equals(dlist));

      std::vector<Keyed> array = items;
      mergesort(array.data(), 0, long(array.size()) - 1, By_Key());
      EXPECT_TRUE(keeps_order_of_equals(array));
      EXPECT_TRUE(std::is_sorted(array.begin(), array.end(), By_Key()));
    }
}

namespace
{
  // Compares ints, and throws at the comparison number at
  struct Throws_At
  {
    int * count;
    int at;

    bool operator()(const int a, const int b) const
    {
      if (++*count == at)
        throw std::runtime_error("comparison failed");
      return a < b;
    }
  };

  // The items of c, sorted
  template <class Container>
  std::vector<int> sorted_items(const Container & c)
  {
    std::vector<int> v;
    for (const int x : c)
      v.push_back(x);
    std::sort(v.begin(), v.end());
    return v;
  }
}

// mergesort() of a list promises that, if the comparison throws, the list
// keeps all its items; the comparison throws here at each of the ones that
// the sort makes
TEST(SortUtilsStability, mergesort_of_a_list_keeps_its_items_if_the_comparison_throws)
{
  std::mt19937 gen(11);
  std::vector<int> items;
  for (int i = 0; i < 60; ++i)
    items.push_back(int(gen() % 20));
  const std::vector<int> all = sorted_items(items);

  int total = 0; // the comparisons of a sort that does not throw
  {
    DynList<int> list;
    for (const int x : items)
      list.append(x);
    mergesort(list, Throws_At{&total, -1});
    ASSERT_EQ(sorted_items(list), all);
  }
  ASSERT_GT(total, 0);

  for (int at = 1; at <= total; ++at)
    {
      SCOPED_TRACE(at);
      DynList<int> list;
      DynDlist<int> dlist;
      for (const int x : items)
        {
          list.append(x);
          dlist.append(x);
        }

      int count = 0;
      EXPECT_THROW(mergesort(list, Throws_At{&count, at}), std::runtime_error);
      count = 0;
      EXPECT_THROW(mergesort(dlist, Throws_At{&count, at}), std::runtime_error);

      EXPECT_EQ(sorted_items(list), all);
      EXPECT_EQ(sorted_items(dlist), all);
    }
}

namespace
{
  // sort(list, cmp) sorts list with cmp. If cmp throws, at each of its
  // calls, list must keep its items.
  template <class List, class Sort>
  void keeps_its_items_if_the_comparison_throws(const std::vector<int> & items,
                                                Sort sort)
  {
    const std::vector<int> all = sorted_items(items);
    int total = 0; // the comparisons of a sort that does not throw
    {
      List list;
      for (const int x : items)
        list.append(x);
      sort(list, Throws_At{&total, -1});
      std::vector<int> got;
      for (const int x : list)
        got.push_back(x);
      ASSERT_EQ(got, all); // sorted
    }
    ASSERT_GT(total, 0);

    for (int at = 1; at <= total; ++at)
      {
        SCOPED_TRACE(at);
        List list;
        for (const int x : items)
          list.append(x);
        int count = 0;
        EXPECT_THROW(sort(list, Throws_At{&count, at}), std::runtime_error);
        EXPECT_EQ(sorted_items(list), all);
      }
  }
}

// The template of templates of mergesort() and mergeinsertsort() had no
// handler, nor had the insertion sort of the short lists of
// mergeinsertsort(), whose nodes were then in a list that did not own them
TEST(SortUtilsStability, every_sort_of_a_list_keeps_its_items_if_the_comparison_throws)
{
  std::mt19937 gen(13);
  std::vector<int> items; // more than Insertion_Threshold
  for (int i = 0; i < 100; ++i)
    items.push_back(int(gen() % 20));

  {
    SCOPED_TRACE("mergesort<DynList, int>()");
    keeps_its_items_if_the_comparison_throws<DynList<int>>(items, [] (auto & l, const Throws_At & c)
      {
        mergesort<DynList, int, Throws_At>(l, c);
      });
  }
  {
    SCOPED_TRACE("mergesort<DynDlist, int>()");
    keeps_its_items_if_the_comparison_throws<DynDlist<int>>(items, [] (auto & l, const Throws_At & c)
      {
        mergesort<DynDlist, int, Throws_At>(l, c);
      });
  }
  {
    SCOPED_TRACE("mergeinsertsort(DynList &)");
    keeps_its_items_if_the_comparison_throws<DynList<int>>(items, [] (auto & l, const Throws_At & c)
      {
        mergeinsertsort(l, c);
      });
  }
  {
    SCOPED_TRACE("mergeinsertsort(DynDlist &)");
    keeps_its_items_if_the_comparison_throws<DynDlist<int>>(items, [] (auto & l, const Throws_At & c)
      {
        mergeinsertsort(l, c);
      });
  }
  {
    SCOPED_TRACE("insertion_sort(DynList &)");
    keeps_its_items_if_the_comparison_throws<DynList<int>>(items, [] (auto & l, const Throws_At & c)
      {
        insertion_sort(l, c);
      });
  }
  {
    SCOPED_TRACE("insertion_sort(DynDlist &)");
    keeps_its_items_if_the_comparison_throws<DynDlist<int>>(items, [] (auto & l, const Throws_At & c)
      {
        insertion_sort(l, c);
      });
  }
}

// insertion_sort() of a DynDlist took the template of the arrays, and did
// not compile; the insertion is stable
TEST(SortUtilsStability, insertion_sort_of_a_dyndlist_keeps_the_order_of_equal_items)
{
  std::mt19937 gen(5);
  for (int n = 0; n <= 60; ++n)
    {
      SCOPED_TRACE(n);
      DynDlist<Keyed> dlist;
      DynList<Keyed> list;
      for (int i = 0; i < n; ++i)
        {
          const Keyed x{int(gen() % 5), i};
          dlist.append(x);
          list.append(x);
        }
      insertion_sort(dlist, By_Key());
      insertion_sort(list, By_Key());
      EXPECT_TRUE(sorted_by_key(dlist));
      EXPECT_TRUE(keeps_order_of_equals(dlist));
      EXPECT_TRUE(sorted_by_key(list));
      EXPECT_TRUE(keeps_order_of_equals(list));
      EXPECT_EQ(dlist.size(), size_t(n));
    }
}

namespace
{
  // Compares strings, and throws at the comparison number at
  struct Strings_Throw_At
  {
    int * count;
    int at;

    bool operator()(const std::string & a, const std::string & b) const
    {
      if (++*count == at)
        throw std::runtime_error("comparison failed");
      return a < b;
    }
  };
}

// merge() of an array moved its left part to a buffer: if the comparison
// threw, what was left there did not go back, and the array kept the
// strings that had been moved from, which are empty
TEST(SortUtilsStability, mergesort_of_an_array_keeps_its_items_if_the_comparison_throws)
{
  std::vector<std::string> items;
  for (int i = 0; i < 64; ++i)
    items.push_back("item " + std::to_string(i * 37 % 64));
  std::vector<std::string> all = items;
  std::sort(all.begin(), all.end());

  int total = 0; // the comparisons of a sort that does not throw
  {
    std::vector<std::string> a = items;
    mergesort(a.data(), 0, long(a.size()) - 1, Strings_Throw_At{&total, -1});
    ASSERT_EQ(a, all);
  }
  ASSERT_GT(total, 0);

  for (int at = 1; at <= total; ++at)
    {
      SCOPED_TRACE(at);
      std::vector<std::string> a = items;
      int count = 0;
      EXPECT_THROW(mergesort(a.data(), 0, long(a.size()) - 1, Strings_Throw_At{&count, at}),
                   std::runtime_error);
      std::sort(a.begin(), a.end());
      EXPECT_EQ(a, all);
    }
}

namespace
{
  // An int whose <, which does not say noexcept, throws at the comparison
  // number at; a sort compares it with its default comparison, Aleph::less
  struct Throwing_Less
  {
    static inline int count = 0;
    static inline int at = 0;
    int value;

    bool operator < (const Throwing_Less & other) const
    {
      if (++count == at)
        throw std::runtime_error("comparison failed");
      return value < other.value;
    }
  };

  template <class Container>
  std::vector<int> sorted_values(const Container & c)
  {
    std::vector<int> v;
    for (const Throwing_Less & x : c)
      v.push_back(x.value);
    std::sort(v.begin(), v.end());
    return v;
  }
}

static_assert(not noexcept(Aleph::less<Throwing_Less>()(std::declval<const Throwing_Less &>(),
                                                        std::declval<const Throwing_Less &>())));

// Aleph::less was noexcept whatever the < of its type, so that a sort that
// compared with it took its merges for ones that cannot throw: they had no
// handler, and a < that threw ended the program
TEST(SortUtilsStability, what_the_less_than_of_the_items_throws_reaches_the_caller)
{
  std::vector<int> values;
  for (int i = 0; i < 50; ++i)
    values.push_back(i * 17 % 50);
  const std::vector<int> all = sorted_items(values);

  Throwing_Less::count = 0;
  Throwing_Less::at = 0;
  {
    DynList<Throwing_Less> list;
    for (const int v : values)
      list.append(Throwing_Less{v});
    mergesort(list);
    ASSERT_EQ(sorted_values(list), all);
  }
  const int total = Throwing_Less::count;
  ASSERT_GT(total, 0);

  for (int at = 1; at <= total; ++at)
    {
      SCOPED_TRACE(at);
      DynList<Throwing_Less> list;
      DynDlist<Throwing_Less> dlist;
      std::vector<Throwing_Less> array;
      for (const int v : values)
        {
          list.append(Throwing_Less{v});
          dlist.append(Throwing_Less{v});
          array.push_back(Throwing_Less{v});
        }

      Throwing_Less::count = 0;
      Throwing_Less::at = at;
      EXPECT_THROW(mergesort(list), std::runtime_error);
      Throwing_Less::count = 0;
      EXPECT_THROW(mergesort(dlist), std::runtime_error);
      Throwing_Less::count = 0;
      EXPECT_THROW(mergesort(array.data(), 0, long(array.size()) - 1), std::runtime_error);
      Throwing_Less::at = 0;

      EXPECT_EQ(sorted_values(list), all);
      EXPECT_EQ(sorted_values(dlist), all);
      EXPECT_EQ(sorted_values(array), all);
    }
}

TEST(SortUtilsDyndlistSorts, search_extreme_min)
{
  DynDlist<int> l = make_dyndlist({4, 1, 3, 2, 0, 2});
  int * p = search_extreme(l);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 0);
}

TEST(SortUtilsDyndlistSorts, random_select_dyndlist)
{
  DynDlist<int> l = make_dyndlist({4, 1, 3, 2, 0, 2});
  int * p = random_select(l, 0);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 0);

  p = random_select(l, 5);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 4);
}

TEST(SortUtilsDyndlistSorts, random_search_dyndlist)
{
  DynDlist<int> l = make_dyndlist({4, 1, 3, 2, 0, 2});

  int * p = random_search(l, 3);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 3);

  p = random_search(l, 99);
  EXPECT_EQ(p, nullptr);
}

TEST(SortUtilsDnodeDlinkAlgorithms, random_select_and_random_search_on_dlink)
{
  auto h = make_dnode_list({4, 1, 3, 2, 0, 2});

  auto * n0 = random_select<int>(h, 0);
  ASSERT_NE(n0, nullptr);
  EXPECT_EQ(n0->get_data(), 0);

  auto * nmax = random_select<int>(h, 5);
  ASSERT_NE(nmax, nullptr);
  EXPECT_EQ(nmax->get_data(), 4);

  auto * nfound = random_search<int>(h, 3);
  ASSERT_NE(nfound, nullptr);
  EXPECT_EQ(nfound->get_data(), 3);

  auto * nmiss = random_search<int>(h, 99);
  EXPECT_EQ(nmiss, nullptr);

  delete_all_nodes(h);
}

TEST(SortUtilsHTListPath, quicksort_htlist_via_dynlist)
{
  DynList<int> l = make_dynlist({4, 1, 3, 2, 0, 2});
  quicksort<int>(static_cast<HTList &>(l), Aleph::less<int>());
  EXPECT_TRUE(is_sorted(l));
}

TEST(SortUtilsSearchSequential, sequential_search_raw_array)
{
  int a[] = {4, 1, 3, 2, 0, 2};
  EXPECT_EQ(sequential_search(a, int{3}, 0, 5), 2);
  EXPECT_EQ(sequential_search(a, int{99}, 0, 5), Not_Found);
}

TEST(SortUtilsSearchSequential, sequential_search_dynarray)
{
  auto a = make_dynarray({4, 1, 3, 2, 0, 2});
  EXPECT_EQ(sequential_search(a, 3, 0, static_cast<int>(a.size() - 1)), 2);
  EXPECT_EQ(sequential_search(a, 99, 0, static_cast<int>(a.size() - 1)), Not_Found);
}

TEST(SortUtilsSearchSequential, sequential_search_dynlist)
{
  DynList<int> l = make_dynlist({4, 1, 3, 2, 0, 2});
  int * p = sequential_search(l, 3);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 3);

  p = sequential_search(l, 99);
  EXPECT_EQ(p, nullptr);
}

TEST(SortUtilsSearchSequential, sequential_search_const_dynlist)
{
  const DynList<int> l = make_dynlist({4, 1, 3, 2, 0, 2});
  const int * p = sequential_search(l, 3);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 3);

  p = sequential_search(l, 99);
  EXPECT_EQ(p, nullptr);
}

TEST(SortUtilsSearchSequential, sequential_search_dyndlist)
{
  DynDlist<int> l = make_dyndlist({4, 1, 3, 2, 0, 2});
  int * p = sequential_search(l, 3);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 3);
  p = sequential_search(l, 99);
  EXPECT_EQ(p, nullptr);
}

TEST(SortUtilsSearchSequential, sequential_search_dnode)
{
  auto h = make_dnode_list({4, 1, 3, 2, 0, 2});

  auto * n = sequential_search(h, 3);
  ASSERT_NE(n, nullptr);
  EXPECT_EQ(n->get_data(), 3);

  n = sequential_search(h, 99);
  EXPECT_EQ(n, nullptr);

  delete_all_nodes(h);
}

TEST(SortUtilsSearchExtreme, search_extreme_dnode_min)
{
  auto h = make_dnode_list({4, 1, 3, 2, 0, 2});
  auto * n = search_extreme<int>(h, Aleph::less<int>());
  ASSERT_NE(n, nullptr);
  EXPECT_EQ(n->get_data(), 0);
  delete_all_nodes(h);
}

TEST(SortUtilsSearchExtreme, search_min_max_raw_array)
{
  int a[] = {4, 1, 3, 2, 0, 2};
  EXPECT_EQ(search_min(a, 0, 5), 4);
  EXPECT_EQ(search_max(a, 0, 5), 0);
}

TEST(SortUtilsSearchExtreme, search_extreme_and_search_max_dynarray)
{
  auto a = make_dynarray({4, 1, 3, 2, 0, 2});
  EXPECT_EQ(search_extreme(a, 0, static_cast<long>(a.size() - 1)), 4);
  EXPECT_EQ(search_max(a, 0, static_cast<long>(a.size() - 1)), 0);
}

TEST(SortUtilsSearchExtreme, search_min_max_dyndlist)
{
  DynDlist<int> l = make_dyndlist({4, 1, 3, 2, 0, 2});
  int * mn = search_min(l);
  int * mx = search_max(l);
  ASSERT_NE(mn, nullptr);
  ASSERT_NE(mx, nullptr);
  EXPECT_EQ(*mn, 0);
  EXPECT_EQ(*mx, 4);
}

TEST(SortUtilsSearchExtreme, search_extreme_dynlist_min_max)
{
  DynList<int> l = make_dynlist({4, 1, 3, 2, 0, 2});
  int * mn = search_extreme(l);
  int * mx = search_extreme(l, Aleph::greater<int>());
  ASSERT_NE(mn, nullptr);
  ASSERT_NE(mx, nullptr);
  EXPECT_EQ(*mn, 0);
  EXPECT_EQ(*mx, 4);
}

TEST(SortUtilsSearchExtreme, search_extreme_const_dynlist_min_max)
{
  const DynList<int> l = make_dynlist({4, 1, 3, 2, 0, 2});
  const int * mn = search_extreme(l);
  const int * mx = search_extreme(l, Aleph::greater<int>());
  ASSERT_NE(mn, nullptr);
  ASSERT_NE(mx, nullptr);
  EXPECT_EQ(*mn, 0);
  EXPECT_EQ(*mx, 4);

  const DynList<int> empty;
  EXPECT_EQ(search_extreme(empty), nullptr);
}

TEST(SortUtilsSearchExtreme, search_min_max_dynlist)
{
  DynList<int> l = make_dynlist({4, 1, 3, 2, 0, 2});
  int * mn = search_extreme(l, Aleph::less<int>());
  int * mx = search_extreme(l, Aleph::greater<int>());
  ASSERT_NE(mn, nullptr);
  ASSERT_NE(mx, nullptr);
  EXPECT_EQ(*mn, 0);
  EXPECT_EQ(*mx, 4);
}

TEST(SortUtilsDnodeSorts, selection_insertion_quick_merge)
{
  {
    auto h = make_dnode_list({4, 1, 3, 2, 0, 2});
    selection_sort(h, Aleph::less<int>());
    EXPECT_EQ(search_extreme<int>(h, Aleph::less<int>())->get_data(), 0);
    delete_all_nodes(h);
  }

  {
    auto h = make_dnode_list({4, 1, 3, 2, 0, 2});
    insertion_sort(h);
    EXPECT_EQ(search_extreme<int>(h, Aleph::less<int>())->get_data(), 0);
    delete_all_nodes(h);
  }

  {
    auto h = make_dnode_list({4, 1, 3, 2, 0, 2});
    quicksort(h);
    EXPECT_EQ(search_extreme<int>(h, Aleph::less<int>())->get_data(), 0);
    delete_all_nodes(h);
  }

  {
    auto h = make_dnode_list({4, 1, 3, 2, 0, 2});
    mergesort(h);
    EXPECT_EQ(search_extreme<int>(h, Aleph::less<int>())->get_data(), 0);
    delete_all_nodes(h);
  }
}

TEST(SortUtilsDlinkSorts, quicksort_dlink)
{
  auto h = make_dnode_list({4, 1, 3, 2, 0, 2});
  Dlink & base = static_cast<Dlink &>(h);

  using Cmp = Compare_Dnode<int, Aleph::less<int>>;
  quicksort(base, Cmp(Aleph::less<int>()));

  EXPECT_EQ(search_extreme<int>(h, Aleph::less<int>())->get_data(), 0);
  EXPECT_EQ(search_extreme<int>(h, Aleph::greater<int>())->get_data(), 4);

  delete_all_nodes(h);
}

TEST(SortUtilsSearch, binary_search_dup_and_bsearch)
{
  auto a = make_dynarray({0, 1, 1, 1, 2, 3});

  auto idxs = binary_search_dup(a, 1);
  ASSERT_EQ(idxs.size(), 3u);
  EXPECT_EQ(idxs.get_first(), 1u);
  EXPECT_EQ(idxs.get_last(), 3u);

  int * p = bsearch(a, 1);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(*p, 1);
  EXPECT_EQ(bsearch(a, 99), nullptr);
}

TEST(SortUtilsSearch, binary_search_dup_boundary_cases)
{
  {
    auto a = make_dynarray({1, 1, 1, 2, 3});
    auto idxs = binary_search_dup(a, 1);
    ASSERT_EQ(idxs.size(), 3u);
    EXPECT_EQ(idxs.get_first(), 0u);
    EXPECT_EQ(idxs.get_last(), 2u);
  }

  {
    auto a = make_dynarray({0, 1, 2, 3, 3, 3});
    auto idxs = binary_search_dup(a, 3);
    ASSERT_EQ(idxs.size(), 3u);
    EXPECT_EQ(idxs.get_first(), 3u);
    EXPECT_EQ(idxs.get_last(), 5u);
  }
}

TEST(SortUtilsSearch, binary_search_dup_custom_compare_descending)
{
  // Descending sorted with duplicates
  auto a = make_dynarray({5, 4, 3, 3, 3, 2, 1, 1, 0});
  auto idxs = binary_search_dup(a, 3, Aleph::greater<int>());
  ASSERT_EQ(idxs.size(), 3u);
  EXPECT_EQ(idxs.get_first(), 2u);
  EXPECT_EQ(idxs.get_last(), 4u);

  idxs = binary_search_dup(a, 1, Aleph::greater<int>());
  ASSERT_EQ(idxs.size(), 2u);
  EXPECT_EQ(idxs.get_first(), 6u);
  EXPECT_EQ(idxs.get_last(), 7u);
}

TEST(SortUtilsSearch, bsearch_dup_custom_compare_descending)
{
  auto a = make_dynarray({5, 4, 3, 3, 3, 2, 1, 1, 0});
  auto ps = bsearch_dup(a, 3, Aleph::greater<int>());
  ASSERT_EQ(ps.size(), 3u);
  for (auto p : ps)
    {
      ASSERT_NE(p, nullptr);
      EXPECT_EQ(*p, 3);
    }
}

TEST(SortUtilsIndexBuild, build_index_and_build_index_ptr)
{
  auto a = make_dynarray({3, 1, 2, 1, 0});

  auto idx = build_index(a);

  static_assert(std::is_same_v<decltype(idx), Array<size_t>>);
  ASSERT_EQ(idx.size(), a.size());
  for (size_t i = 1; i < idx.size(); ++i)
    ASSERT_LE(a(idx(i - 1)), a(idx(i)));

  auto ptrs = build_index_ptr(a);
  static_assert(std::is_same_v<decltype(ptrs), Array<int *>>);
  ASSERT_EQ(ptrs.size(), a.size());
  for (size_t i = 1; i < ptrs.size(); ++i)
    ASSERT_LE(*ptrs(i - 1), *ptrs(i));

  const auto &ca = a;
  auto cptrs = build_index_ptr(ca);
  static_assert(std::is_same_v<decltype(cptrs), Array<const int *>>);
  ASSERT_EQ(cptrs.size(), a.size());
  for (size_t i = 1; i < cptrs.size(); ++i)
    ASSERT_LE(*cptrs(i - 1), *cptrs(i));
}

TEST(SortUtilsIndexBuild, build_index_supports_std_vector)
{
  std::vector<int> a = {3, 1, 2, 1, 0};

  auto idx = build_index(a);

  static_assert(std::is_same_v<decltype(idx), Array<size_t>>);
  ASSERT_EQ(idx.size(), a.size());
  for (size_t i = 1; i < idx.size(); ++i)
    ASSERT_LE(a[idx(i - 1)], a[idx(i)]);
}

TEST(SortUtilsIndexBuild, stable_build_index_preserves_equal_order_dynarray)
{
  auto a = make_dynarray({2, 1, 2, 1, 2});

  auto idx = stable_build_index(a);

  static_assert(std::is_same_v<decltype(idx), Array<size_t>>);
  ASSERT_EQ(idx.size(), a.size());
  EXPECT_EQ(idx(0), 1u);
  EXPECT_EQ(idx(1), 3u);
  EXPECT_EQ(idx(2), 0u);
  EXPECT_EQ(idx(3), 2u);
  EXPECT_EQ(idx(4), 4u);
}

TEST(SortUtilsIndexBuild, stable_build_index_ptr_preserves_equal_order)
{
  auto a = make_dynarray({2, 1, 2, 1, 2});

  auto ptrs = stable_build_index_ptr(a);

  static_assert(std::is_same_v<decltype(ptrs), Array<int *>>);
  ASSERT_EQ(ptrs.size(), a.size());
  // Same stable order as stable_build_index's {1, 3, 0, 2, 4} on this
  // exact input, expressed as pointers into `a` instead of indices.
  EXPECT_EQ(ptrs(0), &a(1));
  EXPECT_EQ(ptrs(1), &a(3));
  EXPECT_EQ(ptrs(2), &a(0));
  EXPECT_EQ(ptrs(3), &a(2));
  EXPECT_EQ(ptrs(4), &a(4));

  const auto &ca = a;
  auto cptrs = stable_build_index_ptr(ca);
  static_assert(std::is_same_v<decltype(cptrs), Array<const int *>>);
  ASSERT_EQ(cptrs.size(), a.size());
  for (size_t i = 0; i < ptrs.size(); ++i)
    EXPECT_EQ(cptrs(i), ptrs(i));
}

TEST(SortUtilsIndexBuild, stable_build_index_ptr_preserves_large_duplicate_groups)
{
  DynArray<int> a;
  a.reserve(75);
  for (size_t i = 0; i < 75; ++i)
    a(i) = static_cast<int>((i * 17) % 5);

  auto ptrs = stable_build_index_ptr(a);

  static_assert(std::is_same_v<decltype(ptrs), Array<int *>>);
  ASSERT_EQ(ptrs.size(), a.size());
  for (size_t i = 1; i < ptrs.size(); ++i)
    {
      ASSERT_LE(*ptrs(i - 1), *ptrs(i));
      if (*ptrs(i - 1) == *ptrs(i))
        {
          EXPECT_LT(ptrs(i - 1), ptrs(i))
            << "equal-valued elements must keep their original relative order";
        }
    }
}

TEST(SortUtilsIndexBuild, stable_build_index_preserves_large_duplicate_groups)
{
  std::vector<int> a;
  for (size_t i = 0; i < 75; ++i)
    a.push_back(static_cast<int>((i * 17) % 5));

  auto idx = stable_build_index(a);

  static_assert(std::is_same_v<decltype(idx), Array<size_t>>);
  ASSERT_EQ(idx.size(), a.size());
  for (size_t i = 1; i < idx.size(); ++i)
    {
      ASSERT_LE(a[idx(i - 1)], a[idx(i)]);
      if (a[idx(i - 1)] == a[idx(i)])
        {
          EXPECT_LT(idx(i - 1), idx(i));
        }
    }
}

TEST(SortUtilsIndexBuild, stable_build_index_exhaustive_matches_stable_sort_reference)
{
  expect_stable_build_index_matches_reference_exhaustively(std::less<int>());
}

TEST(SortUtilsIndexBuild, stable_build_index_exhaustive_matches_descending_stable_sort_reference)
{
  expect_stable_build_index_matches_reference_exhaustively(std::greater<int>());
}

TEST(SortUtilsIndexBuild, stable_build_index_supports_std_vector)
{
  std::vector<int> a = {2, 1, 2, 1, 2};

  auto idx = stable_build_index(a);

  static_assert(std::is_same_v<decltype(idx), Array<size_t>>);
  ASSERT_EQ(idx.size(), a.size());
  EXPECT_EQ(idx(0), 1u);
  EXPECT_EQ(idx(1), 3u);
  EXPECT_EQ(idx(2), 0u);
  EXPECT_EQ(idx(3), 2u);
  EXPECT_EQ(idx(4), 4u);
}

TEST(SortUtilsSlinkncPath, sequential_search_and_search_extreme_on_slinknc)
{
  Slinknc head;
  auto * n1 = new Snodenc<int>(4);
  auto * n2 = new Snodenc<int>(1);
  auto * n3 = new Snodenc<int>(3);
  auto * n4 = new Snodenc<int>(0);
  head.insert(n1);
  head.insert(n2);
  head.insert(n3);
  head.insert(n4);

  auto found = sequential_search(head, 3);
  ASSERT_NE(found, nullptr);
  EXPECT_EQ(static_cast<Snodenc<int>*>(found)->get_data(), 3);

  auto missing = sequential_search(head, 99);
  EXPECT_EQ(missing, nullptr);

  auto extreme_min = search_extreme(head, Compare_Snodenc<int, Aleph::less<int>>(Aleph::less<int>()));
  ASSERT_NE(extreme_min, nullptr);
  EXPECT_EQ(static_cast<Snodenc<int>*>(extreme_min)->get_data(), 0);

  while (not head.is_empty())
    delete static_cast<Snodenc<int>*>(head.remove_next());
}

TEST(SortUtilsSlinkncPath, sequential_search_default_equal_on_slinknc)
{
  Slinknc head;
  auto * n1 = new Snodenc<int>(2);
  auto * n2 = new Snodenc<int>(1);
  auto * n3 = new Snodenc<int>(0);
  head.insert(n1);
  head.insert(n2);
  head.insert(n3);

  auto * found = sequential_search<int>(head, 1);
  ASSERT_NE(found, nullptr);
  EXPECT_EQ(found->to_data<int>(), 1);

  auto * missing = sequential_search<int>(head, 99);
  EXPECT_EQ(missing, nullptr);

  while (not head.is_empty())
    delete static_cast<Snodenc<int>*>(head.remove_next());
}

TEST(SortUtilsDlinkPath, sequential_search_and_selection_sort_on_dlink)
{
  auto h = make_dnode_list({3, 1, 2, 0});
  Dlink & base = static_cast<Dlink &>(h);

  auto * found = sequential_search<int>(base, 2);
  ASSERT_NE(found, nullptr);
  EXPECT_EQ(static_cast<Dnode<int>*>(found)->get_data(), 2);

  selection_sort(base, Compare_Dnode<int, Aleph::less<int>>(Aleph::less<int>()));
  auto * mn = search_extreme<int>(h, Aleph::less<int>());
  ASSERT_NE(mn, nullptr);
  EXPECT_EQ(mn->get_data(), 0);

  delete_all_nodes(h);
}

TEST(SortUtilsRandomSearch, random_search_raw_and_dynarray)
{
  int a[] = {4, 1, 3, 2, 0, 2};
  std::ptrdiff_t idx = random_search(a, 3, 0, 5);
  ASSERT_NE(idx, Not_Found);
  EXPECT_EQ(a[idx], 3);
  EXPECT_EQ(random_search(a, 99, 0, 5), Not_Found);

  auto d = make_dynarray({4, 1, 3, 2, 0, 2});
  idx = random_search(d, 3, 0, static_cast<std::ptrdiff_t>(d.size() - 1));
  ASSERT_NE(idx, Not_Found);
  EXPECT_EQ(d(idx), 3);
  EXPECT_EQ(random_search(d, 99, 0, static_cast<std::ptrdiff_t>(d.size() - 1)), Not_Found);
}

TEST(SortUtilsRandomSelect, random_select_array_container)
{
  Array<int> a;
  for (int x : {4, 1, 3, 2, 0, 2})
    a.append(x);

  EXPECT_EQ(random_select(a, 0), 0);
  EXPECT_EQ(random_select(a, 5), 4);
}

TEST(SortUtilsRandomSelect, random_select_out_of_range_and_empty)
{
  {
    DynArray<int> a;
    EXPECT_THROW(random_select(a, 0), std::out_of_range);
  }

  {
    auto a = make_dynarray({4, 1, 3});
    EXPECT_THROW(random_select(a, 3), std::out_of_range);
  }

  {
    Array<int> a;
    a.append(1);
    EXPECT_THROW(random_select(a, 1), std::out_of_range);
  }

  {
    int b[] = {4, 1, 3};
    using Cmp = Aleph::less<int>;
    using Select = const int &(*)(int *, std::ptrdiff_t, std::ptrdiff_t, const Cmp &);
    auto fn = static_cast<Select>(&Aleph::random_select<int, Cmp>);
    EXPECT_THROW(fn(b, 3, 3, Cmp()), std::out_of_range);
  }

  {
    Dnode<int> h;
    EXPECT_EQ(random_select<int>(h, 0), nullptr);
    EXPECT_EQ(random_select<int>(h, 1), nullptr);
  }

  {
    DynDlist<int> l;
    EXPECT_EQ(random_select(l, 0), nullptr);
    EXPECT_EQ(random_select(l, 1), nullptr);
  }

  {
    auto h = make_dnode_list({4, 1});
    EXPECT_THROW(random_select<int>(h, 2), std::out_of_range);
    delete_all_nodes(h);
  }

  {
    auto l = make_dyndlist({4, 1});
    EXPECT_THROW(random_select(l, 2), std::out_of_range);
  }
}

TEST(SortUtilsSearch, binary_search_insertion_point_container)
{
  auto a = make_dynarray({0, 2, 4, 6});

  EXPECT_EQ(binary_search(a, 0), 0);
  EXPECT_EQ(binary_search(a, 6), 3);

  // insertion points
  EXPECT_EQ(binary_search(a, 1), 1);
  EXPECT_EQ(binary_search(a, 5), 3);
  EXPECT_EQ(binary_search(a, 7), 4);
}

TEST(SortUtilsSearch, binary_search_insertion_point_raw)
{
  int a[] = {0, 2, 4, 6};
  EXPECT_EQ(binary_search(a, 0, 0, 3), 0);
  EXPECT_EQ(binary_search(a, 6, 0, 3), 3);
  EXPECT_EQ(binary_search(a, 1, 0, 3), 1);
  EXPECT_EQ(binary_search(a, 5, 0, 3), 3);
  EXPECT_EQ(binary_search(a, 7, 0, 3), 4);
}

TEST(SortUtilsSearch, binary_search_rec_insertion_point_raw)
{
  int a[] = {0, 2, 4, 6};
  EXPECT_EQ(binary_search_rec(a, 0, 0, 3), 0);
  EXPECT_EQ(binary_search_rec(a, 6, 0, 3), 3);
  EXPECT_EQ(binary_search_rec(a, 1, 0, 3), 1);
  EXPECT_EQ(binary_search_rec(a, 5, 0, 3), 3);
  EXPECT_EQ(binary_search_rec(a, 7, 0, 3), 4);
}

TEST(SortUtilsSearch, random_select_dynarray_and_raw)
{
  auto a = make_dynarray({4, 1, 3, 2, 0, 2});
  EXPECT_EQ(random_select(a, 0), 0);
  EXPECT_EQ(random_select(a, 5), 4);

  int b[] = {4, 1, 3, 2, 0, 2};
  using Cmp = Aleph::less<int>;
  using Select = const int &(*)(int *, std::ptrdiff_t, std::ptrdiff_t, const Cmp &);
  auto fn = static_cast<Select>(&Aleph::random_select<int, Cmp>);
  EXPECT_EQ(fn(b, 0, 6, Cmp()), 0);
  EXPECT_EQ(fn(b, 5, 6, Cmp()), 4);
}

TEST(SortUtilsSearch, binary_search_ptr_container)
{
  auto a = make_dynarray({0, 2, 4, 6});
  DynArray<int *> idx;
  idx.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    idx(i) = &a(i);

  // already sorted pointers by value
  EXPECT_EQ(binary_search(idx, 0), 0);
  EXPECT_EQ(binary_search(idx, 6), 3);
  EXPECT_EQ(binary_search(idx, 1), 1);
  EXPECT_EQ(binary_search(idx, 7), 4);
}

TEST(SortUtilsSearch, bsearch_dup_and_binindex_dup)
{
  auto a = make_dynarray({0, 1, 1, 1, 2, 3});
  auto ptrs = bsearch_dup(a, 1);
  ASSERT_EQ(ptrs.size(), 3u);
  for (auto p : ptrs)
    ASSERT_NE(p, nullptr);

  auto idxs = binindex_dup(a, 1);
  ASSERT_EQ(idxs.size(), 3u);
  EXPECT_EQ(idxs.get_first(), 1);
  EXPECT_EQ(idxs.get_last(), 3);
}

TEST(SortUtilsSearch, bsearch_dup_ptr_container_custom_compare_descending)
{
  auto a = make_dynarray({5, 4, 3, 3, 3, 2, 1, 1, 0});
  DynArray<int *> ptrs;
  ptrs.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    ptrs(i) = &a(i);

  auto dup = bsearch_dup(ptrs, 3, Aleph::greater<int>());
  ASSERT_EQ(dup.size(), 3u);
  for (auto p : dup)
    {
      ASSERT_NE(p, nullptr);
      EXPECT_EQ(*p, 3);
    }
}

TEST(SortUtilsSearch, binindex_dup_ptr_container_custom_compare_descending)
{
  auto a = make_dynarray({5, 4, 3, 3, 3, 2, 1, 1, 0});
  DynArray<int *> ptrs;
  ptrs.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    ptrs(i) = &a(i);

  auto idxs = binindex_dup(ptrs, 3, Aleph::greater<int>());
  ASSERT_EQ(idxs.size(), 3u);
  EXPECT_EQ(idxs.get_first(), 2);
  EXPECT_EQ(idxs.get_last(), 4);
}

TEST(SortUtilsSearch, bsearch_dup_ptr_container)
{
  auto a = make_dynarray({0, 1, 1, 1, 2, 3});
  DynArray<int *> ptrs;
  ptrs.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    ptrs(i) = &a(i);

  auto found = bsearch(ptrs, 1);
  ASSERT_NE(found, nullptr);
  EXPECT_EQ(*found, 1);

  auto dup = bsearch_dup(ptrs, 1);
  ASSERT_EQ(dup.size(), 3u);
  for (auto p : dup)
    {
      ASSERT_NE(p, nullptr);
      EXPECT_EQ(*p, 1);
    }
}

TEST(SortUtilsSearch, binindex_dup_ptr_container)
{
  auto a = make_dynarray({0, 1, 1, 1, 2, 3});
  DynArray<int *> ptrs;
  ptrs.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    ptrs(i) = &a(i);

  auto idxs = binindex_dup(ptrs, 1);
  ASSERT_EQ(idxs.size(), 3u);
  EXPECT_EQ(idxs.get_first(), 1);
  EXPECT_EQ(idxs.get_last(), 3);
}

TEST(SortUtilsSearch, binary_search_ptr_container_custom_compare)
{
  auto a = make_dynarray({5, 4, 3, 2, 1, 0});
  DynArray<int *> ptrs;
  ptrs.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    ptrs(i) = &a(i);

  // The container is sorted in descending order, so we must use greater<int>
  EXPECT_EQ(binary_search(ptrs, 5, Aleph::greater<int>()), 0);
  EXPECT_EQ(binary_search(ptrs, 0, Aleph::greater<int>()), 5);
  EXPECT_EQ(binary_search(ptrs, 3, Aleph::greater<int>()), 2);
}

TEST(SortUtilsSearch, binary_search_ptr_container_range_less)
{
  auto a = make_dynarray({0, 1, 2, 3, 4, 5});
  DynArray<int *> ptrs;
  ptrs.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    ptrs(i) = &a(i);

  // search only in [2..4] => values {2,3,4}
  EXPECT_EQ(binary_search(ptrs, 3, 2, 4), 3);

  // insertion points within the restricted range
  EXPECT_EQ(binary_search(ptrs, 1, 2, 4), 2);
  EXPECT_EQ(binary_search(ptrs, 5, 2, 4), 5);
}

TEST(SortUtilsSearch, binary_search_ptr_container_range_greater)
{
  auto a = make_dynarray({5, 4, 3, 2, 1, 0});
  DynArray<int *> ptrs;
  ptrs.reserve(a.size());
  for (size_t i = 0; i < a.size(); ++i)
    ptrs(i) = &a(i);

  // search only in [1..3] => values {4,3,2} under greater<int>
  EXPECT_EQ(binary_search(ptrs, 3, 1, 3, Aleph::greater<int>()), 2);

  // insertion points within the restricted range for descending order
  // 5 would be inserted before 4 => at l
  EXPECT_EQ(binary_search(ptrs, 5, 1, 3, Aleph::greater<int>()), 1);
  // 0 would be inserted after 2 => at r+1
  EXPECT_EQ(binary_search(ptrs, 0, 1, 3, Aleph::greater<int>()), 4);
}

TEST(SortUtilsCountingSort, basic_sort_by_identity)
{
  Array<size_t> sa = Array<size_t>::create(5);
  Array<size_t> tmp = Array<size_t>::create(5);
  sa[0] = 3; sa[1] = 0; sa[2] = 4; sa[3] = 1; sa[4] = 2;

  counting_sort_indices(sa, tmp, 5, 0, 4,
                        [](size_t idx) -> int { return static_cast<int>(idx); });

  for (size_t i = 0; i < 5; ++i)
    EXPECT_EQ(sa[i], i);
}

/**
 * @brief Verifies that counting_sort_indices is stable for equal keys.
 *
 * @details Builds an index array referencing keys {2, 1, 1, 0}, runs counting_sort_indices
 * over the key range [0, 2], and asserts that elements with the same key preserve their
 * original relative order (the two elements with key 1 remain in the order 1 then 2),
 * producing the final index order {3, 1, 2, 0}.
 */
TEST(SortUtilsCountingSort, stability)
{
  // Two pairs with same key: (10,key=1) and (20,key=1)
  // Original order: indices 0(key=2), 1(key=1), 2(key=1), 3(key=0)
  Array<size_t> sa = Array<size_t>::create(4);
  Array<size_t> tmp = Array<size_t>::create(4);
  sa[0] = 0; sa[1] = 1; sa[2] = 2; sa[3] = 3;

  std::array<int, 4> keys = {2, 1, 1, 0};
  counting_sort_indices(sa, tmp, 4, 0, 2,
                        [&](size_t idx) -> int { return keys[idx]; });

  // Expected: 3(key=0), 1(key=1), 2(key=1), 0(key=2)
  EXPECT_EQ(sa[0], 3u);
  EXPECT_EQ(sa[1], 1u);  // stable: 1 before 2
  EXPECT_EQ(sa[2], 2u);
  EXPECT_EQ(sa[3], 0u);
}

TEST(SortUtilsCountingSort, negative_keys)
{
  Array<size_t> sa = Array<size_t>::create(4);
  Array<size_t> tmp = Array<size_t>::create(4);
  sa[0] = 0; sa[1] = 1; sa[2] = 2; sa[3] = 3;

  std::array<int, 4> keys = {0, -1, 2, -2};
  counting_sort_indices(sa, tmp, 4, -2, 2,
                        [&](size_t idx) -> int { return keys[idx]; });

  // Sorted by key: 3(-2), 1(-1), 0(0), 2(2)
  EXPECT_EQ(sa[0], 3u);
  EXPECT_EQ(sa[1], 1u);
  EXPECT_EQ(sa[2], 0u);
  EXPECT_EQ(sa[3], 2u);
}

TEST(SortUtilsCountingSort, single_element)
{
  Array<size_t> sa = Array<size_t>::create(1);
  Array<size_t> tmp = Array<size_t>::create(1);
  sa[0] = 42;

  counting_sort_indices(sa, tmp, 1, 0, 0,
                        [](size_t) -> int { return 0; });
  EXPECT_EQ(sa[0], 42u);
}

TEST(SortUtilsCountingSort, empty)
{
  Array<size_t> sa;
  Array<size_t> tmp;
  counting_sort_indices(sa, tmp, 0, 0, 0,
                        [](size_t) -> int { return 0; });
  EXPECT_TRUE(sa.is_empty());
}

TEST(SortUtilsCountingSort, invalid_key_interval_throws)
{
  Array<size_t> sa = Array<size_t>::create(1);
  Array<size_t> tmp = Array<size_t>::create(1);
  sa[0] = 0;

  EXPECT_THROW(
    counting_sort_indices(sa, tmp, 1, 3, 2,
                          [](size_t) -> int { return 0; }),
    std::domain_error);
}

TEST(SortUtilsCountingSort, key_out_of_range_throws)
{
  Array<size_t> sa = Array<size_t>::create(2);
  Array<size_t> tmp = Array<size_t>::create(2);
  sa[0] = 0;
  sa[1] = 1;

  EXPECT_THROW(
    counting_sort_indices(sa, tmp, 2, 0, 1,
                          [](size_t idx) -> int { return idx == 0 ? 0 : 2; }),
    std::out_of_range);
}

TEST(SortUtilsCountingSort, insufficient_buffers_throw)
{
  Array<size_t> sa = Array<size_t>::create(1);
  Array<size_t> tmp = Array<size_t>::create(1);
  sa[0] = 0;

  EXPECT_THROW(
    counting_sort_indices(sa, tmp, 2, 0, 1,
                          [](size_t idx) -> int { return static_cast<int>(idx); }),
    std::out_of_range);
}

TEST(SortUtilsCountingSortGeneric, dynarray_signed_with_negatives)
{
  auto a = make_dynarray({5, -2, 3, -2, 0, 9, -10});
  counting_sort(a);
  EXPECT_EQ(a(0), -10);
  EXPECT_EQ(a(1), -2);
  EXPECT_EQ(a(2), -2);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsCountingSortGeneric, array_unsigned_values)
{
  Array<unsigned int> a;
  for (unsigned int x : {7u, 0u, 3u, 7u, 1u, 2u})
    a.append(x);

  counting_sort(a);
  EXPECT_EQ(a(0), 0u);
  EXPECT_EQ(a(1), 1u);
  EXPECT_EQ(a(2), 2u);
  EXPECT_EQ(a(3), 3u);
  EXPECT_EQ(a(4), 7u);
  EXPECT_EQ(a(5), 7u);
}

TEST(SortUtilsCountingSortGeneric, raw_pointer_and_nullptr_contract)
{
  int a[] = {4, 1, 3, 0, 2};
  counting_sort(a, sizeof(a) / sizeof(a[0]));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));

  EXPECT_THROW((counting_sort<int>(nullptr, 1)), std::invalid_argument);
  EXPECT_NO_THROW((counting_sort<int>(nullptr, 0)));
}

TEST(SortUtilsCountingSortGeneric, c_array_overload)
{
  int a[] = {5, 1, 4, 2, 3, 0};
  counting_sort(a);
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsCountingSortGeneric, dynarray_support)
{
  auto a = make_dynarray({9, -1, 3, 0, -1, 2});
  counting_sort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
  ASSERT_EQ(a.size(), 6u);
  EXPECT_EQ(a(0), -1);
  EXPECT_EQ(a(1), -1);
  EXPECT_EQ(a(5), 9);
}

TEST(SortUtilsCountingSortGeneric, empty_and_singleton)
{
  DynArray<int> d;
  counting_sort(d);
  EXPECT_TRUE(d.is_empty());

  Array<int> a;
  a.append(7);
  counting_sort(a);
  ASSERT_EQ(a.size(), 1u);
  EXPECT_EQ(a(0), 7);
}

TEST(SortUtilsCountingSortGeneric, dynlist_support)
{
  DynList<int> l = make_dynlist({4, -1, 3, 0, -1, 2});
  counting_sort(l);

  std::array<int, 6> expected = {-1, -1, 0, 2, 3, 4};
  size_t i = 0;
  for (DynList<int>::Iterator it(l); it.has_curr(); it.next(), ++i)
    EXPECT_EQ(it.get_curr(), expected[i]);
  EXPECT_EQ(i, expected.size());
}

TEST(SortUtilsCountingSortGeneric, dynlist_preserves_nodes)
{
  DynList<int> l = make_dynlist({4, -1, 3, 0, -1, 2});
  const auto before = dynlist_node_addresses(l);
  counting_sort(l);
  const auto after = dynlist_node_addresses(l);
  expect_same_dynarray(before, after);
}

TEST(SortUtilsCountingSortGeneric, dyndlist_support)
{
  DynDlist<int> l = make_dyndlist({7, 3, 7, 1, 0, -2});
  counting_sort(l);

  std::array<int, 6> expected = {-2, 0, 1, 3, 7, 7};
  size_t i = 0;
  for (DynDlist<int>::Iterator it(l); it.has_curr(); it.next(), ++i)
    EXPECT_EQ(it.get_curr(), expected[i]);
  EXPECT_EQ(i, expected.size());
}

TEST(SortUtilsCountingSortGeneric, dyndlist_preserves_nodes)
{
  DynDlist<int> l = make_dyndlist({7, 3, 7, 1, 0, -2});
  const auto before = dyndlist_node_addresses(l);
  counting_sort(l);
  const auto after = dyndlist_node_addresses(l);
  expect_same_dynarray(before, after);
}

TEST(SortUtilsCountingSortGeneric, huge_range_throws)
{
  DynArray<unsigned long long> a;
  a.reserve(2);
  a(0) = 0ull;
  a(1) = std::numeric_limits<unsigned long long>::max();
  EXPECT_THROW(counting_sort(a), std::runtime_error);
}

TEST(SortUtilsRadixSort, dynarray_signed_basic)
{
  auto a = make_dynarray({170, 45, 75, 90, 802, 24, 2, 66});
  radix_sort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsRadixSort, dynarray_with_negatives)
{
  auto a = make_dynarray({0, -1, 5, -10, 3, -1, 2});
  radix_sort(a);
  EXPECT_EQ(a(0), -10);
  EXPECT_EQ(a(1), -1);
  EXPECT_EQ(a(2), -1);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsRadixSort, array_container)
{
  Array<int> a;
  for (int x : {9, 1, 8, 2, 7, 3, 6, 4, 5, 0})
    a.append(x);

  radix_sort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsRadixSort, raw_pointer)
{
  int a[] = {9, 1, 8, 2, 7, 3, 6, 4, 5, 0};
  radix_sort(a, sizeof(a) / sizeof(a[0]));
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsRadixSort, c_array_overload)
{
  int a[] = {9, 1, 8, 2, 7, 3, 6, 4, 5, 0};
  radix_sort(a);
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(SortUtilsRadixSort, raw_pointer_nullptr_contract)
{
  EXPECT_THROW((radix_sort<int>(nullptr, 1)), std::invalid_argument);
  EXPECT_NO_THROW((radix_sort<int>(nullptr, 0)));
}

TEST(SortUtilsRadixSort, dynlist_support)
{
  DynList<int> l = make_dynlist({3, -1, 2, -5, 0, 3});
  radix_sort(l);

  std::array<int, 6> expected = {-5, -1, 0, 2, 3, 3};
  size_t i = 0;
  for (DynList<int>::Iterator it(l); it.has_curr(); it.next(), ++i)
    EXPECT_EQ(it.get_curr(), expected[i]);
  EXPECT_EQ(i, expected.size());
}

TEST(SortUtilsRadixSort, dynlist_preserves_nodes)
{
  DynList<int> l = make_dynlist({3, -1, 2, -5, 0, 3});
  const auto before = dynlist_node_addresses(l);
  radix_sort(l);
  const auto after = dynlist_node_addresses(l);
  expect_same_dynarray(before, after);
}

TEST(SortUtilsRadixSort, dyndlist_support)
{
  DynDlist<int> l = make_dyndlist({10, -2, 7, 0, -2, 1});
  radix_sort(l);

  std::array<int, 6> expected = {-2, -2, 0, 1, 7, 10};
  size_t i = 0;
  for (DynDlist<int>::Iterator it(l); it.has_curr(); it.next(), ++i)
    EXPECT_EQ(it.get_curr(), expected[i]);
  EXPECT_EQ(i, expected.size());
}

TEST(SortUtilsRadixSort, dyndlist_preserves_nodes)
{
  DynDlist<int> l = make_dyndlist({10, -2, 7, 0, -2, 1});
  const auto before = dyndlist_node_addresses(l);
  radix_sort(l);
  const auto after = dyndlist_node_addresses(l);
  expect_same_dynarray(before, after);
}

TEST(SortUtilsRadixSort, signed_extremes)
{
  DynArray<int> a;
  a.reserve(6);
  a(0) = std::numeric_limits<int>::max();
  a(1) = 0;
  a(2) = std::numeric_limits<int>::min();
  a(3) = -1;
  a(4) = std::numeric_limits<int>::max();
  a(5) = std::numeric_limits<int>::min();

  radix_sort(a);

  EXPECT_EQ(a(0), std::numeric_limits<int>::min());
  EXPECT_EQ(a(1), std::numeric_limits<int>::min());
  EXPECT_EQ(a(4), std::numeric_limits<int>::max());
  EXPECT_EQ(a(5), std::numeric_limits<int>::max());
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsRadixSort, unsigned_values)
{
  Array<unsigned int> a;
  for (unsigned int x : {std::numeric_limits<unsigned int>::max(),
                         0u, 10u, 1u, 1024u, 10u})
    a.append(x);

  radix_sort(a);

  EXPECT_EQ(a(0), 0u);
  EXPECT_EQ(a(1), 1u);
  EXPECT_EQ(a(2), 10u);
  EXPECT_EQ(a(3), 10u);
  EXPECT_EQ(a(a.size() - 1), std::numeric_limits<unsigned int>::max());
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(SortUtilsRadixSort, empty_and_singleton)
{
  DynArray<int> d;
  radix_sort(d);
  EXPECT_EQ(d.size(), 0u);

  Array<int> a;
  a.append(7);
  radix_sort(a);
  ASSERT_EQ(a.size(), 1u);
  EXPECT_EQ(a(0), 7);
}

TEST(SortUtilsRandomSelect, duplicates_three_way_partition)
{
  DynArray<int> v = make_dynarray({9, 2, 4, 7, 3, 7, 10, 2, 7, 1, 8, 7, 7, 7, 7});
  std::vector<int> expected = {9, 2, 4, 7, 3, 7, 10, 2, 7, 1, 8, 7, 7, 7, 7};
  std::sort(expected.begin(), expected.end());

  for (size_t i = 0; i < v.size(); ++i)
    {
      DynArray<int> copy = v;
      int res = Aleph::random_select(&copy(0), static_cast<long>(i), static_cast<long>(copy.size()), std::less<int>());
      EXPECT_EQ(res, expected[i]) << "Mismatch at index " << i;
    }
}

TEST(SortUtilsRandomSelect, identical_elements)
{
  DynArray<int> v;
  for (int i = 0; i < 100; ++i)
    v.append(42);

  for (size_t i = 0; i < v.size(); i += 10)
    {
      DynArray<int> copy = v;
      int res = Aleph::random_select(&copy(0), static_cast<long>(i), static_cast<long>(copy.size()), std::less<int>());
      EXPECT_EQ(res, 42) << "Mismatch at index " << i;
    }
}

TEST(SortUtilsRandomSelect, sorted_and_reverse_sorted)
{
  DynArray<int> v;
  for (int i = 0; i < 50; ++i)
    v.append(i);

  DynArray<int> rev;
  for (int i = 49; i >= 0; --i)
    rev.append(i);

  for (size_t i = 0; i < v.size(); i += 5)
    {
      DynArray<int> copy_v = v;
      DynArray<int> copy_rev = rev;
      
      EXPECT_EQ(Aleph::random_select(&copy_v(0), static_cast<long>(i), static_cast<long>(copy_v.size()), std::less<int>()), static_cast<int>(i));
      EXPECT_EQ(Aleph::random_select(&copy_rev(0), static_cast<long>(i), static_cast<long>(copy_rev.size()), std::less<int>()), static_cast<int>(i));
    }
}

TEST(SortUtilsRandomSelect, RandomizedSeededProperty)
{
  std::mt19937 gen(42);
  for (int iter = 0; iter < 100; ++iter)
    {
      const size_t N = std::uniform_int_distribution<size_t>(1, 200)(gen);
      DynArray<int> a;
      std::vector<int> expected;
      for (size_t i = 0; i < N; ++i)
        {
          int val = std::uniform_int_distribution<int>(-1000, 1000)(gen);
          a.append(val);
          expected.push_back(val);
        }
      std::sort(expected.begin(), expected.end());

      const long k = std::uniform_int_distribution<long>(0, static_cast<long>(N) - 1)(gen);
      DynArray<int> copy = a;
      int res = Aleph::random_select(&copy(0), k, static_cast<long>(N), std::less<int>());
      EXPECT_EQ(res, expected[k]) << "Mismatch at iter " << iter << " rank " << k << " N " << N;
    }
}

// ================================================================
//                   Bucket Sort Tests
// ================================================================

TEST(BucketSort, float_uniform)
{
  constexpr size_t N = 500;
  DynArray<float> a;
  a.reserve(N);
  std::mt19937 gen(42);
  std::uniform_real_distribution<float> dist(0.0f, 1.0f);
  for (size_t i = 0; i < N; ++i)
    a(i) = dist(gen);

  bucket_sort(a);
  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(BucketSort, float_with_negatives)
{
  constexpr size_t N = 300;
  DynArray<float> a;
  a.reserve(N);
  std::mt19937 gen(123);
  std::uniform_real_distribution<float> dist(-100.0f, 100.0f);
  for (size_t i = 0; i < N; ++i)
    a(i) = dist(gen);

  bucket_sort(a);
  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(BucketSort, double_support)
{
  constexpr size_t N = 200;
  DynArray<double> a;
  a.reserve(N);
  std::mt19937 gen(77);
  std::uniform_real_distribution<double> dist(-50.0, 50.0);
  for (size_t i = 0; i < N; ++i)
    a(i) = dist(gen);

  bucket_sort(a);
  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(BucketSort, descending_order)
{
  constexpr size_t N = 100;
  DynArray<double> a;
  a.reserve(N);
  std::mt19937 gen(99);
  std::uniform_real_distribution<double> dist(-10.0, 10.0);
  for (size_t i = 0; i < N; ++i)
    a(i) = dist(gen);

  bucket_sort(a, Aleph::greater<double>());
  for (size_t i = 1; i < N; ++i)
    ASSERT_GE(a(i - 1), a(i)) << "Failed at index " << i << " values: " << a(i-1) << ", " << a(i);
}

TEST(BucketSort, custom_bucket_key)
{
  int a[] = {95, 23, 67, 12, 45, 78, 34, 56, 89, 1};
  const size_t n = sizeof(a) / sizeof(a[0]);
  const size_t num_buckets = 10;

  auto key = [](const int & val) -> size_t
  {
    return static_cast<size_t>(val / 10);
  };

  bucket_sort(a, n, num_buckets, key);
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(BucketSort, custom_bucket_key_move_only_pointer)
{
  struct MoveOnlyInt
  {
    int value = 0;

    MoveOnlyInt() = default;
    explicit MoveOnlyInt(const int v) : value(v) {}
    MoveOnlyInt(const MoveOnlyInt &) = delete;
    MoveOnlyInt & operator = (const MoveOnlyInt &) = delete;
    MoveOnlyInt(MoveOnlyInt &&) noexcept = default;
    MoveOnlyInt & operator = (MoveOnlyInt &&) noexcept = default;
  };

  static_assert(not std::is_copy_constructible_v<MoveOnlyInt>);
  static_assert(not std::is_copy_assignable_v<MoveOnlyInt>);

  MoveOnlyInt a[] = {
    MoveOnlyInt(7), MoveOnlyInt(1), MoveOnlyInt(4), MoveOnlyInt(0),
    MoveOnlyInt(6), MoveOnlyInt(2), MoveOnlyInt(5), MoveOnlyInt(3)
  };
  const size_t n = sizeof(a) / sizeof(a[0]);
  const size_t num_buckets = 4;
  auto key = [](const MoveOnlyInt & x) -> size_t
  {
    return static_cast<size_t>(x.value / 2);
  };
  auto cmp = [](const MoveOnlyInt & lhs, const MoveOnlyInt & rhs)
  {
    return lhs.value < rhs.value;
  };

  bucket_sort(a, n, num_buckets, key, cmp);

  for (size_t i = 1; i < n; ++i)
    ASSERT_LE(a[i - 1].value, a[i].value);
}

TEST(BucketSort, dynarray_support)
{
  constexpr size_t N = 100;
  DynArray<double> a;
  a.reserve(N);
  std::mt19937 gen(55);
  std::uniform_real_distribution<double> dist(0.0, 1.0);
  for (size_t i = 0; i < N; ++i)
    a(i) = dist(gen);

  bucket_sort(a);
  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(BucketSort, array_support)
{
  Array<double> a;
  std::mt19937 gen(99);
  std::uniform_real_distribution<double> dist(-10.0, 10.0);
  for (size_t i = 0; i < 50; ++i)
    a.append(dist(gen));

  bucket_sort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(BucketSort, c_array_overload)
{
  double a[] = {3.5, 1.2, 4.8, 0.3, 2.7, 1.9, 4.1, 0.1};
  bucket_sort(a);
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(BucketSort, dynlist_support)
{
  DynList<double> l;
  l.append(3.5);
  l.append(1.2);
  l.append(4.8);
  l.append(0.3);
  l.append(2.7);

  bucket_sort(l);

  double prev = -std::numeric_limits<double>::infinity();
  for (DynList<double>::Iterator it(l); it.has_curr(); it.next())
    {
      EXPECT_GE(it.get_curr(), prev);
      prev = it.get_curr();
    }
}

TEST(BucketSort, empty_and_singleton)
{
  DynArray<float> d;
  bucket_sort(d);
  EXPECT_EQ(d.size(), 0u);

  DynArray<float> s;
  s.reserve(1);
  s(0) = 42.0f;
  bucket_sort(s);
  ASSERT_EQ(s.size(), 1u);
  EXPECT_FLOAT_EQ(s(0), 42.0f);
}

TEST(BucketSort, all_equal)
{
  constexpr size_t N = 50;
  DynArray<float> a;
  a.reserve(N);
  for (size_t i = 0; i < N; ++i)
    a(i) = 7.7f;

  bucket_sort(a);
  for (size_t i = 0; i < N; ++i)
    EXPECT_FLOAT_EQ(a(i), 7.7f);
}

TEST(BucketSort, reverse_sorted_input)
{
  constexpr size_t N = 100;
  DynArray<double> a;
  a.reserve(N);
  for (size_t i = 0; i < N; ++i)
    a(i) = static_cast<double>(N - i);

  bucket_sort(a);
  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(BucketSort, null_pointer_contract)
{
  EXPECT_THROW((bucket_sort<float>(nullptr, 1)), std::invalid_argument);
  EXPECT_NO_THROW((bucket_sort<float>(nullptr, 0)));
}

TEST(BucketSort, stability)
{
  // Records with same bucket should preserve relative order
  struct Record
  {
    int group;
    int seq;
  };

  Record data[] = {{0, 0}, {2, 1}, {0, 2}, {1, 3}, {2, 4}, {1, 5}};
  const size_t n = sizeof(data) / sizeof(data[0]);
  const size_t num_buckets = 3;

  auto key = [](const Record & r) -> size_t { return r.group; };
  auto cmp = [](const Record & a, const Record & b) { return a.group < b.group; };

  bucket_sort(data, n, num_buckets, key, cmp);

  // Verify sorted by group
  for (size_t i = 1; i < n; ++i)
    ASSERT_LE(data[i - 1].group, data[i].group);

  // Verify stability: within same group, original order preserved
  // Group 0: seq 0, 2
  EXPECT_EQ(data[0].seq, 0);
  EXPECT_EQ(data[1].seq, 2);
  // Group 1: seq 3, 5
  EXPECT_EQ(data[2].seq, 3);
  EXPECT_EQ(data[3].seq, 5);
  // Group 2: seq 1, 4
  EXPECT_EQ(data[4].seq, 1);
  EXPECT_EQ(data[5].seq, 4);
}


TEST(BucketSort, zero_buckets)
{
  int a[] = {3, 1, 2};
  const size_t n = 3;
  const size_t num_buckets = 0;
  auto key = [](const int &) -> size_t { return 0; };

  // Zero buckets with n >= 2 must throw domain_error
  EXPECT_THROW(bucket_sort(a, n, num_buckets, key), std::domain_error);
}

// ================================================================
//                      Timsort Tests
// ================================================================

TEST(Timsort, already_sorted)
{
  constexpr size_t N = 200;
  DynArray<int> a;
  a.reserve(N);
  for (size_t i = 0; i < N; ++i)
    a(i) = static_cast<int>(i);

  timsort(a);
  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(Timsort, reverse_sorted)
{
  constexpr size_t N = 200;
  DynArray<int> a;
  a.reserve(N);
  for (size_t i = 0; i < N; ++i)
    a(i) = static_cast<int>(N - i);

  timsort(a);
  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(Timsort, random_small)
{
  int a[] = {5, 3, 8, 1, 9, 2, 7, 4, 6, 0};
  timsort(static_cast<int*>(a), size_t{10});
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(Timsort, random_large)
{
  constexpr size_t N = 10000;
  DynArray<int> a;
  a.reserve(N);
  std::mt19937 gen(42);
  std::uniform_int_distribution<int> dist(-1000000, 1000000);
  for (size_t i = 0; i < N; ++i)
    a(i) = dist(gen);

  timsort(a);
  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(Timsort, perf_large)
{
  if (not std::getenv("ENABLE_PERF_TESTS"))
    GTEST_SKIP() << "Skipping perf test (set ENABLE_PERF_TESTS to enable)";

  constexpr size_t N = 100000;
  DynArray<int> a;
  a.reserve(N);
  std::mt19937 gen(42);
  std::uniform_int_distribution<int> dist(-1000000, 1000000);
  for (size_t i = 0; i < N; ++i)
    a(i) = dist(gen);

  auto start = std::chrono::steady_clock::now();
  timsort(a);
  auto end = std::chrono::steady_clock::now();
  
  auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
  
  long max_ms = 500;
  if (const char * env_ms = std::getenv("TIMSORT_MAX_MS"))
    max_ms = std::atol(env_ms);

  EXPECT_LE(duration, max_ms) << "Timsort performance regression detected";

  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(Timsort, all_equal)
{
  constexpr size_t N = 100;
  DynArray<int> a;
  a.reserve(N);
  for (size_t i = 0; i < N; ++i)
    a(i) = 42;

  timsort(a);
  for (size_t i = 0; i < N; ++i)
    EXPECT_EQ(a(i), 42);
}

TEST(Timsort, two_sorted_halves)
{
  constexpr size_t N = 200;
  DynArray<int> a;
  a.reserve(N);
  // First half: 0, 2, 4, ... 198
  for (size_t i = 0; i < N / 2; ++i)
    a(i) = static_cast<int>(i * 2);
  // Second half: 1, 3, 5, ... 199
  for (size_t i = N / 2; i < N; ++i)
    a(i) = static_cast<int>((i - N / 2) * 2 + 1);

  timsort(a);
  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(Timsort, custom_comparator)
{
  constexpr size_t N = 50;
  DynArray<int> a;
  a.reserve(N);
  std::mt19937 gen(99);
  for (size_t i = 0; i < N; ++i)
    a(i) = static_cast<int>(gen() % 1000);

  timsort(a, Aleph::greater<int>());
  for (size_t i = 1; i < N; ++i)
    ASSERT_GE(a(i - 1), a(i));
}

TEST(Timsort, dynarray_support)
{
  auto a = make_dynarray({9, 1, 8, 2, 7, 3, 6, 4, 5, 0});
  timsort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(Timsort, array_support)
{
  Array<int> a;
  for (int x : {9, 1, 8, 2, 7, 3, 6, 4, 5, 0})
    a.append(x);

  timsort(a);
  for (size_t i = 1; i < a.size(); ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(Timsort, c_array_overload)
{
  int a[] = {5, 3, 8, 1, 9, 2, 7, 4, 6, 0};
  timsort(a);
  EXPECT_TRUE(std::is_sorted(std::begin(a), std::end(a)));
}

TEST(Timsort, dynlist_support)
{
  DynList<int> l = make_dynlist({5, 3, 8, 1, 9, 2, 7, 4, 6, 0});
  timsort(l);

  int prev = std::numeric_limits<int>::min();
  for (DynList<int>::Iterator it(l); it.has_curr(); it.next())
    {
      EXPECT_GE(it.get_curr(), prev);
      prev = it.get_curr();
    }
}

TEST(Timsort, empty_and_singleton)
{
  DynArray<int> d;
  timsort(d);
  EXPECT_EQ(d.size(), 0u);

  Array<int> a;
  a.append(7);
  timsort(a);
  ASSERT_EQ(a.size(), 1u);
  EXPECT_EQ(a(0), 7);
}

TEST(Timsort, null_pointer_contract)
{
  EXPECT_THROW((timsort<int>(nullptr, 1)), std::invalid_argument);
  EXPECT_NO_THROW((timsort<int>(nullptr, 0)));
}

TEST(Timsort, stability)
{
  struct Record
  {
    int key;
    int seq; // original order
    bool operator<(const Record & rhs) const { return key < rhs.key; }
  };

  Record data[] = {
    {3, 0}, {1, 1}, {4, 2}, {1, 3}, {5, 4},
    {9, 5}, {2, 6}, {6, 7}, {5, 8}, {3, 9}
  };
  const size_t n = sizeof(data) / sizeof(data[0]);

  auto cmp = [](const Record & a, const Record & b) { return a.key < b.key; };
  timsort(data, n, cmp);

  // Verify sorted by key
  for (size_t i = 1; i < n; ++i)
    ASSERT_LE(data[i - 1].key, data[i].key);

  // Verify stability: equal keys preserve original seq order
  for (size_t i = 1; i < n; ++i)
    if (data[i - 1].key == data[i].key)
      {
        EXPECT_LT(data[i - 1].seq, data[i].seq)
          << "Stability violated at index " << i;
      }
}

TEST(Timsort, string_sort)
{
  Array<std::string> a;
  a.append("banana");
  a.append("apple");
  a.append("cherry");
  a.append("date");
  a.append("apricot");

  timsort(a, Aleph::less<std::string>());

  EXPECT_EQ(a(0), "apple");
  EXPECT_EQ(a(1), "apricot");
  EXPECT_EQ(a(2), "banana");
  EXPECT_EQ(a(3), "cherry");
  EXPECT_EQ(a(4), "date");
}

TEST(Timsort, nearly_sorted)
{
  constexpr size_t N = 500;
  DynArray<int> a;
  a.reserve(N);
  for (size_t i = 0; i < N; ++i)
    a(i) = static_cast<int>(i);

  // Introduce a few inversions
  std::mt19937 gen(12);
  for (int k = 0; k < 10; ++k)
    {
      size_t i = gen() % N;
      size_t j = gen() % N;
      std::swap(a(i), a(j));
    }

  timsort(a);
  for (size_t i = 1; i < N; ++i)
    ASSERT_LE(a(i - 1), a(i));
}

TEST(Timsort, range_overload)
{
  int a[] = {9, 5, 3, 8, 1, 7, 2, 6, 4, 0};
  // Sort only the subrange [2, 7] (inclusive)
  timsort(a, 2L, 7L);

  // a[2..7] should be sorted
  for (int i = 3; i <= 7; ++i)
    ASSERT_LE(a[i - 1], a[i]);

  // Elements outside the range should be unchanged
  EXPECT_EQ(a[0], 9);
  EXPECT_EQ(a[1], 5);
  EXPECT_EQ(a[8], 4);
  EXPECT_EQ(a[9], 0);
}

TEST(Timsort, compute_minrun)
{
  using timsort_detail::compute_minrun;

  // n < 64: minrun == n
  EXPECT_EQ(compute_minrun(1), 1u);
  EXPECT_EQ(compute_minrun(32), 32u);
  EXPECT_EQ(compute_minrun(63), 63u);

  // n == 64: minrun == 32
  EXPECT_EQ(compute_minrun(64), 32u);

  // minrun should always be in [32, 64] for n >= 64
  for (size_t n = 64; n < 10000; ++n)
    {
      const size_t mr = compute_minrun(n);
      EXPECT_GE(mr, 32u) << "n=" << n;
      EXPECT_LE(mr, 64u) << "n=" << n;
    }
}

} // namespace
