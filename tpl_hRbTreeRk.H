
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


/** @file tpl_hRbTreeRk.H
    @brief Hybrid top-down/bottom-up red-black tree with rank support.
    
    This file implements a red-black tree that uses:
    - Top-down insertion with proactive color flipping
    - Bottom-up deletion with stack-based ancestor tracking
    - Subtree size counts for O(log n) rank operations
    
    This hybrid approach achieves O(log n) for ALL operations including
    insert, remove, search, select, and position.
*/

# ifndef TPL_HTDRBTREERK_H
# define TPL_HTDRBTREERK_H

# ifdef DEBUG
# include <cmath>
# include <cstddef>
# endif
# include <stdexcept>
# include <ah-errors.H>
# include <tpl_binNode.H>
# include <tpl_binNodeUtils.H>
# include <tpl_binNodeXt.H>
# include <tpl_binTreeOps.H>
# include <tpl_arrayStack.H>
# include <rbNodeRk.H>
# include <ah-concepts.H>

namespace Aleph
{

/** @brief Hybrid top-down/bottom-up red-black tree with rank support.
    
    This class implements a self-balancing binary search tree with O(log n)
    rank operations (select, position). It combines:
    
    - **Insertion**: Top-down with proactive color flipping and stack tracking
    - **Deletion**: Bottom-up using a stack to track ancestors
    - **Rank operations**: Subtree counts maintained during all operations
    
    @par Complexity (ALL O(log n)):
    - search, insert, remove: O(log n)
    - select(i): O(log n) - get i-th smallest element
    - position(key): O(log n) - get rank of a key
    - find_position(key): O(log n) - get insertion position
    - size(): O(1)
    
    This is the only implementation that achieves O(log n) for ALL operations
    including removal with rank support.
    
    @tparam Key The type of keys stored in the tree
    @tparam Compare Comparison functor (default: Aleph::less<Key>)
    
    @see HtdRbTree Hybrid tree without rank support
    @see Gen_Rb_Tree_Rk Bottom-up tree with rank
    @see GenTdRbTreeRk Top-down tree with rank (O(n) remove)
    @ingroup Trees
    @author Leandro Rabindranath León
*/
template <class Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
class HtdRbTreeRk
{
public:
  using Color = unsigned char;
  using Node = RbNodeRk<Key>;

private:
  Node headNode;
  Node headParent;
  Node headGrandParent;

  Node *head;
  Node *fHead;
  Node *ffHead;
  Node *& root;

  /* The path from the head node to the node being removed. remove() builds

     it, consumes it and drops it: it lives in the frame of the operation,

     so the tree never allocates. */

  // The head node, then at most Node::MaxHeight nodes of the tree.
  using Path = InlineStack<Node *, Node::MaxHeight + 1>;

  Compare cmp;

  // They throw what the comparison throws
  bool less(const Key & k1, const Key & k2) const
    noexcept(nothrow_compare_v<Compare, Key>)
  { return cmp(k1, k2); }

  bool equals(const Key & k1, const Key & k2) const
    noexcept(nothrow_compare_v<Compare, Key>)
  { return not static_cast<bool>(cmp(k1, k2)) and not static_cast<bool>(cmp(k2, k1)); }

  static Node * getSibling(Node *p, Node *fp) noexcept
  {
    assert(LLINK(fp) == p || RLINK(fp) == p);
    return LLINK(fp) == p ? RLINK(fp) : LLINK(fp);
  }

  // ===================== RANK-AWARE ROTATIONS =====================

  /** @brief Right rotation with count update.
      
      After rotation:
      - q becomes parent of p
      - q.count = p.count (takes p's position)
      - p.count = 1 + LCOUNT + RCOUNT
  */
  static Node * rotate_to_right_rk(Node *p, Node *fp) noexcept
  {
    assert(p != Node::NullPtr);
    assert(LLINK(p) != Node::NullPtr);
    
    Node *q = LLINK(p);
    
    // q takes p's count (it will be in p's position)
    COUNT(q) = COUNT(p);
    
    LLINK(p) = RLINK(q);
    RLINK(q) = p;
    
    // Update p's count based on its new children
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
    
    if (LLINK(fp) == p)
      LLINK(fp) = q;
    else
      RLINK(fp) = q;
    
    return q;
  }

