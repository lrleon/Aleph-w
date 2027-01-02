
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

/** @file tpl_mincost.H
 *  @brief Advanced minimum cost flow algorithms.
 *
 *  This file provides additional algorithms for the minimum cost flow problem,
 *  complementing the algorithms in tpl_netcost.H.
 *
 *  ## Algorithms Included
 *
 *  ### Successive Shortest Paths (SSP)
 *  - **Complexity**: O(V * E + A * SP), where SP is the time of a shortest
 *    path and A the number of augmenting paths, at most the flow U if the
 *    capacities are integers
 *  - **Best for**: Sparse graphs with small flow values
 *  - Intuitive algorithm that repeatedly finds min-cost augmenting paths
 *
 *  ### Cost Scaling
 *  - **Complexity**: O(V³ log(V * C)) strongly polynomial
 *  - **Best for**: Dense graphs with large costs
 *  - Uses epsilon-scaling to achieve polynomial time
 *
 *  ### Primal-Dual (Hungarian Method variant)
 *  - **Complexity**: O(V² * E)
 *  - **Best for**: Assignment and transportation problems
 *
 *  ## Comparison
 *
 *  | Algorithm         | Time Complexity     | Best Use Case           |
 *  |-------------------|---------------------|-------------------------|
 *  | Cycle Canceling   | O(V*E²*C*U)         | Simple implementation   |
 *  | Network Simplex   | O(n*m*log(n*C))     | General purpose         |
 *  | SSP (integers)    | O(V*m + U*m*log(V)) | Small flow values       |
 *  | Cost Scaling      | O(V³*log(V*C))      | Dense, large costs      |
 *
 *  @see tpl_netcost.H Basic min-cost flow algorithms
 *  @see tpl_net.H Network flow structures
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_MINCOST_H
#define TPL_MINCOST_H

# include <ah-graph-concepts.H>

#include <cmath>
#include <limits>
#include <queue>
#include <functional>
#include <tpl_netcost.H>
#include <tpl_array.H>
#include <tpl_dynBinHeap.H>
#include <ah-errors.H>

namespace Aleph {

//==============================================================================
// SUCCESSIVE SHORTEST PATHS (SSP) ALGORITHM
//==============================================================================

/** @brief Node info for SSP algorithm.
 *
 *  Stores potential (dual variable) and shortest path information.
 *
 *  @ingroup Networks
 */
template <typename Flow_Type>
struct SSP_Node_Info
{
  Flow_Type potential{0};      ///< Node potential for reduced costs
  Flow_Type distance{0};       ///< Shortest path distance
  bool in_tree{false};         ///< Is node in shortest path tree?
  void *parent_arc{nullptr};   ///< Parent arc in shortest path tree
  void *parent_node{nullptr};  ///< Parent node
  bool forward{true};          ///< Direction of parent arc

  void reset()
  {
    distance = std::numeric_limits<Flow_Type>::max();
    in_tree = false;
    parent_arc = nullptr;
    parent_node = nullptr;
  }
};

/** @brief Access SSP node info.
 *  @ingroup Networks
 */
template <class Net>
inline SSP_Node_Info<typename Net::Flow_Type> &ssp_info(typename Net::Node *p) noexcept
{
  return *static_cast<SSP_Node_Info<typename Net::Flow_Type> *>(NODE_COOKIE(p));
}

/** Whether successive_shortest_paths() adds up the cost of an integer
    flow in 128 bits, exactly, as Howard_Min_Mean_Cycle.H does: GCC and
    Clang have them (`__SIZEOF_INT128__`); clang-cl, which defines that
    macro too, is left out with MSVC. Else it adds up in long long, and a
    product or a sum on the way that does not fit throws. */
#if defined(__SIZEOF_INT128__) and not defined(_MSC_VER)
#define ALEPH_MINCOST_INT128 1
#else
#define ALEPH_MINCOST_INT128 0
#endif

namespace mincost_detail
{
  /// Throws domain_error, as `who`, if `p` has no cookie: the public
  /// helpers read an SSP_Node_Info there, and read a null pointer.
  template <class Node>
  void require_info(Node *p, const char *who)
  {
    ah_domain_error_if(NODE_COOKIE(p) == nullptr)
      << who << ": a node has no SSP_Node_Info in its cookie";
  }

  /// require_info() of each node of `net`.
  template <class Net>
  void require_infos(Net &net, const char *who)
  {
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      require_info(it.get_curr_ne(), who);
  }

  /// What ssp_info() gives, with the sums of costs in Sum.
  template <typename Sum, class Node>
  SSP_Node_Info<Sum> & info(Node *p) noexcept
  {
    return *static_cast<SSP_Node_Info<Sum> *>(NODE_COOKIE(p));
  }

  /// reduced_cost(), computed in Sum.
  template <typename Sum, class Net>
  Sum reduced_cost(const Net &net, typename Net::Arc *arc, bool forward)
  {
    const Sum cost = arc->cost;
    const Sum pi_src = info<Sum>(net.get_src_node(arc)).potential;
    const Sum pi_tgt = info<Sum>(net.get_tgt_node(arc)).potential;
    return forward ? cost + pi_src - pi_tgt : -cost + pi_tgt - pi_src;
  }

  /// a + b in Sum. A sum beyond Sum throws overflow_error if Checked,
  /// as within successive_shortest_paths(), and else, for an integer Sum,
  /// goes to the bound that it passes, as the public helpers did. For a
  /// Wide_Sum, one beyond it is not finite: Checked, a potential of
  /// 1.25 DBL_MAX was infinity, and a reduced cost of it, inf - inf, NaN,
  /// as that of a node that only paths beyond the type reach, which
  /// throws as an integer one does.
  template <bool Checked, typename Sum>
  Sum add_costs(const Sum & a, const Sum & b)
  {
    Sum r = Sum{0};
    bool fits = netcost_detail::add_fits(a, b, r);
    if constexpr (Checked and not std::is_integral_v<Sum>)
      fits = std::isfinite(r.hi);
    ah_overflow_error_if(Checked and not fits)
      << "successive_shortest_paths: a sum of costs does not fit in its type";
    if (fits)
      return r;
    return b > Sum{0} ? std::numeric_limits<Sum>::max() : std::numeric_limits<Sum>::lowest();
  }

  /// reduced_cost(), computed in Sum, an integer type. It throws
  /// overflow_error only if the reduced cost does not fit in Sum, and not
  /// for a sum on the way: if the first sum of its three terms does not
  /// fit, it adds two others first, as one of two pairs of them fits when
  /// the whole does (two of opposite signs do). It does not negate the
  /// cost, whose opposite does not fit for LLONG_MIN: in the residual of
  /// such an arc it overflowed. That of an unsigned type and an arc with
  /// room fits if its sum passes the type as many times, once or none, as
  /// its difference goes below 0: no pair of the terms of 4 + (2^64 - 2)
  /// - 5 fits, and the whole does. The sums are checked at once, with one
  /// exception, as Dijkstra computes one for each arc that it looks at.
  /// That of a floating flow is wide_reduced_cost().
  template <typename Sum, class Net>
  Sum checked_reduced_cost(const Net &net, typename Net::Arc *arc, bool forward)
  {
    const Sum cost = arc->cost;
    const Sum pi_src = info<Sum>(net.get_src_node(arc)).potential;
    const Sum pi_tgt = info<Sum>(net.get_tgt_node(arc)).potential;
    using netcost_detail::add_fits;
    using netcost_detail::sub_fits;
    Sum partial = Sum{0}, r = Sum{0};
    if constexpr (std::is_unsigned_v<Sum>)
      if (forward)
        {
          partial = cost + pi_src;
          ah_overflow_error_if((partial < cost) != (partial < pi_tgt))
            << "successive_shortest_paths: a reduced cost does not fit in its type";
          return partial - pi_tgt;
        }
    const bool fits = forward  // cost + pi_src - pi_tgt, or pi_tgt - pi_src - cost
      ? (add_fits(cost, pi_src, partial) and sub_fits(partial, pi_tgt, r))
        or (sub_fits(cost, pi_tgt, partial) and add_fits(partial, pi_src, r))
      : (sub_fits(pi_tgt, pi_src, partial) and sub_fits(partial, cost, r))
        or (sub_fits(pi_tgt, cost, partial) and sub_fits(partial, pi_src, r));
    ah_overflow_error_if(not fits)
      << "successive_shortest_paths: a reduced cost does not fit in its type";
    return r;
  }

  /// The type in which successive_shortest_paths() adds up the costs, the
  /// potentials and the distances of a flow of type F: twice the precision
  /// of a floating one, so that beside a cost of a far larger magnitude
  /// the small ones still tell two paths apart; that of
  /// netcost_detail::Cost_Sum for the others.
  template <typename F>
  using Path_Sum = std::conditional_t<std::is_floating_point_v<F>, netcost_detail::Wide_Sum<F>,
                                      netcost_detail::Cost_Sum<F>>;

