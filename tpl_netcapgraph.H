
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


/** @file tpl_netcapgraph.H
 *  @brief Network flow graph with capacities.
 *
 *  @par Example: Maximum flow and minimum cut
 *  @code
 *  using Net = Net_Graph<Net_Node<std::string>, Net_Arc<Empty_Class>>;
 *  Net network;
 *  
 *  auto source = network.insert_node("Source");
 *  auto a = network.insert_node("A");
 *  auto b = network.insert_node("B");
 *  auto sink = network.insert_node("Sink");
 *  
 *  // Insert arcs with capacities
 *  network.insert_arc(source, a, 10);  // capacity 10
 *  network.insert_arc(source, b, 8);
 *  network.insert_arc(a, sink, 12);
 *  network.insert_arc(b, sink, 9);
 *  network.insert_arc(a, b, 5);
 *  
 *  // Compute max flow
 *  Ford_Fulkerson_Maximum_Flow<Net> ff;
 *  auto max_flow = ff(network);
 *  std::cout << "Maximum flow: " << max_flow << "\n";  // 18
 *
 *  // By the max-flow min-cut theorem, the capacity of the minimum cut, which
 *  // min_cut() returns, is max_flow. source_side gets the nodes that the
 *  // source reaches in the residual network, and cut, the arcs that leave them
 *  DynSetTree<Net::Node *> source_side, sink_side;
 *  DynList<Net::Arc *> cut, back;
 *  auto capacity = min_cut<Net, Ford_Fulkerson_Maximum_Flow>(network, source_side,
 *                                                            sink_side, cut, back);
 *  @endcode
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_NETCAPGRAPH_H
#define TPL_NETCAPGRAPH_H

#include <tpl_net.H>
#include <ah-errors.H>

namespace Aleph {

/** @brief Node with capacity constraint for flow networks.
 *
 * Net_Cap_Node extends the base graph node to include a maximum capacity
 * value that limits the total flow that can pass through this node
 * (both incoming and outgoing).
 *
 * This is useful for modeling networks where nodes themselves have
 * throughput constraints, such as:
 * - Network routers with bandwidth limits
 * - Processing stations with capacity limits
 * - Transportation hubs with handling capacity
 *
 * @tparam Node_Info Type of information stored in the node.
 * @tparam F_Type Numeric type for flow values (default: double).
 *
 * @see Net_Cap_Graph Net_Graph
 * @ingroup Networks
 */
template <typename Node_Info = Empty_Class, typename F_Type = double>
class Net_Cap_Node : public Graph_Anode<Node_Info>
{
  using Base = Graph_Anode<Node_Info>;

public:
  /// Type representing flow and capacity values.
  using Flow_Type = F_Type;
  
  /// Type of information stored in the node.
  using Node_Type = Node_Info;

  /// Maximum flow capacity that can pass through this node.
  Flow_Type max_cap;

  /// Tracked incoming flow (updated by update() after auxiliary net computation).
  Flow_Type in_flow = Flow_Type{0};

  /// Tracked outgoing flow (updated by update() after auxiliary net computation).
  Flow_Type out_flow = Flow_Type{0};

  /// Default constructor. Sets max_cap to the maximum possible value.
  Net_Cap_Node() noexcept
    : Base(), max_cap(std::numeric_limits<Flow_Type>::max())
  {
    // empty
  }

  /** @brief Construct a node with the given information.
   *
   * Capacity and flow attributes are initialized to their default values
   * (max capacity = numeric max, flows = 0).
   *
   * @param node_info Information to store in the node.
   */
  explicit Net_Cap_Node(const Node_Info& node_info) 
    : Base(node_info), 
      max_cap(std::numeric_limits<Flow_Type>::max())
  {
    // empty
  }

  /** @brief Move constructor from node info.
   *
   * @param node_info Information to move into the node.
   */
  explicit Net_Cap_Node(Node_Info&& node_info) noexcept
    : Base(std::move(node_info)),
      max_cap(std::numeric_limits<Flow_Type>::max())
  {
    // empty
  }

