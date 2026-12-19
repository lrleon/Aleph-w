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
 * @file hash_equal_keys_test.cc
 * @brief Tests that two equal keys have the same hash, with every hash
 * function of a key and with every table, filter and sketch that uses them.
 *
 * The hash functions of a key hash the bytes of its object, and two objects
 * that are equal may have different bytes. A std::string_view is a pointer
 * and a length: two views of the same text at two addresses had two hashes,
 * so that a table kept both and did not find a third one. Of the floating
 * point numbers, 0.0 and -0.0 are equal, and a `long double` of 80 bits has
 * six bytes that are not of the number.
 *
 * The dimensions, and the classes that cover each one:
 *
 * - The function: the 15 of hash-fct.H that take a key, and the ones that
 *   the tables take by default, with a seed and without one. Called by name
 *   and through a pointer, as the constructors of the tables take it.
 * - The key: a view of each of the five types of character, of one, two and
 *   four bytes; a floating point number of each type; and the keys that are
 *   hashed as before: numbers, an enumeration, a class, a std::array, an
 *   array and a pointer.
 * - The text of a view: every length from 0 to 100, past the blocks of all
 *   the functions and with every number of characters after the last one,
 *   with a zero inside and bytes over 127; at several places of a longer
 *   text, whose other characters differ; and an empty one with a null
 *   pointer.
 * - The number: zero of both signs, the first and the last ones of its type,
 *   one below the normal ones, infinity and a NaN.
 * - The traits of the view: the standard ones; others, with which no
 *   function takes it, unless the key has its own hash.
 * - The container: each table, filter and sketch, with keys that come from
 *   two copies of a text, against the same one with std::string.
 *
 * The expected hash is that of a std::string with the same bytes, through
 * the overload that the change does not touch.
 */

#include <gtest/gtest.h>
#include <hash-fct.H>
#include <bloom-filter.H>
#include <compact-cuckoo-filter.H>
#include <compact-quotient-filter.H>
#include <count-min-sketch.H>
#include <cuckoo-filter.H>
#include <hyperloglog.H>
#include <minhash.H>
#include <quotient-filter.H>
#include <simhash.H>
#include <tpl_concurrent_hash_map.H>
#include <tpl_dynMapOhash.H>
#include <tpl_dynSetHash.H>
#include <tpl_persistent_hash_map.H>

#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace hash_equal_keys_test
{
  // Traits with which "Foo" and "foo" are equal
  struct Any_Case_Traits : std::char_traits<char>
  {
    static char fold(const char c) noexcept
    {
      return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }

    static bool eq(const char a, const char b) noexcept
    {
      return fold(a) == fold(b);
    }

    static int compare(const char * a, const char * b, size_t n) noexcept
    {
      for (; n > 0; --n, ++a, ++b)
        if (not eq(*a, *b))
          return fold(*a) < fold(*b) ? -1 : 1;
      return 0;
    }
  };

  using Any_Case_View = std::basic_string_view<char, Any_Case_Traits>;

  // Another type of traits, for a view that has a hash of its own
  struct Hashed_Traits : Any_Case_Traits {};

  using Hashed_View = std::basic_string_view<char, Hashed_Traits>;

  size_t aleph_hash_value(const Hashed_View & key) noexcept
  {
    size_t ret = key.size();
    for (const char c : key)
      Aleph::hash_combine(ret, static_cast<size_t>(Any_Case_Traits::fold(c)));
    return ret;
  }
}

namespace
{
  using namespace Aleph;
  using namespace hash_equal_keys_test;

  // Each function as a type, with its parameters and the call that it takes:
  // hash() calls it by its name; hash_by_address(), through a pointer; and
  // hash_as_const() gives it the type of the key, with a const
# define HASH_FUNCTION(Name, fct, PARAMETERS, ARGUMENTS)                     \
  struct Name                                                                \
  {                                                                          \
    template <typename Key>                                                  \
    static auto hash(const Key & key) -> decltype(Aleph::fct ARGUMENTS)      \
    {                                                                        \
      return Aleph::fct ARGUMENTS;                                           \
    }                                                                        \
                                                                             \
    template <typename Key>                                                  \
    static size_t hash_by_address(const Key & key)                           \
    {                                                                        \
      size_t (*const address) PARAMETERS = Aleph::fct<Key>;                  \
      return address ARGUMENTS;                                              \
    }                                                                        \
                                                                             \
    template <typename Key>                                                  \
    static auto hash_as_const(const Key & key)                               \
      -> decltype(Aleph::fct<const Key> ARGUMENTS)                           \
    {                                                                        \
      return Aleph::fct<const Key> ARGUMENTS;                                \
    }                                                                        \
  }

