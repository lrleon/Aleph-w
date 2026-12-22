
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


/** @file tpl_binNodeXt.H
 *  @brief Extended binary node with subtree count.
 *
 *  Binary node augmented with subtree size for order statistics.
 *
 *  @anchor ranked_tree_positions
 *  @par Why the positions are std::ptrdiff_t
 *
 *  Every inorder position that the trees with rank give, and that their
 *  iterators keep, is a `std::ptrdiff_t`: the signed type of the
 *  difference of two pointers, which has 64 bits on every 64-bit system.
 *  Up to 7.11 they were `long`, and those of `Treap_Rk` and of the
 *  iterators of `Avl_Tree_Rk`, `Rb_Tree_Rk` and `Treap_Rk` were `int`.
 *
 *  - Not `long`: its width depends on the system. It has 64 bits on Linux
 *    and on macOS, but 32 on 64-bit Windows, where a tree may still hold
 *    2^31 nodes or more. There a `long` cannot hold their positions, and
 *    the conversion of a count to it drops the high bits without any
 *    error: with a `long` of 32 bits, the position of a node with
 *    2^31 + 6 nodes before it is -2 147 483 642.
 *  - Not `int`: it has 32 bits everywhere.
 *  - Not `size_t`: a position needs a sign. find_position() gives -1 for
 *    a key less than every key of the tree, and an iterator moved back
 *    from the first node is at -1.
 *  - Not `long long` or `std::int64_t`: `long long` is another type than
 *    `long` everywhere, and so is `std::int64_t` on macOS; either would
 *    change the signatures there for nothing. `std::ptrdiff_t` is `long`
 *    on Linux and on macOS alike.
 *
 *  | 64-bit system | `long` | `std::ptrdiff_t` |
 *  |---------------|--------|------------------|
 *  | Linux, macOS | 64 bits | 64 bits: it is `long` |
 *  | Windows | 32 bits | 64 bits: it is `long long` |
 *
 *  So on Linux and on macOS the positions that were `long` keep their
 *  type. A caller may keep a position in an `int`, a `long` or a
 *  `std::ptrdiff_t`, as before; the first two narrow it.
 *
 *  @see tpl_binNodeAux.H Base node
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_BINNODEXT_H
# define TPL_BINNODEXT_H

# include <cstddef>
# include <limits>

# include <ah-concepts.H>

# include <tpl_binNode.H>
# include <tpl_binNodeUtils.H>

using namespace Aleph;

namespace Aleph {

class BinNodeXt_Data
{
  size_t count; // Cardinality of the tree

public:

  BinNodeXt_Data() noexcept : count(1) {}
  BinNodeXt_Data(SentinelCtor) noexcept : count(0) {}

  size_t & getCount() noexcept { return count; }
  size_t size() const noexcept { return count; }

  void reset() noexcept { count = 1; }
};

/** \brief Node for extended binary search tree

    \class BinNodeXt

    @ingroup Trees
*/
DECLARE_BINNODE_SENTINEL(BinNodeXt, 255, BinNodeXt_Data);

  /** Return the number of nodes of the tree fron `p` is root.

      @param p pointer to root
      @ingroup Trees
   */
template <RankedBinNodeLike Node> inline auto & COUNT(Node * p) noexcept
{
  return p->getCount();
}


template <RankedBinNodeLike Node> inline Node * select(Node * r, const size_t pos);

  /** Select the i-th node inorder sense.

      @param[in] r root of tree
      @param[in] i position inorder sense
      @return pointer to the i-th node
      @throw out_of_range if `i` is greater or equal than the number of nodes
      of overall  tree
      @see select()

      @ingroup Trees
  */
    template <RankedBinNodeLike Node> inline
Node * select_rec(Node * r, const size_t i)
{
  return select(r, i);
}

    /** Iterative selection of a node according to inorder position
        without exception.

        @param[in] r root of tree
        @param[in] pos position inorder whose node wants to be located
        @return a pointer to the node at the inorder position pos

        @see select_rec()
        @ingroup Trees
     */
    template <RankedBinNodeLike Node> inline
Node * select_ne(Node * r, const size_t pos) noexcept
{
  assert(COUNT(Node::NullPtr) == 0);
  for (size_t i = pos; i != COUNT(LLINK(r)); /* nothing */)
    {
      assert(i < COUNT(r) and
	     COUNT(LLINK(r)) + COUNT(RLINK(r)) + 1 == COUNT(r));

      if (i < COUNT(LLINK(r)))
        r = LLINK(r);
      else
        {
          i -= COUNT(LLINK(r)) + 1;
          r = RLINK(r);
        }
    }

  return r;
}

      /** Iterative selection of a node according to inorder position

        @param[in] r root of tree
        @param[in] pos position inorder whose node wants to be located
        @return a pointer to the node at the inorder position pos
        @throw out_of_range if pos is greater or equal than the number
        of nodes.

        @see select_rec()
        @ingroup Trees
     */
    template <RankedBinNodeLike Node> inline
Node * select(Node * r, const size_t pos)
{
  ah_out_of_range_error_if(pos >= COUNT(r)) << "infix position out of range";

  return select_ne(r, pos);
}

    /** Iterative selection of a node according to inorder psoition and
	determination of parent of selected node

        @param[in] root root of tree
        @param[in] pos position inorder whose node wants to be located
        @param[out] parent of selected node
        @return a pointer to the node at the inorder position pos
        @throw out_of_range if pos is greater or equal than the number
        of nodes.

        @see select_rec()
        @ingroup Trees
     */
    template <RankedBinNodeLike Node> inline
Node * select(Node * root, const size_t pos, Node *& parent)
{
  ah_out_of_range_error_if(pos >= COUNT(root)) << "infix position out of range";

  parent = Node::NullPtr;
  for (size_t i = pos; i != COUNT(LLINK(root)); /* nada */)
    {
      assert(i < COUNT(root) and
	     COUNT(LLINK(root)) + COUNT(RLINK(root)) + 1 == COUNT(root));

      parent = root;
      if (i < COUNT(LLINK(root)))
        root = LLINK(root);
      else
        {
          i -= COUNT(LLINK(root)) + 1;
          root = RLINK(root);
        }
    }

  return root;
}

/** Compute the inorder position of a key

    @param[in] r root of tree
    @param[in] key to be searched
    @param[out] p pointer to the node containing `key`
    @param[in] cmp comparison criteria
    @return inorder position of `key`, or -1 if it is not in the tree
    @throws anything that `cmp` throws; the search does not modify the
    tree. It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.
    @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
    Windows, where a `long` has 32: see
    @ref ranked_tree_positions "the type of the positions".

    @ingroup Trees
*/
    template <RankedBinNodeLike Node, class Compare> inline
