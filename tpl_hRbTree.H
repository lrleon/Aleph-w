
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


/** @file tpl_hRbTree.H
    @brief Hybrid top-down/bottom-up red-black tree implementation.
    
    This file implements a red-black tree that uses:
    - Top-down insertion with proactive color flipping (like Sedgewick's approach)
    - Bottom-up deletion with stack-based ancestor tracking
    
    This hybrid approach combines the benefits of both strategies:
    - Single-pass insertion (no backtracking)
    - Efficient deletion with stack for ancestor access
*/

# ifndef TPL_HTDRBTREE_H
# define TPL_HTDRBTREE_H

# include <tpl_binNode.H>
# include <tpl_binNodeUtils.H>
# include <tpl_arrayStack.H>
# include <rbNode.H>
# include <tpl_balancedTree.H>
# include <ah-concepts.H>

namespace Aleph
{

/** @brief Hybrid top-down/bottom-up red-black tree.
    
    This class implements a self-balancing binary search tree using
    the red-black tree algorithm with a hybrid approach:
    
    - **Insertion**: Top-down with proactive color flipping. As we descend
      to find the insertion point, we preemptively flip colors of nodes
      with two red children. This ensures the tree remains balanced with
      at most one rotation after insertion.
    
    - **Deletion**: Bottom-up using a stack to track ancestors. After
      removing a node, we fix any violations by walking back up the path.
    
    @par Complexity:
    - All operations (insert, remove, search): O(log n)
    - Space: O(n) + O(log n) stack for deletion
    
    If the nodes have a counter (RbNodeRk), the tree also keeps it: see
    HtdRbTreeRk, which adds the operations by position.

    @tparam NodeType Node template (typically RbNode or RbNodeVtl)
    @tparam Key The type of keys stored in the tree
    @tparam Compare Comparison functor (default: Aleph::less<Key>)
    
    @ingroup Trees
    @author Leandro Rabindranath León
*/
  template <template <class> class NodeType, class Key, class Compare>
    requires StrictWeakOrder<Compare, Key>
  class Gen_HtdRbTree
  {
  public:
    /// Color type for red-black nodes
    using Color = unsigned char;

    /// The node type used by this tree
    using Node = NodeType<Key>;

    /// The type of the comparison
    using compare_type = Compare;

  protected:
    Node headNode;        ///< Auxiliary node, parent of root
    Node headParent;      ///< Auxiliary node, grandparent of root

    Node *head;           ///< Pointer to head node
    Node *fHead;          ///< Pointer to head's parent
    Node *& root;         ///< Reference to root (right child of head)

    Compare cmp;          ///< Comparison functor

  private:
    Balanced_Tree_Size<Node> num_nodes; ///< Number of nodes in tree

