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

/** @file tpl_maxflow.H
 *  @brief Advanced maximum flow algorithms.
 *
 *  This file provides advanced algorithms for the maximum flow problem,
 *  complementing the basic algorithms in tpl_net.H.
 *
 *  ## Algorithms Included
 *
 *  ### Dinic's Algorithm
 *  - **Complexity**: O(V²E) for general graphs, O(E√V) for unit capacity
 *  - **Best for**: Dense graphs, unit capacity networks
 *  - Uses level graphs and blocking flows for efficiency
 *
 *  ### Capacity Scaling
 *  - **Complexity**: O(E² log U) where U is max capacity
 *  - **Best for**: Networks with large capacity values
 *  - Uses scaling phases to reduce augmenting path searches
 *
 *  ### Flow Decomposition
 *  - Decomposes a flow into s-t paths and cycles
 *  - Useful for routing, analysis, and visualization
 *
 *  ## Usage Example
 *
 *  ```cpp
 *  #include <tpl_maxflow.H>
 *
 *  Net_Graph<> net;
 *  // ... build network ...
 *
 *  // Using Dinic's algorithm
 *  auto flow = dinic_maximum_flow(net);
 *
 *  // Using Capacity Scaling
 *  auto flow = capacity_scaling_maximum_flow(net);
 *
 *  // Decompose the flow
 *  auto [paths, cycles] = decompose_flow(net);
 *  for (const auto& path : paths)
 *    std::cout << "Path with flow " << path.flow << "\n";
 *  ```
 *
 *  @see tpl_net.H Basic network flow structures and algorithms
 *  @see tpl_netcost.H Minimum cost flow algorithms
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_MAXFLOW_H
#define TPL_MAXFLOW_H

#include <ah-graph-concepts.H>

#include <cassert>
#include <cstdint>
#include <limits>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <algorithm>
#include <tpl_array.H>
#include <tpl_dynListQueue.H>
#include <tpl_net.H>
#include <tpl_dynDlist.H>
#include <ah-errors.H>
#include <cookie_guard.H>

namespace Aleph {
//==============================================================================
// DINIC'S ALGORITHM
//==============================================================================

/** @brief Level information for Dinic's algorithm.
 *
 *  Stores the BFS level (distance from source) for each node.
 *  Used to construct level graphs for blocking flow computation.
 *
 *  @ingroup Networks
 */
template <typename Flow_Type>
struct Dinic_Node_Info
{
  long level = -1;         ///< BFS level from source (-1 = unreachable)
  bool blocked = false;    ///< Whether the node is blocked in the current phase
  size_t current_arc = 0;  ///< Current arc index for current-arc optimization

  void reset() noexcept
  {
    level = -1;
    blocked = false;
    current_arc = 0;
  }
};

/** @brief Access the node level in Dinic's algorithm.
 *
 *  Retrieves a reference to the level field stored in the node's cookie.
 *
 *  @tparam Net Network type.
 *  @param p Pointer to network node.
 *  @return Reference to the level value.
 *  @throws none
 *  @note Complexity: O(1)
 *  @note Thread safety: Not thread-safe if multiple threads access the same node's cookie.
 *  @note Exception safety: noexcept
 *  @ingroup Networks
 */
template <class Net>
inline long &dinic_level(typename Net::Node *p) noexcept
{
  assert(NODE_COOKIE(p) != nullptr &&
         "NODE_COOKIE not initialized; call dinic_maximum_flow() instead");
  return static_cast<Dinic_Node_Info<typename Net::Flow_Type> *>(NODE_COOKIE(p))->level;
}

/** @brief Check if a node is blocked in Dinic's algorithm.
 *
 *  Retrieves a reference to the blocked flag stored in the node's cookie.
 *
 *  @tparam Net Network type.
 *  @param p Pointer to network node.
 *  @return Reference to a blocked flag.
 *  @throws none
 *  @note Complexity: O(1)
 *  @note Thread safety: Not thread-safe if multiple threads access the same node's cookie.
 *  @note Exception safety: noexcept
 *  @ingroup Networks
 */
template <class Net>
inline bool &dinic_blocked(typename Net::Node *p) noexcept
{
  assert(NODE_COOKIE(p) != nullptr &&
         "NODE_COOKIE not initialized; call dinic_maximum_flow() instead");
  return static_cast<Dinic_Node_Info<typename Net::Flow_Type> *>(NODE_COOKIE(p))->blocked;
}

/** @brief Access the current arc index in Dinic's algorithm.
 *
 *  Retrieves a reference to the current_arc field stored in the node's cookie.
 *  Used for the current-arc optimization in the iterative blocking flow.
 *
 *  @tparam Net Network type.
 *  @param p Pointer to network node.
 *  @return Reference to the current arc index.
 *  @note Complexity: O(1)
 *  @ingroup Networks
 */
template <class Net>
inline size_t &dinic_current_arc(typename Net::Node *p) noexcept
{
  assert(NODE_COOKIE(p) != nullptr &&
         "NODE_COOKIE not initialized; call dinic_maximum_flow() instead");
  return static_cast<Dinic_Node_Info<typename Net::Flow_Type> *>(NODE_COOKIE(p))->current_arc;
}

/** @brief Check if a node's cookie is properly initialized for Dinic's algorithm.
 *
 *  Validates that NODE_COOKIE points to a valid Dinic_Node_Info structure.
 *
 *  @tparam Net Network type.
 *  @param p Pointer to network node.
 *  @return true if the cookie is valid, false otherwise.
 *  @throws none
 *  @note Complexity: O(1)
 *  @note Thread safety: Thread-safe for read-only access.
 *  @note Exception safety: noexcept
 *  @ingroup Networks
 */
template <class Net>
inline bool is_dinic_cookie_valid(typename Net::Node *p) noexcept
{
  return NODE_COOKIE(p) != nullptr;
}

/** @brief Build level graph using BFS from source.
 *
 *  Assigns levels to nodes based on the shortest path distance from the source
 *  in the residual network. Only considers edges with positive residual
 *  capacity.
 *
 *  @tparam Net Network type.
 *  @param net Flow network.
 *  @param source Source node.
 *  @param sink Sink node.
 *  @return true if sink is reachable, false otherwise.
 *  @throws std::bad_alloc if memory allocation for the queue fails.
 *  @note Complexity: O(E) where E is the number of edges.
 *  @note Thread safety: Not thread-safe. Modifies node cookies.
 *  @note Exception safety: Basic guarantee.
 *
 *  @ingroup Networks
 */
template <class Net>
bool build_level_graph(Net &net, typename Net::Node *source, typename Net::Node *sink)
{
  using Node = typename Net::Node;
  using Flow_Type = typename Net::Flow_Type;

  // Validate NODE_COOKIE and reset all levels in a single pass
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      auto p = it.get_curr_ne();
      assert(is_dinic_cookie_valid<Net>(p) &&
             "NODE_COOKIE not initialized for Dinic's algorithm. "
             "Call dinic_maximum_flow() instead of build_level_graph() directly, "
             "or initialize Dinic_Node_Info for all nodes before calling.");
      dinic_level<Net>(p) = -1;
      dinic_blocked<Net>(p) = false;
      dinic_current_arc<Net>(p) = 0;
    }

  // BFS from source
  DynListQueue<Node *> queue;
  dinic_level<Net>(source) = 0;
  queue.put(source);

  while (not queue.is_empty())
    {
      Node *curr = queue.front();
      queue.get();

      // Explore all adjacent arcs
      for (typename Net::Node_Arc_Iterator it(curr); it.has_curr(); it.next_ne())
        {
          auto arc = it.get_curr_ne();
          auto next = net.get_connected_node(arc, curr);

          // Skip if already visited
          if (dinic_level<Net>(next) >= 0)
            continue;

          // Check residual capacity
          Flow_Type residual;
          if (net.get_src_node(arc) == curr)
            residual = arc->cap - arc->flow;  // Forward edge
          else
            residual = arc->flow;  // Backward edge

          if (residual > Flow_Type{0})
            {
              dinic_level<Net>(next) = dinic_level<Net>(curr) + 1;
              queue.put(next);
            }
        }
    }

  return dinic_level<Net>(sink) >= 0;
}

