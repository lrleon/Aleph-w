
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


/** @file tpl_netcost.H
    @brief Maximum flow minimum cost network algorithms.

    This file provides data structures and algorithms for solving the
    maximum flow minimum cost problem on capacitated networks.

    The main algorithm implemented is cycle-canceling, which first computes
    a maximum flow using Ford-Fulkerson (or another max-flow algorithm),
    then iteratively finds and cancels negative-cost cycles in the residual
    network using Bellman-Ford until no more negative cycles exist.

    @ingroup Networks
 *  @author Leandro Rabindranath León
*/

# ifndef TPL_NETCOST_H
# define TPL_NETCOST_H

# include <ah-graph-concepts.H>

# include <limits>
# include <chrono>
# include <utility>
# include <tpl_net.H>
# include <cookie_guard.H>
# include <tpl_dynMapTree.H>
# include <tpl_find_path.H>
# include <tpl_cut_nodes.H>
# include <Bellman_Ford.H>
# include <tpl_dfs_stack.H>  // ALEPH_FLATTEN
# include <generate_graph.H>
# include <ah-errors.H>

namespace Aleph
{
  /** Node type alias for cost networks.

      Uses the same node type as regular flow networks.

      @tparam Node_Info Type of information stored in the node.
      @ingroup Networks
  */
  template <typename Node_Info = Empty_Class>
  using Net_Cost_Node = Net_Node<Node_Info>;


  /** Arc type for maximum flow minimum cost networks.

      Net_Cost_Arc models an arc belonging to a flow network with
      associated costs per unit of flow.

      This class extends Net_Arc by adding a cost field that represents
      the cost per unit of flow through the arc. For residual arcs,
      the cost is negative (representing the refund of cost when
      reducing flow).

      @tparam Arc_Info Type representing attributes associated with the arc.
      @tparam F_Type Numeric type for capacity, flow, and cost values.
                     Must be the same type used for node flow accumulations.

      @see Net_Arc Net_Cost_Graph
      @ingroup Networks
  */
  template <typename Arc_Info = Empty_Class, typename F_Type = double>
  struct Net_Cost_Arc : public Net_Arc<Arc_Info, F_Type>
  {
    using Base = Net_Arc<Arc_Info, F_Type>;
    using Base::Base;

    /// Type representing flow, capacity, and cost values.
    using Flow_Type = F_Type;

    /// Cost per unit of flow (negative for residual arcs).
    Flow_Type cost = 0;

    /// Default constructor.
    Net_Cost_Arc() = default;

    /// Copy constructor.
    Net_Cost_Arc(const Net_Cost_Arc & a)
      : Base(a), cost(a.cost)
    { /* empty */
    }

    /// Copy assignment operator.
    Net_Cost_Arc &operator =(const Net_Cost_Arc & a)
    {
      if (&a == this)
        return *this;
      Base::operator=(a);
      cost = a.cost;
      return *this;
    }

    /// Return the cost of the current flow through this arc.
    Flow_Type flow_cost() const noexcept { return this->flow * cost; }
  };


  /** Capacitated flow network with costs associated to arcs.

      This type, derived from Net_Graph, models a capacitated network
      where each arc has an associated cost per unit of flow. This model,
      extending the capacitated network concept, considerably expands the
      range of combinatorial optimization problems by posing a max-min
      optimization. In this case, maximum flow at minimum cost.

      Being a derivation of Net_Graph, its interface is very similar, with
      the addition of parameters and methods to handle the cost of each arc.

      @tparam NodeT Node type (should be Net_Cost_Node or compatible).
      @tparam ArcT Arc type (should be Net_Cost_Arc or compatible).

      @see max_flow_min_cost_by_cycle_canceling Max_Flow_Min_Cost_By_Cycle_Canceling
      @ingroup Networks
  */
  template <class NodeT = Net_Cost_Node<Empty_Class>,
            class ArcT = Net_Cost_Arc<Empty_Class, double>>
  struct Net_Cost_Graph : public Net_Graph<NodeT, ArcT>
  {
    using Base = Net_Graph<NodeT, ArcT>;

    /// The underlying flow network type.
    using Net = Net_Graph<NodeT, ArcT>;

    /// Self type alias.
    using Net_MFMC = Net_Cost_Graph<NodeT, ArcT>;

    /// Arc type.
    using Arc = ArcT;

    /// Node type.
    using Node = NodeT;

    /// Type representing capacity, flow, and cost values.
    using Flow_Type = typename Arc::Flow_Type;

    /// Type of attribute stored in a node.
    using Node_Type = typename Node::Node_Type;

    /// Type of attribute stored in an arc.
    using Arc_Type = typename Arc::Arc_Type;

    /// Default constructor.
    Net_Cost_Graph() = default;

    /** Copy constructor.

        Creates a deep copy of the network, including all nodes, arcs,
        and their cost values.

        @param[in] net Network to copy.
    */
    Net_Cost_Graph(const Net_Cost_Graph & net) : Base(net)
    {
      zip(this->arcs(), net.arcs()).for_each([](const auto & p)
                                               {
                                                 auto atgt = p.first;
                                                 auto asrc = p.second;
                                                 atgt->cost = asrc->cost;
                                               });
    }

    /// Move constructor.
    Net_Cost_Graph(Net_Cost_Graph &&) = default;

    /// Copy assignment operator (uses copy-and-swap idiom).
    Net_Cost_Graph &operator =(const Net_Cost_Graph & net)
    {
      if (this == &net)
        return *this;
      Net_Cost_Graph tmp(net);  // copy construct (copies capacity, flow, and cost)
      tmp.get_cookie() = this->get_cookie(); // the network keeps its cookie
      this->swap(tmp);          // swap with copy
      return *this;
    }

    /// Move assignment operator.
    Net_Cost_Graph &operator =(Net_Cost_Graph &&) = default;

    /** Return a modifiable reference to the cost of an arc.

        @param[in] a Pointer to the arc.
        @return Reference to the arc's cost field.
    */
    Flow_Type &get_cost(Arc *a) noexcept { return a->cost; }

    /** Return the cost of an arc (const version).

        @param[in] a Pointer to the arc.
        @return The arc's cost value.
    */
    Flow_Type get_cost(Arc *a) const noexcept { return a->cost; }

    /** Compute the cost of the flow through an arc.

        @param[in] a Pointer to the arc.
        @return The product of flow and cost for this arc.
    */
    static Flow_Type arc_flow_cost(Arc *a) noexcept { return a->flow_cost(); }

    /** Create and insert an arc in a flow network with costs.

        The created arc has zero initial flow.

        @param[in] src_node Source node.
        @param[in] tgt_node Target node.
        @param[in] cap Capacity value of the arc.
        @param[in] __cost Cost per unit of flow.
        @return Pointer to the new arc.
        @throw bad_alloc If there is not enough memory.
    */
    virtual Arc * insert_arc(Node *src_node, Node *tgt_node,
                             const Flow_Type & cap, const Flow_Type & __cost)
    {
      Arc *a = Net::insert_arc(src_node, tgt_node, cap, 0, Arc_Type());
      a->cost = __cost;
      return a;
    }

    /** Create and insert an arc with arc info using perfect forwarding.

        @tparam Args Types of arguments to forward to Arc_Type constructor.
        @param[in] src_node Source node.
        @param[in] tgt_node Target node.
        @param[in] cap Capacity value.
        @param[in] __cost Cost per unit of flow.
        @param[in] args Arguments to forward to Arc_Type constructor.
        @return Pointer to the new arc.
    */
    template <typename... Args>
    Arc * emplace_arc(Node *src_node, Node *tgt_node,
                      const Flow_Type & cap, const Flow_Type & __cost,
                      Args &&... args)
    {
      auto a = Net::insert_arc(src_node, tgt_node, cap, 0,
                               Arc_Type(std::forward<Args>(args)...));
      a->cost = __cost;
      return a;
    }

    /** Insert arc (internal use only).

        Used by internal algorithms. Creates an arc with zero cost.

        @param[in] src_node Source node.
        @param[in] tgt_node Target node.
        @return Pointer to the new arc.
        @warning For internal use only. Do not call directly.
    */
    virtual Arc * insert_arc(Node *src_node, Node *tgt_node)
    {
      Arc *a = Net::insert_arc(src_node, tgt_node, Arc_Type());
      a->cost = 0;
      return a;
    }

    /** Compute the total cost of flow circulating through the network.

        Sums up the flow cost (flow * cost) for all arcs in the network.

        @return Total flow cost.
    */
    Flow_Type flow_cost() const
    {
      Flow_Type total = 0;
      for (Arc_Iterator<Net_MFMC> it(*this); it.has_curr(); it.next_ne())
        {
          Arc *a = it.get_curr();
          total += a->flow_cost();
        }
      return total;
    }

    /** Compute outgoing flow parameters for a node.

        @param[in] p Node to analyze.
        @return Tuple of (total capacity, total flow, total cost) for
                all outgoing arcs.
    */
    auto out_pars(Node *p)
    {
      Flow_Type cap_sum = 0, flow_sum = 0, cost_sum = 0;
      for (_Out_Iterator<Net> it(p); it.has_curr(); it.next_ne())
        {
          Arc *a = it.get_curr();
          cap_sum += a->cap;
          flow_sum += a->flow;
          cost_sum += a->cost;
        }
      return std::make_tuple(cap_sum, flow_sum, cost_sum);
    }

    /** Compute incoming flow parameters for a node.

        @param[in] p Node to analyze.
        @return Tuple of (total capacity, total flow, total cost) for
                all incoming arcs.
    */
    auto in_pars(Node *p)
    {
      Flow_Type cap_sum = 0, flow_sum = 0, cost_sum = 0;
      for (_In_Iterator<Net> it(p); it.has_curr(); it.next_ne())
        {
          Arc *a = it.get_curr();
          cap_sum += a->cap;
          flow_sum += a->flow;
          cost_sum += a->cost;
        }
      return std::make_tuple(cap_sum, flow_sum, cost_sum);
    }
  };


  namespace net_detail
  {
    /// What a residual arc of a floating flow has left: if it is a mirror,
    /// the flow of its image, exactly; else its capacity less its flow. A
    /// mirror keeps cap - flow as its flow, and cap - (cap - flow) is NaN
    /// for an infinite capacity, and 0 for max() with a small flow
    template <class Arc>
    inline auto residual_room(const Arc *a) noexcept
    {
      return a->is_residual ? a->img->flow : a->cap - a->flow;
    }
  } // namespace net_detail


  /** Arc filter for residual networks.

      Filters arcs based on residual capacity (cap > flow). What a mirror
      of a floating flow has left is the flow of its image, exactly: it
      keeps cap - flow as its own flow, which for a capacity that is
      infinite, or much larger than the flow, is the capacity again. So the
      `img` of a mirror, if it is not null, must be an arc that exists.

      @tparam Net Network type.
      @ingroup Networks
  */
  template <class Net>
  struct Res_Filt
  {
    /// Constructor (node parameter ignored).
    Res_Filt(typename Net::Node *) noexcept {}

    /// Default constructor.
    Res_Filt() noexcept = default;

    /** Check if arc has residual capacity.

        @param[in] a Arc to check.
        @return true if the arc has something left, false otherwise.
    */
    bool operator ()(typename Net::Arc *a) const noexcept
    {
      if constexpr (std::is_floating_point_v<std::remove_cvref_t<decltype(a->flow)>>
                    and requires { a->is_residual; a->img != nullptr; a->img->flow > 0; })
        if (a->is_residual and a->img != nullptr)
          return net_detail::residual_room(a) > 0;
      return a->cap > a->flow;
    }
  };


  /** Arc filter for the residual networks of a floating flow: an arc has
      residual capacity if it has more than a tolerance left. The cycle
      canceling took it up to 7.12.1, with a tolerance of the largest flow
      of the network, beside which an arc of a small capacity had nothing
      left; it closes now the arcs of each cycle by the flows of that
      cycle (see netcost_detail::cancel_or_close()), and the filter stays
      for the code that searches a residual network with a tolerance of
      its own. A residue of rounding of a capacity, of the
      order of an ulp, was the slack of negative cycles that the canceling
      took, each leaving such a residue for another, so that it did not
      end. What a mirror has left is the flow of its image (see
      net_detail::residual_room()): for an arc of capacity infinity or
      max(), cap - (cap - flow) was NaN or 0, and the canceling could not
      take back its flow.

      @tparam Net Residual network type.
      @ingroup Networks
  */
  template <class Net>
  struct Res_Filt_With_Tolerance
  {
    /// An arc with no more than it left has no residual capacity.
    typename Net::Flow_Type tol{0};

    /// Constructor (node parameter ignored).
    Res_Filt_With_Tolerance(typename Net::Node *) noexcept {}

    /// Default constructor.
    Res_Filt_With_Tolerance() noexcept = default;

    /// A filter of tolerance t.
    explicit Res_Filt_With_Tolerance(const typename Net::Flow_Type & t) noexcept : tol(t) {}

    /** Check if arc has residual capacity beyond the tolerance.

        @param[in] a Arc to check.
        @return true if what a has left, net_detail::residual_room(a), is
                above tol, false otherwise.
    */
    bool operator ()(typename Net::Arc *a) const noexcept
    {
      return net_detail::residual_room(a) > tol;
    }
  };


  /** Cost distance functor for Bellman-Ford on residual networks.

      Provides the cost of an arc as its "distance" for shortest path
      algorithms.

      @tparam Net Network type.
      @ingroup Networks
  */
  template <class Net>
  struct Rcost
  {
    Rcost() noexcept = default;

    using Distance_Type = typename Net::Flow_Type;

    /** Return the cost of an arc.

        @param[in] a Arc to get cost from.
        @return The arc's cost value.
    */
    typename Net::Flow_Type operator ()(typename Net::Arc *a) const noexcept
    {
      return a->cost;
    }

    /** Reset arc to zero state.

        Sets capacity to max, flow and cost to zero.

        @param[in] a Arc to reset.
    */
    static void set_zero(typename Net::Arc *a) noexcept
    {
      a->cap = std::numeric_limits<Distance_Type>::max();
      a->flow = 0;
      a->cost = 0;
    }
  };


  /** Cost of a residual arc, with a tolerance for the relaxations of
      Bellman-Ford (see the parameter Distance of Bellman_Ford). The cycle
      canceling took it for a floating flow up to 7.12.1, with a tolerance
      of the largest cost of the network, which hid the negative cycles of
      the small costs; it adds up now each cost with the margin of its
      rounding (see netcost_detail::cost_with_margin()), and the functor
      stays for the code that searches with a tolerance of its own. With
      costs that are not
      exact in binary, as tenths, the rounding of the sums made a cycle of
      cost zero negative, as an arc with a partial flow and its residual,
      at c and -c; cancelling it moved no flow, and the canceling did not
      end.

      @tparam Net Residual network type.
      @ingroup Networks
  */
  template <class Net>
  struct Rcost_With_Tolerance : public Rcost<Net>
  {
    /// A relaxation must improve a distance by more than it.
    typename Net::Flow_Type tol{0};