std::ptrdiff_t inorder_position(Node * r,
                                const typename Node::key_type & key,
                                Node *& p, Compare & cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  assert(COUNT(Node::NullPtr) == 0);

  std::ptrdiff_t before = 0; // the keys that the search leaves on its left
  while (r != Node::NullPtr)
    if (cmp(key, KEY(r)))
      r = LLINK(r);
    else if (cmp(KEY(r), key))
      {
        before += static_cast<std::ptrdiff_t>(COUNT(LLINK(r)) + 1);
        r = RLINK(r);
      }
    else
      {
        p = r;
        return before + static_cast<std::ptrdiff_t>(COUNT(LLINK(r)));
      }

  return -1;
}


/// @brief See `inorder_position()`.
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
      inline std::ptrdiff_t inorder_position(Node * r,
                                             const typename Node::key_type & key,
                                             Node *& p, Compare && cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  return inorder_position(r, key, p, cmp);
}

/// @brief See `inorder_position()`.
    template <BinNodeLike Node, class Compare> inline
std::ptrdiff_t inorder_position(Node * r, const typename Node::key_type & key,
                                Compare & cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  Node * p = nullptr;
  return inorder_position(r, key, p, cmp);
}

/// @brief See `inorder_position()`.
    template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline std::ptrdiff_t inorder_position(Node * r, const typename Node::key_type & key,
                                       Compare && cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  return inorder_position(r, key, cmp);
}

     /** Find the inorder position of a key in an extended binary search
	 tree, or the gap where it would go.

        `find_position(r, key, p, cmp)` searches `key` in the tree with root
        `r`. If `key` is found then its inorder position is returned and
        a pointer to the node containing the key is written in output
        parameter `p`; if several keys are equivalent to `key`, it may be
        any of them. Otherwise, the function returns the number of keys
        less than `key` minus one, which is the position of the greatest
        of them, and `p` is the node at the next position, the first one
        whose key is greater than `key`. There are three cases:
        -# if `key` is less than the minimum key of the tree, then -1 is
        returned and `p` is the first node with the minimum key.
        -# If `key` is greater than the maximum key in the tree, then
        the number of keys minus one is returned and `p` is
        `Node::NullPtr`; on an empty tree, -1 and `Node::NullPtr`.
        -# For any other case, `key` falls between the key at the
        returned position and that of `p`.

        @param[in] r root of tree
        @param[in] key to be searched
        @param[out] p reference to pointer to node
        @param[in] cmp comparison criteria
        @return the position of `key` in the tree or, if it is not there,
        that of the greatest key less than `key`, or -1 if there is none
        @throws anything that `cmp` throws; the search does not modify the
        tree, and `p` is written only at the end. It is `noexcept` only if
        `cmp` cannot throw, so that what a comparison throws reaches the
        caller.
        @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
        Windows, where a `long` has 32: see
        @ref ranked_tree_positions "the type of the positions".

        @ingroup Trees
     */
    template <RankedBinNodeLike Node,
              class Compare = Aleph::less<typename Node::key_type>> inline
std::ptrdiff_t find_position(Node * r, const typename Node::key_type & key,
                             Node *& p, Compare & cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  assert(COUNT(Node::NullPtr) == 0);

  std::ptrdiff_t offset = 0;
  Node * candidate = Node::NullPtr;

  while (r != Node::NullPtr)
      if (cmp(key, KEY(r)))
        {
          candidate = r;
          r = LLINK(r);
        }
      else if (cmp(KEY(r), key))
        {
          offset += static_cast<std::ptrdiff_t>(COUNT(LLINK(r)) + 1);
          r = RLINK(r);
        }
      else
        {
          p = r;
          return offset + static_cast<std::ptrdiff_t>(COUNT(LLINK(r)));
        }

  // key is not in the tree: offset counts the keys less than it, those of
  // the left subtree of the candidate among them, and the candidate is the
  // node that follows them in inorder, or Node::NullPtr if there is none
  p = candidate;
  return offset - 1;
}

/// @brief See `find_position()`.
template <BinNodeLike Node,
	  class Compare = Aleph::less<typename Node::key_type>> inline
std::ptrdiff_t find_position(Node * r, const typename Node::key_type & key,
                             Node *& p, Compare && cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  return find_position(r, key, p, cmp);
}

/** @brief The inorder position of the node `p`, in a tree that may have
    keys equivalent to that of `p`.

    inorder_position() finds a node by its key: among equivalent keys it
    may find another node. This one finds `p` itself: it descends by the
    key of `p` and, at a node with an equivalent key that is not `p`,
    looks for `p` on both of its sides. Until it finds such a node it
    keeps nothing aside.

    @param[in] r root of the tree
    @param[in] p a node of the tree
    @param[in] cmp comparison criteria of the tree
    @return the inorder position of `p`, or -1 if `p` is not in the tree
    @throws anything that `cmp` throws; the search does not modify the
    tree. It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.
    @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
    Windows, where a `long` has 32: see
    @ref ranked_tree_positions "the type of the positions".
    @note Only if more than `Bin_Tree_Depth_Bound` subtrees with equivalent
    keys wait at once it takes memory from the heap; if there is none, it
    throws `std::bad_alloc`, or terminates the program if it is `noexcept`.

    @ingroup Trees
*/
template <RankedBinNodeLike Node, class Compare> inline
std::ptrdiff_t inorder_position_of_node(Node * r, Node * p, Compare & cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  // Each task is a subtree where p may be, and how many nodes of the whole
  // tree come before it in order
  struct Place
  {
    Node * subtree;
    std::ptrdiff_t before;
  };

  const typename Node::key_type & key = KEY(p);

  // First down by the key, as far as p or a node with an equivalent key
  // that is not p: until then, p can only be on the way, and nothing waits
  std::ptrdiff_t num_before = 0; // the nodes before the subtree of r
  while (r != p)
    {
      if (r == Node::NullPtr)
        return -1;
      if (cmp(key, KEY(r)))
        r = LLINK(r);
      else if (cmp(KEY(r), key))
        {
          num_before += static_cast<std::ptrdiff_t>(COUNT(LLINK(r))) + 1;
          r = RLINK(r);
        }
      else
        break;
    }

  const std::ptrdiff_t pos_of_r = num_before + static_cast<std::ptrdiff_t>(COUNT(LLINK(r)));
  if (r == p)
    return pos_of_r;

  // r has a key equivalent to that of p, which is on one of its sides: the
  // left one goes first, and the right one waits
  SmallVector<Place, Bin_Tree_Depth_Bound> places;
  places.append({RLINK(r), pos_of_r + 1});
  places.append({LLINK(r), num_before});

  while (not places.is_empty())
    {
      auto [q, before] = places.remove_last();
      while (q != Node::NullPtr)
        {
          if (cmp(key, KEY(q)))
            {
              q = LLINK(q);
              continue;
            }

          const std::ptrdiff_t pos = before + static_cast<std::ptrdiff_t>(COUNT(LLINK(q)));
          if (q == p)
            return pos;

          if (cmp(KEY(q), key))
            {
              before = pos + 1;
              q = RLINK(q);
            }
          else // an equivalent key: p is on one of its sides
            {
              places.append({RLINK(q), pos + 1}); // the right one, for later
              q = LLINK(q);
            }
        }
    }

  return -1;
}


