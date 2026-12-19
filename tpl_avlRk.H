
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
  [[gnu::always_inline]] static Node *rotateLeft(Node *p) noexcept
  {
    assert(DIFF(p) == 2);
    assert(RLINK(p) != Node::NullPtr);

    Node *q = RLINK(p);
    RLINK(p) = LLINK(q);
    LLINK(q) = p;

    // Update counters
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
    COUNT(q) = COUNT(LLINK(q)) + COUNT(RLINK(q)) + 1;

    if (DIFF(q) == 0)
      {
        DIFF(q) = -1;
        DIFF(p) = 1;
      }
    else
      DIFF(q) = DIFF(p) = 0;

    return q;
  }

  // Rotate to right with counter update
  [[gnu::always_inline]] static Node *rotateRight(Node *p) noexcept
  {
    assert(DIFF(p) == -2);
    assert(LLINK(p) != Node::NullPtr);

    Node *q = LLINK(p);
    LLINK(p) = RLINK(q);
    RLINK(q) = p;

    // Update counters
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
    COUNT(q) = COUNT(LLINK(q)) + COUNT(RLINK(q)) + 1;

    if (DIFF(q) == 0)
      {
        DIFF(q) = 1;
        DIFF(p) = -1;
      }
    else
      DIFF(q) = DIFF(p) = 0;

    return q;
  }

  // Double rotate left with counter update
  [[gnu::always_inline]] static Node *doubleRotateLeft(Node *p) noexcept
  {
    assert(DIFF(p) == 2 or DIFF(p) == -2);
    assert(RLINK(p) != Node::NullPtr and LLINK(RLINK(p)) != Node::NullPtr);

    Node *q = RLINK(p);
    Node *r = LLINK(q);
    RLINK(p) = LLINK(r);
    LLINK(q) = RLINK(r);
    LLINK(r) = p;
    RLINK(r) = q;

    // Update counters
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
    COUNT(q) = COUNT(LLINK(q)) + COUNT(RLINK(q)) + 1;
    COUNT(r) = COUNT(LLINK(r)) + COUNT(RLINK(r)) + 1;

    unsigned char b, c;
    if (DIFF(r) == 1)
      {
        c = 1;
        b = 0;
      }
    else if (DIFF(r) == -1)
      {
        c = 0;
        b = 1;
      }
    else
      c = b = 1;

    DIFF(r) = 0;
    DIFF(p) = b - 1;
    DIFF(q) = 1 - c;

    return r;
  }

  // Double rotate right with counter update
  [[gnu::always_inline]]
  static Node *doubleRotateRight(Node *p) noexcept
  {
    assert(DIFF(p) == 2 or DIFF(p) == -2);
    assert(LLINK(p) != Node::NullPtr and RLINK(LLINK(p)) != Node::NullPtr);

    Node *q = LLINK(p);
    Node *r = RLINK(q);
    LLINK(p) = RLINK(r);
    RLINK(q) = LLINK(r);
    RLINK(r) = p;
    LLINK(r) = q;

    // Update counters
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
    COUNT(q) = COUNT(LLINK(q)) + COUNT(RLINK(q)) + 1;
    COUNT(r) = COUNT(LLINK(r)) + COUNT(RLINK(r)) + 1;

    unsigned char b, c;
    if (DIFF(r) == 1)
      {
        c = 1;
        b = 0;
      }
    else if (DIFF(r) == -1)
      {
        c = 0;
        b = 1;
      }
    else
      c = b = 1;

    DIFF(r) = 0;
    DIFF(p) = 1 - c;
    DIFF(q) = b - 1;

    return r;
  }

  enum Rotation_Type
  {
    ROTATE_LEFT,
    ROTATE_RIGHT,
    DOUBLE_ROTATE_LEFT,
    DOUBLE_ROTATE_RIGHT
  };

  static Rotation_Type rotation_type(Node *p) noexcept
  {
    assert(DIFF(p) == 2 or DIFF(p) == -2);

    Node *pc;
    if (DIFF(p) == 2)
      {
        pc = RLINK(p);
        if (DIFF(pc) == 1 or DIFF(pc) == 0)
          return ROTATE_LEFT;
        return DOUBLE_ROTATE_LEFT;
      }

    pc = LLINK(p);
    if (DIFF(pc) == -1 or DIFF(pc) == 0)
      return ROTATE_RIGHT;

    return DOUBLE_ROTATE_RIGHT;
  }

  static Node *restore_avl(Node *p, Node *pp) noexcept
  {
    assert(LLINK(pp) == p or RLINK(pp) == p);
    assert(DIFF(p) == -2 or DIFF(p) == 2);

    Node **link = LLINK(pp) == p ? &LLINK(pp) : &RLINK(pp);
    switch (rotation_type(p))
      {
      case ROTATE_LEFT:
        return *link = rotateLeft(p);
      case ROTATE_RIGHT:
        return *link = rotateRight(p);
      case DOUBLE_ROTATE_LEFT:
        return *link = doubleRotateLeft(p);
      case DOUBLE_ROTATE_RIGHT:
        return *link = doubleRotateRight(p);
      default:
        AH_ERROR("Invalid rotation type");
        break;
      }

    return nullptr;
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

private:
  // ---------------------------------------------------------------------
  // O(log n) join/split machinery: NOT yet wired to the public interface.
  //
  // The public join_exclusive(), split_key(), split_key_dup() and
  // split_pos() below still use the simple O(n) dismantle-and-reinsert
  // route. These routines are the intended replacement (join/split by
  // spine descent with a pivot) and are the authoritative algorithm once
  // connected; until then they are unreachable and unexercised, so treat
  // the O(n) versions as the ones in force.
  //
  // TODO: wire these into the public join/split and drop the O(n) paths.
  // Requires dedicated tests: nothing currently instantiates this code.
  // ---------------------------------------------------------------------

  // Compute height of AVL tree in O(log n) using balance factors
  static size_t avl_height(Node *p) noexcept
  {
    size_t h = 0;
    while (p != Node::NullPtr)
      {
        ++h;
        // Follow the taller subtree
        if (DIFF(p) >= 0)
          p = RLINK(p);  // right is taller or equal
        else
          p = LLINK(p);  // left is taller
      }
    return h;
  }

  // Extract and remove the minimum node from tree rooted at p
  // Returns the extracted node and updates p to the new root
  static Node *extract_min(Node *&p) noexcept
  {
    if (p == Node::NullPtr)
      return Node::NullPtr;

    if (LLINK(p) == Node::NullPtr)
      {
        Node *ret = p;
        p = RLINK(p);
        LLINK(ret) = RLINK(ret) = Node::NullPtr;
        COUNT(ret) = 1;
        DIFF(ret) = 0;
        return ret;
      }

    // Stack for rebalancing
    InlineStack<Node **, Node::MaxHeight> stack;
    Node **pp = &p;

    while (LLINK(*pp) != Node::NullPtr)
      {
        stack.push(pp);
        pp = &LLINK(*pp);
      }

    Node *ret = *pp;
    *pp = RLINK(ret);

    // Update counts and rebalance going up
    while (not stack.is_empty())
      {
        Node **parent_ptr = stack.pop();
        Node *parent = *parent_ptr;
        --COUNT(parent);
        ++DIFF(parent);  // left subtree got shorter

        if (DIFF(parent) == 2)
          {
            // Need to rebalance
            Node *q = RLINK(parent);
            if (DIFF(q) >= 0)
              *parent_ptr = rotateLeft(parent);
            else
              *parent_ptr = doubleRotateLeft(parent);
          }
        else if (DIFF(parent) == 1)
          break;  // height didn't change
      }

    LLINK(ret) = RLINK(ret) = Node::NullPtr;
    COUNT(ret) = 1;
    DIFF(ret) = 0;
    return ret;
  }

  // Extract and remove the maximum node from tree rooted at p
  static Node *extract_max(Node *&p) noexcept
  {
    if (p == Node::NullPtr)
      return Node::NullPtr;

    if (RLINK(p) == Node::NullPtr)
      {
        Node *ret = p;
        p = LLINK(p);
        LLINK(ret) = RLINK(ret) = Node::NullPtr;
        COUNT(ret) = 1;
        DIFF(ret) = 0;
        return ret;
      }

    InlineStack<Node **, Node::MaxHeight> stack;
    Node **pp = &p;

    while (RLINK(*pp) != Node::NullPtr)
      {
        stack.push(pp);
        pp = &RLINK(*pp);
      }

    Node *ret = *pp;
    *pp = LLINK(ret);

    while (not stack.is_empty())
      {
        Node **parent_ptr = stack.pop();
        Node *parent = *parent_ptr;
        --COUNT(parent);
        --DIFF(parent);  // right subtree got shorter

        if (DIFF(parent) == -2)
          {
            Node *q = LLINK(parent);
            if (DIFF(q) <= 0)
              *parent_ptr = rotateRight(parent);
            else
              *parent_ptr = doubleRotateRight(parent);
          }
        else if (DIFF(parent) == -1)
          break;
      }

    LLINK(ret) = RLINK(ret) = Node::NullPtr;
    COUNT(ret) = 1;
    DIFF(ret) = 0;
    return ret;
  }

  // Recursive join of two AVL trees where all keys in t1 < all keys in t2
  // h1 and h2 are the heights of t1 and t2 respectively
  static Node *join_exclusive_rec(Node *t1, size_t h1, Node *t2, size_t h2) noexcept
  {
    if (t1 == Node::NullPtr)
      return t2;
    if (t2 == Node::NullPtr)
      return t1;

    if (h1 >= h2)
      {
        // Extract max from t1 to use as pivot
        Node *pivot = extract_max(t1);
        if (t1 != Node::NullPtr)
          h1 = avl_height(t1);
        else
          h1 = 0;

        return join_with_pivot(t1, h1, pivot, t2, h2);
      }
    // Extract min from t2 to use as pivot
    Node *pivot = extract_min(t2);
    if (t2 != Node::NullPtr)
      h2 = avl_height(t2);
    else
      h2 = 0;

    return join_with_pivot(t1, h1, pivot, t2, h2);
  }

  // Join t1 and t2 using pivot as the connecting node
  // All keys in t1 < pivot < all keys in t2
  static Node *join_with_pivot(Node *t1, const size_t h1, Node *pivot, Node *t2,
                               const size_t h2) noexcept
  {
    if (h1 <= h2 + 1 and h2 <= h1 + 1)
      {
        // Heights are close enough, pivot becomes root
        LLINK(pivot) = t1;
        RLINK(pivot) = t2;
        DIFF(pivot) = static_cast<signed char>(static_cast<std::ptrdiff_t>(h2) - static_cast<std::ptrdiff_t>(h1));
        COUNT(pivot) = COUNT(t1) + COUNT(t2) + 1;
        return pivot;
      }

    if (h1 > h2)
      {
        // t1 is taller, descend into right spine of t1
        Node *result = join_right(t1, h1, pivot, t2, h2);
        return result;
      }
    // t2 is taller, descend into left spine of t2
    Node *result = join_left(t1, h1, pivot, t2, h2);
    return result;
  }

  // Join when h1 > h2 + 1: descend right spine of t1
  static Node *join_right(Node *t1, const size_t h1, Node *pivot, Node *t2, const size_t h2) noexcept
  {
    InlineStack<Node **, Node::MaxHeight> stack;
    Node **pp = &t1;
    size_t curr_h = h1;

    // Descend right spine until we find a subtree of appropriate height
    while (curr_h > h2 + 1 and *pp != Node::NullPtr)
      {
        stack.push(pp);
        if (DIFF(*pp) >= 0)
          curr_h--;  // right child has height curr_h - 1
        else
          curr_h -= 2;  // right child has height curr_h - 2 (since left is curr_h - 1)

        pp = &RLINK(*pp);
      }

    // Now *pp points to a subtree of height <= h2 + 1
    // Join pivot with *pp and t2
    LLINK(pivot) = *pp;
    RLINK(pivot) = t2;
    const size_t left_h = (*pp != Node::NullPtr) ? avl_height(*pp) : 0;
    DIFF(pivot) = static_cast<signed char>(static_cast<std::ptrdiff_t>(h2) - static_cast<std::ptrdiff_t>(left_h));
    COUNT(pivot) = COUNT(*pp) + COUNT(t2) + 1;
    *pp = pivot;

    // Rebalance going up
    while (not stack.is_empty())
      {
        Node **parent_ptr = stack.pop();
        Node *parent = *parent_ptr;
        COUNT(parent) = COUNT(LLINK(parent)) + COUNT(RLINK(parent)) + 1;

        const size_t new_right_h = avl_height(RLINK(parent));
        const size_t new_left_h = avl_height(LLINK(parent));
        DIFF(parent) = static_cast<signed char>(new_right_h) - static_cast<signed char>(new_left_h);

        if (DIFF(parent) == 2)
          {
            if (Node *q = RLINK(parent); DIFF(q) >= 0)
              *parent_ptr = rotateLeft(parent);
            else
              *parent_ptr = doubleRotateLeft(parent);
          }
      }

    return t1;
  }

  // Join when h2 > h1 + 1: descend left spine of t2
  static Node *join_left(Node *t1, const size_t h1, Node *pivot, Node *t2, const size_t h2) noexcept
  {
    InlineStack<Node **, Node::MaxHeight> stack;
    Node **pp = &t2;
    size_t curr_h = h2;

    while (curr_h > h1 + 1 and *pp != Node::NullPtr)
      {
        stack.push(pp);
        if (DIFF(*pp) <= 0)
          curr_h--;
        else
          curr_h -= 2;

        pp = &LLINK(*pp);
      }

    RLINK(pivot) = *pp;
    LLINK(pivot) = t1;
    const size_t right_h = (*pp != Node::NullPtr) ? avl_height(*pp) : 0;
    DIFF(pivot) = static_cast<signed char>(static_cast<std::ptrdiff_t>(right_h) - static_cast<std::ptrdiff_t>(h1));
    COUNT(pivot) = COUNT(t1) + COUNT(*pp) + 1;
    *pp = pivot;

    while (not stack.is_empty())
      {
        Node **parent_ptr = stack.pop();
        Node *parent = *parent_ptr;
        COUNT(parent) = COUNT(LLINK(parent)) + COUNT(RLINK(parent)) + 1;

        const size_t new_right_h = avl_height(RLINK(parent));
        const size_t new_left_h = avl_height(LLINK(parent));
        DIFF(parent) = static_cast<signed char>(new_right_h) - static_cast<signed char>(new_left_h);

        if (DIFF(parent) == -2)
          {
            if (Node *q = LLINK(parent); DIFF(q) <= 0)
              *parent_ptr = rotateRight(parent);
            else
              *parent_ptr = doubleRotateRight(parent);
          }
      }

    return t2;
  }

  // Split by key recursively
  // Returns the node containing key (or NullPtr if not found)
  // t1 gets all keys < key, t2 gets all keys > key
  // It compares on the way down and relinks on the way back, so a
  // comparison that throws leaves the tree as it was
  Node *split_key_rec(Node *p, const Key &key, Node *&t1, Node *&t2)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (p == Node::NullPtr)
      {
        t1 = t2 = Node::NullPtr;
        return Node::NullPtr;
      }

    Node *found;
    if (cmp(key, KEY(p)))
      {
        // key < p->key, go left
        Node *left_t2;
        found = split_key_rec(LLINK(p), key, t1, left_t2);

        // p and its right subtree go to t2
        LLINK(p) = Node::NullPtr;
        const size_t left_t2_h = (left_t2 != Node::NullPtr) ? avl_height(left_t2) : 0;
        const size_t right_h = (RLINK(p) != Node::NullPtr) ? avl_height(RLINK(p)) : 0;

        Node *right_tree = RLINK(p);
        RLINK(p) = Node::NullPtr;
        COUNT(p) = 1;
        DIFF(p) = 0;

        t2 = join_with_pivot(left_t2, left_t2_h, p, right_tree, right_h);
      }
    else if (cmp(KEY(p), key))
      {
        // key > p->key, go right
        Node *right_t1;
        found = split_key_rec(RLINK(p), key, right_t1, t2);

        // p and its left subtree go to t1
        RLINK(p) = Node::NullPtr;
        const size_t right_t1_h = (right_t1 != Node::NullPtr) ? avl_height(right_t1) : 0;
        const size_t left_h = (LLINK(p) != Node::NullPtr) ? avl_height(LLINK(p)) : 0;

        Node *left_tree = LLINK(p);
        LLINK(p) = Node::NullPtr;
        COUNT(p) = 1;
        DIFF(p) = 0;

        t1 = join_with_pivot(left_tree, left_h, p, right_t1, right_t1_h);
      }
    else
      {
        // Found the key
        t1 = LLINK(p);
        t2 = RLINK(p);
        LLINK(p) = RLINK(p) = Node::NullPtr;
        COUNT(p) = 1;
        DIFF(p) = 0;
        found = p;
      }

    return found;
  }

  // Split by key for duplicates: keys <= key go to t1, keys > key go to t2
  // It compares on the way down and relinks on the way back, as
  // split_key_rec()
  void split_key_dup_rec(Node *p, const Key &key, Node *&t1, Node *&t2)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (p == Node::NullPtr)
      {
        t1 = t2 = Node::NullPtr;
        return;
      }

    if (cmp(key, KEY(p)))
      {
        // key < p->key, p goes to t2
        Node *left_t2;
        split_key_dup_rec(LLINK(p), key, t1, left_t2);

        LLINK(p) = Node::NullPtr;
        const size_t left_t2_h = (left_t2 != Node::NullPtr) ? avl_height(left_t2) : 0;
        const size_t right_h = (RLINK(p) != Node::NullPtr) ? avl_height(RLINK(p)) : 0;

        Node *right_tree = RLINK(p);
        RLINK(p) = Node::NullPtr;
        COUNT(p) = 1;
        DIFF(p) = 0;

        t2 = join_with_pivot(left_t2, left_t2_h, p, right_tree, right_h);
      }
    else
      {
        // key >= p->key, p goes to t1
        Node *right_t1;
        split_key_dup_rec(RLINK(p), key, right_t1, t2);

        RLINK(p) = Node::NullPtr;
        const size_t right_t1_h = (right_t1 != Node::NullPtr) ? avl_height(right_t1) : 0;
        const size_t left_h = (LLINK(p) != Node::NullPtr) ? avl_height(LLINK(p)) : 0;

        Node *left_tree = LLINK(p);
        LLINK(p) = Node::NullPtr;
        COUNT(p) = 1;
        DIFF(p) = 0;

        t1 = join_with_pivot(left_tree, left_h, p, right_t1, right_t1_h);
      }
  }

  // Split by position recursively
  // Nodes with position < pos go to t1, nodes with position >= pos go to t2
  void split_pos_rec(Node *p, size_t pos, Node *&t1, Node *&t2) noexcept
  {
    if (p == Node::NullPtr)
      {
        t1 = t2 = Node::NullPtr;
        return;
      }

    if (const size_t left_count = COUNT(LLINK(p)); pos <= left_count)
      {
        // Split point is in left subtree or at p
        Node *left_t2;
        split_pos_rec(LLINK(p), pos, t1, left_t2);

        // p goes to t2
        LLINK(p) = Node::NullPtr;
        const size_t left_t2_h = (left_t2 != Node::NullPtr) ? avl_height(left_t2) : 0;
        const size_t right_h = (RLINK(p) != Node::NullPtr) ? avl_height(RLINK(p)) : 0;

        Node *right_tree = RLINK(p);
        RLINK(p) = Node::NullPtr;
        COUNT(p) = 1;
        DIFF(p) = 0;

        t2 = join_with_pivot(left_t2, left_t2_h, p, right_tree, right_h);
      }
    else
      {
        // Split point is in right subtree
        Node *right_t1;
        split_pos_rec(RLINK(p), pos - left_count - 1, right_t1, t2);

        // p goes to t1
        RLINK(p) = Node::NullPtr;
        const size_t right_t1_h = (right_t1 != Node::NullPtr) ? avl_height(right_t1) : 0;
        const size_t left_h = (LLINK(p) != Node::NullPtr) ? avl_height(LLINK(p)) : 0;

        Node *left_tree = LLINK(p);
        LLINK(p) = Node::NullPtr;
        COUNT(p) = 1;
        DIFF(p) = 0;

        t1 = join_with_pivot(left_tree, left_h, p, right_t1, right_t1_h);
      }
  }