    Rcost_With_Tolerance() noexcept = default;

    /// A cost of tolerance t.
    explicit Rcost_With_Tolerance(const typename Net::Flow_Type & t) noexcept : tol(t) {}

    /// Return the tolerance.
    typename Net::Flow_Type tolerance() const noexcept { return tol; }
  };


  namespace net_detail
  {
    /// Whether an arc of capacity cap has none: infinite, or max()
    template <typename Flow_Type>
    inline bool without_capacity(const Flow_Type & cap) noexcept
    {
      return not (cap < std::numeric_limits<Flow_Type>::max());
    }

    /** Refuse an infinite maximum flow before minimizing its cost.

        A path from the source to the sink of arcs of infinite capacity
        makes the maximum flow infinite, which has no cost to minimize: the
        network simplex took it as a flow that is not feasible, and the
        cycle canceling returned it with an infinite cost. The network
        keeps the flow.

        @param[in] net Network with the maximum flow.
        @param[in] algorithm Name of the algorithm, for the message.
        @throw std::domain_error If the flow of `net` is infinite.
    */
    template <class Net>
    void refuse_infinite_maximum_flow(const Net & net, const char * algorithm)
    {
      using Flow_Type = typename Net::Flow_Type;
      if constexpr (std::numeric_limits<Flow_Type>::has_infinity)
        ah_domain_error_if(net.flow_value() == std::numeric_limits<Flow_Type>::infinity())
          << algorithm << ": the maximum flow is infinite, through a path of arcs of "
          << "infinite capacity from the source to the sink";
      else
        {
          (void) net;
          (void) algorithm;
        }
    }
  } // namespace net_detail


  namespace netcost_detail
  {
    /// The type in which the algorithms add up costs, potentials and
    /// distances: long long for an integer flow of fewer bits, whose sums
    /// overflowed with costs that fit, as a path of arcs of cost 1e9 in an
    /// int; the type of the flow else.
    template <typename F>
    using Cost_Sum = std::conditional_t<std::is_integral_v<F> and (sizeof(F) < sizeof(long long)),
                                        long long, F>;

    /** A sum of floating costs in twice the precision of their type, as
        hi + lo, by the error-free addition of Knuth: a cost of a far
        magnitude does not round off the small ones that are added to it,
        as tenths beside 1e13, so that the potentials and the distances of
        a floating flow compare as their costs are, and not within a
        tolerance of the largest cost of the network. A sum keeps twice
        the bits of F, 106 for a double, and is within some 2^-104 of the
        absolute values of its terms: costs whose magnitudes are more
        than the bits of one F apart, 2^53 for a double, lose the low
        bits of the small one.

        Unlike net_detail::Flow_Sum, which only gathers terms, it is a
        value: hi is the sum rounded to F and lo what that rounding left
        out, so that two sums compare by hi and then by lo. A sum that
        does not fit in F, or of a term that is not finite, is as that of
        F, with nothing in lo: infinity, or NaN. So is one whose rounded
        parts add up beyond F, half a unit of its last place above the
        largest number, though what they left out takes it back below:
        the largest number less a quarter of that unit, and half of it
        more. It needs strict floating arithmetic, as Flow_Sum.

        @tparam F Floating type of the costs.
    */
    template <typename F>
    struct Wide_Sum
    {
#if defined(__FAST_MATH__) || defined(_M_FP_FAST)
      static_assert(not std::is_floating_point_v<F>,
                    "The floating costs of tpl_netcost.H need strict floating "
                    "arithmetic, which -ffast-math and /fp:fast are not");
#endif

      F hi{0};  ///< The sum, rounded
      F lo{0};  ///< What its rounding left out

      /// The sum of no terms, 0.
      constexpr Wide_Sum() noexcept = default;

      /// The sum of the term x alone.
      constexpr Wide_Sum(const F & x) noexcept : hi(x) {}

      /// The sum h + l, where l is what the rounding of h left out.
      constexpr Wide_Sum(const F & h, const F & l) noexcept : hi(h), lo(l) {}

      /// a + b, in twice the precision of F: the rounded parts add up
      /// without error, and what they left out, with one rounding.
      friend Wide_Sum operator +(const Wide_Sum & a, const Wide_Sum & b) noexcept
      {
        const F s = a.hi + b.hi;
        const F t = s - a.hi;  // what s took of b.hi; the rest is its error
        const F rest = a.lo + b.lo;
        F e = ((a.hi - (s - t)) + (b.hi - t)) + rest;
        F h = s + e;
        F l = e - (h - s);
        if (std::isfinite(l)) [[likely]]
          return Wide_Sum(h, l);

        // It is not finite, or a step went beyond the type, within a
        // place of the largest number: none does if s leaves its larger
        // part first, which is exact, and then the error of s is what
        // the other part did not give it. This way is short, so that
        // the addition stays inline where it is added up most
        e = (std::abs(a.hi) >= std::abs(b.hi) ? b.hi - (s - a.hi) : a.hi - (s - b.hi)) + rest;
        h = s + e;
        l = e - (h - s);
        if (std::isfinite(l))
          return Wide_Sum(h, l);
        return Wide_Sum(std::isfinite(s) ? h : s);  // as that of F
      }

      /// The opposite of the sum.
      constexpr Wide_Sum operator -() const noexcept { return Wide_Sum(-hi, -lo); }

      /// a - b: the sum of a and the opposite of b.
      friend Wide_Sum operator -(const Wide_Sum & a, const Wide_Sum & b) noexcept { return a + (-b); }

      /// Add b to this sum.
      Wide_Sum & operator +=(const Wide_Sum & b) noexcept { return *this = *this + b; }

      /// Take b away from this sum.
      Wide_Sum & operator -=(const Wide_Sum & b) noexcept { return *this = *this - b; }

      /// Whether a is below b.
      friend constexpr bool operator <(const Wide_Sum & a, const Wide_Sum & b) noexcept
      {
        return a.hi < b.hi or (a.hi == b.hi and a.lo < b.lo);
      }

      /// Whether a is above b.
      friend constexpr bool operator >(const Wide_Sum & a, const Wide_Sum & b) noexcept { return b < a; }

      /// Whether a and b are the same sum.
      friend constexpr bool operator ==(const Wide_Sum & a, const Wide_Sum & b) noexcept
      {
        return a.hi == b.hi and a.lo == b.lo;
      }

      /// Whether a + b is not below c, for sure, told by their rounded
      /// parts alone: what these leave out, and the rounding of this test,
      /// is within 2 epsilons of their absolute values. When it is false
      /// the sum tells. Bellman_Ford asks it before each sum of a
      /// relaxation: most of them need no sum then.
      friend bool sum_is_not_below(const Wide_Sum & a, const Wide_Sum & b, const Wide_Sum & c) noexcept
      {
        return a.hi + b.hi - c.hi
          > 2 * std::numeric_limits<F>::epsilon() * (std::abs(a.hi) + std::abs(b.hi) + std::abs(c.hi));
      }
    };

    /// How many epsilons of a floating cost its margin is (see
    /// cost_with_margin()).
    template <typename F>
    inline constexpr F cost_margin = 4 * std::numeric_limits<F>::epsilon();

    /// The least absolute cost whose margin is exact, 2^-970 for a
    /// double: a smaller cost has the margin of this one (see
    /// cost_with_margin()).
    template <typename F>
    inline constexpr F least_cost_with_margin = std::numeric_limits<F>::min() / std::numeric_limits<F>::epsilon();

    /// How far the sum of two Wide_Sum may be from that of their terms,
    /// as a part of the absolute values of their rounded parts: 4 squares
    /// of an epsilon, 2e-31 for a double. The rounded parts add up
    /// without error, and what they left out, an epsilon of them, with
    /// two roundings.
    template <typename F>
    inline constexpr F sum_noise = 4 * std::numeric_limits<F>::epsilon() * std::numeric_limits<F>::epsilon();

    /// How far the sum in twice the precision of two numbers whose
    /// rounded parts are a and b may be from theirs (see sum_noise). Each
    /// part is taken apart, so that the largest numbers do not go beyond
    /// the type.
    template <typename F>
    constexpr F noise_of_sum(const F & a, const F & b) noexcept
    {
      return sum_noise<F> * (a < 0 ? -a : a) + sum_noise<F> * (b < 0 ? -b : b);
    }

    /** A floating cost c with the margin of its rounding: c + 4 epsilons
        of |c|, exactly. A cost that is not exact in binary, as a tenth,
        is within half an epsilon of what it stands for, and one that the
        program computed, within some more; so a cycle whose costs add up
        to zero, as 0.1 + 0.2 - 0.3, or an arc with a partial flow and its
        residual, at c and -c, adds up a little below zero or above it.
        With their margins, the costs of a cycle add up below zero only if
        they add up below -4 epsilons of the sum of their absolute values:
        the cycle lowers the cost by more than the rounding of its own
        costs, whatever the other costs of the network are.

        A cost below least_cost_with_margin in absolute value, zero too,
        has the margin of that number: 4 epsilons of a smaller one are
        not exact, or are zero, and the margins of the costs of a cycle
        did not add up above what the cycle was below zero. A cost that
        goes beyond the type with its margin, as the largest number, has
        none, and neither has one that is not finite: it is the cost alone.

        @param[in] c The cost.
        @return c with its margin, in twice the precision.
    */
    template <typename F>
    Wide_Sum<F> cost_with_margin(const F & c) noexcept
    {
      const F margin = cost_margin<F> * std::max(std::abs(c), least_cost_with_margin<F>);
      const Wide_Sum<F> sum = Wide_Sum<F>(c) + Wide_Sum<F>(margin);
      return std::isfinite(sum.hi) ? sum : Wide_Sum<F>(c);
    }

    /** The potential of a node of the tree of the network simplex, for a
        floating flow: the costs of the arcs of the tree down to the node,
        added up with their signs in twice the precision, and how far that
        sum may be from theirs by the rounding of each addition (see
        noise_of_sum()), which tells whether the sign of a reduced cost is
        that of the costs of its cycle.

        @tparam F Floating type of the costs.
    */
    template <typename F>
    struct Tree_Potential
    {
      Wide_Sum<F> sum;  ///< The potential
      F noise{0};       ///< How far it may be from the sum of the costs of its arcs

      /// The potential x of a root, which adds up no arc.
      constexpr Tree_Potential(const F & x = 0) noexcept : sum(x) {}

      /// The potential s of a node, which may be n away from the sum of
      /// the costs of its arcs.
      constexpr Tree_Potential(const Wide_Sum<F> & s, const F & n) noexcept : sum(s), noise(n) {}

      /// That of a child of a node of potential p, joined by an arc of
      /// cost c that goes to the node.
      friend Tree_Potential operator +(const Tree_Potential & p, const F & c) noexcept
      {
        return Tree_Potential(p.sum + Wide_Sum<F>(c), p.noise + noise_of_sum(p.sum.hi, c));
      }

      /// That of a child of a node of potential p, joined by an arc of
      /// cost c that goes from the node.
      friend Tree_Potential operator -(const Tree_Potential & p, const F & c) noexcept { return p + -c; }
    };

    /// What a residual arc keeps for the cycle canceling of an integer
    /// flow: nothing.
    template <typename F, bool = std::is_floating_point_v<F>>
    struct Residual_State {};

    /// What a residual arc keeps for the cycle canceling of a floating
    /// flow.
    template <typename F>
    struct Residual_State<F, true>
    {
      /// Its cost with margin (see cost_with_margin()), computed once:
      /// each relaxation of Bellman-Ford reads it.
      Wide_Sum<F> margin_cost;

      /// Whether the searches leave it out: what it has left is within
      /// the rounding of its flow, or of the flows of a cycle through it
      /// (see cancel_or_close()), or its flow rounds the pushes that the
      /// search is for (see open_below()).
      bool closed = false;

      /// Whether it waits for the search of the level of what it has
      /// left (see open_arc_below()): a cycle closed it, or a push of a
      /// search by levels left it no more than the level, or opened it
      /// to a cycle of larger flows than those of the search (see
      /// cancel_or_close()).
      bool waits = false;
    };
  } // namespace netcost_detail

  /** Residual arc type with mirror pointer.

      Extends Net_Cost_Arc with a flag indicating if this is a residual
      arc and a pointer to the mirror arc in the opposite direction.

      @tparam Ftype Flow/cost numeric type.
      @ingroup Networks
  */
  template <typename Ftype>
  struct Res_Arc : public Net_Cost_Arc<Empty_Class, Ftype>, public netcost_detail::Residual_State<Ftype>
  {
    using Base = Net_Cost_Arc<Empty_Class, Ftype>;
    using Base::Base;

    /// True if this is a residual (backward) arc.
    bool is_residual = false;

    /// Pointer to the mirror arc in the opposite direction.
    Res_Arc *img = nullptr;
  };


  /** Residual network type alias.

      @tparam Ftype Flow/cost numeric type.
      @ingroup Networks
  */
  template <typename Ftype>
  using Residual_Net = Net_Cost_Graph<Net_Node<Empty_Class>, Res_Arc<Ftype>>;

  namespace netcost_detail
  {
    /// The cost of an arc of a residual network for Bellman_Ford, added up
    /// in Cost_Sum: that of a residual arc is the opposite of the cost of
    /// its image, which create_residual_arc() cannot give it for the least
    /// integer. With an int flow, the opposite of INT_MIN overflowed the
    /// arc, and arcs of cost 1e9 the sums.
    template <class Rnet>
    struct Residual_Cost
    {
      /// The type of the sums of Bellman_Ford.
      using Distance_Type = Cost_Sum<typename Rnet::Flow_Type>;

      /// The cost of `a`, in Distance_Type.
      Distance_Type operator ()(typename Rnet::Arc *a) const noexcept
      {
        return a->is_residual ? -Distance_Type(a->img->cost) : Distance_Type(a->cost);
      }
    };

    /// The cost with margin of an arc of the residual network of a
    /// floating flow, for Bellman_Ford, added up in twice the precision
    /// (see cost_with_margin()).
    template <class Rnet>
    struct Margin_Cost
    {
      /// The type of the sums of Bellman_Ford.
      using Distance_Type = Wide_Sum<typename Rnet::Flow_Type>;

      /// The cost with margin of `a`, which prepare() computed.
      const Distance_Type & operator ()(typename Rnet::Arc *a) const noexcept { return a->margin_cost; }

      /// Compute the cost with margin of `a`: that of a residual arc is
      /// of the opposite of the cost of its image.
      static void prepare(typename Rnet::Arc *a) noexcept
      {
        a->margin_cost = cost_with_margin(a->cost);
      }
    };

