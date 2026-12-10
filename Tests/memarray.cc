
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
 * @file memarray.cc
 * @brief Tests for Memarray
 */
# include <gtest/gtest.h>

# include <tpl_memArray.H>
# include <htlist.H>
# include <concepts>
# include <cstdio>
# include <cstdlib>
# include <exception>
# include <limits>
# include <memory>
# include <stdexcept>
# include <new>
# include <string>
# include <type_traits>

using namespace std;
using namespace testing;
using namespace Aleph;

bool is_power_of_two(size_t x)
{
  return ((x != 0) && !(x & (x - 1))) != 0;
}

struct Default_MemArray : public Test
{
  const size_t n = 64;
  MemArray<int> m = {n};
};

struct MemArray_with_30_items : public Test
{
  MemArray<int> m;
  MemArray_with_30_items()
  {
    for (size_t i = 0; i < 30; ++i)
      m.append(i);
  }
};

TEST(MemArray, Basic_initialization)
{
  {
    MemArray<int> m1;
    EXPECT_TRUE(is_power_of_two(m1.capacity()));
    EXPECT_EQ(m1.size(), 0);
    EXPECT_TRUE(m1.is_empty());
    EXPECT_THROW(m1.get(), underflow_error);
  }

  {
    MemArray<int> m1(32);
    EXPECT_TRUE(is_power_of_two(m1.capacity()));
    EXPECT_EQ(m1.size(), 0);
    EXPECT_TRUE(m1.is_empty());
    EXPECT_THROW(m1.get(), underflow_error);

    MemArray<int> m2(31);
    MemArray<int> m3(17);
    EXPECT_TRUE(is_power_of_two(m2.capacity()));
    EXPECT_TRUE(m2.is_empty());
    EXPECT_TRUE(m3.is_empty());
    EXPECT_EQ(m2.size(), 0);
    EXPECT_EQ(m3.size(), 0);
    EXPECT_EQ(m1.capacity(), m2.capacity());
    EXPECT_EQ(m1.capacity(), m3.capacity());
  }

  {
    MemArray<int> m1(512);
    EXPECT_TRUE(is_power_of_two(m1.capacity()));
    EXPECT_EQ(m1.size(), 0);
    EXPECT_TRUE(m1.is_empty());
    EXPECT_THROW(m1.get(), underflow_error);

    MemArray<int> m2(257);
    MemArray<int> m3(316);
    EXPECT_TRUE(is_power_of_two(m2.capacity()));
    EXPECT_TRUE(m2.is_empty());
    EXPECT_TRUE(m3.is_empty());
    EXPECT_EQ(m2.size(), 0);
    EXPECT_EQ(m3.size(), 0);
    EXPECT_EQ(m1.capacity(), m2.capacity());
    EXPECT_EQ(m1.capacity(), m3.capacity());
  }

  {
    MemArray<int> m1(4096);
    EXPECT_TRUE(is_power_of_two(m1.capacity()));
    EXPECT_EQ(m1.size(), 0);
    EXPECT_TRUE(m1.is_empty());
    EXPECT_THROW(m1.get(), underflow_error);

    MemArray<int> m2(2049);
    MemArray<int> m3(3000);
    EXPECT_TRUE(is_power_of_two(m2.capacity()));
    EXPECT_TRUE(m2.is_empty());
    EXPECT_TRUE(m3.is_empty());
    EXPECT_EQ(m2.size(), 0);
    EXPECT_EQ(m3.size(), 0);
    EXPECT_EQ(m1.capacity(), m2.capacity());
    EXPECT_EQ(m1.capacity(), m3.capacity());
  }
}

TEST_F(Default_MemArray, growing_in_2_powers)
{
  const size_t n = m.capacity();
  for (size_t i = 0; i < n; ++i)
    m.append(i);

  EXPECT_EQ(m.size(), n);
  EXPECT_EQ(m.capacity(), n);

  m.append(n); // this append would cause expansion
  EXPECT_EQ(m.capacity(), 2 * n);
  EXPECT_EQ(m.size(), n + 1);
  EXPECT_EQ(m.get_first(), 0);
  EXPECT_EQ(m.get_last(), n);

  // testing gap opening
  m.insert(-1);
  EXPECT_EQ(m.get_first(), -1);
  EXPECT_EQ(m.get_last(), n);

  EXPECT_THROW(m[m.size()], out_of_range);
  EXPECT_THROW(m[m.capacity()], out_of_range);

  { // Testing operator [] in read mode
    int k = -1;
    for (size_t i = 0; i < m.size(); ++i, ++k)
      EXPECT_EQ(m[i], k);
    EXPECT_EQ(k, n + 1);
  }

  { // Testing operator [] in write mode
    for (size_t i = 0; i < m.size(); ++i)
      m[i]++;

    int k = 0;
    for (size_t i = 0; i < m.size(); ++i, ++k)
      EXPECT_EQ(m[i], k);
    EXPECT_EQ(k, n + 2);
  }
}

TEST_F(Default_MemArray, putn)
{
  const size_t dim = m.capacity();

  m.putn(dim + 1); // This will cause expansion

  EXPECT_EQ(m.capacity(), 2 * dim); // Verify expansion
  EXPECT_FALSE(m.is_empty());
  EXPECT_EQ(m.size(), dim + 1);

  for (size_t i = 0; i < m.size(); ++i)
    {
      EXPECT_NO_THROW(m[i]);
      m[i] = i;
    }

  EXPECT_THROW(m[m.size()], out_of_range);
  EXPECT_THROW(m.get(m.size() + 1), underflow_error);

  size_t k = 0;
  EXPECT_NE(m.size(), k);
  for (size_t i = 0; i < m.size(); ++i, ++k)
    EXPECT_EQ(m[i], i);
  EXPECT_EQ(k, m.size()); // TEST that loop has been executed

  const size_t curr_cap = m.capacity();
  const size_t avail = m.capacity() - m.size();
  m.putn(avail); // this shouldn't cause expansion

  EXPECT_EQ(m.capacity(), curr_cap);
  EXPECT_EQ(m.size(), m.capacity());

  int item;
  EXPECT_NO_THROW(item = m.get(m.size())); // it must take out all items

  EXPECT_EQ(item, 0);
  EXPECT_TRUE(m.is_empty());
  EXPECT_EQ(m.size(), 0);
}

TEST(MemArrayMoveOnly, AppendAndRemoveUniquePtr)
{
  MemArray<std::unique_ptr<int>> m;

  auto p1 = std::make_unique<int>(5);
  auto p2 = std::make_unique<int>(7);

  m.append(std::move(p1));
  m.append(std::move(p2));

  ASSERT_EQ(m.size(), 2u);
  EXPECT_EQ(*m[0], 5);
  EXPECT_EQ(*m[1], 7);

  auto last = m.remove_last();
  EXPECT_EQ(*last, 7);
  EXPECT_EQ(m.size(), 1u);

  auto first = m.remove_first();
  EXPECT_EQ(*first, 5);
  EXPECT_TRUE(m.is_empty());
}

