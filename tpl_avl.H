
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

/** @file tpl_avl.H
 *  @brief AVL tree implementation (height-balanced BST).
 *
 *  Self-balancing binary search tree maintaining height difference ≤ 1
 *  between subtrees. Guarantees O(log n) for all operations.
 *
 *  ## Features
 *  - Strict balance (heights differ by at most 1)
 *  - Single and double rotations for rebalancing
 *  - Faster lookups than Red-Black trees
 *
 *  ## Complexity: O(log n) for insert, search, remove
 *
 *  @see tpl_rb_tree.H Red-Black tree alternative
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_AVL_H
#define TPL_AVL_H

#include <algorithm>
#include <ahFunction.H>
#include <tpl_arrayStack.H>
#include <avlNode.H>
#include <tpl_binNodeUtils.H>
#include <tpl_balancedTree.H>
#include <ah-concepts.H>

namespace Aleph {
/** @brief AVL balanced binary search tree.

    An AVL tree is a self-balancing binary search tree where the heights
    of the two child subtrees of any node differ by at most one.
    This guarantees O(log n) worst-case time complexity for search,
    insertion, and deletion operations.

    The maximum height of an AVL tree with n nodes is bounded by:
    \f$ 1.4404 \lg{(n + 2)} - 0.3277 \f$

    This implementation uses balance factors stored in each node to
    track the height difference between subtrees. Rotations are performed
    after insertions and deletions to maintain the AVL property.

    If the nodes have a counter (AvlNodeRk), the tree also keeps it: see
    Gen_Avl_Tree_Rk, which adds the operations by position.

    @tparam NodeType Template for the node type (typically AvlNode).
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor for ordering keys.

    @par Complexity:
    - Search: O(log n) worst case
    - Insert: O(log n) worst case
    - Delete: O(log n) worst case
    - Space: O(n)

    @par Example:
    @code
    Avl_Tree<int> tree;
    tree.insert(new Avl_Tree<int>::Node(42));
    tree.insert(new Avl_Tree<int>::Node(17));
    auto node = tree.search(42);
    if (node != nullptr)
      std::cout << "Found: " << node->get_key() << '\n';
    @endcode

    @note This is a low-level implementation that manages raw nodes.
          For automatic memory management, use DynSetAvlTree instead.

    @see Avl_Tree Convenient typedef with default node type.
    @see DynSetAvlTree High-level wrapper with automatic memory management.
    @ingroup Trees
 */
template <template <typename> class NodeType, typename Key, class Compare>
  requires StrictWeakOrder<Compare, Key>
class Gen_Avl_Tree
{
public:
  using Node = NodeType<Key>;    ///< The type of node
  using compare_type = Compare;  ///< The type of the comparison

protected:
  Node head_node;    ///< The header, whose right child is the root
  Node *head_ptr;    ///< A pointer to the header
  Node *&root;       ///< The root
  Compare cmp;       ///< The comparison

private:

  /* The path from the head node to the node an operation works on. Each
     operation builds it, consumes it and drops it: it lives in the frame
     of the operation, so the tree never allocates. Its base is head_ptr. */
  // The head node, then at most Node::MaxHeight nodes of the tree.
  using Path = Balanced_Path<Node>;

  /// `true` when `path` holds only the head node.
  static bool at_head(const Path &path) noexcept
  {
    return path.size() == 1;
  }

