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
 * @file noexcept_allocation_test.cc
 * @brief What a container declares noexcept does not allocate
 */

// A function that is noexcept and allocates ends the program when there is
// no memory, where it should throw std::bad_alloc. The moves of several
// containers did: they built something for the container that they moved
// from, as the lists of a hash table of its capacity, the array of a
// FixedQueue of the default one, or a header node, whose item is built by
// default; and the hash functions of the maps were a std::bind, which a
// std::function keeps in the heap and copies there.
//
// These tests build, move, move assign and swap each container, with
// three kinds of item, and count the allocations of what is noexcept:
// there must be none. The items are an int; one whose default
// construction allocates and whose move does not; and one that, besides,
// has no move, as a class of before C++11 with a copy written by hand, so
// that moving it copies it, which allocates. And the container that was
// moved from must take items again, unless it is one of a fixed capacity,
// which a move leaves without array.
//
// The allocations are those of operator new, which allocation_failure.H
// replaces. Those of malloc() are not counted: the directory of a
// DynArray, which it makes when it first writes, and no more when it is
// built, so that the move of a DynSetLinHash, which builds a linear table,
// takes none. The last test looks at the heap of malloc(), where it can
// be seen. The generator of random numbers of Treap, Treap_Rk and
// Rand_Tree is inside the tree, and takes memory of malloc() only when it
// is asked for the Mersenne Twister: random_structures_test looks at the
// heap of malloc() when each randomized structure is built and moved.

#include <gtest/gtest.h>

#include "allocation_failure.H"

#include <ah-mapping.H>
#include <bitArray.H>
#include <htlist.H>
#include <tpl_array.H>
#include <tpl_arrayHeap.H>
#include <tpl_arrayQueue.H>
#include <tpl_arrayStack.H>
#include <tpl_avl.H>
#include <tpl_avlRk.H>
#include <tpl_binTree.H>
#include <tpl_dynArray.H>
#include <tpl_dynArrayHeap.H>
#include <tpl_dynBinHeap.H>
#include <tpl_dynDlist.H>
#include <tpl_dynLhash.H>
#include <tpl_dynListQueue.H>
#include <tpl_dynListStack.H>
#include <tpl_dynMapOhash.H>
#include <tpl_dynMapTree.H>
#include <tpl_dynMat.H>
#include <tpl_dynSetHash.H>
#include <tpl_dynSetTree.H>
#include <tpl_dynSkipList.H>
#include <tpl_flat_map.H>
#include <tpl_flat_set.H>
#include <tpl_graph.H>
#include <tpl_hRbTree.H>
#include <tpl_hRbTreeRk.H>
#include <tpl_hash.H>
#include <tpl_memArray.H>
#include <tpl_multi_polynomial.H>
#include <tpl_odhash.H>
#include <tpl_olhash.H>
#include <tpl_rand_tree.H>
#include <tpl_random_queue.H>
#include <tpl_rb_tree.H>
#include <tpl_rbRk.H>
#include <tpl_small_vector.H>
#include <tpl_splay_tree.H>
#include <tpl_splay_treeRk.H>
#include <tpl_tdRbTree.H>
#include <tpl_tdRbTreeRk.H>
#include <tpl_treap.H>
#include <tpl_treapRk.H>

#include <array>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

// The heap of malloc() is looked at where glibc reports it and no
// sanitizer replaces malloc()
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#  define TEST_UNDER_A_SANITIZER 1
#elif defined(__has_feature)
#  if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || \
      __has_feature(memory_sanitizer)
#    define TEST_UNDER_A_SANITIZER 1
#  endif
#endif
#ifndef TEST_UNDER_A_SANITIZER
#  define TEST_UNDER_A_SANITIZER 0
#endif

#define TEST_SEES_THE_HEAP 0
#if defined(__GLIBC__) && !TEST_UNDER_A_SANITIZER
#  if __GLIBC_PREREQ(2, 33)
#    include <malloc.h>
#    undef TEST_SEES_THE_HEAP
#    define TEST_SEES_THE_HEAP 1
#  endif
#endif

using namespace Aleph;

namespace
{
  // An item whose default construction allocates, as that of an Array
  // does: it keeps its number in the heap. Its move takes the number, so
  // it does not allocate, and leaves the other item without one
  struct Allocating
  {
    std::unique_ptr<int> number;

