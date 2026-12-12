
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

/** @file tpl_splay_tree.H
 *  @brief Top-down splay tree implementation (without rank support).
 *
 *  This file provides `Splay_Tree`, a self-adjusting binary search tree
 *  that moves accessed nodes to the root via rotations (splaying). This
 *  provides amortized O(log n) performance and excellent cache locality
 *  for frequently accessed items.
 *
 *  @note This code is adapted from Danny Sleator's implementation.
 *  @see http://www.link.cs.cmu.edu/link/ftp-site/splaying/
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_SPLAY_TREE_H
# define TPL_SPLAY_TREE_H

# include <tpl_binNode.H>
# include <tpl_binNodeUtils.H>
# include <ah-concepts.H>

using namespace Aleph;


/** @brief Top-down splay tree - Self-adjusting BST with amortized O(log n) operations.

    GenTdSplayTree implements a splay tree, a self-adjusting binary search tree
    where every access operation (search, insert, delete) moves the accessed node
    to the root through a sequence of tree rotations called "splaying".

    @par Key Characteristics:
    - **Self-adjusting**: Frequently accessed items migrate toward the root
    - **Amortized O(log n)**: While individual operations may be O(n), sequences
      of m operations take O(m log n) time total
    - **Cache-friendly**: Recent accesses stay near the root for fast re-access
    - **Simple implementation**: No balance information or color bits needed
    - **No worst-case guarantee**: Individual operations can be O(n)

    @par Splaying Rotations:
    - **Zig**: Single rotation when node is child of root
    - **Zig-zig**: Two rotations in same direction (child and parent on same side)
    - **Zig-zag**: Two rotations in opposite directions (child and parent on different sides)

    These rotations ensure amortized efficiency by reducing tree depth.

    @par When to Use Splay Trees:
    ✓ Access patterns have locality (same items accessed repeatedly)
    ✓ Amortized complexity is acceptable (no hard real-time constraints)
    ✓ Simplicity preferred over guaranteed worst-case performance
    ✓ Cache performance is critical

    @par When NOT to Use:
    ✗ Need guaranteed O(log n) worst-case (use AVL or Red-Black instead)
    ✗ Hard real-time requirements
    ✗ Uniform random access patterns (no locality benefit)

    @tparam NodeType Node template (BinNode or BinNodeVtl).
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor for ordering keys.

    @par Complexity:
    - Search: O(log n) amortized
    - Insert: O(log n) amortized
    - Delete: O(log n) amortized
    - Individual operation worst case: O(n)
    - Space: O(n) - no extra balance information needed

    @par Example:
    @code
    Splay_Tree<int> tree;

    // Insert nodes
    tree.insert(new Splay_Tree<int>::Node(42));
    tree.insert(new Splay_Tree<int>::Node(17));
    tree.insert(new Splay_Tree<int>::Node(99));

    // Search (splays node to root)
    auto node = tree.search(42);
    if (node != nullptr)
      std::cout << "Found and splayed to root: " << node->get_key() << '\n';

    // Subsequent access to 42 is now O(1)
    node = tree.search(42);  // Very fast - already at root

    // Remove (splays then removes root)
    auto removed = tree.remove(42);
    delete removed;
    @endcode

    @note This implementation does NOT support rank operations.
          For indexed access, use Splay_Tree_Rk instead.
    @note The comparison must not throw in the operations that splay: they
          are `noexcept`, and if it throws the program ends
          (`std::terminate()`). A splay relinks the tree as it compares, so
          a comparison that threw in the middle would leave nodes out of
          the tree, in the two trees that the splay sets apart. verify(),
          which does not splay, lets what the comparison throws reach the
          caller.
    @note No operation builds a key: a splay keeps the two trees that it
          sets apart in two pointers, and not in a header node. The tree
          builds one key by default when it is built, that of its own
          header node, and what that construction throws reaches the
          caller.
    @note Based on Danny Sleator's top-down splay tree implementation.
    @note This is a low-level implementation managing raw nodes.
          For automatic memory management, use DynSetSplayTree.

    @see Splay_Tree Convenient typedef for Splay_Tree<Key, Compare>.
    @see Splay_Tree_Rk Splay tree variant with rank support.
    @see Avl_Tree Alternative with O(log n) worst-case guarantee.
    @see DynSetSplayTree High-level wrapper with automatic memory management.
    @ingroup Trees
 *  @author Leandro Rabindranath León
 */
