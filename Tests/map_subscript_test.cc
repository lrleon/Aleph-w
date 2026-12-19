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
 * @file map_subscript_test.cc
 * @brief map[key] in every map: the data of the key, which it inserts if it is not there
 */

// HashMap had an operator[] of its own, from a macro that called find()
// without `this`: it did not compile, and it hid that of its table, which
// does what those of the other maps do. One of its constructors called a
// function that does not exist. No test used them, and the first map[key] of
// a DynHashMap was the one of an example of the README.
//
// These tests use map[key] in every map, with each kind of key, and
// instantiate the members of HashMap and HashSet with each table.

#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include <ah-mapping.H>
#include <ahDry.H>
#include <htlist.H>
#include <tpl_array.H>
#include <tpl_dynArray.H>
#include <tpl_dynMapOhash.H>
#include <tpl_dynMapTree.H>
#include <tpl_dynSetHash.H>
#include <tpl_flat_map.H>
#include <tpl_hash.H>

using namespace Aleph;

// All their members, but those that are templates
template struct Aleph::HashMap<std::string, int>;
template struct Aleph::HashMap<int, std::string, MapODhash>;
template struct Aleph::HashMap<int, int, DynMapHash>;
template struct Aleph::HashMap<int, int, DynMapLinHash>;
template struct Aleph::HashSet<std::string>;
template struct Aleph::HashSet<int, ODhashTable>;
template struct Aleph::HashSet<int, DynSetHash>;
template struct Aleph::HashSet<int, DynSetLinHash>;

namespace
{
  // Each one gives a map for a type of key and another of data
  struct On_Bin_Tree { template <class Key, class Data> using Map = DynMapBinTree<Key, Data>; };
  struct On_Avl_Tree { template <class Key, class Data> using Map = DynMapAvlTree<Key, Data>; };
  struct On_Rb_Tree { template <class Key, class Data> using Map = DynMapRbTree<Key, Data>; };
  struct On_Rand_Tree { template <class Key, class Data> using Map = DynMapRandTree<Key, Data>; };
  struct On_Treap { template <class Key, class Data> using Map = DynMapTreap<Key, Data>; };
  struct On_Treap_Rk { template <class Key, class Data> using Map = DynMapTreapRk<Key, Data>; };
  struct On_Splay_Tree { template <class Key, class Data> using Map = DynMapSplayTree<Key, Data>; };
  struct On_Linear_Probing { template <class Key, class Data> using Map = MapOLhash<Key, Data>; };
  struct On_Double_Hashing { template <class Key, class Data> using Map = MapODhash<Key, Data>; };
  struct On_Chaining { template <class Key, class Data> using Map = DynMapHash<Key, Data>; };
  struct On_Linear_Hashing { template <class Key, class Data> using Map = DynMapLinHash<Key, Data>; };
  struct Hash_Map { template <class Key, class Data> using Map = HashMap<Key, Data>; };
  struct Hash_Map_Double_Hashing { template <class Key, class Data> using Map = HashMap<Key, Data, MapODhash>; };
  struct Hash_Map_Chaining { template <class Key, class Data> using Map = HashMap<Key, Data, DynMapHash>; };
  struct Hash_Map_Linear_Hashing { template <class Key, class Data> using Map = HashMap<Key, Data, DynMapLinHash>; };
  struct Mapping { template <class Key, class Data> using Map = AHMapping<Key, Data>; };
  struct Flat_Map { template <class Key, class Data> using Map = FlatMap<Key, Data>; };

  using Kinds = testing::Types<On_Bin_Tree, On_Avl_Tree, On_Rb_Tree, On_Rand_Tree, On_Treap, On_Treap_Rk,
                               On_Splay_Tree, On_Linear_Probing, On_Double_Hashing, On_Chaining, On_Linear_Hashing,
                               Hash_Map, Hash_Map_Double_Hashing, Hash_Map_Chaining, Hash_Map_Linear_Hashing,
                               Mapping, Flat_Map>;
  using Hash_Maps = testing::Types<Hash_Map, Hash_Map_Double_Hashing, Hash_Map_Chaining, Hash_Map_Linear_Hashing>;

  // A map that a program writes with the macro of ahDry.H
  template <typename Key, typename Data> struct Found_Map : DynMapTree<Key, Data>
  {
    Generate_Proxy_Operator(Found_Map);
  };
}  // namespace

template <class Kind> class MapSubscript : public testing::Test
{};

TYPED_TEST_SUITE(MapSubscript, Kinds);