  HASH_FUNCTION(Add, add_hash, (const Key &), (key));
  HASH_FUNCTION(Xor, xor_hash, (const Key &), (key));
  HASH_FUNCTION(Rot, rot_hash, (const Key &), (key));
  HASH_FUNCTION(Djb, djb_hash, (const Key &), (key));
  HASH_FUNCTION(Sax, sax_hash, (const Key &), (key));
  HASH_FUNCTION(Fnv, fnv_hash, (const Key &), (key));
  HASH_FUNCTION(Oat, oat_hash, (const Key &), (key));
  HASH_FUNCTION(Jsw, jsw_hash, (const Key &), (key));
  HASH_FUNCTION(Elf, elf_hash, (const Key &), (key));
  HASH_FUNCTION(Jen, jen_hash, (const Key &, unsigned), (key, 7));
  HASH_FUNCTION(Super_Fast, SuperFastHash, (const Key &, std::uint32_t),
                (key, 7));
  HASH_FUNCTION(Xxhash64, xxhash64_hash, (const Key &, std::uint64_t),
                (key, 7));
  HASH_FUNCTION(Wyhash, wyhash_hash, (const Key &, std::uint64_t), (key, 7));
  HASH_FUNCTION(Siphash24, siphash24_hash,
                (const Key &, std::uint64_t, std::uint64_t), (key, 7, 11));
  HASH_FUNCTION(Murmur3, murmur3hash, (const Key &, std::uint32_t), (key, 7));

  // The ones that the tables and the filters take by default
  HASH_FUNCTION(Dft, dft_hash_fct, (const Key &), (key));
  HASH_FUNCTION(Dft_Seed, dft_hash_fct, (const Key &, std::uint32_t),
                (key, 7));
  HASH_FUNCTION(Snd, snd_hash_fct, (const Key &), (key));
  HASH_FUNCTION(Dft_Ptr, dft_hash_ptr_fct, (const Key &), (key));
  HASH_FUNCTION(Dft_Seed_Ptr, dft_seed_hash_ptr_fct,
                (const Key &, unsigned long), (key, 7));
  HASH_FUNCTION(Snd_Ptr, snd_hash_ptr_fct, (const Key &), (key));

# undef HASH_FUNCTION

  using Functions = ::testing::Types<Add, Xor, Rot, Djb, Sax, Fnv, Oat, Jsw, Elf,
                                     Jen, Super_Fast, Xxhash64, Wyhash,
                                     Siphash24, Murmur3>;
  using Default_Functions = ::testing::Types<Dft, Dft_Seed, Snd, Dft_Ptr,
                                             Dft_Seed_Ptr, Snd_Ptr>;

  // The `n` bytes from `p` on
  std::string bytes_of(const void * p, const size_t n)
  {
    return {static_cast<const char *>(p), n};
  }

  // `n` characters: the second one is zero, and some have a byte over 127
  template <typename Char>
  std::basic_string<Char> text_of(const size_t n)
  {
    std::basic_string<Char> ret;
    for (size_t i = 0; i < n; ++i)
      ret += i == 1 ? Char(0) : static_cast<Char>(219 + 37 * i);
    return ret;
  }

