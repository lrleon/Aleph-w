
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

/** @file tpl_balancedTree.H
 *  @brief What the balanced binary search trees share: how they are
 *  repaired, the path of an operation, how to join and split them in
 *  \f$O(\lg n)\f$, and the operations by position.
 *
 *  There are four balanced trees, an AVL one and three red-black ones, and
 *  each of them exists with and without a counter in its nodes. Each tree is
 *  written once, for both kinds of nodes: what keeps the counters does
 *  nothing if there are none. The operations by position are a layer over
 *  any of the trees, `Balanced_Tree_Rk`.
 *
 *  An AVL tree and a red-black tree are joined, and split, in the same
 *  way. Only two things change from one to the other: what their height is
 *  (the levels of an AVL tree, the black nodes of a path of a red-black
 *  one) and how a node that breaks the balance is repaired. Each of them is
 *  a type that knows both, `Avl_Subtree` and `Rb_Subtree`, and what uses
 *  them is written once.
 *
 *  @see tpl_avl.H tpl_rb_tree.H tpl_hRbTree.H tpl_tdRbTree.H
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_BALANCEDTREE_H
#define TPL_BALANCEDTREE_H

#include <cassert>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <ah-concepts.H>
#include <tpl_arrayStack.H>
#include <tpl_binNodeUtils.H>
#include <tpl_binNodeXt.H>
#include <tpl_binTreeOps.H>
#include <avlNode.H>
#include <rbNode.H>

namespace Aleph {
/** @brief Sets the counter of `p` from those of its two subtrees; it does
    nothing if the nodes have no counter.

    @param[in,out] p the node, whose subtrees have right counters
    @ingroup Trees
*/
template <BinNodeLike Node>
inline void recount(Node *p) noexcept
{
  if constexpr (RankedBinNodeLike<Node>)
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
}

// ===================== THE ROTATIONS OF AN AVL TREE =====================

/** @brief Repairs `p`, whose right subtree is two levels taller, when the
    excess is in the right subtree of its right child `q`.

    `q` goes up and `p` becomes its left child:

    @code
        p                q
       / \              / \
      A   q     =>     p   C
         / \          / \
        B   C        A   B
    @endcode

    @param[in,out] p the root of the subtree
    @return `q`, the new root
    @ingroup Trees
*/
template <BinNodeLike Node>
[[gnu::always_inline]] inline Node *avl_rotate_left(Node *p) noexcept
{
  assert(DIFF(p) == 2);
  assert(RLINK(p) != Node::NullPtr);

  Node *q = RLINK(p);
  RLINK(p) = LLINK(q);
  LLINK(q) = p;

  recount(p);
  recount(q);

  if (DIFF(q) == 0)  // B is as tall as C; it never is after an insertion
    {
      DIFF(q) = -1;
      DIFF(p) = 1;
    }
  else
    DIFF(q) = DIFF(p) = 0;

  return q;
}

/** @brief The mirror of avl_rotate_left(): the left child of `p` goes up.

    @param[in,out] p the root of the subtree
    @return the new root
    @ingroup Trees
*/
template <BinNodeLike Node>
[[gnu::always_inline]] inline Node *avl_rotate_right(Node *p) noexcept
{
  assert(DIFF(p) == -2);
  assert(LLINK(p) != Node::NullPtr);

  Node *q = LLINK(p);
  LLINK(p) = RLINK(q);
  RLINK(q) = p;

  recount(p);
  recount(q);

  if (DIFF(q) == 0)
    {
      DIFF(q) = 1;
      DIFF(p) = -1;
    }
  else
    DIFF(q) = DIFF(p) = 0;

  return q;
}

/** @brief Repairs `p`, whose right subtree is two levels taller, when the
    excess is in the left subtree `r` of its right child `q`.

    `r` goes up two levels, between `p` and `q`:

    @code
        p                 r
       / \              /   \
      A   q            p     q
         / \    =>    / \   / \
        r   D        A   B C   D
       / \
      B   C
    @endcode

    @param[in,out] p the root of the subtree
    @return `r`, the new root
    @ingroup Trees
*/
template <BinNodeLike Node>
[[gnu::always_inline]] inline Node *avl_double_rotate_left(Node *p) noexcept
{
  assert(DIFF(p) == 2);
  assert(RLINK(p) != Node::NullPtr and LLINK(RLINK(p)) != Node::NullPtr);

  Node *q = RLINK(p);
  Node *r = LLINK(q);
  RLINK(p) = LLINK(r);
  LLINK(q) = RLINK(r);
  LLINK(r) = p;
  RLINK(r) = q;

  recount(p);
  recount(q);
  recount(r);

  // A and D have the same height, and the taller of B and C has it too:
  // only the side of the shorter one stays unbalanced
  DIFF(p) = DIFF(r) == 1 ? -1 : 0;   // B is the shorter one
  DIFF(q) = DIFF(r) == -1 ? 1 : 0;   // C is the shorter one
  DIFF(r) = 0;

  return r;
}

/** @brief The mirror of avl_double_rotate_left(): the right child of the
    left child of `p` goes up.

    @param[in,out] p the root of the subtree
    @return the new root
    @ingroup Trees
*/
template <BinNodeLike Node>
[[gnu::always_inline]] inline Node *avl_double_rotate_right(Node *p) noexcept
{
  assert(DIFF(p) == -2);
  assert(LLINK(p) != Node::NullPtr and RLINK(LLINK(p)) != Node::NullPtr);

  Node *q = LLINK(p);
  Node *r = RLINK(q);
  LLINK(p) = RLINK(r);
  RLINK(q) = LLINK(r);
  RLINK(r) = p;
  LLINK(r) = q;

  recount(p);
  recount(q);
  recount(r);

  DIFF(p) = DIFF(r) == -1 ? 1 : 0;   // the shorter one went to p
  DIFF(q) = DIFF(r) == 1 ? -1 : 0;   // the shorter one went to q
  DIFF(r) = 0;

  return r;
}

/** @brief Repairs a node with a subtree two levels taller than the other,
    with the rotation that its case needs.

    @param[in,out] p a node with balance 2 or -2, whose subtrees are AVL
    @return the root of the repaired subtree, which the parent of `p` must
    take as its child
    @ingroup Trees
*/
template <BinNodeLike Node>
inline Node *avl_rebalance(Node *p) noexcept
{
  assert(DIFF(p) == 2 or DIFF(p) == -2);

  if (DIFF(p) == 2)
    return DIFF(RLINK(p)) == -1 ? avl_double_rotate_left(p) : avl_rotate_left(p);

  return DIFF(LLINK(p)) == 1 ? avl_double_rotate_right(p) : avl_rotate_right(p);
}

// =================== THE PATH OF AN OPERATION ===========================

/** @brief The nodes from the header of a balanced tree down to the node that
    an operation works on. It is never longer than the height of the tree, so
    the operation takes no memory.
    @ingroup Trees
*/
template <class Node>
using Balanced_Path = InlineStack<Node *, Node::MaxHeight + 1>;

