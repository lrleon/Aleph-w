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

/** @file noexcept_construction_test.cc
    @brief The `noexcept` of the constructions, moves and swaps that build,
    copy, move or swap a type of the user follows that type.

    The Coverity Scan of 7.7.3 found constructors of the trees, of the
    buckets of the open hash tables and the sifts of DynArrayHeap declared
    `noexcept` without a condition, though they build the key of a header
    node, copy the comparison or call it: an exception of the user there
    ended the program (`std::terminate()`). This test checks the pattern on
    every tree, so that a new tree, or a constructor added to one, that
    repeats it fails here: with keys and comparisons that cannot throw, the
    operations are `noexcept`; with a key whose default construction may
    throw, or a comparison whose copy, move or swap may throw, they are not,
    and what the user type throws reaches the caller.

    The splay trees keep their operations `noexcept` on purpose (see
    tpl_splay_tree.H); their constructors follow the pattern.

    The Coverity Scan of 7.8.0 found the pattern one level up: the move of
    a DynSetTree, `noexcept`, built an empty tree for the set that it moved
    from, so that it stayed usable, and with it a key and a comparison by
    default. Since 7.9.0 the move of a tree builds nothing that it can take
    from the other tree: the key of a header node is that of the same
    header node of the other tree, moved, when building one by default may
    throw, and the comparison is a copy of that of the other tree. A set
    moves its tree, and a DynMapTree and an AHMapping move their set. The
    tests of the trees, the sets and the maps below check, on every tree,
    what a move still builds, and that its `noexcept` follows that.
*/

# include <cstddef>
# include <memory>
# include <stdexcept>
# include <string>
# include <type_traits>
# include <utility>

# include <gtest/gtest.h>

# include <ah-mapping.H>
# include <htlist.H>
# include <tpl_array.H>
# include <tpl_avl.H>
# include <tpl_avlRk.H>
# include <tpl_binTree.H>
# include <tpl_dynArrayHeap.H>
# include <tpl_dynMapTree.H>
# include <tpl_dynSetTree.H>
# include <tpl_hRbTree.H>
# include <tpl_hRbTreeRk.H>
# include <tpl_odhash.H>
# include <tpl_olhash.H>
# include <tpl_rand_tree.H>
# include <tpl_rbRk.H>
# include <tpl_rb_tree.H>
# include <tpl_splay_tree.H>
# include <tpl_splay_treeRk.H>
# include <tpl_tdRbTree.H>
# include <tpl_tdRbTreeRk.H>
# include <tpl_treap.H>
# include <tpl_treapRk.H>

using namespace Aleph;

namespace
{
  // What a type of the user throws when the test asks it to
  struct Asked_Failure : std::runtime_error
  {
    Asked_Failure() : std::runtime_error("an operation of the user failed") {}
  };

  // How many of the operations below that may throw still succeed before
  // one throws; negative, none throws
  long countdown = -1;

  void maybe_fail()
  {
    if (countdown == 0)
      throw Asked_Failure();
    if (countdown > 0)
      --countdown;
  }

  // Makes the operation k of the types below throw, for the life of the
  // object, and none after
  struct Failing_At
  {
    explicit Failing_At(const long k) noexcept { countdown = k; }
    ~Failing_At() { countdown = -1; }
    Failing_At(const Failing_At &) = delete;
    Failing_At & operator = (const Failing_At &) = delete;
  };

  // Builds with f, with each operation of the user failing in turn, until
  // one succeeds: f must throw Asked_Failure or succeed, never end the
  // program. Returns how many failures reached the caller
  template <class F>
  long failures_through(F && f)
  {
    for (long k = 0; ; ++k)
      {
        const Failing_At failing(k);
        try
          {
            f();
            return k;
          }
        catch (const Asked_Failure &)
          {
            // the next operation fails now
          }
      }
  }

  // A tree built by default with a comparison whose default construction
  // throws must let what it throws through, and not say that it cannot
  // throw
  template <class Tree>
  void expect_that_the_default_construction_lets_the_comparison_throw()
  {
    EXPECT_FALSE(std::is_nothrow_default_constructible_v<Tree>);
    EXPECT_GT(failures_through([] { Tree tree; }), 0);
  }

  // A tree built from a temporary comparison: what the copy of it throws,
  // if it throws, must reach the caller, and the constructor must not say
  // that it cannot throw
  template <class Tree, class Less>
  void expect_that_the_copy_of_the_comparison_lets_it_throw()
  {
    if (failures_through([] { Tree tree((Less())); }) > 0)
      {
        EXPECT_FALSE((std::is_nothrow_constructible_v<Tree, Less>));
      }
  }

  // A key whose default construction may throw; the rest cannot
  struct Key_Default_Throws
  {
    int value = 0;

    Key_Default_Throws() { maybe_fail(); }
    Key_Default_Throws(const int v) noexcept : value(v) {}

    friend bool operator < (const Key_Default_Throws & a, const Key_Default_Throws & b) noexcept
    {
      return a.value < b.value;
    }

    friend bool operator == (const Key_Default_Throws & a, const Key_Default_Throws & b) noexcept
    {
      return a.value == b.value;
    }
  };

  // What the keys below count of themselves
  struct Key_Counts
  {
    long defaults = 0; // default constructions
    long copies = 0;
    long moves = 0;
  };

  Key_Counts key_counts;

  // What f() adds to those counts
  template <class F>
  Key_Counts counted_in(F && f)
  {
    const Key_Counts before = key_counts;
    f();
    return {key_counts.defaults - before.defaults, key_counts.copies - before.copies,
            key_counts.moves - before.moves};
  }

