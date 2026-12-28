/*
  Aleph-w: Data structures & Algorithms
  Copyright (c) 2026 Leandro Rabindranath Leon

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

/** @file ranked_tree_position_64_test.cc
 *  @brief Positions of the trees with rank, and of the iterators of trees,
 *         past 2^31 and 2^32, without the memory for their nodes.
 *
 *  The trees with rank gave their positions in a `long`, and `Treap_Rk` in
 *  an `int`; the iterators of `Avl_Tree_Rk`, `Rb_Tree_Rk` and `Treap_Rk`
 *  kept theirs in an `int`, and the inorder iterator of the binary trees
 *  and the preorder one of `Tree_Node` in a `long`; `build_tree()` and
 *  `build_postorder()` took the indexes of their arrays in a `long` and
 *  searched them with an `int`. A `long` has 32 bits on 64-bit Windows, and
 *  an `int` everywhere.
 *
 *  None of these tests holds 2^31 nodes:
 *
 *  - A tree with rank of three nodes, 10, 20 and 30, with 20 at the root,
 *    whose node of 10 says that its subtree has `c` nodes: the counts of
 *    the root and of 10 are raised by `c - 1` by hand. 10 is a leaf, so
 *    the searches of 20, 25, 30 and 35 read the count of 10 without going
 *    into it, and see a tree of `c + 2` nodes where 20 is at the position
 *    `c` and 30 at `c + 1`. That of 15 goes through it, and counts its `c`
 *    nodes as less than 15.
 *  - `build_tree()` and `build_postorder()` over a `DynArray`, which takes
 *    memory only for the entries that are written: three keys at indexes
 *    past 2^31 and 2^32.
 *  - The iterators that count their steps, over a node that is its own
 *    successor: 2^31 + 5 steps, in some seconds; and the position that the
 *    inorder iterator resolves after `reset_last()`, by counting the nodes
 *    of the tree, over 33 nodes whose two links go to the same node, so
 *    that the tree has 2^31 + 1 nodes by its paths. They run only in a
 *    build that optimizes and has no sanitizer.
 *
 *  The dimensions, and the classes that cover each one:
 *
 *  - The count `c` of the node of 10: 1 (a real tree), and counts that put
 *    20, 30 and the end of the tree at each side of 2^31 - 1 and of
 *    2^32 - 1: 2^31 - 3, 2^31 - 2, 2^31 - 1, 2^31, 2^31 + 5, 2^32 - 3,
 *    2^32 - 2 and 2^32 + 5.
 *  - The tree: each tree with rank (`Avl_Tree_Rk`, `Rb_Tree_Rk`,
 *    `HtdRbTreeRk`, `TdRbTreeRk`, `Splay_Tree_Rk`, `Rand_Tree` and
 *    `Treap_Rk`), and `DynSetTree` over each one: a test of the pattern,
 *    as the `int` of `Treap_Rk` is a defect that repeats.
 *  - What the search finds: the key (20, 30), a key between two (25) and a
 *    key greater than every key (35); by `position()` and by
 *    `find_position()` of the tree, by those of `BinTreeXt_Operation`, and
 *    by the free functions over the root. For 25, a splay tree is asked
 *    with the node before the gap at the root and with the one after it. A
 *    key that goes into the node of 10 would make a splay tree count its
 *    children again: 15 is asked of `BinTreeXt_Operation` alone, and a key
 *    less than every key, which has the classes of a real tree, in
 *    `bin-node-xt.cc`.
 *  - Equivalent keys: a node of 20 in the left subtree of another node of
 *    20, whose position `inorder_position_of_node()` finds on both sides of
 *    the root, over nodes linked by hand.
 *  - Where the key is: in the left subtree of the root or at the root,
 *    as above, and in the right subtree of the root, where the search adds
 *    the position inside that subtree: 10 at the root, 30 at its right and
 *    20, whose subtree has `c` nodes, at the left of 30, linked by hand.
 *  - The iterators that keep a position (those of `Avl_Tree_Rk`,
 *    `Rb_Tree_Rk` and `Treap_Rk`): on a node, by a key, by a position, by
 *    the constructor with a position, at the last node, back one node,
 *    past the end, and at the end.
 *  - The iterators that count their steps (the inorder one of the binary
 *    trees and the preorder one of `Tree_Node`): by steps, and, for the
 *    inorder one, the position at the last node and past it, after
 *    `reset_last()`.
 *  - The type of each function that changed, for the pattern: what it
 *    gives, and what `build_tree()` and `build_postorder()` take.
 *  - The indexes of `build_tree()` and `build_postorder()`: three keys that
 *    start at 0, at 2^31 - 2, at 2^31 + 3, at 2^32 - 1 and at 2^32 + 3.
 *
 *  Not covered, and why:
 *
 *  - A tree of 2^31 real nodes: it needs from 48 GB of memory.
 *  - A position below `c` in a tree whose node of 10 is raised: it would
 *    go into a node whose count is not that of its children.
 *  - The offset of the root of `build_tree()` inside its inorder range,
 *    the size of its left subtree: past 2^31 it reads 2^31 entries of an
 *    array of 8 GB.
 *  - The triangulations of `geom_algorithms.H`, whose triangles named their
 *    neighbors by an `unsigned long`: one of 2^32 triangles.
 *
 *  Where `long` has 64 bits, as on Linux and macOS, `std::ptrdiff_t` is
 *  the same type. There, before the change, the positions of `Treap_Rk`,
 *  of `DynSetTree` over it and of the iterators that keep a position
 *  failed past 2^31 - 1, and so did `build_tree()` and `build_postorder()`.
 *  The others were seen failing with copies of the headers whose `long` is
 *  an `int`, as on Windows.
 */