/** @brief How a search that notes down its path ended.
    @ingroup Trees
*/
enum class Balanced_Path_End
{
  Found,  ///< The last node of the path has the key
  Left,   ///< No node has it: it would be the left child of the last one
  Right   ///< No node has it: it would be the right child of the last one
};

/** @brief Goes down from the root to the node with a key, or to where it
    would be, noting down the nodes that it goes through.

    It makes one comparison in each level, and one more at the end. Going
    right from a node means that its key is not greater than `key`, so the
    last node from which it went right is the only one that may have it.

    @tparam Prefetch if the children of each node are asked for in advance
    @param[in] root the root of the tree, which is not empty
    @param[in] key the key
    @param[in] cmp the comparison
    @param[in,out] path the path; it ends with the node with the key, or with
    the one that would be its parent
    @return how it ended
    @throws anything that the comparison throws; the tree does not change
    @ingroup Trees
*/
template <bool Prefetch = false, BinNodeLike Node, class Key, class Compare>
inline Balanced_Path_End search_with_path(Node *root, const Key &key, Compare &cmp,
                                          Balanced_Path<Node> &path)
  noexcept(nothrow_compare_v<Compare, Key>)
{
  assert(root != Node::NullPtr);

  Balanced_Path_End end = Balanced_Path_End::Left;
  Node *candidate = nullptr;  // the last node from which it went right
  size_t candidate_size = 0;  // the size of the path that ends with it

  Node *p = root;
  do
    {
      if constexpr (Prefetch)
        {
          __builtin_prefetch(LLINK(p));
          __builtin_prefetch(RLINK(p));
        }

      path.push(p);
      if (cmp(key, KEY(p)))
        {
          end = Balanced_Path_End::Left;
          p = LLINK(p);
        }
      else
        {
          candidate = p;
          candidate_size = path.size();
          end = Balanced_Path_End::Right;
          p = RLINK(p);
        }
    }
  while (p != Node::NullPtr);

  if (candidate == nullptr or static_cast<bool>(cmp(KEY(candidate), key))) [[likely]]
    return end;

  // It is the one: the path goes back to it
  if (path.size() > candidate_size)
    path.popn(path.size() - candidate_size);
  return Balanced_Path_End::Found;
}

/** @brief Goes down from the root to where a new node with a key goes, after
    those that have the same key, noting down the nodes that it goes through.

    @tparam Prefetch if the children of each node are asked for in advance
    @param[in] root the root of the tree, which is not empty
    @param[in] key the key
    @param[in] cmp the comparison
    @param[in,out] path the path; it ends with the parent of the new node
    @return the side of the new node
    @throws anything that the comparison throws; the tree does not change
    @ingroup Trees
*/
template <bool Prefetch = false, BinNodeLike Node, class Key, class Compare>
inline Balanced_Path_End search_dup_with_path(Node *root, const Key &key, Compare &cmp,
                                              Balanced_Path<Node> &path)
  noexcept(nothrow_compare_v<Compare, Key>)
{
  assert(root != Node::NullPtr);

  Balanced_Path_End end = Balanced_Path_End::Left;
  Node *p = root;
  do
    {
      if constexpr (Prefetch)
        {
          __builtin_prefetch(LLINK(p));
          __builtin_prefetch(RLINK(p));
        }

      path.push(p);
      if (cmp(key, KEY(p)))
        {
          end = Balanced_Path_End::Left;
          p = LLINK(p);
        }
      else
        {
          end = Balanced_Path_End::Right;
          p = RLINK(p);
        }
    }
  while (p != Node::NullPtr);

  return end;
}

/** @brief Hangs a new node where a search ended. Each node of the path, but
    the header, counts one node more, if the nodes have counters.

    @param[in] end how the search ended, which did not find the key
    @param[in] path the path of the search, with the header of the tree
    @param[in,out] p the new node
    @ingroup Trees
*/
template <BinNodeLike Node>
inline void hang_at_end(const Balanced_Path_End end, Balanced_Path<Node> &path, Node *p) noexcept
{
  assert(end != Balanced_Path_End::Found);

  if (end == Balanced_Path_End::Left)
    LLINK(path.top()) = p;
  else
    RLINK(path.top()) = p;

  if constexpr (RankedBinNodeLike<Node>)
    for (size_t i = 0; i + 1 < path.size(); ++i)
      ++COUNT(path.top(i));
}

/** @brief What a node leaves in its place when it goes out of its tree.
    @ingroup Trees
*/
template <class Node>
struct Balanced_Cut_Place
{
  Node *parent;  ///< The parent of the place, which may be the header
  Node *child;   ///< What is there now, which may be `Node::NullPtr`
  bool is_left;  ///< If the place is the left child of `parent`
};

/** @brief Swaps the places of a node with two children and the one that goes
    after it, its successor, which has no left child.

    Only the links change, not the keys, so that who has a pointer to a node
    still finds the same key in it.

    @param[in,out] path the path from the header to the node; the path to its
    new place when it returns
    @param[in] swap_balance called as `swap_balance(p, succ)` with both nodes.
    It swaps what depends on the place: the balance or the color.
    @ingroup Trees
*/
template <BinNodeLike Node, class Swap_Balance>
inline void swap_with_successor(Balanced_Path<Node> &path, Swap_Balance swap_balance) noexcept
{
  Node *p = path.top();
  Node *parent = path.top(1);
  Node *&place_of_p = path.top();  // in the path

  Node *succ_parent = p;
  Node *succ = RLINK(p);
  path.push(succ);
  while (LLINK(succ) != Node::NullPtr)
    {
      succ_parent = succ;
      succ = LLINK(succ);
      path.push(succ);
    }

  place_of_p = succ;
  path.top() = p;

  if (LLINK(parent) == p)
    LLINK(parent) = succ;
  else
    RLINK(parent) = succ;

  Node *after_succ = RLINK(succ);
  LLINK(succ) = LLINK(p);
  LLINK(p) = Node::NullPtr;
  if (succ_parent == p)  // succ was the right child of p: now p is its one
    RLINK(succ) = p;
  else
    {
      RLINK(succ) = RLINK(p);
      LLINK(succ_parent) = p;
    }
  RLINK(p) = after_succ;

  swap_balance(p, succ);
  if constexpr (RankedBinNodeLike<Node>)
    std::swap(COUNT(p), COUNT(succ));
}