  // What the move of an empty tree of the type builds
  template <class Tree>
  Key_Counts built_by_the_move_of_an_empty()
  {
    Tree tree;
    return counted_in([&tree] { Tree taken(std::move(tree)); (void) taken; });
  }

  // What the move of a set of five keys builds, which takes them all
  template <class Set, class Key>
  Key_Counts built_by_the_move_of_a_set_of_five()
  {
    Set set;
    for (int i = 0; i < 5; ++i)
      (void) set.insert(Key(i));
    return counted_in([&set]
                      {
                        Set taken(std::move(set));
                        EXPECT_EQ(taken.size(), 5u);
                        EXPECT_TRUE(set.is_empty());
                      });
  }

  // A key that counts how it is built, and whose default construction and
  // whose move may throw or not: the kinds of key that the header node of
  // a tree that takes the nodes of another tells apart. Its copy may
  // always throw
  template <bool Nothrow_Default, bool Nothrow_Move>
  struct Counted_Key
  {
    int value = 0;

    Counted_Key() noexcept(Nothrow_Default)
    {
      ++key_counts.defaults;
      if constexpr (not Nothrow_Default)
        maybe_fail();
    }

    Counted_Key(const int v) noexcept : value(v) {}

    Counted_Key(const Counted_Key & k) : value(k.value)
    {
      ++key_counts.copies;
      maybe_fail();
    }

    Counted_Key(Counted_Key && k) noexcept(Nothrow_Move) : value(k.value)
    {
      ++key_counts.moves;
      if constexpr (not Nothrow_Move)
        maybe_fail();
    }

    Counted_Key & operator = (const Counted_Key & k)
    {
      maybe_fail();
      value = k.value;
      return *this;
    }

    Counted_Key & operator = (Counted_Key && k) noexcept(Nothrow_Move)
    {
      if constexpr (not Nothrow_Move)
        maybe_fail();
      value = k.value;
      return *this;
    }

    friend bool operator < (const Counted_Key & a, const Counted_Key & b) noexcept
    {
      return a.value < b.value;
    }

    friend bool operator == (const Counted_Key & a, const Counted_Key & b) noexcept
    {
      return a.value == b.value;
    }
  };

  // Built by default without throwing: a header node builds it so, as it
  // always did, though its move may throw
  using Key_Built_By_Default = Counted_Key<true, false>;

  // Its default construction may throw, and its move cannot: a header node
  // takes that of the same header node of the other tree
  using Key_Taken = Counted_Key<false, true>;

  // Both may throw, as in a class with a copy written by hand and no move:
  // a header node builds it by default, and the move of the tree may throw
  using Key_That_May_Always_Throw = Counted_Key<false, false>;

  // A comparison whose construction, copy, move and assignments may throw,
  // and so its swap; its call cannot
  struct Less_Copy_Throws
  {
    Less_Copy_Throws() { maybe_fail(); }
    Less_Copy_Throws(const Less_Copy_Throws &) { maybe_fail(); }
    Less_Copy_Throws(Less_Copy_Throws &&) { maybe_fail(); }

    Less_Copy_Throws & operator = (const Less_Copy_Throws &)
    {
      maybe_fail();
      return *this;
    }

    Less_Copy_Throws & operator = (Less_Copy_Throws &&)
    {
      maybe_fail();
      return *this;
    }

    bool operator () (const int a, const int b) const noexcept { return a < b; }
  };

  // A comparison whose default construction may throw; its copy, its
  // move, its swap and its call cannot
  template <typename Key>
  struct Less_Default_Throws
  {
    Less_Default_Throws() { maybe_fail(); }

    bool operator () (const Key & a, const Key & b) const noexcept { return a < b; }
  };

  // A comparison whose copy may throw; its default construction and its
  // move cannot, and so neither can its swap
  template <typename Key>
  struct Less_Copy_Alone_Throws
  {
    Less_Copy_Alone_Throws() noexcept = default;
    Less_Copy_Alone_Throws(const Less_Copy_Alone_Throws &) { maybe_fail(); }
    Less_Copy_Alone_Throws(Less_Copy_Alone_Throws &&) noexcept = default;

    Less_Copy_Alone_Throws & operator = (const Less_Copy_Alone_Throws &)
    {
      maybe_fail();
      return *this;
    }

    Less_Copy_Alone_Throws & operator = (Less_Copy_Alone_Throws &&) noexcept = default;

    bool operator () (const Key & a, const Key & b) const noexcept { return a < b; }
  };

  // A comparison with two copies: the one from a comparison that is not
  // const may throw, and the one from a const one cannot
  template <typename Key>
  struct Less_Mutable_Copy_Throws
  {
    Less_Mutable_Copy_Throws() noexcept = default;
    Less_Mutable_Copy_Throws(const Less_Mutable_Copy_Throws &) noexcept = default;
    Less_Mutable_Copy_Throws(Less_Mutable_Copy_Throws &) { maybe_fail(); }
    Less_Mutable_Copy_Throws(Less_Mutable_Copy_Throws &&) noexcept = default;
    Less_Mutable_Copy_Throws & operator = (const Less_Mutable_Copy_Throws &) noexcept = default;
    Less_Mutable_Copy_Throws & operator = (Less_Mutable_Copy_Throws &&) noexcept = default;

    bool operator () (const Key & a, const Key & b) const noexcept { return a < b; }
  };

  // A comparison whose call may throw
  struct Less_Call_Throws
  {
    bool operator () (const int a, const int b) const
    {
      maybe_fail();
      return a < b;
    }
  };