    /// Arc filter for the residual network of a floating flow: an arc has
    /// residual capacity if it has something left, and the canceling has
    /// not closed it (see cancel_or_close()).
    template <class Rnet>
    struct Open_Filt
    {
      /// Constructor (node parameter ignored).
      Open_Filt(typename Rnet::Node *) noexcept {}

      /// Default constructor.
      Open_Filt() noexcept = default;

      /// Whether `a` is open and has something left.
      bool operator ()(typename Rnet::Arc *a) const noexcept
      {
        return not a->closed and net_detail::residual_room(a) > 0;
      }
    };
  } // namespace netcost_detail


  /** Create a pair of residual arcs in the residual network.

      For each arc in the original network, creates two arcs in the
      residual network: a forward arc with the same cost and a backward
      (residual) arc with negative cost.

      @tparam Res_Net Residual network type.
      @param[in,out] residual_net The residual network to insert arcs into.
      @param[in] src Source node in residual network.
      @param[in] tgt Target node in residual network.
      @param[in] cap Capacity of the arc.
      @param[in] flow Current flow on the arc.
      @param[in] cost Cost per unit of flow.
      @return Pointer to the forward arc.

      @pre flow <= cap; the cost may be negative
      @note The opposite of the least integer has no value in its type:
      for a signed integer cost that is the least, the backward arc has
      the largest, and max_flow_min_cost_by_cycle_canceling() reads the
      cost of its image.
      @ingroup Networks
  */
  template <class Res_Net>
  typename Res_Net::Arc *
  create_residual_arc(Res_Net & residual_net,
                      typename Res_Net::Node *src,
                      typename Res_Net::Node *tgt,
                      const typename Res_Net::Flow_Type cap,
                      const typename Res_Net::Flow_Type flow,
                      const typename Res_Net::Flow_Type cost)
  {
    assert(flow <= cap);

    using F = typename Res_Net::Flow_Type;
    F rcost;
    if constexpr (std::is_integral_v<F> and std::is_signed_v<F>)
      rcost = cost == std::numeric_limits<F>::lowest() ? std::numeric_limits<F>::max() : F(-cost);
    else
      rcost = -cost;

    auto arc = residual_net.insert_arc(src, tgt, cap, cost);
    auto rarc = residual_net.insert_arc(tgt, src, cap, rcost);

    arc->is_residual = false;
    arc->flow = flow;
    arc->img = rarc;

    rarc->is_residual = true;
    rarc->img = arc;
    rarc->flow = arc->cap - arc->flow;

    assert(arc->cap == cap and arc->flow == flow and arc->cost == cost);
    assert(rarc->cap == cap and rarc->flow == cap - flow and rarc->cost == rcost);

    return arc;
  }


  /** Build a residual network from a flow network.

      Creates a residual network with forward and backward arcs for each
      arc in the original network. Also builds a mapping from original
      arcs to residual arcs.

      @tparam Net Original network type.
      @param[in] net The original flow network.
      @param[out] rnet The residual network to populate.
      @param[out] arcs Mapping from original arcs to residual arcs.
      @return Pointer to the source node in the residual network.

      @throw domain_error If network is not single source and single sink.
      @ingroup Networks
  */
  template <class Net>
  typename Residual_Net<typename Net::Flow_Type>::Node *
  build_residual_net(const Net & net,
                     Residual_Net<typename Net::Flow_Type> & rnet,
                     DynMapTree<void *, void *> & arcs)
  {
    ah_domain_error_if(not (net.is_single_source() and net.is_single_sink()))
      << "Network is not single source and single sink";

    using Rnet = Residual_Net<typename Net::Flow_Type>;

    // Copy nodes from net to residual network
    for (typename Net::Node_Iterator it(net); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr();
        auto q = rnet.insert_node();
        map_nodes<Net, Rnet>(p, q);
      }

    // Create residual arcs and build mapping
    for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
      {
        auto ga = it.get_curr();
        auto gsrc = static_cast<typename Net::Node *>(ga->src_node);
        auto gtgt = static_cast<typename Net::Node *>(ga->tgt_node);

        auto rsrc = mapped_node<Net, Rnet>(gsrc);
        auto rtgt = mapped_node<Net, Rnet>(gtgt);
        auto ra = create_residual_arc(rnet, rsrc, rtgt,
                                      ga->cap, ga->flow, ga->cost);
        arcs.insert(ga, ra);
      }

    assert(check_residual_net(rnet));

    return static_cast<typename Rnet::Node *>(NODE_COOKIE(net.get_source()));
  }


  /** Verify residual network consistency.

      Checks that each arc's mirror pointer forms a valid bidirectional link.

      @tparam Res_Net Residual network type.
      @param[in] net The residual network to check.
      @return true if all mirror pointers are consistent.
      @ingroup Networks
  */
  template <class Res_Net>
  bool check_residual_net(const Res_Net & net)
  {
    return net.all_arcs([](typename Res_Net::Arc *a)
                          {
                            return a->img != nullptr and a->img->img == a;
                          });
  }


  /** Cancel a negative cycle by augmenting flow.

      Finds the minimum slack (residual capacity) along the cycle and
      augments flow by that amount, which cancels the negative cycle.

      @tparam Res_Net Residual network type.
      @param[in] path The cycle path to cancel.

      @pre path must be a non-empty cycle with positive residual capacity
           on all arcs.
      @throw domain_error If the path is empty or not a cycle, or if it has
             no bound: each of its arcs goes forward, through an arc
             without capacity (infinite or max()).
      @ingroup Networks
  */
  template <class Res_Net>
  void cancel_cycle(const Res_Net &, const Path<Res_Net> & path)
  {
    ah_domain_error_if(path.is_empty() or not path.is_cycle())
      << "Path is empty or not a cycle";

    using Ftype = typename Res_Net::Flow_Type;

    // Determine minimum slack (bottleneck capacity) of the cycle; a cycle
    // that only arcs without capacity make has none, and its flow would
    // grow without bound: by infinity, of cost NaN, or by max()
    Ftype slack = std::numeric_limits<Ftype>::max();
    bool bounded = false;
    path.for_each_arc([&slack, &bounded](typename Res_Net::Arc *a)
                        {
                          Ftype room;
                          if constexpr (std::is_floating_point_v<Ftype>)
                            room = net_detail::residual_room(a);
                          else
                            room = a->cap - a->flow;
                          assert(room > 0);
                          slack = std::min(slack, room);
                          bounded = bounded or a->is_residual
                            or not net_detail::without_capacity(a->cap);
                        });
    ah_domain_error_if(not bounded)
      << "cancel_cycle(): the cycle has no bound: its arcs have no capacity";

    // Cancel the cycle by augmenting flow. With a floating slack, an arc
    // takes it within its capacity, and its capacity, exactly, if the slack
    // covers what it has left, and its mirror takes the rest: by rounding,
    // the arc that bounds the cycle went beyond, or the mirror below zero,
    // and an arc of the network carried more than its capacity, or less
    // than nothing. A mirror takes the slack from the flow of its image,
    // which the slack does not exceed, as it is what the mirror has left:
    // the flow goes to zero, exactly, if the mirror bounds the cycle.
    // cap - flow lost that flow for an arc of capacity infinity or max()
    path.for_each_arc([slack](typename Res_Net::Arc *a)
                        {
                          auto img = a->img;
                          assert(img->img == a);
                          assert(a->cap == img->cap);
                          if constexpr (std::is_floating_point_v<Ftype>)
                            {
                              if (a->is_residual)
                                {
                                  img->flow -= slack;
                                  a->flow = a->cap - img->flow;
                                }
                              else
                                {
                                  a->flow = a->cap - a->flow <= slack
                                    ? a->cap : std::min(a->flow + slack, a->cap);
                                  img->flow = a->cap - a->flow;
                                }
                            }
                          else
                            {
                              a->flow += slack;
                              img->flow -= slack;
                            }
                        });
  }


  namespace netcost_detail
  {
    /// The least amount that the canceling pushes along a cycle whose
    /// largest flow is `largest`: more than 4 epsilons of it. A push of
    /// no more than that is lost, for the most part, in the rounding of
    /// that flow, and leaves a residue for another cycle.
    template <typename F>
    constexpr F least_push(const F & largest) noexcept
    {
      return 4 * std::numeric_limits<F>::epsilon() * largest;
    }

    /// The flow that a push through the arc `a` of a residual network
    /// goes beside: that of its arc of the network.
    template <class Arc>
    auto flow_beside(const Arc *a) noexcept { return a->is_residual ? a->img->flow : a->flow; }

    /** Open or close the arc `a` of the residual network of a floating
        flow for a search of the canceling among the flows that do not
        round a push of `level`.

        It is closed if a push of `level`, or of less, is within
        least_push() of the flow of its arc of the network, so that no
        cycle through it could take what an arc that waits has left; if
        what it has left itself is within least_push() of that flow, a
        residue of rounding that no cycle can push; and if it waits (see
        cancel_or_close()) with less than `level` left: a flow that is
        open may still round it, and a cycle would close it again; its
        turn is the level of what it has left. Else it is open.

        @param[in,out] a The arc.
        @param[in] level The largest push that the search is for.
    */
    template <class Arc, typename F>
    void open_arc_below(Arc *a, const F & level) noexcept
    {
      const F least = least_push(flow_beside(a));
      const F room = net_detail::residual_room(a);
      a->closed = (a->waits and room < level) or least >= level or room <= least;
    }

    /** Open the arcs of the residual network of a floating flow for a
        search of the canceling among the flows that do not round a push
        of `level`: each one as open_arc_below(). With a level of
        infinity, only the residues and the arcs that wait are closed.

        @param[in,out] rnet The residual network.
        @param[in] level The largest push that the search is for.
    */
    template <class Res_Net>
    void open_below(Res_Net & rnet, const typename Res_Net::Flow_Type & level)
    {
      for (typename Res_Net::Arc_Iterator it(rnet); it.has_curr(); it.next_ne())
        open_arc_below(it.get_curr_ne(), level);
    }

    /** What the arc with the most left has left, among the arcs that
        wait for a search of a level below `level`.

        Those are the arcs that wait with less than `level` left, and
        more than the rounding of their own flow: something that the
        smaller flows do not round.

        @param[in] rnet The residual network, after the search.
        @param[in] level The level of the search.
        @return What that arc has left, which is less than `level`; 0 if
                no arc waits.
    */
    template <class Res_Net>
    typename Res_Net::Flow_Type
    largest_waiting_room(Res_Net & rnet, const typename Res_Net::Flow_Type & level)
    {
      typename Res_Net::Flow_Type largest{0};
      for (typename Res_Net::Arc_Iterator it(rnet); it.has_curr(); it.next_ne())
        if (auto a = it.get_curr_ne(); a->waits)
          {
            const auto least = least_push(flow_beside(a));
            const auto room = net_detail::residual_room(a);
            if (least < room and room < level)
              largest = std::max(largest, room);
          }
      return largest;
    }

    /** Whether an arc of the residual network is beside a flow whose
        rounding is between `from` and `to`: its least_push() is `from`
        or more, and no more than `to`.

        A cycle through that arc pushes no slack up to `from`, and may
        push one of `to`.

        @param[in] rnet The residual network.
        @param[in] from The least rounding.
        @param[in] to The largest one.
        @return Whether there is such an arc.
    */
    template <class Res_Net>
    bool has_flow_that_rounds(Res_Net & rnet, const typename Res_Net::Flow_Type & from,
                              const typename Res_Net::Flow_Type & to)
    {
      for (typename Res_Net::Arc_Iterator it(rnet); it.has_curr(); it.next_ne())
        if (const auto least = least_push(flow_beside(it.get_curr_ne())); from <= least and least <= to)
          return true;
      return false;
    }

    /// What cancel_or_close() did with a cycle.
    enum class Cycle_Fate
    {
      Cancelled,  ///< It pushed the slack of the cycle along it
      Closed,     ///< It closed the arcs of the cycle that take no push
      Refused     ///< The costs of the cycle do not add up below zero: it closed its arc with the least left
    };

    /** Cancel a negative cycle of the residual network of a floating
        flow, if its slack can be pushed along it; else, close the arcs
        that keep it from being pushed.

        The slack is pushed if it is above least_push() of the largest
        flow of the arcs of the cycle. One that is not is a residue of
        rounding beside that flow, which the push would round away,
        leaving another residue: the canceling took such cycles one after
        another, and did not end. Then no flow moves, and each arc of the
        cycle with no more than that left waits: Open_Filt leaves it out
        until the canceling searches among the flows that do not round
        what it has left (see open_arc_below()), or until a cycle through
        its mirror gives it more. A residue is measured so by the flows
        of the cycle where it is to be pushed, and not by the largest
        flow of the network, beside which an arc of a small capacity had
        nothing left.

        After a push, each arc of the cycle has given its mirror what it
        took, and both are opened or closed again for the search of
        `level` (see open_arc_below()); an arc of the cycle with no more
        than least_push() left waits, as what is left is the rounding of
        the push. A search of a level that is not infinity leaves out the
        flows that round a push of `level`: an arc or a mirror of the
        cycle with no more than `level` left waits too, as a cycle
        through one of those flows would only close it. And the push may
        have opened the way of a cycle through them, which no search of
        a lower level finds: through a mirror that had no more left than
        the rounding of one of those flows, and now has more (see
        has_flow_that_rounds()), which waits then for the search of what
        it has left; or through an arc whose flow the push took among
        those flows. `raised` keeps the level of a search that leaves no
        such cycle out: the most that such a mirror has left, or more
        than the rounding of such a flow.

        The cycle is refused, and no flow moves, if its costs with
        margin, added up in twice the precision, are not below zero (see
        cost_with_margin()): the sums of Bellman-Ford found it by their
        own rounding, beside the costs of the path that led to it, far
        larger than its own, or with a sum that near zero. Its arc with
        the least left is closed then, and waits as one that a cycle
        closes, so that the search goes on without the cycle: it found
        it again, and other negative cycles were left.

        @param[in] rnet The residual network.
        @param[in] path A cycle of open arcs of `rnet`, each with its
                        cost with margin.
        @param[in] level The level of the search that found the cycle;
                         infinity, if it leaves no flow out.
        @param[in,out] raised The level of a search for the cycles that
                              the pushes of the search of `level` opened
                              the way of, through the flows that it
                              leaves out: that of this push, if it is
                              more.
        @return What it did with the cycle.
        @throw domain_error As cancel_cycle(), which pushes the slack.
    */
    template <class Res_Net>
    Cycle_Fate cancel_or_close(Res_Net & rnet, const Path<Res_Net> & path,
                               const typename Res_Net::Flow_Type & level, typename Res_Net::Flow_Type & raised)
    {
      using F = typename Res_Net::Flow_Type;
      F slack{0}, largest{0};
      typename Res_Net::Arc *tightest = nullptr;  // the first arc with the slack left
      Wide_Sum<F> cost;
      path.for_each_arc([&slack, &tightest, &largest, &cost](typename Res_Net::Arc *a)
                          {
                            if (const F room = net_detail::residual_room(a); tightest == nullptr or room < slack)
                              {
                                slack = room;
                                tightest = a;
                              }
                            largest = std::max(largest, flow_beside(a));
                            cost = cost + a->margin_cost;
                          });
      if (not (cost < Wide_Sum<F>()))
        {
          if (tightest != nullptr)
            tightest->closed = tightest->waits = true;
          return Cycle_Fate::Refused;
        }

      const F least = least_push(largest);
      const bool pushed = slack > least;
      if (pushed)
        cancel_cycle(rnet, path);
      const F dust = pushed and std::isfinite(level) ? level : F{0};  // what the flows left out round
      path.for_each_arc([&rnet, &level, &raised, slack, least, pushed, dust](typename Res_Net::Arc *a)
                          {
                            a->waits = a->waits or net_detail::residual_room(a) <= std::max(least, dust);
                            open_arc_below(a, level);
                            if (not pushed)
                              return;

                            // What the mirror had before the push is
                            // taken a rounding below: the sum rounded it.
                            // One with no bound had none before either
                            auto mirror = a->img;
                            const F left = net_detail::residual_room(mirror);
                            const F before = std::isfinite(left) ? left - slack - least_push(left) : left;
                            const bool way = left > level and has_flow_that_rounds(rnet, std::max(level, before), left);
                            mirror->waits = way or left <= dust;
                            open_arc_below(mirror, level);
                            if (way)
                              raised = std::max(raised, left);
                            if (const F rounding = least_push(flow_beside(a)); rounding >= level)
                              raised = std::max(raised, rounding + least_push(rounding));
                          });
      return pushed ? Cycle_Fate::Cancelled : Cycle_Fate::Closed;
    }
  } // namespace netcost_detail


