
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
 * @file hash_key_length_test.cc
 * @brief Tests of the hash functions of hash-fct.H that take the bytes of a
 * key and how many they are, over what that length may be.
 *
 * A key may have 2^31 bytes or more, and 2^32 or more. The three MurmurHash3
 * functions took the length in an `int`: `murmur3hash()` of a key of 2 GB
 * read 2 GB before the key, and of a key of 4 GB and some bytes it gave the
 * hash of those bytes alone.
 *
 * - The type of each function: its length is a `size_t`. With another type
 *   this file does not compile.
 * - The three MurmurHash3 functions against the verification values of
 *   SMHasher, which hash every length from 0 to 255, and against three
 *   references written here, whose length is a `size_t` and which give the
 *   values of SMHasher too: over every length up to 300, over a key of 2 GB
 *   and over a key that has more blocks than an `int` counts (8 GB for the
 *   function of 32 bits, 32 GB for the other two).
 * - Every function over keys of 0 to 130 bytes that begin or end where a
 *   page without access does: none reads a byte outside the key.
 * - The other functions that read the key by blocks, over a key of more
 *   than 4 GB: the bytes past 2^32 change the hash.
 * - Every function gives the hashes that it gives on Linux, on a platform
 *   whose `size_t` has 64 bits and where the first byte of a number is the
 *   least significant one: `jsw_hash()` gave other ones on Windows, where a
 *   `long` has 32 bits.
 *
 * The keys of gigabytes are pages that are reserved and never written,
 * which cost no memory in Linux. Their tests read them once or twice: they
 * run only in Linux and in a build that optimizes and has no sanitizer.
 * The functions that read the key a byte at a time are not run over such a
 * key, which would take them about a minute: the index of their loop, which
 * is one line, is a `size_t`.
 */

#include <gtest/gtest.h>
#include <hash-fct.H>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <ostream>
#include <string>

#if defined(__linux__)
#  include <sys/mman.h>
#  include <unistd.h>
#  define HASH_TEST_GUARD_PAGES 1
#endif

// Before GCC 14, which answers __has_feature, GCC gives no sign of
// UndefinedBehaviorSanitizer alone: the build defines HASH_TEST_SANITIZED
// when its flags ask for a sanitizer
#if defined(HASH_TEST_SANITIZED)
#elif defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#  define HASH_TEST_SANITIZED 1
#elif defined(__has_feature)
#  if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) \
      || __has_feature(memory_sanitizer) \
      || __has_feature(undefined_behavior_sanitizer)
#    define HASH_TEST_SANITIZED 1
#  endif
#endif

// The keys of gigabytes need the pages of zeros of Linux, a size_t of 64
// bits and the speed of a build that optimizes
#if defined(HASH_TEST_GUARD_PAGES) && defined(NDEBUG) \
    && !defined(HASH_TEST_SANITIZED) && SIZE_MAX > 0xffffffffu
#  define HASH_TEST_LARGE_KEYS 1
#endif

using namespace Aleph;

namespace
{
  using Byte = unsigned char;

  // ---------------------------------------------------------------------
  // The functions, each behind the same type
  // ---------------------------------------------------------------------

  // The types of the functions of hash-fct.H that take the bytes of a key
  // and how many they are. A function goes through one of these types to be
  // called here: if its length is not a size_t, this file does not compile
  using Plain_Fct = size_t (*)(const void *, size_t) noexcept;
  using Seed32_Fct = size_t (*)(const void *, size_t, std::uint32_t) noexcept;
  using Seed64_Fct = size_t (*)(const void *, size_t, std::uint64_t) noexcept;
  using Two_Keys_Fct =
    size_t (*)(const void *, size_t, std::uint64_t, std::uint64_t) noexcept;
  using Murmur_Fct = void (*)(const void *, size_t, std::uint32_t, void *);

  constexpr std::uint32_t Seed32 = 0x9747b28cu;
  constexpr std::uint64_t Seed64 = 0x9e3779b97f4a7c15ull;

  template <Plain_Fct f>
  std::uint64_t plain(const void *key, size_t len)
  {
    return f(key, len);
  }

  template <Seed32_Fct f>
  std::uint64_t seeded32(const void *key, size_t len)
  {
    return f(key, len, Seed32);
  }

  template <Seed64_Fct f>
  std::uint64_t seeded64(const void *key, size_t len)
  {
    return f(key, len, Seed64);
  }

  template <Two_Keys_Fct f>
  std::uint64_t two_keys(const void *key, size_t len)
  {
    return f(key, len, Seed64, ~Seed64);
  }