  // A tree template and how many header nodes it keeps, whose keys it
  // builds; and the sets and the maps on it. None allocates when it is
  // built: a randomized one keeps its generator of random numbers inside
  // it. Every tree has a move constructor
  template <template <typename, class> class T, long Headers>
  struct Of
  {
    template <typename Key, class Compare>
    using Tree = T<Key, Compare>;

    template <typename Key, class Compare = Aleph::less<Key>>
    using Set = DynSetTree<Key, T, Compare>;

    template <typename Key, typename Data, class Compare = Aleph::less<Key>>
    using Map = DynMapTree<Key, Data, T, Compare>;

    static constexpr long headers = Headers;
    static constexpr bool header = Headers > 0;
  };

  template <class Kind>
  class Noexcept_Construction : public ::testing::Test {};

  using Tree_Kinds = ::testing::Types<
    Of<BinTree, 1>, Of<Avl_Tree, 1>, Of<Avl_Tree_Rk, 1>,
    Of<Rb_Tree, 1>, Of<Rb_Tree_Rk, 1>, Of<HtdRbTree, 3>,
    Of<HtdRbTreeRk, 3>, Of<TdRbTree, 2>, Of<TdRbTreeRk, 2>,
    Of<Splay_Tree, 1>, Of<Splay_Tree_Rk, 0>,
    Of<Treap, 1>, Of<Treap_Rk, 1>, Of<Rand_Tree, 0>>;
  TYPED_TEST_SUITE(Noexcept_Construction, Tree_Kinds);

  template <class Tree>
  constexpr bool nothrow_swap = noexcept(std::declval<Tree &>().swap(std::declval<Tree &>()));
} // namespace

// With a key and a comparison that cannot throw, a tree is built, moved
// and swapped without throwing
TYPED_TEST(Noexcept_Construction, IsNoexceptWithTypesThatDoNotThrow)
{
  using Tree = typename TypeParam::template Tree<int, Aleph::less<int>>;
  EXPECT_TRUE(std::is_nothrow_default_constructible_v<Tree>);
  EXPECT_TRUE(nothrow_swap<Tree>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Tree>);
}

// No tree is copied: a tree does not own its nodes, and a copy would hold
// the same ones. Four trees declared neither a copy nor a move (Avl_Tree,
// Avl_Tree_Rk, Splay_Tree and Splay_Tree_Rk): the compiler wrote a copy
// for them, which std::move() of a tree took, and which left two trees
// with the same nodes
TYPED_TEST(Noexcept_Construction, ATreeIsMovedAndNotCopied)
{
  using Tree = typename TypeParam::template Tree<int, Aleph::less<int>>;
  EXPECT_TRUE(std::is_move_constructible_v<Tree>);
  EXPECT_FALSE(std::is_copy_constructible_v<Tree>);
  EXPECT_FALSE(std::is_copy_assignable_v<Tree>);
}

// A key whose default construction may throw makes the constructions that
// build the header nodes of a tree potentially throwing, but not its
// swap, nor its move, which takes the keys of the header nodes of the
// other tree, if moving a key cannot throw. With a key whose move may
// throw too, the move builds them by default, and may throw. A tree
// without header nodes builds no key
TYPED_TEST(Noexcept_Construction, FollowsTheDefaultConstructionOfTheKey)
{
  using Key = Key_Default_Throws;
  using Tree = typename TypeParam::template Tree<Key, Aleph::less<Key>>;
  EXPECT_EQ(std::is_nothrow_default_constructible_v<Tree>, not TypeParam::header);
  EXPECT_TRUE(nothrow_swap<Tree>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Tree>);

  using Worse = Key_That_May_Always_Throw;
  using Tree_Of_Worse = typename TypeParam::template Tree<Worse, Aleph::less<Worse>>;
  EXPECT_EQ(std::is_nothrow_default_constructible_v<Tree_Of_Worse>, not TypeParam::header);
  EXPECT_TRUE(nothrow_swap<Tree_Of_Worse>);
  EXPECT_EQ(std::is_nothrow_move_constructible_v<Tree_Of_Worse>, not TypeParam::header);

  // and a key built by default without throwing is built so, whatever
  // its move does
  using Plain = Key_Built_By_Default;
  using Tree_Of_Plain = typename TypeParam::template Tree<Plain, Aleph::less<Plain>>;
  EXPECT_TRUE(std::is_nothrow_default_constructible_v<Tree_Of_Plain>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Tree_Of_Plain>);
}

// The move of a tree builds no key that it can take from the other tree.
// It builds one for each header node: by default, as an empty tree does,
// when that cannot throw; else by moving that of the same header node of
// the other tree, when that cannot throw; else by default. It copies none
TYPED_TEST(Noexcept_Construction, TheMoveOfATreeBuildsNoKeyThatItCanTake)
{
  const long headers = TypeParam::headers;
  {
    using Key = Key_Built_By_Default;
    using Tree = typename TypeParam::template Tree<Key, Aleph::less<Key>>;
    const Key_Counts built = built_by_the_move_of_an_empty<Tree>();
    EXPECT_EQ(built.defaults, headers);
    EXPECT_EQ(built.moves, 0);
    EXPECT_EQ(built.copies, 0);
  }
  {
    using Key = Key_Taken;
    using Tree = typename TypeParam::template Tree<Key, Aleph::less<Key>>;
    const Key_Counts built = built_by_the_move_of_an_empty<Tree>();
    EXPECT_EQ(built.defaults, 0);
    EXPECT_EQ(built.moves, headers);
    EXPECT_EQ(built.copies, 0);
  }
  {
    using Key = Key_That_May_Always_Throw;
    using Tree = typename TypeParam::template Tree<Key, Aleph::less<Key>>;
    const Key_Counts built = built_by_the_move_of_an_empty<Tree>();
    EXPECT_EQ(built.defaults, headers);
    EXPECT_EQ(built.moves, 0);
    EXPECT_EQ(built.copies, 0);
  }
}

