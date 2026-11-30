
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

    do  // descend searching for key and push the search path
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
    do  // descend searching for key and push the search path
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

  [[gnu::always_inline]] static Node *rotateLeft(Node *p) noexcept
  {
    assert(DIFF(p) == 2);
    assert(RLINK(p) != Node::NullPtr);

    Node *q = RLINK(p);
    RLINK(p) = LLINK(q);
    LLINK(q) = p;

    if (DIFF(q) == 0)  // balance factors adjustment
      {                // this case happens during deletion
        DIFF(q) = -1;
        DIFF(p) = 1;
      }
    else
      DIFF(q) = DIFF(p) = 0;

    return q;
  }

  [[gnu::always_inline]] static Node *rotateRight(Node *p) noexcept
  {
    assert(DIFF(p) == -2);
    assert(LLINK(p) != Node::NullPtr);

    Node *q = LLINK(p);
    LLINK(p) = RLINK(q);
    RLINK(q) = p;

    if (DIFF(q) == 0)  // balance factors adjustment
      {                // this case happens during deletion
        DIFF(q) = 1;
        DIFF(p) = -1;
      }
    else
      DIFF(q) = DIFF(p) = 0;

    return q;
  }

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

    unsigned char b;  // logical height of r's left child
    unsigned char c;  // logical height of r's right child

    // Determine logical heights of p, q and r
    if (DIFF(r) == 1)  // ==> c > b ==> c-b == 1
      {
        c = 1;
        b = 0;
      }
    else if (DIFF(r) == -1)  // ==> c < b ==> c-b = -1
      {
        c = 0;
        b = 1;
      }
    else
      c = b = 1;

    // balance factors adjustment
    DIFF(r) = 0;
    DIFF(p) = b - 1;  // logical height of p's left child is 1
    DIFF(q) = 1 - c;  // logical height of q's right child is 1

    return r;
  }

  [[gnu::always_inline]] static Node *doubleRotateRight(Node *p) noexcept
  {
    assert(DIFF(p) == 2 or DIFF(p) == -2);
    assert(LLINK(p) != Node::NullPtr and RLINK(LLINK(p)) != Node::NullPtr);

    Node *q = LLINK(p);
    Node *r = RLINK(q);
    LLINK(p) = RLINK(r);
    RLINK(q) = LLINK(r);
    RLINK(r) = p;
    LLINK(r) = q;

    unsigned char b;  // logical height of r's left child
    unsigned char c;  // logical height of r's right child

    // determine logical heights of children of p, q and r
    if (DIFF(r) == 1)  // ==> c > b ==> c-b == 1
      {
        c = 1;
        b = 0;
      }
    else if (DIFF(r) == -1)  // ==> c < b ==> c-b == -1
      {
        c = 0;
        b = 1;
      }
    else
      c = b = 1;

    // balance factors adjustment
    DIFF(r) = 0;
    DIFF(p) = 1 - c;  // logical height of p's right child is 1
    DIFF(q) = b - 1;  // logical height of p's left child is 1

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

    Node *pc;          // saves p's child
    if (DIFF(p) == 2)  // to the left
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

  Node *swapWithSuccessor(Node *p, Node *&pp, Path &path) noexcept
  {  // Reference to the stack top, since p will be swapped with its
    // successor and the successor will take p's position in the stack
    Node *&ref_to_stack_top = path.top();

    Node *fSucc = p;        // successor's parent
    Node *succ = RLINK(p);  // search starts from RLINK(p)

    path.push(succ);

    // find the successor while updating the stack
    while (LLINK(succ) != Node::NullPtr)  // descend as far left as possible
      {
        fSucc = succ;
        succ = LLINK(succ);
        path.push(succ);
      }

    // update old stack entry occupied by p: it is equivalent to swapping
    // the old top (before searching succ) with the current one
    ref_to_stack_top = succ;
    path.top() = p;
    if (LLINK(pp) == p)  // update pp's new child (successor)
      LLINK(pp) = succ;
    else
      RLINK(pp) = succ;

    LLINK(succ) = LLINK(p);  // swap left subtrees
    LLINK(p) = Node::NullPtr;
    if (RLINK(p) == succ)  // update right subtrees
      {                    // successor is exactly p's right child
        RLINK(p) = RLINK(succ);
        RLINK(succ) = p;
        pp = succ;
      }
    else
      {  // successor is the leftmost descendant of RLINK(p)
        Node *succr = RLINK(succ);
        RLINK(succ) = RLINK(p);
        LLINK(fSucc) = p;
        RLINK(p) = succr;
        pp = fSucc;
      }

    DIFF(succ) = DIFF(p);  // swap balance factors

    return succ;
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

    signed char cmp_result = CmpEqual;
    Path path;
    path.push(head_ptr);
    Node *pp = search_and_stack_avl(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(pp) = p;
    else if (cmp_result == CmpGreater)
      RLINK(pp) = p;
    else
      return nullptr;  // duplicated key

    restore_avl_after_insertion(p, path);

    return p;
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

    signed char cmp_result = CmpEqual;
    Path path;
    path.push(head_ptr);
    Node *pp = search_and_stack_avl(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(pp) = p;
    else if (cmp_result == CmpGreater)
      RLINK(pp) = p;
    else
      return pp;  // duplicated key

    restore_avl_after_insertion(p, path);

    return p;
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

    signed char cmp_result = CmpEqual;
    Path path;
    path.push(head_ptr);
    Node *pp = search_dup_and_stack_avl(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(pp) = p;
    else
      RLINK(pp) = p;

    restore_avl_after_insertion(p, path);

    return p;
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

    signed char cmp_result = CmpEqual;
    Path path;
    path.push(head_ptr);
    Node *p = search_and_stack_avl(key, cmp_result, path);
    if (cmp_result != CmpEqual)
      return nullptr;  // key was not found

    Node *pp = path.top(1);  // get parent of p
    bool left_deficit;            // AH_ERROR Key removed_key = KEY(p);
    while (true)
      {
        left_deficit = LLINK(pp) == p;
        if (LLINK(p) == Node::NullPtr)  // missing left child?
          {                             // yes: link pp to p's child
            if (LLINK(pp) == p)
              LLINK(pp) = RLINK(p);
            else
              RLINK(pp) = RLINK(p);
            break;
          }

        if (RLINK(p) == Node::NullPtr)  // missing right child?
          {                             // yes: link pp to p's child
            if (LLINK(pp) == p)
              LLINK(pp) = LLINK(p);
            else
              RLINK(pp) = LLINK(p);
            break;
          }

        // here p is a full node ==> swap with successor
        swapWithSuccessor(p, pp, path);
        //    removed_key = KEY(succ); // AH_ERROR remove
      }

    p->reset();

    if (pp == head_ptr)  // check if the root was removed
      return p;  // balance factors unchanged ==> AVL condition is not violated

    restore_avl_after_deletion(left_deficit, path);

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
