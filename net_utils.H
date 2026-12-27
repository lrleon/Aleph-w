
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


/** @file net_utils.H
 *  @brief Network flow utilities: generators, visualization, serialization.
 *
 *  This file provides utility functions for working with network flow graphs:
 *
 *  ## Network Generators
 *  - Random networks with various topologies
 *  - Grid networks (useful for benchmarking)
 *  - Bipartite matching networks
 *  - Layered networks
 *
 *  ## Visualization (DOT/GraphViz)
 *  - Export networks to DOT format
 *  - Show flow values and capacities
 *  - Highlight cuts and paths
 *
 *  ## Serialization
 *  - JSON export
 *  - DIMACS format support
 *
 *  ## Usage Example
 *
 *  ```cpp
 *  #include <net_utils.H>
 *  #include <tpl_maxflow.H>
 *
 *  // Generate a random network
 *  auto net = generate_random_network<Net_Graph<>>(100, 500, 1, 100);
 *
 *  // Solve max flow
 *  dinic_maximum_flow(net);
 *
 *  // Export to DOT for visualization
 *  export_network_to_dot(net, "network.dot");
 *
 *  // Export to JSON for persistence
 *  export_network_to_json(net, "network.json");
 *  ```
 *
 *  @see tpl_net.H Network flow structures
 *  @see tpl_maxflow.H Maximum flow algorithms
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef NET_UTILS_H
#define NET_UTILS_H

#include <cctype>
#include <charconv>
#include <limits>
#include <cmath>
#include <fstream>
#include <sstream>
#include <random>
#include <chrono>
#include <iomanip>
#include <locale>
#include <type_traits>
#include <utility>
#include <tpl_net.H>
#include <tpl_netcost.H>
#include <tpl_dynMapTree.H>
#include <tpl_array.H>
#include <tpl_dynSetTree.H>
#include <generate_graph.H>

namespace Aleph
{

//==============================================================================
// NETWORK GENERATORS
//==============================================================================

/** @brief Parameters for random network generation.
 *  @ingroup Networks
 */
struct NetworkGenParams
{
  size_t num_nodes = 10;           ///< Number of nodes
  size_t num_arcs = 20;            ///< Target number of arcs
  double min_capacity = 1.0;       ///< Minimum arc capacity
  double max_capacity = 100.0;     ///< Maximum arc capacity
  double min_cost = 0.0;           ///< Minimum arc cost (for cost networks)
  double max_cost = 10.0;          ///< Maximum arc cost
  bool ensure_connected = true;    ///< Ensure source can reach sink
  unsigned seed = 0;               ///< Random seed (0 = use time)
};

namespace net_utils_detail
{
/** @brief A random number of a type, between the bounds of a distribution.

    An integer is the one below the number drawn, or, if it falls below the
    interval, the first one of it: between 1.2 and 2.1, always 2 (it was 1).
    An interval without integers, as that between 1.2 and 1.8, gives the
    first one above it.

    An integer beyond its type is an error, as its conversion is not
    defined; but for `bool`, which is true for any number but 0.

    @tparam T Type of the number.
    @param[in,out] dist The distribution.
    @param[in,out] gen The generator of random numbers.
    @return The number.
    @throw std::domain_error if T is an integer and the number is beyond it.
*/
template <typename T>
T draw(std::uniform_real_distribution<double> &dist, std::mt19937 &gen)
{
  double x = dist(gen);
  if constexpr (std::numeric_limits<T>::is_integer)
    x = std::max(std::floor(x), std::ceil(dist.a()));
  if constexpr (std::is_integral_v<T> and not std::is_same_v<T, bool>)
    { // the greatest one, as 2^63 - 1, may not be a double; the next one is
      using Limits = std::numeric_limits<T>;
      ah_domain_error_unless(x >= static_cast<double>(Limits::min()) and x < std::ldexp(1.0, Limits::digits))
        << "generate_random_network: a capacity or a cost of " << x << " does not fit in its type";
    }
  return static_cast<T>(x);
}
} // namespace net_utils_detail

/** @brief Generate a random flow network.
 *
 *  Creates a network with random topology and capacities. Guarantees that
 *  the source can reach the sink if ensure_connected is true.
 *
 *  No arc enters the first node, which is a source, nor leaves the last
 *  one, which is a sink. They are the only ones if ensure_connected is
 *  true, as an arc goes from each node to the next one; else a node that
 *  no arc enters, or that none leaves, is another one, and
 *  make_super_source() and make_super_sink() join them. A network of one
 *  node has no arcs.
 *
 *  If the arcs of the network have a cost, as those of Net_Cost_Graph, each
 *  one takes a random cost between the bounds of params. With an integer
 *  type, the capacities and the costs are integers of their intervals; if
 *  an interval has none, as that between 1.2 and 1.8, all are the first one
 *  above it, 2.
 *
 *  @tparam Net Network type.
 *  @param params Generation parameters.
 *  @return Generated network, empty if it has no nodes.
 *  @throw std::domain_error if ensure_connected is true and the arcs are
 *         fewer than those that connect the nodes, one less than them, or
 *         if a capacity or a cost does not fit in its integer type.
 *  @note Before 7.11.2 a random arc could enter the source or leave the
 *        sink, and then the network had none: such an arc goes now the
 *        other way, and the rest of the network of a seed is the same. The
 *        costs were all 0, and an integer capacity could fall below the
 *        minimum, if it was not an integer.
 *
 *  @par Example
 *  ```cpp
 *  NetworkGenParams params;
 *  params.num_nodes = 50;
 *  params.num_arcs = 200;
 *  params.max_capacity = 1000;
 *
 *  auto net = generate_random_network<Net_Graph<>>(params);
 *  ```
 *
 *  @ingroup Networks
 */
