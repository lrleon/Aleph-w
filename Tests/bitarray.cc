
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
 * @file bitarray.cc
 * @brief Tests for Bitarray
 */

#include <gtest/gtest.h>

#include <bitArray.H>

// Under ASan, the bytes that the program has allocated can be read: a test
// checks with them that a move allocates nothing. DynArray takes its
// directory from malloc(), which the operator new of a test cannot count
#if defined(__SANITIZE_ADDRESS__)
#  define BITARRAY_TEST_READS_ALLOCATED_BYTES 1
#elif defined(__has_feature)
#  if __has_feature(address_sanitizer)
#    define BITARRAY_TEST_READS_ALLOCATED_BYTES 1
#  endif
#endif
#ifdef BITARRAY_TEST_READS_ALLOCATED_BYTES
#  include <cstddef>
// Of the runtime of ASan. GCC does not ship <sanitizer/allocator_interface.h>
extern "C" size_t __sanitizer_get_current_allocated_bytes();
#endif

#include <cstdint>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

using namespace Aleph;
using namespace std;

namespace {

struct SavedBitArray
{
  size_t num_bytes = 0;
  size_t num_bits = 0;
  vector<int> bytes;
};

SavedBitArray save_and_parse(const BitArray &arr)
{
  ostringstream out;
  arr.save(out);

  istringstream in(out.str());
  SavedBitArray parsed;
  in >> parsed.num_bytes >> parsed.num_bits;
  parsed.bytes.reserve(parsed.num_bytes);
  for (size_t i = 0; i < parsed.num_bytes; ++i)
    {
      int value = 0;
      in >> value;
      parsed.bytes.push_back(value);
    }
  return parsed;
}

string bits_to_string(const vector<unsigned int> &bits)
{
  string out;
  out.reserve(bits.size());
  for (auto bit : bits)
    out.push_back(bit ? '1' : '0');
  return out;
}

template <typename U>
string to_bit_string(U value, const size_t num_bits)
{
  string out;
  out.reserve(num_bits);
  for (size_t i = 0; i < num_bits; ++i)
    {
      const size_t shift = num_bits - i - 1;
      const bool bit = ((value >> shift) & U(1)) != 0;
      out.push_back(bit ? '1' : '0');
    }
  return out;
}

template <typename T>
string expected_set_num_bits(const T value)
{
  using U = std::make_unsigned_t<T>;
  const U u = static_cast<U>(value);
  return to_bit_string(u, sizeof(T) * 8);
}

vector<unsigned int> random_bits(mt19937 &rng, const size_t n)
{
  bernoulli_distribution dist(0.5);
  vector<unsigned int> bits;
  bits.reserve(n);
  for (size_t i = 0; i < n; ++i)
    bits.push_back(dist(rng) ? 1u : 0u);
  return bits;
}

BitArray from_bits(const vector<unsigned int> &bits)
{
  BitArray arr(bits.size());
  for (size_t i = 0; i < bits.size(); ++i)
    if (bits[i])
      arr.write_bit(i, 1);
  return arr;
}

vector<unsigned int> or_bits(const vector<unsigned int> &a,
                             const vector<unsigned int> &b)
{
  const size_t n = max(a.size(), b.size());
  vector<unsigned int> out(n, 0);
  for (size_t i = 0; i < n; ++i)
    {
      const unsigned int lhs = i < a.size() ? a[i] : 0u;
      const unsigned int rhs = i < b.size() ? b[i] : 0u;
      out[i] = lhs | rhs;
    }
  return out;
}

vector<unsigned int> and_bits(const vector<unsigned int> &a,
                              const vector<unsigned int> &b)
{
  const size_t n = min(a.size(), b.size());
  vector<unsigned int> out(n, 0);
  for (size_t i = 0; i < n; ++i)
    out[i] = a[i] & b[i];
  return out;
}

TEST(BitArrayBasics, construction_size_and_defaults)
{
  BitArray empty;
  EXPECT_EQ(empty.size(), 0u);
  EXPECT_THROW((void) empty.read_bit(0), std::out_of_range);

  BitArray a(10);
  EXPECT_EQ(a.size(), 10u);
  for (size_t i = 0; i < a.size(); ++i)
    EXPECT_EQ(a.read_bit(i), 0);

  BitArray ones(10, 1);
  EXPECT_EQ(ones.size(), 10u);
  EXPECT_EQ(ones.count_ones(), 10);
  EXPECT_EQ(ones.count_zeros(), 0);
  EXPECT_EQ(ones.get_bit_str(), string(10, '1'));
}

TEST(ByteBasics, read_write_and_int_roundtrip)
{
  static_assert(sizeof(Byte) == 1);

  Byte b;
  EXPECT_EQ(b.get_int(), 0);
  EXPECT_EQ(b.count_ones(), 0);
  EXPECT_EQ(b.count_zeros(), 8);

  b.write_bit(0, 1);
  b.write_bit(2, 1);
  EXPECT_EQ(b.get_int(), 0b00000101);
  EXPECT_EQ(b.read_bit(0), 1u);
  EXPECT_EQ(b.read_bit(1), 0u);
  EXPECT_EQ(b.read_bit(2), 1u);

  b.set_int(0xA5); // 1010'0101
  EXPECT_EQ(b.get_int(), 0xA5);
  EXPECT_EQ(b.read_bit(0), 1u);
  EXPECT_EQ(b.read_bit(2), 1u);
  EXPECT_EQ(b.read_bit(5), 1u);
  EXPECT_EQ(b.read_bit(7), 1u);
  EXPECT_EQ(b.count_ones(), 4);
  EXPECT_EQ(b.count_zeros(), 4);
}

TEST(BitArrayProxy, writes_extend_size_and_copy_from_sparse_proxy)
{
  BitArray a;
  a[0] = 1;
  EXPECT_EQ(a.size(), 1u);
  EXPECT_EQ(a.read_bit(0), 1);

  a[10] = 1;
  EXPECT_EQ(a.size(), 11u);
  EXPECT_EQ(a.read_bit(0), 1);
  EXPECT_EQ(a.read_bit(9), 0);
  EXPECT_EQ(a.read_bit(10), 1);

  BitArray sparse(40'000); // sized, but blocks not allocated
  BitArray b;
  EXPECT_NO_THROW(b[0] = sparse[0]);
  EXPECT_EQ(b.size(), 1u);
  EXPECT_EQ(b.read_bit(0), 0);

  const BitArray c(1);
  EXPECT_THROW((void) c[1], std::out_of_range);
}

// a[i] = value writes the bit i and no other, whatever the others are, takes
// the value from a number or from another bit, and past the end grows the
// array with zeros
TEST(BitArrayProxy, a_write_changes_its_bit_and_no_other)
{
  for (const size_t size : {1, 7, 8, 9, 17})
    for (const unsigned others : {0u, 1u})
      for (const size_t value : {0, 1})
        for (const bool from_a_bit : {false, true})
          for (size_t i = 0; i < size + 9; ++i)
            {
              BitArray a(size);
              for (size_t j = 0; j < size; ++j)
                a.write_bit(j, others);
              BitArray source(1);
              source.write_bit(0, static_cast<unsigned>(value));

              if (from_a_bit)
                a[i] = source[0];
              else
                a[i] = value;

              ASSERT_EQ(a.size(), max(size, i + 1));
              for (size_t j = 0; j < a.size(); ++j)
                ASSERT_EQ(static_cast<size_t>(a.read_bit(j)), j == i ? value : j < size ? others : 0)
                  << "bit " << j << " after a[" << i << "] = " << value << " on " << size << " bits of "
                  << others << (from_a_bit ? ", from a bit" : "");
            }
}

TEST(BitArraySizing, set_size_computes_byte_count_correctly)
{
  BitArray a;

  a.set_size(1);
  {
    const auto saved = save_and_parse(a);
    EXPECT_EQ(saved.num_bytes, 1u);
    EXPECT_EQ(saved.num_bits, 1u);
  }

  a.set_size(16);
  {
    const auto saved = save_and_parse(a);
    EXPECT_EQ(saved.num_bytes, 2u);
    EXPECT_EQ(saved.num_bits, 16u);
  }

  a.set_size(17);
  {
    const auto saved = save_and_parse(a);
    EXPECT_EQ(saved.num_bytes, 3u);
    EXPECT_EQ(saved.num_bits, 17u);
  }
}

// set_size() computed its bytes as (size + 7) / 8, which wraps for the last
// seven sizes of size_t: the array freed its bytes and took the size, so
// that an array that held 101 read 000. A size whose bytes do not fit in a
// DynArray is refused now, before anything is allocated, and the array
// keeps its bits
TEST(BitArraySizing, set_size_refuses_a_size_that_it_cannot_hold)
{
  constexpr size_t max = numeric_limits<size_t>::max();
  const size_t max_bytes = DynArray<Byte>::Max_Dim_Allowed;
  for (const size_t sz : {max, max - 1, max - 6, max - 7, max - 8, size_t(1) << 62,
                          size_t(1) << 61, max_bytes * 8 + 1, max_bytes * 8 + 8})
    {
      SCOPED_TRACE(sz);
      BitArray a;
      a.set_bit_str("101");
      EXPECT_THROW(a.set_size(sz), length_error);
      EXPECT_THROW(a.reserve(sz), length_error);
      ASSERT_EQ(a.size(), 3u); // before the bits of an array that took the size
      EXPECT_EQ(a.get_bit_str(), "101");

      a.set_size(10); // and it goes on
      EXPECT_EQ(a.size(), 10u);
      EXPECT_EQ(a.get_bit_str(), "1010000000");
    }
}

// set_size() keeps the bytes of its size and no more: after shrinking to a
// multiple of 8 bits, the bits that come back when the array grows again
// are 0, not those that the byte after them held
TEST(BitArraySizing, bits_that_come_back_after_shrinking_are_zero)
{
  for (const size_t down : {0u, 1u, 7u, 8u, 9u, 15u})
    {
      SCOPED_TRACE(down);
      BitArray a;
      a.set_bit_str("1111111111111111");
      a.set_size(down);
      a.set_size(16);
      EXPECT_EQ(a.get_bit_str(), string(down, '1') + string(16 - down, '0'));
    }
}

TEST(BitArrayAccess, reserve_enables_fast_read_write)
{
  BitArray a;
  a.reserve(9);
  EXPECT_EQ(a.size(), 9u);

  a.write(8, 1);
  EXPECT_EQ(a.read(8), 1);
  EXPECT_EQ(a.read_bit(8), 1);
}

TEST(BitArrayAccess, reading_unallocated_bytes_returns_zero)
{
  BitArray a;
  a.write_bit(40'000, 1);
  EXPECT_EQ(a.size(), 40'001u);
  EXPECT_EQ(a.read_bit(0), 0);
  EXPECT_EQ(a.read_bit(1), 0);
  EXPECT_EQ(a.read_bit(39'999), 0);
  EXPECT_EQ(a.read_bit(40'000), 1);
}

TEST(BitArrayStackOps, push_pop_and_empty)
{
  BitArray a;
  EXPECT_THROW(a.pop(), std::underflow_error);

  a.push(1);
  a.push(0);
  a.push(1);
  EXPECT_EQ(a.size(), 3u);
  EXPECT_EQ(a.get_bit_str(), "101");

  a.pop();
  EXPECT_EQ(a.size(), 2u);
  EXPECT_EQ(a.get_bit_str(), "10");
  EXPECT_THROW((void) a.read_bit(2), std::out_of_range);

  a.empty();
  EXPECT_EQ(a.size(), 0u);
}

TEST(BitArrayPersistence, save_load_roundtrip)
{
  BitArray a;
  a.set_bit_str("10110011");
  a.write_bit(40'000, 1); // force sparse blocks

  ostringstream out;
  a.save(out);

  istringstream in(out.str());
  BitArray b;
  b.load(in);

  EXPECT_TRUE(a == b);
  EXPECT_EQ(b.size(), a.size());
  EXPECT_EQ(b.read_bit(40'000), 1);
}

// The coherence of the header summed num_bits + 7, which wraps: a header
// of 0 bytes and 2^64 - 1 bits passed, and the array claimed that many bits
// with no byte, so that save() walked 2^61 bytes
TEST(BitArrayPersistence, load_rejects_a_header_whose_bits_wrap)
{
  const size_t max = numeric_limits<size_t>::max();
  for (const size_t bits : {max, max - 6})
    {
      BitArray a;
      a.set_bit_str("101");
      istringstream in("0 " + to_string(bits) + "\n");
      EXPECT_THROW(a.load(in), std::runtime_error) << bits;
      ASSERT_EQ(a.size(), 3u) << bits; // else get_bit_str() does not end
      EXPECT_EQ(a.get_bit_str(), "101") << bits;
    }
}

// A header is checked before anything is reserved: the bytes it claims
// cannot be more than a DynArray holds. It made room for all of them, on
// the word of the header, before the first byte was read: 128 MB for a
// header of 2^44 bytes, 8 GB for one of 2^50
TEST(BitArrayPersistence, load_rejects_a_header_with_too_many_bytes)
{
  const unsigned long long bytes = DynArray<Byte>::Max_Dim_Allowed + 1;
  BitArray a;
  a.set_bit_str("101");
  istringstream in(to_string(bytes) + " " + to_string(8 * bytes) + "\n");
  try
    {
      a.load(in);
      ADD_FAILURE() << "load() accepted the header";
    }
  catch (const std::runtime_error & e)
    {
      EXPECT_NE(string(e.what()).find("too many bytes"), string::npos)
        << e.what();
    }
  EXPECT_EQ(a.get_bit_str(), "101");
}

// A byte that is not in [0, 255] is an error that says so, whatever number
// it is: the byte was read into a long, and on 64-bit Windows, where it has
// 32 bits, the read of a greater number failed
TEST(BitArrayPersistence, load_rejects_a_byte_out_of_range)
{
  for (const char *byte : {"-1", "256", "2147483648", "-2147483649",
                           "4294967296", "9223372036854775807"})
    {
      BitArray a;
      a.set_bit_str("101");
      istringstream in(string("1 8\n") + byte + "\n");
      try
        {
          a.load(in);
          ADD_FAILURE() << "load() accepted the byte " << byte;
        }
      catch (const std::runtime_error & e)
        {
          EXPECT_NE(string(e.what()).find("byte value out of range"), string::npos)
            << byte << ": " << e.what();
        }
      EXPECT_EQ(a.get_bit_str(), "101") << byte;
    }
}

// A header that claims more bytes than the input has fails when the input
// ends, and leaves the array as it was
TEST(BitArrayPersistence, load_of_a_truncated_payload_throws)
{
  BitArray a;
  a.set_bit_str("101");
  istringstream in("3 17\n1 2\n");
  EXPECT_THROW(a.load(in), std::runtime_error);
  EXPECT_EQ(a.get_bit_str(), "101");
}

TEST(BitArrayPersistence, load_from_array_of_chars_roundtrip)
{
  BitArray a;
  a.set_bit_str("10110011");

  const auto saved = save_and_parse(a);
  vector<unsigned char> bytes;
  bytes.reserve(saved.num_bytes);
  for (int value : saved.bytes)
    bytes.push_back(static_cast<unsigned char>(value));

  BitArray b;
  b.load_from_array_of_chars(bytes.data(), saved.num_bits);
  EXPECT_TRUE(a == b);
}

TEST(BitArrayShifts, fixed_and_dynamic_shifts)
{
  BitArray a;
  a.set_bit_str("10110011");

  BitArray left = a;
  left.left_shift(2);
  EXPECT_EQ(left.get_bit_str(), "11001100");

  BitArray right = a;
  right.right_shift(2);
  EXPECT_EQ(right.get_bit_str(), "00101100");

  BitArray dyn = a;
  dyn.dyn_left_shift(2);
  EXPECT_EQ(dyn.get_bit_str(), "1011001100");
  dyn.dyn_right_shift(2);
  EXPECT_EQ(dyn.get_bit_str(), a.get_bit_str());

  BitArray too_much = a;
  too_much.dyn_right_shift(1'000);
  EXPECT_EQ(too_much.size(), 1u);
  EXPECT_EQ(too_much.get_bit_str(), "0");
}

TEST(BitArrayShifts, circular_shifts)
{
  BitArray a;
  a.set_bit_str("10110011");

  BitArray left = a;
  left.circular_left_shift(10); // 10 % 8 == 2
  EXPECT_EQ(left.get_bit_str(), "11001110");

  BitArray right = a;
  right.circular_right_shift(10); // 10 % 8 == 2
  EXPECT_EQ(right.get_bit_str(), "11101100");

  BitArray empty;
  EXPECT_NO_THROW(empty.circular_left_shift(3));
  EXPECT_NO_THROW(empty.circular_right_shift(3));
}

TEST(BitArrayBitwiseOps, or_and_with_different_sizes)
{
  BitArray a;
  a.set_bit_str("10101");

  BitArray b;
  b.set_bit_str("00110011");

  BitArray c = a | b;
  EXPECT_EQ(c.get_bit_str(), "10111011");

  BitArray d = a & b;
  EXPECT_EQ(d.get_bit_str(), "00100");
}

TEST(BitArrayBitwiseOps, or_does_not_leak_rhs_unused_bits_after_shrink)
{
  BitArray rhs;
  rhs.set_size(16);
  for (size_t i = 9; i < 16; ++i)
    rhs.write_bit(i, 1);
  rhs.set_size(9); // last byte still exists, but bits 9..15 are out of range

  BitArray lhs;
  lhs.set_size(16);
  lhs |= rhs;

  for (size_t i = 9; i < 16; ++i)
    EXPECT_EQ(lhs.read_bit(i), 0);
}

TEST(BitArrayBitwiseOps, or_masks_rhs_unused_bits_from_load)
{
  // num_bits is not multiple of 8; extra bits in last byte must not leak.
  const unsigned char bytes[] = {0x00, 0xFF};
  BitArray rhs;
  rhs.load_from_array_of_chars(bytes, 9);

  BitArray lhs;
  lhs.set_size(16);
  lhs |= rhs;

  EXPECT_EQ(lhs.read_bit(8), 1);
  for (size_t i = 9; i < 16; ++i)
    EXPECT_EQ(lhs.read_bit(i), 0);
}

TEST(BitArraySizing, shrink_then_write_bit_growth_keeps_new_bits_zeroed)
{
  BitArray a;
  a.set_size(16);
  a.write_bit(8, 1);
  for (size_t i = 9; i < 16; ++i)
    a.write_bit(i, 1);

  a.set_size(9);
  EXPECT_EQ(a.read_bit(8), 1);

  // Extend without set_size(), so intermediate bits must already be cleared.
  a.write_bit(15, 0);
  EXPECT_EQ(a.size(), 16u);
  EXPECT_EQ(a.read_bit(8), 1);
  for (size_t i = 9; i < 15; ++i)
    EXPECT_EQ(a.read_bit(i), 0);
}

namespace
{
  // An array of `size` bits, made in each way that leaves its bytes in
  // another state: without memory (0), written with 0 (1), with 1 (2), with
  // a 1 for each three bits (3), with a 1 in the last one and no memory
  // before it (4), and cut from a longer one of 1 (5)
  constexpr int Ways = 6;

  BitArray bits_made(const size_t size, const int way)
  {
    if (way == 5)
      {
        BitArray longer(size + 20, 1);
        longer.set_size(size);
        return longer;
      }
    BitArray a(size);
    if (way == 4 and size > 0)
      a.write_bit(size - 1, 1);
    for (size_t i = 0; i < size and way >= 1 and way <= 3; ++i)
      a.write_bit(i, way == 1 ? 0 : way == 2 ? 1 : i % 3 == 0);
    return a;
  }

  // a |= b has the bits of both, and b is as it was
  void expect_the_union(const size_t size_a, const int way_a, const size_t size_b, const int way_b)
  {
    BitArray a = bits_made(size_a, way_a);
    const BitArray was = bits_made(size_a, way_a), b = bits_made(size_b, way_b);
    EXPECT_EQ(&(a |= b), &a);

    ASSERT_EQ(a.size(), max(size_a, size_b));
    for (size_t i = 0; i < a.size(); ++i)
      ASSERT_EQ(a.read_bit(i), (i < size_a ? was.read_bit(i) : 0) | (i < size_b ? b.read_bit(i) : 0))
        << "bit " << i << " of " << size_a << " bits made in the way " << way_a << " with " << size_b
        << " made in the way " << way_b;
    ASSERT_TRUE(b == bits_made(size_b, way_b));
    ASSERT_TRUE(BitArray(a) == a) << "a copy of the union";
  }
}

// Both sides of a byte, with every pair of sizes; and of a block of the
// bytes, which are in blocks of 4096
TEST(BitArrayUnion, has_the_bits_of_both_and_the_size_of_the_longer_one)
{
  for (int way_a = 0; way_a < Ways; ++way_a)
    for (int way_b = 0; way_b < Ways; ++way_b)
      {
        for (const size_t size_a : {0, 1, 7, 8, 9, 16, 17})
          for (const size_t size_b : {0, 1, 7, 8, 9, 16, 17})
            expect_the_union(size_a, way_a, size_b, way_b);
        for (const size_t size_a : {1, 32767, 32768, 32769, 70000})
          for (const size_t size_b : {1, 32767, 32768, 32769, 70000})
            if (size_a + size_b > 40000)
              expect_the_union(size_a, way_a, size_b, way_b);
      }
}

TEST(BitArrayUnion, with_itself_is_itself)
{
  for (int way = 0; way < Ways; ++way)
    for (const size_t size : {0, 1, 8, 9, 32769})
      {
        BitArray a = bits_made(size, way);
        a |= a;
        EXPECT_TRUE(a == bits_made(size, way)) << size << " bits made in the way " << way;
      }
}

TEST(BitArrayFunctional, iterator_and_traverse)
{
  BitArray a;
  a.set_bit_str("101");

  auto it = a.get_it();
  ASSERT_TRUE(it.has_curr());
  EXPECT_EQ(it.get_curr(), 1u);
  it.next();
  EXPECT_EQ(it.get_curr(), 0u);
  it.next();
  EXPECT_EQ(it.get_curr(), 1u);
  it.next();
  EXPECT_FALSE(it.has_curr());
  EXPECT_EQ(it.get_curr_ne(), 0u);

  struct StopOnOne
  {
    int visited = 0;
    bool operator()(int bit)
    {
      ++visited;
      return bit == 0;
    }
  };

  BitArray b;
  b.set_bit_str("000100");
  StopOnOne op;
  const bool completed = b.traverse(op);
  EXPECT_FALSE(completed);
  EXPECT_EQ(op.visited, 4);
}

TEST(BitArrayIterator, unbound_iterator_corner_cases)
{
  BitArray::Iterator it;
  EXPECT_FALSE(it.has_curr());
  EXPECT_EQ(it.get_curr_ne(), 0u);
  EXPECT_THROW((void) it.get_curr(), std::overflow_error);
  EXPECT_NO_THROW(it.end()); // should be a no-op and not crash
  EXPECT_THROW(it.next(), std::overflow_error);
  EXPECT_THROW(it.prev(), std::underflow_error);
}

TEST(BitArrayIterator, empty_array_iterator_corner_cases)
{
  BitArray empty;
  auto it = empty.get_it();
  EXPECT_FALSE(it.has_curr());
  EXPECT_EQ(it.get_curr_ne(), 0u);
  EXPECT_THROW((void) it.get_curr(), std::overflow_error);
  EXPECT_THROW(it.next(), std::overflow_error);

  it.reset_last();
  EXPECT_FALSE(it.has_curr());
  EXPECT_THROW(it.prev(), std::underflow_error);
  EXPECT_NO_THROW(it.end());
}

TEST(BitArrayNumbers, set_num_bit_strings_and_numeric_roundtrip)
{
  BitArray a;

  a.set_num<std::uint8_t>(0);
  EXPECT_EQ(a.size(), 8u);
  EXPECT_EQ(a.get_bit_str(), expected_set_num_bits<std::uint8_t>(0));
  EXPECT_EQ(a.get_unum(), 0ul);
  EXPECT_EQ(a.get_num(), 0l);

  a.set_num<std::uint8_t>(0xA5);
  EXPECT_EQ(a.get_bit_str(), expected_set_num_bits<std::uint8_t>(0xA5));
  EXPECT_EQ(a.get_unum(), 0xA5ul);
  EXPECT_EQ(a.get_num(), 0xA5l);

  a.set_num<std::int8_t>(-1);
  EXPECT_EQ(a.get_bit_str(), expected_set_num_bits<std::int8_t>(-1));
  EXPECT_EQ(a.get_unum(), 255ul);
  EXPECT_EQ(a.get_num(), 255l);

  a.set_num<std::int8_t>(-2);
  EXPECT_EQ(a.get_bit_str(), expected_set_num_bits<std::int8_t>(-2));
  EXPECT_EQ(a.get_unum(), 254ul);
  EXPECT_EQ(a.get_num(), 254l);

  a.set_num<std::int16_t>(-2);
  EXPECT_EQ(a.size(), 16u);
  EXPECT_EQ(a.get_bit_str(), expected_set_num_bits<std::int16_t>(-2));
  EXPECT_EQ(a.get_unum(), 65534ul);
  EXPECT_EQ(a.get_num(), 65534l);

  a.set_num<long>(-1);
  EXPECT_EQ(a.size(), sizeof(long) * 8);
  EXPECT_EQ(a.get_bit_str(), expected_set_num_bits<long>(-1));
  EXPECT_EQ(a.get_unum(), std::numeric_limits<unsigned long>::max());
}

TEST(BitArrayNumbers, get_unum_ignores_bits_beyond_unsigned_long_width)
{
  constexpr size_t ul_bits = sizeof(unsigned long) * 8;
  constexpr size_t extra = 5;

  BitArray a(ul_bits + extra);
  a.write_bit(0, 1);                    // outside get_unum() window
  a.write_bit(a.size() - 1, 1);         // LSB within get_unum() window
  EXPECT_EQ(a.get_unum(), 1ul);
}

TEST(BitArrayRandomized, matches_reference_or_and_counts)
{
  mt19937 rng(12345);

  for (int iter = 0; iter < 50; ++iter)
    {
      const size_t n1 = rng() % 200;
      const size_t n2 = rng() % 200;

      const auto bits1 = random_bits(rng, n1);
      const auto bits2 = random_bits(rng, n2);

      const BitArray a = from_bits(bits1);
      const BitArray b = from_bits(bits2);

      const auto expected_or = or_bits(bits1, bits2);
      const auto expected_and = and_bits(bits1, bits2);

      const BitArray got_or = a | b;
      const BitArray got_and = a & b;

      EXPECT_EQ(got_or.get_bit_str(), bits_to_string(expected_or));
      EXPECT_EQ(got_and.get_bit_str(), bits_to_string(expected_and));

      const int ones = got_or.count_ones();
      int expected_ones = 0;
      for (auto bit : expected_or)
        expected_ones += static_cast<int>(bit);
      EXPECT_EQ(ones, expected_ones);
      EXPECT_EQ(got_or.count_zeros(), static_cast<int>(got_or.size()) - ones);
    }
}

TEST(BitArrayCopyMove, copy_constructor_and_assignment)
{
  BitArray a;
  a.set_bit_str("10110011");

  // Copy constructor
  BitArray b(a);
  EXPECT_EQ(b.get_bit_str(), a.get_bit_str());
  EXPECT_TRUE(b == a);

  // Modify b, a should not change
  b.write_bit(0, 0);
  EXPECT_NE(b.get_bit_str(), a.get_bit_str());
  EXPECT_EQ(a.read_bit(0), 1);

  // Copy assignment
  BitArray c;
  c = a;
  EXPECT_EQ(c.get_bit_str(), a.get_bit_str());
  EXPECT_TRUE(c == a);

  // Self assignment
  c = c;
  EXPECT_EQ(c.get_bit_str(), a.get_bit_str());
}

TEST(BitArrayCopyMove, move_constructor_and_assignment)
{
  BitArray a;
  a.set_bit_str("10110011");
  const string original = a.get_bit_str();

  // Move constructor
  BitArray b(std::move(a));
  EXPECT_EQ(b.get_bit_str(), original);
  EXPECT_EQ(a.size(), 0u); // a should be empty after move

  // Move assignment
  BitArray c;
  c.set_bit_str("111");
  c = std::move(b);
  EXPECT_EQ(c.get_bit_str(), original);
  EXPECT_EQ(b.size(), 0u); // b should be empty after move
}

// The move constructor built an empty array first, whose directory is an
// allocation, inside a constructor that is noexcept: without memory for it,
// the program ended. It takes the bytes of its source, which is left
// without them and takes bits again.
TEST(BitArrayCopyMove, move_constructor_leaves_a_source_that_takes_bits_again)
{
  static_assert(std::is_nothrow_move_constructible_v<BitArray>);

  for (const size_t n : {0u, 1u, 8u, 9u, 100u, 40000u})
    {
      BitArray a;
      for (size_t i = 0; i < n; ++i)
        a.push(i % 3 == 0);
      const string original = a.get_bit_str();

#ifdef BITARRAY_TEST_READS_ALLOCATED_BYTES
      const size_t allocated = __sanitizer_get_current_allocated_bytes();
#endif
      BitArray b(std::move(a));
#ifdef BITARRAY_TEST_READS_ALLOCATED_BYTES
      EXPECT_EQ(__sanitizer_get_current_allocated_bytes(), allocated) << "the move allocated";
#endif
      EXPECT_EQ(b.size(), n);
      EXPECT_EQ(b.get_bit_str(), original);
      EXPECT_EQ(a.size(), 0u);
      EXPECT_EQ(a.get_bit_str(), "");
      EXPECT_THROW(a.read_bit(0), std::out_of_range);

      // the source is an empty array, which grows, is copied and is moved
      a.push(1);
      a.push(0);
      a.push(1);
      EXPECT_EQ(a.get_bit_str(), "101");
      const BitArray c(a);
      EXPECT_EQ(c.get_bit_str(), "101");
      a.pop();
      EXPECT_EQ(a.get_bit_str(), "10");
      a.reserve(64); // which sets its size
      EXPECT_EQ(a.size(), 64u);
      EXPECT_EQ(a.read_bit(0), 1);
      EXPECT_EQ(a.read_bit(63), 0);
      EXPECT_EQ(b.get_bit_str(), original); // and what it gave is untouched

      BitArray d(std::move(b));
      BitArray e(std::move(b)); // from a source already moved from
      EXPECT_EQ(d.get_bit_str(), original);
      EXPECT_EQ(e.size(), 0u);
    }
}

TEST(BitArrayCopyMove, swap)
{
  BitArray a;
  a.set_bit_str("10110011");

  BitArray b;
  b.set_bit_str("0101");

  const string a_str = a.get_bit_str();
  const string b_str = b.get_bit_str();

  a.swap(b);

  EXPECT_EQ(a.get_bit_str(), b_str);
  EXPECT_EQ(b.get_bit_str(), a_str);
}

TEST(BitArrayFunctions, bits_list)
{
  BitArray a;
  a.set_bit_str("10110");

  auto list = a.bits_list();
  EXPECT_EQ(list.size(), 5u);

  auto it = list.get_it();
  EXPECT_EQ(it.get_curr(), 1); it.next();
  EXPECT_EQ(it.get_curr(), 0); it.next();
  EXPECT_EQ(it.get_curr(), 1); it.next();
  EXPECT_EQ(it.get_curr(), 1); it.next();
  EXPECT_EQ(it.get_curr(), 0);
}

TEST(BitArrayFunctions, fast_read_write)
{
  BitArray a;
  a.reserve(16);

  // fast_write doesn't expand, so we need to reserve first
  a.fast_write(0, 1);
  a.fast_write(7, 1);
  a.fast_write(15, 1);

  EXPECT_EQ(a.fast_read(0), 1);
  EXPECT_EQ(a.fast_read(1), 0);
  EXPECT_EQ(a.fast_read(7), 1);
  EXPECT_EQ(a.fast_read(15), 1);
}

// The fast access asserts an index below size() in debug builds: a bit
// written past size(), in a byte that exists, would come back when the size
// grows
#ifndef NDEBUG
TEST(BitArrayFunctions, FastAccessAssertsAnIndexBelowTheSizeInDebugBuilds)
{
  BitArray a;
  a.reserve(16);
  a.set_size(8);
  EXPECT_DEATH(a.fast_write(8, 1), "i < current_size");
  EXPECT_DEATH((void) a.fast_read(8), "i < current_size");
  a.set_size(16);
  EXPECT_EQ(a.read(8), 0);
}
#endif

TEST(BitArrayFunctions, save_in_array_of_chars)
{
  BitArray a;
  a.set_bit_str("10110011");

  ostringstream out;
  a.save_in_array_of_chars("test_arr", out);
  const string output = out.str();

  EXPECT_NE(output.find("test_arr"), string::npos);
  EXPECT_NE(output.find("8 bits"), string::npos);
  EXPECT_NE(output.find("const unsigned char"), string::npos);
}

TEST(BitArrayFunctions, equality_operator)
{
  BitArray a;
  a.set_bit_str("10110011");

  BitArray b;
  b.set_bit_str("10110011");

  BitArray c;
  c.set_bit_str("10110010");

  BitArray d;
  d.set_bit_str("1011001");

  EXPECT_TRUE(a == b);
  EXPECT_FALSE(a == c);  // Different last bit
  EXPECT_FALSE(a == d);  // Different size
}

TEST(BitArrayIterator, prev_and_bidirectional)
{
  BitArray a;
  a.set_bit_str("101");

  auto it = a.get_it();
  it.reset_last();
  EXPECT_TRUE(it.has_curr());
  EXPECT_EQ(it.get_curr(), 1u);  // Last bit

  it.prev();
  EXPECT_EQ(it.get_curr(), 0u);  // Middle bit

  it.prev();
  EXPECT_EQ(it.get_curr(), 1u);  // First bit

  // At position 0, prev moves to -1 (before first, like rend())
  it.prev();
  EXPECT_EQ(it.get_pos(), -1);
  EXPECT_FALSE(it.has_curr());

  // Now at position -1, prev should throw
  EXPECT_THROW(it.prev(), std::underflow_error);
}

TEST(BitArrayIterator, end_and_get_pos)
{
  BitArray a;
  a.set_bit_str("101");

  auto it = a.get_it();
  EXPECT_EQ(it.get_pos(), 0);

  it.next();
  EXPECT_EQ(it.get_pos(), 1);

  it.end();
  EXPECT_EQ(it.get_pos(), 3);
  EXPECT_FALSE(it.has_curr());

  it.reset();
  EXPECT_EQ(it.get_pos(), 0);
  EXPECT_TRUE(it.has_curr());
}

} // namespace

// ---------------------------------------------------------------------------
// reserve() and set_size() allocate every byte of the array, so that
// fast_read(), fast_write(), read() and write() may follow them
// ---------------------------------------------------------------------------

namespace {

// Sizes in bits around the limits of a byte and of the blocks of DynArray
constexpr size_t Reserve_Sizes[] = {0, 1, 7, 8, 9, 63, 64, 65, 2047, 2048,
                                    2049, 8191, 8192, 8193, 32768, 32769,
                                    100000};

constexpr unsigned pattern(const size_t i) noexcept { return i % 3 == 0; }

// Every bit below size() is reached without checks: the first `kept` ones
// hold pattern(), or 0, and the others are 0
template <class Value>
void check_fast_access(BitArray & b, const size_t kept, Value && value)
{
  for (size_t i = 0; i < b.size(); ++i)
    {
      const int expected = i < kept ? static_cast<int>(value(i)) : 0;
      ASSERT_EQ(b.fast_read(i), expected) << "bit " << i;
      ASSERT_EQ(b.read(i), expected) << "bit " << i;
    }

  for (size_t i = 0; i < b.size(); ++i)
    b.fast_write(i, 1);
  for (size_t i = 0; i < b.size(); ++i)
    {
      ASSERT_EQ(b.read_bit(i), 1) << "bit " << i;
      b.write(i, 0);
    }
  for (size_t i = 0; i < b.size(); ++i)
    ASSERT_EQ(b.fast_read(i), 0) << "bit " << i;
}

TEST(BitArrayReserve, FastAccessAfterReserveOnAFreshArray)
{
  for (const size_t n : Reserve_Sizes)
    for (const size_t r : Reserve_Sizes)
      {
        SCOPED_TRACE(::testing::Message() << "n = " << n << ", r = " << r);
        BitArray b(n);
        b.reserve(r);
        ASSERT_EQ(b.size(), r);
        check_fast_access(b, 0, pattern);
        if (::testing::Test::HasFatalFailure())
          return;
      }
}

TEST(BitArrayReserve, ReserveKeepsTheBitsOfAWrittenArray)
{
  for (const size_t n : Reserve_Sizes)
    for (const size_t r : Reserve_Sizes)
      {
        SCOPED_TRACE(::testing::Message() << "n = " << n << ", r = " << r);
        BitArray b;
        for (size_t i = 0; i < n; ++i)
          b.push(pattern(i));
        b.reserve(r);
        ASSERT_EQ(b.size(), r);
        check_fast_access(b, std::min(n, r), pattern);
        if (::testing::Test::HasFatalFailure())
          return;
      }
}

// The bits that leave the array do not come back when it grows again
TEST(BitArrayReserve, BitsLeftOutByASmallerSizeDoNotComeBack)
{
  for (const size_t n : Reserve_Sizes)
    for (const size_t r : Reserve_Sizes)
      {
        if (r >= n)
          continue;
        SCOPED_TRACE(::testing::Message() << "n = " << n << ", r = " << r);
        BitArray b(n, 1);
        b.reserve(r);
        b.reserve(n);
        ASSERT_EQ(b.size(), n);
        check_fast_access(b, r, [] (size_t) { return 1u; });
        if (::testing::Test::HasFatalFailure())
          return;
      }
}

// Only the last bit is written, so the blocks before it do not exist
TEST(BitArrayReserve, FillsTheHolesOfASparseArray)
{
  for (const size_t n : Reserve_Sizes)
    {
      if (n == 0)
        continue;
      SCOPED_TRACE(::testing::Message() << "n = " << n);
      BitArray b(n);
      b.write_bit(n - 1, 1);
      b.reserve(n);
      check_fast_access(b, n, [n] (size_t i) { return i == n - 1; });
      if (::testing::Test::HasFatalFailure())
        return;
    }
}

TEST(BitArrayReserve, FastAccessAfterReserveWhateverTheHistory)
{
  constexpr size_t n = 100000;
  const auto zero = [] (size_t) { return 0u; };
  const auto check = [&] (BitArray & b, const char * history)
  {
    SCOPED_TRACE(history);
    b.set_size(n);
    ASSERT_EQ(b.size(), n);
    check_fast_access(b, 0, zero);
  };

  BitArray fresh(n);
  BitArray copied(fresh);
  check(copied, "copy of a fresh array");

  BitArray assigned;
  assigned = fresh;
  check(assigned, "assigned from a fresh array");

  BitArray source(n);
  BitArray moved(std::move(source));
  check(moved, "moved to");
  check(source, "moved from");

  BitArray emptied(n, 1);
  emptied.empty();
  check(emptied, "emptied");

  std::stringstream stream;
  BitArray().save(stream);
  BitArray loaded(n);
  loaded.load(stream);
  check(loaded, "loaded from an empty array");
}

} // namespace