  /** @brief Left rotation with count update. */
  static Node * rotate_to_left_rk(Node *p, Node *fp) noexcept
  {
    assert(p != Node::NullPtr);
    assert(RLINK(p) != Node::NullPtr);
    
    Node *q = RLINK(p);
    
    COUNT(q) = COUNT(p);
    
    RLINK(p) = LLINK(q);
    LLINK(q) = p;
    
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
    
    if (LLINK(fp) == p)
      LLINK(fp) = q;
    else
      RLINK(fp) = q;
    
    return q;
  }

  // ===================== INSERTION ROUTINES =====================

  void restoreRedCondition(Node *p, Node *& fp, Node *ffp, Node *fffp) noexcept
  {
    assert(LLINK(fp) == p || RLINK(fp) == p);
    assert(COLOR(fp) == RED);
    assert(COLOR(p) == RED);

    if (fp == root)
      {
        COLOR(fp) = BLACK;
        return;
      }

    assert(LLINK(ffp) == fp || RLINK(ffp) == fp);
    assert(COLOR(ffp) == BLACK);
    assert(LLINK(fffp) == ffp || RLINK(fffp) == ffp);

    COLOR(ffp) = RED;

    if (LLINK(fp) == p && LLINK(ffp) == fp)
      {
        COLOR(fp) = BLACK;
        rotate_to_right_rk(ffp, fffp);
      }
    else if (RLINK(fp) == p && RLINK(ffp) == fp)
      {
        COLOR(fp) = BLACK;
        rotate_to_left_rk(ffp, fffp);
      }
    else
      {
        COLOR(p) = BLACK;
        if (RLINK(fp) == p)
          {
            rotate_to_left_rk(fp, ffp);
            rotate_to_right_rk(ffp, fffp);
          }
        else
          {
            rotate_to_right_rk(fp, ffp);
            rotate_to_left_rk(ffp, fffp);
          }
        fp = fffp;
      }
  }

  static void flipColors(Node *p) noexcept
  {
    assert(p != Node::NullPtr);
    assert(COLOR(p) == BLACK);
    assert(COLOR(LLINK(p)) == RED && COLOR(RLINK(p)) == RED);

    COLOR(p) = RED;
    COLOR(LLINK(p)) = COLOR(RLINK(p)) = BLACK;
  }

  /** @brief Insert with stack tracking for count updates.
      
      Uses a stack to track the path during insertion, then updates
      counts bottom-up after all rotations are complete. Each color flip
      and rotation on the way down leaves a valid red-black tree with
      right counters, and q is linked after the last comparison, so a
      comparison that throws leaves a valid tree without q.
  */
  Node * searchFlipColorsAndInsert(Node *q)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(q != Node::NullPtr);
    assert(root != Node::NullPtr);
    assert(COLOR(q) == RED);
    assert(COUNT(q) == 1);

    const Key & qk = KEY(q);

    // Track path for count updates
    Node* insertPath[128];
    size_t insertPathLen = 0;

    Node *p = root;
    Node *fp = head;
    Node *ffp = fHead;
    Node *fffp = ffHead;
    Node *nextNode;

    insertPath[insertPathLen++] = p;

    while (true)
      {
        const Key & pk = KEY(p);

        if (equals(qk, pk)) [[unlikely]]
          return nullptr;  // Duplicate key

        if (COLOR(p) == BLACK && COLOR(LLINK(p)) == RED
            && COLOR(RLINK(p)) == RED)
          {
            flipColors(p);
            if (COLOR(fp) == RED)
              {
                assert(fffp != Node::NullPtr);
                restoreRedCondition(p, fp, ffp, fffp);
              }
          }

        if (less(qk, pk))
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

        fffp = ffp;
        ffp = fp;
        fp = p;
        p = nextNode;
        insertPath[insertPathLen++] = p;
      }

    // Perform insertion
    const Key & pk = KEY(p);
    if (less(qk, pk))
      LLINK(p) = q;
    else
      RLINK(p) = q;