  /// The reduced cost of a residual arc of cost c, from the node whose
  /// info is u to that of v, in twice the precision. If it is not finite,
  /// it adds another pair of its terms first: costs of 0.75 DBL_MAX beside
  /// potentials as large gave a reduced cost that fits as infinity, and
  /// its node, which no other path reached, threw as one that only paths
  /// beyond the type reach.
  template <typename F>
  netcost_detail::Wide_Sum<F> wide_reduced_cost(const SSP_Node_Info<netcost_detail::Wide_Sum<F>> & u,
                                                const SSP_Node_Info<netcost_detail::Wide_Sum<F>> & v,
                                                const F & c) noexcept
  {
    const netcost_detail::Wide_Sum<F> cost(c), r = (u.potential - v.potential) + cost;
    return std::isfinite(r.hi) ? r : (cost - v.potential) + u.potential;
  }

  /// Whether a residual arc of cost c, from the node whose info is u to
  /// that of v, which Dijkstra reached, gives v no lesser distance, for
  /// sure: that of u is not below it, or the rounded parts of the sums
  /// alone tell it. What these leave out, and the rounding of this test,
  /// is within 2 epsilons of their absolute values, and it asks for 8. A
  /// reduced cost taken as zero is not below that of the test. Most of the
  /// arcs need no sum in twice the precision then, and it is inline for
  /// them.
  template <typename F>
  inline bool is_no_shorter(const SSP_Node_Info<netcost_detail::Wide_Sum<F>> & u,
                     const SSP_Node_Info<netcost_detail::Wide_Sum<F>> & v, const F & c) noexcept
  {
    const F & pu = u.potential.hi, & pv = v.potential.hi, & du = u.distance.hi, & dv = v.distance.hi;
    return not (u.distance < v.distance)
      or ((pu - pv) + c) + (du - dv)
        > 8 * std::numeric_limits<F>::epsilon() * (std::abs(pu) + std::abs(pv) + std::abs(c) + du + dv);
  }

  /// A relaxation of Bellman-Ford, a + b, or a - b if `minus`, in Sum. A
  /// potential is never above 0, so a sum beyond the largest number does
  /// not improve it: it saturates, as the potential of a node whose arc of
  /// cost LLONG_MIN has a flow. One below the least number throws
  /// overflow_error if Checked, as within successive_shortest_paths(),
  /// and saturates else, as ssp_init_potentials() did.
  template <bool Checked, typename Sum>
  Sum relax_sum(const Sum & a, const Sum & b, bool minus)
  {
    Sum r = Sum{0};
    if (minus ? netcost_detail::sub_fits(a, b, r) : netcost_detail::add_fits(a, b, r))
      return r;
    const bool above = minus ? b < Sum{0} : b > Sum{0};
    ah_overflow_error_if(Checked and not above)
      << "successive_shortest_paths: a potential does not fit in its type";
    return above ? std::numeric_limits<Sum>::max() : std::numeric_limits<Sum>::lowest();
  }
} // namespace mincost_detail

/** @brief Compute reduced cost of an arc.
 *
 *  The reduced cost is: c(u,v) + π(u) - π(v)
 *  where c is the original cost and π are the node potentials.
 *
 *  For SSP algorithm, potentials are shortest path distances from source.
 *  This formula guarantees non-negative reduced costs when potentials are optimal.
 *
 *  @pre The cookie of each end of `arc` points to an
 *  SSP_Node_Info<Flow_Type>, which the caller sets:
 *  successive_shortest_paths() sets its own while it runs, and leaves
 *  the cookies null.
 *  @throws std::domain_error If an end of `arc` has no cookie.
 *  @note It adds up in Flow_Type: with an integer flow, a cost and
 *  potentials whose sum does not fit in it overflow, as within
 *  successive_shortest_paths() they do not, which adds them up in long
 *  long for an integer flow of fewer bits.
 *
 *  @ingroup Networks
 */
template <class Net>
typename Net::Flow_Type reduced_cost(const Net &net, typename Net::Arc *arc, bool forward)
{
  mincost_detail::require_info(net.get_src_node(arc), "reduced_cost");
  mincost_detail::require_info(net.get_tgt_node(arc), "reduced_cost");
  return mincost_detail::reduced_cost<typename Net::Flow_Type>(net, arc, forward);
}

namespace mincost_detail
{
/// ssp_shortest_path(), with the distances in Sum. If Checked, a node
/// is reached when it is in the tree, and a distance at the largest
/// number is one; a node that only paths beyond Sum reach throws
/// overflow_error once Dijkstra ends, as its potential would not fit. If
/// not, a distance saturates, and one at the largest number is that of
/// a node not reached, as the public helper did.
template <typename Sum, bool Checked, class Net>
bool shortest_path(Net &net, typename Net::Node *source, typename Net::Node *sink)
{
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;
  using Flow_Type = typename Net::Flow_Type;
  constexpr bool wide = std::is_same_v<Sum, netcost_detail::Wide_Sum<Flow_Type>>;

  const Sum INF = std::numeric_limits<Sum>::max();

  // Reset distances
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    info<Sum>(it.get_curr_ne()).reset();

  info<Sum>(source).distance = Sum{0};
  info<Sum>(source).in_tree = true;

  // Checked, the nodes that a path beyond Sum reached: one that no other
  // path reaches throws at the end, and not at once, as a path within Sum
  // may reach it later
  DynList<Node *> beyond;

  // Priority queue: (distance, node)
  using PQ_Entry = std::pair<Sum, Node *>;
  DynBinHeap<PQ_Entry> pq;

  pq.insert({Sum{0}, source});

  while (not pq.is_empty())
    {
      auto [dist, u] = pq.getMin();

      if (dist > info<Sum>(u).distance)
        continue;  // Outdated entry

      // Explore all adjacent arcs
      for (typename Net::Node_Arc_Iterator it(u); it.has_curr(); it.next_ne())
        {
          Arc *arc = it.get_curr_ne();
          Node *v = net.get_connected_node(arc, u);

          // Determine direction and residual capacity
          bool forward = (net.get_src_node(arc) == u);
          Flow_Type residual = forward ? (arc->cap - arc->flow) : arc->flow;

          if (residual <= Flow_Type{0})
            continue;

          // Compute reduced cost. The potentials keep it from being
          // negative but for rounding, or for the margin of the arc (see
          // init_wide_potentials()), which, with costs that are not exact
          // in binary, as tenths, could take a distance down around a
          // cycle forever
          Sum rc;
          if constexpr (wide)
            {
              const Flow_Type cost = forward ? arc->cost : -arc->cost;
              if (info<Sum>(v).in_tree and is_no_shorter(info<Sum>(u), info<Sum>(v), cost))
                continue;
              rc = wide_reduced_cost(info<Sum>(u), info<Sum>(v), cost);
            }
          else if constexpr (Checked)
            rc = mincost_detail::checked_reduced_cost<Sum>(net, arc, forward);
          else
            rc = mincost_detail::reduced_cost<Sum>(net, arc, forward);
          if constexpr (std::is_floating_point_v<Flow_Type>)
            if (rc < Sum{0})
              rc = Sum{0};

          // Relaxation. Checked, a path beyond Sum improves no node
          // reached, and one at the largest number is a distance: two
          // parallel arcs of costs 0 and LLONG_MAX threw, and one of
          // LLONG_MAX had no flow. Not checked, a distance saturates, and
          // one at the largest number is that of a node not reached
          const Sum INF_D = std::numeric_limits<Sum>::max();
          const Sum ud = info<Sum>(u).distance;
          Sum new_dist;
          bool improves;
          if constexpr (Checked)
            {
              bool fits;
              if constexpr (std::is_integral_v<Sum>)
                fits = netcost_detail::add_fits(ud, rc, new_dist);
              else
                {
                  new_dist = ud + rc;
                  fits = std::isfinite(new_dist.hi);  // infinity, or a NaN, is beyond
                }
              if (not fits and not info<Sum>(v).in_tree)
                beyond.append(v);
              improves = fits and (not info<Sum>(v).in_tree or new_dist < info<Sum>(v).distance);
            }
          else
            {
              if constexpr (std::is_integral_v<Flow_Type>)
                new_dist = rc > 0 and ud >= INF_D - rc ? INF_D : ud + rc;
              else
                new_dist = ud + rc;
              improves = new_dist < info<Sum>(v).distance;
            }
          if (improves)
            {
              info<Sum>(v).distance = new_dist;
              info<Sum>(v).in_tree = true;
              info<Sum>(v).parent_arc = arc;
              info<Sum>(v).parent_node = u;
              info<Sum>(v).forward = forward;
              pq.insert({new_dist, v});
            }
        }
    }

  if constexpr (Checked)
    {
      for (auto it = beyond.get_it(); it.has_curr(); it.next_ne())
        ah_overflow_error_if(not info<Sum>(it.get_curr()).in_tree)
          << "successive_shortest_paths: a distance does not fit in its type";
      return info<Sum>(sink).in_tree;
    }
  return info<Sum>(sink).distance < INF;
}
} // namespace mincost_detail