/** @brief Find all blocking flows using iterative DFS with current-arc optimization.
 *
 *  Uses an explicit stack and per-node current-arc indices to find all
 *  augmenting paths in the level graph without re-examining dead arcs.
 *  After each augmentation, retreats to the node before the bottleneck
 *  arc and continues scanning from its current-arc position.
 *
 *  @tparam Net Network type.
 *  @param net Flow network.
 *  @param source Source node.
 *  @param sink Sink node.
 *  @return Total blocking flow pushed.
 *  @note Complexity: O(VE) per blocking flow phase.
 *  @note Thread safety: Not thread-safe. Modifies arc flows and node cookies.
 *  @ingroup Networks
 */
template <class Net>
typename Net::Flow_Type dinic_blocking_flow(Net &net, typename Net::Node *source,
                                            typename Net::Node *sink)
{
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;
  using Flow_Type = typename Net::Flow_Type;

  const size_t n = net.vsize();

  // Path stack: stack[0]=source, ..., stack[depth-1]=current node
  // path_arcs[i] = arc from stack[i] to stack[i+1]
  // path_fwd[i]  = true if path_arcs[i] is a forward arc
  auto stack = Array<Node *>::create(n);
  auto path_arcs = Array<Arc *>::create(n);
  auto path_fwd = Array<char>::create(n);  // char instead of bool for safety

  stack(0) = source;
  size_t depth = 1;
  Flow_Type total_flow{0};

  while (depth > 0)
    {
      Node *curr = stack(depth - 1);

      if (curr == sink)
        {
          // Augmenting path found — compute bottleneck
          Flow_Type bottleneck = std::numeric_limits<Flow_Type>::max();
          size_t bottleneck_pos = 0;
          for (size_t i = 0; i + 1 < depth; ++i)
            {
              Flow_Type res =
                path_fwd(i) ? (path_arcs(i)->cap - path_arcs(i)->flow) : path_arcs(i)->flow;
              if (res < bottleneck)
                {
                  bottleneck = res;
                  bottleneck_pos = i;
                }
            }

          // Augment flow along the path; a floating flow that rounding
          // leaves next to the capacity or to zero is set to it
          for (size_t i = 0; i + 1 < depth; ++i)
            {
              if (path_fwd(i))
                net_detail::add_flow(path_arcs(i), bottleneck);
              else
                net_detail::subtract_flow(path_arcs(i), bottleneck);
            }

          total_flow += bottleneck;

          // Retreat to the node whose outgoing arc was the bottleneck.
          // That arc is now saturated, so this node will advance its
          // current_arc past it on the next iteration.
          depth = bottleneck_pos + 1;
          continue;
        }

      // Try to advance from curr using its current-arc index
      size_t &ca = dinic_current_arc<Net>(curr);
      bool advanced = false;

      while (ca < curr->num_arcs)
        {
          Arc *arc = static_cast<Arc *>(curr->arc_array[ca]);
          Node *next = net.get_connected_node(arc, curr);

          // Only follow edges to the next level
          if (dinic_level<Net>(next) != dinic_level<Net>(curr) + 1)
            {
              ++ca;
              continue;
            }

          // Skip blocked nodes (all their arcs are exhausted)
          if (dinic_blocked<Net>(next))
            {
              ++ca;
              continue;
            }

          // Check residual capacity. An arc of infinite capacity that
          // carries an infinite flow has inf - inf, NaN, which is no
          // residual: compared as residual <= 0, it went on taking the
          // same path forever
          const bool is_forward = (net.get_src_node(arc) == curr);
          Flow_Type residual = is_forward ? (arc->cap - arc->flow) : arc->flow;

          if (not (residual > Flow_Type{0}))
            {
              ++ca;
              continue;
            }

          // Valid arc — push next onto the path
          path_arcs(depth - 1) = arc;
          path_fwd(depth - 1) = is_forward ? 1 : 0;
          stack(depth) = next;
          ++depth;
          advanced = true;
          break;
        }

      if (not advanced)
        {
          // Dead end — block this node and retreat
          dinic_blocked<Net>(curr) = true;
          --depth;
        }
    }

  return total_flow;
}

/** @brief Compute maximum flow using Dinic's algorithm.
 *
 *  Dinic's algorithm computes maximum flow by repeatedly:
 *  1. Building a level graph using BFS
 *  2. Finding blocking flows using iterative DFS with current-arc optimization
 *
 *  This is more efficient than Ford-Fulkerson for dense graphs.
 *
 *  With a floating flow, the residues of rounding that the blocking
 *  flows leave go back at the end, as those of the augmenting paths (see
 *  net_detail::return_dust()): every node keeps its flow within the
 *  tolerance of check_node(), so that the network simplex takes the flow.
 *  An arc of infinite capacity takes flow as any other; a path from the
 *  source to the sink of arcs of infinite capacity makes the maximum
 *  flow infinite, and the function returns it, as the augmenting paths
 *  and the preflows do.
 *
 *  ## Complexity
 *  - General graphs: O(V²E)
 *  - Unit capacity graphs: O(E√V)
 *  - Bipartite matching: O(E√V)
 *
 *  ## Algorithm Steps
 *  1. Build level graph from source using BFS
 *  2. While sink is reachable in level graph:
 *     a. Find blocking flow using DFS
 *     b. Augment flow along blocking paths
 *     c. Rebuild level graph
 *
 *  @tparam Net Network type (must be Net_Graph or compatible).
 *  @param net Flow network with source and sink.
 *  @return Maximum flow value.
 *
 *  @throws domain_error If network is not single source/sink.
 *  @throws std::bad_alloc If memory allocation fails during algorithm execution.
 *  @note Complexity: O(V²E) for general graphs, O(E√V) for unit capacity graphs.
 *  @note Thread safety: Not thread-safe. Modifies network state and node cookies.
 *  @note Exception safety: Basic guarantee. Network may be partially modified.
 *
 *  @par Example
 *  ```cpp
 *  Net_Graph<> net;
 *  // ... build network ...
 *  auto max_flow = dinic_maximum_flow(net);
 *  ```
 *
 *  @see ford_fulkerson_maximum_flow
 *  @see edmonds_karp_maximum_flow
 *  @ingroup Networks
 */
template <FlowNetwork Net>
typename Net::Flow_Type dinic_maximum_flow(Net &net)
{
  using Node = typename Net::Node;
  using Flow_Type = typename Net::Flow_Type;

  ah_domain_error_if(not (net.is_single_source() and net.is_single_sink()))
    << "Network must have single source and single sink";

  Node *source = net.get_source();
  Node *sink = net.get_sink();

  if (source == sink)
    return Flow_Type{0};

  // Allocate node info first so it outlives cookie_saver.
  // C++ destroys locals in reverse order: cookie_saver restores
  // original cookies before node_info storage is freed.
  auto node_info = Array<Dinic_Node_Info<Flow_Type>>::create(net.vsize());
  Cookie_Saver<Net> cookie_saver(net, true, false);  // save nodes only
  size_t idx = 0;
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne(), ++idx)
    NODE_COOKIE(it.get_curr_ne()) = &node_info(idx);

  // Main loop: build level graph and find blocking flows
  while (build_level_graph(net, source, sink))
    (void) dinic_blocking_flow(net, source, sink);

  // The residues of rounding that the blocking flows leave go back, as
  // those of the augmenting paths, as a node that received 5.6e-17 and
  // sent nothing
  net_detail::return_dust(net, source, sink);

  // Cookie_Saver destructor will restore original NODE_COOKIE values
  return net.flow_value();  // with the flow that the network had
}

/** @brief Functor wrapper for Dinic's algorithm.
 *  @ingroup Networks
 */
template <FlowNetwork Net>
struct Dinic_Maximum_Flow
{
  /** @brief Invoke Dinic's maximum flow algorithm on the given network.
   *
   *  This functor provides a convenient way to call dinic_maximum_flow
   *  as a function object, useful for passing to algorithms or storing
   *  in containers.
   *
   *  @param[in] net Flow network with a single source and sink.
   *  @return Maximum flow value of type typename Net::Flow_Type.
   *  @throws domain_error If network is not single source/sink.
   *  @throws std::bad_alloc If memory allocation fails during algorithm execution.
   *  @note Complexity: O(V²E) for general graphs, O(E√V) for unit capacity graphs.
   *  @note Thread safety: Not thread-safe. Modifies network state and node cookies.
   *  @note Exception safety: Basic guarantee. Network may be partially modified.
   */
  typename Net::Flow_Type operator () (Net &net) const
  {
    return dinic_maximum_flow(net);
  }
};

//==============================================================================
// CAPACITY SCALING
//==============================================================================

