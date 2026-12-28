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

/** @file tpl_binNodeUtils.H
 *  @brief Utility functions for binary tree operations.
 *
 *  This file provides a comprehensive set of utility functions for binary trees
 *  including traversals (inorder, preorder, postorder, level-order), tree
 *  construction, copying, destruction, rotation, and various query operations.
 *
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_BINNODEUTILS_H
#define TPL_BINNODEUTILS_H

# include <ah-concepts.H>

#include <ahFunction.H>
#include <tpl_arrayStack.H>
#include <tpl_small_vector.H>
#include <tpl_arrayQueue.H>
#include <tpl_dynListQueue.H>
#include <bitArray.H>
#include <tpl_dynDlist.H>
#include <tpl_binNode.H>
#include <ah-errors.H>
# include <cassert>
# include <cstddef>
# include <type_traits>
# include <utility>

namespace Aleph {

/** @brief Whether calling `Fct` with `Args`, and taking its result as a
    `bool` in either way, cannot throw.

    A result that is not a `bool` converts to one implicitly where it is
    returned or assigned to a `bool`, and contextually where it is a
    condition, as in `if` and `while` and the built-in `not`, `and`, `or`
    and `?:`. The two conversions may differ: a result with an implicit
    `operator int()` and an `explicit operator bool()` converts through
    the first in a `return` and through the second in an `if`. The call
    and both conversions must not throw. The operations convert the result
    with `static_cast<bool>` before they apply `not`, `and` or `or` to
    it: an `operator!`, `operator&&` or `operator||` of the type of the
    result, which this trait does not look at, never runs.

    @tparam Fct the function or function object, as a reference.
    @tparam Args the types of the arguments of the call.
    @ingroup Trees
 */
template <class Fct, class... Args>
inline constexpr bool nothrow_condition_v =
  std::is_nothrow_invocable_r_v<bool, Fct, Args...> and
  requires { { static_cast<bool>(std::declval<Fct>()(std::declval<Args>()...)) } noexcept; };

/** @brief Whether the calls of `Cmp` that compare two keys of type `Key`,
    constant or not, give a `bool` without throwing.

    @tparam Cmp the comparison criteria, as a reference.
    @tparam Key the type of the keys.
    @ingroup Trees
 */
template <class Cmp, class Key>
inline constexpr bool nothrow_compare_keys_v =
  nothrow_condition_v<Cmp, const Key &, const Key &> and
  nothrow_condition_v<Cmp, const Key &, Key &> and
  nothrow_condition_v<Cmp, Key &, const Key &> and
  nothrow_condition_v<Cmp, Key &, Key &>;

/** @brief Whether `Compare` compares two keys of type `Key` without
    throwing, as the operations of the trees call it.

    The operations of the binary search trees that compare keys are
    `noexcept` only when this holds, so that what a comparison throws
    reaches their caller instead of ending the program: a `noexcept`
    function that lets an exception out calls `std::terminate()`.

    They call it through a constant or a non-constant reference, with the
    key that they search for and the key of a node, which is not constant,
    and take its result as a `bool`, as a condition or as a returned
    value. So each of these calls must not throw, nor either conversion of
    its result to `bool` (nothrow_condition_v): a comparison that gives a
    type whose conversion throws, or that has an overload for keys that
    are not constant that throws, makes the operations throw.

    @tparam Compare the comparison criteria of the tree.
    @tparam Key the type of the keys of the tree.
    @ingroup Trees
 */
template <class Compare, class Key>
inline constexpr bool nothrow_compare_v =
  nothrow_compare_keys_v<Compare &, Key> and
  nothrow_compare_keys_v<const Compare &, Key>;

/** @brief Whether `Compare` compares two keys of type `Key` without
    throwing, as nothrow_compare_v, and can be copied without throwing.

    For the operations that copy the comparison of the tree into an
    operation object before they compare.

    @tparam Compare the comparison criteria of the tree.
    @tparam Key the type of the keys of the tree.
    @ingroup Trees
 */
template <class Compare, class Key>
inline constexpr bool nothrow_compare_copy_v =
  nothrow_compare_v<Compare, Key> and
  std::is_nothrow_constructible_v<Compare, Compare &> and
  std::is_nothrow_constructible_v<Compare, const Compare &>;

/** Debug-only check that `root` is a valid tree for `Node`.

    Node types declared with a sentinel (`DECLARE_BINNODE_SENTINEL`:
    treaps, red-black and ranked trees, ...) represent the empty tree with
    `Node::NullPtr`, the address of a static sentinel node, not with
    `nullptr`. A `nullptr` stored in such a tree (e.g. `tree.getRoot() =
    nullptr`) corrupts it, and the next traversal dereferences it. In debug
    builds this check aborts with a message instead of a segmentation
    fault; with `NDEBUG` it compiles to nothing.

    @param[in] root root of the tree (or subtree) about to be walked
    @note For node types without a sentinel `Node::NullPtr` is `nullptr`,
    so the check always passes.
    @ingroup Trees
 */
template <BinNodeLike Node>
inline void assert_valid_tree_root([[maybe_unused]] const Node *root) noexcept
{
  assert((Node::NullPtr == nullptr or root != nullptr) and
         "nullptr is not an empty tree for a node type with a sentinel; use Node::NullPtr");
}
/** Depth up to which some traversals below work inside the call stack.

    A balanced tree is not taller than this, so these traversals handle it
    as they always did. Below this depth they switch to a method whose use
    of the call stack does not depend on the height of the tree, so that a
    degenerate tree does not exhaust it.

    @ingroup Trees
 */
inline constexpr size_t Bin_Tree_Depth_Bound = 128;

/** @brief A node that a traversal has to visit later, and its level.

    @ingroup Trees
 */
template <class Node>
struct Pending_Node
{
  Node *node;   ///< the node, or the root of a subtree to visit
  size_t level; ///< its level; that of the root of the tree is 0
};

/** Visit the nodes of a tree in preorder: the root, its left subtree and
    its right subtree.

    The definition calls itself twice. Here a list of tasks takes the place
    of those calls, so that a tree as deep as a list does not exhaust the
    call stack. A task is a subtree to visit, and the last one noted down
    is the first one done:

    -# Take the last task, and go down its subtree by the left.
    -# Visit each node on the way, and note down its right subtree for
       later.

    At the bottom, the last task is the right subtree of the deepest node
    that has one, which is just what comes next in preorder.

    For example, with the root 2 and its children 1 and 3, the way down
    visits 2, notes down the subtree of 3, and visits 1; then the task of 3
    visits it.

    @param[in] root of tree
    @param[in] visit called as `visit(p, level)` with each node and its
    level, which is 0 for the root
    @throws std::bad_alloc if more than `Bin_Tree_Depth_Bound` tasks wait at
    once, which only a deep tree may need, and there is no memory for them;
    and anything that `visit` throws
    @ingroup Trees
 */
template <class Node, class Visit>
inline void visit_in_preorder(Node *root, Visit &&visit)
{
  SmallVector<Pending_Node<Node>, Bin_Tree_Depth_Bound> tasks;
  tasks.append({root, 0}); // the first task is the whole tree

  while (not tasks.is_empty())
    {
      auto [p, level] = tasks.remove_last();

      // go down by the left, and leave the right subtrees for later
      for (; p != Node::NullPtr; p = LLINK(p), ++level)
        {
          visit(p, level);

          if (RLINK(p) != Node::NullPtr)
            tasks.append({RLINK(p), level + 1});
        }
    }
}

/** Visit the nodes of a tree in order: the left subtree, the root and the
    right subtree.

    A node cannot be visited when it is reached, since its left subtree goes
    before. So it waits:

    -# Go down by the left as far as possible. Each node on the way waits
       for its left subtree.
    -# At the bottom, the last node that waits has no left subtree left to
       visit: it is its turn. Visit it.
    -# Go to its right subtree and start again.

    For example, with the root 2 and its children 1 and 3, the way down
    leaves [2, 1] waiting; the visit to 1 leaves [2]; that to 2 leaves none
    and goes to the right, where 3 waits and is visited.

    @param[in] root of tree
    @param[in] visit called as `visit(p, level)` with each node and its
    level, which is 0 for the root
    @throws std::bad_alloc if more than `Bin_Tree_Depth_Bound` nodes wait at
    once, which only a deep tree may need, and there is no memory for them;
    and anything that `visit` throws
    @ingroup Trees
 */
template <class Node, class Visit>
inline void visit_in_order(Node *root, Visit &&visit)
{
  SmallVector<Pending_Node<Node>, Bin_Tree_Depth_Bound> waiting;
  Node *p = root;
  size_t level = 0;

  while (p != Node::NullPtr or not waiting.is_empty())
    {
      // go down by the left; the nodes on the way wait for their turn
      for (; p != Node::NullPtr; p = LLINK(p), ++level)
        waiting.append({p, level});

      const auto [node, node_level] = waiting.remove_last();
      visit(node, node_level);

      p = RLINK(node);
      level = node_level + 1;
    }
}

/** Visit the nodes of a tree in postorder: the left subtree, the right
    subtree and the root.

    A node waits for its two subtrees, first for the left one and then for
    the right one:

    -# Go down by the left as far as possible. Each node on the way waits.
    -# At the bottom, look at the last node that waits, whose left subtree
       is done. If its right subtree is not done yet, mark it as done, go to
       it and start again: the node goes on waiting meanwhile.
    -# If it is, both subtrees are done and it is the turn of the node: it
       waits no more, and is visited.

    For example, with the root 2 and its children 1 and 3, the way down
    leaves [2, 1] waiting. 1 has nothing on its right, and is visited. 2
    waits for its right subtree, where 3 is visited, and then comes 2.

    @param[in] root of tree
    @param[in] visit called as `visit(p, level)` with each node and its
    level, which is 0 for the root. It may free the node, which is not read
    after its visit
    @throws std::bad_alloc if more than `Bin_Tree_Depth_Bound` nodes wait at
    once, which only a deep tree may need, and there is no memory for them;
    and anything that `visit` throws
    @ingroup Trees
 */
template <class Node, class Visit>
inline void visit_in_postorder(Node *root, Visit &&visit)
{
  struct Waiting_Node
  {
    Node *node;
    size_t level;
    bool right_done; // whether its right subtree has been gone through
  };

  SmallVector<Waiting_Node, Bin_Tree_Depth_Bound> waiting;
  Node *p = root;
  size_t level = 0;

  while (p != Node::NullPtr or not waiting.is_empty())
    {
      // go down by the left; the nodes on the way wait for their turn
      for (; p != Node::NullPtr; p = LLINK(p), ++level)
        waiting.append({p, level, false});

      auto &last = waiting.get_last();
      if (not last.right_done and RLINK(last.node) != Node::NullPtr)
        {
          last.right_done = true;
          p = RLINK(last.node);
          level = last.level + 1;
          continue;
        }

      const auto [node, node_level, done] = waiting.remove_last();
      visit(node, node_level);
    }
}

/** Traverse inorder a binary tree.

    `inOrderRec(root,visit)` performs an inorder traversal of tree
    rooted by `root` and on each node executes a visit function with
    the following signature:

        void (*visitFct)(Node* p, int level, int pos)

    Where:
    -# `p`: pointer to visited node.
    -# `level`: level of node `p`.
    -# `pos`: ordinal indicating the visited order

    \deprecated Probably this function will be removed in future
    versions. Use the functor `For_Each_In_Order` or `traverse()` instead

    @param[in] root pointer to tree's root
    @param[in] visitFct pointer to visit function
    @return the number of nodes of tree
    @see preOrderRec() postOrderRec() For_Each_In_Order traverse()
    @ingroup Trees
*/
template <BinNodeLike Node>
inline int inOrderRec(Node *root, void (*visitFct)(Node *, int, int))
{
  assert_valid_tree_root(root);
  int position = 0;
  visit_in_order(root, [&] (Node *p, const size_t level)
    {
      visitFct(p, static_cast<int>(level), position++);
    });
  return position;
}


/** Traverse in preorder a binary tree.

    `preOrderRec(root,visit)` performs a preorder traversal of tree
    rooted by `root` and on each node executes a visit function with
    the following signature:

        void (*visitFct)(Node* p, int level, int pos)

    Where:
    -# `p`: pointer to visited node.
    -# `level`: level of node `p`.
    -# `pos`: ordinal indicating the visit order

    \deprecated Probably this function will be removed in future
    versions. Use the functor For_Each_Preorder instead

    @param[in] root pointer to tree's root
    @param[in] visitFct pointer to visit function
    @return the number of nodes of tree
    @see preOrderRec() postOrderRec()
    @ingroup Trees
*/
template <BinNodeLike Node>
inline int preOrderRec(Node *root, void (*visitFct)(Node *, int, int))
{
  assert_valid_tree_root(root);
  int position = 0;
  visit_in_preorder(root, [&] (Node *p, const size_t level)
    {
      visitFct(p, static_cast<int>(level), position++);
    });
  return position;
}


/** Traverse in postorder a binary tree.

    `postOrderRec(root,visit)` performs an inorder traversal of tree
    rooted by `root` and on each node executes a visit function with
    the following signature:

        void (*visitFct)(Node* p, int level, int pos)

    Where:
    -# `p`: pointer to visited node.
    -# `level`: level of node `p`.
    -# `pos`: ordinal indicating the visit order

    \deprecated Probably this function will be removed in future
    versions. Use the functor For_Each_Postorder instead

    @param[in] root pointer to tree's root
    @param[in] visitFct pointer to visit function
    @return the number of nodes of tree
    @see preOrderRec() postOrderRec()
    @ingroup Trees
*/
template <BinNodeLike Node>
inline int postOrderRec(Node *root, void (*visitFct)(Node *, int, int))
{
  assert_valid_tree_root(root);
  int position = 0;
  visit_in_postorder(root, [&] (Node *p, const size_t level)
    {
      visitFct(p, static_cast<int>(level), position++);
    });
  return position;
}


/** Generic inorder traversal of a binary tree

    For_Each_In_Order traverses a binary tree in order. For each
    is node is called an operation with the following signature:

       struct Op
       {
         void operator () (Node * p)
         {
           // operation
         }
       };

    @ingroup Trees
 */
template <class Node>
class For_Each_In_Order
{
  template <class Op>
  static void for_each_inorder(Node *root, Op &&op)
  {
    visit_in_order(root, [&op] (Node *p, size_t) { op(p); });
  }


public:
  /// Invoke to traversal from root node
  template <class Op>
  void traverse(Node *root, Op &&op) const
  {
    for_each_inorder(root, std::forward<Op>(op));
  }

  /// @brief See `traverse(Node * root, Op && op)`.
  template <class Op>
  void operator () (Node *root, Op &op) const
  {
    for_each_inorder(root, op);
  }