/** @brief Find shortest path using Dijkstra with potentials.
 *
 *  Uses reduced costs to ensure non-negative edge weights.
 *
 *  @return true if sink is reachable, false otherwise.
 *  @pre The cookie of each node points to an SSP_Node_Info<Flow_Type>,
 *  which the caller sets: successive_shortest_paths() sets its own
 *  while it runs, and leaves the cookies null.
 *  @throws std::domain_error If a node has no cookie.
 *  @note It adds up the distances in Flow_Type: with an integer flow,
 *  a distance beyond it is the largest number, as that of a node that it
 *  does not reach, and a reduced cost beyond it overflows.
 *  successive_shortest_paths() adds them up in long long within, for an
 *  integer flow of fewer bits, and in twice the precision of Flow_Type
 *  for a floating one.
 *  @ingroup Networks
 */
template <class Net>
bool ssp_shortest_path(Net &net, typename Net::Node *source, typename Net::Node *sink)
{
  mincost_detail::require_infos(net, "ssp_shortest_path");
  return mincost_detail::shortest_path<typename Net::Flow_Type, false>(net, source, sink);
}

/** @brief Compute minimum cost maximum flow using Successive Shortest Paths.
 *
 *  The SSP algorithm works by repeatedly:
 *  1. Finding the shortest (minimum cost) augmenting path
 *  2. Sending as much flow as possible along this path
 *  3. Updating node potentials to maintain non-negative reduced costs
 *
 *  This is equivalent to primal-dual method for min-cost flow.
 *
 *  With a floating flow, the arc that bounds a path is filled to its
 *  capacity exactly, and the residues of rounding that the paths leave
 *  go back at the end, as those of the maximum flows (see
 *  net_detail::return_dust()): every arc keeps its flow within [0, cap],
 *  and every node within the tolerance of check_node(), so that the
 *  network simplex takes the flow.
 *
 *  ## Complexity
 *  O(A * (E + V log V)), where A is the number of augmenting paths, after
 *  the O(V * E) of Bellman-Ford. With integer capacities A is at most the
 *  max flow value, so it is best when that is small. With floating ones the
 *  value does not bound A: m parallel arcs of capacity 1/m carry a flow of
 *  1 in m paths.
 *
 *  ## Algorithm Steps
 *  1. Initialize the potentials with Bellman-Ford, from the flow that the
 *     network has, whose residual graph must have no negative cycle
 *  2. While augmenting path exists (Dijkstra with reduced costs):
 *     a. Find minimum capacity on path
 *     b. Augment flow
 *     c. Update potentials: π(v) += d(v)
 *
 *  @tparam Net Network type (must be Net_Cost_Graph or compatible).
 *  @param[in,out] net Flow network with costs (flow values are modified in place).
 *  @return Pair of (max_flow, min_cost), of the whole flow, with what the
 *          network had: on a second run, the same. With a floating flow,
 *          the cost adds up arc by arc in the type: a product or a sum on
 *          the way beyond it is infinite, and then the cost is infinite,
 *          or NaN if it meets one of the other sign, as flows of 2
 *          through arcs of costs -0.75 DBL_MAX and 0.75 DBL_MAX, whose
 *          cost is 0.
 *
 *  @throws std::domain_error If the network does not have a single source and
 *          single sink, if the initial residual graph has a negative-cost
 *          cycle, wherever it is (via ssp_init_potentials): no path from the
 *          source cancels it, and the flow would not be of least cost; or
 *          if the maximum flow is infinite, as through a path from the
 *          source to the sink of arcs of infinite capacity, which has no
 *          cost to minimize: the paths of less cost may have been taken
 *          before it, and their flows go back.
 *
 *  @throws std::overflow_error If the cost of the flow does not fit in
 *          Flow_Type, as that of a flow of 3 through an arc of cost 1e9
 *          in an int; with a compiler without integers of 128 bits
 *          (ALEPH_MINCOST_INT128), as MSVC, also if the product of the
 *          flow and the cost of an arc, or a sum of those in the order
 *          of the arcs, does not fit in long long, as 10 times 1e18
 *          beside 10 times -1e18; or if a sum of costs within, a
 *          potential below
 *          the least number, a reduced cost, or the distance of a node
 *          that only paths beyond the type reach, does not fit in long
 *          long, or in Flow_Type if it is not an integer of fewer bits
 *          (with a floating flow, a reduced cost beyond the type is that
 *          of a path beyond it: it throws only as the distance of a node
 *          that only such paths reach);
 *          so it may throw though the cost of the flow fits, as with an
 *          arc of cost LLONG_MIN beside one of cost 0. A distance at the
 *          largest number is one: an arc of cost LLONG_MAX takes its
 *          flow, as one of cost DBL_MAX with a double flow. They
 *          saturated: a path of arcs of cost 2^61 in a long long was not
 *          taken, and a negative cycle whose sums passed the least
 *          number was not seen; such a cycle throws overflow_error, and
 *          not domain_error. The sums are in long long for an integer
 *          flow of fewer bits, so that they do not overflow with costs
 *          that fit.
 *
 *  @note **Exception safety:** strong guarantee — if the function throws,
 *        the network's flow values are not modified.
 *
 *  With a floating flow, the potentials and the distances of Dijkstra are
 *  sums in twice the precision of the costs, and they are not compared
 *  within a tolerance of the largest cost of the network: a cost of a far
 *  larger magnitude, as a large penalty, does not hide a negative cycle,
 *  nor a cheaper path, among the other arcs. A cycle is negative if its
 *  costs add up below zero with the margin of the rounding of each one, 4
 *  epsilons of it (see netcost_detail::cost_with_margin()): one of cost
 *  zero but for that rounding, as 0.3 - 0.2 - 0.1, is not. With such a
 *  cycle among the residual arcs of the entry, the first potentials come
 *  from the least paths of the costs with those margins. Dijkstra takes a
 *  negative reduced cost, a residue of the rounding of the sums or of
 *  those margins, as zero.
 *
 *  @note The limits of a floating flow. The sums of the potentials and of
 *  the distances round to some 2e-31 of the costs that they add up, 4
 *  epsilons squared for each of them: a difference of cost below that is
 *  not seen, as one of 1e-15 beside an arc of cost 1e17. So a negative
 *  cycle may go unseen if its costs add up to less than that of those
 *  along the least path that leads to it, and a network with costs below
 *  zero that add up to more than 2^52, some 4.5e15, times the costs of a
 *  cycle may throw domain_error for a negative cycle that it does not
 *  have. The cost of the flow that it gives is a sum in the type of the
 *  costs, with its rounding. With a cycle of cost zero but for its
 *  rounding among the residual arcs, a path is the least one only within
 *  the margins of its own costs, 4 epsilons of their absolute values: a
 *  cheaper one through costs of a far larger magnitude may not be taken,
 *  if it is cheaper by less than 4 epsilons of them. A cost below 1e-292
 *  in absolute value has the margin of that number: a cycle of such costs
 *  is negative only if they add up below -9e-308 for each of its arcs. An
 *  integer flow compares exactly.
 *  solve_transshipment(), solve_assignment() and solve_transportation()
 *  run it.
 *
 *  @par Example
 *  ```cpp
 *  Net_Cost_Graph<> net;
 *  // ... build network with costs ...
 *  auto [flow, cost] = successive_shortest_paths(net);
 *  ```
 *
 *  @see max_flow_min_cost_by_cycle_canceling
 *  @see max_flow_min_cost_by_network_simplex
 *  @ingroup Networks
 */
template <class Net>
std::pair<typename Net::Flow_Type, typename Net::Flow_Type> successive_shortest_paths(Net &net);