  // The hash of two views of the same text is that of its bytes
  template <class F, typename Char>
  void expect_the_hash_of_the_text()
  {
    using View = std::basic_string_view<Char>;
    for (size_t n = 0; n <= 100; ++n)
      {
        const auto text = text_of<Char>(n);
        const size_t expected =
          F::hash(bytes_of(text.data(), n * sizeof(Char)));
        for (const size_t before : {0, 1, 3})
          {
            const auto longer = std::basic_string<Char>(before, Char('a')) + text
                                + std::basic_string<Char>(5, Char('b' + before));
            const View view = View(longer).substr(before, n);
            ASSERT_EQ(view, View(text));
            ASSERT_EQ(F::hash(view), expected)
              << n << " characters of " << sizeof(Char) << " bytes";
            ASSERT_EQ(F::hash_by_address(view), expected)
              << n << " characters of " << sizeof(Char) << " bytes";
            ASSERT_EQ(F::hash_as_const(view), expected)
              << n << " characters of " << sizeof(Char) << " bytes";
          }
      }
    EXPECT_EQ(F::hash(View()), F::hash(std::string()));
  }

  // 0.0 and -0.0 have one hash
  template <class F, typename Real>
  void expect_one_hash_of_zero()
  {
    const Real zero = 0, minus_zero = -zero;
    ASSERT_TRUE(std::signbit(minus_zero));
    EXPECT_EQ(F::hash(zero), F::hash(minus_zero));
    EXPECT_EQ(F::hash_by_address(zero), F::hash_by_address(minus_zero));
  }

  // A view in `F`: the hash of the text, the same at every address
  template <class F>
  void expect_views_hashed_by_their_text()
  {
    expect_the_hash_of_the_text<F, char>();
    expect_the_hash_of_the_text<F, char8_t>();
    expect_the_hash_of_the_text<F, char16_t>();
    expect_the_hash_of_the_text<F, char32_t>();
    expect_the_hash_of_the_text<F, wchar_t>();

    // and another text has another hash: one character less, and the first
    // or the last one changed
    const std::string text = "a text";
    const std::string_view view = text;
    EXPECT_NE(F::hash(view), F::hash(view.substr(0, 5)));
    EXPECT_NE(F::hash(view), F::hash(view.substr(1)));
    EXPECT_NE(F::hash(view), F::hash(std::string_view("b text")));
    EXPECT_NE(F::hash(view), F::hash(std::string_view("a texu")));
  }

  template <class F>
  class Hash_Of_A_Key : public ::testing::Test {};
  TYPED_TEST_SUITE(Hash_Of_A_Key, Functions);

  TYPED_TEST(Hash_Of_A_Key, OfAViewIsThatOfItsText)
  {
    expect_views_hashed_by_their_text<TypeParam>();
  }

  TYPED_TEST(Hash_Of_A_Key, OfZeroDoesNotDependOnItsSign)
  {
    expect_one_hash_of_zero<TypeParam, float>();
    expect_one_hash_of_zero<TypeParam, double>();
    expect_one_hash_of_zero<TypeParam, long double>();
    EXPECT_EQ(TypeParam::hash_as_const(-0.0), TypeParam::hash(0.0));
  }

  // How many bytes of a number have its value: the ones after the first ten
  // of a number of 80 bits do not
  template <typename Real>
  constexpr size_t Bytes_Of_Value =
    std::numeric_limits<Real>::digits == 64 ? 10 : sizeof(Real);

  // Any number but -0.0 has the hash of its bytes
  template <class F, typename Real>
  void expect_the_hash_of_the_bytes_of_numbers()
  {
    using Limits = std::numeric_limits<Real>;
    for (const Real x : {Real(0), Real(1.5), Real(-2.25), Limits::min(),
                         Limits::denorm_min(), -Limits::denorm_min(),
                         Limits::lowest(), Limits::max(), Limits::infinity(),
                         -Limits::infinity(), Limits::quiet_NaN()})
      EXPECT_EQ(F::hash(x), F::hash(bytes_of(&x, Bytes_Of_Value<Real>))) << x;
  }

  TYPED_TEST(Hash_Of_A_Key, OfANumberIsThatOfItsBytes)
  {
    expect_the_hash_of_the_bytes_of_numbers<TypeParam, float>();
    expect_the_hash_of_the_bytes_of_numbers<TypeParam, double>();
    expect_the_hash_of_the_bytes_of_numbers<TypeParam, long double>();
  }