public:
  /** @brief Join this tree exclusively with another tree.

      All keys in this tree must be less than all keys in t.
      After the operation, t becomes empty and this tree contains all nodes.

      @param[in,out] t tree to join with (will be empty after)
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note O(m log(n+m)) time complexity where m is size of t
      @note It stays `noexcept` because it inserts the nodes of `t` one by
      one: a comparison that threw in the middle would leave nodes out of
      both trees.
  */
  void join_exclusive(Gen_Avl_Tree_Rk &t) noexcept
  {
    if (t.root == Node::NullPtr)
      return;

    if (root == Node::NullPtr)
      {
        root = t.root;
        t.root = Node::NullPtr;
        return;
      }

    // Collect nodes from t in preorder and insert them one by one
    // This is O(m log(n+m)) but guarantees correctness
    InlineStack<Node *, Node::MaxHeight> stack;
    stack.push(t.root);
    t.root = Node::NullPtr;

    while (not stack.is_empty())
      {
        Node *p = stack.pop();
        Node *left = LLINK(p);
        Node *right = RLINK(p);

        // Reset node and insert
        LLINK(p) = RLINK(p) = Node::NullPtr;
        COUNT(p) = 1;
        DIFF(p) = 0;
        (void) insert(p);

        if (right != Node::NullPtr)
          stack.push(right);
        if (left != Node::NullPtr)
          stack.push(left);
      }
  }

  /** Split tree by key.

      After the operation:
      - t1 contains all keys < key
      - t2 contains all keys > key
      - This tree becomes empty

      @param[in] key the splitting key
      @param[out] t1 tree to receive keys < key
      @param[out] t2 tree to receive keys > key
      @return pointer to node containing key, or nullptr if not found
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note Complexity: O(n log(n + m)), where n is the number of nodes
            processed from this tree and m is the initial total size of t1
            and t2. Each processed node is inserted into a destination tree.
      @note It stays `noexcept` because it moves the nodes one by one: a
      comparison that threw in the middle would leave nodes out of every
      tree.
  */
  Node *split_key(const Key &key, Gen_Avl_Tree_Rk &t1, Gen_Avl_Tree_Rk &t2) noexcept
  {
    if (root == Node::NullPtr)
      return nullptr;

    // Simple O(n) implementation: iterate through tree and partition
    Node *found = nullptr;
    InlineStack<Node *, Node::MaxHeight> stack;
    stack.push(root);
    root = Node::NullPtr;

    while (not stack.is_empty())
      {
        Node *p = stack.pop();
        Node *left = LLINK(p);
        Node *right = RLINK(p);

        if (right != Node::NullPtr)
          stack.push(right);
        if (left != Node::NullPtr)
          stack.push(left);

        LLINK(p) = RLINK(p) = Node::NullPtr;
        COUNT(p) = 1;
        DIFF(p) = 0;

        if (cmp(KEY(p), key))
          (void) t1.insert(p);
        else if (cmp(key, KEY(p)))
          (void) t2.insert(p);
        else
          found = p;  // Found the key
      }

    return found;
  }

  /** Split tree by key including duplicates.

      After the operation:
      - t1 contains all keys <= key
      - t2 contains all keys > key
      - This tree becomes empty

      @param[in] key the splitting key
      @param[out] t1 tree to receive keys <= key
      @param[out] t2 tree to receive keys > key
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note Complexity: O(n log(n + m)), where n is the number of nodes
            processed from this tree and m is the initial total size of t1
            and t2. Each processed node is inserted into a destination tree.
      @note It stays `noexcept` because it moves the nodes one by one: a
      comparison that threw in the middle would leave nodes out of every
      tree.
  */
  void split_key_dup(const Key &key, Gen_Avl_Tree_Rk &t1, Gen_Avl_Tree_Rk &t2) noexcept
  {
    if (root == Node::NullPtr)
      return;

    InlineStack<Node *, Node::MaxHeight> stack;
    stack.push(root);
    root = Node::NullPtr;

    while (not stack.is_empty())
      {
        Node *p = stack.pop();
        Node *left = LLINK(p);
        Node *right = RLINK(p);

        if (right != Node::NullPtr)
          stack.push(right);
        if (left != Node::NullPtr)
          stack.push(left);

        LLINK(p) = RLINK(p) = Node::NullPtr;
        COUNT(p) = 1;
        DIFF(p) = 0;

        if (cmp(key, KEY(p)))
          (void) t2.insert(p);
        else
          (void) t1.insert_dup(p);
      }
  }

  /** Split tree by inorder position.

      After the operation:
      - t1 contains nodes at positions [0, pos)
      - t2 contains nodes at positions [pos, size)
      - This tree becomes empty

      @param[in] pos the splitting position (0-based)
      @param[out] t1 tree to receive positions [0, pos)
      @param[out] t2 tree to receive positions [pos, size)
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note Complexity: O(n log(n + m)), where n is the number of nodes
            processed from this tree and m is the initial total size of t1
            and t2. Boundary positions transfer the root in O(1).
      @note It stays `noexcept` because it inserts the nodes one by one in
      `t1` and `t2`, which compares: a comparison that threw in the middle
      would leave nodes out of every tree.
  */
  void split_pos(const size_t pos, Gen_Avl_Tree_Rk &t1, Gen_Avl_Tree_Rk &t2) noexcept
  {
    if (root == Node::NullPtr)
      return;

    if (pos == 0)
      {
        t2.root = root;
        root = Node::NullPtr;
        return;
      }

    if (pos >= size())
      {
        t1.root = root;
        root = Node::NullPtr;
        return;
      }

    // Simple O(n) implementation using inorder traversal
    size_t count = 0;
    InlineStack<Node *, Node::MaxHeight> stack;
    Node *curr = root;
    root = Node::NullPtr;

    // Inorder traversal
    while (curr != Node::NullPtr or not stack.is_empty())
      {
        while (curr != Node::NullPtr)
          {
            stack.push(curr);
            Node *left = LLINK(curr);
            LLINK(curr) = Node::NullPtr;  // Disconnect
            curr = left;
          }

        curr = stack.pop();
        Node *right = RLINK(curr);
        RLINK(curr) = Node::NullPtr;
        COUNT(curr) = 1;
        DIFF(curr) = 0;

        if (count < pos)
          (void) t1.insert(curr);
        else
          (void) t2.insert(curr);

        ++count;
        curr = right;
      }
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