  /** @brief Copy constructor from another Net_Cap_Node.
   *
   * Copies all attributes including max_cap but resets flow values.
   *
   * @param node Pointer to the node to copy from.
   */
  Net_Cap_Node(const Net_Cap_Node* node) 
    : Base(node->get_info()),
      max_cap(node->max_cap)
  {
    // empty
  }

  /** @brief Take the capacity and the flows of another node.
   *
   * copy_graph() calls it, as the info of a node does not have them.
   *
   * @param node Node to take them from.
   */
  void copy_own_data(const Net_Cap_Node& node)
  {
    max_cap = node.max_cap;
    in_flow = node.in_flow;
    out_flow = node.out_flow;
  }

  /** @brief Copy constructor.
   *
   * @param other Node to copy from.
   */
  Net_Cap_Node(const Net_Cap_Node& other)
    : Base(other),
      max_cap(other.max_cap),
      in_flow(other.in_flow),
      out_flow(other.out_flow)
  {
    // empty
  }

  /** @brief Copy assignment operator.
   *
   * @param other Node to copy from.
   * @return Reference to this node.
   */
  Net_Cap_Node& operator=(const Net_Cap_Node& other)
  {
    if (this != &other)
    {
      Base::operator=(other);
      max_cap = other.max_cap;
      in_flow = other.in_flow;
      out_flow = other.out_flow;
    }
    return *this;
  }

  /** @brief Get the maximum capacity of this node.
   *
   * @return The maximum flow that can pass through this node.
   */
  [[nodiscard]] const Flow_Type& get_max_cap() const noexcept
  {
    return max_cap;
  }

  /** @brief Set the maximum capacity of this node.
   *
   * @param cap New capacity value (must be non-negative).
   * @throw std::domain_error if cap is negative.
   */
  void set_max_cap(const Flow_Type& cap)
  {
    ah_domain_error_if(cap < Flow_Type{0})
      << "Node capacity cannot be negative";
    max_cap = cap;
  }
};


/** @brief Capacitated network with node capacity constraints.
 *
 * Net_Cap_Graph models a flow network where nodes have maximum
 * throughput limits in addition to arc capacities. This extends the
 * standard maximum flow model to handle vertex-capacitated networks.
 *
 * @section transformation Network Transformation
 *
 * A node-capacitated network cannot be directly solved by standard
 * maximum flow algorithms. Instead, it must be transformed into an
 * equivalent arc-capacitated network (called the auxiliary network).
 *
 * The transformation works as follows:
 * - Each node v with capacity c(v) is split into two nodes: v_in and v_out
 * - An arc (v_in, v_out) with capacity c(v) is added
 * - All incoming arcs to v now go to v_in
 * - All outgoing arcs from v now come from v_out
 *
 * @section tpl_netcapgraph_usage Usage Pattern
 *
 * @code
 * using Net = Net_Cap_Graph<Net_Cap_Node<std::string>, Net_Arc<Empty_Class>>;
 * Net net;
 * 
 * // Build the network
 * auto n1 = net.insert_node("A", 10);  // Node with capacity 10
 * auto n2 = net.insert_node("B", 5);   // Node with capacity 5
 * net.insert_arc(n1, n2, 15, 0);       // Arc with capacity 15
 * 
 * // Compute auxiliary network
 * auto aux = net.compute_aux_net();
 * 
 * // Run max flow on auxiliary network
 * ford_fulkerson_maximum_flow(*aux);
 * 
 * // Transfer flow values back
 * net.update();
 * 
 * // Clean up
 * net.free_aux_net();
 * @endcode
 *
 * The auxiliary network keeps pointers to the nodes and the arcs of
 * the network, which update() follows. A change of the network after
 * compute_aux_net(), a node or an arc inserted or removed (also by a
 * copy_graph() over it), an arc disconnected (also if it is connected
 * again), or the nodes and the arcs exchanged by a swap() or an
 * assignment through a reference to Net_Graph, leaves it without its
 * network: update() then throws `std::domain_error`, and the auxiliary
 * network stays as it is, for free_aux_net(). A change of the order of
 * the nodes or of the arcs, as sort_nodes(), is not one. update() does not
 * see a change of a capacity: it copies the flow of the auxiliary network,
 * which kept the capacities of compute_aux_net(), and which may be above a
 * capacity lowered since.
 *
 * @tparam NodeT Node type (must derive from Net_Cap_Node).
 * @tparam ArcT Arc type (must derive from Net_Arc).
 *
 * @see Net_Graph compute_aux_net() Net_Cap_Node
 * @ingroup Networks
 */
