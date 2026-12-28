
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


/** @file tpl_rbRk.H
 *  @brief Red-Black tree with rank (order statistics).
 *
 *  Bottom-up RB tree augmented with subtree sizes for
 *  order statistics queries.
 *
 *  ## Features
 *  - select(k): O(log n) k-th element
 *  - position(x): O(log n) rank of element
 *  - split_pos(): Split at position
 *
 *  @see tpl_rb_tree.H Base RB tree
 *  @see tpl_avlRk.H AVL with rank
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_RBRK_H
# define TPL_RBRK_H

# include <cstddef>
# include <ahFunction.H>
# include <tpl_arrayStack.H>
# include <tpl_binNodeUtils.H>
# include <tpl_binNodeXt.H>
# include <tpl_binTreeOps.H>
# include <tpl_balancedTree.H>
# include <rbNodeRk.H>
# include <ah-errors.H>
# include <ah-concepts.H>

namespace Aleph {

/** @brief Red-black tree with rank support (select/position operations).

    This class extends the standard red-black tree with subtree size counts,
    enabling efficient O(log n) rank-based operations:
    
    - **select(i)**: Get the i-th smallest element (0-indexed)
    - **position(key)**: Get the rank/position of a key
    - **find_position(key)**: Get insertion position even if key doesn't exist
    - **split_pos(pos, t1, t2)**: Split tree at a position
    - **remove_pos(i)**: Remove element at position i
    
    @par How it works:
    Each node stores a `count` field representing the number of nodes in its
    subtree (including itself). Rotations update these counts to maintain the
    invariant. This adds O(1) overhead per rotation but enables O(log n) ranked
    operations.
    
    @par Complexity:
    - All basic operations (search, insert, remove): O(log n)
    - Rank operations (select, position): O(log n)
    - Space: O(n) + O(log n) for stack during operations
    
    @par Example:
    @code
    Rb_Tree_Rk<int> tree;
    for (int i = 0; i < 100; ++i)
        tree.insert(new Rb_Tree_Rk<int>::Node(i));
    
    // Get 50th smallest element
    auto node = tree.select(49);  // 0-indexed, returns node with key 49
    
    // Get position of key 42
    auto [pos, found] = tree.position(42);  // pos = 42, found points to node
    @endcode
    
    @tparam NodeType Node template (RbNodeRk or RbNodeRkVtl).
    @tparam Key The type of keys stored in the tree.
    @tparam Compare Comparison functor for ordering keys.
    
    @see Gen_Rb_Tree Basic red-black tree without rank support.
    @see GenTdRbTreeRk Top-down red-black with rank.
    @ingroup Trees
*/
template <template <typename> class NodeType, typename Key, class Compare>
    requires StrictWeakOrder<Compare, Key>
class Gen_Rb_Tree_Rk
{
public:

  typedef NodeType<Key> Node;

private:

  Node head_node;
  Node * head;
  Node *& root;
  Compare cmp;
  static constexpr signed char CmpLess = -1;
  static constexpr signed char CmpEqual = 0;
  static constexpr signed char CmpGreater = 1;

  /* The path from the head node to the node an operation works on. Each
     operation builds it, consumes it and drops it: it lives in the frame
     of the operation, so the tree never allocates. */
  // The head node, then at most Node::MaxHeight nodes of the tree.
  using Path = InlineStack<Node *, Node::MaxHeight + 1>;

  /// Search for key and stack ancestors (optimistic duplicate detection).
  /// It only reads the tree, so it lets through what the comparison throws,
  /// as the operations that call it do.
  Node * search_and_stack_rb(const Key & key,
                             signed char & cmp_result, Path & path)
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

