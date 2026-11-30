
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


/** @file tpl_treap.H
 *  @brief Treap: randomized BST combining tree and heap properties.
 *
 *  Each node has a key (BST order) and random priority (heap order).
 *  Provides expected O(log n) operations with simpler implementation
 *  than deterministic balanced trees.
 *
 *  ## Features
 *  - Randomized balancing (no rotations needed for balance)
 *  - Expected O(log n) height
 *  - Simple split/join operations
 *
 *  ## Complexity: O(log n) expected for all operations
 *
 *  @see tpl_treapRk.H Treap with rank support
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_TREAP_H
# define TPL_TREAP_H

# include <type_traits>
# include <ah-random.H>
# include <ahFunction.H>
# include <tpl_binNodeUtils.H>
# include <treapNode.H>
# include <tpl_binTreeOps.H>
# include <ah-errors.H>
# include <ah-concepts.H>

using namespace Aleph;

namespace Aleph
{
  /** @brief Treap - A randomized binary search tree using heap-ordered priorities.

      A Treap (tree + heap) is a randomized binary search tree that combines
      BST properties on keys with heap properties on randomly assigned priorities.
      Each node has a key (BST-ordered) and a random priority (heap-ordered).

      @par Key Properties:
      - Keys follow BST ordering: left < parent < right
      - Priorities follow max-heap ordering: parent priority > child priorities
      - Priorities are randomly assigned at insertion time
      - Expected O(log n) height due to randomization

      The dual ordering (BST for keys, heap for priorities) creates a unique
      tree structure for any set of keys with given priorities, ensuring good
      balance with high probability.

      @par Comparison with Other Randomized Trees:
      - **Treap vs Rand_Tree**: Treap is typically faster by a constant factor
        because priorities are chosen once at insertion (bottom-up balancing),
        while Rand_Tree makes random decisions at each level (top-down).
      - **Treap vs AVL/RB**: Treap has simpler code, uses randomization instead
        of deterministic balancing, but has expected (not worst-case) guarantees.

      @tparam NodeType Node template (TreapNode or TreapNodeVtl).
      @tparam Key The type of keys stored in the tree.
      @tparam Compare Comparison functor for ordering keys.

      @par Complexity:
      - Search: O(log n) expected
      - Insert: O(log n) expected
      - Delete: O(log n) expected
      - Split: O(log n) expected
      - Join: O(log n) expected
      - Space: O(n) + O(1) per node for priority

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
      Treap<int> tree;

      // Set seed for reproducibility (optional)
      tree.set_seed(12345);

      // Insert nodes
      tree.insert(new Treap<int>::Node(42));
      tree.insert(new Treap<int>::Node(17));
      tree.insert(new Treap<int>::Node(99));

      // Search
      auto node = tree.search(42);
      if (node != nullptr)
        std::cout << "Found: " << node->get_key()
                  << " (priority: " << PRIO(node) << ")" << '\n';

      // Split tree at key 50
      Treap<int> left, right;
      tree.split_key(50, left, right);

      // Join trees
      tree.join(left, right);

      // Remove
      auto removed = tree.remove(42);
      delete removed;
      @endcode

      @note This is a low-level implementation managing raw nodes.
            For automatic memory management, use DynSetTreap.
      @note Priorities are assigned automatically and transparently.
      @note For ranked operations (indexed access), use TreapRk instead.

      @see Treap Convenient typedef for Treap<Key, Compare>.
      @see TreapRk Treap variant with rank support for O(log n) indexed access.
      @see Rand_Tree Alternative randomized tree with top-down balancing.
      @see DynSetTreap High-level wrapper with automatic memory management.
      @ingroup Trees
   */
  template <template <typename> class NodeType, typename Key, class Compare>
    requires StrictWeakOrder<Compare, Key>
  class Gen_Treap
  {
  public:
    using Node = NodeType<Key>; /// The type of node

  private:
    Node head;
    Node *head_ptr;
    Node *& tree_root;
    Random_Source r;
    Compare cmp;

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
        @throw std::bad_alloc If the treap has no Mersenne Twister and
               there is not enough memory for it; then it is unchanged.
    */
    void set_seed(const unsigned long seed)
    {
      r.seed(Random_Source::Engine::Mersenne_Twister, seed);
    }

    /** @brief Swaps in constant time the nodes and the comparison criteria
        of `this` and `tree`.

        @param[in,out] tree the tree to swap with.
        @throws what the swap of the comparison criteria throws, which goes
        first: then the nodes stay where they were.
    */
    void swap(Gen_Treap & tree) noexcept(std::is_nothrow_swappable_v<Compare>)
    {
      // The comparison first: if its swap throws, the nodes stay where
      // they were
      std::swap(cmp, tree.cmp);
      std::swap(tree_root, tree.tree_root);
      r.swap(tree.r);
    }

    /// return the comparison criteria
    Compare &key_comp() noexcept { return cmp; }

    /// @brief See `key_comp()`.
    Compare &get_compare() noexcept { return key_comp(); }

    /** @brief Builds an empty treap whose priorities are those of GSL for
        `seed`: it draws them from a Mersenne Twister, in dynamic memory.

        @param[in] seed The seed, taken through an unsigned int, modulo
                   2^32 - 1, as it was for GSL.
        @param[in] __cmp The comparison criteria, which the treap copies.
        @throw std::bad_alloc If there is not enough memory for the
               Mersenne Twister, or what the default construction of the
               key of the header node or the copy of `__cmp` throws.
    */
    Gen_Treap(const unsigned long seed, const Compare & __cmp = Compare())
      : head_ptr(&head), tree_root(RLINK(head_ptr)),
        r(Random_Source::Engine::Mersenne_Twister, generator_seed(seed)), cmp(__cmp)
    {
      PRIO(head_ptr) = Min_Priority;
    }

    /** @brief Builds an empty treap with a comparison criteria built by
        default, which draws its priorities from a SplitMix64 with a seed
        of its own. It does not allocate.

        It is a constructor apart from the one that takes the comparison,
        and not a default argument of that one: GCC and Clang do not count
        a default argument in the `noexcept` of the implicit default
        constructor of a treap that inherits these, and what the
        construction of the comparison threw would end the program there.

        @throw what the default construction of the key of the header
               node or of the comparison, or the copy of the comparison,
               throws; nothing when they are `noexcept`.
    */
    Gen_Treap()
      noexcept(std::is_nothrow_default_constructible_v<Node> and
               std::is_nothrow_default_constructible_v<Compare> and
               std::is_nothrow_copy_constructible_v<Compare>)
      : Gen_Treap(Compare())
    {
      // empty
    }

    /** @brief Builds an empty treap with the comparison criteria `cmp`,
        which draws its priorities from a SplitMix64 with a seed of its
        own. It does not allocate.

        @param[in] cmp The comparison criteria, which the treap copies.
        @throw what the default construction of the key of the header
               node or the copy of `cmp` throws; nothing when both are
               `noexcept`.
    */
    Gen_Treap(const Compare & cmp)
      noexcept(std::is_nothrow_default_constructible_v<Node> and
               std::is_nothrow_copy_constructible_v<Compare>)
      : head_ptr(&head), tree_root(RLINK(head_ptr)), cmp(cmp)
    {
      PRIO(head_ptr) = Min_Priority;
    }

    /** @brief Takes the nodes, the comparison criteria and the generator
        of `tree`, which keeps no nodes, and draws from then on from a
        SplitMix64 with a seed of its own: it can take nodes again. It
        does not allocate.

        It builds no key, if it can: the key of the header node is built
        by default when that cannot throw; else it is that of the header
        node of `tree`, moved, when the move of a key cannot throw (see
        bin_node_detail::header_from()).

        @param[in,out] tree The treap to move. It keeps its comparison
               criteria, which are copied: from a const one, or from one
               that is not const, if they have only that copy. Criteria that
               cannot be copied are moved, and `tree` keeps criteria that
               were moved from.
        @throw what the copy of the comparison criteria throws, or their
               move if they cannot be copied; and what the default
               construction of the key of the header node throws, with a key
               whose move may throw too. Then `tree` keeps its nodes, but
               not its generator: it draws from a SplitMix64 with a seed of
               its own. Nothing when they are `noexcept`.
    */
    Gen_Treap(Gen_Treap && tree)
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

    /// The source of random numbers, which gives the priorities.
    [[nodiscard]] Random_Source & random_source() noexcept { return r; }

    /// The source of random numbers, to look at it: its engine, or whether
    /// it is equal to another one.
    [[nodiscard]] const Random_Source & random_source() const noexcept { return r; }

    /** @brief The Mersenne Twister of the treap, which a treap that was
        given no seed makes here, and draws from it from then on.

        @deprecated It makes a generator of some 2500 bytes in a treap
        that has none; use random_source(). It goes in 8.0.0.
        @return The Mersenne Twister: Random_Source::mersenne_twister().
        @throw std::bad_alloc If the treap has no Mersenne Twister and
               there is not enough memory for it.
    */
    [[deprecated("it makes a Mersenne Twister in a treap that has none: "
                 "use random_source(); it goes in 8.0.0")]]
    [[nodiscard]] Gsl_Compatible_Rng & rng() { return r.mersenne_twister(); }

# if ALEPH_WITH_GSL
    /** @brief A `gsl_rng` whose numbers come from the Mersenne Twister of
        the treap, which a treap that was given no seed makes here.

        @deprecated The generator is no longer of GSL; use
        random_source(). It goes in 8.0.0.
        @return The `gsl_rng`, which the tree frees.
        @throw std::bad_alloc If there is not enough memory, the first time.
    */
    [[deprecated("the generator is no longer of GSL: use random_source(); it goes in 8.0.0")]]
    gsl_rng * gsl_rng_object() { return r.gsl(); }
# endif

    /// Return the tree's root
    Node *&getRoot() noexcept { return tree_root; }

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
      Node *ret_val = searchInBinTree(tree_root, key, cmp);
      return ret_val == Node::NullPtr ? nullptr : ret_val;
    }

  private:
    // The insertions and the removal compare on the way down and link or
    // rotate on the way back, so a comparison that throws leaves the tree
    // as it was
    Node * insert(Node *root, Node *p) noexcept(nothrow_compare_v<Compare, Key>)
    {
      if (root == Node::NullPtr)
        return p;

      const Key & pk = KEY(p);
      const Key & rk = KEY(root);
      Node *insertion_result = nullptr;
      if (cmp(pk, rk))
        {
          insertion_result = insert(LLINK(root), p);
          if (insertion_result == Node::NullPtr)
            return Node::NullPtr;

          LLINK(root) = insertion_result;
          if (PRIO(insertion_result) < PRIO(root))
            return rotate_to_right(root);
          return root;
        }
      if (cmp(rk, pk))
        {
          insertion_result = insert(RLINK(root), p);
          if (insertion_result == Node::NullPtr)
            return Node::NullPtr;

          RLINK(root) = insertion_result;
          if (PRIO(insertion_result) < PRIO(root))
            return rotate_to_left(root);
          return root;
        }

      return Node::NullPtr;
    }

    Node * search_or_insert(Node *& root, Node *p)
      noexcept(nothrow_compare_v<Compare, Key>)
    {
      if (root == Node::NullPtr)
        return root = p;

      const Key & pk = KEY(p);
      const Key & rk = KEY(root);
      if (cmp(pk, rk))
        {
          Node *ret = search_or_insert(LLINK(root), p);
          if (ret == p) // p was inserted?
            if (PRIO(LLINK(root)) < PRIO(root))
              root = rotate_to_right(root);

          return ret;
        }
      if (cmp(rk, pk))
        {
          Node *ret = search_or_insert(RLINK(root), p);
          if (ret == p) // p was inserted?
            if (PRIO(RLINK(root)) < PRIO(root))
              root = rotate_to_left(root);

          return ret;
        }

      return root;
    }

    Node * insert_dup(Node *root, Node *p) noexcept(nothrow_compare_v<Compare, Key>)
    {
      if (root == Node::NullPtr)
        return p;

      const Key & pk = KEY(p);
      const Key & rk = KEY(root);
      if (cmp(pk, rk))
        {
          if (Node *result = LLINK(root) = insert_dup(LLINK(root), p); PRIO(result) < PRIO(root))
            return rotate_to_right(root);
          return root;
        }
      if (Node *result = RLINK(root) = insert_dup(RLINK(root), p); PRIO(result) < PRIO(root))
        return rotate_to_left(root);
      return root;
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
    Node * insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
    {
      assert(p != Node::NullPtr);

      PRIO(p) = r.get(); // Priority Random Selection
      Node *result = insert(tree_root, p);
      if (result == Node::NullPtr)
        return nullptr;

      tree_root = result;

      return p;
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
    Node * search_or_insert(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
    {
      assert(p != Node::NullPtr);

      PRIO(p) = r.get(); // Priority Random Selection

      return search_or_insert(tree_root, p);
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
    Node * insert_dup(Node *p) noexcept(nothrow_compare_v<Compare, Key>)
    {
      assert(p != Node::NullPtr);

      PRIO(p) = r.get(); // Priority Random Selection
      tree_root = insert_dup(tree_root, p);

      return p;
    }

    /// Return `true` if `this` is a consistent treap. It throws what the
    /// comparator throws.
    bool verify() const
  {
    return is_treap(tree_root) and check_bst(tree_root, cmp);
  }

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
      Node **pp = &RLINK(head_ptr);
      Node *p = tree_root;

      while (p != Node::NullPtr) // descender buscando la clave
        {
          const Key & pk = KEY(p);
          if (cmp(key, pk))
            {
              pp = &LLINK(p);
              p = LLINK(p);
            }
          else if (cmp(pk, key))
            {
              pp = &RLINK(p);
              p = RLINK(p);
            }
          else
            break; //found!
        }

      if (p == Node::NullPtr)
        return nullptr; // Key was not found

      // rotate p until it becomes a leaf
      while (not (LLINK(p) == Node::NullPtr and RLINK(p) == Node::NullPtr))
        if (PRIO(LLINK(p)) < PRIO(RLINK(p)))
          {
            *pp = rotate_to_right(p);
            pp = &RLINK(*pp);
          }
        else
          {
            *pp = rotate_to_left(p);
            pp = &LLINK(*pp);
          }

      *pp = Node::NullPtr;

      p->reset();

      return p;
    }

  private:
    static Node * join_exclusive(Node *t1, Node *t2) noexcept
    {
      if (t1 == Node::NullPtr)
        return t2;

      if (t2 == Node::NullPtr)
        return t1;

      if (PRIO(t1) < PRIO(t2))
        {
          RLINK(t1) = join_exclusive(RLINK(t1), t2);
          return t1;
        }
      LLINK(t2) = join_exclusive(t1, LLINK(t2));
      return t2;
    }

    Node * remove(Node *& root, const Key & key) noexcept(nothrow_compare_v<Compare, Key>)
    {
      if (root == Node::NullPtr)
        return Node::NullPtr;

      const Key & rk = KEY(root);
      if (cmp(key, rk))
        return remove(LLINK(root), key);
      if (cmp(rk, key))
        return remove(RLINK(root), key);

      Node *ret = root; // key found!
      root = join_exclusive(LLINK(root), RLINK(root));
      ret->reset();

      return ret;
    }

    void join_dup(Node *& t1, Node *t2) noexcept
    {
      if (t2 == Node::NullPtr)
        return;

      Node *l = LLINK(t2), *r = RLINK(t2);
      t2->reset();
      t1 = insert_dup(t1, t2);
      join_dup(t1, l);
      join_dup(t1, r);
    }

    void join(Node *& t1, Node *t2, Node *& dup) noexcept
    {
      if (t2 == Node::NullPtr)
        return;

      Node *l = LLINK(t2), *r = RLINK(t2);
      t2->reset();
    ins:
      Node *ret = insert(t1, t2);
      if (ret == Node::NullPtr)
        {
          dup = insert_dup(dup, remove(t1, KEY(t2)));
          goto ins;
        }

      t1 = ret;
      join(t1, l, dup);
      join(t1, r, dup);
    }

  public:
    /** @brief Join `this` with `t` filtering the duplicated keys

        `join(t, dup)` produces a treap result of join of `this` and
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
    void join(Gen_Treap & t, Gen_Treap & dup) noexcept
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
    void join_dup(Gen_Treap & t) noexcept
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
    void join_exclusive(Gen_Treap & t) noexcept
    {
      tree_root = join_exclusive(tree_root, t.tree_root);
      t.tree_root = Node::NullPtr;
    }

    /** @brief Split the tree according to a key

       It splits with the comparison criteria of the tree.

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
    bool split_key(const Key & key, Gen_Treap & t1, Gen_Treap & t2)
      noexcept(nothrow_compare_v<Compare, Key>)
    {
      return split_key_rec(tree_root, key, t1.getRoot(), t2.getRoot(), cmp);
    }

    /** @brief Split the tree according to a key that could be in the tree

        `split_dup(key, t1, t2)` splits the tree according to `key` in two
        trees `t1` which contains the key lesser than `key` and `t2` which
        contains the keys greater or equal than `key`. It splits with the
        comparison criteria of the tree.

        @param[in] key for splitting
        @param[out] t1 resulting tree with the keys lesser than `key`
        @param[out] t2 resulting tree with the keys greater or equal than `key`
        @throws anything that the comparison throws; every comparison comes
        before the first change, so the three trees are left as they were.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    void split_key_dup(const Key & key, Gen_Treap & t1, Gen_Treap & t2)
      noexcept(nothrow_compare_v<Compare, Key>)
    {
      split_key_dup_rec(tree_root, key, t1.getRoot(), t2.getRoot(), cmp);
    }

    /** Iterator on nodes of the tree.

       The visit order is inorder.

       @ingroup Trees
   */
    struct Iterator : public BinNodeInfixIterator<Node>
    {
      /// Default constructor creates an "end" iterator
      Iterator() noexcept = default;
      Iterator(Gen_Treap & t) : BinNodeInfixIterator<Node>(t.getRoot()) {}
    };
  };

  /** Treap (a special type of randomized binary search tree) using nodes
      without virtual destructor.

        The treap is a binary search tree whose very high performance is
        achieved by randomization. The basic idea is to store a priority
        value in each node which is randomly chosen. By the side of keys,
        the tree a binary search, but by the side of priorities, the tree
        is a heap. It is shown that this class of tree has an expected
        perfomance of \f$O(\lg n)\f$ for the majority of its operations.

        The treap is faster than the randomized tree by a constant time
        (both approaches are logarithmic). However, since the priority is
        chosen just one time and the adjustements are done in a botton-top
        way (by contrast with the randomized which is top-bottom), the
        treap takes less time.

        The priorities come from a Random_Source: by default, from a
        SplitMix64 inside the treap, with a seed of its own; with a seed,
        from a Gsl_Compatible_Rng, the Mersenne twister with the numbers
        of the one of [GSL - GNU Scientific
        Library](\https://www.gnu.org/software/gsl/), which it used
        before.

        @ingroup Trees
        @see Treap Treap_Vtl Treap_Rk Treap_Rk_Vtl Rand_Tree
     */
  template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
  struct Treap : public Gen_Treap<TreapNode, Key, Compare>
  {
    using Base = Gen_Treap<TreapNode, Key, Compare>;
    using Base::Base;
  };


  /** Treap (a special type of randomized binary search tree) using nodes
      with virtual destructors.

        The treap is a binary search tree whose very high performance is
        achieved by randomization. The basic idea is to store a priority
        value in each node which is randomly chosen. By the side of keys,
        the tree a binary search, but by the side of priorities, the tree
        is a heap. It is shown that this class of tree has an expected
        performance of \f$O(\lg n)\f$ for the majority of its operations.

        The treap is faster than the randomized tree by a constant time
        (both approaches are logarithmic). However, since the priority is
        chosen just one time and the adjustments are done in a botton-top
        way (by contrast with the randomized which is top-bottom), the
        treap takes less time.

        The priorities come from a Random_Source: by default, from a
        SplitMix64 inside the treap, with a seed of its own; with a seed,
        from a Gsl_Compatible_Rng, the Mersenne twister with the numbers
        of the one of [GSL - GNU Scientific
        Library](\https://www.gnu.org/software/gsl/), which it used
        before.

        @ingroup Trees
        @see Treap Treap_Vtl Treap_Rk Treap_Rk_Vtl Rand_Tree
     */
  template <typename Key, class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key>
  struct Treap_Vtl : public Gen_Treap<TreapNodeVtl, Key, Compare>
  {
    using Base = Gen_Treap<TreapNodeVtl, Key, Compare>;
    using Base::Base;
  };
} // end namespace Aleph
# endif // TPL_TREAP_H