/** @brief Compute maximum flow using capacity scaling.
 *
 *  Capacity scaling improves augmenting path algorithms by only considering
 *  edges with "significant" residual capacity in each phase. This reduces
 *  the number of augmenting paths found.
 *
 *  With a floating flow, the residues of rounding that the paths leave go
 *  back at the end (see net_detail::return_dust()): every node keeps its
 *  flow within the tolerance of check_node(), so that the network simplex
 *  takes the flow. An infinite capacity gives no scale, and Δ starts from
 *  the largest finite one, or from 1 if there is none; the arc takes flow
 *  in every phase, and a path from the source to the sink of arcs of
 *  infinite capacity makes the maximum flow infinite, which the function
 *  returns, as the augmenting paths and the preflows do.
 *
 *  ## Algorithm
 *  1. Start with Δ = largest power of 2 ≤ max finite capacity
 *  2. While Δ ≥ 1:
 *     a. Find augmenting paths using only edges with residual ≥ Δ
 *     b. Augment flow along these paths
 *     c. Δ = Δ / 2
 *
 *  ## Complexity
 *  O(E² log U) where U is the maximum capacity.
 *
 *  @tparam Net Network type.
 *  @param net Flow network.
 *  @return Maximum flow value.
 *
 *  @throws domain_error If network is not single source/sink.
 *  @throws std::bad_alloc If memory allocation fails during algorithm execution.
 *  @note Complexity: O(E² log U) where U is the maximum capacity.
 *  @note Thread safety: Not thread-safe. Modifies network flow values.
 *  @note Exception safety: Basic guarantee. Network may be partially modified.
 *
 *  @par Example
 *  ```cpp
 *  Net_Graph<> net;
 *  // ... build network with large capacities ...
 *  auto max_flow = capacity_scaling_maximum_flow(net);
 *  ```
 *
 *  @ingroup Networks
 */
template <FlowNetwork Net>
typename Net::Flow_Type capacity_scaling_maximum_flow(Net &net)
{
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;
  using Flow_Type = typename Net::Flow_Type;

  ah_domain_error_if(not (net.is_single_source() and net.is_single_sink()))
    << "Network must have single source and single sink";

  Node *source = net.get_source();
  Node *sink = net.get_sink();

  // A node that is the source and the sink has no arcs: no flow, as in
  // dinic_maximum_flow(). The search found the sink at its start and
  // took an empty path again and again
  if (source == sink)
    return net.flow_value();

  // Find maximum capacity to determine starting Δ. An infinite one gives
  // no scale: Δ doubled up to it forever, also on a network whose
  // maximum flow is finite
  Flow_Type max_cap{0};
  bool infinite_cap = false;
  for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      const Flow_Type cap = it.get_curr()->cap;
      if constexpr (std::numeric_limits<Flow_Type>::has_infinity)
        if (cap == std::numeric_limits<Flow_Type>::infinity())
          {
            infinite_cap = true;
            continue;
          }
      max_cap = std::max(max_cap, cap);
    }

  if (max_cap == Flow_Type{0} and not infinite_cap)
    return Flow_Type{0};

  // Start with the largest power of 2 ≤ max_cap
  Flow_Type delta{1};
  while (delta <= max_cap / 2)
    delta *= 2;

  // BFS augmentation helper.
  // Finds and augments all s-t paths where every edge has
  // residual >= min_residual.  Returns total flow found.
  auto bfs_augment = [&](Flow_Type min_residual) -> Flow_Type
    {
      Flow_Type phase_flow{0};
      bool found_path = true;
      while (found_path)
        {
          found_path = false;

          DynMapTree<Node *, Node *> parent;
          DynMapTree<Node *, Arc *> parent_arc;
          DynMapTree<Node *, bool> is_forward;

          DynListQueue<Node *> queue;
          queue.put(source);
          parent[source] = nullptr;

          while (not queue.is_empty() and not parent.has(sink))
            {
              Node *curr = queue.front();
              queue.get();

              for (typename Net::Node_Arc_Iterator it(curr); it.has_curr(); it.next_ne())
                {
                  Arc *arc = it.get_curr();
                  Node *next = net.get_connected_node(arc, curr);

                  if (parent.has(next))
                    continue;

                  Flow_Type residual;
                  bool forward = (net.get_src_node(arc) == curr);

                  if (forward)
                    residual = arc->cap - arc->flow;
                  else
                    residual = arc->flow;

                  if (residual >= min_residual and residual > Flow_Type{0})
                    {
                      parent[next] = curr;
                      parent_arc[next] = arc;
                      is_forward[next] = forward;
                      queue.put(next);
                    }
                }
            }

          if (parent.has(sink))
            {
              found_path = true;

              Flow_Type path_flow = std::numeric_limits<Flow_Type>::max();
              for (Node *n = sink; n != source; n = parent[n])
                {
                  Arc *arc = parent_arc[n];
                  Flow_Type residual = is_forward[n] ? (arc->cap - arc->flow) : arc->flow;
                  path_flow = std::min(path_flow, residual);
                }

              for (Node *n = sink; n != source; n = parent[n])
                {
                  Arc *arc = parent_arc[n];
                  if (is_forward[n])
                    net_detail::add_flow(arc, path_flow);
                  else
                    net_detail::subtract_flow(arc, path_flow);
                }

              phase_flow += path_flow;
            }
        }
      return phase_flow;
    };

  // Scaling phases (delta = largest power of 2 down to 1)
  while (delta >= Flow_Type{1})
    {
      (void) bfs_augment(delta);
      delta /= 2;
    }

  // Final cleanup: capture any fractional residual flow.
  // For integer capacities the scaling phases already found all flow,
  // so this is a single O(V+E) no-op BFS.
  (void) bfs_augment(Flow_Type{0});

  // The residues of rounding that the paths leave go back, as those of
  // the augmenting paths, as a node that received 5.6e-17 and sent nothing
  net_detail::return_dust(net, source, sink);

  return net.flow_value();  // with the flow that the network had
}

/** @brief Functor wrapper for capacity scaling.
 *  @ingroup Networks
 */
template <FlowNetwork Net>
struct Capacity_Scaling_Maximum_Flow
{
  /** @brief Invoke capacity scaling maximum flow algorithm on the given network.
   *
   *  This functor provides a convenient way to call capacity_scaling_maximum_flow
   *  as a function object, useful for passing to algorithms or storing
   *  in containers.
   *
   *  @param[in] net Flow network with a single source and sink.
   *  @return Maximum flow value of type typename Net::Flow_Type.
   *  @throws domain_error If network is not single source/sink.
   *  @throws std::bad_alloc If memory allocation fails during algorithm execution.
   *  @note Complexity: O(E² log U) where U is the maximum capacity.
   *  @note Thread safety: Not thread-safe. Modifies network flow values.
   *  @note Exception safety: Basic guarantee. Network may be partially modified.
   */
  typename Net::Flow_Type operator () (Net &net) const
  {
    return capacity_scaling_maximum_flow(net);
  }
};

//==============================================================================
// FLOW DECOMPOSITION
//==============================================================================

/** @brief Represents a flow path from source to sink.
 *
 *  A flow path consists of:
 *  - A sequence of arcs from source to sink
 *  - The amount of flow on this path
 *
 *  @tparam Net Network type.
 *  @ingroup Networks
 */
template <class Net>
struct FlowPath
{
  using Arc = typename Net::Arc;
  using Node = typename Net::Node;
  using Flow_Type = typename Net::Flow_Type;

  DynList<Arc *> arcs;    ///< Arcs in the path (source to sink order)
  DynList<Node *> nodes;  ///< Nodes in the path
  Flow_Type flow{0};      ///< Flow on this path

  /** @brief Check if a path is empty.
   *  @return true if the path has no arcs, false otherwise.
   *  @throws none
   *  @note Complexity: O(1)
   *  @note Thread safety: Thread-safe for read-only access.
   *  @note Exception safety: noexcept
   */
  [[nodiscard]] bool is_empty() const noexcept
  {
    return arcs.is_empty();
  }

  /** @brief Get path length (number of arcs).
   *  @return Number of arcs in the path.
   *  @throws none
   *  @note Complexity: O(1)
   *  @note Thread safety: Thread-safe for read-only access.
   *  @note Exception safety: noexcept
   */
  [[nodiscard]] size_t length() const noexcept
  {
    return arcs.size();
  }
};

/** @brief Represents a flow cycle in the network.
 *
 *  A flow cycle is a closed path with a positive flow.
 *  These only occur with lower bounds or in residual networks.
 *
 *  @tparam Net Network type.
 *  @ingroup Networks
 */