/** Hang a node from a link found with link_of_key().

    @param[in,out] link the empty link where `p` hangs
    @param[in] p node to hang
    @param[in] way the nodes above the link, each of which has one more
    node below
    @return `p`
    @ingroup Trees
 */
template <RankedBinNodeLike Node> inline
Node * hang_and_count(Node *& link, Node * p, const Node_Path<Node> & way) noexcept
{
  for (Node * q : way)
    ++COUNT(q);

  return link = p;
}

    /** Insert a node in an extended binary search tree.

        `insert_by_key_xt(root, p, cmp) inserts the node `p` in the
        extended binary search tree with root `r`.

        @param[in,out] r the tree root
        @param[in] p the node to insert
        @param[in] cmp comparison criteria
        @return if `p->get_key()` is not in the tree, then `p` is
        returned (is was inserted). Otherwise it returns `Node::NullPtr`

        @ingroup Trees
     */
    template <RankedBinNodeLike Node, class Compare> inline
Node * insert_by_key_xt(Node *& r, Node * p, Compare & cmp) noexcept
{
  assert(COUNT(Node::NullPtr) == 0);

  Node_Path<Node> way;
  Node *& link = link_of_key(r, KEY(p), cmp, [&way] (Node * q) { way.append(q); });
  if (link != Node::NullPtr)
    return Node::NullPtr; // the key is already in the tree

  return hang_and_count(link, p, way);
}


/// @brief See `insert_by_key_xt(Node *& r, Node * p, Compare & cmp)`.
  template <BinNodeLike Node,
            class Compare = Aleph::less<typename Node::key_type>> inline
Node * insert_by_key_xt(Node *& r, Node * p, Compare && cmp = Compare())
    noexcept
{
  return insert_by_key_xt(r, p, cmp);
}

/** Insert a node in an extended binary search tree without testing
    for duplicity

    @param[in,out] r the tree root
    @param[in] p pointer to the node to be inserted
    @param[in] cmp comparison criteria
    @return the pointer p

    @ingroup Trees
*/
    template <RankedBinNodeLike Node, class Compare> inline
Node * insert_dup_by_key_xt(Node *& r, Node * p, Compare & cmp) noexcept
{
  assert(COUNT(Node::NullPtr) == 0);

  // p is always inserted, so the nodes are counted on the way down
  return link_for_dup_key(r, KEY(p), cmp, [] (Node * q) noexcept { ++COUNT(q); }) = p;
}


/// @brief See `insert_dup_by_key_xt(Node *& r, Node * p, Compare & cmp)`.
    template <BinNodeLike Node,
              class Compare = Aleph::less<typename Node::key_type>> inline
Node * insert_dup_by_key_xt(Node *& r, Node * p, Compare && cmp = Compare())
      noexcept
{
  return insert_dup_by_key_xt(r, p, cmp);
}

/** Search or insert a node in an extended binary search tree.

    `search_or_insert_by_key_xt(r, p, cmp)` searches in the extended
    tree with root `r` the key contained in node `p`. If the key is
    found, the function returns the node containing the key; otherwise `p` is
    inserted in the tree and this pointer is returned.

    @param r root of tree (reference to pointer, may be modified)
    @param p pointer to node to search or insert
    @param cmp comparison functor for key ordering
    @return if `p` is inserted, then this is returned; otherwise the
    pointer to the node containing the key is returned
*/
    template <RankedBinNodeLike Node, class Compare> inline
Node * search_or_insert_by_key_xt(Node *& r, Node * p, Compare & cmp) noexcept
{
  assert(COUNT(Node::NullPtr) == 0);

  Node_Path<Node> way;
  Node *& link = link_of_key(r, KEY(p), cmp, [&way] (Node * q) { way.append(q); });
  if (link != Node::NullPtr)
    return link; // the node that already had the key

  return hang_and_count(link, p, way);
}


/// @brief See `search_or_insert_by_key_xt(Node *& r, Node * p, Compare & cmp)`.
template <BinNodeLike Node,
	  class Compare = Aleph::less<typename Node::key_type>> inline
Node * search_or_insert_by_key_xt(Node *& r, Node * p,
                                  Compare && cmp = Compare()) noexcept
{
  return search_or_insert_by_key_xt(r, p, cmp);
}


/** Split a tree with counters: the first `num` nodes in order, and the rest.

    At each node on the way down, `num` is how many nodes of its subtree go
    to `ts`. If they all fit in its left subtree, the node goes to `tg` with
    its right subtree, and it loses those `num` nodes. If not, the node goes
    to `ts` with its left subtree, and of its nodes only those `num` stay.
    In both cases, the subtree of the other side is still to be split.

    The nodes of each side hang one below the other. So each side has a
    loose link, where its next node hangs. At the beginning it is the root of
    its tree; after a node of `tg`, its left link, since what comes next goes
    before it; and after one of `ts`, its right link.

    When none, or all, of the nodes of a subtree go to `ts`, there is nothing
    else to split: the whole subtree hangs from the loose link of its side.

    For example, with the first 3 nodes for `ts`:

    @verbatim
            8              ts:  3        tg:     8
          /   \                / \              / \
         3     9              1   4            6   9
        / \                                     \
       1   6                                     7
          / \
         4   7
    @endverbatim

    8 has 5 nodes on its left, so it goes to `tg` and loses 3 of them. 3 has
    only 1 on its left, so it goes to `ts`, where those 3 stay; 2 of them are
    1 and 3 itself, so 1 is still to be found on its right. 6 has 1 on its
    left: it goes to `tg` and loses it. And that one is 4, a whole subtree,
    which goes to `ts`.

    @param[in] root of the tree
    @param[in] num how many nodes go to `ts`, at most those of the tree
    @param[out] ts tree with the first `num` nodes
    @param[out] tg tree with the others
    @ingroup Trees
 */
