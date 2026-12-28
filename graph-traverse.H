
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

/** @file graph-traverse.H
 *  @brief Graph traversal algorithms (DFS, BFS).
 *
 *  Provides depth-first search (DFS) and breadth-first search (BFS)
 *  traversal algorithms with customizable visitor callbacks.
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef GRAPH_TRAVERSE_H
#define GRAPH_TRAVERSE_H

#include <ah-graph-concepts.H>

#include <tuple>
#include <cassert>
#include <tpl_agraph.H>
#include <tpl_arrayStack.H>
#include <tpl_arrayQueue.H>
#include <tpl_dynListStack.H>
#include <tpl_dynListQueue.H>

namespace  // local constants to avoid collisions with aleph-graph.H
{
constexpr unsigned char GT_Unprocessed = 0;
constexpr unsigned char GT_Processing = 1;
constexpr unsigned char GT_Processed = 2;
}  // namespace

namespace Aleph
{
/// @cond INTERNAL
namespace graph_traverse_detail
{
/** Whether a traversal whose frontier is `Q` marks a node when it finds it.

    A queue gives the arcs back in the order in which they went in, so
    that the first arc that finds a node is the one that visits it: the
    node is marked when it is found, and no other arc to it goes in. Any
    other frontier, as a stack, can give back first a later arc to the
    node, which in a depth-first search is the one that visits it: the
    node is marked only when it is visited, and every arc to a node not
    yet visited goes in. A frontier that is not listed here takes this
    second way, which is right for any order.

    @tparam Q the template of the frontier
*/
template <template <typename> class Q>
inline constexpr bool marks_when_found = false;

/// A queue of lists gives the arcs back in the order in which they went in.
template <>
inline constexpr bool marks_when_found<DynListQueue> = true;

/// And so does a queue in an array.
template <>
inline constexpr bool marks_when_found<ArrayQueue> = true;

/// And one of fixed capacity, which then needs room for an arc for each
/// node, and not for each arc: those to the nodes not yet visited of a
/// complete digraph of 60 nodes do not fit in the 1024 items that it has
/// if it is not given a capacity.
template <>
inline constexpr bool marks_when_found<FixedQueue> = true;
} // namespace graph_traverse_detail
/// @endcond
} // namespace Aleph

/** Traverse a graph depth-first or breadth-first and execute a visit function.

    This class template provides generic graph traversal capabilities using
    either depth-first search (DFS) or breadth-first search (BFS) depending
    on the queue type Q used.

    @tparam GT Graph type
    @tparam Itor Iterator type for traversing node arcs
    @tparam Q Queue type: ArrayStack for DFS, DynListQueue for BFS
    @tparam Show_Arc Arc filter functor

    @note A queue of the library (`DynListQueue`, `ArrayQueue` or
          `FixedQueue`) marks a node `GT_Processing` when an arc finds
          it; any other frontier, as a stack, leaves it unmarked until it
          visits it. Then `operator()(start, op)` and `exec()` put in a
          queue only the arc that finds a node, and in a stack every arc
          to a node not yet visited, so that the stack can hold an arc
          for each arc of the graph: the node that a later arc finds is
          visited from there, as in a depth-first search. The overload
          with an operation for the arcs puts in, with any frontier,
          every arc to a node not yet visited, and calls `arc_op` for
          each one. Before 7.11.2 a stack marked a node when an arc found
          it too, so that a filter or an operation that reads the marks
          saw it marked, and `operator()(start, op)` and `exec()` visited
          in an order that no depth-first search gives: with the arcs
          0→1, 0→2, 0→3 and 3→1, they visited 0, 3, 2 and 1, where 1
          comes before 2 because 3 finds it.

    @note The stack of `Graph_Traverse_DFS`, and the frontier when `Q`
          is not given, is an `ArrayStack`, which takes memory only when
          it grows; before 7.11.2 it was a `DynListStack`, which takes it
          for each arc that it holds, and which a traversal still takes
          if `Q` names it.

    @warning `graph-traverse-generators.H`'s `Graph_Traverse_Generator`
             re-implements `operator()(start, op)`'s algorithm as a
             coroutine (a plain callback can't `co_yield`, so it can't just
             wrap this class). A behavioral fix here — anything touching
             node/arc state transitions, not just cosmetics — needs the
             matching fix applied there too; it will not pick it up
             automatically. See its own class-level `@see` back to here.

    @note The filter must not read the marks, the counters or the cookies of
          the nodes and of the arcs: all of them are cleared before it is
          asked. See "What a filter may read" in ITERATOR_FILTERS.md.

    @ingroup Graphs
 */
template <AlephGraph GT, class Itor, template <typename T> class Q = ArrayStack,
          ArcFilter<GT> Show_Arc = Dft_Show_Arc<GT>>
class Graph_Traverse
{
  GT &g;
  Show_Arc sa;

  /// Whether a node is marked when an arc finds it, or when it is visited
  static constexpr bool Marks_When_Found =
    Aleph::graph_traverse_detail::marks_when_found<Q>;

