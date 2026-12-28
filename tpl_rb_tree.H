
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


/** @file tpl_rb_tree.H
 *  @brief Red-Black tree implementation (bottom-up balancing).
 *
 *  Self-balancing BST with color constraints ensuring O(log n) height.
 *  Uses bottom-up insertion with post-insertion rebalancing.
 *
 *  ## Properties
 *  - Every node is red or black
 *  - No two adjacent red nodes
 *  - All paths have same black-height
 *
 *  The root can be red (see Aleph::Gen_Rb_Tree).
 *
 *  ## Complexity: O(log n) for all operations
 *
 *  @see tpl_tdRbTree.H Top-down variant
 *  @see tpl_rbRk.H With rank support
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_RB_TREE_H
# define TPL_RB_TREE_H

# include <ahFunction.H>
# include <tpl_arrayStack.H>
# include <tpl_binNodeUtils.H>
# include <rbNode.H>
# include <tpl_balancedTree.H>
# include <ah-concepts.H>

namespace Aleph
{

/** @brief Red-black binary search tree implementation (bottom-up).

    A red-black tree is a self-balancing binary search tree where each node
    has a color (red or black). The tree maintains balance through four
    invariants that guarantee the height is at most 2*log₂(n+1), ensuring
    O(log n) worst-case time for all operations.

    @par Red-Black Tree Properties:
    1. Every node is either red or black
    2. All leaves (null nodes) are black
    3. Red nodes have only black children
    4. Every path from root to leaf has the same number of black nodes

    These properties ensure the tree remains approximately balanced, with
    the longest path at most twice the length of the shortest path.

    The usual definition adds that the root is black. This tree does not
    force it, and neither do the other red-black trees of the library: the
    root can be red, as the only node of a tree is. A red root has black
    children, so the bound on the height is the same, and verify() accepts
    it.

    This is the bottom-up implementation that uses a stack to track ancestors
    during descent and repairs violations by ascending back to the root.

    If the nodes have a counter (RbNodeRk), the tree also keeps it: see
    Gen_Rb_Tree_Rk, which adds the operations by position.

    @tparam NodeType Node template (typically RbNode or RbNodeVtl).
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor for ordering keys.

    @par Complexity:
    - Search: O(log n) worst case
    - Insert: O(log n) worst case, at most 2 rotations
    - Delete: O(log n) worst case, at most 3 rotations
    - Size: O(1)
    - Space: O(n) + O(log n) for ancestor stack during operations

    @par Example:
    @code
    Rb_Tree<int> tree;
    tree.insert(new Rb_Tree<int>::Node(42));
    tree.insert(new Rb_Tree<int>::Node(17));
    tree.insert(new Rb_Tree<int>::Node(99));

    auto node = tree.search(42);
    if (node != nullptr)
      std::cout << "Found: " << node->get_key() << '\n';

    tree.remove(42);
    @endcode

    @note This is a low-level implementation managing raw nodes.
          For automatic memory management, use DynSetRbTree.

    @see GenTdRbTree Top-down (single-pass) alternative implementation.
    @see DynSetRbTree High-level wrapper with automatic memory management.
    @see Avl_Tree Alternative balanced tree (stricter balance, more rotations).
    @ingroup Trees
 */
template <template <typename> class NodeType, typename Key, class Compare>
    requires StrictWeakOrder<Compare, Key>
class Gen_Rb_Tree
{
public:
  using Node = NodeType<Key>;
  using key_type = Key;
  using compare_type = Compare;

protected:
  Node head_node;                    ///< Sentinel header node
  Node *head;                        ///< Pointer to sentinel
  Node *& root;                      ///< Reference to root (right child of head)
  Compare cmp;                       ///< Comparison functor

private:
  Balanced_Tree_Size<Node> num_nodes;         ///< Number of nodes in tree

  /* The path from the head node to the node an operation works on. Each
     operation builds it, consumes it and drops it: it lives in the frame
     of the operation, so the tree never allocates. */
  // The head node, then at most Node::MaxHeight nodes of the tree.
  using Path = Balanced_Path<Node>;

  /// Hangs `p` where a search ended, and repairs the tree.
  Node * insert_at_end(const Balanced_Path_End end, Path & path, Node *p) noexcept
  {
    hang_at_end(end, path, p);
    ++num_nodes;
    rb_repair_after_insertion(root, p, path);
    return p;
  }

public:
  /// Returns a reference to the comparison criteria
  Compare & key_comp() noexcept { return cmp; }
  const Compare & key_comp() const noexcept { return cmp; }

  /// @brief See `key_comp()`.
  Compare & get_compare() noexcept { return cmp; }
  const Compare & get_compare() const noexcept { return cmp; }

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
  Gen_Rb_Tree()
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_default_constructible_v<Compare> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : Gen_Rb_Tree(Compare())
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
  Gen_Rb_Tree(Compare __cmp)
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : head(&head_node), root(head_node.getR()),
      cmp(__cmp)
  {
    /* empty */
  }

  /** Swaps all elements with another tree in constant time.
      @param[in] tree the red-black tree to swap with
      @throws what the swap of the comparison criteria throws, which goes
      first: then the nodes stay where they were.
   */
  void swap(Gen_Rb_Tree & tree) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // The comparison first: if its swap throws, the nodes stay where
    // they were
    std::swap(cmp, tree.cmp);
    std::swap(root, tree.root);
    std::swap(num_nodes, tree.num_nodes);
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
  Gen_Rb_Tree(Gen_Rb_Tree && tree)
    noexcept(bin_node_detail::nothrow_header_from_v<Node> and
             bin_node_detail::nothrow_compare_taken_v<Compare>)
    : head_node(bin_node_detail::header_from(tree.head_node)),
      head(&head_node), root(head_node.getR()),
      cmp(bin_node_detail::compare_to_take(tree.cmp)),
      num_nodes(tree.num_nodes)
  {
    root = tree.root;
    tree.root = Node::NullPtr;
    tree.num_nodes.reset();
  }

