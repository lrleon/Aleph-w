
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


/** @file tpl_kgraph.H
 *  @brief K-connected graph structures and connectivity algorithms.
 *
 *  @par Example: Computing edge connectivity
 *  @code
 *  using GT = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
 *  GT network;
 *  
 *  // Create nodes
 *  auto a = network.insert_node(1);
 *  auto b = network.insert_node(2);
 *  auto c = network.insert_node(3);
 *  auto d = network.insert_node(4);
 *  
 *  // 2-connected: requires removing 2 edges to disconnect
 *  network.insert_arc(a, b);
 *  network.insert_arc(b, c);
 *  network.insert_arc(c, d);
 *  network.insert_arc(d, a);
 *  network.insert_arc(a, c); // diagonal
 *  
 *  long k = edge_connectivity(network);
 *  cout << "Edge connectivity: " << k << endl; // k = 2
 *  @endcode
 *
 *  @par Example: Network reliability
 *  @code
 *  // Higher k = more fault-tolerant network
 *  // k=1: single point of failure (bridge exists)
 *  // k=2: can survive one edge failure
 *  // k=3: can survive two edge failures
 *  @endcode
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_KGRAPH_H
# define TPL_KGRAPH_H

# include <ah-graph-concepts.H>

# include <limits>
# include <htlist.H>
# include <tpl_array.H>
# include <tpl_dynSetTree.H>
# include <tpl_net.H>
# include <cookie_guard.H>

namespace Aleph
{
  /** @brief Compute edge connectivity (arc connectivity) of an undirected graph.
   *
   * Builds a unit-capacity auxiliary network and computes maximum flow
   * from a fixed source to every other node. The minimum of those flow
   * values equals the edge connectivity.
   *
   * The arc filter `SA` is applied when computing degrees and when
   * building the auxiliary network.
   *
   * @tparam GT Graph type (undirected).
   * @tparam Max_Flow Maximum flow functor to use.
   * @tparam SA Arc filter functor.
   *
   * Side effects:
   * - Uses the `Depth_First` control bit on nodes and arcs to test connectivity.
   * - Uses the node cookies to store the GT -> Net mapping while the
   *   auxiliary network exists. On exit, by return or by exception, each
   *   node has the cookie that it had on entry.
   * - The filter must not change a cookie, since what it writes is not given
   *   back, nor depend on the cookie of a node, which the function uses.
   *
   * @param[in,out] g Graph to analyze.
   * @param[in] sa the filter of the arcs, which each iterator copies.
   * @return Edge connectivity of `g` (0 for disconnected graphs and for
   *         those of fewer than two nodes, which no arcs separate).
   * @note For connected graphs with minimum filtered degree <= 1, returns
   *       that degree without running max flow.
   * @note Before 7.11.2, that of a node with loops was the number of loops.
   * @throw std::domain_error If `g` is a digraph.
   * @throw std::bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   */
  template <AlephGraph GT,
            template <class> class Max_Flow = Random_Preflow_Maximum_Flow,
            ArcFilter<GT> SA = Dft_Show_Arc<GT>>
  long edge_connectivity(GT & g, SA sa = SA())
  {
    ah_domain_error_if(g.is_digraph())
      << "edge_connectivity() does not work on digraphs";

    const auto num_nodes = g.get_num_nodes();
    if (num_nodes <= 1)
      return 0;

    typename GT::Node *source_node = nullptr;
    long min_degree = std::numeric_limits<long>::max();
    for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr();
        long degree = 0;
        for (Node_Arc_Iterator<GT, SA> it_arc(p, sa); it_arc.has_curr();
             it_arc.next_ne())
          ++degree;
        if (degree < min_degree)
          {
            min_degree = degree;
            source_node = p;
          }
      }

    Depth_First_Traversal<GT, Default_Visit_Op<GT>, SA> dfs(sa);
    if (dfs(g, source_node) != num_nodes)
      return 0;

    if (min_degree <= 1)
      return min_degree;

    typedef Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class>> Net;
    Net net;

    // The nodes get back the cookies that they have, when the function
    // exits: none is left pointing to a node of the network
    Cookie_Saver<GT> saved_cookies(g, true, false);

    typename Net::Node *source = nullptr;
    for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr();
        auto q = net.insert_node();
        NODE_COOKIE(p) = q;
        if (p == source_node)
          source = q;
      }

    for (Arc_Iterator<GT, SA> it(g, sa); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr();
        auto src = mapped_node<GT, Net>(g.get_src_node(a));
        auto tgt = mapped_node<GT, Net>(g.get_tgt_node(a));
        net.insert_arc(tgt, src, typename Net::Flow_Type(1));
        net.insert_arc(src, tgt, typename Net::Flow_Type(1));
      }

    long min_k = min_degree;
    const typename Net::Flow_Type super_cap =
        static_cast<typename Net::Flow_Type>(min_degree) + 1;

    DynDlist<typename Net::Node *> sinks;
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      {
        auto node = it.get_curr();
        if (node != source)
          sinks.append(node);
      }

    for (typename DynDlist<typename Net::Node *>::Iterator it(sinks);
         it.has_curr(); it.next_ne())
      {
        const auto sink = it.get_curr();
        const auto super_source = net.insert_node();
        const auto super_sink = net.insert_node();
        net.insert_arc(super_source, source, super_cap);
        net.insert_arc(sink, super_sink, super_cap);

        if (const typename Net::Flow_Type flow = Max_Flow<Net>()(net); flow < min_k)
          min_k = flow;

        net.remove_node(super_source);
        net.remove_node(super_sink);
        net.reset(); // reset flow to zero
      }

    return min_k;
  }

  /** @brief Functor wrapper for edge_connectivity().
   *
   * @tparam GT Graph type (undirected).
   * @tparam Max_Flow Maximum flow functor.
   *
   * @ingroup Graphs
   */
  template <AlephGraph GT,
            template <class> class Max_Flow = Heap_Preflow_Maximum_Flow>
  class Edge_Connectivity
  {
  public:
    /** @brief Compute edge connectivity of `g`.
     *
     * @param[in,out] g Graph to analyze.
     * @return Edge connectivity of `g`.
     * @throw std::domain_error If `g` is a digraph.
     * @throw std::bad_alloc If there is not enough memory.
     */
    long operator ()(GT & g) { return edge_connectivity<GT, Max_Flow>(g); }
  };


  /** @brief Compute a minimum edge cut of an undirected graph.
   *
   * Builds a unit-capacity auxiliary network and uses successive max-flow
   * computations to obtain a minimum cut. The partition and cut arcs are
   * returned through output parameters.
   *
   * The arc filter `SA` is applied when computing degrees, connectivity,
   * and when building the auxiliary network.
   *
   * Output parameters are cleared on entry.
   *
   * @note If the graph is disconnected, returns 0, `cut` is empty, and the
   *       partition `l`/`r` corresponds to the component reachable from a
   *       minimum-degree node.
   * @note If the graph is connected and the minimum filtered degree is <= 1,
   *       the cut isolates a minimum-degree node.
   * @note If the graph has only one node, returns 0, with the node in `l`,
   *       also if it has loops. Before 7.11.2, with a loop it returned 1,
   *       and with more, the greatest `long`.
   *
   * Side effects:
   * - Uses the `Depth_First` control bit on nodes and arcs to test connectivity.
   * - Uses the node cookies to map GT <-> Net nodes while the auxiliary
   *   network exists. On exit, by return or by exception, each node has
   *   the cookie that it had on entry.
   * - The filter must not change a cookie, since what it writes is not given
   *   back, nor depend on the cookie of a node, which the function uses.
   * - Overwrites arc cookies on the auxiliary network to map back to GT arcs.
   *
   * @tparam GT Graph type (undirected).
   * @tparam Max_Flow Maximum flow functor.
   * @tparam SA Arc filter functor.
   *
   * @param[in,out] g Graph to analyze.
   * @param[out] l Set of nodes on the source side of the cut.
   * @param[out] r Set of nodes on the sink side of the cut.
   * @param[out] cut List of cut arcs (arcs crossing between `l` and `r`).
   * @param[in] sa the filter of the arcs, which each iterator copies.
   * @return Edge connectivity of `g` (minimum cut size).
   * @throw std::domain_error If `g` is a digraph.
   * @throw std::bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   */
  template <AlephGraph GT,
            template <class> class Max_Flow = Heap_Preflow_Maximum_Flow,
            ArcFilter<GT> SA = Dft_Show_Arc<GT>>
  long compute_min_cut(GT & g,
                       DynSetTree<typename GT::Node *> & l,
                       DynSetTree<typename GT::Node *> & r,
                       DynDlist<typename GT::Arc *> & cut,
                       SA sa = SA())
  {
    l.empty();
    r.empty();
    cut.empty();

    ah_domain_error_if(g.is_digraph())
      << "compute_min_cut() does not work on digraphs";

    const auto num_nodes = g.get_num_nodes();
    if (num_nodes == 0)
      return 0;

    if (num_nodes == 1)
      {
        l.insert(Node_Iterator<GT>(g).get_curr());
        return 0;
      }

    typename GT::Node *source_node = nullptr;
    long min_degree = std::numeric_limits<long>::max();
    for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr();
        long degree = 0;
        for (Node_Arc_Iterator<GT, SA> it_arc(p, sa); it_arc.has_curr();
             it_arc.next_ne())
          ++degree;
        if (degree < min_degree)
          {
            min_degree = degree;
            source_node = p;
          }
      }

    Depth_First_Traversal<GT, Default_Visit_Op<GT>, SA> dfs(sa);
    if (dfs(g, source_node) != num_nodes)
      {
        for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
          {
            auto p = it.get_curr();
            if (IS_NODE_VISITED(p, Depth_First))
              l.insert(p);
            else
              r.insert(p);
          }
        return 0;
      }

    if (min_degree <= 1)
      {
        if (source_node != nullptr)
          l.insert(source_node);

        for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
          {
            auto p = it.get_curr();
            if (p != source_node)
              r.insert(p);
          }

        for (Node_Arc_Iterator<GT, SA> it(source_node, sa);
             it.has_curr(); it.next_ne())
          {
            auto arc = it.get_curr();
            auto other = g.get_connected_node(arc, source_node);
            if (other != source_node)
              cut.append(arc);
          }

        return min_degree;
      }

    typedef Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class>> Net;
    Net net;
    DynMapTreap<typename Net::Node *, typename GT::Node *> net_node_map;
    DynMapTreap<typename Net::Arc *, typename GT::Arc *> net_arc_map;

    // The nodes get back the cookies that they have, when the function
    // exits: none is left pointing to a node of the network
    Cookie_Saver<GT> saved_cookies(g, true, false);

    typename Net::Node *source = nullptr;
    for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr();
        auto q = net.insert_node();
        NODE_COOKIE(p) = nullptr;
        GT::map_nodes(p, q);
        net_node_map.insert(q, p);
        if (p == source_node)
          source = q;
      }

    for (Arc_Iterator<GT, SA> it(g, sa); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr();
        auto src = mapped_node<GT, Net>(g.get_src_node(a));
        auto tgt = mapped_node<GT, Net>(g.get_tgt_node(a));
        auto arc = net.insert_arc(tgt, src, static_cast<typename Net::Flow_Type>(1));
        ARC_COOKIE(arc) = a;
        net_arc_map.insert(arc, a);

        arc = net.insert_arc(src, tgt, static_cast<typename Net::Flow_Type>(1));
        ARC_COOKIE(arc) = a;
        net_arc_map.insert(arc, a);
      }

    DynSetTree<typename Net::Node *> tmp_vs, tmp_vt;
    DynList<typename Net::Arc *> tmp_cuts, tmp_cutt;
    long min_k = std::numeric_limits<long>::max();
    const typename Net::Flow_Type super_cap =
        static_cast<typename Net::Flow_Type>(min_degree) + 1;

    DynDlist<typename Net::Node *> sinks;
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        if (auto node = it.get_curr(); node != source)
          sinks.append(node);

    for (typename DynDlist<typename Net::Node *>::Iterator it(sinks);
         it.has_curr(); it.next_ne())
      {
        auto sink = it.get_curr();
        auto super_source = net.insert_node();
        auto super_sink = net.insert_node();
        net.insert_arc(super_source, source, super_cap);
        net.insert_arc(sink, super_sink, super_cap);

        DynSetTree<typename Net::Node *> vs, vt;
        DynList<typename Net::Arc *> cuts, cutt;
        const auto flow = Min_Cut<Net, Max_Flow>()(net, vs, vt, cuts, cutt);

        if (flow < min_k)
          {
            DynSetTree<typename Net::Node *> vs_filtered, vt_filtered;
            DynList<typename Net::Arc *> cuts_filtered, cutt_filtered;

            for (typename DynSetTree<typename Net::Node *>::Iterator it(vs);
                 it.has_curr(); it.next_ne())
                if (auto node = it.get_curr(); net_node_map.contains(node))
                  vs_filtered.insert(node);

            for (typename DynSetTree<typename Net::Node *>::Iterator it(vt);
                 it.has_curr(); it.next_ne())
                if (auto node = it.get_curr(); net_node_map.contains(node))
                  vt_filtered.insert(node);

            for (typename DynList<typename Net::Arc *>::Iterator it(cuts);
                 it.has_curr(); it.next_ne())
                if (auto arc = it.get_curr(); net_arc_map.contains(arc))
                  cuts_filtered.append(arc);

            for (typename DynList<typename Net::Arc *>::Iterator it(cutt);
                 it.has_curr(); it.next_ne())
                if (auto arc = it.get_curr(); net_arc_map.contains(arc))
                  cutt_filtered.append(arc);

            min_k = flow;
            tmp_vs.swap(vs_filtered);
            tmp_vt.swap(vt_filtered);
            tmp_cuts.swap(cuts_filtered);
            tmp_cutt.swap(cutt_filtered);
          }

        net.remove_node(super_source);
        net.remove_node(super_sink);
        net.reset(); // reset flow to zero
      }

    for (typename DynSetTree<typename Net::Node *>::Iterator it(tmp_vs);
         it.has_curr(); it.next_ne())
      l.insert(net_node_map.find(it.get_curr()));

    for (typename DynSetTree<typename Net::Node *>::Iterator it(tmp_vt);
         it.has_curr(); it.next_ne())
      r.insert(net_node_map.find(it.get_curr()));

    for (typename DynList<typename Net::Arc *>::Iterator it(tmp_cuts);
         it.has_curr(); it.next_ne())
      {
        typename Net::Arc *arc = it.get_curr();
        cut.append(net_arc_map.find(arc));
      }

    return min_k;
  }

  /** @brief Functor wrapper for compute_min_cut().
   *
   * @tparam GT Graph type (undirected).
   * @tparam Max_Flow Maximum flow functor.
   * @tparam SA Arc filter functor.
   *
   * @ingroup Graphs
   */
  template <AlephGraph GT,
            template <class> class Max_Flow = Heap_Preflow_Maximum_Flow,
            ArcFilter<GT> SA = Dft_Show_Arc<GT>>
  class Compute_Min_Cut
  {
    SA sa;

  public:
    /// Keeps sa, the filter of the arcs
    explicit Compute_Min_Cut(SA __sa = SA()) : sa(std::move(__sa)) {}

    /** @brief Compute a minimum edge cut for `g`. */
    long operator ()(GT & g,
                     DynSetTree<typename GT::Node *> & l,
                     DynSetTree<typename GT::Node *> & r,
                     DynDlist<typename GT::Arc *> & cut)
    {
      return compute_min_cut<GT, Max_Flow, SA>(g, l, r, cut, sa);
    }
  };


  /** @brief Compute vertex connectivity of an undirected graph.
   *
   * Uses a max-flow node-splitting reduction to compute the minimum number
   * of vertices whose removal disconnects the graph: the least number of
   * paths that share no other node, over the pairs of nodes that are not
   * neighbors. In a graph where every two nodes are neighbors, no removal
   * does, and it is the number of nodes less one. Neither a loop nor an arc
   * parallel to another one changes it.
   *
   * It computes at most \f$d V\f$ maximum flows, where \f$d\f$ is the least
   * number of neighbors of a node, on a network of \f$2V + 2\f$ nodes
   * (S. Even, 1975).
   *
   * The arc filter `SA` is applied when computing degrees, connectivity,
   * and when building the auxiliary network.
   *
   * Side effects:
   * - Uses the `Depth_First` control bit on nodes and arcs to test connectivity.
   * - Uses the node cookies to find the neighbors of each node. On exit, by
   *   return or by exception, each node has the cookie that it had on entry.
   * - The filter must not change a cookie, since what it writes is not given
   *   back, nor depend on the cookie of a node, which the function uses.
   *
   * @tparam GT Graph type (undirected).
   * @tparam Max_Flow Maximum flow functor. The maximum flows run on the same
   *         network, so it must leave the arcs and their capacities as they
   *         are, as those of the library do.
   * @tparam SA Arc filter functor.
   *
   * @param[in,out] g Graph to analyze.
   * @param[in] sa the filter of the arcs, which each iterator copies.
   * @return Vertex connectivity of `g` (0 for disconnected graphs and for
   *         those of fewer than two nodes).
   * @note If the graph is connected and a node has only one neighbor, returns
   *       1 without running max flow.
   * @note Before 7.11.2, loops and parallel arcs counted as neighbors: the
   *       connectivity of two nodes joined by two arcs was 2, and some graphs
   *       with such arcs threw `std::domain_error`.
   * @throw std::domain_error If `g` is a digraph.
   * @throw std::bad_alloc If there is not enough memory.
   *
   * @ingroup Graphs
   */
  template <AlephGraph GT,
            template <class> class Max_Flow = Random_Preflow_Maximum_Flow,
            ArcFilter<GT> SA = Dft_Show_Arc<GT>>
  long vertex_connectivity(GT & g, SA sa = SA())
  {
    ah_domain_error_if(g.is_digraph())
      << "vertex_connectivity() does not work on digraphs";

    const size_t num_nodes = g.get_num_nodes();
    if (num_nodes <= 1)
      return 0;

    Depth_First_Traversal<GT, Default_Visit_Op<GT>, SA> dfs(sa);
    if (dfs(g, Node_Iterator<GT>(g).get_curr()) != num_nodes)
      return 0;

    // The neighbors of each node, by their places among the nodes, each one
    // once. The cookie of a node leads to its list; the nodes get back the
    // cookies that they have, when the function exits
    Array<DynList<size_t>> neighbors = Array<DynList<size_t>>::create(num_nodes);
    long min_k = 0; // the least cut that is known
    {
      Cookie_Saver<GT> saved_cookies(g, true, false);
      size_t i = 0;
      for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
        NODE_COOKIE(it.get_curr()) = &neighbors(i++);

      // Calls op(p, q) for each node p and each neighbor q of it, once
      auto for_each_neighbor = [&g, &sa, &neighbors, num_nodes] (auto && op)
        {
          Array<size_t> last_of(num_nodes, num_nodes); // the last node with each one as neighbor
          size_t p = 0;
          for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne(), ++p)
            for (Node_Arc_Iterator<GT, SA> it_arc(it.get_curr(), sa); it_arc.has_curr(); it_arc.next_ne())
              {
                auto other = it_arc.get_tgt_node_ne();
                const auto list = static_cast<DynList<size_t> *>(NODE_COOKIE(other));
                const auto q = static_cast<size_t>(list - &neighbors(0));
                if (q == p or last_of(q) == p)
                  continue; // a loop, or an arc parallel to another one
                last_of(q) = p;
                op(p, q);
              }
        };

      // The least number of neighbors, before there is a list of them
      Array<size_t> degree(num_nodes, 0);
      for_each_neighbor([&degree] (const size_t p, size_t) { ++degree(p); });
      size_t least = num_nodes;
      for (size_t p = 0; p < num_nodes; ++p)
        least = std::min(least, degree(p));
      min_k = static_cast<long>(least);
      if (min_k <= 1)
        return min_k;

      for_each_neighbor([&neighbors] (const size_t p, const size_t q) { neighbors(p).append(q); });
    }

    // The network of the paths that share no node: each node is an arc of
    // capacity 1, from where the paths come in to where they go out, and each
    // two neighbors, two arcs, from where each one goes out to where the
    // other one comes in
    typedef Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class>> Net;
    typedef typename Net::Flow_Type Flow_Type;
    Net net;
    Array<typename Net::Node *> in(num_nodes, nullptr), out(num_nodes, nullptr);
    for (size_t p = 0; p < num_nodes; ++p)
      {
        in(p) = net.insert_node();
        out(p) = net.insert_node();
        net.insert_arc(in(p), out(p), Flow_Type(1));
      }
    for (size_t p = 0; p < num_nodes; ++p)
      for (auto it = neighbors(p).get_it(); it.has_curr(); it.next_ne())
        net.insert_arc(out(p), in(it.get_curr()), Flow_Type(1));

    // If a set of fewer than min_k nodes separates the graph, one at least
    // of the first min_k nodes is not in it, and the first of these is
    // separated from a later node. So those are sources enough
    Array<size_t> neighbor_of(num_nodes, num_nodes); // the last source with each one as neighbor
    for (size_t p = 0; p < static_cast<size_t>(min_k) and min_k > 1; ++p)
      {
        for (auto it = neighbors(p).get_it(); it.has_curr(); it.next_ne())
          neighbor_of(it.get_curr()) = p;

        for (size_t q = p + 1; q < num_nodes and min_k > 1; ++q)
          {
            if (neighbor_of(q) == p)
              continue; // no set of other nodes separates two neighbors

            const auto source = net.insert_node();
            const auto sink = net.insert_node();
            net.insert_arc(source, out(p), static_cast<Flow_Type>(min_k));
            net.insert_arc(in(q), sink, static_cast<Flow_Type>(min_k));

            // The arc of the source bounds the flow to min_k
            min_k = static_cast<long>(Max_Flow<Net>()(net));

            net.remove_node(source);
            net.remove_node(sink);
            net.reset(); // reset flow to zero
          }
      }

    return min_k;
  }
} // end namespace Aleph

# endif // TPL_KGRAPH_H
