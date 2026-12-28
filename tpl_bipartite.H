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

/** @file tpl_bipartite.H
 *  @brief Bipartite graph detection and 2-coloring.
 *
 *  Tests if a graph is bipartite (can be 2-colored) and computes
 *  the bipartition if it exists.
 *
 *  ## Features
 *  - Test bipartiteness via BFS
 *  - Compute vertex 2-coloring
 *  - Detect odd cycles (non-bipartite proof)
 *
 *  The graph must not be a digraph, not even with all its arcs from one set
 *  to the other: a node of a digraph does not see the arcs that arrive, so
 *  that the sets would depend on the order in which the nodes were inserted.
 *  The bipartitions and the matchings, compute_bipartite(),
 *  compute_bipartite_all_components(),
 *  compute_maximum_cardinality_bipartite_matching() and
 *  hopcroft_karp_matching(), with their classes, throw `std::domain_error`
 *  for one, before they touch it or the lists of the result.
 *  Use a `List_Graph`, which also keeps the source and the target of each arc.
 *
 *  ## Complexity: O(V + E)
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_BIPARTITE_H
#define TPL_BIPARTITE_H

# include <ah-graph-concepts.H>

#include <tpl_dynDlist.H>
#include <tpl_dynMapTree.H>
#include <tpl_dynListQueue.H>
#include <tpl_net.H>
#include <ah-errors.H>
#include <cookie_guard.H>
#include <tpl_dfs_stack.H>
#include <limits>

namespace Aleph {
enum Bipartite_Color
{
  Bp_White,
  Bp_Red,
  Bp_Blue
};

template <AlephGraph GT>
static long &color(typename GT::Node *p)
{
  return NODE_COUNTER(p);
}

template <AlephGraph GT>
static long &color(typename GT::Arc *a)
{
  return ARC_COUNTER(a);
}

/** Resets the nodes of a graph and, of its arcs, all but the cookies.

Each node is left as reset_nodes() leaves it. Each arc is left with the
control bits, the state and the counter in zero, as reset_arcs() leaves
them, and with the cookie that it has: a matching, which works with the
cookies of the nodes alone, has none of an arc to give back.

@param[in] g the graph.
 */
template <AlephGraph GT>
static void reset_but_arc_cookies(const GT &g)
{
  g.reset_nodes();
  g.for_each_arc([&g](auto a)
                 {
                   g.reset_bits(a);
                   g.reset_counter(a);
                 });
}

/** The partition sets of compute_bipartite(), on a graph that is reset.

Internal: it does not look whether g is a digraph, which its callers reject.

@param[in] g the bipartite graph, with the counter of each node and of
each arc in zero.
@param[out] l one partition set.
@param[out] r the other partition set.
@param[in] sa the filter of the arcs, which each iterator copies.
@exception domain_error if during computation it is determined that
the graph is not bipartite.
@exception bad_alloc if there is not enough memory.
 */
template <AlephGraph GT, ArcFilter<GT> SA>
static void bipartite_sets(const GT &g, DynDlist<typename GT::Node *> &l, DynDlist<typename GT::Node *> &r,
                           SA &sa)
{
  if (g.get_num_nodes() == 0)
    return;

  DynDlist<typename GT::Node *> red, blue;
  for (Node_Iterator<GT> nit(g); nit.has_curr(); nit.next_ne())
    {
      typename GT::Node *p = nit.get_curr();
      if (color<GT>(p) != Bp_White)
        continue; // in a component already colored

      color<GT>(p) = Bp_Red;
      red.put(p);
      l.put(p);

      while (true)
        if (not red.is_empty())  // any red node with unvisited arcs?
          {
            typename GT::Node *p = red.get();
            for (Node_Arc_Iterator<GT, SA> it(p, sa); it.has_curr(); it.next_ne())
              {
                typename GT::Arc *a = it.get_curr();
                ah_domain_error_if(color<GT>(a) == Bp_Red) << "Graph is not bipartite";
                if (color<GT>(a) == Bp_Blue)
                  continue;

                color<GT>(a) = Bp_Red;
                typename GT::Node *q = it.get_tgt_node();
                ah_domain_error_if(color<GT>(q) == Bp_Red) << "Graph is not bipartite";
                if (color<GT>(q) == Bp_Blue)
                  continue;

                color<GT>(q) = Bp_Blue;
                blue.put(q);
                r.put(q);
              }
          }
        else if (not blue.is_empty())  // any blue node with unvisited arcs?
          {
            typename GT::Node *p = blue.get();
            for (Node_Arc_Iterator<GT, SA> it(p, sa); it.has_curr(); it.next_ne())
              {
                typename GT::Arc *a = it.get_curr();
                ah_domain_error_if(color<GT>(a) == Bp_Blue) << "Graph is not bipartite";
                if (color<GT>(a) == Bp_Red)
                  continue;

                color<GT>(a) = Bp_Blue;

                typename GT::Node *q = it.get_tgt_node();
                ah_domain_error_if(color<GT>(q) == Bp_Blue) << "Graph is not bipartite";
                if (color<GT>(q) == Bp_Red)
                  continue;

                color<GT>(q) = Bp_Red;
                red.put(q);
                l.put(q);
              }
          }
        else
          break;
    }
}