  /** Transfer flow values from residual network back to original.

      Updates the original network's flow values based on the residual
      network's flow values after cycle canceling.

      @tparam Net Original network type.
      @param[in] arcs Mapping from original arcs to residual arcs.
      @ingroup Networks
  */
  template <class Net>
  void residual_to_net(const DynMapTree<void *, void *> & arcs)
  {
    using Rnet = Residual_Net<typename Net::Flow_Type>;
    arcs.for_each([](std::pair<void *, void *> p)
                    {
                      auto net_arc = static_cast<typename Net::Arc *>(p.first);
                      auto res_arc = static_cast<typename Rnet::Arc *>(p.second);
                      net_arc->flow = res_arc->flow;
                    });
  }


  /** Compute maximum flow at minimum cost using cycle canceling.

      This algorithm first computes a maximum flow using a max-flow algorithm
      (Ford-Fulkerson by default), then iteratively finds and cancels negative
      cost cycles in the residual network using the Bellman-Ford algorithm
      until no more negative cycles exist.

      The algorithm guarantees that the final flow is:
      1. A maximum flow (same value as produced by the max-flow algorithm)
      2. Has minimum total cost among all maximum flows

      The costs may be negative: the cheapest maximum flow saturates the
      cycles of negative cost, also those apart from the source.

      While it works, the function uses the cookies of the network: the
      maximum flow algorithm, as it needs, and those of the nodes map each
      one to its image in the residual network. On exit, by return or by
      exception, each node and each arc has the cookie that it had on
      entry.

      With a floating flow, each comparison is by the numbers that it
      compares, and not within a tolerance of the largest cost or
      capacity of the network: an arc of a far larger magnitude, as a
      penalty cost of 1e13 or a capacity of 1e13 beside arcs of tenths,
      does not hide the negative cycles of the other arcs. The costs add
      up in twice the precision of their type, and a cycle is negative if
      its costs add up below -4 epsilons of the sum of their absolute
      values, the margin of the rounding of its own costs (see
      netcost_detail::cost_with_margin()): a cycle whose costs add up to
      zero but for their rounding, as 0.1 + 0.2 - 0.3, or as an arc with
      a partial flow and its residual, is not taken for negative. A
      negative cycle is cancelled if its slack is more than 4 epsilons of
      the largest flow of its arcs; a smaller one is a residue of
      rounding, and the arcs that have it left are closed until another
      cycle gives them more (see netcost_detail::cancel_or_close()). When
      no cycle is left, the arcs that a cycle of larger flows closed are
      tried again, from the one with the most left, among the arcs whose
      flows do not round what it has left (see
      netcost_detail::open_below()); and if a cycle that is cancelled
      then opens the way of one through the flows that its search leaves
      out, the search goes back up to them (see
      netcost_detail::cancel_or_close()).

      @note The limits of a floating flow. A cycle that lowers the cost
      by no more than 4 epsilons of the absolute costs of its own arcs is
      not cancelled: one that lowers it by 0.05 through two arcs of cost
      1e14, for which 4 epsilons are some 0.18. A cost below 1e-292 in
      absolute value counts there as that number: a cycle of such costs
      is cancelled only if it lowers the cost by more than 9e-308 for
      each of its arcs. The sums of the searches are in twice the
      precision of the costs, and a negative cycle is beyond them, and
      may go unseen, if it lowers the cost by less than 4 epsilons
      squared, some 2e-31, of the costs that add up along the path that
      leads the search to it, for each of its arcs: a cycle of costs
      around 1 after arcs whose costs add up to 1e17. A cycle that a
      search gives by the rounding of those sums alone is not cancelled,
      and its arc with the least left is left out of that search, with
      the other cycles through it. No cycle that is not negative is
      cancelled. A flow of a far larger magnitude through an arc rounds
      the small flows that share its path, as a floating number does. An
      integer flow compares exactly.

      @tparam Net Network type (must be Net_Cost_Graph or compatible).
      @tparam Max_Flow_Algo Maximum flow algorithm template (default: Ford_Fulkerson_Maximum_Flow).

      @param[in,out] net The network to compute max-flow min-cost on.
                         Flow values are modified in place.
      @param[in] it_factor Initial iteration factor for Bellman-Ford's
                           early cycle detection (default: 0.4).
      @param[in] step Step increment for iteration threshold (default: 10).

      @return Tuple containing:
              - Number of negative cycles cancelled
              - Final iteration factor used

      @throw bad_alloc If there is not enough memory.
      @throw overflow_error With a long long flow, if the cost of an arc is
             LLONG_MIN, whose opposite, the cost of its residual arc, does
             not fit: before anything changes. With an integer flow of
             fewer bits, the sums of costs are in long long, and a cost of
             INT_MIN does not overflow them; with a long long flow, they
             are long long, and the costs along a path must add up within
             it, or Bellman_Ford throws overflow_error. Also if
             Max_Flow_Algo is a preflow algorithm, as
             HLPP_Maximum_Flow, and the value of the maximum flow does not
             fit in an integer type of flow: then the network keeps a
             maximum flow, whose cost was not reduced.
      @throw domain_error If network is not single source and single sink,
             if the maximum flow is infinite, as through a path from the
             source to the sink of arcs of infinite capacity, which has no
             cost to minimize, or if the program is unbounded: a cycle of
             negative cost through arcs without capacity. The network keeps
             then the maximum flow.

      @par Complexity
      O(V * E^2 * C * U) where V is vertices, E is edges, C is max cost,
      and U is max capacity. In practice, often much faster due to early
      cycle detection. The cycles are cancelled as the search finds them,
      and their number grows with the largest flow over the least
      capacity: in a network whose capacities are of magnitudes far
      apart, with a flow of any type, they may be more than a machine
      cancels. For such a network, prefer Network_Simplex or
      successive_shortest_paths().

      @par Example
      @code
      Net_Cost_Graph<> net;
      // ... build network with costs ...
      auto [cycles, factor] = max_flow_min_cost_by_cycle_canceling(net);
      double total_cost = net.flow_cost();
      @endcode

      @see Max_Flow_Min_Cost_By_Cycle_Canceling
      @ingroup Networks
  */
  template <FlowNetwork Net,
            template <class> class Max_Flow_Algo = Ford_Fulkerson_Maximum_Flow>
  std::tuple<size_t, double>
  max_flow_min_cost_by_cycle_canceling(Net & net,
                                       double it_factor = 0.4,
                                       size_t step = 10)
  {
    // The nodes and the arcs get back the cookies that they have, when the
    // function exits: the maximum flow may use them, and those of the nodes
    // map each one to its image in the residual network
    Cookie_Saver<Net> saved_cookies(net);

    // The sums of costs are in Cost_Sum, long long for an integer flow of
    // fewer bits; in a long long, the opposite of the least cost, that of
    // its residual arc, has no value: refused before anything changes.
    // The arcs are read with Arc_Iterator, as FlowNetwork asks, and not
    // with all_arcs(), which a network of the user may define otherwise
    using Ftype = typename Net::Flow_Type;
    if constexpr (std::is_integral_v<Ftype> and std::is_signed_v<Ftype>
                  and std::is_same_v<netcost_detail::Cost_Sum<Ftype>, Ftype>)
      for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        ah_overflow_error_if(it.get_curr_ne()->cost == std::numeric_limits<Ftype>::lowest())
          << "max_flow_min_cost_by_cycle_canceling(): the opposite of the least cost does not fit in its type";

    Max_Flow_Algo<Net>()(net); // First compute maximum flow
    net_detail::refuse_infinite_maximum_flow(net, "max_flow_min_cost_by_cycle_canceling()");

    using Rnet = Residual_Net<Ftype>;
    constexpr bool floating = std::is_floating_point_v<Ftype>;
    using Cost = std::conditional_t<floating, netcost_detail::Margin_Cost<Rnet>, netcost_detail::Residual_Cost<Rnet>>;
    using Filt = std::conditional_t<floating, netcost_detail::Open_Filt<Rnet>, Res_Filt<Rnet>>;
    using BF = Bellman_Ford<Rnet, Cost, Arc_Iterator, Out_Iterator, Filt>;

    // Build residual network
    Rnet rnet;
    DynMapTree<void *, void *> arcs_map;
    typename Rnet::Node *source = build_residual_net(net, rnet, arcs_map);

    // With a floating flow, the sums of Bellman-Ford take the cost with
    // margin of each arc, computed once
    if constexpr (floating)
      for (typename Rnet::Arc_Iterator it(rnet); it.has_curr(); it.next_ne())
        Cost::prepare(it.get_curr());

    // Cancel a cycle and count it; with a floating flow, it may instead
    // close arcs of the cycle, which is then left out of the next
    // search. `level` is that of the search, and `raised` that of a
    // search for the cycles that its pushes opened the way of, through
    // the flows that it leaves out
    size_t count = 0;
    [[maybe_unused]] Ftype level{0}, raised{0};
    auto cancel = [&](const Path<Rnet> & cycle)
      {
        auto fate = netcost_detail::Cycle_Fate::Cancelled;
        if constexpr (floating)
          fate = netcost_detail::cancel_or_close(rnet, cycle, level, raised);
        else
          cancel_cycle(rnet, cycle);
        if (fate == netcost_detail::Cycle_Fate::Cancelled)
          ++count;
      };

    // Find and cancel negative cycles until no search gives one: from
    // the source first, if asked, which updates the iteration factor by
    // when it found the cycle, and then from every node
    auto search = [&](const bool from_source)
      {
        while (true)
          {
            if (from_source)
              {
                auto [cycle, iterations] =
                    BF(rnet).search_negative_cycle(source, it_factor, step);
                if (not cycle.is_empty())
                  {
                    cancel(cycle);
                    it_factor = static_cast<double>(iterations) / net.vsize();
                    continue;
                  }
              }

            auto [global_cycle, global_iter] =
                BF(rnet).search_negative_cycle(it_factor, step);
            if (global_cycle.is_empty())
              break;
            cancel(global_cycle);
          }
      };

    // With a floating flow, the search is by levels. A cycle whose slack
    // is rounding beside its largest flow closes the arcs that have that
    // slack left, and one of them may be the way of a cycle of smaller
    // flows, which could take it: a unit beside a flow of 2^50, and
    // beside one of 2. So, while a search leaves arcs closed that way,
    // another one runs for the one with the most left, among the arcs
    // whose flows do not round it, which is less each time. Its cycles
    // pass through the arcs that it opens, wherever they are: the
    // search from every node is enough. A cycle that it cancels may
    // open the way of one through the larger flows that it leaves out,
    // which no search below finds: `raised` is then the level of a
    // search that does, and when no arc waits below, the levels go down
    // again from it
    if constexpr (floating)
      {
        bool first = true;  // the first search alone is from the source too
        for (level = std::numeric_limits<Ftype>::infinity(); level > 0;)
          {
            netcost_detail::open_below(rnet, level);
            search(first);
            first = false;
            level = netcost_detail::largest_waiting_room(rnet, level);
            if (not (level > 0))
              level = std::exchange(raised, Ftype{0});
          }
      }
    else
      search(true);

    // Transfer results back to original network
    residual_to_net<Net>(arcs_map);

    // The residues of rounding that the cycles leave go back, as those of
    // the maximum flows: a slack of the arcs of larger flows left them on
    // arcs of smaller ones, and a node of such residues lost its balance
    net_detail::return_dust(net, net.get_source(), net.get_sink());

    return std::make_tuple(count, it_factor);
  }


  /** Functor wrapper for maximum flow minimum cost algorithm.

      Provides a callable object interface to the cycle-canceling algorithm.

      @tparam Net Network type.
      @tparam Max_Flow_Algo Maximum flow algorithm template.

      @see max_flow_min_cost_by_cycle_canceling
      @ingroup Networks
  */
  template <FlowNetwork Net,
            template <class> class Max_Flow_Algo = Ford_Fulkerson_Maximum_Flow>
  struct Max_Flow_Min_Cost_By_Cycle_Canceling
  {
    /** Execute the algorithm.

        @param[in,out] net Network to process.
        @param[in] it_factor Initial iteration factor (default: 0.4).
        @param[in] step Step increment (default: 10).
        @return Tuple of (cycles cancelled, final iteration factor).
        @throw overflow_error As max_flow_min_cost_by_cycle_canceling().
    */
    std::tuple<size_t, double> operator ()(Net & net,
                                           const double it_factor = 0.4,
                                           const size_t step = 10)
    {
      return max_flow_min_cost_by_cycle_canceling<Net, Max_Flow_Algo>
          (net, it_factor, step);
    }
  };


