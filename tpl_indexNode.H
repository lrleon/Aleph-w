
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


/** @file tpl_indexNode.H
 *  @brief Node indexing for fast O(log n) lookup by key.
 *
 *  @par Example: Fast node search by value
 *  @code
 *  using GT = List_Graph<Graph_Node<string>, Graph_Arc<int>>;
 *  GT g;
 *  IndexNode<GT> node_index(g);
 *  
 *  // Insert and index nodes
 *  auto alice = node_index.insert_in_graph("Alice");
 *  auto bob = node_index.insert_in_graph("Bob");
 *  auto charlie = node_index.insert_in_graph("Charlie");
 *  
 *  // O(log n) search by value
 *  auto found = node_index.search("Bob");
 *  if (found)
 *    cout << "Found: " << found->get_info() << endl;
 *  @endcode
 *
 *  @par Example: User database with unique IDs
 *  @code
 *  struct User { int id; string name; };
 *  using UserGraph = List_Graph<Graph_Node<User>, Graph_Arc<Empty_Class>>;
 *  
 *  // Custom comparator by ID
 *  struct UserCmp {
 *    bool operator()(UserGraph::Node* a, UserGraph::Node* b) const {
 *      return a->get_info().id < b->get_info().id;
 *    }
 *  };
 *  
 *  IndexNode<UserGraph, UserCmp> users(graph);
 *  // Fast lookup by user ID
 *  @endcode
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_INDEXNODE_H
# define TPL_INDEXNODE_H

# include <type_traits>
# include <utility>

# include <tpl_dynSetTree.H>
# include <tpl_graph.H>
# include <ah-errors.H>

namespace Aleph
{

  /** @brief Default comparison of the nodes of an index: by their infos.
   *
   * IndexNode, Index_Graph and Nodes_Index use it.
   *
   * @tparam GT The graph type.
   */
  template <class GT>
  struct Dft_Node_Cmp
  {
    /// Whether the info of `p1` is less than that of `p2`
    bool
    operator () (typename GT::Node * p1, typename GT::Node * p2) const
    {
      return p1->get_info() < p2->get_info();
    }
  };

  /// What the indexes of nodes and of arcs share
  namespace graph_index_detail
  {
    /** @brief Remove from a graph the arcs of a node, one by one.
     *
     * The removal of a node of a digraph makes a list of its arcs before it
     * removes any, and without memory it throws and the graph is as it was,
     * but not an index that had removed the node already. One by one, the
     * arcs go without asking for memory, but those of a network, which
     * registers the ends that become a source or a sink, and then so does
     * the node, which has none.
     *
     * @tparam GT The graph type.
     * @tparam Remove What removes an arc, given by its pointer.
     * @param[in] g The graph.
     * @param[in] p A node of `g`.
     * @param[in] remove Removes an arc from `g`, and from an index if it has one.
     */
    template <class GT, class Remove>
    void remove_arcs_of(GT & g, typename GT::Node * p, Remove && remove)
    {
      if (not g.is_digraph())
        {
          while (g.get_num_arcs(p) > 0)
            remove(typename GT::Node_Arc_Iterator(p).get_curr());
          return;
        }

      // The list of a node of a digraph has only the arcs that leave it
      for (typename GT::Arc_Iterator it(g); it.has_curr(); )
        {
          auto a = it.get_curr();
          it.next_ne(); // before a goes
          if (g.get_src_node(a) == p or g.get_tgt_node(a) == p)
            remove(a);
        }
    }
  } // namespace graph_index_detail

  /**
   * @class IndexNode
   * @brief Builds an index of nodes for fast search and retrieval.
   *
   * IndexNode indexes the nodes of a graph according to a user-defined key.
   *
   * @tparam GT The graph type, based on List_Graph.
   * @tparam Compare The comparison class for the indexing key. The contract
   *                 for this class is to implement the () operator as follows:
   * \code
   * template <class GT>
   * struct Dft_Node_Cmp
   * {
   *   bool
   *   operator () (typename GT::Node * p1, typename GT::Node * p2) const
   *   {
   *     // access nodes and compare based on the desired field
   *   }
   * };
   * \endcode
   * By default, IndexNode uses a class that compares the value returned by
   * get_info() on each node. For this, the < operator of the GT::Node_Type
   * must be implemented. A key is looked for with a node out of the graph,
   * which has only its info: the class must read of a node nothing that the
   * graph gives to it when it goes in.
   * @tparam SN The filter class for the node iterator, if one is constructed.
   * @tparam Tree The binary search tree type used internally for indexing keys.
   *              By default, Treaps are used.
   *
   * @see IndexArc, Index_Graph
   * @ingroup Graphs
   * @author Leandro Rabindranath León (lrleon at ula dot ve)
   * @author Alejandro Mujica (aledrums at gmail dot com)
   */
  template <class GT, class Compare = Dft_Node_Cmp<GT>,
            template <class /* Key */, class /* Compare */> class Tree = Treap,
            class SN = Dft_Show_Node<GT> >
  class IndexNode
  {
    typedef typename GT::Node GT_Node;
    typedef typename GT::Node_Type GT_Node_Type;

    DynSetTree<GT_Node*, Tree, Compare> index;

    GT & g;
    SN sn;

    // Its remove_node() says whether the node was in the index
    template <class, class, template <class, class> class> friend class Index_Graph;

    // Whether the index has p itself: a null pointer is not in it, nor is
    // p if the index has another node with its key
    bool has(GT_Node * p)
    {
      return p != nullptr and search(p) == p;
    }

    // Removes p from the index, if it is there, and says whether it was;
    // another node with its key stays
    bool take_out(GT_Node * p)
    {
      if (not has(p))
        return false;

      index.remove(p);
      return true;
    }

    // Inserts into the index a node without arcs that the graph has just
    // taken. The node is out of the graph again if the index has another one
    // with its key, which it gives, or no memory for it, and then it throws
    GT_Node * index_or_remove(GT_Node * p)
    {
      GT_Node * q = nullptr;
      try
        {
          q = insert(p);
        }
      catch (...)
        {
          g.remove_node(p);
          throw;
        }
      if (q != p)
        g.remove_node(p);
      return q;
    }

  public:

    /**
     * @brief Inserts the node p into the index.
     *
     * The index has one node for each key: if it has one with that of
     * `p`, it keeps it, as IndexArc::insert() does.
     *
     * @param p Pointer to the node to be stored in the index.
     * @return The node of the index with that key: `p`, or the one that
     *         was there.
     * @throw std::bad_alloc if there is not enough memory.
     * @note Before 7.11.2 it always returned `p`.
     */
    GT_Node * insert(GT_Node * p)
    {
      return *index.contains_or_insert(p).first;
    }

    /**
     * @brief The node of an info: the one that the index has, or a new one.
     *
     * If the index has a node with the key of `info`, it gives that node.
     * Otherwise it creates one, and inserts it into the graph and into the
     * index.
     *
     * @param info Content associated with the node.
     * @return A pointer to the node of the index with the key of `info`.
     * @throw std::bad_alloc if there is not enough memory. Then the graph
     *        and the index are as they were.
     * @note Before 7.11.2, with a key that the index had, it inserted into
     *       the graph another node, which the index did not see, and the
     *       removal of that node took the first one out of the index.
     */
    GT_Node * insert_in_graph(const GT_Node_Type & info)
    {
      // A node that only its graph knows how to make goes in, and out again
      // if the index has another one with its key
      if constexpr (std::is_constructible_v<GT_Node, const GT_Node_Type &>)
        if (GT_Node * p = search(info); p != nullptr)
          return p;

      return index_or_remove(g.insert_node(info));
    }

    /** @brief See `insert_in_graph(const GT_Node_Type & info)`.
     *
     * It moves `info`, also if the index has a node with its key, and does
     * not copy it.
     */
    GT_Node * insert_in_graph(GT_Node_Type && info)
    {
      if constexpr (std::is_constructible_v<GT_Node, GT_Node_Type &&>)
        {
          GT_Node node(std::move(info));
          if (GT_Node * p = search(&node); p != nullptr)
            return p;

          return index_or_remove(g.insert_node(std::move(node.get_info())));
        }
      else
        return index_or_remove(g.insert_node(std::move(info)));
    }

    /**
     * @brief Searches for a node based on the content of p.
     *
     * Note that the search criterion is determined by the Compare
     * template parameter class.
     *
     * @param p The node whose information is to be searched for.
     * @return A pointer to the node if found, or nullptr otherwise.
     */
    GT_Node * search(GT_Node * p)
    {
      GT_Node ** ret_val = index.search(p);

      if (ret_val == nullptr)
        return nullptr;

      return *ret_val;
    }

    /**
     * @brief Searches for a node based on the info.
     *
     * Note that the search criterion is determined by the Compare
     * template parameter class.
     *
     * @param info The information to search for.
     * @return A pointer to the node if found, or nullptr otherwise.
     */
    GT_Node * search(const GT_Node_Type & info)
    {
      GT_Node dummy_node(info);
      return search(&dummy_node);
    }

    /** @brief Removes the node p from the index, if it is there.
     *
     * Another node with the key of `p` stays in the index.
     *
     * @param p Pointer to the node to be removed; nothing changes if it is
     *        null.
     */
    void remove(GT_Node * p)
    {
      take_out(p);
    }

    /**
     * @brief Removes the node p from the graph and the index.
     * @param p Pointer to the node to be removed.
     * @throw std::domain_error if the node is null or is not in the index,
     *        also if this one has another node with its key; then nothing
     *        changes.
     */
    void remove_from_graph(GT_Node * p)
    {
      ah_domain_error_if(not take_out(p))
        << "IndexNode::remove_from_graph: the node is not in the index";

      // Without its arcs, its removal asks for no memory, so that the graph
      // cannot keep a node that the index has lost
      graph_index_detail::remove_arcs_of(g, p, [this] (auto a) { g.remove_arc(a); });
      g.remove_node(p);
    }

    /// Clears the index; all nodes are removed from it.
    void clear_index()
    {
      index.empty();
    }

    /// Inserts all nodes from the graph into the index.
    void build_index()
    {
      for (Node_Iterator<GT, SN> it(g, sn); it.has_curr(); it.next_ne())
        {
          GT_Node * p = it.get_curr_ne();
          if (not has(p))
            insert(p);
        }
    }

    /// Removes all nodes from the graph and the index.
    void clear_graph()
    {
      clear_index();
      Aleph::clear_graph(g);
    }

  private:

    void init()
    {
      for (Node_Iterator<GT, SN> it(g, sn); it.has_curr(); it.next_ne())
        insert(it.get_curr_ne());
    }

  public:

    /**
     * @brief Creates an index from the nodes inserted in the graph.
     * @param __g The graph.
     * @param __sn A node filter object.
     * @throw std::bad_alloc if there is not enough memory.
     */
    IndexNode(GT & __g, SN __sn = SN()) : g(__g), sn(std::move(__sn))
    {
      init();
    }

    /// Returns the number of items contained in the index.
    size_t size() const { return index.size(); }
  };

}

# endif