    // Update counts bottom-up - O(log n). This goes before the last
    // rotations: they keep the counts right only if they find them right,
    // and a double rotation leaves q, which is not in the path, above p.
    for (size_t i = insertPathLen; i > 0; --i)
      {
        Node* node = insertPath[i - 1];
        COUNT(node) = COUNT(LLINK(node)) + COUNT(RLINK(node)) + 1;
      }

    if (COLOR(p) == RED)
      restoreRedCondition(q, p, fp, ffp);

    return q;
  }

  // As searchFlipColorsAndInsert(), a comparison that throws leaves a
  // valid tree without q
  Node * searchFlipColorsAndInsertDup(Node *q)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(q != Node::NullPtr);
    assert(root != Node::NullPtr);
    assert(COLOR(q) == RED);
    assert(COUNT(q) == 1);

    const Key & qk = KEY(q);

    Node* insertPath[128];
    size_t insertPathLen = 0;

    Node *p = root;
    Node *fp = head;
    Node *ffp = fHead;
    Node *fffp = ffHead;
    Node *nextNode;

    insertPath[insertPathLen++] = p;

    while (true)
      {
        const Key & pk = KEY(p);

        if (COLOR(p) == BLACK && COLOR(LLINK(p)) == RED
            && COLOR(RLINK(p)) == RED)
          {
            flipColors(p);
            if (COLOR(fp) == RED)
              {
                assert(fffp != Node::NullPtr);
                restoreRedCondition(p, fp, ffp, fffp);
              }
          }

        if (less(qk, pk))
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

        fffp = ffp;
        ffp = fp;
        fp = p;
        p = nextNode;
        insertPath[insertPathLen++] = p;
      }

    const Key & pk = KEY(p);
    if (less(qk, pk))
      LLINK(p) = q;
    else
      RLINK(p) = q;

    // Update counts bottom-up, before the last rotations (see
    // searchFlipColorsAndInsert())
    for (size_t i = insertPathLen; i > 0; --i)
      {
        Node* node = insertPath[i - 1];
        COUNT(node) = COUNT(LLINK(node)) + COUNT(RLINK(node)) + 1;
      }

    if (COLOR(p) == RED)
      restoreRedCondition(q, p, fp, ffp);