TEST_F(Default_MemArray, access_operator)
{
  EXPECT_TRUE(m.is_empty());
  EXPECT_EQ(m.size(), 0);
  EXPECT_NE(m.capacity(), 0);

  const size_t cap1 = m.capacity();

  // Test invalid accesses without insertion neither expansion 
  size_t k = 0;
  for (size_t i = 0; i < m.capacity(); ++i, ++k)
    EXPECT_THROW(m[i], out_of_range);
  EXPECT_EQ(k, m.capacity());
  EXPECT_EQ(m.capacity(), cap1); // capacity has not changed
  EXPECT_TRUE(m.is_empty());
  EXPECT_EQ(m.size(), 0);

  // Insert until capacity (no expansion)
  k = 0;
  for (size_t i = 0; i < m.capacity(); ++i, ++k)
    m.append(i);
  EXPECT_EQ(k, m.capacity());
  EXPECT_EQ(m.size(), m.capacity());

  // Test that item were inserted
  k = 0;
  for (size_t i = 0; i < m.capacity(); ++i, ++k)
    {
      EXPECT_NO_THROW(m[i]);
      EXPECT_EQ(m[i], i);
    }
  EXPECT_EQ(k, m.capacity());

  // Now we cause an expansion
  k = 0;
  for (size_t i = m.size(); i < 2 * cap1; ++i, ++k)
    m.append(i);

  EXPECT_EQ(k, cap1);
  EXPECT_EQ(m.capacity(), 2 * cap1);
  EXPECT_EQ(m.size(), 2 * cap1);

  k = 0;
  for (size_t i = 0; i < m.size(); ++i, ++k)
    {
      EXPECT_NO_THROW(m[i]);
      EXPECT_EQ(m[i], i);
    }
  EXPECT_EQ(k, m.capacity());
}

TEST_F(Default_MemArray, reserve)
{
  const size_t cap = m.capacity();
  EXPECT_TRUE(m.is_empty());
  EXPECT_NE(m.capacity(), 0);
  EXPECT_EQ(m.size(), 0);

  m.reserve(2 * cap + 1); // this should expand to 4*cap
  EXPECT_EQ(m.capacity(), 4 * cap);
}

TEST_F(MemArray_with_30_items, copy_and_assigment)
{
  EXPECT_FALSE(m.is_empty());
  EXPECT_EQ(m.size(), 30);
  EXPECT_EQ(m.capacity(), 32);
  size_t k = 0;
  for (size_t i = 0; i < m.size(); ++i, ++k)
    EXPECT_EQ(m[i], i);
  EXPECT_EQ(k, m.size());

  { // Copy constructor
    MemArray<int> aux = m;
    EXPECT_FALSE(aux.is_empty());
    EXPECT_EQ(aux.size(), 30);
    EXPECT_EQ(aux.capacity(), 32);
    size_t k = 0;
    for (size_t i = 0; i < m.size(); ++i, ++k)
      EXPECT_EQ(aux[i], i);
    EXPECT_EQ(k, m.size());
    EXPECT_NE(m.get_ptr(), aux.get_ptr());
  }

  { // move constructor
    auto ptr = m.get_ptr();
    MemArray<int> aux = move(m);
    EXPECT_EQ(aux.get_ptr(), ptr);
    EXPECT_FALSE(aux.is_empty());
    EXPECT_EQ(aux.size(), 30);
    EXPECT_EQ(aux.capacity(), 32);
    EXPECT_TRUE(m.is_empty());
    EXPECT_EQ(m.size(), 0);
    EXPECT_EQ(m.capacity(), 0);
    EXPECT_EQ(m.get_ptr(), nullptr); // array of zero must be nullptr
    size_t k = 0;
    for (size_t i = 0; i < m.size(); ++i, ++k)
      EXPECT_EQ(aux[i], i);
    EXPECT_EQ(k, m.size());
    EXPECT_NE(m.get_ptr(), aux.get_ptr());

    m.swap(aux); // restore m to previous initialized state
    EXPECT_EQ(m.get_ptr(), ptr);
    EXPECT_TRUE(aux.is_empty());
    EXPECT_EQ(aux.size(), 0);
    EXPECT_EQ(aux.capacity(), 0);
    EXPECT_FALSE(m.is_empty());
    EXPECT_EQ(m.size(), 30);
    EXPECT_EQ(m.capacity(), 32);
    k = 0;
    for (size_t i = 0; i < m.size(); ++i, ++k)
      EXPECT_EQ(m[i], i);
    EXPECT_EQ(k, m.size());
  }

  // copy assigment
  MemArray<int> aux;
  EXPECT_TRUE(aux.is_empty());
  EXPECT_EQ(aux.size(), 0);
  EXPECT_NE(aux.capacity(), 0);
  EXPECT_NE(aux.get_ptr(), nullptr);

  aux = m;
  EXPECT_FALSE(aux.is_empty());
  EXPECT_NE(m.size(), 0);
  EXPECT_EQ(aux.size(), m.size());
  EXPECT_EQ(aux.capacity(), m.capacity());
  EXPECT_FALSE(m.is_empty());
  EXPECT_NE(m.size(), 0);
  EXPECT_NE(m.capacity(), 0);
  EXPECT_NE(m.get_ptr(), aux.get_ptr()); // array of zero must be nullptr
  k = 0;
  for (size_t i = 0; i < m.size(); ++i, ++k)
    EXPECT_EQ(aux[i], m[i]);
  EXPECT_EQ(k, m.size());

  // TODO move assigment
}

TEST(MemArray, zero_capacity)
{
  MemArray<int> m(0);
  EXPECT_NE(m.capacity(), 0);
  EXPECT_EQ(m.size(), 0);
  EXPECT_NE(m.get_ptr(), nullptr);
  EXPECT_TRUE(m.is_empty());
}

TEST(MemArray, insertion_with_rvalues)
{
  MemArray<DynList<int>> m;
  EXPECT_EQ(m.size(), 0);
  EXPECT_TRUE(m.is_empty());

  size_t N = 0;
  for (size_t i = 0; i < 10; ++i)
    {
      DynList<int> l;
      EXPECT_TRUE(l.is_empty());
      for (size_t k = 0; k < 10; ++k, ++N)
        l.append(N);
      EXPECT_FALSE(l.is_empty());
      m.insert(move(l));
      EXPECT_TRUE(l.is_empty());
    }

  size_t n = 0;
  for (long i = 9; i >= 0; --i) // descending for matching values of N
    {
      const DynList<int> &l = m[i];
      EXPECT_FALSE(l.is_empty());
      for (auto it = l.get_it(); it.has_curr(); it.next(), ++n)
        EXPECT_EQ(it.get_curr(), n);
    }
}