  // The 16 bytes that a MurmurHash3 function writes (4 of them, the one of
  // 32 bits), folded into 64 bits
  template <Murmur_Fct f>
  std::uint64_t murmur(const void *key, size_t len)
  {
    Byte out[16] = {};
    f(key, len, Seed32, out);
    std::uint64_t low = 0, high = 0;
    std::memcpy(&low, out, 8);
    std::memcpy(&high, out + 8, 8);
    return low ^ (high * 0x9e3779b97f4a7c15ull);
  }

  struct Hash_Case
  {
    const char *name;
    std::uint64_t (*hash)(const void *, size_t);
    std::uint64_t on_linux; // its hashes of 131 keys, together: see the test
  };

  // For the messages of gtest, which otherwise prints the bytes of the
  // object
  std::ostream &operator<<(std::ostream &out, const Hash_Case &c)
  {
    return out << c.name;
  }

  // Every function of hash-fct.H that takes the bytes of a key and how many
  // they are, in three lists. These read the key a byte at a time
  const Hash_Case by_bytes[] = {
    {"add_hash", plain<add_hash>, 0x8b178c16dff06610ull},
    {"xor_hash", plain<xor_hash>, 0x152d939723ecc7b0ull},
    {"rot_hash", plain<rot_hash>, 0xbc5c4428aae07e54ull},
    {"djb_hash", plain<djb_hash>, 0xf52845a9bb40b5b0ull},
    {"sax_hash", plain<sax_hash>, 0xc1803d8c6da76ebdull},
    {"fnv_hash", plain<fnv_hash>, 0x472cf157a70bf717ull},
    {"oat_hash", plain<oat_hash>, 0x396e12154b0d8b1bull},
    {"jsw_hash", plain<jsw_hash>, 0x142c6aa58cbc1197ull},
    {"elf_hash", plain<elf_hash>, 0x21a79e1b8e5996a5ull},
  };

  // These read it by blocks, and what is left after the blocks apart
  const Hash_Case by_blocks[] = {
    {"jen_hash", seeded32<jen_hash>, 0x50d4b39b46550d9cull},
    {"SuperFastHash", seeded32<SuperFastHash>, 0xc9cf9892c3d78433ull},
    {"xxhash64_hash", seeded64<xxhash64_hash>, 0xfb7e410ad5dff37dull},
    {"wyhash_hash", seeded64<wyhash_hash>, 0xa8e558345c2f6c8bull},
    {"siphash24_hash", two_keys<siphash24_hash>, 0x3aa210a7eea72cccull},
  };

  // And these too, which have their own tests against a reference
  const Hash_Case murmur3[] = {
    {"MurmurHash3_x86_32", murmur<MurmurHash3_x86_32>, 0x2499e183bac8a97dull},
    {"MurmurHash3_x86_128", murmur<MurmurHash3_x86_128>, 0xefa0afd92d1fbc7full},
    {"MurmurHash3_x64_128", murmur<MurmurHash3_x64_128>, 0xc0aafc3f2c549d9full},
  };

  // ---------------------------------------------------------------------
  // MurmurHash3 written again, with the length in a size_t
  // ---------------------------------------------------------------------

  std::uint32_t rotl32(std::uint32_t x, int r) { return (x << r) | (x >> (32 - r)); }

  std::uint64_t rotl64(std::uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }

  std::uint32_t fmix32(std::uint32_t h)
  {
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    return h ^ (h >> 16);
  }

  std::uint64_t fmix64(std::uint64_t k)
  {
    k ^= k >> 33;
    k *= 0xff51afd7ed558ccdull;
    k ^= k >> 33;
    k *= 0xc4ceb9fe1a85ec53ull;
    return k ^ (k >> 33);
  }

  // The number that the four bytes at p are, the least significant first
  std::uint32_t le32(const Byte *p)
  {
    return std::uint32_t{p[0]} | std::uint32_t{p[1]} << 8
           | std::uint32_t{p[2]} << 16 | std::uint32_t{p[3]} << 24;
  }

  std::uint64_t le64(const Byte *p)
  {
    return le32(p) | std::uint64_t{le32(p + 4)} << 32;
  }

  // The number that the n bytes at p are, n < 8: what is left of a key
  // after its blocks
  std::uint64_t le_rest(const Byte *p, size_t n)
  {
    std::uint64_t x = 0;
    for (size_t i = 0; i < n; ++i)
      x |= std::uint64_t{p[i]} << (8 * i);
    return x;
  }