/** @brief Takes out of its tree the last node of a path. What is still to be
    repaired is the balance.

    If it has two children, it goes first to the place of its successor. Then
    it has one child at most, which takes its place. Each of the other nodes
    of the path, but the header, counts one node less, if the nodes have
    counters.

    @param[in,out] path the path from the header to the node, which is still
    its last one when it returns
    @param[in] swap_balance see swap_with_successor()
    @return the place that the node had
    @ingroup Trees
*/
template <BinNodeLike Node, class Swap_Balance>
inline Balanced_Cut_Place<Node> cut_last(Balanced_Path<Node> &path,
                                         Swap_Balance swap_balance) noexcept
{
  Node *p = path.top();
  if (LLINK(p) != Node::NullPtr and RLINK(p) != Node::NullPtr)
    swap_with_successor(path, swap_balance);

  Node *parent = path.top(1);
  Node *child = LLINK(p) == Node::NullPtr ? RLINK(p) : LLINK(p);
  const bool is_left = LLINK(parent) == p;
  (is_left ? LLINK(parent) : RLINK(parent)) = child;

  if constexpr (RankedBinNodeLike<Node>)
    for (size_t i = 1; i + 1 < path.size(); ++i)  // the last one is p
      --COUNT(path.top(i));

  return {parent, child, is_left};
}

/** @brief The nodes that an operation that never goes back up goes through,
    from the root on, which it needs only to put their counters right.

    With nodes without counters there is nothing to put right, and it does
    nothing: neither notes nor instructions.

    @tparam Node the node of the tree
    @ingroup Trees
*/
template <BinNodeLike Node>
class Balanced_Counted_Path
{
  static constexpr bool Counts = RankedBinNodeLike<Node>;

  struct Nothing {};

  std::conditional_t<Counts, Balanced_Path<Node>, Nothing> nodes;

public:
  /// Notes down that the operation goes down to `p`.
  void push([[maybe_unused]] Node *p) noexcept
  {
    if constexpr (Counts)
      nodes.push(p);
  }

  /// Notes down that a rotation put `p` right above the last node.
  void raise_over_last([[maybe_unused]] Node *p) noexcept
  {
    if constexpr (Counts)
      {
        Node *last = nodes.pop();
        nodes.push(p);
        nodes.push(last);
      }
  }

  /// How many nodes there are; to know later where the last one is.
  [[nodiscard]] size_t size() const noexcept
  {
    if constexpr (Counts)
      return nodes.size();
    else
      return 0;
  }

  /// Notes down that the last node, `last`, and `p`, the one in place `n`
  /// (that is, `size()` was `n` when it was the last one), swapped places.
  void swap_with_last([[maybe_unused]] const size_t n, [[maybe_unused]] Node *p,
                      [[maybe_unused]] Node *last) noexcept
  {
    if constexpr (Counts)
      {
        assert(nodes.top() == last and nodes.top(nodes.size() - n) == p);
        nodes.top(nodes.size() - n) = last;
        nodes.top() = p;
        std::swap(COUNT(p), COUNT(last));
      }
  }

  /// Counts again all the nodes, from the last one up. A node that some
  /// rotation took out of the path is right already, and stays so.
  void recount_all() noexcept
  {
    if constexpr (Counts)
      while (not nodes.is_empty())
        recount(nodes.pop());
  }

  /// The last node is out of the tree: the others count one less.
  void last_is_out() noexcept
  {
    if constexpr (Counts)
      for (size_t i = 1; i < nodes.size(); ++i)
        --COUNT(nodes.top(i));
  }
};

/** @brief The number of nodes of a tree. If they have counters it is that of
    the root; else it is counted here.

    @tparam Node the node of the tree
    @ingroup Trees
*/
template <BinNodeLike Node>
class Balanced_Tree_Size
{
  static constexpr bool Counts = not RankedBinNodeLike<Node>;

  struct Nothing {};

  std::conditional_t<Counts, size_t, Nothing> num{};

public:
  /// A node came in.
  void operator ++() noexcept
  {
    if constexpr (Counts)
      ++num;
  }

  /// A node went out.
  void operator --() noexcept
  {
    if constexpr (Counts)
      --num;
  }

  /// The tree is empty.
  void reset() noexcept { num = {}; }

  /// The number of nodes of the tree whose root is `root`.
  [[nodiscard]] constexpr size_t of([[maybe_unused]] Node *root) const noexcept
  {
    if constexpr (Counts)
      return num;
    else
      return COUNT(root);
  }
};

// ============= THE ROTATIONS AND REPAIRS OF A RED-BLACK TREE =============

/** @brief The left child of a node, or the right one.
    @tparam Left which one
    @param[in] p the node
    @return its link
    @ingroup Trees
*/
template <bool Left, BinNodeLike Node>
[[nodiscard]] inline Node *&child_of(Node *p) noexcept
{
  if constexpr (Left)
    return LLINK(p);
  else
    return RLINK(p);
}

/** @brief Pushes `p` down to the left, or to the right, of the child that
    goes up to its place, and keeps their counters right.

    @tparam Left the side to which `p` goes down
    @param[in,out] p the node
    @param[in,out] parent its parent, which takes the other one as its child
    @return the node that went up
    @ingroup Trees
*/
template <bool Left, BinNodeLike Node>
inline Node *rotate_down(Node *p, Node *parent) noexcept
{
  Node *up = nullptr;
  if constexpr (Left)
    up = rotate_to_left(p, parent);
  else
    up = rotate_to_right(p, parent);

  recount(p);
  recount(up);
  return up;
}

/// See rotate_down(): the side is known only when it runs.
template <BinNodeLike Node>
inline Node *rotate_down(const bool left, Node *p, Node *parent) noexcept
{
  return left ? rotate_down<true>(p, parent) : rotate_down<false>(p, parent);
}

/** @brief Repairs a red-black tree after the insertion of a red node, going
    up while two nodes in a row are red.

    @param[in] root the root of the tree
    @param[in,out] p the new node, which is red
    @param[in,out] path the path from the header to the parent of `p`; it is
    consumed
    @ingroup Trees
*/
template <BinNodeLike Node>
void rb_repair_after_insertion(Node *const &root, Node *p, Balanced_Path<Node> &path) noexcept
{
  assert(COLOR(p) == RED);

  while (p != root)
    {
      Node *parent = path.pop();
      if (COLOR(parent) == BLACK)
        return;

      if (parent == root)
        {
          COLOR(root) = BLACK;
          return;
        }

      Node *grandparent = path.pop();
      const bool parent_is_left = LLINK(grandparent) == parent;
      Node *uncle = parent_is_left ? RLINK(grandparent) : LLINK(grandparent);
      COLOR(grandparent) = RED;

      if (COLOR(uncle) == RED)
        {
          COLOR(parent) = BLACK;
          COLOR(uncle) = BLACK;
          p = grandparent;  // which may be the new red node under a red one
          continue;
        }

      // The grandparent goes down to the side of the uncle. What goes up in
      // its place, black, is the parent, or p if it is in the inner side
      const bool p_is_left = LLINK(parent) == p;
      if (p_is_left != parent_is_left)
        rotate_down(parent_is_left, parent, grandparent);
      COLOR(p_is_left == parent_is_left ? parent : p) = BLACK;
      rotate_down(not parent_is_left, grandparent, path.top());
      return;
    }
}