  /// @brief See `traverse(Node * root, Op && op)`.
  template <class Op>
  void operator () (Node *root, Op &&op) const
  {
    for_each_inorder(root, std::forward<Op>(op));
  }
};

/** Execute an operation in order sense for each node of tree.

    @param[in] root of tree
    @param[in] op operation to be executed on each node
    @ingroup Trees
*/
template <BinNodeLike Node, class Op>
inline void for_each_in_order(Node *root, Op &&op)
{
  return For_Each_In_Order<Node>().traverse(root, std::forward<Op>(op));
}

/** Generic preorder traversal of a binary tree

   For_Each_Preorder traverses a binary tree in preorder. For each
   is node is called an operation with the following signature:

       struct Op
       {
         void operator () (Node * p)
         {
           // operation
         }
       };

   @ingroup Trees
*  @author Leandro Rabindranath León
*/
template <class Node>
class For_Each_Preorder
{
  template <class Op>
  static void preorder(Node *root, Op &&op)
  {
    visit_in_preorder(root, [&op] (Node *p, size_t) { op(p); });
  }


public:
  /// Invoke the traversal
  template <class Op>
  void traverse(Node *root, Op &&op) const
  {
    return preorder(root, std::forward<Op>(op));
  }

  /// @brief See `traverse(Node * root, Op && op)`.
  template <class Op>
  void operator () (Node *root, Op &op) const
  {
    preorder(root, op);
  }

  /// @brief See `traverse(Node * root, Op && op)`.
  template <class Op>
  void operator () (Node *root, Op &&op = Op()) const
  {
    preorder(root, std::forward<Op>(op));
  }
};

/** Execute an operation in preorder sense for each node of tree.

    @param[in] root of tree
    @param[in] op operation to be executed on each node
    @ingroup Trees
*/
template <BinNodeLike Node, class Op>
void for_each_preorder(Node *root, Op &&op)
{
  For_Each_Preorder<Node>().traverse(root, std::forward<Op>(op));
}

/** Generic postorder traversal of a binary tree

    For_Each_Postorder traverses a binary tree in preorder. For each
    is node is called an operation with the following signature:

          struct Op
    {
      void operator () (Node * p)
      {
        // operation
      }
    };

    @ingroup Trees
*/
template <class Node>
class For_Each_Postorder
{
  template <class Op>
  static void postorder(Node *root, Op &&op)
  {
    visit_in_postorder(root, [&op] (Node *p, size_t) { op(p); });
  }


public:
  /// Invoke the traversal
  template <class Op>
  void traverse(Node *root, Op &&op) const
  {
    return postorder(root, std::forward<Op>(op));
  }

  /// @brief See `traverse(Node * root, Op && op)`.
  template <class Op>
  void operator () (Node *root, Op &op) const
  {
    postorder(root, op);
  }

  /// @brief See `traverse(Node * root, Op && op)`.
  template <class Op>
  void operator () (Node *root, Op &&op = Op()) const
  {
    postorder(root, std::forward<Op>(op));
  }
};

/** Execute an operation in postorder sense for each node of tree.

    @param[in] root of tree
    @param[in] op operation to be executed on each node
    @ingroup Trees
*/
template <BinNodeLike Node, class Op>
void for_each_postorder(Node *root, Op &&op)
{
  For_Each_Postorder<Node>().traverse(root, std::forward<Op>(op));
}

/// @brief Append to `acc` the nodes of the tree `root` in preorder.
template <BinNodeLike Node>
static void prefix(Node *root, DynList<Node *> &acc)
{
  visit_in_preorder(root, [&acc] (Node *p, size_t) { acc.append(p); });
}


/// @brief Append to `acc` the nodes of the tree `root` in inorder.
template <BinNodeLike Node>
static void infix(Node *root, DynList<Node *> &acc)
{
  visit_in_order(root, [&acc] (Node *p, size_t) { acc.append(p); });
}


/// @brief Append to `acc` the nodes of the tree `root` in postorder.
template <BinNodeLike Node>
static void suffix(Node *root, DynList<Node *> &acc)
{
  visit_in_postorder(root, [&acc] (Node *p, size_t) { acc.append(p); });
}


/** Return a list with preorder traversal of a tree

    @param[in] root of tree
    @return a list of nodes sorted by preorder traversal
    \throw bad_alloc if there is no enough memory
    @ingroup Trees
 */
template <BinNodeLike Node>
DynList<Node *> prefix(Node *root)
{
  DynList<Node *> ret_val;
  prefix(root, ret_val);
  return ret_val;
}

/** Return a list with inorder traversal of a tree

    @param[in] root of tree
    @return a list of nodes sorted by inorder traversal
    \throw bad_alloc if there is no enough memory
    @ingroup Trees
 */
template <BinNodeLike Node>
DynList<Node *> infix(Node *root)
{
  DynList<Node *> ret_val;
  infix(root, ret_val);
  return ret_val;
}

/** Return a list with postorder traversal of a tree

    @param[in] root of tree
    @return a list of nodes sorted by postorder traversal
    \throw bad_alloc if there is no enough memory
    @ingroup Trees
 */
template <BinNodeLike Node>
DynList<Node *> suffix(Node *root)
{
  DynList<Node *> ret_val;
  suffix(root, ret_val);
  return ret_val;
}

/** Count the number of nodes of a binary tree

    The definition is recursive: a tree has one node, its root, and those
    of its left and right subtrees. A function that calls itself says just
    that, but its calls nest as deep as the tree, and a tree of a million
    nodes as deep as a list exhausts the call stack.

    So the tree is counted as one would do it by hand. Start at the root
    and go down by the left, counting each node on the way. A node with a
    right subtree leaves a task for later: to count that subtree. At the
    bottom, take the last task noted down and do the same from the root of
    its subtree. When no task is left, the tree is counted: each node was
    reached once, either by going down from its parent or as a task.

    For example, in this tree the way down counts 4, 2 and 1, and notes
    down the subtrees of 6 and 3. Then the task of 3 counts it, and that of
    6 counts 6 and 5, and notes down 7, the last one.

    @verbatim
            4
          /   \
         2     6
        / \   / \
       1   3 5   7
    @endverbatim

    @param[in] root of tree
    @return the number of nodes
    @note The name is that of its first version, which was recursive.
    @note The tasks only take memory from the heap if more than
    `Bin_Tree_Depth_Bound` are pending at once, which only a tree deeper
    than that may need; a failure of that allocation terminates the program,
    since the function is `noexcept`.
    @ingroup Trees
 */
template <BinNodeLike Node>
inline size_t compute_cardinality_rec(Node *root) noexcept
{
  assert_valid_tree_root(root);

  size_t count = 0;
  SmallVector<Node *, Bin_Tree_Depth_Bound> subtrees_to_count;
  subtrees_to_count.append(root); // the first task is the whole tree

  while (not subtrees_to_count.is_empty())
    {
      Node *p = subtrees_to_count.remove_last();

      // go down by the left, and leave the right subtrees for later
      while (p != Node::NullPtr)
        {
          ++count;

          if (RLINK(p) != Node::NullPtr)
            subtrees_to_count.append(RLINK(p));

          p = LLINK(p);
        }
    }

  return count;
}

/// @brief See `compute_cardinality_rec(Node * root)`.
template <BinNodeLike Node>
inline size_t size(Node *root) noexcept
{
  return compute_cardinality_rec(root);
}

/** Compute the height of a tree with an explicit stack of pending subtrees.

    @param[in] root of tree
    @return the height
    @note The stack only allocates if more than `Bin_Tree_Depth_Bound`
    subtrees are pending at once; a failure of that allocation terminates
    the program, since the function is `noexcept`.
    @see computeHeightRec()
    @ingroup Trees
 */
template <BinNodeLike Node>
inline size_t compute_height_with_stack(Node *root) noexcept
{
  if (root == Node::NullPtr)
    return 0;

  // each entry is a subtree that remains to be visited and its depth
  SmallVector<std::pair<Node *, size_t>, Bin_Tree_Depth_Bound> pending;
  pending.push_back(std::pair<Node *, size_t>(root, 1));

  size_t height = 0;
  while (not pending.is_empty())
    {
      auto [p, depth] = pending.remove_last();

      // go down the left branch and defer the right subtrees
      for (; p != Node::NullPtr; p = LLINK(p), ++depth)
        if (Node *r = RLINK(p); r != Node::NullPtr)
          pending.push_back(std::pair<Node *, size_t>(r, depth + 1));

      height = std::max(height, depth - 1); // depth of the last node visited
    }

  return height;
}

/** Compute the height of a tree by a recursion of bounded depth.

    A subtree that hangs deeper than `levels` is measured by
    compute_height_with_stack().

    @param[in] root of tree
    @param[in] levels number of levels that the recursion may still go down
    @return the height
    @see computeHeightRec()
    @ingroup Trees
 */
template <BinNodeLike Node>
inline size_t compute_height_bounded(Node *root, const size_t levels) noexcept
{
  if (root == Node::NullPtr)
    return 0;

  if (levels == 0) [[unlikely]]
    return compute_height_with_stack(root);

  // both links are read before going down, so that the two loads overlap
  Node *l = LLINK(root);
  Node *r = RLINK(root);
  const size_t left_height = l == Node::NullPtr ? 0 : compute_height_bounded(l, levels - 1);
  const size_t right_height = r == Node::NullPtr ? 0 : compute_height_bounded(r, levels - 1);

  return 1 + std::max(left_height, right_height);
}

/** Compute the height of `root`

    The recursion is bounded: a subtree that hangs deeper than
    `Bin_Tree_Depth_Bound` is measured with an explicit stack, so a
    degenerate tree does not exhaust the call stack.

    @param[in] root of tree
    @return the height
    @note For a tree taller than `Bin_Tree_Depth_Bound` the explicit stack
    may allocate; a failure of that allocation terminates the program,
    since the function is `noexcept`.
    @ingroup Trees
 */
template <BinNodeLike Node>
inline size_t computeHeightRec(Node *root) noexcept
{
  assert_valid_tree_root(root);

  return compute_height_bounded(root, Bin_Tree_Depth_Bound);
}

/** Dispose of every node of a tree in postorder with \f$O(1)\f$ additional
    memory.

    The way back from the node in course to the root is kept in the tree
    itself: while the subtrees of a node are disposed of, its left link
    points to its parent, and its right link is cleared as soon as the right
    subtree is entered. Neither the call stack nor the heap is used,
    whatever the shape of the tree.

    @param[in] root of the tree
    @param[in] dispose operation invoked once on each node, when the nodes
    below it are gone and both its links are `Node::NullPtr`; it must not
    throw
    @note \f$O(n)\f$: each link is read and written a constant number of
    times. The links of the nodes are rewritten, so the tree must be
    abandoned by the caller.
    @ingroup Trees
 */
template <BinNodeLike Node, class Dispose>
inline void dispose_tree_by_link_inversion(Node *root, Dispose & dispose) noexcept
{
  if (root == Node::NullPtr)
    return;

  Node *parent = Node::NullPtr; // of p; each ancestor keeps its own in LLINK
  Node *p = root;
  while (true)
    {
      // Go down to a leaf, first by the left, leaving in each node the way
      // back to its parent.
      while (true)
        {
          Node *child = LLINK(p);
          if (child == Node::NullPtr)
            {
              child = RLINK(p);
              if (child == Node::NullPtr)
                break;
              RLINK(p) = Node::NullPtr; // the right subtree is the one in course
            }
          LLINK(p) = parent;
          parent = p;
          p = child;
        }

      // Nothing hangs from p. Dispose of it and go up while the node reached
      // has no right subtree left; otherwise that subtree is the next one.
      while (true)
        {
          dispose(p);
          if (parent == Node::NullPtr)
            return;

          p = parent;
          parent = LLINK(p);
          Node *r = RLINK(p);
          LLINK(p) = Node::NullPtr;
          if (r == Node::NullPtr)
            continue;

          RLINK(p) = Node::NullPtr;
          LLINK(p) = parent;
          parent = p;
          p = r;
          break;
        }
    }
}

/** Dispose of every node of a tree in postorder.

    The recursion is bounded: a subtree that hangs deeper than `levels` is
    disposed of by dispose_tree_by_link_inversion(), which keeps the order.
    A degenerate tree therefore exhausts neither the call stack nor the
    memory, which matters because the destructors pass here.

    @param[in] root of the tree
    @param[in] dispose operation invoked once on each node, when the nodes
    below it are gone and both its links are `Node::NullPtr`; it must not
    throw
    @param[in] levels number of levels that the recursion may still go down
    @note \f$O(n)\f$. The left subtree of a node is disposed of before the
    right one. The tree must be abandoned by the caller.
    @ingroup Trees
 */
template <BinNodeLike Node, class Dispose>
inline void dispose_tree_nodes(Node *root, Dispose & dispose,
                               const size_t levels = Bin_Tree_Depth_Bound) noexcept
{
  if (root == Node::NullPtr)
    return;

  if (levels == 0) [[unlikely]]
    {
      dispose_tree_by_link_inversion(root, dispose);
      return;
    }

  dispose_tree_nodes(LLINK(root), dispose, levels - 1);
  dispose_tree_nodes(RLINK(root), dispose, levels - 1);
  LLINK(root) = RLINK(root) = Node::NullPtr; // what hung from them is gone
  dispose(root);
}

/** Free all the memory occupied by the tree `root`

    The nodes are freed in postorder: a node is freed after the nodes of
    its left subtree and of its right subtree, in that order, and with both
    its links already set to `Node::NullPtr`. The depth of the recursion is
    bounded and nothing is allocated, whatever the height of the tree; see
    dispose_tree_nodes().

    \note It is assumed that the nodes were allocated with `new`
    operator.

    @param[in,out] root of tree to free; it is left as `Node::NullPtr`
    @note \f$O(n)\f$.
    @ingroup Trees
 */
template <BinNodeLike Node>
inline void destroyRec(Node *&root) noexcept
{
  assert_valid_tree_root(root);

  const auto free_node = [] (Node *p) noexcept { delete p; };
  dispose_tree_nodes(root, free_node);
  root = Node::NullPtr;
}

/** Traverses the tree and calls key's destructors

    The keys are destroyed in postorder and the links of every node are
    left as `Node::NullPtr`, as in destroyRec(). The depth of the recursion
    is bounded and nothing is allocated.

        @param[in,out] root of tree whose keys are destroyed; it is left as
        `Node::NullPtr`
        @ingroup Trees

        @Warning This function does not free the memory occupied
        by the nodes. It only calls the key destructors. Be careful
        about double frees if Node calls key destructor in its own
        destructor. The function is useful when nodes are allocated
        in a memory pool, and you want to free only the keys or an arena
        allocator is used for nodes.
     */
