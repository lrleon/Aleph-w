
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
 * @file bin-node-xt.cc
 * @brief Tests for Bin Node Xt
 */

#include <algorithm>
#include <cstddef>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <tpl_binNodeXt.H>
#include <tpl_binNodeUtils.H>
#include <tpl_binTreeOps.H>

using namespace Aleph;
using namespace testing;

namespace
{
  using Node = BinNodeXt<int>;

  struct NodePool
  {
    std::vector<Node *> allocated;

    Node * make(int k)
    {
      auto * p = new Node(k);
      allocated.push_back(p);
      return p;
    }
    void forget(Node * p) noexcept
    {
      for (auto & q : allocated)
        if (q == p)
          {
            q = nullptr;
            return;
          }
    }

    ~NodePool()
    {
      for (auto * p : allocated)
        delete p;
    }
  };

  void delete_tree(Node * root) noexcept
  {
    if (root == Node::NullPtr)
      return;
    delete_tree(LLINK(root));
    delete_tree(RLINK(root));
    delete root;
  }

  std::vector<int> inorder_keys(Node * root)
  {
    std::vector<int> keys;
    Aleph::infix_for_each<Node>(root, [&] (Node * p) { keys.push_back(KEY(p)); });
    return keys;
  }

  void assert_rank_bst(Node * root)
  {
    ASSERT_TRUE(check_rank_tree(root));
    ASSERT_TRUE((check_bst<Node>(root)));
    if (root != Node::NullPtr)
      ASSERT_EQ(COUNT(root), inorder_keys(root).size());
  }

  void assert_rank_only(Node * root)
  {
    ASSERT_TRUE(check_rank_tree(root));
    if (root != Node::NullPtr)
      ASSERT_EQ(COUNT(root), inorder_keys(root).size());
  }

  struct Greater
  {
    bool operator()(int a, int b) const noexcept { return a > b; }
  };
}

TEST(BinNodeXt, SplitKeyRecXtSplitsAndEmptiesRootWhenKeyAbsent)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (int k : {1, 2, 4, 5})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  Node * l = Node::NullPtr;
  Node * r = Node::NullPtr;
  EXPECT_TRUE(split_key_rec_xt(root, 3, l, r));
  EXPECT_EQ(root, Node::NullPtr);

  assert_rank_bst(l);
  assert_rank_bst(r);
  EXPECT_EQ(inorder_keys(l), (std::vector<int>{1, 2}));
  EXPECT_EQ(inorder_keys(r), (std::vector<int>{4, 5}));
}

TEST(BinNodeXt, SplitKeyRecXtReturnsFalseWhenKeyPresentAndDoesNotCorrupt)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {1, 2, 3, 4, 5})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  Node * l = Node::NullPtr;
  Node * r = Node::NullPtr;
  EXPECT_FALSE(split_key_rec_xt(root, 3, l, r));

  assert_rank_bst(root);
  EXPECT_EQ(inorder_keys(root), (std::vector<int>{1, 2, 3, 4, 5}));
}

TEST(BinNodeXt, SplitKeyDupRecXtSplitsAndEmptiesRoot)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {1, 2, 2, 3, 4})
    ASSERT_NE(insert_dup_by_key_xt(root, pool.make(k)), Node::NullPtr);

  Node * l = Node::NullPtr;
  Node * r = Node::NullPtr;
  split_key_dup_rec_xt(root, 2, l, r);
  EXPECT_EQ(root, Node::NullPtr);

  assert_rank_bst(l);
  assert_rank_bst(r);
  EXPECT_EQ(inorder_keys(l), (std::vector<int>{1, 2, 2}));
  EXPECT_EQ(inorder_keys(r), (std::vector<int>{3, 4}));
}

TEST(BinNodeXt, InsertRootXtMakesInsertedNodeRoot)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {2, 1, 3})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  auto * p = pool.make(4);
  ASSERT_NE(insert_root_xt(root, p), Node::NullPtr);
  EXPECT_EQ(root, p);
  assert_rank_bst(root);
  EXPECT_EQ(inorder_keys(root), (std::vector<int>{1, 2, 3, 4}));

  auto * dup = pool.make(2);
  EXPECT_EQ(insert_root_xt(root, dup), Node::NullPtr);
  assert_rank_bst(root);
  EXPECT_EQ(inorder_keys(root), (std::vector<int>{1, 2, 3, 4}));
}