template <RankedBinNodeLike Node> inline
void split_first_nodes(Node * root, size_t num, Node *& ts, Node *& tg) noexcept
{
  Node ** loose_in_ts = &ts;
  Node ** loose_in_tg = &tg;
  Node * p = root;
  while (num != 0 and num != COUNT(p))
    if (const size_t num_left = COUNT(LLINK(p)); num <= num_left)
      {
        COUNT(p) -= num;
        *loose_in_tg = p;
        loose_in_tg = &LLINK(p);
        p = LLINK(p);
      }
    else
      {
        COUNT(p) = num;
        *loose_in_ts = p;
        loose_in_ts = &RLINK(p);
        p = RLINK(p);
        num -= num_left + 1; // the left subtree and the node are in ts
      }

  // what is left of the tree goes whole to one side
  *loose_in_ts = num != 0 ? p : Node::NullPtr;
  *loose_in_tg = num != 0 ? Node::NullPtr : p;
}

/// Where a node goes in a split by key.
enum class Split_Side : unsigned char
{
  Lesser,  ///< to the first tree
  Greater, ///< to the second tree
  Equal    ///< it has the key, which cannot be repeated
};

/** @brief Split a tree with counters by the side that `where` gives to
    each node, going down only once.

    It is the way down of a split by key, without the recursion: each node
    hangs from its side as soon as `where` gives it, as the recursion did
    on its way back up. `ts` grows down by its right links and `tg` by its
    left ones. The counters are set at the end, from the top down along
    the two new borders.

    For example, in the tree of the keys 10 to 50 whose root is 40, with
    20 on its left and 10 and 30 below 20, a split by 35 hangs 40 from
    `tg` and 20 from `ts`, and then 30 from the right link of 20. At the
    end, 20 counts the three lesser keys, and 30 those three less 20 and
    its left subtree: one. On the other side, 40 counts the two greater.

    The path waits in a stack only to put the tree back as it was, if a
    node has the key or `where` throws: each node of the path gets back
    its child on the way, and no counter was changed yet.

    @param[in,out] root the tree, which is left empty if it is split
    @param[out] ts the tree of the lesser nodes
    @param[out] tg the tree of the greater nodes
    @param[in] where called as `where(p)` with each node on the way down;
    it gives the side of `p`, and it may throw
    @return 1 if it split the tree; 0 if a node has the key, and -1 if the
    way down is longer than `Bin_Tree_Depth_Bound`. In these two cases
    nothing changes.
    @throws anything that `where` throws; then nothing changes
    @ingroup Trees
*/
template <RankedBinNodeLike Node, class Where>
[[gnu::always_inline]] inline // without it, GCC calls it and is slower
int split_in_one_way_down(Node *& root, Node *& ts, Node *& tg, Where && where)
  noexcept(noexcept(where(root)))
{
  struct Step
  {
    Node * node;
    bool to_tg; // it went to tg, and so down by its left link
  };
  InlineStack<Step, Bin_Tree_Depth_Bound> path;

  Node ** loose_in_ts = &ts;
  Node ** loose_in_tg = &tg;
  size_t num_lesser = 0;
  const size_t num_nodes = COUNT(root); // before the counters change
  Node * p = root;

  // Each node of the path gets back its child on the way, and ts and tg
  // their old values
  auto put_back = [&path, &p, &ts, &tg, ts_before = ts, tg_before = tg] () noexcept
    {
      for (Node * child = p; not path.is_empty(); /* nothing */)
        {
          const Step s = path.pop();
          (s.to_tg ? LLINK(s.node) : RLINK(s.node)) = child;
          child = s.node;
        }
      ts = ts_before;
      tg = tg_before;
    };

  auto go_down = [&] ()
    {
      while (p != Node::NullPtr)
        {
          if (path.size() == path.capacity())
            return -1;

          const Split_Side side = where(p);
          if (side == Split_Side::Equal)
            return 0;

          if (side == Split_Side::Greater)
            {
              path.push({p, true});
              *loose_in_tg = p;
              loose_in_tg = &LLINK(p);
              p = LLINK(p);
            }
          else
            {
              path.push({p, false});
              num_lesser += COUNT(LLINK(p)) + 1;
              *loose_in_ts = p;
              loose_in_ts = &RLINK(p);
              p = RLINK(p);
            }
        }
      return 1;
    };

  int done;
  if constexpr (noexcept(where(root)))
    done = go_down();
  else
    try
      {
        done = go_down();
      }
    catch (...)
      {
        put_back();
        throw;
      }

  if (done != 1)
    {
      put_back();
      return done;
    }

  *loose_in_ts = Node::NullPtr;
  *loose_in_tg = Node::NullPtr;

  size_t num = num_lesser;
  for (Node * q = ts; q != Node::NullPtr; q = RLINK(q))
    {
      COUNT(q) = num;
      num -= COUNT(LLINK(q)) + 1;
    }

  num = num_nodes - num_lesser;
  for (Node * q = tg; q != Node::NullPtr; q = LLINK(q))
    {
      COUNT(q) = num;
      num -= COUNT(RLINK(q)) + 1;
    }

  root = Node::NullPtr;
  return 1;
}

/** @brief Split an extended binary search tree according to a key

    `split_key_rec_xt(root, key, l, r, cmp)` splits a tree according a
    non-existing key

    @param[in,out] root pointer to tree root
    @param[in] key for splitting
    @param[out] l tree with keys lesser than `key`
    @param[out] r tree with keys greater than `key`
    @param[in,out] cmp comparison function
    @return `true` if tree was split; that is if `key` is not in the
    tree. Otherwise, if `key` is in the tree, `false` is returned
    @throws anything that `cmp` throws; then `root`, `l` and `r` are put
    back as they were.
    @note It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.

    @ingroup Trees
*/
template <BinNodeLike Node, class Compare> inline
bool split_key_rec_xt(Node *& root, const typename Node::key_type & key,
                      Node *& l, Node *& r, Compare & cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  const int done = split_in_one_way_down(root, l, r, [&key, &cmp] (Node * p)
    noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
    {
      if (cmp(key, KEY(p)))
        return Split_Side::Greater;
      return cmp(KEY(p), key) ? Split_Side::Lesser : Split_Side::Equal;
    });
  if (done != -1)
    return done == 1;

  // Deeper than the stack: first, how many keys are lesser, and then the split
  size_t num_lesser = 0;
  Node * p = root;
  while (p != Node::NullPtr)
    if (cmp(key, KEY(p)))
      p = LLINK(p);
    else if (cmp(KEY(p), key))
      {
        num_lesser += COUNT(LLINK(p)) + 1;
        p = RLINK(p);
      }
    else
      return false; // the key is in the tree

  split_first_nodes(root, num_lesser, l, r);
  root = Node::NullPtr;
  return true;
}