/** Computes the partition sets of a bipartite graph.

A graph is bipartite if it can be divided into two subsets l and
r such that every node in l only has edges to nodes in r and
vice versa.

compute_bipartite(g,l,r) takes a bipartite graph g and computes
the bipartition sets named by parameters l and r, respectively. In a
graph that is not connected, the first node of each component, in the
order of the nodes of g, goes to l.

@param[in] g the bipartite graph.
@param[out] l one partition set.
@param[out] r the other partition set.
@param[in] sa the filter of the arcs, which each iterator copies.
@exception domain_error if g is a digraph, or if during computation it is
determined that the graph is not bipartite.
@exception bad_alloc if there is not enough memory.
 @note The filter must not read the marks, the counters or the cookies of
      the nodes and of the arcs: all of them are cleared before it is asked.
      See "What a filter may read" in ITERATOR_FILTERS.md.
@ingroup Graphs
 */
template <AlephGraph GT, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
void compute_bipartite(const GT &g, DynDlist<typename GT::Node *> &l, DynDlist<typename GT::Node *> &r,
                       SA sa = SA())
{
  ah_domain_error_if(g.is_digraph()) << "compute_bipartite(): g is a digraph";

  g.reset_nodes();  // initialize counters to White
  g.reset_arcs();
  bipartite_sets<GT, SA>(g, l, r, sa);
}

/** Class that takes a bipartite graph and computes the partition sets.

A graph is bipartite if it can be divided into two subsets l and
r such that every node in l only has edges to nodes in r and
vice versa.

@ingroup Graphs
  */
template <AlephGraph GT, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
class Compute_Bipartite
{
  SA sa;

public:
  /** Builds the computation with the filter of the arcs.

      @param[in] __sa the filter of the arcs, which each iterator copies.
   */
  explicit Compute_Bipartite(SA __sa = SA()) : sa(std::move(__sa)) {}

  /** Computes the partition sets of a bipartite graph.

@param[in] g the bipartite graph.
@param[out] l one partition set.
@param[out] r the other partition set.
@exception domain_error if g is a digraph, or if during computation it is
determined that the graph is not bipartite.
@exception bad_alloc if there is not enough memory.
  */
  void operator()(const GT &g, DynDlist<typename GT::Node *> &l, DynDlist<typename GT::Node *> &r)
  {
    compute_bipartite<GT, SA>(g, l, r, sa);
  }
};