template <class Net>
struct FlowCycle
{
  using Arc = typename Net::Arc;
  using Node = typename Net::Node;
  using Flow_Type = typename Net::Flow_Type;

  DynList<Arc *> arcs;    ///< Arcs in the cycle
  DynList<Node *> nodes;  ///< Nodes in the cycle
  Flow_Type flow{0};      ///< Flow on this cycle
};

/** @brief Result of flow decomposition.
 *
 *  Contains all paths and cycles that compose the flow.
 *
 *  @tparam Net Network type.
 *  @ingroup Networks
 */
template <class Net>
struct FlowDecomposition
{
  using Flow_Type = typename Net::Flow_Type;

  DynList<FlowPath<Net>> paths;    ///< Source-to-sink paths
  DynList<FlowCycle<Net>> cycles;  ///< Cycles (if any)

  /** @brief Total flow (sum of path flows).
   *  @return Sum of flow values of all paths.
   *  @throws none
   *  @note Complexity: O(N) where N is the number of paths.
   *  @note Thread safety: Thread-safe for read-only access.
   *  @note Exception safety: noexcept
   */
  Flow_Type total_flow() const noexcept
  {
    Flow_Type sum{0};
    for (auto it = paths.get_it(); it.has_curr(); it.next_ne())
      sum += it.get_curr().flow;
    return sum;
  }

  /** @brief Number of paths.
   *  @return The count of decomposed paths.
   *  @throws none
   *  @note Complexity: O(1)
   *  @note Thread safety: Thread-safe for read-only access.
   *  @note Exception safety: noexcept
   */
  [[nodiscard]] size_t num_paths() const noexcept
  {
    return paths.size();
  }

  /** @brief Number of cycles.
   *  @return The count of decomposed cycles.
   *  @throws none
   *  @note Complexity: O(1)
   *  @note Thread safety: Thread-safe for read-only access.
   *  @note Exception safety: noexcept
   */
  [[nodiscard]] size_t num_cycles() const noexcept
  {
    return cycles.size();
  }
};

/** @brief Decompose network flow into paths and cycles.
 *
 *  Given a network with a feasible flow, this function decomposes the flow
 *  into a set of source-to-sink paths (and possibly cycles). Each unit of
 *  the flow is assigned to exactly one path.
 *
 *  ## Algorithm
 *  1. While there exists an arc from source with positive flow:
 *     a. Follow arcs with positive flow until reaching sink
 *     b. Find minimum flow on the path
 *     c. Subtract this flow from all arcs on the path
 *     d. Record the path
 *
 *  ## Properties
 *  - Number of paths ≤ number of arcs with positive flow
 *  - Sum of path flows = total flow value
 *  - Each arc's flow = sum of flows on paths using that arc
 *
 *  @tparam Net Network type.
 *  @param net Network with a feasible flow. Creates a working copy of flow
 *             values for decomposition; the original network flow values
 *             remain unchanged.
 *  @return FlowDecomposition containing all paths and cycles.
 *
 *  @throw domain_error If network is not single source/sink, or if the
 *         flow is not conserved at a node between the source and the sink
 *         beyond the tolerance of check_node(): a node that receives more
 *         than it sends, be it from the source or from a cycle. What a
 *         floating flow keeps within that tolerance is a residue of
 *         rounding and is left out of the paths, and of the cycles, which
 *         go on through the other arcs of its nodes.
 *
 *  @note A path or a cycle whose arcs carry an infinite flow has flow
 *        infinity, and takes all the flow of its arcs, which cannot be
 *        split: no path or cycle found after it uses them, while one of
 *        finite flow leaves an infinite arc infinite. The paths may then
 *        give less than the value of the flow, which net.flow_value() gives.
 *
 *  @par Example
 *  ```cpp
 *  Net_Graph<> net;
 *  // ... compute max flow ...
 *  auto decomp = decompose_flow(net);
 *
 *  std::cout << "Flow decomposed into " << decomp.num_paths() << " paths\n";
 *  for (const auto& path : decomp.paths)
 *    std::cout << "  Path with flow " << path.flow
 *              << " using " << path.length() << " arcs\n";
 *  ```
 *
 *  @see dinic_maximum_flow
 *  @ingroup Networks
 */