    Allocating() : number(new int(-1)) {}

    Allocating(const int i) : number(new int(i)) {}

    Allocating(const Allocating & o) : number(new int(o.value())) {}

    Allocating(Allocating &&) noexcept = default;

    Allocating & operator = (const Allocating & o)
    {
      number.reset(new int(o.value()));
      return *this;
    }

    Allocating & operator = (Allocating &&) noexcept = default;

    int value() const noexcept { return number == nullptr ? -2 : *number; }

    bool operator < (const Allocating & o) const noexcept { return value() < o.value(); }

    bool operator == (const Allocating & o) const noexcept { return value() == o.value(); }
  };

  // An item as Allocating, of a class of before C++11: with a copy written
  // by hand and no move, so that moving it copies it, which allocates.
  // What moves or swaps such items allocates, and must not be noexcept;
  // what moves a container of them must move none
  struct Without_Move
  {
    std::unique_ptr<int> number;

    Without_Move() : number(new int(-1)) {}

    Without_Move(const int i) : number(new int(i)) {}

    Without_Move(const Without_Move & o) : number(new int(o.value())) {}

    Without_Move & operator = (const Without_Move & o)
    {
      number.reset(new int(o.value()));
      return *this;
    }

    int value() const noexcept { return *number; }

    bool operator < (const Without_Move & o) const noexcept { return value() < o.value(); }

    bool operator == (const Without_Move & o) const noexcept { return value() == o.value(); }
  };

  // The hash of the tables of Aleph, which they find by the namespace
  size_t aleph_hash_value(const Allocating & a) noexcept
  {
    return static_cast<size_t>(a.value()) * 40503u;
  }

  size_t aleph_hash_value(const Without_Move & a) noexcept
  {
    return static_cast<size_t>(a.value()) * 40503u;
  }

  // Another hash function of the keys of a map
  size_t another_hash(const int & k) noexcept
  {
    return static_cast<size_t>(k) * 40503u + 7;
  }

  // What a check leaves out, where the code gives the reason
  struct Leaving_Out
  {
    bool use_after_move = false;  // a fixed capacity: no array after a move
  };

  constexpr Leaving_Out nothing{};
  constexpr Leaving_Out its_use_after_a_move{true};

  template <class C>
  constexpr bool nothrow_swap =
    requires (C & a, C & b) { { a.swap(b) } noexcept; };

  // Builds, moves, move assigns and swaps containers of type C, which
  // fill(c, from) fills with three items, from the number `from`; what is
  // noexcept among them must not allocate. Then the container that the
  // move left takes items again
  template <class C, class Fill>
  void expect_that_what_is_noexcept_does_not_allocate(const char * name, Fill fill,
                                                      const Leaving_Out out = nothing)
  {
    SCOPED_TRACE(name);

    if (std::is_nothrow_default_constructible_v<C>)
      {
        std::optional<C> built;
        const size_t before = allocations;
        built.emplace();
        EXPECT_EQ(allocations - before, 0u) << "its default construction";
      }

    C source;
    fill(source, 0);
    if (std::is_nothrow_move_constructible_v<C>)
      {
        std::optional<C> target;
        const size_t before = allocations;
        target.emplace(std::move(source));
        EXPECT_EQ(allocations - before, 0u) << "its move construction";
        if (not out.use_after_move)
          {
            fill(source, 10); // the moved-from one takes items
            fill(*target, 20); // and so does the one that took them
          }
      }

    if (std::is_nothrow_move_assignable_v<C>)
      {
        C from, to;
        fill(from, 0);
        fill(to, 30);
        const size_t before = allocations;
        to = std::move(from);
        EXPECT_EQ(allocations - before, 0u) << "its move assignment";
        if (not out.use_after_move)
          {
            fill(from, 40); // the one that was moved from takes items
            fill(to, 50);   // and so does the one that took them
          }
      }

    if constexpr (nothrow_swap<C>)
      {
        C a, b;
        fill(a, 0);
        const size_t before = allocations;
        a.swap(b);
        EXPECT_EQ(allocations - before, 0u) << "its swap";
      }
  }

  // The ways of filling a container with the items 0, 1 and 2 from `from`
  template <class T>
  struct With
  {
    static T item(const int i) { return T(i); }

    static constexpr auto append = [] (auto & c, const int from)
      {
        for (int i = from; i < from + 3; ++i)
          (void) c.append(item(i));
      };