template <class NodeT = Net_Cap_Node<Empty_Class, double>,
          class ArcT = Net_Arc<Empty_Class, double>>
class Net_Cap_Graph : public Net_Graph<NodeT, ArcT>
{
public:
  /// Base network class type.
  using Net_Class = Net_Graph<NodeT, ArcT>;
  
  /// Arc type.
  using Arc = ArcT;
  
  /// Node type.
  using Node = NodeT;
  
  /// Type representing capacity and flow values.
  using Flow_Type = typename Arc::Flow_Type;
  
  /// Type of information stored in nodes.
  using Node_Type = typename Node::Node_Type;
  
  /// Type of information stored in arcs.
  using Arc_Type = typename Arc::Arc_Type;

  Node * insert_node(Node *p) override
  {
    return Net_Class::insert_node(p);
  }

  /** @brief Remove the arc `arc` from the network, as
   *  Net_Graph::remove_arc() does.
   *
   * An auxiliary network computed before no longer maps to the network:
   * update() refuses it.
   *
   * @param[in] arc the arc to remove.
   * @throw std::bad_alloc as Net_Graph::remove_arc().
   */
  void remove_arc(Arc *arc) override
  {
    aux_stamp.stale = true; // before, since it may go and then throw
    Net_Class::remove_arc(arc);
  }

  /** @brief Remove the node `p` and its arcs from the network, as
   *  Net_Graph::remove_node() does.
   *
   * An auxiliary network computed before no longer maps to the network:
   * update() refuses it.
   *
   * @param[in] p the node to remove.
   * @throw std::bad_alloc as Net_Graph::remove_node().
   */
  void remove_node(Node *p) override
  {
    aux_stamp.stale = true;
    Net_Class::remove_node(p);
  }

  /** @brief Disconnect the arc `arc` from the network without deleting
   *  it, as Net_Graph::disconnect_arc() does.
   *
   * An auxiliary network computed before no longer maps to the network,
   * also if the arc is connected again: update() refuses it.
   *
   * @param[in] arc the arc to disconnect.
   * @throw std::bad_alloc as Net_Graph::disconnect_arc().
   */
  void disconnect_arc(Arc *arc) override
  {
    aux_stamp.stale = true; // before, as remove_arc()
    Net_Class::disconnect_arc(arc);
  }

  /** @brief Insert a new capacitated node into the network.
   *
   * Creates a new node with the given information and capacity,
   * and inserts it into the network.
   *
   * @param node_info Information to store in the node.
   * @param cap Maximum flow capacity for this node. Defaults to
   *            the maximum representable value (unlimited).
   * @return Pointer to the newly created and inserted node.
   * @throw std::bad_alloc if memory allocation fails.
   * @throw std::domain_error if cap is negative.
   */
  Node* insert_node(const Node_Type& node_info, 
                    const Flow_Type& cap = std::numeric_limits<Flow_Type>::max())
  {
    ah_domain_error_if(cap < Flow_Type{0})
      << "Node capacity cannot be negative";
    
    Node* p = Net_Class::insert_node(node_info);
    p->max_cap = cap;
    return p;
  }