template <FlowNetwork Net>
FlowDecomposition<Net> decompose_flow(const Net &net)
{
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;
  using Flow_Type = typename Net::Flow_Type;

  ah_domain_error_if(not (net.is_single_source() and net.is_single_sink()))
    << "Network must have single source and single sink";

  FlowDecomposition<Net> result;

  // Create a copy of flow values (we'll modify them during decomposition)
  DynMapTree<Arc *, Flow_Type> remaining_flow;
  for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      Arc *arc = it.get_curr();
      remaining_flow[arc] = arc->flow;
    }

  Node *source = net.get_source();
  Node *sink = net.get_sink();

  // For a node that has no more flow to send while some still comes: if
  // rounding leaves it, in a floating flow, the caller leaves out what the
  // last arc brings; any more is a flow that is not conserved
  auto check_excess = [&net](Node *p)
    {
      if constexpr (net_detail::exact_excess<Flow_Type>)
        { // the sums of an integer flow may not fit in its type
          net_detail::Excess<Flow_Type> excess;
          auto count = [&excess](const Flow_Type &flow, const bool in)
            {
              const bool negative = flow < Flow_Type{0};  // of a network that is not feasible
              const auto word = static_cast<std::uint64_t>(flow);
              if (in == negative)
                excess.take_size(negative ? 0 - word : word);
              else
                excess.add_size(negative ? 0 - word : word);
            };
          for (typename Net::Node_Arc_Iterator it(p); it.has_curr(); it.next_ne())
            {
              Arc *arc = it.get_curr();
              if (net.get_tgt_node(arc) == p)
                count(arc->flow, true);
              if (net.get_src_node(arc) == p)  // a loop comes in and goes out
                count(arc->flow, false);
            }
          ah_domain_error_if(excess.positive())
            << "decompose_flow(): the flow is not conserved at a node, "
            << "which receives more than it sends";
        }
      else
        {
          const Flow_Type in = net.get_in_flow(p), out = net.get_out_flow(p);
          bool without_end = false;  // which any tolerance relative to it takes
          if constexpr (std::numeric_limits<Flow_Type>::has_infinity)
            without_end = in == std::numeric_limits<Flow_Type>::infinity() and out < in;
          ah_domain_error_if(without_end or in - out > Net::node_tolerance(in, out))
            << "decompose_flow(): the flow is not conserved at a node, which receives " << in
            << " and sends " << out;
        }
    };

  // Find paths from source to sink
  while (true)
    {
      // Find an arc from source with positive remaining flow
      Arc *start_arc = nullptr;
      for (typename Net::Node_Arc_Iterator it(source); it.has_curr(); it.next_ne())
        {
          Arc *arc = it.get_curr();
          if (net.get_src_node(arc) == source and remaining_flow[arc] > Flow_Type{0})
            {
              start_arc = arc;
              break;
            }
        }

      if (start_arc == nullptr)
        break;  // No more flow from source

      // Build path by following positive flow, tracking visited nodes to detect cycles
      FlowPath<Net> path;
      path.nodes.append(source);

      Node *curr = net.get_tgt_node(start_arc);
      path.arcs.append(start_arc);
      path.nodes.append(curr);
      path.flow = remaining_flow[start_arc];

      // Track visited nodes and their position in path for cycle detection
      DynMapTree<Node *, size_t> visited;
      visited[source] = 0;
      visited[curr] = 1;

      while (curr != sink)
        {
          // Find outgoing arc with positive flow
          Arc *next_arc = nullptr;
          for (typename Net::Node_Arc_Iterator it(curr); it.has_curr(); it.next_ne())
            {
              Arc *arc = it.get_curr();
              if (net.get_src_node(arc) == curr and remaining_flow[arc] > Flow_Type{0})
                {
                  next_arc = arc;
                  break;
                }
            }

          if (next_arc == nullptr)
            {  // without what the last arc brings, which is rounding, the
              // walk does not start again forever
              check_excess(curr);
              remaining_flow[path.arcs.get_last()] = Flow_Type{0};
              break;
            }

          Node *next_node = net.get_tgt_node(next_arc);

          // Check if we've visited this node before (cycle detected)
          if (visited.contains(next_node))
            {
              // Extract the cycle starting from the repeated node
              const size_t cycle_start = visited[next_node];
              FlowCycle<Net> cycle;
              cycle.flow = remaining_flow[next_arc];

              // Build cycle from the position where we first saw next_node
              auto node_it = path.nodes.get_it();
              auto arc_it = path.arcs.get_it();

              // Skip to the cycle start position
              for (size_t i = 0; i < cycle_start; ++i)
                {
                  node_it.next_ne();
                  arc_it.next_ne();
                }

              // Collect cycle nodes and arcs, compute minimum flow
              while (arc_it.has_curr())
                {
                  cycle.nodes.append(node_it.get_curr());
                  cycle.arcs.append(arc_it.get_curr());
                  cycle.flow = std::min(cycle.flow, remaining_flow[arc_it.get_curr()]);
                  node_it.next_ne();
                  arc_it.next_ne();
                }
              // Add the node where the closing arc starts, the closing
              // arc and the closing node to complete the cycle
              cycle.nodes.append(curr);
              cycle.arcs.append(next_arc);
              cycle.flow = std::min(cycle.flow, remaining_flow[next_arc]);
              cycle.nodes.append(next_node);

              // Subtract cycle flow from cycle arcs
              for (auto it = cycle.arcs.get_it(); it.has_curr(); it.next_ne())
                remaining_flow[it.get_curr()] -= cycle.flow;

              if (cycle.flow > Flow_Type{0})
                result.cycles.append(std::move(cycle));

              // At this point we have removed all flow along the detected cycle
              // from 'remaining_flow'. We intentionally discard the current
              // partial path (the prefix up to 'cycle_start') and restart path
              // construction from the source in the outer loop. This does not
              // lose any flow because the prefix arcs were not modified and
              // remain available for future paths/cycles. The trade-off is that
              // we may re-traverse some nodes/edges, which is acceptable here
              // under the assumption that cycles in the residual flow are rare.
              break;
            }

          path.arcs.append(next_arc);
          path.flow = std::min(path.flow, remaining_flow[next_arc]);
          curr = next_node;
          path.nodes.append(curr);
          visited[curr] = path.nodes.size() - 1;
        }

      // Subtract path flow from all arcs (only if we reached sink)
      if (curr == sink and path.flow > Flow_Type{0})
        {
          for (auto it = path.arcs.get_it(); it.has_curr(); it.next_ne())
            remaining_flow[it.get_curr()] -= path.flow;
          result.paths.append(std::move(path));
        }
    }

  // Second phase: find cycles in the remaining flow (not connected to source)
  // These are cycles that exist independently of the s-t flow
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      Node *start = it.get_curr();

      // Try to find a cycle starting from this node
      while (true)
        {
          // Find an outgoing arc with positive remaining flow
          Arc *first_arc = nullptr;
          for (typename Net::Node_Arc_Iterator ait(start); ait.has_curr(); ait.next_ne())
            {
              Arc *arc = ait.get_curr();
              if (net.get_src_node(arc) == start and remaining_flow[arc] > Flow_Type{0})
                {
                  first_arc = arc;
                  break;
                }
            }

          if (first_arc == nullptr)
            break;  // No outgoing flow from this node

          // Follow the flow to find a cycle
          FlowCycle<Net> cycle;
          DynMapTree<Node *, size_t> visited;
          DynList<Arc *> path_arcs;
          DynList<Node *> path_nodes;

          path_nodes.append(start);
          visited[start] = 0;

          Node *curr = net.get_tgt_node(first_arc);
          path_arcs.append(first_arc);
          path_nodes.append(curr);

          bool found_cycle = false;

          while (not found_cycle)
            {
              if (visited.contains(curr))
                {
                  // Found a cycle starting at 'curr'
                  const size_t cycle_start = visited[curr];
                  cycle.flow = net_detail::no_bound<Flow_Type>(); // inf - max() was inf

                  // Skip to cycle start in path
                  auto node_it = path_nodes.get_it();
                  auto arc_it = path_arcs.get_it();
                  for (size_t i = 0; i < cycle_start; ++i)
                    {
                      node_it.next_ne();
                      arc_it.next_ne();
                    }

                  // Collect cycle and find minimum flow
                  while (arc_it.has_curr())
                    {
                      cycle.nodes.append(node_it.get_curr());
                      cycle.arcs.append(arc_it.get_curr());
                      cycle.flow = std::min(cycle.flow, remaining_flow[arc_it.get_curr()]);
                      node_it.next_ne();
                      arc_it.next_ne();
                    }
                  // Add the closing node to complete the cycle (as Phase 1 does)
                  cycle.nodes.append(curr);

                  found_cycle = true;
                  break;
                }

              visited[curr] = path_nodes.size() - 1;

              // Find next arc with positive flow
              Arc *next_arc = nullptr;
              for (typename Net::Node_Arc_Iterator ait(curr); ait.has_curr(); ait.next_ne())
                {
                  Arc *arc = ait.get_curr();
                  if (net.get_src_node(arc) == curr and remaining_flow[arc] > Flow_Type{0})
                    {
                      next_arc = arc;
                      break;
                    }
                }

              if (next_arc == nullptr)
                {  // Dead end: the last arc leads to no cycle
                  if (curr != source and curr != sink)
                    check_excess(curr);
                  break;
                }

              path_arcs.append(next_arc);
              curr = net.get_tgt_node(next_arc);
              path_nodes.append(curr);
            }

          if (found_cycle and cycle.flow > Flow_Type{0})
            {
              // Subtract cycle flow from all cycle arcs; an infinite one
              // leaves inf - inf, NaN, that is no flow
              for (auto cit = cycle.arcs.get_it(); cit.has_curr(); cit.next_ne())
                if (Flow_Type & r = remaining_flow[cit.get_curr()]; not ((r -= cycle.flow) > Flow_Type{0}))
                  r = Flow_Type{0};
              result.cycles.append(std::move(cycle));
            }
          else
            // What the last arc keeps is a residue of the subtractions, as
            // 0.9 - 0.2 - 0.2 is an ulp below 0.5: without it, the search
            // goes on through the other arcs of its nodes
            remaining_flow[path_arcs.get_last()] = Flow_Type{0};
        }
    }

  return result;
}

/** @brief Functor wrapper for flow decomposition.
 *  @ingroup Networks
 */
template <FlowNetwork Net>
struct Decompose_Flow
{
  /** @brief Invoke flow decomposition on the given network.
   *
   *  This functor provides a convenient way to call decompose_flow
   *  as a function object, useful for passing to algorithms or storing
   *  in containers.
   *
   *  @param[in] net Network with a feasible flow (single source and sink).
   *  @return FlowDecomposition<Net> containing all paths and cycles.
   *  @throws domain_error If network is not single source/sink.
   *  @throws std::bad_alloc If memory allocation fails during decomposition.
   *  @note Complexity: O(P*E) where P is the number of paths in the decomposition.
   *  @note Thread safety: Thread-safe for read-only access to input network.
   *  @note Exception safety: Strong guarantee. No modifications to input network.
   */
  FlowDecomposition<Net> operator () (const Net &net) const
  {
    return decompose_flow(net);
  }
};

//==============================================================================
// HIGHEST LABEL PREFLOW-PUSH (HLPP)
//==============================================================================

/** @brief Node info for HLPP algorithm.
 *
 *  Stores height label and excess flow for O(1) cookie-based access. The
 *  cookies of the nodes point to it only while hlpp_maximum_flow() runs,
 *  which restores them at the end.
 *
 *  @tparam Flow_Type Type of the flows.
 *  @ingroup Networks
 */
template <typename Flow_Type, bool = std::is_floating_point_v<Flow_Type>>
struct HLPP_Node_Info
{
  long height = 0;      ///< The height of the node
  Flow_Type excess{0};  ///< Its excess (see hlpp_excess())
};

/** @brief Node information of HLPP for a floating flow.
 *
 *  An active node with only a residue of rounding of its flows as excess
 *  leaves the buckets, and in_bucket tells whether it is in one. The
 *  flows into and out of the node, which keep what their rounding loses,
 *  give its excess.
 *  @ingroup Networks
 */
template <typename Flow_Type>
struct HLPP_Node_Info<Flow_Type, true>
{
  long height = 0;
  Flow_Type excess{0};
  bool in_bucket = false;
  net_detail::Flow_Sum<Flow_Type> in;   ///< The flow into the node
  net_detail::Flow_Sum<Flow_Type> out;  ///< The flow out of the node
};

