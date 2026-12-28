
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


/** @file Stoer_Wagner.H
 *  @brief Stoer-Wagner deterministic min-cut algorithm.
 *
 *  Implements the Stoer-Wagner algorithm for finding minimum cuts in
 *  undirected weighted graphs. Unlike Karger's randomized approach,
 *  Stoer-Wagner is deterministic and always finds the exact minimum cut.
 *
 *  ## Algorithm Description
 *
 *  The Stoer-Wagner algorithm is based on a key observation: for any two
 *  vertices s and t, the minimum cut of the graph is either:
 *  1. The minimum s-t cut (separating s from t), OR
 *  2. The minimum cut of the graph with s and t merged
 *
 *  The algorithm exploits this by repeatedly finding a "minimum s-t cut"
 *  using a procedure called **Maximum Adjacency Search** (also known as
 *  Maximum Cardinality Search), then merging s and t.
 *
 *  ### Maximum Adjacency Search (MAS)
 *
 *  MAS grows a set A of vertices starting from an arbitrary vertex:
 *  1. Start with A = {arbitrary vertex}
 *  2. Repeatedly add the vertex v ∉ A that has maximum total edge weight
 *     to vertices in A
 *  3. Continue until all vertices are in A
 *  4. The last two vertices added (s and t) define a "minimum s-t cut"
 *
 *  **Key theorem**: The cut separating t from all other vertices has weight
 *  equal to the sum of edges incident to t. This is a minimum s-t cut!
 *
 *  ### Main Algorithm
 *
 *  1. Run MAS to find s, t, and the cut-of-the-phase (weight of edges to t)
 *  2. If this cut is smaller than best known, update best cut
 *  3. Merge s and t into a single vertex
 *  4. Repeat until only 2 vertices remain
 *  5. Return the minimum cut found
 *
 *  ## Time Complexity
 *
 *  - **With lists of arcs and a Fibonacci heap**: O(nm + n² log n)
 *  - **Simple implementation**: O(n²m) or O(n³) for dense graphs
 *
 *  This implementation uses a matrix of weights and a binary heap: each
 *  phase looks at the weight between each two nodes, and it takes
 *  O(n³ + nm log n).
 *
 *  ## Comparison with Other Algorithms
 *
 *  | Algorithm      | Time Complexity    | Type          | Guarantee      |
 *  |----------------|-------------------|---------------|----------------|
 *  | Stoer-Wagner   | O(n³ + nm log n)  | Deterministic | Exact          |
 *  | Karger         | O(n⁴ m)           | Randomized    | High prob.     |
 *  | Karger-Stein   | O(n² log³ n)      | Randomized    | High prob.     |
 *  | Max-Flow       | O(n³) or better   | Deterministic | Exact (s-t)    |
 *
 *  ## When to Use Stoer-Wagner
 *
 *  - **Exact answer required**: Deterministic, always finds true min-cut
 *  - **Weighted graphs**: Handles edge weights naturally
 *  - **Dense graphs**: the matrix has an entry for each two nodes
 *  - **Small to medium graphs**: Practical for a few thousand nodes
 *
 *  ## Limitations
 *
 *  - Designed for undirected graphs only
 *  - For directed graphs, use max-flow based algorithms
 *  - Memory: O(n²) for the adjacency representation during merges
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

# ifndef STOER_WAGNER_H
# define STOER_WAGNER_H

# include <ah-graph-concepts.H>

# include <cmath>
# include <limits>
# include <vector>
# include <queue>
# include <functional>
# include <type_traits>
# include <htlist.H>
# include <tpl_array.H>
# include <tpl_sgraph.H>
# include <tpl_dynArray.H>
# include <tpl_graph_utils.H>
# include <ah-errors.H>

namespace Aleph
{
  /// What the minimum cut of Stoer and Wagner uses
  namespace stoer_wagner_detail
  {
    /// The type in which weights of type `W` add up: long long for an
    /// integer type of fewer bits, in which a few weights that fit did
    /// not, and `W` else.
    template <class W>
    using Weight_Sum = std::conditional_t<std::is_integral_v<W> and (sizeof(W) < sizeof(long long)),
                                          long long, W>;
  } // namespace stoer_wagner_detail

  /**
      Stoer-Wagner deterministic minimum cut algorithm.

      This class implements the Stoer-Wagner algorithm for finding the
      global minimum cut in an undirected weighted graph. Unlike randomized
      algorithms (Karger, Karger-Stein), Stoer-Wagner is deterministic and
      always finds the exact minimum cut.

      ## Algorithm Overview

      The algorithm is based on the observation that for any two vertices
      s and t, the global minimum cut is either:
      - The minimum s-t cut, OR
      - The minimum cut of the graph with s and t merged

      It uses Maximum Adjacency Search to efficiently find minimum s-t cuts.

      ## Template Parameters

      - **GT**: Graph type (must be based on List_Graph)
      - **Distance**: Functor to extract edge weight. Must provide the type
                      `Distance_Type`, that of the weights, and
                      `Distance_Type operator()(Arc*)`. Defaults to extracting
                      `arc->get_info()` as the weight.
      - **SA**: Arc filter functor. Defaults to showing all arcs. It must not
                read the counters of the nodes, which hold their indexes.

      ## Weight Type

      The algorithm works with any numeric weight type that supports:
      - Addition (+)
      - Comparison (<)
      - Assignment (=)
      - Zero initialization

      The weights must not be negative. Those of an integer type of fewer
      bits than `long long` add up in `long long`, so that arcs of a great
      weight, which are not to be cut, do not overflow it, and only the
      weight of the minimum cut has to fit in the type. Those of an integer
      type of 64 bits must add up within it, all those of the arcs between
      two nodes that the filter shows. If the weight, or the sum, does not
      fit, it throws `std::overflow_error`. With a floating type, an arc that
      is not to be cut has an infinite weight: a great one would hide, as it
      rounds, those of the others.

      ## Example Usage

      @code
      #include <Stoer_Wagner.H>
      #include <tpl_graph.H>

      using GT = List_Graph<Graph_Node<string>, Graph_Arc<int>>;
      GT g;

      // Build weighted graph
      auto a = g.insert_node("A");
      auto b = g.insert_node("B");
      auto c = g.insert_node("C");
      auto d = g.insert_node("D");

      g.insert_arc(a, b, 2);  // Weight 2
      g.insert_arc(b, c, 3);
      g.insert_arc(c, d, 4);
      g.insert_arc(d, a, 1);
      g.insert_arc(a, c, 5);

      // Find minimum cut
      Stoer_Wagner_Min_Cut<GT> solver;
      DynList<GT::Node*> S, T;
      DynList<GT::Arc*> cut_arcs;

      int cut_weight = solver(g, S, T, cut_arcs);
      cout << "Min-cut weight: " << cut_weight << endl;
      @endcode

      @par Example: Unweighted graph (all edges have weight 1)
      @code
      // For unweighted graphs, use a constant distance functor
      struct UnitWeight {
        using Distance_Type = int;
        int operator()(GT::Arc*) const { return 1; }
      };

      Stoer_Wagner_Min_Cut<GT, UnitWeight> solver;
      int cut_size = solver(g, S, T, cut_arcs);
      @endcode

      @see Karger_Min_Cut Randomized algorithm (simpler, slower)
      @see Karger_Stein_Min_Cut Faster randomized algorithm
      @see https://en.wikipedia.org/wiki/Stoer%E2%80%93Wagner_algorithm

      @ingroup Graphs
   */
  template <AlephGraph GT,
            ArcDistance<GT> Distance = Dft_Dist<GT>,
            ArcFilter<GT> SA = Dft_Show_Arc<GT>>
  class Stoer_Wagner_Min_Cut
  {
  public:
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    using Weight = typename Distance::Distance_Type;

  private:
    // The weight of several arcs
    using Sum = stoer_wagner_detail::Weight_Sum<Weight>;

    Distance distance;
    SA sa;

    // Internal representation for contraction
    struct SWNode
    {
      DynList<Node*> members;     // Original nodes in this super-node
      size_t id;                  // Index for adjacency matrix
      bool merged;                // True if merged into another node
    };

    // Priority queue entry
    struct PQEntry
    {
      size_t node_id;
      Sum priority;

      bool operator<(const PQEntry& other) const
      {
        return priority < other.priority;  // Max-heap: higher priority first
      }
    };

    // Adjacency matrix for weights (dense representation for efficiency)
    std::vector<std::vector<Sum>> adj;
    std::vector<SWNode> nodes;
    size_t active_count;
    int scale = 0; // weights of a floating type add up divided by 2^scale

    // Adds up in the matrix the weights of the arcs. Integers that add up
    // beyond Sum throw overflow_error, since then a sum of some of them could
    // overflow it. It returns a scale with which the finite weights of a
    // floating type do not add up to more than half its greatest number, so
    // that a sum is infinite only if it has an infinite weight, or 0 if they
    // do not as they are
    int add_up_weights(GT& g)
    {
      Sum total = Sum(0); // of the finite ones
      size_t arcs = 0;
      for (Arc_Iterator<GT, SA> it(g, sa); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr();
        size_t src_id = NODE_COUNTER(g.get_src_node(a));
        size_t tgt_id = NODE_COUNTER(g.get_tgt_node(a));
        if (src_id == tgt_id)
          continue; // no cut has a loop

        // In the type of the weights first: the distance may give another
        // one, that converts to it
        const Weight weight = distance(a);
        Sum w = static_cast<Sum>(weight);
        if constexpr (std::is_integral_v<Sum>)
        {
          if (w > Sum(0))
          {
            ah_overflow_error_if(total > std::numeric_limits<Sum>::max() - w)
              << "Stoer_Wagner_Min_Cut: the weights of the arcs add up beyond their type";
            total += w;
          }
        }
        else if constexpr (std::is_floating_point_v<Sum>)
        {
          if (scale > 0)
            w = std::ldexp(w, -scale);
          if (std::isfinite(w))
            total += w;
          ++arcs;
        }

        adj[src_id][tgt_id] += w;
        adj[tgt_id][src_id] += w;  // Undirected
      }

      int enough = 0;
      if constexpr (std::is_floating_point_v<Sum>)
        if (total > std::numeric_limits<Sum>::max() / 2)
          for (++enough; arcs > 0; arcs /= 2)
            ++enough;
      return enough;
    }

    // Initialize internal structures from graph; returns what
    // add_up_weights() does
    int init_from_graph(GT& g)
    {
      const size_t n = g.get_num_nodes();
      nodes.clear(); // the members that the last call left, too
      nodes.resize(n);
      active_count = n;

      // Assign IDs to nodes
      size_t id = 0;
      for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr();
        NODE_COUNTER(p) = id;
        nodes[id].members.append(p);
        nodes[id].id = id;
        nodes[id].merged = false;
        ++id;
      }

      // Build adjacency matrix
      adj.assign(n, std::vector<Sum>(n, Sum(0)));
      return add_up_weights(g);
    }

    // Maximum Adjacency Search: returns (s, t, cut-of-phase weight). Of
    // several nodes with an infinite sum, of an infinite weight or of finite
    // ones beyond the type, any one will do as the next: if some cut between
    // s and t is finite, the nodes whose order makes that of t the least one
    // are those on the other side of it than the node before them, and the
    // sum of each of these is at most that cut
    std::tuple<size_t, size_t, Sum> minimum_cut_phase()
    {
      const size_t n = nodes.size();

      // Find first active node to start
      size_t start = 0;
      while (start < n && nodes[start].merged)
        ++start;

      if (start >= n)
        return {0, 0, Sum(0)};

      // Priority (sum of weights to nodes in A)
      std::vector<Sum> key(n, Sum(0));
      std::vector<bool> in_A(n, false);

      // Use priority queue (max-heap)
      std::priority_queue<PQEntry> pq;

      // Initialize: add starting node to A
      in_A[start] = true;
      size_t last = start;
      size_t second_last = start;

      // Update priorities for neighbors of start
      for (size_t j = 0; j < n; ++j)
      {
        if (!nodes[j].merged && !in_A[j] && adj[start][j] > Sum(0))
        {
          key[j] = adj[start][j];
          pq.push({j, key[j]});
        }
      }

      // Add remaining nodes one by one
      for (size_t count = 1; count < active_count; ++count)
      {
        // Find node with maximum key not in A
        size_t next = n;
        while (!pq.empty())
        {
          auto top = pq.top();
          pq.pop();

          if (!in_A[top.node_id] && !nodes[top.node_id].merged &&
              top.priority == key[top.node_id])
          {
            next = top.node_id;
            break;
          }
        }

        if (next >= n)
        {
          // Graph is disconnected - find any unvisited node
          for (size_t j = 0; j < n; ++j)
          {
            if (!nodes[j].merged && !in_A[j])
            {
              next = j;
              break;
            }
          }
        }

        if (next >= n)
          break;

        // Add next to A
        second_last = last;
        last = next;
        in_A[next] = true;

        // Update keys for neighbors of next
        for (size_t j = 0; j < n; ++j)
        {
          if (!nodes[j].merged && !in_A[j] && adj[next][j] > Sum(0))
          {
            key[j] += adj[next][j];
            pq.push({j, key[j]});
          }
        }
      }

      // Cut-of-phase: weight of edges from last to A
      Sum cut_weight = key[last];

      return {second_last, last, cut_weight};
    }

    // Merge node t into node s
    void merge_nodes(size_t s, size_t t)
    {
      const size_t n = nodes.size();

      // Move members from t to s
      nodes[s].members.concat(nodes[t].members);
      nodes[t].merged = true;

      // Update adjacency: combine edges
      for (size_t j = 0; j < n; ++j)
      {
        if (j != s && j != t && !nodes[j].merged)
        {
          adj[s][j] += adj[t][j];
          adj[j][s] = adj[s][j];
        }
      }

      // Clear t's edges
      for (size_t j = 0; j < n; ++j)
      {
        adj[t][j] = Sum(0);
        adj[j][t] = Sum(0);
      }

      --active_count;
    }

    // The weight of the least cut of the phases, of two nodes or more. If
    // side is not null, it gets the nodes that this cut leaves on the side of
    // the last node of its phase: those merged into it by then
    Sum least_cut_of_phases(DynList<Node*>* side)
    {
      Sum best_cut = Sum(0);
      for (bool first = true; active_count > 1; first = false)
      {
        auto [s, t, cut_weight] = minimum_cut_phase();

        // The first cut is the best one so far whatever its weight, which
        // may be infinite, or of a type without a greatest number
        if (first or cut_weight < best_cut)
        {
          best_cut = cut_weight;
          if (side != nullptr)
            *side = nodes[t].members;
        }

        merge_nodes(s, t);
      }

      return best_cut;
    }

    // The weight of the minimum cut of g, of two nodes or more, divided by
    // 2^scale, and its side as least_cut_of_phases() gives it
    Sum least_cut(GT& g, DynList<Node*>* side)
    {
      scale = 0;
      [[maybe_unused]] const int enough = init_from_graph(g);
      Sum best_cut = least_cut_of_phases(side);

      // A finite cut is less than any sum beyond the type, which is infinite.
      // Without a finite one, the weights divided by a power of two tell the
      // cuts that have only such a sum from those with an infinite weight.
      // Not before: divided, the least weights are 0
      if constexpr (std::is_floating_point_v<Sum>)
        if (enough > 0 and std::isinf(best_cut))
        {
          scale = enough;
          init_from_graph(g);
          best_cut = least_cut_of_phases(side);
        }

      return best_cut;
    }

    // The weight of the minimum cut in the type of the weights, or
    // overflow_error if it does not fit: an infinite one has an arc of
    // infinite weight, and fits
    Weight to_weight(Sum cut_weight) const
    {
      bool fits = true;
      if constexpr (not std::is_same_v<Sum, Weight>)
        fits = cut_weight <= Sum(std::numeric_limits<Weight>::max());
      else if constexpr (std::is_floating_point_v<Sum>)
      {
        const bool finite = std::isfinite(cut_weight);
        cut_weight = std::ldexp(cut_weight, scale);
        fits = not finite or std::isfinite(cut_weight);
      }
      ah_overflow_error_if(not fits)
        << "Stoer_Wagner_Min_Cut: the weight of the minimum cut does not fit in the type of the weights";
      return static_cast<Weight>(cut_weight);
    }

  public:
    /** @brief Default constructor. */
    Stoer_Wagner_Min_Cut() = default;

    /** @brief Constructor with custom distance functor.
     *  @param _distance Functor to extract edge weights
     */
    explicit Stoer_Wagner_Min_Cut(Distance _distance)
      : distance(_distance)
    {}

    /** @brief Constructor with custom distance and arc filter functors.
     *  @param _distance Functor to extract edge weights
     *  @param _sa the filter of the arcs, which each iterator copies
     */
    Stoer_Wagner_Min_Cut(Distance _distance, SA _sa)
      : distance(_distance), sa(std::move(_sa))
    {}

    /** @brief Find minimum cut in graph.
     *
     *  Executes the Stoer-Wagner algorithm to find the exact minimum cut.
     *  For weighted graphs, returns the minimum total weight of cut edges.
     *  For unweighted graphs (weight=1), returns the minimum number of edges.
     *
     *  @param[in] g Input graph (must have at least 2 nodes)
     *  @param[out] vs First partition of vertices
     *  @param[out] vt Second partition of vertices
     *  @param[out] cut Arcs crossing the cut
     *  @return Weight of the minimum cut
     *
     *  @throw std::domain_error if graph has fewer than 2 nodes
     *  @throw std::overflow_error if the weight of the minimum cut does not
     *         fit in its type, or if the weights, integers of 64 bits, do
     *         not add up within it. Then the two sides and the cut are
     *         empty.
     *
     *  @note Time complexity: O(n³ + nm log n)
     *  @note Space complexity: O(n²) for adjacency matrix
     *  @note Before 7.11.2 the weights added up in their type: with arcs of
     *        weight 1e9 in an `int` the cut could be another one, of weight
     *        0 or of a negative one. If every cut had an arc of infinite
     *        weight, that of the minimum one was the greatest finite number,
     *        and a side was empty.
     */
    Weight operator()(GT& g,
                      DynList<Node*>& vs,
                      DynList<Node*>& vt,
                      DynList<Arc*>& cut)
    {
      const size_t n = g.get_num_nodes();
      ah_domain_error_if(n < 2) << "Graph must have at least 2 nodes";

      vs.empty();
      vt.empty();
      cut.empty();

      DynList<Node*> side;
      const Weight best_cut = to_weight(least_cut(g, &side));

      // Build partitions; the counter of each node is its place among them
      Array<bool> in_side(n, false);
      for (auto p : side)
        in_side(static_cast<size_t>(NODE_COUNTER(p))) = true;

      for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr();
        if (not in_side(static_cast<size_t>(NODE_COUNTER(p))))
          vs.append(p);
      }
      vt.swap(side);

      // Find cut arcs
      for (Arc_Iterator<GT, SA> it(g, sa); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr();
        if (in_side(static_cast<size_t>(NODE_COUNTER(g.get_src_node(a))))
            != in_side(static_cast<size_t>(NODE_COUNTER(g.get_tgt_node(a)))))
          cut.append(a);
      }

      return best_cut;
    }

    /** @brief Find only the minimum cut weight (faster, no partition info).
     *
     *  If you only need the cut weight and not the actual partition,
     *  this method is slightly more efficient.
     *
     *  @param[in] g Input graph
     *  @return Weight of the minimum cut; 0 if the graph has fewer than 2 nodes
     *  @throw std::overflow_error as the search of the cut.
     */
    Weight min_cut_weight(GT& g)
    {
      const size_t n = g.get_num_nodes();
      if (n < 2)
        return Weight(0);

      return to_weight(least_cut(g, nullptr));
    }
  };

  /**
      Unit weight functor for unweighted graphs.

      Use this with Stoer_Wagner_Min_Cut when all edges should have
      weight 1 (i.e., minimize number of cut edges, not total weight).

      @code
      Stoer_Wagner_Min_Cut<GT, Unit_Weight<GT>> solver;
      size_t num_cut_edges = solver(g, S, T, cut_arcs);
      @endcode
   */
  template <AlephGraph GT>
  struct Unit_Weight
  {
    using Distance_Type = size_t;
    size_t operator()(typename GT::Arc*) const { return 1; }
  };

} // namespace Aleph

# endif // STOER_WAGNER_H
