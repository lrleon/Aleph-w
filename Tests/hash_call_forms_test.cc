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
 * @file hash_call_forms_test.cc
 * @brief Tests of what each form of a call to a hash function of hash-fct.H
 * hashes: the bytes of a buffer, a key or a C string.
 *
 * A hash function of bytes is called everywhere as `f(buffer, length)`.
 * xxhash64_hash(), wyhash_hash() and siphash24_hash() have an overload for
 * that call, which takes a `const void *`, and another one for a key and a
 * seed. With a pointer of another type the second one was a better match:
 * the call hashed the address, with the length as the seed, so that the same
 * bytes at two addresses had two hashes. With an array, it hashed the whole
 * array. Neither call compiles now.
 *
 * The dimensions, and the classes that cover each one:
 *
 * - The function: those of hash-fct.H that take a buffer and its length with
 *   two arguments, in a test of the pattern: what `f(buffer, length)` hashes
 *   if it compiles, for each type of buffer. Then the three above, one by
 *   one, over the dimensions that follow.
 * - The first argument: a `const void *`; a pointer to another type, with
 *   and without const or volatile, to an object, to a function and to void;
 *   a null pointer; an array of const items or not, of one dimension or two,
 *   of items that cannot be copied as bytes; a C string, as a
 *   `const char *`, a literal and an array of const char; and a key that is
 *   none of these: an integer, a floating point, an enumeration, a pointer
 *   to a member, a class, one of the namespace of the functions, whose calls
 *   are looked up there, and a std::array.
 * - The type of the key: the one that the call deduces, or one written in
 *   it, as `f<Key>(key, n)`, with a const and without one.
 * - The other arguments: none, one, two and three, as many as the overloads
 *   take. The second one, of a type that is not that of a length nor that of
 *   a seed, too: an int.
 * - What must not change: the hash of each call that compiles, against that
 *   of its bytes through the overload of a `const void *`.
 *
 * Two calls with a number stay as they were. A `const char *` is a C string
 * and its seed, which dft_hash_fct() gives; SuperFastHash() takes a `char *`
 * for one too when the number is not a size_t, the only exception of the test
 * of the pattern. And jen_hash() and murmur3hash() have no overload of a
 * buffer and its length with two arguments: `f(pointer, n)` is always a key
 * and its seed, as the sketches call it with keys that are pointers.
 */

#include <gtest/gtest.h>
#include <hash-fct.H>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>

namespace Aleph
{
  // A key of the namespace of the hash functions: a call with it, or with
  // its address, looks up the overloads there too
  struct Hash_Call_Forms_Key
  {
    std::uint32_t a;
    std::uint32_t b;
  };
}

namespace
{
  // Each function as a type whose objects take the arguments that it takes:
  // std::is_invocable tells if a call compiles. with_type() writes the type of
  // the key in the call
# define HASH_FUNCTION(Name, fct)                                           \
  struct Name                                                               \
  {                                                                         \
    template <typename... Args>                                             \
    auto operator()(Args &&... args) const noexcept                         \
      -> decltype(Aleph::fct(std::forward<Args>(args)...))                  \
    {                                                                       \
      return Aleph::fct(std::forward<Args>(args)...);                       \
    }                                                                       \
                                                                            \
    template <typename Key, typename... Numbers>                            \
    static auto with_type(const Key & key, Numbers... n) noexcept           \
      -> decltype(Aleph::fct<Key>(key, n...))                               \
    {                                                                       \
      return Aleph::fct<Key>(key, n...);                                    \
    }                                                                       \
  }

  HASH_FUNCTION(Add, add_hash);
  HASH_FUNCTION(Xor, xor_hash);
  HASH_FUNCTION(Rot, rot_hash);
  HASH_FUNCTION(Djb, djb_hash);
  HASH_FUNCTION(Sax, sax_hash);
  HASH_FUNCTION(Fnv, fnv_hash);
  HASH_FUNCTION(Oat, oat_hash);
  HASH_FUNCTION(Jsw, jsw_hash);
  HASH_FUNCTION(Elf, elf_hash);
  HASH_FUNCTION(Super_Fast, SuperFastHash);
  HASH_FUNCTION(Xxhash64, xxhash64_hash);
  HASH_FUNCTION(Wyhash, wyhash_hash);
  HASH_FUNCTION(Siphash24, siphash24_hash);

# undef HASH_FUNCTION

