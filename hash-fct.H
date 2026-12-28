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

/** @file hash-fct.H
 *  @brief Standard hash functions for Aleph types.
 *
 *  Provides a collection of hash functions for various types, including
 *  pointers, pairs, strings, and numeric types, suitable for use with
 *  Aleph's hash-based containers.
 *
 *  @ingroup Utilities
 *  @author Leandro Rabindranath León
 */

# ifndef HASH_FCT_H
# define HASH_FCT_H

# include <cstddef>
# include <cstring>
# include <string>
# include <string_view>
# include <concepts>
# include <limits>
# include <memory>
# include <type_traits>
# include <cstdint>

/** @defgroup Hash Hash functions
    @brief Collection of high-performance hash functions for various data types.
    
    Aleph-w provides a wide range of hash functions, from classical ones
    (like FNV, DJB, ELF) to modern ones (like Murmur3, xxHash64, wyhash, SipHash).
    
    The default policy is defined by:
    - `dft_hash_fct()` - Default hash function (routes through `wyhash_hash`)
    - `snd_hash_fct()` - Second hash function for double hashing (routes through `wyhash_hash` with the deterministic alternate seed `Aleph_Snd_Hash_Seed`)
    
    Key highlights:
    - Classical: `add_hash()`, `xor_hash()`, `rot_hash()`, `djb_hash()`, `sax_hash()`, `fnv_hash()`, `oat_hash()`, `elf_hash()`.
    - Randomized: `jsw_hash()` (Julienne Walker).
    - Modern non-cryptographic: `SuperFastHash()`, `murmur3hash()`, `xxhash64_hash()`, `wyhash_hash()`.
    - Cryptographically strong (keyed): `siphash24_hash()`.

    The overloads that take a key hash the bytes of its object, except that:
    - a C string, a `std::string` and a view of a text (`std::string_view`,
      `std::u8string_view`...) have the hash of their characters;
    - 0.0 and -0.0, which are equal, have the same hash, and the padding of
      a `long double` is left out.
    @warning A class may have two equal objects with different bytes: one
    with padding, or with a member or a base that is a pointer, a view or a
    floating point number. It needs a hash of its own: see `Aleph_Hash`.
*/

namespace Aleph
{
  extern const unsigned Default_Hash_Seed;

  /** Initializes the randomized lookup table used by jsw_hash().

      This overload uses the fixed `Default_Hash_Seed` so results are
      deterministic and reproducible across runs.

      @ingroup Hash
  */
  void init_jsw() noexcept;

  /** Initializes the randomized lookup table used by jsw_hash().

      This overload is deterministic and is intended for reproducible tests
      and benchmarks.

      @param seed Seed used to populate the internal lookup table.
      @ingroup Hash
  */
  void init_jsw(std::uint32_t seed) noexcept;

  /** Checks if the jsw_hash() lookup table has been initialized.

      @return true if initialized, false otherwise.
      @ingroup Hash
  */
  bool is_jsw_initialized() noexcept;

  /** Additive hash

      "Probably the simplest algorithm for hashing a sequence of integral
      values (such as a string), is to add all of the characters together
      and then force the range into something suitable for lookup with the
      remainder of division. I will give an example of this algorithm only
      because books commonly suggest it in their rush to get past the
      topic of hash functions on their way to collision resolution
      methods. This algorithm is very bad"

      @author Julienne Walker
      @ingroup Hash
  */
  inline size_t add_hash(const void * key, const size_t len) noexcept
  {
    const auto *p = static_cast<const unsigned char *>(key);
    size_t h = 0;

    for (size_t i = 0; i < len; i++)
      h += p[i];

    return h;
  }

  /** XOR hash

      "The XOR hash is another algorithm commonly suggested by
      textbooks. Instead of adding together the bytes of an object as the
      additive hash does, the XOR hash repeatedly folds the bytes together
      to produce a seemingly random hash value"

      @author Julienne Walker
      @ingroup Hash
  */
  inline size_t xor_hash(const void * key, const size_t len) noexcept
  {
    const auto *p = static_cast<const unsigned char *>(key);
    size_t h = 0;

    for (size_t i = 0; i < len; i++)
      h ^= p[i];

    return h;
  }

  /** Rotating hash

      "The rotating hash is identical to the XOR hash except that it
      incorporates a shift and the addition of the next byte into the loop
      instead of just XORing it. Many people mistakenly call this hash the
      DJB hash"

      @author Julienne Walker
      @ingroup Hash
  */
  inline size_t rot_hash(const void * key, const size_t len) noexcept
  {
    const auto *p = static_cast<const unsigned char *>(key);
    size_t h = 0;

    for (size_t i = 0; i < len; i++)
      h = (h << 4) ^ (h >> 28) ^ p[i];

    return h;
  }

  /** Bernstein's hash (DJB hash)

      "The DJB hash is a simple and effective hash function that works well
      on many types of data. It was first published by Daniel J. Bernstein
      on comp.lang.c"

      @author Daniel J. Bernstein
      @ingroup Hash
  */
  inline size_t djb_hash(const void * key, const size_t len) noexcept
  {
    const auto *p = static_cast<const unsigned char *>(key);
    size_t h = 0;

    for (size_t i = 0; i < len; i++)
      h = 33 * h ^ p[i];

    return h;
  }

  /** Shift-Add-XOR hash (SAX hash)

      "The SAX hash is a simple hash function that works well on many types
      of data. It is similar to the rotating hash except that it uses
      addition instead of XOR to mix the bits"

      @author Julienne Walker
      @ingroup Hash
  */
  inline size_t sax_hash(const void * key, const size_t len) noexcept
  {
    const auto *p = static_cast<const unsigned char *>(key);
    size_t h = 0;

    for (size_t i = 0; i < len; i++)
      h ^= (h << 5) + (h >> 2) + p[i];

    return h;
  }

  /** FNV-1a hash

      "The FNV-1a hash is a high-performance hash function that is designed
      to be fast while maintaining a low collision rate. It is widely used
      in many applications"

      @author Fowler, Noll, and Vo
      @ingroup Hash
  */
  inline size_t fnv_hash(const void * key, const size_t len) noexcept
  {
    const auto *p = static_cast<const unsigned char *>(key);
    size_t h = 2166136261;

    for (size_t i = 0; i < len; i++)
      h = (h * 16777619) ^ p[i];

    return h;
  }

  /** One-at-a-Time hash (OAT hash)

      "The One-at-a-Time hash is a simple and effective hash function
      designed by Bob Jenkins. It is used in many applications, including
      the Perl interpreter"

      @author Bob Jenkins
      @ingroup Hash
  */
  inline size_t oat_hash(const void * key, const size_t len) noexcept
  {
    const auto *p = static_cast<const unsigned char *>(key);
    size_t h = 0;

    for (size_t i = 0; i < len; i++)
      {
        h += p[i];
        h += (h << 10);
        h ^= (h >> 6);
      }

    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);

