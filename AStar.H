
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


/** @file AStar.H
 *  @brief A* shortest path algorithm.
 *
 *  Implements the A* algorithm for finding the shortest path between two
 *  vertices in a weighted graph using a heuristic function. The algorithm
 *  uses f(n) = g(n) + h(n) where g(n) is the cost from start and h(n) is
 *  the heuristic estimate to the goal. Uses binary heap for O((V+E)log V).
 *
 *  The heuristic must be admissible (never overestimate) for optimal paths.
 *
 *  When no goal is specified (e.g., compute_min_paths_tree), the algorithm
 *  behaves like Dijkstra's algorithm (zero heuristic).
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef ASTAR_H
#define ASTAR_H

# include <ah-graph-concepts.H>

# include <algorithm>
# include <cmath>
# include <concepts>
# include <iostream>
# include <limits>
# include <type_traits>
# include <ahFunction.H>
# include <ah-errors.H>
# include <archeap.H>
# include <tpl_find_path.H>
# include <tpl_agraph.H>
# include <shortest_path_common.H>

namespace Aleph
{

/** @brief Default heuristic for A* (zero heuristic, degrades to Dijkstra).
 *
 *  This is a trivial heuristic that always returns 0. When used,
 *  A* behaves identically to Dijkstra's algorithm.
 *
 *  @tparam GT Graph type.
 *  @tparam Distance Distance accessor functor.
 *
 *  @ingroup Graphs
 */
template <AlephGraph GT, ArcDistance<GT> Distance = Dft_Dist<GT>>
struct Zero_Heuristic
{
  using Distance_Type = typename Distance::Distance_Type;

  Distance_Type operator()(typename GT::Node*, typename GT::Node*) const
  {
    return Distance_Type(0);
  }
};

/** @brief A* algorithm for finding the shortest path between two nodes.
 *
 *  @details This class implements the A* algorithm to find the shortest
 *  path from a source node `start` to a destination node `end` in a
 *  weighted graph.
 *
 *  A* uses a heuristic function h(n) that estimates the cost from node n
 *  to the goal. The algorithm expands nodes in order of f(n) = g(n) + h(n)
 *  where g(n) is the actual cost from start to n.
 *
 *  For the algorithm to find optimal paths, the heuristic must be
 *  *admissible* (never overestimate the true cost) and *consistent*
 *  (satisfy h(n) <= d(n,m) + h(m) for any edge n->m).
 *
 *  This class also provides Dijkstra-compatible methods (compute_min_paths_tree,
 *  paint_min_paths_tree) that use zero heuristic for computing all shortest
 *  paths from a source.
 *
 *  ## Method Categories
 *
 *  **A* Methods (with heuristic, for single-target search):**
 *  - `find_path()` - Find shortest path start->end (recommended)
 *  - `compute_partial_path()` - Same but builds tree structure
 *  - `paint_partial_path()` - Same but marks on original graph
 *
 *  **Dijkstra Methods (no heuristic, for multi-target search):**
 *  - `find_min_path()` - Find path without heuristic
 *  - `compute_min_paths_tree()` - Build complete shortest paths tree
 *  - `paint_min_paths_tree()` - Mark complete tree on graph
 *  - `compute_partial_min_paths_tree()` - Build partial tree until target found
 *  - `paint_partial_min_paths_tree()` - Mark partial tree on graph
 *
 *  The "partial" methods stop as soon as the target node is reached,
 *  while "complete" methods explore all reachable nodes.
 *
 *  The class receives the following template parameters:
 *  -# `GT`: graph type.
 *  -# `Distance<GT>`: class reading the weight.
 *  -# `Heuristic<GT, Distance>`: heuristic functor.
 *  -# `Itor<GT, SA>`: arc iterator type (defaults to Node_Arc_Iterator).
 *  -# `SA`: arc filter for internal iterators.
 *  -# `HeapT<GT, Distance, Access>`: priority-queue adapter.
 *
 *  @note To use a Fibonacci heap, pass ArcFibonacciHeap as HeapT.
 *
 *  @note **Reusability**: This class can be reused for multiple searches.
 *        Each call to find_path(), compute_*(), or paint_*() clears state.
 *
 *  @note If a method throws (for lack of memory, an overflow of the
 *        distances or an exception of `Distance`, `Heuristic` or the
 *        filter), the cookies it set are freed and the graph can be used
 *        again; a tree being built keeps the part already built. With a
 *        filter that can throw (see `nothrow_arc_filter_v`), a method
 *        marks with the bit `Min` the arcs to which it gives a cookie, and
 *        frees them by that mark, without calling the filter again; the
 *        mark stays.
 *
 *  @note With an integral `Distance_Type`, a tentative sum beyond `max()`
 *        does not throw by itself: `std::overflow_error` comes only when
 *        the distance to a node that the start reaches, or to the end,
 *        does not fit. The methods with a heuristic leave out an arc
 *        whose g + h does not fit: if the heuristic does not overestimate,
 *        no path through it fits, and with one that overestimates, they
 *        can throw for an end whose distance fits.
 *
 *  @warning This class is **not thread-safe**. Concurrent calls require
 *           external synchronization.
 *
 *  @warning **Negative weights**: This algorithm does NOT support graphs
 *           with negative edge weights. Use Bellman-Ford for such graphs.
 *           Behavior with negative weights is undefined.
 *
 *  @warning **Inadmissible heuristics**: If the heuristic overestimates
 *           (violates admissibility), A* may return suboptimal paths.
 *           Nothing checks it, nor in debug mode.
 *
 *  @note **Rounding**: with floating weights the sums round, and so does a
 *        heuristic as a distance between two points. Two paths whose costs
 *        differ by less than what their sums round are the same for the
 *        search, which may give either, also with a consistent heuristic.
 *        Use `double`, or integer weights, if such a difference counts.
 *
 *  @see Dijkstra_Min_Paths Floyd_All_Shortest_Paths Bellman_Ford_Min_Paths
 *
 *  @ingroup Graphs
 */
template <AlephGraph GT,
          ArcDistance<GT> Distance = Dft_Dist<GT>,
          class Heuristic = Zero_Heuristic<GT, Distance>,
          template <typename, class> class Itor = Node_Arc_Iterator,
          ArcFilter<GT> SA = Dft_Show_Arc<GT>,
          template <class, class, class> class HeapT = ArcHeap>