  void put_le(Byte *p, std::uint64_t x, size_t n)
  {
    for (size_t i = 0; i < n; ++i)
      p[i] = static_cast<Byte>(x >> (8 * i));
  }

  void reference_x86_32(const void *key, size_t len, std::uint32_t seed, void *out)
  {
    constexpr std::uint32_t c1 = 0xcc9e2d51u, c2 = 0x1b873593u;
    const Byte *data = static_cast<const Byte *>(key);
    std::uint32_t h = seed;
    auto mix = [&h](std::uint32_t k) { h ^= rotl32(k * c1, 15) * c2; };

    const size_t blocks = len / 4, rest = len % 4;
    for (size_t i = 0; i < blocks; ++i)
      {
        mix(le32(data + 4 * i));
        h = rotl32(h, 13) * 5 + 0xe6546b64u;
      }
    if (rest > 0)
      mix(static_cast<std::uint32_t>(le_rest(data + 4 * blocks, rest)));

    h ^= static_cast<std::uint32_t>(len);
    put_le(static_cast<Byte *>(out), fmix32(h), 4);
  }

  // Four lanes of 32 bits: the lane j takes the bytes 4 j to 4 j + 3 of
  // each block of 16
  void reference_x86_128(const void *key, size_t len, std::uint32_t seed, void *out)
  {
    static constexpr std::uint32_t c[4] = {0x239b961bu, 0xab0e9789u, 0x38b34ae5u, 0xa1e38b93u};
    static constexpr int k_turn[4] = {15, 16, 17, 18}, h_turn[4] = {19, 17, 15, 13};
    static constexpr std::uint32_t sum[4] = {0x561ccd1bu, 0x0bcaa747u, 0x96cd1c35u,
                                             0x32ac3b17u};
    const Byte *data = static_cast<const Byte *>(key);
    std::uint32_t h[4] = {seed, seed, seed, seed};
    auto mix = [&h](size_t j, std::uint32_t k)
    {
      h[j] ^= rotl32(k * c[j], k_turn[j]) * c[(j + 1) % 4];
    };
    auto lane = [&h, &mix](size_t j, const Byte *block)
    {
      mix(j, le32(block + 4 * j));
      h[j] = (rotl32(h[j], h_turn[j]) + h[(j + 1) % 4]) * 5 + sum[j];
    };

    const size_t blocks = len / 16, rest = len % 16;
    for (size_t i = 0; i < blocks; ++i)
      {
        lane(0, data + 16 * i);
        lane(1, data + 16 * i);
        lane(2, data + 16 * i);
        lane(3, data + 16 * i);
      }
    for (size_t j = 0; 4 * j < rest; ++j)
      {
        const size_t n = rest - 4 * j < 4 ? rest - 4 * j : 4;
        mix(j, static_cast<std::uint32_t>(le_rest(data + 16 * blocks + 4 * j, n)));
      }

    auto spread = [&h]
    {
      h[0] += h[1] + h[2] + h[3];
      for (size_t j = 1; j < 4; ++j)
        h[j] += h[0];
    };
    for (size_t j = 0; j < 4; ++j)
      h[j] ^= static_cast<std::uint32_t>(len);
    spread();
    for (size_t j = 0; j < 4; ++j)
      h[j] = fmix32(h[j]);
    spread();
    for (size_t j = 0; j < 4; ++j)
      put_le(static_cast<Byte *>(out) + 4 * j, h[j], 4);
  }

  // Two lanes of 64 bits: the lane j takes the bytes 8 j to 8 j + 7 of each
  // block of 16
  void reference_x64_128(const void *key, size_t len, std::uint32_t seed, void *out)
  {
    static constexpr std::uint64_t c[2] = {0x87c37b91114253d5ull, 0x4cf5ad432745937full};
    static constexpr int k_turn[2] = {31, 33}, h_turn[2] = {27, 31};
    static constexpr std::uint64_t sum[2] = {0x52dce729u, 0x38495ab5u};
    const Byte *data = static_cast<const Byte *>(key);
    std::uint64_t h[2] = {seed, seed};
    auto mix = [&h](size_t j, std::uint64_t k)
    {
      h[j] ^= rotl64(k * c[j], k_turn[j]) * c[1 - j];
    };
    auto lane = [&h, &mix](size_t j, const Byte *block)
    {
      mix(j, le64(block + 8 * j));
      h[j] = (rotl64(h[j], h_turn[j]) + h[1 - j]) * 5 + sum[j];
    };

    const size_t blocks = len / 16, rest = len % 16;
    for (size_t i = 0; i < blocks; ++i)
      {
        lane(0, data + 16 * i);
        lane(1, data + 16 * i);
      }
    for (size_t j = 0; 8 * j < rest; ++j)
      {
        const size_t n = rest - 8 * j < 8 ? rest - 8 * j : 8;
        mix(j, n == 8 ? le64(data + 16 * blocks + 8 * j)
                      : le_rest(data + 16 * blocks + 8 * j, n));
      }

    h[0] ^= len;
    h[1] ^= len;
    h[0] += h[1];
    h[1] += h[0];
    h[0] = fmix64(h[0]);
    h[1] = fmix64(h[1]);
    h[0] += h[1];
    h[1] += h[0];
    put_le(static_cast<Byte *>(out), h[0], 8);
    put_le(static_cast<Byte *>(out) + 8, h[1], 8);
  }