TEST(MemArray, remove_with_rvalues)
{
  constexpr size_t num_items = 10;
  MemArray<DynList<int>> m;
  size_t N = 0;
  for (size_t i = 0; i < num_items; ++i)
    {
      DynList<int> l;
      EXPECT_TRUE(l.is_empty());
      for (size_t k = 0; k < num_items; ++k, ++N)
        l.insert(N);
      EXPECT_FALSE(l.is_empty());
      m.insert(move(l));
      EXPECT_TRUE(l.is_empty());
    }

  size_t n = N - 1;
  for (size_t i = 0; i < num_items; ++i)
    {
      DynList<int> l = m.remove_first();
      auto it = l.get_it();
      for (size_t k = 0; k < 10; ++k, it.next(), --n)
        EXPECT_EQ(it.get_curr(), n);
      assert(num_items - i < m.capacity()); // hard assert. Better leave it!
      // The removed slot lies beyond the logical size: inspect it with
      // access(), since operator() only reaches live items. Container
      // annotations report any read of that slot, so skip it then.
#ifndef ALEPH_MEMARRAY_ANNOTATIONS
      EXPECT_TRUE(m.access(num_items - i - 1).is_empty()); // verify moving
#endif
    }
}

TEST_F(Default_MemArray, contraction)
{
  for (size_t i = 0; i < n; ++i)
    m.append(i);

  EXPECT_EQ(m.capacity(), n);
  EXPECT_EQ(m.capacity(), m.size());

  size_t N = m.capacity();
  for (size_t i = 0; i < n; ++i)
    {
      EXPECT_EQ(m.remove_last(), n - i - 1);
      if (m.size() == N / 4 - 1 and m.size() > m.contract_threshold)
        {
          N /= 2;
          EXPECT_EQ(m.capacity(), N); // valid if contraction was done!
        }
    }
}

TEST_F(Default_MemArray, remove_on_empty)
{
  EXPECT_THROW(m.remove_last(), underflow_error);
  EXPECT_THROW(m.remove_first(), underflow_error);
  EXPECT_THROW(m.get(0), underflow_error);
  EXPECT_THROW(m.get(), underflow_error);
  EXPECT_THROW(m.get(2), underflow_error);
}

TEST(MemArray, reverse_empty_and_single_item)
{
  MemArray<int> m;
  EXPECT_NO_THROW(m.reverse());
  EXPECT_TRUE(m.is_empty());

  m.append(7);
  EXPECT_NO_THROW(m.reverse());
  EXPECT_EQ(m.size(), 1u);
  EXPECT_EQ(m[0], 7);
}

TEST(MemArray, putn_rejects_capacity_overflow)
{
  MemArray<int> m;
  EXPECT_THROW(m.putn(std::numeric_limits<size_t>::max()), overflow_error);
}

TEST(MemArray, as_stack)
{
  MemArray<int> m;

  EXPECT_THROW(m.top(), underflow_error);

  for (size_t i = 0; i < 100; ++i)
    EXPECT_EQ(m.push(i), i);

  for (size_t i = 100; i > 0; --i)
    EXPECT_EQ(m.pop(), i - 1);

  EXPECT_TRUE(m.is_empty());
  ASSERT_EQ(m.size(), 0);
  EXPECT_THROW(m.top(), underflow_error);
  EXPECT_THROW(m.pop(), underflow_error);
}

TEST(MemArray, Iterator_on_empty_container)
{
  MemArray<int> empty_m;
  MemArray<int>::Iterator it = empty_m;
  EXPECT_FALSE(it.has_curr());
  EXPECT_THROW(it.get_curr(), overflow_error);
  EXPECT_THROW(it.next(), overflow_error);
  EXPECT_THROW(it.prev(), underflow_error);
  it.reset();
  EXPECT_FALSE(it.has_curr());
  EXPECT_THROW(it.get_curr(), overflow_error);
  EXPECT_THROW(it.next(), overflow_error);
  EXPECT_THROW(it.prev(), underflow_error);
  it.reset_last();
  EXPECT_FALSE(it.has_curr());
  EXPECT_THROW(it.get_curr(), underflow_error);
  EXPECT_THROW(it.next(), overflow_error);
  EXPECT_THROW(it.prev(), underflow_error);
}

TEST_F(Default_MemArray, Iterator)
{
  int i = 0;
  for (MemArray<int>::Iterator it = m; it.has_curr(); it.next(), ++i)
    EXPECT_EQ(it.get_curr(), i);

  MemArray<int>::Iterator it = m;
  it.reset_last();
  i = n - 1;
  for (MemArray<int>::Iterator it = m; it.has_curr(); it.prev(), --i)
    EXPECT_EQ(it.get_curr(), i);
}

TEST(MemArray, traverse_on_empty_container)
{
  MemArray<int> m;
  size_t n = 0;
  auto ret = m.traverse([&n](int)
                        {
                          ++n;
                          return true;
                        });
  EXPECT_TRUE(ret);
  EXPECT_EQ(n, 0);
}

TEST_F(Default_MemArray, clear)
{
  const size_t cap = m.capacity();
  
  // Test 1: clear on empty
  EXPECT_TRUE(m.is_empty());
  EXPECT_EQ(m.size(), 0);
  
  static_assert(noexcept(m.clear()), "clear() must be noexcept");
  m.clear(); 
  
  EXPECT_TRUE(m.is_empty());
  EXPECT_EQ(m.size(), 0);
  EXPECT_EQ(m.capacity(), cap);
  EXPECT_NE(m.get_ptr(), nullptr);

  // Test 2: clear on populated
  for (size_t i = 0; i < 10; ++i)
    m.append(i);
    
  EXPECT_FALSE(m.is_empty());
  EXPECT_EQ(m.size(), 10);
  const size_t cap_before = m.capacity();
  const int* ptr_before = m.get_ptr();

  m.clear();

  EXPECT_TRUE(m.is_empty());
  EXPECT_EQ(m.size(), 0);
  EXPECT_EQ(m.capacity(), cap_before);
  EXPECT_EQ(m.get_ptr(), ptr_before);
  
  // Verify it can be reused
  m.append(100);
  EXPECT_EQ(m.size(), 1);
  EXPECT_EQ(m[0], 100);
}

TEST_F(Default_MemArray, traverse)
{
  int N = 0;
  auto ret = m.traverse([&N, this](int i)
                        {
                          ++N;
                          return i == n / 2;
                        }); // m is empty
  EXPECT_TRUE(ret);
  EXPECT_EQ(N, 0);

  for (size_t i = 0; i < n; ++i)
    m.append(i);

  EXPECT_EQ(N, 0);
  EXPECT_TRUE(m.size() > 0);
  EXPECT_EQ(m.size(), n);
  ret = m.traverse([&N, this](int i)
                   {
                     ++N;
                     return i < n / 2;
                   });
  EXPECT_FALSE(ret);
  EXPECT_EQ(N, n / 2 + 1);
}