  // They only read the tree: a comparison that throws leaves it as it was
  Balanced_Path_End search_node(const Key &key, Path &path)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    path.push(head_ptr);
    return search_with_path<true>(root, key, cmp, path);
  }

  /// Hangs `p` where a search ended, and repairs the tree.
  Node *insert_at_end(const Balanced_Path_End end, Path &path, Node *p) noexcept
  {
    hang_at_end(end, path, p);
    restore_avl_after_insertion(p, path);
    return p;
  }

  static Node *restore_avl(Node *p, Node *pp) noexcept
  {
    assert(LLINK(pp) == p or RLINK(pp) == p);
    assert(DIFF(p) == -2 or DIFF(p) == 2);

    Node **link = LLINK(pp) == p ? &LLINK(pp) : &RLINK(pp);
    return *link = avl_rebalance(p);
  }

  void restore_avl_after_insertion(Node *p, Path &path) noexcept
  {
    Node *pp = path.pop();  // parent of the inserted node
    if (LLINK(pp) == p)          // adjust parent's balance factor
      --DIFF(pp);
    else
      ++DIFF(pp);

    if (DIFF(pp) == 0)  // in this case, the height of pp's ancestor does not increase
      return;

    if (at_head(path))
      return;  // pp is the root
    do         // search a node whose balance factor becomes 0
      {
        Node *gpp = path.pop();  // parent of pp
        // update balance factors
        if (LLINK(gpp) == pp)  // AH_ERROR if (Compare () (key, KEY(gpp)))
          --DIFF(gpp);
        else
          ++DIFF(gpp);

        if (DIFF(gpp) == 0)
          break;                                // no rebalancing is needed
        if (DIFF(gpp) == -2 or DIFF(gpp) == 2)  // AVL violation?
          {                                     // yes ==> rebalancing is required
            Node *ggpp = path.pop();
            restore_avl(gpp, ggpp);
            break;
          }

        pp = gpp;  // AH_ERROR; add
    } while (not at_head(path));
  }

  void restore_avl_after_deletion(bool left_deficit, Path &path) noexcept
  {
    Node *pp = path.top(1);    // parent of p
    Node *ppp = path.popn(3);  // remove from stack p, parent and grandparent
    while (true)
      {                    // update balance factors
        if (left_deficit)  // AH_ERROR Compare () (key, KEY(pp)))
          ++DIFF(pp);
        else
          --DIFF(pp);

        if (DIFF(pp) == -2 or DIFF(pp) == 2)  // still valid?
          pp = restore_avl(pp, ppp);          // no

        if (DIFF(pp) != 0 or pp == root)
          break;  // global tree height has not changed ==> stop

        left_deficit = LLINK(ppp) == pp;
        pp = ppp;  // advance to next ancestor
        ppp = path.pop();
      }
  }

