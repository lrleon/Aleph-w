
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

/** @file net_apps.H
 *  @brief Network flow applications.
 *
 *  This file provides solutions to classic problems that can be
 *  modeled and solved using network flow algorithms.
 *
 *  ## Problems Included
 *
 *  ### Circulation with Demands
 *  Find feasible flow satisfying node supplies/demands and edge lower bounds.
 *
 *  ### Project Selection
 *  Select projects to maximize profit given dependencies (max-flow min-cut).
 *
 *  ### Baseball Elimination
 *  Determine if a team can still win the championship.
 *
 *  ### Image Segmentation
 *  Binary image segmentation using graph cuts.
 *
 *  ### Survey Design
 *  Assign respondents to questions respecting constraints.
 *
 *  @see tpl_net.H Network flow structures
 *  @see tpl_maxflow.H Maximum flow algorithms
 *  @see tpl_mincost.H Minimum cost flow
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef NET_APPS_H
#define NET_APPS_H

#include <array>
#include <cmath>
#include <limits>
#include <type_traits>
#include <vector>
#include <string>
#include <functional>
#include <tpl_net.H>
#include <tpl_maxflow.H>
#include <tpl_netcost.H>
#include <tpl_dynSetTree.H>
#include <tpl_dynListQueue.H>
#include <tpl_array.H>

namespace Aleph {

//==============================================================================
// CIRCULATION WITH DEMANDS
//==============================================================================

/** @brief Result of a circulation problem.
 *  @ingroup Networks
 */
template <typename Flow_Type>
struct CirculationResult
{
  bool feasible{false};                ///< Is there a feasible circulation?
  Flow_Type excess_flow{0};            ///< Flow needed to satisfy demands
  DynMapTree<void *, Flow_Type> flow;  ///< Flow on each edge (arc pointer -> flow)
};

/** @brief Solve a circulation problem with demands.
 *
 *  Given a network where:
 *  - Each node has a demand d(v): positive = needs flow, negative = produces flow
 *  - Each edge has lower bound l(e) and upper bound u(e)
 *
 *  Find a circulation f such that:
 *  - l(e) ≤ f(e) ≤ u(e) for all edges
 *  - For each node: in_flow - out_flow = demand
 *
 *  ## Algorithm
 *  1. Transform to max-flow problem:
 *     - Take the lower bounds as a mandatory flow, which adjusts the
 *       demands: d'(v) = d(v) - l_in(v) + l_out(v)
 *     - Create super-source connected to nodes with negative demand
 *     - Create super-sink connected from nodes with positive demand
 *     - Adjust capacities for lower bounds
 *  2. Solve max-flow
 *  3. Check that the flow fills each arc of the super nodes, but for
 *     rounding: that each node gets all that it needs and gives all that
 *     it has. The total alone took, with a floating flow, a demand far
 *     smaller than the others that nothing reached
 *
 *  With a floating flow, a node may lack 1e-9 of what it needs, or gives.
 *  If it lacks more, that is rounding if it is within an epsilon of the
 *  demands, the bounds and the capacities that make the cut which stops
 *  the flow, or within 1000 of them if the node lacks a thousandth of its
 *  adjusted demand at most, as when the user adds up a supply from the
 *  demands of hundreds of nodes (see net_detail::lacks_only_rounding()).
 *  What flows in the rest of the network does not count: a flow of 5e12
 *  in a part apart took a deficit of 1 in 1000 as rounding.
 *
 *  There is no circulation if a lower bound is negative or above the
 *  capacity of its arc, or if the demands do not add up to 0. With a
 *  floating flow, an adjusted demand within the rounding of its sum of
 *  the demand and the lower bounds of its node, an epsilon of the sum of
 *  their magnitudes by each of them and two more, is 0, so that bounds
 *  that balance but for rounding are a circulation; an infinite demand
 *  is not. The demands add up to 0 if what the nodes need, once adjusted,
 *  is what the others give, but for 1e-9 of it or for the rounding of
 *  those sums, all together.
 *
 *  The bound of a loop does not count, as its node gets what it sends.
 *  The bounds that leave a node, and those that enter it, add up apart,
 *  each sum with what its rounding takes, so that bounds of 1e9 and 1e-5
 *  subtract as the numbers they are; the demand goes in before what the
 *  roundings took, so that one of -1e9 beside those bounds keeps the 1e-5
 *  too. What the roundings took also tells whether a sum fits in the type.
 *
 *  @tparam Net Network type.
 *  @tparam GetDemand Functor returning node demand.
 *  @tparam GetLower Functor returning edge lower bound.
 *  @tparam Maxflow Max-flow algorithm to use.
 *  @param net Network (modified during computation).
 *  @param get_demand Returns demand for each node.
 *  @param get_lower Returns the lower bound for each arc.
 *  @return CirculationResult with feasibility and flow values: the flow of
 *          the circulation, if there is one, else the lower bounds.
 *  @throw std::range_error if the lower bounds of the arcs that leave a
 *         node, or of those that enter it, loops apart, add up beyond the
 *         type, or a demand adjusted by them does not fit in it, or the total of
 *         those of the nodes that need flow does not, when the others
 *         give as much (with a floating flow, finite numbers whose sum is
 *         not finite, as two bounds of 0.75 DBL_MAX); or if the network
 *         has a signed integer flow and a demand, or an adjusted one, is
 *         the least number of the type, as INT_MIN, whose negation does
 *         not fit; before anything changes, and whatever the order of the
 *         arcs. With a lower bound out of order there is no circulation,
 *         and the demands are not read. Each lower bound is read once.
 *  @throw std::bad_alloc if there is not enough memory. Then the network is
 *         as it was, but for its flows, which are 0, unless the removal of
 *         the super nodes, which allocates, fails too.
 *
 *  @par Example
 *  ```cpp
 *  // The info of a node is its demand, and that of an arc is its lower bound
 *  using Net = Net_Graph<Net_Node<int>, Net_Arc<int>>;
 *  Net net;
 *  auto producer = net.insert_node(-5);  // gives 5 units
 *  auto consumer = net.insert_node(5);   // takes them
 *  net.insert_arc(producer, consumer, 10, 0, 3);  // from 3 to 10 units
 *
 *  auto result = solve_circulation(net,
 *    [](Net::Node *n) { return n->get_info(); },
 *    [](Net::Arc *a) { return a->get_info(); });
 *
 *  if (result.feasible)
 *    std::cout << "Feasible circulation exists!\n";
 *  ```
 *
 *  @ingroup Networks
 */
