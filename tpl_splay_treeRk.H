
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

/** @file tpl_splay_treeRk.H
    @brief Top-down splay tree with rank support.

    This file implements a splay tree with node counts (rank support),
    enabling O(log n) access to the k-th element. The implementation is
    based on Danny Sleator's original splay tree code, adapted to C++
    with extended functionality.

    Original source: http://www.link.cs.cmu.edu/link/ftp-site/splaying/SplayTree.java

    @see Splay_Tree_Rk Convenient typedef.
    @see DynSetSplayTree High-level wrapper with automatic memory management.
    @ingroup Trees
 *  @author Leandro Rabindranath León
*/

# ifndef TPL_SPLAY_TREE_RK_H
# define TPL_SPLAY_TREE_RK_H

# include <cstddef>
# include <type_traits>
# include <utility>
# include <tpl_binNodeXt.H>
# include <ah-errors.H>
# include <ah-concepts.H>

using namespace Aleph;


/** @brief Top-down splay tree with rank support.

    A splay tree is a self-adjusting binary search tree that moves
    recently accessed elements closer to the root. This provides
    amortized O(log n) time complexity for all operations, with
    frequently accessed elements having faster access times.

    This implementation extends the basic splay tree with COUNT fields
    in each node, enabling:
    - O(log n) selection of the k-th smallest element
    - O(log n) rank queries (position of an element)
    - All standard BST operations with amortized O(log n) complexity

    The splay operation brings the accessed node to the root using
    a sequence of zig, zig-zig, and zig-zag rotations. This top-down
    variant performs splaying during the descent, avoiding a second pass.

    @tparam NodeType Template for node type (typically BinNodeXt).
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor for ordering keys.

    @par Complexity (amortized):
    - Search: O(log n)
    - Insert: O(log n)
    - Delete: O(log n)
    - Select k-th: O(log n)
    - Rank query: O(log n)

    @par Example:
    @code
    Splay_Tree_Rk<int> tree;
    tree.insert(new Splay_Tree_Rk<int>::Node(42));
    tree.insert(new Splay_Tree_Rk<int>::Node(17));
    tree.insert(new Splay_Tree_Rk<int>::Node(99));

    // Find 2nd smallest element
    auto node = tree.select(1);  // 0-indexed

    // Get rank of element
    size_t pos = tree.position(KEY(node));
    @endcode

    @note This is a low-level implementation managing raw nodes.
          For automatic memory management, use DynSetSplayTree.
    @note The comparison must not throw: the splay of the operations that
          compare is `noexcept`, and if it throws the program ends
          (`std::terminate()`). A splay relinks the tree as it compares, so
          a comparison that threw in the middle would leave nodes out of
          the tree, in the two trees that the splay sets apart.
    @note No operation builds a key: a splay keeps the two trees that it
          sets apart in two pointers, and not in a header node, and the
          tree has none either. The type of the nodes does build one key by
          default, once in the program: that of `Node::NullPtr`, a static
          node that stands for the empty tree. So `Key` must be default
          constructible, and a default construction that throws then ends
          the program (`std::terminate()`).

    @see Splay_Tree Basic splay tree without rank support.
    @see DynSetSplayTree High-level wrapper.
    @ingroup Trees
*/
template <template <class> class NodeType, typename Key, class Compare>
    requires StrictWeakOrder<Compare, Key>
class GenTdSplayTreeRk
{
public:
  typedef NodeType<Key> Node;

private:
  Node *root;
  Compare cmp;
  static constexpr signed char CmpLess = -1;
  static constexpr signed char CmpEqual = 0;
  static constexpr signed char CmpGreater = 1;

  signed char splay_impl(const Key & key) noexcept
  {
    assert(root != Node::NullPtr); // splay requires non-empty tree

    // The two trees that a splay sets apart as it goes down: that of the
    // nodes that go before `key` and that of those that go after it. `l`
    // and `r` are where the next node of each one hangs: its root, and
    // then the right link of the last node of the first, and the left link
    // of the last node of the second. A header node held the two roots in
    // its links, with a key that nothing read. The roots take no initial
    // value: each one is written through `l` or `r`, by the first node of
    // its tree or by the reassembling, before it is read
    Node * before;
    Node * after;
    Node ** l = &before;
    Node ** r = &after;
    Node * t = root;

    size_t l_size = 0;
    size_t r_size = 0;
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
                t = rotate_to_right_xt(t);
                if (LLINK(t) == Node::NullPtr) [[unlikely]]
                  break;
              }