TYPED_TEST(MapSubscript, inserts_a_key_that_is_not_there_with_the_data_by_default)
{
  typename TypeParam::template Map<std::string, int> map;
  const std::string variable = "a variable";
  std::string moved = "one that is moved";
  EXPECT_EQ(map[variable], 0);
  EXPECT_EQ(map["a literal"], 0);
  EXPECT_EQ(map[std::move(moved)], 0);
  EXPECT_EQ(map.size(), 3u);
  EXPECT_EQ(variable, "a variable");
}

TYPED_TEST(MapSubscript, gives_the_data_of_a_key_to_read_it_and_to_change_it)
{
  typename TypeParam::template Map<std::string, int> map;
  map["a"] = 1;
  map["b"] = 2;
  map["a"] += 10;
  const std::string a = "a";
  int & data = map[a];
  EXPECT_EQ(data, 11);
  data = 5;
  EXPECT_EQ(map["a"], 5);
  EXPECT_EQ(map["b"], 2);
  EXPECT_EQ(map.size(), 2u);
}

TYPED_TEST(MapSubscript, counts_with_many_keys)
{
  typename TypeParam::template Map<int, int> map;
  constexpr int n = 2000;
  for (int round = 1; round <= 2; ++round)
    for (int i = 0; i < n; ++i)
      {
        const int key = i * 1237 % n;  // all of them, out of order
        map[key] += key + round;
      }
  EXPECT_EQ(map.size(), size_t(n));
  for (int key = 0; key < n; ++key)
    ASSERT_EQ(map[key], 2 * key + 3) << "key " << key;
  EXPECT_EQ(map.size(), size_t(n));
}

TYPED_TEST(MapSubscript, of_a_constant_map_throws_if_the_key_is_not_there)
{
  using Map = typename TypeParam::template Map<std::string, int>;
  if constexpr (requires(const Map & map, const std::string & key) { map[key]; })
    {
      Map map;
      map["a"] = 1;
      const Map & constant = map;
      const std::string a = "a", b = "b";
      EXPECT_EQ(constant[a], 1);
      EXPECT_EQ(constant["a"], 1);
      EXPECT_THROW((void) constant[b], std::domain_error);
      EXPECT_THROW((void) constant["b"], std::domain_error);
      EXPECT_EQ(map.size(), 1u);
    }
  else
    EXPECT_TRUE((std::is_same_v<TypeParam, Flat_Map>)) << "only FlatMap has none, and at() instead";
}

TEST(GenerateProxyOperator, in_a_class_on_a_template_gives_what_find_gives)
{
  Found_Map<std::string, int> map;
  map.insert("a", 1);
  map["a"] += 1;
  const auto & constant = map;
  EXPECT_EQ(constant["a"], 2);
  EXPECT_THROW((void) map["b"], std::domain_error);
  EXPECT_THROW((void) constant["b"], std::domain_error);
  EXPECT_EQ(map.size(), 1u);
}

template <class Kind> class HashMapFromKeys : public testing::Test
{};

TYPED_TEST_SUITE(HashMapFromKeys, Hash_Maps);

TYPED_TEST(HashMapFromKeys, pairs_each_key_with_the_data_in_its_place)
{
  using Map = typename TypeParam::template Map<int, std::string>;
  const DynList<int> list = {3, 1, 2};
  const Array<int> array = {3, 1, 2};
  const DynArray<int> dynarray = {3, 1, 2};
  for (const Map & map : {Map(list, {"three", "one", "two"}), Map(array, {"three", "one", "two"}),
                          Map(dynarray, {"three", "one", "two"}), Map({3, 1, 2}, {"three", "one", "two"})})
    {
      EXPECT_EQ(map.size(), 3u);
      EXPECT_EQ(map[1], "one");
      EXPECT_EQ(map[2], "two");
      EXPECT_EQ(map[3], "three");
    }
}

TYPED_TEST(HashMapFromKeys, keeps_the_first_data_of_a_key_that_is_repeated)
{
  using Map = typename TypeParam::template Map<int, int>;
  const DynList<int> keys = {1, 2, 1};
  for (const Map & map : {Map(keys, {10, 20, 30}), Map({1, 2, 1}, {10, 20, 30})})
    {
      EXPECT_EQ(map.size(), 2u);
      EXPECT_EQ(map[1], 10);
      EXPECT_EQ(map[2], 20);
    }
}

TYPED_TEST(HashMapFromKeys, throws_if_there_are_not_as_many_data)
{
  using Map = typename TypeParam::template Map<int, int>;
  const DynList<int> keys = {1, 2, 3}, none;
  EXPECT_THROW(Map(keys, {1, 2}), std::range_error);
  EXPECT_THROW(Map(keys, {1, 2, 3, 4}), std::range_error);
  EXPECT_THROW(Map(none, {1}), std::range_error);
  EXPECT_TRUE(Map(none, {}).is_empty());
}
