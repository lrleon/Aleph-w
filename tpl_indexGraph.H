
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


/** @file tpl_indexGraph.H
 *  @brief Graph indexing utilities for O(log n) node/arc lookup.
 *
 *  @par Example: Fast node lookup by value
 *  @code
 *  using GT = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
 *  GT g;
 *  Index_Graph<GT> idx(g);
 *  
 *  // Insert nodes
 *  auto n1 = idx.insert_node(100);
 *  auto n2 = idx.insert_node(200);
 *  auto n3 = idx.insert_node(300);
 *  
 *  // O(log n) search by value
 *  auto found = idx.search_node(200);
 *  if (found)
 *    cout << "Found node: " << found->get_info() << endl;
 *  @endcode
 *
 *  @par Example: Fast arc lookup
 *  @code
 *  idx.insert_arc(n1, n2, 12);
 *  
 *  // O(log n) arc search
 *  auto arc = idx.search_arc(n1, n2);
 *  if (arc)
 *    cout << "Arc weight: " << arc->get_info() << endl;
 *  @endcode
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_INDEXGRAPH
# define TPL_INDEXGRAPH

# include <memory>
# include <utility>

# include <ahSort.H>
# include <tpl_array.H>
# include <tpl_indexNode.H>
# include <tpl_indexArc.H>

# include <ah-errors.H>

namespace Aleph
{

  /** Builds node and arc indices for fast lookup and retrieval.

      Index_Graph indexes nodes and arcs for the sake of their
      fast retrieval.

      To make it easier and safer to use, Index_Graph offers the
      classic topological operations of a graph: insert_node(),
      insert_arc(), etc.

      The class takes the following type parameters:
      -# GT: the graph type, based on List_Graph
      -# Compare: comparison class for the nodes' indexing key. This
      class's contract is to implement operator () like this:
      \code
          template <class GT>
          struct Dft_Node_Cmp
          {
            bool
            operator () (typename GT::Node * p1, typename GT::Node * p2) const
            {
              // access the nodes and compare according to the desired field
            }
         };
      \endcode

      By default this class is programmed to compare the value
      returned by get_info() on each node. For that, the < operator
      of type GT::Node_Type must be implemented
      -# Tree: the type of binary search tree used internally to
      index the keys. Treaps are used by default
      .

      @see IndexArc IndexNode

      @ingroup Graphs
      @author Leandro Rabindranath León (lrleon at ula dot ve)
      @author Alejandro Mujica (aledrums at gmail dot com)
  */
template <class GT, class Compare = Dft_Node_Cmp<GT>,
          template <class /* Key */, class /* Compare */> class Tree = Treap>
class Index_Graph
{
private:

  typedef typename GT::Arc GT_Arc;
  typedef typename GT::Node GT_Node;
  typedef typename GT::Arc_Type GT_Arc_Type;
  typedef typename GT::Node_Type GT_Node_Type;

  GT &                         g;
  IndexNode<GT, Compare, Tree> idx_node;
  IndexArc<GT, Tree>           idx_arc;

public:

      /// Creates an index of the graph: nodes and arcs are indexed.
  Index_Graph(GT & __g) : g(__g), idx_node(__g), idx_arc(__g)
  {
    // empty
  }

  /** Gives the node of an info: the one that the index has, or a new
      one, which it inserts into the graph and into the index.

      @param[in] info information to be copied into the node.
      @return pointer to the node of the index with the key of `info`.
      @throw bad_alloc if there is not enough memory; then the graph and
      the index are as they were.
      @note Before 7.11.2, with a key that the index had, it inserted into
      the graph another node, which the index did not see.
   */
  GT_Node * insert_node(const GT_Node_Type & info)
  {
    return idx_node.insert_in_graph(info);
  }

  /** Creates a new arc between two nodes and inserts it into the graph
      and the index.

      @param[in] src source node.
      @param[in] tgt target node.
      @param[in] info information to be copied into the arc. By default
      it is whatever the GT_Arc_Type() constructor gives.
      @return pointer to the new arc.
      @throw domain_error if a node is null or is not in the index, also if
      this one has another node with its key; then nothing changes.
      @throw bad_alloc if there is not enough memory.
      @note Before 7.11.2 a node of another graph went in as an end if the
      index had one with its key.
   */
  GT_Arc * insert_arc(GT_Node * src, GT_Node * tgt,
                      const GT_Arc_Type & info = GT_Arc_Type())
  {
    ah_domain_error_if(not idx_node.has(src))
        << "src node not in index";

    ah_domain_error_if(not idx_node.has(tgt))
        << "tgt node not in index";

    return idx_arc.insert_in_graph(src, tgt, info);
  }

  /** Looks up a node in the index.

      @param[in] p pointer to the node.
      @return pointer to the node if it is found in the index; nullptr
      otherwise.
  */
  GT_Node * search_node(GT_Node * p)
  {
    return idx_node.search(p);
  }

  /** Looks up a node in the index.

      @param[in] info information by which the node will be searched for.
      @return pointer to the node if it is found in the index; nullptr
      otherwise.
      @warning Keep in mind that the lookup is performed according to
      the implementation of the Compare comparison class passed at
      instantiation time.
  */
  GT_Node * search_node(const GT_Node_Type & info)
  {
    return idx_node.search(info);
  }

  /** Looks up an arc in the index given its two nodes.

      @param[in] src pointer to the source node.
      @param[in] tgt pointer to the target node.
      @return pointer to the arc if it is found in the index; nullptr
      otherwise.
  */
  GT_Arc * search_arc(GT_Node * src, GT_Node * tgt)
  {
    return idx_arc.search(src, tgt);
  }