    /// Inserts in a tree that is not empty; `nullptr` if `Unique` and the
    /// key is already there. See rb_insert_from_top().
    template <bool Unique>
    Node * insert_from_top(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
    {
      Node *q = rb_insert_from_top<Unique>(root, head, fHead, p, cmp);
      if (q != nullptr)
        ++num_nodes;
      return q;
    }

  public:
    /// The key type stored in nodes
    using key_type = Key;

    /// Returns a reference to the comparison functor
    Compare & key_comp() noexcept { return cmp; }
    
    /// \overload key_comp() const
    const Compare & key_comp() const noexcept { return cmp; }

    /// Alias for key_comp()
    Compare & get_compare() noexcept { return cmp; }
    
    /// \overload get_compare() const
    [[nodiscard]] constexpr const Compare & get_compare() const noexcept { return cmp; }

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
    Gen_HtdRbTree()
      noexcept(std::is_nothrow_default_constructible_v<Node> and
               std::is_nothrow_default_constructible_v<Compare> and
               std::is_nothrow_constructible_v<Compare, Compare &>)
      : Gen_HtdRbTree(Compare())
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
    Gen_HtdRbTree(Compare __cmp)
      noexcept(std::is_nothrow_default_constructible_v<Node> and
               std::is_nothrow_constructible_v<Compare, Compare &>)
      : head(&headNode),
        fHead(&headParent),
        root(headNode.getR()),
        cmp(__cmp)
    {
      RLINK(fHead) = head;
      COLOR(Node::NullPtr) = BLACK;
      COLOR(head) = BLACK;
      COLOR(fHead) = BLACK;
    }

    /** @brief Swaps in constant time the nodes and the comparison criteria
        of `this` and `tree`.

        @param[in,out] tree the tree to swap with.
        @throws what the swap of the comparison criteria throws, which goes
        first: then the nodes stay where they were.
    */
    void swap(Gen_HtdRbTree & tree) noexcept(std::is_nothrow_swappable_v<Compare>)
    {
      // The comparison first: if its swap throws, the nodes stay where
      // they were
      std::swap(cmp, tree.cmp);
      std::swap(root, tree.root);
      std::swap(num_nodes, tree.num_nodes);
    }

    /** @brief Takes the nodes and the comparison criteria of `tree`, which
        is left empty and can take nodes again.

        It builds no key, if it can: the key of each of the two header
        nodes is built by default when that cannot throw; else it is that
        of the same header node of `tree`, moved, when the move of a key
        cannot throw (see bin_node_detail::header_from()).

        @param[in,out] tree the tree to move from. It keeps its comparison
        criteria, which are copied: from a const one, or from one that is
        not const, if they have only that copy. Criteria that cannot be
        copied are moved, and `tree` keeps criteria that were moved from.
        @throws what the copy of the comparison criteria throws, or their
        move if they cannot be copied; and what the default construction of
        the key of a header node throws, with a key whose move may throw
        too. Then `tree` keeps its nodes. Nothing when they are `noexcept`.
    */
    Gen_HtdRbTree(Gen_HtdRbTree && tree)
      noexcept(bin_node_detail::nothrow_header_from_v<Node> and
               bin_node_detail::nothrow_compare_taken_v<Compare>)
      : headNode(bin_node_detail::header_from(tree.headNode)),
        headParent(bin_node_detail::header_from(tree.headParent)),
        head(&headNode),
        fHead(&headParent),
        root(headNode.getR()),
        cmp(bin_node_detail::compare_to_take(tree.cmp)),
        num_nodes(tree.num_nodes)
    {
      RLINK(fHead) = head;
      COLOR(Node::NullPtr) = BLACK;
      COLOR(head) = BLACK;
      COLOR(fHead) = BLACK;
      root = tree.root;
      tree.root = Node::NullPtr;
      tree.num_nodes.reset();
    }

    /** @brief Swaps the nodes and the comparison criteria with `tree`.

        @param[in,out] tree the tree to swap with.
        @return `*this`.
        @throws what the swap of the comparison criteria throws, which goes
        first: then the nodes stay where they were.
    */
    Gen_HtdRbTree & operator=(Gen_HtdRbTree && tree) noexcept(std::is_nothrow_swappable_v<Compare>)
    {
      swap(tree);
      return *this;
    }
    
    /// Copy constructor deleted
    Gen_HtdRbTree(const Gen_HtdRbTree &) = delete;
    
    /// Copy assignment deleted
    Gen_HtdRbTree & operator=(const Gen_HtdRbTree &) = delete;

    /// Virtual destructor
    virtual ~Gen_HtdRbTree() = default;

    /// Check if tree is empty
    [[nodiscard]] constexpr bool is_empty() const noexcept { return root == Node::NullPtr; }

    /// Get number of nodes in tree
    [[nodiscard]] constexpr size_t size() const noexcept { return num_nodes.of(root); }
    
    /// Reset tree (does not free nodes)
    void reset() noexcept
    {
      root = Node::NullPtr;
      num_nodes.reset();
    }

    /** @brief Insert a node into the tree.
        
        @param p Node to insert (must have COLOR=RED and null children)
        @return Pointer to inserted node, or nullptr if duplicate key
        @throws anything that the comparison throws; the color flips and
        rotations done on the way down leave a valid red-black tree, and
        `p` is linked after the last comparison, so the tree keeps its
        keys and size, without `p`.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
    {
      assert(p != Node::NullPtr);
      assert(COLOR(p) == RED);
      assert(LLINK(p) == Node::NullPtr && RLINK(p) == Node::NullPtr);

      if (root == Node::NullPtr) [[unlikely]]
        {
          root = p;
          ++num_nodes;
          return p;
        }

      return insert_from_top<true>(p);
    }

    /** @brief Search for key or insert if not found.
        
        @param p Node to insert if key not found
        @return Existing node with key, or p if inserted
        @throws anything that the comparison throws; then the tree is a
        valid red-black tree with its keys and size, without `p`, as in
        insert().
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * search_or_insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
    {
      assert(p != Node::NullPtr);
      assert(COLOR(p) == RED);
      assert(LLINK(p) == Node::NullPtr && RLINK(p) == Node::NullPtr);

      if (root == Node::NullPtr) [[unlikely]]
        {
          root = p;
          ++num_nodes;
          return p;
        }

      const Key & pk = KEY(p);
      Node *found = search(pk);
      if (found != nullptr) [[unlikely]]
        return found;

      return insert(p);
    }

    /** @brief Insert allowing duplicate keys.
        
        @param p Node to insert
        @return Pointer to inserted node
        @throws anything that the comparison throws; then the tree is a
        valid red-black tree with its keys and size, without `p`, as in
        insert().
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * insert_dup(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
    {
      assert(p != Node::NullPtr);
      assert(COLOR(p) == RED);
      assert(LLINK(p) == Node::NullPtr && RLINK(p) == Node::NullPtr);

      if (root == Node::NullPtr) [[unlikely]]
        {
          root = p;
          ++num_nodes;
          return p;
        }

      return insert_from_top<false>(p);
    }

    /** @brief Search for a key.
        
        @param key Key to search for
        @return Pointer to node with key, or nullptr if not found
        @throws anything that the comparison throws; the search does not
        modify the tree, so it is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * search(const Key & key) const noexcept(nothrow_compare_v<Compare, Key>)
    {
      Node *p = searchInBinTree(root, key, cmp);
      return p == Node::NullPtr ? nullptr : p;
    }

    /** @brief Remove node with given key.
        
        @param key Key to remove
        @return Pointer to removed node, or nullptr if not found
        @throws anything that the comparison throws; the tree changes only
        after the last comparison, so it is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * remove(const Key & key) noexcept(nothrow_compare_v<Compare, Key>)
    {
      if (root == Node::NullPtr) [[unlikely]]
        return nullptr;

      Balanced_Path<Node> path;
      path.push(head);
      if (search_with_path(root, key, cmp, path) != Balanced_Path_End::Found)
        return nullptr;

      --num_nodes;
      return rb_remove_last(root, path);
    }


    /// Get reference to root pointer
    Node *& getRoot() noexcept { return root; }
    
    /// Get root pointer (const)
    Node * getRoot() const noexcept { return root; }

  public:
    /** @brief Verify the red-black properties of every node.

        Checks valid colors, that no red node has a red child, and that
        every path down to `Node::NullPtr` crosses the same number of black
        nodes. It does not look at the keys; verify() does.

        @return true if all the red-black properties hold
    */
    bool verifyRedBlack() const noexcept
    {
      return is_red_black_tree(root);
    }

    /** @brief Verify tree is a valid red-black BST.
        
        @return true if all red-black properties hold
        @throw what the comparator throws.
    */
    bool verify() const
    {
      return is_red_black_bst(const_cast<Node *>(root),
                              const_cast<Gen_HtdRbTree *>(this)->cmp);
    }

    /// In-order iterator
    struct Iterator : public BinNodeInfixIterator<Node>
    {
      Iterator(Gen_HtdRbTree & t) noexcept
        : BinNodeInfixIterator<Node>(t.getRoot()) {}

      Iterator(const Gen_HtdRbTree & t) noexcept
        : BinNodeInfixIterator<Node>(const_cast<Gen_HtdRbTree &>(t).getRoot()) {}
    };
  };

/** @brief Hybrid red-black tree with nodes without a virtual destructor.

    @tparam Key The type of keys stored in the tree
    @tparam Compare Comparison functor (default: Aleph::less<Key>)
    @see Gen_HtdRbTree
    @ingroup Trees
*/
  template <class Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
  class HtdRbTree : public Gen_HtdRbTree<RbNode, Key, Compare>
  {
  public:
    using Base = Gen_HtdRbTree<RbNode, Key, Compare>;
    using Node = typename Base::Node;
    using Base::Base;  // Inherit constructors
  };

/** @brief Hybrid red-black tree with virtual node destructor.
    
    Same as HtdRbTree but uses RbNodeVtl which has virtual destructor.
*/
  template <class Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
  class HtdRbTreeVtl : public HtdRbTree<Key, Compare>
  {
  public:
    using Base = HtdRbTree<Key, Compare>;
    using Node = typename Base::Node;
    using Base::Base;  // Inherit constructors
  };

} // namespace Aleph

#endif /* TPL_HTDRBTREE_H */