  /** Output a flow network to Graphviz format.

      Generates a DOT format representation of the network showing
      flow/capacity/cost labels on arcs.

      @tparam Net Network type.
      @param[in] net The network to output.
      @param[out] out Output stream.
      @ingroup Networks
  */
  template <class Net>
  void print_net_cost(const Net & net, std::ostream & out)
  {
    long i = 0;
    net.nodes().for_each([&i](typename Net::Node *p)
                           {
                             NODE_COUNTER(p) = i++;
                           });

    struct Show_Node
    {
      void operator ()(const Net &, typename Net::Node *p, std::ostream & o)
      {
        o << "label = \"(" << p->get_info() << "," << NODE_COUNTER(p) << ")\"";
      }
    };

    struct Show_Arc
    {
      void operator ()(const Net &, typename Net::Arc *a, std::ostream & o)
      {
        o << "label = \"" << net_detail::shown(a->flow) << "/" << net_detail::shown(a->cap)
          << "/" << net_detail::shown(a->cost) << "\"";
      }
    };

    To_Graphviz<Net, Show_Node, Show_Arc>().digraph(net, out);
  }


  /** Output a residual network to Graphviz format.

      Generates a DOT format representation showing residual arcs in red.

      @tparam Net Original network type (used for Flow_Type).
      @param[in] net The residual network to output.
      @param[out] out Output stream.
      @ingroup Networks
  */
  template <class Net>
  void print_residual_net(const Residual_Net<typename Net::Flow_Type> & net,
                          std::ostream & out)
  {
    using Rnet = Residual_Net<typename Net::Flow_Type>;

    long i = 0;
    net.nodes().for_each([&i](typename Rnet::Node *p)
                           {
                             NODE_COUNTER(p) = i++;
                           });

    struct Show_Node
    {
      void operator ()(const Rnet &, typename Rnet::Node *p, std::ostream & o)
      {
        o << "label = \"" << NODE_COUNTER(p) << "\"";
      }
    };

    struct Show_Arc
    {
      void operator ()(const Rnet &, typename Rnet::Arc *a, std::ostream & o)
      {
        o << "label = \"" << net_detail::shown(a->flow) << "/" << net_detail::shown(a->cap)
          << "/" << net_detail::shown(a->cost) << "\"";
        if (a->is_residual)
          o << " color = red";
      }
    };

    To_Graphviz<Rnet, Show_Node, Show_Arc, Dft_Show_Node<Rnet>,
                Res_Filt<Rnet>>().digraph(net, out);
  }


  // =========================================================================
  // Network Simplex Algorithm Implementation
  // =========================================================================

  /** Feasible spanning tree classification.

      Tuple of (empty arcs, full arcs, partial arcs) where:
      - Empty: flow = 0
      - Full: flow = capacity
      - Partial: 0 < flow < capacity

      @tparam Net Network type.
      @ingroup Networks
  */
  template <class Net>
  using Feasible_Tree = std::tuple<DynList<typename Net::Arc *>,
                                   DynList<typename Net::Arc *>,
                                   DynList<typename Net::Arc *>>;


  /** Build feasible spanning tree classification.

      Classifies all arcs into empty (flow=0), full (flow=cap), and partial.

      @tparam Net Network type.
      @param[in] net Network to classify.
      @return Tuple of (empty, full, partial) arc lists.
      @ingroup Networks
  */
  template <class Net>
  inline Feasible_Tree<Net> build_feasible_spanning_tree(const Net & net)
  {
    using Arc = typename Net::Arc;
    DynList<Arc *> empty, full, partial;

    for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
      {
        if (auto a = it.get_curr(); a->flow == 0)
          empty.append(a);
        else if (a->flow == a->cap)
          full.append(a);
        else
          partial.append(a);
      }

    return std::make_tuple(std::move(empty), std::move(full), std::move(partial));
  }


  /** Get arcs with partial flow (0 < flow < cap).

      @tparam Net Network type.
      @param[in] net Network to scan.
      @return List of arcs with partial flow.
      @ingroup Networks
  */
  template <class Net>
  inline DynList<typename Net::Arc *> get_partial_arcs(const Net & net)
  {
    DynList<typename Net::Arc *> ret;
    for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
      if (auto a = it.get_curr(); a->flow > 0 and a->flow < a->cap)
        ret.append(a);
    return ret;
  }


  /** Node information for Network Simplex algorithm.

      Stores tree structure and dual variables (potentials) for each node.
      The tree is represented with parent pointers and a mark for
      efficient tree membership testing.

      @tparam Ftype Type of the potential: that of the sums of costs, or
             netcost_detail::Tree_Potential for a floating flow.
      @ingroup Networks
  */
  template <typename Ftype>
  struct Simplex_Node_Info
  {
    /// Node potential (dual variable pi).
    Ftype potential = 0;

    /// Parent node in the spanning tree (nullptr for root).
    void *parent = nullptr;

    /// Arc connecting this node to its parent.
    void *parent_arc = nullptr;

    /// Depth in the spanning tree (root has depth 0).
    long depth = 0;

    /// True if parent_arc is oriented from parent towards this node.
    bool arc_from_parent = true;

    /// Mark used for LCA computation.
    long mark = 0;
  };


  /** Arc state in Network Simplex.

      Indicates whether an arc is in the basis (tree) and its bound state.
      @ingroup Networks
  */
  enum class Simplex_Arc_State : unsigned char
  {
    Lower,  ///< Non-basic arc at lower bound (flow = 0).
    Upper,  ///< Non-basic arc at upper bound (flow = cap).
    Tree    ///< Basic arc (in spanning tree).
  };


  /** Arc information for Network Simplex algorithm.

      @tparam Ftype Flow/cost numeric type.
      @ingroup Networks
  */
  template <typename Ftype>
  struct Simplex_Arc_Info
  {
    /// Arc state (Lower, Upper, or Tree).
    Simplex_Arc_State state = Simplex_Arc_State::Lower;
    /// Skip this arc temporarily (failed pivot, will retry later).
    bool skip = false;
    /// Lower bound on flow: always 0, as Network_Simplex supports no other.
    /// @deprecated It goes in 8.0.0.
    Ftype lower_bound = Ftype{0};
  };


  /** Execution statistics for Network Simplex algorithm.

      Tracks performance metrics and algorithm behavior during solving.
      @ingroup Networks
  */
  struct NetworkSimplexStats
  {
    size_t total_pivots = 0;         ///< Total pivot operations
    size_t phase1_pivots = 0;        ///< Pivots in Phase I (feasibility)
    size_t phase2_pivots = 0;        ///< Pivots in Phase II (optimization)
    size_t degenerate_pivots = 0;    ///< Pivots with zero flow change
    size_t tree_arcs = 0;            ///< Number of arcs in spanning tree
    double phase1_time_ms = 0.0;     ///< Phase I elapsed time in milliseconds
    double phase2_time_ms = 0.0;     ///< Phase II elapsed time in milliseconds
    double total_time_ms = 0.0;      ///< Total elapsed time in milliseconds
    size_t initial_partial_arcs = 0; ///< Arcs with partial flow before Phase I
    size_t forced_into_tree = 0;     ///< Arcs forced into tree in Phase I

    void reset() noexcept
    {
      total_pivots = 0;
      phase1_pivots = 0;
      phase2_pivots = 0;
      degenerate_pivots = 0;
      tree_arcs = 0;
      phase1_time_ms = 0.0;
      phase2_time_ms = 0.0;
      total_time_ms = 0.0;
      initial_partial_arcs = 0;
      forced_into_tree = 0;
    }
  };


  /** Network Simplex algorithm for minimum cost flow.

      This class implements the Network Simplex algorithm, a specialized
      version of the Simplex method for minimum cost network flow problems.
      It maintains a spanning tree of basic arcs and iteratively improves
      the solution through pivoting operations.

      ## Algorithm Overview

      The algorithm uses a two-phase approach:

      ### Phase I: Establish Basic Feasible Solution
      After Ford-Fulkerson, some arcs may have partial flow (0 < flow < cap).
      For a valid basic solution, these arcs MUST be in the spanning tree
      (non-basic arcs must be at their bounds). Phase I forces all partial-flow
      arcs into the tree through pivots.

      ### Phase II: Cost Optimization
      Standard Network Simplex that iteratively:
      1. Finds an entering arc with negative reduced cost
      2. Identifies the cycle created by adding this arc
      3. Determines the leaving arc (blocking arc in the cycle)
      4. Performs the pivot: updates flows and tree structure

      ## Implementation Notes

      This implementation follows the presentation in Sedgewick's "Algorithms"
      with some adaptations for the Aleph-w graph representation and the
      addition of Phase I to handle the basic feasibility requirement.

      The algorithm assumes the network already has a feasible flow (typically
      from a max-flow algorithm like Ford-Fulkerson). It then optimizes the
      cost while maintaining the same flow value. The lower bound of every
      arc is 0: it supports no other.

      The potentials of the nodes, sums of costs along the tree, and the
      reduced costs are in long long for an integer flow of fewer bits:
      in an int they overflowed along a tree of arcs of cost 1e9, and the
      simplex took the expensive arcs, or threw.
      With a long long flow they are long long, and the costs along a path
      of the tree must add up within it.

      With a floating flow, each comparison is by the numbers that it
      compares, and not within a tolerance of the largest cost or
      capacity of the network: an arc of a far larger magnitude, as a
      penalty cost of 1e13 or a capacity of 1e13 beside arcs of tenths,
      does not hide the improvements of the other arcs. The potentials
      are sums in twice the precision of the costs (see
      netcost_detail::Wide_Sum), so that the reduced cost of an arc is
      the sum of the costs of the cycle that it closes with the tree; and
      the arc enters the tree if that sum is of the sign that lowers the
      cost, beyond what the rounding of the sums may be (see
      netcost_detail::sum_noise); where the costs of the tree leave its
      sign in doubt, the costs of the cycle alone are added up. The costs
      are taken as the numbers that
      they are, as those of an integer flow: two penalty arcs of the
      tree, without flow, do not hide an improvement among the nodes that
      they reach. So a cycle whose costs add up to zero in tenths, as
      0.1 + 0.2 - 0.3, may be taken for an improvement, by what the
      rounding of its tenths adds up to: the flow moves to another of the
      same cost in tenths. The flows compare exactly: an arc that leaves
      the tree takes its bound, 0 or its capacity, exactly.

      @note The limits of a floating flow. An improvement is not taken if
      it is within what the rounding of the sums in twice the precision
      may be: 4 squares of an epsilon, 2e-31 for a double, of each sum of
      the costs of the cycle that its arc closes with the tree, whatever
      the other costs of the tree are. In a cycle with a cost of 1e16,
      each arc adds some 2e-15 to what an improvement must be
      beyond. A flow of a far larger magnitude through an arc rounds the
      small flows that share its cycle, as a floating number does. An
      integer flow compares exactly.

      @tparam Net Network type (must be Net_Cost_Graph or compatible).

      @see max_flow_min_cost_by_network_simplex
      @see max_flow_min_cost_by_cycle_canceling
      @ingroup Networks
  */
  template <FlowNetwork Net>
  class Network_Simplex
  {
  public:
    using Node = typename Net::Node;
    using Arc = typename Net::Arc;
    using Flow_Type = typename Net::Flow_Type;
    using Node_Info = Simplex_Node_Info<Flow_Type>;
    using Arc_Info = Simplex_Arc_Info<Flow_Type>;

  private:
    Net &net;
    // The potentials, in the type of the sums of costs: in an int they
    // overflowed along a tree of arcs of cost 1e9, and an arc of cost
    // INT_MIN overflowed the first one
    using Sum = netcost_detail::Cost_Sum<Flow_Type>;
    static constexpr bool floating = std::is_floating_point_v<Flow_Type>;
    // Those of a floating flow, in twice the precision, with the absolute
    // costs that they add up
    using Potential = std::conditional_t<floating, netcost_detail::Tree_Potential<Flow_Type>, Sum>;
    using Sum_Info = Simplex_Node_Info<Potential>;
    DynArray<Sum_Info> node_info;
    DynArray<Arc_Info> arc_info;
    DynMapTree<Node *, size_t> node_to_idx;
    DynMapTree<Arc *, size_t> arc_to_idx;
    Node *root = nullptr;
    size_t num_pivots = 0;
    long lca_mark = 0;  // Counter for LCA marking
    mutable NetworkSimplexStats stats;

    static constexpr Flow_Type Inf = std::numeric_limits<Flow_Type>::max();

    bool ran = false;  // whether run() made the structures of the arcs
    bool unbounded = false;  // whether the last cycle had no bound

    /// Add d to the flow of a, if up, or take it away. A floating flow
    /// stays within [0, cap]: rounding left it an ulp beyond, and then
    /// every later cycle through the arc had a negative ratio, so that
    /// its pivot failed and run() ended as if it were optimal.
    static void move_flow(Arc *a, const Flow_Type d, const bool up) noexcept
    {
      if (up)
        a->flow += d;
      else
        a->flow -= d;

      if constexpr (std::is_floating_point_v<Flow_Type>)
        {
          if (a->flow > a->cap)
            a->flow = a->cap;
          else if (a->flow < Flow_Type{0})
            a->flow = Flow_Type{0};
        }
    }

    /// Whether an arc has no capacity: its capacity is infinite or max().
    static bool without_capacity(const Arc *a) noexcept
    {
      return net_detail::without_capacity(a->cap);
    }

    /// Throw domain_error, naming member, if run() has not made the
    /// structures of the arcs that it reads.
    void ensure_ran(const char *member) const
    {
      ah_domain_error_if(not ran)
        << "Network_Simplex::" << member << "(): run() has not been called";
    }

    /// Whether the flow of the network is feasible: finite and within the
    /// bounds of each arc, and kept by each node but the source and the
    /// sink, within the tolerance of check_node(). check_network() also
    /// asks that each node be connected, as the source of a network whose
    /// source is its sink, isolated, is not.
    bool feasible_flow() const
    {
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr();
          if (not a->check_arc())
            return false;
          if constexpr (std::is_floating_point_v<Flow_Type>)
            if (not std::isfinite(a->flow))
              return false;
        }

      const auto source = net.get_source(), sink = net.get_sink();
      for (typename Net::Node_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto p = it.get_curr();
          if (p == source or p == sink)
            continue;
          if constexpr (net_detail::exact_excess<Flow_Type>)
            { // the sums of an integer flow may not fit in its type
              if (not (net_detail::node_excess(net, p) == net_detail::Excess<Flow_Type>{}))
                return false;
            }
          else
            {
              const auto in = net.get_in_flow(p), out = net.get_out_flow(p);
              if (not (std::abs(in - out) <= Net::node_tolerance(in, out)))
                return false;
            }
        }
      return true;
    }

    /// The arcs of the trees of a basic solution, one by node but the root
    /// of the tree of each component of the network; zero before run().
    /// vsize() - 1 counted those of a single tree.
    size_t expected_tree_arcs() const
    {
      if (not ran)
        return 0;

      size_t roots = 0;
      for (typename Net::Node_Iterator it(net); it.has_curr(); it.next_ne())
        if (ninfo(it.get_curr()).depth == 0)
          ++roots;
      return net.vsize() - roots;
    }

    /// Get node info reference.
    Sum_Info &ninfo(Node *p) { return node_info(node_to_idx.find(p)); }