template <template <class> class NodeType, typename Key, class Compare>
    requires StrictWeakOrder<Compare, Key>
class GenTdSplayTree
{
public:
  using Node = NodeType<Key>;

private:
  Node headnode;
  Node *head, *&root;
  Compare cmp;
  static constexpr signed char CmpLess = -1;
  static constexpr signed char CmpEqual = 0;
  static constexpr signed char CmpGreater = 1;

  signed char splay_impl(const Key & key) noexcept
  {
    // The two trees that a splay sets apart as it goes down: that of the
    // nodes that go before `key` and that of those that go after it. `l`
    // and `r` are where the next node of each one hangs: its root, and
    // then the right link of the last node of the first, and the left link
    // of the last node of the second. A header node held the two roots in
    // its links, with a key that nothing read. The roots take no initial
    // value: each one is written through `l` or `r`, by the first node of
    // its tree or by the reassembling, before it is read
    Node *before;
    Node *after;
    Node **l = &before;
    Node **r = &after;
    Node *t = root;
    signed char cmp_result = CmpEqual;

    while (true)
      {
        if (const Key & tk = KEY(t); cmp(key, tk))  // key < tk: go left
          {
            cmp_result = CmpLess;
            if (LLINK(t) == Node::NullPtr) [[unlikely]]
              break;

            if (cmp(key, KEY(LLINK(t))))  // zig-zig case
              {
                t = rotate_to_right(t);
                if (LLINK(t) == Node::NullPtr) [[unlikely]]
                  break;
              }

            *r = t;
            r = &LLINK(t);
            t = LLINK(t);
          }
        else if (cmp(tk, key))  // tk < key: go right
          {
            cmp_result = CmpGreater;
            if (RLINK(t) == Node::NullPtr) [[unlikely]]
              break;

            if (cmp(KEY(RLINK(t)), key))  // zig-zig case
              {
                t = rotate_to_left(t);
                if (RLINK(t) == Node::NullPtr) [[unlikely]]
                  break;
              }

            *l = t;
            l = &RLINK(t);
            t = RLINK(t);
          }
        else [[unlikely]]  // key == tk: found
          {
            cmp_result = CmpEqual;
            break;
          }
      }

    // Reassembling of the subtrees in one with t as its root: its left
    // subtree goes after the nodes that go before the key, and its right
    // one before those that go after it. Each link of t takes its tree
    // before the other subtree is moved, and not the two links at the end:
    // those two stores, one after the other, GCC joins into one of 16
    // bytes, and the next splay, which loads each link on its own, waits
    // for it longer than for a store of 8
    *l = LLINK(t);
    LLINK(t) = before;
    *r = RLINK(t);
    RLINK(t) = after;

    root = t;

    return cmp_result;
  }

  /// Brings the maximum of the subtree of root `r` to its root, with the
  /// zig-zig rotations of a splay. The new root has no right child.
  static Node * splay_max(Node *r) noexcept
  {
    assert(r != Node::NullPtr);

    Node *before;  // the nodes left behind, as in splay_impl()
    Node **l = &before;
    Node *t = r;

    while (RLINK(t) != Node::NullPtr)
      {
        if (RLINK(RLINK(t)) != Node::NullPtr)  // zig-zig case
          t = rotate_to_left(t);

        *l = t;
        l = &RLINK(t);
        t = RLINK(t);
      }

    /* reassembling: what was left behind goes at the left of the maximum */
    *l = LLINK(t);
    LLINK(t) = before;

    return t;
  }

public:
  /// The key type stored in the node
  using key_type = Key;

  /// Returns a reference to the comparison criteria
  Compare &key_comp() noexcept { return cmp; }

  /// @brief See `key_comp()`.
  Compare &get_compare() noexcept { return key_comp(); }

