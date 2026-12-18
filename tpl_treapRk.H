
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


/** @file tpl_treapRk.H
 *  @brief Treap with rank (order statistics).
 *
 *  Randomized BST augmented with subtree sizes.
 *  Simple implementation with expected O(log n).
 *
 *  ## Features
 *  - select(k): Expected O(log n)
 *  - position(x): Expected O(log n)
 *  - Implicit keys possible
 *
 *  @see tpl_treap.H Base treap
 *  @see tpl_rbRk.H Deterministic alternative
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_TREAPRK_H
# define TPL_TREAPRK_H

# include <cstddef>
# include <limits>
# include <type_traits>
# include <ah-random.H>
# include <ahFunction.H>
# include <tpl_binTreeOps.H>
# include <treapNode.H>
# include <ah-errors.H>
# include <ah-concepts.H>

using namespace Aleph;

namespace Aleph {

class TreapRkNode_Data
{
  unsigned long priority;

  size_t count;

public:

  TreapRkNode_Data() noexcept : priority(Max_Priority), count(1)
  {
    /* empty */
  }

  TreapRkNode_Data(SentinelCtor) noexcept : priority(Max_Priority), count(0)
  {
    /* empty */
  }

  unsigned long & getPriority() noexcept { return priority; }

  size_t & getCount() noexcept { return count; }

  void reset() noexcept { count = 1; }
};

  DECLARE_BINNODE_SENTINEL(Treap_Rk_Node, 80, TreapRkNode_Data);

  /** @brief Extended Treap with rank support for O(log n) indexed access.

      TreapRk is a Treap (tree + heap) that extends the basic treap with
      subtree size counters (COUNT), enabling O(log n) access by rank
      (inorder position). This allows treating the tree like a sorted
      dynamic array with efficient indexed operations.

      @par Treap Properties (from base Treap):
      - Keys follow BST ordering: left < parent < right
      - Priorities follow max-heap ordering: parent priority > child priorities
      - Priorities are randomly assigned at insertion time
      - Expected O(log n) height due to randomization

      @par Rank Extension:
      Each node maintains COUNT = size of subtree rooted at that node.
      This enables:
      - select(i): Get the i-th smallest element, O(log n)
      - position(key): Get the rank of a key, O(log n)
      - remove_pos(i): Remove element at position i, O(log n)
      - split_pos(i): Split tree at position i, O(log n)

      @par Comparison with Other Trees:
      - **TreapRk vs Treap**: TreapRk adds rank support (O(1) space per node)
      - **TreapRk vs Rand_Tree**: Similar functionality, but TreapRk is typically
        faster by a constant factor (bottom-up vs top-down balancing)
      - **TreapRk vs Splay_Tree_Rk**: TreapRk has expected (not amortized)
        complexity; Splay_Tree_Rk adapts to access patterns but lacks guarantees

      @tparam NodeType Node template (typically Treap_Rk_Node).
      @tparam Key The type of keys stored in the tree.
      @tparam Compare Comparison functor for ordering keys.

      @par Complexity:
      - Search: O(log n) expected
      - Insert: O(log n) expected
      - Delete: O(log n) expected
      - Select (by rank): O(log n) expected
      - Position (get rank): O(log n) expected
      - Remove by position: O(log n) expected
      - Split: O(log n) expected
      - Join: O(log n) expected
      - Space: O(n) + O(1) per node for priority and COUNT

      @par Random Number Generator:
      The priorities come from a Random_Source. A treap that is given no
      seed draws them from a SplitMix64 inside it, with a seed of its own:
      it is built and moved without allocating. With a seed, that of a
      constructor or of set_seed(), it draws them from a
      Gsl_Compatible_Rng, the Mersenne Twister (mt19937) with the numbers
      of the one of GSL, which it used before: for a seed, the priorities,
      and so the trees, are the same. random_source() gives the source,
      which can be asked for a SplitMix64 with a seed.

      @par Example:
      @code
      TreapRk<int> tree;

      // Insert nodes
      tree.insert(new TreapRk<int>::Node(42));
      tree.insert(new TreapRk<int>::Node(17));
      tree.insert(new TreapRk<int>::Node(99));
      tree.insert(new TreapRk<int>::Node(8));

      // Ranked access (treat as sorted array)
      auto smallest = tree.select(0);     // Get 0th element (8)
      auto median = tree.select(tree.size() / 2);  // Get median

      // Find position/rank of a key
      size_t pos = tree.position(42);  // Returns rank of 42

      // Remove by position
      auto removed = tree.remove_pos(1);  // Remove 2nd smallest
      delete removed;

      // Split at position
      TreapRk<int> left, right;
      tree.split_pos(2, left, right);  // Split after 2nd element

      // Join trees
      tree.join(left, right);
      @endcode

      @note This is a low-level implementation managing raw nodes.
            For automatic memory management, use DynSetTreapRk.
      @note All operations maintain COUNT values for ranked operations.
      @note Faster than Rand_Tree by a constant factor.

      @see TreapRk Convenient typedef for TreapRk<Key, Compare>.
      @see Treap Basic treap without rank support (slightly faster, less space).
      @see Rand_Tree Alternative randomized tree with rank support.
      @see Splay_Tree_Rk Self-adjusting alternative with rank support.
      @see DynSetTreapRk High-level wrapper with automatic memory management.
      @ingroup Trees
   */
    template <template <class> class NodeType, class Key, class Compare>
    requires StrictWeakOrder<Compare, Key>
class Gen_Treap_Rk
{
public:

  using Node = NodeType<Key>; /// The type of node

private:

  Node      head;
  Node *    head_ptr;
  Node *&   tree_root;
  Random_Source r;
  Compare   cmp;

  // The seed of the generator for that of a constructor, as it was taken
  // for GSL: through an unsigned int, modulo 2^32 - 1
  static unsigned long generator_seed(const unsigned long seed) noexcept
  {
    return static_cast<unsigned int>(seed)
      % static_cast<unsigned long>(Gsl_Compatible_Rng::max());
  }

public:

  /** @brief Seeds the Mersenne Twister of the treap, as `gsl_rng_set()`
      did: the priorities are from then on those of GSL for the seed.

      A treap that was given no seed makes its Mersenne Twister here.

      @param[in] seed The seed.
      @throw std::bad_alloc If the treap has no Mersenne Twister and there
             is not enough memory for it; then it is unchanged.
  */
  void set_seed(const unsigned long seed)
  {
    r.seed(Random_Source::Engine::Mersenne_Twister, seed);
  }

  /// The source of random numbers, which gives the priorities.
  [[nodiscard]] Random_Source & random_source() noexcept { return r; }

  /// The source of random numbers, to look at it: its engine, or whether
  /// it is equal to another one.
  [[nodiscard]] const Random_Source & random_source() const noexcept { return r; }

  /** @brief The Mersenne Twister of the treap, which a treap that was
      given no seed makes here, and draws from it from then on.

      @deprecated It makes a generator of some 2500 bytes in a treap that
      has none; use random_source(). It goes in 8.0.0.
      @return The Mersenne Twister: Random_Source::mersenne_twister().
      @throw std::bad_alloc If the treap has no Mersenne Twister and there
             is not enough memory for it.
  */
  [[deprecated("it makes a Mersenne Twister in a treap that has none: "
               "use random_source(); it goes in 8.0.0")]]
  [[nodiscard]] Gsl_Compatible_Rng & rng() { return r.mersenne_twister(); }

  /// return the comparison criteria
  Compare & key_comp() noexcept { return cmp; }

      /// @brief See `key_comp()`.
  Compare & get_compare() noexcept { return key_comp(); }

  /** @brief Builds an empty treap whose priorities are those of GSL for
      `seed`: it draws them from a Mersenne Twister, in dynamic memory.

      @param[in] seed The seed, taken through an unsigned int, modulo
                 2^32 - 1, as it was for GSL.
      @param[in] __cmp The comparison criteria, which the treap copies.
      @throw std::bad_alloc If there is not enough memory for the Mersenne
             Twister, or what the default construction of the key of the
             header node or the copy of `__cmp` throws.
  */
  Gen_Treap_Rk(const unsigned long seed, Compare __cmp = Compare())
    : head_ptr(&head), tree_root(RLINK(head_ptr)),
      r(Random_Source::Engine::Mersenne_Twister, generator_seed(seed)), cmp(__cmp)
  {
    PRIO(head_ptr) = Min_Priority;
  }

  /** @brief Builds an empty treap with a comparison criteria built by
      default, which draws its priorities from a SplitMix64 with a seed of
      its own. It does not allocate.

      It is a constructor apart from the one that takes the comparison,
      and not a default argument of that one: GCC and Clang do not count a
      default argument in the `noexcept` of the implicit default
      constructor of a treap that inherits these, and what the
      construction of the comparison threw would end the program there.

      @throw what the default construction of the key of the header node
             or of the comparison, or the copy of the comparison, throws;
             nothing when they are `noexcept`.
  */
  Gen_Treap_Rk()
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_default_constructible_v<Compare> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : Gen_Treap_Rk(Compare())
  {
    // empty
  }

  /** @brief Builds an empty treap with the comparison criteria `__cmp`,
      which draws its priorities from a SplitMix64 with a seed of its own.
      It does not allocate.

      @param[in] __cmp The comparison criteria, which the treap copies.
      @throw what the default construction of the key of the header node
             or the copy of `__cmp` throws; nothing when both are
             `noexcept`. The copy is from a `Compare` that is not const,
             which a comparison may have apart from the one from a const
             one.
  */
  Gen_Treap_Rk(Compare __cmp)
    noexcept(std::is_nothrow_default_constructible_v<Node> and
             std::is_nothrow_constructible_v<Compare, Compare &>)
    : head_ptr(&head), tree_root(RLINK(head_ptr)), cmp(__cmp)
  {
    PRIO(head_ptr) = Min_Priority;
  }

  /** @brief Takes the nodes, the comparison criteria and the generator of
      `tree`, which keeps no nodes, and draws from then on from a
      SplitMix64 with a seed of its own: it can take nodes again. It does
      not allocate.

      It builds no key, if it can: the key of the header node is built by
      default when that cannot throw; else it is that of the header node
      of `tree`, moved, when the move of a key cannot throw (see
      bin_node_detail::header_from()).

      @param[in,out] tree The treap to move. It keeps its comparison
             criteria, which are copied: from a const one, or from one that
             is not const, if they have only that copy. Criteria that cannot
             be copied are moved, and `tree` keeps criteria that were moved
             from.
      @throw what the copy of the comparison criteria throws, or their move
             if they cannot be copied; and what the default construction of
             the key of the header node throws, with a key whose move may
             throw too. Then `tree` keeps its nodes, but not its generator:
             it draws from a SplitMix64 with a seed of its own. Nothing when
             they are `noexcept`.
  */
  Gen_Treap_Rk(Gen_Treap_Rk && tree)
    noexcept(bin_node_detail::nothrow_header_from_v<Node> and
             bin_node_detail::nothrow_compare_taken_v<Compare>)
    : head(bin_node_detail::header_from(tree.head)),
      head_ptr(&head), tree_root(RLINK(head_ptr)), r(std::move(tree.r)),
      cmp(bin_node_detail::compare_to_take(tree.cmp))
  {
    PRIO(head_ptr) = Min_Priority;
    tree_root = tree.tree_root;
    tree.tree_root = Node::NullPtr;
  }

