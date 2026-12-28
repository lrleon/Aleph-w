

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


/** @file tpl_tdRbTree.H
 *  @brief Top-down Red-Black tree implementation.
 *
 *  Red-Black tree with top-down single-pass insertion.
 *  Simpler code path than bottom-up variant.
 *
 *  ## Features
 *  - Single pass from root to leaf
 *  - No parent pointers needed
 *  - Color flips during descent
 *
 *  ## Complexity: O(log n) for all operations
 *
 *  @see tpl_rb_tree.H Bottom-up variant
 *  @see tpl_tdRbTreeRk.H With rank support
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_TDRBTREE_H
# define TPL_TDRBTREE_H

# include <functional>
# include <tpl_binNode.H>
# include <tpl_binNodeUtils.H>
# include <tpl_arrayStack.H>
# include <rbNode.H>
# include <tpl_balancedTree.H>
# include <ah-concepts.H>

namespace Aleph
{

/** @brief Top-down red-black binary search tree implementation.
    
    This class implements the top-down (single-pass) red-black tree algorithm
    as described by Guibas and Sedgewick. Unlike the bottom-up approach that
    requires backtracking after insertion/deletion, this algorithm performs
    all necessary rotations and color changes while descending the tree.
    
    @par Advantages over bottom-up:
    - No stack needed for ancestor path (saves O(log n) space)
    - Better cache locality (single pass through tree)
    - Potentially faster due to reduced memory traffic
    
    @par Disadvantages:
    - More complex code
    - May perform more color flips than strictly necessary
    
    @par Complexity:
    - Search: O(log n) worst case
    - Insert: O(log n) worst case, at most 2 rotations
    - Delete: O(log n) worst case, at most 3 rotations
    - Size: O(1)
    
    If the nodes have a counter (RbNodeRk), the tree also keeps it: see
    GenTdRbTreeRk, which adds the operations by position.

    @tparam NodeType Node template (typically RbNode or RbNodeVtl).
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor for ordering keys (default: Aleph::less<Key>).
    
    @see Gen_Rb_Tree Bottom-up red-black tree implementation.
    @see Avl_Tree Alternative balanced tree with stricter balance.
    @ingroup Trees
 */
template <template <class> class NodeType, typename Key,
          class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
class GenTdRbTree
{
public:
  using Node = NodeType<Key>;
  using key_type = Key;
  using compare_type = Compare;

protected:
  Node headNode;      ///< Sentinel header node (parent of root)
  Node headParent;    ///< Sentinel grandparent node
  Node *head;         ///< Pointer to header
  Node *fHead;        ///< Pointer to header's parent
  Node *&root;        ///< Reference to root (right child of head)
  Compare cmp;        ///< Comparison functor

private:
  Balanced_Tree_Size<Node> num_nodes;  ///< Number of nodes in tree

  // The nodes that a removal goes through, if they have counters
  using Path = Balanced_Counted_Path<Node>;

  /** @brief Goes down from a node to its left child, or to the right one,
      and leaves that one red or with a red child.

      A removal goes down in this way so that what it takes out at the end
      is a red leaf, whose lack no path notices. The child takes the red
      color from its parent `fp`. If `fp` is black, its other child is red
      and goes up first over it.

      @tparam Left to which child
      @param[in,out] fp the node, the last one of the path. It is red, or it
      has a red child
      @param[in,out] ffp the parent of `fp`; a new one if some node went up
      over `fp`
      @param[in,out] path the path to `fp`
      @return the child
  */
  template <bool Left>
  static Node* go_down_red(Node *fp, Node *&ffp, Path & path) noexcept
  {
    assert(LLINK(ffp) == fp or RLINK(ffp) == fp);

    Node *p = child_of<Left>(fp);
    assert(p != Node::NullPtr);
    if (COLOR(p) == RED)
      return p;

    Node *sp = child_of<not Left>(fp);  // its sibling
    if (COLOR(fp) == BLACK)
      {
        assert(COLOR(sp) == RED);
        rotate_down<Left>(fp, ffp);
        COLOR(fp) = RED;
        COLOR(sp) = BLACK;
        ffp = sp;
        path.raise_over_last(ffp);
        sp = child_of<not Left>(fp);
      }

    if (COLOR(LLINK(p)) == RED or COLOR(RLINK(p)) == RED)
      return p;

    assert(COLOR(fp) == RED and COLOR(sp) == BLACK);
    COLOR(p) = RED;
    COLOR(fp) = BLACK;

    Node *outer = child_of<not Left>(sp);
    Node *inner = child_of<Left>(sp);
    if (COLOR(outer) == BLACK and COLOR(inner) == BLACK)
      {
        COLOR(sp) = RED;
        return p;
      }

    // The paths through p have now a black node more. One of the children
    // of sp is red: with one or two rotations the others get it too
    if (COLOR(outer) == RED)
      {
        COLOR(sp) = RED;
        COLOR(outer) = BLACK;
      }
    else
      rotate_down<not Left>(sp, fp);

    ffp = rotate_down<Left>(fp, ffp);
    path.raise_over_last(ffp);
    return p;
  }