/** @brief Access the height label stored in the node's cookie.
 *
 *  Only while hlpp_maximum_flow() runs on the network: before and after,
 *  the cookies are those of the user.
 *
 *  @tparam Net Network type.
 *  @param[in] p A node of the network.
 *  @return The height of `p`.
 */
template <class Net>
inline long &hlpp_height(typename Net::Node *p) noexcept
{
  return static_cast<HLPP_Node_Info<typename Net::Flow_Type> *>(NODE_COOKIE(p))->height;
}

/** @brief Access the excess flow stored in the node's cookie.
 *
 *  Only while hlpp_maximum_flow() runs on the network: before and after,
 *  the cookies are those of the user. With an integer flow whose excesses
 *  may go beyond its type, as with an unbounded capacity at both ends of
 *  the network, it is the excess modulo the largest number of the type
 *  plus one, and the algorithm counts apart how many times it wrapped.
 *  That of the source is only the flow that came back to it: what the
 *  first push takes from it is not counted.
 *
 *  @tparam Net Network type.
 *  @param[in] p A node of the network.
 *  @return The excess of `p`.
 */
template <class Net>
inline typename Net::Flow_Type &hlpp_excess(typename Net::Node *p) noexcept
{
  return static_cast<HLPP_Node_Info<typename Net::Flow_Type> *>(NODE_COOKIE(p))->excess;
}

namespace net_detail
{
/** @brief Adds to the number `wraps * (max() + 1) + digit`, of an integer
    type whose largest number is max().

    @tparam Flow_Type The integer type.
    @param[in,out] digit The number modulo max() + 1: it stays from 0 to
    max().
    @param[in,out] wraps How many times it wrapped.
    @param[in] delta What to add, not below zero.
*/
template <typename Flow_Type>
inline void carry_add(Flow_Type &digit, std::uint64_t &wraps, const Flow_Type &delta) noexcept
{
  constexpr Flow_Type top = std::numeric_limits<Flow_Type>::max();
  if (const auto room = static_cast<Flow_Type>(top - digit); delta > room)
    {
      digit = static_cast<Flow_Type>(delta - room - 1);
      ++wraps;
    }
  else
    digit = static_cast<Flow_Type>(digit + delta);
}

/** @brief Takes from the number `wraps * (max() + 1) + digit`, of an
    integer type whose largest number is max().

    @tparam Flow_Type The integer type.
    @param[in,out] digit The number modulo max() + 1: it stays from 0 to
    max().
    @param[in,out] wraps How many times it wrapped.
    @param[in] delta What to take, not below zero nor above the number.
*/
template <typename Flow_Type>
inline void carry_take(Flow_Type &digit, std::uint64_t &wraps, const Flow_Type &delta) noexcept
{
  constexpr Flow_Type top = std::numeric_limits<Flow_Type>::max();
  if (digit < delta)
    {
      digit = static_cast<Flow_Type>(top - (delta - digit - 1));
      --wraps;
    }
  else
    digit = static_cast<Flow_Type>(digit - delta);
}

/** @brief The wraps of the excesses of the nodes of HLPP, if none goes
    beyond the type of the flow: nothing.

    @tparam Wide Whether an excess may go beyond the type of the flow.
*/
template <bool Wide>
struct Hlpp_Wraps
{
  /// Nothing, for any number of nodes
  explicit Hlpp_Wraps(size_t) noexcept
  {
    // empty
  }
};

/** @brief The wraps of the excesses of the nodes of HLPP, if one may go
    beyond the type of the flow: a count for each node.
*/
template <>
struct Hlpp_Wraps<true>
{
  Array<std::uint64_t> of;  ///< The count of each node, by its position

  /** @brief A count of zero for each node.
      @param[in] n The number of nodes.
      @throws bad_alloc if there is not enough memory. */
  explicit Hlpp_Wraps(size_t n) : of(n, std::uint64_t{0})
  {
    // empty
  }
};

/** @brief The capacity of the arcs into the sink of a network with an
    integer flow, a bound of its maximum flow, or the largest number of
    the type of the flow if it is beyond it.

    @tparam Net Network type.
    @param[in] net The network, of a single sink.
    @return That capacity.
*/
template <class Net>
typename Net::Flow_Type sink_capacity(const Net &net)
{
  using Flow_Type = typename Net::Flow_Type;
  constexpr Flow_Type top = std::numeric_limits<Flow_Type>::max();
  Flow_Type sum{0};
  for (typename Net::Node_Arc_Iterator it(net.get_sink()); it.has_curr(); it.next_ne())
    {
      const Flow_Type cap = it.get_curr_ne()->cap;  // all of them enter it
      if (cap > static_cast<Flow_Type>(top - sum))
        return top;
      sum = static_cast<Flow_Type>(sum + cap);
    }
  return sum;
}

/** @brief The flow that the first push of HLPP leaves in an arc out of the
    source, with an integer flow.

    @tparam Arc Type of the arcs.
    @tparam Flow_Type Type of the flows.
    @param[in] arc The arc.
    @param[in] bound A bound of the maximum flow, or the largest number.
    @return The capacity of `arc`, or `bound` if the capacity is above it;
    never less than the flow that `arc` has.
*/
template <class Arc, typename Flow_Type>
inline Flow_Type bounded_preflow(const Arc *arc, const Flow_Type &bound) noexcept
{
  return arc->cap > bound ? std::max(bound, arc->flow) : arc->cap;
}

/** @brief What the first push of HLPP adds to the arcs out of the source,
    with an integer flow, exactly.

    @tparam Net Network type.
    @param[in] net The network, of a single source.
    @param[in] bound What bounded_preflow() takes.
    @return The sum.
*/
template <class Net>
Excess<typename Net::Flow_Type> first_push_sum(const Net &net, const typename Net::Flow_Type &bound)
{
  using Flow_Type = typename Net::Flow_Type;
  Excess<Flow_Type> sum;
  for (typename Net::Node_Arc_Iterator it(net.get_source()); it.has_curr(); it.next_ne())
    {
      auto arc = it.get_curr_ne();  // all of them leave it
      sum.add(static_cast<Flow_Type>(bounded_preflow(arc, bound) - arc->flow));
    }
  return sum;
}

/** @brief The body of hlpp_maximum_flow().

    @tparam Net Network type.
    @tparam Wide Whether the excess of a node may go beyond the type of the
    flow, an integer: its wraps are counted apart then.
    @param[in,out] net The network, of a single source and sink.
    @param[in] bound With an integer flow of 64 bits or fewer, what an arc
    out of the source of a larger capacity takes in the first push: a bound
    of the maximum flow, or the largest number of the type.
    @return The value of the maximum flow.
    @throws bad_alloc if there is not enough memory.
    @throws overflow_error if the value does not fit in the type of the
    flow; the arcs keep a maximum flow.
*/
template <class Net, bool Wide>
typename Net::Flow_Type hlpp(Net &net, const typename Net::Flow_Type &bound)
{
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;
  using Flow_Type = typename Net::Flow_Type;

  Node *source = net.get_source();
  Node *sink = net.get_sink();
  const size_t n_nodes = net.vsize();
  const long n = static_cast<long>(n_nodes);

  // Allocate node info first so it outlives cookie_saver.
  // C++ destroys locals in reverse order: cookie_saver restores
  // original cookies before node_info storage is freed.
  auto node_info = Array<HLPP_Node_Info<Flow_Type>>::create(n_nodes);
  Cookie_Saver<Net> cookie_saver(net, true, false);  // save nodes only
  [[maybe_unused]] Hlpp_Wraps<Wide> wraps(n_nodes);

  // A path of arcs of infinite capacity makes the maximum flow infinite
  // (see fill_infinite_path()). Its search writes in the cookies of the
  // nodes, after cookie_saver has saved them
  if (fill_infinite_path(net))
    return net.flow_value();

  {
    size_t idx = 0;
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne(), ++idx)
      NODE_COOKIE(it.get_curr_ne()) = &node_info(idx);
  }

  // --- Initialize heights via reverse BFS from sink ---
  // All heights start at n (unreachable); BFS sets exact distances
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    hlpp_height<Net>(it.get_curr_ne()) = n;

  hlpp_height<Net>(sink) = 0;