// A comparison whose copy, move or swap may throw makes the constructions,
// the move and the swap of a tree potentially throwing
TYPED_TEST(Noexcept_Construction, FollowsTheCopyMoveAndSwapOfTheComparison)
{
  using Tree = typename TypeParam::template Tree<int, Less_Copy_Throws>;
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<Tree>);
  EXPECT_FALSE(nothrow_swap<Tree>);
  EXPECT_FALSE(std::is_nothrow_move_constructible_v<Tree>);
}

// The move of a tree copies the comparison, so that the tree that it
// moves from keeps its own: it follows that copy, and neither the default
// construction of the comparison, which it does not build, nor its move
// or its swap, which it does not use
TYPED_TEST(Noexcept_Construction, TheMoveOfATreeFollowsTheCopyOfTheComparisonAlone)
{
  using By_Default = typename TypeParam::template Tree<int, Less_Default_Throws<int>>;
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<By_Default>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<By_Default>);

  using By_Copy = typename TypeParam::template Tree<int, Less_Copy_Alone_Throws<int>>;
  ASSERT_TRUE(std::is_nothrow_move_constructible_v<Less_Copy_Alone_Throws<int>>);
  EXPECT_FALSE(std::is_nothrow_move_constructible_v<By_Copy>);

  // the copy from a comparison that is const, and not the one from one
  // that is not, which the constructors that take a comparison use
  using By_Mutable_Copy = typename TypeParam::template Tree<int, Less_Mutable_Copy_Throws<int>>;
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<By_Mutable_Copy>);

  // a tree with a comparison built by default that throws, built with
  // another one: its move builds none, and throws nothing
  Less_Default_Throws<int> less;
  By_Default tree(less);
  const Failing_At failing(0);
  EXPECT_NO_THROW(By_Default taken(std::move(tree)));
}

// What the default construction of the key throws reaches the caller,
// instead of ending the program
TYPED_TEST(Noexcept_Construction, LetsTheFailureOfTheKeyThrough)
{
  using Key = Key_Default_Throws;
  using Tree = typename TypeParam::template Tree<Key, Aleph::less<Key>>;
  const long failures = failures_through([] { Tree tree; (void) tree; });
  if constexpr (TypeParam::header)
    EXPECT_GT(failures, 0);
  else
    EXPECT_EQ(failures, 0);
}

// What the copy of the comparison throws reaches the caller
TYPED_TEST(Noexcept_Construction, LetsTheFailureOfTheComparisonThrough)
{
  using Tree = typename TypeParam::template Tree<int, Less_Copy_Throws>;
  const Less_Copy_Throws cmp;
  EXPECT_GT(failures_through([&cmp] { Tree tree(cmp); (void) tree; }), 0);
}

// With keys, values and a comparison that cannot throw, a set and a map
// are built and move without throwing, on every tree.
// The key of the nodes of a map is a std::pair, whose default constructor
// libstdc++ does not declare noexcept: the nodes look into it
TYPED_TEST(Noexcept_Construction, ASetAndAMapAreNoexceptWithTypesThatDoNotThrow)
{
  using Set = typename TypeParam::template Set<int>;
  using Map = typename TypeParam::template Map<int, std::string>;
  using Map_Of_Pairs = typename TypeParam::template Map<std::string, std::pair<int, long>>;
  EXPECT_TRUE(std::is_nothrow_default_constructible_v<Set>);
  EXPECT_TRUE(std::is_nothrow_default_constructible_v<Map>);
  // and so is a set built with a comparison, as the copy of that one
  using Set_Whose_Comparison_Throws = typename TypeParam::template Set<int, Less_Copy_Throws>;
  EXPECT_TRUE((std::is_nothrow_constructible_v<Set, const Aleph::less<int> &>));
  EXPECT_FALSE((std::is_nothrow_constructible_v<Set_Whose_Comparison_Throws,
                                                 const Less_Copy_Throws &>));
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Set>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Map>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Map_Of_Pairs>);
  EXPECT_TRUE(std::is_nothrow_move_assignable_v<Set>);
  EXPECT_TRUE(std::is_nothrow_move_assignable_v<Map>);
}