namespace mincost_detail
{
/// The least paths to each node over the residual arcs, from every node at
/// zero, of a floating flow: Bellman-Ford, with the costs added up in
/// twice the precision of their type (see netcost_detail::Wide_Sum), each
/// one with the margin of its rounding if `margin` (see
/// netcost_detail::cost_with_margin()). A tolerance of the largest cost of
/// the network hid the negative cycles of the small ones.
///
/// The cookie of each node points to an SSP_Node_Info of those sums, which
/// gets the potential of the node, and the arc that lowered it last, from
/// its parent, or none. Whether the passes settle: n - 1 of them reach the
/// least paths, and one more that still lowers a node tells a cycle below
/// zero, whose potentials are of no use. Without nodes there is no pass,
/// and no cycle.
template <class Net>
bool wide_least_paths(Net &net, const bool margin)
{
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;
  using Flow_Type = typename Net::Flow_Type;
  using Wide = netcost_detail::Wide_Sum<Flow_Type>;

  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    info<Wide>(it.get_curr_ne()) = SSP_Node_Info<Wide>{};

  // Whether the potential of p is above that of q plus the cost of the
  // residual arc from q to p, which is `arc` if `forward` and its mirror
  // else: it goes down to it, and the arc is that of p. Most of the arcs
  // need no sum to tell that they do not: its margin only makes a cost
  // larger
  auto relaxes = [margin](Node *p, Node *q, Arc *arc, const bool forward)
    {
      const Flow_Type cost = forward ? arc->cost : -arc->cost;
      auto & i = info<Wide>(p);
      const Wide & from = info<Wide>(q).potential;
      if (sum_is_not_below(from, Wide(cost), i.potential))
        return false;
      const Wide d = from + (margin ? netcost_detail::cost_with_margin(cost) : Wide(cost));
      if (not (d < i.potential))
        return false;
      i.potential = d;
      i.parent_node = q;
      i.parent_arc = arc;
      i.forward = forward;
      return true;
    };

  const size_t n = net.vsize();
  for (size_t i = 0; i < n; ++i)
    {
      bool relaxed = false;
      for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        {
          auto arc = it.get_curr_ne();
          auto src = net.get_src_node(arc);
          auto tgt = net.get_tgt_node(arc);
          if (arc->cap > arc->flow and relaxes(tgt, src, arc, true))
            relaxed = true;
          if (arc->flow > 0 and relaxes(src, tgt, arc, false))
            relaxed = true;
        }
      if (not relaxed)
        return true;
    }
  return n == 0;
}

/// The first potentials of successive_shortest_paths() for a floating
/// flow, in twice the precision of its costs: those that the least paths
/// of wide_least_paths() leave. No reduced cost is then below zero, but
/// for the rounding of those sums, which Dijkstra takes as zero. Whether
/// there is no negative cycle.
///
/// If the passes do not settle, a cycle adds up below zero. It is a
/// negative one only if it does so with the margins of the rounding of
/// its costs too: a cycle of cost zero but for that rounding, as 0.3 -
/// 0.2 - 0.1, is not. Around such a cycle the costs have no least paths:
/// the potentials are then those of the costs with their margins. No
/// reduced cost is below zero by more than the margin of its arc, and so
/// it goes on: Dijkstra takes it as zero, and the distances that it adds
/// to the potentials leave that of each arc no lower than it was, or than
/// zero. So a path is the least one within the margins of its own costs,
/// whatever the other costs are. Without such a cycle they do not serve:
/// beside far costs, whose margins are as large as the small costs, the
/// least paths with them are others.
///
/// A potential that is not finite throws overflow_error: its path adds up
/// beyond the type. If the way up from its node goes round a cycle, it is
/// a negative one, which took it there: nothing is below minus infinity,
/// and the passes settle.
template <class Net>
bool init_wide_potentials(Net &net)
{
  if (not wide_least_paths(net, false) and not wide_least_paths(net, true))
    return false;

  using Node = typename Net::Node;
  using Wide = netcost_detail::Wide_Sum<typename Net::Flow_Type>;
  bool fits = true;
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    if (Node *p = it.get_curr_ne(); not std::isfinite(info<Wide>(p).potential.hi))
      {
        for (size_t i = net.vsize(); i > 0 and p != nullptr; --i)
          p = static_cast<Node *>(info<Wide>(p).parent_node);
        if (p != nullptr)
          return false;  // n steps up, and no root
        fits = false;
      }
  ah_overflow_error_if(not fits)
    << "successive_shortest_paths: a sum of costs does not fit in its type";
  return true;
}

/// ssp_init_potentials() for floating costs, whose potentials are in their
/// type, and not in twice its precision. The potential of each node is the
/// plain sum of the costs down the tree of the least paths of
/// wide_least_paths(), so that the reduced cost of each arc of the tree is
/// zero, exactly, as Dijkstra adds them up, and that of no other arc is
/// below zero, but for the rounding of those sums. The sums that the
/// passes leave, rounded, would not do: after a cost below zero their
/// rounding adds up along a path of many arcs, which loses to a dearer
/// arc.
///
/// If the passes do not settle, or settle with a cycle among the arcs that
/// lowered the nodes, and no tree, the tree is that of the costs with
/// their margins (see init_wide_potentials()), and the potential of each
/// node, the plain sum down it of each cost with its margin, rounded,
/// which is not below the cost. The reduced cost of an arc of that tree is
/// zero or below it, and that of no arc is below zero by more than the
/// margin of its own cost, but for the rounding of those sums.
///
/// While it runs, the cookies of the nodes point to infos of its own. On
/// exit each node has the cookie that it had, and its info what it had,
/// but for the potential; with a negative cycle, or if something throws,
/// its potential too.
template <class Net>
bool init_plain_potentials(Net &net)
{
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;
  using Flow_Type = typename Net::Flow_Type;
  using Wide = netcost_detail::Wide_Sum<Flow_Type>;

  // The infos of the nodes, as the iterator goes, and their cookies, which
  // go back on every exit, with the new potentials if there are some
  const size_t n = net.vsize();
  Array<SSP_Node_Info<Wide>> infos(n, SSP_Node_Info<Wide>{});
  Array<void *> cookies;
  cookies.reserve(n);
  Array<Node *> way;
  way.reserve(n);
  struct Cookies_Back
  {
    Net & net;
    const Array<SSP_Node_Info<Wide>> & infos;
    const Array<void *> & cookies;
    bool found = false;  // whether there are new potentials

    ~Cookies_Back()
    {
      size_t k = 0;
      for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne(), ++k)
        {
          auto p = it.get_curr_ne();
          NODE_COOKIE(p) = cookies(k);
          if (found)
            info<Flow_Type>(p).potential = infos(k).potential.hi;
        }
    }
  };
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      auto p = it.get_curr_ne();
      cookies.append(NODE_COOKIE(p));
      NODE_COOKIE(p) = &infos(cookies.size() - 1);
    }
  Cookies_Back back{net, infos, cookies};

  // The plain sums down the tree: of the costs or, if `margin`, of each
  // cost with its margin, rounded. A node is done when its potential is
  // the plain one: a root, which no arc lowered, has it, 0. Each other
  // node goes up to its first ancestor that is done, and the nodes on the
  // way get theirs coming back down, each from its parent. Whether there
  // is such a tree: a way of n nodes that are not done goes round a cycle,
  // which the passes leave, though they settle, if it adds up to zero and
  // the rounding of the sums beside a far cost lowered it once
  auto done = [](Node *p) { return info<Wide>(p).in_tree or info<Wide>(p).parent_node == nullptr; };
  auto add_up = [&net, &done, &way, n](const bool margin)
    {
      way.empty();
      for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        {
          for (Node *p = it.get_curr_ne(); not done(p); p = static_cast<Node *>(info<Wide>(p).parent_node))
            {
              if (way.size() == n)
                return false;
              way.append(p);
            }
          while (not way.is_empty())
            {
              auto & i = info<Wide>(way.remove_last());
              const Flow_Type cost = static_cast<Arc *>(i.parent_arc)->cost;
              const Flow_Type step = i.forward ? cost : -cost;
              i.potential = info<Wide>(static_cast<Node *>(i.parent_node)).potential.hi
                + (margin ? netcost_detail::cost_with_margin(step).hi : step);
              i.in_tree = true;
            }
        }
      return true;
    };

  // Around a cycle below zero by a rounding alone, of its costs or of the
  // sums, the tree is that of the costs with their margins; if there is
  // none either, the cycle is a negative one
  back.found = (wide_least_paths(net, false) and add_up(false))
    or (wide_least_paths(net, true) and add_up(true));
  return back.found;
}

/// ssp_init_potentials(), with the potentials in the integer type Sum.
/// If Checked, a sum below Sum throws overflow_error: it saturated, and
/// a negative cycle whose sums passed the least number was not seen.
template <typename Sum, bool Checked, class Net>
bool init_integer_potentials(Net &net)
{
  const Sum INF    = std::numeric_limits<Sum>::max();
  const size_t n = net.vsize();

  // A sum below Sum throws if Checked; else, and above it, it saturates
  auto sat_add = [](Sum a, Sum b) { return relax_sum<Checked>(a, b, false); };
  auto sat_sub = [](Sum a, Sum b) { return relax_sum<Checked>(a, b, true); };

  // Initialize distances: 0, through the arc from the virtual node
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    info<Sum>(it.get_curr_ne()).potential = 0;

  // Bellman-Ford: relax all edges n-1 times
  for (size_t i = 0; i < n - 1; ++i)
    {
      bool changed = false;
      for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        {
          auto arc = it.get_curr_ne();
          auto src = net.get_src_node(arc);
          auto tgt = net.get_tgt_node(arc);

          // Forward arc (if has residual capacity)
          if (arc->cap > arc->flow)
            {
              Sum d = info<Sum>(src).potential;
              if (d < INF)
                {
                  Sum new_d = sat_add(d, Sum(arc->cost));
                  if (new_d < info<Sum>(tgt).potential)
                    {
                      info<Sum>(tgt).potential = new_d;
                      changed = true;
                    }
                }
            }

          // Backward arc (if has flow to cancel)
          if (arc->flow > 0)
            {
              Sum d = info<Sum>(tgt).potential;
              if (d < INF)
                {
                  Sum new_d = sat_sub(d, Sum(arc->cost));  // backward: cost is negated
                  if (new_d < info<Sum>(src).potential)
                    {
                      info<Sum>(src).potential = new_d;
                      changed = true;
                    }
                }
            }
        }
      if (not changed)
        break;
    }

  // Negative-cycle detection: one extra relaxation pass.
  // If any edge can still be relaxed, the residual graph has a negative cycle.
  for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      auto arc = it.get_curr_ne();
      auto src = net.get_src_node(arc);
      auto tgt = net.get_tgt_node(arc);

      if (arc->cap > arc->flow)
        {
          Sum d = info<Sum>(src).potential;
          if (d < INF and sat_add(d, Sum(arc->cost)) < info<Sum>(tgt).potential)
            return false;
        }

      if (arc->flow > 0)
        {
          Sum d = info<Sum>(tgt).potential;
          if (d < INF and sat_sub(d, Sum(arc->cost)) < info<Sum>(src).potential)
            return false;
        }
    }

  return true;
}
} // namespace mincost_detail