  /** @brief Takes the nodes and the comparison criteria of `tree`, which is left empty.

      @param[in,out] tree the tree to move from.
      @return `*this`.
      @throws what the move assignment of the comparison criteria throws,
      which goes first: then the nodes stay where they were.
  */
  Gen_Rb_Tree & operator=(Gen_Rb_Tree && tree)
    noexcept(std::is_nothrow_move_assignable_v<Compare>)
  {
    if (this != &tree)
      {
        // The comparison first: if its move throws, no tree has changed
        cmp = std::move(tree.cmp);
        root = tree.root;
        num_nodes = tree.num_nodes;
        tree.root = Node::NullPtr;
        tree.num_nodes.reset();
      }
    return *this;
  }

  /// Destructor
  virtual ~Gen_Rb_Tree() = default;

  /** @brief Search for a key in the tree.
      @param key Key to search for.
      @return Pointer to node containing key, or nullptr if not found.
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

  /// Get reference to root pointer
  Node *& getRoot() noexcept { return root; }
  
  /// Get const root pointer
  Node * getRoot() const noexcept { return root; }

  /// Returns true if the tree is empty
  bool is_empty() const noexcept { return root == Node::NullPtr; }

  /// Returns the number of nodes in the tree (O(1))
  size_t size() const noexcept { return num_nodes.of(root); }

  /// Reset tree to empty state (does not free nodes)
  void reset() noexcept
  {
    root = Node::NullPtr;
    num_nodes.reset();
  }

  /** @brief Insert a node into the tree.
      
      @param p Node to insert (must be red with null children).
      @return Pointer to inserted node, or nullptr if key already exists.
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was, without `p`.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
   */
  Node * insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != nullptr and p != Node::NullPtr);
    assert(COLOR(p) == RED);

    if (root == Node::NullPtr)
      {
        ++num_nodes;
        return root = p;
      }

    Path path;
    path.push(head);
    const Balanced_Path_End end = search_with_path(root, KEY(p), cmp, path);
    if (end == Balanced_Path_End::Found)
      return nullptr;

    return insert_at_end(end, path, p);
  }

  /** @brief Search for key or insert if not found.
      
      @param p Node to search or insert.
      @return Pointer to p if inserted, or pointer to existing node with same key.
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was, without `p`.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
   */
  Node * search_or_insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != nullptr and p != Node::NullPtr);
    assert(COLOR(p) == RED);

    if (root == Node::NullPtr)
      {
        ++num_nodes;
        return root = p;
      }

    Path path;
    path.push(head);
    const Balanced_Path_End end = search_with_path(root, KEY(p), cmp, path);
    if (end == Balanced_Path_End::Found)
      return path.top();

    return insert_at_end(end, path, p);
  }

  /** @brief Insert a node allowing duplicates.
      
      @param p Node to insert.
      @return Pointer to inserted node (always succeeds).
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was, without `p`.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
   */
  Node * insert_dup(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != nullptr and p != Node::NullPtr);
    assert(COLOR(p) == RED);

    if (root == Node::NullPtr)
      {
        ++num_nodes;
        return root = p;
      }

    Path path;
    path.push(head);
    const Balanced_Path_End end = search_dup_with_path(root, KEY(p), cmp, path);

    return insert_at_end(end, path, p);
  }

  /// Verify that tree satisfies red-black properties and that its keys are
  /// in order. It throws what the comparator throws.
  bool verify() const { return is_red_black_bst(root, cmp); }

  /** @brief Remove the node containing key.
      
      @param key Key to remove.
      @return Pointer to removed node, or nullptr if not found.
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
   */
  Node * remove(const Key & key) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return nullptr;

    Path path;
    path.push(head);
    if (search_with_path(root, key, cmp, path) != Balanced_Path_End::Found)
      return nullptr;

    --num_nodes;
    return rb_remove_last(root, path);
  }

  /** @brief Iterator over tree nodes in sorted order.
      
      Allows traversing nodes according to the comparison criteria.
      
      @ingroup Trees
   */
  struct Iterator : public BinNodeInfixIterator<Node>
  {
    /// Default constructor creates an "end" iterator
    Iterator() noexcept = default;
    Iterator(Gen_Rb_Tree & t) : BinNodeInfixIterator<Node>(t.getRoot()) {}
    Iterator(const Gen_Rb_Tree & t) : BinNodeInfixIterator<Node>(t.getRoot()) {}
  };
};

/** @brief Red-black tree with nodes without virtual destructor.

   @tparam Key Key type stored in tree nodes.
   @tparam Compare Comparison functor between keys.
   @see Rb_Tree_Vtl
   @ingroup Trees
*/
template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Rb_Tree : public Gen_Rb_Tree<RbNode, Key, Compare>
{
  using Base = Gen_Rb_Tree<RbNode, Key, Compare>;
  using Base::Base;
};

/** @brief Red-black tree with virtual destructor in nodes.

   @tparam Key Key type stored in tree nodes.
   @tparam Compare Comparison functor between keys.
   @see Rb_Tree
   @ingroup Trees
*/
template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Rb_Tree_Vtl : public Gen_Rb_Tree<RbNodeVtl, Key, Compare>
{
  using Base = Gen_Rb_Tree<RbNodeVtl, Key, Compare>;
  using Base::Base;
};

} // end namespace Aleph

# endif // TPL_RB_TREE_H