// The move of a set moves its tree, which builds no key that it can take:
// with a key, or with a value of a map, whose default construction may
// throw, it is noexcept on every tree, if the move of the key cannot
// throw. With a key whose move may throw too, it is noexcept only on a
// tree without header nodes. The move assignment builds nothing
TYPED_TEST(Noexcept_Construction, TheMoveOfASetBuildsNoKeyThatItCanTake)
{
  {
    using Key = Key_Default_Throws;
    using Set = typename TypeParam::template Set<Key>;
    using Map_To_It = typename TypeParam::template Map<int, Key>;
    using Map_From_It = typename TypeParam::template Map<Key, int>;
    EXPECT_TRUE(std::is_nothrow_move_constructible_v<Set>);
    EXPECT_TRUE(std::is_nothrow_move_constructible_v<Map_To_It>);
    EXPECT_TRUE(std::is_nothrow_move_constructible_v<Map_From_It>);
    EXPECT_TRUE(std::is_nothrow_move_assignable_v<Set>);
    EXPECT_TRUE(std::is_nothrow_move_assignable_v<Map_To_It>);
  }
  {
    using Key = Key_That_May_Always_Throw;
    using Set = typename TypeParam::template Set<Key>;
    using Map_To_It = typename TypeParam::template Map<int, Key>;
    using Map_From_It = typename TypeParam::template Map<Key, int>;
    const bool nothrow = not TypeParam::header;
    EXPECT_EQ(std::is_nothrow_move_constructible_v<Set>, nothrow);
    EXPECT_EQ(std::is_nothrow_move_constructible_v<Map_To_It>, nothrow);
    EXPECT_EQ(std::is_nothrow_move_constructible_v<Map_From_It>, nothrow);
    EXPECT_TRUE(std::is_nothrow_move_assignable_v<Set>);
    EXPECT_TRUE(std::is_nothrow_move_assignable_v<Map_To_It>);
  }

  // what the move of a set with elements builds: a key for each header
  // node of its tree, and no other
  const long headers = TypeParam::headers;
  Key_Counts built = built_by_the_move_of_a_set_of_five<
    typename TypeParam::template Set<Key_Built_By_Default>, Key_Built_By_Default>();
  EXPECT_EQ(built.defaults, headers);
  EXPECT_EQ(built.moves, 0);
  EXPECT_EQ(built.copies, 0);
  built = built_by_the_move_of_a_set_of_five<
    typename TypeParam::template Set<Key_Taken>, Key_Taken>();
  EXPECT_EQ(built.defaults, 0);
  EXPECT_EQ(built.moves, headers);
  EXPECT_EQ(built.copies, 0);
  built = built_by_the_move_of_a_set_of_five<
    typename TypeParam::template Set<Key_That_May_Always_Throw>, Key_That_May_Always_Throw>();
  EXPECT_EQ(built.defaults, headers);
  EXPECT_EQ(built.moves, 0);
  EXPECT_EQ(built.copies, 0);

  // and that of a map, whose nodes hold a pair of a key and a value
  using Map = typename TypeParam::template Map<int, Key_Taken>;
  Map map;
  for (int i = 0; i < 5; ++i)
    (void) map.insert(i, Key_Taken(10 * i));
  built = counted_in([&map] { Map taken(std::move(map)); EXPECT_EQ(taken.size(), 5u); });
  EXPECT_EQ(built.defaults, 0);
  EXPECT_EQ(built.moves, headers);
  EXPECT_EQ(built.copies, 0);
}

// The move of a set builds no comparison by default: the tree that takes
// the nodes copies that of the other tree. It built one, for the empty
// tree of the set that it moved from, and what that construction threw
// reached the caller, or ended the program
TYPED_TEST(Noexcept_Construction, TheMoveOfASetBuildsNoComparisonByDefault)
{
  using Set = typename TypeParam::template Set<int, Less_Default_Throws<int>>;
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<Set>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Set>);
  EXPECT_TRUE(std::is_nothrow_move_assignable_v<Set>);

  Set set;
  for (int i = 0; i < 5; ++i)
    (void) set.insert(i);
  {
    const Failing_At failing(0);
    Set taken(std::move(set));
    EXPECT_EQ(taken.size(), 5u);
    for (int i = 0; i < 5; ++i)
      EXPECT_NE(taken.search(i), nullptr) << i;
  }
  // the set that was moved from takes elements again
  EXPECT_TRUE(set.is_empty());
  for (int i = 0; i < 5; ++i)
    (void) set.insert(i);
  EXPECT_EQ(set.size(), 5u);
}

// The tree that takes the nodes copies the comparison of the other tree,
// so that the set that is moved from keeps its own: the move of a set
// follows that copy, on every tree. What the copy throws reaches the
// caller, and the set is left as it was
TYPED_TEST(Noexcept_Construction, TheMoveOfASetFollowsTheCopyOfTheComparison)
{
  using Less = Less_Copy_Alone_Throws<int>;
  using Set = typename TypeParam::template Set<int, Less>;
  ASSERT_TRUE(std::is_nothrow_default_constructible_v<Less>);
  ASSERT_TRUE(std::is_nothrow_swappable_v<Less>);
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<Set>);
  EXPECT_FALSE(std::is_nothrow_move_constructible_v<Set>);
  EXPECT_TRUE(std::is_nothrow_move_assignable_v<Set>);

  Set set;
  for (int i = 0; i < 5; ++i)
    (void) set.insert(i);
  {
    const Failing_At failing(0);
    EXPECT_THROW(Set taken(std::move(set)), Asked_Failure);
  }
  EXPECT_EQ(set.size(), 5u);
  for (int i = 0; i < 5; ++i)
    EXPECT_NE(set.search(i), nullptr) << i;
}

// What the default construction of the comparison throws reaches the
// caller when a set or a map is built by default, and when a class that
// inherits the constructors of a set is: GCC and Clang do not count a
// default argument in the noexcept of such an implicit constructor, so the
// set builds its comparison in a default constructor of its own
TYPED_TEST(Noexcept_Construction, ASetBuiltByDefaultLetsTheFailureOfTheComparisonThrough)
{
  using Set = typename TypeParam::template Set<int, Less_Default_Throws<int>>;
  using Map = typename TypeParam::template Map<int, int, Less_Default_Throws<int>>;
  struct Inheriting : Set
  {
    using Set::Set;
  };
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<Inheriting>);
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<Map>);

  const Failing_At failing(0);
  EXPECT_THROW(Set set, Asked_Failure);
  EXPECT_THROW(Inheriting inheriting, Asked_Failure);
  EXPECT_THROW(Map map, Asked_Failure);
}