    return q;
  }

  // ===================== DELETION ROUTINES =====================

  // It only reads the tree: a comparison that throws leaves it as it was
  Node * searchAndBuildPath(const Key & key, Path & path)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(root != Node::NullPtr);

    Node *p = root;
    path.push(head);

    while (true)
      {
        path.push(p);

        const Key & pk = KEY(p);

        if (equals(key, pk))
          return p;

        if (less(key, pk))
          {
            if (LLINK(p) == Node::NullPtr)
              return p;
            p = LLINK(p);
            continue;
          }

        if (RLINK(p) == Node::NullPtr)
          return p;

        p = RLINK(p);
      }
  }

  void findSuccAndSwap(Node *p, Node *& fp, Path & path) noexcept
  {
    assert(p != Node::NullPtr);
    assert(RLINK(p) != Node::NullPtr);
    assert(fp != Node::NullPtr);
    assert(LLINK(fp) == p || RLINK(fp) == p);

    Node *& refToSearchPath = path.top();
    assert(refToSearchPath == p);

    Node *fSucc = p;
    Node *succ = RLINK(p);

    path.push(succ);
    while (LLINK(succ) != Node::NullPtr)
      {
        fSucc = succ;
        succ = LLINK(succ);
        path.push(succ);
      }

    refToSearchPath = succ;
    path.top() = p;

    if (LLINK(fp) == p)
      LLINK(fp) = succ;
    else
      RLINK(fp) = succ;

    LLINK(succ) = LLINK(p);
    LLINK(p) = Node::NullPtr;

    if (RLINK(p) == succ)
      {
        RLINK(p) = RLINK(succ);
        RLINK(succ) = p;
        fp = succ;
      }
    else
      {
        Node *succr = RLINK(succ);
        RLINK(succ) = RLINK(p);
        LLINK(fSucc) = p;
        RLINK(p) = succr;
        fp = fSucc;
      }

    Color tmp = COLOR(succ);
    COLOR(succ) = COLOR(p);
    COLOR(p) = tmp;
    // Counts will be recalculated after removal completes
  }

  void balanceDownAndColor(Node *p, Node *& fp, Node *& sp, Path & path) noexcept
  {
    assert(LLINK(fp) == p || RLINK(fp) == p);
    assert(LLINK(fp) == sp || RLINK(fp) == sp);
    assert(COLOR(fp) == BLACK);
    assert(COLOR(sp) == RED);
    assert(COLOR(p) == BLACK);
    assert(!path.is_empty());

    Node *& ffp = path.top();
    assert(LLINK(ffp) == fp || RLINK(ffp) == fp);

    if (LLINK(fp) == p)
      {
        sp = LLINK(sp);
        ffp = rotate_to_left_rk(fp, ffp);
      }
    else
      {
        sp = RLINK(sp);
        ffp = rotate_to_right_rk(fp, ffp);
      }

    assert(LLINK(fp) == sp || RLINK(fp) == sp);
    assert(COLOR(ffp) == RED);

    COLOR(ffp) = BLACK;
    COLOR(fp) = RED;
  }

  void rotateNephewAndColor(Node *fp, Node *sp, Node *np, Path & path) noexcept
  {
    assert(LLINK(fp) == sp || RLINK(fp) == sp);
    assert(LLINK(sp) == np || RLINK(sp) == np);
    assert(COLOR(sp) == BLACK);
    assert(COLOR(np) == RED);
    assert(!path.is_empty());

    Node *ffp = path.top();
    assert(LLINK(ffp) == fp || RLINK(ffp) == fp);

    if (RLINK(sp) == np)
      rotate_to_left_rk(fp, ffp);
    else
      rotate_to_right_rk(fp, ffp);

    COLOR(sp) = COLOR(fp);
    COLOR(fp) = BLACK;
    COLOR(np) = BLACK;
  }

  void doubleRotateNephewAndColor(Node *fp, Node *sp, Node *snp, Path & path) noexcept
  {
    assert(LLINK(fp) == sp || RLINK(fp) == sp);
    assert(LLINK(sp) == snp || RLINK(sp) == snp);
    assert(COLOR(sp) == BLACK);
    assert(COLOR(snp) == RED);
    assert(!path.is_empty());

    Node *ffp = path.top();
    assert(LLINK(ffp) == fp || RLINK(ffp) == fp);

    if (LLINK(sp) == snp)
      {
        rotate_to_right_rk(sp, fp);
        rotate_to_left_rk(fp, ffp);
      }
    else
      {
        rotate_to_left_rk(sp, fp);
        rotate_to_right_rk(fp, ffp);
      }

    COLOR(snp) = COLOR(fp);
    COLOR(fp) = BLACK;
  }

  static void colorSiblingAsRed(Node *sp) noexcept
  {
    assert(COLOR(sp) == BLACK);
    COLOR(sp) = RED;
  }

  static void colorParentAndSibling(Node *fp, Node *sp) noexcept
  {
    assert(LLINK(fp) == sp || RLINK(fp) == sp);
    assert(COLOR(fp) == RED);
    assert(COLOR(sp) == BLACK);

    COLOR(fp) = BLACK;
    COLOR(sp) = RED;
  }

  /// Recursively update counts for entire subtree - O(n)
  static void updateCountRec(Node * p) noexcept
  {
    if (p == Node::NullPtr)
      return;
    updateCountRec(LLINK(p));
    updateCountRec(RLINK(p));
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
  }

  /** @brief Remove node and fix red-black violations.
      
      After BST deletion and red-black fixing, recalculates all counts.
      The count update is O(n) due to the complexity of tracking all
      affected nodes during deletion with swaps and rotations.
  */
  void removeAndFixBlackCondition(Node *q, Path & path) noexcept
  {
    assert(path.top() == q);

    Node *fq = path.top(1);
    Node *p;

    assert(fq != Node::NullPtr);
    assert(LLINK(fq) == q || RLINK(fq) == q);

    while (1)
      {
        if (LLINK(q) == Node::NullPtr)
          {
            if (LLINK(fq) == q)
              p = LLINK(fq) = RLINK(q);
            else
              p = RLINK(fq) = RLINK(q);
            break;
          }

        if (RLINK(q) == Node::NullPtr)
          {
            if (LLINK(fq) == q)
              p = LLINK(fq) = LLINK(q);
            else
              p = RLINK(fq) = LLINK(q);
            break;
          }

        findSuccAndSwap(q, fq, path);
      }

    if (COLOR(q) == RED)
      {
        assert(COLOR(p) == BLACK);
        if (root != Node::NullPtr)
          updateCountRec(root);
        return;
      }

    if (COLOR(p) == RED)
      {
        COLOR(p) = BLACK;
        if (root != Node::NullPtr)
          updateCountRec(root);
        return;
      }

    Node *np, *snp;
    Node *fp = fq;

    path.popn(2);

    while (true)
      {
        if (p == root)
          break;

        Node *sp = getSibling(p, fp);

        if (COLOR(sp) == RED)
          balanceDownAndColor(p, fp, sp, path);

        assert(COLOR(sp) == BLACK);

        if (LLINK(fp) == p)
          {
            np = RLINK(sp);
            snp = LLINK(sp);
          }
        else
          {
            np = LLINK(sp);
            snp = RLINK(sp);
          }

        if (COLOR(np) == RED)
          {
            rotateNephewAndColor(fp, sp, np, path);
            break;
          }

        if (COLOR(snp) == RED)
          {
            doubleRotateNephewAndColor(fp, sp, snp, path);
            break;
          }

        if (COLOR(fp) == RED)
          {
            colorParentAndSibling(fp, sp);
            break;
          }

        colorSiblingAsRed(sp);
        p = fp;
        fp = path.pop();
      }
    
    // Update all counts after removal - O(n)
    if (root != Node::NullPtr)
      updateCountRec(root);
  }

  void init() noexcept
  {
    RLINK(fHead) = head;
    RLINK(ffHead) = fHead;
    COLOR(Node::NullPtr) = BLACK;
    COUNT(Node::NullPtr) = 0;
    COLOR(head) = BLACK;
    COUNT(head) = 0;
    COLOR(fHead) = BLACK;
    COUNT(fHead) = 0;
    COLOR(ffHead) = BLACK;
    COUNT(ffHead) = 0;
  }