    /// Get node info const reference.
    const Sum_Info &ninfo(Node *p) const { return node_info(node_to_idx.find(p)); }

    /// Get arc info reference.
    Arc_Info &ainfo(Arc *a) { return arc_info(arc_to_idx.find(a)); }

    /// Get arc info const reference.
    const Arc_Info &ainfo(Arc *a) const { return arc_info(arc_to_idx.find(a)); }

    /// Get parent node.
    Node *parent(Node *p) const { return static_cast<Node *>(ninfo(p).parent); }

    /// Get parent arc.
    Arc *parent_arc(Node *p) const { return static_cast<Arc *>(ninfo(p).parent_arc); }

    /// Get depth.
    long depth(Node *p) const { return ninfo(p).depth; }

    /// Get potential; that of a floating flow, rounded.
    Sum potential(Node *p) const
    {
      if constexpr (floating)
        return ninfo(p).potential.sum.hi;
      else
        return ninfo(p).potential;
    }

    /// Give a node of the tree, of info `child`, its potential: that of
    /// its parent, less the cost of the arc `a` that joins them if it goes
    /// from the parent, or plus it.
    static void set_potential(Sum_Info & child, const Sum_Info & parent, const Arc *a) noexcept
    {
      child.potential = child.arc_from_parent ? parent.potential - a->cost : parent.potential + a->cost;
    }

    /// Compute reduced cost of an arc.
    /// Reduced cost = c_ij - pi_i + pi_j
    /// For optimality: reduced cost >= 0 for arcs at lower bound (flow = 0)
    ///                 reduced cost <= 0 for arcs at upper bound (flow = cap)
    /// That of a floating flow is the sum in twice the precision, rounded.
    Sum reduced_cost(Arc *a) const
    {
      const auto & from = ninfo(static_cast<Node *>(a->src_node)).potential;
      const auto & to = ninfo(static_cast<Node *>(a->tgt_node)).potential;
      if constexpr (floating)
        return (netcost_detail::Wide_Sum<Flow_Type>(a->cost) - from.sum + to.sum).hi;
      else
        return Sum(a->cost) - from + to;
    }

    /// How far the reduced cost of `a` may be from the sum of the costs
    /// of the cycle that `a` closes with the tree: what the potentials of
    /// its ends may be off, and the two additions of reduced_cost() (see
    /// netcost_detail::noise_of_sum()); 0 for an integer flow.
    Sum rounding_of(Arc *a) const
    {
      if constexpr (floating)
        {
          const auto & from = ninfo(static_cast<Node *>(a->src_node)).potential;
          const auto & to = ninfo(static_cast<Node *>(a->tgt_node)).potential;
          return from.noise + to.noise
            + 2 * (netcost_detail::noise_of_sum(a->cost, from.sum.hi) + netcost_detail::noise_of_sum(to.sum.hi, Sum{0}));
        }
      return Sum{0};
    }

    /// The costs of the cycle that `a`, an arc out of the tree of a
    /// floating flow, closes with it, up through `a`, and how far their
    /// sum may be from them. They are added up in twice the precision,
    /// from the ends of `a` up to where they meet: so the sum is that of
    /// the cycle alone, right beside a far cost elsewhere in the tree.
    auto cycle_cost(Arc *a) const
    {
      // The reduced cost is the cost of a, less what the potential of its
      // source adds up to where the paths meet, plus that of its target
      auto u = static_cast<Node *>(a->src_node);
      auto v = static_cast<Node *>(a->tgt_node);
      netcost_detail::Tree_Potential<Flow_Type> cost(a->cost);
      while (u != v)
        {
          const bool from_source = depth(u) >= depth(v);
          Node *& p = from_source ? u : v;
          const Arc *pa = parent_arc(p);
          assert(pa != nullptr);  // the ends of an arc are in one tree
          cost = ninfo(p).arc_from_parent != from_source ? cost - pa->cost : cost + pa->cost;
          p = parent(p);
        }
      return cost;
    }

    /// Whether the sign of `rc`, the reduced cost of the arc `a`, out of
    /// the tree, is for sure that of the costs of the cycle that `a`
    /// closes with the tree, taken as the numbers that they are: with a
    /// floating flow, if `rc` is beyond what the rounding of the sums may
    /// be (see rounding_of()); with an integer one, always. It stays out
    /// of line: find_entering_arc() asks it a few times a round, and with
    /// it there GCC left out of line the searches of the info of each
    /// arc, which is 3 % more instructions.
    [[gnu::noinline]] bool is_sure(Arc *a, const Sum & rc) const
    {
      if constexpr (floating)
        return std::abs(rc) > rounding_of(a);
      return true;
    }

    /// The cost of moving flow up through the arc `a`, out of the tree:
    /// its reduced cost, if its sign is sure (see is_sure()). It may have
    /// gone to zero, or to the other sign, by the rounding of the sums of
    /// a far cost of the tree, or be a NaN, if they go beyond the type:
    /// then it is the sum of the costs of the cycle alone, or 0 if the
    /// rounding of that sum leaves its sign in doubt too.
    Sum sure_cost(Arc *a) const
    {
      const auto rc = reduced_cost(a);
      if constexpr (floating)
        if (not is_sure(a, rc))
          {
            using Wide = netcost_detail::Wide_Sum<Flow_Type>;
            const auto cost = cycle_cost(a);
            return cost.sum < Wide(-cost.noise) or cost.sum > Wide(cost.noise) ? cost.sum.hi : Sum{0};
          }
      return rc;
    }