  TYPED_TEST(Hash_Of_A_Key, OfALongDoubleLeavesItsPaddingOut)
  {
    for (const long double value : {0.0L, 1.25L, -3e300L})
      {
        // Two objects with the bytes of the number and others after them, if
        // there are any
        unsigned char bytes[sizeof(long double)];
        long double x, y;
        std::memset(bytes, 0x00, sizeof(bytes));
        std::memcpy(bytes, &value, Bytes_Of_Value<long double>);
        std::memcpy(&x, bytes, sizeof(x));
        std::memset(bytes, 0xa5, sizeof(bytes));
        std::memcpy(bytes, &value, Bytes_Of_Value<long double>);
        std::memcpy(&y, bytes, sizeof(y));
        ASSERT_EQ(x, y);
        EXPECT_EQ(TypeParam::hash(x), TypeParam::hash(y)) << value;
      }
  }

  enum class Color : std::uint16_t { Red = 0x1234 };

  struct Pair_Of_Numbers
  {
    std::uint32_t a;
    std::uint32_t b;
  };

  // A key that is hashed as before: by the bytes of its object
  template <class F, typename Key>
  void expect_the_hash_of_the_object(const Key & key)
  {
    EXPECT_EQ(F::hash(key), F::hash(bytes_of(&key, sizeof(key))));
    EXPECT_EQ(F::hash_as_const(key), F::hash(key));
  }

  template <class F>
  void expect_objects_hashed_by_their_bytes()
  {
    expect_the_hash_of_the_object<F>('x');
    expect_the_hash_of_the_object<F>(true);
    expect_the_hash_of_the_object<F>(-5);
    expect_the_hash_of_the_object<F>(std::uint64_t{0x0123456789abcdefULL});
    expect_the_hash_of_the_object<F>(Color::Red);
    expect_the_hash_of_the_object<F>(Pair_Of_Numbers{3, 0xffffffffU});
    expect_the_hash_of_the_object<F>(std::array<unsigned char, 3>{1, 0, 200});
  }

  TYPED_TEST(Hash_Of_A_Key, OfAnotherKeyIsThatOfItsBytes)
  {
    expect_objects_hashed_by_their_bytes<TypeParam>();
    // SuperFastHash() of a pointer and a number is that of a buffer
    if constexpr (not std::is_same_v<TypeParam, Super_Fast>)
      {
        const int array[3] = {1, -1, 7};
        expect_the_hash_of_the_object<TypeParam>(array);
        const int * const pointer = array;
        expect_the_hash_of_the_object<TypeParam>(pointer);
      }
  }

  // Its == may be true for two different texts, which would have two hashes
  template <class F, typename View>
  constexpr bool Takes = requires (const View & view) { F::hash(view); };

  template <class F, typename View>
  constexpr bool Takes_As_Const =
    requires (const View & view) { F::hash_as_const(view); };

  TYPED_TEST(Hash_Of_A_Key, IsNotForAViewWithTraitsOfItsOwn)
  {
    EXPECT_TRUE((Takes<TypeParam, std::string_view>));
    EXPECT_FALSE((Takes<TypeParam, Any_Case_View>));
    EXPECT_FALSE((Takes<TypeParam, Hashed_View>));
    EXPECT_TRUE((Takes_As_Const<TypeParam, std::string_view>));
    EXPECT_FALSE((Takes_As_Const<TypeParam, Any_Case_View>));
  }

  // SuperFastHash() takes neither a pointer nor an array as a key
  template <typename Key>
  constexpr bool Super_Fast_Takes =
    requires (const Key & key) { SuperFastHash(key); };

  TEST(Super_Fast_Hash, TakesNoPointerAndNoArray)
  {
    EXPECT_TRUE((Super_Fast_Takes<int>));
    EXPECT_TRUE((Super_Fast_Takes<std::string_view>));
    EXPECT_FALSE((Super_Fast_Takes<const int *>));
    EXPECT_FALSE((Super_Fast_Takes<int[3]>));
  }