// A tree built by default with a comparison whose default construction
// throws lets what it throws through. Most trees inherit their
// constructors, and those took the comparison as a default argument,
// which GCC and Clang do not count in the noexcept of the implicit default
// constructor: the program ended
TYPED_TEST(Noexcept_Construction, ATreeBuiltByDefaultLetsTheFailureOfTheComparisonThrough)
{
  expect_that_the_default_construction_lets_the_comparison_throw<
    typename TypeParam::template Tree<int, Less_Default_Throws<int>>>();
}

// A tree that takes its comparison by value copies it from one that is not
// const: its noexcept follows that copy, and what the copy throws reaches
// the caller. One that takes it by a const reference copies from that
TYPED_TEST(Noexcept_Construction, ATreeBuiltFromAComparisonLetsTheFailureOfItsCopyThrough)
{
  expect_that_the_copy_of_the_comparison_lets_it_throw<
    typename TypeParam::template Tree<int, Less_Mutable_Copy_Throws<int>>,
    Less_Mutable_Copy_Throws<int>>();
}

// What a tree whose nodes have a virtual destructor does with the
// comparison: they share the constructors of the others, but for the ones
// that inherit those of HtdRbTree and HtdRbTreeRk
TEST(Noexcept_Construction_Trees, TheTreesOfVirtualNodesLetTheFailureOfTheComparisonThrough)
{
  using L = Less_Default_Throws<int>;
  expect_that_the_default_construction_lets_the_comparison_throw<BinTreeVtl<int, L>>();
  expect_that_the_default_construction_lets_the_comparison_throw<Avl_Tree_Vtl<int, L>>();
  expect_that_the_default_construction_lets_the_comparison_throw<Avl_Tree_Rk_Vtl<int, L>>();
  expect_that_the_default_construction_lets_the_comparison_throw<Rb_Tree_Vtl<int, L>>();
  expect_that_the_default_construction_lets_the_comparison_throw<Rb_Tree_Rk_Vtl<int, L>>();
  expect_that_the_default_construction_lets_the_comparison_throw<Splay_Tree_Vtl<int, L>>();
  expect_that_the_default_construction_lets_the_comparison_throw<HtdRbTreeVtl<int, L>>();
  expect_that_the_default_construction_lets_the_comparison_throw<HtdRbTreeRkVtl<int, L>>();

  using M = Less_Mutable_Copy_Throws<int>;
  expect_that_the_copy_of_the_comparison_lets_it_throw<HtdRbTreeVtl<int, M>, M>();
  expect_that_the_copy_of_the_comparison_lets_it_throw<HtdRbTreeRkVtl<int, M>, M>();
}

// With a key whose default construction and whose move may throw, the
// move of a set builds by default the key of each header node of its
// tree. What that construction throws reaches the caller, instead of
// ending the program, and the set is left as it was: the header nodes are
// built before anything is taken. There is a failure to try for each
// header node, and no other
TYPED_TEST(Noexcept_Construction, AMoveOfASetThatThrowsLeavesItAsItWas)
{
  using Key = Key_That_May_Always_Throw;
  using Set = typename TypeParam::template Set<Key>;
  Set set;
  for (int i = 0; i < 5; ++i)
    (void) set.insert(Key(i));

  long failures = 0;
  for (bool moved = false; not moved; )
    {
      {
        const Failing_At failing(failures);
        try
          {
            Set taken(std::move(set));
            moved = true;
            EXPECT_EQ(taken.size(), 5u);
            EXPECT_TRUE(set.is_empty());
          }
        catch (const Asked_Failure &)
          {
            ++failures;
          }
      }
      if (not moved)
        {
          ASSERT_EQ(set.size(), 5u);
          for (int i = 0; i < 5; ++i)
            ASSERT_NE(set.search(Key(i)), nullptr) << i;
        }
    }

  EXPECT_EQ(failures, TypeParam::headers);
}

// And so does a map, whose nodes hold a pair of a key and a value
TYPED_TEST(Noexcept_Construction, AMoveOfAMapThatThrowsLeavesItAsItWas)
{
  using Value = Key_That_May_Always_Throw;
  using Map = typename TypeParam::template Map<int, Value>;
  Map map;
  for (int i = 0; i < 5; ++i)
    (void) map.insert(i, Value(10 * i));

  // the search of a map on a splay tree builds a value by default: the
  // map is looked at once the failures are over
  long failures = 0;
  for (bool moved = false; not moved; )
    {
      {
        const Failing_At failing(failures);
        try
          {
            Map taken(std::move(map));
            moved = true;
            EXPECT_EQ(taken.size(), 5u);
            EXPECT_TRUE(map.is_empty());
          }
        catch (const Asked_Failure &)
          {
            ++failures;
          }
      }
      if (not moved)
        {
          ASSERT_EQ(map.size(), 5u);
          for (int i = 0; i < 5; ++i)
            {
              const auto * pair = map.search(i);
              ASSERT_NE(pair, nullptr) << i;
              ASSERT_EQ(pair->second.value, 10 * i);
            }
        }
    }

  EXPECT_EQ(failures, TypeParam::headers);
}

// With a key whose move cannot throw, nothing that the move of a set or of
// a map does may throw: with every operation of the key failing, it takes
// the elements
TYPED_TEST(Noexcept_Construction, AMoveOfASetThatTakesItsKeysCannotFail)
{
  using Key = Key_Default_Throws;
  using Set = typename TypeParam::template Set<Key>;
  using Map = typename TypeParam::template Map<int, Key>;
  Set set;
  Map map;
  for (int i = 0; i < 5; ++i)
    {
      (void) set.insert(Key(i));
      (void) map.insert(i, Key(10 * i));
    }

  const Failing_At failing(0);
  Set taken_set(std::move(set));
  Map taken_map(std::move(map));
  EXPECT_EQ(taken_set.size(), 5u);
  EXPECT_EQ(taken_map.size(), 5u);
  EXPECT_TRUE(set.is_empty());
  EXPECT_TRUE(map.is_empty());
}