  /** @brief Swaps the places of `p` and its neighbor in order, the next one
      or the previous one, going down to it with go_down_red().

      @tparam Next if it is the next one. It is the first node of the right
      subtree of `p`: once to the right, and then to the left, which is here
      the inner side, up to the end. For the previous one it is the other
      way around.
      @param[in,out] p the node, which has a child on the side of the
      neighbor; it is the last one of the path
      @param[in,out] fp the parent of `p`; that of its new place
      @param[in,out] path the path to `p`; the path to its new place
  */
  template <bool Next>
  static void swap_with_neighbor(Node *p, Node *&fp, Path & path) noexcept
  {
    constexpr bool Inner = Next;  // the left side, if it is the next one

    Node *fq = p;
    Node *q = go_down_red<not Inner>(p, fp, path);
    Node *ffq = fp;
    const size_t place_of_p = path.size();
    path.push(q);

    while (child_of<Inner>(q) != Node::NullPtr)
      {
        ffq = fq;
        fq = q;
        q = go_down_red<Inner>(fq, ffq, path);
        path.push(q);
      }

    (LLINK(fp) == p ? LLINK(fp) : RLINK(fp)) = q;

    Node *under_q = child_of<not Inner>(q);
    child_of<Inner>(q) = child_of<Inner>(p);
    child_of<Inner>(p) = Node::NullPtr;
    if (fq == p)  // q was a child of p: now p is a child of q
      {
        child_of<not Inner>(q) = p;
        fp = q;
      }
    else
      {
        child_of<not Inner>(q) = child_of<not Inner>(p);
        child_of<Inner>(fq) = p;
        fp = fq;
      }
    child_of<not Inner>(p) = under_q;

    std::swap(COLOR(p), COLOR(q));
    path.swap_with_last(place_of_p, p, q);
  }

  /** @brief Searches for a key going down with go_down_red().

      Each step leaves a valid red-black tree with right counters, so a
      comparison that throws leaves a valid tree with all its keys.

      @param[in] key the key
      @param[out] fp the parent of the returned node
      @param[in,out] path the path from the root to the returned node
      @return the node with the key, or `nullptr` if there is none
      @throws anything that the comparison throws
  */
  Node* search_going_red(const Key& key, Node *&fp, Path & path)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    Node *p   = root;
    fp        = head;
    Node *ffp = fHead;

    if (COLOR(LLINK(root)) == BLACK and COLOR(RLINK(root)) == BLACK)
      COLOR(root) = RED;  // it is right for a root

    while (true)
      {
        path.push(p);

        const bool goes_left = cmp(key, KEY(p));
        if (not goes_left and not static_cast<bool>(cmp(KEY(p), key)))
          return p;

        if ((goes_left ? LLINK(p) : RLINK(p)) == Node::NullPtr)
          return nullptr;

        ffp = fp;
        fp  = p;
        p   = goes_left ? go_down_red<true>(fp, ffp, path)
                        : go_down_red<false>(fp, ffp, path);
      }
  }

  /// Inserts in a tree that is not empty; `nullptr` if `Unique` and the key
  /// is already there. See rb_insert_from_top().
  template <bool Unique>
  Node* insert_from_top(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    Node *q = rb_insert_from_top<Unique>(root, head, fHead, p, cmp);
    if (q != nullptr)
      ++num_nodes;
    return q;
  }

  /// Initialize header nodes
  void init() noexcept
  {
    RLINK(fHead) = head;
    COLOR(Node::NullPtr) = BLACK;
    COLOR(head) = BLACK;
    num_nodes.reset();
  }