  TEST(Hash_Of_A_Key_With_The_Default_Seed, OfAViewIsThatOfItsText)
  {
    const std::string text = "the seed is the default one";
    const std::string_view view = text;
    EXPECT_EQ(SuperFastHash(view), SuperFastHash(text));
    EXPECT_EQ(xxhash64_hash(view), xxhash64_hash(text));
    EXPECT_EQ(wyhash_hash(view), wyhash_hash(text));
    EXPECT_EQ(siphash24_hash(view), siphash24_hash(text));
    EXPECT_EQ(siphash24_hash(view, 7), siphash24_hash(text, 7));
  }

  template <class F>
  class Default_Hash_Of_A_Key : public ::testing::Test {};
  TYPED_TEST_SUITE(Default_Hash_Of_A_Key, Default_Functions);

  TYPED_TEST(Default_Hash_Of_A_Key, OfAViewIsThatOfItsText)
  {
    expect_views_hashed_by_their_text<TypeParam>();
  }

  TYPED_TEST(Default_Hash_Of_A_Key, OfZeroDoesNotDependOnItsSign)
  {
    expect_one_hash_of_zero<TypeParam, float>();
    expect_one_hash_of_zero<TypeParam, double>();
  }

  TYPED_TEST(Default_Hash_Of_A_Key, OfAnotherKeyIsThatOfItsBytes)
  {
    expect_objects_hashed_by_their_bytes<TypeParam>();
  }

  TYPED_TEST(Default_Hash_Of_A_Key, OfAViewWithTraitsOfItsOwnIsTheOneItDefines)
  {
    EXPECT_EQ(Hashed_View("Foo"), Hashed_View("fOO"));
    EXPECT_EQ(TypeParam::hash(Hashed_View("Foo")),
              TypeParam::hash(Hashed_View("fOO")));
    EXPECT_NE(TypeParam::hash(Hashed_View("Foo")),
              TypeParam::hash(Hashed_View("Fob")));
  }

  // 100 words, each one three times, in a text of its own: equal words have
  // different addresses
  class Words
  {
    static constexpr size_t Length = 8;
    std::string text;

  public:
    static constexpr size_t Num_Words = 100;
    static constexpr size_t Num_Keys = 3 * Num_Words;

    explicit Words(const std::string & prefix = "word-")
    {
      for (size_t i = 0; i < Num_Keys; ++i)
        text += prefix + std::to_string(100 + i % Num_Words);
    }

    [[nodiscard]] std::string_view operator[](const size_t i) const
    {
      return std::string_view(text).substr(i * Length, Length);
    }
  };

  // A table of Key, of one kind, with the same operations in all of them.
  // They return whether the table changed
  template <class Table>
  struct Set
  {
    Table table;

    template <typename Key>
    bool insert(const Key & key) { return table.insert(key) != nullptr; }

    template <typename Key>
    bool contains(const Key & key) const { return table.contains(key); }

    template <typename Key>
    void remove(const Key & key) { table.remove(key); }
  };

  template <class Table>
  struct Map
  {
    Table table;

    template <typename Key>
    bool insert(const Key & key) { return table.insert(key, 1) != nullptr; }

    template <typename Key>
    bool contains(const Key & key) const { return table.contains(key); }

    template <typename Key>
    void remove(const Key & key) { table.remove(key); }
  };

  template <typename Key>
  struct Concurrent_Map
  {
    ConcurrentHashMap<Key, int> table;

    bool insert(const Key & key) { return table.insert(key, 1); }
    bool contains(const Key & key) const { return table.contains(key); }
    void remove(const Key & key) { table.erase(key); }
  };

  template <typename Key>
  struct Persistent_Map
  {
    PersistentHashMap<Key, int> table;

    bool insert(const Key & key)
    {
      const size_t before = table.size();
      table = table.insert_or_assign(key, 1);
      return table.size() != before;
    }

    bool contains(const Key & key) const { return table.contains(key); }
    void remove(const Key & key) { table = table.erase(key); }
  };

  template <class Table>
  class Table_Of_Views : public ::testing::Test {};

  using Tables =
    ::testing::Types<Set<DynSetLhash<std::string_view>>,
                     Set<DynSetLinHash<std::string_view>>,
                     Set<OLhashTable<std::string_view>>,
                     Set<ODhashTable<std::string_view>>,
                     Map<DynMapHash<std::string_view, int>>,
                     Map<DynMapLinHash<std::string_view, int>>,
                     Map<MapOLhash<std::string_view, int>>,
                     Map<MapODhash<std::string_view, int>>,
                     Concurrent_Map<std::string_view>,
                     Persistent_Map<std::string_view>>;
  TYPED_TEST_SUITE(Table_Of_Views, Tables);