class AStar_Min_Path
  : public Shortest_Path_Base<GT, Distance, Itor, SA, HeapT>
{
  using Base = Shortest_Path_Base<GT, Distance, Itor, SA, HeapT>;

  // Import types from base class
  using typename Base::Node_Info;
  using typename Base::Tree_Node_Info;
  using typename Base::Arc_Info;
  using typename Base::Tree_Arc_Info;
  using typename Base::Initialize_Node;
  using typename Base::Initialize_Arc;
  using typename Base::Initialize_Tree_Node;
  using typename Base::Initialize_Tree_Arc;
  using typename Base::Destroy_Node;
  using typename Base::Destroy_Arc;
  using typename Base::Destroy_Tree_Node;
  using typename Base::Destroy_Tree_Arc;

  // Local cookie access macros
#define ANassert(p) (static_cast<Node_Info*>(NODE_COOKIE(p)))
#define ATREENODE(p) (static_cast<Tree_Node_Info*>(NODE_COOKIE(p))->tree_node)
#define AACC(p) (ANassert(p)->dist)
#define AHEAPNODE(p) (ANassert(p)->heap_node)
#define APARENT(p) (ANassert(p)->ret_node)
#define AAassert(p) (static_cast<Arc_Info*>(ARC_COOKIE(p)))
#define AARC_DIST(p) (this->distance(p))
#define ATREEARC(p) (static_cast<Tree_Arc_Info*>(ARC_COOKIE(p))->tree_arc)
#define APOT(p) (AAassert(p)->pot)

  // Import member variables from base
  using Base::sa;
  using Base::heap;
  using Base::painted;
  using Base::ptr_g;
  using Base::s;

  // A* specific: heuristic functor
  Heuristic heuristic;

#ifndef NDEBUG
  // Debug mode: track heuristic validation
  bool validate_heuristic = true;

  void check_heuristic_admissibility(typename GT::Node* node,
                                     typename GT::Node* goal,
                                     const typename Distance::Distance_Type& actual_cost)
  {
    if (!validate_heuristic)
      return;

    auto h_estimate = heuristic(node, goal);
    if (h_estimate > actual_cost)
      {
        std::cerr << "WARNING: Inadmissible heuristic detected!\n";
        std::cerr << "  Heuristic estimate h(" << node << ") = " << h_estimate << "\n";
        std::cerr << "  Actual remaining cost = " << actual_cost << "\n";
        std::cerr << "  Heuristic overestimates by " << (h_estimate - actual_cost) << "\n";
        std::cerr << "  A* may return suboptimal paths.\n";
      }
  }
#endif

public:
  /** Constructor.
   *
   *  @param[in] dist Distance functor for arc weights.
   *  @param[in] __heuristic Heuristic functor for estimating remaining cost.
   *  @param[in] __sa Arc filter for iterators.
   */
  AStar_Min_Path(Distance dist = Distance(),
                 Heuristic __heuristic = Heuristic(),
                 SA __sa = SA())
    : Base(dist, __sa), heuristic(__heuristic)
  {
    // empty
  }

  // Import public methods from base
  using Base::has_computation;
  using Base::is_painted;
  using Base::get_start_node;
  using Base::get_graph;
  using Base::get_distance;
  using Base::get_min_path;
  using Base::copy_painted_min_paths_tree;

  // =========================================================================
  // Methods WITH Heuristic (A* specific)
  // =========================================================================

  /** Computes the shortest path from start to end using A*.
   *
   *  Builds a partial spanning tree containing the shortest path from
   *  start to end, stopping as soon as end is reached.
   *
   *  @param[in] g The graph.
   *  @param[in] start The starting node.
   *  @param[in] end The destination node.
   *  @param[out] tree The partial tree containing the path, mapped to g.
   *  @return Pointer to tree node corresponding to end, or nullptr if
   *          no path exists.
   *  @throw bad_alloc If there is not enough memory.
   *  @throw domain_error If start or end is nullptr, or g is empty.
   */
  typename GT::Node*
  compute_partial_path(const GT& g,
                       typename GT::Node* start,
                       typename GT::Node* end,
                       GT& tree)
  {
    ah_domain_error_if(start == nullptr) << "start node cannot be null";
    ah_domain_error_if(end == nullptr) << "end node cannot be null";
    ah_domain_error_if(g.get_num_nodes() == 0) << "graph is empty";

    this->template init<Initialize_Tree_Node, Initialize_Tree_Arc>(g, start);
    auto guard =
      this->template uninit_on_exit<Destroy_Tree_Node, Destroy_Tree_Arc>();
    clear_graph(tree);

    // Handle trivial case: start == end
    if (start == end)
      {
        NODE_BITS(start).set_bit(Aleph::Spanning_Tree, true);
        AACC(start) = 0;
        auto tree_node = insert_copy_of_node(tree, start);
        ATREENODE(start) = tree_node;
        NODE_COOKIE(tree_node) = start;
        return tree_node;
      }

    NODE_BITS(start).set_bit(Aleph::Spanning_Tree, true);
    AACC(start) = 0;
    ATREENODE(start) = insert_copy_of_node(tree, start);
    NODE_COOKIE(ATREENODE(start)) = start;

    for (Itor<GT, SA> it(start, sa); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_current_arc_ne();
        auto tgt = it.get_tgt_node();
        auto g_cost = AARC_DIST(arc);
        auto h_cost = heuristic(tgt, end);
        // a path through arc costs g + h or more: if that does not fit,
        // neither does the path
        if (this->add_if_fits(g_cost, h_cost, APOT(arc)))
          heap.put_arc(arc, tgt);
      }

    typename GT::Node* result = nullptr;

    while (not heap.is_empty())
      {
        auto garc = heap.get_min_arc();
        if (IS_ARC_VISITED(garc, Aleph::Spanning_Tree))
          continue;

        auto gsrc = g.get_src_node(garc);
        auto gtgt = g.get_tgt_node(garc);

        if (IS_NODE_VISITED(gsrc, Aleph::Spanning_Tree) and
            IS_NODE_VISITED(gtgt, Aleph::Spanning_Tree))
          continue;

        ARC_BITS(garc).set_bit(Aleph::Spanning_Tree, true);

        if (IS_NODE_VISITED(gtgt, Aleph::Spanning_Tree))
          std::swap(gsrc, gtgt);

        NODE_BITS(gtgt).set_bit(Aleph::Spanning_Tree, true);

        auto ttgt = insert_copy_of_node(tree, gtgt);
        ATREENODE(gtgt) = ttgt;
        auto tsrc = ATREENODE(gsrc);

        auto tarc = tree.insert_arc(tsrc, ttgt, garc->get_info());
        ATREEARC(garc) = tarc;

        AACC(gtgt) = this->checked_add(AACC(gsrc), AARC_DIST(garc));

        if (gtgt == end)
          {
            result = ttgt;
            break;
          }

        const auto& g_cost = AACC(gtgt);

        for (Itor<GT, SA> it(gtgt, sa); it.has_curr(); it.next_ne())
          {
            auto arc = it.get_current_arc_ne();
            if (IS_ARC_VISITED(arc, Aleph::Spanning_Tree))
              continue;

            auto tgt = it.get_tgt_node();
            if (IS_NODE_VISITED(tgt, Aleph::Spanning_Tree))
              continue;

            typename Distance::Distance_Type new_g{};
            if (not this->add_if_fits(g_cost, AARC_DIST(arc), new_g))
              continue; // no distance that fits goes through arc
            auto h = heuristic(tgt, end);
            if (this->add_if_fits(new_g, h, APOT(arc))) // as for start
              heap.put_arc(arc, tgt);
          }
      }

    if (this->beyond_max and result == nullptr)
      this->check_beyond_max(g, start, end);

    return result;
  }

  /** Paints the shortest path from start to end on the graph using A*.
   *
   *  This is the memory-efficient version that marks the path
   *  directly on the graph using spanning tree bits.
   *
   *  @param[in] g The graph.
   *  @param[in] start The starting node.
   *  @param[in] end The destination node.
   *  @return true if a path was found, false otherwise.
   *  @throw bad_alloc If there is not enough memory.
   *  @throw domain_error If start or end is nullptr, or g is empty.
   */
  bool paint_partial_path(const GT& g,
                          typename GT::Node* start,
                          typename GT::Node* end)
  {
    ah_domain_error_if(start == nullptr) << "start node cannot be null";
    ah_domain_error_if(end == nullptr) << "end node cannot be null";
    ah_domain_error_if(g.get_num_nodes() == 0) << "graph is empty";

    this->template init<Initialize_Node, Initialize_Arc>(g, start);
    auto guard = this->template uninit_on_exit<Destroy_Node, Destroy_Arc>();

    // Handle trivial case: start == end
    if (start == end)
      {
        NODE_BITS(start).set_bit(Aleph::Spanning_Tree, true);
        AACC(start) = 0;
        painted = true;
        return true;
      }

    NODE_BITS(start).set_bit(Aleph::Spanning_Tree, true);
    AACC(start) = 0;

    for (Itor<GT, SA> it(start, sa); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_current_arc_ne();
        auto tgt = it.get_tgt_node();
        auto g_cost = AARC_DIST(arc);
        auto h_cost = heuristic(tgt, end);
        // a path through arc costs g + h or more: if that does not fit,
        // neither does the path
        if (this->add_if_fits(g_cost, h_cost, APOT(arc)))
          heap.put_arc(arc, tgt);
      }

    bool found = false;

    while (not heap.is_empty())
      {
        auto garc = heap.get_min_arc();
        if (IS_ARC_VISITED(garc, Aleph::Spanning_Tree))
          continue;

        auto src = g.get_src_node(garc);
        auto tgt = g.get_tgt_node(garc);

        if (IS_NODE_VISITED(src, Aleph::Spanning_Tree) and
            IS_NODE_VISITED(tgt, Aleph::Spanning_Tree))
          continue;

        ARC_BITS(garc).set_bit(Aleph::Spanning_Tree, true);

        if (IS_NODE_VISITED(tgt, Aleph::Spanning_Tree))
          std::swap(src, tgt);

        NODE_BITS(tgt).set_bit(Aleph::Spanning_Tree, true);
        APARENT(tgt) = src;

        if (tgt == end)
          {
            found = true;
            break;
          }

        AACC(tgt) = this->checked_add(AACC(src), AARC_DIST(garc));
        const auto& g_cost = AACC(tgt);

        for (Itor<GT, SA> it(tgt, sa); it.has_curr(); it.next_ne())
          {
            auto arc = it.get_current_arc_ne();
            if (IS_ARC_VISITED(arc, Aleph::Spanning_Tree))
              continue;

            auto t = it.get_tgt_node();
            if (IS_NODE_VISITED(t, Aleph::Spanning_Tree))
              continue;

            typename Distance::Distance_Type new_g{};
            if (not this->add_if_fits(g_cost, AARC_DIST(arc), new_g))
              continue; // no distance that fits goes through arc
            auto h = heuristic(t, end);
            if (this->add_if_fits(new_g, h, APOT(arc))) // as for start
              heap.put_arc(arc, t);
          }
      }

    if (this->beyond_max and not found)
      this->check_beyond_max(g, start, end);

    painted = true;

    return found;
  }

  /** Finds the shortest path from start to end using A*.
   *
   *  This is the recommended entry point for A* with heuristic.
   *  It paints the graph and extracts the path in one call.
   *
   *  @param[in] g The graph.
   *  @param[in] start The starting node.
   *  @param[in] end The destination node.
   *  @param[out] path The shortest path (empty if no path exists).
   *  @return The total cost, or max value if no path exists.
   *  @throw bad_alloc If there is not enough memory.
   */
  typename Distance::Distance_Type
  find_path(const GT& g,
            typename GT::Node* start,
            typename GT::Node* end,
            Path<GT>& path)
  {
    path.empty();
    if (paint_partial_path(g, start, end))
      return this->get_min_path(end, path);

    return std::numeric_limits<typename Distance::Distance_Type>::max();
  }

  // =========================================================================
  // Backward Compatibility Aliases
  // =========================================================================

  /// @brief Alias for compute_partial_path (backward compatibility).
  typename GT::Node*
  compute_path(const GT& g, typename GT::Node* start,
               typename GT::Node* end, GT& tree)
  {
    return compute_partial_path(g, start, end, tree);
  }

  /// @brief Alias for paint_partial_path (backward compatibility).
  bool paint_path(const GT& g, typename GT::Node* start, typename GT::Node* end)
  {
    return paint_partial_path(g, start, end);
  }

  // =========================================================================
  // Methods WITHOUT Heuristic (Dijkstra-compatible)
  // =========================================================================

  /** Computes the spanning tree of ALL shortest paths from the start node.
   *
   *  This method uses zero heuristic, making it equivalent to Dijkstra's
   *  algorithm. Use this when you need the complete shortest paths tree
   *  from a source to all reachable nodes.
   *
   *  @param[in] g The graph.
   *  @param[in] start The starting node for all shortest paths.
   *  @param[out] tree The spanning tree of all shortest paths starting
   *  from start, mapped via cookies to the graph g.
   *  @return Pointer to the tree node corresponding to the start node.
   *  @note For disconnected graphs, the resulting tree spans only the
   *        component reachable from start.
   *  @throw bad_alloc If there is not enough memory.
   *  @throw domain_error If start is nullptr or g is empty.
   */
  typename GT::Node*
  compute_min_paths_tree(const GT& g, typename GT::Node* start, GT& tree)
  {
    ah_domain_error_if(start == nullptr) << "start node cannot be null";
    ah_domain_error_if(g.get_num_nodes() == 0) << "graph is empty";

    this->template init<Initialize_Tree_Node, Initialize_Tree_Arc>(g, start);
    auto guard =
      this->template uninit_on_exit<Destroy_Tree_Node, Destroy_Tree_Arc>();

    clear_graph(tree);

    NODE_BITS(start).set_bit(Aleph::Spanning_Tree, true);
    AACC(start) = 0;
    auto ret = ATREENODE(start) = insert_copy_of_node(tree, start);
    NODE_COOKIE(ATREENODE(start)) = start;

    for (Itor<GT, SA> it(start, sa); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_current_arc_ne();
        APOT(arc) = AARC_DIST(arc);  // No heuristic: pot = g only
        heap.put_arc(arc, it.get_tgt_node());
      }

    const auto& n = g.get_num_nodes();

    while (tree.get_num_nodes() < n and not heap.is_empty())
      {
        auto garc = heap.get_min_arc();
        if (IS_ARC_VISITED(garc, Aleph::Spanning_Tree))
          continue;

        auto gsrc = g.get_src_node(garc);
        auto gtgt = g.get_tgt_node(garc);

        if (IS_NODE_VISITED(gsrc, Aleph::Spanning_Tree) and
            IS_NODE_VISITED(gtgt, Aleph::Spanning_Tree))
          continue;

        ARC_BITS(garc).set_bit(Aleph::Spanning_Tree, true);

        if (IS_NODE_VISITED(gtgt, Aleph::Spanning_Tree))
          std::swap(gsrc, gtgt);

        NODE_BITS(gtgt).set_bit(Aleph::Spanning_Tree, true);

        auto ttgt = insert_copy_of_node(tree, gtgt);
        ATREENODE(gtgt) = ttgt;
        auto tsrc = ATREENODE(gsrc);

        auto tarc = tree.insert_arc(tsrc, ttgt, garc->get_info());
        ATREEARC(garc) = tarc;

        AACC(gtgt) = this->checked_add(AACC(gsrc), AARC_DIST(garc));
        const auto& acc = AACC(gtgt);

        for (Itor<GT, SA> it(gtgt, sa); it.has_curr(); it.next_ne())
          {
            auto arc = it.get_current_arc_ne();
            if (IS_ARC_VISITED(arc, Aleph::Spanning_Tree))
              continue;

            auto tgt = it.get_tgt_node();
            if (IS_NODE_VISITED(tgt, Aleph::Spanning_Tree))
              continue;

            if (this->add_if_fits(acc, AARC_DIST(arc), APOT(arc)))
              heap.put_arc(arc, tgt);
          }
      }

    if (this->beyond_max)
      this->check_beyond_max(g, start);

    return ret;
  }

  /** Computes the partial spanning tree from start to end (without a heuristic).
   *
   *  Uses Dijkstra's algorithm (zero heuristic) but stops when end is reached.
   *
   *  @param[in] g The graph.
   *  @param[in] start The starting node.
   *  @param[in] end The destination node.
   *  @param[out] tree The partial spanning tree.
   *  @throw bad_alloc If there is not enough memory.
   *  @throw domain_error If start or end is nullptr, or g is empty.
   */
  void compute_partial_min_paths_tree(const GT& g,
                                      typename GT::Node* start,
                                      typename GT::Node* end,
                                      GT& tree)
  {
    ah_domain_error_if(start == nullptr) << "start node cannot be null";
    ah_domain_error_if(end == nullptr) << "end node cannot be null";
    ah_domain_error_if(g.get_num_nodes() == 0) << "graph is empty";

    this->template init<Initialize_Tree_Node, Initialize_Tree_Arc>(g, start);
    auto guard =
      this->template uninit_on_exit<Destroy_Tree_Node, Destroy_Tree_Arc>();
    clear_graph(tree);

    // Handle trivial case: start == end
    if (start == end)
      {
        NODE_BITS(start).set_bit(Aleph::Spanning_Tree, true);
        AACC(start) = 0;
        auto tree_node = insert_copy_of_node(tree, start);
        ATREENODE(start) = tree_node;
        NODE_COOKIE(tree_node) = start;
        return;
      }

    NODE_BITS(start).set_bit(Aleph::Spanning_Tree, true);
    AACC(start) = 0;
    ATREENODE(start) = insert_copy_of_node(tree, start);
    NODE_COOKIE(ATREENODE(start)) = start;

    for (Itor<GT, SA> it(start, sa); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_current_arc_ne();
        APOT(arc) = AARC_DIST(arc);
        heap.put_arc(arc, it.get_tgt_node());
      }

    const auto& n = g.get_num_nodes();

    while (tree.get_num_nodes() < n and not heap.is_empty())
      {
        auto garc = heap.get_min_arc();
        if (IS_ARC_VISITED(garc, Aleph::Spanning_Tree))
          continue;

        auto gsrc = g.get_src_node(garc);
        auto gtgt = g.get_tgt_node(garc);

        if (IS_NODE_VISITED(gsrc, Aleph::Spanning_Tree) and
            IS_NODE_VISITED(gtgt, Aleph::Spanning_Tree))
          continue;

        ARC_BITS(garc).set_bit(Aleph::Spanning_Tree, true);

        if (IS_NODE_VISITED(gtgt, Aleph::Spanning_Tree))
          std::swap(gsrc, gtgt);

        NODE_BITS(gtgt).set_bit(Aleph::Spanning_Tree, true);

        auto ttgt = insert_copy_of_node(tree, gtgt);
        ATREENODE(gtgt) = ttgt;

        auto tarc = tree.insert_arc(ATREENODE(gsrc), ATREENODE(gtgt), garc->get_info());
        ATREEARC(garc) = tarc;

        AACC(gtgt) = this->checked_add(AACC(gsrc), AARC_DIST(garc));

        if (gtgt == end)
          break;
        const auto& acc = AACC(gtgt);

        for (Itor<GT, SA> it(gtgt, sa); it.has_curr(); it.next_ne())
          {
            auto arc = it.get_current_arc_ne();
            if (IS_ARC_VISITED(arc, Aleph::Spanning_Tree))
              continue;

            auto tgt = it.get_tgt_node();
            if (IS_NODE_VISITED(tgt, Aleph::Spanning_Tree))
              continue;

            if (this->add_if_fits(acc, AARC_DIST(arc), APOT(arc)))
              heap.put_arc(arc, tgt);
          }
      }

    if (this->beyond_max and not IS_NODE_VISITED(end, Aleph::Spanning_Tree))
      this->check_beyond_max(g, start, end);
  }

  /** Paints on graph g the partial shortest paths tree (without heuristic).
   *
   *  Uses Dijkstra's algorithm but stops when end is reached.
   *
   *  @param[in] g The graph.
   *  @param[in] start The starting node.
   *  @param[in] end The destination node.
   *  @return true if end was found, false otherwise.
   *  @throw bad_alloc If there is not enough memory.
   *  @throw domain_error If start or end is nullptr, or g is empty.
   */
  bool paint_partial_min_paths_tree(const GT& g,
                                    typename GT::Node* start,
                                    typename GT::Node* end)
  {
    ah_domain_error_if(start == nullptr) << "start node cannot be null";
    ah_domain_error_if(end == nullptr) << "end node cannot be null";
    ah_domain_error_if(g.get_num_nodes() == 0) << "graph is empty";

    this->template init<Initialize_Node, Initialize_Arc>(g, start);
    auto guard = this->template uninit_on_exit<Destroy_Node, Destroy_Arc>();

    // Handle trivial case: start == end
    if (start == end)
      {
        NODE_BITS(start).set_bit(Aleph::Spanning_Tree, true);
        AACC(start) = 0;
        painted = true;
        return true;
      }

    bool ret_val = false;

    NODE_BITS(start).set_bit(Aleph::Spanning_Tree, true);
    AACC(start) = 0;

    for (Itor<GT, SA> it(start, sa); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_current_arc_ne();
        APOT(arc) = AARC_DIST(arc);
        heap.put_arc(arc, it.get_tgt_node());
      }

    const auto& n = g.get_num_nodes();
    size_t tn = 1;

    while (tn < n and not heap.is_empty())
      {
        auto garc = heap.get_min_arc();
        if (IS_ARC_VISITED(garc, Aleph::Spanning_Tree))
          continue;

        auto src = g.get_src_node(garc);
        auto tgt = g.get_tgt_node(garc);

        if (IS_NODE_VISITED(src, Aleph::Spanning_Tree) and
            IS_NODE_VISITED(tgt, Aleph::Spanning_Tree))
          continue;

        ARC_BITS(garc).set_bit(Aleph::Spanning_Tree, true);

        if (IS_NODE_VISITED(tgt, Aleph::Spanning_Tree))
          std::swap(src, tgt);

        NODE_BITS(tgt).set_bit(Aleph::Spanning_Tree, true);
        APARENT(tgt) = src;

        ++tn;

        if (tgt == end)
          {
            ret_val = true;
            break;
          }

        AACC(tgt) = this->checked_add(AACC(src), AARC_DIST(garc));
        const auto& acc = AACC(tgt);

        for (Itor<GT, SA> it(tgt, sa); it.has_curr(); it.next_ne())
          {
            auto a = it.get_current_arc_ne();
            if (IS_ARC_VISITED(a, Aleph::Spanning_Tree))
              continue;

            auto t = it.get_tgt_node();
            if (IS_NODE_VISITED(t, Aleph::Spanning_Tree))
              continue;

            if (this->add_if_fits(acc, AARC_DIST(a), APOT(a)))
              heap.put_arc(a, t);
          }
      }

    if (this->beyond_max and not ret_val)
      this->check_beyond_max(g, start, end);

    painted = true;

    return ret_val;
  }

  /** Paints on graph g the spanning tree of ALL shortest paths
      starting from start (without heuristic).

      Uses Dijkstra's algorithm (zero heuristic).

      @param[in] g The graph.
      @param[in] start The starting node.
      @throw bad_alloc If there is not enough memory.
      @throw domain_error If start is nullptr or g is empty.
  */
  void paint_min_paths_tree(const GT& g, typename GT::Node* start)
  {
    ah_domain_error_if(start == nullptr) << "start node cannot be null";
    ah_domain_error_if(g.get_num_nodes() == 0) << "graph is empty";

    this->template init<Initialize_Node, Initialize_Arc>(g, start);
    auto guard = this->template uninit_on_exit<Destroy_Node, Destroy_Arc>();

    NODE_BITS(start).set_bit(Aleph::Spanning_Tree, true);
    AACC(start) = 0;

    for (Itor<GT, SA> it(start, sa); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_current_arc_ne();
        APOT(arc) = AARC_DIST(arc);
        heap.put_arc(arc, it.get_tgt_node());
      }

    const auto& n = g.get_num_nodes();
    size_t tn = 1;

    while (tn < n and not heap.is_empty())
      {
        auto garc = heap.get_min_arc();
        if (IS_ARC_VISITED(garc, Aleph::Spanning_Tree))
          continue;

        auto src = g.get_src_node(garc);
        auto tgt = g.get_tgt_node(garc);

        if (IS_NODE_VISITED(src, Aleph::Spanning_Tree) and
            IS_NODE_VISITED(tgt, Aleph::Spanning_Tree))
          continue;

        ARC_BITS(garc).set_bit(Aleph::Spanning_Tree, true);

        if (IS_NODE_VISITED(tgt, Aleph::Spanning_Tree))
          std::swap(src, tgt);

        NODE_BITS(tgt).set_bit(Aleph::Spanning_Tree, true);
        APARENT(tgt) = src;

        ++tn;

        AACC(tgt) = this->checked_add(AACC(src), AARC_DIST(garc));
        const auto& acc = AACC(tgt);

        for (Itor<GT, SA> it(tgt, sa); it.has_curr(); it.next_ne())
          {
            auto a = it.get_current_arc_ne();
            if (IS_ARC_VISITED(a, Aleph::Spanning_Tree))
              continue;

            auto t = it.get_tgt_node();
            if (IS_NODE_VISITED(t, Aleph::Spanning_Tree))
              continue;

            if (this->add_if_fits(acc, AARC_DIST(a), APOT(a)))
              heap.put_arc(a, t);
          }
      }

    if (this->beyond_max)
      this->check_beyond_max(g, start);

    painted = true;
  }

  /** Computes shortest path by painting the graph (without heuristic).
   *
   *  Dijkstra-compatible interface.
   *
   *  @param[in] g The graph.
   *  @param[in] start The starting node.
   *  @param[in] end The destination node.
   *  @param[out] min_path The shortest path.
   *  @return The total cost, or max value if no path.
   *  @throw bad_alloc If there is not enough memory.
   */
  typename Distance::Distance_Type
  find_min_path(const GT& g,
                typename GT::Node* start,
                typename GT::Node* end,
                Path<GT>& min_path)
  {
    min_path.empty();
    if (paint_partial_min_paths_tree(g, start, end))
      return this->get_min_path(end, min_path);

    return std::numeric_limits<typename Distance::Distance_Type>::max();
  }

  // =========================================================================
  // Operator Interfaces
  // =========================================================================

  /** Computes the spanning tree of all shortest paths.
   *
   *  Dijkstra-compatible operator interface.
   *
   *  @param[in] g The graph.
   *  @param[in] s The starting node.
   *  @param[out] tree The spanning tree.
   */
  void operator()(const GT& g, typename GT::Node* s, GT& tree)
  {
    compute_min_paths_tree(g, s, tree);
  }

  /** Finds shortest path using A* heuristic.
   *
   *  @param[in] g The graph.
   *  @param[in] s The starting node.
   *  @param[in] e The destination node.
   *  @param[out] path The shortest path.
   *  @return The total cost.
   */
  typename Distance::Distance_Type operator()(const GT& g,
                                              typename GT::Node* s,
                                              typename GT::Node* e,
                                              Path<GT>& path)
  {
    return find_path(g, s, e, path);
  }

#undef ANassert
#undef APARENT
#undef ATREENODE
#undef AACC
#undef AHEAPNODE
#undef AAassert
#undef AARC_DIST
#undef ATREEARC
#undef APOT
};