/** @brief Initialize potentials using Bellman-Ford.
 *
 *  Computes the shortest path distances in the residual graph of the flow
 *  of the network from a virtual node joined to every node by an arc of
 *  cost 0, which serve as initial potentials to ensure reduced costs are
 *  non-negative. From the source, it did not see the negative cycles that
 *  the source does not reach. With floating costs, the sums are in twice
 *  the precision of the costs, so that a cost of a far larger magnitude
 *  does not hide a negative cycle, nor a cheaper path, of the small
 *  ones; and a cycle is negative only if its costs add up below zero
 *  with the margin of the rounding of each one (see
 *  netcost_detail::cost_with_margin()): not one of cost zero but for
 *  that rounding, as 0.3 - 0.2 - 0.1. The potential of a node is then
 *  the plain sum of the costs down the tree of those least paths: the
 *  reduced cost of an arc of the tree is zero, and that of another arc
 *  may be below zero by the rounding of those sums, which Dijkstra takes
 *  as zero. With a cycle of cost zero but for that rounding, the tree is
 *  that of the least paths of the costs with their margins, and the
 *  potential, the sum of each cost with its margin: the reduced cost of
 *  an arc may then be below zero by the margin of its own cost.
 *
 *  @tparam Net Network type (must be Net_Cost_Graph or compatible).
 *  @param[in,out] net Flow network with costs.
 *  @param[in] source Kept for compatibility: the distances are not from it.
 *  @return true if no negative cycle detected, false otherwise.
 *  @pre The cookie of each node points to an SSP_Node_Info<Flow_Type>,
 *  which the caller sets: successive_shortest_paths() sets its own
 *  while it runs, and leaves the cookies null.
 *  @throws std::domain_error If a node has no cookie.
 *  @note It adds up the potentials in Flow_Type: after far costs, they
 *  round to the digits of those. successive_shortest_paths() adds them up
 *  in long long, for an integer flow of fewer bits, and in twice the
 *  precision of Flow_Type for a floating one. With an integer flow, a
 *  potential beyond it is the bound that it passes, and a negative cycle
 *  whose sums pass the least number may not be seen;
 *  successive_shortest_paths() throws overflow_error there. With a
 *  floating flow, a potential whose path
 *  adds up beyond the type is not finite, and a negative cycle after it
 *  is not seen; successive_shortest_paths() throws overflow_error there
 *  too. With a negative cycle, or if something throws, each node of a
 *  floating flow keeps the potential that it had; with an integer flow,
 *  it has what the passes left in it.
 *  @ingroup Networks
 */
template <class Net>
bool ssp_init_potentials(Net &net, [[maybe_unused]] typename Net::Node *source)
{
  mincost_detail::require_infos(net, "ssp_init_potentials");
  using Flow_Type = typename Net::Flow_Type;
  if constexpr (std::is_floating_point_v<Flow_Type>)
    return mincost_detail::init_plain_potentials(net);
  else
    return mincost_detail::init_integer_potentials<Flow_Type, false>(net);
}

template <FlowNetwork Net>
std::pair<typename Net::Flow_Type, typename Net::Flow_Type> successive_shortest_paths(Net &net)
{
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;
  using Flow_Type = typename Net::Flow_Type;
  using Sum = mincost_detail::Path_Sum<Flow_Type>;
  using Total = netcost_detail::Cost_Sum<Flow_Type>;

  ah_domain_error_if(not(net.is_single_source() and net.is_single_sink()))
    << "Network must have single source and single sink";

  Node *source = net.get_source();
  Node *sink = net.get_sink();

  // Allocate node info; fixed size, no reallocation, so element addresses are stable
  Array<SSP_Node_Info<Sum>> node_info(net.vsize(), SSP_Node_Info<Sum>{});
  size_t idx = 0;
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne(), ++idx)
    NODE_COOKIE(it.get_curr_ne()) = &node_info(idx);

  // RAII: clear node cookies on every exit path so callers never see
  // dangling pointers into the local node_info vector.
  struct CookieClearer
  {
    Net &net_;
    ~CookieClearer()
    {
      for (Node_Iterator<Net> it(net_); it.has_curr(); it.next_ne())
        NODE_COOKIE(it.get_curr_ne()) = nullptr;
    }
  } cookie_clearer{net};

  // Initialize potentials using Bellman-Ford to handle possible negative costs
  bool no_cycle;
  if constexpr (std::is_floating_point_v<Flow_Type>)
    no_cycle = mincost_detail::init_wide_potentials(net);
  else
    no_cycle = mincost_detail::init_integer_potentials<Sum, true>(net);
  ah_domain_error_if(not no_cycle)
    << "successive_shortest_paths: negative-cost cycle detected in residual graph";

  // The flows, which go back if something throws, for the strong
  // guarantee: Dijkstra allocates its heap after a path has changed them
  struct Flows_Back
  {
    Net &net_;
    Array<Flow_Type> saved;
    bool done = false;
    ~Flows_Back()
    {
      if (done)
        return;
      size_t i = 0;
      for (Arc_Iterator<Net> it(net_); it.has_curr(); it.next_ne(), ++i)
        it.get_curr_ne()->flow = saved(i);
    }
  } flows_back{net, Array<Flow_Type>(net.get_num_arcs(), Flow_Type{0})};
  {
    size_t i = 0;
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne(), ++i)
      flows_back.saved(i) = it.get_curr_ne()->flow;
  }

  // Main loop: find shortest augmenting paths. A source that is the sink
  // has none: the empty path from it to itself, which it took, augmented
  // nothing, and the loop did not end
  while (source != sink and mincost_detail::shortest_path<Sum, true>(net, source, sink))
    {
      // Find minimum residual capacity on path. One of arcs of infinite
      // capacity has none: the maximum flow is infinite, and the flows go
      // back to those of the entry. It took that path forever, as the
      // residual of an arc of infinite capacity and flow, inf - inf, is NaN
      using Limits = std::numeric_limits<Flow_Type>;
      Flow_Type path_flow = Limits::has_infinity ? Limits::infinity() : Limits::max();
      for (Node *v = sink; v != source;)
        {
          Arc *arc = static_cast<Arc *>(mincost_detail::info<Sum>(v).parent_arc);
          bool forward = mincost_detail::info<Sum>(v).forward;

          Flow_Type residual = forward ? (arc->cap - arc->flow) : arc->flow;
          path_flow = std::min(path_flow, residual);

          v = static_cast<Node *>(mincost_detail::info<Sum>(v).parent_node);
        }
      if constexpr (Limits::has_infinity)
        ah_domain_error_if(path_flow == Limits::infinity())
          << "successive_shortest_paths: the maximum flow is infinite, through a "
          << "path of arcs of infinite capacity from the source to the sink";

      // Augment flow. With a floating flow, flow + (cap - flow) may come
      // out an ulp above cap: the arc that bounds the path is filled to
      // its capacity, exactly, and a flow that goes down next to zero is
      // zero, as along the augmenting paths of the maximum flows
      for (Node *v = sink; v != source;)
        {
          Arc *arc = static_cast<Arc *>(mincost_detail::info<Sum>(v).parent_arc);

          if (mincost_detail::info<Sum>(v).forward)
            net_detail::add_flow(arc, path_flow);
          else
            net_detail::subtract_flow(arc, path_flow);

          v = static_cast<Node *>(mincost_detail::info<Sum>(v).parent_node);
        }

      // Update potentials for reachable nodes, those in the tree; track max
      // updated potential and max distance for the unreachable-node shift
      // below.
      Sum max_potential = std::numeric_limits<Sum>::lowest();
      Sum max_distance  = Sum{0};
      for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        if (auto p = it.get_curr_ne(); mincost_detail::info<Sum>(p).in_tree)
          {
            max_distance  = std::max(max_distance, mincost_detail::info<Sum>(p).distance);
            mincost_detail::info<Sum>(p).potential =
              mincost_detail::add_costs<true>(mincost_detail::info<Sum>(p).potential,
                                              mincost_detail::info<Sum>(p).distance);
            max_potential = std::max(max_potential, mincost_detail::info<Sum>(p).potential);
          }

      // Unreachable nodes are assigned potential = max_potential + max_distance.
      // This ensures that for any residual arc (u→v) with u unreachable and v
      // reachable, the reduced cost remains non-negative: the shift by
      // max_distance dominates the largest finite d(v) seen in Dijkstra.
      // Saturate to avoid integer overflow when both terms are large: no
      // reduced cost reads it. Such a node is not reached again, as a path
      // adds residual arcs only between the nodes that it goes through,
      // which were reached, and Dijkstra skips an arc without residual
      // before it reads a potential. Checked, a node apart threw for a
      // path of arcs of cost 2^61 in a long long
      const Sum unreachable_potential =
        mincost_detail::add_costs<false>(max_potential, max_distance);

      for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        if (auto p = it.get_curr_ne(); not mincost_detail::info<Sum>(p).in_tree)
          mincost_detail::info<Sum>(p).potential = unreachable_potential;
    }

  // The residues of rounding that the paths leave go back, as those of
  // the maximum flows; before the flows are done, so that an allocation
  // that throws in it takes them back to those of the entry
  net_detail::return_dust(net, source, sink);

  // The cost of the whole flow, with what the network had, in Total, and
  // then in the type of the flow, if it fits there; else the flows go
  // back to those of the entry. In an int, a flow of 3 through an arc of
  // cost 1e9 overflowed it. An integer cost adds up in 128 bits, where
  // the compiler has them: a product of two numbers of 64 bits fits
  // there, but not always a sum of two of them, which wraps around; the
  // sum counts how many times it does, up or down, and the cost fits only
  // if those cancel and what is left fits in the type. The count and the
  // sum, modulo 2^128, do not hang on the order of the arcs: 32 arcs of
  // flow 2^60 and cost 2^62 before 32 of cost -2^62 overflowed, and not
  // interleaved. In long long, costs of 3e18, 3e18, -3e18 and -3e18 along
  // a path of flow 2 overflowed in that order, and not in another. An
  // unsigned cost of 64 bits adds up in 128 bits without a sign, where
  // the product of two of them fits: with a sign, (2^64 - 1)^2 did not
  Total total{0};
  bool fits = true;