  /** @brief Insert a new node with default info and specified capacity.
   *
   * If the information of the nodes has the type of the flows, as `int` and
   * `int`, a call with a single number is ambiguous, for the number may be
   * the information or the capacity: give the two, as in
   * `insert_node(0, 7)`.
   *
   * @param cap Maximum flow capacity for this node.
   * @return Pointer to the newly created and inserted node.
   * @throw std::bad_alloc if memory allocation fails.
   * @throw std::domain_error if cap is negative.
   */
  Node* insert_node(const Flow_Type& cap)
  {
    return insert_node(Node_Type{}, cap);
  }

  /** @brief Insert a new node with default info and unlimited capacity.
   *
   * @return Pointer to the newly created and inserted node.
   * @throw std::bad_alloc if memory allocation fails.
   */
  Node* insert_node()
  {
    return insert_node(Node_Type{}, std::numeric_limits<Flow_Type>::max());
  }

  /** @brief Auxiliary network type for solving node-capacitated networks.
   *
   * Aux_Net is the equivalent arc-capacitated network that can be
   * processed by standard maximum flow algorithms.
   *
   * The auxiliary network is created by compute_aux_net(). Each node
   * in Net_Cap_Graph maps to an arc in Aux_Net. The arc's boolean
   * info indicates whether it represents a node (true) or an original
   * arc (false).
   *
   * Mapping between networks:
   * - For a node p in Net_Cap_Graph: NODE_COOKIE(p) points to the
   *   corresponding arc in Aux_Net
   * - For an arc in Aux_Net: ARC_COOKIE(arc) points to either the
   *   original node (if arc->get_info() == true) or the original arc
   *   (if arc->get_info() == false)
   */
  using Aux_Net = Net_Graph<Net_Node<Empty_Class>, 
                            Net_Arc<bool, Flow_Type>>;

private:
  Aux_Net* aux_net = nullptr;

  // What compute_aux_net() saw: the auxiliary network maps to the network
  // while no node or arc went and the numbers of nodes and of arcs are
  // these. remove_arc(), remove_node() and disconnect_arc() are virtual,
  // so that they mark it also when called through a base, as clear_graph()
  // does.
  struct Aux_Stamp
  {
    bool stale = false;
    size_t num_nodes = 0;
    size_t num_arcs = 0;
  } aux_stamp;

  // The limit that a capacity of a node sets: the default one, the largest
  // number, sets none, so that it is infinite if the type has infinity
  static Flow_Type limit_of(const Flow_Type & cap) noexcept
  {
    using Limits = std::numeric_limits<Flow_Type>;
    return Limits::has_infinity and cap == Limits::max() ? Limits::infinity() : cap;
  }

  // Whether the flows of the arcs into p and out of it, each side, are
  // within its capacity: floating ones, but for node_tolerance() of the
  // capacity. A side that is not a number, or is infinite beside a finite
  // capacity, is not, nor is any with a capacity that is not a number.
  // The default capacity, the largest number, is no limit: it takes also
  // an infinite flow.
  // Integer ones are taken from the capacity one by one, as their sum may
  // not fit in their type; a negative one, which no arc carries, is not
  // within it: left out, two of INT_MIN went on to the sums of
  // compute_aux_net(), which overflowed
  static bool flow_fits(Node *p) noexcept
  {
    const Flow_Type cap = limit_of(p->max_cap);
    if (not (cap >= Flow_Type{0})) // negative, or not a number
      return false;
    const auto side_fits = [&cap] (auto it)
      {
        if constexpr (std::is_integral_v<Flow_Type>)
          {
            Flow_Type left = cap;
            for (; it.has_curr(); it.next_ne())
              if (const Flow_Type flow = it.get_curr()->flow; flow < Flow_Type{0} or flow > left)
                return false;
              else
                left -= flow;
            return true;
          }
        else
          {
            Flow_Type sum{0};
            for (; it.has_curr(); it.next_ne())
              sum += it.get_curr()->flow;
            return sum >= std::numeric_limits<Flow_Type>::lowest() // not -inf
              and (sum <= cap or sum - cap <= Net_Class::node_tolerance(cap, cap));
          }
      };
    return side_fits(_In_Iterator<Net_Class>(p)) and side_fits(_Out_Iterator<Net_Class>(p));
  }