public:
  /** @brief Builds an empty tree with a comparison criteria built by default.

      @throws what the default construction of the key of a header node
      or of the comparison criteria throws; nothing when both are
      `noexcept`.
  */
  GenTdRbTree()
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_default_constructible_v<Compare>)
    : head(&headNode), fHead(&headParent), root(headNode.getR()), cmp()
  {
    init();
  }

  /** @brief Builds an empty tree with the comparison criteria `__cmp`.

      @param[in] __cmp the comparison criteria, which the tree copies.
      @throws what the default construction of the key of a header node
      or the copy of `__cmp` throws; nothing when both are `noexcept`.
  */
  explicit GenTdRbTree(const Compare & __cmp)
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_copy_constructible_v<Compare>)
    : head(&headNode), fHead(&headParent), root(headNode.getR()), cmp(__cmp)
  {
    init();
  }

  /** @brief Takes the nodes and the comparison criteria of `other`, which
      is left empty and can take nodes again.

      It builds no key, if it can: the key of each of the two header
      nodes is built by default when that cannot throw; else it is that
      of the same header node of `other`, moved, when the move of a key
      cannot throw (see bin_node_detail::header_from()).

      @param[in,out] other the tree to move from. It keeps its comparison
      criteria, which are copied: from a const one, or from one that is not
      const, if they have only that copy. Criteria that cannot be copied are
      moved, and `other` keeps criteria that were moved from.
      @throws what the copy of the comparison criteria throws, or their move
      if they cannot be copied; and what the default construction of the key
      of a header node throws, with a key whose move may throw too. Then
      `other` keeps its nodes. Nothing when they are `noexcept`.
  */
  GenTdRbTree(GenTdRbTree && other)
    noexcept(bin_node_detail::nothrow_header_from_v<Node> and
             bin_node_detail::nothrow_compare_taken_v<Compare>)
    : headNode(bin_node_detail::header_from(other.headNode)),
      headParent(bin_node_detail::header_from(other.headParent)),
      head(&headNode), fHead(&headParent), root(headNode.getR()),
      cmp(bin_node_detail::compare_to_take(other.cmp)), num_nodes(other.num_nodes)
  {
    RLINK(fHead) = head;
    COLOR(Node::NullPtr) = BLACK;
    COLOR(head) = BLACK;
    root = other.root;
    other.root = Node::NullPtr;
    other.num_nodes.reset();
  }

  /** @brief Takes the nodes and the comparison criteria of `other`, which is left empty.

      @param[in,out] other the tree to move from.
      @return `*this`.
      @throws what the move assignment of the comparison criteria throws,
      which goes first: then the nodes stay where they were.
  */
  GenTdRbTree & operator=(GenTdRbTree && other)
    noexcept(std::is_nothrow_move_assignable_v<Compare>)
  {
    if (this != &other)
      {
        // The comparison first: if its move throws, no tree has changed
        cmp = std::move(other.cmp);
        root = other.root;
        num_nodes = other.num_nodes;
        other.root = Node::NullPtr;
        other.num_nodes.reset();
      }
    return *this;
  }

  /// Deleted copy constructor (use explicit copy if needed)
  GenTdRbTree(const GenTdRbTree &) = delete;
  
  /// Deleted copy assignment
  GenTdRbTree & operator=(const GenTdRbTree &) = delete;

  /// Reset tree to empty state (does not free nodes)
  void reset() noexcept
  {
    root = Node::NullPtr;
    num_nodes.reset();
  }

  /** @brief Swaps in constant time the nodes and the comparison criteria
      of `this` and `other`.

      @param[in,out] other the tree to swap with.
      @throws what the swap of the comparison criteria throws, which goes
      first: then the nodes stay where they were.
  */
  void swap(GenTdRbTree & other) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // The comparison first: if its swap throws, the nodes stay where
    // they were
    std::swap(cmp, other.cmp);
    std::swap(root, other.root);
    std::swap(num_nodes, other.num_nodes);
  }

  virtual ~GenTdRbTree() = default;

  /// Get number of nodes in tree (O(1))
  size_t size() const noexcept { return num_nodes.of(root); }

  /// Check if tree is empty
  bool is_empty() const noexcept { return root == Node::NullPtr; }

  /// Get reference to comparator
  Compare & get_compare() noexcept { return cmp; }
  const Compare & get_compare() const noexcept { return cmp; }

  /** @brief Insert a node into the tree.
      
      @param p Node to insert (must be red with null children).
      @return Pointer to inserted node, or nullptr if key already exists.
      @throws anything that the comparison throws; the color flips and
      rotations done on the way down leave a valid red-black tree, and `p`
      is linked after the last comparison, so the tree keeps its keys and
      size, without `p`.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
   */
  Node* insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != Node::NullPtr);
    assert(COLOR(p) == RED);
    assert(LLINK(p) == Node::NullPtr and RLINK(p) == Node::NullPtr);

    if (root == Node::NullPtr)
      {
        root = p;
        ++num_nodes;
        return p;
      }

    return insert_from_top<true>(p);
  }

  /** @brief Insert a node, allowing duplicates.
      
      @param p Node to insert.
      @return Pointer to inserted node (always succeeds).
      @throws anything that the comparison throws; then the tree is a
      valid red-black tree with its keys and size, without `p`, as in
      insert().
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
   */
  Node* insert_dup(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != Node::NullPtr);
    assert(COLOR(p) == RED);
    assert(LLINK(p) == Node::NullPtr and RLINK(p) == Node::NullPtr);

    if (root == Node::NullPtr)
      {
        root = p;
        ++num_nodes;
        return p;
      }

    return insert_from_top<false>(p);
  }

  /** @brief Search for key or insert if not found.
      
      @param p Node to search or insert.
      @return Pointer to p if inserted, or pointer to existing node with same key.
      @throws anything that the comparison throws; then the tree is a
      valid red-black tree with its keys and size, without `p`, as in
      insert().
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
   */
  Node* search_or_insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != Node::NullPtr);
    assert(COLOR(p) == RED);
    assert(LLINK(p) == Node::NullPtr and RLINK(p) == Node::NullPtr);

    if (root == Node::NullPtr)
      {
        root = p;
        ++num_nodes;
        return p;
      }

    // Search first
    Node *found = search(KEY(p));
    if (found != nullptr)
      return found;  // Return existing node

    // Not found, insert
    return insert_from_top<true>(p);
  }

  /** @brief Search for a key in the tree.
      
      @param key Key to search for.
      @return Pointer to node containing key, or nullptr if not found.
      @throws anything that the comparison throws; the search does not
      modify the tree, so it is left as it was.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
   */
  Node* search(const Key& key) const noexcept(nothrow_compare_v<Compare, Key>)
  {
    Node *p = searchInBinTree(root, key, cmp);
    return p == Node::NullPtr ? nullptr : p;
  }

  /** @brief Remove and return node with given key.
      
      @param key Key to remove.
      @return Pointer to removed node, or nullptr if not found.
      @throws anything that the comparison throws; the recolorings and
      rotations done on the way down leave a valid red-black tree, and the
      node is unlinked after the last comparison, so the tree keeps its
      keys and size.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
   */
  Node* remove(const Key& key) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return nullptr;
      
    Path path;
    Node *fp;
    Node *p = search_going_red(key, fp, path);
    if (p == nullptr)
      return nullptr;

    // It changes its place with a neighbor until it is a leaf, which is red
    while (LLINK(p) != Node::NullPtr or RLINK(p) != Node::NullPtr)
      if (RLINK(p) != Node::NullPtr)
        swap_with_neighbor<true>(p, fp, path);
      else
        swap_with_neighbor<false>(p, fp, path);

    (LLINK(fp) == p ? LLINK(fp) : RLINK(fp)) = Node::NullPtr;
    path.last_is_out();
    --num_nodes;

    return p;
  }

  /// Get reference to root pointer
  Node*& getRoot() noexcept { return root; }
  
  /// Get const root pointer  
  Node* getRoot() const noexcept { return root; }