template <class Net, class GetDemand, class GetLower, template <class> class Maxflow = Dinic_Maximum_Flow>
CirculationResult<typename Net::Flow_Type> solve_circulation(Net &net, GetDemand get_demand,
                                                             GetLower get_lower)
{
  using Node = typename Net::Node;
  using Arc = typename Net::Arc;
  using Flow_Type = typename Net::Flow_Type;

  CirculationResult<Flow_Type> result;

  // The nodes of the network, before the super nodes, and its arcs, with
  // their capacities and lower bounds; the flows start at the bounds
  DynList<Node *> original_nodes;
  for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    original_nodes.append(it.get_curr());

  struct Arc_Bounds
  {
    Arc *arc;
    Flow_Type cap;
    Flow_Type lower;
  };
  DynList<Arc_Bounds> original_arcs;
  bool bounded = true;  // whether 0 <= l(e) <= u(e) on every arc
  for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
    {
      Arc *arc = it.get_curr();
      const Flow_Type lb = get_lower(arc);
      bounded = bounded and lb >= Flow_Type{0} and lb <= arc->cap;
      original_arcs.append(Arc_Bounds{arc, arc->cap, lb});
      result.flow[arc] = lb;
    }

  // An arc u -> v carries its lower bound l at least, which v receives
  // and u sends: what is left is a flow f' = f - l, within u(e) - l, where
  // in'(v) - out'(v) = d'(v) = d(v) - l_in(v) + l_out(v). For a floating
  // flow, an adjusted demand within the rounding of the numbers that
  // make it, the demand and the lower bounds of the arcs of v, is 0:
  // lower bounds that balance but for rounding are a circulation. The
  // capacities do not make d'(v), and a large one beside small bounds
  // would take a real demand for a residue. Nor does the bound of a loop,
  // which v sends to itself: of 5e14, it took a demand of 1 for a residue.
  //
  // Without bounds in order there is no circulation, and the demands are
  // not read. In a signed integer type, a demand, or an adjusted one,
  // that is its least number, whose negation does not fit, or an adjusted
  // one that does not fit throws range_error, before anything changes.
  // An infinite demand is no residue: within an epsilon of an infinite
  // scale, it went to 0, and a circulation took it
  //
  // The bounds that leave a node, and those that enter it, add up apart,
  // from those read with the arcs, once each: as they are not negative,
  // a sum that does not fit in the type, which throws range_error too,
  // does not hang on the order of the arcs, and the difference of the two
  // fits. Taken arc by arc, a demand of SHRT_MAX - 50 beside an arc of
  // bound 100 that leaves its node and one that enters it threw if the
  // one that leaves came first, and a functor of the bounds was read
  // three times for each arc. A floating sum beyond the type is one of
  // finite numbers that is not finite, as of two bounds of 0.75 DBL_MAX;
  // and each one keeps what its rounding takes (the summation of
  // Neumaier), so that the two sides of a node subtract as the numbers
  // they add up: bounds of 1e9 in and out of a node beside one of 1e-5
  // that leaves it gave 1.0013580322265625e-05 as its adjusted demand,
  // and the 1e-5 that another node took did not balance it. The demand
  // of the node goes in before what the roundings took: a demand of -1e9
  // beside bounds of 1e9 and 1e-5 that leave its node, and 1e-5 back,
  // lost the 1e-5 when it came after them. The sums of
  // each node are in an array, whose items the cookies of the nodes point
  // to while the arcs add up, without code of the user between: then the
  // cookies get back what they had, which the sums keep. In a map of the
  // nodes, the sums cost the circulation half again of what it did
  if (not bounded)
    return result;

  // The demands, each read once
  constexpr bool signed_integer = std::is_integral_v<Flow_Type> and std::is_signed_v<Flow_Type>;
  auto demands = Array<Flow_Type>::create_reserved(original_nodes.size());
  for (Node *v : original_nodes)
    {
      const Flow_Type d = get_demand(v);
      demands.append(d);
      if constexpr (signed_integer)
        ah_range_error_if(d == std::numeric_limits<Flow_Type>::min())
          << "solve_circulation: the demand of a node is the least number of its type";
    }

  struct Lower_Sums
  {
    Flow_Type out{0};  // the bounds of the arcs that leave the node
    Flow_Type in{0};   // those of the arcs that enter it
    size_t arcs = 0;   // how many arcs it has, but the loops
    Flow_Type out_lost{0};  // for a floating flow, what rounding took from out
    Flow_Type in_lost{0};   // and from in
    Flow_Type unit{1};       // and what the numbers of the node are times
    void *cookie = nullptr;  // what the cookie of the node had
  };
  // What the rounding of a + b, finite, which is s, takes from it; a
  // template, as std::abs() of an unsigned flow does not compile
  [[maybe_unused]] auto rounding = [](const auto & a, const auto & b, const auto & s)
    {
      return std::abs(a) >= std::abs(b) ? (a - s) + b : (b - s) + a;
    };
  // With a floating flow, if the numbers of a node add up to more than half
  // the largest one, so that some sum may not fit in the type, its sums are
  // of the numbers times unit, a power of two so small that none goes beyond
  // the type on its way: whether a sum fits is told when it is complete,
  // with what the roundings took. Told at each step, a bound of DBL_MAX and
  // three of 2^969 fitted if the large one came first, and did not if it
  // came last; and a demand and its bounds whose sum rounds to DBL_MAX did
  // not fit. In the other nodes, unit is 1: a small one makes the least
  // numbers 0, which beside those sums are far within the rounding, and
  // elsewhere can be all that a node needs
  [[maybe_unused]] auto fits_unit = [](const auto & sum, const auto & unit)
    {
      return not std::isfinite(sum) or std::isfinite(sum / unit);
    };
  // sum += x, if it fits, for an integer flow; for a floating one, x times
  // unit, and what the rounding of a finite sum takes goes to lost
  auto add_bound = [&](Flow_Type & sum, [[maybe_unused]] Flow_Type & lost, const Flow_Type & x,
                       [[maybe_unused]] const Flow_Type & unit)
    {
      if constexpr (std::is_floating_point_v<Flow_Type>)
        {
          const Flow_Type y = x * unit;
          const Flow_Type t = sum + y;
          if (std::isfinite(t))
            lost += rounding(sum, y, t);
          sum = t;
          return true;
        }
      else
        return netcost_detail::add_fits(sum, x, sum);
    };
  // reserved, the array does not move its items as they go in
  auto lower_sums = Array<Lower_Sums>::create_reserved(original_nodes.size());
  for (Node *v : original_nodes)
    {
      Lower_Sums &sums = lower_sums.append(Lower_Sums{});
      sums.cookie = NODE_COOKIE(v);
      NODE_COOKIE(v) = &sums;
    }
  // The bounds, in the sums of the nodes that `takes` says; whether they fit
  auto add_up = [&](auto takes)
    {
      bool fit = true;
      for (auto it = original_arcs.get_it(); fit and it.has_curr(); it.next_ne())
        {
          const Arc_Bounds &b = it.get_curr();
          Lower_Sums &from = *static_cast<Lower_Sums *>(NODE_COOKIE(net.get_src_node(b.arc)));
          Lower_Sums &to = *static_cast<Lower_Sums *>(NODE_COOKIE(net.get_tgt_node(b.arc)));
          if (&from == &to)
            continue;  // a loop gives its node what it takes from it
          if (takes(from))
            {
              fit = add_bound(from.out, from.out_lost, b.lower, from.unit);
              ++from.arcs;
            }
          if (fit and takes(to))
            {
              fit = add_bound(to.in, to.in_lost, b.lower, to.unit);
              ++to.arcs;
            }
        }
      return fit;
    };
  bool bounds_fit = add_up([](const Lower_Sums &) { return true; });
  if constexpr (std::is_floating_point_v<Flow_Type>)
    {
      constexpr Flow_Type half = std::numeric_limits<Flow_Type>::max() / 2;
      bool again = false; // whether the sums of some node start again, with its unit
      size_t i = 0;
      for (const Flow_Type &d : demands)
        if (Lower_Sums &sums = lower_sums(i++); not (std::abs(d) + sums.out + sums.in <= half))
          {
            again = true;
            Flow_Type unit{1};
            for (size_t numbers = sums.arcs + 2; numbers > 0; numbers /= 2)
              unit /= 2;
            sums = Lower_Sums{.unit = unit, .cookie = sums.cookie};
          }
      if (again)
        add_up([](const Lower_Sums &sums) { return sums.unit != Flow_Type{1}; });
    }
  {
    size_t i = 0;
    for (Node *v : original_nodes)
      {
        const Lower_Sums &sums = lower_sums(i++);
        NODE_COOKIE(v) = sums.cookie;
        if constexpr (std::is_floating_point_v<Flow_Type>)
          bounds_fit = bounds_fit and fits_unit(sums.out + sums.out_lost, sums.unit)
                       and fits_unit(sums.in + sums.in_lost, sums.unit);
      }
  }
  ah_range_error_if(not bounds_fit)
    << "solve_circulation: the lower bounds of the arcs that leave a node, or of those that "
    << "enter it, add up beyond its type";
  auto adjusted = Array<net_detail::Demand_Node<Net>>::create_reserved(original_nodes.size());
  netcost_detail::Flow_Total<Flow_Type> need, give;  // what the nodes need, and what they give
  [[maybe_unused]] Flow_Type total_rounding{0};      // the most that all the demands may round
  size_t node_index = 0;
  for (Node *v : original_nodes)
    {
      Flow_Type d = demands(node_index);
      const Lower_Sums &sums = lower_sums(node_index++);
      Flow_Type d_rounding{0};  // for a floating flow, an epsilon of the magnitudes that make d
      bool fits;
      if constexpr (std::is_floating_point_v<Flow_Type>)
        {
          // d + (out - in), and then what the roundings took, all of them
          const Flow_Type x = d * sums.unit;
          const Flow_Type lower = sums.out - sums.in;
          const Flow_Type t = x + lower;
          d = t;
          if (std::isfinite(t))
            d += rounding(x, lower, t) + rounding(sums.out, -sums.in, lower)
                 + (sums.out_lost - sums.in_lost);
          if (const Flow_Type scale = std::abs(x) + sums.out + sums.in; std::isfinite(scale))
            {
              d_rounding = std::numeric_limits<Flow_Type>::epsilon() * scale;
              const Flow_Type most = Flow_Type(sums.arcs + 3) * d_rounding;
              if (std::abs(d) <= most)
                {
                  d_rounding += std::abs(d);
                  d = Flow_Type{0};
                }
              d_rounding /= sums.unit;
              total_rounding += most / sums.unit;
            }
          fits = fits_unit(d, sums.unit);
          d /= sums.unit;
        }
      else
        fits = sums.out >= sums.in
          ? netcost_detail::add_fits(d, Flow_Type(sums.out - sums.in), d)
          : netcost_detail::sub_fits(d, Flow_Type(sums.in - sums.out), d);
      ah_range_error_if(not fits)
        << "solve_circulation: a demand adjusted by the lower bounds does not fit in its type";
      if constexpr (signed_integer)
        ah_range_error_if(d == std::numeric_limits<Flow_Type>::min())
          << "solve_circulation: a demand adjusted by the lower bounds is the least number of its type";
      if (d > Flow_Type{0})
        need.add(d);
      else
        give.add(Flow_Type(-d));
      adjusted.append(net_detail::Demand_Node<Net>{v, d, d_rounding});
    }

  // No flow fits demands whose total is not 0; without demands left,
  // the lower bounds are the circulation, unless a node still gives, which
  // no other takes. Bounds of 1e7 may leave demands of 0.1, whose totals
  // differ in what the bounds round, more than 1e-9 of 0.1
  bool balanced = netcost_detail::same_total(need, give);
  if constexpr (std::is_floating_point_v<Flow_Type>)
    balanced = balanced or (need.carries == 0 and give.carries == 0
                            and std::abs(need.sum - give.sum) <= total_rounding);
  if (not balanced)
    return result;
  if (need.is_zero())
    {
      result.feasible = give.is_zero();
      return result;
    }
  ah_range_error_if(need.carries != 0)
    << "solve_circulation: the total of what the nodes need does not fit in its type";

  // The network as it was, but for its flows, which are 0; the super
  // nodes go, with their arcs, outside a destructor, as a removal
  // allocates in a network
  Node *super_source = nullptr;
  Node *super_sink = nullptr;
  auto restore = [&]
    {
      for (auto it = original_arcs.get_it(); it.has_curr(); it.next_ne())
        {
          const Arc_Bounds &b = it.get_curr();
          b.arc->cap = b.cap;
          b.arc->flow = Flow_Type{0};
        }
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

      // A node that needs flow gets it from the super-sink side, and one
      // that gives it, from the super-source
      for (size_t i = 0; i < adjusted.size(); ++i)
        if (auto &v = adjusted(i); v.demand > Flow_Type{0})
          v.arc = net_detail::insert_free_arc(net, v.node, super_sink, v.demand);
        else if (v.demand < Flow_Type{0})
          v.arc = net_detail::insert_free_arc(net, super_source, v.node, Flow_Type(-v.demand));

      // The other sources and sinks, through arcs of capacity 0, so that
      // the network has one source and one sink
      DynList<Node *> sources, sinks;
      for (auto it = net.get_src_nodes().get_it(); it.has_curr(); it.next_ne())
        if (it.get_curr() != super_source)
          sources.append(it.get_curr());
      for (auto it = net.get_sink_nodes().get_it(); it.has_curr(); it.next_ne())
        if (it.get_curr() != super_sink)
          sinks.append(it.get_curr());
      for (Node *v : sources)
        net_detail::insert_free_arc(net, super_source, v, Flow_Type{0});
      for (Node *v : sinks)
        net_detail::insert_free_arc(net, v, super_sink, Flow_Type{0});

      for (auto it = original_arcs.get_it(); it.has_curr(); it.next_ne())
        {
          const Arc_Bounds &b = it.get_curr();
          b.arc->cap = b.cap - b.lower;
          b.arc->flow = Flow_Type{0};
        }

      // Each node gets all that it needs and gives all that it has, but
      // for rounding: the total, within 1e-9 of it, took a demand of 1
      // that nothing reached beside one of 1e12
      result.excess_flow = Maxflow<Net>()(net);
      result.feasible = net_detail::meets_each_demand(adjusted);
      if constexpr (std::is_floating_point_v<Flow_Type>)
        result.feasible = result.feasible
                          or net_detail::lacks_only_rounding(net, super_source, super_sink, adjusted);
      if (result.feasible)
        for (auto it = original_arcs.get_it(); it.has_curr(); it.next_ne())
          {
            const Arc_Bounds &b = it.get_curr();
            // 0.9 - 0.3 + 0.3 is above 0.9, but for rounding
            const Flow_Type flow = b.arc->flow + b.lower;
            result.flow[b.arc] = flow > b.cap ? b.cap : flow;
          }

      restore();
    }
  catch (...)
    {
      // If the removal fails again, the super nodes stay, and the first
      // exception goes on
      try
        {
          restore();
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
// PROJECT SELECTION (MAX PROFIT / CLOSURE)
//==============================================================================

/** @brief Project with profit and dependencies.
 *  @ingroup Networks
 */
template <typename Value_Type>
struct Project
{
  size_t id;                          ///< Unique project ID, any number
  Value_Type profit;                  ///< Profit (positive) or cost (negative)
  std::vector<size_t> prerequisites;  ///< IDs of prerequisite projects
  std::string name;                   ///< Optional name

  Project(size_t id_, Value_Type profit_, const std::vector<size_t> &prereqs = {},
          const std::string &name_ = "")
    : id(id_), profit(profit_), prerequisites(prereqs), name(name_)
  {}
};

/** @brief Result of project selection.
 *  @ingroup Networks
 */
template <typename Value_Type>
struct ProjectSelectionResult
{
  Value_Type max_profit{0};      ///< Maximum achievable profit
  std::vector<size_t> selected;  ///< IDs of selected projects, in their order
  Value_Type total_revenue{0};   ///< Sum of positive profits
  Value_Type total_cost{0};      ///< Sum of negative profits (costs)
};

/** @brief Solve project selection problem using max-flow.
 *
 *  Given a set of projects with profits/costs and prerequisite constraints,
 *  select a subset of projects to maximize total profit.
 *
 *  Constraint: If project A is selected, all its prerequisites must also
 *  be selected.
 *
 *  ## Problem Formulation
 *  This is the "closure" problem, solved by min-cut:
 *  - Create source connected to all positive-profit projects (capacity = profit)
 *  - Create sink connected from all negative-profit projects (capacity = -profit)
 *  - Create edges for prerequisites of infinite capacity, or, in an
 *    integer type, of the sum of the positive profits, which is that of the
 *    cut that leaves out every project: the min cut that is taken, the
 *    nearest one to the source, has none of them
 *  - Max profit = sum of positive profits - min cut
 *
 *  The profits of an integer type of fewer bits add up in long long.
 *
 *  @tparam Value_Type Type for profit values.
 *  @param projects Vector of projects.
 *  @return ProjectSelectionResult with optimal selection.
 *  @throw std::domain_error if two projects have the same id, or if a
 *         prerequisite is not the id of a project.
 *  @throw std::overflow_error if, in an integer type, the revenue of the
 *         selection does not fit in it, or the positive profits add up
 *         beyond long long, or beyond the type if it is not smaller.
 *  @note Before 7.11.2 a prerequisite that costs more than half the
 *        largest number of the type was not always selected with the
 *        project that asks for it; and the prerequisites and the selected
 *        projects were places in `projects`, from 0, and not ids.
 *
 *  @par Example
 *  ```cpp
 *  std::vector<Project<double>> projects = {
 *    {0, 100, {}, "Project A"},     // Profit 100, no prerequisites
 *    {1, 50, {0}, "Project B"},     // Profit 50, requires A
 *    {2, -70, {}, "Infrastructure"} // Cost 70, no prerequisites
 *  };
 *
 *  auto result = solve_project_selection(projects);
 *  std::cout << "Max profit: " << result.max_profit << "\n";
 *  ```
 *
 *  @ingroup Networks
 */
template <typename Value_Type>
ProjectSelectionResult<Value_Type> solve_project_selection(const std::vector<Project<Value_Type>> &projects)
{
  using Sum = netcost_detail::Cost_Sum<Value_Type>;  // that of the profits
  using Net = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, Sum>>;
  using Node = typename Net::Node;

  ProjectSelectionResult<Value_Type> result;

  if (projects.empty())
    return result;

  DynMapTree<size_t, size_t> places;  // of the projects, by their ids
  for (size_t i = 0; i < projects.size(); ++i)
    ah_domain_error_if(places.insert(projects[i].id, i) == nullptr)
      << "solve_project_selection: there are two projects " << projects[i].id;
  for (const auto &project : projects)
    for (const size_t prereq : project.prerequisites)
      ah_domain_error_if(places.search(prereq) == nullptr)
        << "solve_project_selection: there is no project " << prereq << ", which "
        << project.id << " asks for";

  Sum sum_positive{0};
  for (const auto &project : projects)
    if (project.profit > 0)
      {
        if constexpr (std::is_integral_v<Sum>)
          ah_overflow_error_if(not netcost_detail::add_fits(sum_positive, Sum(project.profit), sum_positive))
            << "solve_project_selection: the sum of the profits does not fit in its type";
        else
          sum_positive += project.profit;
      }

  // The arc of a prerequisite. No flow is above sum_positive; if one fills
  // it, it is the maximum, and it leaves no project within reach
  Sum uncut = sum_positive;
  if constexpr (std::numeric_limits<Sum>::has_infinity)
    uncut = std::numeric_limits<Sum>::infinity();

  Net net;

  // Create source and sink
  Node *source = net.insert_node();
  Node *sink = net.insert_node();

  // Create project nodes
  std::vector<Node *> project_nodes(projects.size());
  for (size_t i = 0; i < projects.size(); ++i)
    project_nodes[i] = net.insert_node();

  // Connect based on profits
  for (size_t i = 0; i < projects.size(); ++i)
    {
      const Sum p = projects[i].profit;

      // Source to all projects (capacity = profit if positive, 0 otherwise)
      // This ensures all project nodes are not sources
      net.insert_arc(source, project_nodes[i], p > 0 ? p : Sum{0});

      // All projects connect to sink (cost projects with capacity = -profit,
      // others with capacity 0 to ensure proper network structure). The
      // opposite of the least integer does not fit, and the largest one is
      // enough, as no flow is above it. A floating cost stays as it is: cut
      // down to the sum of the profits, 0.6 beside profits of 0.4 and 0.1 was
      // paid, but for rounding, and selected
      Sum sink_cap{0};
      if (p < 0)
        {
          bool fits = true;
          if constexpr (std::is_integral_v<Sum>)
            fits = p != std::numeric_limits<Sum>::min();
          sink_cap = fits ? Sum(-p) : std::numeric_limits<Sum>::max();
        }
      net.insert_arc(project_nodes[i], sink, sink_cap);

      // Add prerequisite edges
      for (size_t prereq : projects[i].prerequisites)
        net.insert_arc(project_nodes[i], project_nodes[places.find(prereq)], uncut);
    }

  // Solve min-cut (via max-flow)
  const Sum min_cut = dinic_maximum_flow(net);

  // Find selected projects (reachable from source in residual graph)
  DynSetTree<Node *> reachable;

  // BFS from source in residual graph
  DynListQueue<Node *> queue;
  queue.put(source);
  reachable.insert(source);

  while (not queue.is_empty())
    {
      Node *u = queue.front();
      queue.get();

      for (typename Net::Node_Arc_Iterator it(u); it.has_curr(); it.next_ne())
        {
          auto arc = it.get_curr();
          auto v = net.get_connected_node(arc, u);

          if (reachable.contains(v))
            continue;

          // Check residual capacity
          Sum residual;
          if (net.get_src_node(arc) == u)
            residual = arc->cap - arc->flow;
          else
            residual = arc->flow;

          if (residual > Sum{0})
            {
              reachable.insert(v);
              queue.put(v);
            }
        }
    }

  // Projects reachable from source are selected. They cost no more than
  // their revenue, so that all fits if the revenue does
  Sum revenue{0}, cost{0};
  for (size_t i = 0; i < projects.size(); ++i)
    if (reachable.contains(project_nodes[i]))
      {
        result.selected.push_back(projects[i].id);
        if (const Sum p = projects[i].profit; p > 0)
          revenue += p;
        else
          cost += -p;
      }
  if constexpr (std::is_integral_v<Value_Type>)
    ah_overflow_error_if(revenue > Sum(std::numeric_limits<Value_Type>::max()))
      << "solve_project_selection: a revenue of " << revenue << " does not fit in its type";

  result.max_profit = Value_Type(sum_positive - min_cut);
  result.total_revenue = Value_Type(revenue);
  result.total_cost = Value_Type(cost);
  return result;
}

//==============================================================================
// BASEBALL ELIMINATION
//==============================================================================

/** @brief Team information for baseball elimination.
 *  @ingroup Networks
 */
struct Team
{
  std::string name;
  int wins;
  int losses;
  int remaining;             ///< Games remaining
  std::vector<int> against;  ///< Games remaining against each team

  Team(const std::string &n = "", int w = 0, int l = 0, int r = 0)
    : name(n), wins(w), losses(l), remaining(r)
  {}
};

/** @brief Result of baseball elimination check.
 *  @ingroup Networks
 */
struct BaseballEliminationResult
{
  bool eliminated{false};           ///< Is the team mathematically eliminated?
  std::vector<size_t> certificate;  ///< Teams that form elimination certificate
  int max_possible_wins{0};         ///< Maximum wins team can achieve
};

/** @brief Check if a team is mathematically eliminated from winning.
 *
 *  A team x is eliminated if there is no possible outcome of remaining
 *  games where x finishes first (or tied for first).
 *
 *  ## Algorithm
 *  Construct a flow network:
 *  - For each game between teams i and j (i≠x, j≠x), create game node
 *  - Source connects to game nodes with capacity = games remaining
 *  - Game nodes connect to both team nodes with infinite capacity
 *  - Team nodes connect to sink with capacity = max_wins_x - current_wins_i
 *
 *  Team x is eliminated iff max-flow < total remaining games among others.
 *
 *  @param teams Vector of team information.
 *  @param team_idx Index of team to check.
 *  @return BaseballEliminationResult.
 *
 *  @par Example
 *  ```cpp
 *  std::vector<Team> teams = {
 *    {"Atlanta", 83, 71, 8},  // wins, losses and games remaining
 *    {"Philadelphia", 80, 79, 3},
 *    {"New York", 78, 78, 6},
 *    {"Montreal", 77, 82, 3}
 *  };
 *  teams[0].against = {0, 1, 6, 1};  // games remaining against each team
 *  teams[1].against = {1, 0, 0, 2};
 *  teams[2].against = {6, 0, 0, 0};
 *  teams[3].against = {1, 2, 0, 0};
 *
 *  auto result = check_baseball_elimination(teams, 3);  // Check team 3
 *  if (result.eliminated)
 *    std::cout << "Team is eliminated!\n";
 *  ```
 *
 *  @ingroup Networks
 */
inline BaseballEliminationResult check_baseball_elimination(const std::vector<Team> &teams,
                                                            size_t team_idx)
{
  using Net = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, int>>;
  using Node = Net::Node;

  BaseballEliminationResult result;

  if (team_idx >= teams.size())
    return result;

  const Team &x = teams[team_idx];
  result.max_possible_wins = x.wins + x.remaining;

  // Trivial elimination check
  for (size_t i = 0; i < teams.size(); ++i)
    if (i != team_idx and teams[i].wins > result.max_possible_wins)
      {
        result.eliminated = true;
        result.certificate.push_back(i);
        return result;
      }

  Net net;

  Node *source = net.insert_node();
  Node *sink = net.insert_node();

  // Create team nodes (excluding team x)
  std::vector<Node *> team_nodes(teams.size(), nullptr);
  for (size_t i = 0; i < teams.size(); ++i)
    if (i != team_idx)
      {
        team_nodes[i] = net.insert_node();

        // Team to sink: capacity = max wins x can have - current wins of
        // i, which is 0 for a team without room: the arc stays, so that
        // the team is not a sink
        net.insert_arc(team_nodes[i], sink, result.max_possible_wins - teams[i].wins);
      }

  // Create game nodes
  int total_games = 0;
  for (size_t i = 0; i < teams.size(); ++i)
    {
      if (i == team_idx)
        continue;

      for (size_t j = i + 1; j < teams.size(); ++j)
        {
          if (j == team_idx)
            continue;

          int games = teams[i].against[j];
          if (games > 0)
            {
              constexpr int INF = 1000000;
              total_games += games;

              Node *game_node = net.insert_node();
              net.insert_arc(source, game_node, games);
              net.insert_arc(game_node, team_nodes[i], INF);
              net.insert_arc(game_node, team_nodes[j], INF);
            }
        }
    }

  // Without games among the others, x is not eliminated
  if (total_games == 0)
    return result;

  // A team without games gets none from the source, by an arc of capacity
  // 0, so that the network has one source: make_super_source() would feed
  // it with the capacity of its arc to the sink
  for (Node *p : team_nodes)
    if (p != nullptr and net.get_in_degree(p) == 0)
      net.insert_arc(source, p, 0);

  const int max_flow = dinic_maximum_flow(net);

  result.eliminated = (max_flow < total_games);

  // If eliminated, find certificate (teams in source side of min-cut)
  if (result.eliminated)
    {
      // BFS from source in residual graph
      DynSetTree<Node *> reachable;
      DynListQueue<Node *> queue;
      queue.put(source);
      reachable.insert(source);

      while (not queue.is_empty())
        {
          Node *u = queue.front();
          queue.get();

          for (Net::Node_Arc_Iterator it(u); it.has_curr(); it.next_ne())
            {
              const auto arc = it.get_curr();
              auto v = net.get_connected_node(arc, u);

              if (reachable.contains(v))
                continue;

              if (const int residual =
                    (net.get_src_node(arc) == u) ? (arc->cap - arc->flow) : arc->flow;
                  residual > 0)
                {
                  reachable.insert(v);
                  queue.put(v);
                }
            }
        }

      for (size_t i = 0; i < teams.size(); ++i)
        if (i != team_idx and team_nodes[i] != nullptr and reachable.contains(team_nodes[i]))
          result.certificate.push_back(i);
    }

  return result;
}

//==============================================================================
// IMAGE SEGMENTATION (BINARY LABELING)
//==============================================================================

/** @brief Result of binary image segmentation.
 *  @ingroup Networks
 */
struct SegmentationResult
{
  std::vector<std::vector<int>> labels;  ///< 0 or 1 for each pixel
  double energy{0};                      ///< Total energy of segmentation
};

/** @brief Segment image using graph cuts.
 *
 *  Solves the binary labeling problem for image segmentation:
 *  - Each pixel can be labeled 0 (background) or 1 (foreground)
 *  - Data term: cost of assigning each label to each pixel
 *  - Smoothness term: cost of adjacent pixels having different labels
 *
 *  The energy to minimize is:
 *  E(L) = Σ D_p(L_p) + Σ V_{p,q}(L_p, L_q)
 *
 *  where D is data cost and V is smoothness cost.
 *
 *  @tparam Value_Type Cost type.
 *  @param rows Image height.
 *  @param cols Image width.
 *  @param data_cost data_cost[i][j][k] = cost of pixel (i,j) having label k.
 *  @param smoothness Cost of adjacent pixels having different labels.
 *  @return SegmentationResult with optimal labeling.
 *
 *  @par Example
 *  ```cpp
 *  // 3x3 image with data costs
 *  const double intensity[3][3] = {{20, 30, 25}, {35, 220, 210}, {30, 230, 240}};
 *  std::vector<std::vector<std::array<double,2>>> data(3,
 *    std::vector<std::array<double,2>>(3));
 *
 *  // Set data costs based on pixel intensities
 *  for (int i = 0; i < 3; ++i)
 *    for (int j = 0; j < 3; ++j) {
 *      data[i][j][0] = intensity[i][j];        // Cost of background
 *      data[i][j][1] = 255 - intensity[i][j];  // Cost of foreground
 *    }
 *
 *  auto result = segment_image(3, 3, data, 10.0);
 *  ```
 *
 *  @ingroup Networks
 */
template <typename Value_Type>
SegmentationResult segment_image(size_t rows, size_t cols,
                                 const std::vector<std::vector<std::array<Value_Type, 2>>> &data_cost,
                                 Value_Type smoothness)
{
  using Net = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, Value_Type>>;
  using Node = typename Net::Node;

  SegmentationResult result;
  result.labels.resize(rows, std::vector<int>(cols, 0));

  if (rows == 0 or cols == 0)
    return result;

  Net net;

  // Create source (label 0) and sink (label 1)
  Node *source = net.insert_node();
  Node *sink = net.insert_node();

  // Create pixel nodes
  std::vector<std::vector<Node *>> pixels(rows, std::vector<Node *>(cols));
  for (size_t i = 0; i < rows; ++i)
    for (size_t j = 0; j < cols; ++j)
      pixels[i][j] = net.insert_node();

  // Add data term edges (standard graph cut model for binary labeling)
  // See: Boykov, Kolmogorov "An Experimental Comparison of Min-Cut/Max-Flow Algorithms"
  for (size_t i = 0; i < rows; ++i)
    for (size_t j = 0; j < cols; ++j)
      {
        // Source to pixel: capacity = cost of background (label 0)
        // If this arc is cut, pixel goes to sink side = background
        net.insert_arc(source, pixels[i][j], data_cost[i][j][0]);

        // Pixel to sink: capacity = cost of foreground (label 1)
        // If this arc is cut, pixel stays on source side = foreground
        net.insert_arc(pixels[i][j], sink, data_cost[i][j][1]);
      }

  // Add smoothness term edges (4-connected)
  for (size_t i = 0; i < rows; ++i)
    for (size_t j = 0; j < cols; ++j)
      {
        // Right neighbor
        if (j + 1 < cols)
          {
            net.insert_arc(pixels[i][j], pixels[i][j + 1], smoothness);
            net.insert_arc(pixels[i][j + 1], pixels[i][j], smoothness);
          }

        // Bottom neighbor
        if (i + 1 < rows)
          {
            net.insert_arc(pixels[i][j], pixels[i + 1][j], smoothness);
            net.insert_arc(pixels[i + 1][j], pixels[i][j], smoothness);
          }
      }

  // Ensure network has single source and sink
  net.make_super_source();
  net.make_super_sink();

  // Compute min-cut
  Value_Type min_cut = dinic_maximum_flow(net);
  result.energy = static_cast<double>(min_cut);

  // Extract labels (BFS from source in residual graph)
  DynSetTree<Node *> foreground;  // Reachable = foreground (label 1)

  DynListQueue<Node *> queue;
  queue.put(source);
  foreground.insert(source);

  while (not queue.is_empty())
    {
      Node *u = queue.front();
      queue.get();

      for (typename Net::Node_Arc_Iterator it(u); it.has_curr(); it.next_ne())
        {
          auto arc = it.get_curr();
          auto v = net.get_connected_node(arc, u);

          if (foreground.contains(v))
            continue;

          Value_Type residual = (net.get_src_node(arc) == u) ? (arc->cap - arc->flow) : arc->flow;

          if (residual > Value_Type{0})
            {
              foreground.insert(v);
              queue.put(v);
            }
        }
    }

  // Set labels
  for (size_t i = 0; i < rows; ++i)
    for (size_t j = 0; j < cols; ++j)
      result.labels[i][j] = foreground.contains(pixels[i][j]) ? 1 : 0;

  return result;
}

//==============================================================================
// SURVEY DESIGN
//==============================================================================

/** @brief Survey question with constraints.
 *  @ingroup Networks
 */
struct SurveyQuestion
{
  size_t id;          ///< For the caller: the survey does not use it
  int min_responses;  ///< Minimum number of responses needed
  int max_responses;  ///< Maximum responses accepted
};

/** @brief Survey respondent with constraints.
 *  @ingroup Networks
 */
struct SurveyRespondent
{
  size_t id;                               ///< For the caller: the survey does not use it
  int min_questions;                       ///< Minimum questions to answer
  int max_questions;                       ///< Maximum questions can answer
  std::vector<size_t> eligible_questions;  ///< Places, from 0, of the questions it can answer
};

/** @brief Result of survey design.
 *  @ingroup Networks
 */
struct SurveyDesignResult
{
  bool feasible{false};
  std::vector<std::pair<size_t, size_t>> assignments;  ///< Places of (respondent, question)
};

/** @brief Design survey assignment using network flow.
 *
 *  Assign respondents to questions such that:
 *  - Each question gets [min, max] responses
 *  - Each respondent answers [min, max] questions
 *  - Respondents only answer eligible questions, each one once, also if it
 *    is several times among those of the respondent
 *
 *  The minimums are the lower bounds of a circulation, which
 *  solve_circulation() finds. There is none if a minimum is negative or
 *  above its maximum, nor without questions or without respondents.
 *
 *  @param questions Vector of questions with constraints.
 *  @param respondents Vector of respondents with constraints and eligibility.
 *  @return SurveyDesignResult with feasibility and assignments.
 *
 *  @ingroup Networks
 */
inline SurveyDesignResult design_survey(const std::vector<SurveyQuestion> &questions,
                                        const std::vector<SurveyRespondent> &respondents)
{
  // In long long, the bounds add up without overflowing: with an int, two
  // respondents without a limit, of INT_MAX, threw
  using Net = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, long long>>;
  using Node = Net::Node;
  using Arc = Net::Arc;

  SurveyDesignResult result;

  if (questions.empty() or respondents.empty())
    return result;

  // The bounds must be in order
  for (const auto &q : questions)
    if (q.min_responses < 0 or q.min_responses > q.max_responses)
      return result;
  for (const auto &r : respondents)
    if (r.min_questions < 0 or r.min_questions > r.max_questions)
      return result;

  // A circulation, with the minimums as lower bounds: from the source to
  // each respondent, to the questions it may answer, to the sink, and
  // back to the source
  Net net;
  DynMapTree<Arc *, long long> lower;

  Node *source = net.insert_node();
  Node *sink = net.insert_node();

  std::vector<Node *> question_nodes(questions.size());
  for (size_t i = 0; i < questions.size(); ++i)
    {
      question_nodes[i] = net.insert_node();
      Arc *a = net.insert_arc(question_nodes[i], sink, questions[i].max_responses);
      lower.insert(a, questions[i].min_responses);
    }

  long long most = 0;  // the most answers there may be
  // The respondent that each question was last linked to, 0 if none, else
  // its place plus 1: a question that is twice in its list counts once
  Array<size_t> linked(questions.size(), 0);
  std::vector<std::vector<std::pair<size_t, Arc *>>> answers(respondents.size());
  for (size_t i = 0; i < respondents.size(); ++i)
    {
      Node *r = net.insert_node();
      Arc *a = net.insert_arc(source, r, respondents[i].max_questions);
      lower.insert(a, respondents[i].min_questions);
      most += respondents[i].max_questions;

      for (size_t q : respondents[i].eligible_questions)
        if (q < questions.size() and linked(q) != i + 1)
          {
            answers[i].push_back({q, net.insert_arc(r, question_nodes[q], 1)});
            linked(q) = i + 1;
          }
    }

  net.insert_arc(sink, source, most);

  auto circulation = solve_circulation(net,
                                       [](Node *) { return 0LL; },
                                       [&lower](Arc *a)
                                         {
                                           auto p = lower.search(a);
                                           return p == nullptr ? 0LL : p->second;
                                         });

  result.feasible = circulation.feasible;
  if (result.feasible)
    for (size_t r = 0; r < respondents.size(); ++r)
      for (const auto &[q, a] : answers[r])
        if (circulation.flow.find(a) > 0)
          result.assignments.push_back({r, q});

  return result;
}

}  // namespace Aleph

#endif  // NET_APPS_H