  Node * search_dup_and_stack_rb(const Key & key,
                                 signed char & cmp_result, Path & path)
  {
    Node * p = root;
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

  // Rotate to right with counter update
  Node * rotate_to_right_rk(Node * p, Node * pp) noexcept
  {
    assert(p != Node::NullPtr);
    assert(pp != Node::NullPtr);
    assert(LLINK(pp) == p or RLINK(pp) == p);

    Node * q = LLINK(p);
    LLINK(p) = RLINK(q);
    RLINK(q) = p;

    // Update counters
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
    COUNT(q) = COUNT(LLINK(q)) + COUNT(RLINK(q)) + 1;

    if (LLINK(pp) == p)
      LLINK(pp) = q;
    else
      RLINK(pp) = q;

    return q;
  }

  // Rotate to left with counter update
  Node * rotate_to_left_rk(Node * p, Node * pp) noexcept
  {
    assert(p != Node::NullPtr);
    assert(pp != Node::NullPtr);
    assert(LLINK(pp) == p or RLINK(pp) == p);

    Node * q = RLINK(p);
    RLINK(p) = LLINK(q);
    LLINK(q) = p;

    // Update counters
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
    COUNT(q) = COUNT(LLINK(q)) + COUNT(RLINK(q)) + 1;

    if (LLINK(pp) == p)
      LLINK(pp) = q;
    else
      RLINK(pp) = q;

    return q;
  }

  void fix_red_condition(Node * p, Path & path)
  {
    assert(COLOR(p) == RED);

    while (p != root)
      {
        Node * pp = path.pop();
        if (COLOR(pp) == BLACK)
          break;

        if (root == pp)
          {
            COLOR(root) = BLACK;
            break;
          }

        Node * ppp = path.pop();
        Node * spp = LLINK(ppp) == pp ? RLINK(ppp) : LLINK(ppp);

        if (COLOR(spp) == RED)
          {
            COLOR(ppp) = RED;
            COLOR(pp) = BLACK;
            COLOR(spp) = BLACK;
            p = ppp;
            continue;
          }

        Node * pppp = path.pop();
        if (LLINK(pp) == p and LLINK(ppp) == pp)
          {
            rotate_to_right_rk(ppp, pppp);
            COLOR(pp) = BLACK;
          }
        else if (RLINK(pp) == p and RLINK(ppp) == pp)
          {
            rotate_to_left_rk(ppp, pppp);
            COLOR(pp) = BLACK;
          }
        else
          {
            if (RLINK(pp) == p)
              {
                rotate_to_left_rk(pp, ppp);
                rotate_to_right_rk(ppp, pppp);
              }
            else
              {
                rotate_to_right_rk(pp, ppp);
                rotate_to_left_rk(ppp, pppp);
              }
            COLOR(p) = BLACK;
          }

        COLOR(ppp) = RED;
        break;
      }
  }

  void find_succ_and_swap(Node * p, Node *& pp, Path & path)
  {
    Node *& ref_path_top = path.top();

    Node * fSucc = p;
    Node * succ = RLINK(p);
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
        Node * succr = RLINK(succ);
        RLINK(succ) = RLINK(p);
        LLINK(fSucc) = p;
        RLINK(p) = succr;
        pp = fSucc;
      }

    std::swap(COLOR(succ), COLOR(p));
    COUNT(succ) = COUNT(p);  // Copy counter to successor position
  }