TEST(BinNodeXt, InsertDupRootXtAllowsDuplicatesAndBecomesRoot)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {1, 2, 3})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  auto * p = pool.make(2);
  ASSERT_NE(insert_dup_root_xt(root, p), Node::NullPtr);
  EXPECT_EQ(root, p);
  assert_rank_bst(root);
  EXPECT_EQ(inorder_keys(root), (std::vector<int>{1, 2, 2, 3}));
}

TEST(BinNodeXt, InsertByPosXtMaintainsRankButMayBreakBst)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {1, 2, 3, 4, 5})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  auto * p0 = pool.make(99);
  insert_by_pos_xt(root, p0, 0);
  assert_rank_only(root);
  EXPECT_EQ(inorder_keys(root), (std::vector<int>{99, 1, 2, 3, 4, 5}));
  EXPECT_EQ(KEY(select(root, 0)), 99);
  EXPECT_EQ(KEY(select(root, 1)), 1);

  auto expected = std::vector<int>{99, 1, 2, 3, 4, 5};
  auto * p3 = pool.make(77);
  insert_by_pos_xt(root, p3, 3);
  expected.insert(expected.begin() + 3, 77);
  assert_rank_only(root);
  EXPECT_EQ(inorder_keys(root), expected);

  // out_of_range when pos > COUNT(root)
  auto * bad = pool.make(123);
  EXPECT_THROW(insert_by_pos_xt(root, bad, COUNT(root) + 1), std::out_of_range);
  assert_rank_only(root);
}

TEST(BinNodeXt, SearchOrInsertRootRecXtUsagePattern)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {1, 2, 3})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  auto * p = pool.make(0);
  auto * ret = search_or_insert_root_rec_xt<Node, int>(root, p);
  if (ret == p)
    root = p;

  EXPECT_EQ(root, p);
  assert_rank_bst(root);
  EXPECT_EQ(inorder_keys(root), (std::vector<int>{0, 1, 2, 3}));

  auto * q = pool.make(2);
  auto * ret2 = search_or_insert_root_rec_xt<Node, int>(root, q);
  EXPECT_NE(ret2, q);
  EXPECT_EQ(KEY(ret2), 2);
  // root should remain as-is (only update when ret == inserted node)
  EXPECT_EQ(root, p);
  assert_rank_bst(root);
}

TEST(BinNodeXt, ComparatorGreaterInsertFindRemove)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  Greater cmp;

  for (const int k : {1, 2, 3, 4, 5})
    ASSERT_NE((insert_by_key_xt<Node, Greater>(root, pool.make(k), cmp)), Node::NullPtr);

  ASSERT_TRUE(check_rank_tree(root));
  ASSERT_TRUE((check_bst<Node, Greater>(root, cmp)));
  EXPECT_EQ(inorder_keys(root), (std::vector<int>{5, 4, 3, 2, 1}));

  Node * p = Node::NullPtr;
  const auto pos = find_position<Node, Greater>(root, 3, p, cmp);
  EXPECT_EQ(pos, 2);
  EXPECT_EQ(KEY(p), 3);

  auto * removed = remove_by_key_xt<Node, Greater>(root, 4, cmp);
  ASSERT_NE(removed, Node::NullPtr);
  pool.forget(removed);
  delete removed;
  ASSERT_TRUE(check_rank_tree(root));
  ASSERT_TRUE((check_bst<Node, Greater>(root, cmp)));
  EXPECT_EQ(inorder_keys(root), (std::vector<int>{5, 3, 2, 1}));
}

TEST(BinNodeXt, OutOfRangeExceptions)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (int k : {1, 2, 3})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  EXPECT_THROW(select(root, COUNT(root)), std::out_of_range);
  EXPECT_THROW(select_rec(root, COUNT(root)), std::out_of_range);
  EXPECT_THROW(remove_by_pos_xt(root, COUNT(root)), std::out_of_range);

  Node * ts = Node::NullPtr;
  Node * tg = Node::NullPtr;
  EXPECT_THROW(split_pos_rec(root, COUNT(root) + 1, ts, tg), std::out_of_range);
}