/// @cond INTERNAL
namespace astar_detail
{
  /// Whether the heuristics take the difference of two coordinates of
  /// type `C` as integers, exactly: those of an integer type but `bool`.
  /// The others are subtracted as they were, in their type
  template <class C>
  inline constexpr bool Integer_Coordinate = std::is_integral_v<C> and not std::is_same_v<C, bool>;

  /** |a - b|, exact, for two integer coordinates of type `C`.

      In `C`, the difference of two coordinates of `long long` near its
      bounds does not fit, and that of two of an unsigned type wraps
      around; in `double`, two near 2^60, where one double is 256 from
      the next, lost a difference of 1. They come by value, so that a
      `volatile` one can be read.

      The difference of two integers wider than `unsigned long long`, as
      those of `__int128`, an integer type with the extensions of GNU, may
      be beyond it: then it is its largest number. Bounded so, along each
      axis, the distances are still those of a metric, not above the true
      ones, so that the heuristics are consistent; cut down to 64 bits, two
      coordinates 2^64 apart were in the same place.

      @tparam C the type of the coordinates
      @tparam U the unsigned type of its width
      @param[in] a a coordinate
      @param[in] b another one
      @return the distance between them, or the largest `unsigned long long`
              if it is beyond it
  */
  template <class C, class U = std::make_unsigned_t<C>>
  constexpr unsigned long long coordinate_gap(const C a, const C b) noexcept
  {
    const U gap = a >= b ? static_cast<U>(static_cast<U>(a) - static_cast<U>(b))
                         : static_cast<U>(static_cast<U>(b) - static_cast<U>(a));
    if constexpr (sizeof(U) > sizeof(unsigned long long))
      return gap > static_cast<U>(~0ULL) ? ~0ULL : static_cast<unsigned long long>(gap);
    else
      return gap;
  }