#include <cstddef>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

#include <tpl_avlRk.H>
#include <tpl_binNodeUtils.H>
#include <tpl_binNodeXt.H>
#include <tpl_binTreeOps.H>
#include <tpl_dynArray.H>
#include <tpl_dynSetTree.H>
#include <tpl_hRbTreeRk.H>
#include <tpl_rand_tree.H>
#include <tpl_rbRk.H>
#include <tpl_splay_treeRk.H>
#include <tpl_tdRbTreeRk.H>
#include <tpl_treapRk.H>
#include <tpl_tree_node.H>

using namespace Aleph;

// The iterators that count their steps take some seconds for 2^31 of them
// in a build that optimizes; with a sanitizer, or without optimization,
// many more. Before GCC 14 GCC gives no sign of UndefinedBehaviorSanitizer
// alone: there an optimized build with it runs them, some times slower
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#  define RANKED_TEST_SANITIZED 1
#elif defined(__has_feature)
#  if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) \
      || __has_feature(memory_sanitizer) \
      || __has_feature(undefined_behavior_sanitizer)
#    define RANKED_TEST_SANITIZED 1
#  endif
#endif

namespace
{
  constexpr size_t Two31 = size_t(1) << 31;
  constexpr size_t Two32 = size_t(1) << 32;

  // The counts of the node of 10
  constexpr size_t Counts[] = {1, Two31 - 3, Two31 - 2, Two31 - 1, Two31,
                               Two31 + 5, Two32 - 3, Two32 - 2, Two32 + 5};

  // A count as a position
  constexpr std::ptrdiff_t pos(const size_t n) noexcept
  {
    return static_cast<std::ptrdiff_t>(n);
  }

  // `true` if 20 is at the root, with 10 on its left and 30 on its right,
  // both of them leaves
  template <class Node>
  bool has_the_shape(Node * root)
  {
    if (root == Node::NullPtr or KEY(root) != 20)
      return false;
    Node * l = LLINK(root);
    Node * r = RLINK(root);
    return l != Node::NullPtr and r != Node::NullPtr
      and KEY(l) == 10 and KEY(r) == 30
      and LLINK(l) == Node::NullPtr and RLINK(l) == Node::NullPtr
      and LLINK(r) == Node::NullPtr and RLINK(r) == Node::NullPtr;
  }