TEST(BinNodeXt, SentinelCountIsZero)
{
  EXPECT_EQ(COUNT(Node::NullPtr), 0u);
}

TEST(BinNodeXt, InsertByKeyMaintainsCountsAndBst)
{
  NodePool pool;
  Node * root = Node::NullPtr;

  for (const int k : {5, 3, 7, 2, 4, 6, 8})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  assert_rank_bst(root);
  EXPECT_EQ(inorder_keys(root), (std::vector<int>{2, 3, 4, 5, 6, 7, 8}));
  EXPECT_EQ(COUNT(root), 7u);
}

TEST(BinNodeXt, InsertRejectsDuplicates)
{
  NodePool pool;
  Node * root = Node::NullPtr;

  ASSERT_NE(insert_by_key_xt(root, pool.make(2)), Node::NullPtr);
  ASSERT_NE(insert_by_key_xt(root, pool.make(1)), Node::NullPtr);
  ASSERT_NE(insert_by_key_xt(root, pool.make(3)), Node::NullPtr);

  auto * dup = pool.make(2);
  EXPECT_EQ(insert_by_key_xt(root, dup), Node::NullPtr);

  assert_rank_bst(root);
}

TEST(BinNodeXt, InsertDupAllowsDuplicatesAndCounts)
{
  NodePool pool;
  Node * root = Node::NullPtr;

  ASSERT_NE(insert_dup_by_key_xt(root, pool.make(2)), Node::NullPtr);
  ASSERT_NE(insert_dup_by_key_xt(root, pool.make(2)), Node::NullPtr);
  ASSERT_NE(insert_dup_by_key_xt(root, pool.make(2)), Node::NullPtr);

  assert_rank_bst(root);
  EXPECT_EQ(COUNT(root), 3u);
}

TEST(BinNodeXt, SearchOrInsertByKeyReturnsExistingOrInserted)
{
  NodePool pool;
  Node * root = Node::NullPtr;

  auto * p = pool.make(10);
  EXPECT_EQ(search_or_insert_by_key_xt(root, p), p);
  assert_rank_bst(root);
  EXPECT_EQ(COUNT(root), 1u);

  auto * q = pool.make(10);
  auto * got = search_or_insert_by_key_xt(root, q);
  EXPECT_NE(got, q);
  EXPECT_EQ(KEY(got), 10);
  assert_rank_bst(root);
  EXPECT_EQ(COUNT(root), 1u);
}

TEST(BinNodeXt, SelectRecAndSelectNeAndSelectParent)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {5, 3, 7, 2, 4, 6, 8})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  for (size_t i = 0; i < COUNT(root); ++i)
    {
      auto * a = select_rec(root, i);
      auto * b = select_ne(root, i);
      auto * c = select(root, i);
      EXPECT_EQ(a, b);
      EXPECT_EQ(a, c);
    }

  Node * parent = Node::NullPtr;
  auto * mid = select(root, 3, parent);
  ASSERT_NE(mid, Node::NullPtr);
  EXPECT_EQ(KEY(mid), 5);
  EXPECT_NE(parent, mid);
}

TEST(BinNodeXt, InorderPositionReturnsRankOrMinusOne)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {5, 3, 7, 2, 4, 6, 8})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  for (size_t i = 0; i < COUNT(root); ++i)
    {
      auto * p = select(root, i);
      Node * out = Node::NullPtr;
      EXPECT_EQ(inorder_position(root, KEY(p), out), static_cast<std::ptrdiff_t>(i));
      EXPECT_EQ(out, p);
    }

  EXPECT_EQ(inorder_position(root, 42), -1);
}

TEST(BinNodeXt, FindPositionContract)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {2, 4, 6, 8})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  Node * p = Node::NullPtr;

  // key smaller than min
  EXPECT_EQ(find_position(root, 1, p), -1);
  EXPECT_EQ(KEY(p), 2);

  // exact key
  EXPECT_EQ(find_position(root, 6, p), 2);
  EXPECT_EQ(KEY(p), 6);

  // between keys
  EXPECT_EQ(find_position(root, 5, p), 1);
  EXPECT_EQ(KEY(p), 6);

  // bigger than max
  EXPECT_EQ(find_position(root, 9, p), 3);
  EXPECT_EQ(p, Node::NullPtr);
}

