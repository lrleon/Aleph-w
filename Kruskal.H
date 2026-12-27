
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


/** @file Kruskal.H
 *  @brief Kruskal's minimum spanning tree algorithm.
 *
 *  Implements Kruskal's algorithm for finding minimum spanning trees
 *  using union-find data structure. Sorts edges by weight and greedily
 *  adds edges that don't create cycles. O(E log E) complexity.
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

# ifndef KRUSKAL_H
# define KRUSKAL_H

# include <ah-graph-concepts.H>

# include <ahFunction.H>
# include <tpl_agraph.H>
# include <tpl_array.H>
# include <tpl_sort_utils.H>
# include <tpl_graph_utils.H>
# include <tpl_test_acyclique.H>
# include <tpl_union.H>
# include <ah-errors.H>

namespace Aleph
{
  /** @brief Computes the minimum spanning tree of a graph using
      Kruskal's algorithm.

      Kruskal's algorithm is recommended for sparse graphs. It works
      by sorting all arcs by weight and greedily adding arcs that
      don't form a cycle.

      The procedure is parameterized with the following specifications:
      -# GT: The graph type based on List_Graph.
      -# Distance<GT>: The arc weight accessor class that must export
         the following attributes:
        -# typedef Distance<GT>::Distance_Type: The data type that
           represents an arc weight.
        -# Distance<GT>::Distance_Type operator()(typename GT::Arc *a):
           Returns the weight value of arc a.
        -# Distance<GT>::Max_Distance: Static constant representing the
           maximum distance value that an algorithm would consider as
           infinity.
        -# typename Distance<GT>::Zero_Distance: Static constant
           corresponding to the neutral element of addition. Traditionally,
           in the vast majority of cases, this is zero.
        .
      -# SA: Arc filter for arc iterators.
      .
      The weights are read through a `const` object of Distance, whose call
      operator must be `const`.

      @note The filter must not read the `Spanning_Tree` mark, nor the
            counters of the nodes, which the algorithm uses. See "What a
            filter may read" in ITERATOR_FILTERS.md.

      Time complexity: O(V + E log E) where V is the number of nodes and E
      that of arcs.
      Space complexity: O(V) for the Union-Find structure.

      @see Prim_Min_Spanning_Tree
      @ingroup Graphs
  */
  template <AlephGraph GT,
            class Distance = Dft_Dist<GT>,
            ArcFilter<GT> SA = Dft_Show_Arc<GT>>
  class Kruskal_Min_Spanning_Tree
  {
    Distance dist;
    SA sa;
    bool painted;

    /// @brief Helper struct for initializing node counters during DFS.
    struct Init_Node
    {
      long count;

      Init_Node() noexcept : count(0) { /* empty */ }

      void operator ()(const GT &, typename GT::Node *p) noexcept
      {
        NODE_COUNTER(p) = count++;
        NODE_BITS(p).set_bit(Aleph::Spanning_Tree, false);
      }
    };

    static bool arc_is_in_tree(Fixed_Relation & tree, long i, long j) noexcept
    {
      return tree.are_connected(i, j);
    }

  public:
    /** @brief Constructor.

        The algorithm keeps its own copies of the distance accessor and of
        the arc filter.

        @param __dist Distance accessor for arc weights.
        @param __sa Arc filter for arc iterators.
    */
    Kruskal_Min_Spanning_Tree(Distance __dist = Distance(), SA __sa = SA())
      : dist(__dist), sa(__sa), painted(false)
    {
      /* empty */
    }

    /// @brief Returns true if the spanning tree has been painted on the graph.
    [[nodiscard]] bool is_painted() const noexcept { return painted; }

    /// @brief Filter for arcs painted by Kruskal's algorithm.
    template <class G, class GT_SA>
    struct Paint_Filt
    {
      GT_SA & sa;

      Paint_Filt(GT_SA & __sa) : sa(__sa) { /* empty */ }

      /** @brief Whether the filter of the caller shows `a` and `a` is
       *         painted as an arc of the spanning tree.
       *
       *  @param[in] a the arc.
       *  @return true if `sa` shows `a` and `a` has the bit `Spanning_Tree`.
       *  @throws anything that `sa`, called with `a`, or the conversion of
       *          what it returns to `bool` throws; `noexcept` when they
       *          throw nothing.
       */
      bool operator ()(typename G::Arc *a) const
        noexcept(NothrowPredicateWith<GT_SA &, typename G::Arc *&>)
      {
        if (not static_cast<bool>(sa(a)))
          return false;

        return IS_ARC_VISITED(a, Aleph::Spanning_Tree);
      }
    };

    /** @brief Paints the minimum spanning tree arcs on the graph.

        After calling this method, the arcs belonging to the MST are marked
        with the Spanning_Tree bit. Use is_painted() to check if the tree
        has been painted.

        The arcs are sorted in an array of their own, so the order of the
        arcs of g does not change. It maps nothing, and does not touch the
        cookies of g.

        @param[in] g The graph for which to compute the minimum spanning tree.
        @throw domain_error If g is a digraph.
        @throw bad_alloc If there is not enough memory for the array.
    */
    void paint_min_spanning_tree(const GT & g)
    {
      ah_domain_error_if(g.is_digraph()) << "g is a digraph";

      painted = false; // until the end, which an exception may not reach
      g.reset_bit_arcs(Aleph::Spanning_Tree); // clear arc marking bits
      Operate_On_Nodes<GT, Init_Node>()(g, Init_Node());

      // The arcs that sa shows, sorted by distance without moving those of
      // g: List_SGraph keeps its arcs in a set ordered by address, which
      // sort_arcs() could not reorder. The sort is stable, so that equal
      // arcs keep the order of g and every run gives the same tree.
      auto arcs = Array<typename GT::Arc *>::create_reserved(g.get_num_arcs());
      for (Arc_Iterator<GT, SA> it(g, sa); it.has_curr(); it.next_ne())
        arcs.append(it.get_current_arc_ne());

      timsort(arcs, Distance_Compare<GT, Distance>(dist));

      const size_t V = g.get_num_nodes();

      Fixed_Relation tree(V);

      // Traverse the sorted arcs until all nodes are in one component
      for (size_t k = 0; tree.get_num_blocks() > 1 and k < arcs.size(); ++k)
        { // next smallest arc
          auto arc = arcs(k);
          const long i = NODE_COUNTER(g.get_src_node(arc));
          const long j = NODE_COUNTER(g.get_tgt_node(arc));
          if (arc_is_in_tree(tree, i, j))
            continue;

          tree.join(i, j);
          ARC_BITS(arc).set_bit(Aleph::Spanning_Tree, true);
        }

      painted = true;
    }

    /** @brief Paints the MST on g and copies it to a separate tree graph.

        First paints the spanning tree arcs on g, then creates a copy of
        the MST in the tree parameter, mapped through the cookies. The
        cookie of an arc out of the tree is set to `nullptr`.

        @param[in] g The graph for which to compute the minimum spanning tree.
        @param[out] tree The graph where the resulting minimum spanning tree
               will be stored. This graph is cleared once the tree is painted,
               so that the filter, which is called once for each arc, sees
               what it had before.
        @throw bad_alloc If there is not enough memory to construct the tree.
        @throw domain_error If g is a digraph.
    */
    void paint_min_spanning_tree(const GT & g, GT & tree)
    {
      paint_min_spanning_tree(g);

      // The cookies go before the items of tree, to which they may point:
      // an arc out of the new tree maps to nothing, and a node that a
      // failure below leaves without its image, too. The filter has
      // already seen every arc, and is not called again: it may read the
      // cookies
      for (typename GT::Arc_Iterator it(g); it.has_curr(); it.next_ne())
        {
          auto ga = it.get_current_arc_ne();
          ARC_COOKIE(ga) = nullptr;
        }
      for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne())
        {
          typename GT::Node * p = it.get_curr(); // it may give a view
          NODE_COOKIE(p) = nullptr;
        }

      clear_graph(tree); // clear destination graph

      // map_nodes() and map_arcs() would chain a cookie left by an earlier
      // mapping to the new one: they are cleared above
      for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne())
        {
          auto gp = it.get_curr();
          auto tp = insert_copy_of_node(tree, gp);
          GT::map_nodes(gp, tp);
        }

      for (typename GT::Arc_Iterator it(g); it.has_curr(); it.next_ne())
        {
          auto ga = it.get_current_arc_ne();
          if (not IS_ARC_VISITED(ga, Aleph::Spanning_Tree))
            continue;

          auto tsrc = mapped_node<GT>(g.get_src_node(ga));
          auto ttgt = mapped_node<GT>(g.get_tgt_node(ga));
          auto ta = tree.insert_arc(tsrc, ttgt, ga->get_info());
          GT::map_arcs(ga, ta);
        }
    }

    /** @brief Computes the minimum spanning tree using Kruskal's algorithm.

        @param[in] g The graph for which to compute the minimum spanning tree.
        @param[out] tree The graph where the resulting minimum spanning tree
               will be stored. This graph is cleared once the tree is painted.
        @throw bad_alloc If there is not enough memory to construct the tree.
               In this case, the value of tree is indeterminate and not clean.
        @throw domain_error If g is a digraph.
     */
    void operator ()(const GT & g, GT & tree)
    {
      paint_min_spanning_tree(g, tree);
    }

    /** @brief Paints the minimum spanning tree on the graph using Kruskal's
        algorithm.

        After the algorithm completes, the arcs of g that belong to the
        spanning tree are marked with the Spanning_Tree bit.

        @param[in] g The graph for which to compute the minimum spanning tree.
        @throw bad_alloc If there is not enough memory.
        @throw domain_error If g is a digraph.
    */
    void operator ()(const GT & g)
    {
      paint_min_spanning_tree(g);
    }
  };
} // end namespace Aleph

# endif // KRUSKAL_H