  // Adds `extra` to the count of each node from `root` to the node of the
  // least key, which is in the left subtree of all the others on the way;
  // a splay keeps that: it recomputes a count from those of the children
  template <class Node>
  void raise_counts(Node * root, const size_t extra) noexcept
  {
    for (Node * p = root; p != Node::NullPtr; p = LLINK(p))
      COUNT(p) += extra;
  }

  // Takes back what raise_counts() added
  template <class Node>
  void lower_counts(Node * root, const size_t extra) noexcept
  {
    for (Node * p = root; p != Node::NullPtr; p = LLINK(p))
      COUNT(p) -= extra;
  }

  // The two orders of insertion: the first one gives the shape in the
  // trees that rebalance from below, the second one in a splay tree; the
  // random trees are built again until they have it
  constexpr int Orders[2][3] = {{20, 10, 30}, {10, 30, 20}};
  constexpr int Attempts = 200;

  // A tree of 10, 20 and 30 with the shape of has_the_shape()
  template <class Tree>
  class Three_Keys
  {
  public:
    using Node = typename Tree::Node;

    Tree tree;
    Node * n10 = nullptr;
    Node * n20 = nullptr;
    Node * n30 = nullptr;

    Three_Keys()
    {
      for (int attempt = 0; attempt < Attempts; ++attempt)
        {
          for (const int key : Orders[attempt % 2])
            {
              Node * p = new Node(key);
              (key == 10 ? n10 : key == 20 ? n20 : n30) = p;
              if (tree.insert(p) == nullptr)
                throw std::logic_error("a key of the three was not inserted");
            }
          if (has_the_shape(tree.getRoot()))
            return;
          clear();
        }
      throw std::logic_error("no tree of the three keys had the shape");
    }

    Three_Keys(const Three_Keys &) = delete;
    Three_Keys & operator = (const Three_Keys &) = delete;

    ~Three_Keys()
    {
      lower_counts(tree.getRoot(), extra);
      clear();
    }

    // The node of 10 stands for a subtree of c nodes
    void raise(const size_t c) noexcept
    {
      extra = c - 1;
      raise_counts(tree.getRoot(), extra);
    }

  private:
    size_t extra = 0;

    void clear() noexcept
    {
      tree.getRoot() = Node::NullPtr;
      delete n10;
      delete n20;
      delete n30;
      n10 = n20 = n30 = nullptr;
    }
  };

  template <class Tree>
  class Ranked_Tree : public ::testing::Test
  {
  };

  using Trees = ::testing::Types<Avl_Tree_Rk<int>, Rb_Tree_Rk<int>,
                                 HtdRbTreeRk<int>, TdRbTreeRk<int>,
                                 Splay_Tree_Rk<int>, Rand_Tree<int>,
                                 Treap_Rk<int>>;
  TYPED_TEST_SUITE(Ranked_Tree, Trees);

  // The trees whose iterator keeps a position
  template <class Tree>
  class Ranked_Iterator : public ::testing::Test
  {
  };

  using Iterator_Trees = ::testing::Types<Avl_Tree_Rk<int>, Rb_Tree_Rk<int>,
                                          Treap_Rk<int>>;
  TYPED_TEST_SUITE(Ranked_Iterator, Iterator_Trees);

  // A DynSetTree of 10, 20 and 30 with the shape of has_the_shape()
  template <class Set>
  class Three_Keys_Set
  {
  public:
    using Node = typename Set::Node;

    Set set;

    Three_Keys_Set()
    {
      for (int attempt = 0; attempt < Attempts; ++attempt)
        {
          for (const int key : Orders[attempt % 2])
            if (set.insert(key) == nullptr)
              throw std::logic_error("a key of the three was not inserted");
          if (has_the_shape(set.get_root_node()))
            return;
          for (const int key : Orders[0])
            static_cast<void>(set.remove(key));
        }
      throw std::logic_error("no set of the three keys had the shape");
    }

    Three_Keys_Set(const Three_Keys_Set &) = delete;
    Three_Keys_Set & operator = (const Three_Keys_Set &) = delete;

    ~Three_Keys_Set()
    {
      lower_counts(set.get_root_node(), extra);
    }