  /** @brief Swaps in constant time the nodes and the comparison criteria
      of `this` and `tree`.

      @param[in,out] tree the tree to swap with.
      @throws what the swap of the comparison criteria throws, which goes
      first: then the nodes stay where they were.
  */
  void swap(Gen_Treap_Rk & tree) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // The comparison first: if its swap throws, the nodes stay where
    // they were
    std::swap(cmp, tree.cmp);
    std::swap(tree_root, tree.tree_root);
    r.swap(tree.r);
  }

  /// Return the tree's root
  Node *& getRoot() noexcept { return tree_root; }

  Node * getRoot() const noexcept { return tree_root; }

  /** @brief Search a key in a treap

      @param[in] key to be searched
      @return a pointer to the node containing `key` if this is found;
      otherwise, `nullptr` is returned
      @throws anything that the comparison throws; the search does not
      modify the tree, so it is left as it was.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  Node * search(const Key & key) const noexcept(nothrow_compare_v<Compare, Key>)
  {
    Node* ret_val = searchInBinTree(tree_root, key, cmp);
    return ret_val == Node::NullPtr ? nullptr : ret_val;
  }

private:

  // The insertions and the removal compare on the way down and link,
  // count or rotate on the way back, so a comparison that throws leaves
  // the tree as it was
  bool insert(Node *& root, Node * p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      {
        root = p;
        return true;
      }

    const Key & pk = KEY(p);
    const Key & rk = KEY(root);
    if (cmp(pk, rk))
      {
        if (insert(LLINK(root), p))
          {
            ++COUNT(root);
            if (PRIO(LLINK(root)) < PRIO(root) )
              root = rotate_to_right_xt(root);

            return true;
          }
      }
    else if (cmp(rk, pk))
      {
        if (insert(RLINK(root), p))
          {
            ++COUNT(root);
            if (PRIO(RLINK(root)) < PRIO(root) )
              root = rotate_to_left_xt(root);

            return true;
          }
      }

    return false;
  }

  // Search or insert p. Return p if KEY(p) is not in the tree;
  // otherwise, it returns a pointer to a node containing KEY(p)
  Node * search_or_insert(Node *& root, Node * p)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return root = p;

    const Key & pk = KEY(p);
    const Key & rk = KEY(root);
    if (cmp(pk, rk))
      {
        Node * ret = search_or_insert(LLINK(root), p);
        if (ret == p) // insertion done?
          { // yes ==> increase counter and perhaps rotate
            ++COUNT(root);
            if (PRIO(LLINK(root)) < PRIO(root))
              root = rotate_to_right_xt(root);

            assert(PRIO(root) <= PRIO(LLINK(root)) and
                   PRIO(root) <= PRIO(LLINK(root)));
          }

        return ret;
      }
    if (cmp(rk, pk))
      {
        Node * ret = search_or_insert(RLINK(root), p);
        if (ret == p) // insertion done?
          { // yes ==> increase counter and perhaps rotate
            ++COUNT(root);
            if (PRIO(RLINK(root)) < PRIO(root))
              root = rotate_to_left_xt(root);

            assert(PRIO(root) <= PRIO(LLINK(root)) and
                   PRIO(root) <= PRIO(LLINK(root)));
          }

        return ret;
      }

    assert(PRIO(root) <= PRIO(LLINK(root)) and PRIO(root) <= PRIO(LLINK(root)));

    return root;
  }

  // Return p; root could be modified
  Node * insert_dup(Node *& root, Node * p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return root = p;

    const Key & pk = KEY(p);
    const Key & rk = KEY(root);
    if (cmp(pk, rk))
      {
        insert_dup(LLINK(root), p);
        ++COUNT(root);
        if (PRIO(LLINK(root)) < PRIO(root))
          root = rotate_to_right_xt(root);
      }
    else
      {
        insert_dup(RLINK(root), p);
        ++COUNT(root);
        if (PRIO(RLINK(root)) < PRIO(root))
          root = rotate_to_left_xt(root);
      }

    return p;
  }

public:

    /** @brief Insert a node in a treap.

        `insert(p)` inserts the node `p` in this treap.

        @param[in] p pointer to the node to be inserted
        @return if `p->get_key()` is not in the tree, then `p` is
        inserted and this node pointer is returned. Otherwise, it is
        returned `nullptr`.
        @throws anything that the comparison throws; the tree changes only
        after the last comparison, so its links and nodes are left as they
        were, without `p`; not so the random generator: the priority of `p`
        was drawn before the first comparison.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
  Node * insert(Node * p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != Node::NullPtr);

    PRIO(p) = r.get();

    return insert(tree_root, p) ? p : nullptr;
  }

  /** @brief Insert a node in the tree.

      This method does not fail. It always inserts.

      @param[in] p pointer to the node to insert
      @return the `p` pointer
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so its links and nodes are left as they
      were, without `p`; not so the random generator: the priority of `p`
      was drawn before the first comparison.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  Node * insert_dup(Node * p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != Node::NullPtr);

    PRIO(p) = r.get();

    return insert_dup(tree_root, p);
  }

  /** Search or insert a key.

      `search_or_insert(p)` searches in the tree the key `KEY(p)`. If
      this key is found, then a pointer to the node containing it is
      returned. Otherwise, `p` is inserted.

      @param[in] p node containing a key to be searched and
      eventually inserted
      @return if the key contained in `p` is found, then a pointer
      to the containing key in the tree is returned. Otherwise, `p`
      is inserted and returned
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so its links and nodes are left as they
      were, without `p`; not so the random generator: the priority of `p`
      was drawn before the first comparison.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  Node * search_or_insert(Node * p) noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(p != Node::NullPtr);

    PRIO(p) = r.get();

    return search_or_insert(tree_root, p);
  }

  /// Return `true` if the treap is consistent
  bool verify() const
  {
    return is_treap(tree_root) and check_rank_tree(tree_root) and
      check_bst(tree_root, cmp);
  }

private:

  static Node * join_exclusive(Node * t1, Node * t2) noexcept
  {
    if (t1 == Node::NullPtr)
      return t2;

    if (t2 == Node::NullPtr)
      return t1;

    if (PRIO(t1) < PRIO(t2))
      {
        COUNT(t1) += COUNT(t2);
        RLINK(t1) = join_exclusive(RLINK(t1), t2);
        return t1;
      }
    COUNT(t2) += COUNT(t1);
    LLINK(t2) = join_exclusive(t1, LLINK(t2) );
    return t2;
  }

  Node * remove(Node *& root, const Key & key) noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (root == Node::NullPtr)
      return Node::NullPtr;

    Node * ret_val;
    const Key & rk = KEY(root);
    if (cmp(key, rk))
      ret_val = remove(LLINK(root), key);
    else if (cmp(rk, key))
      ret_val = remove(RLINK(root), key);
    else
      {
        ret_val = root;
        root = join_exclusive(LLINK(root), RLINK(root) );

        return ret_val;
      }

    if (ret_val == Node::NullPtr)
      return Node::NullPtr;

    --COUNT(root);

    return ret_val;
  }

public:

  /** @brief Remove a key from the tree

      @param[in] key to remove
      @return a valid pointer to the removed node if `key` was found
      in the tree, `nullptr` otherwise
      @throws anything that the comparison throws; the tree changes only
      after the last comparison, so it is left as it was.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  Node * remove(const Key & key) noexcept(nothrow_compare_v<Compare, Key>)
  {
    Node * ret_val = remove(tree_root, key);
    if (ret_val == Node::NullPtr)
      return nullptr;

    ret_val->reset();

    return ret_val;
  }

  /** Remove from the treap all the keys between  inorder position `beg`
      and `end`.

      @param[in] beg beggining inorder position
      @param[in] end ending inorder position
      @return a pointer to a tree root containing all the removed nodes
      @throw range_error if the range is invalid
  */
  Node * remove(const size_t beg, const size_t end)
  {
    ah_range_error_if(beg > end or end > COUNT(tree_root)) << "remove of TreapRk out of range";

    Node * before_beg, * after_end, * aux;

    Node * ret_val = tree_root;

    split_pos_rec(ret_val, end + 1, aux, after_end);
    split_pos_rec(aux, beg, before_beg, ret_val);

    tree_root = join_exclusive(before_beg, after_end);

    return ret_val;
  }

