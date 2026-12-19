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
 * @file compact_memory_test.cc
 * @brief What the structures that promise to save memory ask for
 */

// Each bucket of Compact_Cuckoo_Filter was a BitArray, with a directory and
// blocks of its own for 4 bytes of fingerprints: a filter of a million items
// took 2.9 GB, where its memory_usage() said 2 MB and the standard
// Cuckoo_Filter takes 8 MB. The tests of the filter compared memory_usage()
// with what it should be, and none looked at what it took.
//
// These tests count the bytes that reach operator new, which
// allocation_failure.H replaces: for that filter, all of them; for the other
// structures that pack their bits, that they are few more than the bits. The
// directory of a DynArray, which takes malloc(), is not counted.

#include <gtest/gtest.h>

#include "allocation_failure.H"

#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

#include <bitArray.H>
#include <bloom-filter.H>
#include <compact-cuckoo-filter.H>
#include <compact-quotient-filter.H>
#include <cuckoo-filter.H>
#include <quotient-filter.H>
#include <tpl_array.H>
#include <tpl_ca_bit_storage.H>
#include <tpl_graph.H>
#include <tpl_matgraph.H>
#include <tpl_packed_matrix.H>

using namespace Aleph;

namespace
{
  // The bytes that an operation asks operator new for
  template <class Operation> size_t bytes_of(Operation operation)
  {
    const size_t before = allocated_bytes;
    operation();
    return allocated_bytes - before;
  }

  class CompactMemory : public testing::Test
  {
  protected:
    void SetUp() override
    {
      if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
        GTEST_SKIP() << "ThreadSanitizer has an operator new of its own";
    }
  };

  template <size_t Bits, size_t Entries> void expect_the_memory_that_it_says()
  {
    for (const size_t capacity : {0, 1, 2, 3, 100, 1000})
      {
        SCOPED_TRACE(testing::Message() << Bits << " bits, " << Entries << " entries, capacity " << capacity);
        const size_t blocks = allocations;
        const size_t before = allocated_bytes;
        Compact_Cuckoo_Filter<int, Bits, Entries> filter(capacity, 1);
        const size_t bytes = allocated_bytes - before;
        EXPECT_EQ(allocations, blocks + 1);
        EXPECT_EQ(filter.memory_usage(), bytes);

        // The last of its words may not be full, and there is one more
        const size_t bits = (filter.capacity() - 4) * Bits;  // the 4 of the stash are in the filter
        EXPECT_GE(bytes, (bits + 7) / 8);
        EXPECT_LE(bytes, bits / 8 + 2 * sizeof(std::uint64_t));

        // It takes no more to fill it, until it refuses items, nor to empty it
        const int keys = static_cast<int>(filter.capacity()) + 10;
        int inserted = 0, found = 0;
        for (int key = 0; key < keys; ++key)
          inserted += filter.insert(key);
        for (int key = 0; key < keys; ++key)
          found += filter.contains(key);
        for (int key = 0; key < keys; key += 2)
          (void) filter.remove(key);
        EXPECT_EQ(filter.memory_usage(), bytes);
        filter.clear();
        EXPECT_EQ(allocations, blocks + 1);
        EXPECT_EQ(filter.memory_usage(), bytes);
        EXPECT_LT(inserted, keys);
        EXPECT_GE(found, inserted);
      }
  }

  // The bits in bytes, 2 % more and 8 KB: the blocks of a DynArray take 4 KB.
  // With fewer than the bits, nothing would have been measured
  void expect_few_more(const size_t bits, const size_t bytes)
  {
    EXPECT_GE(bytes, bits / 8);
    EXPECT_LE(bytes, bits / 8 + bits / 400 + 8192);
  }

  template <class Filter> void fill(Filter & filter, const size_t n)
  {
    for (size_t i = 0; i < n; ++i)
      (void) filter.insert(static_cast<int>(i));
    EXPECT_TRUE(filter.contains(0));
  }
}  // namespace