#if ALEPH_MINCOST_INT128
  if constexpr (std::is_integral_v<Total>)
    {
      __extension__ typedef __int128 Signed_Exact;
      __extension__ typedef unsigned __int128 Unsigned_Exact;
      using Exact = std::conditional_t<std::is_signed_v<Total>, Signed_Exact, Unsigned_Exact>;
      Exact exact = 0;
      std::ptrdiff_t wraps = 0;  // the cost is exact + wraps * 2^128
      for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        {
          const Exact product = Exact(it.get_curr_ne()->flow) * Exact(it.get_curr_ne()->cost);
          if (__builtin_add_overflow(exact, product, &exact))
            wraps += product > 0 ? 1 : -1;
        }
      fits = wraps == 0 and exact >= Exact(std::numeric_limits<Flow_Type>::min())
             and exact <= Exact(std::numeric_limits<Flow_Type>::max());
      if (fits)
        total = Total(exact);
    }
  else
#endif
  for (Arc_Iterator<Net> it(net); fits and it.has_curr(); it.next_ne())
    {
      Total product;
      fits = netcost_detail::mul_fits(Total(it.get_curr_ne()->flow), Total(it.get_curr_ne()->cost), product)
             and netcost_detail::add_fits(total, product, total);
    }
  if constexpr (std::is_integral_v<Flow_Type>)
    fits = fits and total >= Total(std::numeric_limits<Flow_Type>::min())
           and total <= Total(std::numeric_limits<Flow_Type>::max());
  ah_overflow_error_if(not fits)
    << "successive_shortest_paths: the cost of the flow does not fit in its type";
  flows_back.done = true;

  // The value and the cost of the whole flow, with what the network had
  return {net.flow_value(), Flow_Type(total)};
}

/** @brief Functor wrapper for SSP algorithm.
 *  @ingroup Networks
 */
template <class Net>
struct Successive_Shortest_Paths
{
  std::pair<typename Net::Flow_Type, typename Net::Flow_Type> operator()(Net &net) const
  {
    return successive_shortest_paths(net);
  }
};

//==============================================================================
// MINIMUM COST FLOW WITH DEMAND (TRANSSHIPMENT)
//==============================================================================

/** @brief Node with supply/demand for transshipment problems.
 *
 *  Positive demand = source (supplies flow)
 *  Negative demand = sink (consumes flow)
 *  Zero demand = transshipment node
 *
 *  @ingroup Networks
 */
template <typename Flow_Type>
struct Transshipment_Node_Info
{
  Flow_Type demand{0};  ///< Positive = supply, negative = demand
};

/** @brief Result of transshipment problem.
 *  @ingroup Networks
 */
template <typename Flow_Type>
struct TransshipmentResult
{
  bool feasible{false};     ///< Is every supply shipped and every demand received?
  Flow_Type total_cost{0};  ///< Total transportation cost
  Flow_Type total_flow{0};  ///< Total flow shipped
};

/** @brief Solve minimum cost transshipment problem.
 *
 *  Given a network where nodes have supply/demand values, find the minimum
 *  cost way to satisfy all demands from supplies.
 *
 *  This is solved by:
 *  1. Creating a super-source connected to all supply nodes
 *  2. Creating a super-sink connected from all demand nodes, and joining
 *     to them, with arcs of capacity 0, the other sources and sinks, as a
 *     node without arcs in that supplies nothing
 *  3. Solving min-cost max-flow
 *  4. Checking that each supply is shipped and each demand received:
 *     that the flow fills each arc of the super nodes, but for rounding.
 *     The total alone took, with a floating flow, a demand far smaller
 *     than the others that nothing reached
 *
 *  With a floating flow, a node may lack 1e-9 of its supply or demand. If
 *  it lacks more, that is rounding if it is within an epsilon of the
 *  supplies, the demands and the capacities that make the cut which stops
 *  the flow, or within 1000 of them if the node lacks a thousandth of what
 *  it supplies or needs at most, as when the user adds up a supply from
 *  hundreds of demands (see net_detail::lacks_only_rounding()). What ships
 *  in the rest of the network does not count.
 *
 *  @tparam Net Network type with cost.
 *  @tparam GetDemand Functor to get node demand.
 *  @param net Network with costs.
 *  @param get_demand Function returning demand for each node.
 *  @return TransshipmentResult with feasibility and cost.
 *
 *  @throws std::range_error if the demand of a node is the least number
 *  of a signed integer type, as INT_MIN, whose negation does not fit (one
 *  above it, as INT_MIN + 1, is a demand), or if the supplies add up
 *  beyond the type, and the demands to the same; before anything changes.
 *  @throws std::bad_alloc if there is not enough memory,
 *  std::domain_error if the network has a cycle of negative cost, also
 *  without supplies, or std::overflow_error if the cost of the flow, or a
 *  sum of costs within, does not fit, as successive_shortest_paths(). Then
 *  the arcs have the flows that they had on entry, and the super nodes are
 *  removed, unless their removal, which allocates, fails too.
 *
 *  @note The network topology (nodes and arcs) is preserved: temporary
 *  super-source/super-sink nodes are removed before returning. However,
 *  `arc->flow` fields on **original** arcs are modified to reflect the
 *  optimal transshipment flow. The flow starts at zero: a flow that the
 *  arcs had on entry, as that of a call before, does not count, and every
 *  return leaves that of these demands, zero if nothing is shipped.
 *  `NODE_COOKIE` on all nodes is overwritten during computation and should
 *  not be relied upon after the call.
 *
 *  @note `get_demand` is called once for each node, before any flow
 *  changes: one that reads the flows of the network reads those of the
 *  entry.
 *
 *  @note With floating costs, see the limits of
 *  successive_shortest_paths().
 *
 *  @par Example
 *  ```cpp
 *  Net_Cost_Graph<> net;
 *  // ... build network ...
 *
 *  std::map<Node*, double> demands;
 *  demands[factory] = 100;   // supplies 100
 *  demands[warehouse] = 0;   // transshipment
 *  demands[customer] = -100; // demands 100
 *
 *  auto result = solve_transshipment(net, [&](Node* n) {
 *    return demands[n];
 *  });
 *  ```
 *
 *  @ingroup Networks
 */
