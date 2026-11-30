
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

private:
  Node head_node;                    ///< Sentinel header node
  Node *head;                        ///< Pointer to sentinel
  Node *& root;                      ///< Reference to root (right child of head)
  Compare cmp;                       ///< Comparison functor
  size_t num_nodes;                  ///< Number of nodes in tree
  static constexpr signed char CmpLess = -1;
  static constexpr signed char CmpEqual = 0;
  static constexpr signed char CmpGreater = 1;

  /* The path from the head node to the node an operation works on. Each
     operation builds it, consumes it and drops it: it lives in the frame
     of the operation, so the tree never allocates. */
  // The head node, then at most Node::MaxHeight nodes of the tree.
  using Path = InlineStack<Node *, Node::MaxHeight + 1>;

  /// Search for key and stack ancestors (optimistic duplicate detection).
  /// It only reads the tree: a comparison that throws leaves it as it was.
  Node * search_and_stack_rb(const Key & key,
                             signed char & cmp_result, Path & path)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    Node *p = root;
    Node *candidate = nullptr;  // Tracks potential duplicate when going right
    size_t candidate_pos = 0;   // Stack size when candidate was set

    path.push(head);
    do
      {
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
      }
    while (p != Node::NullPtr);

    // Optimistic duplicate check: when going right, key >= KEY(candidate)
    // If also KEY(candidate) >= key (i.e., not less), then key == KEY(candidate)
    if (candidate != nullptr and not static_cast<bool>(cmp(KEY(candidate), key))) [[unlikely]]
      {
        cmp_result = CmpEqual;
        // Truncate stack: remove nodes pushed after candidate
        const size_t to_pop =
            path.size() > candidate_pos ?
            path.size() - candidate_pos : 0;
        if (to_pop > 0)
          path.popn(to_pop);
        return candidate;
      }

    return path.top();
  }

  /// Search for insertion point (allows duplicates) and stack ancestors.
  /// It only reads the tree: a comparison that throws leaves it as it was.
  Node * search_dup_and_stack_rb(const Key & key,
                                 signed char & cmp_result, Path & path)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    Node *p = root;
    path.push(head);
    cmp_result = CmpEqual;
    do
      {
        path.push(p);
        const Key & pk = KEY(p);
        if (cmp(key, pk))
          {
            cmp_result = CmpLess;
            p = LLINK(p);
          }
        else
          {
            cmp_result = CmpGreater;
            p = RLINK(p);
          }
      }
    while (p != Node::NullPtr);

    return path.top();
  }

  /// Fix red-red violation after insertion
  void fix_red_condition(Node *p, Path & path) noexcept
  {
    assert(COLOR(p) == RED);

    while (p != root)
      {
        Node *pp = path.pop();  // parent of p
        if (COLOR(pp) == BLACK)     // is p's parent black?
          break;                    // yes ==> no consecutive reds ==> done

        if (root == pp)             // is p a direct child of the root?
          {
            COLOR(root) = BLACK;
            break;
          }

        Node *ppp = path.pop();  // grandparent of p
        Node *spp = LLINK(ppp) == pp ? RLINK(ppp) : LLINK(ppp);  // uncle
        
        if (COLOR(spp) == RED)       // is p's uncle red?
          {
            COLOR(ppp) = RED;
            COLOR(pp) = BLACK;
            COLOR(spp) = BLACK;
            p = ppp;
            continue;
          }

        Node *pppp = path.pop();  // great-grandparent of p
        if (LLINK(pp) == p and LLINK(ppp) == pp)
          {
            rotate_to_right(ppp, pppp);
            COLOR(pp) = BLACK;
          }
        else if (RLINK(pp) == p and RLINK(ppp) == pp)
          {
            rotate_to_left(ppp, pppp);
            COLOR(pp) = BLACK;
          }
        else
          {
            if (RLINK(pp) == p)
              {
                rotate_to_left(pp, ppp);
                rotate_to_right(ppp, pppp);
              }
            else
              {
                rotate_to_right(pp, ppp);
                rotate_to_left(ppp, pppp);
              }
            COLOR(p) = BLACK;
          }

        COLOR(ppp) = RED;
        break;
      }
  }

  /// Find successor and swap with node being deleted
  void find_succ_and_swap(Node *p, Node *& pp, Path & path) noexcept
  {
    Node *& ref_path_top = path.top();

    Node *fSucc = p;
    Node *succ = RLINK(p);
    path.push(succ);

    while (LLINK(succ) != Node::NullPtr)
      {
        fSucc = succ;
        succ = LLINK(succ);
        path.push(succ);
      }

    ref_path_top = succ;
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

    std::swap(COLOR(succ), COLOR(p));
  }

  /// Fix black-height violation after deletion
  void fix_black_condition(Node *p, Path & path) noexcept
  {
    if (COLOR(p) == RED)
      {
        COLOR(p) = BLACK;
        return;
      }

    Node *pp = path.popn(2);
    while (p != root)
      {
        assert(LLINK(pp) == p or RLINK(pp) == p);
        assert(LLINK(path.top()) == pp or RLINK(path.top()) == pp);

        Node *sp = LLINK(pp) == p ? RLINK(pp) : LLINK(pp);
        if (COLOR(sp) == RED)
          {
            Node *& ppp = path.top();

            if (LLINK(pp) == p)
              {
                sp = LLINK(sp);
                ppp = rotate_to_left(pp, ppp);
              }
            else
              {
                sp = RLINK(sp);
                ppp = rotate_to_right(pp, ppp);
              }

            COLOR(ppp) = BLACK;
            COLOR(pp) = RED;
          }

        Node *np, *snp;
        if (LLINK(pp) == p)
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
            Node *ppp = path.top();

            if (RLINK(sp) == np)
              rotate_to_left(pp, ppp);
            else
              rotate_to_right(pp, ppp);

            COLOR(sp) = COLOR(pp);
            COLOR(pp) = BLACK;
            COLOR(np) = BLACK;

            return;
          }

        if (COLOR(snp) == RED)
          {
            Node *ppp = path.top();

            if (LLINK(sp) == snp)
              {
                rotate_to_right(sp, pp);
                rotate_to_left(pp, ppp);
              }
            else
              {
                rotate_to_left(sp, pp);
                rotate_to_right(pp, ppp);
              }

            COLOR(snp) = COLOR(pp);
            COLOR(pp) = BLACK;

            return;
          }

        if (COLOR(pp) == RED)
          {
            COLOR(pp) = BLACK;
            COLOR(sp) = RED;
            return;
          }

        COLOR(sp) = RED;
        p = pp;
        pp = path.pop();
      }
  }

  /// Initialize tree state
  void init() noexcept
  {
    num_nodes = 0;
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
      cmp(__cmp), num_nodes(0)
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
    tree.num_nodes = 0;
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
        tree.num_nodes = 0;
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
    Node *p = root;
    while (p != Node::NullPtr)
      {
        if (cmp(key, KEY(p)))
          p = LLINK(p);
        else if (cmp(KEY(p), key))
          p = RLINK(p);
        else
          return p;
      }
    return nullptr;
  }

  /// Get reference to root pointer
  Node *& getRoot() noexcept { return root; }
  
  /// Get const root pointer
  Node * getRoot() const noexcept { return root; }

  /// Returns true if the tree is empty
  bool is_empty() const noexcept { return root == Node::NullPtr; }

  /// Returns the number of nodes in the tree (O(1))
  size_t size() const noexcept { return num_nodes; }

  /// Reset tree to empty state (does not free nodes)
  void reset() noexcept
  {
    root = Node::NullPtr;
    num_nodes = 0;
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

    signed char cmp_result = CmpEqual;
    Path path;
    Node *q = search_and_stack_rb(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(q) = p;
    else if (cmp_result == CmpGreater)
      RLINK(q) = p;
    else
      return nullptr;  // duplicate key
    
    ++num_nodes;
    fix_red_condition(p, path);

    return p;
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

    signed char cmp_result = CmpEqual;
    Path path;
    Node *q = search_and_stack_rb(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(q) = p;
    else if (cmp_result == CmpGreater)
      RLINK(q) = p;
    else
      return q;  // return existing node
    
    ++num_nodes;
    fix_red_condition(p, path);

    return p;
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

    signed char cmp_result = CmpEqual;
    Path path;
    Node *q = search_dup_and_stack_rb(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(q) = p;
    else
      RLINK(q) = p;

    ++num_nodes;
    fix_red_condition(p, path);

    return p;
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

    signed char cmp_result = CmpEqual;
    Path path;
    Node *q = search_and_stack_rb(key, cmp_result, path);
    if (cmp_result != CmpEqual)
      return nullptr;

    Node *pq = path.top(1);
    Node *p;
    while (true)
      {
        if (LLINK(q) == Node::NullPtr)
          {
            if (LLINK(pq) == q)
              p = LLINK(pq) = RLINK(q);
            else
              p = RLINK(pq) = RLINK(q);
            break;
          }

        if (RLINK(q) == Node::NullPtr)
          {
            if (LLINK(pq) == q)
              p = LLINK(pq) = LLINK(q);
            else
              p = RLINK(pq) = LLINK(q);
            break;
          }

        find_succ_and_swap(q, pq, path);
      }

    if (COLOR(q) == BLACK)
      fix_black_condition(p, path);

    q->reset();
    --num_nodes;

    return q;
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
