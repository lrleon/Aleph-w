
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

private:
  Node headNode;      ///< Sentinel header node (parent of root)
  Node headParent;    ///< Sentinel grandparent node
  Node *head;         ///< Pointer to header
  Node *fHead;        ///< Pointer to header's parent
  Node *&root;        ///< Reference to root (right child of head)
  Compare cmp;        ///< Comparison functor
  size_t num_nodes;   ///< Number of nodes in tree

  /// Returns true if a < b according to comparator; it throws what the
  /// comparator throws
  bool less(const Key& a, const Key& b) const
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    return cmp(a, b);
  }

  /// Returns true if a == b (neither a < b nor b < a); it throws what the
  /// comparator throws
  bool equals(const Key& a, const Key& b) const
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    return not static_cast<bool>(cmp(a, b)) and not static_cast<bool>(cmp(b, a));
  }

  /// Get sibling of node p whose parent is fp
  static Node* getSibling(Node *p, Node *fp) noexcept
  {
    assert(LLINK(fp) == p or RLINK(fp) == p);
    return LLINK(fp) == p ? RLINK(fp) : LLINK(fp);
  }

  /// Restore red-black property after color flip creates two consecutive reds
  void restoreRedCondition(Node *p, Node *&fp, Node *ffp, Node *fffp) noexcept
  {
    assert(LLINK(fp) == p or RLINK(fp) == p);
    assert(COLOR(fp) == RED);
    assert(COLOR(p) == RED);

    if (fp == root)
      {
        COLOR(fp) = BLACK;
        return;
      }

    assert(LLINK(ffp) == fp or RLINK(ffp) == fp);
    assert(COLOR(ffp) == BLACK);
    assert(LLINK(fffp) == ffp or RLINK(fffp) == ffp);

    COLOR(ffp) = RED;

    if (LLINK(fp) == p and LLINK(ffp) == fp)
      {
        COLOR(fp) = BLACK;
        rotate_to_right(ffp, fffp);
      }
    else if (RLINK(fp) == p and RLINK(ffp) == fp)
      {
        COLOR(fp) = BLACK;
        rotate_to_left(ffp, fffp);
      }
    else 
      {
        COLOR(p) = BLACK;
        if (RLINK(fp) == p)
          {
            rotate_to_left(fp, ffp);
            rotate_to_right(ffp, fffp);
          }
        else
          {
            rotate_to_right(fp, ffp);
            rotate_to_left(ffp, fffp);
          }
        fp = fffp;
      }
  }
  
  /// Flip colors: black parent with two red children becomes red with two black children
  static void flipColors(Node* p) noexcept
  {
    assert(p != Node::NullPtr);
    assert(COLOR(p) == BLACK);
    assert(COLOR(LLINK(p)) == RED and COLOR(RLINK(p)) == RED);

    COLOR(p) = RED;
    COLOR(LLINK(p)) = COLOR(RLINK(p)) = BLACK;
  }

  /// Search for insertion point, flipping colors proactively to maintain
  /// balance. Each color flip and rotation leaves a valid red-black tree,
  /// and q is linked and counted after the last comparison, so a
  /// comparison that throws leaves a valid tree without q.
  Node* searchFlipColorsAndInsert(Node *q)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(q != Node::NullPtr);
    assert(root != Node::NullPtr);
    assert(COLOR(q) == RED);
    assert(LLINK(q) == Node::NullPtr and RLINK(q) == Node::NullPtr);

    Node *p    = root;              // Current node
    Node *fp   = head;              // p's parent
    Node *ffp  = fHead;             // p's grandparent
    Node *fffp = Node::NullPtr;     // p's great-grandparent
    Node *nextNode;

    while (true)
      {
        if (equals(KEY(q), KEY(p)))
          return nullptr;  // Duplicated key, insertion not possible

        // Proactive color flip: if p is black with two red children, flip
        if (COLOR(p) == BLACK and COLOR(LLINK(p)) == RED 
            and COLOR(RLINK(p)) == RED)
          {
            flipColors(p);
            if (COLOR(fp) == RED)  // May violate red condition
              {
                assert(fffp != Node::NullPtr);
                restoreRedCondition(p, fp, ffp, fffp);
              }
          }

        // Descend to appropriate child
        if (less(KEY(q), KEY(p)))
          { 
            if (LLINK(p) == Node::NullPtr)
              break;
            nextNode = LLINK(p);
          }
        else 
          {
            if (RLINK(p) == Node::NullPtr)
              break;
            nextNode = RLINK(p);
          }

        // Update ancestor chain
        fffp = ffp;
        ffp  = fp;
        fp   = p;
        p    = nextNode;
      }

    // Perform insertion
    if (less(KEY(q), KEY(p)))
      LLINK(p) = q;
    else 
      RLINK(p) = q;

    ++num_nodes;  // after the comparison, which may throw

    if (COLOR(p) == RED)  // May violate red condition
      restoreRedCondition(q, p, fp, ffp);

    return q;
  }

  /// Search for insertion point allowing duplicates. As
  /// searchFlipColorsAndInsert(), a comparison that throws leaves a valid
  /// tree without q.
  Node* searchFlipColorsAndInsertDup(Node *q)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(q != Node::NullPtr);
    assert(root != Node::NullPtr);
    assert(COLOR(q) == RED);
    assert(LLINK(q) == Node::NullPtr and RLINK(q) == Node::NullPtr);

    Node *p    = root;
    Node *fp   = head;
    Node *ffp  = fHead;
    Node *fffp = Node::NullPtr;
    Node *nextNode;

    while (true)
      {
        // Proactive color flip
        if (COLOR(p) == BLACK and COLOR(LLINK(p)) == RED 
            and COLOR(RLINK(p)) == RED)
          {
            flipColors(p);
            if (COLOR(fp) == RED)
              {
                assert(fffp != Node::NullPtr);
                restoreRedCondition(p, fp, ffp, fffp);
              }
          }

        // Descend (duplicates go right)
        if (less(KEY(q), KEY(p)))
          { 
            if (LLINK(p) == Node::NullPtr)
              break;
            nextNode = LLINK(p);
          }
        else  // >= goes right
          {
            if (RLINK(p) == Node::NullPtr)
              break;
            nextNode = RLINK(p);
          }

        fffp = ffp;
        ffp  = fp;
        fp   = p;
        p    = nextNode;
      }

    if (less(KEY(q), KEY(p)))
      LLINK(p) = q;
    else 
      RLINK(p) = q;

    ++num_nodes;  // after the comparison, which may throw

    if (COLOR(p) == RED)
      restoreRedCondition(q, p, fp, ffp);

    return q;
  }

  /// Descend to left child, ensuring current node is red for deletion
  static Node* gotoLeftAndColorRed(Node *fp, Node *&ffp) noexcept
  {
    assert(fp != Node::NullPtr);
    assert(ffp != Node::NullPtr);
    assert(LLINK(ffp) == fp or RLINK(ffp) == fp);
    assert(LLINK(fp) != Node::NullPtr);

    Node *p = LLINK(fp);

    if (COLOR(p) == RED)  
      return p; 

    Node *sp = RLINK(fp);

    // fp black means we came from another black node
    if (COLOR(fp) == BLACK)
      {
        assert(COLOR(sp) == RED);
        rotate_to_left(fp, ffp);
        COLOR(fp) = RED;
        COLOR(sp) = BLACK;
        ffp = sp;
        sp = RLINK(fp);
      }

    if (COLOR(LLINK(p)) == BLACK and COLOR(RLINK(p)) == BLACK)
      {
        assert(COLOR(LLINK(fp)) == BLACK);
        assert(COLOR(RLINK(fp)) == BLACK);
        assert(COLOR(fp) == RED);

        COLOR(p) = RED;
        COLOR(fp) = BLACK;

        Node *np  = RLINK(sp);   // Nephew of p
        Node *snp = LLINK(sp);   // Sibling-nephew of p

        if (COLOR(snp) == BLACK and COLOR(np) == BLACK) 
          {
            COLOR(sp) = RED;
            return p;
          }

        if (COLOR(np) == RED)
          {
            ffp = rotate_to_left(fp, ffp);
            COLOR(sp) = RED;
            COLOR(np) = BLACK;
            assert(ffp == sp);
            return p;
          }
          
        assert(COLOR(snp) == RED);

        rotate_to_right(sp, fp);
        ffp = rotate_to_left(fp, ffp);
        assert(ffp == snp);
      }
    return p;
  }

  /// Descend to right child, ensuring current node is red for deletion
  static Node* gotoRightAndColorRed(Node *fp, Node *&ffp) noexcept
  {
    assert(fp != Node::NullPtr);
    assert(ffp != Node::NullPtr);
    assert(LLINK(ffp) == fp or RLINK(ffp) == fp);
    assert(RLINK(fp) != Node::NullPtr);

    Node *p = RLINK(fp);

    if (COLOR(p) == RED)  
      return p; 

    Node *sp = LLINK(fp);

    if (COLOR(fp) == BLACK)
      {
        assert(COLOR(sp) == RED);
        rotate_to_right(fp, ffp);
        COLOR(fp) = RED;
        COLOR(sp) = BLACK;
        ffp = sp;
        sp = LLINK(fp);
      }

    if (COLOR(LLINK(p)) == BLACK and COLOR(RLINK(p)) == BLACK)
      {
        assert(COLOR(RLINK(fp)) == BLACK);
        assert(COLOR(LLINK(fp)) == BLACK);
        assert(COLOR(fp) == RED);

        COLOR(p) = RED;
        COLOR(fp) = BLACK;

        Node *np  = LLINK(sp);   // Nephew of p
        Node *snp = RLINK(sp);   // Sibling-nephew of p

        if (COLOR(snp) == BLACK and COLOR(np) == BLACK)
          {
            COLOR(sp) = RED;
            return p;
          }

        if (COLOR(np) == RED)
          {
            ffp = rotate_to_right(fp, ffp);
            COLOR(sp) = RED;
            COLOR(np) = BLACK;
            assert(ffp == sp);
            return p;
          }
          
        assert(COLOR(snp) == RED);

        rotate_to_left(sp, fp);
        ffp = rotate_to_right(fp, ffp);
        assert(ffp == snp);
      }
    return p;
  }

  /// Find successor and swap with node p for deletion
  static void findSuccAndSwap(Node *p, Node *&fp) noexcept
  {
    assert(p != Node::NullPtr);
    assert(RLINK(p) != Node::NullPtr);
    assert(fp != Node::NullPtr);
    assert(LLINK(fp) == p or RLINK(fp) == p);

    Node *fSucc  = p;
    Node *succ   = gotoRightAndColorRed(p, fp); 
    Node *ffSucc = fp;
    
    while (LLINK(succ) != Node::NullPtr)
      {
        ffSucc = fSucc;
        fSucc  = succ;
        succ   = gotoLeftAndColorRed(fSucc, ffSucc);
      }

    // Update parent of p to point to succ
    if (LLINK(fp) == p)
      LLINK(fp) = succ;
    else
      RLINK(fp) = succ;
    
    // Swap left branches
    LLINK(succ) = LLINK(p);
    LLINK(p)    = Node::NullPtr; 

    // Swap right branches (two cases)
    if (RLINK(p) == succ) 
      {
        RLINK(p)    = RLINK(succ); 
        RLINK(succ) = p;
        fSucc       = fp;
        fp          = succ;
      }
    else
      {
        Node *tmp    = fp;
        Node *succr  = RLINK(succ); 
          
        RLINK(succ)  = RLINK(p);
        LLINK(fSucc) = p;
        RLINK(p)     = succr;
        fp           = fSucc;
        fSucc        = tmp; 
      }

    // Swap colors
    Color tmp   = COLOR(succ);
    COLOR(succ) = COLOR(p); 
    COLOR(p)    = tmp;
  }

  /// Find predecessor and swap with node p for deletion
  static void findPredAndSwap(Node *p, Node *&fp) noexcept
  {
    assert(p != Node::NullPtr);
    assert(LLINK(p) != Node::NullPtr);
    assert(fp != Node::NullPtr);
    assert(LLINK(fp) == p or RLINK(fp) == p);

    Node *fPred  = p;
    Node *pred   = gotoLeftAndColorRed(p, fp);
    Node *ffPred = fp;
    
    while (RLINK(pred) != Node::NullPtr)
      {
        ffPred = fPred;
        fPred  = pred;
        pred   = gotoRightAndColorRed(fPred, ffPred);
      }

    // Update parent of p to point to pred
    if (LLINK(fp) == p)
      LLINK(fp) = pred;
    else
      RLINK(fp) = pred;
    
    // Swap right branches
    RLINK(pred) = RLINK(p);
    RLINK(p)    = Node::NullPtr; 

    // Swap left branches (two cases)
    if (LLINK(p) == pred) 
      {
        LLINK(p)    = LLINK(pred); 
        LLINK(pred) = p;
        fPred       = fp;
        fp          = pred;
      }
    else
      {
        Node *tmp    = fp;
        Node *predl  = LLINK(pred); 
          
        LLINK(pred)  = LLINK(p);
        RLINK(fPred) = p;
        LLINK(p)     = predl;
        fp           = fPred;
        fPred        = tmp; 
      }

    // Swap colors
    Color tmp   = COLOR(pred);
    COLOR(pred) = COLOR(p); 
    COLOR(p)    = tmp;
  }

  /// Color root red if safe (both children black)
  void colorRootAsRed() noexcept
  {
    if (COLOR(root) == RED)
      return;

    if (COLOR(LLINK(root)) == BLACK and COLOR(RLINK(root)) == BLACK)
      COLOR(root) = RED;      
  }

  /// Search for key while coloring nodes red for deletion. Each step
  /// leaves a valid red-black tree, so a comparison that throws leaves a
  /// valid tree with all its keys.
  Node* searchAndColorRed(const Key& key, Node *&fp)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    Node *p   = root;
    fp        = head;
    Node *ffp = fHead;

    colorRootAsRed();

    while (true)
      {
        if (equals(key, KEY(p)))
          return p;

        ffp = fp;
        fp  = p;

        if (less(key, KEY(p)))
          {
            if (LLINK(p) == Node::NullPtr)
              return p;
            p = gotoLeftAndColorRed(fp, ffp);
          }
        else
          {
            if (RLINK(p) == Node::NullPtr)
              return p;
            p = gotoRightAndColorRed(fp, ffp);
          }
      }
  }

  /// Remove node p and ensure it becomes a red leaf
  static void removeAndRendLeafRed(Node *p, Node *fp) noexcept
  {
    assert(p != Node::NullPtr);
    assert(fp != Node::NullPtr);
    assert(LLINK(fp) == p or RLINK(fp) == p);

    while (LLINK(p) != Node::NullPtr or RLINK(p) != Node::NullPtr)
      {
        if (RLINK(p) != Node::NullPtr)
          findSuccAndSwap(p, fp);
        else if (LLINK(p) != Node::NullPtr)
          findPredAndSwap(p, fp);
      }

    if (LLINK(fp) == p)
      LLINK(fp) = Node::NullPtr;
    else
      RLINK(fp) = Node::NullPtr;
  }

  /// Initialize header nodes
  void init() noexcept
  {
    RLINK(fHead) = head;
    COLOR(Node::NullPtr) = BLACK;
    COLOR(head) = BLACK;
    num_nodes = 0;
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
    other.num_nodes = 0;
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
        other.num_nodes = 0;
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
    num_nodes = 0;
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
  size_t size() const noexcept { return num_nodes; }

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

    return searchFlipColorsAndInsert(p);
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

    return searchFlipColorsAndInsertDup(p);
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
    return searchFlipColorsAndInsert(p);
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
    Node* p = root;
    while (p != Node::NullPtr)
      {
        if (equals(key, KEY(p)))
          return p;
        p = less(key, KEY(p)) ? LLINK(p) : RLINK(p);
      }
    return nullptr;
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
      
    Node *fp;
    Node *p = searchAndColorRed(key, fp);

    if (not equals(KEY(p), key))
      return nullptr;

    removeAndRendLeafRed(p, fp);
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