/** @brief Split an extended binary search tree according to a key, with a
    temporary comparison criteria.

    @param[in,out] root pointer to tree root
    @param[in] key for splitting
    @param[out] l tree with keys lesser than `key`
    @param[out] r tree with keys greater than `key`
    @param[in] cmp comparison criteria
    @return `true` if `key` was not in the tree, which is then split
    @throws anything that `cmp` throws; then the trees are left as they
    were. It is `noexcept` only if `cmp` cannot throw.
    @ingroup Trees
*/
template <BinNodeLike Node,
              class Compare = Aleph::less<typename Node::key_type>> inline
bool split_key_rec_xt(Node *& root, const typename Node::key_type & key,
                      Node *& l, Node *& r, Compare && cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  return split_key_rec_xt(root, key, l, r, cmp);
}


/** @brief Split an extended binary search tree according to a key which can
    be in the tree.

    `split_key__dup_rec_xt(root, key, l, r, cmp)` splits a tree according a
    key. The key can be in the tree.

    @param[in,out] root pointer to tree root
    @param[in] key for splitting
    @param[out] l tree with keys lesser or equal than `key`
    @param[out] r tree with keys greater than `key`
    @param[in] cmp comparison criteria
    @throws anything that `cmp` throws; then `root`, `l` and `r` are put
    back as they were.
    @note It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.

    @ingroup Trees
*/
 template <BinNodeLike Node, class Compare> inline
void split_key_dup_rec_xt(Node *& root, const typename Node::key_type & key,
                          Node *& l, Node *& r, Compare & cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  if (split_in_one_way_down(root, l, r, [&key, &cmp] (Node * p)
        noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
        {
          return cmp(key, KEY(p)) ? Split_Side::Greater : Split_Side::Lesser;
        }) == 1)
    return;

  // Deeper than the stack: first, how many keys are not greater, and then
  // the split
  size_t num = 0;
  Node * p = root;
  while (p != Node::NullPtr)
    if (cmp(key, KEY(p)))
      p = LLINK(p);
    else
      {
        num += COUNT(LLINK(p)) + 1;
        p = RLINK(p);
      }

  split_first_nodes(root, num, l, r);
  root = Node::NullPtr;
}


/** @brief Split an extended binary search tree according to a key which can
    be in the tree, with a temporary comparison criteria.

    @param[in,out] root pointer to tree root
    @param[in] key for splitting
    @param[out] l tree with keys lesser or equal than `key`
    @param[out] r tree with keys greater than `key`
    @param[in] cmp comparison criteria
    @throws anything that `cmp` throws; then the trees are left as they
    were. It is `noexcept` only if `cmp` cannot throw.
    @ingroup Trees
*/
 template <BinNodeLike Node,
              class Compare = Aleph::less<typename Node::key_type>> inline
void split_key_dup_rec_xt(Node *& root, const typename Node::key_type & key,
                          Node *& l, Node *& r, Compare && cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  return split_key_dup_rec_xt(root, key, l, r, cmp);
}

    /** Insert a node `p` as root of an extended binary search tree.

        `insert_root_xt(root, p)` inserts as root in the extended binary search
        tree `root` the node `p`. After insertion, if there is no
        duplicated key, `p` becomes the root of the tree.

        @param[in,out] root of tree
        @param[in] p pointer to the node to insert
        @param[in] cmp comparison criteria
        @return if the key contained in `p` is not in tree, then returns
        `p`, since this was inserted and has become the root. Otherwise,
        it returns `Node::NullPtr`

        @ingroup Trees
     */
    template <RankedBinNodeLike Node, class Compare> inline
Node * insert_root_xt(Node *& root, Node * p, Compare & cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  if (root == Node::NullPtr)
    {
      root = p;
      return p;
    }

  if (not split_key_rec_xt(root, KEY(p), LLINK(p), RLINK(p), cmp))
    return Node::NullPtr;

  COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
  root = p;

  return p;
}

/// @brief See `insert_root_xt(Node *& root, Node * p, Compare & cmp)`.
    template <BinNodeLike Node,
              class Compare = Aleph::less<typename Node::key_type>> inline
Node * insert_root_xt(Node *& root, Node * p, Compare && cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  return insert_root_xt(root, p, cmp);
}

    /** Insert a node as root of an extended binary search tree.

        `insert_dup_root_xt(root, p, cmp)` inserts the node `p` as the
        new root of the tree `root`.

        This insertion allows duplicates.

        @param[in,out] root of tree
        @param[in] p pointer to the to insert
        @param[in] cmp comparison criteria
        @return pointer to the inserted node `p` that has became root

        @ingroup Trees
     */
    template <RankedBinNodeLike Node, class Compare> inline
Node * insert_dup_root_xt(Node *& root, Node * p, Compare & cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  if (root == Node::NullPtr)
    {
      COUNT(p) = 1;
      LLINK(p) = RLINK(p) = Node::NullPtr;
      return root = p;
    }

  split_key_dup_rec_xt(root, KEY(p), LLINK(p), RLINK(p), cmp);
  COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;

  return root = p;
}

/// @brief See `insert_dup_root_xt(Node *& root, Node * p, Compare & cmp)`.
template <BinNodeLike Node,
	  class Compare = Aleph::less<typename Node::key_type>> inline
Node * insert_dup_root_xt(Node *& root, Node * p, Compare && cmp = Compare())
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  return insert_dup_root_xt(root, p, cmp);
}


 /**  Split a extended binary tree according to a position

      `split_pos_rec(r, i, ts, tg)` splits the tree with root `r` en two
        trees `ts` and `tg` according to a position `i`. `ts` contains
        the keys from 0 to `i - 1` inorder sense and `tg` the keys from
        `i` to n - 1. After completion the original tree `r` becames
        empty.

        @param[in,out] r pointer to the root of tree
        @param[in] i position for splitting
        @param[out] ts tree where the rank of keys \f$[0, i)\f$ will be put
        @param[out] tg tree where the rank of keys \f$[i, n]\f$ will be put

        @ingroup Trees
    */
template <RankedBinNodeLike Node> inline
void split_pos_rec(Node *& r, const size_t i, Node *& ts, Node *& tg)
{
  ah_out_of_range_error_if(i > COUNT(r)) << "infix position out of range";

  split_first_nodes(r, i, ts, tg);
  r = Node::NullPtr;
}

    /** Insert a node in a specific inorder position in a binary tree.

        `insert_by_pos_xt(r, p, pos)` inserts in the position `pos` the
        node `p`.

        \warning According to the key contained in `p`, the insertion could
        violate the required order for a binary search tree

        @param[in,out] r root of tree
        @param[in] p node to insert
        @param[in] pos position to insert the node

        @ingroup Trees
     */
    template <RankedBinNodeLike Node>  inline