            *r = t;
            r = &LLINK(t);
            r_size += 1 + COUNT(RLINK(t));
            t = LLINK(t);
          }
        else if (cmp(tk, key))  // tk < key: go right
          {
            cmp_result = CmpGreater;
            if (RLINK(t) == Node::NullPtr) [[unlikely]]
              break;

            if (cmp(KEY(RLINK(t)), key))  // zig-zig case
              {
                t = rotate_to_left_xt(t);
                if (RLINK(t) == Node::NullPtr) [[unlikely]]
                  break;
              }

            *l = t;
            l = &RLINK(t);
            l_size += 1 + COUNT(LLINK(t));
            t = RLINK(t);
          }
        else [[unlikely]]  // key == tk: found
          {
            cmp_result = CmpEqual;
            break;
          }
      }

    l_size += COUNT(LLINK(t));
    r_size += COUNT(RLINK(t));
    COUNT(t) = l_size + r_size + 1;

    // Reassembling of the subtrees in one with t as its root. Each link of
    // t takes its tree before the other subtree is moved, as in
    // splay_impl() of tpl_splay_tree.H, so that the two stores are not
    // joined into one of 16 bytes
    *l = LLINK(t);
    LLINK(t) = before;
    *r = RLINK(t);
    RLINK(t) = after;

    for (Node * y = LLINK(t); y != Node::NullPtr; y = RLINK(y))
      {
        COUNT(y) = l_size;
        l_size -= 1 + COUNT(LLINK(y));
      }

    for (Node * y = RLINK(t); y != Node::NullPtr; y = LLINK(y))
      {
        COUNT(y) = r_size;
        r_size -= 1 + COUNT(RLINK(y));
      }

    root = t;

    return cmp_result;
  }