template <BinNodeLike Node>
inline void callKeyDestructorsRec(Node *&root) noexcept
{
  assert_valid_tree_root(root);

  using Key = typename Node::key_type;

  const auto destroy_key = [] (Node *p) noexcept { p->get_key().~Key(); };
  dispose_tree_nodes(root, destroy_key);
  root = Node::NullPtr;
}

/** Copy a tree

    The traversal does not recurse: it keeps the pending subtrees in a
    stack of its own, so a degenerate tree does not exhaust the call stack.

    @param[in] root of tre to be copied
    @return a copy of tree with `root`
    \throw bad_alloc if there is no enough memory; the nodes already copied
    are freed
    @note The name is kept for compatibility.
    @ingroup Trees
 */
template <BinNodeLike Node>
[[nodiscard]] inline Node *copyRec(Node *root)
{
  assert_valid_tree_root(root);
  if (root == Node::NullPtr)
    return Node::NullPtr;

  Node *tgt_root = Node::NullPtr;

  try
    {
      // Each entry is a source subtree that remains to be copied and the
      // link of the copy where it must hang.
      SmallVector<std::pair<Node *, Node **>, Bin_Tree_Depth_Bound> pending;
      pending.push_back(std::pair<Node *, Node **>(root, &tgt_root));

      while (not pending.is_empty())
        {
          auto [src, link] = pending.remove_last();

          // Go down the left branch and defer the right subtrees, which
          // copies the nodes in preorder, as a recursion would. A copy
          // hangs from its link as soon as it exists, so that the tree of
          // tgt_root owns every node if something throws.
          for (; src != Node::NullPtr; src = LLINK(src))
            {
              Node *tgt = new Node(*src);
              *link = tgt;
              if (Node *r = RLINK(src); r != Node::NullPtr)
                pending.push_back(std::pair<Node *, Node **>(r, &RLINK(tgt)));
              link = &LLINK(tgt);
            }
        }
    }
  catch (...)
    {
      destroyRec(tgt_root);
      throw;
    }

  return tgt_root;
}

/** Return `true` if a condition holds for every node of a tree.

    It goes through the tree in preorder, as visit_in_preorder(), and stops
    at the first node that does not meet the condition.

    @param[in] root of tree
    @param[in] holds called as `holds(p)` with each node
    @return `true` if `holds` gives `true` for every node
    @throws std::bad_alloc if more than `Bin_Tree_Depth_Bound` subtrees wait
    at once, which only a deep tree may need, and there is no memory for
    them; and anything that `holds` throws
    @ingroup Trees
 */
template <class Node, class Holds>
[[nodiscard]] inline bool holds_for_every_node(Node *root, Holds &&holds)
{
  SmallVector<Node *, Bin_Tree_Depth_Bound> tasks;
  tasks.append(root); // the first task is the whole tree

  while (not tasks.is_empty())
    // go down by the left, and leave the right subtrees for later
    for (Node *p = tasks.remove_last(); p != Node::NullPtr; p = LLINK(p))
      {
        if (not holds(p))
          return false;

        if (RLINK(p) != Node::NullPtr)
          tasks.append(RLINK(p));
      }

  return true;
}

/** Return `true` if both trees are similar

    Two binary tree are similar if they have the same topological
    form.

    @param[in] t1 root of first tree
    @param[in] t2 root of second tree
    @return `true` if `t1` and `t2` are similar; `false` otherwise
    @note Only a deep tree, with more than `Bin_Tree_Depth_Bound` pairs
    waiting at once, takes memory from the heap; a failure of that
    allocation terminates the program, since the function is `noexcept`.
    @see areEquivalents()
 */
template <BinNodeLike Node>
inline bool areSimilar(Node *t1, Node *t2) noexcept
{
  // Each task is a pair of subtrees, one of each tree and in the same place,
  // to compare. The trees are similar if no pair tells them apart.
  SmallVector<std::pair<Node *, Node *>, Bin_Tree_Depth_Bound> pairs;
  pairs.append({t1, t2});

  while (not pairs.is_empty())
    {
      const auto [p, q] = pairs.remove_last();
      if (p == q) // the same subtree, or both empty
        continue;

      if (p == Node::NullPtr or q == Node::NullPtr)
        return false;

      pairs.append({RLINK(p), RLINK(q)});
      pairs.append({LLINK(p), LLINK(q)}); // the last one is done first
    }

  return true;
}


/** Return `true` if trees are equivalents

    Two binary tree are similar if they are similar and each pair of
    nodes in preorder traversal have the same keys

    @param[in] t1 root of first tree
    @param[in] t2 root of second tree
    @param[in] op comparison operation
    @return `true` t1 and t2 are equivalents; `false` otherwise
    @note Only a deep tree, with more than `Bin_Tree_Depth_Bound` pairs
    waiting at once, takes memory from the heap; a failure of that
    allocation terminates the program, since the function is `noexcept`.
    @see areEquivalents()
  */
template <BinNodeLike Node, class Equal>
inline bool areEquivalents(Node *t1, Node *t2, Equal &op) noexcept
{
  // As areSimilar(), and the roots of each pair must have equal keys too
  SmallVector<std::pair<Node *, Node *>, Bin_Tree_Depth_Bound> pairs;
  pairs.append({t1, t2});

  while (not pairs.is_empty())
    {
      const auto [p, q] = pairs.remove_last();
      if (p == q) // the same subtree, or both empty
        continue;

      if (p == Node::NullPtr or q == Node::NullPtr or not op(KEY(p), KEY(q)))
        return false;

      pairs.append({RLINK(p), RLINK(q)});
      pairs.append({LLINK(p), LLINK(q)}); // the last one is done first
    }

  return true;
}


/// @brief See `areEquivalents(Node * t1, Node * t2, Equal & op)`.
template <BinNodeLike Node, class Equal = std::equal_to<typename Node::key_type>>
inline bool areEquivalents(Node *t1, Node *t2, Equal &&op = Equal()) noexcept
{
  return areEquivalents(t1, t2, op);
}

/** Traverse a binary tree by levels.

    The visit function must have the following signature:

        void (*visitFct)(Node* p, int level, bool is_left)

    Where:
    -# `p`: pointer to currently visited node
    -# `pos`: ordinal indicating the visit order
    -# `is_left`: `true` if `p` is a left child; `false` otherwise

    @param[in] root of tree
    @param[in] visitFct visit function
    \throw bad_alloc if there is no enough memory
    @ingroup Trees
   */
template <BinNodeLike Node>
inline void levelOrder(Node *root, void (*visitFct)(Node *, int, bool))
{
  assert_valid_tree_root(root);
  if (root == Node::NullPtr)
    return;

  DynListQueue<std::pair<Node *, bool>> queue;
  queue.put(std::pair<Node *, bool>(root, bool()));

  for (int pos = 0; not queue.is_empty(); pos++)
    {
      std::pair<Node *, bool> pr = queue.get();
      Node *&p = pr.first;

      (*visitFct)(p, pos, pr.second);

      if (LLINK(p) != Node::NullPtr)
        queue.put(std::pair<Node *, bool>(LLINK(p), true));

      if (RLINK(p) != Node::NullPtr)
        queue.put(std::pair<Node *, bool>(RLINK(p), false));
    }
}

/** Level traverse a tree and execute an operation

    `operation()` must have the following signature:

        bool operation(Node* p)

    if the result is `true` then the traversal continues; otherwise it
    stops.

    @param[in] root of tree
    @param[in] operation to execute on each visited node
    @return `true` if all the nodes were visited; `false` otherwise

    @ingroup Trees
*/
template <BinNodeLike Node, class Operation>
inline bool level_traverse(Node *root, Operation &operation)
{
  if (root == Node::NullPtr)
    return true;

  DynListQueue<Node *> queue;
  queue.put(root);
  while (not queue.is_empty())
    {
      Node *p = queue.get();
      if (not operation(p))
        return false;

      if (LLINK(p) != Node::NullPtr)
        queue.put(LLINK(p));

      if (RLINK(p) != Node::NullPtr)
        queue.put(RLINK(p));
    }
  return true;
}

template <BinNodeLike Node, class Operation>
inline bool level_traverse(Node *root, Operation &&operation)
{
  return level_traverse<Node, Operation>(root, operation);
}

/** @brief A subtree to build from its preorder or postorder traversal and
    its inorder one: its range in each one, and the link where it hangs.

    @ingroup Trees
 */
template <class Node>
struct Subtree_To_Build
{
  std::ptrdiff_t first;    ///< its first key in the preorder or postorder
  std::ptrdiff_t last;     ///< its last key there
  std::ptrdiff_t in_first; ///< its first key in the inorder
  std::ptrdiff_t in_last;  ///< its last key there
  Node **link;             ///< the link where its root hangs
};

/** Find the key of a root in its range of an inorder traversal.

    @param[in] inorder array with the inorder traversal
    @param[in] first index of the range
    @param[in] last index of the range
    @param[in] key to find
    @return the index of `key`
    @throws std::domain_error if `key` is not in the range
    @ingroup Trees
 */
template <typename Key>
inline std::ptrdiff_t find_in_inorder(const DynArray<Key> &inorder, const std::ptrdiff_t first,
                                      const std::ptrdiff_t last, const Key &key)
{
  std::ptrdiff_t i = first;
  while (i <= last and not (inorder[i] == key))
    ++i;

  ah_domain_error_if(i > last) << "root key not found in inorder array (corrupted input)";

  return i;
}

/** Build a binary tree form its preorder and inorder traversals

    `build_tree()` takes two dynamic arrays with the preorder and
    inorder traversal of keys and builds the correspondent tree.

    @param[in] preorder array with the preorder traversal
    @param[in] l_p first index in `preorder`
    @param[in] r_p last index in `preorder`
    @param[in] inorder array with the preorder traversal
    @param[in] l_i first index in `inorder`
    @param[in] r_i last index in `inorder`
    @return the root of built tree
    @throws std::bad_alloc if there is not enough memory
    @throws std::domain_error if the key of a root is not in its range of
    `inorder`
    @note If it throws, the nodes already built are freed.
    @note The indexes are `std::ptrdiff_t`: signed, since an empty range
    has its last index before its first, and of 64 bits also on 64-bit
    Windows, where a `long` has 32.
    @ingroup Trees
 */
template <template <class> class Node, typename Key>
inline Node<Key> *build_tree(const DynArray<Key> &preorder,
                             std::ptrdiff_t l_p, std::ptrdiff_t r_p,
                             const DynArray<Key> &inorder,
                             std::ptrdiff_t l_i, std::ptrdiff_t r_i)
{
  assert(r_p - l_p == r_i - l_i);

  // Each task is a subtree to build. The first one is the whole tree
  Node<Key> *root = Node<Key>::NullPtr;
  SmallVector<Subtree_To_Build<Node<Key>>, Bin_Tree_Depth_Bound> tasks;
  tasks.append({l_p, r_p, l_i, r_i, &root});

  try
    {
      while (not tasks.is_empty())
        {
          const auto [first, last, in_first, in_last, link] = tasks.remove_last();
          if (first > last) // an empty subtree
            continue;

          // the preorder has the root, the left subtree and the right one
          const Key &key = preorder[first];
          auto *p = *link = new Node<Key>(key);
          if (first == last)
            continue;

          // In the inorder, the keys before that of the root are those
          // of its left subtree, and the ones after it, of the right one
          const std::ptrdiff_t i = find_in_inorder(inorder, in_first, in_last, key);
          const std::ptrdiff_t num_left = i - in_first;

          tasks.append({first + num_left + 1, last, i + 1, in_last, &RLINK(p)});
          tasks.append({first + 1, first + num_left, in_first, i - 1, &LLINK(p)});
        }
    }
  catch (...)
    {
      destroyRec(root); // every node built hangs from it
      throw;
    }

  return root;
}


/** Build a binary tree from its postorder and inorder traversals

    `build_postorder()` takes two dynamic arrays with the postorder and
    inorder traversal of keys and builds the correspondent tree.

    @param[in] post array with the postorder traversal
    @param[in] lp first index in `post`
    @param[in] rp last index in `post`
    @param[in] in array with the inorder traversal
    @param[in] li first index in `in`
    @param[in] ri last index in `in`
    @return the root of built tree
    @throws std::bad_alloc if there is not enough memory
    @throws std::domain_error if the key of a root is not in its range of
    `in`
    @note If it throws, the nodes already built are freed.
    @note The indexes are `std::ptrdiff_t`: signed, since an empty range
    has its last index before its first, and of 64 bits also on 64-bit
    Windows, where a `long` has 32.
    @ingroup Trees
 */
template <template <class> class Node, typename Key>
inline Node<Key> *build_postorder(const DynArray<Key> &post,
                                  std::ptrdiff_t lp, std::ptrdiff_t rp,
                                  const DynArray<Key> &in,
                                  std::ptrdiff_t li, std::ptrdiff_t ri)
{
  assert(rp - lp == ri - li);

  // Each task is a subtree to build. The first one is the whole tree
  Node<Key> *root = Node<Key>::NullPtr;
  SmallVector<Subtree_To_Build<Node<Key>>, Bin_Tree_Depth_Bound> tasks;
  tasks.append({lp, rp, li, ri, &root});

  try
    {
      while (not tasks.is_empty())
        {
          const auto [first, last, in_first, in_last, link] = tasks.remove_last();
          if (first > last) // an empty subtree
            continue;

          // the postorder has the left subtree, the right one and the root
          const Key &key = post[last];
          auto *p = *link = new Node<Key>(key);
          if (first == last)
            continue;

          // In the inorder, the keys before that of the root are those
          // of its left subtree, and the ones after it, of the right one
          const std::ptrdiff_t i = find_in_inorder(in, in_first, in_last, key);
          const std::ptrdiff_t num_left = i - in_first;

          tasks.append({first + num_left, last - 1, i + 1, in_last, &RLINK(p)});
          tasks.append({first, first + num_left - 1, in_first, i - 1, &LLINK(p)});
        }
    }
  catch (...)
    {
      destroyRec(root); // every node built hangs from it
      throw;
    }

  return root;
}


/** Append to a list the nodes of a level of a binary tree.

    @param[in] root of the tree
    @param[in] level of the nodes
    @param[in] current_level level of `root`
    @param[in,out] level_list the list
    \throw bad_alloc if there is no enough memory
 */
template <BinNodeLike Node>
inline void compute_nodes_in_level_helper(Node *root, const int level, const int current_level,
                                          DynDlist<Node *> &level_list)
{
  // Each task is a subtree to go through and the level of its root. The
  // left subtree is noted down last, so the nodes come from left to right
  SmallVector<std::pair<Node *, int>, Bin_Tree_Depth_Bound> tasks;
  tasks.append({root, current_level});

  while (not tasks.is_empty())
    {
      const auto [p, p_level] = tasks.remove_last();
      if (p == Node::NullPtr)
        continue;

      if (p_level == level)
        {
          level_list.append(p);
          continue; // it is not worth descending further
        }

      tasks.append({RLINK(p), p_level + 1});
      tasks.append({LLINK(p), p_level + 1});
    }
}