/** @brief Repairs a red-black tree after a black node went out of it: all the
    paths through its place have now a black node less.

    @param[in] root the root of the tree
    @param[in,out] p what is now in the place; it may be `Node::NullPtr`
    @param[in,out] path the path from the header to the node that went out,
    which is its last one; it is consumed
    @ingroup Trees
*/
template <BinNodeLike Node>
void rb_repair_after_removal(Node *const &root, Node *p, Balanced_Path<Node> &path) noexcept
{
  if (COLOR(p) == RED)
    {
      COLOR(p) = BLACK;
      return;
    }

  Node *parent = path.popn(2);
  while (p != root)
    {
      const bool p_is_left = LLINK(parent) == p;
      Node *sibling = p_is_left ? RLINK(parent) : LLINK(parent);
      if (COLOR(sibling) == RED)
        {
          // It goes up over the parent, and so the new sibling is black
          path.push(rotate_down(p_is_left, parent, path.top()));
          COLOR(sibling) = BLACK;
          COLOR(parent) = RED;
          sibling = p_is_left ? RLINK(parent) : LLINK(parent);
        }

      Node *outer = p_is_left ? RLINK(sibling) : LLINK(sibling);
      Node *inner = p_is_left ? LLINK(sibling) : RLINK(sibling);

      if (COLOR(outer) == RED or COLOR(inner) == RED)
        {
          // One of the two red nodes covers for the missing black one: the
          // parent goes down, black, over p
          Node *up = sibling;
          if (COLOR(outer) == RED)
            COLOR(outer) = BLACK;
          else
            up = rotate_down(not p_is_left, sibling, parent);

          rotate_down(p_is_left, parent, path.top());
          COLOR(up) = COLOR(parent);
          COLOR(parent) = BLACK;
          return;
        }

      COLOR(sibling) = RED;  // its paths lose a black node too
      if (COLOR(parent) == RED)
        {
          COLOR(parent) = BLACK;
          return;
        }

      p = parent;  // now all the paths through the parent miss one
      parent = path.pop();
    }
}

/** @brief Takes out of a red-black tree the last node of a path, and repairs
    the tree.

    @param[in] root the root of the tree
    @param[in,out] path the path from the header to the node; it is consumed
    @return the node, ready to go into a tree again
    @ingroup Trees
*/
template <BinNodeLike Node>
Node *rb_remove_last(Node *const &root, Balanced_Path<Node> &path) noexcept
{
  Node *p = path.top();
  const Balanced_Cut_Place<Node> place =
    cut_last(path, [] (Node *a, Node *b) { std::swap(COLOR(a), COLOR(b)); });

  if (COLOR(p) == BLACK)
    rb_repair_after_removal(root, place.child, path);

  p->reset();
  return p;
}

/** @brief Searches for a key in a red-black tree.

    @param[in] p the root of the tree
    @param[in] key the key
    @param[in] cmp the comparison
    @return the node with the key, or `nullptr` if there is none
    @throws anything that the comparison throws
    @note It stops at the node with the key, and it asks for no node ahead
    of time, unlike searchInBinTree().
    @ingroup Trees
*/
template <BinNodeLike Node, class Compare>
[[nodiscard]] inline Node *rb_search(Node *p, const typename Node::key_type &key,
                                     const Compare &cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  while (p != Node::NullPtr)
    if (cmp(key, KEY(p)))
      p = LLINK(p);
    else if (cmp(KEY(p), key))
      p = RLINK(p);
    else
      return p;

  return nullptr;
}

/** @brief Repairs two red nodes in a row that the insertion from the top down
    makes, with one or two rotations. The sibling of `fp` is black.

    @param[in] root the root of the tree
    @param[in,out] p the lower one
    @param[in,out] fp the upper one, its parent
    @param[in,out] ffp the parent of `fp`, which is black
    @param[in,out] fffp the parent of `ffp`
    @note `p` may go up over `fp` and `ffp`. The way down goes on from `p`, whose
    children are black then: the next repair is farther than its old parents.
    @ingroup Trees
*/
template <BinNodeLike Node>
void rb_repair_two_reds(Node *root, Node *p, Node *fp, Node *ffp, Node *fffp) noexcept
{
  assert(LLINK(fp) == p or RLINK(fp) == p);
  assert(COLOR(fp) == RED and COLOR(p) == RED);

  if (fp == root)
    {
      COLOR(fp) = BLACK;
      return;
    }

  assert(LLINK(ffp) == fp or RLINK(ffp) == fp);
  assert(COLOR(ffp) == BLACK);
  assert(LLINK(fffp) == ffp or RLINK(fffp) == ffp);

  COLOR(ffp) = RED;
  const bool fp_is_left = LLINK(ffp) == fp;
  if ((LLINK(fp) == p) == fp_is_left)  // p is in the outer side
    {
      COLOR(fp) = BLACK;
      rotate_down(not fp_is_left, ffp, fffp);
      return;
    }

  COLOR(p) = BLACK;
  rotate_down(fp_is_left, fp, ffp);
  rotate_down(not fp_is_left, ffp, fffp);
}

/** @brief Inserts a node in a red-black tree that is not empty, in one way
    down.

    Each black node with two red children swaps its color with theirs on the
    way. So the sibling of a red parent is always black, and what is broken is
    repaired there, with one or two rotations, without going back up.

    @tparam Unique if a key that is already in the tree is not inserted; else
    the new node goes after those with the same key
    @param[in] root the root of the tree
    @param[in] head the header, whose right child is the root
    @param[in] head_parent a node whose right child is the header
    @param[in,out] q the new node, red and without children
    @param[in] cmp the comparison
    @return `q`, or `nullptr` if its key was already in the tree
    @throws anything that the comparison throws. Each step leaves a valid tree
    with right counters, and `q` is linked after the last comparison: the tree
    keeps its keys, without `q`.
    @ingroup Trees
*/
template <bool Unique, BinNodeLike Node, class Compare>
inline Node *rb_insert_from_top(Node *const &root, Node *head, Node *head_parent,
                         Node *q, Compare &cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  assert(root != Node::NullPtr);
  assert(COLOR(q) == RED);
  assert(LLINK(q) == Node::NullPtr and RLINK(q) == Node::NullPtr);

  Balanced_Counted_Path<Node> path;
  Node *p = root;
  Node *fp = head;             // its parent
  Node *ffp = head_parent;     // its grandparent
  Node *fffp = Node::NullPtr;  // its great-grandparent
  bool goes_left = false;

  while (true)
    {
      path.push(p);

      goes_left = cmp(KEY(q), KEY(p));
      if constexpr (Unique)
        if (not goes_left and not static_cast<bool>(cmp(KEY(p), KEY(q)))) [[unlikely]]
          return nullptr;

      if (COLOR(p) == BLACK and COLOR(LLINK(p)) == RED and COLOR(RLINK(p)) == RED)
        {
          COLOR(p) = RED;
          COLOR(LLINK(p)) = COLOR(RLINK(p)) = BLACK;
          if (COLOR(fp) == RED)
            rb_repair_two_reds(root, p, fp, ffp, fffp);
        }

      Node *next;
      if (goes_left)
        {
          if (LLINK(p) == Node::NullPtr)
            break;
          next = LLINK(p);
        }
      else
        {
          if (RLINK(p) == Node::NullPtr)
            break;
          next = RLINK(p);
        }

      fffp = ffp;
      ffp = fp;
      fp = p;
      p = next;
    }

  (goes_left ? LLINK(p) : RLINK(p)) = q;

  // Before the last rotations: q, which may go up over p, is not in the path,
  // and what they recount are nodes whose children are right
  path.recount_all();

  if (COLOR(p) == RED)
    rb_repair_two_reds(root, q, p, fp, ffp);

  return q;
}