template <class Net, class GetDemand>
TransshipmentResult<typename Net::Flow_Type> solve_transshipment(Net &net, GetDemand get_demand)
{
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;
  using Flow_Type = typename Net::Flow_Type;

  TransshipmentResult<Flow_Type> result;

  // Each demand is read once, before the flows change: a second reading,
  // after the flows went to zero, took another demand from a function
  // that reads them, and the super nodes did not have those of the
  // balance. The least number of a signed integer type is refused before
  // anything changes, as its negation, the capacity of its arc to the
  // super sink, overflowed
  netcost_detail::Flow_Total<Flow_Type> total_supply, total_demand;
  auto demands = Array<net_detail::Demand_Node<Net>>::create_reserved(net.get_num_nodes());
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      const Flow_Type d = get_demand(it.get_curr_ne());
      if constexpr (std::is_integral_v<Flow_Type> and std::is_signed_v<Flow_Type>)
        ah_range_error_if(d == std::numeric_limits<Flow_Type>::min())
          << "solve_transshipment: the demand of a node is the least number of its type";
      // A supply is what the node gives, a demand below 0 for the network
      auto & p = demands.append(net_detail::Demand_Node<Net>{it.get_curr_ne(), Flow_Type(-d)});
      if constexpr (std::is_floating_point_v<Flow_Type>)
        p.rounding = std::numeric_limits<Flow_Type>::epsilon() * std::abs(d);
      if (d > 0)
        total_supply.add(d);
      else
        total_demand.add(Flow_Type(-d));
    }
  const bool balanced = netcost_detail::same_total(total_supply, total_demand);
  ah_range_error_if(balanced and total_supply.carries != 0)
    << "solve_transshipment: the total of the supplies does not fit in its type";

  // The flow starts at zero: the paths of least cost took the flow of the
  // arcs as their start, and a second call shipped the demands again over
  // that of the first. The flows of the entry go back if something throws
  auto entry = Array<std::pair<Arc *, Flow_Type>>::create_reserved(net.get_num_arcs());
  for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    entry.append(std::make_pair(it.get_curr_ne(), it.get_curr_ne()->flow));
  for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    it.get_curr_ne()->flow = Flow_Type{0};

  // Check balance
  if (not balanced)
    {
      result.feasible = false;
      return result;
    }

  // The super nodes go, with their arcs, before returning. Not in a
  // destructor: a removal allocates in a network, and may throw.
  Node *super_source = nullptr;
  Node *super_sink = nullptr;
  auto remove_super_nodes = [&]
    {
      if (super_sink != nullptr)
        {
          net.remove_node(super_sink);
          super_sink = nullptr;
        }
      if (super_source != nullptr)
        {
          net.remove_node(super_source);
          super_source = nullptr;
        }
    };

  try
    {
      super_source = net.insert_node();
      super_sink = net.insert_node();

      // Connect super-source to supply nodes, with the demands read
      for (size_t i = 0; i < demands.size(); ++i)
        if (auto & p = demands(i); p.demand < Flow_Type{0})
          p.arc = net.insert_arc(super_source, p.node, -p.demand, Flow_Type{0});  // zero cost
        else if (p.demand > Flow_Type{0})
          p.arc = net.insert_arc(p.node, super_sink, p.demand, Flow_Type{0});  // zero cost

      // The other sources and sinks, through arcs of capacity 0, so that
      // the network has one source and one sink. A super node without arcs
      // is one of them, and gets an arc from the other one
      DynList<Node *> sources, sinks;
      for (auto it = net.get_src_nodes().get_it(); it.has_curr(); it.next_ne())
        if (it.get_curr() != super_source)
          sources.append(it.get_curr());
      for (auto it = net.get_sink_nodes().get_it(); it.has_curr(); it.next_ne())
        if (it.get_curr() != super_sink)
          sinks.append(it.get_curr());
      for (auto it = sources.get_it(); it.has_curr(); it.next_ne())
        net.insert_arc(super_source, it.get_curr(), Flow_Type{0}, Flow_Type{0});
      for (auto it = sinks.get_it(); it.has_curr(); it.next_ne())
        net.insert_arc(it.get_curr(), super_sink, Flow_Type{0}, Flow_Type{0});

      // Solve min-cost max-flow, also without supplies: nothing is shipped,
      // but a cycle of negative cost is refused
      auto [flow, cost] = successive_shortest_paths(net);

      result.total_flow = flow;
      result.total_cost = cost;

      // Each node ships all its supply and receives all its demand, but
      // for rounding: the total, within 1e-9 of it, took a demand of 1
      // that nothing reached beside one of 1e10
      result.feasible = net_detail::meets_each_demand(demands);
      if constexpr (std::is_floating_point_v<Flow_Type>)
        result.feasible = result.feasible
                          or net_detail::lacks_only_rounding(net, super_source, super_sink, demands);

      // A removal that fails leaves the network with the flows of the
      // entry, as any other failure
      remove_super_nodes();
    }
  catch (...)
    {
      // The arcs of the entry get back their flows, those of the super
      // nodes go with them; if the removal fails again, the super nodes
      // that are left stay, and the first exception goes on
      for (const auto & [arc, flow] : entry)
        arc->flow = flow;
      try
        {
          remove_super_nodes();
        }
      catch (...)
        {
          // empty
        }
      throw;
    }

  return result;
}

//==============================================================================
// ASSIGNMENT PROBLEM
//==============================================================================

/** @brief Result of assignment problem.
 *  @ingroup Networks
 */
template <typename Cost_Type>
struct AssignmentResult
{
  bool feasible{false};
  Cost_Type total_cost{0};
  DynList<std::pair<size_t, size_t>> assignments;  ///< (worker, task) pairs
};

/** @brief Solve the assignment problem using min-cost flow.
 *
 *  Given n workers and n tasks with cost matrix C, find an assignment
 *  that minimizes total cost where each worker is assigned exactly one task.
 *
 *  This is modeled as min-cost bipartite matching:
 *  - Source connected to all workers (capacity 1)
 *  - Workers connected to tasks with costs from matrix
 *  - Tasks connected to sink (capacity 1)
 *
 *  @tparam Cost_Type Type for costs.
 *  @param costs Cost matrix (costs[i][j] = cost of assigning worker i to task j).
 *  @return AssignmentResult with optimal assignment.
 *
 *  @par Complexity
 *  O(n³) using successive shortest paths.
 *
 *  @throws std::invalid_argument if @p costs is not a square matrix
 *          (any row has a different size than costs.size()).
 *  @throws std::overflow_error if the cost of the assignment, or a sum
 *          of costs within, does not fit, as successive_shortest_paths():
 *          with an int cost, two of INT_MAX. One of INT_MAX is a cost,
 *          and not a forbidden assignment.
 *
 *  @note With floating costs, a large penalty that forbids an assignment
 *  does not hide the cheaper ones among the others: see the limits of
 *  successive_shortest_paths().
 *
 *  @par Example
 *  ```cpp
 *  std::vector<std::vector<double>> costs = {
 *    {10, 5, 13},
 *    {3, 9, 18},
 *    {10, 6, 12}
 *  };
 *
 *  auto result = solve_assignment(costs);
 *  for (auto [worker, task] : result.assignments)
 *    std::cout << "Worker " << worker << " -> Task " << task << "\n";
 *  ```
 *
 *  @ingroup Networks
 */
template <typename Cost_Type>
AssignmentResult<Cost_Type> solve_assignment(const std::vector<std::vector<Cost_Type>> &costs)
{
  using Net = Net_Cost_Graph<Net_Cost_Node<Empty_Class>, Net_Cost_Arc<Empty_Class, Cost_Type>>;
  using Node = typename Net::Node;

  AssignmentResult<Cost_Type> result;

  size_t n = costs.size();
  if (n == 0)
    {
      result.feasible = true;
      return result;
    }

  // Verify square matrix: a non-square costs matrix is malformed input.
  for (const auto &row : costs)
    ah_invalid_argument_if(row.size() != n)
      << "solve_assignment: costs matrix is not square (" << n << " x " << row.size() << ")";

  Net net;

  // Create source and sink
  Node *source = net.insert_node();
  Node *sink = net.insert_node();

  // Create worker nodes
  auto workers = Array<Node *>::create(n);
  for (size_t i = 0; i < n; ++i)
    {
      workers[i] = net.insert_node();
      net.insert_arc(source, workers[i], Cost_Type{1}, Cost_Type{0});
    }

  // Create task nodes
  auto tasks = Array<Node *>::create(n);
  DynMapTree<Node *, size_t> taskIndex;  // Reverse lookup: task node -> index
  for (size_t j = 0; j < n; ++j)
    {
      tasks[j] = net.insert_node();
      taskIndex.insert(tasks[j], j);
      net.insert_arc(tasks[j], sink, Cost_Type{1}, Cost_Type{0});
    }

  // Create worker-task arcs with costs
  for (size_t i = 0; i < n; ++i)
    for (size_t j = 0; j < n; ++j)
      net.insert_arc(workers[i], tasks[j], Cost_Type{1}, costs[i][j]);

  // Source and sink are detected automatically by network topology

  // Solve
  result.total_cost = successive_shortest_paths(net).second;

  // Extract the assignments from the flow, and count them: the value of the
  // flow has the type of the costs, where 128 pairs do not fit in 8 bits
  size_t pairs = 0;
  for (size_t i = 0; i < n; ++i)
    for (typename Net::Node_Arc_Iterator it(workers[i]); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_curr();
        if (arc->flow <= 0)
          continue;
        auto tgt = net.get_tgt_node(arc);

        // O(log n) lookup instead of O(n) linear search
        if (taskIndex.contains(tgt))
          {
            size_t j = taskIndex.find(tgt);
            result.assignments.append(std::make_pair(i, j));
            ++pairs;
          }
      }

  result.feasible = pairs == n;
  if (not result.feasible)
    result.assignments.empty();

  return result;
}

//==============================================================================
// TRANSPORTATION PROBLEM
//==============================================================================

/** @brief Result of transportation problem.
 *  @ingroup Networks
 */
template <typename Cost_Type>
struct TransportationResult
{
  bool feasible{false};     ///< Is every supply shipped and every demand received?
  Cost_Type total_cost{0};  ///< Total cost of the shipments
  std::vector<std::vector<Cost_Type>> shipments;  ///< shipments[i][j] from i to j
};