  // The verification value of SMHasher (VerificationTest() of its
  // KeysetTest.cpp): the hashes of the keys {}, {0}, {0, 1} ... {0 ... 254},
  // the key of i bytes with the seed 256 - i, are hashed together with the
  // seed 0; the value is the first four bytes of that hash
  std::uint32_t smhasher_verification(Murmur_Fct hash, size_t hash_bytes)
  {
    Byte key[256] = {}, hashes[256 * 16] = {}, last[16] = {};
    for (size_t i = 0; i < 256; ++i)
      {
        key[i] = static_cast<Byte>(i);
        hash(key, i, static_cast<std::uint32_t>(256 - i), hashes + i * hash_bytes);
      }
    hash(hashes, 256 * hash_bytes, 0, last);
    return le32(last);
  }

  struct Murmur_Case
  {
    const char *name;
    Murmur_Fct hash, reference;
    size_t hash_bytes, block_bytes;
    std::uint32_t verification;  // in main.cpp of SMHasher
  };

  std::ostream &operator<<(std::ostream &out, const Murmur_Case &c)
  {
    return out << c.name;
  }

  const Murmur_Case murmur3_with_reference[] = {
    {"MurmurHash3_x86_32", MurmurHash3_x86_32, reference_x86_32, 4, 4, 0xB0F57EE3u},
    {"MurmurHash3_x86_128", MurmurHash3_x86_128, reference_x86_128, 16, 16, 0xB3ECE62Au},
    {"MurmurHash3_x64_128", MurmurHash3_x64_128, reference_x64_128, 16, 16, 0x6384BA69u},
  };

  // The byte i of the key of a test: no byte is 0, and neighbours differ
  Byte pattern(size_t i) { return static_cast<Byte>(1 + (i * 131 + 7) % 255); }

#ifdef HASH_TEST_GUARD_PAGES
  // ---------------------------------------------------------------------
  // A key between two pages without access
  // ---------------------------------------------------------------------

  // The memory for a key of len bytes, with a page without access before it
  // and another one after it. at_end() is the key that ends where the last
  // page begins, and at_begin() the one that begins where the first page
  // ends: a read outside the key, on that side, ends the test with a
  // segmentation fault. The pages of the key are zeros that cost no memory
  // until they are written.
  class Guarded_Key
  {
    Byte *map = nullptr;
    size_t map_len = 0, page = 0, len = 0;

  public:

    explicit Guarded_Key(size_t n) : len(n)
    {
      page = static_cast<size_t>(sysconf(_SC_PAGESIZE));
      const size_t body = (len + page - 1) / page * page;
      map_len = body + 2 * page;
      void *p = mmap(nullptr, map_len, PROT_NONE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
      if (p == MAP_FAILED)
        return;
      map = static_cast<Byte *>(p);
      if (body == 0)
        return;
      // Without huge pages, a page that is only read is the page of zeros
      // of the system, whatever the system does with the huge ones
      (void) madvise(map + page, body, MADV_NOHUGEPAGE);
      if (mprotect(map + page, body, PROT_READ | PROT_WRITE) != 0)
        {
          munmap(map, map_len);
          map = nullptr;
        }
    }

    Guarded_Key(const Guarded_Key &) = delete;
    Guarded_Key &operator=(const Guarded_Key &) = delete;

    ~Guarded_Key()
    {
      if (map != nullptr)
        munmap(map, map_len);
    }

    bool reserved() const noexcept { return map != nullptr; }

    Byte *at_begin() const noexcept { return map + page; }

    Byte *at_end() const noexcept { return map + map_len - page - len; }
  };
#endif