template <class Net>
Net generate_random_network(const NetworkGenParams& params)
{
  using Node = typename Net::Node;
  using Flow_Type = typename Net::Flow_Type;

  Net net;
  if (params.num_nodes == 0)
    return net;
  ah_domain_error_if(params.ensure_connected and params.num_arcs < params.num_nodes - 1)
    << "generate_random_network: " << params.num_arcs << " arcs do not connect "
    << params.num_nodes << " nodes";

  // Initialize RNG
  unsigned seed = params.seed;
  if (seed == 0)
    seed = static_cast<unsigned>(
        std::chrono::system_clock::now().time_since_epoch().count());

  std::mt19937 gen(seed);
  std::uniform_real_distribution<double> cap_dist(params.min_capacity,
                                                   params.max_capacity);
  std::uniform_int_distribution<size_t> node_dist(0, params.num_nodes - 1);

  // Insert an arc with a random capacity and, if its type has one, a
  // random cost. The costs come from a generator of their own, so that the
  // capacities and the ends of the arcs of a seed do not depend on them
  std::seed_seq cost_seed{seed, 1u};
  std::mt19937 cost_gen(cost_seed);
  auto insert_random_arc = [&](Node *p, Node *q)
    {
      const Flow_Type cap = net_utils_detail::draw<Flow_Type>(cap_dist, gen);
      typename Net::Arc *arc = nullptr;
      if constexpr (requires { net.insert_arc(p, q, cap); })
        arc = net.insert_arc(p, q, cap);
      else // as a network with costs, which takes the capacity and the cost
        {
          arc = net.insert_arc(p, q);
          net.set_cap(arc, cap);
        }
      if constexpr (requires { arc->cost; })
        {
          std::uniform_real_distribution<double> cost_dist(params.min_cost, params.max_cost);
          arc->cost = net_utils_detail::draw<std::remove_cvref_t<decltype(arc->cost)>>(cost_dist, cost_gen);
        }
    };

  // Create nodes
  std::vector<Node*> nodes(params.num_nodes);
  for (size_t i = 0; i < params.num_nodes; ++i)
    nodes[i] = net.insert_node();

  if (params.num_nodes < 2)
    return net;  // any arc would be a loop

  // Set source and sink
  // Sources and sinks are detected automatically by Net_Graph
  // based on which nodes have no incoming/outgoing arcs

  // Ensure connectivity: create a path from source to sink
  if (params.ensure_connected)
    {
      for (size_t i = 0; i < params.num_nodes - 1; ++i)
        insert_random_arc(nodes[i], nodes[i + 1]);
    }

  // Add random arcs
  size_t arcs_to_add = params.num_arcs;
  if (params.ensure_connected)
    arcs_to_add -= (params.num_nodes - 1);

  for (size_t i = 0; i < arcs_to_add; ++i)
    {
      size_t src = node_dist(gen);
      size_t tgt = node_dist(gen);

      // Avoid self-loops
      if (src == tgt)
        {
          tgt = (tgt + 1) % params.num_nodes;
        }

      // The first node is the source, and the last one, the sink
      if (tgt == 0 or src == params.num_nodes - 1)
        std::swap(src, tgt);

      insert_random_arc(nodes[src], nodes[tgt]);
    }

  return net;
}

/** @brief Generate a random flow network (convenience overload).
 *
 *  @tparam Net Network type.
 *  @param num_nodes Number of nodes.
 *  @param num_arcs Number of arcs.
 *  @param min_cap Minimum capacity.
 *  @param max_cap Maximum capacity.
 *  @param seed Random seed (0 = use time).
 *  @return Generated network.
 *
 *  @ingroup Networks
 */
template <class Net>
Net generate_random_network(size_t num_nodes, size_t num_arcs,
                            double min_cap = 1.0, double max_cap = 100.0,
                            unsigned seed = 0)
{
  NetworkGenParams params;
  params.num_nodes = num_nodes;
  params.num_arcs = num_arcs;
  params.min_capacity = min_cap;
  params.max_capacity = max_cap;
  params.seed = seed;
  return generate_random_network<Net>(params);
}

/** @brief Generate a grid network.
 *
 *  Creates a rows × cols grid with arcs connecting adjacent nodes.
 *  Source is top-left (0,0), sink is bottom-right (rows-1, cols-1).
 *
 *  Grid networks are useful for benchmarking because they have
 *  predictable structure and many augmenting paths.
 *
 *  @tparam Net Network type.
 *  @param rows Number of rows.
 *  @param cols Number of columns.
 *  @param capacity Capacity for all arcs.
 *  @param bidirectional If true, create arcs in both directions, but none
 *         into the source nor out of the sink.
 *  @return Generated grid network, empty if it has no rows or no columns.
 *  @note Before 7.11.2 a grid in both directions had arcs into the source
 *        and out of the sink, and so it had neither.
 *
 *  @par Example
 *  ```cpp
 *  auto net = generate_grid_network<Net_Graph<>>(10, 10, 100.0);
 *  // Creates 100-node grid with 356 arcs
 *  ```
 *
 *  @ingroup Networks
 */
