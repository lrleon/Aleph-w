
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


/** @file treapNode.H
 *  @brief Treap node definition with BST key and heap priority.
 *
 *  This file defines the TreapNode structure for treaps - a randomized
 *  data structure combining binary search tree and heap properties.
 *
 *  ## Treap Properties
 *
 *  A treap maintains two invariants simultaneously:
 *  1. **BST property**: Left descendants < node < right descendants (keys)
 *  2. **Min-heap property**: Parent priority ≤ child priorities
 *
 *  The random priorities ensure expected O(log n) height regardless
 *  of insertion order.
 *
 *  ## Why Treaps?
 *
 *  | Feature | Treap | AVL/RB |
 *  |---------|-------|--------|
 *  | Balance | Probabilistic | Guaranteed |
 *  | Code complexity | Simple | Complex |
 *  | Expected height | 1.99 log n | 1.44 log n |
 *  | Worst case | O(n) unlikely | O(log n) |
 *
 *  @see tpl_treap.H Treap implementation
 *  @see tpl_rand_tree.H Randomized BST
 *
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TREAPNODE_H
# define TREAPNODE_H

# include <limits.h> 
# include <tpl_binNode.H>
# include <tpl_binNodeUtils.H>

using namespace Aleph;

namespace Aleph {

/// Maximum priority value (used for sentinel/leaves)
const long Max_Priority = ULONG_MAX; 

/// Minimum priority value
const long Min_Priority = 0; 

/**
 * @brief Data portion of a treap node.
 *
 * Stores the random priority used to maintain heap property.
 * Lower priority values are closer to the root.
 *
 * @ingroup Trees
 */
class TreapNode_Data
{
  unsigned long priority;  ///< Random priority for heap property

public:

  /// Default constructor sets maximum priority
  TreapNode_Data() noexcept : priority (Max_Priority) {}

  /// Sentinel constructor also uses maximum priority
  TreapNode_Data(SentinelCtor) noexcept : priority (Max_Priority) {}

  /// Get reference to priority value
  unsigned long & getPriority() noexcept { return priority; }

  /// Reset (no-op for treap nodes)
  void reset() noexcept { /* empty */ }
};

/// Declare TreapNode type with 80-byte pool allocation
DECLARE_BINNODE_SENTINEL(TreapNode, 80, TreapNode_Data);

/**
 * @brief Access the priority of a treap node.
 *
 * @tparam Node Treap node type
 * @param p Pointer to node
 * @return Reference to the node's priority
 *
 * @ingroup Trees
 */
template <class Node> 
unsigned long & PRIO(Node * p) noexcept { return p->getPriority(); }

/**
 * @brief Tells above which nodes of a treap goes a new one: those of
 * greater priority.
 *
 * @tparam Node Treap node type
 * @param p the new node, with its priority
 * @return a function that, called with a node, gives `true` if `p` goes
 *         above it; with equal priorities, `p` goes below
 *
 * @see search_or_insert_above() insert_dup_above()
 * @ingroup Trees
 */
template <class Node>
auto goes_above_by_priority(Node * p) noexcept
{
  return [p] (Node * q) noexcept { return PRIO(p) < PRIO(q); };
}

/**
 * @brief Join two treaps whose keys do not overlap.
 *
 * The root is that of less priority; with equal ones, that of `t2`.
 *
 * @tparam Node Treap node type
 * @param t1 treap whose keys go before those of `t2`
 * @param t2 the other treap
 * @param absorb called as `absorb(winner, loser)` before the whole subtree
 *        `loser` goes below `winner`: a treap with counters adds its count
 * @return the root of the union
 *
 * @see join_choosing()
 * @ingroup Trees
 */
template <class Node, class Absorb>
Node * join_by_priority(Node * t1, Node * t2, Absorb && absorb) noexcept
{
  return join_choosing(t1, t2, [] (Node * s, Node * g) noexcept { return PRIO(s) < PRIO(g); },
                       absorb);
}

/**
 * @brief Validate that a tree satisfies treap (heap) property.
 *
 * Checks that every parent has priority ≤ both children's priorities.
 * This is the min-heap property that treaps maintain along with
 * the BST property.
 *
 * @tparam Node Treap node type
 * @param root Root of subtree to validate
 * @return true if heap property holds throughout the subtree
 *
 * @note This only checks heap property, not BST ordering.
 *       Use with check_bst() for complete validation.
 *
 * @par Example
 * @code
 * Treap<int> treap;
 * // ... insertions ...
 * assert(is_treap(treap.getRoot()));
 * @endcode
 */
    template <class Node>
bool is_treap(Node * root) noexcept
{
  // Parent priority must be ≤ children's priorities
  return holds_for_every_node(root, [] (Node * p) noexcept
    {
      return PRIO(p) <= PRIO(LLINK(p)) and PRIO(p) <= PRIO(RLINK(p));
    });
}

} // end namespace Aleph

# endif // TREAPNODE_H