  void fix_black_condition(Node * p, Path & path)
  {
    if (COLOR(p) == RED)
      {
        COLOR(p) = BLACK;
        return;
      }

    Node * pp = path.popn(2);
    while (p != root)
      {
        assert(LLINK(pp) == p or RLINK(pp) == p);
        assert(LLINK(path.top()) == pp or RLINK(path.top()) == pp);

        Node * sp = LLINK(pp) == p ? RLINK(pp) : LLINK(pp);
        if (COLOR(sp) == RED)
          {
            Node *& ppp = path.top();

            if (LLINK(pp) == p)
              {
                sp = LLINK(sp);
                ppp = rotate_to_left_rk(pp, ppp);
              }
            else
              {
                sp = RLINK(sp);
                ppp = rotate_to_right_rk(pp, ppp);
              }

            COLOR(ppp) = BLACK;
            COLOR(pp) = RED;
          }

        Node * np, * snp;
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
            Node * ppp = path.top();

            if (RLINK(sp) == np)
              rotate_to_left_rk(pp, ppp);
            else
              rotate_to_right_rk(pp, ppp);

            COLOR(sp) = COLOR(pp);
            COLOR(pp) = BLACK;
            COLOR(np) = BLACK;

            return;
          }

        if (COLOR(snp) == RED)
          {
            Node * ppp = path.top();

            if (LLINK(sp) == snp)
              {
                rotate_to_right_rk(sp, pp);
                rotate_to_left_rk(pp, ppp);
              }
            else
              {
                rotate_to_left_rk(sp, pp);
                rotate_to_right_rk(pp, ppp);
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

  // Update counters along the stack after insertion
  void update_counters_after_insertion(const Path & path) noexcept
  {
    // Stack contains: [head, ..., nodes in path, ..., closest to insertion]
    // top(0) = closest node, top(size-1) = head (don't update)
    const size_t sz = path.size();
    for (size_t i = 0; i < sz - 1; ++i)
      ++COUNT(path.top(i));
  }

  // Update counters along the stack after deletion
  void update_counters_after_deletion(const Path & path) noexcept
  {
    const size_t sz = path.size();
    for (size_t i = 0; i < sz - 1; ++i)
      --COUNT(path.top(i));
  }

public:

  typedef Key key_type;

  Compare & key_comp() noexcept { return cmp; }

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
  Gen_Rb_Tree_Rk()
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_default_constructible_v<Compare> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : Gen_Rb_Tree_Rk(Compare())
  {
    // empty
  }

  /** @brief Builds an empty tree with the comparison criteria `cmp_arg`.

      @param[in] cmp_arg the comparison criteria, which the tree copies.
      @throws what the default construction of the key of a header node
      or the copy of `cmp_arg` throws; nothing when both are `noexcept`. The
      copy is from a `Compare` that is not const, which a comparison may
      have apart from the one from a const one.
  */
  Gen_Rb_Tree_Rk(Compare cmp_arg)
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : head(&head_node), root(head_node.getR()),
      cmp(cmp_arg)
  { /* empty */ }

  /** @brief Swaps in constant time the nodes and the comparison criteria
      of `this` and `tree`.

      @param[in,out] tree the tree to swap with.
      @throws what the swap of the comparison criteria throws, which goes
      first: then the nodes stay where they were.
  */
  void swap(Gen_Rb_Tree_Rk & tree) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // The comparison first: if its swap throws, the nodes stay where
    // they were
    std::swap(cmp, tree.cmp);
    std::swap(root, tree.root);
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
  Gen_Rb_Tree_Rk(Gen_Rb_Tree_Rk && tree)
    noexcept(bin_node_detail::nothrow_header_from_v<Node> and
             bin_node_detail::nothrow_compare_taken_v<Compare>)
    : head_node(bin_node_detail::header_from(tree.head_node)),
      head(&head_node), root(head_node.getR()),
      cmp(bin_node_detail::compare_to_take(tree.cmp))
  {
    root = tree.root;
    tree.root = Node::NullPtr;
  }

  /** @brief Takes the nodes and the comparison criteria of `tree`, which is left empty.

      @param[in,out] tree the tree to move from.
      @return `*this`.
      @throws what the move assignment of the comparison criteria throws,
      which goes first: then the nodes stay where they were.
  */
  Gen_Rb_Tree_Rk & operator = (Gen_Rb_Tree_Rk && tree)
    noexcept(std::is_nothrow_move_assignable_v<Compare>)
  {
    if (this != &tree)
      {
        // The comparison first: if its move throws, no tree has changed
        cmp = std::move(tree.cmp);
        root = tree.root;
        tree.root = Node::NullPtr;
      }
    return *this;
  }

  virtual ~Gen_Rb_Tree_Rk() = default;

  Node * search(const Key & key)
  {
    Node * retVal = Aleph::searchInBinTree<Node, Compare>(root, key, cmp);
    return retVal == Node::NullPtr ? nullptr : retVal;
  }

  Node *& getRoot() noexcept { return root; }

  [[nodiscard]] bool is_empty() const noexcept { return root == Node::NullPtr; }

  [[nodiscard]] size_t size() const noexcept { return COUNT(root); }

  Node * insert(Node * p)
  {
    assert(p != nullptr and p != Node::NullPtr);
    assert(COLOR(p) == RED);

    if (root == Node::NullPtr)
      return root = p;

    signed char cmp_result = CmpEqual;
    Path path;
    Node * q = search_and_stack_rb(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(q) = p;
    else if (cmp_result == CmpGreater)
      RLINK(q) = p;
    else
      return nullptr;

    update_counters_after_insertion(path);
    fix_red_condition(p, path);

    return p;
  }

  Node * search_or_insert(Node * p)
  {
    assert(p != nullptr and p != Node::NullPtr);
    assert(COLOR(p) == RED);

    if (root == Node::NullPtr)
      return root = p;

    signed char cmp_result = CmpEqual;
    Path path;
    Node * q = search_and_stack_rb(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(q) = p;
    else if (cmp_result == CmpGreater)
      RLINK(q) = p;
    else
      return q;

    update_counters_after_insertion(path);
    fix_red_condition(p, path);

    return p;
  }

  Node * insert_dup(Node * p)
  {
    assert(p != nullptr and p != Node::NullPtr);
    assert(COLOR(p) == RED);

    if (root == Node::NullPtr)
      return root = p;

    signed char cmp_result = CmpEqual;
    Path path;
    Node * q = search_dup_and_stack_rb(KEY(p), cmp_result, path);
    if (cmp_result == CmpLess)
      LLINK(q) = p;
    else
      RLINK(q) = p;

    update_counters_after_insertion(path);
    fix_red_condition(p, path);

    return p;
  }

  [[nodiscard]] bool verify() const { return is_red_black_bst_rk(root, cmp) and check_rank_tree(root); }

  Node * remove(const Key & key)
  {
    if (root == Node::NullPtr)
      return nullptr;

    signed char cmp_result = CmpEqual;
    Path path;
    Node * q = search_and_stack_rb(key, cmp_result, path);
    if (cmp_result != CmpEqual)
      return nullptr;

    Node * pq = path.top(1);
    Node * p;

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

    update_counters_after_deletion(path);

    if (COLOR(q) == BLACK)
      fix_black_condition(p, path);

    q->reset();

    return q;
  }

  /** Return the i-th node in order sense.

      @param[in] i inorder position of node to be selected
      @return a pointer to the i-th node inorder sense
      @throw out_of_range if i is greater or equal than the number
      of nodes of tree
  */
  Node * select(const size_t i) const
  {
    return Aleph::select(root, i);
  }

  /** @brief Compute the inorder position of a key.

      @param[in] key to be searched
      @return a pair with the inorder position and the node pointer.
      If key is not found, position is -1.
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

      @param[in] key to be searched
      @return a pair with the position and the node pointer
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
    std::pair<std::ptrdiff_t, Node*> r(-2, nullptr);

    r.first = BinTreeXt_Operation<Node, Compare>(cmp).
      find_position(root, key, r.second);

    return r;
  }

  /** @brief Join this tree exclusively with another tree.

      All keys in this tree must be less than all keys in t, or equal to
      its greatest one.
      After the operation, t becomes empty and this tree contains all nodes.

      @param[in,out] t tree to join with (will be empty after)
      @note \f$O(\lg n + \lg m)\f$, where n and m are the sizes of the two
      trees. It makes no comparison: that the keys are in order is not
      checked.
  */
  void join_exclusive(Gen_Rb_Tree_Rk &t) noexcept
  {
    Node *all = join_balanced<Rb_Subtree<Node>>(root, t.root);
    t.root = Node::NullPtr;
    root = all;
  }

  /** Split tree by key.

      After the operation:
      - t1 contains all keys < key
      - t2 contains all keys > key
      - This tree becomes empty

      If several nodes have the key, one of them is returned, those before
      it stay in t1 and those after it in t2.

      @param[in] key the splitting key
      @param[in,out] t1 tree to receive keys < key
      @param[in,out] t2 tree to receive keys > key
      @return pointer to node containing key, or nullptr if not found
      @throws anything that the comparison throws, if t1 and t2 are empty;
      then no tree has changed.
      @pre If t1 or t2 are not empty, the comparison does not throw when
      their nodes are inserted; if it does, the program ends
      (`std::terminate()`).
      @note \f$O(\lg n)\f$, where n is the number of nodes of this tree, if
      t1 and t2 are empty. If one of them is not, the nodes that it receives
      are inserted into it one by one.
  */
  Node *split_key(const Key &key, Gen_Rb_Tree_Rk &t1, Gen_Rb_Tree_Rk &t2)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    return split_balanced_by_key<Rb_Subtree<Node>>(*this, key, t1, t2);
  }

  /** Split tree by key including duplicates.

      After the operation:
      - t1 contains all keys <= key
      - t2 contains all keys > key
      - This tree becomes empty

      @param[in] key the splitting key
      @param[in,out] t1 tree to receive keys <= key
      @param[in,out] t2 tree to receive keys > key
      @throws anything that the comparison throws, if t1 and t2 are empty;
      then no tree has changed.
      @pre If t1 or t2 are not empty, the comparison does not throw when
      their nodes are inserted; if it does, the program ends
      (`std::terminate()`).
      @note \f$O(\lg n)\f$ if t1 and t2 are empty, as split_key().
  */
  void split_key_dup(const Key &key, Gen_Rb_Tree_Rk &t1, Gen_Rb_Tree_Rk &t2)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    split_balanced_by_dup_key<Rb_Subtree<Node>>(*this, key, t1, t2);
  }

  /** Split tree by inorder position.

      After the operation:
      - t1 contains nodes at positions [0, pos)
      - t2 contains nodes at positions [pos, size)
      - This tree becomes empty

      @param[in] pos the splitting position (0-based); if it is not less
      than the size of the tree, all the nodes go to t1
      @param[in,out] t1 tree to receive positions [0, pos)
      @param[in,out] t2 tree to receive positions [pos, size)
      @pre If t1 or t2 are not empty, the comparison does not throw; if it
      does, the program ends (`std::terminate()`).
      @note \f$O(\lg n)\f$, without any comparison, if t1 and t2 are empty.
      If one of them is not, the nodes that it receives are inserted into it
      one by one.
  */
  void split_pos(size_t pos, Gen_Rb_Tree_Rk &t1, Gen_Rb_Tree_Rk &t2) noexcept
  {
    split_balanced_by_pos<Rb_Subtree<Node>>(*this, pos, t1, t2);
  }

  /** Iterator on nodes of the tree.

      The visit order is inorder.

      @ingroup Trees
  */
  class Iterator : public BinTreeXt_Iterator<Gen_Rb_Tree_Rk, Node, Key, Compare>
  {
    using Base = BinTreeXt_Iterator<Gen_Rb_Tree_Rk, Node, Key, Compare>;

  public:

    using Base::Base;
    using Base::operator=;
  }; // end class Iterator
};


/** Red-Black binary search tree with nodes without virtual destructor and
    with subtree counters for select/position operations.

    @param Key key type stored in the tree nodes.
    @param Compare comparison functor between keys.
    @see Rb_Tree_Rk_Vtl
    @ingroup Trees
*/
template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Rb_Tree_Rk : public Gen_Rb_Tree_Rk<RbNodeRk, Key, Compare>
{
  using Base = Gen_Rb_Tree_Rk<RbNodeRk, Key, Compare>;
  using Base::Base;
};


/** Red-Black binary search tree with virtual destructor in its nodes and
    with subtree counters for select/position operations.

    @param Key key type stored in the tree nodes.
    @param Compare comparison functor between keys.
    @see Rb_Tree_Rk
    @ingroup Trees
*/
template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Rb_Tree_Rk_Vtl : public Gen_Rb_Tree_Rk<RbNodeRkVtl, Key, Compare>
{
  using Base = Gen_Rb_Tree_Rk<RbNodeRkVtl, Key, Compare>;
  using Base::Base;
};


} // end namespace Aleph

# endif // TPL_RBRK_H