  /// The state of a node that an arc in the frontier leads to, before
  /// its visit
  static constexpr unsigned char Found = Marks_When_Found ? GT_Processing : GT_Unprocessed;

  /** Prepare arc `a` (leading to `tgt`) for frontier expansion out of
      `start`/`curr`, and report whether the caller should enqueue it.

      If `tgt` is a genuine new discovery (`Unprocessed`), `a` is marked
      `Processing`, and `tgt` too if the frontier marks a node when it
      finds it (a queue), and this returns `true` — the caller should
      enqueue `a`. Otherwise (`tgt` already `Processing` or `Processed`,
      which includes the `tgt == start`/`tgt == curr` self-loop case:
      `start`/`curr` is already `Processed` by the time this runs) `a` is
      marked `Processed` and this returns `false` — the caller must not
      enqueue it. With a stack no node is `Processing`, so that every arc
      to a node not yet visited goes in. Shared by every seeding loop
      below so the self-loop guard exists in exactly one place.

      @param a arc under consideration
      @param tgt the node `a` leads to
      @return `true` if `a` was queued for expansion, `false` otherwise
  */
  static bool seed_arc(typename GT::Arc *a, typename GT::Node *tgt) noexcept
  {
    if (tgt->state() != GT_Unprocessed)
      {
        a->set_state(GT_Processed);
        return false;
      }
    a->set_state(GT_Processing);
    if constexpr (Marks_When_Found)
      tgt->set_state(GT_Processing);
    return true;
  }

public:
  /// Construct a traverser with a graph and arc filter
  Graph_Traverse(GT &__g, Show_Arc __sa = Show_Arc()) : g(__g), sa(__sa) {}

  /** Traverse the graph starting from `start` and execute `op` on each node.

      @param start Starting node for traversal
      @param op Operation to execute on each visited node. Must return bool;
             return false to stop traversal early.
      @return Number of nodes visited
  */
  template <class Node_Op>
  size_t operator () (typename GT::Node *start, Node_Op &op)
  {
    assert(start != nullptr);
    g.reset_nodes();
    g.reset_arcs();

    size_t count = 1;
    start->set_state(GT_Processed);
    if (not op(start))
      return count;

    Q<typename GT::Arc *> q;
    for (Itor it(start, sa); it.has_curr(); it.next_ne())
      {
        typename GT::Arc *a = it.get_curr();
        typename GT::Node *tgt = g.get_connected_node(a, start);
        if (seed_arc(a, tgt))
          q.put(a);
      }

    const size_t n = g.vsize();
    while (not q.is_empty() and count < n)
      {
        typename GT::Arc *arc = q.get();
        assert(arc->state() == GT_Processing);
        arc->set_state(GT_Processed);

        typename GT::Node *s = g.get_src_node(arc);
        typename GT::Node *t = g.get_tgt_node(arc);
        if (s->state() == GT_Processed and t->state() == GT_Processed)
          continue;

        typename GT::Node *curr = s->state() == GT_Processed ? t : s;
        assert(curr->state() == Found);
        ++count;
        curr->set_state(GT_Processed);
        if (not op(curr))
          return count;

        for (Itor it(curr, sa); it.has_curr(); it.next_ne())
          {
            typename GT::Arc *a = it.get_curr();
            if (a->state() != GT_Unprocessed)
              continue;
            typename GT::Node *tgt = g.get_connected_node(a, curr);
            if (seed_arc(a, tgt))
              q.put(a);
          }
      }

    return count;
  }

  /// \overload
  template <class Node_Op>
  size_t operator () (typename GT::Node *start, Node_Op &&op = Node_Op())
  {
    return (*this)(start, op);
  }

  /** Execute operation op(curr, arc) where curr is the visited node
      and arc is the incoming arc.

      @param start Starting node for traversal
      @param op Operation to execute. Signature: bool op(Node*, Arc*).
             The arc parameter is nullptr for the start node.
             Return false to stop traversal early.
      @return Number of nodes visited
  */
  template <class Op>
  size_t exec(typename GT::Node *start, Op &op)
  {
    assert(start != nullptr);
    g.reset_nodes();
    g.reset_arcs();

    size_t count = 1;
    start->set_state(GT_Processed);
    if (not op(start, nullptr))
      return count;

    using Pair = std::tuple<typename GT::Node *, typename GT::Arc *>;
    Q<Pair> q;
    for (Itor it(start, sa); it.has_curr(); it.next_ne())
      {
        typename GT::Arc *a = it.get_curr();
        typename GT::Node *tgt = g.get_connected_node(a, start);
        if (seed_arc(a, tgt))
          q.put(std::make_tuple(start, a));
      }

    const size_t n = g.vsize();
    while (not q.is_empty() and count < n)
      {
        const Pair p = q.get();
        typename GT::Arc *arc = get<1>(p);
        assert(arc->state() == GT_Processing);
        assert(get<0>(p)->state() == GT_Processed);
        arc->set_state(GT_Processed);

        typename GT::Node *curr = g.get_connected_node(arc, get<0>(p));
        if (curr->state() == GT_Processed) // a later arc of a stack visited it
          continue;
        assert(curr->state() == Found);
        ++count;
        curr->set_state(GT_Processed);
        if (not op(curr, arc))
          return count;

        for (Itor it(curr, sa); it.has_curr(); it.next_ne())
          {
            typename GT::Arc *a = it.get_curr();
            if (a->state() != GT_Unprocessed)
              continue;
            typename GT::Node *tgt = g.get_connected_node(a, curr);
            if (seed_arc(a, tgt))
              q.put(std::make_tuple(curr, a));
          }
      }

    return count;
  }