  [[maybe_unused]] const char *const Large_Keys_Skipped =
    "the keys of gigabytes are read only in Linux, in a build that optimizes "
    "and has no sanitizer";

#ifdef HASH_TEST_LARGE_KEYS
  // Bytes that are not zero where a count or a place that is held in fewer
  // bits than those of a size_t goes wrong: at each end of the key, in the
  // middle, and around each power of two inside it
  void scatter(Byte *key, size_t len)
  {
    for (const size_t at : {size_t{0}, size_t{5}, len / 2 + 1, len - 17, len - 1})
      key[at] = pattern(at);
    for (size_t power = 16; power + 3 < len; power *= 2)
      for (const size_t at : {power - 1, power, power + 3})
        key[at] = pattern(at);
  }

  // The hash of a key of len bytes, which ends where a page without access
  // begins, is the one that the reference of this file gives
  void expect_the_hash_of_the_reference(const Murmur_Case &c, size_t len)
  {
    Guarded_Key memory(len);
    if (not memory.reserved())
      GTEST_SKIP() << "the system does not give " << len << " bytes of addresses";
    Byte *key = memory.at_end();
    scatter(key, len);

    Byte got[16] = {}, want[16] = {};
    c.hash(key, len, Seed32, got);
    c.reference(key, len, Seed32, want);
    EXPECT_EQ(std::memcmp(got, want, c.hash_bytes), 0) << "a key of " << len << " bytes";
  }
#endif

  class HashKeyLength : public ::testing::TestWithParam<Hash_Case>
  {
  protected:

    static void SetUpTestSuite() { init_jsw(42); }
  };

  class HashLargeKey : public ::testing::TestWithParam<Hash_Case> {};

  class Murmur3KeyLength : public ::testing::TestWithParam<Murmur_Case> {};

