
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


/** @file tpl_multicommodity.H
 *  @brief Multi-commodity flow algorithms.
 *
 *  This file provides data structures and algorithms for solving
 *  multi-commodity flow problems on capacitated networks.
 *
 *  ## Overview
 *
 *  In a multi-commodity flow problem, multiple commodities (types of flow)
 *  share the same network infrastructure. Each commodity has its own
 *  source-sink pair and demand, but all commodities compete for the
 *  shared arc capacities.
 *
 *  ## Problem Formulation
 *
 *  Given:
 *  - Network G = (V, E) with arc capacities u_ij
 *  - K commodities, each with source s_k, sink t_k, demand d_k, cost c_ij^k
 *
 *  Minimize: Σ_k Σ_{(i,j)} c_ij^k * x_ij^k
 *
 *  Subject to:
 *  - Flow conservation: Σ_j x_ij^k - Σ_j x_ji^k = b_i^k  ∀i,k
 *  - Capacity sharing: Σ_k x_ij^k ≤ u_ij  ∀(i,j)
 *  - Non-negativity: x_ij^k ≥ 0  ∀(i,j),k
 *
 *  Where b_i^k = d_k if i=s_k, -d_k if i=t_k, 0 otherwise.
 *
 *  ## Algorithms
 *
 *  - **LP Direct**: Formulate as linear program and solve with Simplex
 *  - **Path-based**: Generate paths and solve restricted LP (future)
 *
 *  ## Complexity
 *
 *  The LP formulation has O(K*E) variables and O(K*V + E) constraints.
 *  Solution time depends on the LP solver used.
 *
 *  @par Example: Two-commodity flow network
 *  @code
 *  using GT = List_Graph<Graph_Node<string>, Graph_Arc<int>>;
 *  GT network;
 *  
 *  auto s1 = network.insert_node("Source1");
 *  auto s2 = network.insert_node("Source2");
 *  auto t1 = network.insert_node("Sink1");
 *  auto t2 = network.insert_node("Sink2");
 *  auto hub = network.insert_node("Hub");
 *  
 *  // Shared infrastructure with capacity constraints
 *  network.insert_arc(s1, hub, 100);  // capacity 100
 *  network.insert_arc(s2, hub, 80);
 *  network.insert_arc(hub, t1, 90);
 *  network.insert_arc(hub, t2, 70);
 *  
 *  // Commodity 1: s1 -> t1, demand 60
 *  // Commodity 2: s2 -> t2, demand 50
 *  // Both share hub's capacity
 *  @endcode
 *
 *  @par Example: Telecommunications network
 *  @code
 *  // Multiple data streams sharing network links
 *  // Each commodity = different data stream with source/dest
 *  // Arcs = network links with bandwidth capacity
 *  // Goal: maximize total throughput while respecting capacities
 *  @endcode
 *
 *  @ingroup Networks
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_MULTICOMMODITY_H
# define TPL_MULTICOMMODITY_H

# include <vector>
# include <limits>
# include <chrono>
# include <cmath>
# include <algorithm>
# include <concepts>
# include <iostream>
# include <string>
# include <type_traits>
# include <tpl_agraph.H>
# include <tpl_dynMapTree.H>
# include <Simplex.H>
# include <ah-errors.H>

namespace Aleph
{

  namespace multicommodity_detail
  {
    /// The type in which flows are added: `double` for a floating type less
    /// precise, and `long long` for an integer narrower than it, as
    /// 35000 + 35000 is 4464 in `uint16_t`, and fitted in 60000
    template <typename Flow_Type>
    using Sum_Type = typename std::conditional_t<
      std::is_floating_point_v<Flow_Type>, std::common_type<Flow_Type, double>,
      std::conditional_t<std::is_integral_v<Flow_Type> and sizeof(Flow_Type) < sizeof(long long),
                         std::common_type<long long>, std::common_type<Flow_Type>>>::type;

    /** @brief Whether the linear program may use a type for the flows: any
        but an integer, whose use warns.

        The simplex divides: with integers it loses the fractions of its
        coefficients, and gives a flow that is not the best one, or none.

        @return true.
    */
    constexpr bool program_type_ok(const void *) noexcept
    {
      return true;
    }

    /** @brief Warns of an integer type for the flows of the linear program
        (see program_type_ok(const void *)).

        @tparam T The integer type.
        @return true.
    */
    template <std::integral T>
    [[deprecated("the linear program of a multi-commodity flow divides, and with an integer type "
                 "its flow may not be the best one, or be none: use double")]]
    constexpr bool program_type_ok(const T *) noexcept
    {
      return true;
    }

    /// The type in which sums are compared with their bounds
    template <typename Flow_Type>
    using Real_Type = std::conditional_t<std::is_floating_point_v<Sum_Type<Flow_Type>>,
                                         Sum_Type<Flow_Type>, double>;

    /** @brief A sum that keeps what each addition rounds off.
     *
     *  What 2^53 and 256 times 1 add in `double` does not depend on their
     *  order: the part of each number that the sum can not hold goes to
     *  another one (Neumaier's summation). An integer sum may go beyond its
     *  type on its way, and is right if the total fits: it adds as the
     *  unsigned type does, which goes round.
     *
     *  @tparam Flow_Type Numeric type of the flows.
     */
    template <typename Flow_Type>
    class Flow_Sum
    {
      using Sum = Sum_Type<Flow_Type>;
      Sum sum = 0;
      Sum lost = 0; // what did not fit in sum

    public:
      /// Add a number
      void add(const Sum number)
      {
        if constexpr (std::is_integral_v<Sum>)
          sum = static_cast<Sum>(static_cast<std::make_unsigned_t<Sum>>(sum)
                                 + static_cast<std::make_unsigned_t<Sum>>(number));
        else
          {
            const Sum next = sum + number;
            if constexpr (std::is_floating_point_v<Sum>)
              lost += std::abs(sum) >= std::abs(number) ? (sum - next) + number : (number - next) + sum;
            sum = next;
          }
      }

      /// Subtract a number
      void subtract(const Sum number)
      {
        if constexpr (std::is_integral_v<Sum>)
          sum = static_cast<Sum>(static_cast<std::make_unsigned_t<Sum>>(sum)
                                 - static_cast<std::make_unsigned_t<Sum>>(number));
        else
          add(-number);
      }

      /// The sum; infinite or not a number if it went out of the type
      Sum total() const
      {
        if constexpr (std::is_floating_point_v<Sum>)
          return std::isfinite(sum) ? sum + lost : sum;
        else
          return sum;
      }
    };

    /** @brief Whether the rounding of the flows explains an excess.
     *
     *  @tparam Flow_Type Numeric type of the flows.
     *  @param[in] excess How far a sum of flows is from its bound.
     *  @param[in] amount The size of the largest of those numbers.
     *  @param[in] unit How much 1 is in `excess` and in `amount`.
     *  @return true if `excess` is at most 1e-6, or 16 epsilons of
     *          `Flow_Type` of `amount` if that is more; false if it is
     *          infinite or not a number.
     */
    template <typename Flow_Type>
    bool is_rounding(const Real_Type<Flow_Type> excess, const Real_Type<Flow_Type> amount,
                     const Real_Type<Flow_Type> unit = 1)
    {
      using Real = Real_Type<Flow_Type>;
      constexpr Real relative = 16*static_cast<Real>(std::numeric_limits<Flow_Type>::epsilon());
      return std::isfinite(excess) and
        excess <= std::max(static_cast<Real>(1e-6L)*unit, relative*amount);
    }

    /** @brief What enters a node of a commodity, and what leaves it.
     *
     *  @tparam Flow_Type Numeric type of the flows.
     */
    template <typename Flow_Type>
    class Balance
    {
      using Sum = Sum_Type<Flow_Type>;
      using Real = Real_Type<Flow_Type>;

      // The amounts are kept in units of 2^64, so that the sum of several
      // near the largest number of the type is not infinite
      static constexpr Sum Unit = std::is_floating_point_v<Sum> ? static_cast<Sum>(0x1p-64) : Sum{1};

      Flow_Sum<Flow_Type> difference;
      Flow_Sum<Flow_Type> out; // these two tell what rounds: with integers, nothing
      Flow_Sum<Flow_Type> in;

    public:
      /// A flow leaves the node, or enters it if it is negative
      void leaves(const Sum flow)
      {
        difference.add(flow*Unit);
        if constexpr (not std::is_integral_v<Sum>)
          (flow < 0 ? in : out).add(std::abs(static_cast<Real>(flow))*Unit);
      }

      /// A flow enters the node, or leaves it if it is negative
      void enters(const Sum flow)
      {
        difference.subtract(flow*Unit);
        if constexpr (not std::is_integral_v<Sum>)
          (flow < 0 ? out : in).add(std::abs(static_cast<Real>(flow))*Unit);
      }

      /** @brief Whether the flow of the commodity is conserved at a node.
       *
       *  @param[in] comm The commodity.
       *  @param[in] node The node.
       *  @return true if what leaves the node is what enters it, the demand
       *          counted as a flow that enters at the source and leaves at
       *          the sink, unless they are the same node; false if any
       *          amount is infinite or not a number.
       */
      template <class Commodity_Type, class Node>
      bool is_conserved(const Commodity_Type & comm, const Node *node) const
      {
        Balance all = *this;
        if (comm.source != comm.sink and node == comm.source)
          all.enters(comm.demand);
        if (comm.source != comm.sink and node == comm.sink)
          all.leaves(comm.demand);

        const Real amount = std::max(static_cast<Real>(all.out.total()), static_cast<Real>(all.in.total()));
        return is_rounding<Flow_Type>(std::abs(static_cast<Real>(all.difference.total())), amount, Unit);
      }
    };

    /** @brief Whether a flow fits in a capacity.
     *
     *  @tparam Flow_Type Numeric type of the flows.
     *  @param[in] flow The flow, which may be of another type.
     *  @param[in] capacity The capacity, which may be of another type.
     *  @return true if `flow` is not above `capacity`, but for the
     *          rounding; false if any of them is not a number.
     */
    template <typename Flow_Type, typename Flow, typename Capacity>
    bool fits(const Flow flow, const Capacity capacity)
    {
      using Real = Real_Type<Flow_Type>;
      return flow <= capacity or
        is_rounding<Flow_Type>(static_cast<Real>(flow - capacity), std::abs(static_cast<Real>(capacity)));
    }
  } // end namespace multicommodity_detail

  /** @brief Commodity definition for multi-commodity flow.
   *
   *  Represents a single commodity with its source, sink, demand,
   *  and per-arc costs.
   *
   *  @tparam Node Node type of the network.
   *  @tparam Flow_Type Numeric type for flow values.
   *
   *  @ingroup Networks
   */
  template <typename Node, typename Flow_Type = double>
  struct Commodity
  {
    size_t id;           ///< Unique commodity identifier
    Node *source;        ///< Source node for this commodity
    Node *sink;          ///< Sink node for this commodity
    Flow_Type demand;    ///< Required flow amount
    std::string name;    ///< Optional descriptive name

    /// Default constructor
    Commodity() : id(0), source(nullptr), sink(nullptr), demand(0) {}

    /// Full constructor
    Commodity(size_t _id, Node *_src, Node *_sink, Flow_Type _demand,
              const std::string& _name = "")
      : id(_id), source(_src), sink(_sink), demand(_demand), name(_name) {}
  };


  /** @brief Arc information for multi-commodity flow.
   *
   *  Extends basic arc with per-commodity flow tracking and costs.
   *
   *  @tparam Arc_Info Base arc information type.
   *  @tparam Flow_Type Numeric type for flow values.
   *
   *  @ingroup Networks
   */
  template <typename Arc_Info = Empty_Class, typename FT = double>
  struct MCF_Arc : public Graph_Aarc<Arc_Info>
  {
    using Base = Graph_Aarc<Arc_Info>;
    using Flow_Type = FT;  ///< Type for flow values

    Flow_Type capacity = 0;                    ///< Arc capacity (shared)
    Flow_Type base_cost = 0;                   ///< Default cost per unit flow
    std::vector<Flow_Type> commodity_flow;     ///< Flow per commodity
    std::vector<Flow_Type> commodity_cost;     ///< Cost per commodity (optional)
    /// Commodities to which `set_cost()` gave 0: for them, a 0 in
    /// `commodity_cost` is a cost, and for the others the base cost. A 0
    /// written in `commodity_cost` does not undo it: `set_cost()` with
    /// another cost, `base_cost` among them, does
    std::vector<unsigned char> is_free; // std-interop: with the two vectors above

    /// Default constructor
    MCF_Arc() = default;

    /// Constructor from Arc_Info (required by graph framework)
    MCF_Arc(const Arc_Info&) : MCF_Arc() {}

    /// Constructor from Arc_Info rvalue (required by graph framework)
    MCF_Arc(Arc_Info&&) : MCF_Arc() {}

    /// Constructor with capacity and cost
    MCF_Arc(Flow_Type cap, Flow_Type cost = 0)
      : capacity(cap), base_cost(cost) {}

    /// Total flow on this arc (sum of all commodities), in the type of the
    /// flows, in which it must fit: MCF_Graph::capacities_respected() does
    /// not need that
    Flow_Type total_flow() const
    {
      multicommodity_detail::Flow_Sum<Flow_Type> sum;
      for (auto f : commodity_flow)
        sum.add(f);
      return static_cast<Flow_Type>(sum.total());
    }

    /// Residual capacity
    Flow_Type residual() const { return capacity - total_flow(); }

    /// Get flow for commodity k
    Flow_Type flow(size_t k) const
    {
      return k < commodity_flow.size() ? commodity_flow[k] : Flow_Type{0};
    }

    /** @brief Get the cost per unit for a commodity.
     *
     *  @param[in] k Index of the commodity.
     *  @return the cost that `set_cost()` gave to it, which may be 0, or
     *          `base_cost` if it has none of its own.
     */
    Flow_Type cost(size_t k) const
    {
      if (k < commodity_cost.size() and commodity_cost[k] != 0)
        return commodity_cost[k];
      if (k < is_free.size() and is_free[k] != 0)
        return Flow_Type{0};
      return base_cost;
    }

    /// Set flow for commodity k
    void set_flow(size_t k, Flow_Type f)
    {
      if (k >= commodity_flow.size())
        commodity_flow.resize(k + 1, Flow_Type{0});
      commodity_flow[k] = f;
    }

    /** @brief Set the cost per unit for a commodity.
     *
     *  @param[in] k Index of the commodity, which may be added later.
     *  @param[in] c The cost. With 0 the commodity goes for free through
     *               the arc; to give it the base cost again, pass
     *               `base_cost`.
     *  @throw bad_alloc if there is no memory to keep it: then the costs
     *         are as they were.
     */
    void set_cost(size_t k, Flow_Type c)
    {
      const size_t had = commodity_cost.size();
      if (k >= had)
        commodity_cost.resize(k + 1, Flow_Type{0});
      if (c == 0 and k >= is_free.size())
        try
          {
            is_free.resize(k + 1, 0);
          }
        catch (...)
          {
            commodity_cost.resize(had); // it shrinks: it does not allocate
            throw;
          }

      commodity_cost[k] = c;
      if (k < is_free.size())
        is_free[k] = c == 0 ? 1 : 0;
    }

    /** @brief Initialize for K commodities.
     *
     *  The flows become 0. The costs already set stay, and a commodity
     *  without one has the base cost.
     *
     *  @param[in] K Number of commodities.
     *  @throw bad_alloc if there is no memory for them.
     */
    void init_commodities(size_t K)
    {
      if (commodity_cost.size() < K)
        commodity_cost.resize(K, Flow_Type{0});
      commodity_flow.assign(K, Flow_Type{0});
    }
  };


  /** @brief Multi-commodity flow network (directed graph).
   *
   *  A directed network that supports multiple commodities sharing arc capacities.
   *  Each commodity has its own source-sink pair and demand.
   *
   *  This class inherits from Array_Digraph to ensure proper directed graph
   *  behavior, which is essential for flow conservation constraints.
   *
   *  @tparam NodeT Node type.
   *  @tparam ArcT Arc type (should be MCF_Arc or compatible).
   *
   *  @ingroup Networks
   */
  template <class NodeT = Graph_Anode<Empty_Class>,
            class ArcT = MCF_Arc<Empty_Class, double>>
  class MCF_Graph : public Array_Digraph<NodeT, ArcT>
  {
  public:
    using Base = Array_Digraph<NodeT, ArcT>;
    using Node = NodeT;
    using Arc = ArcT;
    using Flow_Type = typename Arc::Flow_Type;
    using CommodityType = Commodity<Node, Flow_Type>;

  private:
    std::vector<CommodityType> commodities;
    DynMapTree<Node*, size_t> node_to_idx;

    /** Take the commodities and the node index of `g`, of which this
        network is a copy: each node of `g` becomes its copy, which is in
        the same place of the list of nodes.
    */
    void copy_commodities(const MCF_Graph & g)
    {
      if (g.commodities.empty() and g.node_to_idx.is_empty())
        return;

      DynMapTree<const Node*, Node*> copy_of;
      typename Base::Node_Iterator it(*this);
      for (typename Base::Node_Iterator g_it(g); g_it.has_curr(); g_it.next_ne(), it.next_ne())
        {
          Node *p = g_it.get_curr();
          copy_of.insert(p, it.get_curr());
          if (const auto *index = g.node_to_idx.search(p); index != nullptr)
            node_to_idx.insert(it.get_curr(), index->second);
        }

      const auto image = [&copy_of] (Node *p)
        {
          const auto *found = copy_of.search(p);
          return found == nullptr ? p : found->second;
        };

      commodities = g.commodities;
      for (auto & comm : commodities)
        {
          comm.source = image(comm.source);
          comm.sink = image(comm.sink);
        }
    }

  public:
    /// Default constructor
    MCF_Graph() = default;

    /** @brief Copy constructor.
     *
     *  Copies the nodes, the arcs with their capacities, costs and flows,
     *  and the commodities, which go between the nodes of the copy. As in
     *  `Array_Digraph`, a node is copied from its `get_info()`: what else a
     *  node class of a user has is not copied.
     *
     *  @param[in] g The network to copy.
     *  @throw bad_alloc if there is no memory for the copy.
     */
    MCF_Graph(const MCF_Graph & g) : Base(g) { copy_commodities(g); }

    /** @brief Move constructor.
     *
     *  @param[in,out] g The network to take; it is left empty.
     */
    MCF_Graph(MCF_Graph && g) noexcept { swap(g); }

    /** @brief Copy assignment, as the copy constructor.
     *
     *  @param[in] g The network to copy.
     *  @return this network.
     *  @throw bad_alloc if there is no memory for the copy: then this
     *         network is as it was.
     */
    MCF_Graph & operator = (const MCF_Graph & g)
    {
      if (this == &g)
        return *this;

      MCF_Graph copy(g);
      copy.get_cookie() = this->get_cookie();
      swap(copy);
      return *this;
    }

    /** @brief Move assignment.
     *
     *  @param[in,out] g The network to take; it is left with what this one
     *                   had.
     *  @return this network.
     */
    MCF_Graph & operator = (MCF_Graph && g) noexcept
    {
      swap(g);
      return *this;
    }

    /// The swap with a plain digraph, which has no commodities to give
    using Base::swap;

    /** @brief Swap in constant time with another network.
     *
     *  The commodities and the node index go with the nodes and the arcs.
     *
     *  @param[in,out] g The network to swap with.
     */
    void swap(MCF_Graph & g) noexcept
    {
      Base::swap(g);
      commodities.swap(g.commodities);
      node_to_idx.swap(g.node_to_idx);
    }

    /// Get number of commodities
    size_t num_commodities() const { return commodities.size(); }

    /// Get commodity by index
    const CommodityType& get_commodity(size_t k) const
    {
      ah_out_of_range_error_if(k >= commodities.size())
        << "Commodity index " << k << " out of range";
      return commodities[k];
    }

    /// Get all commodities
    const std::vector<CommodityType>& get_commodities() const
    {
      return commodities;
    }

    /** @brief Add a commodity to the network.
     *
     *  It sets to 0 the flows of every arc, and keeps the costs of the
     *  other commodities.
     *
     *  @param[in] source Source node.
     *  @param[in] sink Sink node.
     *  @param[in] demand Required flow amount.
     *  @param[in] name Optional name.
     *  @return Commodity index.
     */
    size_t add_commodity(Node *source, Node *sink, Flow_Type demand,
                         const std::string& name = "")
    {
      size_t id = commodities.size();
      commodities.emplace_back(id, source, sink, demand, name);

      // Initialize commodity flow in all arcs
      for (typename Base::Arc_Iterator it(*this); it.has_curr(); it.next_ne())
        it.get_curr()->init_commodities(id + 1);

      return id;
    }

    /** @brief Insert arc with capacity and cost.
     *
     *  Overload of insert_arc that sets capacity and cost for flow networks.
     *
     *  @param[in] src Source node.
     *  @param[in] tgt Target node.
     *  @param[in] capacity Arc capacity.
     *  @param[in] cost Cost per unit flow.
     *  @return Pointer to created arc.
     */
    Arc* insert_arc(Node *src, Node *tgt, Flow_Type capacity, Flow_Type cost = 0)
    {
      auto arc = Base::insert_arc(src, tgt);
      arc->capacity = capacity;
      arc->base_cost = cost;
      arc->init_commodities(commodities.size());
      return arc;
    }

    /// Build node index mapping (call after all nodes inserted)
    void build_node_index()
    {
      node_to_idx.empty();
      size_t idx = 0;
      for (typename Base::Node_Iterator it(*this); it.has_curr(); it.next_ne())
        node_to_idx.insert(it.get_curr(), idx++);
    }

    /// Get node index
    size_t get_node_index(Node *p) const
    {
      return node_to_idx.find(p);
    }

    /** @brief Total flow cost across all commodities.
     *
     *  The cost of each flow that is not 0 is added in the order of the
     *  arcs, and of the commodities in each arc, in `double` if the type
     *  of the flows is less precise: `solve_multicommodity_flow()` gives
     *  this sum as the `total_cost` of its result. What each addition
     *  rounds off is kept, so that 1e16 + 1 - 1e16 is 1 in any order.
     *
     *  @return the sum, in the type of the flows.
     */
    Flow_Type total_cost() const
    {
      using Sum = multicommodity_detail::Sum_Type<Flow_Type>;
      multicommodity_detail::Flow_Sum<Flow_Type> sum;
      for (typename Base::Arc_Iterator it(*this); it.has_curr(); it.next_ne())
        {
          auto arc = it.get_curr();
          for (size_t k = 0; k < commodities.size(); ++k)
            if (const Flow_Type f = arc->flow(k); f != 0)
              sum.add(static_cast<Sum>(f) * arc->cost(k));
        }
      return static_cast<Flow_Type>(sum.total());
    }

    /** @brief Check if all demands are satisfied.
     *
     *  For each commodity and each node, the flow of the commodity that
     *  leaves the node, less the flow that enters it, must be its demand
     *  at its source, less its demand at its sink, and 0 at the others,
     *  within 1e-6, or 16 epsilons of `Flow_Type` of the largest of those
     *  amounts if that is more. The loops do not count, and a commodity
     *  whose source is its sink needs no flow, whatever its demand. The
     *  order of the arcs does not change the answer. The network is a digraph,
     *  which keeps each arc only in the list of its source: the arcs into
     *  the nodes come from an `In_Arcs_Index`, built once, so that with K
     *  commodities the check takes \f$O(K(V + E))\f$.
     *
     *  @return true if every commodity meets its demand, and no flow
     *          appears or disappears on its way.
     *  @throw domain_error if the source of a commodity is not a node of
     *         the network.
     *  @throw bad_alloc if there is no memory for the index.
     */
    bool demands_satisfied() const
    {
      if (commodities.empty())
        return true;

      const In_Arcs_Index<MCF_Graph> in_arcs(*this);
      for (const auto& comm : commodities)
        (void) in_arcs.get_it(comm.source); // domain_error if it is of another network

      for (typename Base::Node_Iterator nit(*this); nit.has_curr(); nit.next_ne())
        {
          auto node = nit.get_curr();
          for (const auto& comm : commodities)
            {
              multicommodity_detail::Balance<Flow_Type> balance;
              for (Out_Iterator<MCF_Graph> it(node); it.has_curr(); it.next_ne())
                if (auto arc = it.get_curr(); arc->tgt_node != node)
                  balance.leaves(arc->flow(comm.id));

              for (auto it = in_arcs.get_it(node); it.has_curr(); it.next_ne())
                if (auto arc = it.get_curr_ne(); arc->src_node != node)
                  balance.enters(arc->flow(comm.id));

              if (not balance.is_conserved(comm, node))
                return false;
            }
        }
      return true;
    }

    /** @brief Check capacity constraints.
     *
     *  @return true if the flow of all the commodities through each arc is
     *          not above its capacity, within 1e-6, or 16 epsilons of
     *          `Flow_Type` of the capacity if that is more. That flow is
     *          the `total_flow()` of the arc, rounded to its type; with an
     *          integer type of less than 64 bits, also if it is beyond it.
     *
     *  An arc of the user may add a traffic of its own in its
     *  `total_flow()`, whose sum has to fit in the type that it gives. One
     *  whose `flow()` does not take a commodity is judged by its
     *  `total_flow()` only.
     */
    bool capacities_respected() const
    {
      for (typename Base::Arc_Iterator it(*this); it.has_curr(); it.next_ne())
        {
          auto arc = it.get_curr();
          if (not multicommodity_detail::fits<Flow_Type>(arc->total_flow(), arc->capacity))
            return false;
          if constexpr (std::is_integral_v<Flow_Type> and requires { arc->flow(size_t(0)); })
            { // total_flow() may have gone round its type
              multicommodity_detail::Flow_Sum<Flow_Type> sum;
              for (size_t k = 0; k < commodities.size(); ++k)
                sum.add(arc->flow(k));
              if (not multicommodity_detail::fits<Flow_Type>(sum.total(), arc->capacity))
                return false;
            }
        }
      return true;
    }

    /// Print network summary
    void print_summary() const
    {
      std::cout << "=== Multi-commodity Network ===\n"
                << "Nodes: " << this->vsize() << "\n"
                << "Arcs: " << this->esize() << "\n"
                << "Commodities: " << commodities.size() << "\n";

      for (const auto& c : commodities)
        std::cout << "  [" << c.id << "] " << c.name
                  << ": demand=" << c.demand << "\n";

      std::cout << "Total cost: " << total_cost() << "\n";
    }
  };


  /** @brief Multi-commodity flow result.
   *
   *  Contains the solution of a multi-commodity flow problem.
   *
   *  @tparam Flow_Type Numeric type for flow values.
   *
   *  @ingroup Networks
   */
  template <typename Flow_Type = double>
  struct MCF_Result
  {
    enum Status { Optimal, Infeasible, Unbounded, Error };

    Status status = Error;
    Flow_Type total_cost = 0;
    std::vector<Flow_Type> commodity_costs;  ///< Cost per commodity
    double solve_time_ms = 0;
    size_t iterations = 0;

    bool is_optimal() const { return status == Optimal; }
  };


  /** @brief Multi-commodity flow solver using LP formulation.
   *
   *  Solves the MCF problem by formulating it as a linear program
   *  and using the Simplex algorithm.
   *
   *  ## LP Formulation
   *
   *  Variables: x_{ij}^k for each arc (i,j) and commodity k
   *  Total: K * |E| variables
   *
   *  Constraints:
   *  1. Flow conservation at each node for each commodity: K * |V|
   *  2. Capacity constraints on each arc: |E|
   *
   *  Total constraints: K * |V| + |E|
   *
   *  solve() leaves out what it knows without the LP: the redundant row
   *  of each sink, the arcs of capacity 0, the loops, and the rows of the
   *  arcs of infinite capacity.
   *
   *  The flows of the network must be of a floating type, as `double`. An
   *  integer one warns when the class is instantiated: the simplex divides,
   *  and with `int` a demand of 1 and another one of 2 along two arcs gave
   *  no flow at all.
   *
   *  @tparam Net Network type (should be MCF_Graph or compatible).
   *
   *  @see MCF_Graph Simplex
   *  @ingroup Networks
   */
  template <class Net>
  class MCF_LP_Solver
  {
  public:
    using Node = typename Net::Node;
    using Arc = typename Net::Arc;
    using Flow_Type = typename Net::Flow_Type;
    using Result = MCF_Result<Flow_Type>;

  private:
    // An integer type of flow warns
    static_assert(multicommodity_detail::program_type_ok(static_cast<const Flow_Type *>(nullptr)));

    Net& net;

    // An arc of the linear program, with its ends
    struct LP_Arc
    {
      Arc *arc;
      Node *src;
      Node *tgt;
    };

    /** The arcs of the linear program, or those that it leaves out. A
        closed arc has no flow, and that of a loop does not depend on the
        others: they stay out of it.
    */
    Array<LP_Arc> arcs_of_the_program(const bool inside) const
    {
      Array<LP_Arc> arcs;
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto arc = it.get_curr();
          // the ends from the arc: a network of a user may hide get_src_node()
          const LP_Arc a{arc, static_cast<Node *>(arc->src_node), static_cast<Node *>(arc->tgt_node)};
          if ((arc->capacity != 0 and not is_loop(a)) == inside)
            arcs.append(a);
        }
      return arcs;
    }

    // Whether an arc is a loop through which something can go
    static bool is_loop(const LP_Arc & a)
    {
      return a.src == a.tgt and a.arc->capacity > 0;
    }

    // The commodity to which a loop pays the most, or K if it pays none
    static size_t best_paid(const LP_Arc & loop, const size_t K)
    {
      size_t best = K;
      Flow_Type least = 0;
      for (size_t k = 0; k < K; ++k)
        if (const Flow_Type cost = loop.arc->cost(k); cost < least)
          {
            best = k;
            least = cost;
          }
      return best;
    }

    // Whether a capacity is infinite, so that it restricts nothing
    static bool is_unlimited(const Flow_Type & capacity)
    {
      if constexpr (std::numeric_limits<Flow_Type>::has_infinity)
        return capacity == std::numeric_limits<Flow_Type>::infinity();
      else
        return false;
    }

    // The node of the network that is an end of a commodity, or nullptr. The
    // end may be a pointer to a base class of the nodes
    template <class End>
    Node * node_of(const End & end) const
    {
      for (typename Net::Node_Iterator it(net); it.has_curr(); it.next_ne())
        if (it.get_curr() == end)
          return it.get_curr();
      return nullptr;
    }

    // Whether some path of those arcs goes from a node to another
    static bool reaches(const Array<LP_Arc> & arcs, const Node *src, const Node *tgt)
    {
      if (src == nullptr or tgt == nullptr)
        return false;

      DynSetTree<const Node *> reached;
      reached.insert(src);
      for (bool grows = true; grows;)
        {
          grows = false;
          for (size_t i = 0; i < arcs.size(); ++i)
            if (reached.contains(arcs(i).src) and reached.insert(arcs(i).tgt) != nullptr)
              grows = true;
        }
      return reached.contains(tgt);
    }

    /** Whether the demand of each commodity has some way to go. The simplex
        does not see a demand that is very small beside the capacities, and
        would say that it is met.
    */
    bool demands_have_a_path(const Array<LP_Arc> & arcs) const
    {
      for (size_t k = 0; k < net.num_commodities(); ++k)
        {
          const auto & comm = net.get_commodity(k);
          if (comm.demand == 0 or comm.source == comm.sink)
            continue;
          const Node *source = node_of(comm.source);
          const Node *sink = node_of(comm.sink);
          // a negative demand is a flow from the sink to the source
          if (not (comm.demand < 0 ? reaches(arcs, sink, source) : reaches(arcs, source, sink)))
            return false;
        }
      return true;
    }

    /** Whether the solution of the linear program is a flow: it is
        conserved at every node, also at the sinks, which have no
        restriction, it respects the capacities, and it is not negative.
    */
    bool is_flow(const Array<LP_Arc> & arcs, const Array<Flow_Type> & flow) const
    {
      const size_t K = net.num_commodities();
      for (size_t k = 0; k < K; ++k)
        for (typename Net::Node_Iterator nit(net); nit.has_curr(); nit.next_ne())
          {
            auto node = nit.get_curr();
            multicommodity_detail::Balance<Flow_Type> balance;
            for (size_t i = 0; i < arcs.size(); ++i)
              {
                if (arcs(i).src == node)
                  balance.leaves(flow(k*arcs.size() + i));
                if (arcs(i).tgt == node)
                  balance.enters(flow(k*arcs.size() + i));
              }

            if (not balance.is_conserved(net.get_commodity(k), node))
              return false;
          }

      for (size_t i = 0; i < arcs.size(); ++i)
        {
          multicommodity_detail::Flow_Sum<Flow_Type> total;
          for (size_t k = 0; k < K; ++k)
            {
              if (not (flow(k*arcs.size() + i) >= 0))
                return false;
              total.add(flow(k*arcs.size() + i));
            }
          // a floating flow in the type of total_flow(), to answer as
          // capacities_respected(), which adds the integers wider
          using Total = std::conditional_t<std::is_integral_v<Flow_Type>,
                                           multicommodity_detail::Sum_Type<Flow_Type>, Flow_Type>;
          if (not multicommodity_detail::fits<Flow_Type>(static_cast<Total>(total.total()),
                                                         arcs(i).arc->capacity))
            return false;
        }

      return true;
    }

    /** Solve the linear program.

        @param[in] arcs its arcs, at least one
        @param[out] flow that of the commodity k through the arc i, in the
        place k*arcs.size() + i, if the result is `Optimal`
        @param[in,out] iterations those of the simplex are added
        @param[in] with_costs whether the cost counts, or any flow is good
        @return the status of the solution, checked if it is `Optimal`
    */
    typename Result::Status
    solve_program(const Array<LP_Arc> & arcs, Array<Flow_Type> & flow, size_t & iterations,
                  const bool with_costs = true) const
    {
      const size_t K = net.num_commodities();
      const size_t num_vars = K * arcs.size();  // x_{ij}^k for each arc and commodity

      // Create LP solver for minimization
      Simplex<Flow_Type> lp(num_vars);
      lp.set_minimize();

      // Set objective: minimize Σ c_ij^k * x_ij^k
      for (size_t k = 0; k < K; ++k)
        for (size_t i = 0; i < arcs.size(); ++i)
          lp.put_objetive_function_coef(k*arcs.size() + i, with_costs ? arcs(i).arc->cost(k) : Flow_Type{0});

      // Flow conservation constraints: Σ_j x_ij^k - Σ_j x_ji^k = b_i^k
      // Use equality constraints
      // Row format: n coefficients + RHS at the end
      // NOTE: We skip the sink node because the constraints are linearly
      // dependent (sum of all = 0). Only N-1 constraints are needed.
      for (size_t k = 0; k < K; ++k)
        {
          const auto& comm = net.get_commodity(k);

          for (typename Net::Node_Iterator nit(net); nit.has_curr(); nit.next_ne())
            {
              auto node = nit.get_curr();

              // Skip sink node - constraint is redundant
              if (node == comm.sink)
                continue;

              // Build constraint row: [coefficients, RHS]
              std::vector<Flow_Type> row(num_vars + 1, Flow_Type{0});

              // +1 for an arc that leaves the node and -1 for one that
              // enters it
              for (size_t i = 0; i < arcs.size(); ++i)
                {
                  if (arcs(i).src == node)
                    row[k*arcs.size() + i] += Flow_Type{1};
                  if (arcs(i).tgt == node)
                    row[k*arcs.size() + i] -= Flow_Type{1};
                }

              // b_i^k: the demand at the source, 0 at an intermediate node
              if (node == comm.source)
                row[num_vars] = comm.demand;

              // Add equality constraint (now works correctly with mixed LE constraints)
              lp.put_eq_restriction(row.data());
            }
        }

      // Capacity constraints: Σ_k x_ij^k ≤ u_ij
      for (size_t i = 0; i < arcs.size(); ++i)
        {
          if (is_unlimited(arcs(i).arc->capacity))
            continue;

          // Row format: [coefficients, RHS]
          std::vector<Flow_Type> row(num_vars + 1, Flow_Type{0});
          for (size_t k = 0; k < K; ++k)
            row[k*arcs.size() + i] = Flow_Type{1};

          row[num_vars] = arcs(i).arc->capacity;  // RHS

          lp.put_restriction(row.data());
        }

      // Prepare and solve LP
      lp.prepare_linear_program();
      const auto lp_state = lp.solve();
      iterations += lp.get_stats().iterations;

      if (lp_state == Simplex<Flow_Type>::Unbounded and with_costs)
        { // The cost goes down without end only if some flow meets the demands
          const auto status = solve_program(arcs, flow, iterations, false);
          return status == Result::Optimal ? Result::Unbounded : status;
        }

      if (lp_state != Simplex<Flow_Type>::Solved)
        return Result::Infeasible;

      // Load solution
      lp.load_solution();
      for (size_t i = 0; i < num_vars; ++i)
        if (const Flow_Type f = lp.get_solution(i); f < 0)
          flow.append(Flow_Type{0});  // Numerical cleanup
        else
          flow.append(f);

      return is_flow(arcs, flow) ? Result::Optimal : Result::Error;
    }

  public:
    /** @brief Construct solver for a network.
     *
     *  @param[in] network The multi-commodity network to solve.
     */
    explicit MCF_LP_Solver(Net& network) : net(network) {}

    /** @brief Solve the multi-commodity flow problem.
     *
     *  Formulates and solves the LP using the standard Simplex algorithm.
     *  The problem is formulated with equality constraints for flow
     *  conservation and inequality constraints for capacity.
     *
     *  The network may change between the construction of the solver and
     *  this call. The flows are written in the arcs only if the result is
     *  `Optimal`.
     *
     *  @return Result structure with status and cost: `Optimal` if there
     *          is a solution, whose flows satisfy `demands_satisfied()`
     *          and `capacities_respected()`, and have the cost that the
     *          result says (the first one throws if the source of a
     *          commodity that needs no flow is of another network); `Infeasible` if the demands can not be met;
     *          `Unbounded` if the cost can go down without end; or `Error`
     *          if the rounding spoiled the solution. The cost is the least
     *          one but for the tolerance of `Simplex`, which does not see
     *          a cost too small beside the others.
     *  @throw bad_alloc if there is no memory for the linear program.
     */
    Result solve()
    {
      Result result;
      auto start_time = std::chrono::high_resolution_clock::now();

      const size_t K = net.num_commodities();
      const size_t E = net.esize();

      if (K == 0 or E == 0)
        { // Without arcs, only a commodity that needs no flow is met
          result.status = Result::Optimal;
          if (demands_have_a_path(Array<LP_Arc>()))
            result.commodity_costs.resize(K, Flow_Type{0});
          else
            result.status = Result::Infeasible;
          return result;
        }

      // Build node index
      net.build_node_index();

      const auto arcs = arcs_of_the_program(true);
      if (not demands_have_a_path(arcs))
        {
          result.status = Result::Infeasible;
          return result;
        }

      Array<Flow_Type> flow;
      result.status = arcs.is_empty() ? Result::Optimal : solve_program(arcs, flow, result.iterations);
      if (not result.is_optimal())
        return result;

      // A loop takes all that fits of the commodity to which it pays the
      // most, if it pays any
      const auto others = arcs_of_the_program(false);
      Array<size_t> taken;
      for (size_t i = 0; i < others.size(); ++i)
        {
          taken.append(is_loop(others(i)) ? best_paid(others(i), K) : K);
          if (taken(i) < K and is_unlimited(others(i).arc->capacity))
            {
              result.status = Result::Unbounded;
              return result;
            }
        }

      // Write the solution, and add the costs of each commodity, in the
      // order of the arcs. The total adds them as total_cost() does, in
      // the order of the arcs and of the commodities in each one
      using Sum = multicommodity_detail::Sum_Type<Flow_Type>;
      Array<Sum> cost_at(net.get_num_arcs()*K, Sum{0}); // that of the arc a, commodity k: a*K + k
      for (size_t k = 0; k < K; ++k)
        {
          multicommodity_detail::Flow_Sum<Flow_Type> sum;
          size_t i = 0; // next one of arcs
          size_t j = 0; // next one of others
          size_t a = 0; // the arc
          for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne(), ++a)
            {
              auto arc = it.get_curr();
              Flow_Type f = 0;
              if (i < arcs.size() and arcs(i).arc == arc)
                f = flow(k*arcs.size() + i++);
              else if (taken(j++) == k)
                f = arc->capacity;

              arc->set_flow(k, f);
              if (f == 0)
                continue;
              const Sum cost = static_cast<Sum>(f) * arc->cost(k);
              sum.add(cost);
              cost_at(a*K + k) = cost;
            }
          result.commodity_costs.push_back(static_cast<Flow_Type>(sum.total()));
        }
      multicommodity_detail::Flow_Sum<Flow_Type> total;
      for (size_t i = 0; i < cost_at.size(); ++i)
        total.add(cost_at(i));
      result.total_cost = static_cast<Flow_Type>(total.total());

      auto end_time = std::chrono::high_resolution_clock::now();
      result.solve_time_ms = std::chrono::duration<double, std::milli>(
        end_time - start_time).count();

      return result;
    }

    /** @brief Print LP formulation (for debugging).
     *
     *  The numbers are those of the whole formulation, before solve()
     *  leaves anything out.
     *
     *  @param[in] max_constraints Maximum constraints to print.
     */
    void print_formulation(size_t max_constraints = 10) const
    {
      const size_t K = net.num_commodities();
      const size_t E = net.esize();
      const size_t V = net.vsize();

      std::cout << "=== MCF LP Formulation ===\n"
                << "Variables: " << (K * E) << " (K=" << K << " × E=" << E << ")\n"
                << "Constraints: " << (K * V + E)
                << " (flow: " << (K * V) << ", capacity: " << E << ")\n\n";

      std::cout << "Objective: minimize Σ c_ij^k * x_ij^k\n\n";

      std::cout << "Commodities:\n";
      for (size_t k = 0; k < K; ++k)
        {
          const auto& c = net.get_commodity(k);
          std::cout << "  k=" << k << ": demand=" << c.demand << "\n";
        }
    }
  };


  /** @brief Solve multi-commodity flow problem.
   *
   *  Convenience function to solve MCF on a network.
   *
   *  @tparam Net Network type.
   *  @param[in,out] net Network with commodities defined.
   *  @return Result with status and cost.
   *
   *  @see MCF_LP_Solver
   *  @ingroup Networks
   */
  template <class Net>
  MCF_Result<typename Net::Flow_Type> solve_multicommodity_flow(Net& net)
  {
    MCF_LP_Solver<Net> solver(net);
    return solver.solve();
  }

} // end namespace Aleph

# endif // TPL_MULTICOMMODITY_H