    static constexpr auto insert = [] (auto & c, const int from)
      {
        for (int i = from; i < from + 3; ++i)
          (void) c.insert(item(i));
      };

    static constexpr auto push = [] (auto & c, const int from)
      {
        for (int i = from; i < from + 3; ++i)
          (void) c.push(item(i));
      };

    static constexpr auto put = [] (auto & c, const int from)
      {
        for (int i = from; i < from + 3; ++i)
          (void) c.put(item(i));
      };

    static constexpr auto push_back = [] (auto & c, const int from)
      {
        for (int i = from; i < from + 3; ++i)
          c.push_back(item(i));
      };

    // a map from int to T
    static constexpr auto insert_value = [] (auto & c, const int from)
      {
        for (int i = from; i < from + 3; ++i)
          (void) c.insert(i, item(i));
      };

    // a map from T to int
    static constexpr auto insert_key = [] (auto & c, const int from)
      {
        for (int i = from; i < from + 3; ++i)
          (void) c.insert(item(i), i);
      };

    static constexpr auto insert_node = [] (auto & g, const int from)
      {
        for (int i = from; i < from + 3; ++i)
          (void) g.insert_node(item(i));
      };

    static constexpr auto write = [] (auto & m, const int from)
      {
        m.set_dimension(2, 2);
        m.write(0, 1, item(from));
      };
  };