public:
  using key_type = Key;  /// The key type

  /// Return a reference to the comparison criteria
  [[nodiscard]] constexpr Compare &key_comp() noexcept
  {
    return cmp;
  }

  /// @brief See `key_comp()`.
  [[nodiscard]] constexpr Compare &get_compare() noexcept
  {
    return key_comp();
  }

  /** @brief Builds an empty tree with a comparison criteria built by
      default.

      It is a constructor apart from the one that takes the comparison,
      and not a default argument of that one: GCC and Clang do not count
      a default argument in the `noexcept` of the implicit default
      constructor of a tree that inherits these, and what the
      construction of the comparison threw would end the program there.

      @throws what the default construction of the key of a header node
      or of the comparison, or the copy of the comparison, throws;
      nothing when they are `noexcept`.
  */
  Gen_Avl_Tree()
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_default_constructible_v<Compare> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : Gen_Avl_Tree(Compare())
  {
    // empty
  }

  /** @brief Builds an empty tree with the comparison criteria `_cmp`.

      @param[in] _cmp the comparison criteria, which the tree copies.
      @throws what the default construction of the key of a header node
      or the copy of `_cmp` throws; nothing when both are `noexcept`. The
      copy is from a `Compare` that is not const, which a comparison may
      have apart from the one from a const one.
  */
  Gen_Avl_Tree(Compare _cmp)
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : head_ptr(&head_node), root(RLINK(head_ptr)), cmp(_cmp)
  {
    // empty
  }

  /** @brief Not copyable: the tree does not own its nodes, and a copy
      would hold the same ones.

      The copy that the compiler wrote did worse: the copy used the header
      node of the tree that it copied, so that the two were one tree, and
      `std::move()` of a tree copied it too. Move the tree, which leaves
      the other one empty, or copy its nodes (`copyRec()`).
  */
  Gen_Avl_Tree(const Gen_Avl_Tree &) = delete;

  /// Not copyable, for the same reason as the copy constructor.
  Gen_Avl_Tree & operator = (const Gen_Avl_Tree &) = delete;

  /** @brief Takes the nodes and the comparison criteria of `tree`, which
      is left empty and can take nodes again.

      It builds no key, if it can: the key of the header node is built by
      default when that cannot throw; else it is that of the header node
      of `tree`, moved, when the move of a key cannot throw (see
      bin_node_detail::header_from()).

      @param[in,out] tree the tree to move from. It keeps its comparison
      criteria, which are copied: from a const one, or from one that is not
      const, if they have only that copy. Criteria that cannot be copied are
      moved, and `tree` keeps criteria that were moved from.
      @throws what the copy of the comparison criteria throws, or their move
      if they cannot be copied; and what the default construction of the key
      of the header node throws, with a key whose move may throw too. Then
      `tree` keeps its nodes. Nothing when they are `noexcept`.
  */
  Gen_Avl_Tree(Gen_Avl_Tree && tree)
    noexcept(bin_node_detail::nothrow_header_from_v<Node> and
             bin_node_detail::nothrow_compare_taken_v<Compare>)
    : head_node(bin_node_detail::header_from(tree.head_node)),
      head_ptr(&head_node), root(RLINK(head_ptr)),
      cmp(bin_node_detail::compare_to_take(tree.cmp))
  {
    root = tree.root;
    tree.root = Node::NullPtr;
  }

  /** Swap in constant time all the items of `this` with the items of
      `tree`.

      @param[in] tree the tree to swap with this
      @throws what the swap of the comparison criteria throws, which goes
      first: then the nodes stay where they were.
  */
  void swap(Gen_Avl_Tree &tree) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // The comparison first: if its swap throws, the nodes stay where
    // they were
    std::swap(cmp, tree.cmp);
    std::swap(root, tree.root);
  }

  virtual ~Gen_Avl_Tree() noexcept = default;

  /// Return a modifiable reference to tree's root
  [[nodiscard]] constexpr Node *&getRoot() noexcept
  {
    return root;
  }

  /// Return a modifiable reference to tree's root
  [[nodiscard]] constexpr Node *getRoot() const noexcept
  {
    return root;
  }

  /** @brief Search a node containing `key`.

      @param[in] key the key to search
      @return a pointer to the node containing `key` if it is found;
      otherwise `nullptr`
      @throws anything that the comparison throws; the search does not
      modify the tree, so it is left as it was.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  [[nodiscard]] Node *search(const Key &key) const
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    Node *p = root;
    while (p != Node::NullPtr)
      {
        __builtin_prefetch(LLINK(p));
        __builtin_prefetch(RLINK(p));
        if (cmp(key, KEY(p)))
          p = LLINK(p);
        else if (cmp(KEY(p), key))
          p = RLINK(p);
        else
          return p;
      }
    return nullptr;
  }

  /** Insert the node pointed by `p` in the tree.

      `insert(p)' inserts the node `p` into AVL tree. If `KEY(p)` is
      found in the tree, then no insertion is done and `nullptr` is
      returned. Otherwise, `p` is inserted and this same value is
      returned.

      @param[in] p the node to be inserted
      @return a the pointer `p` if `KEY(p)` is not found in the tree,
      `nullptr` otherwise.
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was, without `p`.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  [[nodiscard]] Node *insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return root = p;

    Path path;
    const Balanced_Path_End end = search_node(KEY(p), path);
    if (end == Balanced_Path_End::Found)
      return nullptr;

    return insert_at_end(end, path, p);
  }

  /** Search or insert a key.

      `search_or_insert(p)` searches in the tree a node containing
      `KEY(p)`. If this is found, then a pointer to the node in the
      tree is returned. Otherwise, `p` is inserted and its value
      returned,

      This method is very useful when it is required to search and
      eventually to insert,

      @param[in] p the node whose key must be searched and
      eventually inserted,
      @return if `p` is inserted, the value is returned;
      otherwise, a pointer to the node containing `KEY(p)` is returned.
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was, without `p`.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
   */
  [[nodiscard]] Node *search_or_insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return root = p;

    Path path;
    const Balanced_Path_End end = search_node(KEY(p), path);
    if (end == Balanced_Path_End::Found)
      return path.top();

    return insert_at_end(end, path, p);
  }

  /** @brief Insert the node `p` without testing for key duplicity.

      @param[in] p the node to be inserted
      @return the pointer `p`
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was, without `p`.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  [[nodiscard]] Node *insert_dup(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return root = p;

    Path path;
    path.push(head_ptr);
    const Balanced_Path_End end = search_dup_with_path<true>(root, KEY(p), cmp, path);

    return insert_at_end(end, path, p);
  }

  /** @brief Remove from an AVL tree the node containing key `key`.

      @param[in] key the key to remove
      @return the removed node if the key is found; `nullptr` otherwise
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  [[nodiscard]] Node *remove(const Key &key) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return nullptr;

    Path path;
    if (search_node(key, path) != Balanced_Path_End::Found)
      return nullptr;

    Node *p = path.top();
    const Balanced_Cut_Place<Node> place =
      cut_last(path, [] (Node *a, Node *b) { std::swap(DIFF(a), DIFF(b)); });
    p->reset();

    if (place.parent != head_ptr)  // the subtrees of the root are as they were
      restore_avl_after_deletion(place.is_left, path);

    return p;
  }

  /// Return true if the tree is a valid AVL tree: the balance of every
  /// node and the order of the keys. It throws what the comparator throws.
  [[nodiscard]] bool verify() const
  {
    return is_avl(root) and check_bst(root, cmp);
  }

  /** Iterator over the nodes.

      This class allows traversing the tree nodes in sorted order
      according to the comparison criterion specified at tree
      instantiation.

     @ingroup Trees
  */
  struct Iterator : public BinNodeInfixIterator<Node>
  {
    /// Default constructor creates an "end" iterator
    Iterator() noexcept = default;

    Iterator(Gen_Avl_Tree &t) : BinNodeInfixIterator<Node>(t.getRoot()) {}

    Iterator(const Gen_Avl_Tree &tree) : BinNodeInfixIterator<Node>(tree.getRoot()) {}
  };
};