// Every tree of a few nodes. What a function that finds a position in a
// ranked tree gives depends on the shape of the tree, on which keys repeat
// and on where the key falls among them, and on nothing else, since it only
// compares keys: the tests below try every combination of the three, up to a
// size, against the inorder of the tree.
namespace
{
  /// Every tree of up to this many nodes, with keys that are all different
  constexpr size_t Max_Nodes = 8;

  /// And every one of up to this many with every way of repeating keys
  constexpr size_t Max_Nodes_With_Ties = 6;

  /// The number of binary trees of 0, 1, ... nodes: the Catalan numbers
  constexpr size_t Shapes[Max_Nodes + 1] = {1, 1, 2, 5, 14, 42, 132, 429, 1430};

  /// The trees that for_every_shape() visits: 1 + 1 + 2 * 2 + 5 * 4 +
  /// 14 * 8 + 42 * 16 + 132 * 32 up to 6 nodes, with every way of repeating
  /// keys, and 429 + 1430 of 7 and 8 nodes
  constexpr size_t Every_Shape_Trees = 5034 + 429 + 1430;

  /// The tree number `shape_number` of those of `n` nodes, on the nodes of
  /// the case: the node i is the i-th in inorder. The keys are 10, 20, ...
  /// times `sign`, which is -1 for a tree that Greater orders; the node i has
  /// the key of the one before it if the bit i - 1 of `tie_bits` is set
  struct Shape_Case
  {
    Node nodes[Max_Nodes];  ///< the node i is the i-th in inorder
    Node * parent[Max_Nodes] = {};  ///< of each node; Node::NullPtr at the root
    Node * root = Node::NullPtr;  ///< the root of the tree
    size_t n = 0;  ///< the number of nodes
    size_t shape_number = 0;  ///< the shape among those of n nodes
    size_t tie_bits = 0;  ///< which nodes repeat the key of the one before
    int distinct = 0;  ///< the number of different keys

    /// Builds the tree number `number` of those of `count` nodes, with the
    /// keys that `ties` repeats, times `sign`
    Shape_Case(const size_t count, const size_t number, const size_t ties, const int sign)
      : n(count), shape_number(number), tie_bits(ties)
    {
      for (size_t i = 0; i < n; ++i)
        {
          if (i == 0 or (tie_bits >> (i - 1) & 1) == 0)
            ++distinct;
          KEY(&nodes[i]) = sign * 10 * distinct;
        }
      root = build(0, n, shape_number, Node::NullPtr);
    }

    Shape_Case(const Shape_Case &) = delete;
    Shape_Case & operator = (const Shape_Case &) = delete;

    /// Builds on the nodes first, ..., first + count - 1 the tree number
    /// `number` of those of `count` nodes, as a subtree of `up`: those whose
    /// root has no node at its left go first, each with every right subtree,
    /// and so on
    Node * build(const size_t first, const size_t count, size_t number, Node * up)
    {
      if (count == 0)
        return Node::NullPtr;

      size_t at_left = 0;
      for (; number >= Shapes[at_left] * Shapes[count - 1 - at_left]; ++at_left)
        number -= Shapes[at_left] * Shapes[count - 1 - at_left];
      const size_t at_right = count - 1 - at_left;

      Node * p = &nodes[first + at_left];
      parent[first + at_left] = up;
      LLINK(p) = build(first, at_left, number / Shapes[at_right], p);
      RLINK(p) = build(first + at_left + 1, at_right, number % Shapes[at_right], p);
      COUNT(p) = count;
      return p;
    }

    /// The number of keys that `cmp` puts before `key`
    template <class Compare>
    std::ptrdiff_t before(const int key, Compare & cmp)
    {
      std::ptrdiff_t count = 0;
      for (size_t i = 0; i < n; ++i)
        if (cmp(KEY(&nodes[i]), key))
          ++count;
      return count;
    }

    /// The number of keys that `cmp` does not put after `key`
    template <class Compare>
    std::ptrdiff_t not_after(const int key, Compare & cmp)
    {
      std::ptrdiff_t count = 0;
      for (size_t i = 0; i < n; ++i)
        if (not cmp(key, KEY(&nodes[i])))
          ++count;
      return count;
    }