  // The swap(), a move or an assignment of Net_Graph, through a reference
  // to it, exchanged the nodes and the arcs, and not the auxiliary
  // network, which maps to those that went. Final: an override in a
  // network derived from this one, if it did not call this, would leave
  // the auxiliary network unmarked
  void swapped() noexcept final { aux_stamp.stale = true; }

public:
  /** @brief Default constructor.
   *
   * Creates an empty node-capacitated network.
   */
  Net_Cap_Graph() noexcept
    : Net_Class(), aux_net(nullptr)
  {
    // empty
  }

  /** @brief Copy constructor.
   *
   * @param other Network to copy from, with the capacities and flows of
   *        its nodes.
   * @throw std::bad_alloc if there is not enough memory.
   * @note The auxiliary network is NOT copied.
   */
  Net_Cap_Graph(const Net_Cap_Graph& other)
    : Net_Class(other), aux_net(nullptr)
  {
    // aux_net is not copied, and must be recomputed
  }

  /** @brief Move constructor.
   *
   * @param other Network to move from.
   */
  Net_Cap_Graph(Net_Cap_Graph&& other) noexcept
    : Net_Class(), aux_net(other.aux_net), aux_stamp(other.aux_stamp)
  {
    // not the move of Net_Graph, which tells other that its nodes and
    // arcs went without its auxiliary network: here it goes with them
    Net_Class::swap_contents(other);
    other.aux_net = nullptr;
  }

  /** @brief Copy assignment operator.
   *
   * @param other Network to copy from.
   * @return Reference to this network, which keeps its cookie.
   * @throw std::bad_alloc if there is not enough memory. Then the network
   *        is as it was.
   * @note Frees the existing auxiliary network.
   */
  Net_Cap_Graph& operator=(const Net_Cap_Graph& other)
  {
    if (this != &other)
    {
      Net_Cap_Graph tmp(other);
      tmp.get_cookie() = this->get_cookie();
      swap(tmp); // tmp frees the old auxiliary network
    }
    return *this;
  }

  /** @brief Swap contents with another network, with their auxiliary
   *  networks. O(1).
   *
   * copy_graph() empties a target whose copy fails by a swap with an empty
   * network: so the auxiliary network, which maps to the nodes and arcs
   * that went, goes with them.
   *
   * @param other Network to swap with.
   */
  void swap(Net_Cap_Graph& other) noexcept
  {
    Net_Class::swap_contents(other); // not swap(), which marks the two
    std::swap(aux_net, other.aux_net);
    std::swap(aux_stamp, other.aux_stamp);
  }

  /** @brief Move assignment operator.
   *
   * @param other Network to move from.
   * @return Reference to this network.
   */
  Net_Cap_Graph& operator=(Net_Cap_Graph&& other) noexcept
  {
    if (this != &other)
    {
      Net_Class::swap_contents(other); // as the move of Net_Graph, unmarked
      delete aux_net; // ~Array_Graph() frees without allocating
      aux_net = other.aux_net;
      aux_stamp = other.aux_stamp;
      other.aux_net = nullptr;
    }
    return *this;
  }

  /** @brief Destructor.
   *
   * Automatically frees the auxiliary network if it exists.
   */
  ~Net_Cap_Graph()
  {
    delete aux_net; // ~Array_Graph() frees without allocating
  }

  /** @brief Get pointer to the auxiliary network.
   *
   * @return Pointer to the auxiliary network, or nullptr if not computed.
   */
  [[nodiscard]] Aux_Net* get_aux_net() noexcept
  {
    return aux_net;
  }