// operator() reaches live items only: debug builds assert i < n. access()
// still reaches every reserved slot (ArrayQueue relies on it).
#ifndef NDEBUG
TEST(MemArray, call_operator_asserts_a_live_index_in_debug_builds)
{
  MemArray<int> a(16);
  a.put(1);
  a.put(2);
  EXPECT_EQ(a(1), 2);
  EXPECT_EQ(a.capacity(), 16U);
  EXPECT_DEATH((void) a(2), "i < n");
  EXPECT_NO_FATAL_FAILURE((void) a.access(2));
}
#endif

#ifdef ALEPH_MEMARRAY_ANNOTATIONS
// With ALEPH_ANNOTATE_CONTAINERS and AddressSanitizer, the reserved slots
// beyond the logical size are poisoned: a raw read of slot size() is reported
// as container-overflow after every operation that changes the size or the
// buffer, while the legitimate accesses of those operations are not.

/// @brief Read the first byte of slot i through a volatile access.
static void read_slot(const string *raw, size_t i)
{
  const volatile char *byte = reinterpret_cast<const volatile char *>(raw + i);
  volatile char sink = *byte;
  (void) sink;
}

/// @brief Verify that ASan rejects the first non-logical element.
static void expect_overflow_at_size(const MemArray<string> &a)
{
  ASSERT_LT(a.size(), a.capacity());
  if (a.size() > 0)
    read_slot(a.get_ptr(), a.size() - 1);  // live: no report
  EXPECT_DEATH(read_slot(a.get_ptr(), a.size()), "container-overflow");
}

TEST(MemArray, asan_annotations_follow_size_and_buffer_changes)
{
  MemArray<string> a(16);
  expect_overflow_at_size(a);                     // empty after construction
  for (int i = 0; i < 5; ++i)
    a.put(to_string(i));                          // put
  EXPECT_EQ(a(4), "4");
  expect_overflow_at_size(a);

  for (int i = 5; i < 40; ++i)
    a.append(to_string(i));                       // growth by expand()
  expect_overflow_at_size(a);

  for (int i = 0; i < 30; ++i)
    (void) a.get();                               // shrink by contract()
  EXPECT_EQ(a.size(), 10U);
  expect_overflow_at_size(a);

  a.putn(3);                                      // logical growth in place
  a(12) = "putn";
  expect_overflow_at_size(a);

  a.push("front");                                // open_gap()
  EXPECT_EQ(a(0), "front");
  EXPECT_EQ(a.remove_first(), "front");           // close_gap()
  expect_overflow_at_size(a);

  a.reserve(256);                                 // reallocation
  EXPECT_EQ(a(12), "putn");
  expect_overflow_at_size(a);

  MemArray<string> copy(a);                       // copy construction
  expect_overflow_at_size(copy);
  MemArray<string> assigned(4);
  assigned = a;                                   // copy assignment
  expect_overflow_at_size(assigned);
  MemArray<string> moved(std::move(copy));         // move construction
  expect_overflow_at_size(moved);
  assigned.swap(moved);
  expect_overflow_at_size(assigned);
  expect_overflow_at_size(moved);

  a.empty();                                      // logical emptying
  expect_overflow_at_size(a);
  a.empty_and_release();                          // release and reallocation
  expect_overflow_at_size(a);
  a.put("again");
  EXPECT_EQ(a(0), "again");
}
#endif

static_assert(std::is_nothrow_move_constructible_v<MemArray<int>>);

TEST(MemArray, moved_from_storage_recovers_on_every_insertion_path)
{
  for (int operation = 0; operation < 10; ++operation)
    {
      SCOPED_TRACE(operation);
      MemArray<int> source(16);
      source.append(17);
      MemArray<int> moved(std::move(source));
      EXPECT_EQ(source.size(), 0u);
      EXPECT_EQ(source.capacity(), 0u);
      EXPECT_FALSE(MemArray<int>::Iterator(source).has_curr());
      EXPECT_TRUE(source.traverse([](int) { return false; }));
      const int value = 9;
      switch (operation)
        {
        case 0: source.put(value); break;
        case 1: source.put(9); break;
        case 2: source.append(value); break;
        case 3: source.append(9); break;
        case 4: source.insert(value); break;
        case 5: source.insert(9); break;
        case 6: source.push(value); break;
        case 7: source.putn(1); source(0) = 9; break;
        case 8: source.reserve(16); source.put(9); break;
        case 9: source.empty_and_release(); source.put(9); break;
        }
      ASSERT_EQ(source.size(), 1u);
      EXPECT_GE(source.capacity(), MemArray<int>::Min_Dim);
      EXPECT_EQ(source(0), 9);
      EXPECT_EQ(moved(0), 17);
    }
}

TEST(MemArray, copying_and_moving_an_empty_moved_from_array)
{
  MemArray<int> source;
  source.put(7);
  MemArray<int> moved(std::move(source));
  MemArray<int> copy(source);
  MemArray<int> moved_again(std::move(source));
  MemArray<int> assigned;
  assigned = source;
  EXPECT_TRUE(copy.is_empty());
  EXPECT_TRUE(moved_again.is_empty());
  EXPECT_TRUE(assigned.is_empty());
  EXPECT_THROW(source[0], out_of_range);
  EXPECT_THROW(source.get(), underflow_error);
  moved_again.put(8);
  EXPECT_EQ(moved_again(0), 8);
  EXPECT_EQ(moved(0), 7);
}

TEST(MemArray, boolean_relocation_reads_only_logical_initialized_elements)
{
  MemArray<bool> a(32);
  a.put(true);
  a.reserve(64);
  EXPECT_TRUE(a(0));
  EXPECT_TRUE(a.get());  // contraction with no remaining logical elements
  a.put(true);
  a.putn(64);           // growth must not read fresh uninitialized slots
  for (size_t i = 1; i < a.size(); ++i)
    a(i) = false;
  EXPECT_TRUE(a(0));
  EXPECT_FALSE(a(64));
}

namespace
{
  /// @brief Element with observable lifetime and controllable assignment failures.
  struct ThrowingArrayItem
  {
    static inline int live = 0;
    static inline int assignments_left = -1;
    static inline bool steals = false;  ///< Whether a move assignment empties its source
    static constexpr int emptied = std::numeric_limits<int>::min();  ///< Value of a source emptied
    int value = 0;

    /// @brief Count default construction of a storage slot.
    ThrowingArrayItem() { ++live; }
    /// @brief Count copying an element.
    ThrowingArrayItem(const ThrowingArrayItem &other) : value(other.value) { ++live; }
    /// @brief Count a nonthrowing move construction.
    ThrowingArrayItem(ThrowingArrayItem &&other) noexcept : value(other.value) { ++live; }
    /// @brief Count destruction, including unused storage slots.
    ~ThrowingArrayItem() { --live; }