/** Count the number of nodes in a specific tree level

    @param[in] root of tre
    @param[in] level desired to be counted
    @return a list with all the nodes of `level`
    \throw bad_alloc if there is no enough memory
    @ingroup Trees
 */
template <BinNodeLike Node>
inline DynDlist<Node *> compute_nodes_in_level(Node *root, const int &level)
{
  DynDlist<Node *> list;
  compute_nodes_in_level_helper(root, level, 0, list);
  return list;
}

/** Traverse inorder a binary tree without recursion and without stack.

    `inOrderThreaded(root,visit)` traverses inorder the binary tree
    by building partial threads to succesor nodes. This implicates
    that during the traversal the links coulld be invalid.

    The visit function has the following signature:

        void (*visitFct)(Node* p, int level, int pos)

    Where:
    -# `p`: pointer to the currently visited node
    -# `level`: the level of visited node
    -# pos: ordinal position in the inorder traversal

    @param[in] root of tree
    @param[in] visitFct pointer to visit function
    @see preOrderThreaded()
    @ingroup Trees
 */
template <BinNodeLike Node>
inline void inOrderThreaded(Node *root, void (*visitFct)(Node *))
{
  if (root == Node::NullPtr)
    return;

  Node *p = root, *r = Node::NullPtr;
  while (p != Node::NullPtr)
    {
      Node *q = LLINK(p);
      if (q == Node::NullPtr)
        {  // No left branch ==> visit p
          (*visitFct)(p);
          r = p;
          p = RLINK(p);
          continue;
        }

      // Move towards the rightmost node of the left branch
      while (q != r and RLINK(q) != Node::NullPtr)
        q = RLINK(q);

      if (q != r)        // Does p have a predecessor?
        {                // yes ==> leave a thread in order to later come back and visit p
          RLINK(q) = p;  // place the thread here
          p = LLINK(p);  // keep descending on the left
          continue;
        }

      (*visitFct)(p);

      RLINK(q) = Node::NullPtr;  // delete thread
      r = p;
      p = RLINK(p);  // advance to the right branch
    }
}

/** Traverse preorder a binary tree without recursion and without stack.

    `preOrderThreaded(root,visit)` traverses preorder the binary tree
    by building partial threads to successor nodes. This implicates
    that during the traversal the links could be invalid.

    The visit function has the following signature:

        void (*visitFct)(Node* p, int level, int pos)

    Where:
    -# `p`: pointer to the currently visited node
    -# `level`: the level of visited node
    -# pos: ordinal position in the inorder traversal

    @param[in] node of tree
    @param[in] visitFct pointer to visit function
    @see inOrderThreaded()
    @ingroup Trees
*/
template <BinNodeLike Node>
inline void preOrderThreaded(Node *node, void (*visitFct)(Node *))
{
  if (node == Node::NullPtr)
    return;

  Node *p = node, *r = Node::NullPtr;
  while (p != Node::NullPtr)
    {
      Node *q = LLINK(p);

      if (q == Node::NullPtr)
        {
          (*visitFct)(p);
          r = p;
          p = RLINK(p);
          continue;
        }

      // advance towards the rightmost node of the left branch
      while (q != r and RLINK(q) != Node::NullPtr)
        q = RLINK(q);

      if (q != r)
        {
          RLINK(q) = p;
          (*visitFct)(p);
          p = LLINK(p);
          continue;
        }

      RLINK(q) = Node::NullPtr; /* delete thread */
      r = p;
      p = RLINK(p); /* advance to right branch */
    }
}

/** Compute the internal path length

    @param[in] p root of tree
    @return the internal path length: the sum of the levels of the nodes
    @note Only a deep tree, with more than `Bin_Tree_Depth_Bound` subtrees
    waiting at once, takes memory from the heap; a failure of that
    allocation terminates the program, since the function is `noexcept`.
    @ingroup Trees
 */
template <BinNodeLike Node>
inline size_t internal_path_length(Node *p) noexcept
{
  assert_valid_tree_root(p);
  size_t length = 0;
  visit_in_preorder(p, [&length] (Node *, const size_t level) { length += level; });
  return length;
}


/** Compute a bit code for the binary tree

    `tree_to_bits(root, array)` takes the binary tree with `root`
    and computes its prefix code (Lukasiewicz`s word) in a bit `array`.

    @param[in] root the root
    @param[out] array bit array where the code will be stored
    \throw bad_alloc if there is no enough memory
    @see bits_to_tree() BitArray save_tree_keys_in_prefix()
    load_tree_keys_in_prefix()

    @ingroup Trees
*/
template <BinNodeLike Node>
inline void tree_to_bits(Node *root, BitArray &array)
{
  // Each task is a subtree to write, which may be empty: the code has a 0
  // per node, followed by its left subtree and its right one, and a 1 per
  // empty subtree. The left subtree is noted down last, so it is done first
  SmallVector<Node *, Bin_Tree_Depth_Bound> tasks;
  tasks.append(root);

  while (not tasks.is_empty())
    {
      Node *p = tasks.remove_last();
      if (p == Node::NullPtr)
        {
          array.push(1);
          continue;
        }

      array.push(0);
      tasks.append(RLINK(p));
      tasks.append(LLINK(p));
    }
}


/** Compute a bit code for the binary tree

    `tree_to_bits(root)` takes the binary tree with `root`
    and computes its prefix code (Lukasiewicz`s word) in a bit array

    @param[in] root the root
    @return  array bit array with the tree code
    \throw bad_alloc if there is no enough memory
    @see bits_to_tree() BitArray save_tree_keys_in_prefix()
    load_tree_keys_in_prefix()

    @ingroup Trees
*/
template <BinNodeLike Node>
inline BitArray tree_to_bits(Node *root)
{
  BitArray ret_val;
  tree_to_bits(root, ret_val);
  return ret_val;
}

/** Compute a string with the Lukasiewicz`s word of a tree

    @param[in] root of tree
    @return a string corresponding to the Lukasiewicz`s word of the
    tree
    \throw bad_alloc if there is no enough memory
*/
template <BinNodeLike Node>
inline std::string code(Node *root)
{
  const BitArray bits = tree_to_bits(root);
  const size_t n = bits.size();
  std::string str;
  str.reserve(n);
  for (size_t i = 0; i < n; ++i)
    str.push_back(bits(i) ? 'b' : 'a');

  return str;
}

/** Build a binary tree given its bits code.

    `bits_to_tree(array, idx)` takes a bit array and from the
    starting index `idx` builds the corresponding tree.

    @param[in] array bits array
    @param[in] idx starting index
    @return the root of equivalent binary tree
    @throws std::bad_alloc if there is not enough memory
    @throws std::domain_error if the code ends before the tree does
    @note If it throws, the nodes already built are freed.

    @see tree_to_bits() BitArray save_tree_keys_in_prefix() load_tree_keys_in_prefix()
    @ingroup Trees
*/
template <BinNodeLike Node>
inline Node *bits_to_tree(const BitArray &array, int idx = 0)
{
  // Each task is a link whose subtree is the next one in the code. A bit in
  // 0 is a node, followed by its left subtree and its right one, so its left
  // link is noted down last, to be the next one done. A bit in 1 is an empty
  // subtree, and its link stays empty.
  Node *root = Node::NullPtr;
  SmallVector<Node **, Bin_Tree_Depth_Bound> links;
  links.append(&root);

  try
    {
      while (not links.is_empty())
        {
          Node **link = links.remove_last();

          ah_domain_error_if(idx >= static_cast<int>(array.size()))
            << "bits_to_tree: bit array index out of bounds (malformed input)";

          if (array.read_bit(idx++) == 1)
            continue;

          Node *p = *link = new Node;
          LLINK(p) = RLINK(p) = Node::NullPtr;
          links.append(&RLINK(p));
          links.append(&LLINK(p));
        }
    }
  catch (...)
    {
      destroyRec(root); // every node built hangs from it
      throw;
    }

  return root;
}


/** Store in output stream the tree keys in preorder

    `save_tree_keys_in_prefix(root, output)` traverses
    the tree in preorder. For each node, it saves in the stream its
    key.

    Each visit call to functor `Get_Key` whose function is to
    extract and return a stringficated version of the key. Its
    signature must be as follows:

        std::string gk(Node * p)

    @param[in] root of tree
    @param[out] output stream
    @ingroup Trees
    @see load_tree_keys_in_prefix()
*/
template <BinNodeLike Node>
inline void save_tree_keys_in_prefix(Node *root, std::ostream &output)
{
  visit_in_preorder(root, [&output] (Node *p, size_t) { output << p->get_key() << " "; });
}


/** Load the keys stored in preorder from an input stream.

    `load_tree_keys_in_prefix(root, input)` traverses
    the tree `root` in preorder. For each visited node a key is loaded from the stream

    @param[in] root of tree
    @param[in] input stream where are the keys in preorder
    \throw runtime_error if the input stream fails
    @ingroup Trees
 */
template <BinNodeLike Node>
inline void load_tree_keys_in_prefix(Node *root, std::istream &input)
{
  visit_in_preorder(root, [&input] (Node *p, size_t)
    {
      input >> p->get_key();
      ah_runtime_error_if(not input) << "load_tree_keys_in_prefix: input stream error";
    });
}


/** Store a binary tree in a stream

    `save_tree(root, output)` saves the binary tree with `root` in
    the stream `output`. The tree could be restored through
    `load_tree()`.

    The operator `<<` must overload for the key of node.

    @param[in] root of tree
    @param[out] output stream
    \throw bad_alloc if there is no enough memory
    @see load_tree()
    @ingroup Trees
 */
template <BinNodeLike Node>
inline void save_tree(Node *root, std::ostream &output)
{
  BitArray prefix;
  tree_to_bits(root, prefix);
  prefix.save(output);
  save_tree_keys_in_prefix(root, output);
}

/** Load and build a binary tree from a stream

    `load_tree(input)` reads the stream `input` and load a binary
    tree previously saved with `save_tree()`.

    @param[in] input stream
    @return the root of loaded and built binary tree
    \throw bad_alloc if there is no enough memory
    @see save_tree()
    @ingroup Trees
 */
template <BinNodeLike Node>
inline Node *load_tree(std::istream &input)
{
  BitArray prefix;
  prefix.load(input);
  Node *root = bits_to_tree<Node>(prefix);
  try
    {
      load_tree_keys_in_prefix(root, input);
    }
  catch (...)
    {
      destroyRec(root);  // Cleanup partially loaded tree on exception
      throw;
    }
  return root;
}

template <BinNodeLike Node, class Get_Key>
inline void put_tree_keys_in_array(Node *root, std::ostream &out)
{
  visit_in_preorder(root, [&out] (Node *p, size_t)
    {
      const std::string str = Get_Key()(p);
      out << "\"";
      for (const char ch : str)
        {
          switch (ch)
            {
            case '\n':
              out << "\\n";
              break;
            case '\t':
              out << "\\t";
              break;
            case '\\':
              out << "\\\\";
              break;
            case '"':
              out << "\\\"";
              break;
            default:
              out << ch;
              break;
            }
        }
      out << "\", ";
    });
}


template <BinNodeLike Node, class Load_Key>
inline void load_tree_keys_from_array(Node *root, const char *keys[], int &idx)
{
  visit_in_preorder(root, [&] (Node *p, size_t)
    {
      if (Load_Key()(p, keys[idx]))
        ++idx;
    });
}


/** Generate C++ array declarations for a binary tree.

    `save_tree_in_array_of_chars(root, array_name, output)`
    generates two array declarations that would allow to restore the
    original binary tree. The generated declarations would have the
    following form:

        const unsigned char array_name_cdp[n] = { unsigned char list };

        const char * array_name_k[] = { key in prefix order };

    The first array is a bit array containing the tree code (its
    Lukasiewicz word). The second array contains a strinficted version
    of the key values that were generated through the functor `Get_Key`,
    whose structure must be as follows:

        std::string get_key(Node * p);

    The goodness of this function is to embed binary trees in C++ source
    code.

    @param[in] root of tree
    @param[in] array_name prefix name to be added to array variables.
    @param[out] output stream where the arrays should be written

    @see load_tree_from_array() BitArray
    @ingroup Trees
*/
template <BinNodeLike Node, class Get_Key>
inline void save_tree_in_array_of_chars(Node *root, const std::string &array_name,
                                        std::ostream &output)
{
  BitArray prefix;
  tree_to_bits(root, prefix);
  prefix.save_in_array_of_chars(array_name + "_cdp", output);
  output << "const char * " << array_name << "_k[] = { " << '\n';
  put_tree_keys_in_array<Node, Get_Key>(root, output);
  output << "nullptr };" << '\n';
}

/** Build a binary tree from two arrays

    `load_tree_from_array(bits, num_bits, keys)` takes a bit array
    `bits` of `num_bits`, whose values of `unsigned char` type contain
    the tree code. The code is therefore read and the tree is
    built. Afterward, the array `keys` is read and the values set to the
    nodes keys in preorder.

    The functor `Load_Key` is used in order to set the node key from a
    array entry. Its structure must be as follows:

        bool load_key(Node * p, const char * str)

    The functor must take the string `str`, perform any needed
    transformation and set the key of node `p`. If `load_key()` returns
    `true` then it is assumed that the key was already set and the process
    advances to the next key. Otherwise, `str` continues to be the
    current key and the process advances to the next node.
    for the next node in the prefix path.

    @param[in] bits array where the tree code is stored
    @param[in] num_bits number of bits to be read
    @param[in] keys array where the keys in preorder are stored
    @return the tree root
    \throw bad_alloc if there is no enough memory

    @see save_tree_in_array_of_chars() BitArray
    @ingroup Trees
*/
template <BinNodeLike Node, class Load_Key>
inline Node *load_tree_from_array(const unsigned char bits[], const size_t &num_bits,
                                  const char *keys[])
{
  BitArray prefix;
  prefix.load_from_array_of_chars(bits, num_bits);
  Node *root = bits_to_tree<Node>(prefix);
  int i = 0;
  load_tree_keys_from_array<Node, Load_Key>(root, keys, i);
  return root;
}