public:
  /** @brief Verify that tree satisfies all red-black properties.

      Checks every node: valid colors, no red node with a red child, and
      the same number of black nodes on every path down to `Node::NullPtr`.
      It does not look at the keys; verify() does.

      @return true if tree is valid, false otherwise.
   */
  bool verifyRedBlack() const noexcept
  {
    return is_red_black_tree(root);
  }

  /** @brief Verify the red-black properties and the order of the keys.

      @return true if the tree is a valid red-black binary search tree.
      @throw what the comparator throws.
   */
  bool verify() const
  {
    return verifyRedBlack() and check_bst(root, cmp);
  }

  /** @brief Iterator over tree nodes in sorted order.
      
      Allows traversing nodes according to the comparison criteria.
      
      @ingroup Trees
   */
  struct Iterator : public BinNodeInfixIterator<Node>
  {
    Iterator(GenTdRbTree & t) : BinNodeInfixIterator<Node>(t.getRoot()) {}
    Iterator(const GenTdRbTree & t) : BinNodeInfixIterator<Node>(t.getRoot()) {}
  };
};

/** @brief Top-down red-black tree without virtual destructor.
    
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor (default: Aleph::less<Key>).
 */
template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
class TdRbTree : public GenTdRbTree<RbNode, Key, Compare>
{
  using Base = GenTdRbTree<RbNode, Key, Compare>;
public:
  using Base::Base;
};

/** @brief Top-down red-black tree with virtual destructor.
    
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor (default: Aleph::less<Key>).
 */
template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
class TdRbTreeVtl : public GenTdRbTree<RbNodeVtl, Key, Compare>
{
  using Base = GenTdRbTree<RbNodeVtl, Key, Compare>;
public:
  using Base::Base;
};

} // namespace Aleph

# endif /* TPL_TDRBTREE_H */