  /** Removes node p and its arcs from the graph and from the index.

      @param[in] p pointer to the node to remove
      @throw domain_error if the node is null or is not in the index, also
      if this one has another node with its key; then nothing changes.
  */
  void remove_node(GT_Node * p)
  {
    ah_domain_error_if(not idx_node.take_out(p))
      << "Index_Graph::remove_node: the node is not in the index";

    // The arcs that go with the node, those of its list and, in a digraph,
    // whose lists hold the arcs out, those that come in from other nodes.
    // Without them, the removal of the node from the graph asks for no
    // memory: the graph cannot keep a node that the index has lost
    graph_index_detail::remove_arcs_of(g, p, [this] (GT_Arc * a) { idx_arc.remove_from_graph(a); });
    g.remove_node(p);
  }

  /// Removes arc a from the graph and from the index
  void remove_arc(GT_Arc * a)
  {
    return idx_arc.remove_from_graph(a);
  }

  /// Returns the number of arcs the index contains.
  size_t get_num_arcs() const { return idx_arc.size(); }

  /// Returns the number of nodes the index contains.
  size_t get_num_nodes() const { return idx_node.size(); }
};

  /// The parts of are_equal()
  namespace are_equal_detail
  {
    /// An arc, with the places of its ends among the nodes in order
    template <class GT>
    struct Placed_Arc
    {
      size_t src = 0;                   ///< that of its source, or the first one
      size_t tgt = 0;                   ///< that of its target, or the last one
      typename GT::Arc * arc = nullptr; ///< the arc

      /// Whether its ends go before those of `a`
      bool operator < (const Placed_Arc & a) const noexcept
      {
        return src < a.src or (src == a.src and tgt < a.tgt);
      }
    };

    /** The nodes of a graph, in the order of their infos.

        @tparam GT the graph type.
        @param[in] g the graph.
        @return the nodes.
        @throw bad_alloc if there is not enough memory.
    */
    template <class GT>
    Array<typename GT::Node *> nodes_in_order(const GT & g)
    {
      auto nodes = Array<typename GT::Node *>::create_reserved(g.get_num_nodes());
      for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
        nodes.append(it.get_curr_ne());
      in_place_sort(nodes, Dft_Node_Cmp<GT>());
      return nodes;
    }

    /** The arcs of a graph, in the order of the places of their ends.

        If the graph is not directed, the first end of an arc is the one
        whose place is less.

        @tparam GT the graph type.
        @param[in] g the graph.
        @param[in] nodes its nodes, in the order of their infos, all of them
        different.
        @return the arcs.
        @throw bad_alloc if there is not enough memory.
    */
    template <class GT>
    Array<Placed_Arc<GT>> arcs_in_order(const GT & g, const Array<typename GT::Node *> & nodes)
    {
      // p is among those from low to high - 1
      auto place_of = [&nodes, less = Dft_Node_Cmp<GT>()] (typename GT::Node * p)
        {
          size_t low = 0;
          for (size_t high = nodes.size(); high - low > 1; )
            if (const size_t middle = low + (high - low) / 2; less(p, nodes(middle)))
              high = middle;
            else
              low = middle;
          return low;
        };

      auto arcs = Array<Placed_Arc<GT>>::create_reserved(g.get_num_arcs());
      for (Arc_Iterator<GT> it(g); it.has_curr(); it.next_ne())
        {
          typename GT::Arc * a = it.get_curr_ne();
          size_t src = place_of(g.get_src_node(a)), tgt = place_of(g.get_tgt_node(a));
          if (not g.is_digraph() and tgt < src)
            std::swap(src, tgt);
          arcs.append(Placed_Arc<GT>{src, tgt, a});
        }
      in_place_sort(arcs);
      return arcs;
    }
  } // namespace are_equal_detail

  // Documented in tpl_graph.H, which declares it
  template <AlephGraph GT> inline
  bool are_equal(const GT & g1, const GT & g2)
  {
    if (std::addressof(g1) == std::addressof(g2))
      return true;

    if (g1.vsize() != g2.vsize() or g1.esize() != g2.esize() or g1.is_digraph() != g2.is_digraph())
      return false;

    // The infos of the nodes: the two graphs must have the same ones, and
    // then each one must tell a node from the others
    const auto nodes1 = are_equal_detail::nodes_in_order(g1);
    const auto nodes2 = are_equal_detail::nodes_in_order(g2);
    const Dft_Node_Cmp<GT> less{};
    bool repeated = false;
    for (size_t i = 0; i < nodes1.size(); ++i)
      {
        if (less(nodes1(i), nodes2(i)) or less(nodes2(i), nodes1(i)))
          return false;
        repeated = repeated or (i > 0 and not less(nodes1(i - 1), nodes1(i)));
      }
    ah_domain_error_if(repeated)
      << "are_equal: some nodes have the same info, which does not tell one from another";

    // The arcs between each two nodes, in any order: the next one of g1 is
    // matched with one of g2 that is still free, which goes to its place
    const auto arcs1 = are_equal_detail::arcs_in_order(g1, nodes1);
    auto arcs2 = are_equal_detail::arcs_in_order(g2, nodes2);
    for (size_t i = 0; i < arcs1.size(); ++i)
      {
        size_t j = i;
        while (j < arcs2.size() and not (arcs1(i) < arcs2(j)) and not (arcs2(j) < arcs1(i))
               and not (arcs2(j).arc->get_info() == arcs1(i).arc->get_info()))
          ++j;
        if (j == arcs2.size() or arcs1(i) < arcs2(j) or arcs2(j) < arcs1(i))
          return false;
        std::swap(arcs2(i), arcs2(j));
      }
    return true;
  }

}

# endif // TPL_INDEXGRAPH