/** @brief Solve the transportation problem using min-cost flow.
 *
 *  Given:
 *  - m supply points with capacities s[i]
 *  - n demand points with requirements d[j]
 *  - Cost matrix C[i][j] for shipping from i to j
 *
 *  Find the minimum cost way to satisfy all demands.
 *
 *  @tparam Cost_Type Type for costs and quantities.
 *  @param supplies Supply at each source.
 *  @param demands Demand at each destination.
 *  @param costs Cost matrix (costs[i][j] = unit cost from i to j).
 *  @return TransportationResult with optimal shipments. It is feasible if
 *          the supplies and the demands add up to the same, and the
 *          shipments ship each supply and fill each demand, but for
 *          rounding (see net_detail::fills()); without sources or
 *          without destinations, if every supply and demand is 0.
 *
 *  @throws std::invalid_argument if costs.size() != supplies.size(), any
 *          costs[i].size() != demands.size(), or any supply/demand is negative.
 *  @throws std::range_error if the supplies add up beyond the type, and
 *          the demands to the same.
 *  @throws std::overflow_error if the cost of the shipments, or a sum of
 *          costs within, does not fit, as successive_shortest_paths(). A
 *          cost of the largest number is a cost, and not a forbidden route.
 *
 *  @note With floating costs, a large penalty that forbids a route does
 *  not hide the cheaper shipments among the others: see the limits of
 *  successive_shortest_paths().
 *
 *  @par Example
 *  ```cpp
 *  std::vector<double> supplies = {100, 150, 200};  // 3 factories
 *  std::vector<double> demands = {150, 100, 200};   // 3 warehouses
 *
 *  std::vector<std::vector<double>> costs = {
 *    {10, 8, 5},   // Factory 0 to warehouses
 *    {6, 4, 3},    // Factory 1 to warehouses
 *    {9, 7, 8}     // Factory 2 to warehouses
 *  };
 *
 *  auto result = solve_transportation(supplies, demands, costs);
 *  ```
 *
 *  @ingroup Networks
 */
template <typename Cost_Type>
TransportationResult<Cost_Type> solve_transportation(const std::vector<Cost_Type> &supplies,
                                                     const std::vector<Cost_Type> &demands,
                                                     const std::vector<std::vector<Cost_Type>> &costs)
{
  using Net = Net_Cost_Graph<Net_Cost_Node<Empty_Class>, Net_Cost_Arc<Empty_Class, Cost_Type>>;
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;

  TransportationResult<Cost_Type> result;

  size_t m = supplies.size();  // sources
  size_t n = demands.size();   // destinations

  // Validate costs matrix dimensions
  ah_invalid_argument_if(costs.size() != m)
    << "solve_transportation: costs has " << costs.size() << " rows but " << m << " supply points";
  for (size_t i = 0; i < m; ++i)
    ah_invalid_argument_if(costs[i].size() != n)
      << "solve_transportation: costs[" << i << "] has " << costs[i].size() << " columns but " << n
      << " demand points";

  // Validate non-negative supplies and demands
  for (size_t i = 0; i < m; ++i)
    ah_invalid_argument_if(supplies[i] < Cost_Type{0})
      << "solve_transportation: supplies[" << i << "] is negative";
  for (size_t j = 0; j < n; ++j)
    ah_invalid_argument_if(demands[j] < Cost_Type{0})
      << "solve_transportation: demands[" << j << "] is negative";

  // Compute totals first — needed both for the early-exit guard and the
  // balance check that follows.
  netcost_detail::Flow_Total<Cost_Type> total_supply, total_demand;
  for (auto s : supplies)
    total_supply.add(s);
  for (auto d : demands)
    total_demand.add(d);

  // If either side is empty no graph can be built: it is feasible if both
  // totals are zero, exactly. Within the rounding of each other, an
  // infinite supply without destinations was feasible
  if (m == 0 or n == 0)
    {
      result.feasible = total_supply.is_zero() and total_demand.is_zero();
      return result;
    }

  // Check supply-demand balance for the non-trivial case, but for rounding
  if (not netcost_detail::same_total(total_supply, total_demand))
    {
      result.feasible = false;
      return result;
    }
  ah_range_error_if(total_supply.carries != 0)
    << "solve_transportation: the total of the supplies does not fit in its type";

  Net net;

  // Create source and sink
  Node *source = net.insert_node();
  Node *sink = net.insert_node();

  // Create supply nodes, and demand nodes, with the arcs from the source
  // and to the sink that each must fill
  auto supply_nodes = Array<Node *>::create(m);
  auto ends = Array<Arc *>::create_reserved(m + n);
  for (size_t i = 0; i < m; ++i)
    {
      supply_nodes(i) = net.insert_node();
      ends.append(net.insert_arc(source, supply_nodes(i), supplies[i], Cost_Type{0}));
    }

  auto demand_nodes = Array<Node *>::create(n);
  for (size_t j = 0; j < n; ++j)
    {
      demand_nodes(j) = net.insert_node();
      ends.append(net.insert_arc(demand_nodes(j), sink, demands[j], Cost_Type{0}));
    }

  // Create arcs between supplies and demands, kept by rows for extracting
  // the solution: that from supply i to demand j is arcs[i * n + j]
  auto arcs = Array<Arc *>::create(m * n);
  for (size_t i = 0; i < m; ++i)
    for (size_t j = 0; j < n; ++j)
      arcs(i * n + j) = net.insert_arc(supply_nodes(i),
                                       demand_nodes(j),
                                       std::min(supplies[i], demands[j]),
                                       costs[i][j]);

  // Source and sink are detected automatically by network topology

  // Solve
  const Cost_Type cost = successive_shortest_paths(net).second;

  // Each supply is shipped and each demand received, but for rounding
  // (see net_detail::fills()): the totals alone took a destination of 1
  // that nothing reached beside one of 1e14, and an infinite supply
  // beside finite demands
  const Cost_Type tol = net_detail::rounding_tolerance(net);
  result.feasible = true;
  for (size_t k = 0; result.feasible and k < ends.size(); ++k)
    result.feasible = net_detail::fills<Net>(ends(k), tol);
  result.total_cost = cost;

  // Extract shipments
  result.shipments.resize(m, std::vector<Cost_Type>(n, Cost_Type{0}));
  for (size_t i = 0; i < m; ++i)
    for (size_t j = 0; j < n; ++j)
      result.shipments[i][j] = arcs(i * n + j)->flow;

  return result;
}

//==============================================================================
// MIN-COST FLOW STATISTICS
//==============================================================================

/** @brief Statistics for min-cost flow algorithms.
 *  @ingroup Networks
 */
template <typename Flow_Type>
struct MinCostFlowStats
{
  Flow_Type max_flow{0};
  Flow_Type min_cost{0};
  size_t iterations{0};
  size_t augmentations{0};
  double elapsed_ms{0};

  void print() const
  {
    std::cout << "=== Min-Cost Flow Statistics ===\n"
              << "Max flow: " << net_detail::shown(max_flow) << "\n"
              << "Min cost: " << net_detail::shown(min_cost) << "\n"
              << "Iterations: " << iterations << "\n"
              << "Augmentations: " << augmentations << "\n"
              << "Time: " << elapsed_ms << " ms\n";
  }
};

//==============================================================================
// WARM START FOR NETWORK SIMPLEX
//==============================================================================

/** @brief Save network simplex solution for warm start.
 *
 *  Saves the current flow values so they can be restored later
 *  when solving a modified problem.
 *
 *  @tparam Net Network type.
 *  @param net Network with solution.
 *  @return Map of arc pointers to flow values.
 *
 *  @ingroup Networks
 */
template <class Net>
DynMapTree<typename Net::Arc *, typename Net::Flow_Type> save_flow_solution(const Net &net)
{
  DynMapTree<typename Net::Arc *, typename Net::Flow_Type> solution;

  for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      auto arc = it.get_curr();
      solution[arc] = arc->flow;
    }

  return solution;
}

/** @brief Restore network simplex solution from warm start.
 *
 *  Restores previously saved flow values. Useful when solving
 *  similar problems (e.g., after small modifications).
 *
 *  It writes the flows as they were saved, and compares them with nothing:
 *  after a change that the solution no longer obeys, as a capacity lowered
 *  below the flow that its arc had, the flow is not feasible, and an
 *  algorithm that goes on from it, as successive_shortest_paths(), may give
 *  back more than the maximum. Then start from a flow of 0, with
 *  `net.reset()`, or ask first whether each flow is within its capacity
 *  and `net.check_network()`.
 *
 *  @tparam Net Network type.
 *  @param net Network to restore solution to.
 *  @param solution Previously saved solution.
 *
 *  @ingroup Networks
 */
template <class Net>
void restore_flow_solution(Net &net,
                           const DynMapTree<typename Net::Arc *, typename Net::Flow_Type> &solution)
{
  for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      auto arc = it.get_curr();
      if (solution.has(arc))
        arc->flow = solution[arc];
    }
}

}  // namespace Aleph

#endif  // TPL_MINCOST_H