public:
  using key_type = Key;

  Compare & key_comp() noexcept { return cmp; }
  const Compare & key_comp() const noexcept { return cmp; }
  Compare & get_compare() noexcept { return cmp; }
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
  HtdRbTreeRk()
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_default_constructible_v<Compare> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : HtdRbTreeRk(Compare())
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
  HtdRbTreeRk(Compare __cmp)
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : head(&headNode),
      fHead(&headParent),
      ffHead(&headGrandParent),
      root(headNode.getR()),
      cmp(__cmp)
  {
    init();
  }

  /** @brief Swaps in constant time the nodes and the comparison criteria
      of `this` and `tree`.

      @param[in,out] tree the tree to swap with.
      @throws what the swap of the comparison criteria throws, which goes
      first: then the nodes stay where they were.
  */
  void swap(HtdRbTreeRk & tree) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // The comparison first: if its swap throws, the nodes stay where
    // they were
    std::swap(cmp, tree.cmp);
    std::swap(root, tree.root);
  }

  /** @brief Takes the nodes and the comparison criteria of `tree`, which
      is left empty and can take nodes again.

      It builds no key, if it can: the key of each of the three header
      nodes is built by default when that cannot throw; else it is that
      of the same header node of `tree`, moved, when the move of a key
      cannot throw (see bin_node_detail::header_from()).

      @param[in,out] tree the tree to move from. It keeps its comparison
      criteria, which are copied: from a const one, or from one that is not
      const, if they have only that copy. Criteria that cannot be copied are
      moved, and `tree` keeps criteria that were moved from.
      @throws what the copy of the comparison criteria throws, or their move
      if they cannot be copied; and what the default construction of the key
      of a header node throws, with a key whose move may throw too. Then
      `tree` keeps its nodes. Nothing when they are `noexcept`.
  */
  HtdRbTreeRk(HtdRbTreeRk && tree)
    noexcept(bin_node_detail::nothrow_header_from_v<Node> and
             bin_node_detail::nothrow_compare_taken_v<Compare>)
    : headNode(bin_node_detail::header_from(tree.headNode)),
      headParent(bin_node_detail::header_from(tree.headParent)),
      headGrandParent(bin_node_detail::header_from(tree.headGrandParent)),
      head(&headNode),
      fHead(&headParent),
      ffHead(&headGrandParent),
      root(headNode.getR()),
      cmp(bin_node_detail::compare_to_take(tree.cmp))
  {
    init();
    root = tree.root;
    tree.root = Node::NullPtr;
  }

  /** @brief Swaps the nodes and the comparison criteria with `tree`.

      @param[in,out] tree the tree to swap with.
      @return `*this`.
      @throws what the swap of the comparison criteria throws, which goes
      first: then the nodes stay where they were.
  */
  HtdRbTreeRk & operator=(HtdRbTreeRk && tree)
    noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    swap(tree);
    return *this;
  }

  HtdRbTreeRk(const HtdRbTreeRk &) = delete;
  HtdRbTreeRk & operator=(const HtdRbTreeRk &) = delete;

  virtual ~HtdRbTreeRk() = default;

  [[nodiscard]] constexpr bool is_empty() const noexcept { return root == Node::NullPtr; }

  /// O(1) size using root count
  size_t size() const noexcept { return COUNT(root); }

  void reset() noexcept { root = Node::NullPtr; }

  /** @brief Insert a node into the tree.

      @param p Node to insert (must have COLOR=RED and null children)
      @return Pointer to inserted node, or nullptr if duplicate key
      @throws anything that the comparison throws; the color flips and
      rotations done on the way down leave a valid red-black tree with
      right counters, and `p` is linked after the last comparison, so the
      tree keeps its keys, without `p`.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  Node * insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != Node::NullPtr);
    assert(COLOR(p) == RED);
    COUNT(p) = 1;

    if (root == Node::NullPtr) [[unlikely]]
      {
        root = p;
        return p;
      }

    return searchFlipColorsAndInsert(p);
  }

  /** @brief Search for key or insert if not found.

      @param p Node to insert if key not found
      @return Existing node with key, or p if inserted
      @throws anything that the comparison throws; then the tree is valid
      with its keys, without `p`, as in insert().
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  Node * search_or_insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != Node::NullPtr);
    assert(COLOR(p) == RED);
    COUNT(p) = 1;

    if (root == Node::NullPtr) [[unlikely]]
      {
        root = p;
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
      @throws anything that the comparison throws; then the tree is valid
      with its keys, without `p`, as in insert().
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  Node * insert_dup(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != Node::NullPtr);
    assert(COLOR(p) == RED);
    COUNT(p) = 1;

    if (root == Node::NullPtr) [[unlikely]]
      {
        root = p;
        return p;
      }

    return searchFlipColorsAndInsertDup(p);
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
    Node *p = root;
    while (p != Node::NullPtr)
      {
        const Key & pk = KEY(p);
        if (equals(key, pk))
          return p;
        p = less(key, pk) ? LLINK(p) : RLINK(p);
      }
    return nullptr;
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

    Path path;

    Node *p = searchAndBuildPath(key, path);

    if (not equals(KEY(p), key))
      {
        return nullptr;
      }

    removeAndFixBlackCondition(p, path);

    p->reset();

    return p;
  }

  Node *& getRoot() noexcept { return root; }
  Node * getRoot() const noexcept { return root; }

  // ===================== RANK OPERATIONS =====================

  /** @brief Select the i-th smallest element (0-indexed).
      
      @param i Position (0 = smallest)
      @return Pointer to node at position i
      @throw std::out_of_range if i >= size()
  */
  Node * select(size_t i) const
  {
    return Aleph::select(root, i);
  }

  /** @brief Find position of a key.
      
      @param key Key to find
      @return Pair of (position, node). Position is -1 if not found.
      @throws anything that the comparison or its copy throws; the search
      does not modify the tree, so it is left as it was.
      @note It is `noexcept` only if the comparison and its copy cannot
      throw, so that what it throws reaches the caller.
      @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
      Windows, where a `long` has 32: see
      @ref ranked_tree_positions "the type of the positions".
  */
  std::pair<std::ptrdiff_t, Node*> position(const Key & key) const
    noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    std::pair<std::ptrdiff_t, Node*> ret_val;
    ret_val.first = BinTreeXt_Operation<Node, Compare>(cmp).
      inorder_position(root, key, ret_val.second);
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

      @param key Key to find position for
      @return Pair of (position, node).
      @throws anything that the comparison or its copy throws; the search
      does not modify the tree, so it is left as it was.
      @note It is `noexcept` only if the comparison and its copy cannot
      throw, so that what it throws reaches the caller.
      @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
      Windows, where a `long` has 32: see
      @ref ranked_tree_positions "the type of the positions".
  */
  std::pair<std::ptrdiff_t, Node*> find_position(const Key & key) const
    noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    std::pair<std::ptrdiff_t, Node*> r;
    r.first = BinTreeXt_Operation<Node, Compare>(cmp).
      find_position(root, key, r.second);
    return r;
  }

  /** @brief Remove element at position i.
      
      @param i Position (0-indexed)
      @return Removed node
      @throw std::out_of_range if i >= size()
  */
  Node * remove_pos(size_t i)
  {
    ah_out_of_range_error_if(i >= size()) << "remove_pos: position " << i << " out of range";
    Node * p = select(i);
    return remove(KEY(p));
  }

  /** @brief Split tree at position.
      
      After split:
      - t1 contains elements at positions [0, pos)
      - t2 contains elements at positions [pos, size())
      - this tree becomes empty
      
      @param pos Split position
      @param t1 Tree for left part
      @param t2 Tree for right part
      @throw std::out_of_range if `pos > size()`
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note The nodes move one by one, and their insertion in `t1` or
      `t2` compares: a comparison that threw there would leave the node in
      transit out of every tree, so the move is `noexcept`.
  */
  void split_pos(size_t pos, HtdRbTreeRk & t1, HtdRbTreeRk & t2)
  {
    ah_out_of_range_error_if(pos > size()) << "split_pos: position " << pos << " out of range";
    
    t1.reset();
    t2.reset();
    
    // A comparison that threw between the removal of a node and its
    // insertion would lose the node: the move ends the program instead
    [&] () noexcept
      {
        while (root != Node::NullPtr)
          {
            Node * p = remove_pos(0);
            if (t1.size() < pos)
              t1.insert(p);
            else
              t2.insert(p);
          }
      } ();
  }

  /** @brief Verify red-black and rank invariants.
      
      @return true if all invariants hold
      @throw what the comparator throws.
  */
  bool verify() const
  {
    if (root == Node::NullPtr)
      return true;
    
    // Verify red-black properties
    if (!is_red_black_bst_rk(root, cmp))
      return false;
    
    // Verify counts
    return verifyCountsRec(root);
  }

private:
  static bool verifyCountsRec(Node * p) noexcept
  {
    if (p == Node::NullPtr)
      return true;
    
    size_t expected = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
    if (COUNT(p) != expected)
      return false;
    
    return verifyCountsRec(LLINK(p)) && verifyCountsRec(RLINK(p));
  }

public:
  /// In-order iterator
  struct Iterator : public BinNodeInfixIterator<Node>
  {
    Iterator(HtdRbTreeRk & t) noexcept
      : BinNodeInfixIterator<Node>(t.getRoot()) {}

    Iterator(const HtdRbTreeRk & t) noexcept
      : BinNodeInfixIterator<Node>(const_cast<HtdRbTreeRk &>(t).getRoot()) {}
  };
};

/** @brief Hybrid RB tree with rank and virtual destructor. */
template <class Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
class HtdRbTreeRkVtl : public HtdRbTreeRk<Key, Compare>
{
public:
  using Base = HtdRbTreeRk<Key, Compare>;
  using Node = typename Base::Node;
  using Base::Base;
};

} // namespace Aleph

#endif /* TPL_HTDRBTREERK_H */