// ================= JOINING TWO TREES AROUND A NODE =======================

/** @brief Makes a subtree of `pivot`, `left` and `right`.

    @param[in] left the nodes before `pivot`
    @param[in,out] pivot the node that becomes the root
    @param[in] right the nodes after `pivot`
    @return `pivot`
    @ingroup Trees
*/
template <BinNodeLike Node>
inline Node *hang_from(Node *left, Node *pivot, Node *right) noexcept
{
  LLINK(pivot) = left;
  RLINK(pivot) = right;
  recount(pivot);
  return pivot;
}

/** @brief An AVL subtree and its height: the number of levels.

    The height is not in the nodes. It is found once for a whole tree, going
    down through it, and then each node gives that of its subtrees.

    @tparam Node_Type the node of the tree, with or without counters
    @ingroup Trees
*/
template <BinNodeLike Node_Type>
struct Avl_Subtree
{
  using Node = Node_Type;      ///< The type of node

  Node *root = Node::NullPtr;  ///< Its root, `Node::NullPtr` if it is empty
  int height = 0;              ///< Its number of levels

  /** @brief The whole tree whose root is `root`.
      @param[in] root the root of an AVL tree
      @return the tree with its height, in \f$O(\lg n)\f$
  */
  static Avl_Subtree whole(Node *root) noexcept
  {
    int levels = 0;
    for (Node *p = root; p != Node::NullPtr; ++levels)
      p = DIFF(p) < 0 ? LLINK(p) : RLINK(p);  // to the taller subtree
    return {root, levels};
  }

  /// The left subtree of the root, which must exist.
  [[nodiscard]] Avl_Subtree left() const noexcept
  {
    return {LLINK(root), DIFF(root) > 0 ? height - 2 : height - 1};
  }

  /// The right subtree of the root, which must exist.
  [[nodiscard]] Avl_Subtree right() const noexcept
  {
    return {RLINK(root), DIFF(root) < 0 ? height - 2 : height - 1};
  }

  /** @brief Joins two trees and the node that goes between them.

      If their heights differ by one level at most, `pivot` is the root.
      Otherwise it goes down through the taller tree, along the side that
      looks at the other one, to a subtree as short as that one, and `pivot`
      takes its place, with both under it. For example, with a taller tree
      on the left, whose subtree `S` is as short as the tree on the right:

      @code
          a                     a
         / \                   / \
        .   b     x   R   =>  .   b
           / \                   / \
          .   S                 .   x
                                   / \
                                  S   R
      @endcode

      That place is now one level taller, just as after an insertion, and it
      is repaired in the same way: going up until the growth is absorbed.

      @param[in] left the nodes that go before `pivot`
      @param[in,out] pivot a node, whose links do not matter
      @param[in] right the nodes that go after `pivot`
      @return the joined tree, which is an AVL tree
      @note \f$O(1 + |h_l - h_r|)\f$, the difference of the heights: it makes
      no comparison and takes no memory.
  */
  static Avl_Subtree join(Avl_Subtree left, Node *pivot, Avl_Subtree right) noexcept
  {
    const bool left_is_taller = left.height > right.height;
    const Avl_Subtree &taller = left_is_taller ? left : right;
    const Avl_Subtree &shorter = left_is_taller ? right : left;

    Balanced_Path<Node> path;
    Avl_Subtree place = taller;
    while (place.height > shorter.height + 1)
      {
        path.push(place.root);
        place = left_is_taller ? place.right() : place.left();
      }

    // Here `place` is as tall as `shorter`, or one level taller
    const int excess = place.height - shorter.height;
    Node *joined = left_is_taller ? hang_from(place.root, pivot, shorter.root)
                                  : hang_from(shorter.root, pivot, place.root);
    DIFF(pivot) = left_is_taller ? -excess : excess;

    bool grew = true;  // the subtree `joined` is a level taller than before
    while (not path.is_empty())
      {
        Node *p = path.pop();
        (left_is_taller ? RLINK(p) : LLINK(p)) = joined;
        recount(p);

        if (grew)
          {
            DIFF(p) += left_is_taller ? 1 : -1;
            if (DIFF(p) == 2 or DIFF(p) == -2)
              p = avl_rebalance(p);
            grew = DIFF(p) != 0;  // balanced: the other subtree caught up
          }

        joined = p;
      }

    const int height = taller.height == place.height ? taller.height + 1
                                                     : taller.height + (grew ? 1 : 0);
    return {joined, height};
  }
};

/** @brief A red-black subtree and its black height: the number of black
    nodes of each path from its root, the root included, down to an empty
    subtree.

    @tparam Node_Type the node of the tree, with or without counters
    @ingroup Trees
*/
template <BinNodeLike Node_Type>
struct Rb_Subtree
{
  using Node = Node_Type;      ///< The type of node

  Node *root = Node::NullPtr;  ///< Its root, `Node::NullPtr` if it is empty
  int height = 0;              ///< Its number of black nodes in each path

  /** @brief The whole tree whose root is `root`.
      @param[in] root the root of a red-black tree
      @return the tree with its black height, in \f$O(\lg n)\f$
  */
  static Rb_Subtree whole(Node *root) noexcept
  {
    int blacks = 0;
    for (Node *p = root; p != Node::NullPtr; p = LLINK(p))
      blacks += COLOR(p) == BLACK ? 1 : 0;  // any path has the same number
    return {root, blacks};
  }

  /// The left subtree of the root, which must exist.
  [[nodiscard]] Rb_Subtree left() const noexcept
  {
    return {LLINK(root), COLOR(root) == BLACK ? height - 1 : height};
  }

  /// The right subtree of the root, which must exist.
  [[nodiscard]] Rb_Subtree right() const noexcept
  {
    return {RLINK(root), COLOR(root) == BLACK ? height - 1 : height};
  }

