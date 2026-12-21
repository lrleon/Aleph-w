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

/** @file tree_iterators_test.cc
 *  @brief The iterator of every binary search tree, and that of its set.
 *
 *  An iterator visits every node once, in the order of the comparison of
 *  its tree, also the nodes of equivalent keys, whatever the comparison
 *  is. That of Splay_Tree_Rk looked for the next node from the root,
 *  comparing the keys with `<`: with another comparison, or with
 *  equivalent keys, it left nodes out; and it had no end(), so that a
 *  range for over its set did not compile.
 *
 *  Where there is no current key, get_curr() of the iterator of a set
 *  throws. Over the trees whose iterator gives no node, without throwing
 *  (Avl_Tree_Rk, Rb_Tree_Rk and Treap_Rk), it read through a null pointer.
 *
 *  A new tree is one more type in Every_Tree, and its set one more line in
 *  TreeIteratorsOfNamedSets.
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include <ahFunction.H>
#include <ahSort.H>
#include <tpl_array.H>
#include <tpl_dynSetTree.H>

#include "search_trees_test_common.H"

using namespace search_trees_test;

namespace
{
  /// A tree template, which a test builds with each comparison.
  template <template <typename, class> class Tree>
  struct Tree_Of
  {
    /// The tree of integers with the comparison `Compare`.
    template <class Compare>
    using With = Tree<int, Compare>;

    /// The set on that tree.
    template <class Compare>
    using Set_With = DynSetTree<int, Tree, Compare>;

    /// The name that the tree shows in the name of its tests.
    static std::string name()
    {
      return Tree_Name<Tree<int, Aleph::less<int>>>::value;
    }
  };

  /// Every binary search tree of the library.
  using Every_Tree = ::testing::Types<
    Tree_Of<BinTree>, Tree_Of<Avl_Tree>, Tree_Of<Avl_Tree_Rk>,
    Tree_Of<Rb_Tree>, Tree_Of<Rb_Tree_Rk>, Tree_Of<TdRbTree>,
    Tree_Of<TdRbTreeRk>, Tree_Of<HtdRbTree>, Tree_Of<HtdRbTreeRk>,
    Tree_Of<Treap>, Tree_Of<Treap_Rk>, Tree_Of<Rand_Tree>,
    Tree_Of<Splay_Tree>, Tree_Of<Splay_Tree_Rk>>;

  /// Names the instances of a typed test suite after their tree.
  struct Tree_Of_Names
  {
    template <class T>
    static std::string GetName(int)
    {
      return T::name();
    }
  };

  template <class T>
  class TreeIterators : public ::testing::Test
  {
  };

  TYPED_TEST_SUITE(TreeIterators, Every_Tree, Tree_Of_Names);

  /// The keys of a tree, in the order in which they are inserted.
  using Keys = Array<int>;

  /// `n` keys, of which the i-th is `37 i mod 100` divided by `divisor`:
  /// with 100 keys and 1, the keys from 0 to 99, scattered; with 100 and
  /// 10, the keys from 0 to 9, each one 10 times.
  Keys scattered(const int n, const int divisor)
  {
    Keys keys;
    for (int i = 0; i < n; ++i)
      keys.append(((i*37) % 100)/divisor);
    return keys;
  }

  /// `n` keys in ascending order: a splay tree built from them is a list.
  Keys ascending(const int n)
  {
    Keys keys;
    for (int i = 0; i < n; ++i)
      keys.append(i);
    return keys;
  }

  /// The sequences of keys of the tests. Of 0, 1, 2 and more keys; in
  /// ascending order, in descending order and scattered; without equal
  /// keys, with all of them equal and with equal keys among others.
  Array<Keys> key_sequences()
  {
    Array<Keys> sequences;
    sequences.append(Keys{});
    sequences.append(Keys{7});
    sequences.append(Keys{3, 9});
    sequences.append(Keys{9, 3});
    sequences.append(Keys{4, 4});
    sequences.append(Keys{1, 2, 3, 4, 5, 6, 7, 8, 9});
    sequences.append(Keys{9, 8, 7, 6, 5, 4, 3, 2, 1});
    sequences.append(Keys{5, 3, 8, 1, 4, 7, 2, 6, 9});
    sequences.append(Keys{6, 6, 6, 6, 6});
    sequences.append(Keys{2, 1, 2, 3, 2});
    sequences.append(Keys{1, 2, 2, 3, 3, 3, 1});
    sequences.append(ascending(100));
    sequences.append(scattered(100, 1));
    sequences.append(scattered(100, 10));
    return sequences;
  }

  /// The keys, as the text that a failure shows.
  std::string text(const Keys & keys)
  {
    std::string ret = std::to_string(keys.size()) + " keys:";
    for (size_t i = 0; i < keys.size(); ++i)
      ret += " " + std::to_string(keys(i));
    return ret;
  }

  /// `keys` in the order of `Compare`.
  template <class Compare>
  Keys sorted(Keys keys)
  {
    in_place_sort(keys, Compare());
    return keys;
  }

  /// Insert `keys` in `tree`, which takes equal keys, with nodes of `pool`.
  template <class Tree>
  void fill(Tree & tree, Node_Pool<typename Tree::Node> & pool,
            const Keys & keys)
  {
    if constexpr (Seeded_Tree<Tree>)
      tree.set_seed(1UL);
    for (size_t i = 0; i < keys.size(); ++i)
      ASSERT_NE(tree.insert_dup(pool.make(keys(i))), nullptr);
  }

  /// The nodes of the tree of root `p`, in inorder, by its links alone.
  template <class Node>
  void inorder(Node * p, Array<Node *> & nodes)
  {
    if (p == Node::NullPtr)
      return;
    inorder(LLINK(p), nodes);
    nodes.append(p);
    inorder(RLINK(p), nodes);
  }

  /// The iterator of `tree` visits the nodes `expected`, in their order:
  /// with the checked functions and with the unchecked ones, from the
  /// first node, and from the last one to the end.
  template <class Tree>
  void expect_iterator_visits(Tree & tree,
                              const Array<typename Tree::Node *> & expected)
  {
    using Node = typename Tree::Node;
    const size_t n = expected.size();

    // An iterator that does not end stops after n + 1 nodes
    typename Tree::Iterator it(tree);
    Array<Node *> visited;
    for (; it.has_curr() and visited.size() <= n; it.next())
      {
        EXPECT_EQ(static_cast<size_t>(it.get_pos()), visited.size());
        visited.append(it.get_curr());
      }
    EXPECT_EQ(visited, expected) << "with next() and get_curr()";
    EXPECT_FALSE(it.has_curr());

    it.reset_first();
    visited.clear();
    for (; it.has_curr() and visited.size() <= n; it.next_ne())
      visited.append(it.get_curr_ne());
    EXPECT_EQ(visited, expected) << "with next_ne() and get_curr_ne()";
    EXPECT_FALSE(it.has_curr());

    it.reset_first();
    EXPECT_EQ(it.has_curr(), n > 0);
    if (n > 0)
      {
        EXPECT_EQ(it.get_curr(), expected(0));
      }

    it.reset_last();
    EXPECT_EQ(it.has_curr(), n > 0);
    if (n > 0)
      {
        EXPECT_EQ(it.get_curr(), expected(n - 1));
        it.next();
        EXPECT_FALSE(it.has_curr());
      }

    it.reset_first();
    it.end();
    EXPECT_FALSE(it.has_curr());
  }

  /// Over each sequence of keys, the iterator of the tree of `T` with the
  /// comparison `Compare` visits the nodes that the links of the tree
  /// give, which are as many as the keys, in the order of `Compare`. With
  /// `search_first`, after searches, which change the shape of a splay
  /// tree.
  template <class T, class Compare>
  void expect_every_node_once(const bool search_first)
  {
    using Tree = typename T::template With<Compare>;
    using Node = typename Tree::Node;

    const Array<Keys> sequences = key_sequences();
    for (size_t s = 0; s < sequences.size(); ++s)
      {
        const Keys & keys = sequences(s);
        SCOPED_TRACE(text(keys));

        Tree tree;
        Node_Pool<Node> pool;
        fill(tree, pool, keys);
        if (search_first)
          for (size_t i = 0; i < keys.size(); i += 3)
            {
              ASSERT_NE(tree.search(keys(i)), nullptr);
              ASSERT_EQ(tree.search(keys(i) + 1000), nullptr);
              ASSERT_EQ(tree.search(keys(i) - 1000), nullptr);
            }

        Array<Node *> expected;
        inorder(static_cast<Node *>(tree.getRoot()), expected);
        ASSERT_EQ(expected.size(), keys.size());
        Compare cmp;
        for (size_t i = 1; i < expected.size(); ++i)
          ASSERT_FALSE(cmp(KEY(expected(i)), KEY(expected(i - 1))));

        expect_iterator_visits(tree, expected);
      }
  }

  /// The iterator of Splay_Tree_Rk with `Compare` visits every node of a
  /// tree of `keys` though a key is searched after each step. The searches
  /// must change the tree, or this would test nothing.
  template <class Compare>
  void expect_searches_do_not_disturb(const Keys & keys)
  {
    using Tree = Splay_Tree_Rk<int, Compare>;
    using Node = typename Tree::Node;
    SCOPED_TRACE(text(keys));

    Tree tree;
    Node_Pool<Node> pool;
    fill(tree, pool, keys);
    Array<Node *> expected;
    inorder(static_cast<Node *>(tree.getRoot()), expected);
    ASSERT_EQ(expected.size(), keys.size());

    Array<Node *> visited;
    size_t root_changes = 0;
    for (typename Tree::Iterator it(tree);
         it.has_curr() and visited.size() <= keys.size(); it.next())
      {
        visited.append(it.get_curr());
        const Node * const root = tree.getRoot();
        ASSERT_NE(tree.search(keys((visited.size()*53 + 7) % keys.size())),
                  nullptr);
        if (tree.getRoot() != root)
          ++root_changes;
      }
    EXPECT_EQ(visited, expected);
    EXPECT_GT(root_changes, keys.size()/2);
  }

  /// Insert `keys` in `set`, also the equal ones.
  template <class Set>
  void fill_set(Set & set, const Keys & keys)
  {
    for (size_t i = 0; i < keys.size(); ++i)
      ASSERT_NE(set.insert_dup(keys(i)), nullptr);
  }

  /// Over each sequence of keys, the set of `T` with `Compare` gives its
  /// keys in the order of `Compare`: through its iterator, through that of
  /// the constant set, and through a range for over each of them.
  template <class T, class Compare>
  void expect_the_set_iterates_in_order()
  {
    using Set = typename T::template Set_With<Compare>;

    const Array<Keys> sequences = key_sequences();
    for (size_t s = 0; s < sequences.size(); ++s)
      {
        const Keys & keys = sequences(s);
        SCOPED_TRACE(text(keys));
        const size_t n = keys.size();

        Set set;
        fill_set(set, keys);
        const Keys expected = sorted<Compare>(keys);

        // An iterator that does not end stops after n + 1 keys
        Keys visited;
        for (typename Set::Iterator it(set);
             it.has_curr() and visited.size() <= n; it.next())
          visited.append(it.get_curr());
        EXPECT_EQ(visited, expected) << "with the iterator";

        visited.clear();
        for (auto it = std::as_const(set).get_it();
             it.has_curr() and visited.size() <= n; it.next())
          visited.append(it.get_curr());
        EXPECT_EQ(visited, expected) << "with the iterator of a constant set";

        visited.clear();
        for (const int key : set)
          {
            visited.append(key);
            if (visited.size() > n)
              break;
          }
        EXPECT_EQ(visited, expected) << "with a range for";

        visited.clear();
        for (const int key : std::as_const(set))
          {
            visited.append(key);
            if (visited.size() > n)
              break;
          }
        EXPECT_EQ(visited, expected) << "with a range for over a constant set";
      }
  }

  /// `it`, an iterator of a set of `T` that got without current key in the
  /// way `how`, says so, and its checked functions throw.
  template <class T, class Iterator>
  void expect_no_current_key(Iterator & it, const char * how)
  {
    SCOPED_TRACE(how);

    EXPECT_FALSE(it.has_curr());
    EXPECT_THROW((void) it.get_curr(), std::overflow_error);
    EXPECT_THROW((void) std::as_const(it).get_curr(), std::overflow_error);
    EXPECT_THROW(it.next(), std::overflow_error);
    EXPECT_FALSE(it.has_curr());
  }

  /// Every way in which the iterator of a set of `T` with `Compare` gets
  /// without current key, in an empty set and in one with keys.
  template <class T, class Compare>
  void expect_no_current_key_throws()
  {
    using Set = typename T::template Set_With<Compare>;

    for (const int n : {0, 1, 3})
      {
        SCOPED_TRACE("a set of " + std::to_string(n) + " keys");
        Set set;
        for (int i = 0; i < n; ++i)
          set.insert(i);

        typename Set::Iterator it(set);
        for (int i = 0; i < n; ++i)
          it.next();
        expect_no_current_key<T>(it, "past the last key with next()");

        it.reset_first();
        for (int i = 0; i < n; ++i)
          it.next_ne();
        expect_no_current_key<T>(it, "past the last key with next_ne()");

        it.reset_first();
        it.end();
        expect_no_current_key<T>(it, "with end()");

        it.reset_last();
        if (n > 0)
          it.next();
        expect_no_current_key<T>(it, "from the last key");

        auto cit = std::as_const(set).get_it();
        for (int i = 0; i < n; ++i)
          cit.next();
        expect_no_current_key<T>(cit, "the iterator of a constant set");

        if constexpr (std::is_default_constructible_v<typename Set::Iterator>)
          {
            typename Set::Iterator none;
            expect_no_current_key<T>(none, "built by default");
          }
      }
  }

  /// next() of the iterator of a tree, and not of its set, throws
  /// std::overflow_error where there is no current node: past the last one
  /// and, where the iterator goes back, before the first one. It throws
  /// each time, and the iterator stays there.
  template <class T, class Compare>
  void expect_next_without_current_node_throws()
  {
    using Tree = typename T::template With<Compare>;

    for (const int n : {0, 1, 2, 7})
      {
        SCOPED_TRACE("a tree of " + std::to_string(n) + " nodes");
        Tree tree;
        Node_Pool<typename Tree::Node> pool;
        fill(tree, pool, ascending(n));

        typename Tree::Iterator it(tree);
        for (int i = 0; i < n; ++i)
          ASSERT_NO_THROW(it.next()) << "from the node " << i;
        for (int times = 0; times < 2; ++times)
          {
            EXPECT_FALSE(it.has_curr());
            EXPECT_THROW(it.next(), std::overflow_error) << "past the last node";
          }

        if constexpr (requires { it.prev(); })
          if (n > 0)
            {
              it.reset_first();
              ASSERT_NO_THROW(it.prev()) << "from the first node";
              for (int times = 0; times < 2; ++times)
                {
                  EXPECT_FALSE(it.has_curr());
                  EXPECT_THROW(it.next(), std::overflow_error) << "before the first node";
                }
            }
      }
  }

  /// get_pos() of the iterator of a set of `T` with `Compare` where it has
  /// no current key: at the end it is the number of keys, also 0 in an
  /// empty set; before the first key, where prev() leaves it, it throws
  /// underflow_error; and past the end, where next_ne() from the end
  /// leaves it, range_error. Only the iterators with prev() go to those two
  /// places.
  template <class T, class Compare>
  void expect_the_position_without_current_key()
  {
    using Set = typename T::template Set_With<Compare>;

    for (const size_t n : {0, 1, 3})
      {
        SCOPED_TRACE("a set of " + std::to_string(n) + " keys");
        Set set;
        for (size_t i = 0; i < n; ++i)
          set.insert(static_cast<int>(i));

        typename Set::Iterator it(set);
        EXPECT_EQ(it.get_pos(), 0u) << "built on the set";
        it.reset_first();
        EXPECT_EQ(it.get_pos(), 0u) << "with reset_first()";
        it.reset_last();
        EXPECT_EQ(it.get_pos(), n == 0 ? 0 : n - 1) << "with reset_last()";
        it.reset_first();
        for (size_t i = 0; i < n; ++i)
          it.next();
        if (n > 0)
          EXPECT_EQ(it.get_pos(), n) << "past the last key with next()";
        else
          EXPECT_EQ(it.get_pos(), 0u) << "with next() never called";

        auto cit = std::as_const(set).get_it();
        cit.end();
        EXPECT_EQ(cit.get_pos(), n) << "the constant set, with end()";

        it.end();
        EXPECT_FALSE(it.has_curr());
        const typename Set::Iterator copy = it; // before any get_pos()
        EXPECT_EQ(it.get_pos(), n) << "with end()";
        EXPECT_EQ(it.get_pos(), n) << "with end(), asked again";
        EXPECT_EQ(copy.get_pos(), n) << "a copy made at the end";
        it.reset_first();
        EXPECT_EQ(it.get_pos(), 0u) << "with reset_first() from the end";

        if (n > 0)
          {
            it.reset_last();
            it.next(); // without asking for the position of the last key
            EXPECT_EQ(it.get_pos(), n) << "with next() from the last key";
          }

        if constexpr (requires { it.prev(); })
          {
            it.end();
            it.next_ne();
            EXPECT_FALSE(it.has_curr());
            EXPECT_THROW((void) it.get_pos(), std::range_error)
              << "past the end with next_ne()";

            if (n > 0)
              {
                it.reset_first();
                it.prev();
                EXPECT_FALSE(it.has_curr());
                EXPECT_THROW((void) it.get_pos(), std::underflow_error)
                  << "before the first key with prev()";
                EXPECT_THROW(it.prev(), std::underflow_error);
                it.next_ne();
                EXPECT_EQ(it.get_pos(), 0u) << "back from before the first";
                EXPECT_TRUE(it.has_curr());
              }
          }

        if constexpr (std::is_default_constructible_v<typename Set::Iterator>)
          {
            typename Set::Iterator none;
            EXPECT_EQ(none.get_pos(), 0u) << "built by default";
          }
      }
  }

  /// A set of the type `Set` gives its keys in order through its iterator
  /// and through a range for, also as a constant.
  template <class Set>
  void expect_the_named_set_iterates()
  {
    Set set;
    for (const int key : {5, 3, 8, 1, 4})
      set.insert(key);
    const Keys expected = {1, 3, 4, 5, 8};

    Keys visited;
    for (typename Set::Iterator it(set);
         it.has_curr() and visited.size() <= expected.size(); it.next())
      visited.append(it.get_curr());
    EXPECT_EQ(visited, expected);

    visited.clear();
    for (const int key : set)
      {
        visited.append(key);
        if (visited.size() > expected.size())
          break;
      }
    EXPECT_EQ(visited, expected);

    visited.clear();
    for (const int key : std::as_const(set))
      {
        visited.append(key);
        if (visited.size() > expected.size())
          break;
      }
    EXPECT_EQ(visited, expected);
  }
}

// The position at the last node and at the end takes to count the tree, by
// a recursion that exhausted the call stack on a tree as deep as a list
TEST(InfixIterator, CountsATreeAsDeepAsAList)
{
  using Node = BinNode<int>;
  constexpr size_t n = 1000000;
  enum class Shape { Left, Right, Zigzag, Left_With_Leaves };

  for (const Shape shape : {Shape::Left, Shape::Right, Shape::Zigzag,
                            Shape::Left_With_Leaves})
    {
      SCOPED_TRACE("shape " + std::to_string(static_cast<int>(shape)));
      Node_Pool<Node> pool;
      Node * leaf = Node::NullPtr;
      Node * root = Node::NullPtr;
      for (size_t i = 0; i < n; ++i)
        {
          Node * p = pool.make(static_cast<int>(i));
          if (shape == Shape::Left_With_Leaves)
            {
              if (i % 2 == 1) // the next node takes it
                {
                  leaf = p;
                  continue;
                }
              LLINK(p) = root;
              RLINK(p) = leaf;
            }
          else if (shape == Shape::Left or (shape == Shape::Zigzag and i % 2))
            LLINK(p) = root;
          else
            RLINK(p) = root;
          root = p;
        }
      // the last leaf hangs from no node
      const size_t count = shape == Shape::Left_With_Leaves ? n - 1 : n;

      BinNodeInfixIterator<Node> it(root);
      it.end();
      EXPECT_EQ(it.get_pos(), count) << "at the end";
      it.reset_last();
      EXPECT_EQ(it.get_pos(), count - 1) << "at the last node";
      it.next();
      EXPECT_FALSE(it.has_curr());
      EXPECT_EQ(it.get_pos(), count) << "past the last node";
    }
}

// With greater, the iterator of Splay_Tree_Rk visited 1 node of 5; with
// the keys 1, 2, 2, 2 and 3, it visited 3
TYPED_TEST(TreeIterators, VisitsEveryNodeOnceInTheOrderOfTheComparison)
{
  expect_every_node_once<TypeParam, Aleph::less<int>>(false);
  expect_every_node_once<TypeParam, Aleph::greater<int>>(false);
}

TYPED_TEST(TreeIterators, VisitsEveryNodeOnceAfterSearches)
{
  expect_every_node_once<TypeParam, Aleph::less<int>>(true);
  expect_every_node_once<TypeParam, Aleph::greater<int>>(true);
}

TYPED_TEST(TreeIterators, TheSetGivesItsKeysInTheOrderOfTheComparison)
{
  expect_the_set_iterates_in_order<TypeParam, Aleph::less<int>>();
  expect_the_set_iterates_in_order<TypeParam, Aleph::greater<int>>();
}

// That of Treap_Rk threw std::underflow_error, and not what it promises and
// what the iterators of the other trees throw
TYPED_TEST(TreeIterators, NextThrowsOverflowErrorWithoutCurrentNode)
{
  expect_next_without_current_node_throws<TypeParam, Aleph::less<int>>();
  expect_next_without_current_node_throws<TypeParam, Aleph::greater<int>>();
}

// Over Avl_Tree_Rk, Rb_Tree_Rk and Treap_Rk, get_curr() read through a null
// pointer
TYPED_TEST(TreeIterators, TheIteratorOfTheSetThrowsWithoutCurrentKey)
{
  expect_no_current_key_throws<TypeParam, Aleph::less<int>>();
  expect_no_current_key_throws<TypeParam, Aleph::greater<int>>();
}

// Over Avl_Tree_Rk, Rb_Tree_Rk and Treap_Rk, get_pos() threw range_error at
// the end of an empty set, where the others give 0, and before the first
// key Avl_Tree_Rk and Rb_Tree_Rk gave the greatest size_t. After end(), the
// trees without rank gave 0 with any number of keys
TYPED_TEST(TreeIterators, TheSetGivesItsPositionWithoutCurrentKey)
{
  expect_the_position_without_current_key<TypeParam, Aleph::less<int>>();
  expect_the_position_without_current_key<TypeParam, Aleph::greater<int>>();
}

// The iterator finds its node by its inorder position, which a search does
// not change, though it changes the shape of the tree
TEST(SplayTreeRkIterator, ASearchBetweenTwoStepsDoesNotDisturbTheTraversal)
{
  expect_searches_do_not_disturb<Aleph::less<int>>(scattered(100, 1));
  expect_searches_do_not_disturb<Aleph::greater<int>>(scattered(100, 1));
  expect_searches_do_not_disturb<Aleph::less<int>>(scattered(100, 10));
  expect_searches_do_not_disturb<Aleph::less<int>>(ascending(100));
}

// Its position is that of its node; without node, one that no node has
TEST(SplayTreeRkIterator, KeepsItsInorderPosition)
{
  using Tree = Splay_Tree_Rk<int>;
  using Node = Tree::Node;

  const Array<Keys> sequences = key_sequences();
  for (size_t s = 0; s < sequences.size(); ++s)
    {
      const Keys & keys = sequences(s);
      SCOPED_TRACE(text(keys));
      const size_t n = keys.size();

      Tree tree;
      Node_Pool<Node> pool;
      fill(tree, pool, keys);

      Tree::Iterator it(tree);
      EXPECT_EQ(it.get_pos(), 0u);
      for (size_t i = 0; i < n; ++i)
        it.next_ne();
      EXPECT_EQ(it.get_pos(), n);

      it.reset_last();
      EXPECT_EQ(it.get_pos(), n == 0 ? 0 : n - 1);
      it.end();
      EXPECT_EQ(it.get_pos(), n);
      it.reset_first();
      EXPECT_EQ(it.get_pos(), 0u);
    }
}

// An iterator built by default has no tree to look at
TEST(SplayTreeRkIterator, BuiltByDefaultHasNoNode)
{
  Splay_Tree_Rk<int>::Iterator it;
  EXPECT_FALSE(it.has_curr());
  EXPECT_EQ(it.get_pos(), 0u);

  it.reset_first();
  EXPECT_FALSE(it.has_curr());
  it.reset_last();
  EXPECT_FALSE(it.has_curr());
  EXPECT_EQ(it.get_pos(), 0u);
  it.end();
  EXPECT_FALSE(it.has_curr());
  EXPECT_EQ(it.get_pos(), 0u);
  it.next_ne();
  EXPECT_FALSE(it.has_curr());

  EXPECT_THROW((void) it.get_curr(), std::overflow_error);
  EXPECT_THROW(it.next(), std::overflow_error);
}

// A range for over DynSetSplayRkTree did not compile: the iterator of its
// tree had no end()
TEST(TreeIteratorsOfNamedSets, GiveTheirKeysInOrder)
{
  expect_the_named_set_iterates<DynSetBinTree<int>>();
  expect_the_named_set_iterates<DynSetAvlTree<int>>();
  expect_the_named_set_iterates<DynSetAvlRkTree<int>>();
  expect_the_named_set_iterates<DynSetRbTree<int>>();
  expect_the_named_set_iterates<DynSetRbRkTree<int>>();
  expect_the_named_set_iterates<DynSetTdRbTree<int>>();
  expect_the_named_set_iterates<DynSetTdRbRkTree<int>>();
  expect_the_named_set_iterates<DynSetHtdRbTree<int>>();
  expect_the_named_set_iterates<DynSetHtdRbRkTree<int>>();
  expect_the_named_set_iterates<DynSetTreap<int>>();
  expect_the_named_set_iterates<DynSetTreapRk<int>>();
  expect_the_named_set_iterates<DynSetRandTree<int>>();
  expect_the_named_set_iterates<DynSetSplayTree<int>>();
  expect_the_named_set_iterates<DynSetSplayRkTree<int>>();
}