TEST_F(CompactMemory, a_cuckoo_filter_asks_for_what_it_says_and_for_no_more)
{
  expect_the_memory_that_it_says<1, 1>();
  expect_the_memory_that_it_says<1, 4>();
  expect_the_memory_that_it_says<7, 3>();
  expect_the_memory_that_it_says<8, 4>();
  expect_the_memory_that_it_says<12, 4>();
  expect_the_memory_that_it_says<16, 8>();
  expect_the_memory_that_it_says<31, 2>();
  expect_the_memory_that_it_says<32, 4>();
}

TEST_F(CompactMemory, a_copy_of_a_cuckoo_filter_asks_for_as_much_and_a_move_for_nothing)
{
  using Filter = Compact_Cuckoo_Filter<int>;
  Filter filter(1000, 1);
  fill(filter, 500);
  const size_t bytes = filter.memory_usage();

  Filter other(10, 1);
  EXPECT_EQ(bytes_of([&] { other = filter; }), bytes);
  EXPECT_EQ(other.memory_usage(), bytes);
  EXPECT_EQ(bytes_of([&] { const Filter copy(filter); EXPECT_EQ(copy.memory_usage(), bytes); }), bytes);

  EXPECT_EQ(bytes_of([&] { Filter taken(std::move(filter)); other.swap(taken); other = std::move(taken); }), 0u);
  EXPECT_EQ(other.size(), 500u);
  EXPECT_EQ(other.memory_usage(), bytes);

  // The one that was moved from has no memory, and takes it when it inserts
  EXPECT_EQ(filter.memory_usage(), 0u);
  EXPECT_EQ(bytes_of([&] {
    const Filter copy(filter);
    filter.clear();
    EXPECT_FALSE(filter.contains(1) or filter.remove(1) or copy.contains(1));
  }), 0u);
  bool inserted = false;
  EXPECT_EQ(bytes_of([&] { inserted = filter.insert(1); }), bytes);
  EXPECT_TRUE(inserted and filter.contains(1));
  EXPECT_EQ(filter.memory_usage(), bytes);
}

TEST_F(CompactMemory, a_cuckoo_filter_that_gets_no_memory_stays_as_it_was)
{
  using Filter = Compact_Cuckoo_Filter<int>;
  Filter source(1000, 1), target(10, 1);
  fill(source, 500);
  for (int key = 500; key < 505; ++key)
    ASSERT_TRUE(target.insert(key));
  const Filter before(target);

  bool thrown = false;
  {
    const No_Memory no_memory;
    try { target = source; } catch (const std::bad_alloc &) { thrown = true; }
  }
  EXPECT_TRUE(thrown);
  EXPECT_EQ(target.size(), before.size());
  EXPECT_EQ(target.capacity(), before.capacity());
  for (int key = 0; key < 1000; ++key)
    ASSERT_EQ(target.contains(key), before.contains(key)) << "key " << key;

  const Filter taken(std::move(source));
  thrown = false;
  {
    const No_Memory no_memory;
    try { (void) source.insert(1); } catch (const std::bad_alloc &) { thrown = true; }
  }
  EXPECT_TRUE(thrown);
  EXPECT_TRUE(source.is_empty());
  EXPECT_FALSE(source.contains(1));
  EXPECT_TRUE(source.insert(1) and source.contains(1));
}

// The part that the documentation of the two compact filters says
TEST_F(CompactMemory, a_compact_filter_asks_for_the_part_of_the_standard_one_that_it_says)
{
  constexpr size_t n = size_t(1) << 20;
  const size_t cuckoo = bytes_of([] { Cuckoo_Filter<int> filter(n, 1); fill(filter, 10); });
  EXPECT_LE(bytes_of([] { Compact_Cuckoo_Filter<int> filter(n, 1); fill(filter, 10); }), cuckoo / 4);
  EXPECT_LE(bytes_of([] { Compact_Cuckoo_Filter<int, 12> filter(n, 1); fill(filter, 10); }), cuckoo * 12 / 32);
  EXPECT_LE(bytes_of([] { Compact_Cuckoo_Filter<int, 16> filter(n, 1); fill(filter, 10); }), cuckoo / 2);

  const std::uint8_t q = 20, r = 8;
  const size_t quotient = bytes_of([=] { Quotient_Filter<int> filter(q, r); fill(filter, 10); });
  EXPECT_LE(bytes_of([=] { Compact_Quotient_Filter<int> filter(q, r); fill(filter, 10); }), quotient * 18 / 100);
}