template <class Net>
Net generate_grid_network(size_t rows, size_t cols,
                          typename Net::Flow_Type capacity,
                          bool bidirectional = true)
{
  using Node = typename Net::Node;

  Net net;
  if (rows == 0 or cols == 0)
    return net;
  std::vector<std::vector<Node*>> nodes(rows, std::vector<Node*>(cols));

  // Create nodes
  for (size_t i = 0; i < rows; ++i)
    for (size_t j = 0; j < cols; ++j)
      nodes[i][j] = net.insert_node();

  // From p to q, which is to its right or below it, and back
  const Node *source = nodes[0][0], *sink = nodes[rows - 1][cols - 1];
  auto connect = [&](Node *p, Node *q)
    {
      net.insert_arc(p, q, capacity);
      if (bidirectional and p != source and q != sink)
        net.insert_arc(q, p, capacity);
    };

  // Create horizontal arcs
  for (size_t i = 0; i < rows; ++i)
    for (size_t j = 0; j < cols - 1; ++j)
      connect(nodes[i][j], nodes[i][j + 1]);

  // Create vertical arcs
  for (size_t i = 0; i < rows - 1; ++i)
    for (size_t j = 0; j < cols; ++j)
      connect(nodes[i][j], nodes[i + 1][j]);

  // Source (top-left) and sink (bottom-right) are detected automatically
  // since nodes[0][0] has no incoming arcs and nodes[rows-1][cols-1] has no outgoing arcs

  return net;
}

/** @brief Generate a bipartite network for matching.
 *
 *  Creates a bipartite graph with:
 *  - A super-source connected to all left nodes
 *  - A super-sink connected from all right nodes
 *  - Random arcs between left and right nodes
 *  - An arc of capacity 0 from each left node without edges to the
 *    super-sink, and from the super-source to each right one without
 *    edges, so that there is no other source nor sink; and, without left
 *    nor right nodes, one from the super-source to the super-sink
 *
 *  Useful for testing maximum bipartite matching.
 *
 *  @tparam Net Network type.
 *  @param left_size Number of nodes on left side.
 *  @param right_size Number of nodes on right side.
 *  @param edge_prob Probability of edge between left-right pair.
 *  @param seed Random seed.
 *  @return Bipartite network ready for max-flow = max matching.
 *
 *  @ingroup Networks
 */
template <class Net>
Net generate_bipartite_network(size_t left_size, size_t right_size,
                                double edge_prob = 0.5,
                                unsigned seed = 0)
{
  using Node = typename Net::Node;
  using Flow_Type = typename Net::Flow_Type;

  Net net;

  if (seed == 0)
    seed = static_cast<unsigned>(
        std::chrono::system_clock::now().time_since_epoch().count());

  std::mt19937 gen(seed);
  std::uniform_real_distribution<double> prob_dist(0.0, 1.0);

  // Create source and sink
  Node* source = net.insert_node();
  Node* sink = net.insert_node();

  // Create left nodes
  std::vector<Node*> left_nodes(left_size);
  for (size_t i = 0; i < left_size; ++i)
    {
      left_nodes[i] = net.insert_node();
      net.insert_arc(source, left_nodes[i], Flow_Type{1});
    }

  // Create right nodes
  std::vector<Node*> right_nodes(right_size);
  for (size_t i = 0; i < right_size; ++i)
    {
      right_nodes[i] = net.insert_node();
      net.insert_arc(right_nodes[i], sink, Flow_Type{1});
    }

  // Create random edges between left and right. A node without them would
  // be another source or another sink
  Array<bool> reached(right_size, false);
  for (size_t i = 0; i < left_size; ++i)
    {
      bool linked = false;
      for (size_t j = 0; j < right_size; ++j)
        if (prob_dist(gen) < edge_prob)
          {
            net.insert_arc(left_nodes[i], right_nodes[j], Flow_Type{1});
            linked = reached(j) = true;
          }
      if (not linked)
        net.insert_arc(left_nodes[i], sink, Flow_Type{0});
    }
  for (size_t j = 0; j < right_size; ++j)
    if (not reached(j))
      net.insert_arc(source, right_nodes[j], Flow_Type{0});
  if (left_size == 0 and right_size == 0)
    net.insert_arc(source, sink, Flow_Type{0});

  // Source and sink are detected automatically

  return net;
}

/** @brief Generate a layered network.
 *
 *  Creates a network with multiple layers, where each node in layer i
 *  is connected to some nodes in layer i+1.
 *
 *  After the draw, a node of a layer that has no arc to the next one gets
 *  one, and one of a layer but the first that has none from the previous one
 *  gets one too: with `edge_prob` 0 there are arcs, and a pair
 *  is joined with a probability above `edge_prob`. Only the first layer and
 *  the last one may be empty: there is nothing to join next to them.
 *
 *  @tparam Net Network type.
 *  @param layer_sizes Vector of sizes for each layer.
 *  @param capacity Arc capacity.
 *  @param edge_prob Probability that the draw joins each pair of nodes of
 *         adjacent layers, before the arcs that are always there.
 *  @param seed Random seed.
 *  @return Layered network.
 *  @throw std::invalid_argument If a layer between the first and the last is
 *         empty.
 *
 *  @ingroup Networks
 */