    /// The node at the position `pos`, or Node::NullPtr if there is none
    Node * at(const std::ptrdiff_t pos) noexcept
    {
      return pos >= 0 and pos < static_cast<std::ptrdiff_t>(n) ? &nodes[pos] : Node::NullPtr;
    }

    /// What the case is, for a failure
    std::string text(const int key) const
    {
      return std::to_string(n) + " nodes, shape " + std::to_string(shape_number)
        + ", ties " + std::to_string(tie_bits) + ", key " + std::to_string(key);
    }

    /// What `p` is, for a failure
    std::string text_of(const Node * p) const
    {
      if (p == nullptr)
        return "nullptr";
      if (p == Node::NullPtr)
        return "Node::NullPtr";
      for (size_t i = 0; i < n; ++i)
        if (p == &nodes[i])
          return "the node " + std::to_string(i);
      return "a node outside the tree";
    }
  };

  /// The checks that fail, and the first of them, so that a defect does not
  /// print a line for each of thousands of trees
  struct Failures
  {
    size_t count = 0;  ///< the checks that failed
    std::string first;  ///< what the first of them was

    /// Counts a check that fails; `what` makes the text of the failure,
    /// only if it is the first
    template <class What>
    void check(const bool ok, What what)
    {
      if (not ok and count++ == 0)
        first = what();
    }
  };

  /// Calls visit(count, shape, ties) for every tree of up to Max_Nodes
  /// nodes, with every way of repeating keys up to Max_Nodes_With_Ties
  /// nodes; gives the number of trees
  template <class Visit>
  size_t for_every_shape(Visit visit)
  {
    size_t trees = 0;
    for (size_t n = 0; n <= Max_Nodes; ++n)
      {
        const size_t tie_sets = n >= 2 and n <= Max_Nodes_With_Ties ? size_t(1) << (n - 1) : 1;
        for (size_t shape = 0; shape < Shapes[n]; ++shape)
          for (size_t ties = 0; ties < tie_sets; ++ties, ++trees)
            visit(n, shape, ties);
      }
    return trees;
  }

  /// Whether `call` throws std::out_of_range
  template <class Call>
  bool throws_out_of_range(Call call)
  {
    try
      {
        call();
      }
    catch (const std::out_of_range &)
      {
        return true;
      }
    return false;
  }

  /// The sign of the keys of a case for a comparison: -1 for Greater
  template <class Compare>
  constexpr int Sign = std::is_same_v<Compare, Greater> ? -1 : 1;

  /// What Throwing_Less throws
  struct Comparison_Thrown
  {
  };

  /// Less, but its comparison number `throw_at` throws
  struct Throwing_Less
  {
    size_t * calls = nullptr;  ///< the comparisons made
    size_t throw_at = 0;  ///< the number of the one that throws

    /// Whether `a` goes before `b`; throws Comparison_Thrown if it is the
    /// comparison number `throw_at`
    bool operator()(const int a, const int b) const
    {
      if (++*calls == throw_at)
        throw Comparison_Thrown();
      return a < b;
    }
  };
}

/// The tests on every tree of a few nodes, with each order of the keys.
template <class Compare>
class BinNodeXtShapes : public Test
{
};

using Shape_Comparisons = Types<Aleph::less<int>, Greater>;
TYPED_TEST_SUITE(BinNodeXtShapes, Shape_Comparisons);