public:
  /// The key type stored in the node
  typedef Key key_type;

  /// Returns a reference to the comparison functor
  Compare &key_comp() { return cmp; }

  /// @brief See `key_comp()`.
  Compare &get_compare() { return key_comp(); }

  /** @brief Search `key` within the tree and splay that node; if `key` is
      not found, the last node of the search is splayed.

      @param[in] key the key to search
      @warning The tree must not be empty. All public methods check for
      empty tree before calling splay().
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
   *         default.
   *
   *  It is a constructor apart from the one that takes the comparison,
   *  and not a default argument of that one: GCC and Clang do not count
   *  a default argument in the `noexcept` of the implicit default
   *  constructor of a tree that inherits these, and what the
   *  construction of the comparison threw would end the program there.
   *
   *  @throws What the default construction of the comparison throws, and
   *          nothing else: this tree has no header node, so that it
   *          builds no key.
   */
  GenTdSplayTreeRk() noexcept(std::is_nothrow_default_constructible_v<Compare>)
    : root(Node::NullPtr), cmp()
  {
    // Empty
  }

  /** @brief Builds an empty tree with the comparison criteria `__cmp`.
   *
   *  @param[in] __cmp The comparison criteria, which is copied.
   *  @throws What the copy of `__cmp` throws, and nothing else: a copy
   *          from a `Compare` that is not const, which a comparison may
   *          have apart from the one from a const one.
   */
  GenTdSplayTreeRk(Compare __cmp)
    noexcept(std::is_nothrow_constructible_v<Compare, Compare &>)
    : root(Node::NullPtr), cmp(__cmp)
  {
    // Empty
  }

  /** @brief Not copyable: the tree does not own its nodes, and a copy
   *         would hold the same ones.
   *
   *  The copy that the compiler wrote left two trees with the same root,
   *  each of which splayed the nodes of the other, and `std::move()` of a
   *  tree copied it too. Move the tree, which leaves the other one empty,
   *  or copy its nodes (`copyRec()`).
   */
  GenTdSplayTreeRk(const GenTdSplayTreeRk &) = delete;

  /// Not copyable, for the same reason as the copy constructor.
  GenTdSplayTreeRk & operator = (const GenTdSplayTreeRk &) = delete;

  /** @brief Takes the nodes and the comparison criteria of `tree`, which
   *         is left empty and can take nodes again.
   *
   *  This tree has no header node: it builds no key.
   *
   *  @param[in,out] tree The tree to move from. It keeps its comparison
   *                 criteria, which are copied: from a const one, or from
   *                 one that is not const, if they have only that copy.
   *                 Criteria that cannot be copied are moved, and `tree`
   *                 keeps criteria that were moved from.
   *  @throws What the copy of the comparison criteria throws, or their move
   *          if they cannot be copied; then `tree` keeps its nodes. Nothing
   *          when it is `noexcept`.
   */
  GenTdSplayTreeRk(GenTdSplayTreeRk && tree)
    noexcept(bin_node_detail::nothrow_compare_taken_v<Compare>)
    : root(Node::NullPtr), cmp(bin_node_detail::compare_to_take(tree.cmp))
  {
    root = tree.root;
    tree.root = Node::NullPtr;
  }

  /** @brief Exchange in O(1) the nodes and the comparison criteria of this
   *         tree and another.
   *  @param[in,out] tree the tree to exchange with.
   *  @throw what swapping the comparison criteria throws. They go first,
   *         so that, if that swap throws, nothing else is exchanged.
   */
  void swap(GenTdSplayTreeRk & tree) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // the swap that the specification evaluates: that of Compare found by
    // its arguments, else std::swap(); first, since it may throw
    using std::swap;
    swap(cmp, tree.cmp);
    std::swap(root, tree.root);
  }

  /** @brief Exchanges this tree with another, which is left with the
   *         nodes and the comparison criteria that this one had.
   *
   *  The tree does not own its nodes: those of this tree are not freed,
   *  and go to `tree`, as in swap(). The assignment that the compiler
   *  wrote copied the root, and left the two trees with the same nodes.
   *
   *  @param[in,out] tree The tree to move from.
   *  @return `*this`.
   *  @throw What swapping the comparison criteria throws; then nothing
   *         is exchanged.
   */
  GenTdSplayTreeRk & operator = (GenTdSplayTreeRk && tree) noexcept(noexcept(swap(tree)))
  {
    swap(tree);
    return *this;
  }

  /// Destructor
  virtual ~GenTdSplayTreeRk()
  { /* empty */
  }

private:
  Node * __insert(Node *p)
  {
    COUNT(p) = COUNT(root) + 1;
    const Key & pk = KEY(p);
    const Key & rk = KEY(root);
    if (cmp(pk, rk))
      {
        COUNT(root) -= COUNT(LLINK(root));
        LLINK(p) = LLINK(root);
        RLINK(p) = root;
        LLINK(root) = Node::NullPtr;
      }
    else
      {
        COUNT(root) -= COUNT(RLINK(root));
        RLINK(p) = RLINK(root);
        LLINK(p) = root;
        RLINK(root) = Node::NullPtr;
      }

    return root = p; // inserted node become root
  }