    // The node of 10 stands for a subtree of c nodes
    void raise(const size_t c) noexcept
    {
      extra = c - 1;
      raise_counts(set.get_root_node(), extra);
    }

  private:
    size_t extra = 0;
  };

  template <class Set>
  class Ranked_Set : public ::testing::Test
  {
  };

  using Sets = ::testing::Types<DynSetTree<int, Avl_Tree_Rk>,
                                DynSetTree<int, Rb_Tree_Rk>,
                                DynSetTree<int, HtdRbTreeRk>,
                                DynSetTree<int, TdRbTreeRk>,
                                DynSetTree<int, Splay_Tree_Rk>,
                                DynSetTree<int, Rand_Tree>,
                                DynSetTree<int, Treap_Rk>>;
  TYPED_TEST_SUITE(Ranked_Set, Sets);
} // namespace

TYPED_TEST(Ranked_Tree, PositionsAreStdPtrdiffT)
{
  using Tree = TypeParam;
  using Pair = std::pair<std::ptrdiff_t, typename Tree::Node *>;
  static_assert(std::is_same_v<decltype(std::declval<Tree &>().position(0)),
                               Pair>);
  static_assert(std::is_same_v<decltype(std::declval<Tree &>().find_position(0)),
                               Pair>);
  SUCCEED();
}

TYPED_TEST(Ranked_Tree, PositionsPast32Bits)
{
  using Node = typename TypeParam::Node;
  for (const size_t c : Counts)
    {
      SCOPED_TRACE(c);
      Three_Keys<TypeParam> t;
      t.raise(c);
      auto & tree = t.tree;

      // the free functions and BinTreeXt_Operation, over the root of 20,
      // before a search of a splay tree puts another node there
      Node * root = tree.getRoot();
      Aleph::less<int> cmp;
      Node * p = nullptr;
      EXPECT_EQ(inorder_position(root, 30, p, cmp), pos(c + 1));
      EXPECT_EQ(p, t.n30);
      EXPECT_EQ(inorder_position(root, 20, cmp), pos(c));
      EXPECT_EQ(inorder_position(root, 25, cmp), -1);
      EXPECT_EQ(find_position(root, 20, p, cmp), pos(c));
      EXPECT_EQ(p, t.n20);
      EXPECT_EQ(find_position(root, 25, p, cmp), pos(c));
      EXPECT_EQ(p, t.n30);
      EXPECT_EQ(find_position(root, 35, p, cmp), pos(c + 1));
      EXPECT_EQ(p, Node::NullPtr);
      EXPECT_EQ(inorder_position_of_node(root, t.n20, cmp), pos(c));
      EXPECT_EQ(inorder_position_of_node(root, t.n30, cmp), pos(c + 1));

      BinTreeXt_Operation<Node, Aleph::less<int>> ops(cmp);
      EXPECT_EQ(ops.inorder_position(root, 30, p), pos(c + 1));
      EXPECT_EQ(p, t.n30);
      EXPECT_EQ(ops.find_position(root, 15, p), pos(c));
      EXPECT_EQ(p, t.n20);
      EXPECT_EQ(ops.find_position(root, 25, p), pos(c + 1));
      EXPECT_EQ(p, t.n30);
      EXPECT_EQ(ops.find_position(root, 35, p), pos(c + 2));
      EXPECT_EQ(p, t.n30);

      // the methods of the tree; in a splay tree, each search leaves its
      // node at the root, so that the first search of 25 starts at 20, the
      // node before its gap, and the second one at 30, the one after it
      EXPECT_EQ(tree.position(20), std::make_pair(pos(c), t.n20));
      EXPECT_EQ(tree.position(30), std::make_pair(pos(c + 1), t.n30));
      EXPECT_EQ(tree.position(20), std::make_pair(pos(c), t.n20));
      EXPECT_EQ(tree.position(25).first, -1);
      EXPECT_EQ(tree.find_position(20), std::make_pair(pos(c), t.n20));
      EXPECT_EQ(tree.find_position(25), std::make_pair(pos(c + 1), t.n30));
      EXPECT_EQ(tree.find_position(30), std::make_pair(pos(c + 1), t.n30));
      EXPECT_EQ(tree.find_position(25), std::make_pair(pos(c + 1), t.n30));
      EXPECT_EQ(tree.find_position(35), std::make_pair(pos(c + 2), t.n30));
    }
}