    /// @brief Fail at the configured assignment, otherwise store the value.
    ThrowingArrayItem &operator=(const ThrowingArrayItem &other)
    {
      if (assignments_left == 0)
        throw std::runtime_error("element assignment failed");
      if (assignments_left > 0)
        --assignments_left;
      value = other.value;
      return *this;
    }

    /// @brief Use the same controlled failure for move assignment; with
    /// `steals`, empty the source once the value is stored.
    ThrowingArrayItem &operator=(ThrowingArrayItem &&other)
    {
      *this = static_cast<const ThrowingArrayItem &>(other);
      if (steals)
        other.value = emptied;
      return *this;
    }
  };
}

TEST(MemArray, failed_assignment_releases_temporary_storage_and_restores_annotations)
{
  ASSERT_EQ(ThrowingArrayItem::live, 0);
  {
    MemArray<ThrowingArrayItem> a(16);
    a.putn(3);
    a(0).value = 7;
    const int original_live = ThrowingArrayItem::live;

    ThrowingArrayItem::assignments_left = 1;
    EXPECT_THROW(a.reserve(128), std::runtime_error);
    EXPECT_EQ(ThrowingArrayItem::live, original_live);
    EXPECT_EQ(a.size(), 3u);
    EXPECT_EQ(a.capacity(), 16u);

    ThrowingArrayItem::assignments_left = 1;
    EXPECT_THROW({ MemArray<ThrowingArrayItem> copy(a); }, std::runtime_error);
    EXPECT_EQ(ThrowingArrayItem::live, original_live);

    ThrowingArrayItem::assignments_left = 0;
    EXPECT_THROW(a.put(a(0)), std::runtime_error);
    EXPECT_EQ(a.size(), 3u);
#ifdef ALEPH_MEMARRAY_ANNOTATIONS
    EXPECT_EQ(__sanitizer_verify_contiguous_container(
                a.get_ptr(), a.get_ptr() + a.size(), a.get_ptr() + a.capacity()), 1);
#endif
    ThrowingArrayItem::assignments_left = -1;
    a.put(a(0));
    EXPECT_EQ(a(3).value, 7);
  }
  EXPECT_EQ(ThrowingArrayItem::live, 0);
}

namespace
{
  /// @brief Element whose default construction, that of every slot of a
  /// new buffer, can fail as an allocation does.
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

  /// @brief A string too long for the small-string buffer.
  std::string long_string(const char c)
  {
    return std::string(40, c);
  }
}

TEST(MemArray, put_of_own_element_copies_it_before_growing)
{
  MemArray<int> a(4);
  for (int i : {10, 20, 30, 40})
    a.put(i);
  ASSERT_EQ(a.size(), a.capacity());  // the next put grows the array

  EXPECT_EQ(a.put(a(0)), 10);  // used to read the freed buffer
  ASSERT_EQ(a.size(), 5u);
  for (int i = 0; i < 4; ++i)
    EXPECT_EQ(a(i), 10 * (i + 1));
  EXPECT_EQ(a(4), 10);

  EXPECT_EQ(a.put(a(1)), 20);  // with free capacity
  EXPECT_EQ(a(5), 20);
}

TEST(MemArray, put_of_own_moved_element_inserts_its_value)
{
  MemArray<std::string> a(4);
  for (char c : {'a', 'b', 'c', 'd'})
    a.put(long_string(c));
  ASSERT_EQ(a.size(), a.capacity());

  EXPECT_EQ(a.put(std::move(a(1))), long_string('b'));
  ASSERT_EQ(a.size(), 5u);
  EXPECT_EQ(a(0), long_string('a'));
  EXPECT_EQ(a(3), long_string('d'));

  EXPECT_EQ(a.put(std::move(a(2))), long_string('c'));  // with free capacity
  EXPECT_EQ(a(4), long_string('b'));
}

TEST(MemArray, push_of_own_element_inserts_its_value)
{
  MemArray<int> a(4);
  for (int i : {10, 20, 30})
    a.put(i);

  EXPECT_EQ(a.push(a(1)), 20);  // the gap used to overwrite the 20 first
  ASSERT_EQ(a.size(), 4u);
  const int with_room[] = {20, 10, 20, 30};
  for (size_t i = 0; i < 4; ++i)
    EXPECT_EQ(a(i), with_room[i]);

  ASSERT_EQ(a.size(), a.capacity());
  EXPECT_EQ(a.push(a(3)), 30);  // used to read the freed buffer
  ASSERT_EQ(a.size(), 5u);
  const int grown[] = {30, 20, 10, 20, 30};
  for (size_t i = 0; i < 5; ++i)
    EXPECT_EQ(a(i), grown[i]);
}

TEST(MemArray, push_of_own_moved_element_inserts_its_value)
{
  MemArray<std::string> a(4);
  for (char c : {'a', 'b', 'c'})
    a.put(long_string(c));

  EXPECT_EQ(a.push(std::move(a(1))), long_string('b'));
  ASSERT_EQ(a.size(), 4u);
  EXPECT_EQ(a(1), long_string('a'));
  EXPECT_EQ(a(3), long_string('c'));

  ASSERT_EQ(a.size(), a.capacity());
  EXPECT_EQ(a.push(std::move(a(3))), long_string('c'));
  ASSERT_EQ(a.size(), 5u);
  EXPECT_EQ(a(1), long_string('b'));
  EXPECT_EQ(a(2), long_string('a'));
}

TEST(MemArray, failed_copy_while_growing_leaves_the_array_unchanged)
{
  ASSERT_EQ(ThrowingArrayItem::live, 0);
  {
    MemArray<ThrowingArrayItem> a(4);
    for (int v = 1; v <= 4; ++v)
      {
        ThrowingArrayItem item;
        item.value = v;
        a.put(item);
      }
    ASSERT_EQ(a.size(), a.capacity());
    const int original_live = ThrowingArrayItem::live;

    ThrowingArrayItem::assignments_left = 0;  // copying the item fails
    EXPECT_THROW(a.put(a(0)), std::runtime_error);
    EXPECT_THROW(a.push(a(0)), std::runtime_error);
    ThrowingArrayItem::assignments_left = -1;

    EXPECT_EQ(ThrowingArrayItem::live, original_live);
    ASSERT_EQ(a.size(), 4u);
    EXPECT_EQ(a.capacity(), 4u);
    for (size_t i = 0; i < 4; ++i)
      EXPECT_EQ(a(i).value, static_cast<int>(i) + 1);
#ifdef ALEPH_MEMARRAY_ANNOTATIONS
    EXPECT_EQ(__sanitizer_verify_contiguous_container(
                a.get_ptr(), a.get_ptr() + a.size(), a.get_ptr() + a.capacity()), 1);
#endif
    a.put(a(0));
    EXPECT_EQ(a(4).value, 1);
  }
  EXPECT_EQ(ThrowingArrayItem::live, 0);
}