  /** @brief Joins two trees and the node that goes between them.

      Both roots are painted black first, which is always right for a root.
      Then it goes down through the tree with more black nodes, along the
      side that looks at the other one, to a black node with as many as it,
      and `pivot`, painted red, takes its place with both under it: see the
      drawing of Avl_Subtree::join().

      No path gains or loses a black node, so the only thing that may be
      wrong is that the parent of `pivot` is also red. It is repaired going
      up, as after an insertion, in one of two ways, seen here with the
      taller tree on the left; `x` and `y` are red, `y` its parent, and `g`,
      which is black, its grandparent:

      - the other child `u` of `g` is red too. `y` and `u` become black and
        `g` red, which may leave the same problem two levels up;
      - it is black. `y` goes up over `g` and they swap their colors, and
        there is nothing else to repair.

      @code
          g                  y
         / \                / \
        u   y      =>      g   x
           / \            / \
          .   x          u   .
      @endcode

      @param[in] left the nodes that go before `pivot`
      @param[in,out] pivot a node, whose links and color do not matter
      @param[in] right the nodes that go after `pivot`
      @return the joined tree, which is a red-black tree; its root may be
      red, as that of every red-black tree of the library
      @note \f$O(1 + |h_l - h_r|)\f$, the difference of the black heights: it
      makes no comparison and takes no memory.
  */
  static Rb_Subtree join(Rb_Subtree left, Node *pivot, Rb_Subtree right) noexcept
  {
    left.paint_root_black();
    right.paint_root_black();

    const bool left_is_taller = left.height > right.height;
    const Rb_Subtree &taller = left_is_taller ? left : right;
    const Rb_Subtree &shorter = left_is_taller ? right : left;

    // The child of `p` in the side that looks at the shorter tree, and the
    // other one
    const auto near = [left_is_taller] (Node *p) -> Node *&
      {
        return left_is_taller ? RLINK(p) : LLINK(p);
      };
    const auto far = [left_is_taller] (Node *p) -> Node *&
      {
        return left_is_taller ? LLINK(p) : RLINK(p);
      };

    Balanced_Path<Node> path;
    Rb_Subtree place = taller;
    while (place.height > shorter.height or COLOR(place.root) == RED)
      {
        path.push(place.root);
        place = left_is_taller ? place.right() : place.left();
      }

    Node *joined = left_is_taller ? hang_from(place.root, pivot, shorter.root)
                                  : hang_from(shorter.root, pivot, place.root);
    COLOR(pivot) = RED;

    while (not path.is_empty())
      {
        Node *p = path.pop();
        near(p) = joined;
        recount(p);

        // Two red nodes in a row, and `p` is their grandparent. It is black:
        // it was over `joined`, or over the red node that `pivot` followed
        if (COLOR(joined) == RED and COLOR(near(joined)) == RED)
          {
            assert(COLOR(p) == BLACK);
            COLOR(p) = RED;
            COLOR(joined) = BLACK;
            if (COLOR(far(p)) == RED)
              COLOR(far(p)) = BLACK;
            else
              {
                near(p) = far(joined);
                far(joined) = p;
                recount(p);
                recount(joined);
                p = joined;
              }
          }

        joined = p;
      }

    return {joined, taller.height};
  }

private:
  /// Paints the root black, which adds a black node to every path.
  void paint_root_black() noexcept
  {
    if (COLOR(root) == BLACK)  // also if the tree is empty
      return;

    COLOR(root) = BLACK;
    ++height;
  }
};

// ========================= SPLITTING A TREE =============================

/** @brief Where the place to split a tree by is, seen from a node.
    @ingroup Trees
*/
enum class Balanced_Split_Side
{
  Left,   ///< In its left subtree: the node and its right subtree go after
  Here,   ///< It is the node itself
  Right   ///< In its right subtree: the node and its left subtree go before
};

/** @brief The three parts of a split tree.
    @tparam Subtree `Avl_Subtree` or `Rb_Subtree`
    @ingroup Trees
*/
template <class Subtree>
struct Balanced_Split_Parts
{
  Subtree before;                         ///< The nodes before the place
  typename Subtree::Node *here = nullptr; ///< The node at the place, without
                                          ///< links, or `nullptr` if none is
  Subtree after;                          ///< The nodes after the place
};

/** @brief Splits a balanced tree in two by a place that `side_of` finds.

    It goes down from the root to the place, and then up again along the
    same path. Each node of the path knows on which side the place is, and
    so where it goes with its other subtree, the one that is not in the
    path. They are joined to what is already on that side:

    @code
           d            The place is between b and c.
          / \
         b   E          going down:  d (it is on the left),
        / \                          b (right), c (left)
       A   c            going up:    after  = join(empty, c, D)
          / \                        before = join(A, b, C)
         C   D                       after  = join(after, d, E)
    @endcode

    @tparam Subtree `Avl_Subtree` or `Rb_Subtree`
    @param[in] tree the tree, which is taken apart
    @param[in] side_of called as `side_of(p)` with each node from the root
    down; it answers with a `Balanced_Split_Side`. Nothing has changed when it is
    called, so it may throw: then the tree is as it was.
    @return the nodes before the place, the node at the place, if any, and
    the nodes after it, in the order that they had
    @throws anything that `side_of` throws
    @note \f$O(\lg n)\f$: each join costs the difference of the heights of
    what it joins, and going up they only grow, so all the differences
    together are not more than the height of the tree. It takes no memory.
    @ingroup Trees
*/
template <class Subtree, class Side_Of>
Balanced_Split_Parts<Subtree> split_balanced(Subtree tree, Side_Of side_of)
  noexcept(noexcept(side_of(tree.root)))
{
  using Node = typename Subtree::Node;

  struct Step
  {
    Subtree tree;     // a node of the path, as the root of its subtree
    Balanced_Split_Side side;  // where the place is, seen from it
  };

  InlineStack<Step, Node::MaxHeight + 1> path;
  Balanced_Split_Parts<Subtree> parts;

  // 1. Down to the place, without changing anything
  while (tree.root != Node::NullPtr)
    {
      const Balanced_Split_Side side = side_of(tree.root);
      if (side == Balanced_Split_Side::Here)
        {
          parts.before = tree.left();
          parts.after = tree.right();
          parts.here = tree.root;
          parts.here->reset();
          break;
        }

      path.push({tree, side});
      tree = side == Balanced_Split_Side::Left ? tree.left() : tree.right();
    }

  // 2. Up again: each node goes to its side with its other subtree
  while (not path.is_empty())
    {
      const Step step = path.pop();
      Node *p = step.tree.root;
      if (step.side == Balanced_Split_Side::Left)
        {
          const Subtree other = step.tree.right();
          parts.after = Subtree::join(parts.after, p, other);
        }
      else
        {
          const Subtree other = step.tree.left();
          parts.before = Subtree::join(other, p, parts.before);
        }
    }

  return parts;
}

/** @brief Joins two balanced trees, the nodes of the first one before those
    of the second one.

    The first node of the second tree is taken out of it, and it goes
    between the two.

    @tparam Subtree `Avl_Subtree` or `Rb_Subtree`
    @param[in] t1 root of the first tree
    @param[in] t2 root of the second tree
    @return the root of the joined tree
    @note \f$O(\lg n + \lg m)\f$. It makes no comparison.
    @ingroup Trees
*/
template <class Subtree>
typename Subtree::Node *
join_balanced(typename Subtree::Node *t1, typename Subtree::Node *t2) noexcept
{
  using Node = typename Subtree::Node;
  if (t2 == Node::NullPtr)
    return t1;

  const auto to_the_first = [] (Node *p) noexcept
    {
      return LLINK(p) == Node::NullPtr ? Balanced_Split_Side::Here : Balanced_Split_Side::Left;
    };
  const Balanced_Split_Parts<Subtree> parts =
    split_balanced(Subtree::whole(t2), to_the_first);

  return Subtree::join(Subtree::whole(t1), parts.here, parts.after).root;
}

