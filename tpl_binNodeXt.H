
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

# include <algorithm>
# include <cstddef>
# include <limits>
# include <memory>
# include <utility>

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
  size_t i = pos; // in the subtree of r
  while (true)
    {
      assert(i < COUNT(r) and
	     COUNT(LLINK(r)) + COUNT(RLINK(r)) + 1 == COUNT(r));

      // Both children are read, and the next one is chosen without a jump
      Node * const left = LLINK(r);
      Node * const right = RLINK(r);
      __builtin_prefetch(right);
      const size_t num_left = COUNT(left);
      if (i == num_left)
        return r;

      const bool goes_right = i > num_left;
      i -= goes_right * (num_left + 1); // those of the left, and r, come before
      r = goes_right ? right : left;
    }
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


/** @brief The way down to a key in a tree with counters.

    To insert, to remove or to split by key, a tree with counters goes down
    to the key, and it changes what it met only when it knows whether the
    key is there. So it notes the nodes down, and by which side it goes on
    from each one.

    It compares the key once with each node: it goes on by the left of a
    greater one, and by the right of any other one, even if that has the
    key. After the node with the key it only meets greater ones. So it is
    the last one that is not greater, and only that one is compared again.

    For example, in the tree of the keys 10 to 50 whose root is 40, with 20
    on its left and 10 and 30 below 20, the way to 20 goes by 40, 20 and 30,
    and ends at the left link of 30. The last one that is not greater than
    20 is 20 itself: the key is there. The way to 25 is the same, and its
    last one that is not greater is also 20: the key is not there, and it
    would hang from the left link of 30.

    No jump of the way down depends on the key: the processor would miss it
    half of the times. The two children of a node are read, and the next one
    is chosen between them.

    A way that went back up, with end_at_key(), split() or insert(), does not
    go down again.

    @note Only a way of `Bin_Tree_Depth_Bound` nodes or more takes memory
    from the heap, before any change in the tree. If there is none,
    `std::bad_alloc` leaves the tree as it was; in a function that is
    `noexcept`, it terminates the program.
    @ingroup Trees
*/
template <RankedBinNodeLike Node>
class Path_To_Key
{
  using Key = typename Node::key_type;

  struct Step
  {
    Node * node;
    size_t side; // by which it goes on: 1, the left, and 0, the right
  };

  Node *& root;
  Node * end; // the node, or Node::NullPtr, of the link where the way ends
  Step here[Bin_Tree_Depth_Bound];
  std::unique_ptr<Step[]> heap; // only for a longer way
  Step * steps = here;
  size_t capacity = Bin_Tree_Depth_Bound;
  size_t length = 0;

  // The place in the way, counted from 1, of the last node that is not
  // greater than the key, and of the last one that is; 0 if there is none
  size_t last[2] = {0, 0};

  void grow()
  {
    std::unique_ptr<Step[]> more(new Step[2 * capacity]);
    std::copy(steps, steps + capacity, more.get());
    heap = std::move(more);
    steps = heap.get();
    capacity *= 2;
  }

public:
  /// @brief A way that has not left the root of a tree yet.
  explicit Path_To_Key(Node *& root_of_tree) noexcept
    : root(root_of_tree), end(root_of_tree) {}

  Path_To_Key(const Path_To_Key &) = delete;

  Path_To_Key & operator = (const Path_To_Key &) = delete;

  /** @brief Go on down until a node stops the way.

      @param[in] key to look for, the same one in all the way
      @param[in] cmp comparison criteria
      @param[in] stop called as `stop(p)` with each node, before the key is
      compared with it; if it gives `true`, the way ends at the link of `p`
      @return how many nodes the way has, without that of its end
      @throws anything that `cmp` or `stop` throw, and `std::bad_alloc`
  */
  template <class Compare, class Stop>
  [[gnu::always_inline]] inline // without it, GCC calls it and is slower
  size_t go_down(const Key & key, Compare & cmp, Stop && stop)
  {
    Node * p = end;
    size_t n = length;
    while (true)
      {
        Step * const noted = steps;
        const size_t room = capacity;
        while (n < room and p != Node::NullPtr and not stop(p))
          {
            Node * const left = LLINK(p);
            Node * const right = RLINK(p);
            __builtin_prefetch(left);
            __builtin_prefetch(right);

            const bool goes_left = cmp(key, KEY(p));
            noted[n++] = {p, goes_left};
            last[goes_left] = n;
            p = goes_left ? left : right;
          }

        if (n < room)
          break;
        grow(); // out of the loop, where a call makes it slower
      }

    end = p;
    return length = n;
  }

