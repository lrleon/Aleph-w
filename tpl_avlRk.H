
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

/** @file tpl_avlRk.H
 *  @brief AVL tree with rank (order statistics).
 *
 *  AVL tree augmented with subtree sizes for order statistics.
 *  Combines strict balance with rank queries.
 *
 *  ## Features
 *  - select(k): O(log n) k-th element
 *  - position(x): O(log n) rank of element
 *  - Strictly balanced (height ≤ 1.44 log n)
 *
 *  @see tpl_avl.H Base AVL tree
 *  @see tpl_rbRk.H RB tree with rank
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_AVLRK_H
#define TPL_AVLRK_H

#include <algorithm>
#include <cstddef>
#include <ahFunction.H>
#include <tpl_arrayStack.H>
#include <tpl_binNodeXt.H>
#include <tpl_binTreeOps.H>
#include <tpl_binNodeUtils.H>
#include <tpl_avl.H>
#include <tpl_balancedTree.H>
#include <avlNodeRk.H>
#include <ah-errors.H>
#include <ah-concepts.H>

namespace Aleph {
/** @brief AVL balanced binary search tree with rank (order statistics).

    An AVL tree is a self-balancing binary search tree where the heights
    of the two child subtrees of any node differ by at most one.
    This guarantees O(log n) worst-case time complexity for search,
    insertion, and deletion operations.

    The maximum height of an AVL tree with n nodes is bounded by:
    \f$ 1.4404 \lg{(n + 2)} - 0.3277 \f$

    This extended version maintains a count in each node representing
    the number of nodes in its subtree, enabling O(log n) operations
    for selecting by position and finding the position of a key.

    @tparam NodeType Template for the node type (typically AvlNodeRk).
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor for ordering keys.

    @par Complexity:
    - Search: O(log n) worst case
    - Insert: O(log n) worst case
    - Delete: O(log n) worst case
    - Select: O(log n) worst case
    - Position: O(log n) worst case
    - Space: O(n)

    @par Example:
    @code
    Avl_Tree_Rk<int> tree;
    tree.insert(new Avl_Tree_Rk<int>::Node(42));
    tree.insert(new Avl_Tree_Rk<int>::Node(17));
    auto node = tree.select(0);  // Get smallest element
    auto [pos, found] = tree.position(42);  // Get position of key 42
    @endcode

    @note This is a low-level implementation that manages raw nodes.
          For automatic memory management, use DynSetAvlTreeRk instead.

    @see Avl_Tree_Rk Convenient typedef with default node type.
    @see Avl_Tree_Rk_Vtl Version with virtual destructor nodes.
    @see tpl_avl.H Base AVL tree without rank operations.
    @ingroup Trees
*/
template <template <typename> class NodeType, typename Key, class Compare>
  requires StrictWeakOrder<Compare, Key>
class Gen_Avl_Tree_Rk
  : public Joinable_Balanced_Tree_Rk<Gen_Avl_Tree<NodeType, Key, Compare>,
                                Avl_Subtree<NodeType<Key>>>
{
  using Base = Joinable_Balanced_Tree_Rk<Gen_Avl_Tree<NodeType, Key, Compare>,
                                    Avl_Subtree<NodeType<Key>>>;

public:
  using Node = NodeType<Key>;  ///< The type of node
  using key_type = Key;        ///< The key type
  using Base::Base;

  /// Return true if the tree is a valid AVL tree with correct counters
  /// and its keys are in order. It throws what the comparator throws.
  [[nodiscard]] bool verify() const
  {
    return is_avl_rk(this->root) and check_bst(this->root, this->cmp);
  }

  /** @brief Iterator over the nodes.

      This class allows traversing the tree nodes in sorted order
      according to the comparison criterion specified at tree
      instantiation.

      @ingroup Trees
  */
  class Iterator : public BinTreeXt_Iterator<Gen_Avl_Tree_Rk, Node, Key, Compare>
  {
    using Base_Iterator = BinTreeXt_Iterator<Gen_Avl_Tree_Rk, Node, Key, Compare>;

  public:
    using Base_Iterator::Base_Iterator;
    using Base_Iterator::operator =;
  };  // end class Iterator
};

/** @brief Ranked AVL tree with nodes without a virtual destructor.

    Each node maintains a subtree counter for logarithmic select and
    position operations while preserving AVL height balance.

    @tparam Key the key type stored in the tree nodes.
    @tparam Compare key comparison class; by default, this is the
    less-than relational operator for type Key.
    @see Avl_Tree_Rk_Vtl
    @ingroup Trees
*/
template <typename Key, class Compare = Aleph::less<Key>>
  requires StrictWeakOrder<Compare, Key>
struct Avl_Tree_Rk : public Gen_Avl_Tree_Rk<AvlNodeRk, Key, Compare>
{
  using Base = Gen_Avl_Tree_Rk<AvlNodeRk, Key, Compare>;
  using Base::Base;
};

/** @brief Ranked AVL tree with nodes with a virtual destructor.

    Each node maintains a subtree counter for logarithmic select and
    position operations while preserving AVL height balance.

    @tparam Key the key type stored in the tree nodes.
    @tparam Compare key comparison class; by default, this is the
    less-than relational operator for type Key.
    @see Avl_Tree_Rk
    @ingroup Trees
*/
template <typename Key, class Compare = Aleph::less<Key>>
  requires StrictWeakOrder<Compare, Key>
struct Avl_Tree_Rk_Vtl : public Gen_Avl_Tree_Rk<AvlNodeRkVtl, Key, Compare>
{
  using Base = Gen_Avl_Tree_Rk<AvlNodeRkVtl, Key, Compare>;
  using Base::Base;
};
}  // end namespace Aleph

#endif  // TPL_AVLRK_H