private:

  static Node * remove_pos(Node *& root, const size_t pos) noexcept
  {
    if (pos == COUNT(LLINK(root)))
      {
        Node * ret_val = root;
        root = join_exclusive(LLINK(ret_val), RLINK(ret_val));
        return ret_val;
      }

    --COUNT(root);
    if (pos < COUNT(LLINK(root)))
      return remove_pos(LLINK(root), pos);
    return remove_pos(RLINK(root), pos - COUNT(LLINK(root)) - 1);
  }

public:

  /** Remove the node at the inorder position pos

      @param[in] pos inorder position of node to be removed
      @return a vaid pointer to the removed node
      @throw out_of_range if `pos` is greater or equal than the number
      of nodes of tree
   */
  Node * remove_pos(const size_t pos)
  {
    ah_out_of_range_error_if(pos >= COUNT(tree_root)) << "infix position out of range";

    return remove_pos(tree_root, pos);
  }

      /** Return the i-th node in order sense

	  @param[in] i inorder position of node to be selected
	  @return a pointer to the i-th node inorder sense
	  @throw out_of_range if `pos` is greater or equal than the number
	  of nodes of tree
      */
  Node * select(const size_t i) const
  {
    return Aleph::select(tree_root, i);
  }

      /// Return the number of nodes contained in the tree
  size_t size() const noexcept { return COUNT(tree_root); }

      /// Return `true` if tree is empty
  bool is_empty() const noexcept { return tree_root == Node::NullPtr; }

  /** @brief Compute the inorder position of a key

      @param[in] key to be searched
      @return inorder position of `key` if this is in the tree or -1 if
      `key` is not found
      @throws anything that the comparison or its copy throws; the search
      does not modify the tree, so it is left as it was.
      @note It is `noexcept` only if the comparison and its copy cannot
      throw, so that what it throws reaches the caller.
      @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
      Windows, where a `long` has 32: see
      @ref ranked_tree_positions "the type of the positions".
      Up to 7.11 it was an `int`.

      @ingroup Trees
   */
  std::pair<std::ptrdiff_t, Node*> position(const Key & key) const
    noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    std::pair<std::ptrdiff_t, Node*> ret_val;

    ret_val.first = BinTreeXt_Operation<Node, Compare>(cmp).
      inorder_position(tree_root, key, ret_val.second);

    return ret_val;
  }

   /** Find the inorder position of a key in the tree.

      `find_position(key)` determines the inorder position that has or
      had `key` in the tree. Themethod return a tuple with a position
      and a node pointer.

      If `key` is found then its inorder position is returned along with
      a pointer to the node containing it.

      Otherwise, the tuple returns the position that would have `key`
      if this was in the tree and a node next to that position. At this
      regard, there are three cases:
      1. if `key` is lesser than the minimum key of tree, then first is
         -1 and the node is one with the smallest key.

      2. If `key` is greater than the maximum key in the tree, then
         first is the number of keys and the node is one with the
         maximum key in the tree.

      3. For any other case, first is the inorder position that would
         have `key` if this was in the tree, the number of keys less
         than it, and second is the node at that position, whose key is
         immediately greater than `key`.

      On an empty tree, first is 0 and second is `nullptr`.

      @param[in] key to be searched
      @return a pair with the inorder position and and related node
      @throws anything that the comparison or its copy throws; the search
      does not modify the tree, so it is left as it was.
      @note It is `noexcept` only if the comparison and its copy cannot
      throw, so that what it throws reaches the caller.
      @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
      Windows, where a `long` has 32: see
      @ref ranked_tree_positions "the type of the positions".
      Up to 7.11 it was an `int`.
     */
  std::pair<std::ptrdiff_t, Node*> find_position(const Key & key) const
    noexcept(nothrow_compare_copy_v<Compare, Key>)
  {
    std::pair<std::ptrdiff_t, Node*> r(-2, nullptr);

    r.first = BinTreeXt_Operation <Node, Compare>(cmp) .
      find_position(tree_root, key, r.second);

    return r;
  }

   /** @brief Split the tree according to a key

      It splits with the comparison criteria of the tree, which links the
      nodes of `t1` and `t2` in its order: their criteria must order as it
      does, or their searches may not find the keys that they hold.

      @param[in] key for splitting
      @param[out] t1 tree with keys lesser than `key`
      @param[out] t2 tree with keys greater than `key`
      @return `true` if tree was split; that is if `key` is not in the
      tree. Otherwise, if `key` is in the tree, `false` is returned
      @throws anything that the comparison throws; every comparison comes
      before the first change, so the three trees are left as they were.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  bool split_key(const Key & key, Gen_Treap_Rk & t1, Gen_Treap_Rk & t2)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    return split_key_rec_xt(tree_root, key, t1.getRoot(), t2.getRoot(), cmp);
  }

   /** @brief Split the tree according to a key that could be in the tree

      `split_dup(key, t1, t2)` splits the tree according to `key` in two
      trees `t1` which contains the key lesser than `key` and `t2` which
      contains the keys greater or equal than `key`. It splits with the
      comparison criteria of the tree, which links the nodes of `t1` and
      `t2` in its order: their criteria must order as it does, or their
      searches may not find the keys that they hold.

      @param[in] key for splitting
      @param[out] t1 resulting tree with the keys lesser than `key`
      @param[out] t2 resulting tree with the keys greater or equal than `key`
      @throws anything that the comparison throws; every comparison comes
      before the first change, so the three trees are left as they were.
      @note It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  void
  split_key_dup(const Key & key, Gen_Treap_Rk & t1, Gen_Treap_Rk & t2)
    noexcept(nothrow_compare_v<Compare, Key>)
  {
    split_key_dup_rec_xt(tree_root, key, t1.getRoot(), t2.getRoot(), cmp);
  }

  /** Split the tree at the inorder position pos

      @param[in] pos inorder position where to split
      @param[out] t1 tree where the rank of keys \f$[0, pos)\f$ will be put
      @param[out] t2 tree where the rank of keys \f$[pos, n]\f$ will be put
  */
  void split_pos(size_t pos, Gen_Treap_Rk & t1, Gen_Treap_Rk & t2)
  {
    split_pos_rec(tree_root, pos, t1.getRoot(), t2.getRoot());
  }