  /// @brief Go on down to an empty link; see go_down(key, cmp, stop).
  template <class Compare>
  [[gnu::always_inline]] inline
  size_t go_down(const Key & key, Compare & cmp)
  {
    return go_down(key, cmp, [] (Node *) noexcept { return false; });
  }

  /** @brief The node of the way that has the key.

      @param[in] key the one of the way
      @param[in] cmp comparison criteria
      @return the node, or `nullptr` if none has the key
      @throws anything that `cmp` throws
  */
  template <class Compare>
  [[nodiscard]] Node * node_with_key(const Key & key, Compare & cmp) const
  {
    if (last[0] == 0)
      return nullptr;

    Node * const p = steps[last[0] - 1].node;
    return cmp(KEY(p), key) ? nullptr : p;
  }

  /// @brief End the way at the link of node_with_key(), which is not `nullptr`.
  void end_at_key() noexcept { length = last[0] - 1; }

  /// @brief The link where the way ends.
  [[nodiscard]] Node *& link() const noexcept
  {
    if (length == 0)
      return root;

    const auto & [p, side] = steps[length - 1];
    Node ** const links[2] = {&RLINK(p), &LLINK(p)};
    return *links[side]; // without a jump
  }

  /// @brief Count one node more below each one of the way.
  void count_one_more() noexcept
  {
    const Step * const noted = steps;
    for (size_t i = 0, n = length; i < n; ++i)
      ++COUNT(noted[i].node);
  }

  /// @brief Count one node less below each one of the way.
  void count_one_less() noexcept
  {
    const Step * const noted = steps;
    for (size_t i = 0, n = length; i < n; ++i)
      --COUNT(noted[i].node);
  }

  /** @brief Go back up, and split the subtree that the way leaves.

      Each node hangs from its side, as in the recursion: a greater one takes
      on its left what is already in `tg`, and any other one takes on its
      right what is already in `ts`. What a node counted, less what the next
      one of the way counted, is the node itself and the subtree that goes
      with it; its side grows by that number, which is what the node counts
      now.

      For example, in the same tree, the way to 35 goes by 40, 20 and 30. On
      the way back up, 30 is the first one of `ts`; 20, which goes with 10,
      takes it on its right, and counts 3; and 40, which goes with 50, is the
      first one of `tg`, and counts 2.

      @param[in] above how many nodes of the way are not split; it ends at the
      link that hangs from them, whose subtree is no longer there
      @param[out] ts the tree of the nodes that are not greater than the key
      @param[out] tg the tree of the greater ones
      @pre The way ends at an empty link.
  */
  void split(const size_t above, Node *& ts, Node *& tg) noexcept
  {
    Node * tree[2] = {Node::NullPtr, Node::NullPtr}; // ts and tg
    size_t num[2] = {0, 0}; // the nodes of each one
    size_t below = 0;       // what the previous node counted
    const Step * const noted = steps;
    for (size_t i = length; i > above; --i)
      {
        const auto [p, side] = noted[i - 1];
        const size_t count = COUNT(p);
        num[side] += count - below;
        below = count;
        COUNT(p) = num[side];

        Node ** const link = side == 1 ? &LLINK(p) : &RLINK(p);
        *link = tree[side]; // chosen in one step with the link, GCC jumps
        tree[side] = p;
      }

    length = above;
    ts = tree[0];
    tg = tree[1];
  }

  /** @brief Insert a node above those that the way met after `above` nodes.

      @param[in] above how many nodes of the way stay above `p`
      @param[in] p node with the key of the way; it takes on its left and on
      its right the two parts of the subtree in whose place it goes
      @pre The way ends at an empty link.
  */
  void insert(const size_t above, Node * p) noexcept
  {
    split(above, LLINK(p), RLINK(p));
    COUNT(p) = COUNT(LLINK(p)) + COUNT(RLINK(p)) + 1;
    link() = p;
    count_one_more();
  }
};

/** Search or insert a node that may go above others, in a ranked tree.

    The node goes down by its key until it goes above another one, whose
    subtree is split by the key to hang from the new node. All the
    insertions are this one: as a leaf, if the node goes above none; as root,
    if it goes above the first one; and in a treap, or in a randomized tree,
    if its priority, or the chance, says so.

    @param[in,out] root of tree
    @param[in] p node to insert
    @param[in] cmp comparison criteria
    @param[in] goes_above called as `goes_above(q)` with each node on the
    way down, from the root; `true` if `p` goes above `q`
    @return `p` if it was inserted; otherwise, the node of the tree that has
    its key
    @throws anything that `cmp` throws; then the tree is left as it was.
    It is `noexcept` only if `cmp` cannot throw.
    @ingroup Trees
 */