/** Computes the maximum cardinality matching of a bipartite graph.

compute_maximum_cardinality_bipartite_matching(g,matching)
takes a bipartite graph g and computes the maximum bipartite
matching in the list matching.

The procedure computes the bipartition sets, then constructs
an equivalent unit-capacity flow network and invokes a
maximum flow algorithm on it. The graph need not be connected.
The network has an integer flow, which is exact, and on which
Ford-Fulkerson takes the paths of a depth-first search: with a floating
flow it takes the shortest ones, some 3.5 times slower on this network.

The routine handles two type parameters:
-# GT the bipartite graph type
-# Max_Flow the maximum flow algorithm to use for the computation
.

While it works, the procedure uses the cookies of the nodes of g. On
exit, by return or by exception, each node and each arc has the cookie
that it had on entry. The control bits, the states and the counters of
the nodes and of the arcs are not given back: the procedure resets them.

If some node has a cookie on entry, the procedure keeps those of all the
nodes in an array that it reserves, with an entry for each node. If no
node has one, it reserves nothing for them.

The filter finds in the cookie of each arc what the arc has on entry. It
must not change a cookie, since what it writes is not given back, nor
depend on the cookie of a node, which the procedure uses, nor on a mark or
a counter, of a node or of an arc, all of which are cleared before it is
asked. See "What a filter may read" in ITERATOR_FILTERS.md.

@param[in] g the bipartite graph.
@param[out] matching list of arcs that form the matching.
@param[in] sa the filter of the arcs, which each iterator copies.
@exception domain_error if g is a digraph or is not bipartite.
@exception bad_alloc if there is not enough memory.

@ingroup Graphs
 */
template <AlephGraph GT, template <class> class Max_Flow = Ford_Fulkerson_Maximum_Flow, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
void compute_maximum_cardinality_bipartite_matching(const GT &g,
                                                    DynDlist<typename GT::Arc *> &matching,
                                                    SA sa = SA())
{
  ah_domain_error_if(g.is_digraph()) << "compute_maximum_cardinality_bipartite_matching(): g is a digraph";

  if (g.get_num_nodes() == 0)
    return;

  // Each node gets back the cookie that it has, when the function exits:
  // here it maps the node to its image in the net. If no node has one, to
  // clear them does it, with nothing to save. No cookie of an arc is
  // touched, so that there is none of them to save either
  const bool any_cookie = has_node_cookie(g);
  Cookie_Saver<GT> saved_cookies(g, any_cookie, false);
  Cookie_Guard<GT> cleared_cookies(g, not any_cookie, false);

  DynDlist<typename GT::Node *> l, r;

  // The bipartition, with the arcs of the net, on a graph that is reset
  // as compute_bipartite() resets it, but for the cookies of the arcs
  reset_but_arc_cookies(g);
  bipartite_sets<GT, SA>(g, l, r, sa);

  // An integer flow: the capacities are 1, and with a floating flow
  // Ford-Fulkerson takes the shortest paths, some 3.5 times slower here
  typedef Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, long>> AN;
  AN net;

  // Use a map to store arc mapping since Max_Flow algorithms reset cookies
  DynMapTree<typename AN::Arc *, typename GT::Arc *> arc_map;

  // traverse nodes of g and insert their image in the net. A node without
  // arcs, which matches no other, stays out of it: with no arcs in the net
  // either, it would be a source and a sink of the net, which must have one
  // of each
  bool has_arcs = false;
  for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
    {
      typename GT::Node *p = it.get_curr();
      if (not Node_Arc_Iterator<GT, SA>(p, sa).has_curr())
        continue;
      has_arcs = true;
      NODE_COOKIE(p) = net.insert_node();
    }

  if (not has_arcs)
    return;

  typename AN::Node *source = net.insert_node();

  // traverse nodes of l, connect them to the source and insert their arcs
  for (typename DynDlist<typename GT::Node *>::Iterator i(l); i.has_curr(); i.next_ne())
    {
      typename GT::Node *p = i.get_curr();
      if (NODE_COOKIE(p) == nullptr)
        continue; // without arcs
      typename AN::Node *src = mapped_node<GT, AN>(p);
      net.insert_arc(source, src, 1);

      for (Node_Arc_Iterator<GT, SA> j(p, sa); j.has_curr(); j.next_ne())
        {
          typename GT::Arc *arc = j.get_current_arc_ne();
          // the other end from p, which may be the source of the arc
          typename AN::Node *tgt = mapped_node<GT, AN>(g.get_connected_node(arc, p));
          typename AN::Arc *a = net.insert_arc(src, tgt, 1);
          // Store mapping in map (not cookies, which are cleared by Max_Flow)
          arc_map.insert(a, arc);
        }
    }

  typename AN::Node *sink = net.insert_node();

  // traverse nodes of r and connect them to the sink; each has an arc,
  // since compute_bipartite() puts in r only nodes that it reaches by one
  for (typename DynDlist<typename GT::Node *>::Iterator it(r); it.has_curr(); it.next_ne())
    {
      typename GT::Node *p = it.get_curr();
      net.insert_arc(mapped_node<GT, AN>(p), sink, 1);
    }

  Max_Flow<AN>()(net);

  for (Arc_Iterator<AN> it(net); it.has_curr(); it.next_ne())
    {
      typename AN::Arc *a = it.get_curr();
      if (a->flow == 0)
        continue;

      // Look up the original arc in our map
      auto *pair_ptr = arc_map.search(a);
      if (pair_ptr == nullptr)
        continue;

      matching.append(pair_ptr->second);
    }
}