private:

  void join_dup(Node *& t1, Node * t2) noexcept
  {
    if (t2 == Node::NullPtr)
      return;

    Node * l = LLINK(t2), * r = RLINK(t2);
    t2->reset();
    insert_dup(t1, t2);  // insert_dup modifies t1 by reference
    join_dup(t1, l);
    join_dup(t1, r);
  }

  void join(Node *& t1, Node * t2, Node *& dup) noexcept
  {
    if (t2 == Node::NullPtr)
      return;

    Node * l = LLINK(t2), * r = RLINK(t2);
    t2->reset();
  ins:
    const bool inserted = insert(t1, t2);
    if (not inserted)
      {
        Node * removed = remove(t1, KEY(t2));
        removed->reset();
        insert_dup(dup, removed);
        goto ins;
      }
    join(t1, l, dup);
    join(t1, r, dup);
  }

public:

  /** @brief Join `this` with `t` filtering the duplicated keys

      `join(t, dup)` produces a random tree result of join of `this` and
      `t`. The resulting tree is stored in `this`.

      Nodes containing duplicated keys are inserted in the randomized
      tree `dup`. The nodes could belong to any of two trees

      @param[in] t ramdomized tree to join with `this`
      @param[out] dup ramdomized tree where nodes containing duplicated
      keys are inserted
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note It stays `noexcept` because it moves the nodes one by one: a
      comparison that threw in the middle would leave nodes out of every
      tree.
   */
  void join(Gen_Treap_Rk & t, Gen_Treap_Rk & dup) noexcept
  {
    join(tree_root, t.tree_root, dup.tree_root);
    t.tree_root = Node::NullPtr;
  }

  /** @brief Join `this` with `t` independently of the presence of
      duplicated keys

      `join(t)` produces a treap result of join of `this` and
      `t`. The resulting tree is stored in `this`.

      @param[in] t ramdomized tree to join with `this`
      keys are inserted
      @pre The comparison does not throw; if it does, the program ends
      (`std::terminate()`).
      @note It stays `noexcept` because it moves the nodes one by one: a
      comparison that threw in the middle would leave nodes out of every
      tree.
   */
  void join_dup(Gen_Treap_Rk & t) noexcept
  {
    join_dup(tree_root, t.tree_root);
    t.tree_root = Node::NullPtr;
  }

  /** Join exclusive of `this` with `t`

      Exclusive means that all the keys of `this` are lesser than all
      the keys of `t`. This knowlege allows a more effcient way for
      joining that when the keys ranks are overlapped. However, use very
      carefully because the algorithm does not perform any check and the
      result would be incorrect.

      @param[in] t ramdomized tree to exclusively join with `this`
      keys are inserted
  */
  void join_exclusive(Gen_Treap_Rk & t) noexcept
  {
    tree_root = join_exclusive(tree_root, t.tree_root);
    t.tree_root = Node::NullPtr;
  }

  /** Iterator on nodes of the tree.

      The visit order is inorder.

      @ingroup Trees
   */
  class Iterator
  {
  protected:

    mutable Gen_Treap_Rk * tree_ptr;
    mutable Node *         curr;
    mutable std::ptrdiff_t curr_pos;

    static constexpr std::ptrdiff_t Pos_Not_Current     = -1;
    static constexpr std::ptrdiff_t Pos_Before_First    = -1;
    static constexpr std::ptrdiff_t Pos_Empty_Container = -2;
    static constexpr std::ptrdiff_t Pos_Not_Updated     = -3;
    static constexpr std::ptrdiff_t Pos_Out_Of_Range    =
      std::numeric_limits<std::ptrdiff_t>::min();

  private:

    bool is_container_empty() const noexcept
    {
      return COUNT(tree_ptr->getRoot()) == 0;
    }

    bool pos_updated() const noexcept
    {
      return curr_pos != Pos_Not_Updated;
    }

    bool curr_updated() const noexcept
    {
      return curr != nullptr;
    }

    bool is_updated() const noexcept
    {
      return pos_updated() and curr_updated();
    }

    // The position of the node itself: among equivalent keys, a search by
    // its key could find another node and put the iterator on it. It
    // compares with the criteria of the tree, without copying it
    void update_pos() const noexcept(nothrow_compare_v<Compare, Key>)
    {
      assert(curr != nullptr);
      curr_pos = Aleph::inorder_position_of_node(tree_ptr->getRoot(), curr,
                                                 tree_ptr->cmp);
    }

    // A position that a std::ptrdiff_t cannot hold is past the end of
    // every tree: it is kept as Pos_Out_Of_Range, the least
    // std::ptrdiff_t, a negative position, which has no node either, and
    // from which next_ne() would take some 2^63 steps to leave the
    // negative ones, as next_ne() goes to it from the greatest
    // std::ptrdiff_t. Converting it would give a negative position, or
    // with a size_t wider than it a position with a node
    static std::ptrdiff_t saturated_pos(const size_t pos) noexcept
    {
      constexpr auto max_pos =
        static_cast<size_t>(std::numeric_limits<std::ptrdiff_t>::max());
      return pos < max_pos ? static_cast<std::ptrdiff_t>(pos) : Pos_Out_Of_Range;
    }

    // A position outside [0, size()) has no node: past the end it comes
    // from reset_to_pos(), from Iterator(tree, pos), from next_ne() at the
    // end or from keys removed from the tree, and select() would throw
    // inside noexcept. A negative one is checked first: an iterator built
    // by default has no tree to read
    void update_curr() const noexcept
    {
      assert(curr_pos != Pos_Not_Updated);

      if (curr_pos < 0)
        {
          curr = nullptr;
          return;
        }

      Node * root = tree_ptr->getRoot();
      if (static_cast<size_t>(curr_pos) >= COUNT(root))
        {
          curr = nullptr;
          return;
        }

      curr = Aleph::select_ne(root, static_cast<size_t>(curr_pos));
    }

  public:

    Iterator() noexcept
    : tree_ptr(nullptr), curr(nullptr), curr_pos(Pos_Not_Current)
    {
      /* empty */
    }

        /// Initialize an iterator on `__tree`
    Iterator(const Gen_Treap_Rk & __tree) noexcept
      : tree_ptr(&const_cast<Gen_Treap_Rk&>(__tree)), curr(nullptr)
    {
      curr_pos = is_container_empty() ? Pos_Empty_Container : 0;
    }

    /// Initialize an iterator starting from node `__curr`
    Iterator(const Gen_Treap_Rk & __tree, Node * __curr) noexcept
      : tree_ptr(&const_cast<Gen_Treap_Rk&>(__tree)),
        curr(__curr), curr_pos(Pos_Not_Updated)
    {
      // empty
    }

    /** Initialize an iterator starting from the inorder position `pos`.

        @param[in] __tree the tree to iterate
        @param[in] pos inorder position; at size() or past it, the
        iterator is at the end, without current node, even if a
        std::ptrdiff_t cannot hold it.
    */
    Iterator(const Gen_Treap_Rk & __tree, const size_t pos) noexcept
      : tree_ptr(&const_cast<Gen_Treap_Rk&>(__tree)),
        curr(nullptr), curr_pos(saturated_pos(pos))
    {
      // empty
    }

    Iterator(const Iterator & itor) noexcept
      : tree_ptr(itor.tree_ptr), curr(itor.curr), curr_pos(itor.curr_pos)
    {
      // Empty
    }

    Iterator & operator = (const Iterator & itor) noexcept
    {
      if (this == &itor)
        return *this;

      tree_ptr = itor.tree_ptr;
      curr = itor.curr;
      curr_pos = itor.curr_pos;

      return *this;
    }

    /// Reset the iterator to the first position
    void reset_first() noexcept
    {
      curr = nullptr;
      curr_pos = is_container_empty() ? Pos_Empty_Container : 0;
    }

    /// Reset the iterator to the last position
    void reset_last() noexcept
    {
      curr = nullptr;
      curr_pos = (is_container_empty() ? Pos_Empty_Container :
                  static_cast<std::ptrdiff_t>(COUNT(tree_ptr->getRoot())) - 1);
    }

    /// Put the iterator in the end state
    void end() noexcept
    {
      put_itor_at_the_end(*this);
    }

    /** Put the iterator on the node of a key.

        The node that the iterator had is dropped, so that get_curr()
        gives the node of the new position, not the previous one.

        @param[in] key to guide the position; if it is not in the tree,
        the position is the one that find_position() gives.
        @throws anything that find_position() throws, as what the
        comparison or its copy throws; then the iterator is left as it
        was. It is `noexcept` only if find_position() is.
    */
    void reset_to_key(const Key & key)
      noexcept(noexcept(tree_ptr->find_position(key)))
    {
      const auto p = tree_ptr->find_position(key);
      curr = nullptr;
      curr_pos = p.first;
    }

    /** Put the current node to a specific node

        Its position is computed when it is needed, as Iterator(tree,
        node) does: marked as the position of an empty tree, has_curr()
        would be false.

        @param[in] node to put as current
        @pre `node` is a node of the tree, not `nullptr`.
    */
    void reset_to_node(Node * node) noexcept
    {
      curr = node;
      curr_pos = Pos_Not_Updated;
    }

    /** Put the iterator on the inorder position `pos`.

        @param[in] pos inorder position; at size() or past it, the
        iterator is at the end, without current node, even if a
        std::ptrdiff_t cannot hold it.
    */
    void reset_to_pos(const size_t pos) noexcept
    {
      curr = nullptr;
      curr_pos = saturated_pos(pos);
    }

    /** Return the current node.

        A position past the end has no node, whichever way the iterator
        got there: then it gives `nullptr`, without the check of
        select(), which would throw. A node that the iterator already
        found stays its current one, though: if the tree changes, as when
        keys before it are removed, it may give that node while
        has_curr() is false. A change of the tree invalidates the
        iterator, which must then be put on a position again.

        @return the current node, or `nullptr` if there is none.
    */
    Node * get_curr_ne() const noexcept
    {
      if (not curr_updated())
        update_curr();

      return curr;
    }

    /** Return the current node.

        @return the current node, or `nullptr` if there is none.
        @see get_curr_ne()
    */
    Node * get_curr() const noexcept
    {
      return get_curr_ne();
    }

    /** Return the inorder position of the iterator.

        At the end, after the last key, it is the number of keys of the
        tree: 0 in an empty tree, as in an iterator built by default,
        which has no tree.

        @return the position, from 0 to the number of keys.
        @throws std::underflow_error if the iterator is before the first
        key, where prev() from the first key leaves it.
        @throws std::range_error if the iterator is past the end, where
        next_ne() from the end or reset_to_pos() past it leave it.
        @throws anything that the comparison throws while it computes the
        position of a node that the iterator was put on, as reset_to_node()
        does.
    */
    size_t get_current_position() const
    {
      if (tree_ptr == nullptr)
        return 0;

      if (not pos_updated())
        update_pos();

      if (curr_pos == Pos_Empty_Container)
        return 0;

      ah_underflow_error_if(curr_pos == Pos_Before_First)
        << "TreapRk iterator is before the first key";
      ah_range_error_if(curr_pos < 0 or
                        curr_pos > static_cast<std::ptrdiff_t>(COUNT(tree_ptr->getRoot())))
        << "TreapRk iterator is past the end";

      return curr_pos;
    }

    /// @brief See `get_current_position()`.
    size_t get_pos() const { return get_current_position(); }

    /** Return `true` if the iterator has a current node.

        @return `true` if the position of the iterator has a node.
        @throws anything that the comparison throws while it computes the
        position of a node that the iterator was put on, as
        reset_to_node() does. It is `noexcept` only if the comparison
        cannot throw, so that what it throws reaches the caller.
    */
    bool has_curr() const noexcept(nothrow_compare_v<Compare, Key>)
    {
      if (not pos_updated())
        update_pos();

      return curr_pos >= 0 and curr_pos < COUNT(tree_ptr->getRoot());
    }

    /// Move the iterator one position backward. Throws `underflow_error`
    /// if there is no current
    void prev()
    {
      ah_underflow_error_if(not has_curr()) << "TreapRk iterator has not current";

      --curr_pos;
      curr = nullptr;
    }

    /** Move the iterator one position forward, without the check of
        next().

        Past the end it goes on to positions without node; from the end of
        an empty tree, to 1. It adds 1 as an unsigned: from the greatest
        std::ptrdiff_t, which a position given near it reaches past the end,
        it goes to Pos_Out_Of_Range, the least std::ptrdiff_t, instead of
        overflowing.
    */
    void next_ne() noexcept
    {
      curr_pos = curr_pos == Pos_Empty_Container ? 1 :
        static_cast<std::ptrdiff_t>(static_cast<size_t>(curr_pos) + 1u);
      curr = nullptr;
    }

    /// Move the iterator one position forward. Throws `overflow_error`
    /// if there is no current
    void next()
    {
      ah_overflow_error_if(not has_curr()) << "TreapRk iterator has not current";
      next_ne();
    }

    /// Remove the current node and move the iterator one position forward
    Node * del()
    {
      ah_underflow_error_if(not has_curr()) << "TreapRk iterator has not current";

      if (not curr_updated())
        update_curr();

      Node * ret_val = tree_ptr->remove(KEY(curr) );

      curr = nullptr;

      return ret_val;
    }

    /** Return `true` if `this` and `itor` are on the same position.

        @param[in] itor the iterator to compare with.
        @return `true` if both iterators are on the same position.
        @throws anything that the comparison throws while it computes the
        position of a node that an iterator was put on. It is `noexcept`
        only if the comparison cannot throw, so that what it throws
        reaches the caller.
    */
    bool operator == (const Iterator & itor) const
      noexcept(nothrow_compare_v<Compare, Key>)
    {
      if (is_container_empty() and itor.is_container_empty())
        return true;

      if (pos_updated() and itor.pos_updated())
        return curr_pos == itor.curr_pos;

      if (curr_updated() and itor.curr_updated())
        return curr == itor.curr;

      if (not pos_updated())
        {
          update_pos();
          return curr_pos == itor.curr_pos;
        }

      itor.update_pos();

      return curr_pos == itor.curr_pos;
    }

        /// Return `true` if `this` is not equal to `itor`
    bool operator != (const Iterator & itor) const
    {
      return not (*this == itor);
    }

    bool verify(Gen_Treap_Rk * r) const noexcept
    {
      return tree_ptr->getRoot() == r->getRoot();
    }

    bool verify(const Iterator & it) const noexcept
    {
      return tree_ptr->getRoot() == it.tree_ptr->getRoot();
    }
  }; // end class Iterator
};