  /** @brief Get const pointer to the auxiliary network.
   *
   * @return Const pointer to the auxiliary network, or nullptr if not computed.
   */
  [[nodiscard]] const Aux_Net* get_aux_net() const noexcept
  {
    return aux_net;
  }

  /** @brief Check if auxiliary network has been computed.
   *
   * @return true if auxiliary network exists, false otherwise.
   */
  [[nodiscard]] bool has_aux_net() const noexcept
  {
    return aux_net != nullptr;
  }

  /** @brief Compute the equivalent arc-capacitated auxiliary network.
   *
   * Transforms this node-capacitated network into an equivalent
   * arc-capacitated network that can be solved by standard maximum
   * flow algorithms.
   *
   * The transformation:
   * - Each node v is split into v_in and v_out
   * - Arc (v_in, v_out) with capacity = v.max_cap is added; for the
   *   default capacity, which is no limit, it is infinite if the type of
   *   the flow has infinity
   * - Original arcs are remapped accordingly
   *
   * Cookie mappings are established for update():
   * - NODE_COOKIE(p) -> arc representing node p
   * - ARC_COOKIE(node_arc) -> original node p
   * - ARC_COOKIE(edge_arc) -> original arc
   *
   * The arc of each node starts with the flow through it, the larger of
   * the flows of its arcs into it and out of it, or the capacity if
   * rounding left the flow above it, and that of each arc
   * with its flow: a maximum flow of the auxiliary network goes on from
   * the flow of this one.
   *
   * @return Pointer to the computed auxiliary network.
   * @throw std::domain_error if auxiliary network already exists.
   * @throw std::bad_alloc if memory allocation fails.
   * @throw std::overflow_error if check_node_capacities() is false, as
   *        the flow through a node exceeds its capacity; then
   *        reset_flows() first. In these three cases the network, with its
   *        cookies, is as it was.
   *
   * @note Call update() after running max flow on the auxiliary network
   *       to transfer flow values back to this network, before any
   *       change of this network. update() refuses it after a change of
   *       the nodes or of the arcs that there are, but it does not see one
   *       of a capacity, after which the flow that it copies may be above
   *       the new capacity.
   */
  Aux_Net* compute_aux_net()
  {
    ah_domain_error_if(aux_net != nullptr)
      << "Auxiliary network has already been computed";
    
    aux_net = new Aux_Net;
    
    try
    {
      // Phase 1: Create node pairs and capacity arcs
      for (Node_Iterator<Net_Cap_Graph> it(*this); it.has_curr(); it.next_ne())
      {
        Node* p = it.get_curr();
        
        // Create source and target nodes for this node
        typename Aux_Net::Node* src = aux_net->insert_node();
        typename Aux_Net::Node* tgt = aux_net->insert_node();
        
        // Create arc representing node capacity, with the flow through
        // the node, so that the auxiliary network has the flow of this one
        // (info = true means this arc represents a node). What rounding
        // leaves above the capacity is set to it
        ah_overflow_error_if(not flow_fits(p))
          << "The flow through a node is negative, exceeds its capacity, "
          << net_detail::shown(p->max_cap)
          << ", or is not a number: reset_flows() before compute_aux_net()";
        const Flow_Type flow = std::max(this->get_in_flow(p), this->get_out_flow(p));
        const Flow_Type cap = limit_of(p->max_cap);
        const Flow_Type through = std::min(flow, cap);
        typename Aux_Net::Arc* arc =
          aux_net->insert_arc(src, tgt, cap, through, true);
        
        // Establish bidirectional mapping. The cookie of p waits in that
        // of src, which nothing reads, until the auxiliary network is
        // built: if it fails, it goes back to p
        NODE_COOKIE(src) = NODE_COOKIE(p);
        NODE_COOKIE(p) = arc;
        ARC_COOKIE(arc) = p;
      }
      
      // Phase 2: Create arcs corresponding to original edges
      for (Arc_Iterator<Net_Cap_Graph> it(*this); it.has_curr(); it.next_ne())
      {
        Arc* arc = it.get_curr();
        
        // Get the auxiliary arcs for source and target nodes
        typename Aux_Net::Arc* src_arc = 
          static_cast<typename Aux_Net::Arc*>(NODE_COOKIE(this->get_src_node(arc)));
        typename Aux_Net::Arc* tgt_arc = 
          static_cast<typename Aux_Net::Arc*>(NODE_COOKIE(this->get_tgt_node(arc)));
        
        // Connect tgt of src_arc to src of tgt_arc
        // info = false means this arc represents an original edge
        typename Aux_Net::Arc* a = 
          aux_net->insert_arc(aux_net->get_tgt_node(src_arc), 
                              aux_net->get_src_node(tgt_arc),
                              arc->cap, arc->flow, false);
        
        ARC_COOKIE(a) = arc; // and the cookie of arc, once nothing can fail
      }

      for (typename Aux_Net::Arc_Iterator it(*aux_net); it.has_curr(); it.next_ne())
        {
          typename Aux_Net::Arc* a = it.get_curr();
          if (a->get_info())
            NODE_COOKIE(aux_net->get_src_node(a)) = nullptr;
          else
            ARC_COOKIE(static_cast<Arc*>(ARC_COOKIE(a))) = a;
        }

      aux_stamp = {false, this->get_num_nodes(), this->get_num_arcs()};
      return aux_net;
    }
    catch (...)
    {
      // Clean up on failure, with the cookies of the nodes as they were
      if (aux_net != nullptr)
      {
        for (typename Aux_Net::Arc_Iterator it(*aux_net); it.has_curr(); it.next_ne())
          if (typename Aux_Net::Arc* a = it.get_curr(); a->get_info())
            NODE_COOKIE(static_cast<Node*>(ARC_COOKIE(a))) = NODE_COOKIE(aux_net->get_src_node(a));
        delete aux_net; // ~Array_Graph() frees without allocating
        aux_net = nullptr;
      }
      throw;
    }
  }