// The node of a tree says whether the default construction of its key may
// throw; for a std::pair, the key of the nodes of a map, by its members
TEST(Noexcept_Construction_Nodes, TheKeyOfAMapIsSeenInItsMembers)
{
  using Key = Key_Default_Throws;
  EXPECT_TRUE(std::is_nothrow_default_constructible_v<AvlNode<int>>);
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<AvlNode<Key>>);
  EXPECT_TRUE((std::is_nothrow_default_constructible_v<AvlNode<std::pair<int, std::string>>>));
  EXPECT_TRUE((std::is_nothrow_default_constructible_v<
                 AvlNode<std::pair<int, std::pair<long, std::string>>>>));
  EXPECT_FALSE((std::is_nothrow_default_constructible_v<AvlNode<std::pair<int, Key>>>));
  EXPECT_FALSE((std::is_nothrow_default_constructible_v<AvlNode<std::pair<Key, int>>>));
  EXPECT_FALSE((std::is_nothrow_default_constructible_v<
                  AvlNode<std::pair<int, std::pair<long, Key>>>>));
  // so does the constructor that takes the control data of the node
  EXPECT_TRUE((std::is_nothrow_constructible_v<AvlNode<std::pair<int, std::string>>,
                                                const AvlNode_Data &>));
  EXPECT_FALSE((std::is_nothrow_constructible_v<AvlNode<std::pair<int, Key>>,
                                                 const AvlNode_Data &>));
  // those of the trees that keep counters, and of the randomized ones
  EXPECT_TRUE((std::is_nothrow_default_constructible_v<BinNodeXt<std::pair<int, int>>>));
  EXPECT_TRUE((std::is_nothrow_default_constructible_v<TreapNode<std::pair<int, int>>>));
  EXPECT_FALSE((std::is_nothrow_default_constructible_v<TreapNode<std::pair<int, Key>>>));
}

// The tree without header nodes builds its comparison in a default
// constructor of its own, as a set does: what that construction throws
// reaches the caller, though the tree inherits its constructors
TEST(Noexcept_Construction_Trees, TheTreeWithoutHeaderNodesLetsTheFailureOfItsComparisonThrough)
{
  using Tree = Splay_Tree_Rk<int, Less_Default_Throws<int>>;
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<Tree>);
  EXPECT_TRUE((std::is_nothrow_constructible_v<Tree, Less_Default_Throws<int>>));

  const Failing_At failing(0);
  EXPECT_THROW(Tree tree, Asked_Failure);
}

// A constructor that takes its comparison by value and copies it copies
// from a comparison that is not const: its noexcept follows that copy, and
// not the one from a const comparison, and what it throws reaches the
// caller
TEST(Noexcept_Construction_Trees, TheCopyOfAComparisonTakenByValueIsFromOneThatIsNotConst)
{
  using Less = Less_Mutable_Copy_Throws<int>;
  ASSERT_TRUE(std::is_nothrow_copy_constructible_v<Less>);
  ASSERT_FALSE((std::is_nothrow_constructible_v<Less, Less &>));
  EXPECT_FALSE((std::is_nothrow_constructible_v<Splay_Tree_Rk<int, Less>, Less>));
  EXPECT_FALSE((std::is_nothrow_constructible_v<Dft_Pair_Cmp<int, std::string, Less>, Less>));
  EXPECT_TRUE((std::is_nothrow_constructible_v<Splay_Tree_Rk<int>, Aleph::less<int>>));

  const Failing_At failing(0);
  EXPECT_THROW((Splay_Tree_Rk<int, Less>(Less())), Asked_Failure);
  EXPECT_THROW((Dft_Pair_Cmp<int, std::string, Less>(Less())), Asked_Failure);
}

// The comparison of the pairs of a map is built as that of its keys, and
// in a default constructor of its own: a class that holds one lets what
// the construction of the comparison of the keys throws through
TEST(Noexcept_Construction_Maps, TheComparisonOfThePairsFollowsThatOfTheKeys)
{
  struct Holding
  {
    Dft_Pair_Cmp<int, std::string, Less_Default_Throws<int>> cmp;
  };
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<Holding>);
  {
    const Failing_At failing(0);
    EXPECT_THROW(Holding holding, Asked_Failure);
  }
  EXPECT_TRUE((std::is_nothrow_constructible_v<
                 Dft_Pair_Cmp<int, std::string, Aleph::less<int>>, Aleph::less<int>>));
  EXPECT_FALSE((std::is_nothrow_constructible_v<
                  Dft_Pair_Cmp<int, std::string, Less_Copy_Throws>, const Less_Copy_Throws &>));
  // it copies the comparison that it takes, though it takes it by a move
  using Less = Less_Copy_Alone_Throws<int>;
  EXPECT_FALSE((std::is_nothrow_constructible_v<Dft_Pair_Cmp<int, std::string, Less>, Less>));
  {
    const Failing_At failing(0);
    EXPECT_THROW((Dft_Pair_Cmp<int, std::string, Less>(Less())), Asked_Failure);
  }

  EXPECT_TRUE((std::is_nothrow_default_constructible_v<
                 Dft_Pair_Cmp<int, std::string, Aleph::less<int>>>));
  EXPECT_FALSE((std::is_nothrow_default_constructible_v<
                  Dft_Pair_Cmp<int, std::string, Less_Default_Throws<int>>>));
  EXPECT_FALSE((std::is_nothrow_default_constructible_v<
                  Dft_Pair_Cmp<int, std::string, Less_Copy_Throws>>));
  EXPECT_FALSE((std::is_nothrow_default_constructible_v<
                  DynMapTree<int, int, Avl_Tree, Less_Default_Throws<int>>>));
  // the move of a map builds no comparison by default: it copies it
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<
                 DynMapTree<int, int, Avl_Tree, Less_Default_Throws<int>>>));
  EXPECT_FALSE((std::is_nothrow_move_constructible_v<
                  DynMapTree<int, int, Avl_Tree, Less_Copy_Alone_Throws<int>>>));
}