/** Extended treap (a special type of randomized binary search tree)
      which manages selection and splitting for inorder position.

      The treap is a binary search tree whose very high performance is
      achieved by randomization. The basic idea is to store a priority
      value in each node which is randomly chosen. By the side of keys,
      the tree a binary search, but by the side of priorities, the tree
      is a heap. It is shown that this class of tree has an expected
      performance of \f$O(\lg n)\f$ for the majority of its
      operations. In addition, this extended tree uses and second
      integer for storing subtrees sizes.

      The treap is faster than the randomized tree by a constant time
      (both approaches are logarithmic). Since the priority is chosen
      just one time and the adjustments are done in a botton-top way
      (by contrast with the randomized which is top-bottom), the treap
      takes less time.

      Although this approach tends to be faster than the randomized
      trees, takes in account that this treap is more space consuming
      because each node requires 2 additional integers to the data
      (priority and counter) in contrast with the randomized which only
      requires one integer (the counter).

      For splitting and join of independent and large data sets the
      randomized option trends to be faster. The split is equivalent,
      but the join is definitively faster. The join of two trees of n
      and m keys respectively takes \f$O(n \lg m)\f$ with treaps, while
      it takes \f$O(\max(\lg n, \lg m))\f$ with randomized trees. In
      addition,

      The priorities come from a Random_Source: by default, from a
      SplitMix64 inside the treap, with a seed of its own; with a seed,
      from a Gsl_Compatible_Rng, the Mersenne twister with the numbers of
      the one of [GSL - GNU Scientific
      Library](\https://www.gnu.org/software/gsl/), which it used before.

      @ingroup Trees
      @see Treap Treap_Vtl Treap_Rk Treap_Rk_Vtl Rand_Tree
   */
    template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Treap_Rk : public Gen_Treap_Rk<Treap_Rk_Node, Key, Compare>
{
  using Base = Gen_Treap_Rk<Treap_Rk_Node, Key, Compare>;
  using Base::Base;
};