template <class Net>
Net generate_layered_network(const std::vector<size_t>& layer_sizes,
                              typename Net::Flow_Type capacity,
                              double edge_prob = 0.5,
                              unsigned seed = 0)
{
  using Node = typename Net::Node;

  Net net;

  if (layer_sizes.size() < 2)
    return net;

  for (size_t l = 1; l + 1 < layer_sizes.size(); ++l)
    ah_invalid_argument_if(layer_sizes[l] == 0)
      << "Intermediate layers must be non-empty";


  if (seed == 0)
    seed = static_cast<unsigned>(
        std::chrono::system_clock::now().time_since_epoch().count());

  std::mt19937 gen(seed);
  std::uniform_real_distribution<double> prob_dist(0.0, 1.0);

  // Create nodes for each layer
  std::vector<std::vector<Node*>> layers(layer_sizes.size());
  for (size_t l = 0; l < layer_sizes.size(); ++l)
    {
      layers[l].resize(layer_sizes[l]);
      for (size_t i = 0; i < layer_sizes[l]; ++i)
        layers[l][i] = net.insert_node();
    }

  // Connect adjacent layers
  for (size_t l = 0; l < layer_sizes.size() - 1; ++l)
    {
      // Track which nodes in layer l+1 received at least one incoming arc
      // so we can guarantee no intermediate node has in-degree 0 (which
      // would make it an extra source and break is_single_source()).
      std::vector<bool> reached(layers[l+1].size(), false);

      for (size_t i = 0; i < layers[l].size(); ++i)
        {
          bool connected = false;
          for (size_t j = 0; j < layers[l+1].size(); ++j)
            if (prob_dist(gen) < edge_prob)
              {
                net.insert_arc(layers[l][i], layers[l+1][j], capacity);
                connected = true;
                reached[j] = true;
              }

          // Ensure every node in layer l has at least one outgoing arc
          if (not connected and not layers[l+1].empty())
            {
              size_t j = gen() % layers[l+1].size();
              net.insert_arc(layers[l][i], layers[l+1][j], capacity);
              reached[j] = true;
            }
        }

      // Ensure every node in layer l+1 has at least one incoming arc;
      // otherwise it would be an extra source and fail is_single_source().
      if (not layers[l].empty())
        for (size_t j = 0; j < layers[l+1].size(); ++j)
          if (not reached[j])
            {
              size_t i = gen() % layers[l].size();
              net.insert_arc(layers[l][i], layers[l+1][j], capacity);
            }
    }

  // Source and sink are detected automatically

  return net;
}


//==============================================================================
// DOT/GRAPHVIZ EXPORT
//==============================================================================

/** @brief Options for DOT export.
 *  @ingroup Networks
 */
struct DotExportOptions
{
  bool show_flow = true;           ///< Show flow values on arcs
  bool show_capacity = true;       ///< Show capacity values on arcs
  bool show_cost = false;          ///< Show cost values (for cost networks; the others have none)
  bool highlight_saturated = true; ///< Highlight saturated arcs
  bool highlight_empty = false;    ///< Highlight empty arcs
  bool use_colors = true;          ///< Use colors for flow visualization
  std::string graph_name = "Network";
  std::string source_color = "green";
  std::string sink_color = "red";
  std::string saturated_color = "blue";
  std::string empty_color = "gray";
};

namespace net_utils_detail
{
  /** @brief Writes a file with a function, and checks that all of it went out.

      @param[in] filename The name of the file.
      @param[in] write Writes to the stream that it takes.
      @throw std::runtime_error if the file cannot be opened or written.
  */
  template <class Write>
  void write_file(const std::string & filename, Write write)
  {
    std::ofstream out(filename);
    ah_runtime_error_if(not out) << "Cannot open file to write: " << filename;
    write(out);
    out.close(); // a full disk may be seen only here
    ah_runtime_error_if(not out) << "Cannot write the whole file: " << filename;
  }

  /** @brief Writes a name or a color in DOT, between quotes if DOT needs
      them. One that comes with its quotes stays as it is.

      @param[in,out] out The stream.
      @param[in] text The name or the color.
      @return The stream.
  */
  inline std::ostream & write_dot_text(std::ostream & out, const std::string & text)
  {
    if (text.size() > 1 and text.front() == '"' and text.back() == '"')
      return out << text;

    return write_dot_id(out, text);
  }

  /** @brief Writes a flow, a capacity or a cost in a label. One of a char is
      a number too.

      @param[in,out] out The stream.
      @param[in] x The number.
  */
  template <typename T>
  void write_dot_number(std::ostream & out, T && x)
  {
    using Number = std::remove_cvref_t<T>;
    if constexpr (std::is_integral_v<Number> and sizeof(Number) == 1)
      out << int(x);
    else
      out << x;
  }