    /// Initialize data structures.
    void init_structures()
    {
      node_info.cut(0);
      arc_info.cut(0);
      node_to_idx.empty();
      arc_to_idx.empty();

      // Map nodes to indices
      size_t idx = 0;
      for (typename Net::Node_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto p = it.get_curr();
          node_to_idx.insert(p, idx);
          node_info.touch(idx) = Sum_Info{};
          ++idx;
        }

      // Map arcs to indices - DO NOT classify yet, let build_spanning_tree handle it
      idx = 0;
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr();
          arc_to_idx.insert(a, idx);
          arc_info.touch(idx) = Arc_Info{};
          // Initially mark all arcs as Lower; build_spanning_tree will fix this
          arc_info(idx).state = Simplex_Arc_State::Lower;
          ++idx;
        }
    }

    /// Check if arc has partial flow (strictly between bounds).
    bool is_partial_flow(Arc *a) const
    {
      return a->flow > Flow_Type{0} and a->flow < a->cap;
    }

    /** Build initial spanning tree from source.

        Creates a spanning tree rooted at the source node and computes
        initial potentials. Prioritizes arcs with partial flow. The nodes
        that it does not reach, as those of a flow apart from the source,
        get trees of their own, with the potentials of each from 0.

        Non-tree arcs are classified as Lower or Upper based on their
        current flow relative to capacity.
    */
    void build_spanning_tree()
    {
      root = net.get_source();

      // Reset all nodes
      for (typename Net::Node_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto p = it.get_curr();
          auto &ni = ninfo(p);
          ni.parent = nullptr;
          ni.parent_arc = nullptr;
          ni.depth = -1;
          ni.potential = 0;
          ni.mark = 0;
        }

      // Reset all arcs to Lower
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        ainfo(it.get_curr()).state = Simplex_Arc_State::Lower;

      const size_t total_nodes = net.vsize();
      DynListQueue<Node *> queue;
      queue.put(root);
      ninfo(root).depth = 0;
      ninfo(root).potential = 0;

      size_t nodes_in_tree = 1;

      // Helper to add a node to tree via an arc
      auto add_to_tree = [&](Node *p, Arc *a, Node *other) -> bool {
        if (ninfo(other).depth >= 0)
          return false;  // Already in tree

        const auto &pi = ninfo(p);
        auto &oi = ninfo(other);
        oi.parent = p;
        oi.parent_arc = a;
        oi.depth = pi.depth + 1;

        oi.arc_from_parent = static_cast<Node *>(a->src_node) == p;
        set_potential(oi, pi, a);

        ainfo(a).state = Simplex_Arc_State::Tree;
        ++nodes_in_tree;
        queue.put(other);
        return true;
      };

      // Build tree with multiple priority passes, from the nodes in queue
      auto grow = [&]
        {
          while (not queue.is_empty() and nodes_in_tree < total_nodes)
            {
              auto p = queue.get();

              // Collect all candidate arcs with priorities
              struct ArcPriority {
                Arc* arc;
                Node* other;
                int priority;  // 0 = partial flow, 1 = with flow, 2 = no flow
              };
              DynList<ArcPriority> candidates;

              for (Node_Arc_Iterator<Net> it(p); it.has_curr(); it.next_ne())
                {
                  auto a = it.get_curr();
                  auto other = net.get_connected_node(a, p);
                  if (ninfo(other).depth >= 0)
                    continue;  // Already in tree

                  int prio;
                  if (is_partial_flow(a))
                    prio = 0;  // Highest priority
                  else if (a->flow > Flow_Type{0})
                    prio = 1;  // Medium priority
                  else
                    prio = 2;  // Lowest priority

                  candidates.append(ArcPriority{a, other, prio});
                }

              // Sort by priority (partial flow first)
              // Since DynList doesn't have sort, process in order
              for (int target_prio = 0; target_prio <= 2; ++target_prio)
                {
                  for (auto& ap : candidates)
                    {
                      if (ap.priority == target_prio)
                        add_to_tree(p, ap.arc, ap.other);
                    }
                }
            }

        };
      grow();

      // The nodes that the tree from the source does not reach, as those
      // of a flow apart from it, get trees of their own: else a cycle
      // through them would have no common ancestor
      for (typename Net::Node_Iterator it(net);
           it.has_curr() and nodes_in_tree < total_nodes; it.next_ne())
        if (auto r = it.get_curr(); ninfo(r).depth < 0)
          {
            ninfo(r).depth = 0;
            ninfo(r).potential = 0;
            ++nodes_in_tree;
            queue.put(r);
            grow();
          }

      // Classify remaining non-tree arcs
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr();
          if (ainfo(a).state == Simplex_Arc_State::Tree)
            continue;

          if (a->flow <= Flow_Type{0})
            ainfo(a).state = Simplex_Arc_State::Lower;
          else if (a->flow >= a->cap)
            ainfo(a).state = Simplex_Arc_State::Upper;
          else
            {
              // Partial flow arc NOT in tree - classify based on reduced cost
              auto rc = reduced_cost(a);
              ainfo(a).state = (rc < Sum{0}) ?
                  Simplex_Arc_State::Upper : Simplex_Arc_State::Lower;
            }
        }
    }

    /** Find entering arc using most negative reduced cost.

        Scans all non-tree arcs and selects the one with the largest
        violation of the optimality conditions:
        - Arc at Lower bound (flow=0): should have reduced_cost >= 0
        - Arc at Upper bound (flow=cap): should have reduced_cost <= 0

        This implementation checks BOTH directions for each arc:
        - Forward direction: increase flow (requires flow < cap, benefits if rc < 0)
        - Backward direction: decrease flow (requires flow > 0, benefits if rc > 0)

        This is essential for finding all negative cycles, including those
        that require reversing flow through arcs with flow > 0.

        With a floating flow, a violation counts if the sign of its
        reduced cost is sure (see is_sure()): find_hidden_arc() tells the
        others.

        @return Entering arc, or nullptr if no reduced cost shows one.
    */
    Arc *find_entering_arc()
    {
      Arc *best = nullptr;
      Sum best_violation{0};
      bool best_is_increase = true;

      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr();
          auto &ai = ainfo(a);

          if (ai.state == Simplex_Arc_State::Tree)
            continue;

          if (ai.skip)  // Skip arcs that failed in this round
            continue;

          const auto rc = reduced_cost(a);
          const bool can_increase = (a->flow < a->cap);
          const bool can_decrease = (a->flow > Flow_Type{0});

          // Check FORWARD direction: increase flow (rc < 0 is good)
          if (can_increase and rc < -best_violation and is_sure(a, rc))
            {
              best_violation = -rc;
              best = a;
              best_is_increase = true;
            }

          // Check BACKWARD direction: decrease flow (rc > 0 is good)
          // This is equivalent to using the "reverse arc" in residual network
          if (can_decrease and rc > best_violation and is_sure(a, rc))
            {
              best_violation = rc;
              best = a;
              best_is_increase = false;
            }
        }

      // Update state based on direction
      if (best != nullptr)
        {
          ainfo(best).state = best_is_increase ?
              Simplex_Arc_State::Lower : Simplex_Arc_State::Upper;
        }

      return best;
    }

    /// Find an entering arc that its reduced cost does not show, in a
    /// floating flow: the first one whose sure_cost() tells an
    /// improvement. It sets the state of the arc by its direction. run()
    /// calls it only when find_entering_arc() gives none: an optimal tree
    /// goes through it once, and the other pivots do not pay for it.
    /// @return The arc, or nullptr if the flow is optimal.
    [[gnu::noinline, gnu::cold]] Arc *find_hidden_arc()
    {
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr_ne();
          auto & ai = ainfo(a);
          if (ai.state == Simplex_Arc_State::Tree or ai.skip)
            continue;

          const auto cost = sure_cost(a);
          const bool up = cost < 0 and a->flow < a->cap;
          if (not up and not (cost > 0 and a->flow > 0))
            continue;
          ai.state = up ? Simplex_Arc_State::Lower : Simplex_Arc_State::Upper;
          return a;
        }
      return nullptr;
    }

    /** Find the lowest common ancestor of two nodes.

        Uses marking to efficiently find the LCA in O(d) where d is depth.

        @param[in] u First node.
        @param[in] v Second node.
        @return LCA of u and v.
    */
    Node *find_lca(Node *u, Node *v)
    {
      ++lca_mark;  // Use new mark

      // Mark path from u to root
      Node *p = u;
      while (p != nullptr)
        {
          ninfo(p).mark = lca_mark;
          p = parent(p);
        }

      // Walk from v towards root until we hit a marked node
      p = v;
      while (p != nullptr and ninfo(p).mark != lca_mark)
        p = parent(p);

      return p;
    }

    /** Augment flow around the cycle and find leaving arc.

        When entering arc is added, it creates a cycle. This function:
        1. Finds the bottleneck (minimum slack) in the cycle
        2. Updates flows around the cycle
        3. Identifies the leaving arc

        Flow pushed around a cycle, directed or not, or around a loop,
        keeps the value of the flow, and the entering arc makes the cost
        lower.

        @param[in] entering The entering arc.
        @param[out] delta Flow change amount.
        @param[out] leaving The leaving arc (becomes non-basic).
        @param[out] leaving_goes_lower True if leaving arc goes to lower bound.
        @return true if a valid augmentation was performed.
    */
    bool augment_and_find_leaving(Arc *entering, Flow_Type &delta,
                                  Arc *&leaving, bool &leaving_goes_lower)
    {
      auto u = static_cast<Node *>(entering->src_node);
      auto v = static_cast<Node *>(entering->tgt_node);
      Node *lca = find_lca(u, v);

      assert(lca != nullptr);

      // Determine if we're increasing or decreasing flow on entering arc
      const bool increase_on_entering = (ainfo(entering).state == Simplex_Arc_State::Lower);

      // Initialize with entering arc's slack
      if (increase_on_entering)
        delta = entering->cap - entering->flow;
      else
        delta = entering->flow;

      leaving = entering;
      leaving_goes_lower = increase_on_entering;

      // Walk from u to lca
      // Direction: lca → ... → u (following tree direction)
      // If increase_on_entering, flow increases in arcs pointing towards u
      Node *p = u;
      while (p != lca)
        {
          Arc *pa = parent_arc(p);
          bool from_parent = ninfo(p).arc_from_parent;
          // from_parent=true means arc goes parent→child (towards u)
          // So flow increases when both are true or both are false
          bool flow_increases = (increase_on_entering == from_parent);

          Flow_Type slack;
          bool goes_lower;

          if (flow_increases)
            {
              slack = pa->cap - pa->flow;
              goes_lower = false;
            }
          else
            {
              slack = pa->flow;
              goes_lower = true;
            }

          // Prefer arc that goes to lower bound in case of tie (Bland's rule variant)
          if (slack < delta or (slack == delta and goes_lower and not leaving_goes_lower))
            {
              delta = slack;
              leaving = pa;
              leaving_goes_lower = goes_lower;
            }

          p = parent(p);
        }

      // Walk from v to lca
      // Direction: v → ... → lca (against tree direction)
      // If increase_on_entering, flow decreases in arcs pointing towards v
      p = v;
      while (p != lca)
        {
          Arc *pa = parent_arc(p);
          bool from_parent = ninfo(p).arc_from_parent;
          // from_parent=true means arc goes parent→child (towards v)
          // Since we go against tree direction, flow decreases when from_parent=true
          bool flow_increases = (increase_on_entering != from_parent);

          Flow_Type slack;
          bool goes_lower;

          if (flow_increases)
            {
              slack = pa->cap - pa->flow;
              goes_lower = false;
            }
          else
            {
              slack = pa->flow;
              goes_lower = true;
            }

          if (slack < delta or (slack == delta and goes_lower and not leaving_goes_lower))
            {
              delta = slack;
              leaving = pa;
              leaving_goes_lower = goes_lower;
            }

          p = parent(p);
        }

      // Whether the leaving arc goes to its capacity: the entering arc
      // that leaves goes to the bound to which it moves; until here,
      // leaving_goes_lower only broke the ties with it
      const bool to_cap = leaving == entering ? increase_on_entering : not leaving_goes_lower;
      leaving_goes_lower = not to_cap;

      // A cycle that no arc bounds, of arcs without capacity, has no
      // pivot; in Phase II, where it lowers the cost, the program is
      // unbounded, and run() throws
      unbounded = to_cap and without_capacity(leaving);
      if (unbounded)
        return false;

      // Allow degenerate pivots (delta=0) if we found a valid leaving arc
      // This restructures the tree without changing flow, potentially enabling
      // future pivots that were previously blocked.
      if (delta >= 0 and leaving != nullptr)
        {
          // Update entering arc
          move_flow(entering, delta, increase_on_entering);

          // Update u-side (same logic as above)
          p = u;
          while (p != lca)
            {
              Arc *pa = parent_arc(p);
              bool from_parent = ninfo(p).arc_from_parent;
              move_flow(pa, delta, increase_on_entering == from_parent);
              p = parent(p);
            }

          // Update v-side (same logic as above)
          p = v;
          while (p != lca)
            {
              Arc *pa = parent_arc(p);
              bool from_parent = ninfo(p).arc_from_parent;
              move_flow(pa, delta, increase_on_entering != from_parent);
              p = parent(p);
            }

          // The leaving arc reaches its bound, exactly
          if constexpr (std::is_floating_point_v<Flow_Type>)
            leaving->flow = to_cap ? leaving->cap : Flow_Type{0};

          return true;  // Successful pivot (including degenerate with delta=0)
        }

      return false;  // Failed - no valid cycle found
    }

    /** Update tree structure after pivot.

        Replaces the leaving arc with the entering arc and updates
        parent pointers, depths, and potentials.

        @param[in] entering The entering arc.
        @param[in] leaving The leaving arc.
        @param[in] leaving_goes_lower True if leaving goes to lower bound.
    */
    ALEPH_FLATTEN void pivot_tree(Arc *entering, Arc *leaving, bool leaving_goes_lower)
    {
      // Handle degenerate pivot where entering = leaving
      if (entering == leaving)
        {
          auto &ai = ainfo(entering);
          ai.state = leaving_goes_lower ?
              Simplex_Arc_State::Lower : Simplex_Arc_State::Upper;
          return;
        }

      // Set leaving arc state
      ainfo(leaving).state = leaving_goes_lower ?
          Simplex_Arc_State::Lower : Simplex_Arc_State::Upper;

      // Set entering arc as tree arc
      ainfo(entering).state = Simplex_Arc_State::Tree;

      // Find which end of leaving arc becomes the new subtree root
      // One of the endpoints must have leaving as its parent_arc
      auto leaving_src = static_cast<Node *>(leaving->src_node);
      auto leaving_tgt = static_cast<Node *>(leaving->tgt_node);

      Node *subtree_root;
      bool src_has_leaving = (parent_arc(leaving_src) == leaving);
      bool tgt_has_leaving = (parent_arc(leaving_tgt) == leaving);

      if (not src_has_leaving and not tgt_has_leaving)
        return;  // Invalid pivot

      if (src_has_leaving)
        subtree_root = leaving_src;
      else
        subtree_root = leaving_tgt;

      auto entering_src = static_cast<Node *>(entering->src_node);
      auto entering_tgt = static_cast<Node *>(entering->tgt_node);

      // Determine which end of entering arc is in the subtree
      Node *in_subtree, *out_subtree;
      {
        Node *p = entering_src;
        bool src_in = false;
        while (p != nullptr)
          {
            if (p == subtree_root)
              {
                src_in = true;
                break;
              }
            p = parent(p);
          }

        if (src_in)
          {
            in_subtree = entering_src;
            out_subtree = entering_tgt;
          }
        else
          {
            in_subtree = entering_tgt;
            out_subtree = entering_src;
          }
      }

      // Reverse path from subtree_root to in_subtree
      DynList<Node *> path;
      Node *p = in_subtree;
      while (p != subtree_root and p != nullptr)
        {
          path.insert(p);  // Prepend
          p = parent(p);
        }
      if (p == subtree_root)
        path.insert(subtree_root);
      else
        return;  // in_subtree not descendant of subtree_root

      // Reverse parent relationships along the path
      // Path is: [subtree_root, X, Y, ..., in_subtree] (built by prepending)
      //
      // Original tree (parent pointers):
      //   in_subtree --> Y --> X --> subtree_root --> (via leaving to rest of tree)
      //   (each node's parent is to its right)
      //
      // After reversal (parent pointers):
      //   subtree_root --> X --> Y --> in_subtree --> out_subtree --> ...
      //   (each node's parent is to its right, but in_subtree connects via entering)
      //
      // For each pair (curr, next) in [subtree_root, X, Y, ...]:
      // - Original: next.parent = curr, so parent_arc(next) = arc between them
      // - New: curr.parent = next, using the same arc
      for (auto it = path.get_it(); it.has_curr(); )
        {
          Node *curr = it.get_curr();
          it.next();

          if (not it.has_curr())
            break;

          Node *next = it.get_curr();

          // Original: next was child of curr, so parent_arc(next) = arc between curr and next
          Arc *arc_between = parent_arc(next);
          auto &curr_info = ninfo(curr);
          curr_info.parent = next;
          curr_info.parent_arc = arc_between;

          auto arc_src = static_cast<Node *>(arc_between->src_node);
          curr_info.arc_from_parent = (arc_src == next);
        }

      // Link in_subtree to out_subtree via entering arc
      auto &sub_info = ninfo(in_subtree);
      sub_info.parent = out_subtree;
      sub_info.parent_arc = entering;
      sub_info.arc_from_parent = (static_cast<Node *>(entering->src_node) == out_subtree);

      // Update depths and potentials using BFS from in_subtree
      DynListQueue<Node *> queue;
      queue.put(in_subtree);

      auto &out_info = ninfo(out_subtree);
      sub_info.depth = out_info.depth + 1;
      set_potential(sub_info, out_info, entering);

      while (not queue.is_empty())
        {
          Node *curr = queue.get();
          const auto &curr_info = ninfo(curr);

          // Find children of curr (nodes whose parent is curr)
          for (typename Net::Node_Iterator nit(net); nit.has_curr(); nit.next_ne())
            {
              Node *child = nit.get_curr();
              if (child == curr)
                continue;

              if (parent(child) != curr)
                continue;

              auto &ci = ninfo(child);
              ci.depth = curr_info.depth + 1;

              set_potential(ci, curr_info, parent_arc(child));
              queue.put(child);
            }
        }
    }

  public:
    /** Construct Network Simplex solver.

        @param[in,out] network The network to optimize.
    */
    explicit Network_Simplex(Net &network) : net(network) {}

    /** Set lower bound for an arc.

        Network_Simplex supports no lower bound but 0, that of every arc.
        It stored another one, which no part of the algorithm read, and
        which the next run() set to 0.

        @param[in] a Arc to set lower bound for.
        @param[in] lower_bound Minimum flow value; only 0.
        @throw std::domain_error if `lower_bound` is not 0.

        @deprecated It goes in 8.0.0.
    */
    [[deprecated("Network_Simplex supports no lower bound but 0: it goes in 8.0.0")]]
    void set_lower_bound([[maybe_unused]] Arc *a, Flow_Type lower_bound)
    {
      ah_domain_error_if(lower_bound != Flow_Type{0})
        << "Network_Simplex::set_lower_bound(): no lower bound but 0 is supported";
    }

    /** Get lower bound for an arc.

        @param[in] a Arc to query.
        @return 0, the lower bound of every arc.

        @deprecated It goes in 8.0.0.
    */
    [[deprecated("Network_Simplex supports no lower bound but 0: it goes in 8.0.0")]]
    [[nodiscard]] Flow_Type get_lower_bound([[maybe_unused]] Arc *a) const
    {
      return Flow_Type{0};
    }

    /** Check if arc flow is at lower bound, 0, exactly.

        @param[in] a Arc to check.
        @return true if flow equals lower bound.
    */
    [[nodiscard]] bool is_at_lower_bound(Arc *a) const
    {
      return a->flow == Flow_Type{0};
    }

    /** Check if arc flow is at upper bound (capacity), exactly.

        @param[in] a Arc to check.
        @return true if flow equals capacity.
    */
    [[nodiscard]] bool is_at_upper_bound(Arc *a) const
    {
      return a->flow == a->cap;
    }

    /** Get residual capacity (room to increase flow).

        @param[in] a Arc to query.
        @return Available capacity above current flow.
    */
    [[nodiscard]] Flow_Type residual_capacity(Arc *a) const
    {
      return a->cap - a->flow;
    }

    /** Get residual lower (room to decrease flow).

        @param[in] a Arc to query.
        @return Available decrease to lower bound: the flow of the arc, as
                every lower bound is 0.

        @deprecated It goes in 8.0.0: it is `a->flow`.
    */
    [[deprecated("every lower bound of Network_Simplex is 0: use the flow; it goes in 8.0.0")]]
    [[nodiscard]] Flow_Type residual_lower(Arc *a) const
    {
      return a->flow;
    }


  public:
    /** Execute Network Simplex algorithm.

        Computes minimum cost flow. It optimizes the cost of the flow that
        the network has, as one of Ford-Fulkerson, keeping its value.

        With a floating flow, its comparisons are by the numbers that they
        compare (see the class); and the residues of rounding that the
        pivots leave, as the arc that leaves the tree takes its bound
        exactly, go back at the end, as those of the maximum flows (see
        net_detail::return_dust()), also before the exception of an
        unbounded program: every node keeps its flow within the tolerance
        of check_node().

        @param[in] unused Kept for API compatibility.
        @return Number of pivots performed.
        @throw std::domain_error if the network is not of a single source
               and a single sink, if its flow is not feasible (beyond
               the capacity of an arc, negative, infinite, or not kept by
               a node but the source and the sink), or if the program is
               unbounded: a cycle of negative cost through arcs
               without capacity; the network keeps then a feasible flow
               of the same value, that of the pivots made
        @throw std::runtime_error if the pivots reach their bound before
               the optimum; the network keeps a feasible flow of the same
               value
    */
    size_t run([[maybe_unused]] Flow_Type unused = 0)
    {
      ah_domain_error_if(not (net.is_single_source() and net.is_single_sink()))
          << "Network is not single source and single sink";
      ah_domain_error_if(not feasible_flow())
          << "Network_Simplex::run(): the flow of the network is not feasible";

      stats.reset();
      auto total_start = std::chrono::high_resolution_clock::now();

      init_structures();
      build_spanning_tree();
      ran = true;

      // Count initial partial-flow arcs, in the tree and out of it
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        if (is_partial_flow(it.get_curr()))
          ++stats.initial_partial_arcs;

      // PHASE I: Establish valid basic feasible solution
      auto phase1_start = std::chrono::high_resolution_clock::now();
      size_t phase1_pivots = force_partial_arcs_into_tree();
      auto phase1_end = std::chrono::high_resolution_clock::now();
      stats.phase1_time_ms = std::chrono::duration<double, std::milli>(
        phase1_end - phase1_start).count();
      stats.phase1_pivots = phase1_pivots;
      stats.forced_into_tree = phase1_pivots;

      // PHASE II: Optimize cost using standard Network Simplex
      auto phase2_start = std::chrono::high_resolution_clock::now();
      num_pivots = phase1_pivots;
      size_t failed_attempts = 0;
      const size_t max_pivots = net.vsize() * net.esize() * 10 + 1000;
      const size_t max_failures = net.esize() + 1;

      bool optimal = false;
      while (num_pivots < max_pivots and failed_attempts < max_failures)
        {
          Arc *entering = find_entering_arc();
          if constexpr (floating)
            if (entering == nullptr)
              entering = find_hidden_arc();

          if (entering == nullptr)
            {
              // Without an arc that failed its pivot, which no arc takes
              optimal = failed_attempts == 0;
              break;
            }

          Flow_Type delta;
          Arc *leaving;
          bool leaving_goes_lower;

          bool success = augment_and_find_leaving(entering, delta, leaving, leaving_goes_lower);

          // The residues of rounding of the pivots made go back before
          // the exception, as at the end: they stayed in the nodes
          if (unbounded)
            {
              net_detail::return_dust(net, net.get_source(), net.get_sink());
              ah_domain_error()
                << "Network_Simplex::run(): the program is unbounded: a cycle of "
                << "negative cost through arcs without capacity";
            }

          if (success)
            {
              if (delta <= Flow_Type{0})
                ++stats.degenerate_pivots;

              pivot_tree(entering, leaving, leaving_goes_lower);
              ++num_pivots;
              failed_attempts = 0;

              // Reset skip flags after successful pivot
              for (typename Net::Arc_Iterator ait(net); ait.has_curr(); ait.next_ne())
                ainfo(ait.get_curr()).skip = false;
            }
          else
            {
              ainfo(entering).skip = true;
              ++failed_attempts;
            }
        }

      // The pivots of a floating flow leave residues of rounding, as the
      // arc that leaves the tree takes its bound exactly: dust that ends
      // in a node, which check_node() takes as a loss of its balance
      net_detail::return_dust(net, net.get_source(), net.get_sink());

      auto phase2_end = std::chrono::high_resolution_clock::now();
      stats.phase2_time_ms = std::chrono::duration<double, std::milli>(
        phase2_end - phase2_start).count();
      stats.phase2_pivots = num_pivots - phase1_pivots;

      auto total_end = std::chrono::high_resolution_clock::now();
      stats.total_time_ms = std::chrono::duration<double, std::milli>(
        total_end - total_start).count();
      stats.total_pivots = num_pivots;

      // Count tree arcs
      stats.tree_arcs = 0;
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        if (ainfo(it.get_curr()).state == Simplex_Arc_State::Tree)
          ++stats.tree_arcs;

      // The bounds of the pivots ended the loop without the optimum, which
      // it hid
      ah_runtime_error_if(not optimal)
        << "Network_Simplex::run(): the cost is not optimal after "
        << num_pivots << " pivots";

      return num_pivots;
    }

    /// Return number of pivots performed in last run.
    [[nodiscard]] size_t get_num_pivots() const { return num_pivots; }

    /// Return execution statistics from last run.
    [[nodiscard]] const NetworkSimplexStats & get_stats() const noexcept { return stats; }

    /// Print execution statistics to stdout.
    void print_stats() const
    {
      std::cout << "=== Network Simplex Statistics ===\n"
                << "Total pivots: " << stats.total_pivots << "\n"
                << "  Phase I pivots: " << stats.phase1_pivots << "\n"
                << "  Phase II pivots: " << stats.phase2_pivots << "\n"
                << "  Degenerate pivots: " << stats.degenerate_pivots << "\n"
                << "Tree arcs: " << stats.tree_arcs << " (expected " << expected_tree_arcs() << ")\n"
                << "Initial partial-flow arcs: " << stats.initial_partial_arcs << "\n"
                << "Arcs forced into tree: " << stats.forced_into_tree << "\n"
                << "Timing:\n"
                << "  Phase I: " << stats.phase1_time_ms << " ms\n"
                << "  Phase II: " << stats.phase2_time_ms << " ms\n"
                << "  Total: " << stats.total_time_ms << " ms\n";
    }

    /** Phase I: Force all partial-flow arcs into the spanning tree.

        For a valid basic feasible solution in Network Simplex, all arcs
        with flow strictly between bounds (0 < flow < cap) MUST be in the
        spanning tree. Non-basic arcs must be at their bounds.

        This method identifies arcs with partial flow that are not in the
        tree and forces pivots to include them. Each pivot replaces one
        tree arc with the entering arc, maintaining exactly N-1 tree arcs.

        @return Number of forced pivots performed.
    */
    size_t force_partial_arcs_into_tree()
    {
      ensure_ran("force_partial_arcs_into_tree");
      size_t forced_pivots = 0;
      bool made_progress = true;

      auto count_forced = [&](const Flow_Type & delta)
        {
          ++forced_pivots;
          if (delta <= Flow_Type{0})
            ++stats.degenerate_pivots;
        };

      while (made_progress)
        {
          made_progress = false;

          // Find a non-tree arc with partial flow
          for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
            {
              auto a = it.get_curr();
              if (ainfo(a).state == Simplex_Arc_State::Tree)
                continue;

              if (not is_partial_flow(a))
                continue;

              // Found a partial-flow arc not in tree - force it in
              // Mark it as Lower (to increase flow direction)
              ainfo(a).state = Simplex_Arc_State::Lower;

              Flow_Type delta;
              Arc *leaving;
              bool leaving_goes_lower;

              // Try to find a valid cycle and leaving arc
              bool success = augment_and_find_leaving(a, delta, leaving, leaving_goes_lower);

              if (success and leaving != nullptr and leaving != a)
                {
                  // Verify leaving arc is in tree
                  if (ainfo(leaving).state != Simplex_Arc_State::Tree)
                    {
                      ainfo(a).state = Simplex_Arc_State::Lower;
                      continue;
                    }

                  pivot_tree(a, leaving, leaving_goes_lower);
                  count_forced(delta);
                  made_progress = true;
                  break;
                }
              else
                {
                  // Try the other direction (Upper = decrease flow)
                  ainfo(a).state = Simplex_Arc_State::Upper;
                  success = augment_and_find_leaving(a, delta, leaving, leaving_goes_lower);

                  if (success and leaving != nullptr and leaving != a)
                    {
                      pivot_tree(a, leaving, leaving_goes_lower);
                      count_forced(delta);
                      made_progress = true;
                      break;
                    }
                  else
                    {
                      // Cannot add this arc - restore to appropriate bound
                      if (a->flow <= Flow_Type{0})
                        ainfo(a).state = Simplex_Arc_State::Lower;
                      else if (a->flow >= a->cap)
                        ainfo(a).state = Simplex_Arc_State::Upper;
                      else
                        ainfo(a).state = Simplex_Arc_State::Lower;  // Should not happen
                    }
                }
            }
        }

      return forced_pivots;
    }

    /** Check if current solution is a valid basic feasible solution.

        A valid BFS requires:
        1. All tree arcs can have any flow
        2. All non-tree arcs must be at their bounds (flow=0 or flow=cap)

        @return true if valid BFS, false otherwise.
    */
    bool is_valid_basic_solution() const
    {
      ensure_ran("is_valid_basic_solution");
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr();
          if (ainfo(a).state == Simplex_Arc_State::Tree)
            continue;

          // Non-tree arc must be at bounds
          if (is_partial_flow(a))
            return false;
        }
      return true;
    }

    /** Count arcs with partial flow not in tree. */
    size_t count_non_tree_partial_arcs() const
    {
      ensure_ran("count_non_tree_partial_arcs");
      size_t count = 0;
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr();
          if (ainfo(a).state != Simplex_Arc_State::Tree and is_partial_flow(a))
            ++count;
        }
      return count;
    }

    /** Verify that tree arcs have zero reduced cost.

        In a valid basic solution, all tree arcs must have reduced cost = 0.
        This is a consistency check for the potential values. With a
        floating flow, it is zero within what the rounding of the
        potentials of the ends of the arc may be (see rounding_of()).

        @return true if all tree arcs have rc=0, false otherwise.
    */
    bool verify_tree_reduced_costs() const
    {
      ensure_ran("verify_tree_reduced_costs");
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr();
          if (ainfo(a).state != Simplex_Arc_State::Tree)
            continue;

          // That of a potential beyond the type, a NaN, is not zero
          const auto rc = reduced_cost(a);
          const auto off = rounding_of(a);
          if (not (-off <= rc and rc <= off))
            return false;
        }
      return true;
    }

    /** Verify tree integrity - all parent_arcs should be Tree arcs.

        @return true if tree structure is consistent.
    */
    [[nodiscard]] bool verify_tree_integrity() const
    {
      ensure_ran("verify_tree_integrity");
      for (typename Net::Node_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto p = it.get_curr();
          if (p == root or ninfo(p).depth == 0)
            continue;  // a root of the trees

          auto pa = parent_arc(p);
          if (pa == nullptr)
            return false;

          if (ainfo(pa).state != Simplex_Arc_State::Tree)
            return false;
        }
      return true;
    }

    /** Print diagnostic information about current state. */
    void print_diagnostics() const
    {
      ensure_ran("print_diagnostics");
      std::cout << "\n=== Network Simplex Diagnostics ===\n";

      // Count arc types
      size_t tree_arcs = 0, lower_arcs = 0, upper_arcs = 0;
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          switch (ainfo(it.get_curr()).state)
            {
            case Simplex_Arc_State::Tree: ++tree_arcs; break;
            case Simplex_Arc_State::Lower: ++lower_arcs; break;
            case Simplex_Arc_State::Upper: ++upper_arcs; break;
            }
        }

      std::cout << "Arcs: Tree=" << tree_arcs << " Lower=" << lower_arcs
                << " Upper=" << upper_arcs << " Total=" << net.esize() << "\n";
      std::cout << "Expected tree arcs: " << expected_tree_arcs() << "\n";

      // Verify tree reduced costs
      bool tree_rc_ok = verify_tree_reduced_costs();
      std::cout << "Tree arcs rc=0: " << (tree_rc_ok ? "YES" : "NO") << "\n";

      // Check for optimality violations
      size_t violations = 0;
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        {
          auto a = it.get_curr();
          auto state = ainfo(a).state;
          if (state == Simplex_Arc_State::Tree)
            continue;
          auto rc = sure_cost(a);

          if (state == Simplex_Arc_State::Lower)
            {
              // Lower: flow=0, can increase. Optimal if rc >= 0
              if (rc < Sum{0} and a->flow < a->cap)
                {
                  ++violations;
                  std::cout << "  VIOLATION: Lower arc with rc=" << rc
                            << " flow=" << net_detail::shown(a->flow) << "/"
                            << net_detail::shown(a->cap) << "\n";
                }
            }
          else if (state == Simplex_Arc_State::Upper)
            {
              // Upper: flow=cap, can decrease. Optimal if rc <= 0
              if (rc > Sum{0} and a->flow > Flow_Type{0})
                {
                  ++violations;
                  std::cout << "  VIOLATION: Upper arc with rc=" << rc
                            << " flow=" << net_detail::shown(a->flow) << "/"
                            << net_detail::shown(a->cap) << "\n";
                }
            }
        }

      std::cout << "Optimality violations: " << violations << "\n";
      std::cout << "==================================\n";
    }
  };


  /** Compute maximum flow at minimum cost using Network Simplex.

      This algorithm first computes a maximum flow using a max-flow algorithm
      (Ford-Fulkerson by default), then optimizes cost using the Network
      Simplex algorithm with a two-phase approach:

      - **Phase I**: Establishes a valid basic feasible solution by forcing
        all arcs with partial flow (0 < flow < cap) into the spanning tree.
      - **Phase II**: Standard Network Simplex optimization that finds arcs
        with negative reduced cost and performs pivots until optimal.

      @tparam Net Network type (must be Net_Cost_Graph or compatible).
      @tparam Max_Flow_Algo Maximum flow algorithm template.

      @param[in,out] net The network to compute max-flow min-cost on.
                         Flow values are modified in place.

      @return Number of simplex pivots performed (Phase I + Phase II).

      @throw bad_alloc If there is not enough memory.
      @throw domain_error If network is not single source and single sink,
             if the maximum flow is infinite, as through a path from the
             source to the sink of arcs of infinite capacity, which has no
             cost to minimize, and which the network keeps; if the flow
             that Max_Flow_Algo leaves is not feasible (see
             Network_Simplex::run()), which the maximum flows of the
             library do not leave; or if the program is unbounded: a cycle
             of negative cost through arcs without capacity.
      @throw overflow_error If Max_Flow_Algo is a preflow algorithm, as
             HLPP_Maximum_Flow, and the value of the maximum flow does not
             fit in an integer type of flow: the network keeps a maximum
             flow, whose cost was not reduced.
      @throw runtime_error If the pivots reach their bound before the
             optimum (see Network_Simplex::run()).

      @par Complexity
      Expected O(n * m * log(n * C)) with good pivot rules, where n=nodes,
      m=arcs, C=max cost. Worst case is pseudo-polynomial.

      @par Example
      @code
      Net_Cost_Graph<> net;
      // ... build network with costs ...
      size_t pivots = max_flow_min_cost_by_network_simplex(net);
      double total_cost = net.flow_cost();
      @endcode

      @see max_flow_min_cost_by_cycle_canceling Network_Simplex
      @ingroup Networks
  */
  template <FlowNetwork Net,
            template <class> class Max_Flow_Algo = Ford_Fulkerson_Maximum_Flow>
  size_t max_flow_min_cost_by_network_simplex(Net & net)
  {
    Max_Flow_Algo<Net>()(net);  // First compute maximum flow
    net_detail::refuse_infinite_maximum_flow(net, "max_flow_min_cost_by_network_simplex()");
    Network_Simplex<Net> simplex(net);
    return simplex.run();
  }


  /** Functor wrapper for Network Simplex algorithm.

      @tparam Net Network type.
      @tparam Max_Flow_Algo Maximum flow algorithm template.

      @see max_flow_min_cost_by_network_simplex
      @ingroup Networks
  */
  template <FlowNetwork Net,
            template <class> class Max_Flow_Algo = Ford_Fulkerson_Maximum_Flow>
  struct Max_Flow_Min_Cost_By_Network_Simplex
  {
    /** Execute the algorithm.

        @param[in,out] net Network to process.
        @return Number of simplex pivots performed.
        @throw overflow_error As max_flow_min_cost_by_network_simplex().
    */
    size_t operator ()(Net & net)
    {
      return max_flow_min_cost_by_network_simplex<Net, Max_Flow_Algo>(net);
    }
  };

} // end namespace Aleph