void insert_by_pos_xt(Node *& r, Node * p, size_t pos)
{
  assert(COUNT(Node::NullPtr) == 0);

  split_pos_rec(r, pos, LLINK(p), RLINK(p));
  COUNT(p) = COUNT(LLINK(p)) + 1 + COUNT(RLINK(p));
  r = p;
}

/// @brief For join_choosing(): the subtree `loser` will be below `winner`.
template <RankedBinNodeLike Node> inline
void count_absorbed(Node * winner, Node * loser) noexcept
{
  COUNT(winner) += COUNT(loser);
}

    /** Exclusive union of two extended binary search trees

        `join_exclusive_xt(ts, tg)` joins `ts` with `tg` in a
        tree. The trees must be exclusive in the sense that the all
        the keys of `ts` must be lesser than all the keys of `tg`.

        @param[in] ts extended binary search tree with keys lesser than `tg`
        @param[in] tg extended binary search tree with keys greater than `tg`

        @ingroup Trees
        @see remove_by_key_xt()
     */
    template <RankedBinNodeLike Node> inline
Node * join_exclusive_xt(Node *& ts, Node *& tg) noexcept
{
  if (ts == Node::NullPtr)
    return tg;

  if (tg == Node::NullPtr)
    return ts;

  // the roots are taken by turns, first that of ts, as in join_exclusive()
  bool turn_of_ts = false;
  Node * root = join_choosing(ts, tg, [&turn_of_ts] (Node *, Node *) noexcept
                              { return turn_of_ts = not turn_of_ts; },
                              count_absorbed<Node>);

  ts = tg = Node::NullPtr; // should be empty after joining

  return root;
}


/** Take out of a ranked tree the node with a key.

    @param[in,out] root of tree
    @param[in] key to remove
    @param[in] cmp comparison criteria
    @param[in] join called as `join(l, r)` with the subtrees of the node,
    where every key of `l` goes before those of `r`; it gives their union
    @return the removed node, or `Node::NullPtr` if the key is not there
    @throws anything that `cmp` throws, before any change; it is `noexcept`
    only if `cmp` cannot throw.
    @ingroup Trees
 */
template <RankedBinNodeLike Node, class Compare, class Join> inline
Node * take_out_key_xt(Node *& root, const typename Node::key_type & key,
                       Compare & cmp, Join && join)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  Node_Path<Node> way;
  Node *& link = link_of_key(root, key, cmp, [&way] (Node * q) { way.append(q); });
  if (link == Node::NullPtr)
    return Node::NullPtr; // the key is not in the tree

  for (Node * q : way)
    --COUNT(q); // each one has one less node below

  return take_out(link, join);
}

/** Remove a key of extended binary tree

    `remove_by_key_xt(root, key, cmp)` searches in the extended binary
    tree `root` the `key`. If `key` is found, then the node containing
    it is removed from the tree.

    @param[in,out] root of tree
    @param[in] key to search and eventually to remove
    @param[in] cmp comparison criteria
    @return if key is found, then a pointer to the removed node is
    returned. Otherwise, the function returns `Node::NullPtr`

    @see join_exclusive_xt()
    @ingroup Trees
*/
    template <RankedBinNodeLike Node,
              class Compare = Aleph::less<typename Node::key_type>> inline
Node * remove_by_key_xt(Node *& root, const typename Node::key_type & key,
			Compare & cmp) noexcept
{
  return take_out_key_xt(root, key, cmp, join_exclusive_xt<Node>);
}



/// @brief See `remove_by_key_xt()`.
template <BinNodeLike Node, class Compare = Aleph::less<typename Node::key_type>>
inline Node * remove_by_key_xt(Node *& root,
                               const typename Node::key_type & key,
                               Compare && cmp = Compare()) noexcept
{
  return remove_by_key_xt(root, key, cmp);
}


/** Find the link from which the node of an inorder position hangs.

    The nodes of the left subtree of a node come before it, and those of the
    right one, after it. So the position tells the side: if it is less than
    the count of the left subtree, the node is there, in the same position;
    if it is equal, it is this one; if it is greater, it is on the right,
    and its position there does not count the left subtree nor this node.

    @param[in] root of tree
    @param[in] pos inorder position, less than the number of nodes
    @param[in] visit called as `visit(p)` with each node above the link
    @return a reference to the link, which is not empty
    @ingroup Trees
 */
template <RankedBinNodeLike Node, class Visit>
[[nodiscard]] inline Node *& link_of_pos(Node *& root, size_t pos, Visit && visit) noexcept
{
  Node ** link = &root;
  while (true)
    {
      Node * p = *link;
      const size_t num_left = COUNT(LLINK(p));
      if (pos == num_left)
        return *link;

      visit(p);

      if (pos < num_left)
        link = &LLINK(p);
      else
        {
          pos -= num_left + 1;
          link = &RLINK(p);
        }
    }
}

/** Take out of a ranked tree the node of an inorder position.

    @param[in,out] root of tree
    @param[in] pos inorder position, less than the number of nodes
    @param[in] join called as `join(l, r)` with the subtrees of the node,
    where every key of `l` goes before those of `r`; it gives their union
    @return the removed node
    @ingroup Trees
 */
template <RankedBinNodeLike Node, class Join> inline
Node * take_out_pos_xt(Node *& root, const size_t pos, Join && join) noexcept
{
  // the node is there, so those above it are counted on the way down
  return take_out(link_of_pos(root, pos, [] (Node * q) noexcept { --COUNT(q); }), join);
}

/** Remove from a extended binary tree the node whose inorder position
    is `pos`.

    @param[in,out] root of tree
    @param[in] pos iorder position of node to be removed
    @return pointer to the removed node
    \throw out_of_range if `pos` is greater than the number of nodes of tree

    @ingroup Trees
*/
    template <RankedBinNodeLike Node> inline
Node * remove_by_pos_xt(Node *& root, size_t pos)
{
  ah_out_of_range_error_if(pos >= COUNT(root)) << "infix position out of range";

  return take_out_pos_xt(root, pos, join_exclusive_xt<Node>);
}

/** Return `true` if `root` is a valid extended binary tree: the count of
    each node is that of the nodes of its subtree.

    @param[in] root of tree
    @return `true` if every count is right
    @note Only a deep tree, with more than `Bin_Tree_Depth_Bound` subtrees
    waiting at once, takes memory from the heap; a failure of that
    allocation terminates the program, since the function is `noexcept`.

    @ingroup Trees
*/
    template <RankedBinNodeLike Node> inline