  /// The largest number whose square fits in `unsigned long long`
  inline constexpr unsigned long long Largest_Root = 0xFFFFFFFFULL;

  /** dx^2 + dy^2 in `n`, if it fits in `unsigned long long`.

      @param[in] dx a difference of two coordinates
      @param[in] dy the other one
      @param[out] n the sum of their squares, if it fits
      @return whether it fits
  */
  inline bool squares_fit(const unsigned long long dx, const unsigned long long dy,
                          unsigned long long & n) noexcept
  {
    if (dx > Largest_Root or dy > Largest_Root or dx * dx > ~0ULL - dy * dy)
      return false;
    n = dx * dx + dy * dy;
    return true;
  }

  /** The distance of two differences of coordinates, as a `double`.

      From the exact sum of their squares, if it fits in `unsigned long
      long`, as the heuristic gave it from the sum in the type of the
      coordinates, and else from their squares in `double`.

      @param[in] dx a difference of two coordinates
      @param[in] dy the other one
      @return the square root of dx^2 + dy^2
  */
  inline double floating_distance(const unsigned long long dx, const unsigned long long dy) noexcept
  {
    unsigned long long n = 0;
    if (squares_fit(dx, dy, n))
      return std::sqrt(static_cast<double>(n));
    const double x = static_cast<double>(dx), y = static_cast<double>(dy);
    return std::sqrt(x * x + y * y);
  }