  TYPED_TEST(Table_Of_Views, FindsAWordAtAnotherAddress)
  {
    const Words words, copy, others("xxxx-");
    TypeParam t;
    for (size_t i = 0; i < Words::Num_Keys; ++i)
      EXPECT_EQ(not t.contains(words[i]) and t.insert(words[i]),
                i < Words::Num_Words) << words[i];
    EXPECT_EQ(t.table.size(), Words::Num_Words);

    for (size_t i = 0; i < Words::Num_Words; ++i)
      {
        EXPECT_TRUE(t.contains(copy[i])) << copy[i];
        EXPECT_FALSE(t.contains(others[i])) << others[i];
      }

    for (size_t i = 0; i < Words::Num_Words; ++i)
      {
        t.remove(copy[i]);
        EXPECT_FALSE(t.contains(words[i])) << words[i];
      }
    EXPECT_EQ(t.table.size(), 0u);
  }

  // A filter for some hundreds of keys, with few false positives
  template <class Filter>
  Filter filter_of_views()
  {
    using View = std::string_view;
    if constexpr (std::is_same_v<Filter, Bloom_Filter<View>>)
      return Filter(1000, 0.001);
    else if constexpr (std::is_same_v<Filter, Quotient_Filter<View>>
                       or std::is_same_v<Filter, Compact_Quotient_Filter<View>>)
      return Filter(12, 16);
    else
      return Filter(1000, 42);
  }

  template <class Filter>
  class Filter_Of_Views : public ::testing::Test {};

  using Filters = ::testing::Types<Bloom_Filter<std::string_view>,
                                   Cuckoo_Filter<std::string_view>,
                                   Compact_Cuckoo_Filter<std::string_view>,
                                   Quotient_Filter<std::string_view>,
                                   Compact_Quotient_Filter<std::string_view>>;
  TYPED_TEST_SUITE(Filter_Of_Views, Filters);

  TYPED_TEST(Filter_Of_Views, FindsAWordAtAnotherAddress)
  {
    const Words words, copy;
    auto f = filter_of_views<TypeParam>();
    for (size_t i = 0; i < Words::Num_Words; ++i)
      f.insert(words[i]);
    for (size_t i = 0; i < Words::Num_Words; ++i)
      EXPECT_TRUE(f.contains(copy[i])) << copy[i];

    if constexpr (requires { f.remove(copy[0]); })
      {
        for (size_t i = 0; i < Words::Num_Words; ++i)
          EXPECT_TRUE(f.remove(copy[i])) << copy[i];
        EXPECT_EQ(f.size(), 0u);
      }
  }

  // A sketch of views is the one of their strings
  TEST(Sketch_Of_Views, CountsEqualWordsAtSeveralAddressesAsOne)
  {
    const Words words, copy;
    HyperLogLog<std::string_view> count;
    HyperLogLog<std::string> expected_count;
    Count_Min_Sketch<std::string_view> times(2048, 4);
    for (size_t i = 0; i < Words::Num_Keys; ++i)
      {
        count.update(words[i]);
        expected_count.update(std::string(words[i]));
        times.update(words[i]);
      }
    EXPECT_EQ(count.estimate(), expected_count.estimate());
    EXPECT_NEAR(count.estimate(), 100, 5);
    for (size_t i = 0; i < Words::Num_Words; ++i)
      EXPECT_EQ(times.estimate(copy[i]), 3u) << copy[i];
  }