  struct Not_Bytes // it cannot be copied as bytes
  {
    Not_Bytes() = default;
    Not_Bytes(const Not_Bytes & other) : value(other.value) {}
    int value = 0;
  };

  struct Pod
  {
    std::uint32_t a;
    std::uint32_t b;
  };

  enum class Color : std::uint16_t { Red = 7 };

  // ---------------------------------------------------------------------
  // f(buffer, length), for every function of the header that takes it
  // ---------------------------------------------------------------------

  template <typename F>
  struct Hash_Of_A_Buffer : ::testing::Test {};

  using Functions_Of_A_Buffer =
    ::testing::Types<Add, Xor, Rot, Djb, Sax, Fnv, Oat, Jsw, Elf, Super_Fast,
                     Xxhash64, Wyhash, Siphash24>;
  TYPED_TEST_SUITE(Hash_Of_A_Buffer, Functions_Of_A_Buffer);

  // SuperFastHash() of a `char *` and a number that is not a size_t: a C
  // string and its seed. A std::uint64_t is a size_t on Linux, and not on
  // macOS
  template <typename F, typename Buffer, typename Number>
  constexpr bool Is_String_And_Seed =
    std::is_same_v<F, Super_Fast> and not std::is_same_v<Number, size_t>
    and std::is_same_v<std::remove_pointer_t<std::decay_t<Buffer>>, char>;

  template <typename Number, typename F, typename Buffer>
  void hashes_the_bytes_with(Buffer & x, Buffer & y, const size_t length)
  {
    const void *bytes = x;
    const auto n = static_cast<Number>(length);
    if constexpr (Is_String_And_Seed<F, Buffer, Number>)
      EXPECT_EQ(F{}(x, n), F{}(bytes, std::strlen(x), static_cast<std::uint32_t>(n)));
    else if constexpr (std::is_invocable_v<F, Buffer &, Number>)
      {
        EXPECT_EQ(F{}(x, n), F{}(bytes, length));
        EXPECT_EQ(F{}(x, n), F{}(y, n));
      }
  }

  // If f(buffer, length) compiles for this type of buffer, it hashes the
  // first `length` bytes: the same for `x` and `y`, which have the same
  // first bytes at two addresses and differ in the ones that follow
  template <typename F, typename Buffer>
  void hashes_the_bytes(Buffer && x, Buffer && y, const size_t length,
                        const char *type)
  {
    SCOPED_TRACE(type);
    hashes_the_bytes_with<size_t, F, Buffer>(x, y, length);
    hashes_the_bytes_with<int, F, Buffer>(x, y, length);
    hashes_the_bytes_with<std::uint64_t, F, Buffer>(x, y, length);
  }

  TYPED_TEST(Hash_Of_A_Buffer, HashesItsBytesOrDoesNotCompile)
  {
    using F = TypeParam;
    Aleph::init_jsw(1);

    unsigned char x[16] = {'a', 'b', 'c', 0, 'e', 'f', 'g', 'h', 1};
    unsigned char y[16] = {'a', 'b', 'c', 0, 'e', 'f', 'g', 'h', 2};
    constexpr size_t Length = 8;
    void *vx = x, *vy = y;

    hashes_the_bytes<F>(static_cast<const void *>(vx), static_cast<const void *>(vy), Length, "const void *");
    hashes_the_bytes<F>(vx, vy, Length, "void *");
    hashes_the_bytes<F>(static_cast<unsigned char *>(vx), static_cast<unsigned char *>(vy), Length, "unsigned char *");
    hashes_the_bytes<F>(static_cast<const unsigned char *>(vx), static_cast<const unsigned char *>(vy), Length,
                        "const unsigned char *");
    hashes_the_bytes<F>(static_cast<signed char *>(vx), static_cast<signed char *>(vy), Length, "signed char *");
    hashes_the_bytes<F>(static_cast<char *>(vx), static_cast<char *>(vy), Length, "char *");
    hashes_the_bytes<F>(static_cast<std::byte *>(vx), static_cast<std::byte *>(vy), Length, "std::byte *");
    hashes_the_bytes<F>(static_cast<const std::byte *>(vx), static_cast<const std::byte *>(vy), Length,
                        "const std::byte *");
    hashes_the_bytes<F>(x, y, Length, "unsigned char [16]");
    hashes_the_bytes<F>(std::as_const(x), std::as_const(y), Length, "const unsigned char [16]");

    char cx[16], cy[16];
    std::memcpy(cx, x, sizeof(cx));
    std::memcpy(cy, y, sizeof(cy));
    hashes_the_bytes<F>(cx, cy, Length, "char [16]");

    int ix[4] = {1, 2, 3, 4}, iy[4] = {1, 2, 3, 5};
    constexpr size_t Two_Items = 2*sizeof(int);
    hashes_the_bytes<F>(static_cast<int *>(ix), static_cast<int *>(iy), Two_Items, "int *");
    hashes_the_bytes<F>(static_cast<const int *>(ix), static_cast<const int *>(iy), Two_Items, "const int *");
    hashes_the_bytes<F>(ix, iy, Two_Items, "int [4]");
  }

