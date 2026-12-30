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


/** @file K_Shortest_Paths.H
 *  @brief K-shortest path algorithms (Yen and Eppstein-style API).
 *
 *  This header provides two k-shortest path modes over Aleph graphs.
 *
 *  - `yen_k_shortest_paths(...)`: Yen's algorithm for loopless paths.
 *  - `eppstein_k_shortest_paths(...)`: General (non-loopless) k-shortest API
 *    based on deviation expansion over shortest suffixes.
 *
 *  ## Complexity
 *
 *  | Algorithm | Time | Space |
 *  |-----------|------|-------|
 *  | Yen | O(k * V * (E + V log V) + k² * V) | O(k * V² + E) |
 *  | Eppstein-style | O(E + V log V + V * S) and that of the k paths | O(E + V) and the paths that wait |
 *
 *  To add up the shortest path of a node to the target, the arcs that enter
 *  each node of the path are searched: S is the greatest number of them for
 *  one path, at most E. For each path that they accept, both go through all
 *  those accepted before, and compare each new candidate with those that
 *  wait: with many candidates this is what costs most. A candidate is kept
 *  as a whole path: for each path that it accepts, Yen adds up to one for
 *  each of its nodes, and Eppstein-style up to one for each arc that leaves
 *  them.
 *
 *  @par Example
 *  @code
 *  List_Digraph<Node, Arc> g;
 *  // ... add nodes and arcs ...
 *
 *  // Find the 5 shortest simple paths from s to t
 *  auto paths = yen_k_shortest_paths(g, s, t, 5);
 *  for (const auto& item : paths)
 *    std::cout << "Cost: " << item.total_cost << "\n";
 *  @endcode
 *
 *  @see Dijkstra.H For single-source shortest paths
 *  @see Johnson.H For all-pairs shortest paths on sparse graphs
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

# ifndef K_SHORTEST_PATHS_H
# define K_SHORTEST_PATHS_H

# include <ah-graph-concepts.H>

# include <cmath>
# include <cstddef>
# include <limits>
# include <type_traits>
# include <utility>

# include <Dijkstra.H>
# include <ah-errors.H>
# include <cookie_guard.H>
# include <shortest_path_common.H>
# include <htlist.H>
# include <tpl_array.H>
# include <tpl_dynListQueue.H>
# include <tpl_dynMapTree.H>
# include <tpl_dynSetTree.H>

namespace Aleph
{
  /** @brief A shortest-path item returned by k-shortest algorithms.
   *
   *  @tparam GT Graph type.
   *  @tparam Cost_Type Numeric type used for path cost.
   *  @ingroup Graphs
   */
  template <AlephGraph GT, typename Cost_Type>
  struct K_Shortest_Path_Item
  {
    Cost_Type total_cost = Cost_Type{0}; ///< Total path cost.
    Path<GT> path; ///< Path from source to target.
  };


  namespace k_shortest_paths_detail
  {
    template <AlephGraph GT, typename Cost_Type>
    struct Path_State
    {
      DynList<typename GT::Node *> nodes;
      DynList<typename GT::Arc *> arcs;
      Cost_Type total_cost = Cost_Type{0};
    };


    template <AlephGraph GT, typename Cost_Type>
    struct Suffix_Index
    {
      using Node = typename GT::Node;
      using Arc = typename GT::Arc;

      DynMapTree<Node *, Cost_Type> dist_to_target; // of the nodes that reach it within max()
      DynMapTree<Node *, Node *> tree_next;
      DynMapTree<Node *, Arc *> tree_arc;
      DynSetTree<Node *> beyond_max; // the nodes that reach it only beyond max()
    };


    /// A painting of Dijkstra that leaves out the nodes whose distances do
    /// not fit, as nodes that the start does not reach, instead of throwing
    template <AlephGraph GT, ArcDistance<GT> Distance,
              template <typename, class> class Itor, ArcFilter<GT> SA>
    class Painting_Within_Max : public Dijkstra_Min_Paths<GT, Distance, Itor, SA>
    {
    public:
      /// A painting with the distance and the filter sa
      Painting_Within_Max(Distance distance, SA sa)
        : Dijkstra_Min_Paths<GT, Distance, Itor, SA>(distance, sa)
      {
        this->leave_out_beyond_max = true;
      }

      /// Whether a sum of the last painting went beyond max(), so that it
      /// may have left out some node
      [[nodiscard]] bool went_beyond_max() const noexcept { return this->beyond_max; }
    };


    /// Calls op on each node that start reaches through the arcs that sa
    /// shows, but that a painting from start did not reach: those whose
    /// distances from it do not fit
    template <template <typename, class> class Itor, AlephGraph GT, ArcFilter<GT> SA,
              class Op>
    void for_each_left_out(typename GT::Node * start, SA sa, Op op)
    {
      using Node = typename GT::Node;
      DynSetTree<Node *> seen;
      DynListQueue<Node *> queue;
      seen.insert(start);
      queue.put(start);
      while (not queue.is_empty())
        {
          Node * p = queue.get();
          if (not IS_NODE_VISITED(p, Aleph::Spanning_Tree))
            op(p);
          for (Itor<GT, SA> it(p, sa); it.has_curr(); it.next_ne())
            if (Node * q = it.get_tgt_node(); seen.insert(q) != nullptr)
              queue.put(q);
        }
    }


    template <AlephGraph GT, ArcFilter<GT> SA>
    struct Filtered_Show_Arc
    {
      using Node = typename GT::Node;
      using Arc = typename GT::Arc;

      const GT *g = nullptr;
      SA base_sa;
      const DynSetTree<Node *> *forbidden_nodes = nullptr;
      const DynSetTree<Arc *> *forbidden_arcs = nullptr;

      bool operator()(Arc *arc) const
      {
        if (not base_sa(arc))
          return false;

        if (forbidden_arcs != nullptr and forbidden_arcs->contains(arc))
          return false;

        if (forbidden_nodes != nullptr)
          {
            Node *src = g->get_src_node(arc);
            Node *tgt = g->get_tgt_node(arc);
            if (forbidden_nodes->contains(src) or forbidden_nodes->contains(tgt))
              return false;
          }

        return true;
      }
    };





    template <AlephGraph GT, ArcDistance<GT> Distance>
    struct Reverse_Arc_Distance
    {
      using Arc = typename GT::Arc;
      using Distance_Type = typename Distance::Distance_Type;

      /**
       * @brief Context for reverse-graph Dijkstra in build_suffix_index_digraph().
       *
       * @warning This struct uses static thread_local pointers to map reverse arcs
       * back to original arcs. It is NOT re-entrant on the same thread: nested calls
       * to algorithms using this struct will overwrite the global context.
       * The Reset_Reverse_Distance RAII guard is used to restore state.
       */
      // Context for reverse-graph Dijkstra in build_suffix_index_digraph().
      // This is intentionally thread-local, but not re-entrant on the same
      // thread: nested calls can overwrite map_ptr/base_ptr. The
      // Reset_Reverse_Distance guard below restores this state.
      inline static thread_local const DynMapTree<Arc *, Arc *> * map_ptr = nullptr;
      inline static thread_local const Distance * base_ptr = nullptr;

      Distance_Type operator()(Arc * rev_arc) const
      {
        ah_runtime_error_if(map_ptr == nullptr)
          << "Reverse_Arc_Distance: reverse arc map is null";
        ah_runtime_error_if(base_ptr == nullptr)
          << "Reverse_Arc_Distance: base distance functor is null";

        auto * pair = map_ptr->search(rev_arc);
        auto * orig_arc = pair == nullptr ? nullptr : pair->second;
        ah_runtime_error_if(orig_arc == nullptr)
          << "Reverse_Arc_Distance: missing reverse-to-original arc map";

        return (*base_ptr)(orig_arc);
      }
    };


    template <AlephGraph GT, ArcDistance<GT> Distance, ArcFilter<GT> SA>
      requires std::is_arithmetic_v<typename Distance::Distance_Type>
    void validate_non_negative_weights(const GT & g,
                                       Distance distance,
                                       SA sa)
    {
      using Arc = typename GT::Arc;
      using Cost_Type = typename Distance::Distance_Type;

      for (Arc_Iterator<GT, SA> it(g, sa); it.has_curr(); it.next_ne())
        {
          Arc *arc = it.get_curr_ne();
          const Cost_Type w = distance(arc);

          if constexpr (std::is_floating_point_v<Cost_Type>)
            ah_domain_error_if(not std::isfinite(w))
              << "K shortest paths require finite arc weights";

          ah_domain_error_if(w < Cost_Type{0})
            << "K shortest paths require non-negative arc weights";
        }
    }


    template <AlephGraph GT, typename Cost_Type>
    struct Path_Snapshot
    {
      Array<typename GT::Node *> nodes;
      Array<typename GT::Arc *> arcs;
    };


    template <AlephGraph GT, typename Cost_Type>
    Path_Snapshot<GT, Cost_Type>
    make_path_snapshot(const Path_State<GT, Cost_Type> & path)
    {
      Path_Snapshot<GT, Cost_Type> snapshot;
      snapshot.nodes.reserve(path.nodes.size());
      snapshot.arcs.reserve(path.arcs.size());

      for (auto it = path.nodes.get_it(); it.has_curr(); it.next_ne())
        snapshot.nodes.append(it.get_curr_ne());

      for (auto it = path.arcs.get_it(); it.has_curr(); it.next_ne())
        snapshot.arcs.append(it.get_curr_ne());

      return snapshot;
    }


    template <AlephGraph GT, typename Cost_Type>
    Path_State<GT, Cost_Type>
    path_to_state(const Path<GT> & path, const Cost_Type total_cost)
    {
      Path_State<GT, Cost_Type> state;
      state.total_cost = total_cost;

      for (typename Path<GT>::Iterator it(path); it.has_current_node(); it.next_ne())
        {
          state.nodes.append(it.get_current_node_ne());
          if (it.has_current_arc())
            state.arcs.append(it.get_current_arc_ne());
        }

      return state;
    }


    template <AlephGraph GT, typename Cost_Type>
    Path<GT> state_to_path(const GT & g, const Path_State<GT, Cost_Type> & state)
    {
      Path<GT> path(g);
      if (state.nodes.is_empty())
        return path;

      path.set_graph(g, state.nodes.get_first());

      if (g.is_digraph())
        {
          for (auto it = state.arcs.get_it(); it.has_curr(); it.next_ne())
            path.append_directed(it.get_curr_ne());
        }
      else
        {
          for (auto it = state.arcs.get_it(); it.has_curr(); it.next_ne())
            path.append(it.get_curr_ne());
        }

      return path;
    }


    template <AlephGraph GT, typename Cost_Type>
    bool same_path_sequence(const Path_State<GT, Cost_Type> & a,
                            const Path_State<GT, Cost_Type> & b)
    {
      if (a.nodes.size() != b.nodes.size())
        return false;
      if (a.arcs.size() != b.arcs.size())
        return false;

      auto an = a.nodes.get_it();
      auto bn = b.nodes.get_it();
      while (an.has_curr())
        {
          if (an.get_curr_ne() != bn.get_curr_ne())
            return false;
          an.next_ne();
          bn.next_ne();
        }

      auto aa = a.arcs.get_it();
      auto ba = b.arcs.get_it();
      while (aa.has_curr())
        {
          if (aa.get_curr_ne() != ba.get_curr_ne())
            return false;
          aa.next_ne();
          ba.next_ne();
        }

      return true;
    }


    template <AlephGraph GT, typename Cost_Type>
    bool same_prefix_nodes(const Path_Snapshot<GT, Cost_Type> & a,
                           const Path_Snapshot<GT, Cost_Type> & b,
                           const size_t spur_index)
    {
      if (a.nodes.size() <= spur_index or b.nodes.size() <= spur_index)
        return false;
      if (a.arcs.size() <= spur_index or b.arcs.size() <= spur_index)
        return false;

      for (size_t i = 0; i <= spur_index; ++i)
        if (a.nodes[i] != b.nodes[i])
          return false;

      for (size_t i = 0; i < spur_index; ++i)
        if (a.arcs[i] != b.arcs[i])
          return false;

      return true;
    }


    template <AlephGraph GT, typename Cost_Type>
    bool contains_path(const Array<Path_State<GT, Cost_Type>> & container,
                       const Path_State<GT, Cost_Type> & candidate)
    {
      for (const auto & p: container)
        if (same_path_sequence(p, candidate))
          return true;
      return false;
    }


    template <AlephGraph GT, typename Cost_Type>
    typename GT::Node *
    get_tree_next(const Suffix_Index<GT, Cost_Type> & index,
                  typename GT::Node * node)
    {
      auto * p = index.tree_next.search(node);
      return p == nullptr ? nullptr : p->second;
    }


    template <AlephGraph GT, typename Cost_Type>
    typename GT::Arc *
    get_tree_arc(const Suffix_Index<GT, Cost_Type> & index,
                 typename GT::Node * node)
    {
      auto * p = index.tree_arc.search(node);
      return p == nullptr ? nullptr : p->second;
    }


    template <template <class, class> class Itor,
              AlephGraph GT, ArcDistance<GT> Distance, ArcFilter<GT> SA>
    Suffix_Index<GT, typename Distance::Distance_Type>
    build_suffix_index_with_itor(const GT & g,
                                 typename GT::Node * target,
                                 Distance distance,
                                 SA sa)
    {
      using Node = typename GT::Node;
      using Arc = typename GT::Arc;
      using Cost_Type = typename Distance::Distance_Type;

      Suffix_Index<GT, Cost_Type> index;

      for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
        {
          Node * node = it.get_curr_ne();
          index.tree_next.insert(node, nullptr);
          index.tree_arc.insert(node, nullptr);
        }

      auto & mg = const_cast<GT &>(g);
      Cookie_Saver<GT> cookie_saver(mg, true, true);
      mg.reset_nodes();
      mg.reset_arcs();

      Painting_Within_Max<GT, Distance, Itor, SA> reverse_dijkstra(distance, sa);
      reverse_dijkstra.paint_min_paths_tree(g, target);
      if (reverse_dijkstra.went_beyond_max())
        for_each_left_out<Itor, GT, SA>(target, sa, [&index] (Node * p)
          {
            index.beyond_max.insert(p);
          });

      for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
        {
          Node * node = it.get_curr_ne();
          if (not IS_NODE_VISITED(node, Aleph::Spanning_Tree))
            continue;

          index.dist_to_target.insert(node, reverse_dijkstra.get_distance(node));

          Node * parent = static_cast<Node *>(NODE_COOKIE(node));
          index.tree_next.find(node) = parent;

          if (parent == nullptr)
            continue;

          Arc * selected = nullptr;
          for (Node_Arc_Iterator<GT, SA> ait(node, sa); ait.has_curr(); ait.next_ne())
            {
              Arc * arc = ait.get_current_arc_ne();
              if (ait.get_tgt_node() == parent and IS_ARC_VISITED(arc, Aleph::Spanning_Tree))
                {
                  selected = arc;
                  break;
                }
            }

          if (selected == nullptr)
            {
              const Cost_Type dist_node = index.dist_to_target.find(node);
              const Cost_Type dist_parent = index.dist_to_target.find(parent);
              bool has_best = false;
              Cost_Type best_diff{};
              for (Node_Arc_Iterator<GT, SA> ait(node, sa); ait.has_curr(); ait.next_ne())
                {
                  Arc * arc = ait.get_current_arc_ne();
                  if (ait.get_tgt_node() != parent)
                    continue;

                  Cost_Type cand{};
                  if (not shortest_path_detail::add_if_fits(distance(arc), dist_parent, cand))
                    continue; // not the arc of the tree, whose sum is dist_node
                  const Cost_Type diff =
                      cand >= dist_node ? cand - dist_node : dist_node - cand;
                  if (not has_best or diff < best_diff)
                    {
                      best_diff = diff;
                      selected = arc;
                      has_best = true;
                    }
                }
            }

          index.tree_arc.find(node) = selected;
        }

      return index;
    }


    template <AlephGraph GT, ArcDistance<GT> Distance, ArcFilter<GT> SA>
    Suffix_Index<GT, typename Distance::Distance_Type>
    build_suffix_index_digraph(const GT & g,
                               typename GT::Node * target,
                               Distance distance,
                               SA sa)
    {
      using Node = typename GT::Node;
      using Arc = typename GT::Arc;
      using Cost_Type = typename Distance::Distance_Type;

      Suffix_Index<GT, Cost_Type> index;

      GT reverse_graph;
      reverse_graph.set_digraph(true); // GT may be the base of a digraph
      DynMapTree<Node *, Node *> orig_to_rev;
      DynMapTree<Node *, Node *> rev_to_orig;
      DynMapTree<Arc *, Arc *> rev_arc_to_orig;

      for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
        {
          Node * node = it.get_curr_ne();
          index.tree_next.insert(node, nullptr);
          index.tree_arc.insert(node, nullptr);

          Node * rev_node = reverse_graph.insert_node(node->get_info());
          orig_to_rev.insert(node, rev_node);
          rev_to_orig.insert(rev_node, node);
        }

      for (Arc_Iterator<GT, SA> it(g, sa); it.has_curr(); it.next_ne())
        {
          Arc * arc = it.get_curr_ne();
          Node * src = g.get_src_node(arc);
          Node * tgt = g.get_tgt_node(arc);

          Arc * rev_arc = reverse_graph.insert_arc(
              orig_to_rev.find(tgt),
              orig_to_rev.find(src),
              arc->get_info());
          rev_arc_to_orig.insert(rev_arc, arc);
        }

      using Reverse_Distance = Reverse_Arc_Distance<GT, Distance>;
      using Rev_Show_Arc = Dft_Show_Arc<GT>;
      Reverse_Distance::map_ptr = &rev_arc_to_orig;
      Reverse_Distance::base_ptr = &distance;
      // Restores thread-local reverse-distance context on scope exit.
      // Nested/re-entrant use on the same thread is not supported.
      struct Reset_Reverse_Distance
      {
        ~Reset_Reverse_Distance()
        {
          Reverse_Distance::map_ptr = nullptr;
          Reverse_Distance::base_ptr = nullptr;
        }
      } reset_reverse_distance;

      Cookie_Saver<GT> reverse_cookie_saver(reverse_graph, true, true);
      reverse_graph.reset_nodes();
      reverse_graph.reset_arcs();

      Painting_Within_Max<GT, Reverse_Distance, Node_Arc_Iterator, Rev_Show_Arc>
          reverse_dijkstra{Reverse_Distance(), Rev_Show_Arc()};

      Node * rev_target = orig_to_rev.find(target);
      reverse_dijkstra.paint_min_paths_tree(reverse_graph, rev_target);
      if (reverse_dijkstra.went_beyond_max())
        for_each_left_out<Node_Arc_Iterator, GT, Rev_Show_Arc>(
            rev_target, Rev_Show_Arc(), [&index, &rev_to_orig] (Node * p)
              {
                index.beyond_max.insert(rev_to_orig.find(p));
              });

      // Every distance first: the arc toward the next node is chosen with
      // the distance of that node, which may come later
      for (Node_Iterator<GT> rit(reverse_graph); rit.has_curr(); rit.next_ne())
        if (Node * rev_node = rit.get_curr_ne();
            IS_NODE_VISITED(rev_node, Aleph::Spanning_Tree))
          index.dist_to_target.insert(rev_to_orig.find(rev_node),
                                      reverse_dijkstra.get_distance(rev_node));

      for (Node_Iterator<GT> rit(reverse_graph); rit.has_curr(); rit.next_ne())
        {
          Node * rev_node = rit.get_curr_ne();
          Node * orig_node = rev_to_orig.find(rev_node);

          if (not IS_NODE_VISITED(rev_node, Aleph::Spanning_Tree))
            continue;

          Node * rev_parent = static_cast<Node *>(NODE_COOKIE(rev_node));
          if (rev_parent == nullptr)
            continue;

          Node * orig_parent = rev_to_orig.find(rev_parent);
          index.tree_next.find(orig_node) = orig_parent;

          Arc * selected = nullptr;
          const Cost_Type dist_u = index.dist_to_target.find(orig_node);
          const Cost_Type dist_v = index.dist_to_target.find(orig_parent);
          bool has_best = false;
          Cost_Type best_diff{};
          for (Node_Arc_Iterator<GT, SA> ait(orig_node, sa); ait.has_curr(); ait.next_ne())
            {
              Arc * arc = ait.get_current_arc_ne();
              if (ait.get_tgt_node() != orig_parent)
                continue;

              if (selected == nullptr)
                selected = arc;  // fallback: first arc to parent

              if (Cost_Type cand{};
                  shortest_path_detail::add_if_fits(distance(arc), dist_v, cand))
                {
                  const Cost_Type diff =
                      cand >= dist_u ? cand - dist_u : dist_u - cand;
                  if (not has_best or diff < best_diff)
                    {
                      best_diff = diff;
                      selected = arc;
                      has_best = true;
                    }
                }
            }

          index.tree_arc.find(orig_node) = selected;
        }

      return index;
    }


    template <AlephGraph GT, ArcDistance<GT> Distance, ArcFilter<GT> SA>
    Suffix_Index<GT, typename Distance::Distance_Type>
    build_suffix_index(const GT & g,
                       typename GT::Node * target,
                       Distance distance,
                       SA sa)
    {
      if (g.is_digraph())
        return build_suffix_index_digraph<GT, Distance, SA>(
            g, target, distance, sa);

      return build_suffix_index_with_itor<Node_Arc_Iterator, GT, Distance, SA>(
          g, target, distance, sa);
    }


    template <AlephGraph GT, typename Cost_Type>
    bool build_suffix_state(const GT & g,
                            const Suffix_Index<GT, Cost_Type> & index,
                            typename GT::Node * start,
                            typename GT::Node * target,
                            Path_State<GT, Cost_Type> & out_suffix)
    {
      out_suffix = Path_State<GT, Cost_Type>();
      out_suffix.nodes.append(start);
      auto * dist = index.dist_to_target.search(start);
      if (dist == nullptr) // start does not reach target, or only beyond max()
        return false;
      out_suffix.total_cost = dist->second;

      typename GT::Node * curr = start;
      size_t guard = 0;
      const size_t max_steps = g.get_num_nodes() + 1;

      while (curr != target)
        {
          if (++guard > max_steps)
            return false;

          auto * next = get_tree_next(index, curr);
          auto * arc = get_tree_arc(index, curr);
          if (next == nullptr or arc == nullptr)
            return false;

          out_suffix.arcs.append(arc);
          out_suffix.nodes.append(next);
          curr = next;
        }

      return true;
    }


    /** Keeps the control bits and the counters of the nodes and of the arcs
        of a graph, and puts them back at the end of its life, as the
        cookies, which each search saves: another algorithm may have a tree
        painted in them.

        @tparam GT the type of the graph
    */
    template <AlephGraph GT>
    class Control_Saver
    {
      template <class Item>
      struct Control
      {
        Item * item;
        Bit_Fields bits;
        std::remove_cvref_t<decltype(NODE_COUNTER(std::declval<Item *>()))> counter;
      };

      Array<Control<typename GT::Node>> nodes;
      Array<Control<typename GT::Arc>> arcs;

    public:
      /** Save the control bits and the counters.

          @param[in] g the graph.
          @throw std::bad_alloc if there is not enough memory.
      */
      explicit Control_Saver(const GT & g)
      {
        nodes.reserve(g.get_num_nodes());
        arcs.reserve(g.get_num_arcs());
        for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
          {
            auto p = it.get_curr_ne();
            nodes.append({p, NODE_BITS(p), NODE_COUNTER(p)});
          }
        for (Arc_Iterator<GT> it(g); it.has_curr(); it.next_ne())
          {
            auto a = it.get_curr_ne();
            arcs.append({a, ARC_BITS(a), ARC_COUNTER(a)});
          }
      }

      Control_Saver(const Control_Saver &) = delete;
      Control_Saver & operator=(const Control_Saver &) = delete;

      /// Put the control bits and the counters back.
      ~Control_Saver()
      {
        for (size_t i = 0; i < nodes.size(); ++i)
          {
            NODE_BITS(nodes(i).item) = nodes(i).bits;
            NODE_COUNTER(nodes(i).item) = nodes(i).counter;
          }
        for (size_t i = 0; i < arcs.size(); ++i)
          {
            ARC_BITS(arcs(i).item) = arcs(i).bits;
            ARC_COUNTER(arcs(i).item) = arcs(i).counter;
          }
      }
    };

    // The shortest path from source to target, without the forbidden
    // nodes and arcs, in out. False if there is none, or if its cost does
    // not fit, which sets beyond.
    template <AlephGraph GT, ArcDistance<GT> Distance, ArcFilter<GT> SA>
    bool shortest_path_filtered(const GT & g,
                                typename GT::Node *source,
                                typename GT::Node *target,
                                Distance distance,
                                SA sa,
                                const DynSetTree<typename GT::Node *> *forbidden_nodes,
                                const DynSetTree<typename GT::Arc *> *forbidden_arcs,
                                Path_State<GT, typename Distance::Distance_Type> & out,
                                bool & beyond)
    {
      using Cost_Type = typename Distance::Distance_Type;
      using Filter = Filtered_Show_Arc<GT, SA>;

      if (forbidden_nodes != nullptr and
          (forbidden_nodes->contains(source) or forbidden_nodes->contains(target)))
        return false;

      if (source == target)
        {
          out = Path_State<GT, Cost_Type>();
          out.total_cost = Cost_Type{0};
          out.nodes.append(source);
          return true;
        }

      Cookie_Saver<GT> cookie_saver(const_cast<GT &>(g), true, true);
      const_cast<GT &>(g).reset_nodes();
      const_cast<GT &>(g).reset_arcs();

      Filter filter{&g, sa, forbidden_nodes, forbidden_arcs};
      Dijkstra_Min_Paths<GT, Distance, Node_Arc_Iterator, Filter> dijkstra(distance, filter);

      Path<GT> shortest(g);
      Cost_Type dist{};
      try
        {
          dist = dijkstra(g, source, target, shortest);
        }
      // target is reached only beyond max(); an overflow_error of distance
      // or of sa passes on
      catch (const shortest_path_detail::Beyond_Max_Error &)
        {
          beyond = true;
          return false;
        }
      if (shortest.is_empty()) // max() is a cost too
        return false;

      out = path_to_state<GT, Cost_Type>(shortest, dist);
      return true;
    }


    // The cost of arcs in total, if it fits
    template <AlephGraph GT, ArcDistance<GT> Distance>
    bool cost_of_arcs_if_fits(const DynList<typename GT::Arc *> & arcs,
                              Distance distance,
                              typename Distance::Distance_Type & total)
    {
      total = typename Distance::Distance_Type{0};
      for (auto it = arcs.get_it(); it.has_curr(); it.next_ne())
        if (not shortest_path_detail::add_if_fits(total, distance(it.get_curr_ne()), total))
          return false;
      return true;
    }


    // Throws if the cost of one of the paths that were found, which name
    // names, is a floating one that overflowed: as the weights are finite,
    // an infinite one
    template <AlephGraph GT, typename Cost_Type>
    void check_costs_fit(const Array<Path_State<GT, Cost_Type>> & found, const char * name)
    {
      if constexpr (std::is_floating_point_v<Cost_Type>)
        for (size_t i = 0; i < found.size(); ++i)
          ah_overflow_error_if(std::isinf(found(i).total_cost))
            << name << " " << i + 1 << " does not fit in its type";
    }


    template <AlephGraph GT, typename Cost_Type>
    Path_State<GT, Cost_Type>
    compose_candidate(const Path_Snapshot<GT, Cost_Type> & base_path,
                      const size_t spur_index,
                      const Path_State<GT, Cost_Type> & spur_state)
    {
      Path_State<GT, Cost_Type> candidate;

      for (size_t i = 0; i <= spur_index; ++i)
        candidate.nodes.append(base_path.nodes[i]);

      for (size_t i = 0; i < spur_index; ++i)
        candidate.arcs.append(base_path.arcs[i]);

      bool first_spur_node = true;
      for (auto it = spur_state.nodes.get_it(); it.has_curr(); it.next_ne())
        {
          if (first_spur_node)
            {
              first_spur_node = false;
              continue;
            }

          candidate.nodes.append(it.get_curr_ne());
        }

      for (auto it = spur_state.arcs.get_it(); it.has_curr(); it.next_ne())
        candidate.arcs.append(it.get_curr_ne());

      return candidate;
    }


    template <AlephGraph GT, typename Cost_Type>
    Path_State<GT, Cost_Type>
    compose_general_candidate(const Path_Snapshot<GT, Cost_Type> & base_path,
                              const size_t spur_index,
                              typename GT::Arc * deviation_arc,
                              typename GT::Node * deviation_next_node,
                              const Path_State<GT, Cost_Type> & suffix_state)
    {
      Path_State<GT, Cost_Type> candidate;

      for (size_t i = 0; i <= spur_index; ++i)
        candidate.nodes.append(base_path.nodes[i]);

      for (size_t i = 0; i < spur_index; ++i)
        candidate.arcs.append(base_path.arcs[i]);

      candidate.arcs.append(deviation_arc);
      candidate.nodes.append(deviation_next_node);

      bool first_suffix_node = true;
      for (auto it = suffix_state.nodes.get_it(); it.has_curr(); it.next_ne())
        {
          if (first_suffix_node)
            {
              first_suffix_node = false;
              continue;
            }

          candidate.nodes.append(it.get_curr_ne());
        }

      for (auto it = suffix_state.arcs.get_it(); it.has_curr(); it.next_ne())
        candidate.arcs.append(it.get_curr_ne());

      return candidate;
    }


    // Adds to candidates the deviations of base_path that are not
    // there or in accepted. One whose cost does not fit is left out, and
    // sets beyond.
    template <AlephGraph GT, ArcDistance<GT> Distance, ArcFilter<GT> SA, typename Cost_Type>
    void generate_general_deviation_candidates(
        const GT & g,
        const Path_State<GT, Cost_Type> & base_path,
        typename GT::Node * target,
        const Suffix_Index<GT, Cost_Type> & suffix_index,
        Distance distance,
        SA sa,
        const Array<Path_State<GT, Cost_Type>> & accepted,
        Array<Path_State<GT, Cost_Type>> & candidates,
        bool & beyond)
    {
      using Node = typename GT::Node;
      using Arc = typename GT::Arc;

      if (base_path.arcs.is_empty())
        return;

      const Path_Snapshot<GT, Cost_Type> base_snapshot =
          make_path_snapshot<GT, Cost_Type>(base_path);

      Cost_Type prefix_cost = Cost_Type{0};
      const size_t arc_count = base_snapshot.arcs.size();

      // At every node of the path, its last one too: a walk may go on from
      // the target and come back to it
      for (size_t spur_index = 0; spur_index <= arc_count; ++spur_index)
        {
          Node * spur_node = base_snapshot.nodes[spur_index];
          Arc * base_arc = spur_index < arc_count ? base_snapshot.arcs[spur_index] : nullptr;

          for (Node_Arc_Iterator<GT, SA> it(spur_node, sa); it.has_curr(); it.next_ne())
            {
              Arc * deviation_arc = it.get_current_arc_ne();
              if (deviation_arc == base_arc)
                continue;

              Node * deviation_next_node = it.get_tgt_node();
              auto * dist_of_next = suffix_index.dist_to_target.search(deviation_next_node);
              if (dist_of_next == nullptr) // it does not reach target, or only beyond max()
                {
                  if (not suffix_index.beyond_max.is_empty()
                      and suffix_index.beyond_max.contains(deviation_next_node))
                    beyond = true;
                  continue;
                }
              const Cost_Type suffix_dist = dist_of_next->second;

              Path_State<GT, Cost_Type> suffix_state;
              if (not build_suffix_state(g,
                                         suffix_index,
                                         deviation_next_node,
                                         target,
                                         suffix_state))
                continue;

              Cost_Type through{}, total{};
              if (not shortest_path_detail::add_if_fits(
                      prefix_cost, distance(deviation_arc), through)
                  or not shortest_path_detail::add_if_fits(through, suffix_dist, total))
                {
                  beyond = true;
                  continue;
                }

              Path_State<GT, Cost_Type> candidate =
                  compose_general_candidate<GT, Cost_Type>(
                      base_snapshot,
                      spur_index,
                      deviation_arc,
                      deviation_next_node,
                      suffix_state);

              candidate.total_cost = total;

              if (not contains_path(accepted, candidate)
                  and not contains_path(candidates, candidate))
                candidates.append(candidate);
            }

          if (base_arc != nullptr)
            prefix_cost = shortest_path_detail::checked_add(
                prefix_cost,
                distance(base_arc));
        }
    }
  } // namespace k_shortest_paths_detail


  /** @brief Compute k shortest loopless paths using Yen's algorithm.
   *
   *  Returns up to `k` simple paths ordered by non-decreasing total cost.
   *  If fewer than `k` paths exist, all available paths are returned.
   *
   *  @tparam GT Graph type.
   *  @tparam Distance Arc cost accessor (`Distance::Distance_Type` required).
   *  @tparam SA Arc filter.
   *
   *  @param[in] g Graph.
   *  @param[in] source Source node.
   *  @param[in] target Target node.
   *  @param[in] k Maximum number of paths to return.
   *  @param[in] distance Arc cost accessor.
   *  @param[in] sa Arc filter.
   *
   *  @return `DynList<K_Shortest_Path_Item<GT, Cost_Type>>`.
   *
   *  @exception domain_error If `source` or `target` is null, or if negative
   *                          weights are detected.
   *  @exception overflow_error If the cost of one of the first k paths
   *                            does not fit in `Distance_Type`. A path
   *                            beyond the first k whose cost does not fit
   *                            throws nothing. In a floating type, a cost
   *                            that adds up to infinity does not fit.
   *
   *  @par Complexity
   *  O(k * V * (E + V log V) + k² * V) in the worst case, and the comparison
   *  of each candidate with those that wait: at each of the k
   *  iterations up to V spur nodes are tried, each requiring a
   *  Dijkstra run on the filtered graph.
   *
   *  @note This implementation is NOT thread-safe due to internal use of
   *        `const_cast` and `Cookie_Saver` that mutate node/arc cookies on the
   *        graph object passed as `g`.  Concurrent access to the same graph
   *        from multiple threads will cause data races.
   *
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            ArcDistance<GT> Distance = Dft_Dist<GT>,
            ArcFilter<GT> SA = Dft_Show_Arc<GT>>
    requires std::is_arithmetic_v<typename Distance::Distance_Type>
  DynList<K_Shortest_Path_Item<GT, typename Distance::Distance_Type>>
  yen_k_shortest_paths(const GT & g,
                       typename GT::Node *source,
                       typename GT::Node *target,
                       const size_t k,
                       Distance distance = Distance(),
                       SA sa = SA())
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    using Cost_Type = typename Distance::Distance_Type;
    using Item = K_Shortest_Path_Item<GT, Cost_Type>;
    using State = k_shortest_paths_detail::Path_State<GT, Cost_Type>;

    DynList<Item> result;
    if (k == 0)
      return result;

    ah_domain_error_if(source == nullptr) << "yen_k_shortest_paths(): source is null";
    ah_domain_error_if(target == nullptr) << "yen_k_shortest_paths(): target is null";

    k_shortest_paths_detail::validate_non_negative_weights(g, distance, sa);

    if (source == target)
      {
        Item item;
        item.total_cost = Cost_Type{0};
        item.path = Path<GT>(g, source);
        result.append(item);
        return result;
      }

    Array<State> accepted;
    Array<State> candidates;
    accepted.reserve(k);
    candidates.reserve(k * 2 + 1);

    // The tree that another algorithm painted in g stays
    const k_shortest_paths_detail::Control_Saver<GT> control_saver(g);

    // A path whose cost does not fit was left out; the spur paths are
    // searched only while more paths are asked
    bool beyond = false;
    State first;
    if (not k_shortest_paths_detail::shortest_path_filtered<GT, Distance, SA>(
          g, source, target, distance, sa, nullptr, nullptr, first, beyond))
      {
        ah_overflow_error_if(beyond)
          << "yen_k_shortest_paths(): the cost of the path 1 does not fit in its type";
        return result;
      }

    accepted.append(first);

    for (size_t kth = 1; kth < k; ++kth)
      {
        const State & previous = accepted.get_last();
        const auto previous_snapshot =
            k_shortest_paths_detail::make_path_snapshot<GT, Cost_Type>(previous);
        if (previous_snapshot.nodes.size() < 2)
          break;

        Array<k_shortest_paths_detail::Path_Snapshot<GT, Cost_Type>>
            accepted_snapshots;
        accepted_snapshots.reserve(accepted.size());
        for (const State & p: accepted)
          accepted_snapshots.append(
              k_shortest_paths_detail::make_path_snapshot<GT, Cost_Type>(p));

        for (size_t spur_index = 0; spur_index + 1 < previous_snapshot.nodes.size();
             ++spur_index)
          {
            Node *spur_node = previous_snapshot.nodes[spur_index];

            DynSetTree<Node *> forbidden_nodes;
            DynSetTree<Arc *> forbidden_arcs;

            for (size_t i = 0; i < spur_index; ++i)
              forbidden_nodes.insert(previous_snapshot.nodes[i]);

            for (size_t p_idx = 0; p_idx < accepted_snapshots.size(); ++p_idx)
              {
                const auto & p_snapshot = accepted_snapshots[p_idx];
                if (k_shortest_paths_detail::same_prefix_nodes(
                        p_snapshot, previous_snapshot, spur_index))
                  forbidden_arcs.insert(p_snapshot.arcs[spur_index]);
              }

            State spur_state;
            if (not k_shortest_paths_detail::shortest_path_filtered<GT, Distance, SA>(
               g,
               spur_node,
               target,
               distance,
               sa,
               &forbidden_nodes,
               &forbidden_arcs,
               spur_state,
               beyond))
              continue;

            State candidate =
                k_shortest_paths_detail::compose_candidate(
                    previous_snapshot, spur_index, spur_state);
            if (not k_shortest_paths_detail::cost_of_arcs_if_fits<GT, Distance>(
                  candidate.arcs, distance, candidate.total_cost))
              {
                beyond = true;
                continue;
              }

            if (not k_shortest_paths_detail::contains_path(accepted, candidate)
                and not k_shortest_paths_detail::contains_path(candidates, candidate))
              candidates.append(candidate);
          }

        if (candidates.is_empty())
          break;

        size_t best_idx = 0;
        for (size_t i = 1; i < candidates.size(); ++i)
          if (candidates[i].total_cost < candidates[best_idx].total_cost)
            best_idx = i;

        State best = candidates[best_idx];
        if (best_idx + 1 < candidates.size())
          candidates[best_idx] = candidates.get_last();
        const auto removed_candidate = candidates.remove_last();
        (void) removed_candidate;

        accepted.append(best);
      }

    // The next path that was asked exists, and its cost does not fit
    ah_overflow_error_if(accepted.size() < k and beyond)
      << "yen_k_shortest_paths(): the cost of the path " << accepted.size() + 1
      << " does not fit in its type";
    k_shortest_paths_detail::check_costs_fit(
      accepted, "yen_k_shortest_paths(): the cost of the path");

    for (const State & state: accepted)
      {
        Item item;
        item.total_cost = state.total_cost;
        item.path = k_shortest_paths_detail::state_to_path(g, state);
        result.append(item);
      }

    return result;
  }


  /** @brief Compute k shortest general (loopy) paths.
   *
   *  Returns up to `k` paths (allowing cycles) ordered by non-decreasing total cost.
   *  If fewer than `k` paths exist, all available paths are returned. A path
   *  may go through `target` before it ends there.
   *
   *  This algorithm uses an Eppstein-style approach: it builds a shortest path tree
   *  towards the target in the reversed graph, then explores path deviations
   *  ordered by cost.
   *
   *  @tparam GT Graph type.
   *  @tparam Distance Arc cost accessor (`Distance::Distance_Type` required).
   *  @tparam SA Arc filter.
   *
   *  @param[in] g Graph.
   *  @param[in] source Source node.
   *  @param[in] target Target node.
   *  @param[in] k Maximum number of paths to return.
   *  @param[in] distance Arc cost accessor.
   *  @param[in] sa Arc filter.
   *
   *  @return `DynList<K_Shortest_Path_Item<GT, Cost_Type>>` containing the paths found.
   *
   *  @throws std::domain_error If `source` or `target` is null.
   *  @throws std::domain_error If negative arc weights are detected.
   *  @throws std::overflow_error If the cost of one of the first k walks
   *          does not fit in `Distance_Type`. A walk beyond the first k
   *          whose cost does not fit throws nothing, and so a node whose
   *          distance to `target` does not fit, if no walk that is asked
   *          goes through it. In a floating type, a cost that adds up to
   *          infinity does not fit; next to the largest number this depends
   *          on the order of the additions. Those of the first path follow
   *          its arcs; to the cost of a walk that leaves another one, up to
   *          the arc where it leaves it, the distance from there to
   *          `target` is added at once.
   *
   *  @par Complexity
   *  O(E + V log V) for the suffix tree. Then the cost of the shortest path
   *  of each node to `target` is added up apart, and for each arc of the path
   *  those that enter the same node are searched: O(V²) in a chain, and also
   *  in a star whose arcs enter `target`. Each of the k paths goes through
   *  the arcs that leave it, and compares each candidate with those found
   *  before.
   *
   *  @note This implementation is NOT thread-safe due to internal use of
   *        static thread-local storage for reverse graph traversal.
   *
   *  @note **source == target limitation**: when `source` and `target` are the
   *        same node the function returns exactly one result — the trivial
   *        zero-cost path — regardless of `k`.  Loopy cycles through `source`
   *        are not enumerated because `generate_general_deviation_candidates`
   *        exits immediately on an empty-arc base path.  If cycle enumeration
   *        from a self-loop origin is required, call the function with a
   *        distinct dummy source or implement a dedicated cycle-seeding pass.
   *
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            ArcDistance<GT> Distance = Dft_Dist<GT>,
            ArcFilter<GT> SA = Dft_Show_Arc<GT>>
    requires std::is_arithmetic_v<typename Distance::Distance_Type>
  DynList<K_Shortest_Path_Item<GT, typename Distance::Distance_Type>>
  eppstein_k_shortest_paths(const GT & g,
                            typename GT::Node *source,
                            typename GT::Node *target,
                            const size_t k,
                            Distance distance = Distance(),
                            SA sa = SA())
  {
    using Cost_Type = typename Distance::Distance_Type;
    using Item = K_Shortest_Path_Item<GT, Cost_Type>;
    using State = k_shortest_paths_detail::Path_State<GT, Cost_Type>;

    DynList<Item> result;
    if (k == 0)
      return result;

    ah_domain_error_if(source == nullptr) << "eppstein_k_shortest_paths(): source is null";
    ah_domain_error_if(target == nullptr) << "eppstein_k_shortest_paths(): target is null";

    k_shortest_paths_detail::validate_non_negative_weights(g, distance, sa);

    if (source == target)
      {
        Item item;
        item.total_cost = Cost_Type{0};
        item.path = Path<GT>(g, source);
        result.append(item);
        return result;
      }

    Array<State> accepted;
    Array<State> candidates;
    accepted.reserve(k);
    candidates.reserve(k * 3 + 1);

    // The tree that another algorithm painted in g stays
    const k_shortest_paths_detail::Control_Saver<GT> control_saver(g);

    const auto suffix_index =
        k_shortest_paths_detail::build_suffix_index<GT, Distance, SA>(
            g, target, distance, sa);

    State first;
    if (not k_shortest_paths_detail::build_suffix_state<GT, Cost_Type>(
            g, suffix_index, source, target, first))
      {
        // source reaches target only beyond max(): no walk fits
        ah_overflow_error_if(suffix_index.beyond_max.contains(source))
          << "eppstein_k_shortest_paths(): the cost of the walk 1 does not fit in its type";
        return result;
      }

    // A walk whose cost does not fit was left out; the deviations are
    // made only while more walks are asked, so that a walk that was not
    // asked does not throw
    bool beyond = false;
    accepted.append(first);
    if (accepted.size() < k)
      k_shortest_paths_detail::generate_general_deviation_candidates<GT, Distance, SA, Cost_Type>(
          g, first, target, suffix_index, distance, sa, accepted, candidates, beyond);

    while (accepted.size() < k and not candidates.is_empty())
      {
        size_t best_idx = 0;
        for (size_t i = 1; i < candidates.size(); ++i)
          if (candidates[i].total_cost < candidates[best_idx].total_cost)
            best_idx = i;

        State best = candidates[best_idx];
        if (best_idx + 1 < candidates.size())
          candidates[best_idx] = candidates.get_last();
        const auto removed_candidate = candidates.remove_last();
        (void) removed_candidate;

        if (k_shortest_paths_detail::contains_path(accepted, best))
          continue;

        accepted.append(best);
        if (accepted.size() < k)
          k_shortest_paths_detail::generate_general_deviation_candidates<GT, Distance, SA, Cost_Type>(
              g, best, target, suffix_index, distance, sa, accepted, candidates, beyond);
      }

    // The next walk that was asked exists, and its cost does not fit
    ah_overflow_error_if(accepted.size() < k and beyond)
      << "eppstein_k_shortest_paths(): the cost of the walk " << accepted.size() + 1
      << " does not fit in its type";
    k_shortest_paths_detail::check_costs_fit(
      accepted, "eppstein_k_shortest_paths(): the cost of the walk");

    for (const State & state: accepted)
      {
        Item item;
        item.total_cost = state.total_cost;
        item.path = k_shortest_paths_detail::state_to_path(g, state);
        result.append(item);
      }

    return result;
  }


  /** @brief Functor wrapper for Yen's k-shortest loopless paths algorithm.
   *
   *  Stores a distance accessor and arc filter so that repeated calls
   *  on different graphs or node pairs reuse the same configuration.
   *  Delegates to `yen_k_shortest_paths<GT, Distance, SA>`.
   *
   *  @tparam GT       Graph type (undirected or digraph).
   *  @tparam Distance Arc cost accessor; must expose `Distance_Type` and
   *                   `operator()(Arc*)`.  Defaults to `Dft_Dist<GT>`.
   *  @tparam SA       Arc filter functor.  Defaults to `Dft_Show_Arc<GT>`.
   *
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            ArcDistance<GT> Distance = Dft_Dist<GT>,
            ArcFilter<GT> SA = Dft_Show_Arc<GT>>
  class Yen_K_Shortest_Paths
  {
    Distance distance_;
    SA sa_;

  public:
    Yen_K_Shortest_Paths(Distance distance = Distance(),
                         SA sa = SA())
      : distance_(std::move(distance)),
        sa_(std::move(sa))
    {
      // empty
    }

    /** @brief Compute k shortest loopless paths.
     *
     *  Wrapper for `yen_k_shortest_paths<GT, Distance, SA>` using the
     *  stored distance accessor and arc filter.
     *
     *  @param[in] g      Graph to search.
     *  @param[in] source Source node.
     *  @param[in] target Target node.
     *  @param[in] k      Maximum number of paths to return.
     *
     *  @return `DynList<K_Shortest_Path_Item<GT, typename Distance::Distance_Type>>`
     *          containing up to `k` simple paths in non-decreasing cost order.
     *          Fewer than `k` entries are returned when fewer paths exist.
     *
     *  @throws std::domain_error If `source` or `target` is null.
     *  @throws std::domain_error If negative arc weights are detected.
     *  @throws std::overflow_error As `yen_k_shortest_paths`.
     *
     *  @par Complexity
     *  O(k * V * (E + V log V) + k² * V) in the worst case, and the comparison
     *  of each candidate with those that wait.
     *  Same as `yen_k_shortest_paths`.
     *
     *  @note This implementation is NOT thread-safe due to internal use of
     *        `const_cast` and `Cookie_Saver` that mutate node/arc cookies on
     *        the graph object passed as `g`.  Concurrent access to the same
     *        graph from multiple threads will cause data races.
     */
    DynList<K_Shortest_Path_Item<GT, typename Distance::Distance_Type>>
    operator()(const GT & g,
               typename GT::Node *source,
               typename GT::Node *target,
               const size_t k) const
      requires std::is_arithmetic_v<typename Distance::Distance_Type>
    {
      return yen_k_shortest_paths<GT, Distance, SA>(
                                                    g, source, target, k, distance_, sa_);
    }
  };


  /** @brief Functor wrapper for Eppstein-style k-shortest paths API.
   *
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            ArcDistance<GT> Distance = Dft_Dist<GT>,
            ArcFilter<GT> SA = Dft_Show_Arc<GT>>
  class Eppstein_K_Shortest_Paths
  {
    Distance distance_;
    SA sa_;

  public:
    Eppstein_K_Shortest_Paths(Distance distance = Distance(),
                              SA sa = SA())
      : distance_(std::move(distance)),
        sa_(std::move(sa))
    {
      // empty
    }

    /** @brief Compute k shortest general (loopy) paths.
     *
     *  Wrapper for `eppstein_k_shortest_paths` using the stored distance and filter.
     *
     *  @param[in] g Graph.
     *  @param[in] source Source node.
     *  @param[in] target Target node.
     *  @param[in] k Maximum number of paths to return.
     *
     *  @return `DynList<K_Shortest_Path_Item<GT, Cost_Type>>` containing the paths found.
     *
     *  @throws std::domain_error If `source` or `target` is null.
     *  @throws std::domain_error If negative arc weights are detected.
     *  @throws std::overflow_error As `eppstein_k_shortest_paths`.
     *
     *  @par Complexity
     *  Same as `eppstein_k_shortest_paths`.
     *
     *  @note This implementation is NOT thread-safe.
     */
    DynList<K_Shortest_Path_Item<GT, typename Distance::Distance_Type>>
    operator()(const GT & g,
               typename GT::Node *source,
               typename GT::Node *target,
               const size_t k) const
      requires std::is_arithmetic_v<typename Distance::Distance_Type>
    {
      return eppstein_k_shortest_paths<GT, Distance, SA>(
                                                         g, source, target, k, distance_, sa_);
    }
  };
} // namespace Aleph

# endif // K_SHORTEST_PATHS_H
