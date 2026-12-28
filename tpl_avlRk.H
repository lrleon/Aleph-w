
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
{
public:
  using Node = NodeType<Key>;  /// The type of node

private:
  Node head_node;
  Node *head_ptr;
  Node *&root;
  Compare cmp;

  /* The path from the head node to the node an operation works on. Each
     operation builds it, consumes it and drops it: it lives in the frame
     of the operation, so the tree never allocates. Its base is head_ptr. */
  // The head node, then at most Node::MaxHeight nodes of the tree.
  using Path = InlineStack<Node *, Node::MaxHeight + 1>;

  /// `true` when `path` holds only the head node.
  static bool at_head(const Path &path) noexcept
  {
    return path.size() == 1;
  }

  // The searches only read the tree: a comparison that throws leaves it as
  // it was, and the operations that call them change it after them
  Node *search_and_stack_avl(const Key &key, signed char &cmp_result, Path &path)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(at_head(path) and path.base() == head_ptr);

    Node *p = root;
    Node *candidate = nullptr;  // Tracks potential duplicate when going right
    size_t candidate_pos = 0;   // Stack size when candidate was set

    do
      {
        __builtin_prefetch(LLINK(p));
        __builtin_prefetch(RLINK(p));
        path.push(p);
        if (cmp(key, KEY(p)))  // key < KEY(p)
          {
            cmp_result = CmpLess;
            p = LLINK(p);
          }
        else  // key >= KEY(p), could be equal
          {
            candidate = p;
            candidate_pos = path.size();
            cmp_result = CmpGreater;
            p = RLINK(p);
          }
    } while (p != Node::NullPtr);

    // Optimistic duplicate check: when going right, key >= KEY(candidate)
    // If also KEY(candidate) >= key (i.e., not less), then key == KEY(candidate)
    if (candidate != nullptr and not static_cast<bool>(cmp(KEY(candidate), key))) [[unlikely]]
      {
        cmp_result = CmpEqual;
        // Truncate stack: remove nodes pushed after candidate
        const size_t to_pop = path.size() > candidate_pos ? path.size() - candidate_pos : 0;
        if (to_pop > 0)
          path.popn(to_pop);
        return candidate;
      }

    return path.top();
  }

  Node *search_dup_and_stack_avl(const Key &key, signed char &cmp_result, Path &path)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(at_head(path) and path.base() == head_ptr);
    cmp_result = CmpEqual;

    Node *p = root;
    do
      {
        __builtin_prefetch(LLINK(p));
        __builtin_prefetch(RLINK(p));
        path.push(p);
        if (cmp(key, KEY(p)))  // key < KEY(p)?
          {
            cmp_result = CmpLess;
            p = LLINK(p);
          }
        else  // key >= KEY(p)
          {
            cmp_result = CmpGreater;
            p = RLINK(p);
          }
    } while (p != Node::NullPtr);

    return path.top();
  }

  // Rotate to left with counter update
  static Node *restore_avl(Node *p, Node *pp) noexcept
  {
    assert(LLINK(pp) == p or RLINK(pp) == p);
    assert(DIFF(p) == -2 or DIFF(p) == 2);

    Node **link = LLINK(pp) == p ? &LLINK(pp) : &RLINK(pp);
    return *link = avl_rebalance(p);
  }

  void restore_avl_after_insertion(Node *p, Path &path) noexcept
  {
    Node *pp = path.pop();
    if (LLINK(pp) == p)
      --DIFF(pp);
    else
      ++DIFF(pp);

    if (DIFF(pp) == 0)
      return;

    if (at_head(path))
      return;

    do
      {
        Node *gpp = path.pop();
        if (LLINK(gpp) == pp)
          --DIFF(gpp);
        else
          ++DIFF(gpp);

        if (DIFF(gpp) == 0)
          break;
        if (DIFF(gpp) == -2 or DIFF(gpp) == 2)
          {
            Node *ggpp = path.pop();
            restore_avl(gpp, ggpp);
            break;
          }

        pp = gpp;
    } while (not at_head(path));
  }

  Node *swapWithSuccessor(Node *p, Node *&pp, Path &path) noexcept
  {
    Node *&ref_to_stack_top = path.top();

    Node *fSucc = p;
    Node *succ = RLINK(p);

    path.push(succ);

    while (LLINK(succ) != Node::NullPtr)
      {
        fSucc = succ;
        succ = LLINK(succ);
        path.push(succ);
      }

    ref_to_stack_top = succ;
    path.top() = p;

    if (LLINK(pp) == p)
      LLINK(pp) = succ;
    else
      RLINK(pp) = succ;

    LLINK(succ) = LLINK(p);
    LLINK(p) = Node::NullPtr;

    if (RLINK(p) == succ)
      {
        RLINK(p) = RLINK(succ);
        RLINK(succ) = p;
        pp = succ;
      }
    else
      {
        Node *succr = RLINK(succ);
        RLINK(succ) = RLINK(p);
        LLINK(fSucc) = p;
        RLINK(p) = succr;
        pp = fSucc;
      }

    // Swap balance factors
    DIFF(succ) = DIFF(p);

    // Swap counters
    COUNT(succ) = COUNT(p);

    return succ;
  }

  void restore_avl_after_deletion(bool left_deficit, Path &path) noexcept
  {
    Node *pp = path.top(1);
    Node *ppp = path.popn(3);

    while (true)
      {
        if (left_deficit)
          ++DIFF(pp);
        else
          --DIFF(pp);

        if (DIFF(pp) == -2 or DIFF(pp) == 2)
          pp = restore_avl(pp, ppp);

        if (DIFF(pp) != 0 or pp == root)
          break;

        left_deficit = LLINK(ppp) == pp;
        pp = ppp;
        ppp = path.pop();
      }
  }

  // Update counters along the stack after insertion
  void update_counters_after_insertion(const Path &path) noexcept
  {
    // Stack contains: [head_ptr, ..., nodes in path, ..., closest to insertion]
    // top(0) = closest node, top(size-1) = head_ptr (don't update)
    const size_t sz = path.size();
    for (size_t i = 0; i < sz - 1; ++i)
      ++COUNT(path.top(i));
  }

  // Update counters along the stack after deletion
  void update_counters_after_deletion(const Path &path) noexcept
  {
    const size_t sz = path.size();
    for (size_t i = 0; i < sz - 1; ++i)
      --COUNT(path.top(i));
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
  Gen_Avl_Tree_Rk()
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_default_constructible_v<Compare> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : Gen_Avl_Tree_Rk(Compare())
  {
    // empty
  }

  /** @brief Builds an empty tree with the comparison criteria `cmf_fct`.

      @param[in] cmf_fct the comparison criteria, which the tree copies.
      @throws what the default construction of the key of a header node
      or the copy of `cmf_fct` throws; nothing when both are `noexcept`. The
      copy is from a `Compare` that is not const, which a comparison may
      have apart from the one from a const one.
  */
  Gen_Avl_Tree_Rk(Compare cmf_fct)
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : head_ptr(&head_node), root(RLINK(head_ptr)), cmp(cmf_fct)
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
  Gen_Avl_Tree_Rk(const Gen_Avl_Tree_Rk &) = delete;

  /// Not copyable, for the same reason as the copy constructor.
  Gen_Avl_Tree_Rk & operator = (const Gen_Avl_Tree_Rk &) = delete;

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
  Gen_Avl_Tree_Rk(Gen_Avl_Tree_Rk && tree)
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
  void swap(Gen_Avl_Tree_Rk &tree) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // The comparison first: if its swap throws, the nodes stay where
    // they were
    std::swap(cmp, tree.cmp);
    std::swap(root, tree.root);
  }

  virtual ~Gen_Avl_Tree_Rk() noexcept = default;

  /// Return a modifiable reference to tree's root
  [[nodiscard]] constexpr Node *&getRoot() noexcept
  {
    return root;
  }

  /// Return a pointer to the tree's root
  [[nodiscard]] constexpr Node *getRoot() const noexcept
  {
    return root;
  }

  /// Return the number of nodes in the tree
  [[nodiscard]] size_t size() const noexcept
  {
    return COUNT(root);
  }

  /// Return true if tree is empty
  [[nodiscard]] constexpr bool is_empty() const noexcept
  {
    return root == Node::NullPtr;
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
    Node *result = searchInBinTree<Node, Compare>(root, key, cmp);
    return result == Node::NullPtr ? nullptr : result;
  }

  /** @brief Insert the node pointed by p in the tree.

      @param[in] p the node to be inserted
      @return p if KEY(p) is not found in the tree, nullptr otherwise.
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was, without `p`.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  [[nodiscard]] Node *insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return root = p;

    signed char cmp_result = CmpEqual;
    Path path;
    path.push(head_ptr);
    Node *pp = search_and_stack_avl(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(pp) = p;
    else if (cmp_result == CmpGreater)
      RLINK(pp) = p;
    else
      return nullptr;

    update_counters_after_insertion(path);
    restore_avl_after_insertion(p, path);

    return p;
  }

  /** @brief Search or insert a key.

      @param[in] p the node whose key must be searched and
      eventually inserted
      @return if p is inserted, this value is returned;
      otherwise, a pointer to the node containing KEY(p) is returned.
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was, without `p`.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  [[nodiscard]] Node *search_or_insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return root = p;

    signed char cmp_result = CmpEqual;
    Path path;
    path.push(head_ptr);
    Node *pp = search_and_stack_avl(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(pp) = p;
    else if (cmp_result == CmpGreater)
      RLINK(pp) = p;
    else
      return pp;

    update_counters_after_insertion(path);
    restore_avl_after_insertion(p, path);

    return p;
  }

  /** @brief Insert the node p without testing for key duplicity.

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

    signed char cmp_result = CmpEqual;
    Path path;
    path.push(head_ptr);
    Node *pp = search_dup_and_stack_avl(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(pp) = p;
    else
      RLINK(pp) = p;

    update_counters_after_insertion(path);
    restore_avl_after_insertion(p, path);

    return p;
  }

  /** @brief Remove from tree the node containing key.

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

    signed char cmp_result = CmpEqual;
    Path path;
    path.push(head_ptr);
    Node *p = search_and_stack_avl(key, cmp_result, path);
    if (cmp_result != CmpEqual)
      return nullptr;

    Node *pp = path.top(1);
    bool left_deficit;

    while (true)
      {
        left_deficit = LLINK(pp) == p;
        if (LLINK(p) == Node::NullPtr)
          {
            if (LLINK(pp) == p)
              LLINK(pp) = RLINK(p);
            else
              RLINK(pp) = RLINK(p);
            break;
          }

        if (RLINK(p) == Node::NullPtr)
          {
            if (LLINK(pp) == p)
              LLINK(pp) = LLINK(p);
            else
              RLINK(pp) = LLINK(p);
            break;
          }

        swapWithSuccessor(p, pp, path);
      }

    p->reset();

    if (pp == head_ptr)
      return p;

    update_counters_after_deletion(path);
    restore_avl_after_deletion(left_deficit, path);

    return p;
  }

  /** Return the i-th node in order sense.

      @param[in] i inorder position of node to be selected
      @return a pointer to the i-th node inorder sense
      @throw out_of_range if i is greater or equal than the number
      of nodes of tree
  */
  Node *select(const size_t i) const
  {
    return Aleph::select(root, i);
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
  std::pair<std::ptrdiff_t, Node *> position(const Key &key) const
    noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    std::pair<std::ptrdiff_t, Node *> ret_val;

    ret_val.first =
      BinTreeXt_Operation<Node, Compare>(cmp).inorder_position(root, key, ret_val.second);

    return ret_val;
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
  std::pair<std::ptrdiff_t, Node *> find_position(const Key &key) const
    noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    std::pair<std::ptrdiff_t, Node *> r(-2, nullptr);

    r.first = BinTreeXt_Operation<Node, Compare>(cmp).find_position(root, key, r.second);

    return r;
  }

  /// Return true if the tree is a valid AVL tree with correct counters
  /// and its keys are in order. It throws what the comparator throws.
  [[nodiscard]] bool verify() const
  {
    return is_avl_rk(root) and check_rank_tree(root) and check_bst(root, cmp);
  }

  /** @brief Join this tree exclusively with another tree.

      All keys in this tree must be less than all keys in t, or equal to
      its greatest one.
      After the operation, t becomes empty and this tree contains all nodes.

      @param[in,out] t tree to join with (will be empty after)
      @note \f$O(\lg n + \lg m)\f$, where n and m are the sizes of the two
      trees. It makes no comparison: that the keys are in order is not
      checked.
  */
  void join_exclusive(Gen_Avl_Tree_Rk &t) noexcept
  {
    Node *all = join_balanced<Avl_Subtree<Node>>(root, t.root);
    t.root = Node::NullPtr;
    root = all;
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
  Node *split_key(const Key &key, Gen_Avl_Tree_Rk &t1, Gen_Avl_Tree_Rk &t2)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    return split_balanced_by_key<Avl_Subtree<Node>>(*this, key, t1, t2);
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
  void split_key_dup(const Key &key, Gen_Avl_Tree_Rk &t1, Gen_Avl_Tree_Rk &t2)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    split_balanced_by_dup_key<Avl_Subtree<Node>>(*this, key, t1, t2);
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
  void split_pos(size_t pos, Gen_Avl_Tree_Rk &t1, Gen_Avl_Tree_Rk &t2) noexcept
  {
    split_balanced_by_pos<Avl_Subtree<Node>>(*this, pos, t1, t2);
  }

  /** @brief Iterator over the nodes.

      This class allows traversing the tree nodes in sorted order
      according to the comparison criterion specified at tree
      instantiation.

      @ingroup Trees
  */
  class Iterator : public BinTreeXt_Iterator<Gen_Avl_Tree_Rk, Node, Key, Compare>
  {
    using Base = BinTreeXt_Iterator<Gen_Avl_Tree_Rk, Node, Key, Compare>;

  public:
    using Base::Base;
    using Base::operator =;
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