  /// A number of 128 bits, as two halves of 64, for the squares of two
  /// differences of coordinates, which do not fit in `unsigned long long`
  struct Wide
  {
    unsigned long long high = 0; ///< The 64 bits of more weight
    unsigned long long low = 0;  ///< The 64 bits of less weight
  };

  /** x + y, if it fits in 128 bits.

      @param[in] x a number
      @param[in] y another one
      @return their sum
  */
  constexpr Wide wide_sum(const Wide x, const Wide y) noexcept
  {
    const unsigned long long low = x.low + y.low;
    return Wide{x.high + y.high + (low < x.low ? 1 : 0), low};
  }

  /** x - y, if y is not above x.

      @param[in] x a number
      @param[in] y another one, not above x
      @return their difference
  */
  constexpr Wide wide_difference(const Wide x, const Wide y) noexcept
  {
    return Wide{x.high - y.high - (x.low < y.low ? 1 : 0), x.low - y.low};
  }

  /** Whether x is not above y.

      @param[in] x a number
      @param[in] y another one
      @return x <= y
  */
  constexpr bool wide_not_above(const Wide x, const Wide y) noexcept
  {
    return x.high < y.high or (x.high == y.high and x.low <= y.low);
  }

  /** a^2, exact: from the halves of 32 bits of a, a^2 is
      a1^2 2^64 + 2 a1 a0 2^32 + a0^2, and a1 a0 fits in 64 bits.

      @param[in] a a number
      @return its square
  */
  constexpr Wide wide_square(const unsigned long long a) noexcept
  {
    const unsigned long long a1 = a >> 32, a0 = a & 0xFFFFFFFFULL;
    const unsigned long long cross = a1 * a0;
    return wide_sum(Wide{a1 * a1, a0 * a0}, Wide{cross >> 31, cross << 33});
  }