// find_position() of tpl_binNodeXt.H, with the comparison as an lvalue and
// as an rvalue. For a key in the tree, the position of one of its nodes and
// that node; for a key that is not, the number of keys before it minus one,
// with the node of the first key after it, or Node::NullPtr after the
// greatest key. It counted the left subtree of that node twice: with the
// node 100 over a chain of 10, 20, 30 and 40, the key 45 gave 7
TYPED_TEST(BinNodeXtShapes, FindPositionOnEveryTree)
{
  using Compare = TypeParam;
  constexpr int sign = Sign<Compare>;
  Failures failures;
  Node outside;  // what p holds if find_position() does not write it

  const size_t trees = for_every_shape([&] (const size_t n, const size_t shape, const size_t ties)
    {
      Shape_Case c(n, shape, ties, sign);
      Compare cmp;
      for (int step = 1; step <= 2 * c.distinct + 1; ++step)
        {
          const int key = sign * 5 * step;  // between two keys if step is odd
          const std::ptrdiff_t before = c.before(key, cmp);
          const std::ptrdiff_t not_after = c.not_after(key, cmp);

          Node * p = &outside;
          const std::ptrdiff_t pos = find_position(c.root, key, p, cmp);
          Node * q = &outside;
          std::ptrdiff_t pos_by_rvalue = 0;
          if constexpr (sign > 0)
            pos_by_rvalue = find_position(c.root, key, q);
          else
            pos_by_rvalue = find_position(c.root, key, q, Greater());

          const bool ok = before < not_after
            ? pos >= before and pos < not_after and p == c.at(pos)
            : pos == before - 1 and p == c.at(before);
          failures.check(ok and pos_by_rvalue == pos and q == p, [&]
            {
              return c.text(key) + ": " + std::to_string(pos) + " with " + c.text_of(p)
                + ", and with an rvalue " + std::to_string(pos_by_rvalue) + " with "
                + c.text_of(q) + "; keys before it: " + std::to_string(before);
            });
        }
    });

  EXPECT_EQ(trees, Every_Shape_Trees);
  EXPECT_EQ(failures.count, 0u) << "the first: " << failures.first;
}

// The other functions that find a position or a node by descending with the
// counts of the nodes, where the same mistake could be: select() and its
// variants, inorder_position() and inorder_position_of_node() of
// tpl_binNodeXt.H, and inorder_position() and find_position() of
// BinTreeXt_Operation, which the ranked trees call
TYPED_TEST(BinNodeXtShapes, PositionsOnEveryTree)
{
  using Compare = TypeParam;
  constexpr int sign = Sign<Compare>;
  Failures failures;
  Node outside;  // what an output parameter holds if it is not written

  const size_t trees = for_every_shape([&] (const size_t n, const size_t shape, const size_t ties)
    {
      Shape_Case c(n, shape, ties, sign);
      Compare cmp;
      BinTreeXt_Operation<Node, Compare> ops(cmp);

      for (size_t i = 0; i < n; ++i)
        {
          Node * parent = &outside;
          Node * const selected = select(c.root, i, parent);
          failures.check(select(c.root, i) == &c.nodes[i] and select_rec(c.root, i) == &c.nodes[i]
                         and select_ne(c.root, i) == &c.nodes[i] and selected == &c.nodes[i]
                         and parent == c.parent[i]
                         and inorder_position_of_node(c.root, &c.nodes[i], cmp)
                               == static_cast<std::ptrdiff_t>(i), [&]
            {
              return c.text(KEY(&c.nodes[i])) + ": the position " + std::to_string(i)
                + " gave " + c.text_of(select(c.root, i)) + ", with the parent "
                + c.text_of(parent) + ", and the node gave the position "
                + std::to_string(inorder_position_of_node(c.root, &c.nodes[i], cmp));
            });
        }

      Node * parent = &outside;
      failures.check(throws_out_of_range([&] { (void) select(c.root, n); })
                     and throws_out_of_range([&] { (void) select_rec(c.root, n); })
                     and throws_out_of_range([&] { (void) select(c.root, n, parent); }), [&]
        {
          return c.text(0) + ": a select() of the position " + std::to_string(n)
            + " did not throw out_of_range";
        });

      for (int step = 1; step <= 2 * c.distinct + 1; ++step)
        {
          const int key = sign * 5 * step;  // between two keys if step is odd
          const std::ptrdiff_t before = c.before(key, cmp);
          const std::ptrdiff_t not_after = c.not_after(key, cmp);
          const bool in_tree = before < not_after;

          // A position of the key, with its node if `p` is not null; -1 if
          // the key is not in the tree
          const auto right = [&] (const std::ptrdiff_t pos, Node * const * p)
            {
              if (not in_tree)
                return pos == -1;
              return pos >= before and pos < not_after and (p == nullptr or *p == c.at(pos));
            };

          Node * p1 = &outside;
          Node * p2 = &outside;
          Node * p3 = &outside;
          const std::ptrdiff_t by_lvalue = inorder_position(c.root, key, p1, cmp);
          const std::ptrdiff_t without_node = inorder_position(c.root, key, cmp);
          std::ptrdiff_t by_rvalue = 0;
          std::ptrdiff_t without_node_by_rvalue = 0;
          if constexpr (sign > 0)
            {
              by_rvalue = inorder_position(c.root, key, p2);
              without_node_by_rvalue = inorder_position(c.root, key);
            }
          else
            {
              by_rvalue = inorder_position(c.root, key, p2, Greater());
              without_node_by_rvalue = inorder_position(c.root, key, Greater());
            }
          const std::ptrdiff_t by_ops = ops.inorder_position(c.root, key, p3);

          // For a key that is not in the tree, the find_position() of
          // BinTreeXt_Operation gives the number of keys before it and the
          // first node after it, whatever the shape of the tree; but -1 and
          // the first node if every key is after it, the number of keys and
          // the last node if every key is before it, and 0 and nullptr in an
          // empty tree
          Node * p4 = &outside;
          const std::ptrdiff_t found = ops.find_position(c.root, key, p4);
          const std::ptrdiff_t size = static_cast<std::ptrdiff_t>(n);
          const std::ptrdiff_t want = before == 0 and size > 0 ? -1 : before;
          Node * const want_node = size == 0 ? nullptr : c.at(before < size ? before : size - 1);
          const bool found_right = in_tree
            ? found >= before and found < not_after and p4 == c.at(found)
            : found == want and p4 == want_node;

          Node stranger(key);  // the key, in a node outside the tree
          const std::ptrdiff_t of_stranger = inorder_position_of_node(c.root, &stranger, cmp);

          failures.check(right(by_lvalue, &p1) and right(by_rvalue, &p2)
                         and right(without_node, nullptr) and right(without_node_by_rvalue, nullptr)
                         and right(by_ops, &p3) and found_right and of_stranger == -1, [&]
            {
              return c.text(key) + ": inorder_position() gave " + std::to_string(by_lvalue)
                + " with " + c.text_of(p1) + ", " + std::to_string(by_rvalue) + " with "
                + c.text_of(p2) + ", " + std::to_string(without_node) + " and "
                + std::to_string(without_node_by_rvalue) + "; that of BinTreeXt_Operation "
                + std::to_string(by_ops) + " with " + c.text_of(p3) + "; its find_position() "
                + std::to_string(found) + " with " + c.text_of(p4)
                + "; inorder_position_of_node() of a node outside the tree "
                + std::to_string(of_stranger) + "; keys before it: " + std::to_string(before);
            });
        }
    });

  EXPECT_EQ(trees, Every_Shape_Trees);
  EXPECT_EQ(failures.count, 0u) << "the first: " << failures.first;
}

