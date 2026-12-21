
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


/** @file tpl_tdRbTreeRk.H
 *  @brief Top-down Red-Black tree with rank support.
 *
 *  Extends top-down RB tree with subtree size counts for
 *  O(log n) select() and position() operations.
 *
 *  ## Features
 *  - select(k): Find k-th smallest element
 *  - position(key): Find rank of key
 *  - O(log n) insert with rank updates
 *
 *  @see tpl_tdRbTree.H Base implementation
 *  @see tpl_rbRk.H Bottom-up variant with rank
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_TDRBTREERK_H
# define TPL_TDRBTREERK_H

# include <cstddef>
# include <functional>
# include <limits>
# include <tpl_binNode.H>
# include <tpl_binNodeUtils.H>
# include <tpl_binNodeXt.H>
# include <tpl_binTreeOps.H>
# include <tpl_tdRbTree.H>
# include <tpl_balancedTree.H>
# include <rbNodeRk.H>
# include <ah-concepts.H>

namespace Aleph
{

/** @brief Top-down red-black tree with rank support (select/position).
    
    This class extends the top-down red-black tree algorithm with subtree
    counters in each node, enabling O(log n) operations for:
    - select(i): Get the i-th smallest element
    - position(key): Get the rank/position of a key
    - find_position(key): Find position even if key doesn't exist
    - split_pos(pos, t1, t2): Split tree by position
    
    @par Complexity:
    - search, select, position: O(log n)
    - insert, remove: O(log n); they note down the nodes that they go
      through, only to put their counters right
    
    @par Advantages over bottom-up:
    - Single-pass descent for insert (rotations done on the way down)
    - O(1) size() operation
    - O(log n) indexed access (select)
    - O(log n) position queries
    
    @tparam NodeType Node template (typically RbNodeRk or RbNodeRkVtl).
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor for ordering keys.
    
    @see Gen_Rb_Tree_Rk Bottom-up red-black tree with rank support.
    @see GenTdRbTree Top-down red-black tree without rank support.
    @ingroup Trees
 */
template <template <class> class NodeType, typename Key, 
          class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
class GenTdRbTreeRk : public Balanced_Tree_Rk<GenTdRbTree<NodeType, Key, Compare>>
{
  using Base = Balanced_Tree_Rk<GenTdRbTree<NodeType, Key, Compare>>;

public:
  using Node = NodeType<Key>;
  using key_type = Key;
  using compare_type = Compare;
  static constexpr size_t PATH_STACK_CAPACITY = 128;
  static_assert(PATH_STACK_CAPACITY >= 2 * std::numeric_limits<size_t>::digits,
                "PATH_STACK_CAPACITY too small for red-black worst-case height");

  using Base::Base;

  /** @brief Remove node at position i.
      @param i Zero-based position.
      @return Pointer to removed node.
      @throw out_of_range if i >= size().
   */
  Node* remove_pos(size_t i)
  {
    return this->remove(KEY(this->select(i)));
  }

  /** @brief Split tree by position.
      @param pos Split position; if it is not less than the size, all the
      nodes go to `t1`.
      @param t1 Receives nodes [0, pos).
      @param t2 Receives nodes [pos, size).
      @pre If `t1` or `t2` are not empty, the comparison does not throw; if
      it does, the program ends (`std::terminate()`).
      @note \f$O(\lg n)\f$, without any comparison, if `t1` and `t2` are
      empty. If one of them is not, the nodes that it receives are inserted
      into it one by one.
   */
  void split_pos(size_t pos, GenTdRbTreeRk & t1, GenTdRbTreeRk & t2) noexcept
  {
    split_balanced_by_pos<Rb_Subtree<Node>>(*this, pos, t1, t2);
  }

  /// Verify tree properties. It throws what the comparator throws.
  bool verify() const
  {
    return is_red_black_bst_rk(this->root, this->cmp);
  }

  /// Iterator
  struct Iterator : public BinNodeInfixIterator<Node>
  {
    Iterator(GenTdRbTreeRk & t) : BinNodeInfixIterator<Node>(t.getRoot()) {}
    Iterator(const GenTdRbTreeRk & t) : BinNodeInfixIterator<Node>(t.getRoot()) {}
  };
};

/** @brief Top-down red-black tree with rank (no virtual destructor).
    @tparam Key Key type.
    @tparam Compare Comparison functor.
 */
template <typename Key, class Compare = Aleph::less<Key>>
class TdRbTreeRk : public GenTdRbTreeRk<RbNodeRk, Key, Compare>
{
  using Base = GenTdRbTreeRk<RbNodeRk, Key, Compare>;
public:
  using Base::Base;
};

/** @brief Top-down red-black tree with rank (virtual destructor).
    @tparam Key Key type.
    @tparam Compare Comparison functor.
 */
template <typename Key, class Compare = Aleph::less<Key>>
class TdRbTreeRkVtl : public GenTdRbTreeRk<RbNodeRkVtl, Key, Compare>
{
  using Base = GenTdRbTreeRk<RbNodeRkVtl, Key, Compare>;
public:
  using Base::Base;
};

} // namespace Aleph

# endif /* TPL_TDRBTREERK_H */