TEST(MemArray, failed_growth_leaves_a_moved_argument_untouched)
{
  MemArray<Failing_Slot> a(4);
  for (char c : {'a', 'b', 'c', 'd'})
    a.put(Failing_Slot(long_string(c)));
  ASSERT_EQ(a.size(), a.capacity());

  Failing_Slot x(long_string('x'));
  Failing_Slot::constructions_left = 0;  // the new buffer cannot be built
  EXPECT_THROW(a.put(std::move(x)), std::bad_alloc);
  EXPECT_THROW(a.push(std::move(x)), std::bad_alloc);
  Failing_Slot::constructions_left = -1;

  EXPECT_EQ(x.value, long_string('x'));
  ASSERT_EQ(a.size(), 4u);
  for (size_t i = 0; i < 4; ++i)
    EXPECT_EQ(a(i).value, long_string(static_cast<char>('a' + i)));

  a.put(std::move(x));
  EXPECT_EQ(a(4).value, long_string('x'));
}

namespace
{
  /// @brief A full array whose sequence starts at any slot, with its growth.
  template <class T>
  struct Full_Ring : public MemArray<T>
  {
    using MemArray<T>::grow_and_insert;

    /// @brief A value with the letter `c`: a `char`, a pair of doubles, or
    /// a string of it.
    static T of(const char c)
    {
      if constexpr (std::is_scalar_v<T>)
        return c;
      else if constexpr (std::is_trivially_copyable_v<T>)
        return T{double(c), -double(c)};
      else
        return T(1, c);
    }

    /// @brief The value of the item of logical position `i`.
    static T item(const size_t i) { return of(static_cast<char>('a' + i)); }

    /// @brief Fill `cap` slots: the item of position `i` goes `first` slots after.
    Full_Ring(const size_t cap, const size_t first) : MemArray<T>(cap)
    {
      for (size_t i = 0; i < cap; ++i)
        this->put(T());
      for (size_t i = 0; i < cap; ++i)
        (*this)((first + i) % cap) = item(i);
    }
  };

  /// @brief Grow rings of 8 with a new item at each position, from each slot.
  template <class T>
  void check_growth_of_rings()
  {
    const T inserted = Full_Ring<T>::of('#');
    for (size_t first = 0; first < 8; ++first)
      for (size_t pos = 0; pos <= 8; ++pos)
        {
          Full_Ring<T> ring(8, first);
          ASSERT_EQ(ring.size(), ring.capacity());
          T &ret = ring.grow_and_insert(pos, inserted, first);
          EXPECT_EQ(&ret, &ring(pos));
          ASSERT_EQ(ring.size(), 9u);
          EXPECT_EQ(ring.capacity(), 16u);
          EXPECT_EQ(ring.contract_threshold, 4u);
          for (size_t i = 0; i < 9; ++i)
            EXPECT_EQ(ring(i), i == pos ? inserted :
                      Full_Ring<T>::item(i < pos ? i : i - 1))
              << "first " << first << ", pos " << pos << ", i " << i;
        }
  }
}

// The queues grow from any slot and at their end, and the arrays, from
// the first slot and at any end. The growth is one for all of them.
TEST(MemArray, growth_inserts_at_any_position_of_a_sequence_from_any_slot)
{
  check_growth_of_rings<char>();    // a scalar goes to the growth as a copy
  check_growth_of_rings<string>();  // and what is not, as it comes
}

// The number of items at which an array contracts is a quarter of its
// capacity, and each reallocation takes it again: an array that grew has
// that of its new capacity, and not the one that its old buffer had
namespace
{
  /// @brief The capacity of an array of capacity `cap` after a removal
  /// that leaves it with `n` items: half of it from a quarter of it down,
  /// and never the least capacity.
  size_t capacity_after_removal(const size_t cap, const size_t n)
  {
    return n <= cap / 4 and cap / 2 > MemArray<int>::Min_Dim ? cap / 2 : cap;
  }

  /// @brief Grow arrays of `T` to each capacity, by their end and by their
  /// beginning, and empty them: they contract as their capacities say.
  template <class T, class Make>
  void check_contraction_after_growth(Make make)
  {
    for (const size_t cap : {8u, 16u, 32u, 64u, 128u})
      {
        // One item more than half of `cap`: the array has just grown to it
        const size_t items = cap / 2 + 1;
        MemArray<T> appended, pushed;
        for (size_t i = 0; i < items; ++i)
          {
            appended.put(make(i));
            pushed.push(make(i));
          }
        ASSERT_EQ(appended.capacity(), cap);
        ASSERT_EQ(pushed.capacity(), cap);
        EXPECT_EQ(appended.contract_threshold, cap / 4);
        EXPECT_EQ(pushed.contract_threshold, cap / 4);

        size_t expected = cap;
        for (size_t n = items; n-- > 0; /* nothing */)
          {
            EXPECT_EQ(appended.remove_last(), make(n));
            EXPECT_EQ(pushed.remove_first(), make(n));
            expected = capacity_after_removal(expected, n);
            ASSERT_EQ(appended.capacity(), expected)
              << "from " << cap << ", with " << n << " items";
            ASSERT_EQ(pushed.capacity(), expected)
              << "from " << cap << ", with " << n << " items";
            EXPECT_EQ(appended.contract_threshold, expected / 4);
            EXPECT_EQ(pushed.contract_threshold, expected / 4);
          }
      }
  }
}

TEST(MemArray, an_array_that_grew_contracts_at_a_quarter_of_its_new_capacity)
{
  // a scalar goes to the growth as a copy, and what is not, as it comes
  check_contraction_after_growth<int>([] (const size_t i) { return static_cast<int>(i); });
  check_contraction_after_growth<string>([] (const size_t i) { return to_string(i); });
}

// An array built with a capacity has the contraction threshold of it
TEST(MemArray, the_contraction_threshold_is_a_quarter_of_the_capacity)
{
  for (const size_t cap : {0u, 1u, 4u, 5u, 8u, 100u, 1024u})
    {
      const MemArray<int> a(cap);
      EXPECT_EQ(a.contract_threshold, a.capacity() / 4) << "built with " << cap;
    }

  MemArray<int> a;
  a.reserve(100);
  ASSERT_EQ(a.capacity(), 128u);
  EXPECT_EQ(a.contract_threshold, 32u);
}

// A relocation leaves the array with one buffer, that of its capacity,
// and with its items in their order. The items alive of the type that
// counts them are those of the buffers alive: more than a capacity of
// them is a buffer that was not freed.
namespace
{
  /// @brief An item that counts itself, with the value `v`.
  ThrowingArrayItem counted(const int v)
  {
    ThrowingArrayItem item;
    item.value = v;
    return item;
  }