TYPED_TEST(Ranked_Iterator, PositionsPast32Bits)
{
  using Iterator = typename TypeParam::Iterator;
  for (const size_t c : Counts)
    {
      SCOPED_TRACE(c);
      Three_Keys<TypeParam> t;
      t.raise(c);
      const auto & tree = t.tree;

      Iterator on_node(tree, t.n30);
      EXPECT_TRUE(on_node.has_curr());
      EXPECT_EQ(on_node.get_pos(), c + 1);

      Iterator by_pos(tree, c + 1);
      EXPECT_TRUE(by_pos.has_curr());
      EXPECT_EQ(by_pos.get_curr(), t.n30);

      Iterator it(tree, t.n20);
      it.reset_to_pos(c + 1);
      EXPECT_TRUE(it.has_curr());
      EXPECT_EQ(it.get_curr(), t.n30);
      EXPECT_EQ(it.get_pos(), c + 1);

      it.reset_to_key(20);
      EXPECT_TRUE(it.has_curr());
      EXPECT_EQ(it.get_curr(), t.n20);
      EXPECT_EQ(it.get_pos(), c);

      it.reset_to_key(35);  // past the end
      EXPECT_FALSE(it.has_curr());
      EXPECT_EQ(it.get_pos(), c + 2);

      it.reset_last();
      EXPECT_TRUE(it.has_curr());
      EXPECT_EQ(it.get_curr(), t.n30);
      EXPECT_EQ(it.get_pos(), c + 1);

      it.prev();
      EXPECT_TRUE(it.has_curr());
      EXPECT_EQ(it.get_curr(), t.n20);
      EXPECT_EQ(it.get_pos(), c);

      it.next();
      EXPECT_EQ(it.get_curr(), t.n30);
      it.next();
      EXPECT_FALSE(it.has_curr());
      EXPECT_EQ(it.get_pos(), c + 2);

      it.end();
      EXPECT_FALSE(it.has_curr());
      EXPECT_EQ(it.get_pos(), c + 2);
    }
}

TYPED_TEST(Ranked_Set, PositionsAreStdPtrdiffT)
{
  using Set = TypeParam;
  static_assert(std::is_same_v<decltype(std::declval<const Set &>().position(0)),
                               std::ptrdiff_t>);
  static_assert(std::is_same_v<decltype(std::declval<const Set &>().find_position(0)),
                               std::pair<std::ptrdiff_t, int *>>);
  SUCCEED();
}

TYPED_TEST(Ranked_Set, PositionsPast32Bits)
{
  for (const size_t c : Counts)
    {
      SCOPED_TRACE(c);
      Three_Keys_Set<TypeParam> t;
      t.raise(c);
      const auto & set = t.set;

      EXPECT_EQ(set.position(20), pos(c));
      EXPECT_EQ(set.position(30), pos(c + 1));
      EXPECT_EQ(set.position(25), -1);

      const auto at_30 = set.find_position(30);
      EXPECT_EQ(at_30.first, pos(c + 1));
      ASSERT_NE(at_30.second, nullptr);
      EXPECT_EQ(*at_30.second, 30);
      EXPECT_EQ(set.find_position(20).first, pos(c));
      const auto at_25 = set.find_position(25);
      EXPECT_EQ(at_25.first, pos(c + 1));
      ASSERT_NE(at_25.second, nullptr);
      EXPECT_EQ(*at_25.second, 30);
      EXPECT_EQ(set.find_position(35).first, pos(c + 2));
    }
}