template <BinNodeLike Node, class Compare>
inline bool check_bst_range(Node *p, const typename Node::key_type *min_key,
                                   const typename Node::key_type *max_key, const Compare &cmp)
{
  // Each task is a subtree and the keys between which its own must be; a
  // null pointer is a side without a limit. The key of a node is the upper
  // limit of its left subtree and the lower one of its right subtree.
  using Key = typename Node::key_type;
  struct Range
  {
    Node *subtree;
    const Key *min_key;
    const Key *max_key;
  };

  SmallVector<Range, Bin_Tree_Depth_Bound> tasks;
  tasks.append({p, min_key, max_key});

  while (not tasks.is_empty())
    {
      auto [q, min, max] = tasks.remove_last();

      // go down by the left, and leave the right subtrees for later
      while (q != Node::NullPtr)
        {
          const Key &key = KEY(q);
          if (min != nullptr and not less_or_equal_than(*min, key, cmp))
            return false;
          if (max != nullptr and not less_or_equal_than(key, *max, cmp))
            return false;

          if (RLINK(q) != Node::NullPtr)
            tasks.append({RLINK(q), &key, max});

          q = LLINK(q);
          max = &key;
        }
    }

  return true;
}


/** Return `true` if `p` is a binary search tree

    @param[in] p root of the tree
    @param[in] cmp comparison criteria
    @return `true` if `p` is a binary search tree according to
    `Compare` criteria.

    @ingroup Trees
 */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline bool check_bst(Node *p, const Compare &cmp = Compare())
{
  assert_valid_tree_root(p);
  return check_bst_range<Node, Compare>(p, nullptr, nullptr, cmp);
}

/** Build a binary search tree from its preorder traversal

    @param[in] preorder dynamic array where the preorder traversal
    is found
    @param[in] l lower index
    @param[in] r upper index
    @param cmp comparison criteria
    @return root of the resulting tree
    @throws std::bad_alloc if there is not enough memory, and anything that
    `cmp` throws; the nodes already built are freed
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *preorder_to_bst(DynArray<typename Node::key_type> &preorder, int l, int r,
                             const Compare &cmp = Compare())
{
  // Each task is a subtree to build: the range of its keys in the preorder
  // and the link where it hangs
  struct Subtree
  {
    int first;
    int last;
    Node **link;
  };

  Node *root = Node::NullPtr;
  SmallVector<Subtree, Bin_Tree_Depth_Bound> tasks;
  tasks.append({l, r, &root});

  try
    {
      while (not tasks.is_empty())
        {
          const auto [first, last, link] = tasks.remove_last();
          if (first > last) // an empty subtree
            continue;

          Node *p = *link = new Node(preorder[first]);
          if (first == last)
            continue;

          // after the root come the keys lesser than it, which are those of
          // its left subtree, and then those of the right one
          int first_greater = first + 1;
          while (first_greater <= last and cmp(preorder[first_greater], preorder[first]))
            ++first_greater;

          tasks.append({first_greater, last, &RLINK(p)});
          tasks.append({first + 1, first_greater - 1, &LLINK(p)});
        }
    }
  catch (...)
    {
      destroyRec(root); // every node built hangs from it
      throw;
    }

  return root;
}


/// Constants for three-way comparison results
enum ThreeWayCmp : int
{
  CmpLess = -1,   ///< First argument is less than second
  CmpEqual = 0,   ///< Arguments are equal
  CmpGreater = 1  ///< First argument is greater than second
};

/** @brief Three-way comparison using a binary comparator.

    Returns CmpLess if a < b, CmpEqual if a == b, CmpGreater if a > b.
    This reduces two comparisons to one when the result is cached.

    @param[in] a first value to compare
    @param[in] b second value to compare
    @param[in] cmp binary less-than comparator
    @return CmpLess, CmpEqual, or CmpGreater indicating the ordering
    @throws anything that `cmp` throws.
    @note It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.
    @ingroup Trees
 */
template <typename T, class Compare = Aleph::less<T>>
inline ThreeWayCmp three_way_compare(const T &a, const T &b, const Compare &cmp = Compare())
  noexcept(nothrow_compare_v<Compare, T>)
{
  if (cmp(a, b))
    return CmpLess;
  if (cmp(b, a))
    return CmpGreater;
  return CmpEqual;
}

/** @brief Search a key in a binary search tree using optimistic search.

    Uses single comparison per level with deferred duplicate detection,
    reducing comparisons from ~1.5h to h+1 for tree height h.

    @param[in] root of tree
    @param[in] key to search
    @param[in] cmp key comparison criteria
    @return a valid pointer to the node containing the searched key
    if this was found; `Node::NullPtr` otherwise
    @throws anything that `cmp` throws; the search does not modify the
    tree, so it is left as it was.
    @note It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
[[nodiscard]] inline Node *searchInBinTree(Node *root, const typename Node::key_type &key,
                                           const Compare &cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  assert_valid_tree_root(root);
  Node *candidate = nullptr;  // Tracks potential match when going right

  while (root != Node::NullPtr)
    {
      __builtin_prefetch(LLINK(root));
      __builtin_prefetch(RLINK(root));

      if (cmp(key, KEY(root)))  // key < root: go left
        root = LLINK(root);
      else  // key >= root: go right, mark as candidate
        {
          candidate = root;
          root = RLINK(root);
        }
    }

  // Optimistic check: if candidate exists and key == candidate, return it
  if (candidate != nullptr and not static_cast<bool>(cmp(KEY(candidate), key))) [[unlikely]]
    return candidate;

  return Node::NullPtr;
}

/** Return the minimum key contained in a binary search tree

    @param[in] root of tree
    @return pointer to node containing minimum key
    @note It is not verified if tree is empty
    @ingroup Trees
    @see find_max()
 */
template <BinNodeLike Node>
[[nodiscard]] inline Node *find_min(Node *root) noexcept
{
  assert_valid_tree_root(root);
  assert(root != Node::NullPtr && "find_min called on empty tree");
  while (LLINK(root) != Node::NullPtr)
    root = LLINK(root);

  return root;
}

/** Return the maximum key contained in a binary search tree

    @param[in] root of tree
    @return pointer to node containing maximum key
    @note It is not verified if tree is empty
    @ingroup Trees
    @see find_max()
 */
template <BinNodeLike Node>
[[nodiscard]] inline Node *find_max(Node *root) noexcept
{
  assert_valid_tree_root(root);
  assert(root != Node::NullPtr && "find_max called on empty tree");
  while (RLINK(root) != Node::NullPtr)
    root = RLINK(root);

  return root;
}

/** Find the inorder successor of `p`

    @param[in] p a node pointer
    @param[out] pp p's parent
    @return successor of `p`
    @see find_predecessor()
    @ingroup Trees
 */
template <BinNodeLike Node>
inline Node *find_successor(Node *p, Node *&pp) noexcept
{
  assert(p != Node::NullPtr);
  assert(RLINK(p) != Node::NullPtr);

  pp = p;
  p = RLINK(p);
  while (LLINK(p) != Node::NullPtr)
    {
      pp = p;
      p = LLINK(p);
    }

  return p;
}

/** Find the inorder predecessor of `p`

    @param[in] p a node pointer
    @param[out] pp p's parent
    @return predecessor of `p`
    @see find_successor()
    @ingroup Trees
*/
template <BinNodeLike Node>
inline Node *find_predecessor(Node *p, Node *&pp) noexcept
{
  assert(p != Node::NullPtr);
  assert(LLINK(p) != Node::NullPtr);

  pp = p;
  p = LLINK(p);

  while (RLINK(p) != Node::NullPtr)
    {
      pp = p;
      p = RLINK(p);
    }

  return p;
}

/** @brief Search a key and find its node and parent.

    @param[in] root of tree
    @param[in] key to search
    @param[out] parent pointer to parent node if key was
    found. Otherwise, value is undetermined
    @param[in] cmp comparison criteria
    @return a valid pointer to a node containing `key` if this is
    found; otherwise, it returns a pointer to the last visited node
    @throws anything that `cmp` throws; the search does not modify the
    tree, so it is left as it was.
    @note It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.
    @see searchInBinTree()
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *search_parent(Node *root, const typename Node::key_type &key, Node *&parent,
                           const Compare &cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  assert_valid_tree_root(root);
  assert((LLINK(parent) == root) or (RLINK(parent) == root));
  assert(root != Node::NullPtr);

  while (true)
    {
      const auto c = three_way_compare(key, KEY(root), cmp);
      if (c == CmpLess) [[likely]]
        {
          if (LLINK(root) == Node::NullPtr)
            return root;

          parent = root;
          root = LLINK(root);
        }
      else if (c == CmpGreater) [[likely]]
        {
          if (RLINK(root) == Node::NullPtr)
            return root;

          parent = root;
          root = RLINK(root);
        }
      else [[unlikely]]
        return root;
    }
}

/** @brief Rank search of a key in a binary search tree.

    In a binary search tree the rank search of a key consists in
    determining the node that would be parent of key.

    `search_rank_parent(root, key, cmp)` searches a node containing
    key. If `key` is found, then its node is returned. Otherwise,
    the last visited node, that would be the parent of `key` if this
    was inserted in the tree, is returned.

    @param[in] root of general tree
    @param[in] key to search
    @param[in] cmp comparison criteria
    @return pointer to a node containing `key` if this node exists
    or the last visited node otherwise
    @throws anything that `cmp` throws; the search does not modify the
    tree, so it is left as it was.
    @note It is not verified if the tree is empty
    @note It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *search_rank_parent(Node *root, const typename Node::key_type &key,
                                const Compare &cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  assert_valid_tree_root(root);
  assert(root != Node::NullPtr);

  while (true)
    if (const auto &root_key = KEY(root); cmp(key, root_key))
      {
        if (LLINK(root) == Node::NullPtr)
          return root;

        root = LLINK(root);
      }
    else if (cmp(root_key, key))
      {
        if (RLINK(root) == Node::NullPtr)
          return root;

        root = RLINK(root);
      }
    else
      return root;
}

/** @brief The nodes that a search met on its way down, from the root.

    @ingroup Trees
 */
template <class Node>
using Node_Path = SmallVector<Node *, Bin_Tree_Depth_Bound>;

/** @brief The place where the search of a key stopped.

    @ingroup Trees
 */
template <class Node>
struct Key_Place
{
  Node *&link;  ///< the link where it stopped
  bool has_key; ///< whether the node of that link has the key
};

/** Search a key until a node stops the search.

    It is the search of link_of_key(), which asks at each node, before it
    compares, whether to stop there.

    @param[in] root of tree
    @param[in] key to search
    @param[in] cmp comparison criteria
    @param[in] stop called as `stop(p)` with each node; if it gives `true`,
    the search stops at the link of `p`
    @param[in] visit called as `visit(p)` with each node that the search
    leaves above the link, once it knows by which side it goes on
    @return the link where the search stopped, and whether it was because
    its node has the key
    @throws anything that `cmp`, `stop` or `visit` throw; it is `noexcept`
    only if none can throw, so that what they throw reaches the caller.
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare, class Stop, class Visit>
[[nodiscard]] inline Key_Place<Node>
search_key_until(Node *&root, const typename Node::key_type &key, Compare &cmp, Stop &&stop,
                 Visit &&visit)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type> and
           noexcept(stop(root)) and noexcept(visit(root)))
{
  Node **link = &root;
  while (*link != Node::NullPtr and not stop(*link))
    {
      Node *p = *link;
      if (cmp(key, KEY(p)))
        link = &LLINK(p);
      else if (cmp(KEY(p), key))
        link = &RLINK(p);
      else
        return {*link, true};

      visit(p);
    }

  return {*link, false};
}

/** Find the link of a search tree where a key hangs, or would hang.

    A link is a place where a subtree hangs: the root of the tree, or the
    left or right link of a node. The search starts at the root and goes
    down, by the left if the key is lesser than that of the node and by the
    right if it is greater. It stops at the link of the node with the key;
    or, if the key is not in the tree, at the empty link where a node with
    it would hang.

    So the caller only has to look at that link: to insert, put the node in
    it if it is empty; to remove, put in it what stays of the subtree.

    @param[in] root of tree
    @param[in] key to search
    @param[in] cmp comparison criteria
    @param[in] visit called as `visit(p)` with each node that the search
    leaves above the link, once it knows by which side it goes on
    @return a reference to the link, which is empty (`Node::NullPtr`) if
    `key` is not in the tree
    @throws anything that `cmp` or `visit` throw; it is `noexcept` only if
    neither can throw, so that what they throw reaches the caller.
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare, class Visit>
[[nodiscard]] inline Node *&link_of_key(Node *&root, const typename Node::key_type &key,
                                        Compare &cmp, Visit &&visit)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type> and
           noexcept(visit(root)))
{
  const auto never = [] (Node *) noexcept { return false; };
  return search_key_until(root, key, cmp, never, visit).link;
}


/// @brief See `link_of_key()`; nothing is done with the nodes on the way.
template <BinNodeLike Node, class Compare>
[[nodiscard]] inline Node *&link_of_key(Node *&root, const typename Node::key_type &key,
                                        Compare &cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  return link_of_key(root, key, cmp, [] (Node *) noexcept {});
}


/** Go down to where a key that may be repeated hangs, until a node stops.

    As search_key_until(), but it does not stop at a node with the key: it
    goes on by its right.

    @param[in] root of tree
    @param[in] key to hang
    @param[in] cmp comparison criteria
    @param[in] stop called as `stop(p)` with each node; if it gives `true`,
    the search stops at the link of `p`
    @param[in] visit called as `visit(p)` with each node that the search
    leaves above the link
    @return a reference to the link where the search stopped
    @throws anything that `cmp`, `stop` or `visit` throw; it is `noexcept`
    only if none can throw, so that what they throw reaches the caller.
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare, class Stop, class Visit>
[[nodiscard]] inline Node *&
search_dup_key_until(Node *&root, const typename Node::key_type &key, Compare &cmp, Stop &&stop,
                     Visit &&visit)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type> and
           noexcept(stop(root)) and noexcept(visit(root)))
{
  Node **link = &root;
  while (*link != Node::NullPtr and not stop(*link))
    {
      Node *p = *link;
      link = cmp(key, KEY(p)) ? &LLINK(p) : &RLINK(p);
      visit(p);
    }

  return *link;
}

/** Find the empty link of a search tree where to hang a key that may be
    repeated.

    As link_of_key(), but it does not stop at a node with the key: it goes
    on by its right.

    @param[in] root of tree
    @param[in] key to hang
    @param[in] cmp comparison criteria
    @param[in] visit called as `visit(p)` with each node on the way
    @return a reference to the link, which is empty (`Node::NullPtr`)
    @throws anything that `cmp` or `visit` throw; it is `noexcept` only if
    neither can throw, so that what they throw reaches the caller.
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare, class Visit>
[[nodiscard]] inline Node *&link_for_dup_key(Node *&root, const typename Node::key_type &key,
                                             Compare &cmp, Visit &&visit)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type> and
           noexcept(visit(root)))
{
  const auto never = [] (Node *) noexcept { return false; };
  return search_dup_key_until(root, key, cmp, never, visit);
}


/// @brief See `link_for_dup_key()`; nothing is done with the nodes on the way.
template <BinNodeLike Node, class Compare>
[[nodiscard]] inline Node *&link_for_dup_key(Node *&root, const typename Node::key_type &key,
                                             Compare &cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  return link_for_dup_key(root, key, cmp, [] (Node *) noexcept {});
}


/** Insert a node `p` in a binary search tree

    `insert_in_bst(root, p)` inserts the node `p` in
    the binary search tree with `root`

    @param[in,out] r of tree.
    @param[in] p pointer to the node to be inserted.
    @param[in] cmp comparison criteria.
    @return `p` if this was inserted; that is if `p->get_key()` is
    not in the tree; otherwise, `Node::NullPtr` is returned
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *insert_in_bst(Node *&r, Node *p, const Compare &cmp = Compare()) noexcept
{
  assert_valid_tree_root(r);
  Node *&link = link_of_key(r, KEY(p), cmp);
  if (link != Node::NullPtr)
    return Node::NullPtr; // the key is already in the tree

  return link = p;
}


/** Insert a node `p` in a binary search tree

    `insert_dup_in_bst(root, p)` inserts the node `p` in
    the binary search tree with `root`. The key contained in `p` can be
    already present in the tree.

    @param[in,out] root of tree
    @param[in] p pointer to the node to be inserted
    @param[in] cmp comparison criteria
    @return the pointer `p`
    @ingroup Trees
*/
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *insert_dup_in_bst(Node *&root, Node *p, const Compare &cmp = Compare()) noexcept
{
  assert_valid_tree_root(root);
  return link_for_dup_key(root, KEY(p), cmp) = p;
}