  /** @brief Search `key` within the tree and splay that node; if `key` is
      not found, the last node of the search is splayed.

      @param[in] key the key to search
      @pre The tree is not empty: an empty tree has no node to splay.
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note It stays `noexcept` because the splay relinks the tree as it
      compares: a comparison that threw in the middle would leave nodes out
      of the tree.
  */
  void splay(const Key & key) noexcept
  {
    (void) splay_impl(key);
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
  GenTdSplayTree()
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_default_constructible_v<Compare> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : GenTdSplayTree(Compare())
  {
    // empty
  }

  /** @brief Builds an empty tree with the comparison criteria `__cmp`.

      @param[in] __cmp the comparison criteria, which the tree copies.
      @throws what the default construction of the key of a header node
      or the copy of `__cmp` throws; nothing when both are `noexcept`. The
      copy is from a `Compare` that is not const, which a comparison may
      have apart from the one from a const one.
  */
  GenTdSplayTree(Compare __cmp)
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : head(&headnode), root(headnode.getR()), cmp(__cmp)
  {
    // Empty
  }

  /** @brief Not copyable: the tree does not own its nodes, and a copy
      would hold the same ones.

      The copy that the compiler wrote did worse: the copy used the header
      node of the tree that it copied, so that the two were one tree, and
      `std::move()` of a tree copied it too. Move the tree, which leaves
      the other one empty, or copy its nodes (`copyRec()`).
  */
  GenTdSplayTree(const GenTdSplayTree &) = delete;

  /// Not copyable, for the same reason as the copy constructor.
  GenTdSplayTree & operator = (const GenTdSplayTree &) = delete;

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
  GenTdSplayTree(GenTdSplayTree && tree)
    noexcept(bin_node_detail::nothrow_header_from_v<Node> and
             bin_node_detail::nothrow_compare_taken_v<Compare>)
    : headnode(bin_node_detail::header_from(tree.headnode)),
      head(&headnode), root(headnode.getR()),
      cmp(bin_node_detail::compare_to_take(tree.cmp))
  {
    root = tree.root;
    tree.root = Node::NullPtr;
  }

  /** @brief Swaps in constant time the nodes and the comparison criteria
      of `this` and `tree`.

      @param[in,out] tree the tree to swap with.
      @throws what the swap of the comparison criteria throws, which goes
      first: then the nodes stay where they were.
  */
  void swap(GenTdSplayTree & tree) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // The comparison first: if its swap throws, the nodes stay where
    // they were
    std::swap(cmp, tree.cmp);
    std::swap(root, tree.root);
  }

  /// Destructor
  virtual ~GenTdSplayTree() = default;

private:
  Node * __insert(Node *p) noexcept
  {
    const Key & pk = KEY(p);
    const Key & rk = KEY(root);
    if (cmp(pk, rk))
      { /* root is predecessor of p */
        LLINK(p) = LLINK(root);
        RLINK(p) = root;
        LLINK(root) = Node::NullPtr;
      }
    else
      { /* root is successor of p */
        RLINK(p) = RLINK(root);
        LLINK(p) = root;
        RLINK(root) = Node::NullPtr;
      }
    return root = p; // inserted node become root
  }

public:
  /** @brief Inserts a node in a top-down splay tree.

      @return a pointer to the inserted node if node is not found in tree;
      nullptr otherwise.
      @param p a pointer to the node to be inserted
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note It stays `noexcept` because the splay relinks the tree as it
      compares: a comparison that threw in the middle would leave nodes out
      of the tree.
  */
  Node * insert(Node *p) noexcept
  {
    assert(p != Node::NullPtr);
    assert(LLINK(p) == Node::NullPtr and RLINK(p) == Node::NullPtr);

    /* test insertion in empty tree */
    if (root == Node::NullPtr)
      return root = p;

    const Key & key = KEY(p);

    const signed char cmp_result = splay_impl(key);

    if (cmp_result == CmpEqual)
      return nullptr; // item is already in tree

    return __insert(p);
  }