  /** @brief Writes a network in DOT.

      @param[in,out] out The stream, which gets the classic locale.
      @param[in] net The network.
      @param[in] options What to show, and how.
  */
  template <class Net>
  void write_dot(std::ostream & out, const Net & net, const DotExportOptions & options)
  {
    using Node = typename Net::Node;

    out.imbue(std::locale::classic());  // not the numbers of the global locale

    // Build node ID map
    DynMapTree<Node*, size_t> node_ids;
    size_t id = 0;
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      node_ids[it.get_curr()] = id++;

    out << "digraph ";
    if (not options.graph_name.empty())
      write_dot_text(out, options.graph_name) << ' ';
    out << "{\n";
    out << "  rankdir=LR;\n";
    out << "  node [shape=circle];\n";

    // Export nodes
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      {
        Node* p = it.get_curr();
        out << "  " << node_ids[p];

        std::string color;
        if (net.is_single_source() and p == net.get_source())
          color = options.source_color;
        else if (net.is_single_sink() and p == net.get_sink())
          color = options.sink_color;

        if (not color.empty() and options.use_colors)
          write_dot_text(out << " [style=filled, fillcolor=", color) << "]";

        out << ";\n";
      }

    // Export arcs
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      {
        auto arc = it.get_curr();
        Node* src = net.get_src_node(arc);
        Node* tgt = net.get_tgt_node(arc);

        out << "  " << node_ids[src] << " -> " << node_ids[tgt];

        // Build label
        std::ostringstream label;
        label.imbue(out.getloc());
        if (options.show_flow)
          write_dot_number(label, arc->flow);
        if (options.show_flow and options.show_capacity)
          label << "/";
        if (options.show_capacity)
          write_dot_number(label, arc->cap);
        if constexpr (requires { arc->cost; })
          if (options.show_cost)
            {
              if (options.show_flow or options.show_capacity)
                label << " ";
              write_dot_number(label << "cost=", arc->cost);
            }

        // Build style
        std::string color;
        if (options.use_colors)
          {
            if (options.highlight_saturated and arc->flow == arc->cap)
              color = options.saturated_color;
            else if (options.highlight_empty and arc->flow == 0)
              color = options.empty_color;
          }

        out << " [";
        if (not label.str().empty())
          out << "label=\"" << label.str() << '"';
        if (not color.empty())
          {
            if (not label.str().empty())
              out << ", ";
            write_dot_text(out << "color=", color);
          }
        out << "];\n";
      }

    out << "}\n";
  }
} // namespace net_utils_detail

/** @brief Export network to DOT format for GraphViz visualization.
 *
 *  Creates a DOT file that can be rendered with GraphViz tools (dot, neato, etc.)
 *  to visualize the network structure and flow.
 *
 *  @tparam Net Network type.
 *  @param net Network to export.
 *  @param filename Output filename (should end with .dot).
 *  @param options Export options.
 *
 *  @throw std::runtime_error if the file cannot be opened or written.
 *         Before 7.11.2 nothing said that the network was not saved.
 *
 *  @note The name of the graph and the colors go between quotes if DOT
 *        needs them, as `Red de Cali` or `#ff0000`, unless they have them
 *        already. The cost of an arc, with `show_cost`, goes after the
 *        flow and the capacity, as in `5/8 cost=17`.
 *
 *  @par Example
 *  ```cpp
 *  Net_Graph<> net;
 *  // ... build and solve network ...
 *  export_network_to_dot(net, "flow.dot");
 *  // Then run: dot -Tpng flow.dot -o flow.png
 *  ```
 *
 *  @ingroup Networks
 */
template <class Net>
void export_network_to_dot(const Net& net, const std::string& filename,
                           const DotExportOptions& options = DotExportOptions())
{
  net_utils_detail::write_file(filename, [&] (std::ostream & out)
    { net_utils_detail::write_dot(out, net, options); });
}

/** @brief Generate DOT string for network (instead of file).
 *
 *  @tparam Net Network type.
 *  @param net Network to export.
 *  @param options Export options.
 *  @return DOT format string.
 *
 *  @ingroup Networks
 */
template <class Net>
std::string network_to_dot_string(const Net& net,
                                   const DotExportOptions& options = DotExportOptions())
{
  std::ostringstream out;
  net_utils_detail::write_dot(out, net, options);
  return out.str();
}


//==============================================================================
// JSON SERIALIZATION
//==============================================================================

namespace net_utils_detail
{
  /// Writes a capacity or a flow in JSON, whose numbers are finite: null
  /// stands for an infinite one, and for NaN. One of a char is a number too,
  /// and a floating one has the digits that it needs to be read back as it was
  template <typename T>
  void write_json_number(std::ostream & out, T && x)
  {
    using Number = std::remove_cvref_t<T>;
    if constexpr (std::is_floating_point_v<Number>)
      {
        if (not std::isfinite(x))
          {
            out << "null";
            return;
          }
        out.precision(std::numeric_limits<Number>::max_digits10);
      }
    if constexpr (std::is_integral_v<Number> and sizeof(Number) == 1)
      out << int(x);
    else
      out << x;
  }

  /** @brief Writes a network in JSON.

      @param[in,out] out The stream, which gets the classic locale.
      @param[in] net The network.
  */
  template <class Net>
  void write_json(std::ostream & out, const Net & net)
  {
    using Node = typename Net::Node;

    out.imbue(std::locale::classic());  // not the numbers of the global locale

    // Build node ID map
    DynMapTree<Node*, size_t> node_ids;
    size_t id = 0;
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      node_ids[it.get_curr()] = id++;

    out << "{\n";

    // Nodes
    out << "  \"num_nodes\": " << net.vsize() << ",\n";
    out << "  \"num_arcs\": " << net.esize() << ",\n";

    // Source and sink
    if (net.is_single_source())
      out << "  \"source\": " << node_ids[net.get_source()] << ",\n";
    if (net.is_single_sink())
      out << "  \"sink\": " << node_ids[net.get_sink()] << ",\n";

    // Arcs
    out << "  \"arcs\": [\n";
    bool first = true;
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      {
        if (not first)
          out << ",\n";
        first = false;

        auto arc = it.get_curr();
        out << "    {"
            << "\"src\": " << node_ids[net.get_src_node(arc)] << ", "
            << "\"tgt\": " << node_ids[net.get_tgt_node(arc)] << ", "
            << "\"cap\": ";
        write_json_number(out, arc->cap);
        out << ", \"flow\": ";
        write_json_number(out, arc->flow);
        out << "}";
      }
    out << "\n  ]\n";
    out << "}\n";
  }
} // namespace net_utils_detail