  /// \overload
  template <class Operation>
  size_t exec(typename GT::Node *start, Operation &&op = Operation())
  {
    return exec(start, op);
  }

  /** Traverse the graph executing separate operations on nodes and arcs.

      @param start Starting node for traversal
      @param node_op Operation for nodes. Signature: bool node_op(Node*).
      @param arc_op Operation for arcs. Signature: bool arc_op(Arc*).
      @return Tuple of (nodes_visited, arcs_visited)
  */
  template <class Node_Op, class Arc_Op>
  std::tuple<size_t, size_t> operator () (typename GT::Node *start, Node_Op &node_op, Arc_Op &arc_op)
  {
    assert(start != nullptr);
    g.reset_nodes();
    g.reset_arcs();
    Q<typename GT::Arc *> q;

    size_t node_count = 1;
    size_t arc_count = 0;

    start->set_state(GT_Processed);
    if (not node_op(start))
      return std::make_tuple(1, 0);

    for (Itor it(start, sa); it.has_curr(); it.next_ne())
      {
        typename GT::Arc *a = it.get_curr();
        typename GT::Node *tgt = g.get_connected_node(a, start);
        // Deliberately NOT the shared seed_arc() helper: with a queue, this
        // overload reports too the arcs into a node that another arc found
        // and that waits for its visit (Processing), which is why it tests
        // `!= GT_Processed` instead of `== GT_Unprocessed`: such a tgt still
        // enqueues `a` and calls arc_op(a) here, unlike seed_arc(), which the
        // other two overloads use; with a stack, which marks no node when it
        // finds it, both put those arcs in. See DualOpVisitsNodesAndArcs. This
        // still guards the self-loop case (tgt == start is already Processed
        // by this point).
        if (tgt->state() != GT_Processed)
          {
            a->set_state(GT_Processing);
            if constexpr (Marks_When_Found)
              tgt->set_state(GT_Processing);
            q.put(a);
            ++arc_count;
            if (not arc_op(a))
              return std::make_tuple(node_count, arc_count);
          }
        else
          a->set_state(GT_Processed);
      }

    while (not q.is_empty())
      {
        typename GT::Arc *arc = q.get();
        assert(arc->state() == GT_Processing);
        arc->set_state(GT_Processed);

        typename GT::Node *s = g.get_src_node(arc);
        typename GT::Node *t = g.get_tgt_node(arc);
        if (s->state() == GT_Processed and t->state() == GT_Processed)
          continue;

        typename GT::Node *curr = s->state() == GT_Processed ? t : s;
        assert(curr->state() == Found);
        ++node_count;
        curr->set_state(GT_Processed);
        if (not node_op(curr))
          return std::make_tuple(node_count, arc_count);

        for (Itor it(curr, sa); it.has_curr(); it.next_ne())
          {
            typename GT::Arc *a = it.get_curr();
            if (a->state() != GT_Unprocessed)
              continue;
            typename GT::Node *tgt = g.get_connected_node(a, curr);
            if (tgt->state() != GT_Processed)
              {
                q.put(a);
                if constexpr (Marks_When_Found)
                  tgt->set_state(GT_Processing);
                a->set_state(GT_Processing);
                ++arc_count;
                if (not arc_op(a))
                  return std::make_tuple(node_count, arc_count);
              }
            else
              a->set_state(GT_Processed);
          }
      }

    return std::make_tuple(node_count, arc_count);
  }

  /// \overload
  template <class Node_Op, class Arc_Op>
  std::tuple<size_t, size_t> operator () (typename GT::Node *start, Node_Op &&node_op = Node_Op(),
                                          Arc_Op &&arc_op = Arc_Op())
  {
    return (*this)(start, node_op, arc_op);
  }
};

template <class GT, class Itor, class Show_Arc = Dft_Show_Arc<GT>>
using Graph_Traverse_DFS = Graph_Traverse<GT, Itor, ArrayStack, Show_Arc>;

template <class GT, class Itor, class Show_Arc = Dft_Show_Arc<GT>>
using Graph_Traverse_BFS = Graph_Traverse<GT, Itor, DynListQueue, Show_Arc>;

#endif  // GRAPH_TRAVERSE_H
