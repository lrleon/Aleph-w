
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


/** @file tpl_hRbTreeRk.H
    @brief Hybrid top-down/bottom-up red-black tree with rank support.
    
    This file implements a red-black tree that uses:
    - Top-down insertion with proactive color flipping
    - Bottom-up deletion with stack-based ancestor tracking
    - Subtree size counts for O(log n) rank operations
    
    This hybrid approach achieves O(log n) for ALL operations including
    insert, remove, search, select, and position.
*/

# ifndef TPL_HTDRBTREERK_H
# define TPL_HTDRBTREERK_H

# ifdef DEBUG
# include <cmath>
# include <cstddef>
# endif
# include <stdexcept>
# include <ah-errors.H>
# include <tpl_binNode.H>
# include <tpl_binNodeUtils.H>
# include <tpl_binNodeXt.H>
# include <tpl_binTreeOps.H>
# include <tpl_arrayStack.H>
# include <tpl_hRbTree.H>
# include <tpl_balancedTree.H>
# include <rbNodeRk.H>
# include <ah-concepts.H>

namespace Aleph
{

/** @brief Hybrid top-down/bottom-up red-black tree with rank support.
    
    This class implements a self-balancing binary search tree with O(log n)
    rank operations (select, position). It combines:
    
    - **Insertion**: Top-down with proactive color flipping and stack tracking
    - **Deletion**: Bottom-up using a stack to track ancestors
    - **Rank operations**: Subtree counts maintained during all operations
    
    @par Complexity (ALL O(log n)):
    - search, insert, remove: O(log n)
    - select(i): O(log n) - get i-th smallest element
    - position(key): O(log n) - get rank of a key
    - find_position(key): O(log n) - get insertion position
    - size(): O(1)
    
    @tparam Key The type of keys stored in the tree
    @tparam Compare Comparison functor (default: Aleph::less<Key>)
    
    @see HtdRbTree Hybrid tree without rank support
    @see Gen_Rb_Tree_Rk Bottom-up tree with rank
    @see GenTdRbTreeRk Top-down tree with rank
    @ingroup Trees
    @author Leandro Rabindranath León
*/
template <class Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
class HtdRbTreeRk : public Balanced_Tree_Rk<Gen_HtdRbTree<RbNodeRk, Key, Compare>>
{
  using Base = Balanced_Tree_Rk<Gen_HtdRbTree<RbNodeRk, Key, Compare>>;

public:
  using Node = RbNodeRk<Key>;
  using key_type = Key;
  using Base::Base;

  /** @brief Remove element at position i.
      
      @param i Position (0-indexed)
      @return Removed node
      @throw std::out_of_range if i >= size()
  */
  Node * remove_pos(size_t i)
  {
    ah_out_of_range_error_if(i >= this->size()) << "remove_pos: position " << i << " out of range";
    return this->remove(KEY(this->select(i)));
  }

  /** @brief Split tree at position.
      
      After split:
      - t1 contains elements at positions [0, pos)
      - t2 contains elements at positions [pos, size())
      - this tree becomes empty
      
      @param pos Split position
      @param t1 Tree for left part
      @param t2 Tree for right part
      @throw std::out_of_range if `pos > size()`
      @note \f$O(\lg n)\f$, without any comparison. `t1` and `t2` are reset
      first: the nodes that they had are not freed.
  */
  void split_pos(size_t pos, HtdRbTreeRk & t1, HtdRbTreeRk & t2)
  {
    ah_out_of_range_error_if(pos > this->size()) << "split_pos: position " << pos << " out of range";
    
    t1.reset();
    t2.reset();
    
    split_balanced_by_pos<Rb_Subtree<Node>>(*this, pos, t1, t2);
  }

  /** @brief Verify red-black and rank invariants.
      
      @return true if all invariants hold
      @throw what the comparator throws.
  */
  bool verify() const
  {
    return is_red_black_bst_rk(this->root, this->cmp);
  }

public:
  /// In-order iterator
  struct Iterator : public BinNodeInfixIterator<Node>
  {
    Iterator(HtdRbTreeRk & t) noexcept
      : BinNodeInfixIterator<Node>(t.getRoot()) {}

    Iterator(const HtdRbTreeRk & t) noexcept
      : BinNodeInfixIterator<Node>(const_cast<HtdRbTreeRk &>(t).getRoot()) {}
  };
};

/** @brief Hybrid RB tree with rank and virtual destructor. */
template <class Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
class HtdRbTreeRkVtl : public HtdRbTreeRk<Key, Compare>
{
public:
  using Base = HtdRbTreeRk<Key, Compare>;
  using Node = typename Base::Node;
  using Base::Base;
};

} // namespace Aleph

#endif /* TPL_HTDRBTREERK_H */