  /** The floor of the square root of the sum of two squares, exact: a
      search between two numbers whose squares are on either side of the
      sum, from a guess whose bounds it checks, which saves steps.

      @param[in] x2 the square of a side, or its floor and one more, without
                 passing 2^128 - 1
      @param[in] y2 that of the other one, not above (2^64 - 1)^2
      @param[in] lo a number whose square is not above x2 + y2
      @param[in] d about the square root of x2 + y2
      @return the largest number whose square is not above x2 + y2, or the
              largest `unsigned long long` if it is beyond it
  */
  inline unsigned long long root_of_sum(const Wide x2, const Wide y2, unsigned long long lo,
                                        const double d) noexcept
  {
    constexpr unsigned long long top = ~0ULL;
    if (wide_not_above(wide_difference(wide_square(top), y2), x2))
      return top; // the floor is top or beyond it
    const Wide sum = wide_sum(x2, y2); // below top^2

    // lo^2 <= sum < hi^2
    unsigned long long hi = top;
    const unsigned long long guess = d >= 0x1p64 ? top : static_cast<unsigned long long>(d);
    const unsigned long long margin = (guess >> 48) + 2;
    if (guess >= margin and guess - margin > lo
        and wide_not_above(wide_square(guess - margin), sum))
      lo = guess - margin;
    if (guess < top - margin and not wide_not_above(wide_square(guess + margin), sum))
      hi = guess + margin;
    while (hi - lo > 1)
      {
        const unsigned long long mid = lo + (hi - lo) / 2;
        if (wide_not_above(wide_square(mid), sum))
          lo = mid;
        else
          hi = mid;
      }
    return lo;
  }

  /** The floor of the distance of two differences of coordinates, exact.

      With weights of the arcs in integers, each at least the distance in
      a straight line between its ends, the floor is consistent, as A*
      needs, for it does not take a node twice: floor(d(u, t)) is not
      above floor(w(u, v) + d(v, t)), which is w(u, v) + floor(d(v, t)).
      A number below the floor by a part of the distance is not: along
      an axis, where it would be exact, a node 2^60 away is above another
      one, a step aside, by far more than the step.

      If the sum of the squares fits in `unsigned long long`, it is the
      square root of a `double` of it, brought to the largest number whose
      square is not above it; else that of root_of_sum(), in 128 bits.

      @param[in] dx a difference of two coordinates
      @param[in] dy the other one
      @return the floor of the square root of dx^2 + dy^2, or the largest
              `unsigned long long` if the floor is beyond it
  */
  inline unsigned long long integer_distance(const unsigned long long dx,
                                             const unsigned long long dy) noexcept
  {
    if (dx == 0 or dy == 0)
      return dx + dy;
    unsigned long long n = 0;
    if (squares_fit(dx, dy, n))
      {
        unsigned long long r = static_cast<unsigned long long>(std::sqrt(static_cast<double>(n)));
        if (r > Largest_Root)
          r = Largest_Root;
        while (r * r > n)
          --r;
        while (r < Largest_Root and (r + 1) * (r + 1) <= n)
          ++r;
        return r;
      }

    return root_of_sum(wide_square(dx), wide_square(dy), dx > dy ? dx : dy, floating_distance(dx, dy));
  }

  /** r in the integer type `D`, or its largest number if r is beyond it.

      @param[in] r a distance
      @return r as a `D`, if it fits
  */
  template <class D>
  constexpr D clamped(const unsigned long long r) noexcept
  {
    if (r > static_cast<unsigned long long>(std::numeric_limits<D>::max()))
      return std::numeric_limits<D>::max();
    return static_cast<D>(r);
  }

  /// A coordinate that a floating type takes: any number of the language
  template <typename T>
  concept Numeric_Coordinate = Integer_Coordinate<T> or std::is_arithmetic_v<T>;