/** @brief AVL binary search tree with nodes without a virtual destructor.

    An AVL binary search tree is a binary search tree whose height is
    bounded by \f$O(\lg n)\f$ and whose update operations are bounded
    in time by inspecting \f$O(\lg n)\f$ nodes.

    This class uses nodes without a virtual destructor.

    @tparam Key the key type stored in the tree nodes.
    @tparam Compare key comparison class; by default, this is the
    less-than relational operator for type Key.
    @see Avl_Tree_Vtl
    @ingroup Trees
 */
template <typename Key, class Compare = Aleph::less<Key>>
  requires StrictWeakOrder<Compare, Key>
struct Avl_Tree : public Gen_Avl_Tree<AvlNode, Key, Compare>
{
  using Base = Gen_Avl_Tree<AvlNode, Key, Compare>;
  using Base::Base;
};

/** @brief AVL binary search tree with nodes with a virtual destructor.

    An AVL binary search tree is a binary search tree whose height is
    bounded by \f$O(\lg n)\f$ and whose update operations are bounded
    in time by inspecting \f$O(\lg n)\f$ nodes.

    This class uses nodes with a virtual destructor.

    @tparam Key the key type stored in the tree nodes.
    @tparam Compare key comparison class; by default, this is the
    less-than relational operator for type Key.
    @see Avl_Tree
    @ingroup Trees
 */
template <typename Key, class Compare = Aleph::less<Key>>
  requires StrictWeakOrder<Compare, Key>
struct Avl_Tree_Vtl : public Gen_Avl_Tree<AvlNodeVtl, Key, Compare>
{
  using Base = Gen_Avl_Tree<AvlNodeVtl, Key, Compare>;
  using Base::Base;
};
}  // end namespace Aleph
#endif  // TPL_AVL_H