  /** @brief Update flow values from auxiliary network to this network.
   *
   * After running a maximum flow algorithm on the auxiliary network,
   * call this method to transfer the computed flow values back to
   * the original node-capacitated network.
   *
   * Updates:
   * - Node in_flow and out_flow from node-representing arcs
   * - Arc flow values from edge-representing arcs
   *
   * If the auxiliary network got a super source or a super sink, call its
   * unmake_super_nodes() first: their arcs map to nothing of this network.
   *
   * @throw std::domain_error if auxiliary network has not been computed,
   *        or if, after compute_aux_net(), a node or an arc was inserted
   *        in this network or removed from it, an arc was disconnected, or
   *        its nodes and arcs were exchanged through a reference to
   *        Net_Graph: the auxiliary network, which points to them, no
   *        longer maps to it. Nothing is written then.
   *
   * @note A capacity of a node or of an arc that changed after
   *       compute_aux_net() is not seen: free the auxiliary network and
   *       compute it again after one.
   */
  void update()
  {
    ah_domain_error_if(aux_net == nullptr)
      << "Auxiliary network has not been computed";

    ah_domain_error_if(aux_stamp.stale or aux_stamp.num_nodes != this->get_num_nodes()
                       or aux_stamp.num_arcs != this->get_num_arcs())
      << "The network changed after compute_aux_net(): free its auxiliary"
      << " network and compute it again";

    for (typename Aux_Net::Arc_Iterator it(*aux_net); it.has_curr(); it.next_ne())
    {
      typename Aux_Net::Arc* arc = it.get_curr();
      
      if (arc->get_info())  // This arc represents a node
      {
        Node* p = static_cast<Node*>(ARC_COOKIE(arc));
        p->in_flow = arc->flow;
        p->out_flow = arc->flow;
      }
      else  // This arc represents an original edge
      {
        Arc* a = static_cast<Arc*>(ARC_COOKIE(arc));
        a->flow = arc->flow;
      }
    }
  }