// Two nodes of 20, the second one in the left subtree of the first: the
// position of each node, and not that of the other one, past 32 bits
TEST(Ranked_Tree_Equivalent, PositionOfEachNodePast32Bits)
{
  using Node = BinNodeXt<int>;
  for (const size_t c : Counts)
    {
      SCOPED_TRACE(c);
      Node n10(10), left20(20), root20(20), n30(30);
      LLINK(&root20) = &left20;
      RLINK(&root20) = &n30;
      LLINK(&left20) = &n10;
      COUNT(&n10) = c;
      COUNT(&left20) = c + 1;
      COUNT(&n30) = 1;
      COUNT(&root20) = c + 3;

      Aleph::less<int> cmp;
      EXPECT_EQ(inorder_position_of_node(&root20, &left20, cmp), pos(c));
      EXPECT_EQ(inorder_position_of_node(&root20, &root20, cmp), pos(c + 1));
      EXPECT_EQ(inorder_position_of_node(&root20, &n30, cmp), pos(c + 2));
    }
}

// A key whose position inside the right subtree of the root is past 32
// bits: 10 at the root, 30 at its right and 20 at the left of 30, with the
// subtree of 20 said to have c nodes. No balanced tree has this shape with
// three nodes, but one of 2^32 nodes or more has such subtrees.
TEST(Ranked_Tree_Right_Subtree, PositionPast32Bits)
{
  using Node = BinNodeXt<int>;
  for (const size_t c : Counts)
    {
      SCOPED_TRACE(c);
      Node n10(10), n20(20), n30(30);
      RLINK(&n10) = &n30;
      LLINK(&n30) = &n20;
      COUNT(&n20) = c;
      COUNT(&n30) = c + 1;
      COUNT(&n10) = c + 2;

      Aleph::less<int> cmp;
      Node * p = nullptr;
      EXPECT_EQ(inorder_position(&n10, 30, p, cmp), pos(c + 1));
      EXPECT_EQ(p, &n30);
      EXPECT_EQ(inorder_position(&n10, 30, cmp), pos(c + 1));
      EXPECT_EQ(find_position(&n10, 30, p, cmp), pos(c + 1));
      EXPECT_EQ(inorder_position_of_node(&n10, &n30, cmp), pos(c + 1));

      BinTreeXt_Operation<Node, Aleph::less<int>> ops(cmp);
      p = nullptr;
      EXPECT_EQ(ops.inorder_position(&n10, 30, p), pos(c + 1));
      EXPECT_EQ(p, &n30);
      EXPECT_EQ(ops.find_position(&n10, 30, p), pos(c + 1));
    }
}

TEST(Ranked_Tree_Types, FreeFunctionsGiveStdPtrdiffT)
{
  using Node = Avl_Tree_Rk<int>::Node;
  using Ops = BinTreeXt_Operation<Node, Aleph::less<int>>;
  Node * r = nullptr;
  Node * p = nullptr;
  Aleph::less<int> cmp;
  const int k = 0;
  static_assert(std::is_same_v<decltype(inorder_position(r, k, p, cmp)),
                               std::ptrdiff_t>);
  static_assert(std::is_same_v<decltype(inorder_position(r, k, cmp)),
                               std::ptrdiff_t>);
  static_assert(std::is_same_v<decltype(find_position(r, k, p, cmp)),
                               std::ptrdiff_t>);
  static_assert(std::is_same_v<decltype(inorder_position_of_node(r, p, cmp)),
                               std::ptrdiff_t>);
  static_assert(std::is_same_v<decltype(std::declval<Ops &>().inorder_position(r, k, p)),
                               std::ptrdiff_t>);
  static_assert(std::is_same_v<decltype(std::declval<Ops &>().find_position(r, k, p)),
                               std::ptrdiff_t>);

  using Build = BinNode<int> * (*)(const DynArray<int> &,
                                   std::ptrdiff_t, std::ptrdiff_t,
                                   const DynArray<int> &,
                                   std::ptrdiff_t, std::ptrdiff_t);
  static_assert(std::is_same_v<decltype(&build_tree<BinNode, int>), Build>);
  static_assert(std::is_same_v<decltype(&build_postorder<BinNode, int>), Build>);
  SUCCEED();
}