template <RankedBinNodeLike Node, class Compare, class Goes_Above> inline
Node * search_or_insert_above_xt(Node *& root, Node * p, Compare & cmp, Goes_Above && goes_above)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  Path_To_Key<Node> path(root);
  const size_t above = path.go_down(KEY(p), cmp, goes_above);
  path.go_down(KEY(p), cmp);
  if (Node * const q = path.node_with_key(KEY(p), cmp); q != nullptr)
    return q;

  path.insert(above, p);
  return p;
}

/** Insert in a ranked tree a node that may go above others, and whose key
    may be repeated.

    As search_or_insert_above_xt(), but it always inserts. The node goes after
    those that have its same key.

    @param[in,out] root of tree
    @param[in] p node to insert
    @param[in] cmp comparison criteria
    @param[in] goes_above called as `goes_above(q)` with each node on the
    way down, from the root; `true` if `p` goes above `q`
    @return `p`
    @throws anything that `cmp` throws; then the tree is left as it was.
    It is `noexcept` only if `cmp` cannot throw.
    @ingroup Trees
 */
template <RankedBinNodeLike Node, class Compare, class Goes_Above> inline
Node * insert_dup_above_xt(Node *& root, Node * p, Compare & cmp, Goes_Above && goes_above)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  Path_To_Key<Node> path(root);
  const size_t above = path.go_down(KEY(p), cmp, goes_above);
  path.go_down(KEY(p), cmp);
  path.insert(above, p);
  return p;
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

  const auto never = [] (Node *) noexcept { return false; }; // a leaf goes above none
  return search_or_insert_above_xt(r, p, cmp, never) == p ? p : Node::NullPtr;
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

  const auto never = [] (Node *) noexcept { return false; }; // a leaf goes above none
  return insert_dup_above_xt(r, p, cmp, never);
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

  const auto never = [] (Node *) noexcept { return false; }; // a leaf goes above none
  return search_or_insert_above_xt(r, p, cmp, never);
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
    @throws anything that `cmp` throws; then `root`, `l` and `r` are left
    as they were.
    @note It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.

    @ingroup Trees
*/
template <BinNodeLike Node, class Compare> inline
bool split_key_rec_xt(Node *& root, const typename Node::key_type & key,
                      Node *& l, Node *& r, Compare & cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  Path_To_Key<Node> path(root);
  path.go_down(key, cmp);
  if (path.node_with_key(key, cmp) != nullptr)
    return false;

  path.split(0, l, r);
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

    `split_key_dup_rec_xt(root, key, l, r, cmp)` splits a tree according a
    key. The key can be in the tree.

    @param[in,out] root pointer to tree root
    @param[in] key for splitting
    @param[out] l tree with keys lesser or equal than `key`
    @param[out] r tree with keys greater than `key`
    @param[in] cmp comparison criteria
    @throws anything that `cmp` throws; then `root`, `l` and `r` are left
    as they were.
    @note It is `noexcept` only if `cmp` cannot throw, so that what a
    comparison throws reaches the caller.

    @ingroup Trees
*/
 template <BinNodeLike Node, class Compare> inline
void split_key_dup_rec_xt(Node *& root, const typename Node::key_type & key,
                          Node *& l, Node *& r, Compare & cmp)
  noexcept(nothrow_compare_v<Compare, typename Node::key_type>)
{
  Path_To_Key<Node> path(root);
  path.go_down(key, cmp); // by the right of an equal key, which goes to l
  path.split(0, l, r);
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
  const auto at_once = [] (Node *) noexcept { return true; }; // the root goes above the first one
  return search_or_insert_above_xt(root, p, cmp, at_once) == p ? p : Node::NullPtr;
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
  const auto at_once = [] (Node *) noexcept { return true; }; // the root goes above the first one
  return insert_dup_above_xt(root, p, cmp, at_once);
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
  Path_To_Key<Node> path(root);
  path.go_down(key, cmp);
  if (path.node_with_key(key, cmp) == nullptr)
    return Node::NullPtr; // the key is not in the tree

  path.end_at_key();
  path.count_one_less(); // the nodes above that of the key
  return take_out(path.link(), join);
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

      // GCC and Clang make one jump of these two choices. It is faster than
      // to wait for num_left, which is read from the left child
      const bool goes_left = pos < num_left;
      pos -= goes_left ? 0 : num_left + 1;
      link = goes_left ? &LLINK(p) : &RLINK(p);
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
  const auto at_once = [] (Node *) noexcept { return true; }; // the root goes above the first one
  return search_or_insert_above_xt(root, p, cmp, at_once);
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