/** Class for computing the maximum cardinality matching of a bipartite graph.

The class handles two type parameters:
-# GT the bipartite graph type
-# Max_Flow the maximum flow algorithm to use for the computation.
By default, the Ford-Fulkerson algorithm is used.
.

@ingroup Graphs
 */
template <AlephGraph GT, template <class> class Max_Flow = Ford_Fulkerson_Maximum_Flow, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
class Compute_Maximum_Cardinality_Bipartite_Matching
{
  SA sa;

public:
  /** Builds the computation with the filter of the arcs.

      @param[in] __sa the filter of the arcs, which each iterator copies.
   */
  explicit Compute_Maximum_Cardinality_Bipartite_Matching(SA __sa = SA())
    : sa(std::move(__sa)) {}

  /** Computes the maximum bipartite matching of a graph.

      compute_maximum_cardinality_bipartite_matching(g,matching)
      takes a bipartite graph g and computes the maximum bipartite
      matching in the list matching.

      The procedure computes the bipartition sets, then constructs
      an equivalent unit-capacity flow network, and invokes a
      maximum flow algorithm on it.

      @param[in] g the bipartite graph.
      @param[out] matching list of arcs that form the matching.
      @exception domain_error if g is a digraph or is not bipartite.
      @exception bad_alloc if there is not enough memory.
   */
  void operator()(const GT &g, DynDlist<typename GT::Arc *> &matching)
  {
    compute_maximum_cardinality_bipartite_matching<GT, Max_Flow, SA>(g, matching, sa);
  }
};

/** The partition sets of compute_bipartite_all_components(), on a graph
    that is reset.

Internal: it does not look whether g is a digraph, which its callers reject.

@param[in] g the graph to test, with the counter of each node in zero.
@param[out] l one partition set (red nodes).
@param[out] r the other partition set (blue nodes).
@param[in] sa the filter of the arcs, which each iterator copies.
@return true if the graph is bipartite, false otherwise.
@exception bad_alloc if there is not enough memory.
 */
template <AlephGraph GT, ArcFilter<GT> SA>
static bool bipartite_sets_all_components(const GT &g,
                                          DynDlist<typename GT::Node *> &l,
                                          DynDlist<typename GT::Node *> &r,
                                          SA &sa)
{
  using Node = typename GT::Node;

  for (Node_Iterator<GT> nit(g); nit.has_curr(); nit.next_ne())
    {
      Node *start = nit.get_curr();
      if (color<GT>(start) != Bp_White)
        continue;

      color<GT>(start) = Bp_Red;
      l.append(start);

      DynListQueue<Node *> queue;
      queue.put(start);

      while (not queue.is_empty())
        {
          Node *p = queue.get();
          const long p_color = color<GT>(p);
          const long neighbor_color = (p_color == Bp_Red) ? Bp_Blue : Bp_Red;

          for (Node_Arc_Iterator<GT, SA> it(p, sa); it.has_curr(); it.next_ne())
            if (Node *q = it.get_tgt_node(); color<GT>(q) == Bp_White)
              {
                color<GT>(q) = neighbor_color;
                if (neighbor_color == Bp_Red)
                  l.append(q);
                else
                  r.append(q);
                queue.put(q);
              }
            else if (color<GT>(q) == p_color)
              return false;
        }
    }

  return true;
}

