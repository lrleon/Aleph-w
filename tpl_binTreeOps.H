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


/** @file tpl_binTreeOps.H
 *  @brief Binary tree operations (split, join, rotate).
 *
 *  Common operations for binary search trees including
 *  rotations, splits, and joins.
 *
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_BINTREEOPS_H
# define TPL_BINTREEOPS_H

# include <cstddef>
# include <tpl_binNodeUtils.H>
# include <tpl_binNodeXt.H>
# include <ah-concepts.H>

namespace Aleph
{
  /** Functor encompassing basic operation for binary search trees.

      The operations that compare keys are `noexcept` only if the
      comparison cannot throw (`nothrow_compare_v`). Those that compare
      before they change the tree let what the comparison throws reach the
      caller, with the tree as it was; join_preorder(), join() and
      split_key() change the tree between comparisons, and stay `noexcept`:
      their comparison must not throw.

      \see BinNode
      \ingroup Trees
  */
  template <class Node, class Cmp = Aleph::less<typename Node::key_type>>
    requires StrictWeakOrder<Cmp, typename Node::key_type>
  class BinTree_Operation
  {
  protected:
    Cmp cmp;

  public:
    ///  Return the comparison criteria
    Cmp &key_comp() noexcept { return cmp; }

    /// @brief See `key_comp()`.
    Cmp &get_compare() noexcept { return cmp; }

    using Key = typename Node::key_type; /// The type of key

    using key_type = typename Node::key_type; /// The type of key

    /** @brief Initialize the functor with comparison criteria `cmp_`.

        @param[in] cmp_ the comparison criteria, which the functor copies.
        @throws anything that the copy of `Cmp` throws; it is `noexcept`
        only if that copy cannot throw, so that what it throws reaches the
        caller.
    */
    BinTree_Operation(Cmp cmp_ = Cmp())
      noexcept(std::is_nothrow_constructible_v<Cmp, Cmp &>) : cmp(cmp_)
    { /* empty */
    }

    /** @brief Search a node with a specific key.

        @param[in] root of the tree
        @param[in] key to be searched
        @return a pointer to a node containing the key if this was found;
        `Node::NullPtr` otherwise
        @throws anything that the comparison throws; the search does not
        modify the tree, so it is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    [[nodiscard]] Node * search(Node *root, const Key & key)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      return searchInBinTree(root, key, cmp);
    }

    /** @brief Search a key and find its node and parent.

        @param[in] root of tree
        @param[in] key to search
        @param[out] parent pointer to parent node if key was
        found. Otherwise, value is undetermined
        @return a valid pointer to a node containing `key` if this is
        found; otherwise, it returns a pointer to the last visited node
        @throws anything that the comparison throws; the search does not
        modify the tree, so it is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    [[nodiscard]] Node * search_parent(Node *root, const Key & key, Node *& parent)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      return Aleph::search_parent<Node, Cmp>(root, key, parent, cmp);
    }

    /** Rank search of a key in a binary search tree.

        In a binary search tree the rank search of a key consists in
        determining the node that would be parent of key.

        `search_rank_parent(root, key)` searches a node containing
        key. If `key` is found, then its node is returned. Otherwise,
        the last visited node, that would be the parent of `key` if this
        was inserted in the tree, is returned.

        @param[in] root of general tree
        @param[in] key to search
        @return pointer to a node containing `key` if this node exists
        or the last visited node otherwise
        @throws anything that the comparison throws; the search does not
        modify the tree, so it is left as it was.
        @note It is not verified if the tree is empty
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
        @ingroup Trees
    */
    [[nodiscard]] Node * search_rank_parent(Node *root, const Key & key)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      return Aleph::search_rank_parent<Node, Cmp>(root, key, cmp);
    }

    /** @brief Insert a node `p` in a binary search tree

        `insert(root, p)` inserts the node `p` in the binary search tree
        with `root`

        @param[in,out] root of tree
        @param[in] p pointer to the node to be inserted
        @return `p` if this was inserted; that is if `p->get_key()` is
        not in the tree; otherwise, `Node::NullPtr` is returned
        @throws anything that the comparison throws; `p` is linked only
        after the last comparison, so the tree is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    [[nodiscard]] Node * insert(Node *& root, Node *p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        return root = p;

      if (cmp(KEY(p), KEY(root))) // p < root
        {
          if (LLINK(root) != Node::NullPtr) [[likely]]
            __builtin_prefetch(LLINK(root));
          return insert(LLINK(root), p);
        }
      if (cmp(KEY(root), KEY(p))) // p > root
        {
          if (RLINK(root) != Node::NullPtr) [[likely]]
            __builtin_prefetch(RLINK(root));
          return insert(RLINK(root), p);
        }

      return Node::NullPtr; // Repeated key ==> no insertion
    }

    /** @brief Insert a node `p` in a binary search tree

        `insert_dup(root, p)` inserts the node `p` in the binary
        search tree with `root`. The key contained in `p` can be already
        present in the tree.

        @param[in,out] root of tree
        @param[in] p pointer to the node to be inserted
        @return the pointer `p`
        @throws anything that the comparison throws; `p` is linked only
        after the last comparison, so the tree is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * insert_dup(Node *& root, Node *p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        return root = p;

      if (cmp(KEY(p), KEY(root))) // p < root
        {
          if (LLINK(root) != Node::NullPtr) [[likely]]
            __builtin_prefetch(LLINK(root));
          return insert_dup(LLINK(root), p);
        }

      if (RLINK(root) != Node::NullPtr) [[likely]]
        __builtin_prefetch(RLINK(root));
      return insert_dup(RLINK(root), p);
    }

    /** @brief Search or insert a node in a binary search tree.

        `search_or_insert(root, p)` searches in `root` a node
        containing `p->get_key()`. If found, then this node is
        returned. Otherwise, `p` is inserted and returned.

        @param[in,out] r root of tree
        @param[in] p node to search or insert
        @return `p` if its key was not in the tree; otherwise, a pointer
        containing the tree is returned.
        @throws anything that the comparison throws; `p` is linked only
        after the last comparison, so the tree is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * search_or_insert(Node *& r, Node *p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (r == Node::NullPtr)
        return r = p;

      if (cmp(KEY(p), KEY(r))) // p < root
        {
          if (LLINK(r) != Node::NullPtr) [[likely]]
            __builtin_prefetch(LLINK(r));
          return search_or_insert(LLINK(r), p);
        }
      if (cmp(KEY(r), KEY(p))) // p > root
        {
          if (RLINK(r) != Node::NullPtr) [[likely]]
            __builtin_prefetch(RLINK(r));
          return search_or_insert(RLINK(r), p);
        }

      return r; // key found
    }

  private:
    // It compares on the way down and links on the way back, so a
    // comparison that throws leaves the tree as it was
    bool split_key_rec_helper(Node *root, const Key & key, Node *& ts, Node *& tg)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        {
          ts = tg = Node::NullPtr;
          return true;
        }

      if (cmp(key, KEY(root))) // ¿key < KEY(root)?
        {
          if (split_key_rec_helper(LLINK(root), key, ts, LLINK(root)))
            {
              tg = root;
              return true;
            }
          return false;
        }

      if (cmp(KEY(root), key)) // ¿key > KEY(root)?
        if (split_key_rec_helper(RLINK(root), key, RLINK(root), tg))
          {
            ts = root;
            return true;
          }

      return false;
    }

  public:
    /** @brief Split recursively according to a key.

        `split_key_rec(root, key, ts, tg)` splits the tree with `root` in
        two trees `t1` which contain the keys lesser than `key` and `t2`
        which contains the keys greater than `key`.

        The split only is performed if `key` is not in the tree.

        @param[in,out] root of tree
        @param[in] key for slitting
        @param[out] ts tree with keys lesser than `key`
        @param[out] tg tree with keys greater than `key`
        @return `true` if the tree was split; that is if `key` was not in the
        tree. Otherwise, the split is not performed and it return `false`
        @throws anything that the comparison throws; every comparison comes
        before the first change, so `root`, `ts` and `tg` are left as they
        were.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    bool split_key_rec(Node *& root, const Key & key, Node *& ts, Node *& tg)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      const bool ret = split_key_rec_helper(root, key, ts, tg);
      if (ret)
        root = Node::NullPtr;
      return ret;
    }

  private:
    // It compares on the way down and links on the way back, so a
    // comparison that throws leaves the tree as it was
    void split_key_dup_rec_helper(Node *root, const typename Node::key_type & key,
                             Node *& ts, Node *& tg)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        { // Key is not in tree ==> split will succeed
          ts = tg = Node::NullPtr;
          return;
        }

      // root goes to the tree of its side, over the split of its child that
      // can hold keys of both sides
      if (cmp(KEY(root), key)) // KEY(root) < key: root goes to ts
        {
          split_key_dup_rec_helper(RLINK(root), key, RLINK(root), tg);
          ts = root;
        }
      else // key <= KEY(root): root goes to tg
        {
          split_key_dup_rec_helper(LLINK(root), key, ts, LLINK(root));
          tg = root;
        }
    }

  public:
    /** @brief Split a tree according to a key value

        `split_key_dup_rec(root, key, ts, tg)` splits according to `key
        the tree with `root` and build two trees. `t1`contains the keys
        lesser than `key` and `t2` the keys greater or equal than `key`.

        @param[in,out] root of tre to be split
        @param[in] key for splitting
        @param[out] ts tree with the keys lesser than `key`
        @param[out] tg tree with the keys greater or equal than `key`
        @throws anything that the comparison throws; every comparison comes
        before the first change, so `root`, `ts` and `tg` are left as they
        were.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    void split_key_dup_rec(Node *& root, const typename Node::key_type & key,
                           Node *& ts, Node *& tg)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      split_key_dup_rec_helper(root, key, ts, tg);
      root = Node::NullPtr;
    }

    /** @brief Remove a key from a binary search tree

        @param[in,out] root of tree
        @param[in] key to remove
        @return a valid pointer to the removed node if `key` was found
        in the tree, `Node::NullPtr` otherwise
        @throws anything that the comparison throws; the node is unlinked
        only after the last comparison, so the tree is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    [[nodiscard]] Node * remove(Node *& root, const Key & key)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        return Node::NullPtr;

      if (cmp(key, KEY(root))) // ¿key < KEY(root)?
        return remove(LLINK(root), key);
      if (cmp(KEY(root), key)) // ¿key > KEY(root)?
        return remove(RLINK(root), key);

      Node *ret_val = root;
      root = join_exclusive(LLINK(root), RLINK(root));

      ret_val->reset();

      return ret_val;
    }

    /** @brief Insert the node `p` as the root of a binary search tree

        `insert_root(root, p)` inserts in the tree `root` the node
        `p`. After insertion, `p` becomes the new root of tree.

        @param[in,out] root of binary search tree
        @param[in] p pointer to node to insert
        @return a pointer to `p` if this was inserted; that is, if
        `p->get_key()` was not present in the tree. Otherwise, no insertion
        is done and `Node::NullPtr` is returned
        @throws anything that the comparison throws; the split compares
        before it changes the tree, so the tree is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * insert_root(Node *& root, Node *p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      Node *l = Node::NullPtr, *r = Node::NullPtr;

      if (not split_key_rec(root, KEY(p), l, r))
        return Node::NullPtr;

      LLINK(p) = l;
      RLINK(p) = r;
      root = p;

      return root;
    }

    /** @brief Insert node `p` as root of a binary search tree. The key of
        `p` can be duplicated.

        @param[in,out] root of tree
        @param[in] p node to insert as root
        @return the pointer `p` which has became the root of tree
        @throws anything that the comparison throws; the split compares
        before it changes the tree, so the tree is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * insert_dup_root(Node *& root, Node *p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      split_key_dup_rec(root, KEY(p), LLINK(p), RLINK(p));

      return root = p;
    }

    /** @brief Union of two binary search trees

        \warning This union is \f$O(n \lg m)\f$ where n and m are the sizes
        of `t1` and `t2`respectively. **Use `join()` which is much more faster**

        @param[in] t1 root of first tree
        @param[in] t2 root of second tree
        @param[out] dup root of tree where the duplicated keys will be put
        @return a pointer to the resulting root of tree
        @pre The comparison does not throw; if it does, the program ends
        (`std::terminate()`).
        @note It stays `noexcept` because it moves the nodes one by one: a
        comparison that threw in the middle would leave nodes out of every
        tree.
    */
    [[nodiscard]] Node * join_preorder(Node *t1, Node *t2, Node *& dup) noexcept
    {
      if (t2 == Node::NullPtr)
        return t1;

      Node *l = LLINK(t2);
      Node *r = RLINK(t2);

      t2->reset();

      if (insert(t1, t2) == Node::NullPtr)
        (void) insert(dup, t2);

      join_preorder(t1, l, dup);
      join_preorder(t1, r, dup);

      return t1;
    }

    /** @brief Fast union of two binary search trees

        `join(t1, t2, dup)` joins the nodes of `t1` with the nodes
        of `t2`. If a key is in both trees, its node of `t2` goes to the
        binary search tree `dup`.

        @param[in] t1 root of first tree
        @param[in] t2 root of second tree
        @param[out] dup tree where the duplicated keys of t2 are put
        @return pointer to the root of resulting join
        @pre The comparison does not throw; if it does, the program ends
        (`std::terminate()`).
        @note It stays `noexcept` because it moves the nodes one by one: a
        comparison that threw in the middle would leave nodes out of every
        tree.
    */
    [[nodiscard]] Node * join(Node *t1, Node *t2, Node *& dup) noexcept
    {
      if (t1 == Node::NullPtr)
        return t2;

      if (t2 == Node::NullPtr)
        return t1;

      Node *l = LLINK(t1);
      Node *r = RLINK(t1);

      t1->reset();

      if (insert_root(t2, t1) == Node::NullPtr)
        {
          // The key is also in t2. Its node there goes to dup, and t1 takes
          // its place: with that key in the root, l and r go each to its side
          (void) insert(dup, remove(t2, KEY(t1)));
          insert_root(t2, t1);
        }

      LLINK(t2) = join(l, LLINK(t2), dup);
      RLINK(t2) = join(r, RLINK(t2), dup);

      return t2;
    }

    /** @brief Split a binary search tree according to a key.

        `split_key(root, key, l, r)` splits the tree `root`
        according to `key`. At the end, `l` contains all the keys lesser
        than `key` and `r ` all the keys greater or equal than `key`.

        @param[in,out] root of tree to split
        @param[in] key for splitting
        @param[out] l tree with keys lesser than `key`
        @param[out] r tree with keys greater or equal than `key`
        @pre The comparison does not throw; if it does, the program ends
        (`std::terminate()`).
        @note It stays `noexcept` because it relinks the nodes as it
        compares: a comparison that threw in the middle would leave the
        tree broken.
    */
    void split_key(Node *root, const Key & key, Node *& l, Node *& r) noexcept
    {
      if (root == Node::NullPtr)
        {
          l = r = Node::NullPtr;
          return;
        }

      Node **current_parent = nullptr;
      Node **pending_child = nullptr;
      bool current_is_right;
      if (cmp(key, KEY(root)))
        {
          r = root;
          pending_child = &l;
          current_is_right = true;
        }
      else
        {
          l = root;
          pending_child = &r;
          current_is_right = false;
        }

      Node *current = root;
      while (current != Node::NullPtr)
        {
          if (cmp(key, KEY(current)))
            { /* current must be in right side */
              if (not current_is_right)
                {
                  current_is_right = not current_is_right;
                  *pending_child = *current_parent; /* change of side */
                  pending_child = current_parent;
                }

              current_parent = &LLINK(current);
            }
          else
            { /* current must be in left side */
              if (current_is_right)
                {
                  current_is_right = not current_is_right;
                  *pending_child = *current_parent; /* change of side */
                  pending_child = current_parent;
                }
              current_parent = &RLINK(current);
            }

          current = *current_parent;
        }

      *pending_child = Node::NullPtr;
      root = Node::NullPtr;
    }

    /** @brief Insert a node as root in a binary search tree.

        This version first inserts `p` as a leaf of a tree. Then `p` is rotated
        until the root.

        @param[in] root of tree
        @param[in] p pointer to the node to insert
        @return pointer to `p` if `p->get_key()` is not in the
        tree. Otherwise the function returns `Node::NullPtr`
        @throws anything that the comparison throws; it compares on the way
        down and rotates on the way back, so the tree is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * insert_root_rec(Node *root, Node *p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        return p; /* insertion in an empty tree */

      if (cmp(KEY(p), KEY(root)))
        { /* insert in the left subtree */
          Node *left_branch = insert_root_rec(LLINK(root), p);
          if (left_branch == Node::NullPtr)
            return Node::NullPtr;

          LLINK(root) = left_branch;
          root = rotate_to_right(root);
        }
      else if (cmp(KEY(root), KEY(p)))
        { /* insert in the right subtree */
          Node *right_branch = insert_root_rec(RLINK(root), p);
          if (right_branch == Node::NullPtr)
            return Node::NullPtr;

          RLINK(root) = right_branch;
          root = rotate_to_left(root);
        }
      else
        return Node::NullPtr; /* duplicated key */

      return root;
    }

    /** @brief Search and eventually insert `p` as root in a binary search
        tree

        @param[in] root of tree
        @param[in] p pointer to the node to eventually insert
        @return if `p` is inserted, then it returns `p`; otherwise, it
        returns a pointer to the tree node containing to `p->get_key()`
        @throws anything that the comparison throws; it compares on the way
        down and rotates on the way back, so the tree is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * search_or_insert_root_rec(Node *root, Node *p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        return p; // insertion in an empty tree

      if (cmp(KEY(p), KEY(root)))
        { // insert in the left subtree
          Node *left_branch = search_or_insert_root_rec(LLINK(root), p);
          if (left_branch == p) // Was there insertion?
            {
              LLINK(root) = left_branch;
              root = rotate_to_right(root);

              return p;
            }

          return left_branch; // no la hubo
        }
      if (cmp(KEY(root), KEY(p)))
        { // insert in the right subtree
          Node *right_branch = search_or_insert_root_rec(RLINK(root), p);
          if (right_branch == p) //Was there insertion?
            {
              RLINK(root) = right_branch;
              root = rotate_to_left(root);

              return p;
            }

          return right_branch; // no la hubo
        }

      return root;
    }
  };


  /** Functor encompassing basic operation for extended binary search trees.

      Its operations compare before they change the tree, and are
      `noexcept` only if the comparison cannot throw (`nothrow_compare_v`):
      what it throws reaches the caller, with the tree as it was.

      \see BinNode
      \ingroup Trees
  */
  template <class Node,
            class Cmp = Aleph::less<typename Node::key_type>>
  class BinTreeXt_Operation : public BinTree_Operation<Node, Cmp>
  {
  public:
    using Key = typename Node::key_type;

    /** @brief Initialize the functor with comparison criteria `cmp`.

        @param[in] cmp the comparison criteria, which the functor copies.
        @throws anything that the copy of `Cmp` throws; it is `noexcept`
        only if that copy cannot throw, so that what it throws reaches the
        caller.
    */
    BinTreeXt_Operation(Cmp cmp = Cmp())
      noexcept(std::is_nothrow_constructible_v<Cmp, Cmp &>)
      : BinTree_Operation<Node, Cmp>(cmp)
    {
      // empty
    }

    /** @brief Compute the inorder position of a key

        @param[in] r root of tree
        @param[in] key to be searched
        @param[out] p pointer to the node containing `key`
        @return inorder position of `key` if this is in the tree or -1 if
        `key` is not found
        @throws anything that the comparison throws; the search does not
        modify the tree, and `p` is written only when `key` is found.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
        @note The position is a `std::ptrdiff_t`, of 64 bits also on
        64-bit Windows, where a `long` has 32: see
        @ref ranked_tree_positions "the type of the positions".

        @ingroup Trees
    */
    std::ptrdiff_t inorder_position(Node *r, const Key & key, Node *& p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      assert(COUNT(Node::NullPtr) == 0);

      if (r == Node::NullPtr)
        return -1;

      if (this->cmp(key, KEY(r)))
        {
          if (LLINK(r) != Node::NullPtr) [[likely]]
            __builtin_prefetch(LLINK(r));
          return inorder_position(LLINK(r), key, p);
        }
      if (this->cmp(KEY(r), key))
        {
          if (RLINK(r) != Node::NullPtr) [[likely]]
            __builtin_prefetch(RLINK(r));
          const std::ptrdiff_t ret = inorder_position(RLINK(r), key, p);
          if (ret != -1)
            return ret + COUNT(LLINK(r)) + 1;
          return ret;
        }
      p = r;
      return COUNT(LLINK(r));
    }

    /** Find the inorder position of a key in an extended binary search
        tree.

        `find_position(r, key, p)` searches `key` in the tree with root
        `r`. If `key` is found then its inorder position is returned and
        a pointer to the node containing the key is written in output
        parameter `p`; if several keys are equivalent to `key`, it may be
        any of them. Otherwise, the function returns the position
        that would have `key` if this was in the tree. At this regard,
        there are three cases:
        -# if `key` is lesser than the minimum key of tree, then -1 is
        returned and `p` is the first node with the smallest key.
        -# If `key` is greater than the maximum key in the tree, then
        the number of keys is returned and `p` is the last node with the
        maximum key in the tree.
        -# For any other case, the returned value is the position that
        would have `key` if this was in the tree, the number of keys less
        than `key`, and `p` is the node at that position, the first one
        whose key is greater than `key`.

        On an empty tree it returns 0, and `p` is `nullptr`.

        @param[in] r root of the tree
        @param[in] key to be searched
        @param[out] p reference to pointer to node
        @return the position of `key` in the tree, or the one that it would
        have, with -1 and the number of keys at the ends
        @throws anything that the comparison throws; the search does not
        modify the tree, and `p` is written only at the end.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
        @note The position is a `std::ptrdiff_t`, of 64 bits also on
        64-bit Windows, where a `long` has 32: see
        @ref ranked_tree_positions "the type of the positions".
    */
    std::ptrdiff_t find_position(Node *r, const Key & key, Node *& p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      assert(COUNT(Node::NullPtr) == 0);

      // `less` counts the keys of the subtrees that the search leaves on
      // its left, those less than `key`; `next` is the last node where it
      // went left, the first one after the gap of `key`, and `prev` the
      // last one where it went right, the last one before it. Which of the
      // two the search sees last depends on the shape of the tree, and
      // the answer must not.
      Node *next = nullptr;
      Node *prev = nullptr;
      std::ptrdiff_t less = 0;

      while (r != Node::NullPtr)
        if (const auto & kr = KEY(r); this->cmp(key, kr)) // key < KEY(r): go left
          {
            next = r;
            r = LLINK(r);
            __builtin_prefetch(r, 0, 3);
          }
        else if (this->cmp(kr, key)) // KEY(r) < key: go right
          {
            prev = r;
            r = RLINK(r);
            // COUNT(LLINK(prev)) + 1, from two nodes that the search visits
            less += COUNT(prev) - COUNT(r);
            __builtin_prefetch(r, 0, 3);
          }
        else
          {
            p = r;
            return less + COUNT(LLINK(r));
          }

      if (next == nullptr) // greater than every key, or an empty tree
        {
          p = prev;
          return less;
        }

      p = next;
      return less == 0 ? -1 : less; // -1 if less than every key
    }


    /** @brief Split an extended binary search tree according to a key

        `split_key_rec(root, key, l, r)` splits a tree according a
        non-existing key

        @param[in,out] root pointer to tree root
        @param[in] key for splitting
        @param[out] l tree with keys lesser than `key`
        @param[out] r tree with keys greater than `key`
        @return `true` if tree was split; that is if `key` is not in the
        tree. Otherwise, if `key` is in the tree, `false` is returned
        @throws anything that the comparison throws; it compares on the way
        down and links and counts on the way back, so the tree, `l` and `r`
        are left as they were.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    bool split_key_rec(Node *root, const Key & key, Node *& l, Node *& r)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        {
          l = r = Node::NullPtr;
          return true;
        }

      if (this->cmp(key, KEY(root)))
        {
          if (not split_key_rec(LLINK(root), key, l, LLINK(root)))
            return false;

          r = root;
          COUNT(r) -= COUNT(l);
        }
      else if (this->cmp(KEY(root), key))
        {
          if (not split_key_rec(RLINK(root), key, RLINK(root), r))
            return false;

          l = root;
          COUNT(l) -= COUNT(r);
        }
      else
        return false; // Duplicate Key

      return true;
    }

    /** @brief Split an extended binary search tree according to a key which
        can be in the tree.

        `split_key__dup_rec(root, key, l, r)` splits a tree according a
        key. The key can be in the tree.

        @param[in,out] root pointer to tree root
        @param[in] key for splitting
        @param[out] l tree with keys lesser than `key`
        @param[out] r tree with keys greater than `key`
        @throws anything that the comparison throws; it compares on the way
        down and links and counts on the way back, so the tree, `l` and `r`
        are left as they were.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    void split_key_dup_rec(Node *root, const Key & key, Node *& l, Node *& r)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        {
          l = r = Node::NullPtr;
          return;
        }

      if (this->cmp(key, KEY(root)))
        {
          split_key_dup_rec(LLINK(root), key, l, LLINK(root));
          r = root;
          COUNT(r) -= COUNT(l);
        }
      else
        {
          split_key_dup_rec(RLINK(root), key, RLINK(root), r);
          l = root;
          COUNT(l) -= COUNT(r);
        }
    }

    /** Insert a node `p` as root of an extended binary search tree.

        `insert_root_xt(root, p)` inserts as root in the extended binary search
        tree `root` the node `p`. After insertion, if there is no
        duplicated key, `p` becomes the root of the tree.

        @param[in,out] root of tree
        @param[in] p pointer to the node to insert
        @return if the key contained in `p` is not in tree, then returns
        `p`, since this was inserted and has became the root. Otherwise,
        it returns `Node::NullPtr`
        @throws anything that the comparison throws; the split compares
        before it changes the tree, so the tree is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.

        @ingroup Trees
    */
    Node * insert_root(Node *& root, Node *p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        return p;

      if (not split_key_rec(root, KEY(p), LLINK(p), RLINK(p)))
        return Node::NullPtr;

      COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
      root = p;

      return p;
    }

    /** Insert a node as root of an extended binary search tree.

        `insert_dup_root(root, p)` inserts the node `p` as the
        new root of the tree `root`.

        This insertion allows duplicates.

        @param[in,out] root of tree
        @param[in] p pointer to the to insert
        @return pointer to the inserted node `p` that has become root
        @throws anything that the comparison throws; the split compares
        before it changes the tree, so the tree is left as it was.
        @note It is `noexcept` only if the comparison cannot throw, so that
        what it throws reaches the caller.
    */
    Node * insert_dup_root(Node *& root, Node *p)
      noexcept(nothrow_compare_v<Cmp, Key>)
    {
      if (root == Node::NullPtr)
        return p;

      split_key_dup_rec(root, KEY(p), LLINK(p), RLINK(p));

      COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;

      return root = p;
    }
  };
} // end namespace Aleph

# endif // TPL_BINTREEOPS_H