/** Extended treap (a special type of randomized binary search tree)
      which manages selection and splitting for inorder position.

      The treap is a binary search tree whose very high performance is
      achieved by randomization. The basic idea is to store a priority
      value in each node which is randomly chosen. By the side of keys,
      the tree a binary search, but by the side of priorities, the tree
      is a heap. It is shown that this class of tree has an expected
      performance of \f$O(\lg n)\f$ for the majority of its
      operations. In addition, this extended tree uses and second
      integer for storing subtrees sizes.

      The treap is faster than the randomized tree by a constant time
      (both approaches are logarithmic). Since the priority is chosen
      just one time and the adjustments are done in a botton-top way
      (by contrast with the randomized which is top-bottom), the treap
      takes less time.

      Although this approach trends to be faster than the randomized
      trees, takes in account that this treap is more space consuming
      because each node requires 2 additional integers to the data
      (priority and counter) in contrast with the randomized which only
      requires one integer (the counter).

      For splitting and join of independent and large data sets the
      randomized option trends to be faster. The split is equivalent,
      but the join is definitively faster. The join of two trees of n
      and m keys respectively takes \f$O(n \lg m)\f$ with treaps, while
      it takes \f$O(\max(\lg n, \lg m))\f$ with randomized trees. In
      addition,

      The priorities come from a Random_Source: by default, from a
      SplitMix64 inside the treap, with a seed of its own; with a seed,
      from a Gsl_Compatible_Rng, the Mersenne twister with the numbers of
      the one of [GSL - GNU Scientific
      Library](\https://www.gnu.org/software/gsl/), which it used before.

      @ingroup Trees
      @see Treap Treap_Vtl Treap_Rk Treap_Rk_Vtl Rand_Tree
   */
    template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
struct Treap_Rk_Vtl : public Gen_Treap_Rk<Treap_Rk_NodeVtl, Key, Compare>
{
  using Base = Gen_Treap_Rk<Treap_Rk_NodeVtl, Key, Compare>;
  using Base::Base;
};


} // end namespace Aleph

# endif // TPL_TREAPRK_H