public:
  /** @brief Inserts a node in a top down splay tree.

      @return a pointer to the inserted node if node is not found in tree;
      nullptr otherwise.
      @param p a pointer to the node to be inserted
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`), since the splay is `noexcept`: it relinks the
      tree as it compares.
  */
  Node * insert(Node *p)
  {
    assert(p != Node::NullPtr);
    assert(COUNT(p) == 1);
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

  /** @brief Inserts a node in a top down splay tree, even if its key is
      already in the tree.

      @param p a pointer to the node to be inserted
      @return the pointer `p`
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`), since the splay is `noexcept`: it relinks the
      tree as it compares.
  */
  Node * insert_dup(Node *p)
  {
    assert(p != Node::NullPtr);
    assert(LLINK(p) == Node::NullPtr and RLINK(p) == Node::NullPtr);

    /* test insertion in empty tree */
    if (root == Node::NullPtr)
      return root = p;

    splay_impl(KEY(p));

    return __insert(p);
  }

  /** @brief Searches a key in a top down splay tree.

     @return a pointer to the node containing the key if the key is found;
     nullptr otherwise.
     @param key key to search
     @pre The comparison does not throw; if it does, the program ends
     (`std::terminate()`), since the splay is `noexcept`: it relinks the
     tree as it compares.
  */
  Node * search(const Key & key)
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
      (`std::terminate()`), since the splay is `noexcept`: it relinks the
      tree as it compares.
  */
  Node * search_or_insert(Node *p)
  {
    if (root == Node::NullPtr)
      return root = p;

    const Key & key = KEY(p);
    const signed char cmp_result = splay_impl(key);
    if (cmp_result == CmpEqual)
      return root;

    return __insert(p);
  }

private:
  /** Splay the maximum element to the root.

      Uses the same zig-zig and zig rotations as standard splay to maintain
      the amortized O(log n) guarantee. Unlike splay(key), this function
      always brings the actual maximum to the root, which is needed for
      correct behavior when there are duplicate keys.

      @param r root of the subtree
      @return the new root (the maximum element)
   */
  Node * splay_max(Node * r) noexcept
  {
    if (r == Node::NullPtr || RLINK(r) == Node::NullPtr)
      return r;

    Node * before;  // the nodes left behind, as in splay_impl()
    Node ** l = &before;
    Node * t = r;

    size_t l_size = 0;

    // Always go right to find maximum
    while (RLINK(t) != Node::NullPtr)
      {
        // Zig-zig: if grandchild exists on the right, rotate twice
        if (RLINK(RLINK(t)) != Node::NullPtr)
          {
            t = rotate_to_left_xt(t);
            if (RLINK(t) == Node::NullPtr)
              break;
          }

        // Link left: t hangs after the last node left behind
        *l = t;
        l = &RLINK(t);
        l_size += 1 + COUNT(LLINK(t));
        t = RLINK(t);
      }

    // Reassemble
    l_size += COUNT(LLINK(t));
    COUNT(t) = l_size + 1;

    *l = LLINK(t);
    LLINK(t) = before;

    // Recompute counts along the left spine
    for (Node * y = LLINK(t); y != Node::NullPtr; y = RLINK(y))
      {
        COUNT(y) = l_size;
        l_size -= 1 + COUNT(LLINK(y));
      }

    return t;
  }

public:
  /** @brief Remove a key from a top-down splay tree.

     Searches a key in a top-down splay tree and remove the containing
     the key if this is found.

     @return a pointer to node containing the removed key.
     @param key to search
     @pre The comparison does not throw; if it does, the program ends
     (`std::terminate()`), since the splay is `noexcept`: it relinks the
     tree as it compares.
  */
  Node * remove(const Key & key)
  {
    if (root == Node::NullPtr)
      return nullptr;

    const signed char cmp_result = splay_impl(key);
    if (cmp_result != CmpEqual)
      return nullptr; /* key not found */

    Node *ret_val = root; /* store node to delete */

    if (LLINK(root) == Node::NullPtr)
      root = RLINK(root);
    else if (RLINK(root) == Node::NullPtr)
      root = LLINK(root);
    else
      {
        Node *right_subtree = RLINK(root);

        // Splay the maximum of left subtree to become root.
        // We use splay_max() instead of splay(key) because splay(key) can
        // bring a duplicate that is not the actual maximum, corrupting counts.
        // splay_max() uses proper zig-zig rotations to maintain O(log n) amortized.
        root = splay_max(LLINK(root));

        // The new root has no right child (it was the maximum)
        // Connect the right subtree
        RLINK(root) = right_subtree;
        COUNT(root) = COUNT(LLINK(root)) + 1 + COUNT(right_subtree);
      }

    ret_val->reset();

    return ret_val;
  }

  /// Get the top-down splay tree's root
  Node *&getRoot()
  {
    return root;
  }

  bool verify() const { return check_rank_tree(root) and check_bst(root, cmp); }

  /// Returns the number of nodes stored in the tree.
  size_t size() const
  {
    return COUNT(root);
  }

  /// Returns true if the tree is empty.
  bool is_empty() const
  {
    return root == Node::NullPtr;
  }

  /** Returns the inorder (sorted) position of key.

      `position(key)` searches in the extended splay tree for key (which
      takes \f$O(\lg n)\f$ time) and returns the inorder position of the
      node that contains the key.

      @param[in] key key to search and whose inorder position is requested.
      @return a pair containing the inorder position of key within the
      ordered set together with the node if the key is found in the tree;
      otherwise it returns -1 and the node is unspecified.
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`), since the splay is `noexcept`: it relinks the
      tree as it compares.
      @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
      Windows, where a `long` has 32: see
      @ref ranked_tree_positions "the type of the positions".
   */
  std::pair<std::ptrdiff_t, Node *> position(const Key & key)
  {
    if (root == Node::NullPtr)
      return {-1, nullptr};

    const signed char cmp_result = splay_impl(key);
    if (cmp_result == CmpEqual)
      return {static_cast<std::ptrdiff_t>(COUNT(LLINK(root))), root};

    return {-1, nullptr};
  }

  /** Returns the inorder (sorted) position of key.

      `find_position(key)` searches in the extended splay tree for key
      (which takes \f$O(\lg n)\f$ time) and returns the inorder position
      of the node that contains the key together with the node. If the
      key is not in the tree, `find_position(key)` returns the position
      where it would be if key belonged to the tree.

      The return value is a `pair<std::ptrdiff_t, Node*>`. The first component is
      the inorder position and the second is the node.

      If key is not found in the tree, three cases can be distinguished:
      -# If key is smaller than the minimum key in the tree, then `first`
         is -1 and `second` is the node containing the minimum key.
      -# If key is greater than the maximum key in the tree, then `first`
         is COUNT(root) (number of nodes in the tree) and `second` is the
         node containing the maximum key.
      -# In any other case, `first` is the position that key would have in
         the tree, the number of keys less than key, and `second` is the
         node at that position, the first one whose key is greater than
         key.

      On an empty tree, `first` is -1 and `second` is `nullptr`.

      @param[in] key key to search and whose inorder position is requested.
      @return a pair with the inorder position of key, or the one that it
      would have, and the node, as above.
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`), since the splay is `noexcept`: it relinks the
      tree as it compares.
      @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
      Windows, where a `long` has 32: see
      @ref ranked_tree_positions "the type of the positions".
   */
  std::pair<std::ptrdiff_t, Node *> find_position(const Key & key)
  {
    if (root == Node::NullPtr)
      return {-1, nullptr};

    const signed char cmp_result = splay_impl(key);
    const auto pos = static_cast<std::ptrdiff_t>(COUNT(LLINK(root)));
    if (cmp_result == CmpEqual)
      return {pos, root};

    // key is not in the tree, and the splay left at the root one of the
    // two nodes next to its gap. If it is the one after it, the keys
    // before the root are those less than key
    if (cmp_result == CmpLess)
      return {pos == 0 ? -1 : pos, root}; // -1 if less than every key

    // The root is the one before the gap, and the one after it is the
    // first node of the right subtree. The splay has just built the left
    // spine of that subtree with nodes that it went through, so that the
    // walk down the spine costs no more than the splay
    Node * next = RLINK(root);
    if (next == Node::NullPtr) // greater than every key
      return {pos + 1, root};
    while (LLINK(next) != Node::NullPtr)
      next = LLINK(next);
    return {pos + 1, next};
  }

  /** Returns the node whose inorder position in the extended tree is i.

      `select(i)` returns the node in the extended splay tree whose
      inorder position is i.

      @param[in] i inorder position to select.
      @return pointer to the node corresponding to inorder position i.
      @throw out_of_range if i is greater than or equal to the number of
      nodes in the tree.
  */
  Node * select(const size_t & i)
  {
    return Aleph::select(root, i);
  }

  /** Inorder iterator over the nodes of the extended splay tree.

      It visits the nodes in the order of the comparison of the tree, each
      one once, also those whose keys are equivalent.

      The iterator keeps its node and the inorder position of it. The next
      node is the first one of the right branch of its node, if it has
      one; otherwise the iterator reaches it from the root by its position,
      with the counts of the nodes. It does not splay: it does not change
      the tree, and a search between two steps, which does change the shape
      of the tree, does not disturb the traversal. From the root, a step
      takes time proportional to the depth of the node that it reaches,
      which in a splay tree is not bounded by the logarithm of the number
      of nodes: the whole traversal of a tree built from keys in ascending
      order takes quadratic time.

      An insertion or a removal invalidates the iterator.

      @ingroup Trees
   */
  class Iterator
  {
    GenTdSplayTreeRk *tree_ptr = nullptr;
    Node *curr = Node::NullPtr;
    size_t pos = 0;

    // The number of nodes of the tree; 0 if the iterator has no tree
    size_t num_nodes() const noexcept
    {
      return tree_ptr == nullptr ? 0 : COUNT(tree_ptr->root);
    }

    // The node at the inorder position `i`, or NullPtr if there is none
    Node * node_at(const size_t i) const noexcept
    {
      return i < num_nodes() ? Aleph::select_ne(tree_ptr->root, i) :
        Node::NullPtr;
    }

  public:
    /// An iterator without a tree: it has no current node.
    Iterator() = default;

    /** Initialize an iterator on the first node of the tree, in inorder.

        @param[in] tree the tree to traverse.
     */
    Iterator(GenTdSplayTreeRk & tree) noexcept
      : tree_ptr(&tree), curr(node_at(0)), pos(0)
    {
      // empty
    }

    /// Return `true` if the iterator has a current node.
    bool has_curr() const noexcept { return curr != Node::NullPtr; }

    /** Return the current node.

        @return the current node.
        @throws std::overflow_error if there is no current node.
     */
    Node * get_curr() const
    {
      ah_overflow_error_if(curr == Node::NullPtr)
          << "Iterator is at end";
      return curr;
    }

    /// Return the current node, or `Node::NullPtr` if there is none,
    /// without the check of get_curr().
    Node * get_curr_ne() const noexcept { return curr; }

    /** Move the iterator to the next node, in inorder.

        @throws std::overflow_error if there is no current node.
     */
    void next()
    {
      ah_overflow_error_if(curr == Node::NullPtr)
          << "Iterator is at end";
      next_ne();
    }

    /// Move the iterator to the next node, in inorder, without the check
    /// of next(). Past the last node, and where there was no current node,
    /// there is no current node.
    void next_ne() noexcept
    {
      ++pos;
      if (curr == Node::NullPtr or RLINK(curr) == Node::NullPtr)
        {
          curr = node_at(pos);
          return;
        }

      curr = RLINK(curr);
      while (LLINK(curr) != Node::NullPtr)
        curr = LLINK(curr);
    }

    /// Return the inorder position of the iterator; without current node,
    /// a position that no node has.
    size_t get_pos() const noexcept { return pos; }

    /// Put the iterator on the first node, in inorder.
    void reset_first() noexcept
    {
      pos = 0;
      curr = node_at(0);
    }

    /// Put the iterator on the last node, in inorder.
    void reset_last() noexcept
    {
      const size_t n = num_nodes();
      pos = n == 0 ? 0 : n - 1;
      curr = node_at(pos);
    }

    /// Put the iterator past the last node, without current node.
    void end() noexcept
    {
      pos = num_nodes();
      curr = Node::NullPtr;
    }
  };
};


template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Splay_Tree_Rk : public GenTdSplayTreeRk<BinNodeXt, Key, Compare>
{
  using Base = GenTdSplayTreeRk<BinNodeXt, Key, Compare>;
  using Base::Base;
};


template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Splay_Tree_Rk_Vtl : public GenTdSplayTreeRk<BinNodeXtVtl, Key, Compare>
{
  using Base = GenTdSplayTreeRk<BinNodeXtVtl, Key, Compare>;
  using Base::Base;
};


#endif /* TPL_SPLAY_TREE_RK_H */