/** @brief Export network to JSON format.
 *
 *  Creates a JSON file with network structure including:
 *  - Number of nodes, whose IDs go from 0 on, and of arcs
 *  - Arc list with source, target, capacity, flow
 *  - Source and sink information
 *
 *  @tparam Net Network type.
 *  @param net Network to export.
 *  @param filename Output filename (should end with .json).
 *
 *  @par JSON Format
 *  ```json
 *  {
 *    "num_nodes": 4,
 *    "num_arcs": 5,
 *    "source": 0,
 *    "sink": 3,
 *    "arcs": [
 *      {"src": 0, "tgt": 1, "cap": 10, "flow": 5},
 *      ...
 *    ]
 *  }
 *  ```
 *
 *  An infinite capacity or flow is `null`, since JSON has no infinite
 *  number. Before 7.11.2 it was `inf`, which no reader of JSON takes.
 *
 *  A floating capacity or flow has the digits that it needs to be read
 *  back as it was. Before 7.11.2 it had six, and 1234567 was 1234570.
 *
 *  `source` is there only if the network has a single source, and `sink`,
 *  a single sink.
 *
 *  @throw std::runtime_error if the file cannot be opened or written.
 *         Before 7.11.2 nothing said that the network was not saved.
 *
 *  @ingroup Networks
 */
template <class Net>
void export_network_to_json(const Net& net, const std::string& filename)
{
  net_utils_detail::write_file(filename, [&] (std::ostream & out)
    { net_utils_detail::write_json(out, net); });
}

/** @brief Export network to JSON string.
 *
 *  @tparam Net Network type.
 *  @param net Network to export.
 *  @return JSON string.
 *
 *  @ingroup Networks
 */
template <class Net>
std::string network_to_json_string(const Net& net)
{
  std::ostringstream out;
  net_utils_detail::write_json(out, net);
  return out.str();
}


//==============================================================================
// DIMACS FORMAT
//==============================================================================

/** @brief Export network to DIMACS max-flow format.
 *
 *  DIMACS is a standard benchmark format for network flow problems.
 *  Many benchmark instances are available in this format.
 *
 *  @tparam Net Network type.
 *  @param net Network to export.
 *  @param filename Output filename.
 *
 *  @par DIMACS Format
 *  ```
 *  c Comment line
 *  p max <nodes> <arcs>
 *  n <source_id> s
 *  n <sink_id> t
 *  a <src> <tgt> <cap>
 *  ...
 *  ```
 *
 *  The capacities are integers: a floating one goes without its fraction.
 *  The source and the sink go if there is a single one of each kind and it
 *  has arcs: a node without them is both.
 *
 *  @throw std::runtime_error if a floating capacity is infinite, NaN or
 *         does not fit in a long long; then no file is written. Before
 *         7.11.2 another number was. Also if the file cannot be opened or
 *         written, of which nothing told before.
 *  @note Before 7.11.2 a capacity from 2^63 on of an unsigned flow was
 *        written as a negative number.
 *
 *  @ingroup Networks
 */
template <class Net>
void export_network_to_dimacs(const Net& net, const std::string& filename)
{
  using Node = typename Net::Node;
  using Flow_Type = typename Net::Flow_Type;

  if constexpr (std::is_floating_point_v<Flow_Type>)
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      ah_runtime_error_if(not (std::abs(it.get_curr_ne()->cap) < 0x1p63))
        << filename << ": DIMACS has no number for a capacity of " << it.get_curr_ne()->cap;

  net_utils_detail::write_file(filename, [&] (std::ostream & out)
    {
      out.imbue(std::locale::classic());  // not the numbers of the global locale

      // Build node ID map (1-based for DIMACS)
      DynMapTree<Node*, size_t> node_ids;
      size_t id = 1;  // DIMACS is 1-indexed
      for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        node_ids[it.get_curr()] = id++;

      // Header
      out << "c Network exported from Aleph-w\n";
      out << "p max " << net.vsize() << " " << net.esize() << "\n";

      // Source and sink. A node without arcs is both, which no line can say:
      // the import takes it as such without one
      if (net.is_single_source() and not net.is_sink(net.get_source()))
        out << "n " << node_ids[net.get_source()] << " s\n";
      if (net.is_single_sink() and not net.is_source(net.get_sink()))
        out << "n " << node_ids[net.get_sink()] << " t\n";

      // Arcs
      for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        {
          auto arc = it.get_curr();
          out << "a " << node_ids[net.get_src_node(arc)] << " "
              << node_ids[net.get_tgt_node(arc)] << " ";
          // one of an unsigned type may be above those of long long
          if constexpr (std::is_integral_v<Flow_Type> and sizeof(Flow_Type) <= sizeof(long long))
            out << +arc->cap << "\n";
          else
            out << static_cast<long long>(arc->cap) << "\n";
        }
    });
}

namespace net_utils_detail
{
  /** @brief Reads a number of a line of a DIMACS file: a whole field, between
      blanks, and an integer that its type has. `2+7`, `5x` and, for an
      unsigned type, `-3`, are none.

      @tparam Number An integer type.
      @param[in,out] fields The rest of the line.
      @param[out] number The number.
      @return Whether there is one.
  */
  template <typename Number>
  bool read_dimacs_number(std::istream & fields, Number & number)
  {
    std::string text;
    if (not (fields >> text))
      return false;

    // from_chars() takes no `+`
    const char * const begin = text.data() + (text.size() > 1 and text[0] == '+' and text[1] != '-');
    const char * const end = text.data() + text.size();
    const auto read = std::from_chars(begin, end, number);
    return read.ec == std::errc{} and read.ptr == end;
  }