  // A function whose overloads with two arguments are left out by mistake
  // would pass the test above with no call: each one has that of a const
  // void *
  TYPED_TEST(Hash_Of_A_Buffer, TakesAConstVoidPointerAndALength)
  {
    EXPECT_TRUE((std::is_invocable_v<TypeParam, const void *, size_t>));
    EXPECT_TRUE((std::is_invocable_v<TypeParam, const void *, int>));
    EXPECT_TRUE((std::is_invocable_v<TypeParam, const void *&, std::uint64_t>));
  }

  // ---------------------------------------------------------------------
  // The three functions that also take a key and its seed
  // ---------------------------------------------------------------------

  template <typename F>
  struct Hash_Of_A_Key : ::testing::Test
  {
    // Siphash takes two words where the others take a seed
    static constexpr bool Two_Words = std::is_same_v<F, Siphash24>;
  };

  using Functions_Of_A_Key = ::testing::Types<Xxhash64, Wyhash, Siphash24>;
  TYPED_TEST_SUITE(Hash_Of_A_Key, Functions_Of_A_Key);

  constexpr std::uint64_t Seed = 0x9e3779b97f4a7c15ull;
  constexpr std::uint64_t Word = 0x85ebca6b27d4eb2full;

  // The hash of some bytes through the overload of a const void * with every
  // argument given, which takes no other call for its own
  template <typename F>
  size_t of_bytes(const void *key, const size_t length, const std::uint64_t seed, const std::uint64_t word)
  {
    if constexpr (std::is_same_v<F, Siphash24>)
      return F{}(key, length, seed, word);
    else
      return F{}(key, length, seed);
  }

  constexpr std::uint64_t Default_Word0 = 0x0706050403020100ull;
  constexpr std::uint64_t Default_Word1 = 0x0f0e0d0c0b0a0908ull;

  template <typename F>
  size_t of_bytes(const void *key, const size_t length)
  {
    if constexpr (std::is_same_v<F, Siphash24>)
      return F{}(key, length, Default_Word0, Default_Word1);
    else
      return F{}(key, length, Aleph::Default_Hash_Seed);
  }

  // Whether f<Key>(key, n...) compiles
  template <typename F, typename Key, typename... Numbers>
  constexpr bool Takes_As =
    requires (const Key & key, Numbers... n) { F::template with_type<Key>(key, n...); };

  // A pointer or an array: alone, it is a key; with a number, it is refused;
  // and with every argument, it is a buffer
  template <typename F, typename Buffer>
  void refused_with_a_number(const char *type)
  {
    SCOPED_TRACE(type);
    constexpr bool Two_Words = std::is_same_v<F, Siphash24>;
    using Key = std::remove_cvref_t<Buffer>;
    EXPECT_FALSE((Takes_As<F, Key, size_t>));
    EXPECT_FALSE((Takes_As<F, const Key, size_t>));
    EXPECT_FALSE((Takes_As<F, const Key, int>));
    EXPECT_FALSE((std::is_invocable_v<F, Buffer, size_t>));
    EXPECT_FALSE((std::is_invocable_v<F, Buffer, std::uint64_t>));
    EXPECT_FALSE((std::is_invocable_v<F, Buffer, std::uint32_t>));
    EXPECT_FALSE((std::is_invocable_v<F, Buffer, int>));
    if (Two_Words)
      {
        EXPECT_FALSE((std::is_invocable_v<F, Buffer, size_t, std::uint64_t>));
        EXPECT_FALSE((std::is_invocable_v<F, Buffer, int, int>));
        EXPECT_FALSE((Takes_As<F, const Key, size_t, std::uint64_t>));
      }
  }