  // The lists, the arrays, the stacks, the queues and the heaps of T
  template <class T>
  void check_the_sequences(const std::string & of)
  {
    auto name = [&of] (const char * container) { return container + ("<" + of + ">"); };
    const auto w = With<T>();
    // two macros, and not one with __VA_OPT__, which the preprocessor of
    // MSVC does not take
# define CHECK(Container, how)                                               \
    expect_that_what_is_noexcept_does_not_allocate<Container<T>>             \
      (name(#Container).c_str(), w.how)
# define CHECK_FIXED(Container, how)                                         \
    expect_that_what_is_noexcept_does_not_allocate<Container<T>>             \
      (name(#Container).c_str(), w.how, its_use_after_a_move)

    CHECK(DynList, append);
    CHECK(DynDlist, append);
    CHECK(DynListStack, push);
    CHECK(DynListQueue, put);
    CHECK(ArrayStack, push);
    CHECK(ArrayQueue, put);
    CHECK_FIXED(FixedStack, push);
    CHECK_FIXED(FixedQueue, put);
    CHECK(DynArray, append);
    CHECK(Array, append);
    CHECK(MemArray, append);
    CHECK(DynArrayHeap, insert);
    CHECK_FIXED(ArrayHeap, insert);
    CHECK(DynBinHeap, insert);
    CHECK(DynSkipList, insert);
    CHECK(FlatSet, insert);
    CHECK(Random_Set, put);
    CHECK(DynMatrix, write);
# undef CHECK
# undef CHECK_FIXED
    expect_that_what_is_noexcept_does_not_allocate<SmallVector<T, 4>>
      (name("SmallVector").c_str(), w.push_back);
    expect_that_what_is_noexcept_does_not_allocate<FlatMap<int, T>>
      (name("FlatMap<int, ").c_str(), w.insert_value);
  }

  // The sets and the maps of T on each tree, and the mapping, which keeps
  // a map. The move of a set moves its tree, whose header nodes take the
  // keys of those of the other tree when building one by default may
  // throw: with a key whose default construction allocates and whose move
  // does not, it is noexcept and allocates nothing. With a key that has no
  // move, the header nodes are built by default, which allocates, and the
  // move is not noexcept, on every tree with such nodes
  template <class T>
  void check_the_trees(const std::string & of)
  {
    auto name = [&of] (const char * tree) { return "DynSetTree<" + of + ", " + tree + ">"; };
    const auto w = With<T>();
# define CHECK(Tree)                                                         \
    expect_that_what_is_noexcept_does_not_allocate<DynSetTree<T, Tree>>      \
      (name(#Tree).c_str(), w.insert);                                       \
    expect_that_what_is_noexcept_does_not_allocate<DynMapTree<int, T, Tree>> \
      (("DynMapTree<int, " + of + ", " #Tree ">").c_str(), w.insert_value)

    CHECK(BinTree);
    CHECK(Avl_Tree);
    CHECK(Avl_Tree_Rk);
    CHECK(Rb_Tree);
    CHECK(Rb_Tree_Rk);
    CHECK(HtdRbTree);
    CHECK(HtdRbTreeRk);
    CHECK(TdRbTree);
    CHECK(TdRbTreeRk);
    CHECK(Splay_Tree);
    CHECK(Splay_Tree_Rk);
    CHECK(Treap);
    CHECK(Treap_Rk);
    CHECK(Rand_Tree);
# undef CHECK
    expect_that_what_is_noexcept_does_not_allocate<DynMapTree<T, int>>
      (("DynMapTree<" + of + ", int>").c_str(), w.insert_key);
    expect_that_what_is_noexcept_does_not_allocate<AHMapping<int, T>>
      (("AHMapping<int, " + of + ">").c_str(), w.insert_value);
  }

  // The sets and the maps of T on each hash table. The move of a linear
  // one builds a table for the one that it moves from: its DynArray makes
  // no directory until it writes, and the header of a list holds no key,
  // so that it builds no item and allocates nothing, with every item
  template <class T>
  void check_the_hash_tables(const std::string & of)
  {
    const auto w = With<T>();
    const Leaving_Out linear = nothing;
# define CHECK_SET(Set, out)                                                 \
    expect_that_what_is_noexcept_does_not_allocate<Set<T>>                   \
      ((std::string(#Set "<") + of + ">").c_str(), w.insert, out)
# define CHECK_MAP(Map, out)                                                 \
    expect_that_what_is_noexcept_does_not_allocate<Map<int, T>>              \
      ((std::string(#Map "<int, ") + of + ">").c_str(), w.insert_value, out);\
    expect_that_what_is_noexcept_does_not_allocate<Map<T, int>>              \
      ((std::string(#Map "<") + of + ", int>").c_str(), w.insert_key, out)

    CHECK_SET(DynSetLhash, nothing);
    CHECK_SET(DynSetHash, nothing);
    CHECK_SET(DynSetLinHash, linear);
    CHECK_SET(SetODhash, nothing);
    CHECK_SET(SetOLhash, nothing);
    CHECK_SET(HashSet, nothing);
    CHECK_MAP(DynMapHash, nothing);
    CHECK_MAP(DynMapLinHash, linear);
    CHECK_MAP(MapODhash, nothing);
    CHECK_MAP(MapOLhash, nothing);
    CHECK_MAP(HashMap, nothing);
    CHECK_MAP(DynLhashTable, nothing);
# undef CHECK_SET
# undef CHECK_MAP
  }
}

// The tests need the operator new of allocation_failure.H
struct NoexceptAllocation : public ::testing::Test
{
  void SetUp() override
  {
    if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
      GTEST_SKIP() << "ThreadSanitizer provides the allocation functions";
  }
};

TEST_F(NoexceptAllocation, TheItemAllocatesWhenItIsBuiltByDefaultAndNotWhenItMoves)
{
  ASSERT_FALSE(std::is_nothrow_default_constructible_v<Allocating>);
  ASSERT_TRUE(std::is_nothrow_move_constructible_v<Allocating>);

  size_t before = allocations;
  Allocating a;
  EXPECT_EQ(allocations - before, 1u);

  before = allocations;
  const Allocating b(std::move(a));
  EXPECT_EQ(allocations - before, 0u);
  EXPECT_EQ(b.value(), -1);
}

// The third item is what it must be: built by default, copied and moved,
// it allocates, and neither its move nor its swap is noexcept
TEST_F(NoexceptAllocation, TheItemWithoutMoveAllocatesWhenItIsMoved)
{
  ASSERT_FALSE(std::is_nothrow_default_constructible_v<Without_Move>);
  ASSERT_FALSE(std::is_nothrow_move_constructible_v<Without_Move>);
  ASSERT_FALSE(std::is_nothrow_swappable_v<Without_Move>);

  size_t before = allocations;
  Without_Move a(7);
  EXPECT_EQ(allocations - before, 1u);

  before = allocations;
  const Without_Move b(std::move(a));
  EXPECT_EQ(allocations - before, 1u);
  EXPECT_EQ(b.value(), 7);
  EXPECT_EQ(a.value(), 7);
}

TEST_F(NoexceptAllocation, Sequences)
{
  check_the_sequences<int>("int");
  check_the_sequences<Allocating>("Allocating");
  check_the_sequences<Without_Move>("Without_Move");
  expect_that_what_is_noexcept_does_not_allocate<BitArray>
    ("BitArray", [] (BitArray & b, const int) { b.push(1); b.push(0); });
}

TEST_F(NoexceptAllocation, SetsAndMapsOnTrees)
{
  check_the_trees<int>("int");
  check_the_trees<Allocating>("Allocating");
  check_the_trees<Without_Move>("Without_Move");

  // the keys of the map of a polynomial of several variables are arrays,
  // whose default construction allocates
  expect_that_what_is_noexcept_does_not_allocate<MultiPolynomial>
    ("MultiPolynomial", [] (MultiPolynomial & p, const int from)
     {
       p = MultiPolynomial(2, 1.0 + from);
     });
}

// The keys and the values that the checks above take are what they must
// be: the move of a set of int is noexcept, and so it is checked; so is
// the one of a set of the item that allocates when it is built by default
// and not when it moves, which said that it may throw until 7.9.0; and
// the one of a set of the item without a move is not, on a tree with
// header nodes, and it is noexcept on the one without them
TEST_F(NoexceptAllocation, TheMovesOfTheSetsOnTreesThatAreChecked)
{
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<DynSetTree<int>>);
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapTree<int, int>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<AHMapping<int, int>>));
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<DynSetTree<Allocating>>);
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapTree<int, Allocating>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapTree<Allocating, int>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<AHMapping<int, Allocating>>));
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<MultiPolynomial>);
  EXPECT_FALSE(std::is_nothrow_move_constructible_v<DynSetTree<Without_Move>>);
  EXPECT_FALSE((std::is_nothrow_move_constructible_v<DynMapTree<int, Without_Move>>));
  EXPECT_FALSE((std::is_nothrow_move_constructible_v<DynMapTree<Without_Move, int>>));
  EXPECT_FALSE((std::is_nothrow_move_constructible_v<AHMapping<int, Without_Move>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynSetTree<Without_Move, Splay_Tree_Rk>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynSetTree<Without_Move, Rand_Tree>>));
}

TEST_F(NoexceptAllocation, SetsAndMapsOnHashTables)
{
  check_the_hash_tables<int>("int");
  check_the_hash_tables<Allocating>("Allocating");
  check_the_hash_tables<Without_Move>("Without_Move");
}

// The moves of the linear tables are noexcept with every item, and are
// checked above: they allocated, and with the item without a move their
// move assignment did too, for the swap of the default values of the two
// arrays. The set of random draws keeps its items in a DynArray: its move
// follows that of the array, and its move assignment, which swaps the
// default values of two arrays, says that it may throw with an item whose
// swap may; it was noexcept without a condition, and allocated
TEST_F(NoexceptAllocation, TheMovesOfTheLinearTablesAndOfTheRandomSetThatAreChecked)
{
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<DynSetLinHash<int>>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<DynSetLinHash<Allocating>>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<DynSetLinHash<Without_Move>>);
  EXPECT_TRUE(std::is_nothrow_move_assignable_v<DynSetLinHash<Without_Move>>);
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapLinHash<int, Without_Move>>));
  EXPECT_TRUE((std::is_nothrow_move_assignable_v<DynMapLinHash<Without_Move, int>>));

  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Random_Set<int>>);
  EXPECT_TRUE(std::is_nothrow_move_assignable_v<Random_Set<int>>);
  EXPECT_FALSE(std::is_nothrow_move_constructible_v<Random_Set<Allocating>>);
  EXPECT_TRUE(std::is_nothrow_move_assignable_v<Random_Set<Allocating>>);
  EXPECT_FALSE(std::is_nothrow_move_constructible_v<Random_Set<Without_Move>>);
  EXPECT_FALSE(std::is_nothrow_move_assignable_v<Random_Set<Without_Move>>);
}

// A map that took another hash function of the keys keeps it as the one
// that it was built with: in the buffer of the std::function of its table
TEST_F(NoexceptAllocation, AMapThatTookAnotherHashFunctionMovesWithoutAllocating)
{
  const auto fill = [] (auto & m, const int from)
    {
      m.set_hash_fct(another_hash);
      for (int i = from; i < from + 3; ++i)
        (void) m.insert(i, i);
    };
  expect_that_what_is_noexcept_does_not_allocate<DynMapHash<int, int>>
    ("DynMapHash<int, int> after set_hash_fct()", fill);
}

namespace
{
  // A hash function with 128 bytes of state: it does not fit in the buffer
  // of a std::function, which keeps it in the heap and allocates to copy it
  struct Large_Hash
  {
    std::array<size_t, 16> salt{};

    size_t operator () (const int & k) const noexcept
    {
      return static_cast<size_t>(k) * 40503u + salt[0];
    }
  };
}

// The move assignment of a table of chained lists copies no hash function:
// the two tables swap them. So it allocates nothing even with a hash
// function whose copy allocates. The move constructor copies it, so that
// the table that it moves from keeps it: with such a function it
// allocates, in a constructor that is noexcept
TEST_F(NoexceptAllocation, AMoveAssignmentOfATableOfChainedListsCopiesNoHashFunction)
{
  using Fct = std::function<size_t(const int &)>;
  {
    const Fct large{Large_Hash()};
    const size_t before = allocations;
    const Fct copy(large);
    ASSERT_GT(allocations - before, 0u) << "the hash function of this test must not fit";
  }

  LhashTable<int> from(101), to(101);
  from.set_hash_fct(Fct(Large_Hash()));
  to.set_hash_fct(Fct(Large_Hash()));
  for (int i = 0; i < 3; ++i)
    ASSERT_NE(from.insert(new LhashBucket<int>(i)), nullptr);
  size_t before = allocations;
  to = std::move(from);
  EXPECT_EQ(allocations - before, 0u) << "the move assignment of LhashTable";
  EXPECT_NE(to.search(1), nullptr);
  ASSERT_NE(from.insert(new LhashBucket<int>(9)), nullptr); // it goes on
  EXPECT_NE(from.search(9), nullptr);

  DynSetLhash<int> set_from, set_to;
  set_from.set_hash_fct(Fct(Large_Hash()));
  set_to.set_hash_fct(Fct(Large_Hash()));
  for (int i = 0; i < 3; ++i)
    ASSERT_NE(set_from.insert(i), nullptr);
  before = allocations;
  set_to = std::move(set_from);
  EXPECT_EQ(allocations - before, 0u) << "the move assignment of DynSetLhash";
  EXPECT_TRUE(set_to.contains(1));
  ASSERT_NE(set_from.insert(9), nullptr);
  EXPECT_TRUE(set_from.contains(9));
}

TEST_F(NoexceptAllocation, Graphs)
{
  using Node = Graph_Node<Allocating>;
  using Arc = Graph_Arc<int>;
  const auto w = With<Allocating>();
  expect_that_what_is_noexcept_does_not_allocate<List_Graph<Node, Arc>>("List_Graph", w.insert_node);
  expect_that_what_is_noexcept_does_not_allocate<List_Digraph<Node, Arc>>("List_Digraph", w.insert_node);
}

#if TEST_SEES_THE_HEAP
namespace
{
  // The bytes of malloc() in use, those of operator new included
  size_t heap_in_use()
  {
    const struct mallinfo2 m = mallinfo2();
    return m.uordblks + m.hblkhd;
  }

  // malloc() keeps the small blocks that a thread frees in a cache of the
  // thread, of some seven blocks of each size up to about a kilobyte, and
  // counts them as in use: a block that is taken from that cache does not
  // change the bytes in use, so that the heap would not show the directory
  // of a DynArray, of 512 bytes, once another one was freed. While one of
  // these lives, it holds eight blocks of each of those sizes, taken from
  // the cache first: the cache is empty, and a block that is allocated
  // shows. Its pointers are volatile: an optimizer drops a malloc() whose
  // block is only freed
  class Empty_Thread_Cache
  {
    static constexpr size_t Largest = 1040, Step = 16, Of_Each = 8;

    void * volatile held[(Largest / Step) * Of_Each];

  public:
    Empty_Thread_Cache() noexcept
    {
      size_t i = 0;
      for (size_t size = Step; size <= Largest; size += Step)
        for (size_t k = 0; k < Of_Each; ++k)
          held[i++] = std::malloc(size - 8);
    }

    ~Empty_Thread_Cache()
    {
      for (void * block : held)
        std::free(block);
    }

    Empty_Thread_Cache(const Empty_Thread_Cache &) = delete;
    Empty_Thread_Cache & operator = (const Empty_Thread_Cache &) = delete;
  };

  // What building a container by default, and then moving it twice, take
  // of the heap of malloc(), in bytes: {built, after the two moves}
  template <class C>
  std::pair<long, long> heap_taken_by()
  {
    const Empty_Thread_Cache no_cache;
    const size_t before = heap_in_use();
    const auto since = [before]
      {
        return static_cast<long>(heap_in_use()) - static_cast<long>(before);
      };
    std::optional<C> a, b, c;
    a.emplace();
    const long built = since();
    if constexpr (std::is_move_constructible_v<C>)
      {
        b.emplace(std::move(*a));
        c.emplace(std::move(*b));
      }
    return {built, since()};
  }

  template <class C>
  void expect_no_memory_of_malloc(const char * name)
  {
    const auto [built, moved] = heap_taken_by<C>();
    EXPECT_EQ(built, 0) << name << ", built by default";
    EXPECT_EQ(moved, 0) << name << ", moved twice";
  }
}
#endif

// The size of a BitArray goes with its bytes. A copy assignment took the
// size first: when the copy of the bytes had no memory, the array was left
// with its bytes and with the size of the other, and read bits that it did
// not have. Each allocation of the copy fails here: that of the segment
// and that of each of its three blocks
TEST_F(NoexceptAllocation, ABitArrayWhoseCopyAssignmentHasNoMemoryIsAsItWas)
{
  BitArray small(10);
  for (size_t i = 0; i < 10; i += 3)
    small.write_bit(i, 1);
  const BitArray before(small);
  BitArray large(70000);
  for (size_t i = 0; i < 70000; i += 7)
    large.write_bit(i, 1);

  size_t failures = 0;
  for (size_t n = 1; ; ++n)
    {
      ASSERT_LE(n, 10u) << "the assignment never has memory";
      bool threw = false;
      {
        const Fail_At fail(n);
        try
          {
            small = large;
          }
        catch (const std::bad_alloc &)
          {
            threw = true;
          }
      }
      if (not threw)
        break;
      ++failures;
      ASSERT_EQ(small.size(), 10u) << "after the allocation " << n << " failed";
      ASSERT_TRUE(small == before) << "after the allocation " << n << " failed";
    }
  EXPECT_EQ(failures, 4u);
  EXPECT_TRUE(small == large);
}

// The union took its size first, and then its memory, block by block, while
// it changed the bits: without memory for one of them, the array was left
// with the new size, or with a part of the union. Each allocation fails
// here, with an array that grows and with one of the same size or longer
// whose bytes, or some of them, have no memory yet
TEST_F(NoexceptAllocation, ABitArrayWhoseUnionHasNoMemoryIsAsItWas)
{
  struct Case
  {
    const char * name;
    size_t size;          // of the array
    size_t written;       // the bits of it that are written, from the first one
    size_t other_size;    // of the other array
    size_t other_from;    // where its bits with a 1 start,
    size_t other_to;      // and where they end
    size_t allocations;   // of the union: the blocks, and a segment if there is none
  };
  const auto check = [] (const Case & c)
    {
      SCOPED_TRACE(c.name);
      const auto array = [&c] ()
        {
          BitArray a(c.size);
          for (size_t i = 0; i < c.written; i += 3)
            a.write_bit(i, 1);
          return a;
        };
      const BitArray before = array();
      BitArray other(c.other_size);
      for (size_t i = c.other_from; i < c.other_to; i += 7)
        other.write_bit(i, 1);

      size_t failures = 0;
      for (bool threw = true; threw; )
        {
          ASSERT_LE(failures, c.allocations) << "the union never has memory";
          BitArray a = array();
          threw = false;
          {
            const Fail_At fail(failures + 1);
            try
              {
                a |= other;
              }
            catch (const std::bad_alloc &)
              {
                threw = true;
              }
          }
          if (threw)
            {
              ++failures;
              ASSERT_EQ(a.size(), c.size) << "after the allocation " << failures << " failed";
              ASSERT_TRUE(a == before) << "after the allocation " << failures << " failed";
              a |= other; // and it can be done again
            }
          ASSERT_EQ(a.size(), std::max(c.size, c.other_size));
          for (size_t i = 0; i < a.size(); ++i)
            ASSERT_EQ(a.read_bit(i), (i < c.written and i % 3 == 0)
                                     or (i >= c.other_from and i < c.other_to and (i - c.other_from) % 7 == 0))
              << "bit " << i;
        }
      EXPECT_EQ(failures, c.allocations);
    };

  check({"an empty one, with a longer one", 0, 0, 70000, 0, 70000, 4});
  check({"a short one, with a longer one", 10, 10, 70000, 0, 70000, 2});
  check({"a short one, with the last bit of a longer one", 10, 10, 70000, 69999, 70000, 1});
  check({"an empty one, with a longer one that ends in zeros", 0, 0, 70000, 0, 100, 3});
  check({"a short one, with a longer one that ends in zeros", 10, 10, 70000, 0, 100, 1});
  check({"a short one, with a longer one of zeros", 10, 10, 70000, 0, 0, 1});
  check({"one without memory", 70000, 0, 70000, 0, 70000, 4});
  check({"one with memory for its first bits", 70000, 10, 70000, 0, 70000, 2});
  check({"a longer one without memory", 100000, 0, 40000, 0, 40000, 3});
}

// Bits that are 0 in the two arrays take no memory, though the other has it
TEST_F(NoexceptAllocation, TheUnionOfABitArrayTakesMemoryOnlyForItsOnes)
{
  BitArray a(70000);
  BitArray zeros(70000, 0);
  size_t before = allocations;
  a |= zeros;
  EXPECT_EQ(allocations - before, 0u);

  zeros.write_bit(40000, 1);
  before = allocations;
  a |= zeros;
  EXPECT_EQ(allocations - before, 2u) << "a segment and the block of the bit";
  EXPECT_EQ(a.read_bit(40000), 1);
  EXPECT_EQ(a.count_ones(), 1u);
}

// A DynArray makes its directory, a block of malloc(), when it first
// writes: building one, and what keeps one, takes no memory, and neither
// does moving it. A linear hash table keeps its lists in a DynArray, and
// the move of a DynSetLinHash builds a table: it took a directory, inside
// a move that is noexcept, which the counts of operator new did not see
TEST_F(NoexceptAllocation, WhatKeepsADynArrayTakesNoMemoryUntilItWrites)
{
#if TEST_SEES_THE_HEAP
  // The heap must show a block of the size of a directory once the cache
  // of the thread is empty: else the checks below would see nothing. A
  // cache that holds more blocks than Empty_Thread_Cache takes, as with
  // GLIBC_TUNABLES=glibc.malloc.tcache_count=16, may hide it: the test is
  // then skipped. The pointer to the block is volatile, as those of
  // Empty_Thread_Cache: with optimizations, a malloc() whose block is only
  // freed was dropped, and the heap showed nothing
  {
    const Empty_Thread_Cache no_cache;
    const size_t before = heap_in_use();
    void * volatile block = std::malloc(512);
    const bool shows = heap_in_use() > before;
    std::free(block);
    if (not shows)
      GTEST_SKIP() << "the heap does not show a block of 512 bytes";
  }

  expect_no_memory_of_malloc<DynArray<int>>("DynArray<int>");
  expect_no_memory_of_malloc<DynArrayHeap<int>>("DynArrayHeap<int>");
  expect_no_memory_of_malloc<Random_Set<int>>("Random_Set<int>");
  expect_no_memory_of_malloc<BitArray>("BitArray");
  expect_no_memory_of_malloc<LinearHashTable<int>>("LinearHashTable<int>");
  expect_no_memory_of_malloc<DynSetLinHash<int>>("DynSetLinHash<int>");
  expect_no_memory_of_malloc<DynSetLinHash<std::string>>("DynSetLinHash<std::string>");
  expect_no_memory_of_malloc<DynMapLinHash<int, int>>("DynMapLinHash<int, int>");

  // and the heap shows the directory that the first write of an array
  // takes
  {
    DynArray<int> array;
    const Empty_Thread_Cache no_cache;
    const size_t before = heap_in_use();
    (void) array.exist(0); // a reader makes no directory
    EXPECT_EQ(heap_in_use(), before);
    {
      const DynArray<int> copy(array); // nor the copy of one that has none
      EXPECT_EQ(heap_in_use(), before);
    }
    array.touch(0) = 1;
    EXPECT_GT(heap_in_use(), before);
  }
#else
  GTEST_SKIP() << "the heap of malloc() cannot be looked at here";
#endif
}