    return h;
  }

  /** JSW hash (Julienne Walker)

      "This is a hash of my own devising that combines a rotating hash with
      a table of randomly generated numbers. The algorithm walks through
      each byte of the input, and uses it as an index into a table of
      random integers generated by a good random number generator. The
      internal state is rotated to mix it up a bit, then XORed with the
      random number from the table. The result is a uniform distribution
      if the random numbers are uniform. The size of the table should
      match the values in a byte. For example, if a byte is eight bits
      then the table would hold 256 random numbers"

      @note If init_jsw() has not been called, it will be lazily
            initialized with `Default_Hash_Seed` (deterministic).

      @param key Pointer to the data to hash
      @param len Length of the data in bytes
      @return Hash value

      @author Julienne Walker
      @ingroup Hash
  */
  extern size_t jsw_hash(const void * key, size_t len) noexcept;

  /** ELF hash

      "The ELF hash function has been around for a while, and it is
      believed to be one of the better algorithms out there. In my
      experience, this is true, though ELF hash does not perform
      sufficiently better than most of the other algorithms presented in
      this tutorial to justify its slightly more complicated
      implementation. It should be on your list of first functions to test
      in a new lookup implementation"

      @author Julienne Walker
      @ingroup Hash
  */
  inline size_t elf_hash(const void * key, const size_t len) noexcept
  {
    const auto *p = static_cast<const unsigned char *>(key);
    size_t h = 0;

    for (size_t i = 0; i < len; i++)
      {
        h = (h << 4) + p[i];
        size_t g = h & 0xf0000000L;

        if (g != 0)
          h ^= g >> 24;

        h &= ~g;
      }

    return h;
  }

  /** Jenkins hash (lookup3)

      "Bob Jenkins' lookup3.c, is the result of many years of research and
      testing. It is considered one of the best general-purpose hash
      functions available"

      @author Bob Jenkins
      @ingroup Hash
  */
  extern size_t jen_hash(const void *key, size_t len, unsigned initval) noexcept;

  /* The three functions that follow come from the port of Peter Scott,

     https://github.com/PeterScott/murmur3

     of MurmurHash3, by Austin Appleby. See

     http://en.wikipedia.org/wiki/MurmurHash

     for more details. There the length of the key is an int; here it is
     a size_t, so that a key may have 2^31 bytes or more.
  */

  /** MurmurHash3 of 32 bits, of the variants that the reference made for
      32-bit machines. `murmur3hash()` calls it where
      `ALEPH_HASH_USE_MURMUR3_64` is 0: on every architecture but x86-64
      and AArch64.

      @param[in] key the bytes to hash
      @param[in] len how many bytes `key` has. It is a `size_t`, and not
      the `int` of the reference implementation, which cannot hold the
      length of a key of 2^31 bytes or more
      @param[in] seed the seed of the hash
      @param[out] out where the hash is written: 4 bytes, the least
      significant one first
      @note On a little-endian machine, the hash of a key of fewer than
      2^31 bytes is the one that the reference implementation gives. On a
      big-endian one it is not: the reference reads the blocks of the key
      and writes the hash in the order of the bytes of the machine, and
      this function, least significant byte first everywhere.
      @note Of the length, the hash takes the 32 low bits.
      @par Complexity
      O(len) time, and O(1) memory besides the key: it reads each byte
      of the key once.
      @ingroup Hash
  */
  void MurmurHash3_x86_32 (const void *key, size_t len, uint32_t seed, void *out);

  /** MurmurHash3 of 128 bits, of the variants that the reference made for
      32-bit machines. `murmur3hash()` does not call it.

      @param[in] key the bytes to hash
      @param[in] len how many bytes `key` has. It is a `size_t`, and not
      the `int` of the reference implementation, which cannot hold the
      length of a key of 2^31 bytes or more
      @param[in] seed the seed of the hash
      @param[out] out where the hash is written: 16 bytes, as four words
      of 32 bits, each with its least significant byte first
      @note On a little-endian machine, the hash of a key of fewer than
      2^31 bytes is the one that the reference implementation gives. On a
      big-endian one it is not: the reference reads the blocks of the key
      and writes the hash in the order of the bytes of the machine, and
      this function, least significant byte first everywhere.
      @note Of the length, the hash takes the 32 low bits.
      @par Complexity
      O(len) time, and O(1) memory besides the key: it reads each byte
      of the key once.
      @ingroup Hash
  */
  void MurmurHash3_x86_128(const void *key, size_t len, uint32_t seed, void *out);

  /** MurmurHash3 of 128 bits, of the variant that the reference made for
      64-bit machines. `murmur3hash()` calls it where
      `ALEPH_HASH_USE_MURMUR3_64` is 1: on x86-64 and on AArch64, Windows
      included.

      @param[in] key the bytes to hash
      @param[in] len how many bytes `key` has. It is a `size_t`, and not
      the `int` of the reference implementation, which cannot hold the
      length of a key of 2^31 bytes or more
      @param[in] seed the seed of the hash
      @param[out] out where the hash is written: 16 bytes, as two words
      of 64 bits, each with its least significant byte first
      @note On a little-endian machine, the hash of a key of fewer than
      2^31 bytes is the one that the reference implementation gives. On a
      big-endian one it is not: the reference reads the blocks of the key
      and writes the hash in the order of the bytes of the machine, and
      this function, least significant byte first everywhere.
      @note The hash takes the whole length.
      @par Complexity
      O(len) time, and O(1) memory besides the key: it reads each byte
      of the key once.
      @ingroup Hash
  */
  void MurmurHash3_x64_128(const void *key, size_t len, uint32_t seed, void *out);

  struct Buf128Bits
  {
    std::uint32_t a[4];
  };

  // Pick the 128-bit MurmurHash3 mixer on x86-64 and on AArch64, not just
  // on x86-64; the other architectures, 64-bit ones included, take
  // `MurmurHash3_x86_32`. The earlier `# ifdef __x86_64__` was misnamed: the
  // implementation `MurmurHash3_x64_128` is plain C using `uint64_t`
  // arithmetic with no x86 intrinsics, so it runs identically on AArch64
  // and Windows ARM64. Routing those targets through `MurmurHash3_x86_32`
  // produced 32 bits of payload written into a 64-bit `size_t`, leaving
  // the high half uninitialised — undefined behaviour that the ARM64
  // Clang Release pipeline happily folded into garbage hashes, breaking
  // Count-Min Sketch / HyperLogLog / MinHash / Quotient-Filter tests.