  TYPED_TEST(Hash_Of_A_Key, APointerOrAnArrayAndANumberDoNotCompile)
  {
    using F = TypeParam;
    refused_with_a_number<F, void *>("void *");
    refused_with_a_number<F, void *&>("void * &");
    refused_with_a_number<F, volatile void *>("volatile void *");
    refused_with_a_number<F, const volatile void *>("const volatile void *");
    refused_with_a_number<F, unsigned char *>("unsigned char *");
    refused_with_a_number<F, unsigned char *&>("unsigned char * &");
    refused_with_a_number<F, unsigned char *const &>("unsigned char * const &");
    refused_with_a_number<F, const unsigned char *>("const unsigned char *");
    refused_with_a_number<F, signed char *>("signed char *");
    refused_with_a_number<F, char *>("char *");
    refused_with_a_number<F, char *&>("char * &");
    refused_with_a_number<F, volatile char *>("volatile char *");
    refused_with_a_number<F, char8_t *>("char8_t *");
    refused_with_a_number<F, const wchar_t *>("const wchar_t *");
    refused_with_a_number<F, std::byte *>("std::byte *");
    refused_with_a_number<F, const std::byte *>("const std::byte *");
    refused_with_a_number<F, int *>("int *");
    refused_with_a_number<F, const double *>("const double *");
    refused_with_a_number<F, const Pod *>("const Pod *");
    refused_with_a_number<F, const Not_Bytes *>("const Not_Bytes *");
    refused_with_a_number<F, const Aleph::Hash_Call_Forms_Key *>("const Aleph::Hash_Call_Forms_Key *");
    refused_with_a_number<F, const void **>("const void **");
    refused_with_a_number<F, const char **>("const char **");
    refused_with_a_number<F, void (*)()>("void (*)()");
    refused_with_a_number<F, std::nullptr_t>("std::nullptr_t");
    refused_with_a_number<F, unsigned char (&)[16]>("unsigned char (&)[16]");
    refused_with_a_number<F, const unsigned char (&)[16]>("const unsigned char (&)[16]");
    refused_with_a_number<F, char (&)[16]>("char (&)[16]");
    refused_with_a_number<F, std::byte (&)[1]>("std::byte (&)[1]");
    refused_with_a_number<F, int (&)[4]>("int (&)[4]");
    refused_with_a_number<F, const int (&)[2][2]>("const int (&)[2][2]");
    refused_with_a_number<F, const char *(&)[2]>("const char * (&)[2]");
    refused_with_a_number<F, Not_Bytes (&)[2]>("Not_Bytes (&)[2]");
    refused_with_a_number<F, Aleph::Hash_Call_Forms_Key (&)[2]>("Aleph::Hash_Call_Forms_Key (&)[2]");
    // the type written leaves out the overload of a buffer, the only one
    // that takes a const void * and a number
    EXPECT_FALSE((Takes_As<F, const void *, size_t>));
    EXPECT_FALSE((Takes_As<F, const void *const, size_t>));
  }

  // With every argument, only the overload of a buffer takes them
  TYPED_TEST(Hash_Of_A_Key, APointerOrAnArrayWithEveryArgumentIsABuffer)
  {
    using F = TypeParam;
    unsigned char x[16] = {1, 2, 3, 0, 5, 6, 7, 8, 9};
    unsigned char *p = x;
    const void *bytes = x;
    const size_t want = of_bytes<F>(bytes, 9, Seed, Word);
    EXPECT_EQ((of_bytes<F>(p, 9, Seed, Word)), want);
    if constexpr (TestFixture::Two_Words)
      {
        EXPECT_EQ(F{}(p, 9, Seed, Word), want);
        EXPECT_EQ(F{}(x, 9, Seed, Word), want);
        EXPECT_EQ(F{}(static_cast<const void *>(p), 9, Seed), F{}(bytes, 9, Seed, Default_Word1));
      }
    else
      {
        EXPECT_EQ(F{}(p, 9, Seed), want);
        EXPECT_EQ(F{}(x, 9, Seed), want);
      }
    EXPECT_EQ(F{}(bytes, 9), of_bytes<F>(bytes, 9));
    EXPECT_EQ(F{}(bytes, size_t{9}), of_bytes<F>(bytes, 9));
    EXPECT_EQ(F{}(bytes, std::uint64_t{9}), of_bytes<F>(bytes, 9));
  }

