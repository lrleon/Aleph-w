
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


/** @file tpl_binTree.H
 *  @brief Generic unbalanced binary search tree.
 *
 *  Basic BST without balancing. Use for educational purposes or when
 *  data is known to be randomly ordered. For general use, prefer
 *  balanced trees like AVL or Red-Black.
 *
 *  ## Complexity
 *  - Average: O(log n) for balanced input
 *  - Worst: O(n) for sorted input
 *
 *  @see tpl_avl.H AVL tree (balanced)
 *  @see tpl_rb_tree.H Red-Black tree (balanced)
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_BINTREE_H
# define TPL_BINTREE_H

# include <utility>

# include <tpl_binTreeOps.H>
# include <ah-concepts.H>

using namespace Aleph;

namespace Aleph {

    /** @brief Simple (unbalanced) binary search tree.

        GenBinTree implements a basic binary search tree without any balancing
        operations. The tree's performance depends entirely on the insertion order
        of keys.

        @par Performance Characteristics:
        - **Random insertion order** + **few deletions**: Operations trend toward
          O(log n) due to probabilistic balance. This is often the best choice
          for simplicity when insertion order is naturally random.
        - **Many deletions**: Performance degrades to approximately O(√n) as
          the tree becomes less balanced over time.
        - **Sequential insertion order**: Worst case O(n) - tree degenerates
          into a linked list. **Do not use** if insertion order is not random.

        @par When to Use:
        ✓ Insertion order is random or randomized
        ✓ Few deletions relative to insertions
        ✓ Simplicity and minimal overhead are priorities
        ✓ Testing/benchmarking against balanced trees

        @par When NOT to Use:
        ✗ Cannot guarantee random insertion order
        ✗ Frequent deletions
        ✗ Need guaranteed O(log n) worst-case performance
        ✗ Production code with adversarial inputs

        **WARNING**: If you cannot ensure random insertion order, use a
        balanced tree (Avl_Tree, Rb_Tree, Treap, etc.) instead.

        @tparam NodeType Node template (BinNode or BinNodeVtl).
        @tparam Key The type of keys stored in the tree.
        @tparam Compare Comparison functor for ordering keys.

        @par Complexity (assuming random insertion order):
        - Search: O(log n) expected, O(n) worst case
        - Insert: O(log n) expected, O(n) worst case
        - Delete: O(log n) expected, O(n) worst case
        - Space: O(n) - minimal overhead

        @par Example:
        @code
        BinTree<int> tree;

        // Insert in random order (GOOD)
        std::vector<int> keys = {50, 25, 75, 10, 30, 60, 90};
        std::shuffle(keys.begin(), keys.end(), rng);
        for (int k : keys)
          tree.insert(new BinTree<int>::Node(k));

        // Search
        auto node = tree.search(30);

        // Remove
        auto removed = tree.remove(25);
        delete removed;

        // BAD: Sequential insertion (creates linked list)
        // for (int i = 0; i < 1000; ++i)
        //   tree.insert(new BinTree<int>::Node(i));  // O(n²) total time!
        @endcode

        @note This is a low-level implementation managing raw nodes.
              For automatic memory management, use DynSetBinTree.
        @note No balancing overhead - fastest when insertion order is favorable.
        @note Use as a baseline for benchmarking balanced tree implementations.

        @see BinTree Convenient typedef for BinTree<Key, Compare>.
        @see Avl_Tree Balanced alternative with O(log n) worst-case guarantee.
        @see Treap Randomized alternative with O(log n) expected (simpler than AVL).
        @see DynSetBinTree High-level wrapper with automatic memory management.
        @ingroup Trees
     */
  template <template <typename> class NodeType, typename Key, class Compare>
    requires StrictWeakOrder<Compare, Key>
class GenBinTree
{
public:

  using Node = NodeType<Key>; /// The node

private:

  Node      headNode;
  Node  *   head;
  Node *&   root;
  Compare   cmp;

  template <class Inserter>
  static void move_all(Node *& src, Inserter inserter) noexcept
  {
    auto rec = [&] (auto && self, Node * n) noexcept -> void
    {
      if (n == Node::NullPtr)
        return;

      Node * l = LLINK(n);
      Node * r = RLINK(n);
      n->reset();
      inserter(n);
      self(self, l);
      self(self, r);
    };

    Node * n = src;
    src = Node::NullPtr;
    rec(rec, n);
  }

public:

  GenBinTree(const GenBinTree & ) = delete;

  GenBinTree & operator = (const GenBinTree &) = delete;