  /// The type in which two differences of coordinates, of the types `X` and
  /// `Y`, go together: `double`, or `long double` if one of them is
  template <typename X, typename Y>
  using Floating_Gap = std::common_type_t<X, Y, double>;

  /// Whether a distance of type `D` is taken in Floating_Gap: a type of the
  /// user may not have a conversion from it, but from that of the coordinates
  template <typename X, typename Y, typename D>
  concept Floating_Coordinates = Numeric_Coordinate<X> and Numeric_Coordinate<Y>
                                 and std::is_constructible_v<D, Floating_Gap<X, Y>>;

  /** The difference of two coordinates in absolute value, in the floating
      type `F`.

      @param[in] a a coordinate
      @param[in] b the other one
      @return |a - b|, exact before its rounding if `T` is an integer type
              of 64 bits or fewer
  */
  template <typename F, Numeric_Coordinate T>
  constexpr F floating_gap(const T a, const T b) noexcept
  {
    if constexpr (Integer_Coordinate<T> and sizeof(T) <= sizeof(long long)) // the gap fits
      return static_cast<F>(coordinate_gap<T>(a, b));
    else
      {
        const F d = static_cast<F>(a) - static_cast<F>(b);
        return d < 0 ? -d : d;
      }
  }

  /** The length of a vector, also if the squares of its sides are beyond
      the floating type, or below its least normal number.

      @param[in] dx a side
      @param[in] dy the other side
      @return the square root of dx^2 + dy^2
  */
  template <std::floating_point F>
  F length(const F dx, const F dy) noexcept
  {
    constexpr F least = std::numeric_limits<F>::min() / std::numeric_limits<F>::epsilon();
    const F sum = dx * dx + dy * dy;
    if (sum >= least and sum <= std::numeric_limits<F>::max())
      return std::sqrt(sum);
    return std::hypot(dx, dy); // slower
  }

  /** x 2^n, without what is beyond 128 bits.

      @param[in] x a number
      @param[in] n how many bits it goes up, or down if it is negative
      @return the floor of x 2^n, modulo 2^128
  */
  constexpr Wide wide_shift(const Wide x, const int n) noexcept
  {
    if (n <= -128 or n >= 128)
      return Wide{};
    if (n <= -64)
      return Wide{0, x.high >> (-n - 64)};
    if (n < 0)
      return Wide{x.high >> -n, x.high << (64 + n) | x.low >> -n};
    if (n == 0)
      return x;
    if (n < 64)
      return Wide{x.high << n | x.low >> (64 - n), x.low << n};
    return Wide{x.low << (n - 64), 0};
  }

  /// The square of a floating number
  struct Split_Square
  {
    Wide whole;    ///< Its floor
    Wide fraction; ///< The rest, in units of 2^-128, without what is below one
  };

  /** a^2, exact but for what is below 2^-128.

      @param[in] a a number of at most 64 bits, as those of `double` and of
                   the `long double` of x86 are, not negative and below 2^64.
                   One of more bits is cut down to 64
      @return its square. Only that of an `a` below 1/2 has something below
              2^-128
  */
  template <std::floating_point F>
  Split_Square split_square(const F a) noexcept
  {
    int e = 0;
    const F m = std::frexp(a, &e); // a = m 2^e, with m = 0 or 1/2 <= m < 1
    const Wide m2 = wide_square(static_cast<unsigned long long>(std::ldexp(m, 64)));
    return Split_Square{wide_shift(m2, 2 * e - 128), wide_shift(m2, 2 * e)}; // a^2 = m2 2^(2e - 128)
  }

  /** The floor of the length of a vector of floating sides, which length()
      may miss: it rounds to a whole number a length that is just below it.
      A* needs it exact with integer weights, as integer_distance() says.

      The floor of the root of dx^2 + dy^2 is that of the root of its floor,
      for which the fractions of the two squares only tell whether they add
      up to 1. What split_square() leaves out does not change that: if it
      leaves something out of one square, that is below 1/4, and the
      fraction of the other, if it is 3/4 or more, is whole in those units.

      @param[in] dx a side
      @param[in] dy the other side
      @return the largest whole number whose square is not above dx^2 + dy^2,
              or the largest `unsigned long long` if it is beyond it
  */
  template <std::floating_point F>
  unsigned long long whole_length(const F dx, const F dy) noexcept
  {
    constexpr F top = 0x1p64;
    if (not (dx < top and dy < top))
      return ~0ULL;
    if (dx == std::floor(dx) and dy == std::floor(dy))
      return integer_distance(static_cast<unsigned long long>(dx),
                              static_cast<unsigned long long>(dy));

    // The rounded length, if it is far enough from a whole number
    const F d = length(dx, dy), off = 4 * std::numeric_limits<F>::epsilon() * d;
    if (std::floor(d - off) == std::floor(d + off))
      return static_cast<unsigned long long>(d);

    const Split_Square x = split_square(dx), y = split_square(dy);
    const bool carry = not wide_not_above(x.fraction, wide_sum(x.fraction, y.fraction));
    return root_of_sum(wide_sum(x.whole, Wide{0, carry ? 1ULL : 0ULL}), y.whole,
                       static_cast<unsigned long long>(std::max(dx, dy)), static_cast<double>(d));
  }

  /** The floor of a sum of floating numbers, which the rounded sum may miss.

      @param[in] a a number, not negative
      @param[in] b another one
      @return the largest whole number that is not above a + b, or the
              largest `unsigned long long` if the sum rounds to 2^64 or more
  */
  template <std::floating_point F>
  unsigned long long whole_sum(const F a, const F b) noexcept
  {
    const F sum = a + b;
    if (not (sum < F(0x1p64)))
      return ~0ULL;
    const F whole = std::floor(sum);
    const auto floor_of_sum = static_cast<unsigned long long>(whole);
    if (whole < sum)
      return floor_of_sum;
    const F from_b = sum - a;
    const F lost = (a - (sum - from_b)) + (b - from_b); // a + b = sum + lost
    return floor_of_sum + static_cast<unsigned long long>(static_cast<long long>(std::floor(lost)));
  }
} // namespace astar_detail
/// @endcond

/** @brief Euclidean distance heuristic for A* in 2D grids.
 *
 *  Example heuristic for graphs where nodes have (x, y) coordinates.
 *  Assumes `node->get_info()` returns a struct with `x` and `y` fields.
 *
 *  @note If both coordinates are of integer types, but `bool`, the
 *        difference of two of them is taken exactly, up to the largest
 *        `unsigned long long`, which stands for one beyond it, as two
 *        `__int128` may have. Then, with an integer `Distance_Type`, the
 *        heuristic is the floor of the distance, exact, or the largest
 *        number of the type if the distance is beyond it: with weights
 *        of the arcs at least the distance in a straight line between
 *        their ends, it is consistent, as A* needs to find the shortest
 *        path. With any other `Distance_Type`, it is the distance in
 *        `double`. Before 7.11.2 the differences were squared in the type
 *        of the coordinates: with `int` ones in metres 47 km apart, the
 *        square overflowed, and A* gave a longer path than Dijkstra; and
 *        the square root, in `double`, was one above the floor for some
 *        distances, as that of (200000000, 20000), which gave 200000001.
 *
 *  @note If some coordinate is of a floating type, the distance is taken
 *        in `double`, or in `long double` if one of them is, also if the
 *        squares do not fit there. Before 7.12.1 the coordinates were
 *        subtracted and squared in their type: with `float` ones 1e20
 *        apart the distance was infinite, and A* gave a longer path than
 *        Dijkstra. Coordinates of types that are not numbers of the
 *        language are subtracted and squared in their type, and so are
 *        floating ones if `Distance_Type` cannot be made of a `double`, or
 *        of that `long double`. In every case, with an integer
 *        `Distance_Type`, the distance between two nodes has to fit in it;
 *        of numbers of the language, it is the floor of that of the
 *        differences, which a `double` may round.
 *
 *  @tparam GT Graph type.
 *  @tparam Distance Distance accessor functor.
 *
 *  @ingroup Graphs
 */