# if defined(__x86_64__) || defined(__aarch64__) \
   || defined(_M_X64)    || defined(_M_ARM64)
#   define ALEPH_HASH_USE_MURMUR3_64 1
# else
#   define ALEPH_HASH_USE_MURMUR3_64 0
# endif

  /// Internal helpers of the hash functions of a key
  namespace hash_fct_detail
  {
    /// Whether `T` is a `std::basic_string_view` with traits of its own
    template <typename T>
    inline constexpr bool Is_View_With_Own_Traits = false;

    /// Whether `T` is a `std::basic_string_view` with traits of its own
    template <typename Char, typename Traits>
    inline constexpr bool
    Is_View_With_Own_Traits<std::basic_string_view<Char, Traits>> =
      not std::is_same_v<Traits, std::char_traits<Char>>;

    /** Whether the hash functions take a key of type `Key`.

        It must be one that can be copied as bytes. A view of a text with
        traits of its own is not taken: its `==` may be true for two
        different texts.
    */
    template <typename Key>
    concept Byte_Key =
      std::is_trivially_copyable_v<Key>
      and not Is_View_With_Own_Traits<std::remove_const_t<Key>>;

    /** Whether `Key` is a pointer or an array.

        Followed by a number, it could be a buffer and its length, or a
        key and its seed: xxhash64_hash(), wyhash_hash() and
        siphash24_hash() do not guess.
    */
    template <typename Key>
    concept Pointer_Or_Array = std::is_pointer_v<Key> or std::is_array_v<Key>
                               or std::is_null_pointer_v<Key>;

    /** The bytes of a key that its hash takes: those of its object.

        Two equal keys must have the same ones: a type whose bytes are not
        its value has a specialization.

        @tparam Key Type of the key, without `const` (see Key_Bytes).
    */
    template <typename Key>
    struct Bytes_Of_Key
    {
      const Key & key; ///< The key

      /// @return Pointer to the first byte.
      [[nodiscard]] const void * data() const noexcept
      { return std::addressof(key); }

      /// @return Number of bytes.
      [[nodiscard]] static constexpr size_t size() noexcept
      { return sizeof(Key); }
    };

    /** The bytes of a view of a text: those of its characters, and not its
        pointer and its length.

        @tparam Char Type of the characters.
    */
    template <typename Char>
    struct Bytes_Of_Key<std::basic_string_view<Char>>
    {
      const std::basic_string_view<Char> & key; ///< The view

      /// @return Pointer to the first character. It may be null if there are none.
      [[nodiscard]] const void * data() const noexcept { return key.data(); }

      /// @return Number of bytes of the characters.
      [[nodiscard]] size_t size() const noexcept
      { return key.size() * sizeof(Char); }
    };

    /** The bytes of a floating point number: the same ones for 0.0 and -0.0.

        @tparam Key Type of the number.
    */
    template <std::floating_point Key>
    struct Bytes_Of_Key<Key>
    {
      const Key key; ///< The number, or 0.0 if it is -0.0

      /// Copy `number`, with -0.0 turned into 0.0
      // cppcheck does not see that the list gives `key` its value
      // cppcheck-suppress uninitMemberVar
      explicit Bytes_Of_Key(const Key number) noexcept
        : key(number == 0 ? Key(0) : number)
      {}

      /// @return Pointer to the first byte.
      [[nodiscard]] const void * data() const noexcept { return &key; }

      /// @return Number of bytes, without the padding of a number of 80 bits.
      [[nodiscard]] static constexpr size_t size() noexcept
      { return std::numeric_limits<Key>::digits == 64 ? 10 : sizeof(Key); }
    };

    /** The bytes of a key that its hash takes, if its type has a `const` or
        not: a call may give it, as `fnv_hash<const std::string_view>(key)`.

        @tparam Key Type of the key.
    */
    template <typename Key>
    using Key_Bytes = Bytes_Of_Key<std::remove_const_t<Key>>;
  }

  /** Hash of a key with MurmurHash3 (see @ref Hash).

      @param key Key to hash.
      @param seed Seed of the hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t murmur3hash(const Key & key, std::uint32_t seed)
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
# if ALEPH_HASH_USE_MURMUR3_64
    Buf128Bits buf;
    MurmurHash3_x64_128(bytes.data(), bytes.size(), seed, &buf);
# else
    std::uint32_t buf = 0;
    MurmurHash3_x86_32(bytes.data(), bytes.size(), seed, &buf);
# endif

    size_t ret = 0;
    memcpy(&ret, &buf, std::min(sizeof(ret), sizeof(buf)));

    return ret;
  }


  inline size_t murmur3hash(const char * key, const std::uint32_t seed)
  {
    const size_t len = strlen(key);
# if ALEPH_HASH_USE_MURMUR3_64
    Buf128Bits buf;
    MurmurHash3_x64_128(key, len, seed, &buf);
# else
    std::uint32_t buf = 0;
    MurmurHash3_x86_32(key, len, seed, &buf);
# endif

    size_t ret = 0;
    memcpy(&ret, &buf, std::min(sizeof(ret), sizeof(buf)));

    return ret;
  }

  inline size_t murmur3hash(const std::string & key, const std::uint32_t seed)
  {
# if ALEPH_HASH_USE_MURMUR3_64
    Buf128Bits buf;
    MurmurHash3_x64_128(key.c_str(), key.size(), seed, &buf);
# else
    std::uint32_t buf = 0;
    MurmurHash3_x86_32(key.c_str(), key.size(), seed, &buf);
# endif

    size_t ret = 0;
    memcpy(&ret, &buf, std::min(sizeof(ret), sizeof(buf)));

    return ret;
  }


  /* Paul Hsieh superfast hash function.

     Taken from

     http://www.azillionmonkeys.com/qed/hash.html
  */