  /// @brief Check that `a` has `count` items of values first, first +
  /// step, ..., in one buffer of capacity `cap`, annotated up to them; the
  /// first `emptied` of them, emptied by moves, have the value
  /// ThrowingArrayItem::emptied instead.
  void expect_one_buffer(const MemArray<ThrowingArrayItem> &a, const int first, const int step,
                         const size_t count, const size_t cap, const size_t emptied = 0)
  {
    ASSERT_EQ(a.size(), count);
    EXPECT_EQ(a.capacity(), cap);
    EXPECT_EQ(a.contract_threshold, cap / 4);
    EXPECT_EQ(ThrowingArrayItem::live, static_cast<int>(a.capacity()));
    for (size_t i = 0; i < count; ++i)
      EXPECT_EQ(a(i).value, i < emptied ? ThrowingArrayItem::emptied : first + step * static_cast<int>(i))
        << "item " << i;
#ifdef ALEPH_MEMARRAY_ANNOTATIONS
    EXPECT_EQ(__sanitizer_verify_contiguous_container(
                a.get_ptr(), a.get_ptr() + a.size(), a.get_ptr() + a.capacity()), 1);
#endif
  }
}

TEST(MemArray, every_relocation_leaves_one_buffer_with_the_items)
{
  ASSERT_EQ(ThrowingArrayItem::live, 0);
  {
    MemArray<ThrowingArrayItem> a;
    size_t cap = MemArray<ThrowingArrayItem>::Min_Dim;
    expect_one_buffer(a, 0, 1, 0, cap);

    for (int v = 0; v < 70; ++v)  // put(): a full array doubles its capacity
      {
        if (a.size() == cap)
          cap *= 2;
        a.put(counted(v));
        expect_one_buffer(a, 0, 1, v + 1, cap);
      }
    ASSERT_EQ(cap, 128u);

    a.reserve(cap);  // what it has: nothing to do
    expect_one_buffer(a, 0, 1, 70, cap);
    a.reserve(cap + 1);  // the next power of two
    expect_one_buffer(a, 0, 1, 70, cap = 256);

    a.putn(186);  // room up to the capacity: nothing to relocate
    for (int v = 70; v < 256; ++v)
      a(v).value = v;
    expect_one_buffer(a, 0, 1, 256, cap);
    a.putn(1);  // and one item more
    a(256).value = 256;
    expect_one_buffer(a, 0, 1, 257, cap = 512);

    while (a.size() > 0)  // get(): half the capacity when a quarter is left
      {
        const size_t n = a.size() - 1;
        EXPECT_EQ(a.get().value, static_cast<int>(n));
        expect_one_buffer(a, 0, 1, n, cap = capacity_after_removal(cap, n));
      }
    ASSERT_EQ(cap, 8u);

    for (int v = 0; v < 70; ++v)  // push(): the same by the beginning
      {
        if (a.size() == cap)
          cap *= 2;
        a.push(counted(v));
        expect_one_buffer(a, v, -1, v + 1, cap);
      }
    while (a.size() > 0)  // and remove_first()
      {
        const size_t n = a.size() - 1;
        EXPECT_EQ(a.remove_first().value, static_cast<int>(n));
        expect_one_buffer(a, static_cast<int>(n) - 1, -1, n, cap = capacity_after_removal(cap, n));
      }

    for (int v = 0; v < 70; ++v)
      a.put(counted(v));
    EXPECT_EQ(a.get(69).value, 1);  // 69 items at once: one contraction
    expect_one_buffer(a, 0, 1, 1, 64);
  }
  EXPECT_EQ(ThrowingArrayItem::live, 0);
}

// A relocation that fails leaves the array with the buffer that it had.
// Each way of relocating is tried with each of its assignments throwing:
// one for each item that changes of buffer, and before them, where an item
// enters, that of the new item. The items that moved before the failure
// are as their moves left them: as they were, with a move that copies, and
// emptied, with one that empties its source.
namespace
{
  /// @brief A way of relocating an array, with the state that it starts
  /// from and those that it leaves.
  struct Relocation_Case
  {
    const char *name;                                   ///< For the messages
    size_t cap;                                         ///< Capacity before
    size_t items;                                       ///< Items before: 0, 1, ...
    void (*relocate)(MemArray<ThrowingArrayItem> &);    ///< What relocates
    size_t assignments;                                 ///< Those that it makes
    size_t items_if_it_fails;                           ///< Items after a failure
    int first_after;                                    ///< Value of the first item after
    size_t items_after;                                 ///< Items after
    size_t cap_after;                                   ///< Capacity after
  };

  const Relocation_Case relocation_cases[] = {
    {"reserve", 16, 5, [] (MemArray<ThrowingArrayItem> &a) { a.reserve(64); }, 5, 5, 0, 5, 64},
    {"putn", 16, 5,
     [] (MemArray<ThrowingArrayItem> &a)
     {
       a.putn(20);
       for (int v = 5; v < 25; ++v)
         a(v).value = v;
     },
     5, 5, 0, 25, 32},
    // the item leaves before the array contracts
    {"get", 32, 9, [] (MemArray<ThrowingArrayItem> &a) { (void) a.get(); }, 8, 8, 0, 8, 16},
    {"put", 16, 16, [] (MemArray<ThrowingArrayItem> &a) { a.put(counted(16)); }, 17, 16, 0, 17, 32},
    {"push", 16, 16, [] (MemArray<ThrowingArrayItem> &a) { a.push(counted(-1)); }, 17, 16, -1, 17, 32},
  };
}

TEST(MemArray, a_relocation_that_fails_at_any_assignment_keeps_the_buffer)
{
  ASSERT_EQ(ThrowingArrayItem::live, 0);
  for (const bool steals : {false, true})
    for (const Relocation_Case &c : relocation_cases)
      for (size_t failing = 0; failing <= c.assignments; ++failing)
        {
          SCOPED_TRACE(string(c.name) + ", assignment " + to_string(failing) + " throws, " +
                       (steals ? "a move empties its source" : "a move copies"));
          {
            MemArray<ThrowingArrayItem> a(c.cap);
            for (size_t i = 0; i < c.items; ++i)
              a.put(counted(static_cast<int>(i)));
            expect_one_buffer(a, 0, 1, c.items, c.cap);

            const ThrowingArrayItem *const buffer = a.get_ptr();
            ThrowingArrayItem::assignments_left = static_cast<int>(failing);
            ThrowingArrayItem::steals = steals;
            bool threw = false;
            try
              {
                c.relocate(a);
              }
            catch (const std::runtime_error &)
              {
                threw = true;
              }
            ThrowingArrayItem::assignments_left = -1;
            ThrowingArrayItem::steals = false;

            // It throws at each of its assignments, and has no one more
            ASSERT_EQ(threw, failing < c.assignments);
            if (threw)
              {
                // The same buffer, and not a copy of it: references survive.
                // The items move from the first, after the new item where
                // one enters: those before the failure, emptied or not
                const size_t entering = c.assignments - c.items_if_it_fails;
                const size_t moved = failing > entering ? failing - entering : 0;
                EXPECT_EQ(a.get_ptr(), buffer);
                expect_one_buffer(a, 0, 1, c.items_if_it_fails, c.cap, steals ? moved : 0);
              }
            else
              expect_one_buffer(a, c.first_after, 1, c.items_after, c.cap_after);
          }
          EXPECT_EQ(ThrowingArrayItem::live, 0);
        }
}