  /** @brief Inserts a node in a top-down splay tree, even if its key is
      already in the tree.

      @param p a pointer to the node to be inserted
      @return the pointer `p`
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note It stays `noexcept` because the splay relinks the tree as it
      compares: a comparison that threw in the middle would leave nodes out
      of the tree.
  */
  Node * insert_dup(Node *p) noexcept
  {
    assert(p != Node::NullPtr);
    assert(LLINK(p) == Node::NullPtr and RLINK(p) == Node::NullPtr);

    /* test insertion in empty tree */
    if (root == Node::NullPtr)
      return root = p;

    splay_impl(KEY(p));

    return __insert(p);
  }

  /** @brief Searches a key in a top-down splay tree.

     @return a pointer to the node containing the key if the key is found;
     nullptr otherwise.
     @param key key to search
     @pre The comparison does not throw; if it does, the program ends
     (`std::terminate()`).
     @note It stays `noexcept` because the splay relinks the tree as it
     compares: a comparison that threw in the middle would leave nodes out
     of the tree.
  */
  Node * search(const Key & key) noexcept
  {
    if (root == Node::NullPtr)
      return nullptr;
      
    const signed char cmp_result = splay_impl(key);

    return cmp_result == CmpEqual ? root : nullptr;
  }

  /** @brief Searches the key of `p` and, if it is not in the tree, inserts
      `p`.

      @param p a pointer to the node to search or insert
      @return a pointer to the node of the tree with the key of `p`, or
      `p` if it was inserted
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note It stays `noexcept` because the splay relinks the tree as it
      compares: a comparison that threw in the middle would leave nodes out
      of the tree.
  */
  Node * search_or_insert(Node *p) noexcept
  {
    if (root == Node::NullPtr)
      return root = p;

    const Key & key = KEY(p);
    const signed char cmp_result = splay_impl(key);
    if (cmp_result == CmpEqual)
      return root;

    return __insert(p);
  }

  /** @brief Remove a key from a top down splay tree.

     Searches a key in a top down splay tree and remove the containing
     the key if this is found.

     @return a pointer to node containing the removed key.
     @param key to search
     @pre The comparison does not throw; if it does, the program ends
     (`std::terminate()`).
     @note It stays `noexcept` because the splay relinks the tree as it
     compares: a comparison that threw in the middle would leave nodes out
     of the tree.
  */
  Node * remove(const Key & key) noexcept
  {
    if (root == Node::NullPtr)
      return nullptr;

    if (const signed char cmp_result = splay_impl(key); cmp_result != CmpEqual)
      return nullptr; /* key not found */

    Node *ret_val = root; /* store node to delete */

    if (LLINK(root) == Node::NullPtr)
      root = RLINK(root);
    else
      {
        Node *p = RLINK(root);

        // The maximum of the left subtree, and not a search of the key:
        // with repeated keys that search stops at a node of the same key,
        // which can have others at its right, and they would be lost
        root = splay_max(LLINK(root));
        RLINK(root) = p;
      }

    ret_val->reset();

    return ret_val;
  }

  /// Get the top-down splay tree's root
  Node *&getRoot() noexcept
  {
    return root;
  }

  [[nodiscard]] bool verify() const { return check_bst(root, cmp); }

  /** Iterator over the nodes.

    This class allows traversing the tree nodes in sorted order according
    to the comparison criteria specified when the tree is instantiated.

   @ingroup Trees
*/
  struct Iterator : public BinNodeInfixIterator<Node>
  {
    /// Default constructor creates an "end" iterator
    Iterator() noexcept = default;
    Iterator(GenTdSplayTree & t) : BinNodeInfixIterator<Node>(t.getRoot()) {}
  };
};


template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Splay_Tree : public GenTdSplayTree<BinNode, Key, Compare>
{
  using Base = GenTdSplayTree<BinNode, Key, Compare>;
  using Base::Base;
};


template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Splay_Tree_Vtl : public GenTdSplayTree<BinNodeVtl, Key, Compare>
{
  using Base = GenTdSplayTree<BinNodeVtl, Key, Compare>;
  using Base::Base;
};


#endif /* TPL_SPLAY_TREE_H */