  TEST(Sketch_Of_Views, OfTwoCopiesOfATextAreTheSame)
  {
    const Words words, copy;
    MinHash<std::string_view> a, b;
    MinHash<std::string> expected;
    SimHash<std::string_view> c, d;
    SimHash<std::string> expected_fingerprint;
    for (size_t i = 0; i < Words::Num_Words; ++i)
      {
        a.update(words[i]);
        b.update(copy[i]);
        expected.update(std::string(words[i]));
        c.update(words[i]);
        d.update(copy[i]);
        expected_fingerprint.update(std::string(words[i]));
      }
    EXPECT_EQ(a.similarity(b), 1.0);
    for (size_t i = 0; i < a.size(); ++i)
      EXPECT_EQ(a.get_signature()(i), expected.get_signature()(i));
    EXPECT_EQ(c.get_fingerprint(), d.get_fingerprint());
    EXPECT_EQ(c.get_fingerprint(), expected_fingerprint.get_fingerprint());
  }

  template <typename Real>
  class Sketch_Of_Numbers : public ::testing::Test {};

  using Numbers = ::testing::Types<float, double, long double>;
  TYPED_TEST_SUITE(Sketch_Of_Numbers, Numbers);

  TYPED_TEST(Sketch_Of_Numbers, CountsZeroOfBothSignsAsOne)
  {
    const TypeParam zero = 0, minus_zero = -zero;
    HyperLogLog<TypeParam> count, one;
    Count_Min_Sketch<TypeParam> times(2048, 4);
    MinHash<TypeParam> a, b;
    SimHash<TypeParam> c, d;
    one.update(zero);
    for (const TypeParam x : {zero, minus_zero})
      {
        count.update(x);
        times.update(x);
      }
    EXPECT_EQ(count.estimate(), one.estimate());
    EXPECT_EQ(times.estimate(zero), 2u);
    EXPECT_EQ(times.estimate(minus_zero), 2u);

    a.update(zero);
    b.update(minus_zero);
    EXPECT_EQ(a.similarity(b), 1.0);
    c.update(zero);
    d.update(minus_zero);
    EXPECT_EQ(c.get_fingerprint(), d.get_fingerprint());

    Quotient_Filter<TypeParam> quotient(8, 16);
    Compact_Quotient_Filter<TypeParam> compact(8, 16);
    quotient.insert(zero);
    compact.insert(zero);
    EXPECT_TRUE(quotient.contains(minus_zero));
    EXPECT_TRUE(compact.contains(minus_zero));
  }

  TEST(Hash_Of_A_Pair, OfTwoViewsIsThatOfTheirTexts)
  {
    const Words words, copy;
    using Views = std::pair<std::string_view, std::string_view>;
    using Strings = std::pair<std::string, std::string>;
    const Views a(words[3], words[5]), b(copy[3], copy[5]);
    const Strings s(words[3], words[5]);
    EXPECT_EQ(pair_dft_hash_fct(a), pair_dft_hash_fct(b));
    EXPECT_EQ(pair_dft_hash_fct(a), pair_dft_hash_fct(s));
    EXPECT_EQ(pair_snd_hash_fct(a), pair_snd_hash_fct(b));
    EXPECT_EQ(pair_snd_hash_fct(a), pair_snd_hash_fct(s));
    EXPECT_EQ(pair_dft_hash_ptr_fct(a), pair_dft_hash_ptr_fct(s));
    EXPECT_EQ(pair_snd_hash_ptr_fct(a), pair_snd_hash_ptr_fct(s));
  }

  TEST(Table_Of_Views_With_Traits_Of_Their_Own, FindsAnEqualKeyOfOtherCase)
  {
    DynSetHash<Hashed_View> set;
    set.insert(Hashed_View("Foo"));
    EXPECT_TRUE(set.contains(Hashed_View("foo")));
    EXPECT_FALSE(set.contains(Hashed_View("fop")));
  }

  // A function of a key that a table takes as a pointer
  TEST(Table_Of_Views_With_Another_Function, FindsAWordAtAnotherAddress)
  {
    const Words words, copy;
    size_t (*const functions[])(const std::string_view &) =
      {djb_hash<std::string_view>, oat_hash<std::string_view>,
       jsw_hash<std::string_view>};
    for (const auto fct : functions)
      {
        DynSetHash<std::string_view> set(64, fct);
        for (size_t i = 0; i < Words::Num_Words; ++i)
          set.insert(words[i]);
        for (size_t i = 0; i < Words::Num_Words; ++i)
          EXPECT_TRUE(set.contains(copy[i])) << copy[i];
      }
  }
}