#undef get16bits
inline std::uint16_t get16bits(const void * p) noexcept
{
  std::uint16_t val;
  memcpy(&val, p, sizeof(val));
  return val;
}

  /** Paul Hsieh super fast hash function.

      @param key Pointer to the data to hash.
      @param len Length of the data in bytes.
      @param seed Optional seed to randomize the hash.
      @author Paul Hsieh
      @ingroup Hash
  */
  inline size_t SuperFastHash(const void * key, const size_t len, std::uint32_t seed = 0) noexcept
  {
    const auto * data = static_cast<const unsigned char *>(key);
    std::uint32_t hash = static_cast<std::uint32_t>(len) ^ seed;

    if (len <= 0 || data == nullptr)
      return static_cast<size_t>(hash);

    const int rem = len & 3;
    const size_t nblocks = len >> 2;

    /* Main loop */
    for (size_t i = 0; i < nblocks; ++i)
      {
        hash  += get16bits (data);
        const std::uint32_t tmp = (static_cast<std::uint32_t>(get16bits(data+2)) << 11) ^ hash;
        hash   = (hash << 16) ^ tmp;
        data  += 2*sizeof (uint16_t);
        hash  += hash >> 11;
      }

    /* Handle end cases */
    switch (rem)
      {
      case 3:
        hash += get16bits (data);
        hash ^= hash << 16;
        hash ^= static_cast<signed char>(data[sizeof(uint16_t)]) << 18;
        hash += hash >> 11;
        break;
      case 2:
        hash += get16bits (data);
        hash ^= hash << 11;
        hash += hash >> 17;
        break;
      case 1:
        hash += static_cast<signed char>(*data);
        hash ^= hash << 10;
        hash += hash >> 1;
        break;
      default:
        break;
      }

    /* Force "avalanching" of final 127 bits */
    hash ^= hash << 3;
    hash += hash >> 5;
    hash ^= hash << 4;
    hash += hash >> 17;
    hash ^= hash << 25;
    hash += hash >> 6;

    return static_cast<size_t>(hash);
  }

  /** xxHash64 from the xxHash family.

      This function implements the 64-bit xxHash variant and is intended as
      a modern high-throughput non-cryptographic hash for in-memory tables,
      sketches and filters.

      @param key Pointer to the input bytes.
      @param len Length of the input in bytes.
      @param seed Seed used to randomize the hash stream.
      @return Hash value folded to size_t.
      @note With two arguments, the key is a `const void *`. A pointer of
      another type, or an array, followed by a number could be a buffer and
      its length or a key and its seed, and does not compile: write
      `xxhash64_hash(static_cast<const void *>(buffer), len)`.
      @ingroup Hash
  */
  size_t xxhash64_hash(const void * key, size_t len,
                       std::uint64_t seed = Default_Hash_Seed) noexcept;

  /** wyhash non-cryptographic hash.

      This function implements a wyhash-style 64-bit hash suitable for
      hash tables and other latency-sensitive data structures.

      @param key Pointer to the input bytes.
      @param len Length of the input in bytes.
      @param seed Seed used to randomize the hash stream.
      @return Hash value truncated to size_t.
      @note With two arguments, the key is a `const void *`. A pointer of
      another type, or an array, followed by a number could be a buffer and
      its length or a key and its seed, and does not compile: write
      `wyhash_hash(static_cast<const void *>(buffer), len)`.
      @ingroup Hash
  */
  size_t wyhash_hash(const void * key, size_t len,
                     std::uint64_t seed = Default_Hash_Seed) noexcept;

  /** SipHash-2-4 keyed hash.

      This function implements SipHash-2-4, a keyed PRF-style hash.  When
      called with **secret, per-process keys** it provides protection against
      hash-flooding attacks from adversarial inputs.

      @warning The default key values (`key0 = 0x0706050403020100`, `key1 =
      0x0f0e0d0c0b0a0908`) are **public constants**.  Overloads that use these
      defaults are deterministic and do **not** provide adversarial resistance.
      For hash-flooding protection, generate secret keys at process startup
      (e.g., via `std::random_device`) and pass them explicitly on every call.

      @param key  Pointer to the input bytes.
      @param len  Length of the input in bytes.
      @param key0 First 64-bit secret key word.
      @param key1 Second 64-bit secret key word.
      @return Hash value truncated to size_t.
      @note With two or three arguments, the key is a `const void *`. A
      pointer of another type, or an array, followed by numbers could be a
      buffer, its length and the secret key words, or a key and these words,
      and does not compile: write
      `siphash24_hash(static_cast<const void *>(buffer), len)`.
      @ingroup Hash
  */
  size_t siphash24_hash(const void * key, size_t len,
                        std::uint64_t key0 = 0x0706050403020100ULL,
                        std::uint64_t key1 = 0x0f0e0d0c0b0a0908ULL) noexcept;

  /** Hash of a key with `add_hash()` (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t add_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return add_hash(bytes.data(), bytes.size());
  }

  /** Hash of a key with `xor_hash()` (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t xor_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return xor_hash(bytes.data(), bytes.size());
  }

  /** Hash of a key with `rot_hash()` (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t rot_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return rot_hash(bytes.data(), bytes.size());
  }

  /** Hash of a key with `djb_hash()` (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t djb_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return djb_hash(bytes.data(), bytes.size());
  }

  /** Hash of a key with `sax_hash()` (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t sax_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return sax_hash(bytes.data(), bytes.size());
  }

  /** Hash of a key with `fnv_hash()` (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t fnv_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return fnv_hash(bytes.data(), bytes.size());
  }

  /** Hash of a key with `oat_hash()` (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t oat_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return oat_hash(bytes.data(), bytes.size());
  }

  /** Hash of a key with `jsw_hash()` (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t jsw_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return jsw_hash(bytes.data(), bytes.size());
  }

  /** Hash of a key with `elf_hash()` (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t elf_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return elf_hash(bytes.data(), bytes.size());
  }

  /** Hash of a key with `jen_hash()` (see @ref Hash).

      @param key Key to hash.
      @param initval Seed of the hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  inline size_t jen_hash(const Key &  key, const unsigned initval) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return jen_hash(bytes.data(), bytes.size(), initval);
  }

  /** Hash of a key with `SuperFastHash()` (see @ref Hash).

      @param key Key to hash.
      @param seed Seed of the hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires (hash_fct_detail::Byte_Key<Key> and
              (not std::is_pointer_v<Key>) and (not std::is_array_v<Key>))
  inline size_t SuperFastHash(const Key & key, std::uint32_t seed = 0) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return SuperFastHash(bytes.data(), bytes.size(), seed);
  }

  /** Hash of a key with `xxhash64_hash()` and the default seed (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @note The bytes of a pointer are its address, and not what it points
      to. Those of an array are all its items.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  size_t xxhash64_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return xxhash64_hash(bytes.data(), bytes.size(), Default_Hash_Seed);
  }

  /** Hash of a key with `xxhash64_hash()` and a seed (see @ref Hash).

      @param key Key to hash, neither a pointer nor an array.
      @param seed Seed of the hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires (hash_fct_detail::Byte_Key<Key>
              and not hash_fct_detail::Pointer_Or_Array<Key>)
  size_t xxhash64_hash(const Key & key, std::uint64_t seed) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return xxhash64_hash(bytes.data(), bytes.size(), seed);
  }

  /** Not a call: a buffer and its length, or a key and its seed?

      - The bytes of a buffer:
        `xxhash64_hash(static_cast<const void *>(buffer), len)`.
      - A C string and a seed:
        `xxhash64_hash(static_cast<const char *>(str), seed)`.
      - The address in a pointer, or a whole array, and a seed:
        `xxhash64_hash(&key, sizeof(key), seed)`.

      @tparam Key Type of the pointer, other than `const void *`, or of the
      array.
      @ingroup Hash
  */
  template <hash_fct_detail::Pointer_Or_Array Key>
    requires (not std::is_same_v<Key, const void *>)
  size_t xxhash64_hash(const Key &, std::uint64_t) = delete; // cast the buffer to const void *

  /** Not a call: a buffer and its length, or a pointer and its seed?

      The one above, for a `void *`. MSVC takes the overload of a
      `const void *` before that template when the pointer is a temporary.
      Write `xxhash64_hash(static_cast<const void *>(buffer), len)`.
      @ingroup Hash
  */
  size_t xxhash64_hash(void *, std::uint64_t) = delete; // cast the buffer to const void *

  /** Not a call: a buffer and its length, or a C string and its seed?

      The same for a `char *`, which MSVC takes for a C string. Write
      `xxhash64_hash(static_cast<const void *>(buffer), len)` for the bytes,
      or `xxhash64_hash(static_cast<const char *>(str), seed)` for the string.
      @ingroup Hash
  */
  size_t xxhash64_hash(char *, std::uint64_t) = delete; // cast the buffer to const void *

  /** Hash of a key with `wyhash_hash()` and the default seed (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @note The bytes of a pointer are its address, and not what it points
      to. Those of an array are all its items.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  size_t wyhash_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return wyhash_hash(bytes.data(), bytes.size(), Default_Hash_Seed);
  }

  /** Hash of a key with `wyhash_hash()` and a seed (see @ref Hash).

      @param key Key to hash, neither a pointer nor an array.
      @param seed Seed of the hash.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires (hash_fct_detail::Byte_Key<Key>
              and not hash_fct_detail::Pointer_Or_Array<Key>)
  size_t wyhash_hash(const Key & key, std::uint64_t seed) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return wyhash_hash(bytes.data(), bytes.size(), seed);
  }

  /** Not a call: a buffer and its length, or a key and its seed?

      - The bytes of a buffer:
        `wyhash_hash(static_cast<const void *>(buffer), len)`.
      - A C string and a seed:
        `wyhash_hash(static_cast<const char *>(str), seed)`.
      - The address in a pointer, or a whole array, and a seed:
        `wyhash_hash(&key, sizeof(key), seed)`.

      @tparam Key Type of the pointer, other than `const void *`, or of the
      array.
      @ingroup Hash
  */
  template <hash_fct_detail::Pointer_Or_Array Key>
    requires (not std::is_same_v<Key, const void *>)
  size_t wyhash_hash(const Key &, std::uint64_t) = delete; // cast the buffer to const void *

  /** Not a call: a buffer and its length, or a pointer and its seed?

      The one above, for a `void *`. MSVC takes the overload of a
      `const void *` before that template when the pointer is a temporary.
      Write `wyhash_hash(static_cast<const void *>(buffer), len)`.
      @ingroup Hash
  */
  size_t wyhash_hash(void *, std::uint64_t) = delete; // cast the buffer to const void *

  /** Not a call: a buffer and its length, or a C string and its seed?

      The same for a `char *`, which MSVC takes for a C string. Write
      `wyhash_hash(static_cast<const void *>(buffer), len)` for the bytes,
      or `wyhash_hash(static_cast<const char *>(str), seed)` for the string.
      @ingroup Hash
  */
  size_t wyhash_hash(char *, std::uint64_t) = delete; // cast the buffer to const void *

  /** Hash of a key with `siphash24_hash()` and the default secret words (see @ref Hash).

      @param key Key to hash.
      @return Hash of the key.
      @note The bytes of a pointer are its address, and not what it points
      to. Those of an array are all its items.
      @ingroup Hash
  */
  template <typename Key>
    requires hash_fct_detail::Byte_Key<Key>
  size_t siphash24_hash(const Key & key) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return siphash24_hash(bytes.data(), bytes.size(), 0x0706050403020100ULL,
                          0x0f0e0d0c0b0a0908ULL);
  }

  /** Hash of a key with `siphash24_hash()` and one secret word or two (see @ref Hash).

      @param key Key to hash, neither a pointer nor an array.
      @param key0 First secret word.
      @param key1 Second secret word.
      @return Hash of the key.
      @ingroup Hash
  */
  template <typename Key>
    requires (hash_fct_detail::Byte_Key<Key>
              and not hash_fct_detail::Pointer_Or_Array<Key>)
  size_t siphash24_hash(const Key & key, std::uint64_t key0,
                        std::uint64_t key1 = 0x0f0e0d0c0b0a0908ULL) noexcept
  {
    const hash_fct_detail::Key_Bytes<Key> bytes{key};
    return siphash24_hash(bytes.data(), bytes.size(), key0, key1);
  }

  /** Not a call: a buffer and its length, or a key and its secret words?

      - The bytes of a buffer:
        `siphash24_hash(static_cast<const void *>(buffer), len)`, and then
        the secret words.
      - A C string and the secret words:
        `siphash24_hash(static_cast<const char *>(str), key0, key1)`.
      - The address in a pointer, or a whole array, and the secret words:
        `siphash24_hash(&key, sizeof(key), key0, key1)`.

      @tparam Key Type of the pointer, other than `const void *`, or of the
      array.
      @ingroup Hash
  */
  template <hash_fct_detail::Pointer_Or_Array Key>
    requires (not std::is_same_v<Key, const void *>)
  size_t siphash24_hash(const Key &, // cast the buffer to const void *
                        std::uint64_t, std::uint64_t = 0) = delete;

  /** Not a call: a buffer and its length, or a pointer and its secret words?

      The one above, for a `void *`. MSVC takes the overload of a
      `const void *` before that template when the pointer is a temporary.
      Write `siphash24_hash(static_cast<const void *>(buffer), len)`.
      @ingroup Hash
  */
  size_t siphash24_hash(void *, // cast the buffer to const void *
                        std::uint64_t, std::uint64_t = 0) = delete;

  /** Not a call: a buffer and its length, or a C string and its secret words?

      The same for a `char *`, which MSVC takes for a C string. Write
      `siphash24_hash(static_cast<const void *>(buffer), len)` for the bytes,
      or `siphash24_hash(static_cast<const char *>(str), key0, key1)` for the
      string.
      @ingroup Hash
  */
  size_t siphash24_hash(char *, // cast the buffer to const void *
                        std::uint64_t, std::uint64_t = 0) = delete;

  inline size_t add_hash(const char * key) noexcept
  {
    auto p = reinterpret_cast<const unsigned char *>(key);
    size_t h = 0;
  
    while (*p)
      h += *p++;
  
    return h;
  }

  inline size_t xor_hash(const char * key) noexcept
  {
    auto p = reinterpret_cast<const unsigned char *>(key);
    size_t h = 0;
  
    while (*p)
      h ^= *p++;
  
    return h;
  }

  inline size_t rot_hash(const char * key) noexcept
  {
    auto p = reinterpret_cast<const unsigned char *>(key);
    size_t h = 0;

    while (*p)
      h = (h << 4) ^(h >> 28) ^ *p++;

    return h;
  }

  inline size_t djb_hash(const char * key) noexcept
  {
    auto p = reinterpret_cast<const unsigned char *>(key);
    size_t h = 0;

    while (*p)
      h = 33 * h ^ *p++;

    return h;
  }

  inline size_t sax_hash(const char * key) noexcept
  {
    auto p = reinterpret_cast<const unsigned char *>(key);
    size_t h = 0;

    while (*p)
      h ^= (h << 5) +(h >> 2) + *p++;

    return h;
  }

  inline size_t fnv_hash(const char * key) noexcept
  {
    auto p = reinterpret_cast<const unsigned char *>(key);
    size_t h = 2166136261;

    while (*p)
      h = (h * 16777619) ^ *p++;

    return h;
  }

  inline size_t oat_hash(const char * key) noexcept
  {
    auto p = reinterpret_cast<const unsigned char *>(key);
    size_t h = 0;

    while (*p)
      {
        h += *p++;
        h += (h << 10);
        h ^= (h >> 6);
      }

    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);

    return h;
  }

  /** @brief Compute a 32-bit JSW hash for a null-terminated string.
   *  @param key Null-terminated string to hash.
   *  @return 32-bit hash value.
   *  @throws Nothing.
   */
  extern size_t jsw_hash(const char * key) noexcept;

  inline size_t elf_hash(const char * key) noexcept
  {
    auto p = reinterpret_cast<const unsigned char *>(key);
    size_t h = 0;

    while (*p)
      {
        h =(h << 4) + *p++;
        size_t g = h & 0xf0000000L;

        if(g != 0)
          h ^= g >> 24;

        h &= ~g;
      }

    return h;
  }

  inline size_t SuperFastHash(const char * key, std::uint32_t seed = 0) noexcept
  {
    return SuperFastHash(key, strlen(key), seed);
  }

  /** @brief The xxHash64 of a C string, up to its first zero.
   *
   *  @param[in] key The string.
   *  @param[in] seed Seed used to randomize the hash stream.
   *  @return The hash of the `strlen(key)` bytes of `key`.
   *  @warning The second argument is not a length: for the first `len` bytes
   *           of a buffer, which may have zeros, write
   *           `xxhash64_hash(static_cast<const void *>(key), len)`.
   *  @ingroup Hash
   */
  inline size_t xxhash64_hash(const char * key,
                              std::uint64_t seed = Default_Hash_Seed) noexcept
  {
    return xxhash64_hash(key, strlen(key), seed);
  }

  /** @brief The wyhash of a C string, up to its first zero.
   *
   *  @param[in] key The string.
   *  @param[in] seed Seed used to randomize the hash stream.
   *  @return The hash of the `strlen(key)` bytes of `key`.
   *  @warning The second argument is not a length: for the first `len` bytes
   *           of a buffer, which may have zeros, write
   *           `wyhash_hash(static_cast<const void *>(key), len)`.
   *  @ingroup Hash
   */
  inline size_t wyhash_hash(const char * key,
                            std::uint64_t seed = Default_Hash_Seed) noexcept
  {
    return wyhash_hash(key, strlen(key), seed);
  }

  /** @brief The SipHash-2-4 of a C string, up to its first zero.
   *
   *  @param[in] key The string.
   *  @param[in] key0 First 64-bit secret key word.
   *  @param[in] key1 Second 64-bit secret key word.
   *  @return The hash of the `strlen(key)` bytes of `key`.
   *  @warning The second argument is not a length: for the first `len` bytes
   *           of a buffer, which may have zeros, write
   *           `siphash24_hash(static_cast<const void *>(key), len)`.
   *  @ingroup Hash
   */
  inline size_t siphash24_hash(const char * key,
                               std::uint64_t key0 = 0x0706050403020100ULL,
                               std::uint64_t key1 = 0x0f0e0d0c0b0a0908ULL) noexcept
  {
    return siphash24_hash(key, strlen(key), key0, key1);
  }

  // String overloads use data()+size() so that embedded NUL bytes are hashed
  // correctly.  Calling c_str() delegates to the NUL-terminated char* overload
  // which would stop at the first '\0'.

  inline size_t add_hash(const std::string & key) noexcept
  {
    return add_hash(key.data(), key.size());
  }

  inline size_t xor_hash(const std::string & key) noexcept
  {
    return xor_hash(key.data(), key.size());
  }

  inline size_t rot_hash(const std::string & key) noexcept
  {
    return rot_hash(key.data(), key.size());
  }

  inline size_t djb_hash(const std::string & key) noexcept
  {
    return djb_hash(key.data(), key.size());
  }

  inline size_t sax_hash(const std::string & key) noexcept
  {
    return sax_hash(key.data(), key.size());
  }

  inline size_t fnv_hash(const std::string & key) noexcept
  {
    return fnv_hash(key.data(), key.size());
  }

  inline size_t oat_hash(const std::string & key) noexcept
  {
    return oat_hash(key.data(), key.size());
  }

  /// JSW hash for std::string
  /// @ingroup Hash
  inline size_t jsw_hash(const std::string & key) noexcept
  {
    return jsw_hash(key.data(), key.size());
  }

  inline size_t elf_hash(const std::string & key) noexcept
  {
    return elf_hash(key.data(), key.size());
  }

  inline size_t jen_hash(const std::string & key, unsigned initval) noexcept
  {
    return jen_hash(key.c_str(), key.size(), initval);
  }

  inline size_t SuperFastHash(const std::string & key, std::uint32_t seed = 0) noexcept
  {
    return SuperFastHash(key.c_str(), key.size(), seed);
  }

  inline size_t xxhash64_hash(const std::string & key,
                              std::uint64_t seed = Default_Hash_Seed) noexcept
  {
    return xxhash64_hash(key.data(), key.size(), seed);
  }

  inline size_t wyhash_hash(const std::string & key,
                            std::uint64_t seed = Default_Hash_Seed) noexcept
  {
    return wyhash_hash(key.data(), key.size(), seed);
  }

  inline size_t siphash24_hash(const std::string & key,
                               std::uint64_t key0 = 0x0706050403020100ULL,
                               std::uint64_t key1 = 0x0f0e0d0c0b0a0908ULL) noexcept
  {
    return siphash24_hash(key.data(), key.size(), key0, key1);
  }

  // ──────────────────────────────────────────────────────────────────────
  // hash_combine  (non-commutative fold used by pair helpers and Aleph_Hash)
  // ──────────────────────────────────────────────────────────────────────

  /**
   * @brief Non-commutative hash combiner (Boost-style golden-ratio mix).
   *
   * Folds @p h into @p seed:
   *   seed ^= h + 0x9e3779b97f4a7c15 + (seed << 12) + (seed >> 4)
   *
   * The magic constant is the nearest prime to 2^64 / phi.
   *
   * @param seed  Accumulator; updated in place.
   * @param h     Hash value to fold in.
   */
  inline void hash_combine(size_t & seed, size_t h) noexcept
  {
    seed ^= h + size_t{0x9e3779b97f4a7c15ULL} + (seed << 12) + (seed >> 4);
  }

  // ──────────────────────────────────────────────────────────────────────
  // Semantic Hash Customization Layer  (HASH-005)
  // ──────────────────────────────────────────────────────────────────────

  /**
   * @brief Concept: T provides a semantic hash via ADL.
   *
   * To opt in, define in T's own namespace:
   * @code
   *   inline size_t aleph_hash_value(const MyType & key) noexcept { ... }
   * @endcode
   * This is the preferred way to add hashing for user-defined types.
   */
  template <typename T>
  concept HashableByADL = requires(const T & t)
  {
    { aleph_hash_value(t) } -> std::convertible_to<size_t>;
  };

  /**
   * @brief Primary hash functor used internally by `dft_hash_fct` / `snd_hash_fct`.
   *
   * Resolution order (in priority):
   *  1. **ADL** — calls `aleph_hash_value(key)` if found in T's namespace.
   *               This is the semantic path for user-defined types.
   *  2. **Byte** — calls `wyhash_hash` for trivially-copyable, non-pointer T.
   *               This is the default path for scalars and POD structs. A view of
   *               a text, as `std::string_view`, has the hash of its characters,
   *               that of the `std::string` with the same text.
   *  3. **Error** — `static_assert` for any other T, with an actionable message.
   *
   * Users may also fully specialize `Aleph_Hash<MyType>` as an alternative to ADL.
   *
   * @warning A class with padding, or with a member or a base that is a pointer, a view
   * or a floating point number, compiles with 2, and two equal objects may have
   * different hashes: define `aleph_hash_value()` for it.
   *
   * @tparam T Key type.
   */
  template <typename T>
  struct Aleph_Hash
  {
    // Floating-point types are excluded from the raw-byte fallback because equal
    // values can have different bit patterns (e.g., -0.0 == +0.0, NaN != NaN
    // but multiple bit representations exist).  Implement aleph_hash_value() or
    // specialize Aleph_Hash<> for float/double.
    static_assert(
      HashableByADL<T> or
      (hash_fct_detail::Byte_Key<T>
       and not std::is_pointer_v<T>
       and not std::is_floating_point_v<T>),
      "Aleph_Hash<T>: T has no aleph_hash_value() in its namespace and cannot "
      "be safely byte-hashed (pointer, floating-point, or non-trivially-copyable "
      "type, or a std::basic_string_view with traits of its own).  Define:\n"
      "  size_t aleph_hash_value(const T &) noexcept;\n"
      "in T's namespace, or specialize Aleph_Hash<T>."
    );

    [[nodiscard]] size_t operator()(const T & key) const noexcept
    {
      if constexpr (HashableByADL<T>)
        return aleph_hash_value(key);
      else
        return wyhash_hash(key);
    }

    [[nodiscard]] size_t operator()(const T & key, std::uint32_t seed) const noexcept
    {
      if constexpr (HashableByADL<T>)
        {
          size_t h = aleph_hash_value(key);
          hash_combine(h, static_cast<size_t>(seed));
          return h;
        }
      else
        {
          // its bytes, and not the key, which may be an array
          const hash_fct_detail::Key_Bytes<T> bytes{key};
          return wyhash_hash(bytes.data(), bytes.size(), seed);
        }
    }
  };

  // Explicit specializations for floating-point types.
  // The raw-byte fallback is excluded for floats because equal values can have
  // different bit patterns (-0.0 == +0.0, multiple NaN encodings).  These
  // specializations normalize -0.0 to +0.0 before hashing the bits.

  // Note on NaN: distinct NaN bit-patterns hash differently because NaN != NaN
  // is not handled here — normalization is applied only to -0.0 (mapped to +0.0).
  // Callers that store NaN keys must canonicalize them before hashing.
  template <>
  struct Aleph_Hash<float>
  {
    [[nodiscard]] size_t operator()(float key) const noexcept
    {
      if (key == 0.0f) key = 0.0f;  // normalize -0.0 → +0.0
      std::uint32_t bits = 0;
      std::memcpy(&bits, &key, sizeof(bits));
      return SuperFastHash(&bits, sizeof(bits));
    }
    [[nodiscard]] size_t operator()(float key, std::uint32_t seed) const noexcept
    {
      if (key == 0.0f) key = 0.0f;
      std::uint32_t bits = 0;
      std::memcpy(&bits, &key, sizeof(bits));
      return SuperFastHash(&bits, sizeof(bits), seed);
    }
  };

  template <>
  struct Aleph_Hash<double>
  {
    [[nodiscard]] size_t operator()(double key) const noexcept
    {
      if (key == 0.0) key = 0.0;  // normalize -0.0
      std::uint64_t bits = 0;
      std::memcpy(&bits, &key, sizeof(bits));
      return wyhash_hash(bits);  // pass by value → wyhash_hash<uint64_t> overload
    }
    [[nodiscard]] size_t operator()(double key, std::uint32_t seed) const noexcept
    {
      if (key == 0.0) key = 0.0;
      std::uint64_t bits = 0;
      std::memcpy(&bits, &key, sizeof(bits));
      return wyhash_hash(bits, seed);
    }
  };

  // ──────────────────────────────────────────────────────────────────────
  // Default hash functions  (route through Aleph_Hash)
  // ──────────────────────────────────────────────────────────────────────

  /// Fixed seed used by the secondary hash function.
  static constexpr std::uint32_t Aleph_Snd_Hash_Seed = 0x9e3779b9u;

  /**
   * @brief Primary default hash: best speed/quality trade-off.
   *
   * Routes through `Aleph_Hash<Key>`:
   *  - ADL path for user types (semantic, O(T::hash))
   *  - `wyhash_hash` for trivially-copyable types, strings and views of them (64-bit, ~1045 MiB/s)
   *  - `SuperFastHash(&key, sizeof(key))` for pointer keys
   *  - Compile-time error for unknown non-trivial types
   *
   * @warning This dispatch is operationally delicate.  Changing the backend
   * for pointers, changing the seeded/secondary path, or changing pair
   * combiners can silently break `OLhashTable` / `ODhashTable` / `Map*Hash`
   * users that depend on stable probe sequences or on consistent hashing
   * across wrapper call paths (`dft_hash_fct`, `dft_hash_ptr_fct`,
   * `pair_dft_hash_fct`, etc.).  If you touch this policy, rerun at least:
   * `hash_fct_test`, `hash_statistical_test`, `hash-it`, `tree_dp_test`,
   * `tree_decomposition_test`, and cuckoo-filter tests.
   */
  template <typename Key>
    requires (not std::is_pointer_v<Key> and
              not std::is_array_v<Key> and
              not std::is_same_v<std::remove_cvref_t<Key>, std::string>)
  inline size_t dft_hash_fct(const Key & key) noexcept
  {
    return Aleph_Hash<Key>{}(key);
  }

  template <typename Key>
    requires std::is_pointer_v<Key>
  inline size_t dft_hash_fct(const Key & key) noexcept
  {
    return SuperFastHash(&key, sizeof(key));
  }

  inline size_t dft_hash_fct(const char * key) noexcept
  {
    return wyhash_hash(key);
  }

  inline size_t dft_hash_fct(const std::string & key) noexcept
  {
    return wyhash_hash(key);
  }

  /**
   * @brief Primary default hash with explicit seed.
   */
  template <typename Key>
    requires (not std::is_pointer_v<Key> and
              not std::is_array_v<Key> and
              not std::is_same_v<std::remove_cvref_t<Key>, std::string>)
  inline size_t dft_hash_fct(const Key & key, std::uint32_t seed) noexcept
  {
    return Aleph_Hash<Key>{}(key, seed);
  }

  template <typename Key>
    requires std::is_pointer_v<Key>
  inline size_t dft_hash_fct(const Key & key, std::uint32_t seed) noexcept
  {
    return SuperFastHash(&key, sizeof(key), seed);
  }

  inline size_t dft_hash_fct(const char * key, std::uint32_t seed) noexcept
  {
    return wyhash_hash(key, seed);
  }

  inline size_t dft_hash_fct(const std::string & key, std::uint32_t seed) noexcept
  {
    return wyhash_hash(key, seed);
  }

  template <typename Key>
  inline size_t dft_hash_ptr_fct(const Key & key) noexcept
  {
    return dft_hash_fct(key);
  }

  template <typename Key>
  inline size_t dft_seed_hash_ptr_fct(const Key & key, const unsigned long seed) noexcept
  {
    return dft_hash_fct(key, static_cast<std::uint32_t>(seed));
  }

  /**
   * @brief Secondary default hash: different distribution from `dft_hash_fct`.
   *
   * Uses `Aleph_Hash<Key>` with a fixed secondary seed so that
   * `snd_hash_fct(x) != dft_hash_fct(x)` for virtually all inputs.
   * Suitable as the second hash in double-hashing schemes.
   *
   * @note Pointer keys intentionally stay on the historical
   * `SuperFastHash(&key, sizeof(key), Aleph_Snd_Hash_Seed)` path to preserve
   * consistency with the open-addressing hash tables used across the repo.
   */
  template <typename Key>
    requires (not std::is_pointer_v<Key> and
              not std::is_array_v<Key> and
              not std::is_same_v<std::remove_cvref_t<Key>, std::string>)
  inline size_t snd_hash_fct(const Key & key) noexcept
  {
    return Aleph_Hash<Key>{}(key, Aleph_Snd_Hash_Seed);
  }

  template <typename Key>
    requires std::is_pointer_v<Key>
  inline size_t snd_hash_fct(const Key & key) noexcept
  {
    return SuperFastHash(&key, sizeof(key), Aleph_Snd_Hash_Seed);
  }

  inline size_t snd_hash_fct(const char * key) noexcept
  {
    return wyhash_hash(key, Aleph_Snd_Hash_Seed);
  }

  inline size_t snd_hash_fct(const std::string & key) noexcept
  {
    return wyhash_hash(key, Aleph_Snd_Hash_Seed);
  }

  template <typename Key>
  inline size_t snd_hash_ptr_fct(const Key & key) noexcept
  {
    return snd_hash_fct(key);
  }

  template<typename Key, typename Data, typename Fct>
  inline size_t map_hash_fct(Fct fct, const std::pair<Key, Data> & p) noexcept
  {
    return fct(p.first);
  }

  namespace hash_fct_detail
  {
    /** @brief The hash function of the pairs of a map, from that of its keys.
     *
     *  @tparam Key The type of the keys.
     *  @tparam Data The type of the values.
     *  @param[in] fct The hash function of the keys.
     *  @return A function object that gives, for a pair, the hash that `fct`
     *          gives for its key.
     *  @note The object holds only the pointer `fct`, so that the
     *        `std::function` of a hash table keeps it in its own buffer: its
     *        copies do not allocate, as those of a `std::bind` of
     *        map_hash_fct() do.
     */
    template <typename Key, typename Data>
    [[nodiscard]] inline auto map_hash_of(size_t (*fct)(const Key &)) noexcept
    {
      return [fct] (const std::pair<Key, Data> & p) noexcept { return fct(p.first); };
    }
  } // namespace hash_fct_detail

  template <typename K1, typename K2>
    requires requires(const K1 & k1, const K2 & k2)
    {
      dft_hash_fct(k1);
      dft_hash_fct(k2);
    }
  inline size_t pair_dft_hash_fct(const std::pair<K1, K2> & p) noexcept
  {
    size_t seed = dft_hash_fct(p.first);
    hash_combine(seed, dft_hash_fct(p.second));
    return seed;
  }

  template <typename K1, typename K2>
    requires requires(const K1 & k1, const K2 & k2)
    {
      dft_hash_fct(k1);
      snd_hash_fct(k2);
    }
  inline size_t pair_snd_hash_fct(const std::pair<K1, K2> & p) noexcept
  {
    size_t seed = dft_hash_fct(p.first);
    hash_combine(seed, snd_hash_fct(p.second));
    return seed;
  }

  /**
   * @note Pair hash combiners are also compatibility-sensitive.  `Map*Hash`
   * adaptors hash only `pair.first`, while generic pair hashing folds both
   * elements with `hash_combine()`.  Do not change this behavior casually:
   * it affects lookup compatibility and collision structure in existing tables.
   */

  template <typename K1, typename K2>
  inline size_t pair_dft_hash_ptr_fct(const std::pair<K1, K2> & p) noexcept
  {
    return pair_dft_hash_fct(p);
  }

  template <typename K1, typename K2>
  inline size_t pair_snd_hash_ptr_fct(const std::pair<K1, K2> & p) noexcept
  {
    return pair_snd_hash_fct(p);
  }

} // end namespace Aleph


# endif // HASH_FCT_H