  {
    DynListQueue<Node *> queue;
    queue.put(sink);
    while (not queue.is_empty())
      {
        Node *curr = queue.get();
        for (typename Net::Node_Arc_Iterator ait(curr); ait.has_curr(); ait.next_ne())
          {
            auto arc = ait.get_curr_ne();
            auto next = net.get_connected_node(arc, curr);

            if (next == source or hlpp_height<Net>(next) != n)
              continue;

            // next reaches curr if their arc goes to curr and is not full,
            // or comes from it with flow, which next may send back: the
            // network may have a flow. Without the second, next kept the
            // height n when it had a shorter way, and sent its excess back
            // to the source instead of to the sink
            if (net.get_src_node(arc) == next ? arc->cap > arc->flow : arc->flow > Flow_Type{0})
              {
                hlpp_height<Net>(next) = hlpp_height<Net>(curr) + 1;
                queue.put(next);
              }
          }
      }
  }

  // Source always has height = n
  hlpp_height<Net>(source) = n;

  // With a floating flow, the flows into and out of each node, which
  // follow every push and give its excess; they start from the flow
  // that the network has
  constexpr bool floating = std::is_floating_point_v<Flow_Type>;
  [[maybe_unused]] auto info = [](Node *p)
    {
      return static_cast<HLPP_Node_Info<Flow_Type> *>(NODE_COOKIE(p));
    };
  if constexpr (floating)
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      {
        Arc *arc = it.get_curr_ne();
        info(net.get_src_node(arc))->out.add(arc->flow);
        info(net.get_tgt_node(arc))->in.add(arc->flow);
      }

  // The position of p among the nodes, which that of its information is
  [[maybe_unused]] auto index_of = [&](Node *p) -> size_t
    {
      return static_cast<size_t>(info(p) - &node_info(0));
    };

  // Whether the excess of p is above r, which fits in the type of the flow
  auto excess_above = [&](Node *p, const Flow_Type &r) -> bool
    {
      if constexpr (Wide)
        return wraps.of(index_of(p)) != 0 or hlpp_excess<Net>(p) > r;
      else
        return hlpp_excess<Net>(p) > r;
    };

  // The excess of p grows by delta
  [[maybe_unused]] auto gain = [&](Node *p, const Flow_Type &delta)
    {
      if constexpr (Wide)
        carry_add(hlpp_excess<Net>(p), wraps.of(index_of(p)), delta);
      else
        hlpp_excess<Net>(p) += delta;
    };

  // The excess of p, which is not below delta, goes down by it
  [[maybe_unused]] auto lose = [&](Node *p, const Flow_Type &delta)
    {
      if constexpr (Wide)
        carry_take(hlpp_excess<Net>(p), wraps.of(index_of(p)), delta);
      else
        hlpp_excess<Net>(p) -= delta;
    };

  // --- Saturate all arcs from source ---
  // But for an arc without a bound (see First_Push), and for one above
  // bound with an integer flow. The source keeps no excess
  [[maybe_unused]] First_Push<Net> first_push(net);
  for (typename Net::Node_Arc_Iterator it(source); it.has_curr(); it.next_ne())
    if (Arc *arc = it.get_curr_ne(); net.get_src_node(arc) == source)
      {
        Flow_Type full = arc->cap;
        if constexpr (exact_excess<Flow_Type>)
          full = bounded_preflow(arc, bound);
        else if constexpr (std::numeric_limits<Flow_Type>::has_infinity)
          full = first_push(arc);
        [[maybe_unused]] const Flow_Type delta = static_cast<Flow_Type>(full - arc->flow);
        if constexpr (floating)
          {
            info(source)->out.replace(arc->flow, full);
            info(net.get_tgt_node(arc))->in.replace(arc->flow, full);
          }
        arc->flow = full;
        if constexpr (not floating)
          gain(net.get_tgt_node(arc), delta);
      }
  if constexpr (floating)  // the excesses, from the flows
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      {
        Node *p = it.get_curr_ne();
        hlpp_excess<Net>(p) = info(p)->in.minus(info(p)->out);
      }

  // With a floating flow, whether p is in a bucket; else whether it has
  // an excess, as a node with one is in a bucket
  auto in_a_bucket = [&](Node *p) -> bool
    {
      if constexpr (floating)
        return static_cast<HLPP_Node_Info<Flow_Type> *>(NODE_COOKIE(p))->in_bucket;
      else
        return excess_above(p, Flow_Type{0});
    };
  auto set_in_a_bucket = [](Node *p, bool in)
    {
      if constexpr (floating)
        static_cast<HLPP_Node_Info<Flow_Type> *>(NODE_COOKIE(p))->in_bucket = in;
      else
        (void) p, (void) in;
    };

  // --- Initialize bucket structure ---
  const size_t bucket_count = static_cast<size_t>(2 * n + 1);
  auto buckets = Array<DynList<Node *>>::create(bucket_count);
  long max_height = 0;

  // Add active nodes to buckets
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      auto p = it.get_curr_ne();
      if (p != source and p != sink and excess_above(p, Flow_Type{0}))
        {
          long h = hlpp_height<Net>(p);
          buckets(h).append(p);
          set_in_a_bucket(p, true);
          max_height = std::max(max_height, h);
        }
    }

  // --- Main push/relabel loop ---
  while (max_height >= 0)
    {
      if (buckets(max_height).is_empty())
        {
          --max_height;
          continue;
        }

      Node *u = buckets(max_height).remove_first();
      set_in_a_bucket(u, false);

      // With a floating flow, an excess of u up to this is a residue of
      // rounding of its flows, and is not pushed
      Flow_Type residue{0};
      if constexpr (floating)
        residue = node_residue(info(u)->in.value(), info(u)->out.value(), net.get_num_arcs(u));

      // Push/Relabel
      bool pushed = false;
      long min_height = 2 * n;

      for (typename Net::Node_Arc_Iterator it(u); it.has_curr() and excess_above(u, residue);
           it.next_ne())
        {
          Arc *arc = it.get_curr_ne();
          Node *v = net.get_connected_node(arc, u);

          Flow_Type residual;
          const bool is_forward = (net.get_src_node(arc) == u);
          if (is_forward)
            residual = static_cast<Flow_Type>(arc->cap - arc->flow);
          else
            residual = arc->flow;

          if (residual > Flow_Type{0})
            {
              if (hlpp_height<Net>(u) == hlpp_height<Net>(v) + 1)
                {
                  // Push, as much as the arc takes; v becomes active if
                  // it was not
                  [[maybe_unused]] const Flow_Type delta =
                    excess_above(u, residual) ? residual : hlpp_excess<Net>(u);
                  if constexpr (floating)
                    {
                      // The flow of the arc keeps u in balance, and the
                      // excesses of u and v follow their flows: a small
                      // push beside a large excess would be lost in it
                      const Flow_Type before = arc->flow;
                      push_excess(arc, is_forward, info(u)->in, info(u)->out);
                      if (is_forward)
                        info(v)->in.replace(before, arc->flow);
                      else
                        info(v)->out.replace(before, arc->flow);
                      hlpp_excess<Net>(u) = info(u)->in.minus(info(u)->out);
                    }
                  else if (is_forward)
                    arc->flow += delta;
                  else
                    arc->flow -= delta;

                  const bool was_inactive = (v != source and v != sink and not in_a_bucket(v));

                  if constexpr (floating)
                    hlpp_excess<Net>(v) = info(v)->in.minus(info(v)->out);
                  else
                    {
                      lose(u, delta);
                      gain(v, delta);
                    }

                  if (was_inactive and excess_above(v, Flow_Type{0}))
                    {
                      buckets(hlpp_height<Net>(v)).append(v);
                      set_in_a_bucket(v, true);
                      max_height = std::max(max_height, hlpp_height<Net>(v));
                    }

                  pushed = true;
                }
              else
                min_height = std::min(min_height, hlpp_height<Net>(v));
            }
        }

      if (excess_above(u, residue))
        {
          if (not pushed)
            {
              if (min_height >= 2 * n)
                continue;  // no admissible neighbour; drop the node
              hlpp_height<Net>(u) = min_height + 1;
            }
          buckets(hlpp_height<Net>(u)).append(u);
          set_in_a_bucket(u, true);
          max_height = std::max(max_height, hlpp_height<Net>(u));
        }
    }

  // What a floating flow keeps as residues of rounding goes back
  return_dust(net, source, sink);

  if constexpr (exact_excess<Flow_Type>)
    assert(source == sink or keeps_a_flow(net, source, sink));

  return preflow_value(net, source);  // with the flow that the network had
}
}  // namespace net_detail