bool check_rank_tree(Node * root) noexcept
{
  return holds_for_every_node(root, [] (Node * p) noexcept
    {
      return COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1 == COUNT(p);
    });
}


    /**  Rotate to right the extended bianry tree with root `p`

	 @param[in] p root to rotate
	 @return pointer to the new root
         @ingroup Trees
     */
    template <RankedBinNodeLike Node> inline
Node * rotate_to_right_xt(Node* p) noexcept
{
  assert(p != Node::NullPtr);
  assert(COUNT(LLINK(p)) + 1 + COUNT(RLINK(p)) == COUNT(p));

  Node * q = LLINK(p);
  LLINK(p) = RLINK(q);
  RLINK(q) = p;
  COUNT(p) -= 1 + COUNT(LLINK(q));
  COUNT(q) += 1 + COUNT(RLINK(p));
  assert(COUNT(LLINK(q)) + 1 + COUNT(RLINK(q)) == COUNT(q));
  return q;
}

    /**  Rotate to left the extended binary tree with root `p`.

         @param[in] p root to rotate.
         @return pointer to the new root.
         @ingroup Trees
     */
    template <RankedBinNodeLike Node> inline
Node * rotate_to_left_xt(Node* p) noexcept
{
  assert(p != Node::NullPtr);
  assert(COUNT(LLINK(p)) + 1 + COUNT(RLINK(p)) == COUNT(p));

  Node * q = RLINK(p);
  RLINK(p) = LLINK(q);
  LLINK(q) = p;
  COUNT(p) -= 1 + COUNT(RLINK(q));
  COUNT(q) += 1 + COUNT(LLINK(p));
  assert(COUNT(LLINK(q)) + 1 + COUNT(RLINK(q)) == COUNT(q));
  return q;
}


/** Search or insert a node that may go above others, in a ranked tree.

    As search_or_insert_above(), and it counts the nodes.

    @param[in,out] root of tree
    @param[in] p node to insert, without links and with count 1
    @param[in] cmp comparison criteria
    @param[in] goes_above called as `goes_above(q)` with each node on the
    way down, from the root; `true` if `p` goes above `q`
    @return `p` if it was inserted; otherwise, the node of the tree that has
    its key
    @throws anything that `cmp` throws; then the tree is put back as it
    was. It is `noexcept` only if `cmp` cannot throw.
    @ingroup Trees
 */
template <RankedBinNodeLike Node, class Compare, class Goes_Above> inline
Node * search_or_insert_above_xt(Node *& root, Node * p, Compare & cmp, Goes_Above && goes_above)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  Node_Path<Node> way;
  const auto place = search_key_until(root, KEY(p), cmp, goes_above,
                                      [&way] (Node * q) { way.append(q); });
  if (place.has_key)
    return place.link;

  if (insert_root_xt(place.link, p, cmp) == Node::NullPtr) // the key is below
    return link_of_key(place.link, KEY(p), cmp);

  for (Node * q : way)
    ++COUNT(q);

  return p;
}

/** Insert in a ranked tree a node that may go above others, and whose key
    may be repeated.

    As insert_dup_above(), and it counts the nodes.

    @param[in,out] root of tree
    @param[in] p node to insert, without links and with count 1
    @param[in] cmp comparison criteria
    @param[in] goes_above called as `goes_above(q)` with each node on the
    way down, from the root; `true` if `p` goes above `q`
    @return `p`
    @throws anything that `cmp` throws; then the tree is put back as it
    was. It is `noexcept` only if `cmp` cannot throw.
    @ingroup Trees
 */
template <RankedBinNodeLike Node, class Compare, class Goes_Above> inline
Node * insert_dup_above_xt(Node *& root, Node * p, Compare & cmp, Goes_Above && goes_above)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  Node_Path<Node> way;
  Node *& link = search_dup_key_until(root, KEY(p), cmp, goes_above,
                                      [&way] (Node * q) { way.append(q); });
  insert_dup_root_xt(link, p, cmp);

  for (Node * q : way)
    ++COUNT(q);

  return p;
}

    /** Search or insert a key in an extended binary search tree

        @param[in] root of the tree
        @param[in] p pointer to the node whose key must be searched and
        eventually, if not found, be inserted
        @param[in] cmp comparison criteria
        @return if the node was inserted (its key was not in the tree),
        then the inserted node is returned. Otherwise, a pointer to a
        node containg the key in returned
     */
    template <RankedBinNodeLike Node, class Key, class Compare> inline
Node * search_or_insert_root_rec_xt(Node * root, Node * p, Compare & cmp)
      noexcept
{
  // To insert p as a leaf and to rotate it up to the root gives the same
  // tree as to split by its key and to put p over both parts
  if (insert_root_xt(root, p, cmp) != Node::NullPtr)
    return p;

  return searchInBinTree(root, KEY(p), cmp); // the node that has the key
}


/// @brief See `search_or_insert_root_rec_xt()`.
template <BinNodeLike Node, class Key,
              class Compare = Aleph::less<typename Node::key_type>> inline
Node * search_or_insert_root_rec_xt(Node * root, Node * p,
                                    Compare && cmp = Compare()) noexcept
{
  return search_or_insert_root_rec_xt<Node, Key>(root, p, cmp);
}


/** Base iterator template for ranked binary search trees.

    This template provides a common implementation for iterators
    on trees that support O(log n) select and position operations
    via subtree counters.

    The TreeType must provide:
    - getRoot() returning Node*&
    - key_comp() returning Compare&
    - remove(const Key&) returning Node*

    @tparam TreeType the tree class type
    @tparam Node the node type
    @tparam Key the key type
    @tparam Compare comparison functor

    @ingroup Trees
*/
template <class TreeType, class Node, typename Key, class Compare>
class BinTreeXt_Iterator
{
protected:

  mutable TreeType * tree_ptr;
  mutable Node * curr;
  mutable std::ptrdiff_t curr_pos;

  static constexpr std::ptrdiff_t Pos_Not_Current = -1;
  static constexpr std::ptrdiff_t Pos_Before_First = -1;
  static constexpr std::ptrdiff_t Pos_Empty_Container = -2;
  static constexpr std::ptrdiff_t Pos_Not_Updated = -3;
  static constexpr std::ptrdiff_t Pos_Out_Of_Range =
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

  // The position of the node itself: among equivalent keys, a search by
  // its key could find another node and put the iterator on it. A free
  // function of this header: BinTreeXt_Operation is declared in
  // tpl_binTreeOps.H, after this one, and naming it here kept has_curr()
  // from compiling
  void update_pos() const noexcept(nothrow_compare_v<Compare, Key>)
  {
    assert(curr != nullptr);
    curr_pos = Aleph::inorder_position_of_node(tree_ptr->getRoot(), curr,
                                               tree_ptr->key_comp());
  }