  /** @brief Swaps in constant time the nodes and the comparison criteria
      of `this` and `tree`.

      @param[in,out] tree the tree to swap with.
      @throws what the swap of the comparison criteria throws, which goes
      first: then the nodes stay where they were.
  */
  void swap(GenBinTree & tree) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // The comparison first: if its swap throws, the nodes stay where
    // they were
    std::swap(cmp, tree.cmp);
    std::swap(root, tree.root);
  }

  /// return the comparison criteria
  Compare & key_comp() noexcept { return cmp; }

      /// @brief See `key_comp()`.
  Compare & get_compare() noexcept { return key_comp(); }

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
  GenBinTree()
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_default_constructible_v<Compare> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : GenBinTree(Compare())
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
  GenBinTree(Compare _cmp)
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : head(&headNode), root(headNode.getR()), cmp(_cmp)
  {
    // empty
  }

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
  GenBinTree(GenBinTree && tree)
    noexcept(bin_node_detail::nothrow_header_from_v<Node> and
             bin_node_detail::nothrow_compare_taken_v<Compare>)
    : headNode(bin_node_detail::header_from(tree.headNode)),
      head(&headNode), root(headNode.getR()),
      cmp(bin_node_detail::compare_to_take(tree.cmp))
  {
    root = tree.root;
    tree.root = Node::NullPtr;
  }

    /** @brief Search a key.

        @param[in] key to be searched
        @return a pointer to the containing key if this was found;
        otherwise `nullptr`
        @throws anything that the comparison or its copy throws; the search
        does not modify the tree, so it is left as it was.
        @note It is `noexcept` only if the comparison and its copy cannot
        throw, so that what it throws reaches the caller.
    */
  Node * search(const Key & key) const
    noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    return BinTree_Operation<Node, Compare>(cmp).search(root, key);
  }

  virtual ~GenBinTree() = default;

  /// Return `true` if the tree is a consistent (correct) binary search tree
  bool verify() const { return check_bst<Node, Compare>(root, cmp); }

    /// Return the root of tree
  Node *& getRoot() noexcept { return root; }

    /// Return the root of tree
  Node * getRoot() const noexcept { return root; }

  /// @brief See `verify()`.
  bool verifyBin() const { return check_bst<Node, Compare>(root, cmp); } 

      /** @brief Insert a node in the tree

          @param[in] p pointer to the node to insert
          @return if `p->get_key()` is not in the tree, then the pointer
          `p` is returned (it was inserted); otherwise, `nullptr`
          is returned 
          @throws anything that the comparison or its copy throws; `p` is
          linked only after the last comparison, so the tree is left as it
          was.
          @note It is `noexcept` only if the comparison and its copy cannot
          throw, so that what it throws reaches the caller.
       */
  Node * insert(Node *p) noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    return BinTree_Operation<Node, Compare>(cmp).insert(root, p);
  }

      /** @brief Insert a node in the tree.

	  This method does not fail. It always inserts.

          @param[in] p pointer to the node to insert
          @return the `p` pointer
          @throws anything that the comparison or its copy throws; `p` is
          linked only after the last comparison, so the tree is left as it
          was.
          @note It is `noexcept` only if the comparison and its copy cannot
          throw, so that what it throws reaches the caller.
       */
  Node * insert_dup(Node *p) noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    return BinTree_Operation<Node, Compare>(cmp).insert_dup(root, p);
  }

      /** @brief Search or insert a key.

          `search_or_insert(p)` searches in the tree the key
          `KEY(p)`. If this key is found, then a pointer to the node
          containing it is returned. Otherwise, `p` is inserted.

          @param[in] p node containing a key to be searched and
          eventually inserted
          @return if the key contained in `p` is found, then a pointer
          to the containing key in the tree is returned. Otherwise, `p`
          is inserted and returned
          @throws anything that the comparison or its copy throws; `p` is
          linked only after the last comparison, so the tree is left as it
          was.
          @note It is `noexcept` only if the comparison and its copy cannot
          throw, so that what it throws reaches the caller.
       */
  Node * search_or_insert(Node *p)
    noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    return BinTree_Operation<Node, Compare>(cmp).search_or_insert(root, p);
  }

  /** @brief Split the tree according to a key

      `split(key, l, r)` splits the tree according to `key`. That is, if
      key is not present in the tree, then the tree is split in two
      trees `l` which contains the key lesser than `key` and `r` which
      contains the keys greater than `key`. If `key` is found in the
      tree, then the split is not done

      @param[in] key for splitting
      @param[out] l resulting tree with the keys lesser than `key`
      @param[out] r resulting tree with the keys greater than `key`
      @return true if the tree was split. `false` otherwise
      @throws anything that the comparison or its copy throws; every
      comparison comes before the first change, so the three trees are left
      as they were.
      @note It is `noexcept` only if the comparison and its copy cannot
      throw, so that what it throws reaches the caller.
  */
  bool split(const Key & key, GenBinTree & l, GenBinTree & r)
    noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    return BinTree_Operation<Node, Compare>(cmp).
      split_key_rec(root, key, l.root, r.root);
  }

  /** @brief Split the tree according to a key that could be in the tree

      `split_dup(key, l, r)` splits the tree according to `key` in two
      trees `l` which contains the key lesser than `key` and `r` which
      contains the keys greater or equal than `key`. 

      @param[in] key for splitting
      @param[out] l resulting tree with the keys lesser than `key`
      @param[out] r resulting tree with the keys greater or equal than `key`
      @throws anything that the comparison throws; every comparison comes
      before the first change, so the three trees are left as they were.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  void split_dup(const Key & key, GenBinTree & l, GenBinTree & r)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    Aleph::split_key_dup_rec<Node, Compare>(root, key, l.root, r.root, cmp);
  }

  /** @brief Remove a key from the tree

      @param[in] key to remove
      @return a valid pointer to the removed node if `key` was found
      in the tree, `nullptr` otherwise
      @throws anything that the comparison or its copy throws; the node is
      unlinked only after the last comparison, so the tree is left as it
      was.
      @note It is `noexcept` only if the comparison and its copy cannot
      throw, so that what it throws reaches the caller.
  */
  Node * remove(const Key & key) noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    return BinTree_Operation<Node, Compare>(cmp).remove(root, key);
  }

      /** @brief Join `tree` with `this`. Duplicated keys of `tree` are put
	  in `dup` parameter.

          @param[in,out] tree to join with `this`
          @param[in,out] dup tree where the duplicated key belonging to
          `tree` are put, also those that `dup` already has.
          @pre The comparison does not throw; if it does, the program ends
          (`std::terminate()`).
          @note It stays `noexcept` because it moves the nodes one by one:
          a comparison that threw in the middle would leave nodes out of
          every tree.
       */
  void join(GenBinTree & tree, GenBinTree & dup) noexcept
  {
    auto op = BinTree_Operation<Node, Compare>(cmp);
    move_all(tree.root, [&] (Node * n) noexcept
             {
               if (op.insert(root, n) == Node::NullPtr)
                 op.insert_dup(dup.root, n);
             });
  }

  /** @brief Join `this` with `t` independently of the presence of
      duplicated keys

      `join(t)` produces a random tree result of join of `this` and
      `t`. The resulting tree is stored in `this`.

      @param[in] t tree to join with `this`
      keys are inserted
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note It stays `noexcept` because it moves the nodes one by one: a
      comparison that threw in the middle would leave nodes out of every
      tree.
  */
  void join_dup(GenBinTree & t) noexcept
  {
    auto op = BinTree_Operation<Node, Compare>(cmp);
    move_all(t.root, [&] (Node * n) noexcept { op.insert_dup(root, n); });
  }

  /** Join exclusive of `this` with `t`

      Exclusive means that all the keys of `this` are lesser than all
      the keys of `t`. This knowledge allows a more effcient way for
      joining that when the keys ranks are overlapped. However, use very
      carefully because the algorithm does not perform any check and the
      result would be incorrect.

      @param[in] t tree to exclusively join with `this`
      keys are inserted
  */
  void join_exclusive(GenBinTree & t) noexcept
  {
    root = Aleph::join_exclusive<Node>(root, t.root);
    t.root = Node::NullPtr;
  }

  /** Iterator on nodes of the tree.

      The visit order is inorder.

     @ingroup Trees
  */
  struct Iterator : public BinNodeInfixIterator<Node>
  {
    /// Default constructor creates an "end" iterator
    Iterator() noexcept = default;
    Iterator(GenBinTree & tree) : BinNodeInfixIterator<Node>(tree.getRoot()) {}
    Iterator(const GenBinTree & tree)
      : BinNodeInfixIterator<Node>(tree.getRoot()) {}
  };
};

    /** Binary search tree with nodes without virtual destructors,

        @see GenBinTree BinTreeVtl DynBinTree

        @ingroup Trees
     */
    template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct BinTree : public GenBinTree<BinNode, Key, Compare>
{
  using Base = GenBinTree<BinNode, Key, Compare>;
  using Base::Base;
};


    /** Binary search tree with nodes with virtual destructors,

        @see GenBinTree BinTreeVtl DynBinTree

        @ingroup Trees
     */
    template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct BinTreeVtl : public GenBinTree<BinNodeVtl, Key, Compare>
{
  using Base = GenBinTree<BinNodeVtl, Key, Compare>;
  using Base::Base;
};


} // end namespace Aleph
# endif /* TPL_BINTREE_H */