/** Search or insert a node in a binary search tree.

    `search_or_insert_in_bst(root, p, cmp)` searches in `root` a node
    containing `p->get_key()`. If found, then this node is
    returned. Otherwise, `p` is inserted and returned.

    @param[in,out] r roor of tree
    @param[in] p node to search or insert
    @param[in] cmp comparison criteria
    @return `p` if its key was not in the tree; otherwise, a pointer
    containing the tree is returned.

    @ingroup Trees
*/
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *search_or_insert_in_bst(Node *&r, Node *p, const Compare &cmp = Compare()) noexcept
{
  assert_valid_tree_root(r);
  Node *&link = link_of_key(r, KEY(p), cmp);
  if (link == Node::NullPtr)
    link = p;

  return link; // p, or the node that already had its key
}


/** The changes that split a search tree in two by a key.

    The search of the key goes down the tree and tells the side of each
    node on the way. If the key is lesser than that of the node, the node
    and its right subtree have greater keys, and go to `tg`; if it is
    greater, the node and its left subtree go to `ts`.

    The nodes of each side hang one below the other, in the order in which
    the search met them. So each side has a loose link, where its next node
    hangs. At the beginning it is the root of its tree; after a node of
    `tg`, its left link, since what comes next is lesser; and after one of
    `ts`, its right link.

    For example, the search of 5 goes through 8, 3, 6 and 4:

    @verbatim
            8              ts:  3        tg:     8
          /   \                / \              / \
         3     9              1   4            6   9
        / \                                     \
       1   6                                     7
          / \
         4   7
    @endverbatim

    8 and 6 are greater than 5: 8 is the root of `tg`, and 6 hangs from its
    left. 3 and 4 are lesser: 3 is the root of `ts`, and 4 hangs from its
    right.

    Nothing is changed on the way down: the changes are noted down, and
    apply() makes them when the search has ended. So a search that finds the
    key, or whose comparison throws, leaves the tree as it was. And if a node
    already hangs from the loose link of its side, there is nothing to note
    down: only where the way crosses from one side to the other a link
    changes.

    @ingroup Trees
 */
template <class Node>
class Split_Plan
{
  struct Change
  {
    Node **link; // the link to change
    Node *node;  // the node that will hang from it
  };

  Node **const ts_root;
  Node **const tg_root;
  Node **loose_in_ts;
  Node **loose_in_tg;
  SmallVector<Change, Bin_Tree_Depth_Bound> changes;

public:
  /// @brief Plan a split that leaves its trees in `ts` and `tg`.
  Split_Plan(Node *&ts, Node *&tg) noexcept
    : ts_root(&ts), tg_root(&tg), loose_in_ts(&ts), loose_in_tg(&tg) {}

  /// @brief `p` and its left subtree go to `ts`. Return the next node of the search.
  Node *to_ts(Node *p)
  {
    // the root of a side may have no value yet, so it is not read
    if (loose_in_ts == ts_root or *loose_in_ts != p)
      changes.append({loose_in_ts, p});

    loose_in_ts = &RLINK(p);
    return RLINK(p);
  }

  /// @brief `p` and its right subtree go to `tg`. Return the next node of the search.
  Node *to_tg(Node *p)
  {
    if (loose_in_tg == tg_root or *loose_in_tg != p)
      changes.append({loose_in_tg, p});

    loose_in_tg = &LLINK(p);
    return LLINK(p);
  }

  /// @brief Make the changes, once the search has got to an empty link.
  void apply() noexcept
  {
    for (const auto &[link, node] : changes)
      *link = node;

    *loose_in_ts = *loose_in_tg = Node::NullPtr; // nothing else hangs there
  }
};

/** @brief The work of split_key_rec().

    It goes down the tree, comparing, and leaves the links to change in a
    Split_Plan, which changes them at the end. So a comparison that throws
    leaves the tree as it was.

    @param[in] root of the subtree to split
    @param[in] key for splitting
    @param[out] ts where the subtree with the keys lesser than `key` goes
    @param[out] tg where the subtree with the keys greater than `key` goes
    @param[in] cmp comparison criteria
    @return `true` if `key` is not in the subtree, which is then split
    @throws anything that `cmp` throws; it is `noexcept` only if `cmp`
    cannot throw, so that what a comparison throws reaches the caller.
    @note Only a plan of more than `Bin_Tree_Depth_Bound` changes takes
    memory from the heap. If there is none, `std::bad_alloc` leaves the tree
    as it was; if the function is `noexcept`, it terminates the program.
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare>
inline bool split_key_rec_helper(Node *root, const typename Node::key_type &key, Node *&ts,
                                        Node *&tg, Compare &cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  Split_Plan<Node> plan(ts, tg);
  Node *p = root;
  while (p != Node::NullPtr)
    if (cmp(key, KEY(p)))
      p = plan.to_tg(p);
    else if (cmp(KEY(p), key))
      p = plan.to_ts(p);
    else
      return false; // the key is in the tree, which has not been touched

  plan.apply();
  return true;
}



/** @brief Split according to a key.

    `split_key_rec(root, key, ts, tg, cmp)` splits the tree with `root`
    in two trees `t1` which contain the keys lesser than `key` and `t2`
    which contains the keys greater than `key`.

    The split only is performed if `key` is not in the tree.

    @param[in,out] root of tree
    @param[in] key for slitting
    @param[out] ts tree with keys lesser than `key`
    @param[out] tg tree with keys greater than `key`
    @param[in] cmp comparison criteria
    @return `true` if the tree wa split; that if `key` was not in the
    tree. Otherwise, the split is not performed and it return `false`
    @throws anything that `cmp` throws; every comparison comes before the
    first change, so `root`, `ts` and `tg` are left as they were.
    @note It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.

    @see split_key()
    @ingroup Trees
    */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline bool split_key_rec(Node *&root, const typename Node::key_type &key, Node *&ts, Node *&tg,
                          const Compare &cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  assert_valid_tree_root(root);
  const bool ret = split_key_rec_helper(root, key, ts, tg, cmp);
  if (ret)
    root = Node::NullPtr;
  return ret;
}

/** @brief The work of split_key_dup_rec().

    It goes down the tree, comparing, and leaves the links to change in a
    Split_Plan, which changes them at the end. So a comparison that throws
    leaves the tree as it was.

    @tparam Equal_Goes_To_Ts where the keys equal to `key` go: to `ts`, or else
    to `tg`
    @param[in] root of the subtree to split
    @param[in] key for splitting
    @param[out] ts where the subtree with the keys lesser than `key` goes
    @param[out] tg where the subtree with the keys greater than `key` goes
    @param[in] cmp comparison criteria
    @throws anything that `cmp` throws; it is `noexcept` only if `cmp`
    cannot throw, so that what a comparison throws reaches the caller.
    @note Only a plan of more than `Bin_Tree_Depth_Bound` changes takes
    memory from the heap. If there is none, `std::bad_alloc` leaves the tree
    as it was; if the function is `noexcept`, it terminates the program.
    @ingroup Trees
 */
template <bool Equal_Goes_To_Ts = false, BinNodeLike Node, class Compare>
inline void split_key_dup_rec_helper(Node *root, const typename Node::key_type &key,
                                     Node *&ts, Node *&tg, Compare &cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  Split_Plan<Node> plan(ts, tg);
  Node *p = root;
  while (p != Node::NullPtr)
    {
      bool goes_to_ts;
      if constexpr (Equal_Goes_To_Ts)
        goes_to_ts = not static_cast<bool>(cmp(key, KEY(p))); // KEY(p) <= key
      else
        goes_to_ts = cmp(KEY(p), key);

      p = goes_to_ts ? plan.to_ts(p) : plan.to_tg(p);
    }

  plan.apply();
}


/** @brief Split a tree according to a key value

    `split_key_dup_rec(root, key, ts, tg, cmp)` splits according to `key
    the tree with `root` and build two trees. `t1`contains the keys
    lesser than `key` and `t2` the keys greater or equal than `key`.

    @param[in,out] root of tre to be split
    @param[in] key for splitting
    @param[out] ts tree with the keys lesser than `key`
    @param[out] tg tree with the keys greater or equal than `key`
    @param[in] cmp comparison criteria
    @throws anything that `cmp` throws; every comparison comes before the
    first change, so `root`, `ts` and `tg` are left as they were.
    @note It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.
    @see split_key()
    @ingroup Trees
    */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline void split_key_dup_rec(Node *&root, const typename Node::key_type &key, Node *&ts, Node *&tg,
                              const Compare &cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  assert_valid_tree_root(root);
  split_key_dup_rec_helper(root, key, ts, tg, cmp);
  root = Node::NullPtr;
}

/** Join two trees whose keys do not overlap, choosing each root.

    Every key of `s` goes before every one of `g`. The root of the union is
    that of one of the two: if it is that of `s`, its left subtree stays, and
    on its right goes the union of what it had there with `g`; if it is that
    of `g`, on its left goes the union of `s` with what it had there. So each
    choice hangs one node and leaves a smaller union, in the link where the
    next node hangs. When one of the trees ends, what is left of the other
    hangs there.

    What tells a kind of tree from another is who is chosen: that of less
    priority in a treap, one at random in a randomized tree.

    @param[in] s root of the tree with the lesser keys
    @param[in] g root of the tree with the greater keys
    @param[in] s_wins called as `s_wins(s, g)` with the two roots, which are
    not empty; it tells whether that of `s` is chosen
    @param[in] absorb called as `absorb(winner, loser)` before the winner
    hangs: the whole subtree `loser` will be below it, which a tree with
    counters adds to its count
    @return the root of the union
    @throws anything that `s_wins` or `absorb` throw, and then nodes are lost
    @ingroup Trees
 */
template <BinNodeLike Node, class S_Wins, class Absorb>
[[nodiscard]] inline Node *join_choosing(Node *s, Node *g, S_Wins &&s_wins, Absorb &&absorb)
{
  Node *root = Node::NullPtr;
  Node **link = &root;
  while (s != Node::NullPtr and g != Node::NullPtr)
    if (s_wins(s, g))
      {
        absorb(s, g);
        *link = s;
        link = &RLINK(s);
        s = *link; // what was on its right is still to be joined
      }
    else
      {
        absorb(g, s);
        *link = g;
        link = &LLINK(g);
        g = *link; // what was on its left is still to be joined
      }

  *link = s != Node::NullPtr ? s : g; // what is left of the other tree

  return root;
}

/** Exclusive join of two binary trees

    `join_exclusive(ts, tg)` joins `ts` and `ts`. The exclusive sense
    means that all the keys of `ts` are lesser that all the keys of `tg`

    @param[in] ts tree with keys lesser than `tg`
    @param[in] tg tree with keys greater than `ts`
    @return the root of resulting joined tree
    @warning No validation about the exclusive ranges is done

    @ingroup Trees
    @see remove_from_bst()
     */
template <BinNodeLike Node>
inline Node *join_exclusive(Node *&ts, Node *&tg) noexcept
{
  if (ts == Node::NullPtr)
    return tg;

  if (tg == Node::NullPtr)
    return ts;

  // the roots are taken by turns, first that of ts
  bool turn_of_ts = false;
  Node *root = join_choosing(ts, tg, [&turn_of_ts] (Node *, Node *) noexcept
                             { return turn_of_ts = not turn_of_ts; },
                             [] (Node *, Node *) noexcept {});

  ts = tg = Node::NullPtr; // empty the trees

  return root;
}



/** Take out of a tree the node of a link.

    What stays of its subtree, its two subtrees joined, hangs in its place.

    @param[in,out] link where the node hangs, which is not empty
    @param[in] join called as `join(l, r)` with the subtrees of the node,
    where every key of `l` goes before those of `r`; it gives their union
    @return the node, already without links to the tree
    @ingroup Trees
 */
template <BinNodeLike Node, class Join>
inline Node *take_out(Node *&link, Join &&join)
{
  Node *removed = link;
  link = join(LLINK(removed), RLINK(removed));

  removed->reset();

  return removed;
}

/** Remove a key from a binary search tree

    @param[in,out] root of tree
    @param[in] key to remove
    @param[in] cmp comparison criteria
    @return a valid pointer to the removed node if `key` was found
    in the tree, `Node::NullPtr` otherwise

    @see join_exclusive()
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *remove_from_bst(Node *&root, const typename Node::key_type &key,
                             const Compare &cmp = Compare()) noexcept
{
  assert_valid_tree_root(root);
  Node *&link = link_of_key(root, key, cmp);
  if (link == Node::NullPtr)
    return Node::NullPtr; // the key is not in the tree

  return take_out(link, join_exclusive<Node>);
}


/** Insert the node `p` as root of a binary search tree

    `insert_root(root, p, cmp)` inserts in the tree `root` the node
    `p`. After insertion, `p` becomes the new root of tree.

    @param[in,out] root of binary search tree
    @param[in] p pointer to node to insert
    @param[in] cmp comparison criteria
    @return a pointer to `p` if this was inserted; that is, if
    `p->get_key()` was not present in the tree. Otherwise, no insertion
    is done and `Node::NullPtr` is returned
    @see insert_root_rec()
    @ingroup Trees
*/
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *insert_root(Node *&root, Node *p, const Compare &cmp = Compare()) noexcept
{
  assert_valid_tree_root(root);
  Node *l = Node::NullPtr, *r = Node::NullPtr;

  if (not split_key_rec(root, KEY(p), l, r, cmp))
    return Node::NullPtr;

  LLINK(p) = l;
  RLINK(p) = r;
  root = p;

  return root;
}