/** @brief Compute maximum flow using Highest-Label Preflow-Push.
 *
 *  This variant of preflow-push always processes the active node with the
 *  highest label (distance from sink). This leads to better practical
 *  performance than generic preflow-push.
 *
 *  ## Complexity
 *  O(V²√E) - often fastest in practice for dense graphs.
 *
 *  With a floating flow, the excess of a node is that of its flows in
 *  and out, which each push updates keeping what their rounding loses,
 *  so that a small flow beside a large one is not lost; an excess up to
 *  a residue of rounding of its own flows, an epsilon of the larger of
 *  its flows in and out by each of its arcs and two more, is not pushed;
 *  and at the end what the nodes keep or lack of it goes back toward the
 *  source, or forward toward the sink, so that every node keeps its flow
 *  within the tolerance of check_node(), as check_network() takes it,
 *  and a network whose maximum flow is 0 gives 0.
 *
 *  An arc of infinite capacity out of the source starts with a bound of
 *  the maximum flow, as in generic_preflow_vertex_push_maximum_flow():
 *  filled with infinity, the flow came out infinite on networks whose
 *  maximum flow is finite; and a path of arcs of infinite capacity from
 *  the source to the sink makes the maximum flow infinite, which the
 *  function returns. An arc out of the source of a huge finite capacity,
 *  and the other finite ones beside it, start with twice that bound, as
 *  there too.
 *
 *  With an integer flow of 64 bits or fewer, other than `bool`, the excess
 *  of a node is exact, also if the capacities of the arcs out of the source
 *  add up beyond the type of the flow. If what filling them would add to
 *  their flow goes beyond it, each of them starts with at most the capacity
 *  of the arcs into the sink, and only if the excesses may go beyond the
 *  type even so, each push also counts how many times they wrapped.
 *
 *  @tparam Net Network type.
 *  @param[in,out] net Flow network, of a single source and sink.
 *  @return Maximum flow value.
 *  @throws domain_error if the network has not a single source and sink.
 *  @throws bad_alloc if there is not enough memory.
 *  @throws overflow_error if the value of the maximum flow does not fit in
 *          the type of the flow, an integer of 64 bits or fewer; the arcs
 *          keep a maximum flow.
 *
 *  @ingroup Networks
 */
template <FlowNetwork Net>
typename Net::Flow_Type hlpp_maximum_flow(Net &net)
{
  using Flow_Type = typename Net::Flow_Type;

  ah_domain_error_if(not (net.is_single_source() and net.is_single_sink()))
    << "Network must have single source and single sink";

  if constexpr (net_detail::exact_excess<Flow_Type>)
    {
      // The excesses of the nodes add up to what the first push gives. If
      // that may go beyond the type of the flow, each arc out of the source
      // takes at most the capacity of the arcs into the sink; and if it may
      // even so, the excesses count their wraps
      constexpr Flow_Type top = std::numeric_limits<Flow_Type>::max();
      if (not net_detail::first_push_sum(net, top).above(top))
        return net_detail::hlpp<Net, false>(net, top);

      const Flow_Type bound = net_detail::sink_capacity(net);
      if (not net_detail::first_push_sum(net, bound).above(top))
        return net_detail::hlpp<Net, false>(net, bound);

      return net_detail::hlpp<Net, true>(net, bound);
    }
  else
    return net_detail::hlpp<Net, false>(net, Flow_Type{0});
}

/** @brief Functor wrapper for HLPP.
 *  @ingroup Networks
 */
template <FlowNetwork Net>
struct HLPP_Maximum_Flow
{
  /** @brief Invoke the Highest-Label Preflow-Push algorithm on the given network.
   *
   *  This functor provides a convenient way to call hlpp_maximum_flow
   *  as a function object, useful for passing to algorithms or storing
   *  in containers.
   *
   *  @param[in] net Flow network with a single source and sink.
   *  @return Maximum flow value of type typename Net::Flow_Type.
   *  @throws domain_error If network is not single source/sink.
   *  @throws std::bad_alloc If memory allocation fails during algorithm execution.
   *  @throws overflow_error If the value of the maximum flow does not fit in
   *          the type of the flow, an integer of 64 bits or fewer; the arcs
   *          keep a maximum flow.
   *  @note Complexity: O(V²√E) - often fastest in practice for dense graphs.
   *  @note Thread safety: Not thread-safe. Modifies network flow values.
   *  @note Exception safety: Basic guarantee. Network may be partially modified.
   */
  typename Net::Flow_Type operator () (Net &net) const
  {
    return hlpp_maximum_flow(net);
  }
};

//==============================================================================
// FLOW STATISTICS
//==============================================================================

/** @brief Statistics about a network flow.
 *  @ingroup Networks
 */
template <typename Flow_Type>
struct FlowStatistics
{
  Flow_Type total_flow{0};       ///< Total flow value
  Flow_Type total_capacity{0};   ///< Sum of all capacities
  size_t num_saturated_arcs{0};  ///< Arcs with flow = capacity, also those of capacity 0
  size_t num_empty_arcs{0};      ///< Arcs with flow = 0 and capacity > 0
  size_t num_partial_arcs{0};    ///< Arcs with 0 < flow < capacity
  double utilization{0.0};       ///< flow / capacity ratio

  /** @brief Format statistics as a string.
   *
   *  Builds a formatted string representation of the statistics.
   *
   *  @return Formatted string containing all statistics.
   *  @throws std::bad_alloc If memory allocation fails while building the string.
   *  @note Complexity: O(1)
   *  @note Thread safety: Thread-safe for read-only access.
   *  @note Exception safety: Basic guarantee.
   */
  [[nodiscard]] std::string to_string() const
  {
    std::ostringstream oss;
    oss << "=== Flow Statistics ===\n"
        << "Total flow: " << net_detail::shown(total_flow) << "\n"
        << "Total capacity: " << net_detail::shown(total_capacity) << "\n"
        << "Saturated arcs: " << num_saturated_arcs << "\n"
        << "Empty arcs: " << num_empty_arcs << "\n"
        << "Partial arcs: " << num_partial_arcs << "\n"
        << "Utilization: " << std::fixed << std::setprecision(2) << (utilization * 100) << "%\n";
    return oss.str();
  }

  /** @brief Print statistics to standard output.
   *
   *  Formats the statistics and outputs to stdout.
   *
   *  @throws std::bad_alloc If memory allocation fails while formatting output.
   *  @note Complexity: O(1)
   *  @note Thread safety: Not thread-safe (writes to stdout).
   *  @note Exception safety: Basic guarantee.
   */
  void print() const
  {
    std::cout << to_string();
  }
};

/** @brief Compute statistics about the current flow in a network.
 *
 *  @tparam Net Network type.
 *  @param net Network with flow values.
 *  @return FlowStatistics structure.
 *  @throws none
 *  @note Complexity: O(E), and O(S + E) in a network of several sources or
 *        sinks, whose flow is that out of its S sources: an isolated node
 *        is one of them.
 *  @note Thread safety: Thread-safe for read-only access.
 *  @note Exception safety: Basic guarantee.
 *
 *  @ingroup Networks
 */
template <class Net>
FlowStatistics<typename Net::Flow_Type> compute_flow_statistics(const Net &net)
{
  using Flow_Type = typename Net::Flow_Type;

  FlowStatistics<Flow_Type> stats;

  for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      auto arc = it.get_curr();
      stats.total_capacity += arc->cap;

      if (arc->flow == arc->cap)
        ++stats.num_saturated_arcs;
      else if (arc->flow == Flow_Type{0})
        ++stats.num_empty_arcs;
      else
        ++stats.num_partial_arcs;
    }

  // The flow out of every source, that of net.flow_value(), which has none
  // to take in a network of cycles alone, and asks that the flow of several
  // sources reaches the sinks, as a flow that is not complete does not. A
  // network of a user may not have these sets, or get_out_flow()
  if constexpr (requires { net.get_src_nodes().get_it(); net.get_sink_nodes().is_empty();
                           net.get_out_flow(net.get_source()); })
    {
      if (net.is_single_source() and net.is_single_sink())
        stats.total_flow = net.flow_value();
      else if (not net.get_sink_nodes().is_empty())
        for (auto it = net.get_src_nodes().get_it(); it.has_curr(); it.next_ne())
          stats.total_flow += net.get_out_flow(it.get_curr());
    }
  else if (net.is_single_source())
    stats.total_flow = net.flow_value();

  if (stats.total_capacity > Flow_Type{0})
    stats.utilization =
      static_cast<double>(stats.total_flow) / static_cast<double>(stats.total_capacity);

  return stats;
}
}  // namespace Aleph

#endif  // TPL_MAXFLOW_H