  // The bytes of the pointer, its address, and every item of the array
  TYPED_TEST(Hash_Of_A_Key, APointerOrAnArrayAloneIsAKey)
  {
    using F = TypeParam;
    unsigned char x[16] = {'a', 'b', 'c', 0, 'e'};
    unsigned char *p = x;
    const void *cv = x;
    int (*fp)(int) = nullptr;
    EXPECT_EQ(F{}(p), of_bytes<F>(&p, sizeof(p)));
    EXPECT_EQ(F{}(cv), of_bytes<F>(&cv, sizeof(cv)));
    EXPECT_EQ(F{}(fp), of_bytes<F>(&fp, sizeof(fp)));
    EXPECT_EQ(F{}(x), of_bytes<F>(x, sizeof(x)));
    EXPECT_EQ(F{}(std::as_const(x)), of_bytes<F>(x, sizeof(x)));
    char s[16] = "abc";
    char *ps = s;
    EXPECT_EQ(F{}(s), of_bytes<F>(s, sizeof(s)));
    EXPECT_EQ(F{}(ps), of_bytes<F>(&ps, sizeof(ps)));
    int two[2][2] = {{1, 2}, {3, 4}};
    EXPECT_EQ(F{}(two), of_bytes<F>(two, sizeof(two)));
    Aleph::Hash_Call_Forms_Key keys[2] = {{1, 2}, {3, 4}}, *pk = keys;
    EXPECT_EQ(F{}(keys), of_bytes<F>(keys, sizeof(keys)));
    EXPECT_EQ(F{}(pk), of_bytes<F>(&pk, sizeof(pk)));
    EXPECT_EQ((F::template with_type<unsigned char *const>(p)), F{}(p));
    EXPECT_EQ((F::template with_type<const void *const>(cv)), F{}(cv));
    EXPECT_EQ((F::template with_type<const unsigned char[16]>(x)), F{}(x));
    EXPECT_EQ((F::template with_type<const char[16]>(s)), of_bytes<F>(s, sizeof(s)));
  }

  // Up to its first zero, and the number is its seed
  TYPED_TEST(Hash_Of_A_Key, ACStringWithANumberIsAStringAndItsSeed)
  {
    using F = TypeParam;
    const char s[16] = {'a', 'b', 'c', 0, 'e'};
    const char *p = s;
    char m[16] = "abc";
    const std::string with_a_zero(s, 5);
    EXPECT_EQ(F{}(p), of_bytes<F>(s, 3));
    EXPECT_EQ(F{}(s), of_bytes<F>(s, 3));
    EXPECT_EQ(F{}("abc"), of_bytes<F>(s, 3));
    EXPECT_EQ(F{}(with_a_zero), of_bytes<F>(s, 5));
    if constexpr (TestFixture::Two_Words)
      {
        EXPECT_EQ(F{}(p, 5), of_bytes<F>(s, 3, 5, Default_Word1));
        EXPECT_EQ(F{}(s, 5), of_bytes<F>(s, 3, 5, Default_Word1));
        EXPECT_EQ(F{}("abc", 5), of_bytes<F>(s, 3, 5, Default_Word1));
        EXPECT_EQ(F{}(p, Seed, Word), of_bytes<F>(s, 3, Seed, Word));
        EXPECT_EQ(F{}("abc", Seed, Word), of_bytes<F>(s, 3, Seed, Word));
        EXPECT_EQ(F{}(static_cast<const char *>(m), Seed, Word), of_bytes<F>(s, 3, Seed, Word));
        EXPECT_EQ(F{}(with_a_zero, Seed, Word), of_bytes<F>(s, 5, Seed, Word));
      }
    else
      {
        EXPECT_EQ(F{}(p, 5), of_bytes<F>(s, 3, 5, Word));
        EXPECT_EQ(F{}(s, 5), of_bytes<F>(s, 3, 5, Word));
        EXPECT_EQ(F{}("abc", 5), of_bytes<F>(s, 3, 5, Word));
        EXPECT_EQ(F{}(static_cast<const char *>(m), Seed), of_bytes<F>(s, 3, Seed, Word));
        EXPECT_EQ(F{}(with_a_zero, Seed), of_bytes<F>(s, 5, Seed, Word));
      }
  }