/** Computes the partition sets of a bipartite graph handling all
    connected components.

It runs a BFS from each node that is not colored yet, as
compute_bipartite() does, but it tells whether the graph is bipartite
instead of throwing.

@param[in] g the graph to test.
@param[out] l one partition set (red nodes).
@param[out] r the other partition set (blue nodes).
@param[in] sa the filter of the arcs, which each iterator copies.
@return true if the graph is bipartite, false otherwise.
@exception domain_error if g is a digraph.
@exception bad_alloc if there is not enough memory.
 @note The filter must not read the marks, the counters or the cookies of
      the nodes and of the arcs: all of them are cleared before it is asked.
      See "What a filter may read" in ITERATOR_FILTERS.md.
@ingroup Graphs
 */
template <AlephGraph GT, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
bool compute_bipartite_all_components(const GT &g,
                                      DynDlist<typename GT::Node *> &l,
                                      DynDlist<typename GT::Node *> &r,
                                      SA sa = SA())
{
  ah_domain_error_if(g.is_digraph()) << "compute_bipartite_all_components(): g is a digraph";

  g.reset_nodes();
  g.reset_arcs();
  return bipartite_sets_all_components<GT, SA>(g, l, r, sa);
}

/// A left node that the search for an augmenting path goes through, and
/// the next of its arcs to look at, with a copy of the filter of the search
template <AlephGraph GT, ArcFilter<GT> SA>
struct Hopcroft_Karp_Frame
{
  typename GT::Node *u;
  Node_Arc_Iterator<GT, SA> it;

  [[gnu::always_inline]] ALEPH_FLATTEN
  Hopcroft_Karp_Frame(typename GT::Node *n, const SA &sa) : u(n), it(n, sa) {}

  [[gnu::always_inline]] ALEPH_FLATTEN
  void next_arc() noexcept(noexcept(it.next_ne())) { it.next_ne(); }
};

// Moves the iterator of f to the next arc that goes to a free right node,
// which it gives with free set, or to a right node whose partner is in the
// next layer, which it gives; nullptr when the arcs of f.u are done
template <AlephGraph GT, ArcFilter<GT> SA>
[[gnu::always_inline]] ALEPH_FLATTEN inline typename GT::Node *
hopcroft_karp_next(const GT &g, Hopcroft_Karp_Frame<GT, SA> &f, bool &free)
  noexcept(noexcept(f.it.next_ne()))
{
  using Arc = typename GT::Arc;

  const long u_dist = NODE_COUNTER(f.u);
  for (; f.it.has_curr(); f.it.next_ne())
    {
      Arc *arc = f.it.get_current_arc_ne();
      auto v = g.get_connected_node(arc, f.u);  // right-side node

      // v's match partner (maybe nullptr if v is free)
      Arc *match_arc = static_cast<Arc *>(NODE_COOKIE(v));
      if (match_arc == nullptr)  // v is free → augmenting path found
        {
          free = true;
          return v;
        }

      // the partner of v is a left-side node matched to v
      if (auto pair_v = g.get_connected_node(match_arc, v);
          NODE_COUNTER(pair_v) == u_dist + 1)
        return pair_v;
    }
  return nullptr;
}

// Matches the left node of f through the arc on which its iterator stays
template <AlephGraph GT, ArcFilter<GT> SA>
[[gnu::always_inline]] inline void
hopcroft_karp_match(const GT &g, Hopcroft_Karp_Frame<GT, SA> &f) noexcept
{
  auto a = f.it.get_current_arc_ne();
  NODE_COOKIE(f.u) = a;
  NODE_COOKIE(g.get_connected_node(a, f.u)) = a;
  NODE_COUNTER(f.u) = std::numeric_limits<long>::max();
}