TEST_F(CompactMemory, the_structures_that_pack_their_bits_ask_for_few_more)
{
  for (const size_t n : {size_t(1000), size_t(100000)})
    {
      SCOPED_TRACE(testing::Message() << n << " items");
      {
        SCOPED_TRACE("BitArray");
        expect_few_more(8 * n, bytes_of([n] {
          BitArray bits(8 * n);
          for (size_t i = 0; i < 8 * n; ++i)
            bits.write_bit(i, i % 3 == 0);
          EXPECT_EQ(bits.size(), 8 * n);
        }));
        expect_few_more(8 * n, bytes_of([n] {
          BitArray bits;
          for (size_t i = 0; i < 8 * n; ++i)
            bits.push(i % 3 == 0);
          EXPECT_EQ(bits.size(), 8 * n);
        }));
      }
      {
        SCOPED_TRACE("Bit_Cell_Storage");
        expect_few_more(8 * n, bytes_of([n] {
          const CA::Bit_Cell_Storage<2> cells({8, static_cast<CA::ca_size_t>(n)}, true);
          EXPECT_EQ(cells.size(), 8 * n);
        }));
      }
      {
        SCOPED_TRACE("Bloom_Filter");
        expect_few_more(10 * n, bytes_of([n] { Bloom_Filter<int> filter(10 * n, size_t(7)); fill(filter, n); }));
      }
      {
        SCOPED_TRACE("Compact_Cuckoo_Filter");
        const size_t slots = Compact_Cuckoo_Filter<int>(n, 1).capacity() - 4;
        expect_few_more(slots * 8, bytes_of([n] { Compact_Cuckoo_Filter<int> filter(n, 1); fill(filter, n); }));
        expect_few_more(slots * 12, bytes_of([n] { Compact_Cuckoo_Filter<int, 12> filter(n, 1); fill(filter, n); }));
      }
      {
        SCOPED_TRACE("Compact_Quotient_Filter");
        std::uint8_t q = 1;
        while ((size_t(1) << q) / 2 < n)
          ++q;
        const std::uint8_t r = 8;
        expect_few_more((size_t(1) << q) * (3 + r), bytes_of([=] {
          Compact_Quotient_Filter<int> filter(q, r);
          fill(filter, n);
        }));
      }
      {
        SCOPED_TRACE("Packed_Matrix");  // an Array reserves the next power of two of rows
        using Matrix = Packed_Matrix<bits(3), bits(5)>;
        const size_t rows = next_power_of_2(n);
        expect_few_more(rows * 8, bytes_of([n] { const Matrix matrix(n); EXPECT_EQ(matrix.rows(), n); }));
      }
    }

  SCOPED_TRACE("Bit_Mat_Graph");  // and its nodes, in a DynArray, whose blocks are of 4096 of them
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  constexpr int nodes = 1000;
  Graph g;
  for (int i = 0; i < nodes; ++i)
    g.insert_node(i);
  expect_few_more(nodes * nodes + 4096 * 8 * sizeof(Graph::Node *), bytes_of([&g] {
    Bit_Mat_Graph<Graph> matrix(g);
    for (int i = 0; i < nodes; ++i)
      for (int j = 0; j < nodes; ++j)
        matrix(i, j) = 1;
    EXPECT_EQ(matrix.get_num_nodes(), size_t(nodes));
  }));
}