  const auto name_of_case = [](const auto &info) { return std::string(info.param.name); };
} // namespace

// ==================== MurmurHash3 against its values ====================

TEST_P(Murmur3KeyLength, GivesTheVerificationValueOfSMHasher)
{
  const Murmur_Case &c = GetParam();
  EXPECT_EQ(smhasher_verification(c.hash, c.hash_bytes), c.verification);
}

// What makes of the references of this file an oracle for the long keys
TEST_P(Murmur3KeyLength, TheReferenceOfThisFileGivesItToo)
{
  const Murmur_Case &c = GetParam();
  EXPECT_EQ(smhasher_verification(c.reference, c.hash_bytes), c.verification);
}

TEST_P(Murmur3KeyLength, GivesWhatTheReferenceGivesForEveryLengthUpTo300)
{
  const Murmur_Case &c = GetParam();
  Byte key[300];
  for (size_t i = 0; i < sizeof(key); ++i)
    key[i] = pattern(i);

  for (size_t len = 0; len <= sizeof(key); ++len)
    for (const std::uint32_t seed : {0u, 1u, 0x9747b28cu, 0xffffffffu})
      {
        Byte got[16] = {}, want[16] = {};
        c.hash(key, len, seed, got);
        c.reference(key, len, seed, want);
        ASSERT_EQ(std::memcmp(got, want, c.hash_bytes), 0)
          << "a key of " << len << " bytes with the seed " << seed;
      }
}

// The defect: with the length in an int, a key of 2^31 bytes or more had a
// negative length, and the function read what is before the key
TEST_P(Murmur3KeyLength, HashesAKeyOf2GB)
{
#ifndef HASH_TEST_LARGE_KEYS
  GTEST_SKIP() << Large_Keys_Skipped;
#else
  expect_the_hash_of_the_reference(GetParam(), (size_t{1} << 31) + 5);
#endif
}

// 2^31 blocks and one more, and five bytes: a length that 32 bits do not
// hold, and a count of blocks and an index of a block that an int does not
// hold either
TEST_P(Murmur3KeyLength, HashesAKeyWithMoreBlocksThanAnIntCounts)
{
#ifndef HASH_TEST_LARGE_KEYS
  GTEST_SKIP() << Large_Keys_Skipped;
#else
  const Murmur_Case &c = GetParam();
  expect_the_hash_of_the_reference(c, c.block_bytes * ((size_t{1} << 31) + 1) + 5);
#endif
}

INSTANTIATE_TEST_SUITE_P(HashFct, Murmur3KeyLength,
                         ::testing::ValuesIn(murmur3_with_reference), name_of_case);

// ==================== Every function: the bytes that it reads ====================

// Over a key that ends where a page without access begins, and over one
// that begins where such a page ends: a read outside the key ends the test.
// And the hash is that of the same bytes anywhere else, among other bytes.
TEST_P(HashKeyLength, ReadsNoByteOutsideAKeyOfUpTo130Bytes)
{
#ifndef HASH_TEST_GUARD_PAGES
  GTEST_SKIP() << "the pages without access are those of Linux";
#else
  const Hash_Case &c = GetParam();
  constexpr size_t Max_Len = 130, Margin = 64;

  for (size_t len = 0; len <= Max_Len; ++len)
    {
      Guarded_Key memory(len);
      ASSERT_TRUE(memory.reserved());

      // The same bytes in ordinary memory, among bytes that are others in
      // each of the two copies
      Byte first[Margin + Max_Len + Margin], second[Margin + Max_Len + Margin];
      std::memset(first, 0xa5, sizeof(first));
      std::memset(second, 0x5a, sizeof(second));
      for (size_t i = 0; i < len; ++i)
        first[Margin + i] = second[Margin + i] = pattern(i);
      const std::uint64_t want = c.hash(first + Margin, len);
      ASSERT_EQ(c.hash(second + Margin, len), want)
        << "a key of " << len << " bytes: the hash takes bytes that are not of the key";

      for (Byte *key : {memory.at_end(), memory.at_begin()})
        {
          for (size_t i = 0; i < len; ++i)
            key[i] = pattern(i);
          ASSERT_EQ(c.hash(key, len), want)
            << "a key of " << len << " bytes that "
            << (key == memory.at_begin() ? "begins" : "ends")
            << " at a page without access";
          if (len > 0)
            std::memset(key, 0, len);
        }
    }
#endif
}

// The hashes of the keys of 0 to 130 bytes, together in a number
TEST_P(HashKeyLength, GivesOnEveryPlatformTheHashesOfLinux)
{
  if (sizeof(size_t) != 8 or std::endian::native != std::endian::little)
    GTEST_SKIP() << "the hashes are those of a size_t of 64 bits where the "
                    "first byte of a number is the least significant one";

  const Hash_Case &c = GetParam();
  Byte key[130];
  for (size_t i = 0; i < sizeof(key); ++i)
    key[i] = pattern(i);

  std::uint64_t all = 0;
  for (size_t len = 0; len <= sizeof(key); ++len)
    all = (all ^ c.hash(key, len)) * 0x9e3779b97f4a7c15ull;
  EXPECT_EQ(all, c.on_linux) << std::hex << "0x" << all;
}

INSTANTIATE_TEST_SUITE_P(ByBytes, HashKeyLength, ::testing::ValuesIn(by_bytes), name_of_case);
INSTANTIATE_TEST_SUITE_P(ByBlocks, HashKeyLength, ::testing::ValuesIn(by_blocks), name_of_case);
INSTANTIATE_TEST_SUITE_P(Murmur3, HashKeyLength, ::testing::ValuesIn(murmur3), name_of_case);

// ==================== The other functions by blocks: past 4 GB ====================

// A function that holds the length, or the place of a byte, in 32 bits
// reads of this key its first 133 bytes, or the first 4 GB again; with them
// in 31 bits and a sign, what is before the key.
TEST_P(HashLargeKey, TheBytesPast4GBChangeTheHash)
{
#ifndef HASH_TEST_LARGE_KEYS
  GTEST_SKIP() << Large_Keys_Skipped;
#else
  const Hash_Case &c = GetParam();
  const size_t two32 = size_t{1} << 32, len = two32 + 133;

  Guarded_Key memory(len);
  if (not memory.reserved())
    GTEST_SKIP() << "the system does not give " << len << " bytes of addresses";
  Byte *key = memory.at_end();
  for (const size_t at : {size_t{0}, size_t{3}, len / 2, two32 - 1})
    key[at] = pattern(at);

  const std::uint64_t whole = c.hash(key, len);

  // In what is left of the key after its blocks
  key[len - 1] = 0x5a;
  EXPECT_NE(c.hash(key, len), whole) << "the last byte of the key";
  key[len - 1] = 0;

  // Inside a block
  key[two32 + 40] = 0x5a;
  EXPECT_NE(c.hash(key, len), whole) << "the byte 2^32 + 40 of the key";
#endif
}

INSTANTIATE_TEST_SUITE_P(ByBlocks, HashLargeKey, ::testing::ValuesIn(by_blocks), name_of_case);
