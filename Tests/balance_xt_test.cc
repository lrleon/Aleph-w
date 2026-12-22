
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
 * @file balance_xt_test.cc
 * @brief Tests of select_gotoup_root() and balance_tree() of tpl_balanceXt.H,
 *        on every binary search tree of up to 8 nodes
 */

#include <cstddef>
#include <limits>
#include <stdexcept>

#include <gtest/gtest.h>

#include <tpl_array.H>
#include <tpl_balanceXt.H>
#include <tpl_binNodeUtils.H>

using namespace Aleph;

namespace
{
  using Node = BinNodeXt<int>;

  // The preorder of each binary search tree of the keys lo, lo + 1, ...,
  // hi - 1: inserting the keys in that order into an empty tree builds it
  Array<Array<int>> preorders(const int lo, const int hi)
  {
    Array<Array<int>> all;
    if (lo == hi)
      {
        all.append(Array<int>());
        return all;
      }

    for (int r = lo; r < hi; ++r)
      {
        const Array<Array<int>> lefts = preorders(lo, r);
        const Array<Array<int>> rights = preorders(r + 1, hi);
        for (const Array<int> & left : lefts)
          for (const Array<int> & right : rights)
            {
              Array<int> order;
              order.append(r);
              for (const int k : left)
                order.append(k);
              for (const int k : right)
                order.append(k);
              all.append(std::move(order));
            }
      }
    return all;
  }

  // The tree that inserting the keys of preorder, in that order, builds
  Node * build(const Array<int> & preorder)
  {
    Node * root = Node::NullPtr;
    for (const int k : preorder)
      insert_by_key_xt(root, new Node(k));
    return root;
  }

  Array<int> preorder_keys(Node * root)
  {
    Array<int> keys;
    prefix_for_each<Node>(root, [&keys] (Node * p) { keys.append(KEY(p)); });
    return keys;
  }

  Array<int> inorder_keys(Node * root)
  {
    Array<int> keys;
    infix_for_each<Node>(root, [&keys] (Node * p) { keys.append(KEY(p)); });
    return keys;
  }

  Array<int> keys_below(const int n)
  {
    Array<int> keys;
    for (int k = 0; k < n; ++k)
      keys.append(k);
    return keys;
  }

  // Whether the two subtrees of each node differ in size by one at most
  bool perfectly_balanced(Node * root)
  {
    bool balanced = true;
    infix_for_each<Node>(root, [&balanced] (Node * p)
    {
      const size_t l = COUNT(LLINK(p));
      const size_t r = COUNT(RLINK(p));
      if (l > r + 1 or r > l + 1)
        balanced = false;
    });
    return balanced;
  }
} // namespace

// Each position of each tree goes up to the root, and the tree keeps its
// keys, their order and the right counters
TEST(BalanceXt, SelectGotoupRootLiftsEachPositionToTheRoot)
{
  for (int n = 1; n <= 7; ++n)
    for (const Array<int> & preorder : preorders(0, n))
      for (int i = 0; i < n; ++i)
        {
          Node * root = build(preorder);
          root = select_gotoup_root(root, static_cast<size_t>(i));
          EXPECT_EQ(KEY(root), i) << "n = " << n << ", i = " << i;
          EXPECT_EQ(COUNT(root), static_cast<size_t>(n));
          EXPECT_TRUE(check_rank_tree(root));
          EXPECT_TRUE(check_bst<Node>(root));
          EXPECT_EQ(inorder_keys(root), keys_below(n));
          destroyRec(root);
        }
}

// A position out of the tree throws, and leaves the tree as it was
TEST(BalanceXt, SelectGotoupRootRejectsAPositionOutOfTheTree)
{
  for (int n = 1; n <= 6; ++n)
    for (const Array<int> & preorder : preorders(0, n))
      for (const size_t i : {static_cast<size_t>(n), static_cast<size_t>(n) + 1,
                             std::numeric_limits<size_t>::max()})
        {
          Node * root = build(preorder);
          EXPECT_THROW(select_gotoup_root(root, i), std::out_of_range)
            << "n = " << n << ", i = " << i;
          EXPECT_EQ(preorder_keys(root), preorder);
          EXPECT_TRUE(check_rank_tree(root));
          destroyRec(root);
        }
}

// Every tree, the empty one included, comes back with its keys in order,
// the right counters and subtrees that differ in size by one at most
TEST(BalanceXt, BalanceTreeBalancesEveryShape)
{
  for (int n = 0; n <= 8; ++n)
    for (const Array<int> & preorder : preorders(0, n))
      {
        Node * root = balance_tree(build(preorder));
        EXPECT_EQ(COUNT(root), static_cast<size_t>(n));
        EXPECT_TRUE(check_rank_tree(root));
        EXPECT_TRUE(perfectly_balanced(root)) << "n = " << n;
        EXPECT_EQ(inorder_keys(root), keys_below(n));
        destroyRec(root);
      }
}