// Helper: DFS for augmenting path in Hopcroft-Karp.
// Returns true if an augmenting path from u to a free right-node
// was found and the matching was augmented along it. A path can have as
// many nodes as the graph, too many for recursion, so that the search
// keeps its own stack, frames, empty when it starts and when it ends; the
// order of the visits is that of a recursion. The node being visited keeps
// its frame in here until it visits another; then the frame waits in
// frames, where it goes on when the search comes back. Each frame copies
// sa, the filter of the arcs, and here is a Dfs_Here, which assigns the
// frames if the filter can be assigned.
template <AlephGraph GT, ArcFilter<GT> SA>
static bool hopcroft_karp_dfs(const GT &g, typename GT::Node *u,
                              Dfs_Stack<Hopcroft_Karp_Frame<GT, SA>> &frames,
                              const SA &sa)
{
  using Node = typename GT::Node;
  using Frame = Hopcroft_Karp_Frame<GT, SA>;

  constexpr long INF = std::numeric_limits<long>::max();

  // the nodes of the path that the frames keep, from the last, are matched
  auto match_frames = [&g, &frames]()
    {
      while (not frames.is_empty())
        {
          hopcroft_karp_match(g, frames.top());
          frames.pop();
        }
    };

  auto here = dfs_here<Frame>(u, sa);
  while (true)
    {
      bool free = false;
      if (Node *next = hopcroft_karp_next(g, dfs_frame(here), free))
        {
          if (free)
            {
              hopcroft_karp_match(g, dfs_frame(here));
              match_frames();
              return true;
            }

          frames.push(std::move(dfs_frame(here))); // the iterator stays on the arc
          dfs_replace(here, next, sa);
          continue;
        }

      NODE_COUNTER(dfs_frame(here).u) = INF;  // mark u as "dead" for this phase
      while (true) // back to the nodes that wait
        {
          if (frames.is_empty())
            return false;

          Frame &f = frames.top();
          f.next_arc(); // no path through the arc to the node that died
          if (Node *next = hopcroft_karp_next(g, f, free))
            {
              if (free)
                {
                  match_frames();
                  return true;
                }

              dfs_replace(here, next, sa);
              break;
            }

          NODE_COUNTER(f.u) = INF;
          frames.pop();
        }
    }
}

/** Computes a maximum cardinality matching on a bipartite graph
    using the Hopcroft-Karp algorithm.

The Hopcroft-Karp algorithm runs in O(V + E * sqrt(V)) time, which is
more efficient than the max-flow based approach for sparse bipartite
graphs.

This implementation handles disconnected graphs correctly.

While it works, the procedure uses the cookies of the nodes of g. On
exit, by return or by exception, each node and each arc has the cookie
that it had on entry. The control bits, the states and the counters of
the nodes and of the arcs are not given back: the procedure resets them.

If some node has a cookie on entry, the procedure keeps those of all the
nodes in an array that it reserves, with an entry for each node. If no
node has one, it reserves nothing for them.

The filter finds in the cookie of each arc what the arc has on entry. It
must not change a cookie, since what it writes is not given back, nor
depend on the cookie of a node, which the procedure uses, nor on a mark or
a counter, of a node or of an arc, all of which are cleared before it is
asked. See "What a filter may read" in ITERATOR_FILTERS.md.

@param[in] g the bipartite graph.
@param[out] matching list of arcs forming the maximum matching.
@param[in] sa the filter of the arcs, which each iterator and each frame
of the search copy.
@exception domain_error if g is a digraph or is not bipartite.
@exception bad_alloc if there is not enough memory.
@ingroup Graphs
 */