// Three keys of a traversal at the indexes base, base + 1 and base + 2 of a
// DynArray, which takes no memory for the others
TEST(Build_Tree, IndexesPast32Bits)
{
  constexpr size_t Bases[] = {0, Two31 - 2, Two31 + 3, Two32 - 1, Two32 + 3};
  constexpr int Preorder[] = {20, 10, 30};
  constexpr int Inorder[] = {10, 20, 30};
  constexpr int Postorder[] = {10, 30, 20};

  for (const size_t base : Bases)
    {
      SCOPED_TRACE(base);
      DynArray<int> pre, in, post;
      for (size_t i = 0; i < 3; ++i)
        {
          pre.touch(base + i) = Preorder[i];
          in.touch(base + i) = Inorder[i];
          post.touch(base + i) = Postorder[i];
        }
      const std::ptrdiff_t l = pos(base);
      const std::ptrdiff_t r = l + 2;

      BinNode<int> * by_pre = build_tree<BinNode, int>(pre, l, r, in, l, r);
      EXPECT_TRUE(has_the_shape(by_pre));
      destroyRec(by_pre);

      BinNode<int> * by_post = build_postorder<BinNode, int>(post, l, r, in, l, r);
      EXPECT_TRUE(has_the_shape(by_post));
      destroyRec(by_post);
    }
}

#if defined(NDEBUG) && !defined(RANKED_TEST_SANITIZED)

// A node whose right link is itself is its own successor: an inorder
// iterator on it takes as many steps as it is asked, on the same node
TEST(Step_Iterators, InorderCountsPast32Bits)
{
  constexpr size_t Steps = Two31 + 5;
  BinNode<int> node(7);
  RLINK(&node) = &node;
  BinNodeInfixIterator<BinNode<int>> it(&node);
  for (size_t i = 0; i < Steps; ++i)
    it.next_ne();
  RLINK(&node) = BinNode<int>::NullPtr;

  ASSERT_TRUE(it.has_curr());
  EXPECT_EQ(it.get_curr(), &node);
  EXPECT_EQ(it.get_pos(), Steps);
}

// A node that is its only child is the next node of itself in preorder
TEST(Step_Iterators, PreorderOfTreeNodeCountsPast32Bits)
{
  constexpr size_t Steps = Two31 + 5;
  Tree_Node<int> node(7);
  node.insert_leftmost_child(&node);
  ASSERT_EQ(node.get_left_child(), &node);
  ASSERT_EQ(node.get_right_child(), &node);

  Tree_Node<int>::Iterator it(&node);
  for (size_t i = 0; i < Steps; ++i)
    it.next_ne();
  const size_t got = it.get_pos();
  const bool on_node = it.get_curr_ne() == &node;

  node.set_is_leaf(true);  // the lists of the node are empty again
  node.set_is_root(true);

  EXPECT_TRUE(on_node);
  EXPECT_EQ(got, Steps);
}

// After reset_last(), the inorder iterator leaves its position pending, and
// resolves it by counting the nodes of the tree. Here they are 2^31 + 1 by
// their paths, over 33 nodes: the two links of each node of a chain of 31
// go to the next one, whose subtree is thus counted twice.
TEST(Step_Iterators, InorderPositionAfterResetLastPast32Bits)
{
  constexpr int Depth = 31;
  BinNode<int> chain[Depth];   // chain[k] has 2^(k + 1) - 1 paths
  for (int k = 1; k < Depth; ++k)
    {
      LLINK(&chain[k]) = &chain[k - 1];
      RLINK(&chain[k]) = &chain[k - 1];
    }
  BinNode<int> root(0), last(1);
  LLINK(&root) = &chain[Depth - 1];
  RLINK(&root) = &last;
  constexpr size_t Size = Two31 + 1;

  BinNodeInfixIterator<BinNode<int>> it(&root);
  it.reset_last();
  ASSERT_TRUE(it.has_curr());
  EXPECT_EQ(it.get_curr(), &last);
  EXPECT_EQ(it.get_pos(), Size - 1);

  BinNodeInfixIterator<BinNode<int>> past(&root);
  past.reset_last();
  past.next_ne();
  EXPECT_FALSE(past.has_curr());
  EXPECT_EQ(past.get_pos(), Size);
}

#endif