// find_position() lets what any of its comparisons throws reach the caller,
// and then it has not written p
TEST(BinNodeXt, FindPositionWhenTheComparisonThrows)
{
  static_assert(noexcept(find_position(std::declval<Node *>(), 0, std::declval<Node *&>(),
                                       std::declval<Aleph::less<int> &>())));
  static_assert(not noexcept(find_position(std::declval<Node *>(), 0, std::declval<Node *&>(),
                                           std::declval<Throwing_Less &>())));

  constexpr size_t Max_Nodes_Throwing = 4;
  Failures failures;
  size_t thrown = 0;
  Node outside;  // what p holds if find_position() does not write it

  for_every_shape([&] (const size_t n, const size_t shape, const size_t ties)
    {
      if (n > Max_Nodes_Throwing)
        return;

      Shape_Case c(n, shape, ties, 1);
      for (int step = 1; step <= 2 * c.distinct + 1; ++step)
        {
          const int key = 5 * step;  // between two keys if step is odd
          Aleph::less<int> less;
          Node * expected_node = &outside;
          const std::ptrdiff_t expected = find_position(c.root, key, expected_node, less);

          for (size_t throw_at = 1; ; ++throw_at)
            {
              size_t calls = 0;
              Throwing_Less cmp{&calls, throw_at};
              Node * p = &outside;
              try
                {
                  const std::ptrdiff_t pos = find_position(c.root, key, p, cmp);
                  failures.check(pos == expected and p == expected_node, [&]
                    {
                      return c.text(key) + ": " + std::to_string(pos) + " with "
                        + c.text_of(p) + " with Throwing_Less, " + std::to_string(expected)
                        + " with " + c.text_of(expected_node) + " with less";
                    });
                  break;
                }
              catch (const Comparison_Thrown &)
                {
                  ++thrown;
                  failures.check(p == &outside and calls == throw_at, [&]
                    {
                      return c.text(key) + ": when the comparison " + std::to_string(throw_at)
                        + " threw, p was " + c.text_of(p);
                    });
                }
            }
        }
    });

  EXPECT_GT(thrown, 0u);
  EXPECT_EQ(failures.count, 0u) << "the first: " << failures.first;
}