  /** @brief Free the auxiliary network.
   *
   * Releases all memory used by the auxiliary network, without
   * allocating. The cookies of the nodes and arcs, which
   * compute_aux_net() pointed to it, are left as they are.
   *
   * @throw std::domain_error if auxiliary network has not been computed.
   */
  void free_aux_net()
  {
    ah_domain_error_if(aux_net == nullptr)
      << "Auxiliary network has not been computed";

    delete aux_net;
    aux_net = nullptr;
  }

  /** @brief Get the total flow value of the network.
   *
   * Returns the value of the flow, the flow out of the sources, which
   * update() copied from the auxiliary network to the arcs.
   *
   * @return Total network flow value.
   * @throw std::domain_error if auxiliary network has not been computed.
   *
   * @note update() must be called first to transfer flow values.
   */
  [[nodiscard]] Flow_Type get_total_flow() const
  {
    ah_domain_error_if(aux_net == nullptr)
      << "Auxiliary network has not been computed";

    return this->flow_value();
  }

  /** @brief Check if all node capacity constraints are satisfied.
   *
   * Verifies that for each node, the flows of the arcs into it and of
   * those out of it, each sum, do not exceed its maximum capacity: for a
   * floating flow, by more than node_tolerance() of the capacity. A flow
   * or a capacity that is not a number, an infinite flow with a finite
   * capacity, or, for an integer flow, the negative flow of an arc, does
   * not satisfy it; the default capacity, the largest
   * number, is no limit, also for an infinite flow. The fields `in_flow`
   * and `out_flow` of the node, which update() and reset_flows() write, are
   * not read.
   * O(V + E).
   *
   * @return true if all node capacities are respected, false otherwise.
   */
  [[nodiscard]] bool check_node_capacities() const noexcept
  {
    for (Node_Iterator<Net_Cap_Graph> it(*this); it.has_curr(); it.next_ne())
      if (not flow_fits(it.get_curr()))
        return false;
    return true;
  }

  /** @brief Reset all flow values to zero.
   *
   * Resets flows in both arcs and nodes.
   */
  void reset_flows() noexcept
  {
    // Reset arc flows
    for (Arc_Iterator<Net_Cap_Graph> it(*this); it.has_curr(); it.next_ne())
      it.get_curr()->flow = Flow_Type{0};
    
    // Reset node flows  
    for (Node_Iterator<Net_Cap_Graph> it(*this); it.has_curr(); it.next_ne())
    {
      Node* p = it.get_curr();
      p->in_flow = Flow_Type{0};
      p->out_flow = Flow_Type{0};
    }
  }

  /** @brief Get the capacity of a node.
   *
   * @param node Pointer to the node.
   * @return The maximum capacity of the node.
   */
  [[nodiscard]] static Flow_Type get_node_cap(const Node* node) noexcept
  {
    return node->max_cap;
  }

  /** @brief Set the capacity of a node.
   *
   * @param node Pointer to the node.
   * @param cap New capacity value.
   * @throw std::domain_error if cap is negative.
   * @throw std::overflow_error if current flow, that of the fields
   *        `in_flow` and `out_flow` that update() writes, exceeds new
   *        capacity. The default capacity, the largest number, is no
   *        limit.
   */
  static void set_node_cap(Node* node, const Flow_Type& cap)
  {
    ah_domain_error_if(cap < Flow_Type{0})
      << "Node capacity cannot be negative";
    ah_overflow_error_if(node->in_flow > limit_of(cap) or node->out_flow > limit_of(cap))
      << "Current flow exceeds new capacity";
    node->max_cap = cap;
  }
};

} // end namespace Aleph

#endif // TPL_NETCAPGRAPH_H
