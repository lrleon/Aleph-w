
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
 *  @brief What the balanced binary search trees share: their rotations,
 *  and how to join and split them in \f$O(\lg n)\f$.
 *
 *  An AVL tree and a red-black tree are joined, and split, in the same
 *  way. Only two things change from one to the other: what their height is
 *  (the levels of an AVL tree, the black nodes of a path of a red-black
 *  one) and how a node that breaks the balance is repaired. Here each of
 *  them is a type that knows both, `Avl_Subtree` and `Rb_Subtree`, and what
 *  uses them is written once.
 *
 *  The functions work on nodes with the counter of their subtree and on
 *  nodes without it: if a node has it, they keep it right.
 *
 *  @see tpl_avlRk.H tpl_rbRk.H tpl_hRbTreeRk.H tpl_tdRbTreeRk.H
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_BALANCEDTREE_H
#define TPL_BALANCEDTREE_H

#include <cassert>
#include <cstddef>
#include <ah-concepts.H>
#include <tpl_binNodeUtils.H>
#include <tpl_binNodeXt.H>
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

// ================= JOINING TWO TREES AROUND A NODE =======================

/** @brief The nodes from the root of a balanced tree down to one of its
    nodes. It is never longer than the height of the tree.
    @ingroup Trees
*/
template <class Node>
using Balanced_Path = InlineStack<Node *, Node::MaxHeight + 1>;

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
enum class Split_Side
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
struct Split_Parts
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
    down; it answers with a `Split_Side`. Nothing has changed when it is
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
Split_Parts<Subtree> split_balanced(Subtree tree, Side_Of side_of)
  noexcept(noexcept(side_of(tree.root)))
{
  using Node = typename Subtree::Node;

  struct Step
  {
    Subtree tree;     // a node of the path, as the root of its subtree
    Split_Side side;  // where the place is, seen from it
  };

  InlineStack<Step, Node::MaxHeight + 1> path;
  Split_Parts<Subtree> parts;

  // 1. Down to the place, without changing anything
  while (tree.root != Node::NullPtr)
    {
      const Split_Side side = side_of(tree.root);
      if (side == Split_Side::Here)
        {
          parts.before = tree.left();
          parts.after = tree.right();
          parts.here = tree.root;
          parts.here->reset();
          break;
        }

      path.push({tree, side});
      tree = side == Split_Side::Left ? tree.left() : tree.right();
    }

  // 2. Up again: each node goes to its side with its other subtree
  while (not path.is_empty())
    {
      const Step step = path.pop();
      Node *p = step.tree.root;
      if (step.side == Split_Side::Left)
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
      return LLINK(p) == Node::NullPtr ? Split_Side::Here : Split_Side::Left;
    };
  const Split_Parts<Subtree> parts =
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
  const Split_Parts<Subtree> parts =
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
        return Split_Side::Left;
      if (cmp(KEY(p), key))
        return Split_Side::Right;
      return Split_Side::Here;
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
      return cmp(key, KEY(p)) ? Split_Side::Left : Split_Side::Right;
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
        return Split_Side::Left;

      pos -= COUNT(LLINK(p)) + 1;  // its left subtree and p go to t1
      return Split_Side::Right;
    };

  (void) split_balanced_into<Subtree>(tree, side_of_pos, t1, t2);
}
}  // end namespace Aleph

#endif  // TPL_BALANCEDTREE_H