/** @brief Gives the nodes of a part of a split tree to another tree.

    @param[in] root the root of the part
    @param[in,out] tree the tree that takes them. If it is empty, it takes
    the part as it is; else its nodes are inserted one by one, also those
    whose key is already there.
    @note It is `noexcept` because an insertion compares, and a comparison
    that threw in the middle would lose nodes: then the program ends.
    @ingroup Trees
*/
template <BinNodeLike Node, class Tree>
void give_nodes(Node *root, Tree &tree) noexcept
{
  if (tree.getRoot() == Node::NullPtr)
    tree.getRoot() = root;
  else
    take_apart(root, [&tree] (Node *p) { (void) tree.insert_dup(p); });
}

/** @brief Splits a balanced tree by a place, and gives its nodes to two
    others.

    @tparam Subtree `Avl_Subtree` or `Rb_Subtree`
    @param[in,out] tree the tree, which is left empty
    @param[in] side_of see split_balanced()
    @param[in,out] t1 the tree that takes the nodes before the place
    @param[in,out] t2 the tree that takes the nodes after the place
    @return the node at the place, or `nullptr` if none is
    @throws anything that `side_of` throws; then no tree has changed
    @ingroup Trees
*/
template <class Subtree, class Tree, class Side_Of>
typename Subtree::Node *
split_balanced_into(Tree &tree, Side_Of side_of, Tree &t1, Tree &t2)
  noexcept(noexcept(side_of(tree.getRoot())))
{
  const Balanced_Split_Parts<Subtree> parts =
    split_balanced(Subtree::whole(tree.getRoot()), side_of);

  tree.getRoot() = Subtree::Node::NullPtr;
  give_nodes(parts.before.root, t1);
  give_nodes(parts.after.root, t2);

  return parts.here;
}

/** @brief Splits a balanced tree by a key.

    @tparam Subtree `Avl_Subtree` or `Rb_Subtree`
    @param[in,out] tree the tree, which is left empty
    @param[in] key the key
    @param[in,out] t1 the tree that takes the nodes before that of `key`
    @param[in,out] t2 the tree that takes the nodes after it
    @return the node with `key`, which no tree has now, or `nullptr` if
    there was none. With several of them it is one of them, and the others
    stay in `t1` and `t2`, in their order.
    @throws anything that the comparison throws; then no tree has changed
    @ingroup Trees
*/
template <class Subtree, class Tree, class Key>
typename Subtree::Node *
split_balanced_by_key(Tree &tree, const Key &key, Tree &t1, Tree &t2)
  noexcept(nothrow_compare_v<std::remove_reference_t<decltype(tree.key_comp())>, Key>)
{
  auto &cmp = tree.key_comp();
  constexpr bool nothrow =
    nothrow_compare_v<std::remove_reference_t<decltype(cmp)>, Key>;

  const auto side_of_key = [&key, &cmp] (typename Subtree::Node *p) noexcept(nothrow)
    {
      if (cmp(key, KEY(p)))
        return Balanced_Split_Side::Left;
      if (cmp(KEY(p), key))
        return Balanced_Split_Side::Right;
      return Balanced_Split_Side::Here;
    };

  return split_balanced_into<Subtree>(tree, side_of_key, t1, t2);
}

/** @brief Splits a balanced tree by a key, which keeps the nodes with it.

    @tparam Subtree `Avl_Subtree` or `Rb_Subtree`
    @param[in,out] tree the tree, which is left empty
    @param[in] key the key
    @param[in,out] t1 the tree that takes the nodes whose key is less than or
    equal to `key`
    @param[in,out] t2 the tree that takes the nodes whose key is greater
    @throws anything that the comparison throws; then no tree has changed
    @ingroup Trees
*/
template <class Subtree, class Tree, class Key>
void split_balanced_by_dup_key(Tree &tree, const Key &key, Tree &t1, Tree &t2)
  noexcept(nothrow_compare_v<std::remove_reference_t<decltype(tree.key_comp())>, Key>)
{
  auto &cmp = tree.key_comp();
  constexpr bool nothrow =
    nothrow_compare_v<std::remove_reference_t<decltype(cmp)>, Key>;

  // The place is after the last node with `key`, so no node is at it
  const auto side_of_key = [&key, &cmp] (typename Subtree::Node *p) noexcept(nothrow)
    {
      return cmp(key, KEY(p)) ? Balanced_Split_Side::Left : Balanced_Split_Side::Right;
    };

  (void) split_balanced_into<Subtree>(tree, side_of_key, t1, t2);
}

/** @brief Splits a balanced tree with counters by a position.

    @tparam Subtree `Avl_Subtree` or `Rb_Subtree`
    @param[in,out] tree the tree, which is left empty
    @param[in] pos how many nodes, the first ones, go to `t1`; if there are
    not so many, all of them
    @param[in,out] t1 the tree that takes the first `pos` nodes
    @param[in,out] t2 the tree that takes the others
    @note It makes no comparison if `t1` and `t2` are empty.
    @ingroup Trees
*/
template <class Subtree, class Tree>
void split_balanced_by_pos(Tree &tree, size_t pos, Tree &t1, Tree &t2) noexcept
{
  // `pos` is always how many nodes of the subtree at hand go to t1
  const auto side_of_pos = [&pos] (typename Subtree::Node *p) noexcept
    {
      if (pos <= COUNT(LLINK(p)))
        return Balanced_Split_Side::Left;

      pos -= COUNT(LLINK(p)) + 1;  // its left subtree and p go to t1
      return Balanced_Split_Side::Right;
    };

  (void) split_balanced_into<Subtree>(tree, side_of_pos, t1, t2);
}

// ====================== THE TREES WITH COUNTERS =========================

/** @brief A balanced tree whose nodes have counters, with the operations by
    position that they allow.

    It is a layer over a tree class. That class keeps the counters by itself
    if its nodes have them: here nothing changes the tree.

    @tparam Tree the class of the tree, with nodes with a counter
    @ingroup Trees
*/
template <class Tree>
class Balanced_Tree_Rk : public Tree
{
  static_assert(RankedBinNodeLike<typename Tree::Node>,
                "The nodes of a ranked tree need a counter");

public:
  using Node = typename Tree::Node;     ///< The type of node
  using key_type = typename Tree::key_type;  ///< The type of the keys
  using Tree::Tree;

  /// Return the number of nodes in the tree
  [[nodiscard]] size_t size() const noexcept
  {
    return COUNT(this->root);
  }

  /// Return true if tree is empty
  [[nodiscard]] constexpr bool is_empty() const noexcept
  {
    return this->root == Node::NullPtr;
  }