/** The limits of a sum in twice the precision, those of its rounded
    part, for Bellman_Ford: the largest number of its type, which it
    takes as no distance, and infinity, as a sum that is not finite is
    one of that type alone.

    @tparam F Floating type of the costs.
*/
template <typename F>
struct std::numeric_limits<Aleph::netcost_detail::Wide_Sum<F>>
{
  /// It is a specialization.
  static constexpr bool is_specialized = true;

  /// As F, it has an infinity.
  static constexpr bool has_infinity = std::numeric_limits<F>::has_infinity;

  /// The largest number of F, as a sum.
  static constexpr Aleph::netcost_detail::Wide_Sum<F> max() noexcept
  {
    return Aleph::netcost_detail::Wide_Sum<F>(std::numeric_limits<F>::max());
  }

  /// The least number of F, as a sum.
  static constexpr Aleph::netcost_detail::Wide_Sum<F> lowest() noexcept
  {
    return Aleph::netcost_detail::Wide_Sum<F>(std::numeric_limits<F>::lowest());
  }

  /// The sum that is infinite.
  static constexpr Aleph::netcost_detail::Wide_Sum<F> infinity() noexcept
  {
    return Aleph::netcost_detail::Wide_Sum<F>(std::numeric_limits<F>::infinity());
  }
};

# endif // TPL_NETCOST_H