/** Insert node `p` as root of a binary search tree. The key of `p`
    can be duplicated.

    @param[in,out] root of tree
    @param[in] p node to insert as root
    @param[in] cmp comparison criteria
    @return the pointer `p` which has became the root of tree
    @see insert_root_rec()
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *insert_dup_root(Node *&root, Node *p, const Compare &cmp = Compare()) noexcept
{
  assert_valid_tree_root(root);
  split_key_dup_rec(root, KEY(p), LLINK(p), RLINK(p), cmp);
  return root = p;
}

/** Search or insert a node that may go above others.

    There are trees where a new node does not hang as a leaf, but stops
    before, above the first node that it beats: one of more priority in a
    treap, or one chosen at random. There it is the root of the subtree,
    which is split between its two sides.

    @param[in,out] root of tree
    @param[in] p node to insert, without links
    @param[in] cmp comparison criteria
    @param[in] goes_above called as `goes_above(q)` with each node on the
    way down, from the root; `true` if `p` goes above `q`
    @return `p` if it was inserted; otherwise, the node of the tree that has
    its key
    @throws anything that `cmp` throws; every comparison comes before the
    first change, so the tree is left as it was. It is `noexcept` only if
    `cmp` cannot throw.
    @see search_or_insert_above_xt() for a tree with counters
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare, class Goes_Above>
inline Node *search_or_insert_above(Node *&root, Node *p, Compare &cmp, Goes_Above &&goes_above)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  const auto place = search_key_until(root, KEY(p), cmp, goes_above, [] (Node *) noexcept {});
  if (place.has_key)
    return place.link;

  Node *l = Node::NullPtr, *r = Node::NullPtr;
  if (not split_key_rec(place.link, KEY(p), l, r, cmp)) // the key is below
    return link_of_key(place.link, KEY(p), cmp);

  LLINK(p) = l;
  RLINK(p) = r;
  return place.link = p;
}

/** Insert a node that may go above others, and whose key may be repeated.

    As search_or_insert_above(), but it always inserts. The node goes after
    those that have its same key.

    @param[in,out] root of tree
    @param[in] p node to insert, without links
    @param[in] cmp comparison criteria
    @param[in] goes_above called as `goes_above(q)` with each node on the
    way down, from the root; `true` if `p` goes above `q`
    @return `p`
    @throws anything that `cmp` throws; every comparison comes before the
    first change, so the tree is left as it was. It is `noexcept` only if
    `cmp` cannot throw.
    @see insert_dup_above_xt() for a tree with counters
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare, class Goes_Above>
inline Node *insert_dup_above(Node *&root, Node *p, Compare &cmp, Goes_Above &&goes_above)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  const auto &key = KEY(p);
  Node *&link = search_dup_key_until(root, key, cmp, goes_above, [] (Node *) noexcept {});

  Split_Plan<Node> plan(LLINK(p), RLINK(p));
  Node *q = link;
  while (q != Node::NullPtr)
    if (cmp(key, KEY(q)))
      q = plan.to_tg(q);
    else
      q = plan.to_ts(q); // also if the keys are equal

  plan.apply();
  return link = p;
}

/** Take a tree apart, node by node, in preorder.

    @param[in] root of the tree, which is lost
    @param[in] receive called as `receive(p)` with each node, already
    without links, which it may put in another tree
    @throws std::bad_alloc if more than `Bin_Tree_Depth_Bound` subtrees wait
    at once, which only a deep tree may need, and there is no memory for
    them; and anything that `receive` throws. Then nodes are lost.
    @ingroup Trees
 */
template <BinNodeLike Node, class Receive>
inline void take_apart(Node *root, Receive &&receive)
{
  SmallVector<Node *, Bin_Tree_Depth_Bound> tasks;
  tasks.append(root);

  while (not tasks.is_empty())
    {
      Node *p = tasks.remove_last();
      if (p == Node::NullPtr)
        continue;

      // its subtrees are noted down before it moves, since it leaves them
      tasks.append(RLINK(p));
      tasks.append(LLINK(p));
      p->reset();

      receive(p);
    }
}

/** Union of two binary search trees

    \warning This union is \f$O(n \lg m)\f$ where n and m are the sizes
    of `t1` and `t2`respectively. **Use `join()` which is much more faster**

    @param[in] t1 root of first tree
    @param[in] t2 root of second tree
    @param[out] dup root of tree where the duplicated keys will be put
    @param[in] cmp comparison criteria
    @return a pointer to the resulting root of tree
    @note Only a deep tree, with more than `Bin_Tree_Depth_Bound` subtrees
    waiting at once, takes memory from the heap; a failure of that
    allocation terminates the program, since the function is `noexcept`.
    @see join()
    @ingroup Trees
*/
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *join_preorder(Node *t1, Node *t2, Node *&dup, const Compare &cmp = Compare()) noexcept
{
  take_apart(t2, [&] (Node *p)
             {
               if (insert_in_bst(t1, p, cmp) == Node::NullPtr)
                 insert_in_bst(dup, p, cmp); // its key was already in t1
             });

  return t1;
}



/** Fast union of two binary search trees

    `join(t1, t2, dup, cmp)` joins the nodes of `t1` with the nodes
    of `t2`. If a key is in both trees, its node of `t2` goes to the
    binary search tree `dup`.

    @param[in] t1 root of first tree
    @param[in] t2 root of second tree
    @param[out] dup tree where the duplicated keys of t2 are put
    @param[in] cmp comparison criteria
    @return pointer to the root of resulting join
    @note Only a deep tree, with more than `Bin_Tree_Depth_Bound` subtrees
    waiting at once, takes memory from the heap; a failure of that
    allocation terminates the program, since the function is `noexcept`.
    @see join_preorder()
    @ingroup Trees
 */
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node *join(Node *t1, Node *t2, Node *&dup, const Compare &cmp = Compare()) noexcept
{
  // Each task is a subtree of t1 and the link of the result that has the
  // subtree with which it is joined. Its root becomes the root there, over
  // what that link had, split by its key; and its two subtrees are two new
  // tasks, each one with the side of the split that has its range of keys.
  struct Task
  {
    Node *source;
    Node **link;
  };

  Node *root = t2;
  SmallVector<Task, Bin_Tree_Depth_Bound> tasks;
  tasks.append({t1, &root});

  while (not tasks.is_empty())
    {
      const auto [p, link] = tasks.remove_last();
      if (p == Node::NullPtr)
        continue; // nothing to join: what the link had stays

      Node *&target = *link;
      if (target == Node::NullPtr)
        {
          target = p; // the whole subtree goes there as it is
          continue;
        }

      Node *l = LLINK(p);
      Node *r = RLINK(p);
      p->reset();

      if (insert_root(target, p, cmp) == Node::NullPtr)
        {
          // The key is also in the other tree. Its node there goes to dup,
          // and p takes its place: with that key in the root, l and r go
          // each to its side
          insert_in_bst(dup, remove_from_bst(target, KEY(p), cmp), cmp);
          insert_root(target, p, cmp);
        }

      tasks.append({r, &RLINK(target)});
      tasks.append({l, &LLINK(target)});
    }

  return root;
}


/** Rotate to the right the tree with root `p`

    @param[in] p root to rotate
    @ingroup Trees
*/
template <BinNodeLike Node>
inline Node *rotate_to_right(Node *p) noexcept
{
  assert(p != Node::NullPtr);

  Node *q = LLINK(p);
  LLINK(p) = RLINK(q);
  RLINK(q) = p;

  return q;
}

/** Rotate to the right the tree with root `p` and update its parent

    @param[in] p root to rotate
    @param[in] pp parent of p
    @return pointer to the new root after rotation
    @ingroup Trees
*/
template <BinNodeLike Node>
inline Node *rotate_to_right(Node *p, Node *pp) noexcept
{
  assert(p != Node::NullPtr);
  assert(pp != Node::NullPtr);
  assert(LLINK(pp) == p or RLINK(pp) == p);

  Node *q = LLINK(p);
  LLINK(p) = RLINK(q);
  RLINK(q) = p;

  if (LLINK(pp) == p)  // update the parent
    LLINK(pp) = q;
  else
    RLINK(pp) = q;

  return q;
}

/** Rotate to the left the tree with root `p`

    @param[in] p root to rotate
    @ingroup Trees
*/
template <BinNodeLike Node>
inline Node *rotate_to_left(Node *p) noexcept
{
  assert(p != Node::NullPtr);

  Node *q = RLINK(p);
  RLINK(p) = LLINK(q);
  LLINK(q) = p;

  return q;
}

/** Rotate to the left the tree with root `p` and update its parent

    @param[in] p root to rotate
    @param pp parent of `p`
    @ingroup Trees
*/
template <BinNodeLike Node>
inline Node *rotate_to_left(Node *p, Node *pp) noexcept
{
  assert(p != Node::NullPtr);
  assert(pp != Node::NullPtr);
  assert(LLINK(pp) == p or RLINK(pp) == p);

  Node *q = RLINK(p);
  RLINK(p) = LLINK(q);
  LLINK(q) = p;

  // update the parent
  if (LLINK(pp) == p)
    LLINK(pp) = q;
  else
    RLINK(pp) = q;

  return q;
}

/** Split a binary search tree according to a key.

    `split_key(root, key, l, r, cmp)` splits the tree `root`
    according to `key`. At the end, `l` contains all the keys lesser
    than `key` and `r ` all the keys greater or equal than `key`.

    @param[in,out] root of tree to split
    @param[in] key for splitting
    @param[out] l tree with keys lesser than `key`
    @param[out] r tree with keys greater or equal than `key`
    @param[in] cmp comparison criteria
    @see split_key_rec()
    @ingroup Trees
 */
template <BinNodeLike Node, class Key, class Compare = Aleph::less<typename Node::key_type>>
inline void split_key(Node *&root, const Key &key, Node *&l, Node *&r,
                      const Compare &cmp = Compare()) noexcept
{
  assert_valid_tree_root(root);
  assert(l == Node::NullPtr and r == Node::NullPtr);
  if (root == Node::NullPtr)
    {
      l = r = Node::NullPtr;
      return;
    }

  Node **current_parent = nullptr;
  Node **pending_child = nullptr;
  bool current_is_right = true;
  if (cmp(key, KEY(root)))
    {
      r = root;
      pending_child = &l;
    }
  else
    {
      l = root;
      pending_child = &r;
      current_is_right = false;
    }

  Node *current = root;
  while (current != Node::NullPtr)
    {
      if (cmp(key, KEY(current)))
        { /* current must be in right side */
          if (not current_is_right)
            {
              current_is_right = not current_is_right;
              *pending_child = *current_parent; /* change of side */
              pending_child = current_parent;
            }
          current_parent = &LLINK(current);
        }
      else
        { /* current must be in left side */
          if (current_is_right)
            {
              current_is_right = not current_is_right;
              *pending_child = *current_parent; /* change of side */
              pending_child = current_parent;
            }
          current_parent = &RLINK(current);
        }
      current = *current_parent;
    }
  *pending_child = Node::NullPtr;
  root = Node::NullPtr;
}

/** Swap a node with its successor inorder

    @param[in] p pointer to node to swap with successor
    @param[in,out] pp parent of `p`
    @param[in] q successor of `p`
    @param[in,out] pq parent of `q`
    @see swap_node_with_predecessor()
    @ingroup Trees
*/
template <BinNodeLike Node>
inline void swap_node_with_successor(Node *p,    // Node for swapping
                                     Node *&pp,  // parent of p
                                     Node *q,    // Successor inorder of p
                                     Node *&pq)  // parent of q
  noexcept
{
  assert(p != Node::NullPtr and q != Node::NullPtr and pp != Node::NullPtr and pq != Node::NullPtr);
  assert(LLINK(pp) == p or RLINK(pp) == p);
  assert(LLINK(pq) == q or RLINK(pq) == q);
  assert(LLINK(q) == Node::NullPtr);

  /* Set of pp to its new son q */
  if (LLINK(pp) == p)
    LLINK(pp) = q;
  else
    RLINK(pp) = q;

  LLINK(q) = LLINK(p);
  LLINK(p) = Node::NullPtr;

  /* Checks if successor is right child of p. In this case, p will
     become q's son. This situation happens when p's son does not have
     a left branch */
  if (RLINK(p) == q)
    {
      RLINK(p) = RLINK(q);
      RLINK(q) = p;
      pq = pp;
      pp = q;
      return;
    }

  /* In this case, successor is the leftmost node descending from
     right son of p */
  Node *qr = RLINK(q);
  RLINK(q) = RLINK(p);
  LLINK(pq) = p;
  RLINK(p) = qr;

  std::swap(pp, pq);
}

/** Swap a node with its predecessor inorder

    @param[in] p pointer to node to swap with predecessor
    @param[in,out] pp parent of `p`
    @param[in] q predecessor of `p`
    @param[in,out] pq parent of `q`
    @see swap_node_with_successor()
    @ingroup Trees
*/
template <BinNodeLike Node>
inline void swap_node_with_predecessor(Node *p,    // Node for swapping
                                       Node *&pp,  // p's parent
                                       Node *q,    // Predecessor inorder of p
                                       Node *&pq)  // q's parent
  noexcept
{
  assert((p != Node::NullPtr) and (q != Node::NullPtr) and (pp != Node::NullPtr) and
         (pq != Node::NullPtr));
  assert((RLINK(pp) == p) or (LLINK(pp) == p));
  assert((RLINK(pq) == q) or (LLINK(pq) == q));
  assert(RLINK(q) == Node::NullPtr);

  /* Set of pp to its new son q */
  if (RLINK(pp) == p)
    RLINK(pp) = q;
  else
    LLINK(pp) = q;

  RLINK(q) = RLINK(p);
  RLINK(p) = Node::NullPtr;

  /* Checks if predecessor is left child of p. In this case, p will
     become q's son. This situation happens when p's son does not have
     a right branch */
  if (LLINK(p) == q)
    {
      LLINK(p) = LLINK(q);
      LLINK(q) = p;
      pq = pp;
      pp = q;
      return;
    }

  /* In this case, predecessor is the rightmost node descending from
     right son of p */
  Node *ql = LLINK(q);
  LLINK(q) = LLINK(p);
  RLINK(pq) = p;
  LLINK(p) = ql;
  std::swap(pp, pq);
}