  /** @brief The capacity that a DIMACS file gives to an arc, an integer, in
      the type of the flow.

      @tparam Flow_Type The type of the flow.
      @param[in,out] fields The rest of the line of the arc.
      @param[out] cap The capacity.
      @return Whether there is one, it is not negative, and the type has it
              exactly: a double has no 2^53 + 1, nor an int 2^31. A floating
              type takes them below 2^63.
  */
  template <typename Flow_Type>
  bool read_dimacs_capacity(std::istream & fields, Flow_Type & cap)
  {
    // An unsigned flow of 64 bits has more than long long
    using Read = std::conditional_t<std::is_unsigned_v<Flow_Type>, unsigned long long, long long>;
    Read number = 0;
    if (not read_dimacs_number(fields, number) or std::cmp_less(number, 0))
      return false;

    cap = static_cast<Flow_Type>(number);
    if constexpr (std::is_floating_point_v<Flow_Type>)
      // 2^63 - 1 can become 2^63, which is not a long long any more
      return cap < Flow_Type(0x1p63) and static_cast<Read>(cap) == number;
    else if constexpr (std::is_integral_v<Flow_Type>)
      return static_cast<Read>(cap) == number;
    else
      return true;
  }

  /** @brief Whether nothing but blanks is left in a line.

      @param[in,out] fields The rest of the line.
  */
  inline bool is_end_of_line(std::istream & fields)
  {
    return fields.eof() or (fields >> std::ws).eof();
  }

  /** @brief Checks that a network has the sources, or the sinks, that its
      file gives, if it gives any.

      A network takes as sources the nodes without arcs into them, and as
      sinks those without arcs out of them: it has no way to take others. A
      node without arcs is both, and carries no flow: it does not count.

      @param[in] net The network.
      @param[in] nodes Its nodes: that numbered i is nodes(i - 1).
      @param[in] given The nodes that the file gives.
      @param[in] sources Whether they are the sources, and not the sinks.
      @param[in] filename The name of the file, for the message.
      @throw std::runtime_error if they are not those of the network.
  */
  template <class Net>
  void check_dimacs_terminals(const Net & net, const Array<typename Net::Node *> & nodes,
                              const DynSetTree<typename Net::Node *> & given,
                              const bool sources, const std::string & filename)
  {
    if (given.is_empty())
      return;

    const char * what = sources ? "source" : "sink";
    for (size_t i = 0; i < nodes.size(); ++i)
      {
        const bool is_source = net.is_source(nodes(i)), is_sink = net.is_sink(nodes(i));
        if (is_source and is_sink)
          continue; // it has no arcs

        const bool is_one = sources ? is_source : is_sink;
        ah_runtime_error_if(is_one != given.contains(nodes(i)))
          << filename << ": node " << i + 1 << (is_one ? " is not given as a " : " is given as a ")
          << what << ", but by its arcs the network " << (is_one ? "takes it as one" : "cannot take it as one");
      }
  }
} // namespace net_utils_detail

/** @brief Import network from DIMACS max-flow format.
 *
 *  The sources of a network are its nodes without arcs into them, and its
 *  sinks, those without arcs out of them. If the file gives a source with
 *  arcs into it, or leaves out another node that would be a source, the
 *  maximum flow of the network would not be that of the file, which is
 *  rejected; so with the sink. A file that gives none loads.
 *
 *  @tparam Net Network type.
 *  @param filename Input filename.
 *  @return Imported network.
 *
 *  @throw std::runtime_error If file cannot be opened, read or parsed: a
 *         line whose fields cannot be read, or with more fields, no
 *         problem line, a second one, or one of a problem that is not
 *         `max`, a node or arc line before the problem line, a node number
 *         outside [1, n], other than m arcs, a capacity that is no integer,
 *         that is negative or that the type of the flow does not have
 *         exactly, one from 2^63 on in a floating type, a source or a sink
 *         that the network cannot take as such, or a node that is both.
 *
 *  @note Before 7.11.2 a file that was cut, or of a problem `min`, gave the
 *        network of what was read, the source and the sink of the file were
 *        ignored, a capacity that did not fit in the type of the flow was
 *        cut down to its bits, `2.5` was 2, and the numbers followed the
 *        global locale.
 *
 *  @ingroup Networks
 */
