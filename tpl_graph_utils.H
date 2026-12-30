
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


/** @file tpl_graph_utils.H
 *  @brief Utility algorithms and operations for graphs.
 *
 *  This file provides a comprehensive collection of graph algorithms including
 *  traversals (BFS, DFS), path finding, connectivity tests, spanning trees,
 *  graph copying, and various utility functions for working with graphs.
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_GRAPH_UTILS_H
# define TPL_GRAPH_UTILS_H

# include <ah-graph-concepts.H>


# include <cassert>
# include <cstddef>
# include <cstdint>
# include <limits>
# include <memory>
# include <tuple>
# include <type_traits>
# include <utility>
# include <vector>
# include <tpl_agraph.H>
# include <tpl_dynListQueue.H>
# include <tpl_dynMapTree.H>
# include <tpl_dfs_stack.H>
# include <ah-errors.H>

using namespace Aleph;

namespace Aleph {

  /** @brief Internal DFS used by depth_first_traversal().
   *
   * @tparam GT Graph type.
   * @param[in] g Graph being traversed.
   * @param[in] node Current node.
   * @param[in] arc Arc used to discover `node` (nullptr for the root call).
   * @param[in] visit Optional callback invoked when a node is discovered.
   * @param[in,out] count Number of discovered nodes so far.
   * @return `true` if the traversal must stop early; `false` otherwise.
   *
   * @note Uses the `Depth_First` control bit on both nodes and arcs.
   * @note A path can have as many nodes as the graph, too many for
   * recursion, so that the search keeps its own stack; the order of the
   * visits is that of a recursion.
   */
  template <AlephGraph GT> inline static bool
  __depth_first_traversal(const GT & g, typename GT::Node * node,
                          typename GT::Arc *  arc,
                          bool (*visit)(const GT & g, typename GT::Node *,
                                        typename GT::Arc *),
                          size_t & count);

  /** @brief Depth-first traversal starting from a given node.
   *
   * Traverses in depth-first order, without recursion, the connected
   * component reachable from `start_node`.
   *
   * The callback must have the following signature:
   * `bool visit(const GT& g, typename GT::Node* curr, typename GT::Arc* from)`.
   *
   * `from` is the arc that discovered `curr` (nullptr for the start node).
   * If `visit` returns `true`, the traversal stops early. If `visit` is
   * `nullptr`, no callback is executed.
   *
   * @tparam GT Graph type.
   * @param[in] g Graph to traverse.
   * @param[in] start_node Starting node (must be non-null and belong to `g`).
   * @param[in] visit Optional visit callback (may be nullptr).
   * @return Number of visited nodes, that whose visit stopped the
   *         traversal included.
   *
   * @note Resets the `Depth_First` control bit on all nodes and arcs.
   * @note Uses the `Depth_First` control bit on both nodes and arcs.
   *
   * @ingroup Graphs
   * @see Depth_First_Traversal, breadth_first_traversal, test_connectivity
   */
  template <AlephGraph GT> inline size_t 
  depth_first_traversal(const GT & g, typename GT::Node * start_node,
                        bool (*visit)(const GT & g, typename GT::Node *, 
                                      typename GT::Arc *))
  {
    g.reset_bit_nodes(Depth_First);
    g.reset_bit_arcs(Depth_First);
    size_t counter = 0;

    __depth_first_traversal(g, start_node, nullptr, visit, counter);

    return counter;
  }

  /// @brief See `depth_first_traversal(const GT&, typename GT::Node*, bool (*)(...))`.
  template <AlephGraph GT> inline 
  size_t depth_first_traversal(const GT & g, 
                               bool (*visit)(const GT &, typename GT::Node *, 
                                             typename GT::Arc *))
  {
    return depth_first_traversal(g, g.get_first_node(), visit);
  }

  /** @brief Default visit operation for traversals (never stops).
   *
   * @ingroup Graphs
   */
  template <class GT>
  struct Default_Visit_Op
  {
    /// Always continues the traversal (never stops early).
    bool operator () (const GT &, typename GT::Node *, typename GT::Arc *)
    {
      return false;
    }
  };

  /** @brief Stateful depth-first traversal functor.
   *
   * Traverses a graph in depth-first order, invoking an operation for each
   * discovered node.
   *
   * Template parameters:
   * - `GT`: graph type
   * - `Operation`: visit functor
   * - `SA`: arc filter used by the internal iterator
   *
   * `Operation` must provide:
   * `bool operator()(const GT& g, typename GT::Node* node, typename GT::Arc* from)`.
   *
   * If the operation returns `true`, traversal stops early.
   *
   * @note Uses the `Depth_First` control bit on both nodes and arcs.
   *
   * @ingroup Graphs
   * @see depth_first_traversal, Breadth_First_Traversal
   */
  template <AlephGraph GT, 
            class Operation = Default_Visit_Op<GT>, 
            ArcFilter<GT> SA        = Dft_Show_Arc<GT>> 
  class Depth_First_Traversal
  {
    Operation * op_ptr = nullptr;
    SA          sa;
    size_t      count = 0;
    const GT *  g_ptr = nullptr;

  private:

    using Frame = Dfs_Arc_Frame<Node_Arc_Iterator<GT, SA>>;

    // Marks node, reached through arc, counts it and visits it; tells
    // whether the traversal must stop
    bool enter(typename GT::Node * node, typename GT::Arc * arc)
    {
      NODE_BITS(node).set_bit(Depth_First, true);
      count++;

      if ((*op_ptr)(*g_ptr, node, arc)) 
        return true;

      return count == g_ptr->get_num_nodes();
    }

    // A path can have as many nodes as the graph, too many for recursion,
    // so that the search keeps its own stack; the order of the visits is
    // that of a recursion.
    bool __dft(typename GT::Node * node, typename GT::Arc * arc = nullptr)
    {
      if (IS_NODE_VISITED(node, Depth_First))
        return false;

      if (enter(node, arc))
        return true;

      // The node being visited keeps its iterator in here until it visits
      // a node; then it waits in frames, where it goes on when it comes
      // back. here is optional, so that the frame of each node is built in
      // its place: a frame keeps the filter, which may not be assignable
      Dfs_Stack<Frame> frames;
      std::optional<Frame> here(std::in_place, node, sa);
      while (true)
        {
          if (auto tgt = here->template next_target<Depth_First>())
            { // the iterator stays on the arc to tgt, as in a recursion
              if (enter(tgt, here->it.get_current_arc_ne()))
                return true;

              frames.push(std::move(*here));
              here.emplace(tgt, sa);
              continue;
            }

          while (true) // back to the nodes that wait
            {
              if (frames.is_empty())
                return false;

              Frame & f = frames.top();
              f.next_arc(); // past the arc to the node that was visited
              if (auto tgt = f.template next_target<Depth_First>())
                {
                  if (enter(tgt, f.it.get_current_arc_ne()))
                    return true;

                  here.emplace(tgt, sa);
                  break;
                }
              frames.pop();
            }
        }
    }

    size_t dft(const GT & g, typename GT::Node * start_node, Operation & __op)
    {
      op_ptr = &__op;
      g_ptr  = &g;
    
      g_ptr->reset_bit_nodes(Depth_First);
      g_ptr->reset_bit_arcs(Depth_First);

      count = 0;

      __dft(start_node);

      return count;
    }

  public:

    /// Construct a traversal functor using the arc filter `__sa`.
    Depth_First_Traversal(SA __sa = SA()) : sa(__sa) { /* empty */ }

    /** @brief Traverse starting from the first node of the graph.
     *
     * Traverses the connected component reachable from `g.get_first_node()`
     * in depth-first order.
     *
     * Side effects:
     * - Resets the `Depth_First` control bit on all nodes and arcs.
     * - Uses the `Depth_First` control bit on both nodes and arcs.
     *
     * @param[in] g Graph to traverse.
     * @param[in] op Visit operation.
     * @return Number of visited nodes, that whose visit stopped the
     *         traversal included.
     * @throw bad_alloc If there is not enough memory.
     */
    size_t operator () (const GT & g, Operation op = Operation()) 
    {
      return dft(g, g.get_first_node(), op);
    }
 
    /** @brief Traverse starting from a given node.
     *
     * Traverses the connected component reachable from `sn` in depth-first
     * order.
     *
     * Side effects:
     * - Resets the `Depth_First` control bit on all nodes and arcs.
     * - Uses the `Depth_First` control bit on both nodes and arcs.
     *
     * @param[in] g Graph to traverse.
     * @param[in] sn Starting node (must be non-null and belong to `g`).
     * @param[in] op Visit operation.
     * @return Number of visited nodes, that whose visit stopped the
     *         traversal included.
     * @throw bad_alloc If there is not enough memory.
     */
    size_t operator () (const GT & g, typename GT::Node * sn,
                        Operation op = Operation())
    {
      return dft(g, sn, op);
    }
  };


  template <AlephGraph GT> inline static bool
  __depth_first_traversal(const GT & g, typename GT::Node * node, 
                          typename GT::Arc *  arc,
                          bool (*visit)(const GT & g, typename GT::Node *, 
                                        typename GT::Arc *),
                          size_t & count)
  {
    if (IS_NODE_VISITED(node, Depth_First)) 
      return false; 

    // Marks p, reached through a, counts it and visits it; tells whether
    // the traversal must stop
    struct Visit
    {
      [[gnu::always_inline]] static bool
      enter(const GT & gr, typename GT::Node * p, typename GT::Arc * a,
            bool (*v)(const GT &, typename GT::Node *, typename GT::Arc *),
            size_t & c)
      {
        NODE_BITS(p).set_bit(Depth_First, true); // mark node visited
        c++;

        if (v != nullptr) // invoke callback if provided
          if ((*v)(gr, p, a))
            return true;

        return c == gr.get_num_nodes(); // all nodes discovered?
      }
    };

    if (Visit::enter(g, node, arc, visit, count))
      return true;

    // The node being visited keeps its iterator in here until it visits a
    // node; then it waits in frames, where it goes on when it comes back
    using Frame = Dfs_Arc_Frame<typename GT::Node_Arc_Iterator>;
    Dfs_Stack<Frame> frames;
    Frame here(g.get_arc_it(node));
    while (true)
      {
        if (auto tgt = here.template next_target<Depth_First>())
          { // the iterator stays on the arc to tgt, as in a recursion
            if (Visit::enter(g, tgt, here.it.get_current_arc_ne(), visit, count))
              return true;

            frames.push(std::move(here));
            here = Frame(g.get_arc_it(tgt));
            continue;
          }

        while (true) // back to the nodes that wait
          {
            if (frames.is_empty())
              return false; // keep exploring

            Frame & f = frames.top();
            f.next_arc(); // past the arc to the node that was visited
            if (auto tgt = f.template next_target<Depth_First>())
              {
                if (Visit::enter(g, tgt, f.it.get_current_arc_ne(), visit, count))
                  return true;

                here = Frame(g.get_arc_it(tgt));
                break;
              }
            frames.pop();
          }
      }
  } 


  /** @brief Breadth-first traversal starting from a given node.
   *
   * Traverses the connected component reachable from `start` in
   * breadth-first order.
   *
   * The callback must have the following signature:
   * `bool visit(const GT& g, typename GT::Node* curr, typename GT::Arc* from)`.
   *
   * `from` is the arc that discovered `curr` (nullptr for the start node).
   * If `visit` returns `true`, the traversal stops early. If `visit` is
   * `nullptr`, no callback is executed.
   *
   * @tparam GT Graph type.
   * @param[in] g Graph to traverse.
   * @param[in] start Starting node (must be non-null and belong to `g`).
   * @param[in] visit Optional visit callback (may be nullptr).
   * @return Number of visited nodes, that whose visit stopped the
   *         traversal included.
   *
   * @note Resets the `Breadth_First` control bit on all nodes and arcs.
   * @note Uses the `Breadth_First` control bit on both nodes and arcs.
   *
   * @ingroup Graphs
   * @see breadth_first_traversal(const GT&, bool (*)(...)),
   *      depth_first_traversal, Breadth_First_Traversal
   */
  template <AlephGraph GT> inline size_t
  breadth_first_traversal(const GT & g, typename GT::Node * start,
                          bool (*visit)(const GT &, typename GT::Node *,
                                        typename GT::Arc *) )
  {
    g.reset_bit_nodes(Breadth_First);
    g.reset_bit_arcs(Breadth_First);
    DynListQueue<typename GT::Arc*> q;

    for (auto it = g.get_arc_it(start); it.has_curr(); it.next_ne())
      q.put(it.get_current_arc_ne());

    NODE_BITS(start).set_bit(Breadth_First, true);
    size_t node_counter = 1;

    if (visit != nullptr)
      if ((*visit)(g, start, nullptr))
        return 1;

    while (not q.is_empty() and node_counter < g.get_num_nodes())
      {
        auto arc = q.get();
        ARC_BITS(arc).set_bit(Breadth_First, true);

        auto src = g.get_src_node(arc);
        auto tgt = g.get_tgt_node(arc);
        if (IS_NODE_VISITED(src, Breadth_First) and
            IS_NODE_VISITED(tgt, Breadth_First))
          continue;

        // counted before its visit, as the start and as in the depth-first
        // traversal, so that a visit that stops counts its node
        auto visit_node = IS_NODE_VISITED(src, Breadth_First) ? tgt : src;
        NODE_BITS(visit_node).set_bit(Breadth_First, true);
        node_counter++;

        if (visit != nullptr)
          if ((*visit)(g, visit_node, arc))
            break;

        for (auto it = g.get_arc_it(visit_node); it.has_curr(); it.next_ne())
          {
            auto curr_arc = it.get_current_arc_ne();
            if (IS_ARC_VISITED(curr_arc, Breadth_First)) 
              continue; 

            if (IS_NODE_VISITED(g.get_src_node(curr_arc), Breadth_First) and 
                IS_NODE_VISITED(g.get_tgt_node(curr_arc), Breadth_First))
              continue; // both endpoints already visited
	  
            q.put(curr_arc);
          }
      }

    return node_counter;
  }

  /// @brief See `breadth_first_traversal(const GT&, typename GT::Node*, bool (*)(...))`.
  template <AlephGraph GT> inline size_t
  breadth_first_traversal(GT & g, 
                          bool (*visit)(const GT &, typename GT::Node *, 
                                        typename GT::Arc *))
  {
    return breadth_first_traversal(g, g.get_first_node(), visit);
  }

      
  /** @brief Stateful breadth-first traversal functor.
   *
   * Traverses a graph in breadth-first order, invoking an operation for each
   * discovered node.
   *
   * Template parameters:
   * - `GT`: graph type
   * - `Operation`: visit functor
   * - `SA`: arc filter used by the internal iterator
   *
   * `Operation` must provide:
   * `bool operator()(const GT& g, typename GT::Node* node, typename GT::Arc* from)`.
   *
   * If the operation returns `true`, traversal stops early.
   *
   * @note Resets the `Breadth_First` control bit on all nodes and arcs.
   * @note Uses the `Breadth_First` control bit on both nodes and arcs.
   *
   * @ingroup Graphs
   * @see breadth_first_traversal, Depth_First_Traversal
   */
  template <AlephGraph GT, 
            class Operation = Default_Visit_Op<GT>, 
            ArcFilter<GT> SA        = Dft_Show_Arc<GT>> 
  class Breadth_First_Traversal
  {
    SA     sa;
    size_t count = 0;

    size_t bft(const GT & g, typename GT::Node * start, Operation & op)
    {
      g.reset_bit_nodes(Breadth_First); 
      g.reset_bit_arcs(Breadth_First);  
      DynListQueue<typename GT::Arc*> q; // pending arcs queue

      for (Node_Arc_Iterator<GT, SA> it(start, sa); it.has_curr(); it.next_ne())
        q.put(it.get_current_arc_ne());

      NODE_BITS(start).set_bit(Breadth_First, true); 
      count = 1;

      if (op (g, start, nullptr))
        return 1;

      while (not q.is_empty() and count < g.get_num_nodes()) 
        {
          auto arc = q.get();
          ARC_BITS(arc).set_bit(Breadth_First, true); 

          auto src = g.get_src_node(arc); 
          auto tgt = g.get_tgt_node(arc);

          if (IS_NODE_VISITED(src, Breadth_First) and
              IS_NODE_VISITED(tgt, Breadth_First))
            continue;

          // counted before its visit, as the start and as in the
          // depth-first traversal, so that a visit that stops counts its node
          auto curr = IS_NODE_VISITED(src, Breadth_First) ? tgt : src;
          NODE_BITS(curr).set_bit(Breadth_First, true);
          count++;

          if (op (g, curr, arc))
            break;

          for (Node_Arc_Iterator<GT, SA> it(curr, sa); it.has_curr(); it.next_ne())
            {
              auto curr_arc = it.get_current_arc_ne();
              if (IS_ARC_VISITED(curr_arc, Breadth_First)) 
                continue; 

              if (IS_NODE_VISITED(g.get_src_node(curr_arc), Breadth_First) and 
                  IS_NODE_VISITED(g.get_tgt_node(curr_arc), Breadth_First))
                continue;

              q.put(curr_arc);
            }
        }

      return count;
    }  

  public:

    /// Construct a traversal functor using the arc filter `__sa`.
    Breadth_First_Traversal(SA __sa = SA()) : sa(__sa) { /* empty */ }

    /** @brief Traverse starting from the first node of the graph.
     *
     * Traverses the connected component reachable from `g.get_first_node()`
     * in breadth-first order.
     *
     * Side effects:
     * - Resets the `Breadth_First` control bit on all nodes and arcs.
     * - Uses the `Breadth_First` control bit on both nodes and arcs.
     *
     * @param[in] g Graph to traverse.
     * @param[in] op Visit operation.
     * @return Number of visited nodes, that whose visit stopped the
     *         traversal included.
     * @throw bad_alloc If there is not enough memory.
     */
    size_t operator () (const GT & g, Operation op)
    {
      return bft (g, g.get_first_node(), op);
    }

    /** @brief Traverse starting from a given node.
     *
     * Traverses the connected component reachable from `p` in breadth-first
     * order.
     *
     * Side effects:
     * - Resets the `Breadth_First` control bit on all nodes and arcs.
     * - Uses the `Breadth_First` control bit on both nodes and arcs.
     *
     * @param[in] g Graph to traverse.
     * @param[in] p Starting node (must be non-null and belong to `g`).
     * @param[in] op Visit operation.
     * @return Number of visited nodes, that whose visit stopped the
     *         traversal included.
     * @throw bad_alloc If there is not enough memory.
     */
    size_t operator () (const GT & g, typename GT::Node * p, 
                        Operation && op = Operation())
    {
      return bft(g, p, op);
    }

    /** @brief Traverse starting from a given node (operation by reference).
     *
     * Equivalent to the rvalue overload, but takes the operation by reference.
     *
     * @param[in] g Graph to traverse.
     * @param[in] p Starting node (must be non-null and belong to `g`).
     * @param[in] op Visit operation.
     * @return Number of visited nodes, that whose visit stopped the
     *         traversal included.
     * @throw bad_alloc If there is not enough memory.
     */
    size_t operator () (const GT & g, typename GT::Node * p, Operation & op)
    {
      return bft(g, p, op);
    }
  };

  /** @brief Breadth-first search of a (shortest-by-edges) path between two nodes.
   *
   * Searches a path from `start` to `end` using breadth-first search (BFS).
   * If a path exists, the returned path has the minimum number of arcs
   * (ties depend on iteration order).
   *
   * Side effects:
   * - Resets all node and arc control attributes via `g.reset_nodes()` and
   *   `g.reset_arcs()`.
   * - Uses the `Find_Path` control bit on nodes and arcs.
   * - Stores predecessor pointers in node cookies while searching.
   *
   * @tparam GT Graph type.
   * @param[in] g Graph to search.
   * @param[in] start Start node (must be non-null and belong to `g`).
   * @param[in] end End node (must be non-null and belong to `g`).
   * @return A `Path<GT>` describing the found path; an empty path if no path exists.
   * @throw bad_alloc If there is not enough memory.
   * @note If `start` is `end`, the path is that node, and nothing is reset.
   *
   * @ingroup Graphs
   * @see find_path_depth_first(), test_for_path()
   */
  template <AlephGraph GT> inline 
  Path<GT> find_path_breadth_first(const GT & g, typename GT::Node * start, 
                                   typename GT::Node * end)
  {
    ah_invalid_argument_if(start == nullptr or end == nullptr)
      << "find_path_breadth_first(): start and end must be non-null";

    if (start == end)
      return Path<GT>(g, start);

    g.reset_nodes();
    g.reset_arcs(); 
  
    DynListQueue<typename GT::Arc*> q; 

    for (auto it = g.get_arc_it(start); it.has_curr(); it.next_ne())
      q.put(it.get_current_arc_ne());
        
    NODE_BITS(start).set_bit(Find_Path, true);

    bool path_found = false;

    while (not q.is_empty())
      {
        auto arc = q.get(); 
        auto src = g.get_src_node(arc); 
        auto tgt = g.get_tgt_node(arc);

        if (IS_NODE_VISITED(src, Find_Path) and IS_NODE_VISITED(tgt, Find_Path))
          continue;
      
        if (IS_NODE_VISITED(tgt, Find_Path))
          std::swap(src, tgt);

        ARC_BITS(arc).set_bit(Find_Path, true); 
        NODE_BITS(tgt).set_bit(Find_Path, true);
        NODE_COOKIE(tgt) = src;
        
        if (tgt == end)
          {
            path_found = true;
            break;
          }

        for (auto it = g.get_arc_it(tgt); it.has_curr(); it.next_ne())
          {
            auto a = it.get_current_arc_ne();
            if (IS_ARC_VISITED(a, Find_Path))
              continue;

            if (IS_NODE_VISITED(g.get_src_node(a), Find_Path) and 
                IS_NODE_VISITED(g.get_tgt_node(a), Find_Path))
              continue;

            q.put(a);
          }
      }
  
    if (not path_found)
      return Path<GT>(g);

    q.empty(); // free queue memory for eventually saving the required for path
  
    Path<GT> path(g, end);
    auto p = end;
    while (p != start)
      {
        p = (typename GT::Node *) NODE_COOKIE(p);
        path.insert(p);
      }

    return path;
  }


  /** @brief Connectivity test for undirected graphs.
   *
   * @param[in] g Graph to test.
   * @return `true` if `g` is connected; `false` otherwise.
   *
   * @note Returns `false` for an empty graph.
   * @note This function is not intended for multigraphs.
   * @throw domain_error If `g` is a directed graph.
   *
   * @ingroup Graphs
   * @see depth_first_traversal()
   */
  template <AlephGraph GT> inline 
  bool test_connectivity(const GT & g)
  {
    ah_domain_error_if(g.is_digraph())
      << "test_connectivity() does not work on digraphs";

    const auto num_nodes = g.get_num_nodes();
    if (num_nodes == 0)
      return false;

    if (g.get_num_arcs() + 1 < num_nodes)
      return false; 

    return depth_first_traversal<GT>(g, nullptr) == num_nodes;
  }


  /** @brief Internal helper used by test_for_cycle(). */
  template <AlephGraph GT> inline static
  bool __test_cycle(const GT & g, typename GT::Node *, typename GT::Node *);


  /** @brief Search for a cycle reachable from a given node.
   *
   * Performs a depth-first exploration starting at `src` and returns `true` if
   * a cycle that returns to `src` is found.
   *
   * @note This is a *single-source* cycle check. If you only need to know
   * whether the graph has any cycle at all, prefer has_cycle().
   * @note Uses the `Test_Cycle` control bit on both nodes and arcs.
   *
   * @param[in] g Graph to search.
   * @param[in] src Source node (must be non-null and belong to `g`).
   * @return `true` if a cycle returning to `src` is found; `false` otherwise.
   *
   * @ingroup Graphs
   * @see has_cycle(), is_graph_acyclique()
   */
  template <AlephGraph GT> inline 
  bool test_for_cycle(const GT & g, typename GT::Node * src)
  {
    ah_invalid_argument_if(src == nullptr)
      << "test_for_cycle(): src must be non-null";

    g.reset_bit_nodes(Test_Cycle);
    g.reset_bit_arcs(Test_Cycle);
    for (auto it = g.get_arc_it(src); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_curr();
        if (IS_ARC_VISITED(arc, Test_Cycle)) 
          continue;

        ARC_BITS(arc).set_bit(Test_Cycle, true);
        if (__test_cycle(g, src, it.get_tgt_node_ne()))
          return true;
      }

    return false;
  }


  template <AlephGraph GT> inline static bool
  __test_cycle(const GT & g, typename GT::Node * src, typename GT::Node * curr)
  {
    if (src == curr) 
      return true; // detected cycle

    if (IS_NODE_VISITED(curr, Test_Cycle)) 
      return false;

    NODE_BITS(curr).set_bit(Test_Cycle, true);

    // A path can have as many nodes as the graph, too many for recursion,
    // so that the search keeps its own stack; the order of the visits is
    // that of a recursion. The node being visited keeps its iterator in
    // here until it visits a node; then it waits in frames, where it goes
    // on when it comes back.
    using Frame = Dfs_Arc_Frame<typename GT::Node_Arc_Iterator>;
    Dfs_Stack<Frame> frames;
    Frame here(g.get_arc_it(curr));
    while (true)
      {
        if (auto tgt = here.template next_target<Test_Cycle>(src))
          { // the iterator stays on the arc to tgt, as in a recursion
            if (tgt == src)
              return true; // detected cycle

            NODE_BITS(tgt).set_bit(Test_Cycle, true);
            frames.push(std::move(here));
            here = Frame(g.get_arc_it(tgt));
            continue;
          }

        while (true) // back to the nodes that wait
          {
            if (frames.is_empty())
              return false;

            Frame & f = frames.top();
            f.next_arc(); // past the arc to the node that was visited
            if (auto tgt = f.template next_target<Test_Cycle>(src))
              {
                if (tgt == src)
                  return true; // detected cycle

                NODE_BITS(tgt).set_bit(Test_Cycle, true);
                here = Frame(g.get_arc_it(tgt));
                break;
              }
            frames.pop();
          }
      }
  }  

  /** @brief Internal DFS used by is_graph_acyclique().
   *
   * A path can have as many nodes as the graph, too many for recursion, so
   * that the search keeps its own stack; the order of the visits is that
   * of a recursion.
   */
  template <AlephGraph GT> inline static
  bool __is_graph_acyclique(const GT & g, typename GT::Node * curr_node)
  {
    if (IS_NODE_VISITED(curr_node, Test_Cycle)) 
      return false;

    NODE_BITS(curr_node).set_bit(Test_Cycle, true);

    // The node being visited keeps its iterator in here until it visits a
    // node; then it waits in frames, where it goes on when it comes back
    using Frame = Dfs_Arc_Frame<typename GT::Node_Arc_Iterator>;
    Dfs_Stack<Frame> frames;
    Frame here(g.get_arc_it(curr_node));
    while (true)
      {
        if (auto tgt = here.template next_target<Test_Cycle, true>())
          { // the iterator stays on the arc to tgt, as in a recursion
            if (IS_NODE_VISITED(tgt, Test_Cycle)) // reached again
              return false;

            NODE_BITS(tgt).set_bit(Test_Cycle, true);
            frames.push(std::move(here));
            here = Frame(g.get_arc_it(tgt));
            continue;
          }

        while (true) // back to the nodes that wait
          {
            if (frames.is_empty())
              return true; // all the arcs explored without a back edge

            Frame & f = frames.top();
            f.next_arc(); // past the arc to the node that was visited
            if (auto tgt = f.template next_target<Test_Cycle, true>())
              {
                if (IS_NODE_VISITED(tgt, Test_Cycle)) // reached again
                  return false;

                NODE_BITS(tgt).set_bit(Test_Cycle, true);
                here = Frame(g.get_arc_it(tgt));
                break;
              }
            frames.pop();
          }
      }
  }


  /** @brief Return `true` if an undirected graph is acyclic.
   *
   * This is a cycle-detection routine for undirected graphs. It performs a
   * DFS-like traversal while marking arcs to avoid immediately revisiting the
   * parent edge.
   *
   * @note Uses the `Test_Cycle` control bit on both nodes and arcs.
   * @note Returns `true` for empty graphs.
   * @note A loop is a cycle, and so are two arcs between the same nodes.
   *
   * @param[in] g Graph to test.
   * @param[in] start_node Starting node (must be non-null and belong to `g`).
   * @return `true` if the component reachable from `start_node` is acyclic;
   * `false` otherwise.
   * @throw domain_error If `g` is a directed graph.
   *
   * @ingroup Graphs
   * @see has_cycle(), is_graph_acyclique(const GT&)
   */
  template <AlephGraph GT> inline 
  bool is_graph_acyclique(const GT & g, typename GT::Node * start_node)
  {
    ah_domain_error_if(g.is_digraph())
      << "is_graph_acyclique() does not work for digraphs";

    const auto num_nodes = g.get_num_nodes();
    if (num_nodes == 0)
      return true;

    ah_invalid_argument_if(start_node == nullptr)
      << "is_graph_acyclique(): start_node must be non-null";

    // as many arcs as nodes give a cycle somewhere in g, perhaps not in the
    // component of start_node
    g.reset_bit_arcs(Test_Cycle);
    g.reset_bit_nodes(Test_Cycle);

    return __is_graph_acyclique(g, start_node);
  }

  /** @brief Return `true` if an undirected graph is acyclic.
   *
   * Equivalent to calling is_graph_acyclique(g, node) for every connected
   * component of `g`.
   *
   * @note Uses the `Test_Cycle` control bit on both nodes and arcs.
   * @note Returns `true` for empty graphs.
   * @note A loop is a cycle, and so are two arcs between the same nodes.
   *
   * @param[in] g Graph to test.
   * @return `true` if `g` is acyclic; `false` otherwise.
   * @throw domain_error If `g` is a directed graph.
   *
   * @ingroup Graphs
   * @see has_cycle(), is_graph_acyclique(const GT&, typename GT::Node*)
   */
  template <AlephGraph GT> inline 
  bool is_graph_acyclique(const GT & g)
  {
    ah_domain_error_if(g.is_digraph())
      << "is_graph_acyclique() does not work for digraphs";

    const auto num_nodes = g.get_num_nodes();
    if (num_nodes == 0)
      return true;

    if (g.get_num_arcs() >= num_nodes) // a forest has fewer arcs than nodes
      return false; 

    g.reset_bit_arcs(Test_Cycle);
    g.reset_bit_nodes(Test_Cycle);

    for (auto it = g.get_node_it(); it.has_curr(); it.next_ne()) 
      {
        auto current_node = it.get_current_node_ne();
        if (IS_NODE_VISITED(current_node, Test_Cycle)) 
          continue; 

        if (not __is_graph_acyclique(g, current_node)) 
          return false;
      }

    return true;
  }

      
  /** @brief Return `true` if an undirected graph has at least one cycle.
   *
   * @param[in] g Graph to test.
   * @return `true` if `g` contains a cycle; `false` otherwise.
   *
   * @ingroup Graphs
   * @see is_graph_acyclique()
   */
  template <AlephGraph GT> 
  inline bool has_cycle(const GT & g)
  {
    return not is_graph_acyclique(g);
  }

 
  /** @brief Return `true` if there is a path between two nodes.
   *
   * Performs a depth-first reachability test from `start_node` to
   * `end_node`.
   *
   * @note Uses the `Find_Path` control bit on both nodes and arcs.
   *
   * @param[in] g Graph to test.
   * @param[in] start_node Start node (must be non-null and belong to `g`).
   * @param[in] end_node End node (must be non-null and belong to `g`).
   * @return `true` if `end_node` is reachable from `start_node`; `false` otherwise.
   *
   * @ingroup Graphs
   * @see find_path_depth_first(), find_path_breadth_first()
   */
  template <AlephGraph GT> inline 
  bool test_for_path(const GT & g, typename GT::Node * start_node, 
                     typename GT::Node * end_node)
  { 
    ah_invalid_argument_if(start_node == nullptr or end_node == nullptr)
      << "test_for_path(): start_node and end_node must be non-null";

    if (start_node == end_node)
      return true;

    g.reset_bit_nodes(Find_Path); 
    g.reset_bit_arcs(Find_Path);

    for (auto it = g.get_arc_it(start_node); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_current_arc_ne();
        ARC_BITS(arc).set_bit(Find_Path, true);
        if (__test_for_path(g, it.get_tgt_node_ne(), end_node)) 
          return true; 
      }

    return false;
  }


  /** @brief Internal DFS used by test_for_path().
   *
   * A path can have as many nodes as the graph, too many for recursion, so
   * that the search keeps its own stack; the order of the visits is that
   * of a recursion.
   */
  template <AlephGraph GT> inline static
  bool __test_for_path(const GT & g, typename GT::Node * curr_node, 
                       typename GT::Node * end_node)  
  {
    if (curr_node == end_node) 
      return true;

    if (IS_NODE_VISITED(curr_node, Find_Path))
      return false;

    NODE_BITS(curr_node).set_bit(Find_Path, true);

    // The node being visited keeps its iterator in here until it visits a
    // node; then it waits in frames, where it goes on when it comes back
    using Frame = Dfs_Arc_Frame<typename GT::Node_Arc_Iterator>;
    Dfs_Stack<Frame> frames;
    Frame here(g.get_arc_it(curr_node));
    while (true)
      {
        if (auto tgt = here.template next_target<Find_Path>(end_node))
          { // the iterator stays on the arc to tgt, as in a recursion
            if (tgt == end_node)
              return true;

            NODE_BITS(tgt).set_bit(Find_Path, true);
            frames.push(std::move(here));
            here = Frame(g.get_arc_it(tgt));
            continue;
          }

        while (true) // back to the nodes that wait
          {
            if (frames.is_empty())
              return false;

            Frame & f = frames.top();
            f.next_arc(); // past the arc to the node that was visited
            if (auto tgt = f.template next_target<Find_Path>(end_node))
              {
                if (tgt == end_node)
                  return true;

                NODE_BITS(tgt).set_bit(Find_Path, true);
                here = Frame(g.get_arc_it(tgt));
                break;
              }
            frames.pop();
          }
      }
  }

  /// @brief Forward declaration for inconnected_components().
  template <AlephGraph GT> inline 
  DynList<GT> inconnected_components(const GT & g);

  /// @brief Forward declaration for build_subgraph().
  template <AlephGraph GT> inline 
  void build_subgraph(const GT & g, GT & sg, 
                      typename GT::Node * g_src, size_t & node_count); 
    

  /** @brief Compute the connected components as mapped subgraphs.
   *
   * Builds a `DynList<GT>` where each element is a subgraph containing one
   * connected component of `g`.
   *
   * Side effects:
   * - Resets all node and arc control attributes via `g.reset_nodes()` and
   *   `g.reset_arcs()`.
   * - Uses the `Build_Subtree` control bit on both nodes and arcs.
   * - Maps nodes and arcs between each subgraph and `g` via cookies.
   *
   * @param[in] g Graph to split, which is not directed: on a digraph,
   *            following the arcs that leave each node does not give the
   *            components, and an arc toward a component built before
   *            would point to a node of its subgraph.
   * @return List of mapped subgraphs, one per connected component.
   * @throw domain_error If `g` is a digraph.
   * @throw bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   * @see build_subgraph(), copy_graph()
   */
  template <AlephGraph GT> inline
  DynList<GT> inconnected_components(const GT & g) 
  {
    ah_domain_error_if(g.is_digraph())
      << "inconnected_components() does not work on digraphs";
    g.reset_nodes(); 
    g.reset_arcs(); 

    DynList<GT> list;
    size_t count = 0; // visited node counter
    for (auto it = g.get_node_it(); count < g.get_num_nodes() and it.has_curr();
         it.next_ne())
      {
        auto curr = it.get_current_node_ne();
        if (IS_NODE_VISITED(curr, Build_Subtree)) 
          continue;

        list.append(GT());
        GT & subgraph = list.get_last();
        build_subgraph(g, subgraph, curr, count); 
      }

    return list;
  }


  namespace graph_copy_detail
  {
    /** @brief The images that a call inserts in the subgraph that it builds.
     *
     *  A node that a former call visited maps to its image in the subgraph
     *  of that one, which may not exist any more: its cookie does not tell
     *  whether it has an image in this one. If the subgraph is empty at the
     *  start, only the nodes that this call copies have it, and they are
     *  marked until the end. The others that an arc reaches get an image
     *  too, which maps to its node, while the node keeps its map.
     *
     *  @tparam GT the type of the graph.
     */
    template <AlephGraph GT>
    class Subgraph_Images
    {
      using Node = typename GT::Node;

      GT & sg;
      const bool was_empty;

      // Some of the nodes that this call copies, in less than 1 KiB: a
      // larger request makes glibc merge its free blocks, which are many
      static constexpr size_t Block_Size = 120;
      struct Block
      {
        size_t count = 0;
        Node * nodes[Block_Size] = {};
      };
      DynList<Block> marked; // the nodes with the mark

      DynMapTree<Node *, Node *> others; // of the nodes that keep their map

    public:
      /** @brief For a subgraph that is going to be built.
       *  @param[in] subgraph where, before anything is inserted. */
      explicit Subgraph_Images(GT & subgraph)
        : sg(subgraph), was_empty(subgraph.get_num_nodes() == 0) {}

      Subgraph_Images(const Subgraph_Images &) = delete;
      Subgraph_Images & operator=(const Subgraph_Images &) = delete;

      /// Clears the marks.
      ~Subgraph_Images()
      {
        for (auto it = marked.get_it(); it.has_curr(); it.next_ne())
          for (size_t i = 0; i < it.get_curr_ne().count; ++i)
            NODE_BITS(it.get_curr_ne().nodes[i]).copied_now = 0;
      }

      /** @brief Inserts the image of a node that was not visited, and maps
       *  them. What the node had in its cookie, maybe of another algorithm,
       *  is lost.
       *  @param[in] p the node, of the original graph.
       *  @return its image.
       *  @throw bad_alloc If there is not enough memory. */
      [[gnu::always_inline]] Node * insert(Node * p)
      {
        if (was_empty)
          mark(p); // first, as it may throw
        Node * image = insert_copy_of_node(sg, p);
        NODE_COOKIE(p) = nullptr; // else map_nodes() would compose with it
        GT::map_nodes(p, image);
        return image;
      }

      /** @brief The image of a node that was visited, which is inserted if
       *  the node has none.
       *  @param[in] p the node, of the original graph.
       *  @return its image. If the subgraph had nodes at the start, it is
       *  the node to which `p` maps.
       *  @throw bad_alloc If there is not enough memory. */
      [[gnu::always_inline]] Node * of(Node * p)
      {
        Node * image = mapped_node<GT>(p);
        if (image == nullptr) // a visit that only made a list marked it
          return insert(p);

        return was_empty and not NODE_BITS(p).copied_now ? of_another(p) : image;
      }

    private:
      void mark(Node * p)
      {
        if (marked.is_empty() or marked.get_last_ne().count == Block_Size)
          marked.append(Block());
        auto & block = marked.get_last_ne();
        block.nodes[block.count++] = p;
        NODE_BITS(p).copied_now = 1;
      }

      // The image here of a node that maps to another graph
      Node * of_another(Node * p)
      {
        if (auto pair = others.search(p); pair != nullptr)
          return pair->second;

        Node * image = insert_copy_of_node(sg, p);
        NODE_COOKIE(image) = p;
        others.insert(p, image);
        return image;
      }
    };
  } // namespace graph_copy_detail


  /** @brief Build a mapped subgraph from a starting node.
   *
   * Traverses `g` in depth-first order starting at `g_src`, copying every
   * reachable node and arc into `sg`.
   *
   * `node_count` accumulates the number of visited nodes across repeated calls
   * (useful when building all components).
   *
   * @note Uses the `Build_Subtree` control bit on both nodes and arcs.
   * @note Uses cookies to map nodes/arcs between `g` and `sg`. What the
   *       cookies of the copied items of `g` had before is lost.
   * @note The marks are not reset, so that several calls build a component
   *       each. The cookie of a node that has the mark on entry, if it is
   *       not `nullptr`, is taken for its image; its arcs are not copied
   *       again, and neither is an arc that has the mark. Reset the marks
   *       before the first call.
   * @note In a digraph, two calls can reach the same node. If `sg` is empty
   *       on entry, a node that a former call visited gets an image in `sg`
   *       too if an arc that this call copies reaches it. The image maps to
   *       the node, which still maps to that of the former call, and its
   *       arcs stay where they were copied. To have in each destination all
   *       that its starting node reaches, reset the marks before each call.
   *       If `sg` has nodes on entry, the images are taken for its own, so
   *       that several calls can build a single subgraph: only if every
   *       call since the marks were reset built that one.
   *
   * @param[in] g Original graph.
   * @param[out] sg Destination graph (expected to be initially empty).
   * @param[in] g_src Starting node in `g` (must be non-null and belong to `g`).
   * @param[in,out] node_count Visited node counter.
   * @throw bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   * @see inconnected_components(), copy_graph()
   */
  template <AlephGraph GT> inline 
  void build_subgraph(const GT & g, GT & sg, 
                      typename GT::Node * g_src, size_t & node_count)
  {
    if (IS_NODE_VISITED(g_src, Build_Subtree)) 
      return;

    // A node that waits for the one that it visits, its image in sg, and
    // the next arc of it to look at
    struct Frame
    {
      typename GT::Node * sg_src;
      typename GT::Node_Arc_Iterator it;

      [[gnu::always_inline]] ALEPH_FLATTEN
      Frame(const GT & gr, typename GT::Node * p, typename GT::Node * image)
        : sg_src(image), it(gr.get_arc_it(p)) {}

      [[gnu::always_inline]] ALEPH_FLATTEN
      void next_arc() noexcept(noexcept(it.next_ne())) { it.next_ne(); }

      // Marks p, which has its image, counts it and gives its frame
      [[gnu::always_inline]] static Frame
      visit(const GT & gr, typename GT::Node * p, size_t & count)
      {
        NODE_BITS(p).set_bit(Build_Subtree, true);
        ++count;
        return Frame(gr, p, mapped_node<GT>(p));
      }

      // Copies into sg the arcs that were not visited, with their targets,
      // up to one whose target was not visited, which it gives, with the
      // iterator on that arc; nullptr when the arcs are done. Once every
      // node is visited, the arcs that are left still go into sg.
      [[gnu::always_inline]]
      typename GT::Node * next_to_visit(GT & sgr, graph_copy_detail::Subgraph_Images<GT> & images)
      {
        for (; it.has_curr(); next_arc())
          {
            auto arc = it.get_current_arc_ne();
            if (IS_ARC_VISITED(arc, Build_Subtree))
              continue;

            // the target before the mark, which the compiler takes for a
            // store that could change the iterator
            auto g_tgt  = it.get_tgt_node_ne();
            ARC_BITS(arc).set_bit(Build_Subtree, true);
            // a visited node may get an image, but is not visited again. The
            // cookie of another one is not read: it may be of an algorithm
            const bool visited = IS_NODE_VISITED(g_tgt, Build_Subtree);
            auto sg_tgt = visited ? images.of(g_tgt) : images.insert(g_tgt);
            auto sg_arc = sgr.insert_arc(sg_src, sg_tgt, arc->get_info());
            ARC_COOKIE(arc) = nullptr; // else map_arcs() would compose with it
            GT::map_arcs(arc, sg_arc);

            if (not visited)
              return g_tgt;
          }
        return nullptr;
      }
    };

    // A path can have as many nodes as the graph, too many for recursion,
    // so that the search keeps its own stack; the order of the visits is
    // that of a recursion. The node being visited keeps its iterator in
    // here until it visits a node; then it waits in frames, where it goes
    // on when it comes back.
    Dfs_Stack<Frame> frames;
    graph_copy_detail::Subgraph_Images<GT> images(sg);
    NODE_BITS(g_src).set_bit(Build_Subtree, true); // before its map_nodes(), as always
    (void) images.insert(g_src);
    Frame here = Frame::visit(g, g_src, node_count);
    while (true)
      {
        if (auto g_tgt = here.next_to_visit(sg, images))
          { // the iterator stays on the arc to g_tgt, as in a recursion
            frames.push(std::move(here));
            here = Frame::visit(g, g_tgt, node_count);
            continue;
          }

        while (true) // back to the nodes that wait
          {
            if (frames.is_empty())
              return;

            Frame & f = frames.top();
            f.next_arc(); // past the arc to the node that was visited
            if (auto g_tgt = f.next_to_visit(sg, images))
              {
                here = Frame::visit(g, g_tgt, node_count);
                break;
              }
            frames.pop();
          }
      }
  }

  
  /** @brief Internal DFS used by find_depth_first_spanning_tree(). */
  template <AlephGraph GT> inline static
  bool __find_depth_first_spanning_tree(const GT &          g, 
                                        typename GT::Node * gnode, 
                                        typename GT::Arc *  garc, 
                                        GT &                tree,
                                        typename GT::Node * tnode);

  /** @brief Build a depth-first spanning tree (mapped to the original graph).
   *
   * Returns a spanning tree of the connected component reachable from `gnode`,
   * visiting nodes in depth-first order.
   *
   * Side effects:
   * - Resets all node and arc control attributes via `g.reset_nodes()` and
   *   `g.reset_arcs()`.
   * - Uses the `Spanning_Tree` control bit on both nodes and arcs.
   * - Maps nodes and arcs between `g` and the returned tree via cookies.
   *
   * @param[in] g Graph to traverse.
   * @param[in] gnode Start node (must be non-null and belong to `g`).
   * @return A mapped spanning tree of the reachable component.
   * @throw bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   * @see find_breadth_first_spanning_tree()
   */
  template <AlephGraph GT> inline
  GT find_depth_first_spanning_tree(const GT & g, typename GT::Node * gnode)
  {
    g.reset_nodes();
    g.reset_arcs(); 

    GT tree;

    NODE_BITS(gnode).set_bit(Spanning_Tree, true);
  
    auto tnode = insert_copy_of_node(tree, gnode);
    GT::map_nodes(gnode, tnode);
  
    for (auto it = g.get_arc_it(gnode); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_current_arc_ne();
        if (IS_ARC_VISITED(arc, Spanning_Tree)) 
          continue;

        auto arc_tgt_node = it.get_tgt_node_ne();
        if (IS_NODE_VISITED(arc_tgt_node, Spanning_Tree))
          continue;

        if (__find_depth_first_spanning_tree(g, arc_tgt_node, arc, tree, tnode))
          return tree;
      }

    return tree;
  }

  /// @brief See `find_depth_first_spanning_tree()`.
  template <AlephGraph GT> inline
  GT find_depth_first_spanning_tree(const GT & g)
  {
    return find_depth_first_spanning_tree(g, g.get_node());
  }

  
  template <AlephGraph GT> inline static
  bool __find_depth_first_spanning_tree(const GT & g, typename GT::Node * gnode, 
                                        typename GT::Arc *  garc, 
                                        GT & tree, typename GT::Node * tnode)
  {
    // A node of the tree that waits for the one that it visits, its image
    // in the tree, and the next arc of it to look at
    struct Frame
    {
      typename GT::Node * tnode;
      typename GT::Node_Arc_Iterator it;

      [[gnu::always_inline]] ALEPH_FLATTEN
      Frame(const GT & gr, typename GT::Node * p, typename GT::Node * image)
        : tnode(image), it(gr.get_arc_it(p)) {}

      [[gnu::always_inline]] ALEPH_FLATTEN
      void next_arc() noexcept(noexcept(it.next_ne())) { it.next_ne(); }

      // Moves the iterator to the next arc not in the tree whose target is
      // not in the tree either, and gives that target, or nullptr when the
      // arcs are done
      [[gnu::always_inline]] ALEPH_FLATTEN typename GT::Node * next_target()
        noexcept(noexcept(it.next_ne()))
      {
        for (; it.has_curr(); it.next_ne())
          {
            auto arc = it.get_current_arc_ne();
            if (IS_ARC_VISITED(arc, Spanning_Tree))
              continue;

            auto arc_tgt_node = it.get_tgt_node_ne();
            if (not IS_NODE_VISITED(arc_tgt_node, Spanning_Tree))
              return arc_tgt_node;
          }
        return nullptr;
      }
    };

    // Puts in the tree p, reached through a from the node whose image is
    // t, and gives the image of p, or nullptr if the tree is complete
    struct Tree
    {
      [[gnu::always_inline]] static typename GT::Node *
      put(const GT & gr, GT & tr, typename GT::Node * p, typename GT::Arc * a,
          typename GT::Node * t)
      {
        NODE_BITS(p).set_bit(Spanning_Tree, true);
        ARC_BITS(a).set_bit(Spanning_Tree, true);

        auto tree_tgt_node = insert_copy_of_node(tr, p);
        GT::map_nodes(p, tree_tgt_node);

        auto tarc = tr.insert_arc(t, tree_tgt_node, a->get_info());
        GT::map_arcs(a, tarc);

        if (tr.get_num_nodes() == gr.get_num_nodes())
          return nullptr;

        assert(tr.get_num_nodes() > tr.get_num_arcs()); // tree invariant
        return tree_tgt_node;
      }
    };

    // A path can have as many nodes as the graph, too many for recursion,
    // so that the search keeps its own stack; the order of the visits is
    // that of a recursion. The node being visited keeps its iterator in
    // here until it visits a node; then it waits in frames, where it goes
    // on when it comes back.
    auto image = Tree::put(g, tree, gnode, garc, tnode);
    if (image == nullptr)
      return true;

    Dfs_Stack<Frame> frames;
    Frame here(g, gnode, image);
    while (true)
      {
        if (auto tgt = here.next_target())
          { // the iterator stays on the arc to tgt, as in a recursion
            image = Tree::put(g, tree, tgt, here.it.get_current_arc_ne(), here.tnode);
            if (image == nullptr)
              return true; // spanning tree completed

            frames.push(std::move(here));
            here = Frame(g, tgt, image);
            continue;
          }

        while (true) // back to the nodes that wait
          {
            if (frames.is_empty())
              return false;

            Frame & f = frames.top();
            f.next_arc(); // past the arc to the node that was visited
            if (auto tgt = f.next_target())
              {
                image = Tree::put(g, tree, tgt, f.it.get_current_arc_ne(), f.tnode);
                if (image == nullptr)
                  return true; // spanning tree completed

                here = Frame(g, tgt, image);
                break;
              }
            frames.pop();
          }
      }
  }

  /** @brief Build a breadth-first spanning tree (mapped to the original graph).
   *
   * Returns a spanning tree of the connected component reachable from `gp`,
   * visiting nodes in breadth-first order.
   *
   * Side effects:
   * - Resets the `Spanning_Tree` control bit on all nodes and arcs.
   * - Uses the `Spanning_Tree` control bit on both nodes and arcs.
   * - Maps nodes and arcs between `g` and the returned tree via cookies.
   * - Sets to `nullptr` the cookies of the arcs out of the tree.
   *
   * @param[in,out] g Graph to traverse.
   * @param[in] gp Start node (must be non-null and belong to `g`).
   * @return A mapped spanning tree of the reachable component.
   * @throw bad_alloc If there is not enough memory. Then the cookies of
   *        the arcs, and those of the nodes reached, are `nullptr`.
   *
   * @ingroup Graphs
   * @see find_depth_first_spanning_tree()
   */
  template <AlephGraph GT> inline
  GT find_breadth_first_spanning_tree(GT & g, typename GT::Node * gp)
  {
    g.reset_bit_nodes(Spanning_Tree);
    g.reset_bit_arcs(Spanning_Tree);

    // An arc out of the tree maps to nothing: the cookie that a former
    // tree left may point to an arc that was freed with it
    g.reset_cookie_arcs();

    GT tree;

    // If it fails, the cookies that point to tree, which is freed, are set
    // to nullptr: those of the nodes reached and those of the arcs
    struct Unmap_If_It_Fails
    {
      GT & g;
      const int exceptions = std::uncaught_exceptions();

      ~Unmap_If_It_Fails()
      {
        if (std::uncaught_exceptions() == exceptions)
          return;

        for (typename GT::Node_Iterator it(g); it.has_curr(); it.next())
          if (typename GT::Node * p = it.get_curr(); IS_NODE_VISITED(p, Spanning_Tree))
            NODE_COOKIE(p) = nullptr;
        g.reset_cookie_arcs();
      }
    } const unmap_if_it_fails{g};

    // insert_node() frees the node if it cannot take it
    auto tp = tree.insert_node(new typename GT::Node(gp));
    NODE_COOKIE(gp) = nullptr; // else it would compose with a former tree
    GT::map_nodes(gp, tp);
    NODE_BITS(gp).set_bit(Spanning_Tree, true);

    DynListQueue<typename GT::Arc*> q;
    for (auto it = g.get_arc_it(gp); it.has_curr(); it.next_ne())
      q.put(it.get_curr());

    while (not q.is_empty()) 
      {
        auto garc = q.get(); 
        auto gsrc = g.get_src_node(garc);  
        auto gtgt = g.get_tgt_node(garc);

        if (IS_NODE_VISITED(gsrc, Spanning_Tree) and 
            IS_NODE_VISITED(gtgt, Spanning_Tree))
          continue; // not an arc of the tree: it stays without the mark

        ARC_BITS(garc).set_bit(Spanning_Tree, true);

        if (IS_NODE_VISITED(gtgt, Spanning_Tree)) // gtgt visited?
          std::swap(gsrc, gtgt); // make gsrc the visited endpoint

        auto tsrc = mapped_node<GT>(gsrc);
        NODE_BITS(gtgt).set_bit(Spanning_Tree, true);

        // Create and map the new tree node.
        auto ttgt = tree.insert_node(new typename GT::Node(gtgt));
        NODE_COOKIE(gtgt) = nullptr; // else it would compose with a former tree
        GT::map_nodes(gtgt, ttgt);

        // Insert and map the new tree arc.
        auto tarc = tree.insert_arc(tsrc, ttgt, garc->get_info());
        GT::map_arcs(garc, tarc);
        if (tree.get_num_nodes() == g.get_num_nodes())
          break; 

        // Enqueue arcs incident to the newly visited node.
        for (auto it = g.get_arc_it(gtgt); it.has_curr(); it.next_ne())
          {
            auto current_arc = it.get_current_arc_ne();
            if (IS_ARC_VISITED(current_arc, Spanning_Tree)) 
              continue;

            if (IS_NODE_VISITED(g.get_src_node(current_arc),Spanning_Tree) and 
                IS_NODE_VISITED(g.get_tgt_node(current_arc),Spanning_Tree))
              continue;
            q.put(current_arc);
          }
      }

    return tree;
  }

  /** @brief Build a graph from a list of arcs (typically a spanning tree).
   *
   * Builds a new graph `ret` containing every arc in `arcs` (skipping null
   * entries). Nodes are created on demand.
   *
   * Mapping:
   * - Each node created in `ret` stores the original node pointer in its cookie.
   * - Each arc created in `ret` stores the original arc pointer in its cookie.
   *
   * @note This is a one-way mapping (`ret` → original). The original graph is
   * not modified.
   *
   * @param[in] arcs Dynamic array containing the arcs to insert.
   * @return A graph containing exactly the arcs provided in `arcs`.
   * @throw bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   */
  template <AlephGraph GT>
  GT build_spanning_tree(const DynArray<typename GT::Arc*> & arcs)
  {
    using Node = typename GT::Node;
    using Arc  = typename GT::Arc;

    GT ret;
    DynMapTree<Node*, Node*> table;
    arcs.for_each([&table, &ret] (Arc * ga)
                  {
                    if (ga == nullptr)
                      return;

                    Node * gsrc = static_cast<Node *>(ga->src_node);
                    Node * gtgt = static_cast<Node *>(ga->tgt_node);

                    Node * tsrc;
                    auto * pair_ptr = table.search(gsrc);
                    if (pair_ptr)
                      tsrc = pair_ptr->second;
                    else
                      {
                        tsrc = insert_copy_of_node(ret, gsrc);
                        table.insert(gsrc, tsrc);
                        NODE_COOKIE(tsrc) = gsrc;
                      }
	
                    Node * ttgt;
                    pair_ptr = table.search(gtgt);
                    if (pair_ptr)
                      ttgt = pair_ptr->second;
                    else
                      {
                        ttgt = insert_copy_of_node(ret, gtgt);
                        table.insert(gtgt, ttgt);
                        NODE_COOKIE(ttgt) = gtgt;
                      }

                    Arc * ta = ret.insert_arc(tsrc, ttgt);
                    *ta = *ga;
                    ARC_COOKIE(ta) = ga;
                  });

    return ret;
  }

  /// @brief Internal helper: DFS discovery time stored in `NODE_COUNTER(p)`.
  template <AlephGraph GT> inline static 
  long & df(typename GT::Node * p)
  {
    return NODE_COUNTER(p);
  }

  /// @brief Internal helper: low-link value kept in `NODE_COOKIE(p)`.
  ///
  /// The value takes the place of the pointer: the cookie holds it
  /// converted to a pointer, and is read and written as the pointer that
  /// it is.
  /// @param[in] p the node
  /// @return the value that set_low() stored in the cookie of `p`
  /// @see set_low()
  template <AlephGraph GT> inline static
  long low(typename GT::Node * p) noexcept
  {
    return static_cast<long>(reinterpret_cast<std::intptr_t>(NODE_COOKIE(p)));
  }

  /// @brief Internal helper: stores a low-link value in `NODE_COOKIE(p)`.
  /// @param[in] p the node
  /// @param[in] value the value, which low() gives back
  /// @see low()
  template <AlephGraph GT> inline static
  void set_low(typename GT::Node * p, const long value) noexcept
  {
    NODE_COOKIE(p) =
      reinterpret_cast<void *>(static_cast<std::intptr_t>(value));
  }

  namespace graph_utils_detail
  {
    /// A node that waits for the one that it visits, the arc through which
    /// it was visited, the next arc of it to look at, its low value, and
    /// whether it is a cut node of what was seen. The low value is needed
    /// only while the node is in the stack, so it is kept here instead of
    /// in the cookie of the node.
    template <class GT>
    struct Cut_Frame
    {
      typename GT::Node * p;
      typename GT::Arc * a;
      typename GT::Node_Arc_Iterator it;
      long low;
      bool p_is_cut_node = false;

      [[gnu::always_inline]] ALEPH_FLATTEN
      Cut_Frame(const GT & g, typename GT::Node * n, typename GT::Arc * arc,
                const long n_low)
        : p(n), a(arc), it(g.get_arc_it(n)), low(n_low) {}

      [[gnu::always_inline]] ALEPH_FLATTEN
      void next_arc() noexcept(noexcept(it.next_ne())) { it.next_ne(); }
    };

    // Visits n, reached through arc, and pushes its frame
    template <class GT>
    [[gnu::always_inline]] inline Cut_Frame<GT> *
    visit_cut(const GT & g, Dfs_Stack<Cut_Frame<GT>> & frames,
              typename GT::Node * n, typename GT::Arc * arc, long & curr_df)
    {
      NODE_BITS(n).set_bit(Depth_First, true);
      const long n_df = df<GT>(n) = curr_df++;
      return &frames.push(g, n, arc, n_df); // its low value starts as it
    }

    // Moves the iterator of f to the next arc of f.p that goes to a node
    // not visited, which it marks, and gives that node, or nullptr when
    // the arcs of f.p are done. The arcs to nodes visited lower f.low.
    template <class GT>
    [[gnu::always_inline]] ALEPH_FLATTEN inline typename GT::Node *
    next_cut_child(Cut_Frame<GT> & f) noexcept(noexcept(f.it.next_ne()))
    {
      for (; f.it.has_curr(); f.it.next_ne())
        {
          auto arc = f.it.get_current_arc_ne();
          if (arc == f.a)
            continue; // parent arc

          auto tgt = f.it.get_tgt_node_ne();
          if (IS_NODE_VISITED(tgt, Depth_First))
            {
              if (not IS_ARC_VISITED(arc, Depth_First))
                if (df<GT>(tgt) < f.low)
                  f.low = df<GT>(tgt);

              continue;
            }

          if (IS_ARC_VISITED(arc, Depth_First))
            continue;

          ARC_BITS(arc).set_bit(Depth_First, true);
          return tgt;
        }
      return nullptr;
    }
  } // namespace graph_utils_detail

  /** @brief Internal DFS step used by compute_cut_nodes(). */
  template <AlephGraph GT> inline static
  void __compute_cut_nodes(const GT & g, DynList<typename GT::Node *> & list,
                           Dfs_Stack<graph_utils_detail::Cut_Frame<GT>> & frames,
                           typename GT::Node * p, typename GT::Arc * a,
                           long & curr_df);

  /** @brief Compute articulation points (cut vertices) of an undirected graph.
   *
   * Uses a DFS-based algorithm (Tarjan-style) to compute the articulation
   * points reachable from `start`.
   *
   * Side effects:
   * - Resets arc control attributes via `g.reset_arcs()`.
   * - Resets node counters and control bits (all node bit fields are cleared).
   * - Uses the `Depth_First` and `Cut` control bits on nodes, and `Depth_First`
   *   on arcs.
   * - Sets all node cookies to `nullptr`.
   *
   * @note For a disconnected graph, only the connected component reachable
   * from `start` is analyzed.
   *
   * @param[in] g Graph to analyze (must not be a digraph).
   * @param[in] start Starting node (must be non-null and belong to `g`).
   * @return List of articulation nodes (pointers into `g`).
   * @throw domain_error If `g` is a directed graph.
   * @throw bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   * @see paint_subgraphs(), map_subgraph(), map_cut_graph()
   */
  template <AlephGraph GT>
  DynList<typename GT::Node*> 
  compute_cut_nodes(const GT & g, typename GT::Node * start)
  {
    DynList<typename GT::Node*> list;

    ah_domain_error_if(g.is_digraph())
      << "compute_cut_nodes() does not work on digraphs";

    if (g.get_num_nodes() == 0)
      return list;

    ah_invalid_argument_if(start == nullptr)
      << "compute_cut_nodes(): start must be non-null";

    g.for_each_node([](auto p)
                    {
                      NODE_COUNTER(p) = 0;
                      NODE_BITS(p).reset();
                      NODE_COOKIE(p) = nullptr;
                    });

    g.reset_arcs();
    long current_df = 0;
    NODE_BITS(start).set_bit(Depth_First, true);
    df<GT>(start) = current_df++;
    int call_counter = 0;
    Dfs_Stack<graph_utils_detail::Cut_Frame<GT>> frames;
  
    // Traverse arcs incident to `start`.
    for (auto it = g.get_arc_it(start); 
         it.has_curr() and current_df < g.get_num_nodes(); it.next_ne())
      {
        auto tgt = it.get_tgt_node_ne();
        if (IS_NODE_VISITED(tgt, Depth_First)) 
          continue; 

        auto arc = it.get_current_arc_ne();
        if (IS_ARC_VISITED(arc, Depth_First)) 
          continue;

        ARC_BITS(arc).set_bit(Depth_First, true);
        __compute_cut_nodes(g, list, frames, tgt, arc, current_df);
        ++call_counter;
      }

    // Root is an articulation point iff it has more than one DFS child.
    if (call_counter > 1)
      {
        NODE_BITS(start).set_bit(Cut, true);
        list.append(start);
      }

    return list;
  }

  /** @brief The cut nodes, from the first node of the graph.
   *
   * See `compute_cut_nodes(const GT & g, typename GT::Node * start)`.
   *
   * @tparam GT the graph type.
   * @param[in] g the graph, which must have some node.
   * @return the cut nodes.
   * @throw range_error if the graph has no nodes, or `domain_error` if it is
   *        a `List_SGraph`: it asks for the first one. Test the number of
   *        nodes before, if it can be zero.
   * @throw domain_error if `g` is a digraph.
   */
  template <AlephGraph GT>
  DynList<typename GT::Node*> compute_cut_nodes(const GT & g)
  {
    return compute_cut_nodes(g, g.get_node());
  }
      
  /** @brief Internal step for compute_cut_nodes(): the search from `p`.
   *
   * Visits `p`, reached through `a`, and what it reaches, and appends to
   * `list` the cut nodes among them. A path can have as many nodes as the
   * graph, too many for recursion, so that the search keeps its frames in
   * `frames`; the order of the visits is that of a recursion.
   */
  template <AlephGraph GT> inline static
  void __compute_cut_nodes(const GT & g, DynList<typename GT::Node *> & list,
                           Dfs_Stack<graph_utils_detail::Cut_Frame<GT>> & frames,
                           typename GT::Node * p, typename GT::Arc * a,
                           long & curr_df)
  {
    using Frame = graph_utils_detail::Cut_Frame<GT>;
    using graph_utils_detail::next_cut_child;
    using graph_utils_detail::visit_cut;

    Frame * f = visit_cut(g, frames, p, a, curr_df); // the top one
    while (true)
      {
        if (auto tgt = next_cut_child(*f))
          { // the iterator of f stays on the arc to tgt, as in a recursion
            f = visit_cut(g, frames, tgt, f->it.get_current_arc_ne(), curr_df);
            continue;
          }

        auto child = f->p;
        const long child_low = f->low;
        if (f->p_is_cut_node)
          {
            NODE_BITS(child).set_bit(Cut, true);
            list.append(child);
          }
        frames.pop();
        if (frames.is_empty())
          return;

        f = &frames.top(); // the node from which child was visited
        if (child_low < f->low)
          f->low = child_low;

        if (child_low >= df<GT>(f->p) and df<GT>(child) != 0)
          f->p_is_cut_node = true;

        f->next_arc(); // past the arc to child
      }
  }

  /** @brief Special marker for arcs connecting a cut node to a non-cut block.
   *
   * Used by paint_subgraphs()/map_cut_graph().
   */
  constexpr long Cross_Arc = -1;

  /// @brief Return `true` if the arc is marked as a cross-arc by paint_subgraphs().
  template <AlephGraph GT> inline static 
  bool is_a_cross_arc(typename GT::Arc * a) 
  {
    return ARC_COUNTER(a) == Cross_Arc; 
  }

  /// @brief Return `true` if the node is marked as an articulation point.
  template <AlephGraph GT> inline static 
  bool is_a_cut_node(typename GT::Node * p)
  {
    return NODE_BITS(p).get_bit(Cut);
  }

  /// @brief Return `true` if the arc is marked as a cut-arc (between cut nodes).
  template <AlephGraph GT> inline static 
  bool is_an_cut_arc(typename GT::Arc * a)
  {
    return ARC_BITS(a).get_bit(Cut);
  }

  /// @brief Return `true` if the node has a positive color.
  template <AlephGraph GT> inline static 
  bool is_node_painted(typename GT::Node * p)
  {
    return NODE_COUNTER(p) > 0;
  }

  /// @brief Return `true` if the arc has a positive color.
  template <AlephGraph GT> inline static 
  bool is_arc_painted(typename GT::Arc * arc)
  {
    return ARC_COUNTER(arc) > 0;
  }

  /// @brief Set the node color (stored in `NODE_COUNTER`).
  template <AlephGraph GT> inline static 
  void paint_node(typename GT::Node * p, const long & color)
  {
    NODE_COUNTER(p) = color;
  }

  /// @brief Set the arc color (stored in `ARC_COUNTER`).
  template <AlephGraph GT> inline static 
  void paint_arc(typename GT::Arc * a, const long & color)
  {
    ARC_COUNTER(a) = color;
  }

  /// @brief Return the node color (stored in `NODE_COUNTER`).
  template <AlephGraph GT> inline static 
  const long & get_color(typename GT::Node * p)
  {
    return NODE_COUNTER(p);
  }

  /// @brief Return the arc color (stored in `ARC_COUNTER`).
  template <AlephGraph GT> inline static 
  const long & get_color(typename GT::Arc * a)
  {
    return ARC_COUNTER(a);
  }

  namespace graph_utils_detail
  {
    /// The next arc of a node of a block being painted
    template <class GT>
    struct Paint_Frame
    {
      typename GT::Node_Arc_Iterator it;

      [[gnu::always_inline]] ALEPH_FLATTEN
      Paint_Frame(const GT & g, typename GT::Node * n) : it(g.get_arc_it(n)) {}

      [[gnu::always_inline]] ALEPH_FLATTEN
      void next_arc() noexcept(noexcept(it.next_ne())) { it.next_ne(); }

      // Moves the iterator to the next arc that goes to a node that is not
      // a cut node and was not painted, and paints both; gives that node,
      // or nullptr when the arcs are done
      [[gnu::always_inline]] ALEPH_FLATTEN
      typename GT::Node * next_to_paint(const long color) noexcept(noexcept(it.next_ne()))
      {
        for (; it.has_curr(); it.next_ne())
          {
            auto arc = it.get_current_arc_ne();
            if (is_arc_painted <GT> (arc))
              continue;

            auto tgt = it.get_tgt_node_ne();
            if (is_a_cut_node <GT> (tgt))
              continue;

            paint_arc <GT> (arc, color);
            if (is_node_painted <GT> (tgt))
              continue;

            paint_node <GT> (tgt, color);
            return tgt;
          }
        return nullptr;
      }
    };
  } // namespace graph_utils_detail

  /** @brief Internal DFS that paints a non-cut block with `current_color`.
   *
   * A path can have as many nodes as the graph, too many for recursion, so
   * that the search keeps its own stack; the order of the visits is that
   * of a recursion.
   */
  template <AlephGraph GT> inline static
  void __paint_subgraph(const GT & g,
                        Dfs_Stack<graph_utils_detail::Paint_Frame<GT>> & frames,
                        typename GT::Node * p, long current_color)
  {
    assert(not is_a_cut_node <GT> (p));

    if (is_node_painted <GT> (p)) 
      return; 

    paint_node <GT> (p, current_color);

    using Frame = graph_utils_detail::Paint_Frame<GT>;

    // The node being visited keeps its iterator in here until it visits a
    // node; then it waits in frames, where it goes on when it comes back
    Frame here(g, p);
    while (true)
      {
        if (auto tgt = here.next_to_paint(current_color))
          { // the iterator stays on the arc to tgt, as in a recursion
            frames.push(std::move(here));
            here = Frame(g, tgt);
            continue;
          }

        while (true) // back to the nodes that wait
          {
            if (frames.is_empty())
              return;

            Frame & f = frames.top();
            f.next_arc(); // past the arc to the node that was visited
            if (auto tgt = f.next_to_paint(current_color))
              {
                here = Frame(g, tgt);
                break;
              }
            frames.pop();
          }
      }
  }

  /** @brief Internal step that paints all blocks adjacent to a cut node. */
  template <AlephGraph GT> inline static
  void 
  __paint_from_cut_node(const GT & g,
                        Dfs_Stack<graph_utils_detail::Paint_Frame<GT>> & frames,
                        typename GT::Node * p, long & current_color)
  {
    assert(is_a_cut_node <GT> (p));

    // Paint each adjacent non-cut block with a new color.
    for (auto it = g.get_arc_it(p); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_current_arc_ne();

        assert(not is_arc_painted <GT> (arc));

        auto tgt_node = it.get_tgt_node_ne();
        if (is_a_cut_node <GT> (tgt_node)) // cut-to-cut arc
          {
            ARC_BITS(arc).set_bit(Cut, true);
            continue;
          }
        paint_arc<GT>(arc, Cross_Arc);
        if (is_node_painted<GT>(tgt_node))
          continue;

        __paint_subgraph(g, frames, tgt_node, current_color);

        ++current_color;

        assert(not is_arc_painted <GT> (arc));
      }
  }

  /** @brief Paint connected blocks around articulation points.
   *
   * Given a list of cut nodes (typically computed with compute_cut_nodes()),
   * paints with a distinct positive "color" each of the components that are
   * left without all the cut nodes and that were joined to one of the list.
   * The others keep color `0`, as a whole triangle, which has no cut nodes,
   * or a component apart without them. A biconnected block of several cut nodes
   * may be split among several colors: in the cycle 0-1-2-3 with a leaf at 0
   * and another at 2, the nodes 1 and 3 have different ones.
   *
   * Color storage:
   * - Node colors are stored in `NODE_COUNTER(node)`.
   * - Arc colors are stored in `ARC_COUNTER(arc)`.
   *
   * Special markers:
   * - Cut nodes keep color `0`.
   * - Cross arcs (cut → non-cut) are marked with `ARC_COUNTER(arc) == Cross_Arc`.
   * - Cut arcs (cut → cut) are marked by setting the `Cut` control bit on arcs.
   *
   * Return value:
   * - The first used color is `1`.
   * - The function returns the next unused color value (so valid colors are
   *   in the range `[1, return_value - 1]`).
   *
   * Protocol:
   * - The `Cut` bit on nodes must already mark cut nodes.
   * - Do not reset/alter node/arc control bits between computing cut nodes and
   *   calling this function.
   *
   * Side effects:
   * - Resets all node and arc counters (colors) to `0` before painting.
   *
   * @param[in] g Graph to paint.
   * @param[in] cut_node_list Cut nodes list (as returned by compute_cut_nodes()).
   * @return Next unused color id (one past the last used color).
   *
   * @ingroup Graphs
   * @see compute_cut_nodes(), map_subgraph(), map_cut_graph()
   */
  template <AlephGraph GT> inline long 
  paint_subgraphs(const GT & g, const DynList<typename GT::Node*> & cut_node_list)
  {
    g.reset_counter_nodes();
    g.reset_counter_arcs();
    long current_color = 1;

    Dfs_Stack<graph_utils_detail::Paint_Frame<GT>> frames;
    for (auto it = cut_node_list.get_it(); it.has_curr(); it.next_ne())
      __paint_from_cut_node(g, frames, it.get_curr(), current_color);

    return current_color;
  }

  /** @brief Internal step used by map_subgraph().
   *
   * Copies into `sg`, from `gsrc`, whose image is in `sg`, the arcs of the
   * given color not copied yet, with the nodes that they reach; the search
   * goes on from the target of each arc that it copies. A path can have as
   * many nodes as the graph, too many for recursion, so that the search
   * keeps its own stack; the order of the visits is that of a recursion.
   */
  template <AlephGraph GT> inline static
  void __map_subgraph(const GT & g, GT & sg, typename GT::Node * gsrc, 
                      const long color)
  {
    assert(get_color <GT> (gsrc) == color);

    // A node that waits for the one that the copy goes to, its image in
    // sg, and the next arc of it to look at
    struct Frame
    {
      typename GT::Node * tsrc;
      typename GT::Node_Arc_Iterator it;

      [[gnu::always_inline]] ALEPH_FLATTEN
      Frame(const GT & gr, typename GT::Node * n)
        : tsrc(mapped_node<GT>(n)), it(gr.get_arc_it(n)) {}

      [[gnu::always_inline]] ALEPH_FLATTEN
      void next_arc() noexcept(noexcept(it.next_ne())) { it.next_ne(); }

      // Moves the iterator to the next arc of the color that was not
      // copied, and gives it, or nullptr when the arcs are done
      [[gnu::always_inline]] ALEPH_FLATTEN
      typename GT::Arc * next_to_map(const long c) noexcept(noexcept(it.next_ne()))
      {
        for (; it.has_curr(); it.next_ne())
          {
            auto garc = it.get_current_arc_ne();
            if (get_color<GT>(garc) != c or IS_ARC_VISITED(garc, Build_Subtree))
              continue;

            return garc;
          }
        return nullptr;
      }
    };

    // The node being visited keeps its iterator in here until the copy
    // goes on from a target of it; then it waits in frames until the copy
    // comes back to it, and goes on in here, where the iterator can stay
    // in registers
    Dfs_Stack<Frame> frames;
    Frame here(g, gsrc);
    while (true)
      {
        // Traverse arcs and copy those with the requested color.
        auto garc = here.next_to_map(color);
        if (garc == nullptr)
          {
            if (frames.is_empty())
              return;

            here = std::move(frames.top()); // back to the node that waits
            frames.pop();
            here.next_arc(); // past the arc that was copied
            continue;
          }

        // the target before the mark, which the compiler takes for a
        // store that could change the iterator
        auto gtgt = here.it.get_tgt_node_ne();
        ARC_BITS(garc).set_bit(Build_Subtree, true);

        assert(get_color <GT> (gtgt) == color);

        typename GT::Node * ttgt = nullptr; // image of gtgt in sg
        if (IS_NODE_VISITED(gtgt, Build_Subtree))
          ttgt = mapped_node<GT> (gtgt);
        else
          {     // gtgt not in sg yet: copy & map it
            // insert_node() frees the node if it cannot take it
            ttgt = sg.insert_node(new typename GT::Node(gtgt));
            NODE_COOKIE(gtgt) = nullptr; // else it would compose with a former copy
            GT::map_nodes(gtgt, ttgt);
            NODE_BITS(gtgt).set_bit(Build_Subtree, true);
          }

        auto tarc = sg.insert_arc(here.tsrc, ttgt, garc->get_info());
        ARC_COOKIE(garc) = nullptr; // else it would compose with a former copy
        GT::map_arcs(garc, tarc);

        // the iterator stays on garc, as in a recursion
        frames.push(std::move(here));
        here = Frame(g, gtgt);
      }
  }

  /** @brief Extract a mapped subgraph containing a given color.
   *
   * Assumes `g` has been painted (e.g., via paint_subgraphs()) and extracts the
   * connected block whose nodes/arcs have the given positive `color`.
   *
   * Side effects:
   * - Resets the `Build_Subtree` control bit on all nodes and arcs.
   * - Uses the `Build_Subtree` control bit during extraction.
   * - Maps nodes and arcs between `g` and the returned subgraph via cookies.
   *
   * @param[in] g Painted graph.
   * @param[in] color Color value to extract.
   * @return A mapped subgraph containing only nodes/arcs with `color`.
   * @throw domain_error If `color` does not exist in `g`.
   * @throw bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   * @see paint_subgraphs(), compute_cut_nodes(), map_cut_graph()
   */
  template <AlephGraph GT>
  GT map_subgraph(const GT & g, const long color)
  {
    g.reset_bit_nodes(Build_Subtree);
    g.reset_bit_arcs(Build_Subtree);

    typename GT::Node * first = nullptr;
    for (auto it = g.get_node_it(); it.has_curr(); it.next_ne())
      if (get_color <GT> (it.get_current_node_ne()) == color)
        {
          first = it.get_current_node_ne();
          break;
        }

    ah_domain_error_if(first == nullptr)
      << "Color does not exist in the graph";

    GT sg;
    // insert_node() frees the node if it cannot take it
    auto tsrc = sg.insert_node(new typename GT::Node(first));
    NODE_COOKIE(first) = nullptr; // else it would compose with a former copy
    GT::map_nodes(first, tsrc);
    NODE_BITS(first).set_bit(Build_Subtree, true);

    __map_subgraph(g, sg, first, color);
  
    return sg;
  }

  /** @brief Extract the cut graph and cross-arc list.
   *
   * Requires a graph previously processed by:
   * - compute_cut_nodes(): marks cut nodes with the `Cut` bit
   * - paint_subgraphs(): paints blocks and marks cross/cut arcs
   *
   * The returned cut graph contains:
   * - all cut nodes
   * - all cut arcs (arcs between cut nodes; marked with the `Cut` bit on arcs)
   *
   * Cross arcs (cut → non-cut) are returned separately in `cross_arc_list`.
   *
   * @param[in] g Painted graph.
   * @param[in] cut_node_list Cut nodes list.
   * @return `{cut_graph, cross_arc_list}`.
   * @throw bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   * @see map_subgraph(), compute_cut_nodes(), paint_subgraphs()
   */
  template <AlephGraph GT>
  std::tuple<GT, DynList<typename GT::Arc*>>
  map_cut_graph(const GT & g, const DynList<typename GT::Node*> & cut_node_list)
  {
    GT cut_graph;
    DynList<typename GT::Arc*> cross_arc_list;

    for (auto it = cut_node_list.get_it(); it.has_curr(); it.next_ne())
      {
        auto gp = it.get_curr();

        assert(is_a_cut_node <GT> (gp));

        // insert_node() frees the node if it cannot take it
        auto tp = cut_graph.insert_node(new typename GT::Node(gp));
        NODE_COOKIE(gp) = nullptr; // else it would compose with a former copy
        GT::map_nodes(gp, tp);
      }

    // cut_graph contains cut-to-cut arcs; cross_arc_list collects cut-to-noncut arcs.
    for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
      {
        auto garc = it.get_current_arc_ne();
        if (is_a_cross_arc <GT> (garc))
          {
            cross_arc_list.append(garc); 
            continue;
          }

        if (not is_an_cut_arc <GT> (garc)) 
          continue;

        auto src = mapped_node<GT>(g.get_src_node(garc));
        auto tgt = mapped_node<GT>(g.get_tgt_node(garc));

        assert(src != nullptr and tgt != nullptr);

        auto arc = cut_graph.insert_arc(src, tgt, garc->get_info());
        ARC_COOKIE(garc) = nullptr; // else it would compose with a former copy
        GT::map_arcs(garc, arc);
      }

    // moved, so that the nodes and arcs that g maps to are those returned
    return { std::move(cut_graph), std::move(cross_arc_list) };
  }


  /** @brief Comparison functor for arc weights/distances.
   *
   * Commonly used by algorithms such as Dijkstra/Prim together with heaps.
   *
   * @tparam GT Graph type.
   * @tparam Distance Distance accessor functor.
   *
   * @ingroup Graphs
   */
  template <class GT, class Distance> 
  struct Distance_Compare
  {
    Distance dist;

    Distance_Compare(Distance __dist = Distance()) : dist(__dist) { /* empty */ }

    bool operator () (typename GT::Arc * a1, typename GT::Arc * a2) const
    {
      return dist(a1) < dist(a2);
    }
  };


  /** @brief Compute the transpose (arc-reversed) digraph.
   *
   * Builds a new digraph containing the same nodes as `g` and every arc
   * reversed.
   *
   * The result is of the type `GT`, and it is directed also if that is a
   * type of graph, as `List_Graph`, with a digraph behind it, or a graph that
   * set_digraph() says to be one: each node has in its list only the arcs
   * that leave it.
   *
   * Side effects:
   * - Resets all node and arc control attributes via `g.reset_nodes()` and
   *   `g.reset_arcs()`.
   * - Maps nodes and arcs between `g` and the returned digraph via cookies.
   *
   * @param[in] g Input digraph.
   * @return The transposed digraph, mapped to `g`.
   * @throw domain_error If `g` is not a digraph.
   * @throw bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   */
  template <AlephGraph GT> 
  GT invert_digraph(const GT & g)
  {
    ah_domain_error_unless(g.is_digraph())
      << "invert_digraph() requires a digraph (or a graph temporarily treated as a digraph)";

    g.reset_nodes();
    g.reset_arcs();
    GT gi;
    gi.set_digraph(true);  // GT may be the base of a digraph

    // Copy all nodes first so isolated vertices are preserved.
    for (auto it = g.get_node_it(); it.has_curr(); it.next_ne())
      {
        auto gp = it.get_curr();
        auto ip = insert_copy_of_node(gi, gp);
        GT::map_nodes(gp, ip);
      }

    for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
      {
        auto arc   = it.get_curr();

        auto ssrc = g.get_src_node(arc);
        auto stgt = g.get_tgt_node(arc);

        auto rsrc = mapped_node<GT>(ssrc);
        auto rtgt = mapped_node<GT>(stgt);

        assert(rsrc != nullptr and rtgt != nullptr);

        typename GT::Arc * ai = gi.insert_arc(rtgt, rsrc, arc->get_info());
        GT::map_arcs(arc, ai);
      }

    assert(g.get_num_arcs() == gi.get_num_arcs() and 
           g.get_num_nodes() == gi.get_num_nodes());

    return gi;
  }


  /** @brief Functor for computing the transposed digraph, filtering arcs.
   *
   * Produces the transpose of `g`, including only arcs that satisfy the filter
   * `SA`.
   *
   * Nodes are always preserved (including isolated nodes).
   *
   * The attributes of the nodes and of the arcs are reset, and the nodes
   * mapped, before the filter is asked, as invert_digraph() says: a filter
   * must not read a control bit, a counter or a cookie. The type of the
   * result is as there too.
   *
   * @ingroup Graphs
   */
  template <AlephGraph GT, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
  class Invert_Digraph
  {
    SA sa;

  public:

    /// Construct a functor using the arc filter `__sa`.
    Invert_Digraph(SA __sa) : sa(__sa) { /* empty */ }

    /** @brief Compute the transposed graph.
     *
     * @param[in] g Input digraph.
     * @return The transposed digraph, mapped to `g`.
     * @throw domain_error If `g` is not a digraph.
     * @throw bad_alloc If there is not enough memory.
     */
    GT operator () (const GT & g) const
    {
      ah_domain_error_unless(g.is_digraph())
        << "Invert_Digraph requires a digraph (or a graph temporarily treated as a digraph)";

      g.reset_nodes();
      g.reset_arcs();
      GT gi;
      gi.set_digraph(true);  // GT may be the base of a digraph

      // Copy all nodes first so isolated vertices are preserved.
      for (auto it = g.get_node_it(); it.has_curr(); it.next_ne())
        {
          auto gp = it.get_curr();
          auto ip = insert_copy_of_node(gi, gp);
          GT::map_nodes(gp, ip);
        }

      for (Arc_Iterator<GT, SA> it(g, sa); it.has_curr(); it.next_ne())
        {
          auto arc  = it.get_curr();

          auto ssrc = g.get_src_node(arc);
          auto stgt = g.get_tgt_node(arc);

          auto rsrc = mapped_node<GT>(ssrc);
          auto rtgt = mapped_node<GT>(stgt);

          assert(rsrc != nullptr and rtgt != nullptr);

          typename GT::Arc * ai = gi.insert_arc(rtgt, rsrc, arc->get_info());
          GT::map_arcs(arc, ai);
        }

      assert(g.get_num_nodes() == gi.get_num_nodes());

      return gi;
    }
  };

  /** @brief Default distance accessor for arc weights.
   *
   * Reads the arc "distance" directly from `arc->get_info()`.
   *
   * @note Intended for numeric arc info types.
   *
   * @ingroup Graphs
   */
  template <class GT>
  class Dft_Dist
  {
  public:

    typedef typename GT::Arc_Type Distance_Type;

    static const Distance_Type Zero_Distance;

    static const Distance_Type Max_Distance;

    Distance_Type & operator () (typename GT::Arc * a) const
    {
      return a->get_info();
    }

    Distance_Type & operator () (typename GT::Arc * a, typename GT::Node*) const
    {
      return a->get_info();
    }

    static void set_zero(typename GT::Arc * a) { a->get_info() = 0; }
  };

  template <class GT>
  const typename Dft_Dist<GT>::Distance_Type Dft_Dist<GT>::Max_Distance =
    std::numeric_limits<typename Dft_Dist<GT>::Distance_Type>::max();

  template <class GT>
  const typename Dft_Dist<GT>::Distance_Type Dft_Dist<GT>::Zero_Distance =
    typename Dft_Dist<GT>::Distance_Type{};
  

  /** @brief Helper to find the spanning tree arc between two nodes in a multigraph.
   *
   * When there are parallel arcs between two nodes, this function searches
   * for the arc that is marked as part of the spanning tree.
   *
   * @param[in] g The graph
   * @param[in] src Source node
   * @param[in] tgt Target node
   * @param[in] sa Arc filter (default: Dft_Show_Arc<GT>)
   * @return Pointer to the spanning tree arc, or nullptr if not found
   * @throw anything that sa throws
   */
  template <AlephGraph GT, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
  typename GT::Arc *
  search_spanning_tree_arc(const GT & g,
                           typename GT::Node *src, typename GT::Node *tgt,
                           SA sa = SA()) noexcept(nothrow_arc_filter_v<GT, SA>)
  {
    assert(src != nullptr and tgt != nullptr);

    // For efficiency, iterate over the node with fewer arcs
    if (not g.is_digraph() and tgt->num_arcs < src->num_arcs)
      std::swap(tgt, src);

    typename GT::Arc * first_match = nullptr;
    for (Node_Arc_Iterator<GT, SA> it(src, sa); it.has_curr(); it.next_ne())
      {
        if (it.get_tgt_node_ne() != tgt)
          continue;

        auto arc = it.get_current_arc_ne();
        // Prefer arc marked as spanning tree
        if (IS_ARC_VISITED(arc, Aleph::Spanning_Tree))
          return arc;

        // Keep first match as fallback
        if (first_match == nullptr)
          first_match = arc;
      }

    return first_match; // Return first match if no spanning tree arc found
  }

  /** @brief Extracts a shortest path from a graph painted by a shortest
      paths algorithm.

      Follows the node cookies, which point to the parent of each node in
      the painted tree, from `end` back to `s`.

      @param[in] s Start node of the painted tree.
      @param[in] end Destination node of the path.
      @param[out] path Path where the shortest path is stored.
      @param[in] distance Distance functor that gives the weight of each
                 arc; it should be the one the tree was painted with.
      @return The total cost of the path.
      @throw std::invalid_argument If `s` or `end` is null.
      @throw std::domain_error If the cookies do not lead from `end` to `s`.
             They may go round a cycle: with floating weights, the rounding
             of a cycle of cost zero, as that of 0.4 and -0.4, may take it
             below zero, and Bellman-Ford then gives parents that make it.
      @throw std::bad_alloc If there is not enough memory.
  */
  template <AlephGraph GT, ArcDistance<GT> Distance = Dft_Dist<GT>>
  typename Distance::Distance_Type
  get_min_path(typename GT::Node * s, typename GT::Node * end, Path<GT> & path,
               Distance distance = Distance())
  {
    using Distance_Type = typename Distance::Distance_Type;

    ah_invalid_argument_if(s == nullptr or end == nullptr)
      << "get_min_path(): s and end must be non-null";

    Distance_Type dist{};
    path.empty();

    if (s == end)
      {
        path.init(end);
        return dist;
      }

    // Build path from end to start following cookies, collecting arcs
    DynList<std::pair<typename GT::Node*, typename GT::Arc*>> node_arc_list;

    const size_t n = path.get_graph().get_num_nodes();
    size_t steps = 0;
    auto curr = end;
    while (curr != s)
      {
        ah_domain_error_if(++steps == n) // a path has at most n - 1 arcs
          << "get_min_path(): the cookies make a cycle";
        auto prev = static_cast<typename GT::Node *>(NODE_COOKIE(curr));
        ah_domain_error_if(prev == nullptr)
          << "get_min_path(): broken cookie chain (nullptr)";

        // Find the spanning tree arc between prev and curr
        auto arc = search_spanning_tree_arc<GT>(path.get_graph(), prev, curr);
        ah_domain_error_if(arc == nullptr)
          << "get_min_path(): no arc connecting nodes in path";

        node_arc_list.insert(std::make_pair(curr, arc));
        curr = prev;
      }

    // Now build path from start to end. The cost is added from the start
    // too, so that each partial sum is the distance of a node of the path:
    // with negative weights, a sum from the end could overflow although
    // every distance fits.
    path.init(s);
    for (auto it = node_arc_list.get_it(); it.has_curr(); it.next())
      {
        auto & [node, arc] = it.get_curr();
        (void)node; // suppress warning
        path.append(arc);
        dist += distance(arc);
      }

    return dist;
  }

  /** @brief Compute the total cost (sum of arc weights) of a graph.
   *
   * Iterates over all arcs of a graph (filtered by `SA`) and sums their
   * distance/weight using the `Distance` accessor.
   *
   * Two usage patterns:
   * - Call `total_cost(g)` / `operator()(g)` to compute the sum for a whole graph.
   * - Use `operator()(arc)` as an accumulator with traversal utilities such as
   *   `traverse_arcs()`, then read the result via value().
   *
   * @tparam GT Graph type.
   * @tparam Distance Distance accessor (defaults to Dft_Dist).
   * @tparam SA Arc filter for Arc_Iterator.
   *
   * @ingroup Graphs
   */
  template <AlephGraph GT, 
            ArcDistance<GT> Distance = Dft_Dist<GT>, 
            ArcFilter<GT> SA       = Dft_Show_Arc<GT>>
  class Total_Cost
  {
    Distance dist;
    SA       sa;
    typename Distance::Distance_Type sum{};

  public:

    Total_Cost(Distance __dist = Distance(), SA __sa = SA()) 
      : dist(__dist), sa(__sa)
    {
      // empty
    }

    /// Compute the total cost
    typename Distance::Distance_Type total_cost(GT & g)
    {
      sum = typename Distance::Distance_Type{};

      // Traverse all arcs and sum their weights
      for (Arc_Iterator <GT, SA> it(g, sa); it.has_curr(); it.next_ne())
        sum += dist(it.get_current_arc_ne());

      return sum;
    }

    /// @brief See `total_cost`.
    typename Distance::Distance_Type operator () (GT & g)
    {
      return total_cost (g);
    }

    /// Reset the internal accumulator used by `operator()(Arc*)`.
    void reset() noexcept
    {
      sum = typename Distance::Distance_Type{};
    }

    /// Return the accumulated value (after using `operator()(Arc*)`).
    typename Distance::Distance_Type value() const noexcept
    {
      return sum;
    }

    bool operator () (typename GT::Arc * a)
    {
      if (not sa(a))
        return true; // skip but keep traversing

      sum += dist(a);
      return true; // keep traversing
    }
  };



} // end namespace Aleph

# endif // TPL_GRAPH_UTILS_H