TEST(BinNodeXt, SplitPosRecAndJoinExclusiveRoundtrip)

{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {1, 2, 3, 4, 5, 6, 7})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  Node * l = Node::NullPtr;
  Node * r = Node::NullPtr;
  split_pos_rec(root, 3, l, r);
  EXPECT_EQ(root, Node::NullPtr);

  assert_rank_bst(l);
  assert_rank_bst(r);
  EXPECT_EQ(inorder_keys(l), (std::vector<int>{1, 2, 3}));
  EXPECT_EQ(inorder_keys(r), (std::vector<int>{4, 5, 6, 7}));

  Node * joined = join_exclusive_xt(l, r);
  EXPECT_EQ(l, Node::NullPtr);
  EXPECT_EQ(r, Node::NullPtr);

  assert_rank_bst(joined);
  EXPECT_EQ(inorder_keys(joined), (std::vector<int>{1, 2, 3, 4, 5, 6, 7}));
}

TEST(BinNodeXt, RemoveByPosAndRemoveByKey)
{
  NodePool pool;
  Node * root = Node::NullPtr;
  for (const int k : {1, 2, 3, 4, 5, 6, 7})
    ASSERT_NE(insert_by_key_xt(root, pool.make(k)), Node::NullPtr);

  auto * removed = remove_by_pos_xt(root, 3);
  ASSERT_NE(removed, Node::NullPtr);
  EXPECT_EQ(KEY(removed), 4);
  EXPECT_EQ(COUNT(removed), 1u);
  assert_rank_bst(root);

  pool.forget(removed);
  delete removed;

  auto * removed2 = remove_by_key_xt(root, 6);
  ASSERT_NE(removed2, Node::NullPtr);
  EXPECT_EQ(KEY(removed2), 6);
  pool.forget(removed2);
  delete removed2;

  assert_rank_bst(root);
  EXPECT_EQ(inorder_keys(root), (std::vector<int>{1, 2, 3, 5, 7}));
}

TEST(BinNodeXt, RotationsMaintainRankInvariant)
{
  NodePool pool;

  auto * p = pool.make(2);
  LLINK(p) = pool.make(1);
  RLINK(p) = pool.make(3);
  COUNT(LLINK(p)) = 1;
  COUNT(RLINK(p)) = 1;
  COUNT(p) = 3;

  const auto before = inorder_keys(p);
  auto * q = rotate_to_right_xt(p);
  assert_rank_bst(q);
  EXPECT_EQ(inorder_keys(q), before);

  auto * r = rotate_to_left_xt(q);
  assert_rank_bst(r);
  EXPECT_EQ(inorder_keys(r), before);
}

TEST(BinNodeXt, Property_RandomInsertRemove_CountsAndOrder)
{
  NodePool pool;
  Node * root = Node::NullPtr;

  std::mt19937 rng(12345);
  std::uniform_int_distribution<int> dist(0, 400);

  std::set<int> oracle;

  for (int i = 0; i < 300; ++i)
    {
      int k = dist(rng);
      auto * p = pool.make(k);
      auto * ins = insert_by_key_xt(root, p);
      if (ins == Node::NullPtr)
        {
          // duplicate
          pool.forget(p);
          delete p;
        }
      else
        oracle.insert(k);

      assert_rank_bst(root);
      EXPECT_EQ(inorder_keys(root), std::vector<int>(oracle.begin(), oracle.end()));
    }

  for (int i = 0; i < 200; ++i)
    {
      int k = dist(rng);
      if (auto * removed = remove_by_key_xt(root, k); removed != Node::NullPtr)
        {
          oracle.erase(k);
          pool.forget(removed);
          delete removed;
        }
      assert_rank_bst(root);
      EXPECT_EQ(inorder_keys(root), std::vector<int>(oracle.begin(), oracle.end()));
    }
}