// A destructor of an item that throws while a relocation frees the old
// buffer ends the program, as when the array is destroyed: in each of the
// relocations of relocation_cases, which reach the two functions that
// relocate.
namespace
{
  /// @brief An item whose destructor throws once it is armed.
  struct Throwing_Destructor
  {
    static inline int armed = 0;  ///< Destructor calls up to the one that throws; 0: none
    int value = 0;                ///< The item

    /// @brief Throw at the armed call.
    ~Throwing_Destructor() noexcept(false)
    {
      if (armed > 0 and --armed == 0)
        throw std::runtime_error("a destructor threw");
    }
  };

  /// @brief Handler of std::terminate(): say that the program ends, and
  /// end it without the core dump of abort(), which takes a second.
  [[noreturn]] void say_it_ends()
  {
    fputs("terminate: a destructor threw while a buffer was freed\n", stderr);
    _Exit(EXIT_FAILURE);
  }

  /// @brief A relocation, from an array of `cap` slots with `items` items.
  struct Release_Case
  {
    const char *name;                                   ///< The operation
    size_t cap;                                         ///< Capacity before
    size_t items;                                       ///< Items before
    void (*relocate)(MemArray<Throwing_Destructor> &);  ///< It relocates
  };

  const Release_Case release_cases[] = {
    {"reserve", 16, 5, [] (MemArray<Throwing_Destructor> &a) { a.reserve(64); }},
    {"putn", 16, 5, [] (MemArray<Throwing_Destructor> &a) { a.putn(20); }},
    {"get", 32, 9, [] (MemArray<Throwing_Destructor> &a) { (void) a.get(); }},
    {"put", 16, 16, [] (MemArray<Throwing_Destructor> &a) { a.put(Throwing_Destructor()); }},
    {"push", 16, 16, [] (MemArray<Throwing_Destructor> &a) { a.push(Throwing_Destructor()); }},
  };
}

TEST(MemArray, a_destructor_that_throws_while_a_relocation_frees_the_buffer_ends_the_program)
{
  for (const Release_Case &c : release_cases)
    {
      SCOPED_TRACE(c.name);
      EXPECT_DEATH(
        {
          set_terminate(say_it_ends);
          MemArray<Throwing_Destructor> a(c.cap);
          a.putn(c.items);
          Throwing_Destructor::armed = 1;
          try
            {
              c.relocate(a);
            }
          catch (...)  // the array may keep a freed buffer: not destroyed
            {
              fputs("the exception left the relocation\n", stderr);
              _Exit(EXIT_SUCCESS);  // not a death
            }
        },
        "a destructor threw while a buffer was freed");
    }
}

// A copy has the items and the capacity of its original, whatever its size:
// a trivially copyable type goes by memcpy() from 5 items on, and the
// others item by item
namespace
{
  struct Pair_Of_Doubles
  {
    double x = 0, y = 0;
    bool operator == (const Pair_Of_Doubles &) const = default;
  };

  template <class T, class Make>
  void check_copies_of_every_size(Make make)
  {
    for (size_t n = 0; n <= 40; ++n)
      {
        MemArray<T> a;
        for (size_t i = 0; i < n; ++i)
          a.append(make(i));
        const MemArray<T> copy(a);
        ASSERT_EQ(copy.size(), n);
        EXPECT_EQ(copy.capacity(), a.capacity()) << n << " items";
        for (size_t i = 0; i < n; ++i)
          EXPECT_EQ(copy(i), a(i)) << n << " items, item " << i;
        EXPECT_TRUE(n == 0 or &copy(0) != &a(0)) << n << " items";
      }
  }
}

TEST(MemArray, copies_have_the_items_and_the_capacity_of_every_size)
{
  static_assert(std::is_trivially_copyable_v<Pair_Of_Doubles>);
  check_copies_of_every_size<int>([] (size_t i) { return int(i * 7); });
  check_copies_of_every_size<char>([] (size_t i) { return char('a' + i % 26); });
  check_copies_of_every_size<Pair_Of_Doubles>([] (size_t i)
    {
      return Pair_Of_Doubles{double(i), -double(i) / 4};
    });
  check_copies_of_every_size<string>([] (size_t i) { return string(i + 20, 'x'); });
}

// The growth moves a struct with memcpy(); the struct goes to it by
// reference, so that the item that it inserts may be one of the array
TEST(MemArray, growth_of_a_trivially_copyable_struct_from_any_slot)
{
  check_growth_of_rings<Pair_Of_Doubles>();
}

namespace
{
  /// @brief Assigned through a template, which counts the assignments. Its
  /// copy and move assignments are not eligible, so that GCC finds it
  /// trivially copyable, but its assignment is not trivial.
  template <int K>
  struct Assigned_By_Template
  {
    int value = 0;
    static inline int assignments = 0;

    Assigned_By_Template() = default;

    /// @brief An item of value `v`.
    Assigned_By_Template(const int v) : value(v) {}

    Assigned_By_Template(const Assigned_By_Template &) = default;
    Assigned_By_Template(Assigned_By_Template &&) = default;
    Assigned_By_Template &operator = (const Assigned_By_Template &)
      requires (K < 0) = default;
    Assigned_By_Template &operator = (Assigned_By_Template &&)
      requires (K < 0) = default;

    /// @brief Assign `a`, and count it.
    template <class U>
      requires std::same_as<std::remove_cvref_t<U>, Assigned_By_Template>
    Assigned_By_Template &operator = (U && a)
    {
      ++assignments;
      value = a.value;
      return *this;
    }
  };
}

// A copy and a growth go through an assignment that is not trivial, as
// with a few items, whatever the type traits say of the copy
TEST(MemArray, a_type_whose_assignment_is_not_trivial_is_copied_and_grown_through_it)
{
  using T = Assigned_By_Template<0>;
  static_assert(not std::is_trivially_copy_assignable_v<T>);
  MemArray<T> a(8);
  for (int i = 0; i < 8; ++i)
    a.append(T(i));
  T::assignments = 0;
  const MemArray<T> copy(a);
  EXPECT_EQ(T::assignments, 8);
  T::assignments = 0;
  a.append(T(8));  // full: it grows
  EXPECT_EQ(T::assignments, 9);
  for (int i = 0; i < 9; ++i)
    EXPECT_EQ(a(i).value, i);
}
