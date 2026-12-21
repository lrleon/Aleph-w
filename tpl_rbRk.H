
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


/** @file tpl_rbRk.H
 *  @brief Red-Black tree with rank (order statistics).
 *
 *  Bottom-up RB tree augmented with subtree sizes for
 *  order statistics queries.
 *
 *  ## Features
 *  - select(k): O(log n) k-th element
 *  - position(x): O(log n) rank of element
 *  - split_pos(): Split at position
 *
 *  @see tpl_rb_tree.H Base RB tree
 *  @see tpl_avlRk.H AVL with rank
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_RBRK_H
# define TPL_RBRK_H

# include <cstddef>
# include <ahFunction.H>
# include <tpl_arrayStack.H>
# include <tpl_binNodeUtils.H>
# include <tpl_binNodeXt.H>
# include <tpl_binTreeOps.H>
# include <tpl_rb_tree.H>
# include <tpl_balancedTree.H>
# include <rbNodeRk.H>
# include <ah-errors.H>
# include <ah-concepts.H>

namespace Aleph {

/** @brief Red-black tree with rank support (select/position operations).

    This class extends the standard red-black tree with subtree size counts,
    enabling efficient O(log n) rank-based operations:
    
    - **select(i)**: Get the i-th smallest element (0-indexed)
    - **position(key)**: Get the rank/position of a key
    - **find_position(key)**: Get insertion position even if key doesn't exist
    - **split_pos(pos, t1, t2)**: Split tree at a position
    - **remove_pos(i)**: Remove element at position i
    
    @par How it works:
    Each node stores a `count` field representing the number of nodes in its
    subtree (including itself). Rotations update these counts to maintain the
    invariant. This adds O(1) overhead per rotation but enables O(log n) ranked
    operations.
    
    @par Complexity:
    - All basic operations (search, insert, remove): O(log n)
    - Rank operations (select, position): O(log n)
    - Space: O(n) + O(log n) for stack during operations
    
    @par Example:
    @code
    Rb_Tree_Rk<int> tree;
    for (int i = 0; i < 100; ++i)
        tree.insert(new Rb_Tree_Rk<int>::Node(i));
    
    // Get 50th smallest element
    auto node = tree.select(49);  // 0-indexed, returns node with key 49
    
    // Get position of key 42
    auto [pos, found] = tree.position(42);  // pos = 42, found points to node
    @endcode
    
    @tparam NodeType Node template (RbNodeRk or RbNodeRkVtl).
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor for ordering keys.
    
    @see Gen_Rb_Tree Basic red-black tree without rank support.
    @see GenTdRbTreeRk Top-down red-black with rank.
    @ingroup Trees
*/
template <template <typename> class NodeType, typename Key, class Compare>
    requires StrictWeakOrder<Compare, Key>
class Gen_Rb_Tree_Rk
  : public Joinable_Balanced_Tree_Rk<Gen_Rb_Tree<NodeType, Key, Compare>,
                                Rb_Subtree<NodeType<Key>>>
{
  using Base = Joinable_Balanced_Tree_Rk<Gen_Rb_Tree<NodeType, Key, Compare>,
                                    Rb_Subtree<NodeType<Key>>>;

public:
  using Node = NodeType<Key>;  ///< The type of node
  using key_type = Key;        ///< The key type
  using Base::Base;

  /// Return true if the tree is a valid red-black tree with correct
  /// counters and its keys are in order. It throws what the comparator
  /// throws.
  [[nodiscard]] bool verify() const { return is_red_black_bst_rk(this->root, this->cmp); }

  /** Iterator on nodes of the tree.

      The visit order is inorder.

      @ingroup Trees
  */
  class Iterator : public BinTreeXt_Iterator<Gen_Rb_Tree_Rk, Node, Key, Compare>
  {
    using Base_Iterator = BinTreeXt_Iterator<Gen_Rb_Tree_Rk, Node, Key, Compare>;

  public:

    using Base_Iterator::Base_Iterator;
    using Base_Iterator::operator=;
  }; // end class Iterator
};


/** Red-Black binary search tree with nodes without virtual destructor and
    with subtree counters for select/position operations.

    @param Key key type stored in the tree nodes.
    @param Compare comparison functor between keys.
    @see Rb_Tree_Rk_Vtl
    @ingroup Trees
*/
template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Rb_Tree_Rk : public Gen_Rb_Tree_Rk<RbNodeRk, Key, Compare>
{
  using Base = Gen_Rb_Tree_Rk<RbNodeRk, Key, Compare>;
  using Base::Base;
};


/** Red-Black binary search tree with virtual destructor in its nodes and
    with subtree counters for select/position operations.

    @param Key key type stored in the tree nodes.
    @param Compare comparison functor between keys.
    @see Rb_Tree_Rk
    @ingroup Trees
*/
template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Rb_Tree_Rk_Vtl : public Gen_Rb_Tree_Rk<RbNodeRkVtl, Key, Compare>
{
  using Base = Gen_Rb_Tree_Rk<RbNodeRkVtl, Key, Compare>;
  using Base::Base;
};


} // end namespace Aleph

# endif // TPL_RBRK_H