// A map moves without throwing when its values are built by default, or
// moved, without throwing: so do the containers that allocate nothing
// when they are built, a list and a set or a map on a tree, a randomized
// one too, whose generator of random numbers is inside it; and those
// that allocate when they are built and not when they are moved, as an
// Array, whose map said that its move may throw
TEST(Noexcept_Construction_Maps, AMapOfContainersMovesAsTheyAreBuiltOrMoved)
{
  EXPECT_TRUE(std::is_nothrow_default_constructible_v<DynList<int>>);
  EXPECT_TRUE(std::is_nothrow_default_constructible_v<DynSetTree<int>>);
  EXPECT_TRUE((std::is_nothrow_default_constructible_v<DynMapTree<int, int>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapTree<int, DynList<int>>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapTree<int, DynSetTree<int>>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapTree<int, DynMapTree<int, int>>>));

  EXPECT_TRUE((std::is_nothrow_default_constructible_v<DynSetTree<int, Treap>>));
  EXPECT_TRUE((std::is_nothrow_default_constructible_v<DynSetTree<int, Treap_Rk>>));
  EXPECT_TRUE((std::is_nothrow_default_constructible_v<DynSetTree<int, Rand_Tree>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapTree<int, DynSetTree<int, Treap>>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapTree<int, DynSetTree<int, Rand_Tree>>>));

  EXPECT_FALSE(std::is_nothrow_default_constructible_v<Array<int>>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Array<int>>);
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapTree<int, Array<int>>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<DynMapTree<int, DynMapTree<int, Array<int>>>>));
}

// A mapping moves its map: its move is noexcept exactly when that one is
TEST(Noexcept_Construction_Maps, AMappingMovesAsItsMap)
{
  using Key = Key_Default_Throws;
  using Worse = Key_That_May_Always_Throw;
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<AHMapping<int, std::string>>));
  EXPECT_TRUE((std::is_nothrow_move_constructible_v<AHMapping<int, Key>>));
  EXPECT_FALSE((std::is_nothrow_move_constructible_v<AHMapping<int, Worse>>));
  EXPECT_TRUE((std::is_nothrow_move_assignable_v<AHMapping<int, Worse>>));

  AHMapping<int, Worse> mapping;
  for (int i = 0; i < 5; ++i)
    mapping.insert(i, Worse(10 * i));
  {
    const Failing_At failing(0);
    EXPECT_THROW((AHMapping<int, Worse>(std::move(mapping))), Asked_Failure);
  }
  EXPECT_EQ(mapping.size(), 5u);
  for (int i = 0; i < 5; ++i)
    EXPECT_EQ(std::as_const(mapping)[i].value, 10 * i);

  // with a value whose move cannot throw, nothing fails
  AHMapping<int, Key> other;
  for (int i = 0; i < 5; ++i)
    other.insert(i, Key(10 * i));
  const Failing_At failing(0);
  const AHMapping<int, Key> taken(std::move(other));
  EXPECT_EQ(taken.size(), 5u);
  EXPECT_EQ(other.size(), 0u);
}

// The buckets of the open hash tables build their key
TEST(Noexcept_Construction_Hash, TheBucketsFollowTheDefaultConstructionOfTheKey)
{
  EXPECT_TRUE(std::is_nothrow_default_constructible_v<OLhashTable<int>::Bucket>);
  EXPECT_TRUE(std::is_nothrow_default_constructible_v<ODhashTable<int>::Bucket>);
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<OLhashTable<Key_Default_Throws>::Bucket>);
  EXPECT_FALSE(std::is_nothrow_default_constructible_v<ODhashTable<Key_Default_Throws>::Bucket>);

  const Failing_At failing(0);
  using OL_Bucket = OLhashTable<Key_Default_Throws>::Bucket;
  using OD_Bucket = ODhashTable<Key_Default_Throws>::Bucket;
  EXPECT_THROW((void) std::make_unique<OL_Bucket[]>(3), Asked_Failure);
  EXPECT_THROW((void) std::make_unique<OD_Bucket[]>(3), Asked_Failure);
}

// The sifts of DynArrayHeap call its comparison
TEST(Noexcept_Construction_Heap, TheSiftsFollowTheComparison)
{
  DynArray<int> a;
  Aleph::less<int> nothrow_less;
  Less_Call_Throws throwing_less;
  EXPECT_TRUE(noexcept(sift_up(a, 1, 1, nothrow_less)));
  EXPECT_TRUE(noexcept(sift_down(a, 1, 1, nothrow_less)));
  EXPECT_FALSE(noexcept(sift_up(a, 1, 1, throwing_less)));
  EXPECT_FALSE(noexcept(sift_down(a, 1, 1, throwing_less)));

  DynArrayHeap<int, Less_Call_Throws> heap;
  for (int i = 10; i > 0; --i)
    heap.insert(i);
  const Failing_At failing(0);
  EXPECT_THROW(heap.insert(0), Asked_Failure);
  EXPECT_THROW((void) heap.getMin(), Asked_Failure);
}