template <class Net>
Net import_network_from_dimacs(const std::string& filename)
{
  using Node = typename Net::Node;
  using Flow_Type = typename Net::Flow_Type;

  std::ifstream in(filename);
  ah_runtime_error_if(not in) << "Cannot open file: " << filename;

  // The node numbered i is nodes(i - 1). Every read and every number is
  // checked: a malformed line left its fields unset, and a number out of
  // range indexed past the nodes
  Net net;
  Array<Node *> nodes;
  DynSetTree<Node *> sources, sinks; // those that the file gives
  bool has_problem = false;
  size_t num_arcs = 0;
  size_t line_number = 0;
  auto node_of = [&](const size_t id)
  {
    ah_runtime_error_if(id == 0 or id > nodes.size())
      << filename << ":" << line_number << ": node " << id
      << " is not in [1, " << nodes.size() << "]";
    return nodes(id - 1);
  };

  std::string line;
  std::istringstream iss;
  while (std::getline(in, line))
    {
      ++line_number;
      iss.clear();
      iss.str(line);
      std::string first;
      if (not (iss >> first) or first[0] == 'c')  // a blank line or a comment
        continue;

      const char type = first[0];
      ah_runtime_error_if(first.size() > 1 and (type == 'p' or type == 'n' or type == 'a'))
        << filename << ":" << line_number << ": no kind of line is '" << first << "'";

      if (type == 'p')
        {
          std::string problem;
          size_t n = 0;
          ah_runtime_error_if(has_problem)
            << filename << ":" << line_number << ": a second problem line";
          ah_runtime_error_if(not (iss >> problem)
                              or not net_utils_detail::read_dimacs_number(iss, n)
                              or not net_utils_detail::read_dimacs_number(iss, num_arcs)
                              or not net_utils_detail::is_end_of_line(iss))
            << filename << ":" << line_number << ": malformed problem line";
          ah_runtime_error_if(problem != "max")
            << filename << ":" << line_number << ": the problem is '" << problem << "', not 'max'";
          nodes.reserve(n);
          for (size_t i = 0; i < n; ++i)
            nodes.append(net.insert_node());
          has_problem = true;
        }
      else if (type == 'n' or type == 'a')
        {
          ah_runtime_error_if(not has_problem)
            << filename << ":" << line_number << ": a '" << type
            << "' line before the problem line";
          if (type == 'n')
            {
              size_t id = 0;
              std::string designator;
              ah_runtime_error_if(not net_utils_detail::read_dimacs_number(iss, id)
                                  or not (iss >> designator)
                                  or (designator != "s" and designator != "t")
                                  or not net_utils_detail::is_end_of_line(iss))
                << filename << ":" << line_number << ": malformed node line";
              const bool is_source = designator == "s";
              ah_runtime_error_if((is_source ? sinks : sources).contains(node_of(id)))
                << filename << ":" << line_number << ": node " << id << " is given as a source and as a sink";
              (is_source ? sources : sinks).insert(node_of(id));
            }
          else
            {
              size_t src = 0, tgt = 0;
              ah_runtime_error_if(not net_utils_detail::read_dimacs_number(iss, src)
                                  or not net_utils_detail::read_dimacs_number(iss, tgt))
                << filename << ":" << line_number << ": malformed arc line";
              Flow_Type cap = static_cast<Flow_Type>(0);
              ah_runtime_error_if(not net_utils_detail::read_dimacs_capacity(iss, cap)
                                  or not net_utils_detail::is_end_of_line(iss))
                << filename << ":" << line_number
                << ": the capacity is no integer from 0 on that the type of the flow has: " << line;
              net.insert_arc(node_of(src), node_of(tgt), cap);
            }
        }
    }

  ah_runtime_error_if(in.bad()) << "Cannot read the whole file: " << filename;
  ah_runtime_error_if(not has_problem) << filename << ": there is no problem line";
  ah_runtime_error_if(net.esize() != num_arcs)
    << filename << ": it has " << net.esize() << " arcs, and its problem line says " << num_arcs;
  net_utils_detail::check_dimacs_terminals(net, nodes, sources, true, filename);
  net_utils_detail::check_dimacs_terminals(net, nodes, sinks, false, filename);

  return net;
}


//==============================================================================
// BENCHMARKING UTILITIES
//==============================================================================

/** @brief Result of running a max-flow algorithm.
 *  @ingroup Networks
 */
template <typename Flow_Type>
struct MaxFlowBenchmarkResult
{
  Flow_Type flow_value{0};
  double elapsed_ms{0};
  std::string algorithm_name;
};

/** @brief Run and time a max-flow algorithm.
 *
 *  @tparam Net Network type.
 *  @tparam Algo Algorithm functor type.
 *  @param net Network (will be modified).
 *  @param algo Algorithm functor.
 *  @param name Algorithm name for reporting.
 *  @return Benchmark result.
 *
 *  @ingroup Networks
 */
template <class Net, class Algo>
MaxFlowBenchmarkResult<typename Net::Flow_Type>
benchmark_maxflow(Net& net, Algo algo, const std::string& name)
{
  MaxFlowBenchmarkResult<typename Net::Flow_Type> result;
  result.algorithm_name = name;

  auto start = std::chrono::high_resolution_clock::now();
  result.flow_value = algo(net);
  auto end = std::chrono::high_resolution_clock::now();

  result.elapsed_ms = std::chrono::duration<double, std::milli>(
      end - start).count();

  return result;
}

/** @brief Print benchmark results.
 *  @ingroup Networks
 */
template <typename Flow_Type>
void print_benchmark_results(
    const std::vector<MaxFlowBenchmarkResult<Flow_Type>>& results)
{
  std::cout << "\n=== Max-Flow Algorithm Benchmark ===\n";
  std::cout << std::left << std::setw(25) << "Algorithm"
            << std::setw(15) << "Flow"
            << std::setw(15) << "Time (ms)" << "\n";
  std::cout << std::string(55, '-') << "\n";

  for (const auto& r : results)
    std::cout << std::left << std::setw(25) << r.algorithm_name
              << std::setw(15) << r.flow_value
              << std::setw(15) << std::fixed << std::setprecision(3)
              << r.elapsed_ms << "\n";
}

} // namespace Aleph

#endif // NET_UTILS_H