template <AlephGraph GT, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
void hopcroft_karp_matching(const GT &g, DynDlist<typename GT::Arc *> &matching,
                            SA sa = SA())
{
  using Node = typename GT::Node;
  using Arc = typename GT::Arc;

  constexpr long INF = std::numeric_limits<long>::max();

  ah_domain_error_if(g.is_digraph()) << "hopcroft_karp_matching(): g is a digraph";

  if (g.get_num_nodes() == 0)
    return;

  // Each node gets back the cookie that it has, when the function exits:
  // here it keeps the arc that matches the node. If no node has one, to
  // clear them does it, with nothing to save. No cookie of an arc is
  // touched, so that there is none of them to save either
  const bool any_cookie = has_node_cookie(g);
  Cookie_Saver<GT> saved_cookies(g, any_cookie, false);
  Cookie_Guard<GT> cleared_cookies(g, not any_cookie, false);

  DynDlist<Node *> left_nodes, right_nodes;

  // 2-coloring (uses NODE_COUNTER for color), on a graph that is reset as
  // compute_bipartite_all_components() resets it, but for the cookies of
  // the arcs
  reset_but_arc_cookies(g);
  const bool is_bipartite = bipartite_sets_all_components<GT, SA>(g, left_nodes, right_nodes, sa);
  ah_domain_error_if(not is_bipartite) << "Graph is not bipartite";

  // Now repurpose NODE_COOKIE for matching arcs and
  // NODE_COUNTER for BFS distances (left-side only).

  // Initialize: all nodes are free (NODE_COOKIE = nullptr, from the reset)
  // Set all left-side distances to INF
  for (auto it = left_nodes.get_it(); it.has_curr(); it.next_ne())
    NODE_COUNTER(it.get_curr()) = INF;
  for (auto it = right_nodes.get_it(); it.has_curr(); it.next_ne())
    NODE_COUNTER(it.get_curr()) = 0;  // right-side counters unused

  // BFS phase: returns true if augmenting paths exist
  // Sets distances on left-side nodes
  auto bfs = [&]() -> bool
  {
    DynListQueue<Node *> queue;
    long dist_to_free = INF;

    // Enqueue all free left-side nodes at distance 0
    for (auto it = left_nodes.get_it(); it.has_curr(); it.next_ne())
      if (Node *u = it.get_curr(); NODE_COOKIE(u) == nullptr)  // u is free
        {
          NODE_COUNTER(u) = 0;
          queue.put(u);
        }
      else
        NODE_COUNTER(u) = INF;

    while (not queue.is_empty())
      {
        Node *u = queue.get();
        const long u_dist = NODE_COUNTER(u);

        if (u_dist >= dist_to_free)
          continue;

        for (Node_Arc_Iterator<GT, SA> it(u, sa); it.has_curr(); it.next_ne())
          {
            Arc *arc = it.get_current_arc_ne();
            Node *v = g.get_connected_node(arc, u);  // right-side

            Arc *match_arc = static_cast<Arc *>(NODE_COOKIE(v));
            Node *pair_v = (match_arc != nullptr) ? g.get_connected_node(match_arc, v) : nullptr;

            if (pair_v == nullptr)  // v is free
              dist_to_free = u_dist + 1;
            else if (NODE_COUNTER(pair_v) == INF)
              {
                NODE_COUNTER(pair_v) = u_dist + 1;
                queue.put(pair_v);
              }
          }
      }

    return dist_to_free != INF;
  };

  // Main loop: BFS + DFS phases; the searches share their stack
  Dfs_Stack<Hopcroft_Karp_Frame<GT, SA>> frames;
  while (bfs())
    {
      for (auto it = left_nodes.get_it(); it.has_curr(); it.next_ne())
        if (Node *u = it.get_curr(); NODE_COOKIE(u) == nullptr)  // u is free
          hopcroft_karp_dfs<GT, SA>(g, u, frames, sa);
    }

  // Collect matching arcs from left-side nodes
  DynSetAvlTree<Arc *> seen;
  for (auto it = left_nodes.get_it(); it.has_curr(); it.next_ne())
    {
      Arc *a = static_cast<Arc *>(NODE_COOKIE(it.get_curr()));
      if (a != nullptr and not seen.contains(a))
        {
          matching.append(a);
          seen.insert(a);
        }
    }
}

/** Functor wrapper for hopcroft_karp_matching.

@tparam GT the graph type.
@tparam SA arc filter (default: Dft_Show_Arc<GT>).
@ingroup Graphs
 */
template <AlephGraph GT, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
class Hopcroft_Karp_Matching
{
  SA sa;

public:
  /** Builds the computation with the filter of the arcs.

      @param[in] __sa the filter of the arcs, which the search copies.
   */
  explicit Hopcroft_Karp_Matching(SA __sa = SA()) : sa(std::move(__sa)) {}

  /** Computes the maximum matching using Hopcroft-Karp.

  @param[in] g the bipartite graph.
  @param[out] matching list of arcs forming the maximum matching.
  @exception domain_error if g is a digraph or is not bipartite.
  @exception bad_alloc if there is not enough memory.
   */
  void operator()(const GT &g, DynDlist<typename GT::Arc *> &matching)
  {
    hopcroft_karp_matching<GT, SA>(g, matching, sa);
  }
};
}  // end namespace Aleph

#endif  //  TPL_BIPARTITE_H