template <AlephGraph GT, ArcDistance<GT> Distance = Dft_Dist<GT>>
struct Euclidean_Heuristic
{
  /// The type of the distances
  using Distance_Type = typename Distance::Distance_Type;

  /** The distance in a straight line between two nodes.

      @param[in] from a node, whose information has the coordinates `x` and `y`
      @param[in] to the other node
      @return the distance from `from` to `to` in the plane, as the
              class note says, converted to `Distance_Type`
  */
  Distance_Type operator()(typename GT::Node* from, typename GT::Node* to) const
  {
    auto& f = from->get_info();
    auto& t = to->get_info();
    using X = std::remove_cvref_t<decltype(f.x)>;
    using Y = std::remove_cvref_t<decltype(f.y)>;
    if constexpr (astar_detail::Integer_Coordinate<X> and astar_detail::Integer_Coordinate<Y>)
      {
        const unsigned long long dx = astar_detail::coordinate_gap<X>(f.x, t.x);
        const unsigned long long dy = astar_detail::coordinate_gap<Y>(f.y, t.y);
        if constexpr (std::is_integral_v<Distance_Type>)
          return astar_detail::clamped<Distance_Type>(astar_detail::integer_distance(dx, dy));
        else
          return static_cast<Distance_Type>(astar_detail::floating_distance(dx, dy));
      }
    else if constexpr (astar_detail::Floating_Coordinates<X, Y, Distance_Type>)
      {
        using F = astar_detail::Floating_Gap<X, Y>;
        const F dx = astar_detail::floating_gap<F, X>(f.x, t.x);
        const F dy = astar_detail::floating_gap<F, Y>(f.y, t.y);
        if constexpr (std::is_integral_v<Distance_Type>)
          return astar_detail::clamped<Distance_Type>(astar_detail::whole_length(dx, dy));
        else
          return static_cast<Distance_Type>(astar_detail::length(dx, dy));
      }
    else
      {
        auto dx = f.x - t.x;
        auto dy = f.y - t.y;
        return static_cast<Distance_Type>(std::sqrt(dx * dx + dy * dy));
      }
  }
};

/** @brief Manhattan distance heuristic for A* in grid graphs.
 *
 *  Example heuristic for graphs where nodes have (x, y) coordinates
 *  and movement is restricted to horizontal/vertical directions.
 *
 *  @note If both coordinates are of integer types, but `bool`, the
 *        difference of two of them is taken exactly, up to the largest
 *        `unsigned long long`, which stands for one beyond it, as two
 *        `__int128` may have, and the two add up in `unsigned long long`.
 *        An integer `Distance_Type` takes the sum, or its largest number
 *        for a distance beyond it; a floating one takes the sum with one
 *        rounding, or, for a sum beyond `unsigned long long`, the sum of
 *        the two differences rounded apart.
 *        Any other `Distance_Type` takes the sum as the type in which the
 *        differences of the coordinates add up. Before 7.11.2 they were
 *        subtracted and added up in their type: those of `int`
 *        coordinates 2^31 apart overflowed, and those of an unsigned type
 *        of the width of `int` or more did not compile, as `std::abs()`
 *        of their difference is ambiguous.
 *
 *  @note If some coordinate is of a floating type, the differences are
 *        taken and added up in `double`, or in `long double` if one of
 *        them is; before 7.12.1, in the type of the coordinates, which
 *        `float` ones could overflow. Coordinates of types that are not
 *        numbers of the language are subtracted in their type, and so are
 *        floating ones if `Distance_Type` cannot be made of a `double`, or
 *        of that `long double`. In every case, with an integer
 *        `Distance_Type`, the distance between two nodes has to fit in it;
 *        of numbers of the language, it is the floor of that of the
 *        differences, which a `double` may round.
 *
 *  @tparam GT Graph type.
 *  @tparam Distance Distance accessor functor.
 *
 *  @ingroup Graphs
 */
template <AlephGraph GT, ArcDistance<GT> Distance = Dft_Dist<GT>>
struct Manhattan_Heuristic
{
  /// The type of the distances
  using Distance_Type = typename Distance::Distance_Type;

  /** The distance between two nodes along the axes.

      @param[in] from a node, whose information has the coordinates `x` and `y`
      @param[in] to the other node
      @return the sum of the differences of the coordinates of `from` and
              `to`, in absolute value, as the class note says
  */
  Distance_Type operator()(typename GT::Node* from, typename GT::Node* to) const
  {
    auto& f = from->get_info();
    auto& t = to->get_info();
    using X = std::remove_cvref_t<decltype(f.x)>;
    using Y = std::remove_cvref_t<decltype(f.y)>;
    if constexpr (astar_detail::Integer_Coordinate<X> and astar_detail::Integer_Coordinate<Y>)
      {
        const unsigned long long dx = astar_detail::coordinate_gap<X>(f.x, t.x);
        const unsigned long long dy = astar_detail::coordinate_gap<Y>(f.y, t.y);
        [[maybe_unused]] const bool fits = dy <= ~0ULL - dx;  // the sum, in unsigned long long
        if constexpr (std::is_integral_v<Distance_Type>)
          return fits ? astar_detail::clamped<Distance_Type>(dx + dy)
                      : std::numeric_limits<Distance_Type>::max();
        else if constexpr (std::is_floating_point_v<Distance_Type>)
          return fits ? static_cast<Distance_Type>(dx + dy)
                      : static_cast<Distance_Type>(dx) + static_cast<Distance_Type>(dy);
        else
          {
            using Sum = decltype((f.x - t.x) + (f.y - t.y));
            return static_cast<Distance_Type>(static_cast<Sum>(dx + dy));
          }
      }
    else if constexpr (astar_detail::Floating_Coordinates<X, Y, Distance_Type>)
      {
        using F = astar_detail::Floating_Gap<X, Y>;
        const F dx = astar_detail::floating_gap<F, X>(f.x, t.x);
        const F dy = astar_detail::floating_gap<F, Y>(f.y, t.y);
        if constexpr (std::is_integral_v<Distance_Type>)
          return astar_detail::clamped<Distance_Type>(astar_detail::whole_sum(dx, dy));
        else
          return static_cast<Distance_Type>(dx + dy);
      }
    else
      return static_cast<Distance_Type>(std::abs(f.x - t.x) + std::abs(f.y - t.y));
  }
};

} // end namespace Aleph

#endif // ASTAR_H