  /** @brief Return the i-th node in order sense.

      @param[in] i inorder position of node to be selected, from 0
      @return a pointer to the i-th node inorder sense
      @throw out_of_range if i is greater or equal than the number
      of nodes of tree
  */
  Node *select(const size_t i) const
  {
    return Aleph::select(this->root, i);
  }

  /** @brief Compute the inorder position of a key.

      @param[in] key to be searched
      @return a pair with the inorder position and the node pointer.
      If the key is not found, the position is -1.
      @throws anything that the comparison or its copy throws; the search
      does not modify the tree, so it is left as it was.
      @note It is `noexcept` only if the comparison and its copy cannot
      throw, so that what it throws reaches the caller.
      @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
      Windows, where a `long` has 32: see
      @ref ranked_tree_positions "the type of the positions".
  */
  std::pair<std::ptrdiff_t, Node *> position(const key_type &key) const
    noexcept(nothrow_compare_copy_v<typename Tree::compare_type, key_type>)
  {
    std::pair<std::ptrdiff_t, Node *> r(-1, nullptr);
    r.first = BinTreeXt_Operation<Node, typename Tree::compare_type>(this->cmp)
                .inorder_position(this->root, key, r.second);
    return r;
  }

  /** @brief Find the inorder position of a key in the tree, or the one
      that it would have.

      If `key` is in the tree, its inorder position and its node; if
      several keys are equivalent to `key`, it may be any of them.
      Otherwise there are three cases:
      -# if `key` is less than every key, -1 and the first node;
      -# if `key` is greater than every key, the number of keys and the
         last node;
      -# else the position that `key` would have, the number of keys less
         than it, and the node at that position, the first one whose key
         is greater than `key`.

      On an empty tree, 0 and `nullptr`.

      @param[in] key to be searched
      @return a pair with the position and the node pointer
      @throws anything that the comparison or its copy throws; the search
      does not modify the tree, so it is left as it was.
      @note It is `noexcept` only if the comparison and its copy cannot
      throw, so that what it throws reaches the caller.
      @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
      Windows, where a `long` has 32: see
      @ref ranked_tree_positions "the type of the positions".
  */
  std::pair<std::ptrdiff_t, Node *> find_position(const key_type &key) const
    noexcept(nothrow_compare_copy_v<typename Tree::compare_type, key_type>)
  {
    std::pair<std::ptrdiff_t, Node *> r(-2, nullptr);
    r.first = BinTreeXt_Operation<Node, typename Tree::compare_type>(this->cmp)
                .find_position(this->root, key, r.second);
    return r;
  }
};

/** @brief A ranked balanced tree that also splits, and that joins another one
    that goes after it.

    @tparam Tree the class of the tree, with nodes with a counter
    @tparam Subtree `Avl_Subtree` or `Rb_Subtree` of its nodes
    @ingroup Trees
*/
template <class Tree, class Subtree>
class Joinable_Balanced_Tree_Rk : public Balanced_Tree_Rk<Tree>
{
  using Compare = typename Tree::compare_type;

public:
  using Node = typename Tree::Node;          ///< The type of node
  using key_type = typename Tree::key_type;  ///< The type of the keys
  using Balanced_Tree_Rk<Tree>::Balanced_Tree_Rk;

  /** @brief Join this tree exclusively with another tree.

      All keys in this tree must be less than all keys in t, or equal to
      its greatest one.
      After the operation, t becomes empty and this tree contains all nodes.

      @param[in,out] t tree to join with (will be empty after)
      @note \f$O(\lg n + \lg m)\f$, where n and m are the sizes of the two
      trees. It makes no comparison: that the keys are in order is not
      checked.
  */
  void join_exclusive(Joinable_Balanced_Tree_Rk &t) noexcept
  {
    Node *all = join_balanced<Subtree>(this->root, t.root);
    t.root = Node::NullPtr;
    this->root = all;
  }

  /** Split tree by key.

      After the operation:
      - t1 contains all keys < key
      - t2 contains all keys > key
      - This tree becomes empty

      If several nodes have the key, one of them is returned, those before
      it stay in t1 and those after it in t2.

      @param[in] key the splitting key
      @param[in,out] t1 tree to receive keys < key
      @param[in,out] t2 tree to receive keys > key
      @return pointer to node containing key, or nullptr if not found
      @throws anything that the comparison throws, if t1 and t2 are empty;
      then no tree has changed.
      @pre If t1 or t2 are not empty, the comparison does not throw when
      their nodes are inserted; if it does, the program ends
      (`std::terminate()`).
      @note \f$O(\lg n)\f$, where n is the number of nodes of this tree, if
      t1 and t2 are empty. If one of them is not, the nodes that it receives
      are inserted into it one by one.
  */
  Node *split_key(const key_type &key, Joinable_Balanced_Tree_Rk &t1, Joinable_Balanced_Tree_Rk &t2)
    noexcept(nothrow_compare_v<Compare, key_type>)
  {
    return split_balanced_by_key<Subtree>(*this, key, t1, t2);
  }

  /** Split tree by key including duplicates.

      After the operation:
      - t1 contains all keys <= key
      - t2 contains all keys > key
      - This tree becomes empty

      @param[in] key the splitting key
      @param[in,out] t1 tree to receive keys <= key
      @param[in,out] t2 tree to receive keys > key
      @throws anything that the comparison throws, if t1 and t2 are empty;
      then no tree has changed.
      @pre If t1 or t2 are not empty, the comparison does not throw when
      their nodes are inserted; if it does, the program ends
      (`std::terminate()`).
      @note \f$O(\lg n)\f$ if t1 and t2 are empty, as split_key().
  */
  void split_key_dup(const key_type &key, Joinable_Balanced_Tree_Rk &t1,
                     Joinable_Balanced_Tree_Rk &t2)
    noexcept(nothrow_compare_v<Compare, key_type>)
  {
    split_balanced_by_dup_key<Subtree>(*this, key, t1, t2);
  }

  /** Split tree by inorder position.

      After the operation:
      - t1 contains nodes at positions [0, pos)
      - t2 contains nodes at positions [pos, size)
      - This tree becomes empty

      @param[in] pos the splitting position (0-based); if it is not less
      than the size of the tree, all the nodes go to t1
      @param[in,out] t1 tree to receive positions [0, pos)
      @param[in,out] t2 tree to receive positions [pos, size)
      @pre If t1 or t2 are not empty, the comparison does not throw; if it
      does, the program ends (`std::terminate()`).
      @note \f$O(\lg n)\f$, without any comparison, if t1 and t2 are empty.
      If one of them is not, the nodes that it receives are inserted into it
      one by one.
  */
  void split_pos(size_t pos, Joinable_Balanced_Tree_Rk &t1, Joinable_Balanced_Tree_Rk &t2) noexcept
  {
    split_balanced_by_pos<Subtree>(*this, pos, t1, t2);
  }
};
}  // end namespace Aleph

#endif  // TPL_BALANCEDTREE_H