  // A key of its own type, alone and with each number of words
  template <typename F, typename Key>
  void hashes_the_key(const Key & key, const char *type)
  {
    SCOPED_TRACE(type);
    EXPECT_EQ(F{}(key), of_bytes<F>(&key, sizeof(key)));
    EXPECT_EQ((F::template with_type<const Key>(key)), F{}(key));
    EXPECT_EQ((F::template with_type<const Key>(key, Seed)), F{}(key, Seed));
    if constexpr (std::is_same_v<F, Siphash24>)
      {
        EXPECT_EQ(F{}(key, 5), of_bytes<F>(&key, sizeof(key), 5, Default_Word1));
        EXPECT_EQ(F{}(key, Seed), of_bytes<F>(&key, sizeof(key), Seed, Default_Word1));
        EXPECT_EQ(F{}(key, Seed, Word), of_bytes<F>(&key, sizeof(key), Seed, Word));
        EXPECT_FALSE((std::is_invocable_v<F, const Key &, std::uint64_t, std::uint64_t, std::uint64_t>));
      }
    else
      {
        EXPECT_EQ(F{}(key, 5), of_bytes<F>(&key, sizeof(key), 5, Word));
        EXPECT_EQ(F{}(key, Seed), of_bytes<F>(&key, sizeof(key), Seed, Word));
        EXPECT_FALSE((std::is_invocable_v<F, const Key &, std::uint64_t, std::uint64_t>));
      }
  }

  TYPED_TEST(Hash_Of_A_Key, AnyOtherKeyTakesASeed)
  {
    using F = TypeParam;
    hashes_the_key<F>(42, "int");
    hashes_the_key<F>(true, "bool");
    hashes_the_key<F>('x', "char");
    hashes_the_key<F>(std::uint64_t{1} << 40, "std::uint64_t");
    hashes_the_key<F>(2.5, "double");
    hashes_the_key<F>(Color::Red, "an enumeration");
    hashes_the_key<F>(&Pod::b, "a pointer to a member");
    hashes_the_key<F>(Pod{1, 2}, "a class");
    hashes_the_key<F>(Aleph::Hash_Call_Forms_Key{1, 2}, "a class of the namespace of the functions");
    hashes_the_key<F>(std::array<unsigned char, 4>{1, 2, 3, 4}, "a std::array");
    EXPECT_FALSE((std::is_invocable_v<F, Not_Bytes>));
    EXPECT_FALSE((std::is_invocable_v<F, Not_Bytes, std::uint64_t>));
  }

  // The template has one specialization for a key and its seed, so that its
  // address still has a type of its own
  TEST(Hash_Functions, TheAddressOfTheTemplateOfAKeyAndItsSeed)
  {
    size_t (*xxh)(const int &, std::uint64_t) = Aleph::xxhash64_hash<int>;
    size_t (*wy)(const int &, std::uint64_t) = Aleph::wyhash_hash<int>;
    size_t (*sip)(const int &, std::uint64_t, std::uint64_t) = Aleph::siphash24_hash<int>;
    EXPECT_EQ(xxh(42, Seed), Aleph::xxhash64_hash(42, Seed));
    EXPECT_EQ(wy(42, Seed), Aleph::wyhash_hash(42, Seed));
    EXPECT_EQ(sip(42, Seed, Word), Aleph::siphash24_hash(42, Seed, Word));
  }

  // The default hash of the library gives its seed to a key of any type that
  // it hashes by its bytes, an array too, and to a C string
  TEST(Hash_Functions, TheDefaultHashGivesItsSeedToAnyKey)
  {
    const std::uint32_t seed = 99;
    int x[4] = {1, 2, 3, 4};
    EXPECT_EQ(Aleph::Aleph_Hash<int[4]>{}(x), Aleph::wyhash_hash(static_cast<const void *>(x), sizeof(x)));
    EXPECT_EQ(Aleph::Aleph_Hash<int[4]>{}(x, seed), Aleph::wyhash_hash(static_cast<const void *>(x), sizeof(x), seed));
    EXPECT_EQ(Aleph::dft_hash_fct(42, seed), Aleph::wyhash_hash(42, seed));
    EXPECT_EQ(Aleph::dft_hash_fct("abc", seed), Aleph::wyhash_hash("abc", seed));
    EXPECT_EQ(Aleph::dft_hash_fct(std::string("abc"), seed), Aleph::wyhash_hash(std::string("abc"), seed));
    const int *p = x;
    EXPECT_EQ(Aleph::dft_hash_fct(p, seed), Aleph::SuperFastHash(&p, sizeof(p), seed));
  }
} // end namespace