  // A position that a std::ptrdiff_t cannot hold is past the end of every
  // tree: it is kept as Pos_Out_Of_Range, the least std::ptrdiff_t, a
  // negative position, which has no node either, and from which next_ne()
  // would take some 2^63 steps to leave the negative ones, as next_ne()
  // goes to it from the greatest std::ptrdiff_t. Converting it would give
  // a negative position, or with a size_t wider than it a position with a
  // node
  static std::ptrdiff_t saturated_pos(const size_t pos) noexcept
  {
    constexpr auto max_pos =
      static_cast<size_t>(std::numeric_limits<std::ptrdiff_t>::max());
    return pos < max_pos ? static_cast<std::ptrdiff_t>(pos) : Pos_Out_Of_Range;
  }

  // A position outside [0, size()) has no node: past the end it comes
  // from reset_to_pos(), from the constructor with a position, from
  // next_ne() at the end or from keys removed from the tree, and select()
  // would throw inside noexcept. A negative one is checked first: an
  // iterator built by default has no tree to read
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

  BinTreeXt_Iterator() noexcept
    : tree_ptr(nullptr), curr(nullptr), curr_pos(Pos_Not_Current)
  { /* empty */ }

  BinTreeXt_Iterator(const TreeType & __tree) noexcept
    : tree_ptr(&const_cast<TreeType&>(__tree)), curr(nullptr)
  {
    curr_pos = is_container_empty() ? Pos_Empty_Container : 0;
  }

  BinTreeXt_Iterator(const TreeType & __tree, Node * __curr) noexcept
    : tree_ptr(&const_cast<TreeType&>(__tree)),
      curr(__curr), curr_pos(Pos_Not_Updated)
  { /* empty */ }

  /** Initialize an iterator on the inorder position `pos`.

      @param[in] __tree the tree to iterate
      @param[in] pos inorder position; at size() or past it, the iterator
      is at the end, without current node, even if a std::ptrdiff_t
      cannot hold it.
  */
  BinTreeXt_Iterator(const TreeType & __tree, const size_t pos) noexcept
    : tree_ptr(&const_cast<TreeType&>(__tree)),
      curr(nullptr), curr_pos(saturated_pos(pos))
  { /* empty */ }

  BinTreeXt_Iterator(const BinTreeXt_Iterator & itor) noexcept
    : tree_ptr(itor.tree_ptr), curr(itor.curr), curr_pos(itor.curr_pos)
  { /* empty */ }

  BinTreeXt_Iterator & operator = (const BinTreeXt_Iterator & itor) noexcept
  {
    if (this == &itor)
      return *this;

    tree_ptr = itor.tree_ptr;
    curr = itor.curr;
    curr_pos = itor.curr_pos;

    return *this;
  }

  void reset_first() noexcept
  {
    curr = nullptr;
    curr_pos = is_container_empty() ? Pos_Empty_Container : 0;
  }

  void reset_last() noexcept
  {
    curr = nullptr;
    curr_pos = is_container_empty() ? Pos_Empty_Container :
      static_cast<std::ptrdiff_t>(COUNT(tree_ptr->getRoot())) - 1;
  }

  void end() noexcept
  {
    put_itor_at_the_end(*this);
  }

  /** Put the iterator on the node of a key.

      The node that the iterator had is dropped, so that get_curr() gives
      the node of the new position, not the previous one.

      @param[in] key to guide the position; if it is not in the tree, the
      position is the one that the find_position() of the tree gives.
      @throws anything that find_position() of the tree throws, as what
      the comparison throws; then the iterator is left as it was. It is
      `noexcept` only if find_position() is.
  */
  void reset_to_key(const Key & key)
    noexcept(noexcept(tree_ptr->find_position(key)))
  {
    const auto p = tree_ptr->find_position(key);
    curr = nullptr;
    curr_pos = p.first;
  }

  void reset_to_node(Node * node) noexcept
  {
    curr = node;
    curr_pos = Pos_Not_Updated;
  }

  /** Put the iterator on the inorder position `pos`.

      @param[in] pos inorder position; at size() or past it, the iterator
      is at the end, without current node, even if a std::ptrdiff_t
      cannot hold it.
  */
  void reset_to_pos(const size_t pos) noexcept
  {
    curr = nullptr;
    curr_pos = saturated_pos(pos);
  }

  /** Return the current node.

      A position past the end has no node, whichever way the iterator got
      there: then it gives `nullptr`, without the check of select(), which
      would throw. A node that the iterator already found stays its
      current one, though: if the tree changes, as when keys before it are
      removed, it may give that node while has_curr() is false. A change
      of the tree invalidates the iterator, which must then be put on a
      position again.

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
      << "Iterator is before the first key";
    ah_range_error_if(curr_pos < 0 or
                      curr_pos > static_cast<std::ptrdiff_t>(COUNT(tree_ptr->getRoot())))
      << "Iterator is past the end";

    return curr_pos;
  }

  /// @brief See `get_current_position()`.
  size_t get_pos() const { return get_current_position(); }

  /** Return `true` if the iterator has a current node.

      @return `true` if the position of the iterator has a node.
      @throws anything that the comparison throws while it computes the
      position of a node that the iterator was put on, as reset_to_node()
      does. It is `noexcept` only if the comparison cannot throw, so that
      what it throws reaches the caller.
  */
  bool has_curr() const noexcept(nothrow_compare_v<Compare, Key>)
  {
    if (not pos_updated())
      update_pos();

    return curr_pos >= 0 and
      curr_pos < static_cast<std::ptrdiff_t>(COUNT(tree_ptr->getRoot()));
  }

  void prev()
  {
    ah_underflow_error_if(not has_curr()) << "Iterator has no current";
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

  void next()
  {
    ah_overflow_error_if(not has_curr()) << "Iterator has no current";
    next_ne();
  }

  Node * del()
  {
    ah_underflow_error_if(not has_curr()) << "Iterator has no current";

    if (not curr_updated())
      update_curr();

    Node * ret_val = tree_ptr->remove(KEY(curr));
    curr = nullptr;

    return ret_val;
  }

  /** Return `true` if `this` and `itor` are on the same position.

      @param[in] itor the iterator to compare with.
      @return `true` if both iterators are on the same position.
      @throws anything that the comparison throws while it computes the
      position of a node that an iterator was put on. It is `noexcept`
      only if the comparison cannot throw, so that what it throws reaches
      the caller.
  */
  bool operator == (const BinTreeXt_Iterator & itor) const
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

  bool operator != (const BinTreeXt_Iterator & itor) const
  {
    return not (*this == itor);
  }
}; // end class BinTreeXt_Iterator


} // end namespace Aleph

# endif // TPL_BINNODEXT_H