/** Insert a node as root in a binary search tree.

    The result is that of inserting `p` as a leaf and rotating it up to the
    root.

    @param[in] root of tree
    @param[in] p pointer to the node to insert
    @param[in] cmp comparison criteria
    @return pointer to `p` if `p->get_key()` is not in the
    tree. Otherwise the function returns `Node::NullPtr`
    @see insert_root()
    @ingroup Trees
*/
template <BinNodeLike Node, class Key = typename Node::key_type,
          class Compare = Aleph::less<typename Node::key_type>>
inline Node *insert_root_rec(Node *root, Node *p, const Compare &cmp = Compare()) noexcept
{
  assert_valid_tree_root(root);
  // To insert p as a leaf and to rotate it up to the root gives the same
  // tree as to split by its key and to put p over both parts
  return insert_root(root, p, cmp);
}


/** Search and eventually insert `p` as root in a binary search tree

    @param[in] root of tree
    @param[in] p pointer to the node to eventually insert
    @param[in] cmp comparison criteria
    @return if `p` is inserted, then it returns `p`; otherwise, it
    returns a pointer to the tree node containing to `p->get_key()`

    @ingroup Trees
*/
template <BinNodeLike Node, class Key = typename Node::key_type,
          class Compare = Aleph::less<typename Node::key_type>>
inline Node *search_or_insert_root_rec(Node *root, Node *p, const Compare &cmp = Compare()) noexcept
{
  assert_valid_tree_root(root);
  if (insert_root(root, p, cmp) != Node::NullPtr)
    return p;

  return searchInBinTree(root, KEY(p), cmp); // the node that has the key
}


/** Preorder iterator on the nodes of a binary tree.

  This class export a full iterator for the nodes of a binary tree
  where the visit order corresponds to a preorder sense.

  @ingroup Trees
*/
template <class Node>
class BinNodePrefixIterator
{
  Node *root = nullptr;
  Node *curr = Node::NullPtr;
  // Pending nodes. Up to Inline_Depth of them live inside the iterator, so
  // iterating a tree that is not deeper never allocates; a deeper tree moves
  // them to the heap. The balanced trees fit (AvlNode::MaxHeight is 40 and
  // RbNode::MaxHeight 128). The generic BinNode estimates a MaxHeight of
  // 2048 for unbalanced trees; keeping all of it inline cost 16 KiB per
  // iterator, so the inline part stops at 128.
  static constexpr size_t Inline_Depth = Node::MaxHeight < 128 ? Node::MaxHeight : 128;
  SmallVector<Node *, Inline_Depth> s;

public:
  /// Swap `this`with `it`
  void swap(BinNodePrefixIterator &it) noexcept
  {
    std::swap(root, it.root);
    std::swap(curr, it.curr);
    s.swap(it.s);
  }

  BinNodePrefixIterator() = default;

  /// Initialize an iterator on the first node in preorder for the tree
  /// with root `r`
  BinNodePrefixIterator(Node *r) noexcept : root(r), curr(root)
  {
    // empty
  }

  BinNodePrefixIterator(const BinNodePrefixIterator &it) : root(it.root), curr(it.curr), s(it.s)
  {
    // empty
  }

  BinNodePrefixIterator(BinNodePrefixIterator &&it) noexcept
  {
    swap(it);
  }

  /// Reset the iterator to the first node in preorder sense
  void reset_first() noexcept
  {
    curr = root;
    s.empty();
  }

private:
  // Helper function for finding last node
  static Node *last(Node *p) noexcept
  {
    if (RLINK(p) != Node::NullPtr)
      return last(RLINK(p));

    if (LLINK(p) != Node::NullPtr)
      return last(LLINK(p));

    return p;
  }

public:
  /// Reset the iterator to the last node in preorder
  void reset_last() noexcept
  {
    s.empty();
    if (root == Node::NullPtr)
      {
        curr = Node::NullPtr;
        return;
      }

    curr = last(root);
  }

  /// Put the iterator in end state
  void end() noexcept
  {
    curr = Node::NullPtr;
    s.empty();
  }

  BinNodePrefixIterator &operator = (const BinNodePrefixIterator &it)
  {
    if (this == &it)
      return *this;

    root = it.root;
    curr = it.curr;
    s = it.s;
    return *this;
  }

  BinNodePrefixIterator &operator = (BinNodePrefixIterator &&it) noexcept
  {
    swap(it);
    return *this;
  }

  /// Return `true` if iterator has current node
  [[nodiscard]] bool has_curr() const noexcept
  {
    return curr != Node::NullPtr;
  }

  /// Return the current link guaranteeing no exception. Be careful.
  Node *get_curr_ne() const noexcept
  {
    return curr;
  }

  /// Return a pointer to current node
  Node *get_curr() const
  {
    ah_overflow_error_if(not has_curr()) << "Iterator overflow";
    return get_curr_ne();
  }

  /** Move the iterator one position forward without checking it. Be careful.
      @throw bad_alloc if the tree is deeper than the inline capacity of the
      iterator (`Node::MaxHeight`, at most 128) and the pending nodes cannot
      be moved to the heap.
  */
  void next_ne()
  {
    auto l = LLINK(curr), r = RLINK(curr);
    if (l != Node::NullPtr)
      {
        curr = l;
        if (r != Node::NullPtr)
          s.append(r);
        return;
      }

    if (r != Node::NullPtr)
      {
        curr = r;
        return;
      }

    if (s.is_empty())
      curr = Node::NullPtr;
    else
      curr = s.remove_last();
  }

  /// Move the iterator one position forward
  void next()
  {
    ah_overflow_error_if(not has_curr()) << "Iterator overflow";
    next_ne();
  }
};

/** Traverse a tree in preorder via its iterator and performs a conditioned
    operation on each item.

     `prefix_traverse(root, operation)` instantiates the internal
     iterator of the class and traverses each item performing
     `operation(p)`, where `p` is a node pointer.

     `operation` must have the following signature:

         bool operation(Node * p)

     If `operation(p)` returns `true` then the iterator is advanced
     and the next item processed. Otherwise. the traversal stops.

     \param root
     \param[in] op to be performed on each item
     \return `true` if all the nodes were visited (`operation` on each
     one always returned `true`) or `false` if the traversal was
     stopped because there was a `false` result on an item.
     \throw anything that could throw `operation`

     @ingroup Trees
 */
template <BinNodeLike Node, class Op>
bool prefix_traverse(Node *root, Op op)
{
  for (BinNodePrefixIterator<Node> it(root); it.has_curr(); it.next_ne())
    if (not op(it.get_curr()))
      return false;
  return true;
}

/** Traverse in preorder all the container and performs an operation on each
    element.

    `prefix_for_each(operation)` traverses the container and on each element
    `item` is performed `operation(item)`.

    `operation` must have the following signature:

        void operation(Node * p)

    Overloading of this method allow that the signature can be
    lightly different; for example, remove the reference or the
    `const`.

    \param root
    \param op operation to be performed on each item
    \throw anything that can throw `operation`
 */
template <BinNodeLike Node, class Op>
void prefix_for_each(Node *root, Op op)
{
  for (BinNodePrefixIterator<Node> it(root); it.has_curr(); it.next_ne())
    op(it.get_curr());
}

/** Inorder iterator on the nodes of a binary tree.

    This class export a full iterator for the nodes of a binary tree
    where the visit order corresponds to a inorder sense.

    @ingroup Trees
*/
template <class Node>
class BinNodeInfixIterator
{
  mutable Node *root = Node::NullPtr;
  Node *curr = Node::NullPtr;
  mutable std::ptrdiff_t pos = 0;

  // Pending nodes. Up to Inline_Depth of them live inside the iterator, so
  // iterating a tree that is not deeper never allocates; a deeper tree moves
  // them to the heap. The balanced trees fit (AvlNode::MaxHeight is 40 and
  // RbNode::MaxHeight 128). The generic BinNode estimates a MaxHeight of
  // 2048 for unbalanced trees; keeping all of it inline cost 16 KiB per
  // iterator, so the inline part stops at 128.
  static constexpr size_t Inline_Depth = Node::MaxHeight < 128 ? Node::MaxHeight : 128;
  SmallVector<Node *, Inline_Depth> s;

  Node *advance_to_min(Node *r)
  {
    while (LLINK(r) != Node::NullPtr)
      {
        s.append(r);
        r = LLINK(r);
      }
    return r;
  }

  // Marks of a position that is known without its number, which takes to
  // count the tree: resolve_pos() counts it the first time it is asked for
  static constexpr int Pos_On_Last = -1; // left by reset_last()
  static constexpr int Pos_At_End = -2;  // left by end()

  void resolve_pos() const
  {
    if (pos >= 0)
      return;

    const size_t n = size(root);
    pos = static_cast<std::ptrdiff_t>(pos == Pos_On_Last ? n - 1 : n);
  }

  static Node *advance_to_max(Node *r) noexcept
  {
    while (RLINK(r) != Node::NullPtr)
      r = RLINK(r);

    return r;
  }

  void init()
  {
    if (root != Node::NullPtr)
      curr = advance_to_min(root);
    pos = 0;
  }

public:
  /// Return `true` if the iterator is on the first node
  bool is_in_first() const noexcept
  {
    return curr != Node::NullPtr and LLINK(curr) == Node::NullPtr and s.is_empty();
  }

  bool is_last() const noexcept
  {
    return curr != Node::NullPtr and RLINK(curr) == Node::NullPtr and s.is_empty();
  }

  void swap(BinNodeInfixIterator &it) noexcept
  {
    std::swap(root, it.root);
    std::swap(curr, it.curr);
    std::swap(pos, it.pos);
    s.swap(it.s);
  }

  BinNodeInfixIterator() = default;

  /** Initialize an iterator on the first node inorder.
      @throw bad_alloc if the tree is deeper than the inline capacity of the
      iterator (`Node::MaxHeight`, at most 128) and the pending nodes cannot
      be moved to the heap.
  */
  BinNodeInfixIterator(Node *r) : root(r)
  {
    init();
  }

  BinNodeInfixIterator(const BinNodeInfixIterator &it)
    : root(it.root), curr(it.curr), pos(it.pos), s(it.s)
  {
    // empty
  }

  BinNodeInfixIterator(BinNodeInfixIterator &&it) noexcept
  {
    swap(it);
  }

  /// Reset the iterator to the first node inorder; it may throw bad_alloc,
  /// as the constructor does.
  void reset_first()
  {
    s.empty();
    init();
  }

  /// Reset the iterator to the last node inorder
  void reset_last() noexcept
  {
    s.empty();
    if (root == Node::NullPtr)
      {
        curr = Node::NullPtr;
        pos = 0;
        return;
      }

    curr = advance_to_max(root);
    pos = Pos_On_Last;
  }

  /** Put the iterator at the end, past the last node, without current node.

      It takes constant time: the nodes are counted only if get_pos() is
      called there.
  */
  void end() noexcept
  {
    s.empty();
    curr = Node::NullPtr;
    pos = Pos_At_End;
  }

  BinNodeInfixIterator &operator = (const BinNodeInfixIterator &it)
  {
    if (this == &it)
      return *this;

    root = it.root;
    curr = it.curr;
    pos = it.pos;
    s = it.s;
    return *this;
  }

  BinNodeInfixIterator &operator = (BinNodeInfixIterator &&it) noexcept
  {
    swap(it);
    return *this;
  }

  /// Return `true` the iterator has current node
  bool has_curr() const noexcept
  {
    return curr != Node::NullPtr;
  }

  /// Return the current link guaranteeing no exception. Be careful.
  Node *get_curr_ne() const noexcept
  {
    return curr;
  }

  /// Return the current node. Throw `overflow_error` if there is no current
  Node *get_curr() const
  {
    ah_overflow_error_if(not has_curr()) << "Iterator overflow";
    return curr;
  }

  /** Return the inorder position of the iterator.

      At the end, after the last node, it is the number of nodes of the
      tree: 0 in an empty one, as in an iterator built by default.

      It takes constant time, but for the first call after reset_last() or
      end(), which counts the nodes of the tree. That call reads the tree,
      which must be the one that the iterator was built on, without changes.

      @return the position, from 0 to the number of nodes.
      @note As size(), which counts them, it terminates the program if that
      count needs memory from the heap, which only a deep tree may, and there
      is none.
  */
  size_t get_pos() const
  {
    resolve_pos();
    return pos;
  }

  /// Move forward without checking the position; it may throw bad_alloc,
  /// as the constructor does.
  void next_ne()
  {
    resolve_pos();
    ++pos;
    curr = RLINK(curr);
    if (curr != Node::NullPtr)
      {
        curr = advance_to_min(curr);
        return;
      }

    if (s.is_empty())
      curr = Node::NullPtr;
    else
      curr = s.remove_last();
  }

  /// Move the iterator one position forward. Throw `overflow_error` if
  /// there is no current
  void next()
  {
    ah_overflow_error_if(not has_curr()) << "Iterator overflow";
    next_ne();
  }
};

/** Traverse a tree in inorder via its iterator and performs a conditioned
    operation on each item.

     `infix_traverse(root, operation)` instantiates the internal
     iterator of the class and traverses each item performing
     `operation(p)`, where `p` is a node pointer.

     `operation` must have the following signature:

         bool operation(Node * p)

     If `operation(p)` returns `true` then the iterator is advanced
     and the next item processed. Otherwise. the traversal stops.

     \param root
     \param[in] op operation to be performed on each item
     \return `true` if all the nodes were visited (`operation` on each
     one always returned `true`) or `false` if the traversal was
     stopped because there was a `false` result on an item.
     \throw anything that could throw `operation`

     @ingroup Trees
 */
template <BinNodeLike Node, class Op>
bool infix_traverse(Node *root, Op op)
{
  for (BinNodeInfixIterator<Node> it(root); it.has_curr(); it.next_ne())
    if (not op(it.get_curr()))
      return false;
  return true;
}

/** @brief See `infix_traverse()`.

    @ingroup Trees
 */
template <BinNodeLike Node, class Op>
bool traverse(Node *root, Op op)
{
  return infix_traverse(root, op);
}

/** Traverse all the container and performs an operation on each
    element.

    `for_each(operation)` traverses the container and on each element
    `item` is performed `operation(item)`.

    `operation` must have the following signature:

        void operation(Node * p)

    Overloading of this method allow that the signature can be
    lightly different; for example, remove the reference or the
    `const`.

    \param root
    \param[in] op `operation` to be done on each element.
    \throw anything that can throw `operation`
 */
template <BinNodeLike Node, class Op>
void infix_for_each(Node *root, Op op)
{
  for (BinNodeInfixIterator<Node> it(root); it.has_curr(); it.next_ne())
    op(it.get_curr());
}
}  // namespace Aleph

#endif  // TPL_BINNODEUTILS_H
