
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


/** @file graph-dry.H
 *  @brief Graph base classes and common utilities via CRTP.
 *
 *  Provides base functionality for all graph implementations using
 *  CRTP (Curiously Recurring Template Pattern). Includes node/arc
 *  iterators, graph traversal, and common graph operations.
 *
 *  @note This header is an internal fragment of tpl_graph.H, which includes
 *        it once the declarations it relies on are visible. It does not
 *        compile by itself; include tpl_graph.H instead.
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

# ifndef GRAPH_DRY_H
# define GRAPH_DRY_H

#include <concepts>
#include <optional>
#include <type_traits>
#include <utility>
#include <ah-concepts.H>
#include <ah-graph-concepts.H>

namespace Aleph::graph_dry_detail
{
  /** @brief What `GT::Node_Iterator::get_curr()` yields, deferred on `D`.
   *
   *  `GT` is the CRTP-derived graph, incomplete while `GraphCommon` is
   *  instantiated; see `Aleph::concepts_detail::defer` for why the lookup
   *  must depend on the member template's parameter `D`.
   *
   *  @tparam GT the graph type.
   *  @tparam D any type dependent on the member template.
   */
  template <class GT, class D>
  struct node_curr
  {
    using type = decltype(std::declval<typename concepts_detail::defer<GT, D>::type::Node_Iterator &>().get_curr());
  };

  /** @brief What `GT::Arc_Iterator::get_curr()` yields, deferred on `D`.
   *  @tparam GT the graph type.
   *  @tparam D any type dependent on the member template.
   */
  template <class GT, class D>
  struct arc_curr
  {
    using type = decltype(std::declval<typename concepts_detail::defer<GT, D>::type::Arc_Iterator &>().get_curr());
  };

  /** @brief What `GT::Node_Arc_Iterator::get_curr()` yields, deferred on `D`.
   *  @tparam GT the graph type.
   *  @tparam D any type dependent on the member template.
   */
  template <class GT, class D>
  struct node_arc_curr
  {
    using type = decltype(std::declval<typename concepts_detail::defer<GT, D>::type::Node_Arc_Iterator &>().get_curr());
  };

  /** @brief The current item of `it`, which must have one.
   *
   *  `get_curr_ne()`, if it gives what `get_curr()` gives
   *  (`AlephUncheckedIterator`): the loops that ask `has_curr()` first do
   *  not need the check of `get_curr()`, whose code for the exception can
   *  make the compiler leave it out of line. Otherwise `get_curr()`, which
   *  need not be `const`.
   *
   *  @param[in] it an iterator on an item.
   *  @return the current item of `it`.
   */
  template <class It>
  [[gnu::always_inline]] inline decltype(auto) curr_ne(It & it)
  {
    if constexpr (AlephUncheckedIterator<It>)
      return it.get_curr_ne();
    else
      return it.get_curr();
  }

  /** @brief The iterator on the arcs into a node of a digraph type, which
   *  `In_Iterator` is on a type built with the `Digraph` template.
   *
   *  A digraph keeps each arc only in the list of its source, so that the
   *  arcs into a node are found among the arcs of the graph: the walk
   *  goes through them, in the order of the arc iterator of the graph,
   *  and keeps those whose target is the node and that the filter shows.
   *  To build it and go through all of them takes \f$O(E)\f$.
   *
   *  Its interface is that of the iterators on the arcs of a node: the
   *  node of an arc is its source. prev(), prev_ne() and reset_last()
   *  exist only where the arc iterator of the graph moves back.
   *
   *  @tparam GT the graph type, complete where the walk is used.
   *  @tparam SA the arc filter.
   */
  template <class GT, class SA>
  class In_Arcs_Walk
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    using Arc_Itor = typename GT::Arc_Iterator;

    // Empty only in the form that takes the node, which does not compile
    std::optional<Arc_Itor> arcs;
    Node *tgt = nullptr;
    SA show_arc;

    // Whether show_arc throws nothing, called as forward() and backward()
    // call it, with an arc that has a name, and so the moves without checks
    static constexpr bool shows_ne = NothrowPredicateWith<SA &, Arc *&>;

    // Moves forward, from the current arc, to the first one into tgt that
    // show_arc shows, or to the end
    void forward()
    {
      for (; arcs->has_curr(); arcs->next_ne())
        if (Arc *a = arcs->get_curr_ne(); a->tgt_node == tgt and static_cast<bool>(show_arc(a)))
          return;
    }

    // Moves back, from the current arc, to the first one into tgt that
    // show_arc shows, or before the first arc
    void backward()
    {
      for (; arcs->has_curr(); arcs->prev())
        if (Arc *a = arcs->get_curr_ne(); a->tgt_node == tgt and static_cast<bool>(show_arc(a)))
          return;
    }

  public:
    /// The type of the items: arcs.
    using Item_Type = Arc *;

    /// Whether the walk moves back: the arc iterators of `List_SGraph`
    /// and `List_SDigraph` go only forward.
    static constexpr bool goes_back = requires (Arc_Itor & a) { a.prev(); };

    /// Whether the walk goes to its last arc, which reset_last() needs.
    static constexpr bool goes_to_last = requires (Arc_Itor & a) { a.reset_last(); a.prev(); };

    /** @brief The arcs of `g` into `p` that `sa` shows, from the first one.
     *  @throw anything that `sa` throws.
     */
    In_Arcs_Walk(const GT & g, Node *p, SA sa = SA())
      : arcs(std::in_place, g), tgt(p), show_arc(sa)
    {
      forward();
    }

    /** @brief The form that takes only the node, which does not compile:
     *  the list of a node of a digraph holds only the arcs that leave it.
     */
    In_Arcs_Walk(Node *, SA sa = SA()) : show_arc(sa)
    {
      static_assert(not Aleph::DigraphType<GT>,
                    "In_Iterator(p) does not see the arcs into p on a digraph, whose list of p "
                    "holds only the arcs that leave p: use In_Iterator(g, p), or In_Arcs_Index "
                    "for many nodes");
    }

    /// Return true if there is a current arc.
    [[nodiscard]] bool has_curr() const noexcept { return arcs->has_curr(); }

    /// Return the current arc. Throws `overflow_error` if there is none.
    Arc * get_curr() const { return arcs->get_curr(); }

    /// Return the current arc, which must exist.
    Arc * get_curr_ne() const noexcept { return arcs->get_curr_ne(); }

    /// @brief See `get_curr()`.
    Arc * get_current_arc() const { return get_curr(); }

    /// @brief See `get_curr_ne()`.
    Arc * get_current_arc_ne() const noexcept { return get_curr_ne(); }

    /// Return the source of `a`.
    Node * get_node(Arc *a) const noexcept { return static_cast<Node *>(a->src_node); }

    /// Return the source of the current arc. Throws `overflow_error` if
    /// there is no current arc.
    Node * get_node() const { return get_node(get_curr()); }

    /// Return the source of the current arc, which must exist.
    Node * get_node_ne() const noexcept { return get_node(get_curr_ne()); }

    /// Alias of get_node().
    Node * get_tgt_node() const { return get_node(); }

    /// Alias of get_node_ne().
    Node * get_tgt_node_ne() const noexcept { return get_node_ne(); }

    /// Move to the next arc. Throws `overflow_error` if there is no
    /// current arc.
    void next()
    {
      arcs->next();
      forward();
    }

    /// Move to the next arc, which must exist; noexcept when the filter
    /// is, else what the filter throws goes out.
    void next_ne() noexcept(shows_ne)
    {
      arcs->next_ne();
      forward();
    }

    /// Move to the previous arc. Throws `underflow_error` if there is no
    /// current arc. Only where the walk moves back.
    void prev() requires goes_back
    {
      arcs->prev();
      backward();
    }

    /// prev() without its exception: nothing if there is no current arc;
    /// noexcept when the filter is, else what the filter throws goes out.
    void prev_ne() noexcept(shows_ne) requires goes_back
    {
      if (not arcs->has_curr())
        return;
      arcs->prev();
      backward();
    }

    /// Put the walk on the first arc.
    void reset_first()
    {
      arcs->reset_first();
      forward();
    }

    /// Put the walk on the last arc. Only where the walk goes to its last
    /// arc.
    void reset_last() requires goes_to_last
    {
      arcs->reset_last();
      backward();
    }

    /// Put the walk past the last arc.
    void end() noexcept { arcs->end(); }
  };

  /// The filter of a walk that shows every arc.
  struct Show_Every_Arc
  {
    /// Every arc is shown.
    template <class Arc>
    bool operator () (Arc *) const noexcept { return true; }
  };

} // namespace Aleph::graph_dry_detail

// ============================================================================
// C++20 Concepts for Graph Iterators
// ============================================================================

/** @defgroup GraphConcepts C++20 Concepts for Graph Iterators
    @ingroup Graphs
    
    These concepts define the interface contracts for Aleph-w graph iterators.
    They provide:
    
    1. **Compile-time verification**: Catch interface mismatches at compile time
       instead of deep template instantiation errors.
    2. **Better error messages**: Clear indication of which method is missing.
    3. **Self-documenting code**: The concept IS the interface specification.
    4. **Generic algorithm development**: Write algorithms that work with any
       conforming iterator.
    
    ## Concept Hierarchy
    
        BasicGraphIterator              <-- Core: has_curr(), next(), get_curr()
            |
            +-- ResettableGraphIterator <-- Adds: reset_first()
            |
            +-- GraphNodeIterator<Node> <-- get_curr() returns Node*
            |
            +-- GraphArcIterator<Arc>   <-- get_curr() returns Arc*
                    |
                    +-- NodeArcIterator<Node,Arc> <-- Adds: get_tgt_node()
    
    ## Iterator Conformance Table
    
    | Iterator Type          | BasicGraphIterator | GraphNodeIterator | GraphArcIterator | NodeArcIterator |
    |------------------------|:------------------:|:-----------------:|:----------------:|:---------------:|
    | GT::Node_Iterator      | Yes                | Yes               | -                | -               |
    | GT::Arc_Iterator       | Yes                | -                 | Yes              | -               |
    | GT::Node_Arc_Iterator  | Yes                | -                 | Yes              | Yes             |
    
    This applies to all graph types: List_Graph, List_SGraph, Array_Graph,
    and their directed variants.
    
    ## Usage Examples
    
    ### Example 1: Constraining a template function
    
    @code
    // This function accepts any iterator satisfying BasicGraphIterator
    template <BasicGraphIterator It>
    size_t count_elements(It it) {
      size_t n = 0;
      for (; it.has_curr(); it.next())
        ++n;
      return n;
    }
    
    // Works with node iterators:
    auto node_count = count_elements(g.get_node_it());
    
    // Works with arc iterators:
    auto arc_count = count_elements(g.get_arc_it());
    
    // Works with adjacency iterators:
    auto adj_count = count_elements(g.get_arc_it(some_node));
    @endcode
    
    ### Example 2: Type-safe node processing
    
    @code
    template <class GT>
      requires GraphNodeIterator<typename GT::Node_Iterator, typename GT::Node>
    void process_all_nodes(GT& g) {
      for (auto it = g.get_node_it(); it.has_curr(); it.next()) {
        typename GT::Node* node = it.get_curr();  // Guaranteed correct type
        // ... process node ...
      }
    }
    @endcode
    
    ### Example 3: Compile-time static assertion
    
    @code
    // Verify at compile time that your iterator conforms:
    static_assert(BasicGraphIterator<MyGraph::Node_Iterator>,
                  "Node_Iterator must provide has_curr(), next(), get_curr()");
    @endcode
    
    @{
*/

/** Concept for basic graph iterators.
    
    A type satisfies BasicGraphIterator if it provides the fundamental
    iteration interface used throughout Aleph-w graph implementations.
    
    Required expressions:
    - `it.has_curr()` : Returns bool, true if iterator points to valid element
    - `it.next()`     : Advances iterator to next element, returns void
    - `it.get_curr()` : Returns current element (pointer), may throw if invalid
    
    @tparam It The iterator type to check
    
    @see ResettableGraphIterator, GraphNodeIterator, GraphArcIterator
*/
template <typename It>
concept BasicGraphIterator = requires(It it, const It cit)
{
  { cit.has_curr() } -> std::convertible_to<bool>;
  { it.next() } -> std::same_as<void>;
  { it.get_curr() };
};

/** Concept for resettable graph iterators.
    
    Extends BasicGraphIterator with the ability to reset to the first element.
    Most Aleph-w iterators support this operation.
    
    Additional required expression:
    - `it.reset_first()` : Resets iterator to first element, returns void
    
    @tparam It The iterator type to check
    
    @see BasicGraphIterator
*/
template <typename It>
concept ResettableGraphIterator = BasicGraphIterator<It> && requires(It it)
{
  { it.reset_first() } -> std::same_as<void>;
};

/** Concept for graph node iterators.
    
    A node iterator must satisfy BasicGraphIterator and return a pointer
    to the specified Node type from get_curr().
    
    This concept is useful when you need to ensure the iterator yields
    nodes of a specific type.
    
    @tparam It The iterator type to check
    @tparam Node The expected node type (not pointer)
    
    @see BasicGraphIterator, GraphArcIterator
*/
template <typename It, typename Node>
concept GraphNodeIterator = BasicGraphIterator<It> && requires(const It cit)
{
  { cit.get_curr() } -> std::convertible_to<Node*>;
};

/** Concept for graph arc iterators.
    
    An arc iterator must satisfy BasicGraphIterator and return a pointer
    to the specified Arc type from get_curr().
    
    This concept is useful when you need to ensure the iterator yields
    arcs of a specific type.
    
    @tparam It The iterator type to check
    @tparam Arc The expected arc type (not pointer)
    
    @see BasicGraphIterator, GraphNodeIterator, NodeArcIterator
*/
template <typename It, typename Arc>
concept GraphArcIterator = BasicGraphIterator<It> && requires(const It cit)
{
  { cit.get_curr() } -> std::convertible_to<Arc*>;
};

/** Concept for node adjacency iterators.
    
    An adjacency iterator iterates over arcs connected to a specific node.
    It must satisfy GraphArcIterator and additionally provide get_tgt_node()
    to retrieve the node at the other end of each arc.
    
    Additional required expression:
    - `it.get_tgt_node()` : Returns pointer to the target node of current arc
    
    This is the most specific iterator concept, typically satisfied by
    GT::Node_Arc_Iterator.
    
    @tparam It The iterator type to check
    @tparam Node The expected node type (not pointer)
    @tparam Arc The expected arc type (not pointer)
    
    @see GraphArcIterator
*/
template <typename It, typename Node, typename Arc>
concept NodeArcIterator = GraphArcIterator<It, Arc> && requires(const It cit)
{
  { cit.get_tgt_node() } -> std::convertible_to<Node*>;
};

/** @} */ // end of GraphConcepts group

// ============================================================================
// End of C++20 Concepts
// ============================================================================

/** Common node iterator for graph having its node derived from Dlink
    class.

    This class serves as implementation support for iterador on nodes
    that are derived for Dlink class. This is currently the case for
    List_Graph and Array_Graph.

    \ingroup Graphs
*/
template <class GT>
struct GTNodeIterator : public Dlink::Iterator
{
  using Node = typename GT::Node;

  /// The type of item that returns the iterator
  using Item_Type = Node *;

  /// The type of container on which iterate
  using Set_Type = GT;

  GTNodeIterator() noexcept
  { /* empty */
  }

  /// Build a iterator for all the nodes of g
  GTNodeIterator(Dlink & head) noexcept : Dlink::Iterator(head)
  { /* empty */
  }

  /// Return the current node without exception
  Node * get_curr_ne() const noexcept
  {
    return static_cast<Node *>(Dlink::Iterator::get_curr_ne());
  }

  /// Return the current node
  Node * get_curr() const { return static_cast<Node *>(Dlink::Iterator::get_curr()); }

  /// Return the current node
  Node * get_current_node() const { return get_curr(); }

  Node * get_current_node_ne() const { return get_curr_ne(); }
};


/**  Common arc iterator for graph having its arcs derived from Dlink
     class.

     This class serves as implementation support for iterador on arcs
     that are derived for Dlink class. This is currently the case for
     List_Graph and Array_Graph.

     \ingroup Graphs
 */
template <class GT>
struct GTArcIterator : public Dlink::Iterator
{
  using Node = typename GT::Node;
  using Arc = typename GT::Arc;

  /// The type of item that returns the iterator
  using Item_Type = Arc *;

  /// The type of container on which iterate
  using Set_Type = GT;

  GTArcIterator() noexcept
  { /* empty */
  }

  /// Build a iterator for all the arcs of g
  GTArcIterator(Dlink & head) noexcept
    : Dlink::Iterator(head)
  { /* empty */
  }

  /// Return current arc without exception
  Arc * get_curr_ne() const noexcept
  {
    return static_cast<Arc *>(Dlink::Iterator::get_curr_ne());
  }

  /// Return current arc
  Arc * get_curr() const { return static_cast<Arc *>(Dlink::Iterator::get_curr()); }

  /// Return the current arc
  Arc * get_current_arc() const { return get_curr(); }

  /// Return the current arc without exception
  Arc * get_current_arc_ne() const noexcept { return get_curr_ne(); }

  /// Return the source node of current arc (if it is a directed graph)
  Node * get_src_node_ne() const noexcept
  {
    return static_cast<Node *>(get_curr_ne()->src_node);
  }

  /// Return the target node of current arc (if it is a directed graph)
  Node * get_tgt_node_ne() const noexcept
  {
    return static_cast<Node *>(get_curr_ne()->tgt_node);
  }

  /// Return the source node of current arc (if it is a directed graph)
  Node * get_src_node() const
  {
    return static_cast<Node *>(get_curr()->src_node);
  }

  /// Return the target node of current arc (if it is a directed graph)
  Node * get_tgt_node() const
  {
    return static_cast<Node *>(get_curr()->tgt_node);
  }
};


/** Used internally for some graphs for compare their nodes.

    \ingroup Graphs
*/
template <class GT, class Cmp>
struct Cmp_Dlink_Node
{
  using Node = typename GT::Node;

  Cmp & cmp;

  // From a temporary, cmp would refer to it once it is gone
  Cmp_Dlink_Node(Cmp &&) = delete;

  Cmp_Dlink_Node(Cmp & __cmp) noexcept : cmp(__cmp)
  { /* empty */
  }

  /** @brief Whether `cmp` puts the node of `d1` before the node of `d2`.
   *
   *  @param[in] d1 the link of a node.
   *  @param[in] d2 the link of another node.
   *  @return what `cmp` says of the two nodes, converted to `bool`.
   *  @throws anything that `cmp` or that conversion throws; `noexcept`
   *          when they throw nothing.
   */
  bool operator ()(Dlink *d1, Dlink *d2) const
    noexcept(noexcept(static_cast<bool>(std::declval<Cmp &>()(std::declval<Node *&>(),
                                                             std::declval<Node *&>()))))
  {
    Node *p1 = static_cast<Node *>(d1);
    Node *p2 = static_cast<Node *>(d2);
    return static_cast<bool>(cmp(p1, p2));
  }
};

/** Used internally for some graphs for compare their arcs.

    \ingroup Graphs
*/
template <class GT, class Cmp>
struct Cmp_Dlink_Arc
{
  using Arc = typename GT::Arc;

  Cmp & cmp;

  // From a temporary, cmp would refer to it once it is gone
  Cmp_Dlink_Arc(Cmp &&) = delete;

  Cmp_Dlink_Arc(Cmp & __cmp) noexcept : cmp(__cmp)
  { /* empty */
  }

  /** @brief Whether `cmp` puts the arc of `d1` before the arc of `d2`.
   *
   *  @param[in] d1 the link of an arc.
   *  @param[in] d2 the link of another arc.
   *  @return what `cmp` says of the two arcs, converted to `bool`.
   *  @throws anything that `cmp` or that conversion throws; `noexcept`
   *          when they throw nothing.
   */
  bool operator ()(Dlink *d1, Dlink *d2) const
    noexcept(noexcept(static_cast<bool>(std::declval<Cmp &>()(std::declval<Arc *&>(),
                                                             std::declval<Arc *&>()))))
  {
    Arc *arc1 = static_cast<Arc *>(d1);
    Arc *arc2 = static_cast<Arc *>(d2);
    return static_cast<bool>(cmp(arc1, arc2));
  }
};

/** Common attributes and methods for nodes (vertexes) belonging to
    graphs.

    This class defines common attributes and methods for graphs.  All
    graph nodes inherit the data and function members of this class.
    Although this class exports data members, it is not recommended to
    directly access them. Instead use the macros `NODE_BITS`,
    `NODE_COUNTER` and `NODE_COOKIE`, which define access to the three
    attributes.

    @see NODE_BITS NODE_COUNTER NODE_COOKIE IS_NODE_VISITED NODE_COLOR

    @warning This class is not intended to be used explicitly by the
    user. Its use is internal to the graphs implementations.

    @ingroup Graphs
 */
template <typename NodeInfo>
class GTNodeCommon
{
public:
  /** Attributes of node

      @see Graph_Attr
  */
  Graph_Attr attrs;

  NodeInfo node_info; /// data associated to the node. Access it with get_info()


  /** Number of arcs.

      If the graph is directed, then this field does not have much
      sense, since it counts the total of arcs (incoming and outcoming).

      @warning Don't modifiy this field (NEVER!). It is public in order
      to facilitate the implementation of some graph operations.
   */
  size_t num_arcs = 0;

  using Item_Type = NodeInfo; /// Common alias for set types

  using Node = GTNodeCommon; /// The node

  using Node_Type = NodeInfo; /// another alias for set type

  /// Default constructor
  GTNodeCommon() noexcept = default;

  /// Copy constructor from info value
  GTNodeCommon(const NodeInfo & info) : node_info(info) {}

  /// Move constructor from info value
  GTNodeCommon(NodeInfo && info) : node_info(std::move(info)) {}

  /// Copy constructor
  GTNodeCommon(const GTNodeCommon & other) : node_info(other.node_info) {}

  /// Move constructor
  GTNodeCommon(GTNodeCommon && other) noexcept : node_info(std::move(other.node_info)) {}

  /// Copy assignment operator
  GTNodeCommon & operator=(const GTNodeCommon & other)
  {
    if (this != &other)
      node_info = other.node_info;
    return *this;
  }

  /// Move assignment operator
  GTNodeCommon & operator=(GTNodeCommon && other) noexcept
  {
    if (this != &other)
      node_info = std::move(other.node_info);
    return *this;
  }

  /// Return a modifiable reference to the data contained in the node
  NodeInfo &get_info() noexcept { return node_info; }

  /// Return a constant reference to the data contained in the node
  const NodeInfo &get_info() const noexcept { return node_info; }

  /// Return the state's value
  unsigned int state() const noexcept { return NODE_BITS(this).state; }

  /// Set the state to value `s`
  void set_state(unsigned int s) noexcept
  {
    NODE_BITS(this).state = s;
  }
};


/** Common methods for the arc of a graph.

    This class defines common attributes and methods for arcs graphs.
    All graph arcs inherit the data and function members of this class.
    Although this class exports data members, it is not recommended to
    directly access them. Instead use the macros `ARC_BITS`,
    `ARC_COUNTER` and `ARC_COOKIE`, which define access to the three
    attributes.

    @see ARC_BITS ARC_COUNTER ARC_COOKIE IS_ARC_VISITED ARC_COLOR

    @warning This class is not intended to be used explicitly by the
    user. Its use is internal to the graphs implementations.

    @ingroup Graphs
 */
template <typename ArcInfo>
class GTArcCommon
{
public:
  using Item_Type = ArcInfo;
  using Arc_Type = ArcInfo;

  void *src_node = nullptr; /// Please don't use
  void *tgt_node = nullptr; /// Please don't use

  /** Arc control attributes.

      @see Graph_Attr
  */
  Graph_Attr attrs;

  ArcInfo arc_info; /// data contained in arc

  /// Default constructor
  GTArcCommon() noexcept = default;

  /// Construct from info value (copy)
  GTArcCommon(const ArcInfo & info) : arc_info(info) {}

  /// Construct from info value (move)
  GTArcCommon(ArcInfo && info) : arc_info(std::move(info)) {}

  /// Construct with endpoints and info (copy)
  GTArcCommon(void *src, void *tgt, const ArcInfo & data)
    : src_node(src), tgt_node(tgt), arc_info(data) {}

  /// Construct with endpoints and info (move)
  GTArcCommon(void *src, void *tgt, ArcInfo && data = ArcInfo())
    : src_node(src), tgt_node(tgt), arc_info(std::move(data)) {}

  /// Copy constructor
  GTArcCommon(const GTArcCommon & other)
    : src_node(other.src_node), tgt_node(other.tgt_node), arc_info(other.arc_info) {}

  /// Move constructor
  GTArcCommon(GTArcCommon && other) noexcept
    : src_node(other.src_node), tgt_node(other.tgt_node), arc_info(std::move(other.arc_info)) {}

  /// Copy assignment operator
  GTArcCommon & operator=(const GTArcCommon & other)
  {
    if (this != &other)
      arc_info = other.arc_info;
    return *this;
  }

  /// Move assignment operator
  GTArcCommon & operator=(GTArcCommon && other) noexcept
  {
    if (this != &other)
      arc_info = std::move(other.arc_info);
    return *this;
  }

  /// Return the state of arc
  unsigned int state() const noexcept { return ARC_BITS(this).state; }

  /// Set the state of arc to value `s`
  void set_state(unsigned int s) noexcept
  {
    ARC_BITS(this).state = s;
  }

  /// Return a modifiable reference to the arc data
  ArcInfo &get_info() noexcept { return arc_info; }

  /// Return a constant reference to the arc data
  const ArcInfo &get_info() const noexcept { return arc_info; }

  void * get_connected_node(void *node) noexcept
  {
    return src_node == node ? tgt_node : src_node;
  }

  void * get_img_node(void *node) noexcept
  {
    return src_node == node ? src_node : tgt_node;
  }
};


/** Common methods to the `Aleph-w` (\f$\aleph_\omega\f$) graph classes.

    @ingroup Graphs
*/
template <class GT, class Node, class Arc>
class GraphCommon
{
  GT * me() { return static_cast<GT *>(this); }

  const GT * const_me() const { return static_cast<const GT *>(this); }

  // The graph takes arc, made with new by the caller. Either the graph
  // links it, or it throws as it was, with arc in none of its lists, and
  // then the guard frees arc. The guard is not a unique_ptr: its release()
  // would say that the caller takes the arc, and the arc is the graph's
  Arc * insert_new_arc(Node *src, Node *tgt, Arc *arc)
  {
    struct Guard
    {
      Arc *arc;
      ~Guard() { delete arc; }
    } guard{arc};

    me()->insert_arc(src, tgt, arc);
    guard.arc = nullptr;  // the graph took arc
    return arc;
  }

protected:
  void *cookie = nullptr;
  size_t num_nodes = 0;
  size_t num_arcs = 0;
  bool digraph = false;

public:
  using Node_Type = typename Node::Node_Type;
  using Arc_Type = typename Arc::Arc_Type;

protected:
  void init() noexcept
  {
    num_nodes = num_arcs = 0;
    cookie = nullptr;
    digraph = false;
  }

  // Each graph links its arcs as its flag says, so the flags go with the
  // arcs: a graph of an undirected type can say that it is directed (see
  // set_digraph()). Neither a digraph swaps with its base nor its base with
  // it, which would leave a digraph with the arcs and the flag of an
  // undirected graph.
  void common_swap(GT & g) noexcept
  {
    std::swap(num_nodes, g.num_nodes);
    std::swap(num_arcs, g.num_arcs);
    std::swap(digraph, g.digraph);
    std::swap(cookie, g.cookie);
  }

public:
  /// Return a modifiable reference to graph's cookie
  void *&get_cookie() noexcept { return cookie; }

  /// Return a constant reference to graph's cookie
  void * get_cookie() const noexcept { return cookie; }

  /// Return true if the graph `this` is directed
  bool is_digraph() const noexcept { return digraph; }

  /** Temporal indication for preventing to other algorithms that an
      graph must be treated as a directed graph.

      Sometimes (in `Aleph-w` (\f$\aleph_\omega\f$) many times) is
      desirable to deal with a non-directed graph as if this was a
      directed one. Such is the case, for example, of functor
      `Random_Digraph`, which is used for generating random digraphs. Of
      course, since `Random_Digraph` is designed for generating
      digraphs, it manages its internal state thinking that a digraph is
      generated.

      Now, in a few circumstances, very often for practical purposes
      (performance, easiness of coding, etc), a non-directed graph is
      wanted to be dealt as a directed one. In this case some algorithms
      need to know that the graph is in reality directed. In order to
      solve this ambiguity, the internal state that indicates that the
      graph is directed could be changed. In this way, foin order to
      instruct to `Random_Digraph` that deals a non-directed as a
      directed one, the flag "directed" is changed to `true`.

      Of course, this technique is very, very risky. Take into account
      that topological changing operations variate according to the
      directness of graph. Thus, to change the directed flag and then to
      insert and/or to remove nodes and/or arcs will mess everything and
      the chances of disaster will be very high. For this reason, the use
      of this method is not recommended and its presence must be
      considered temporal while we find a more proper approach,
      concretely while `Random_Digraph` remains without to be
      refactored, which is, in fact, the unique part of `Aleph-w`
      (\f$\aleph_\omega\f$) that temporally uses this method.

      \warning Our advice is: don't use!
   */
  void set_digraph(bool val) { digraph = val; } // TODO: delete after

  /// Return the total of nodes of graph
  [[nodiscard]] constexpr size_t get_num_nodes() const noexcept { return num_nodes; }

  /** @brief Checks if the graph is empty (has no nodes).
      @return true if graph has no nodes, false otherwise.
      @throws none
  */
  [[nodiscard]] constexpr bool is_empty() const noexcept { return num_nodes == 0; }

  /// @brief See `get_num_nodes()`.
  [[nodiscard]] constexpr size_t vsize() const noexcept { return get_num_nodes(); }

  /** Return any node in the graph.

      This method serves as an entry point to the graph. Some algorithms
      only need an initial node which could be anyone. In these cases,
      this method is indicated.

      \return A pointer to a node in the graph
  */
  Node * get_node() const { return const_me()->get_first_node(); }

  /** Return any arc in the graph.

      This method serves as a departure arc in the graph. Some algorithms
      only need an initial arc which could be anyone. In these cases,
      this method is indicated.

      \return A pointer to an arc in the graph
  */
  Arc * get_arc() const { return const_me()->get_first_arc(); }

  /** Return any arc adjacent to a node.

      This method serves as an arc of depart given a node. Some
      algorithms only need any arc adjacent to a node in order to start
      their computations. In these cases, this method is indicated.

      \return A pointer to an arc adjacent to `p`
  */
  Arc * get_arc(Node *p) const { return const_me()->get_first_arc(p); }

  /// Return the source node of `arc` (only for directed graphs)
  Node * get_src_node(Arc *arc) const noexcept
  {
    return static_cast<Node *>(arc->src_node);
  }

  /// Return the target node of `arc` (only for directed graphs)
  Node * get_tgt_node(Arc *arc) const noexcept
  {
    return static_cast<Node *>(arc->tgt_node);
  }

  /** Return the adjacent node to `node` through `arc`.

      This method only has sense for non-directed graphs. In fact, for
      non directed graphs, this is the proper way for accessing to a
      target node from a specific arc.

      This is the expected way for accesing the adjacent nodes to a
      specific node. From a node `p`, we can see its arcs through a
      iterator of a funcrional `for_each()`.

      As example, consider the following code snippet which examinates
      the adjacent nodes from a node `p`:

          for (auto it = g.get_arc_it(p); it.has_curr(); it.next())
	    {
	      auto arc = it.get_curr(); // obtain the current arc
	      auto tgt = g.get_connected_node(arc, p); // the adjacent node
	      // ...
	    }

      @param[in] arc the arc
      @param[in] node the node from you must be seeing the arc
      @return an adjacent node tgt with form `p ---arc--- tgt`

      @warning This method has not any sense, and very probably gives
      incorrect results, on directed graphs.  The subtle detail is that
      sometimes, unfortunately but incorrectly, can work. So be very
      careful and be sure of understand its use in the context of non
      directed graphs
   */
  Node * get_connected_node(Arc *arc, Node *node) const noexcept
  {
    return static_cast<Node *>(arc->get_connected_node(node));
  }

  /// @brief Return the number of arcs of the graph.
  [[nodiscard]] constexpr size_t get_num_arcs() const noexcept { return num_arcs; }

  /// Return the total of arcs of a node. Only has sense for non-
  /// directed graphs
  size_t get_num_arcs(Node *node) const noexcept
  {
    return node->num_arcs;
  }

  /// Return the total of arcs (or degree) of a node. Only has sense for
  /// non-directed graphs
  size_t degree(Node *p) const noexcept { return get_num_arcs(p); }

  /// Return the total of arcs of graph
  size_t esize() const noexcept { return get_num_arcs(); }

  /// Return a reference to control fields of `node`
  Bit_Fields &get_control_bits(Node *node) const noexcept
  {
    return NODE_BITS(node);
  }

  /// Reset the `bit` of `node` (to zero)
  void reset_bit(Node *node, int bit) const noexcept
  {
    NODE_BITS(node).reset(bit);
  }

  /// Reset all the control bits of `node`
  void reset_bits(Node *node) const noexcept
  {
    NODE_BITS(node).reset();
  }

  /// Get the control `bit` of `node`
  int get_bit(Node *node, int bit) const noexcept
  {
    return NODE_BITS(node).get_bit(bit);
  }

  /// Set the control `bit` of `node` to `value`
  void set_bit(Node *node, int bit, int value) const noexcept
  {
    NODE_BITS(node).set_bit(bit, value);
  }

  /// Return a reference to the control bits of `arc`
  Bit_Fields &get_control_bits(Arc *arc) const noexcept
  {
    return ARC_BITS(arc);
  }

  /// Reset the `bit` of `arc` to zero
  void reset_bit(Arc *arc, int bit) const noexcept
  {
    ARC_BITS(arc).reset(bit);
  }

  /// Reset all the control bits of `arc`
  void reset_bits(Arc *arc) const noexcept
  {
    ARC_BITS(arc).reset();
  }

  /// Get the control `bit` of `arc`
  int get_bit(Arc *arc, int bit) const noexcept
  {
    return ARC_BITS(arc).get_bit(bit);
  }

  /// Set the control `bit` of `arc` to `value`
  void set_bit(Arc *arc, int bit, int value) const noexcept
  {
    ARC_BITS(arc).set_bit(bit, value);
  }

  /// Get a modifiable reference to the cookie pointer of `node`
  void *&get_cookie(Node *node) const noexcept
  {
    return NODE_COOKIE(node);
  }

  /// Get a modifiable reference to the cookie pointer of `arc`
  void *&get_cookie(Arc *arc) const noexcept
  {
    return ARC_COOKIE(arc);
  }

  /// Get a modifiable reference to the counter of `node`
  long &get_counter(Node *node) const noexcept
  {
    return NODE_COUNTER(node);
  }

  /// Reset the `node` counter to zero
  void reset_counter(Node *node) const noexcept
  {
    NODE_COUNTER(node) = 0;
  }

  /// Reset all the node counters of graph to zero
  void reset_node_counters() const noexcept
  {
    for_each_node([this](auto p) { this->reset_counter(p); });
  }

  /// Reset all the control attributes of node `p`. That is: all control
  /// bits, the state and the counter are set to zero. The cookie is set
  /// to `nullptr` value
  void reset_node(Node *p) const noexcept
  {
    p->attrs.reset();
  }

  /// Get a modifiable reference to the counter of `arc`
  long &get_counter(Arc *arc) const noexcept
  {
    return ARC_COUNTER(arc);
  }

  /// Reset the `acr` counter to zero
  void reset_counter(Arc *arc) const noexcept
  {
    ARC_COUNTER(arc) = No_Visited;
  }

  /// Reset all the arc counters of graph to zero
  void reset_arc_counters() const noexcept
  {
    for_each_arc([this](auto a) { this->reset_counter(a); });
  }

  /// Reset all the control attributes of `arc`. That is: all control
  /// bits, the state and the counter are set to zero. The cookie is set
  /// to `nullptr` value
  void reset_arc(Arc *arc) const noexcept
  {
    arc->attrs.reset();
  }

  /// Reset all the nodes of graph (the control bits, the state, the
  /// counter and the cookie)
  void reset_nodes() const
  {
    for_each_node([](auto p) { p->attrs.reset(); });
  }

  /// Reset all the arcs of graph (the control bits, the state, the
  /// counter and the cookie)
  void reset_arcs() const
  {
    for_each_arc([](auto a) { a->attrs.reset(); });
  }

  /** Map the nodes through their cookies.

      `map_nodes(p, q)` is intended to bijectively to map the node `p`
      towards the node `q` through their cookies. Basically, after
      calling the cookie of `p` points to `q` and the cookie of `q`
      points to `p`.

      If the cookie value of `p` is not `nullptr`, then
      `map_nodes(p, q)` assumes that there already is a mapping and then
      perform the composition. This could be very useful for having
      several mapping.

      Suppose that we have three nodes `p`, `q` and `r` belonging to
      three different, but from certain way isomorphic, graphs `g1` and
      `g2` of type `GT`, and `g3` of type `GTT`. Note that the types of
      graph could vary. Thus, this call:

          g1.map_nodes(p, q);

      Instruments a bijective mapping \f$p \longleftrightarrow q\f$.
      Note that since `p` and `q` are of the same type (although
      belong to different graphs), it is not necessary to specify as
      template parameters the graph types. Another way for invoking
      exactly the same function is:

          GT::map_nodes(p, q);

      This is because `map_nodes()` is a static member.

      Now, suppose that you wish to map the node `r` to `p` and `q`. You
      could do as follows:

          g1.map_nodes(p, r);

      The types of the nodes are deduced; if you write them, they are those
      of the nodes, not those of the graphs, which are the parameters of the
      function map_nodes() outside the class: `map_nodes<GT, GTT>(p, r)`.

      The last one mapped goes right after `p`: now the cookie of `p` points
      to `r`, that of `r` to `q`, and that of `q` to `p`. So `r` is retrieved
      from `p` with one cookie's inspection, and `q` with two, one first on
      `p` for retrieving `r`, and a second on `r` for retrieving `q`.

      In our experiences, this is the fastest way for implementing
      mappings. Apart from the fact that the retrieval is \f$O(1)\f$,
      this is also deterministic. Compare this fact with other
      approaches requiring bookkeeping through hash tables or trees. In
      addiction, if many (or all) nodes are required to map, then this
      approach is also the less space consuming. More still, correctly
      used, this approach could be simpler than hash tables or trees,
      since you do not require additional declarations, initialization,
      etc.

      Of course, this approach has the big con that it is not very typed
      neither validated. If you do a mistake all probably will
      crash. However, the big gain in speed rewards and deserves the
      presence of this feature.

      @param[in] p source node of mapping
      @param[in] q target node of mapping

      @see mapped_node()
   */
  template <class N1, class N2 = N1>
  static
  void map_nodes(N1 *p, N2 *q) noexcept
  {
    assert(p != nullptr and q != nullptr);
    // Use reinterpret_cast to preserve exact pointer values without any
    // implicit base class pointer adjustment from multiple inheritance
    if (NODE_COOKIE(p) == nullptr)
      {
        NODE_COOKIE(p) = reinterpret_cast<void *>(q);
        NODE_COOKIE(q) = reinterpret_cast<void *>(p);
        return;
      }
    NODE_COOKIE(q) = NODE_COOKIE(p);
    NODE_COOKIE(p) = reinterpret_cast<void *>(q);
  }

  /** Map the arcs through their cookies.

      `map_arcs(p, q)` is intended to bijectively to map the arc `p`
      towards the arc `q` through their cookies. Basically, after
      calling the cookie of `p` points to `q` and the cookie of `q`
      points to `p`.

      See map_nodes() for a better explanation.

      @param[in] p source arc of mapping
      @param[in] q target arc of mapping

      @see mapped_arc()
 */
  template <class A1, class A2 = A1>
  static
  void map_arcs(A1 *p, A2 *q) noexcept
  {
    assert(p != nullptr and q != nullptr);
    if (ARC_COOKIE(p) == nullptr)
      {
        ARC_COOKIE(p) = q;
        ARC_COOKIE(q) = p;
        return;
      }
    ARC_COOKIE(q) = ARC_COOKIE(p);
    ARC_COOKIE(p) = q;
  }

  /// Reset `bit` to zero for all the nodes of graph
  void reset_bit_nodes(int bit) const noexcept
  {
    for_each_node([bit, this](auto p) { this->reset_bit(p, bit); });
  }

  /// Reset `bit` to zero for all the arcs of graph
  void reset_bit_arcs(int bit) const noexcept
  {
    for_each_arc([bit, this](auto a) { this->reset_bit(a, bit); });
  }

  /// Reset all the bits for all the nodes of graph
  void reset_bit_nodes() const noexcept
  {
    for_each_node([this](auto p) { this->reset_bits(p); });
  }

  /// Reset all the bits for all the arcs of graph
  void reset_bit_arcs() const noexcept
  {
    for_each_arc([this](auto a) { this->reset_bits(a); });
  }

  /// Reset all the counters to zero for all the nodes of graph
  void reset_counter_nodes() const noexcept
  {
    for_each_node([this](auto p) { this->reset_counter(p); });
  }

  /// Reset all the counters to zero for all the arcs of graph
  void reset_counter_arcs() const noexcept
  {
    for_each_arc([this](auto a) { this->reset_counter(a); });
  }

  /** Reset all the cookies to `nullptr for all the nodes of graph.

      @warning Be sure to verify that the cookie is not being used,
      otherwise most likely will lose memory or worse, your algorithm will
      not work properly
  */
  void reset_cookie_nodes() const noexcept
  {
    for_each_node([](auto p) { NODE_COOKIE(p) = nullptr; });
  }

  /** Reset all the cookies to `nullptr for all the arcs of graph.

      @warning Be sure to verify that the cookie is not being used,
      otherwise most likely will lose memory or worse, your algorithm will
      not work properly
  */
  void reset_cookie_arcs() const noexcept
  {
    for_each_arc([](auto a) { ARC_COOKIE(a) = nullptr; });
  }

  /** Allocate a new node, set by copy its data content and insert it
      into the graph.

      This method perform several actions. First, it allocates memory
      for a graph node. Then the data `node_info` is copied to the data
      associated to the node. This copy is done via the copy constructor
      and assign operator. So, these functionalities must be present for
      the class `Node_Type`. Finally, the node is topologically
      inserted into the graph.

      @remark If this method does not throw exception, then this always
      returns a valid pointer,

      @param[in] node_info info to copy to the new node. The copy
      constructor and the assign operator must be defined for the class
      Node_Type.
      @return a pointer to the new inserted node.
      @throw bad_allod if there is no enough memory
   */
  Node * insert_node(const Node_Type & node_info)
  {
    return me()->insert_node(new Node(node_info));
  }

  /** Allocate a new node, set by moving its data content and insert it
      into the graph.

      This method perform several actions. First, it allocates memory
      for a graph node. Then the data `node_info` is moved to the data
      associated to the node. This movement is done via the move
      constructor and move assign operator. So, these functionalities
      must be present for the class `Node_Type`. Finally, the node is
      topologically inserted into the graph.

      @remark If this method does not throw exception, then this always
      returns a valid pointer,

      @param[in] node_info info to move to the new node. The move
      constructor and the move assign operator must be defined for the class
      Node_Type.
      @return a pointer to the new inserted node.
      @throw bad_allod if there is no enough memory.
  */
  Node * insert_node(Node_Type && node_info = Node_Type())
  {
    return me()->insert_node(new Node(std::forward<Node_Type>(node_info)));
  }

  /** Insert a new node in the graph by constructing it in-place with
      the given args.

      This method is an effective way for inserting a new node in the
      graph and bypassing unnecessary copies. `emplace_node()` allocates
      a new node, takes the parameters received and calls to the
      constructor of data associated to the node. Then the data is
      forwarded to the node data constructor avoiding, if possible,
      innecessary copy. Once the node is completely built, this is
      inserted, at this moment without any logic possibility of failure,
      into the graph.

      @remark If this method does not throw exception, then this always
      returns a valid pointer,

      @param[in] args variadic argument list for the construction of
      data associated to the node.
      @return a pointer to the new and inserted node.
      @throw bad_allod if there is no enough memory.
   */
  template <typename... Args>
  Node * emplace_node(Args &&... args)
  {
    return me()->insert_node(Node_Type(std::forward<Args>(args)...));
  }

  /** Create and insert a new arc linking two nodes and copying data.

      `insert_arc()` allocates a new arc linking the nodes pointed by
      `src` and `tgt`. If `this` is a directed graph, then `src` is
      considered the source node and `tgt` the target one. When the arc
      has been effectively allocated, the data contained in `arc_info`
      is copied to the node. Finally, the arc is inserted into the
      graph.

      The pointers `src`and `tgt` must be valid; that is, of course,
      they must correspond to real nodes already inserted in the
      graph. At this regard, no validation is done.

      @remark If this method does not throw exception, then this always
      returns a valid pointer,

      @param[in] src pointer to the source node.
      @param[in] tgt pointer to the target node.
      @param[in] arc_info the data to be copied to the node.
      @return a pointer to the arc already inserted into the graph
      @throw bad_alloc if there is no enough memory.
   */
  Arc * insert_arc(Node *src, Node *tgt, const Arc_Type & arc_info)
  {
    return insert_new_arc(src, tgt, new Arc(arc_info));
  }

  /** Create and insert a new arc linking two nodes and moving the
      received data.

      Thi method first` allocates a new arc linking the nodes pointed by
      `src` and `tgt`. If `this` is a directed graph, then `src` is
      considered the source node and `tgt` the target one. Once the arc
      has been effectively allocated, if possible, the data contained in
      `arc_info` is moved to the node avoiding copy. Finally, the arc is
      inserted into the graph.

      The pointers `src`and `tgt` must be valid; that is, of course,
      they must correspond to real nodes already inserted in the
      graph. At this regard, no validation is done.

      @remark If this method does not throw exception, then this always
      returns a valid pointer,

      @param[in] src pointer to the source node.
      @param[in] tgt pointer to the target node.
      @param[in] arc_info the data to be moved to the node.
      @return a pointer to the arc already inserted into the graph
      @throw bad_alloc if there is no enough memory.
   */
  Arc * insert_arc(Node *src, Node *tgt, Arc_Type && arc_info = Arc_Type())
  {
    return insert_new_arc(src, tgt, new Arc(std::forward<Arc_Type>(arc_info)));
  }

  /** Insert a new arc in the graph by constructing its associated data
      in-place with the given args.

      This method allows to insert a new arc in the graph bypassing
      unnecessary copies. `emplace_arc()` allocates a new arc, takes the
      parameters received and calls to the constructor of data
      associated to the arc. Then the data is forwarded to the arc data
      constructor avoiding, if possible, innecessary copies. Once the
      arc is completely built, this is inserted, at this moment without
      any logic possibility of failure, into the graph.

      @remark If this method does not throw exception, then this always
      returns a valid pointer,

      @param[in] src pointer to the source node.
      @param[in] tgt pointer to the target node.
      @param[in] args variadic argument list for the construction of
      data associated to the arc.
      @return a pointer to the new and inserted arc.
      @throw bad_allod if there is no enough memory.
  */
  template <typename... Args>
  Arc * emplace_arc(Node *src, Node *tgt, Args &&... args)
  {
    return me()->insert_arc(src, tgt, Arc_Type(std::forward<Args>(args)...));
  }

  /** Conditioned traversal of all the nodes of a graph.

      `traverse_nodes(operation)` conditionally traverses all the nodes of
      a graph and on each node `p` executes `operation(p)`. The
      `operation` must have the following functor structure:

          bool operation(Node * p)

      This signature can be accomplished through a function pointer, a
      functor or a lambda (via the overloaded rvalue version).  Note
      that there is a return value. If `operation(p)` returns `true`,
      then the next node is traversed. Otherwise, the traversal stops and
      the remainder nodes are not visited.

      For example, suppose that we wish print out the nodes content for
      all the nodes. Then we could do it as follows:

          g.traverse_nodes([] (auto p)
	    {
	      std::cout << p->get_info() << '\n';
	      return true; // for instructing to visit the next node
	    });

      `traverse_nodes()` is the heart of functional primitives on nodes
      of a graph. All other functional primitives depend on it. In
      general, ait is as fast as to directly iterate on the nodes.

      The operation is \f$O(V)\f$ for the worst and average case.

      @remark According to the compiler, invalid or non-compliant
      signatures for `operation`, by example, to not return anything,
      not only they probably will not compile, but the diagnostic errors
      could be hard to understand. Perhaps, on some compilers, bad
      signatures could compile. So, be sure to match the correct
      operation signature.

      @param[in] op operation to be performed on each node. The
      operation must imperatively return a `bool` indicating whether or
      not the next node must be visited.
      @return a `bool` with the last `operation`result. If `true` then
      all the mode were visited and on each one `operation`
      executed. Otherwise, the traversal was stopped.
      @throw any exception that could throw `operation`

      @see traverse_arcs() all_nodes()
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::node_curr<GT, Operation>::type>
  bool traverse_nodes(Operation & op) const
  {
    for (typename GT::Node_Iterator it(*const_me()); it.has_curr(); it.next_ne())
      if (not op(graph_dry_detail::curr_ne(it)))
        return false;
    return true;
  }

  /// Overload of `traverse_nodes(Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::node_curr<GT, Operation>::type>
  bool traverse_nodes(Operation && op = Operation()) const
  {
    return traverse_nodes(op);
  }

  /** Conditioned traversal of all the arcs of a graph.

      `traverse_arc(operation)` conditionally traverses all the arcs  of
      a graph and on each arc `a` executes `operation(a)`. The
      `operation` must have the following functor structure:

          bool operation(Arc * a)

      This signature can be accomplished through a function pointer, a
      functor or a lambda (via the overloaded rvalue version).  Note
      that there is a return value. If `operation(p)` returns `true`,
      then the next node is traversed. Otherwise, the traversal stops and
      the remainder nodes are not visited.

      if the graph type was `GT` then the arc type would be
      `GT::Arc`. In this primitive as well for the majority of
      functional primitives, you could declare the parameter types as
      auto and to leave to compiler to infer them. This could be more
      practical and easier for writing, but it also could hide the true
      type and in some cases to do incomprehensible the type.

      The operation is \f$O(E)\f$ for the worst and average case.

      For example, suppose that we wish print out the arcs content for
      all the arcs. Then we could do it as follows:

          g.traverse_arcs([] (auto a)
	    {
	      std::cout << a->get_info() << '\n';
	      return true; // for instructing to visit the next node
	    });

      @remark According to the compiler, invalid or non-compliant
      signatures for `operation`, by example, to not return anything,
      not only they probably will not compile, but the diagnostic errors
      could be hard to understand. Perhaps, on some compilers, bad
      signatures could compile. So, be sure to match the correct
      operation signature.

      @param[in] op operation to be performed on each arc. The
      operation must imperatively return a `bool` indicating whether
      the next arc must be visited.
      @return a `bool` with the last `operation`result. If `true` then
      all the arcs were visited and on each one `operation`
      executed. Otherwise, the traversal was stopped.
      @throw any exception that could throw `operation`

      @see traverse_arcs() all_arcs()
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::arc_curr<GT, Operation>::type>
  bool traverse_arcs(Operation & op) const
  {
    for (typename GT::Arc_Iterator it(*const_me()); it.has_curr(); it.next_ne())
      if (not op(graph_dry_detail::curr_ne(it)))
        return false;
    return true;
  }

  /// Overload of `traverse_arcs(Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::arc_curr<GT, Operation>::type>
  bool traverse_arcs(Operation && op = Operation()) const
  {
    return traverse_arcs(op);
  }

  /** Conditioned traversal of all the adjacent arcs of a node.

      `traverse_arc(p, operation)` conditionally traverses all the arcs of
      the node `p` and on each arc `a` executes `operation(a)`. The
      `operation` must have the following functor structure:

          bool operation(Arc * a)

      This signature can be accomplished through a function pointer, a
      functor or a lambda (via the overloaded rvalue version).  Note
      that there is a `bool` return value. If `operation(p)` returns
      `true`, then the next node is traversed. Otherwise, the traversal
      stops and the remainder nodes are not visited.

      if the graph type was `GT` then the arc type would be
      `GT::Arc`. In this primitive as well for the majority of
      functional primitives, you could declare the parameter types as
      auto and to leave to compiler to infer them. This could be more
      practical and easier for writing, but it also could hide the true
      type and in some cases to do incomprehensible the type.

      The operation is \f$O(V)\f$ for the worst case, but it could be
      much less for sparce graphs.

      For example, suppose that we wish print out the arcs content for
      the nodes adjacent to the node `p`. Then we could do it as follows:

          g.traverse_arcs(p, [] (auto a)
	  {
	    std::cout << a->get_info() << '\n';
	    return true; // for instructing to visit the next node
          });

      @remark According to the compiler, invalid or non-compliant
      signatures for `operation`, by example, to not return anything,
      not only they probably will not compile, but the diagnostic errors
      could be hard to understand. Perhaps, on some compilers, bad
      signatures could compile. So, be sure to match the correct
      operation signature.

      @param[in] p node from you want to access its adjacent arcs.
      @param[in] op operation to be performed on each arc. The
      operation must imperatively return a `bool` indicating whether or
      not the next arc must be visited.
      @return a `bool` with the last `operation`result. If `true` then
      all the arcs were visited and on each one `operation`
      executed. Otherwise, the traversal was stopped.
      @throw any exception that could throw `operation`

      @see traverse_arcs() all_arcs()
  */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::node_arc_curr<GT, Operation>::type>
  bool traverse_arcs(Node *p, Operation & op) const
  {
    for (typename GT::Node_Arc_Iterator it(p); it.has_curr(); it.next_ne())
      if (not op(graph_dry_detail::curr_ne(it)))
        return false;
    return true;
  }

  /// Overload of `traverse_arcs(Node*, Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::node_arc_curr<GT, Operation>::type>
  bool traverse_arcs(Node *p, Operation && op = Operation()) const
  {
    return traverse_arcs(p, op);
  }

  /** Unconditionally traverse all the nodes of graph and on each one
      perform an operation.

      `for_each_node()` unconditionally traverse all the nodes of a
      graph and on each one performs `operation`, whicsh must have the
      following signature:

          void operation(Node * p)

      The operation could be a function pointer matching that signature,
      a functor or a lambda. Note that the `operation` does not require
      return anything.

      Your algorithm should not assume any particular order of visit.

      If your goal is to initialize control state of the nodes, then
      don't use this method. Instead, use `reset_nodes()` or their
      derivatives according your situation.

      The complexity for this primitive always is \f$O(V)\f$.

      @param[in] operation to be performed on each node.
      @throw anything that can throw `operation`.
   */
  template <class Operation>
    requires Aleph::CallableWith<Operation &, typename Aleph::graph_dry_detail::node_curr<GT, Operation>::type>
  void for_each_node(Operation & operation) const
  {
    for (typename GT::Node_Iterator it(*const_me()); it.has_curr(); it.next_ne())
      operation(graph_dry_detail::curr_ne(it));
  }

  /// Overload of `for_each_node(Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::CallableWith<Operation &, typename Aleph::graph_dry_detail::node_curr<GT, Operation>::type>
  void for_each_node(Operation && operation = Operation()) const
  {
    for_each_node(operation);
  }

  /** Unconditionally traverse all the arcs of graph and on each one
      perform an operation.

      `for_each_arc()` unconditionally traverse all the arcs of a
      graph and on each one performs `operation`, which must have the
      following signature:

          void operation(Arc * p)

      The operation could be a function pointer matching that signature,
      a functor or a lambda. Note that the `operation` does not require
      return anything.

      Your algorithm should not assume any particular order of visit.

      If your goal is to initialize control state of the arcs, then
      don't use this method. Instead, use `reset_arcs()` or their
      derivatives according your situation.

      The complexity for this primitive always is \f$O(E)\f$.

      @param[in] op to be performed on each arc.
      @throw anything that can throw `op`.
  */
  template <class Operation>
    requires Aleph::CallableWith<Operation &, typename Aleph::graph_dry_detail::arc_curr<GT, Operation>::type>
  void for_each_arc(Operation & op) const
  {
    for (typename GT::Arc_Iterator it(*const_me()); it.has_curr(); it.next_ne())
      op(graph_dry_detail::curr_ne(it));
  }

  /// Overload of `for_each_arc(Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::CallableWith<Operation &, typename Aleph::graph_dry_detail::arc_curr<GT, Operation>::type>
  void for_each_arc(Operation && operation = Operation()) const
  {
    for_each_arc(operation);
  }

  /** Unconditionally traverse all the arcs adjacnt to a node and on
      each one perform an operation.

      `for_each_ars(p)` unconditionally traverse all the nodes of node
      `p` on each one performs `operation`, which must have the
      following signature:

          void operation(Arc * p)

      The operation could be a function pointer matching that signature,
      a functor or a lambda. Note that the `operation` does not require
      return anything.

      This probably is the most common primitive for algorithms on graphs.

      The complexity for this primitive always is \f$O(V)\f$ worst case,
      but on sparsed graphs a fraction of \f$V\f$ or better \f$O(1)\f$
      for special buy common graphs such as "small word" networks.

      Your algorithm should not assume any particular order of visit.

      @remark This primitive only has sense for non directed graph. Note
      that each seen arc does not distinguish to `p`. If you want to
      know the node connected to `p` then invoke to
      `g.get_connected_node(a,p)`.

      @remark For directed graphs use `for_each_in_arc()` or
      `for_each_out_arc()`-

      @param[in] p pointer to the node from which you want to traverse adjacent arcs.
      @param[in] op operation to be performed on each arc.
      @throw anything that can throw `op`.
   */
  template <class Operation>
    requires Aleph::CallableWith<Operation &, typename Aleph::graph_dry_detail::node_arc_curr<GT, Operation>::type>
  void for_each_arc(Node *p, Operation & op) const
  {
    for (typename GT::Node_Arc_Iterator it(p); it.has_curr(); it.next_ne())
      op(graph_dry_detail::curr_ne(it));
  }

  /// Overload of `for_each_arc(Node*, Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::CallableWith<Operation &, typename Aleph::graph_dry_detail::node_arc_curr<GT, Operation>::type>
  void for_each_arc(Node *p, Operation && op = Operation()) const
  {
    for_each_arc(p, op);
  }

  /** Check if all the nodes of graph satisfy an boolean condition.

      `all_nodes()` traverse each node of graph and on each one
      `operation` is tested. If `operation` returns `true`, then the
      next node is inspected. Otherwise, the traversal stops and `false`
      is returned as result.

      The `operation` must imperatively have the following structure:

          bool operation(Node * p)

      The idea is to perform a test and according to its result to
      return `true` is the test was passed, or false otherwise. For
      example, in order to check if all the nodes content is even you
      could do:

          g.all_nodes([] (auto p) { return p->get_info() % 2 == 0; });

      \remark Note that `all_nodes()` is semantically equivalent to
      `traverse_nodes()`.

      The complexity for this primitive always is \f$O(V)\f$ worst case.

      @param[in] op condition to test on each node.
      @return `true` if all the nodes satisfy the condition; `false`
      otherwise.

      @see exists_node()
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::node_curr<GT, Operation>::type>
  bool all_nodes(Operation & op) const
  {
    return traverse_nodes(op);
  }

  /// Overload of `all_nodes(Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::node_curr<GT, Operation>::type>
  bool all_nodes(Operation && op = Operation()) const
  {
    return all_nodes(op);
  }

  /** Check if all the arcs of graph satisfy a boolean condition.

    `all_arcs()` traverse each arc of graph and on each one the
    `operation` is tested. If `operation` returns `true`, then the
    next arc is inspected. Otherwise, the traversal stops and `false` is
    returned as result.

    The `operation` must imperatively have the following structure:

        bool operation(Arc * p)

    The idea is to perform a test and according to its result to
    return `true` is the test was passed, or false otherwise. For
    example, in order to check if all the arc content is odd you
    could do:

        g.all_arcs([] (auto a) { return a->get_info() % 2; });

    \remark Note that `all_arcs()` is semantically equivalent to
    `traverse_arcs()`.

    The complexity for this primitive always is \f$O(E)\f$ worst case.

    @param[in] op condition to test on each arc.
    @return `true` if all the arcs satisfy the condition; `false`
    otherwise.

    @see exists_arc()
 */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::arc_curr<GT, Operation>::type>
  bool all_arcs(Operation & op) const
  {
    return traverse_arcs(op);
  }

  /// Overload of `all_arcs(Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::arc_curr<GT, Operation>::type>
  bool all_arcs(Operation && op = Operation()) const
  {
    return all_arcs(op);
  }

  /** Check if all the arcs adjacent to a node satisfy an boolean
      condition.

      `all_arcs(p)` traverse each arc adjacent to node `p` and on each
      one the `operation` is tested. If `operation` returns `true`, then
      the next arc is inspected. Otherwise, the traversal stops and
      `false` is returned as result.

      The `operation` must imperatively have the following structure:

          bool operation(Arc * p)

      The idea is to perform a test and according to its result to
      return `true` is the test was passed, or false otherwise. For
      example, in order to check if all the arc content is odd you
      could do:

      g.all_arcs(p, [] (auto a) { return a->get_info() % 2; });

      \remark Note that `all_arcs(p)` is semantically equivalent to
      traverse_arcs().

      The complexity for this primitive always is \f$O(V)\f$ worst case
      for dense graphs.

      @param[in] p node pointer
      @param[in] op condition to test on each arc.
      @return `true` if all the arcs satisfy the condition; `false`
      otherwise.

      \see bool exists_arc(Operation & operation)
  */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::node_arc_curr<GT, Operation>::type>
  bool all_arcs(Node *p, Operation & op) const
  {
    return traverse_arcs(p, op);
  }

  /// Overload of `all_arcs(Node*, Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, typename Aleph::graph_dry_detail::node_arc_curr<GT, Operation>::type>
  bool all_arcs(Node *p, Operation && op = Operation()) const
  {
    return all_arcs(p, op);
  }

  /** Map the nodes of a graph to a specific range.

      `nodes_map(operation)` produces a mapping list of the graph's
      nodes. The transformation is done by `operation` whose signature
      must imperatively be:

          T operation(Node * p)

      `operation` instruments a map from the node to the range type
      `T`. By default, `T` is `Node_Type` (the type associated to the
      node's data). In this case, you do not require to specify the
      range type as template parameter. Otherwise, in order to the
      compiler can know the range type, you must specify it as template
      parameter.

      Suppose by example that the nodes have integers and that you want
      to produce a mapping int --> double corresponding to the division
      of the data node between a specific divisor. Then you can do this
      as follows:

          auto l = g.map_nodes<double>([divisor] (auto p)
	  {
	    return 1.0*p->get_info()/divisor;
          });

     \remark The name of this method (`nodes_map()` instead of
     `map_nodes()`) is due to the ambiguity that would cause with the
     `map_nodes()` intended for mapping the nodes through their cookies.

     @note In metaprogramming you will probably need add the `template`
     keyword before the name `nodes_map<your-target-type>`.

         g.template nodes_map<ulong>([] (auto p) { return p->get_info(); });

     @param[in] op transformation from `Node*` to `T` to be performed on each node.
     @return a `DynList<T>` containing the mapping.
     @throw bad_alloc if there is no enough memory for fuilding the
     dynamic list or anything else that can throw `op`
   */
  template <typename T = Node_Type, class Op>
    requires std::is_invocable_r_v<T, Op &, Node *>
  auto nodes_map(Op op) const
  {
    DynList<T> ret_val;
    for_each_node([&ret_val, &op](Node *p) { ret_val.append(Aleph::concepts_detail::invoke_as<T(Node *)>::call(op, p)); });
    return ret_val;
  }

  /** Map the arcs of a graph to a specific range.

      `arcs_map(operation)` produces a mapping list of the graph's
      arcs. The transformation is done by `operation` whose signature
      must imperatively be:

          T operation(Arc * a)

      `operation` instruments a map from the arc to the range type
      `T`. By default, `T` is `Arc_Type` (the type associated to the
      arc's data). In this case, you do not require to specify the
      range type as template parameter. Otherwise, in order to the
      compiler can know the range type, you must specify it as template
      parameter.

      Suppose by example that the arcs have integers and that you want
      to produce a mapping int --> string corresponding to string
      reprsentation of the data arc. Then you can do this as follows:

          auto l = g.map_arcs<string>([] (auto a)
	  {
	    return to_string(a->get_info());
          });

     \remark The name of this method (`arcs_map()` instead of
     `map_arcs()`) is due to the ambiguity that would cause with the
     `map_arcs()` intended for mapping the arcs through their cookies.

     @note In metaprogramming you will probably need add the `template`
     keyword before the name `arcs_map<your-target-type>`.

         g.template arcs_map<ulong>([] (auto p) { return p->get_info(); });

     @param[in] operation transformation from `ARc*` to `T` to be
     performed on each arc.
     @return a `DynList<T>` containing the mapping.
     @throw bad_alloc if there is no enough memory for fuilding the
     dynamic list or anything else that can throw `operation`
   */
  template <typename T = Arc_Type, class Op>
    requires std::is_invocable_r_v<T, Op &, Arc *>
  auto arcs_map(Op operation) const
  {
    DynList<T> ret_val;
    for_each_arc([&ret_val, &operation](Arc *p)
                   {
                     ret_val.append(Aleph::concepts_detail::invoke_as<T(Arc *)>::call(operation, p));
                   });
    return ret_val;
  }

  /** Map the adjacent arcs of a node to a specific range.

      `arcs_map(p, operation)` produces a mapping list of the arcs
      adjacent to node `p`. The transformation is done by `operation`
      whose signature must imperatively be:

          T operation(Arc * a)

      `operation` instruments a map from the arc to the range type
      `T`. By default, `T` is `Arc_Type` (the type associated to the
      arc's data). In this case, you do not require to specify the range
      type as template parameter. Otherwise, in order to compiler can
      know the range type, you must specify it as template parameter.

      Suppose by example that the arcs have doubles and that you want to
      produce a mapping double --> \f$\sqrt double \f$. Then you can do
      this as follows:

          auto l = g.map_arcs([] (auto a) { return sqrt(a->get_info()); });

     Since the return type is the same than the arc content, it would
     not be necessary to pass a template parameter indicating the range
     type. If this was not be the situation, then you would have to
     specify the range type as template parameter.

     \remark The name of this method (`arcs_map()` instead of
     `map_arcs()`) is due to the ambiguity that would cause with the
     `map_arcs()` intended for mapping the arcs through their cookies.

     @note In metaprogramming you will probably need add the `template`
     keyword before the name `arcs_map<your-target-type>`.

         g.template arcs_map<ulong>([] (auto p) { return p->get_info(); });

     @param[in] p node from which you want to traverse adjacent arcs.
     @param[in] operation transformation from `Arc*` to `T` to be performed on each arc.
     @return a `DynList<T>` containing the mapping.
     @throw bad_alloc if there is no enough memory for building the dynamic list
            or anything else that can throw `operation`.
   */
  template <typename T = Arc_Type, class Op>
    requires std::is_invocable_r_v<T, Op &, Arc *>
  auto arcs_map(Node *p, Op operation) const
  {
    DynList<T> ret_val;
    for_each_arc(p, [&ret_val, &operation](Arc *a)
                   {
                     ret_val.append(Aleph::concepts_detail::invoke_as<T(Arc *)>::call(operation, a));
                   });
    return ret_val;
  }

  /** Folding of nodes on a graph.

      `foldl_nodes(init, operation)` traverse all node of graph and
      maintain an accumulator value `acc` whose initial value is
      `init`. On each node `p`, it performs `operation(acu, p)` which
      must match with the following signature:

          T operation(const T &, Node * p)

      So, on each call it is peformed:

          acc = operation(acc, p);

      Therefore `acc` serve as an accumulator.

      Since `foldl_nodes()` is defined via `std::function` wrapper, it
      is very important to match the expected signature of
      `operation`. A proper and sure way of quickly define `operation`
      is by using `auto` parameters.

      For example, suppose that the nodes contain integers and that you
      want to compute the maximum value. Then you could do it as
      follows:

          g.foldl_nodes(numeric_limits<int>::min(), [] (auto acc, auto node)
	  {
	    return max(acc, node->get_info();
	  });

      @param[in] init initial value of accumulator
      @param[in] op to be performed, which must match the
      signature previously explained.
      @return the final value of accumulator after full traversal.
   */
  template <typename T = Node_Type, class Op>
    requires std::is_invocable_r_v<T, Op &, const T &, Node *>
  T foldl_nodes(const T & init,
                Op op) const
  {
    T ret = init;
    for_each_node([&ret, &op](Node *p) { ret = Aleph::concepts_detail::invoke_as<T(const T &, Node *)>::call(op, ret, p); });
    return ret;
  }

  /** Folding of arcs on a graph.

      `foldl_arcs(init, operation)` traverse all arc of graph and
      maintain an accumulator value `acc` whose initial value is
      `init`. On each acr `a`, it performs `operation(acu, a)` which
      must match with the following signature:

          T operation(const T &, Arc * a)

      So, on each call it is peformed:

          acc = operation(acc, a);

      Therefore `acc` serve as an accumulator.

      Since `foldl_arcs()` is defined via `std::function` wrapper, it is very
      important to match the expected signature of `operation`. A proper
      and sure way of quickly define `operation` is by using `auto`
      parameters.

      For example, suppose that the arcs contain doubles and that you
      want to compute the total sum, then you could do it as follows:

          g.foldl_arcs(p, [] (auto acc, auto node)
	  {
	    return acc + arc->get_info();
	  });

      @param[in] init initial value of accumulator
      @param[in] op to be performed, which must match the
      signature previously explained.
      @return the final value of accumulator after full traversal.
   */
  template <typename T = Arc_Type, class Op>
    requires std::is_invocable_r_v<T, Op &, const T &, Arc *>
  T foldl_arcs(const T & init,
               Op op) const
  {
    T ret = init;
    for_each_arc([&ret, &op](Arc *p) { ret = Aleph::concepts_detail::invoke_as<T(const T &, Arc *)>::call(op, ret, p); });
    return ret;
  }

  /** Folding of arcs of a node.

      `foldl_arcs(p, init, operation)` traverse all the arcs adjacent to
      node `p` and maintain an accumulator value `acc` whose initial
      value is `init`. On each arc `a`, it performs `operation(acu, a)`
      which must match with the following signature:

          T operation(const T &, Arc * a)

      So, on each call it is peformed:

          acc = operation(acc, a);

      Therefore `acc` serves as an accumulator.

      Since `foldl_arcs()` is defined via `std::function` wrapper, it is very
      important to match the expected signature of `operation`. A proper
      and sure way of quickly define `operation` is by using `auto`
      parameters.

      For example, suppose that the arcs contain doubles and that you
      want to compute the total sum, then you could do it as follows:

          g.foldl_arcs(p, [] (auto acc, auto node)
	  {
	    return acc + arc->get_info();
	  });

      @param[in] p node from where to access its adjacent arcs
      @param[in] init initial value of accumulator
      @param[in] op to be performed, which must match the
      signature previously explained.
      @return the final value of accumulator after full traversal.
   */
  template <typename T = Arc_Type, class Op>
    requires std::is_invocable_r_v<T, Op &, const T &, Arc *>
  T foldl_arcs(Node *p, const T & init,
               Op op) const
  {
    T ret = init;
    for_each_arc(p, [&ret, &op](Arc *a) { ret = Aleph::concepts_detail::invoke_as<T(const T &, Arc *)>::call(op, ret, a); });
    return ret;
  }

  /** Filter the nodes satisfying a condition.

      `filter_nodes(op)` traverses each node of graph and recolects
      those satisfying the condition expressed by `op`. `op` must match
      the following signature:

          bool op(Node * p)

      If `op(p)` returns `true`, then `p` is filtered (recollected)
      towards a final dynamic list containing the filtered nodes.

      For example, if the nodes contain integer, then the following code
      snippet recollects those nodes whose value is greater than `x`:

          g.filter_nodes([x] (auto p) { return p->get_info() > x; });

      @param[in] op operation implementing the filtering condition.
      @return a DynList<Node*> object containing the filtered nodes.
      @throw bad_alloc if there is no enough memory for building the
      full returning list.
   */
  template <class Op>
    requires Aleph::PredicateWith<Op &, Node *&>
  auto filter_nodes(Op & op) const
  {
    DynList<Node *> ret;
    for_each_node([&ret, &op](Node *p)
                    {
                      if (op(p))
                        ret.append(p);
                    });
    return ret;
  }

  /// Overload of `filter_nodes(Op&)` that accepts rvalues.
  template <class Op>
    requires Aleph::PredicateWith<Op &, Node *&>
  auto filter_nodes(Op && op) const
  {
    return filter_nodes(op);
  }

  /** Filter the arcs of graph satisfying a condition.

      `filter_arcs(op)` traverses each arc of graph and recolects
      those satisfying the condition expressed by `op`. `op` must match
      the following signature:

          bool op(Arc * a)

      If `op(p)` returns `true`, then `a` is filtered (recollected)
      towards a final dynamic list containing the filtered arcs.

      For example, if the arcs contain integers, then the following code
      snippet recollects those nodes whose value is greater than `x`:

          g.filter_arcs([x] (auto a) { return a->get_info() > x; });

      @param[in] op operation implementing the filtering condition.
      @return a DynList<Arc*> object containing the filtered arcs.
      @throw bad_alloc if there is no enough memory for building the
      full returning list.
   */
  template <class Op>
    requires Aleph::PredicateWith<Op &, Arc *&>
  auto filter_arcs(Op & op) const
  {
    DynList<Arc *> ret;
    for_each_arc([&ret, &op](Arc *a)
                   {
                     if (op(a))
                       ret.append(a);
                   });
    return ret;
  }

  /// Overload of `filter_arcs(Op&)` that accepts rvalues.
  template <class Op>
    requires Aleph::PredicateWith<Op &, Arc *&>
  auto filter_arcs(Op && op) const
  {
    return filter_arcs(op);
  }

  /** Filter the arcs adjacent to a node satisfying a condition.

      `filter_arcs(p, op)` traverses each arc adjacent to node `p` and
      recolects those satisfying the condition expressed by `op`. `op`
      must match the following signature:

          bool op(Arc * a)

      If `op(p)` returns `true`, then `a` is filtered (recollected)
      towards a final dynamic list containing the filtered arcs.

      For example, in order to get the arcs whose target node have degree
      greater than `n` you could do it as follows:

          g.filter_arcs(p, [&g, p, n] (auto a)
	  {
	    return g.degree(g.get_connected_node(a, p)) > n;
	  });

      Note the closure (or captured) data: the graph `g`, by reference
      in order to avoid copying it, the pointer `p` to te source node
      and the value of `n`.

      @param[in] p pointer to node wanted to explore and to filter its
      adjacent arcs.
      @param[in] op operation implementing the filtering condition.
      @return a DynList<Arc*> object containing the filtered arcs.
      @throw bad_alloc if there is no enough memory for building the
      full returning list.
  */
  template <class Op>
    requires Aleph::PredicateWith<Op &, Arc *&>
  auto filter_arcs(Node *p, Op & op) const
  {
    DynList<Arc *> ret;
    for_each_arc(p, [&ret, &op](Arc *a)
                   {
                     if (op(a))
                       ret.append(a);
                   });
    return ret;
  }

  /// Overload of `filter_arcs(Node*, Op&)` that accepts rvalues.
  template <class Op>
    requires Aleph::PredicateWith<Op &, Arc *&>
  auto filter_arcs(Node *p, Op && op) const
  {
    return filter_arcs(p, op);
  }

  /** Determine if exists at least a node satisfying a condition.

      `exists_node(op)` returns `true` if at least a node of graph
      satisfies the condition expressed by `operation`.

      The operation has \f$O(V)\f$ complexity for the worst case.

      \remark Note that `exists_node()` is the oppossite or complement
      of `all_nodes()`. In fact, `exists_node(op)` could be written, in
      terms of `all_nodes(op)` as follows:

          not g.all_nodes([&op] (auto p) { return not op(p); });

      \param[in] op operation for testing existing condition
      \return `true` if at least a node satisfaying the condition is
      found; `false` otherwise.
      @see all_nodes()
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Node *&>
  bool exists_node(Operation & op) const
  {
    return not traverse_nodes([&op](Node *p) { return not op(p); });
  }

  /// Overload of `exists_node(Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Node *&>
  bool exists_node(Operation && op = Operation()) const
  {
    return exists_node(op);
  }

  /** Determine if exists at least a arc satisfying a condition.

      `exists_arc(op)` returns `true` if at least a node of graph
      satisfies the condition expressed by `operation`.

      The operation has \f$O(E)\f$ complexity for the worst case.

      \remark Note that `exists_arc()` is the oppossite or complement
      of `all_arcs()`. In fact, `exists_arc(op)` could be written, in
      terms of `all_arc(op)` as follows:

          not g.all_arc([&op] (auto p) { return not op(p); });

      \param[in] op operation for testing existing condition
      \return `true` if at least a node satisfaying the condition is
      found; `false` otherwise.
      @see all_arcs()
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  bool exists_arc(Operation & op) const
  {
    return not traverse_arcs([&op](Arc *a) { return not op(a); });
  }

  /// Overload of `exists_arc(Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  bool exists_arc(Operation && op = Operation()) const
  {
    return exists_arc(op);
  }

  /** Determine if exists at least a arc adjacent to a node satisfying a
      condition.

      `exists_arc(p, op)` returns `true` if at least a node adjacent to `p`
      satisfies the condition expressed by `operation`.

      The operation has \f$O(V)\f$ complexity for the worst case;
      concretely on dense graphs, but it trends to be much lesser for
      sparsed graphs.

      \remark Note that `exists_arc()` is the oppossite or complement
      of `all_arcs()`. In fact, `exists_arc(p, op)` could be written, in
      terms of `all_arc(p, op)` as follows:

          not g.all_arc(p, [&op] (auto p) { return not op(p); });

      \param[in] p node from which you want to access its arcs
      \param[in] op operation for testing existing condition
      \return `true` if at least a node satisfaying the condition is
      found; `false` otherwise.
      @see all_arcs(Node * p)
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  bool exists_arc(Node *p, Operation & op) const
  {
    return not traverse_arcs(p, [&op](Arc *a) { return not op(a); });
  }

  /// Overload of `exists_arc(Node*, Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  bool exists_arc(Node *p, Operation && op = Operation()) const
  {
    return exists_arc(p, op);
  }

  /** Determine if no node satisfies a condition.
  
      `none_node(op)` returns `true` if no node of graph satisfies the
      condition expressed by `op`. It is the logical complement of
      `exists_node()`.
      
      Equivalent to: `not exists_node(op)`
      
      The operation has \f$O(V)\f$ complexity for the worst case.
      
      @param op predicate to test
      @return `true` if no node satisfies the condition; `false` otherwise
      @see exists_node()
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Node *&>
  bool none_node(Operation & op) const
  {
    return not exists_node(op);
  }

  /// Overload of `none_node(Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Node *&>
  bool none_node(Operation && op) const
  {
    return none_node(op);
  }

  /** Determine if no arc satisfies a condition.
  
      `none_arc(op)` returns `true` if no arc of graph satisfies the
      condition expressed by `op`. It is the logical complement of
      `exists_arc()`.
      
      Equivalent to: `not exists_arc(op)`
      
      The operation has \f$O(E)\f$ complexity for the worst case.
      
      @param op predicate to test
      @return `true` if no arc satisfies the condition; `false` otherwise
      @see exists_arc()
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  bool none_arc(Operation & op) const
  {
    return not exists_arc(op);
  }

  /// Overload of `none_arc(Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  bool none_arc(Operation && op) const
  {
    return none_arc(op);
  }

  /** Determine if no arc adjacent to a node satisfies a condition.
  
      @param p node from which to check adjacent arcs
      @param op predicate to test
      @return `true` if no adjacent arc satisfies the condition
      @see exists_arc(Node*, Operation&)
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  bool none_arc(Node *p, Operation & op) const
  {
    return not exists_arc(p, op);
  }

  /// Overload of `none_arc(Node*, Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  bool none_arc(Node *p, Operation && op) const
  {
    return none_arc(p, op);
  }

  /** Count the nodes satisfying a condition.
  
      `count_nodes(op)` traverses all nodes and counts how many satisfy
      the predicate `op`.
      
      The operation has \f$O(V)\f$ complexity.
      
      @param op predicate to test (default: count all nodes)
      @return number of nodes satisfying the condition
      
      @par Example:
      @code
      // Count nodes with value > 10
      size_t n = g.count_nodes([](auto p) { return p->get_info() > 10; });
      @endcode
   */
  template <class Operation = std::function<bool(Node*)>>
    requires Aleph::PredicateWith<Operation &, Node *&>
  size_t count_nodes(Operation op = [](Node*) { return true; }) const
  {
    size_t count = 0;
    for_each_node([&count, &op](Node *p) { if (op(p)) ++count; });
    return count;
  }

  /** Count the arcs satisfying a condition.
  
      `count_arcs(op)` traverses all arcs and counts how many satisfy
      the predicate `op`.
      
      The operation has \f$O(E)\f$ complexity.
      
      @param op predicate to test (default: count all arcs)
      @return number of arcs satisfying the condition
      
      @par Example:
      @code
      // Count arcs with weight > 5.0
      size_t n = g.count_arcs([](auto a) { return a->get_info() > 5.0; });
      @endcode
   */
  template <class Operation = std::function<bool(Arc*)>>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  size_t count_arcs(Operation op = [](Arc*) { return true; }) const
  {
    size_t count = 0;
    for_each_arc([&count, &op](Arc *a) { if (op(a)) ++count; });
    return count;
  }

  /** Count arcs adjacent to a node satisfying a condition.
  
      @param p node from which to count adjacent arcs
      @param op predicate to test (default: count all adjacent arcs)
      @return number of adjacent arcs satisfying the condition
   */
  template <class Operation = std::function<bool(Arc*)>>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  size_t count_arcs(Node *p, Operation op = [](Arc*) { return true; }) const
  {
    size_t count = 0;
    for_each_arc(p, [&count, &op](Arc *a) { if (op(a)) ++count; });
    return count;
  }

  /** Sum values derived from arcs adjacent to a node.
  
      `sum_arcs(p, extract)` sums the values extracted from each arc
      adjacent to node `p` using the `extract` function.
      
      @tparam T the numeric type to sum (default: double)
      @param p node from which to sum adjacent arc values
      @param extract function Arc* -> T (default: arc info)
      @return sum of extracted values
      
      @par Example:
      @code
      // Sum weights of adjacent arcs
      double total = g.sum_arcs<double>(p, [](auto a) { return a->get_info(); });
      @endcode
   */
  template <typename T = double, class Extract>
    requires requires(T &sum, Extract &extract, Arc *a) { sum += extract(a); }
  T sum_arcs(Node *p, Extract extract) const
  {
    T sum = T{0};
    for_each_arc(p, [&sum, &extract](Arc *a) { sum += extract(a); });
    return sum;
  }
  
  /// Overload of `sum_arcs(Node*, Extract)` using the arc info as extractor.
  template <typename T = double>
  T sum_arcs(Node *p) const
  {
    T sum = T{0};
    for_each_arc(p, [&sum](Arc *a) { sum += static_cast<T>(a->get_info()); });
    return sum;
  }

  /** Find the minimum arc adjacent to a node.
  
      `min_arc(p, cmp)` returns the arc adjacent to `p` with the minimum
      value according to the comparator `cmp`.
      
      @param p node from which to find minimum adjacent arc
      @param cmp comparator (default: compare arc info with <)
      @return pointer to minimum arc, or nullptr if no arcs
      
      @par Example:
      @code
      // Find arc with minimum weight
      auto min_a = g.min_arc(p);
      @endcode
   */
  template <class Compare = std::function<bool(Arc*, Arc*)>>
    requires Aleph::PredicateWith<Compare &, Arc *&, Arc *&>
  Arc* min_arc(Node *p, Compare cmp = [](Arc *a, Arc *b) { 
    return a->get_info() < b->get_info(); 
  }) const
  {
    Arc* result = nullptr;
    for_each_arc(p, [&result, &cmp](Arc *a) {
      if (result == nullptr or cmp(a, result))
        result = a;
    });
    return result;
  }

  /** Find the maximum arc adjacent to a node.
  
      `max_arc(p, cmp)` returns the arc adjacent to `p` with the maximum
      value according to the comparator `cmp`.
      
      @param p node from which to find maximum adjacent arc
      @param cmp comparator (default: compare arc info with <)
      @return pointer to maximum arc, or nullptr if no arcs
      
      @par Example:
      @code
      // Find arc with maximum weight
      auto max_a = g.max_arc(p);
      @endcode
   */
  template <class Compare = std::function<bool(Arc*, Arc*)>>
    requires Aleph::PredicateWith<Compare &, Arc *&, Arc *&>
  Arc* max_arc(Node *p, Compare cmp = [](Arc *a, Arc *b) { 
    return a->get_info() < b->get_info(); 
  }) const
  {
    Arc* result = nullptr;
    for_each_arc(p, [&result, &cmp](Arc *a) {
      if (result == nullptr or cmp(result, a))
        result = a;
    });
    return result;
  }

  /** Find the minimum arc in the entire graph.
  
      @param cmp comparator (default: compare arc info with <)
      @return pointer to minimum arc, or nullptr if graph has no arcs
   */
  template <class Compare = std::function<bool(Arc*, Arc*)>>
    requires Aleph::PredicateWith<Compare &, Arc *&, Arc *&>
  Arc* min_arc(Compare cmp = [](Arc *a, Arc *b) { 
    return a->get_info() < b->get_info(); 
  }) const
  {
    Arc* result = nullptr;
    for_each_arc([&result, &cmp](Arc *a) {
      if (result == nullptr or cmp(a, result))
        result = a;
    });
    return result;
  }

  /** Find the maximum arc in the entire graph.
  
      @param cmp comparator (default: compare arc info with <)
      @return pointer to maximum arc, or nullptr if graph has no arcs
   */
  template <class Compare = std::function<bool(Arc*, Arc*)>>
    requires Aleph::PredicateWith<Compare &, Arc *&, Arc *&>
  Arc* max_arc(Compare cmp = [](Arc *a, Arc *b) { 
    return a->get_info() < b->get_info(); 
  }) const
  {
    Arc* result = nullptr;
    for_each_arc([&result, &cmp](Arc *a) {
      if (result == nullptr or cmp(result, a))
        result = a;
    });
    return result;
  }

  /** Partition nodes into two groups based on a predicate.
  
      `partition_nodes(op)` divides all nodes into two lists: those that
      satisfy `op` and those that don't.
      
      The operation has \f$O(V)\f$ complexity.
      
      @param op predicate to partition by
      @return pair of (nodes satisfying op, nodes not satisfying op)
      
      @par Example:
      @code
      auto [high, low] = g.partition_nodes([](auto p) { return p->get_info() > 10; });
      @endcode
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Node *&>
  std::pair<DynList<Node*>, DynList<Node*>> partition_nodes(Operation op) const
  {
    DynList<Node*> yes, no;
    for_each_node([&yes, &no, &op](Node *p) {
      if (op(p))
        yes.append(p);
      else
        no.append(p);
    });
    return {std::move(yes), std::move(no)};
  }

  /** Partition arcs into two groups based on a predicate.
  
      `partition_arcs(op)` divides all arcs into two lists: those that
      satisfy `op` and those that don't.
      
      The operation has \f$O(E)\f$ complexity.
      
      @param op predicate to partition by
      @return pair of (arcs satisfying op, arcs not satisfying op)
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  std::pair<DynList<Arc*>, DynList<Arc*>> partition_arcs(Operation op) const
  {
    DynList<Arc*> yes, no;
    for_each_arc([&yes, &no, &op](Arc *a) {
      if (op(a))
        yes.append(a);
      else
        no.append(a);
    });
    return {std::move(yes), std::move(no)};
  }

  /** Get all adjacent nodes (neighbors) of a node.
  
      For undirected graphs, returns all connected nodes.
      For directed graphs, returns the union of in-nodes and out-nodes.
      
      A digraph keeps each arc only in the list of its source: it walks all
      its arcs, and gives each node once, first those that `p` goes to. In
      an undirected graph, a node goes as many times as the arcs that join
      it to `p`.

      @param p node from which to get neighbors
      @return list of all adjacent nodes (without duplicates for digraphs)
      @throw std::bad_alloc if there is not enough memory

      @par Complexity
      O(d) in an undirected graph, with d the arcs of `p`; O(E log V) in a
      digraph
      
      @par Example:
      @code
      auto neighbors = g.adjacent_nodes(p);
      @endcode
   */
  DynList<Node*> adjacent_nodes(Node *p) const
  {
    DynList<Node*> result;
    if (not is_digraph())
      {
        for_each_arc(p, [this, p, &result](Arc *a) {
          result.append(get_connected_node(a, p));
        });
        return result;
      }

    DynSetTree<Node*> seen;
    auto add = [&seen, &result](Node *q) {
      if (seen.insert(q) != nullptr)
        result.append(q);
    };
    for_each_arc(p, [this, &add](Arc *a) { add(get_tgt_node(a)); });
    for_each_arc([this, p, &add](Arc *a) {
      if (get_tgt_node(a) == p)
        add(get_src_node(a));
    });
    return result;
  }

  /** Linear search of a node.

      Search linearly a node satisfying the condition `op`.

      This method is some similar to `exists_node()`; the difference is
      that it returns a pointer and its value indicates the success of
      search.

      The complexity is \f$O(V)\f$ for the worst case.

      \param[in] op the criteria.
      @return a valid pointer to found node if a node satisfies the
      criteria or `nullptr` otherwise

      @see exists_node()
   */
  template <class Op>
    requires Aleph::PredicateWith<Op &, std::decay_t<typename Aleph::graph_dry_detail::node_curr<GT, Op>::type> &>
  Node * search_node(Op & op) const
  {
    for (typename GT::Node_Iterator it(*const_me()); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr();
        if (op(p))
          return p;
      }
    return nullptr;
  }

  /// Overload of `search_node(Op&)` that accepts rvalues.
  template <class Op>
    requires Aleph::PredicateWith<Op &, std::decay_t<typename Aleph::graph_dry_detail::node_curr<GT, Op>::type> &>
  Node * search_node(Op && op) const
  {
    return search_node(op);
  }

  /** Find a node mathing a content.

      `find_node(info)`, which is a wrapper to `search_node()`, search a
      nodo whose `get_info()` result matches with the `info`
      parameter. The comparison is done via de operator `==` on the
      class `Node_Type`, which is usually the case.

      \param[in] info to be compared with nodes content
      \return a valid pointer to a node if there is one mathing `info`
      or `nullptr` otherwise.
   */
  Node * find_node(const Node_Type & info) const
    noexcept(noexcept(static_cast<bool>(std::declval<Node_Type &>() == std::declval<const Node_Type &>())))
  {
    return search_node([&info](auto p) { return static_cast<bool>(p->get_info() == info); });
  }

  /** Linear search of an arc.

      Search linearly an arc satisfying the condition `op`.

      This method is some similar to `exists_arc()`; the difference is
      that it returns a pointer and its value indicates the success of
      search.

      The complexity is \f$O(E)\f$ for the worst case.

      \param[in] op the criteria.
      @return a valid pointer to found arc if an arc satisfies the
      criteria or `nullptr` otherwise

      @see exists_arc()
   */
  template <class Op>
    requires Aleph::PredicateWith<Op &, std::decay_t<typename Aleph::graph_dry_detail::arc_curr<GT, Op>::type> &>
  Arc * search_arc(Op & op) const
  {
    for (typename GT::Arc_Iterator it(*const_me()); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr();
        if (op(a))
          return a;
      }
    return nullptr;
  }

  /// Overload of `search_arc(Op&)` that accepts rvalues.
  template <class Op>
    requires Aleph::PredicateWith<Op &, std::decay_t<typename Aleph::graph_dry_detail::arc_curr<GT, Op>::type> &>
  Arc * search_arc(Op && op) const
  {
    return search_arc(op);
  }

  /** Find an arc mathing a content.

      `find_arc(info)`, which is a wrapper to `search_arc()`, searches a
      arc whose `get_info()` result matches with the `info`
      parameter. The comparison is done via de operator `==` on the
      class `Arc_Type`, which is usually the case.

      \param[in] info to be compared with arcs content
      \return a valid pointer to a arc if there is one mathing `info`
      or `nullptr` otherwise.
  */
  Arc * find_arc(const Arc_Type & info) const
    noexcept(noexcept(static_cast<bool>(std::declval<Arc_Type &>() == std::declval<const Arc_Type &>())))
  {
    return search_arc([&info](auto a) { return static_cast<bool>(a->get_info() == info); });
  }

  /** Linear search of an arc.

      Search linearly an arc satisfying the condition `op`.

      This method is some similar to `exists_arc()`; the difference is
      that it returns a pointer and its value indicates the success of
      search.

      The complexity is \f$O(V)\f$ for the worst case.

      \param[in] p pointer to the node from which the adjacent arcs want
      to be searched.
      \param[in] op the criteria.
      @return a valid pointer to found node if a node satisfies the
      criteria or `nullptr` otherwise

      @see exists_arc(Node * p, Operation & op)
   */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  Arc * search_arc(Node *p, Operation & op) const
  {
    for (typename GT::Node_Arc_Iterator it(p); it.has_curr(); it.next_ne())
      {
        Arc *arc = it.get_curr();
        if (op(arc))
          return arc;
      }
    return nullptr;
  }

  /// Overload of `search_arc(Node*, Operation&)` that accepts rvalues.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, Arc *&>
  Arc * search_arc(Node *p, Operation && op = Operation()) const
  {
    return search_arc(p, op);
  }

  /** Search an arc linking two nodes.

      `search_arc(src, tgt)` searches an arc linking `src` with
      `tgt`. The method inspect the arcs adjacent to `src` verifying
      whether a target is or not `tgt`.

      This method is conceived for both directed and non directed
      graphs. But in the not directed case, the notion of source and
      target node has not much sense. The result of `search_node(src,
      tgt)` is the same than `search_node(tgt, src)`.

      \note If you require search arcs in directed graphs, the use
      `search_directed()`

      The complexity is $\f$O(V)\f$ worst case.

      \param[in] src source node
      \param[in] tgt target node
      \return a valid pointer to an arc if this was found or `nullptr`
      otherwise.

      \see search_directed_arc()
   */
  Arc * search_arc(Node *src, Node *tgt) const noexcept
  {
    for (typename GT::Node_Arc_Iterator it(src); it.has_curr(); it.next_ne())
      if (it.get_tgt_node_ne() == tgt)
        return it.get_curr();
    return nullptr;
  }

  /** Return a container with all the nodes of the graph.

      `nodes()` recollects all the nodes of the graph and builds a
      container with all them inserted. The container type is a template
      parameter, which by default is `DynList`.

      \return a container, according the template parameter, with all
      the nodes into it.
      \throw bad_alloc if there is no enough memory
   */
  template <template <typename> class Container = Aleph::DynList>
  Container<Node *> nodes() const
  {
    Container<Node *> ret;
    for_each_node([&ret](Node *p) { ret.append(p); });
    return ret;
  }

  /** Return a container with all the arcs of the graph.

      `arcs()` recollects all the arcs of the graph and builds a
      container with all them inserted. The container type is a template
      parameter, which by default is `DynList`.

      \return a container, according the template parameter, with all
      the arcs into it.
      \throw bad_alloc if there is no enough memory
   */
  template <template <typename> class Container = Aleph::DynList>
  Container<Arc *> arcs() const
  {
    Container<Arc *> ret;
    for_each_arc([&ret](Arc *a) { ret.append(a); });
    return ret;
  }

  /** Return a container with all the arcs adjacent to a node.

      `arcs()` recollects all the arcs adjacent to node `p` and builds a
      container with all them inserted. The container type is a template
      parameter, which by default is `DynList`.

      \return a container, according the template parameter, with all
      the arcs into it.
      \throw bad_alloc if there is no enough memory
   */
  template <template <typename> class Container = Aleph::DynList>
  Container<Arc *> arcs(Node *p) const
  {
    Container<Arc *> ret;
    this->for_each_arc(p, [&ret](Arc *a) { ret.append(a); });
    return ret;
  }

  /** Obtains an iterator to the nodes of graph.

      This method is useful for shorting the iterator initialization. A
      traditional way for writing an iterator is as follows:

          for (typename GT::Node_Iterator it(g); it.has_curr(); it.next())
	    operation on current node

      With get_node_it() The previous snippet could be more shortly written
      thus:

          for (auto it = g.get_node_it(); it.has_curr(); it.next())
	    operation on current node

      @return an instantiated iterator on the nodes positioned at the
      first node.
  */
  auto get_node_it() const noexcept
  {
    return typename GT::Node_Iterator(*const_me());
  }

  /** Obtains an iterator to the arc of graph.

      This method is useful for shorting the iterator initialization. A
      traditional way for writing an iterator is as follows:

          for (typename GT::Arc_Iterator it(g); it.has_curr(); it.next())
	    operation on current arc

      With get_arc_it() The previous snippet could be more shortly written
      thus:

          for (auto it = g.get_arc_it(); it.has_curr(); it.next())
	    operation on current arc

      @return an instantiated iterator on the arcs positioned at the
      first arc.
  */
  auto get_arc_it() const noexcept
  {
    return typename GT::Arc_Iterator(*const_me());
  }

  /** Obtains an iterator to the adjacent arcs of a node.

      This method is useful for shorting the iterator initialization. A
      traditional way for writing an iterator on the arcs of a node is
      as follows:

          for (typename GT::Node_Arc_Iterator it(g); it.has_curr(); it.next())
	    operation on current arc

      With get_arc_it(p) The previous snippet could be more shortly written
      thus:

          for (auto it = g.get_arc_it(p); it.has_curr(); it.next())
	    operation on current arc

      @return an instantiated iterator on the arcs positioned at the
      first arc.
  */
  auto get_arc_it(Node *p) const noexcept
  {
    return typename GT::Node_Arc_Iterator(p);
  }

  /** Filter for input arcs of a node.

      This class is intended to be used in a arc iterator for only
      shwoing the input arcs.

      When an arc is created, the source and target nodes are
      specified. For example:

          auto a = g.insert_arc(s, t)

      creates an arc linking the nodes `s` and `t`. If `g` is a directed
      graph, then the notion of source and target has much sense. This
      sense in esential. In this case \f$s \longrightarrow t \ neq t
      \longrightarrow s\f$. The classes `List_Digraph`, `List_SDigraph`
      and `Array_Digraph` were conceived for explicit modeling of
      directed graphs.

      However, sometimes is very useful to consider the sense
      \f$s \longrightarrow t\f$ i graph classes that do not explicitely
      model the sense. The `In_Filt` filter used in combination with a
      filter iterator on arcs, is used for filtering arcs whose target is
      the node on the which one is iterating.

      This class in intensively used in `Aleph-w` (\f$\aleph_\omega\f$)
      network flows, which, in order to directly have the residual net,
      use non-directed graphs instead of directed ones.

      Normally you must not worry by the existence of this class. It is
      transparently used by the class `In_Iterator`

      @ingroup Graphs
   */
  struct In_Filt
  {
    Node *tgt = nullptr; /// target node of iteration

    /// Buld a filter on input arcs to arc `__tgt`
    In_Filt(Node *__tgt = nullptr) noexcept : tgt(__tgt)
    { /* empty */
    }

    /// Return true if the arc `a` is incoming arc to `tgt`; `false`
    /// otherwise
    bool operator ()(Arc *a) const noexcept
    {
      assert(tgt);
      return a->tgt_node == tgt;
    }

    ///  Return the source node of arc `a`
    Node * get_node(Arc *a) const noexcept
    {
      assert(tgt);
      return (typename GT::Node *) a->src_node;
    }
  };

  /** Filter for output arcs of a node.

      This class is intended to be used in a arc iterator for only
      shwoing the output arcs.

      When an arc is created, the source and target nodes are
      specified. For example:

          auto a = g.insert_arc(s, t)

      creates an arc linking the nodes `s` and `t`. If `g` is a directed
      graph, then the notion of source and target has an esential
      sense. In this case \f$s \longrightarrow t \ neq t \longrightarrow
      s\f$. The classes `List_Digraph`, `List_SDigraph` and
      `Array_Digraph` were conceived for explicit modeling of directed
      graphs.

      However, sometimes is very useful to consider the sense
      \f$s \longrightarrow t\f$ i graph classes that do not explicitely
      model the sense. The `Out_Filt` filter used in combination with a
      filter iterator on arcs, is used for filtering arcs whose source
      is connected to the node on the which one is iterating.

      This class in intensively used in `Aleph-w` (\f$\aleph_\omega\f$)
      network flows, which, in order to directly have the residual net,
      use non-directed graphs instead of directed ones.

      Normally you must not worry by the existence of this class. It is
      transparently used by the class `Out_Iterator`

      @ingroup Graphs
   */
  struct Out_Filt
  {
    Node *src = nullptr; /// source node of iteration

    /// Build a output filter of arc outcoming from `__src`
    Out_Filt(Node *__src) noexcept : src(__src)
    { /* empty */
    }

    /// Return `true` if `a` is a outcoming arc from `src`; `false`
    /// otherwise
    bool operator ()(Arc *a) const noexcept
    {
      assert(src);
      return a->src_node == src;
    }

    /// Return the source node of arc `a` (whose target is `tgt`)
    Node * get_node(Arc *a) const noexcept
    {
      assert(src);
      return (Node *) a->tgt_node;
    }
  };

  /** Special iterator for distinguishing input arcs of output ones.

      The intended use of this iterator is to traverse the arcs linked to
      a node `p` inserted in a non-directed graph and to filter those
      arcs that are incoming or outcoming respect to `p`.

      The in/out feature is given by the filter.

      For example, for iterating on the input arcs of node `p`, we can do:

          for (GT::Digraph_Iterator<In_Filt> it(p); it.has_curr(); it.next())
	    auto a = it.get_curr(); // this arc is incoming q --> p

      Although this iterator is exclusivelly conceived for dealing with
      incoming or outcoming arcs. it could be used as filtered
      iterator. That is, you could to configure the filter for filtering
      arcs according your own criteria. In this case, we recommend to
      use the aliased version Filter_Iterator.

      Apart from the fact that some arcs are filtered, the interface is
      identical to the `Aleph-w` (\f$\aleph_\omega\f$) iterators.

      @see Out_Iterator In_Iterator Filter_Iterator
      @ingroup Graphs
   */
  template <class Filter>
  class Digraph_Iterator
  {
    using Itor = Filter_Iterator<Node *, typename GT::Node_Arc_Iterator, Filter>;

    Filter filt;
    Itor it;

  public:
    /// Whether what the filter says of an arc cannot throw, nor its
    /// conversion to bool: the moves without checks and the resets are
    /// noexcept then
    static constexpr bool shows_ne = noexcept(std::declval<Itor &>().next_ne());

    using Item_Type = typename Itor::Item_Type; /// the type of items (Arc*)

    using Iterator_Type = Itor;

    /// Whether the iterator moves back: the iterators of the lists of
    /// `List_SGraph` go only forward, and have no prev()
    static constexpr bool goes_back = Itor::goes_back;

    /// Whether the iterator goes to its last arc, which reset_last() needs
    static constexpr bool goes_to_last = Itor::goes_to_last;

    /// Instantiate an filtered iterator for arcs on the node `p`
    Digraph_Iterator(Node *p) : filt(p), it(p, filt)
    {
      // empty
    }

    /// next() without its check: the current arc must exist. `noexcept`
    /// when the filter is (shows_ne); else what the filter throws goes out
    void next_ne() noexcept(shows_ne) { it.next_ne(); }

    /// Advance to next arc. Throw `overflow_error` if there is no
    /// current arc
    void next() { it.next(); }

    /// back to previous item. Throw `underflow_error` if there is no
    /// current arc. Only where the iterator moves back (goes_back)
    void prev() requires goes_back { it.prev(); }

    /// prev() without exceptions. Only where the iterator moves back
    void prev_ne() requires goes_back { it.prev_ne(); }

    /// Return true is the iterator has a current arc
    bool has_curr() const noexcept { return it.has_curr(); }

    /// Return the current arc. Throws `overflow_error` if there is no
    /// current arc
    typename GT::Arc * get_curr() const { return it.get_curr(); }

    typename GT::Arc * get_curr_ne() const noexcept { return it.get_curr_ne(); }

    /// @brief See `get_curr()`.
    auto get_current_arc() const { return get_curr(); }

    auto get_current_arc_ne() const noexcept { return get_curr_ne(); }

    /// Return the node connected to `p` (passed during construction)
    /// and linked through `a`
    typename GT::Node * get_node(typename GT::Arc *a) const noexcept
    {
      return filt.get_node(a);
    }

    /// Return the node connected to `p` (passed during construction)
    /// and linked through the current arc
    typename GT::Node * get_node_ne() const noexcept
    {
      return this->get_node(this->get_curr_ne());
    }

    /// Backward-compatible alias: return target node (same as `get_node_ne()`).
    auto get_tgt_node_ne() const noexcept { return get_node_ne(); }

    typename GT::Node * get_node() const
    {
      return this->get_node(this->get_curr());
    }

    /// Backward-compatible alias: return target node (same as `get_node()`).
    auto get_tgt_node() const { return get_node(); }

    /// Reset the iterator to first arc
    void reset_first() noexcept(shows_ne) { it.reset_first(); }

    /// Reset the iterator to last arc. Only where the iterator goes to
    /// its last arc (goes_to_last)
    void reset_last() noexcept(shows_ne) requires goes_to_last { it.reset_last(); }
  };

  /** Alias for `Digraph_Iterator` */
  // template <class Filt> using Filter_Iterator = Digraph_Iterator<Filt>;

  /** Iterator on the arcs that go into a node.

      It walks the list of the node, which holds the arcs into it only in
      a graph that is not directed: a digraph keeps each arc only in the
      list of its source. So the iterator has two forms:

      - `In_Iterator(p)` walks the list of `p`. On a digraph it sees only
        the loops of `p`; the digraph types (see `DigraphType`) have their
        own `In_Iterator`, whose form that takes only the node does not
        compile.
      - `In_Iterator(g, p)` takes the graph: it walks the list of `p`, and
        throws `domain_error` if `g` says that it is directed, as a graph
        of an undirected type does after `set_digraph(true)`. The
        `In_Iterator` of a digraph type walks the arcs of the graph.

      The methods on the arcs into a node, as `in_arcs()` and
      `in_degree()`, tell a digraph at run time; to go through the arcs
      into many nodes of a digraph, `In_Arcs_Index` takes \f$O(V + E)\f$
      once.

      @ingroup Graphs
   */
  struct In_Iterator : Digraph_Iterator<In_Filt>
  {
  private:
    using Base = Digraph_Iterator<In_Filt>;

    // Throws the domain_error of In_Iterator(g, p) on a graph that says
    // that it is directed; out of line, so that the iterator on a graph
    // that is not directed costs only the test
    [[gnu::noinline, gnu::cold]] static void refuse_a_digraph()
    {
      ah_domain_error()
        << "In_Iterator(g, p): the graph says that it is directed, so that its arcs into p "
        << "are not in the list of p: use the in_ methods of the graph, or In_Arcs_Index";
    }

    // The node of a graph that is not directed, whose list holds the arcs
    // into it
    static Node * of_lists(const GT & g, Node *p)
    {
      if (g.is_digraph()) [[unlikely]]
        refuse_a_digraph();
      return p;
    }

  public:
    /** Iterator on the list of `p`, which holds the arcs into `p` only in a
        graph that is not directed.

        @param[in] p the node.
    */
    In_Iterator(Node *p) : Base(p)
    {
      // empty
    }

    /** Iterator on the arcs into `p` of `g`, a graph that is not directed:
        those of the list of `p`.

        @param[in] g the graph of `p`.
        @param[in] p the node.
        @throw domain_error if `g` says that it is directed.
    */
    In_Iterator(const GT & g, Node *p) : Base(of_lists(g, p))
    {
      // empty
    }
  };

  /// Iterator on the arcs that go out of a node
  struct Out_Iterator : Digraph_Iterator<Out_Filt>
  {
    using Digraph_Iterator<Out_Filt>::Digraph_Iterator;
  };

  /** Return an input iterator on the incoming arcs to `p`

      This method is useful for shorting an input iterator
      initialization. A traditional way for writing an input iterator on
      the arcs of a node is as follows:

          for (typename GT::In_Iterator it(g, p); it.has_curr(); it.next())
	    operation on current arc

      With get_in_it(p) The previous snippet could be more shortly written
      thus:

          for (auto it = g.get_in_it(p); it.has_curr(); it.next())
	    operation on current arc

      The iterator is `In_Iterator(g, p)`, which walks the list of `p`; a
      digraph type has its own get_in_it(), whose iterator walks the arcs
      of the graph.

      @return an instantiated input iterator on the arcs positioned at the
      first arc.
      @throw domain_error if the graph says that it is directed (see
      In_Iterator).
  */
  In_Iterator get_in_it(Node *p) const { return In_Iterator(*const_me(), p); }

  /** Return an output iterator on the arcs that go out of `p`

      This method is useful for shorting an output iterator
      initialization. A traditional way for writing an output iterator on
      the arcs of a node is as follows:

          for (typename GT::Out_Iterator it(p); it.has_curr(); it.next())
	    operation on current arc

      With get_out_it(p) The previous snippet could be more shortly written
      thus:

          for (auto it = g.get_out_it(p); it.has_curr(); it.next())
	    operation on current arc

      @return an instantiated output iterator on the arcs positioned at the
      first arc.
  */
  Out_Iterator get_out_it(Node *p) const noexcept { return Out_Iterator(p); }

  /** Search a directed arc linking two nodes.

      `search_directed_arc(src, tgt)` searches an arc of form `src --> tgt`,
      on bot directed and non directed graphs.

      @param[in] src pinter to source node
      @param[in] tgt pinter to target node
      \return a valid pointer to an arc if this is found or `nullptr`
      otherwise.
   */
  Arc * search_directed_arc(Node *src, Node *tgt) const noexcept
  {
    for (typename GT::Out_Iterator it(src); it.has_curr(); it.next_ne())
      if (it.get_tgt_node() == tgt)
        return it.get_curr();
    return nullptr;
  }

private:
  // Calls op(a) on each arc of a digraph whose target is p, in the order
  // of the arc iterator, while op returns true; tells whether it went
  // through them all. A digraph keeps each arc only in the list of its
  // source, so that its arcs into p are found among those of the graph.
  // Out of line, and with op by value (a lambda that refers to what it
  // changes), so that the methods on the arcs into a node keep, on a
  // graph that is not directed, the code that they had.
  template <class Op>
  [[gnu::noinline]] bool traverse_digraph_arcs_into(Node *p, Op op) const
  {
    for (typename GT::Arc_Iterator it(*const_me()); it.has_curr(); it.next_ne())
      if (Arc *a = it.get_curr_ne(); a->tgt_node == p and not op(a))
        return false;
    return true;
  }

  // The number of arcs of a digraph whose target is p; out of line, as
  // traverse_digraph_arcs_into()
  [[gnu::noinline]] size_t digraph_in_degree(Node *p) const noexcept
  {
    size_t count = 0;
    for (typename GT::Arc_Iterator it(*const_me()); it.has_curr(); it.next_ne())
      if (it.get_curr_ne()->tgt_node == p)
        ++count;
    return count;
  }

public:
  /** Return a list with the incoming nodes to `p`

      The method filters all the incoming arcs `s --> p` and return their
      nodes. On a digraph, which keeps each arc only in the list of its
      source, it looks for them among the arcs of the graph, in \f$O(E)\f$.

      \param[in] p pointer to node
      \return a list containing the incoming nodes. It could be empty if
      p is a source node (not have input arcs).
      \throw bad_alloc if there is no enough memory
  */
  DynList<Node *> in_nodes(Node *p) const
  {
    DynList<Node *> ret;
    if (digraph)
      {
        traverse_digraph_arcs_into(p, [&ret] (Arc *a)
                                     {
                                       ret.append(static_cast<Node *>(a->src_node));
                                       return true;
                                     });
        return ret;
      }
    for (In_Iterator it(p); it.has_curr(); it.next_ne())
      ret.append(it.get_node());
    return ret;
  }

  /** Return a list with the outcoming nodes to `p`

      The method filters all the outcoming arcs `p --> t` and return their
      nodes.

      \param[in] p pointer to node
      \return a list containing the outcoming nodes. It could be empty if
      p is a sink node (not have ouytut arcs).
      \throw bad_alloc if there is no enough memory
  */
  DynList<Node *> out_nodes(Node *p) const
  {
    DynList<Node *> ret;
    for (Out_Iterator it(p); it.has_curr(); it.next_ne())
      ret.append(it.get_node_ne());
    return ret;
  }

  /** Return a list with the outcoming arcs to p`

      The method returns all the outcoming arcs `p --> t`.

      \param[in] p pointer to node
      \return a list containing the outcoming arcs. It could be empty if
      p is a sink node (not have ouytut arcs).
      \throw bad_alloc if there is no enough memory
  */
  DynList<Arc *> out_arcs(Node *p) const
  {
    DynList<Arc *> ret;
    for (Out_Iterator it(p); it.has_curr(); it.next_ne())
      ret.append(it.get_curr());
    return ret;
  }

  /** Return a list with the incoming arcs to `p`

      The method returns all the incoming arcs `s --> p`. On a digraph it
      looks for them among the arcs of the graph, in \f$O(E)\f$.

      \return a list containing the incoming arcs. It could be empty if
      p is a source node (not have input arcs).
      \throw bad_alloc if there is no enough memory
  */
  DynList<Arc *> in_arcs(Node *p) const
  {
    DynList<Arc *> ret;
    if (digraph)
      {
        traverse_digraph_arcs_into(p, [&ret] (Arc *a)
                                     {
                                       ret.append(a);
                                       return true;
                                     });
        return ret;
      }
    for (In_Iterator it(p); it.has_curr(); it.next_ne())
      ret.append(it.get_curr());
    return ret;
  }

  /// Pair of arc and node (topologically related)
  using ArcPair = std::tuple<Arc *, Node *>;

  /** Return a list of pair incoming arcs and nodes.

      Sometimes is useful to directly have the incoming arcs and their
      nodes. This method perform that task in only a pass.

      The pair are implemented with tuples. First item has the arc and
      the second the node. On a digraph the arcs are looked for among
      those of the graph, in \f$O(E)\f$.

      \param[in] p pointer to node
      \return a list of incoming pairs arc, node
      \throw bad_alloc if there is no enough memory
   */
  auto in_pairs(Node *p) const
  {
    DynList<ArcPair> ret;
    if (digraph)
      {
        traverse_digraph_arcs_into(p, [&ret, p] (Arc *a)
                                     {
                                       auto q = (Node *) a->get_connected_node(p);
                                       ret.append(std::make_tuple(a, q));
                                       return true;
                                     });
        return ret;
      }
    for (In_Iterator it(p); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr();
        ret.append(std::make_tuple(a, (Node *) a->get_connected_node(p)));
      }
    return ret;
  }

  /** Return a list of pair outcoming arcs and nodes.

      Sometimes is useful to directly have the outcoming arcs and their
      nodes. This method perform that task in only a pass.

      The pair are implemented with tuples. First item has the arc and
      the second the node.

      \param[in] p pointer to node
      \return a list of outcoming pairs arc, node
      \throw bad_alloc if there is no enough memory
   */
  auto out_pairs(Node *p) const
  {
    DynList<ArcPair> ret;
    for (Out_Iterator it(p); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr();
        ret.append(std::make_tuple(a, (Node *) a->get_connected_node(p)));
      }
    return ret;
  }

  /** Compute the input degree of a node.

      The method computes, not retrieves, the number of incoming arcs to
      node `p`. Be careful with the fact that this is a computation and
      to perform very often could degrade the performance.

      Note that this method does not only serve too for explicit
      digraphs, but that would be necessary, since the in degree is
      neves stored. On a digraph, which keeps each arc only in the list
      of its source, it counts the arcs of the graph whose target is `p`,
      in \f$O(E)\f$; to ask for many nodes, build an `In_Arcs_Index`.

      \param[in] p poinger to the node
      @return number of incoming arcs to `p`
  */
  size_t in_degree(Node *p) const noexcept
  {
    if (digraph)
      return digraph_in_degree(p);
    size_t count = 0;
    for (In_Iterator it(p); it.has_curr(); it.next_ne())
      ++count;
    return count;
  }

  /** Compute the output degree of a node.

      The method computes, not retrieves, the number of outcoming arcs to
      node `p`. Be careful with the fact that this is a computation and
      to perform very often could degrade the performance.

      Note that if you are using a digraph, then it is not use to
      have this method, since the digraph stores the outcoming
      degree. In this case, you could use `get_num_arcs(p)` in order to
      obtain the same result without any computation

      \param[in] p pointer to the node
      @return number of arcs that go out of `p`
      \see get_num_arcs(Node*)
  */
  size_t out_degree(Node *p) const noexcept
  {
    size_t count = 0;
    for (Out_Iterator it(p); it.has_curr(); it.next_ne())
      ++count;
    return count;
  }

  /** Traverse of arcs of a node according to specific arcs iterator.

      `traverse_arcs<Itor, Operation>(p, operation)` is very similar a
      `traverse_arcs()`, except that this version receives the arc
      iterator as template parameter. Its use is intended to serve as
      implementation base for functional primitives on incoming and
      outcoming arcs.

      \param[in] p node to traverse its arcs
      \param[in] op to perform on each arc given by the
      iterator. The convention is the the same than for `traverse`
      methods. If `op` return `true`, then the next arc is
      revised; otherwise the traversal stops.
      \return `true` if all the arcs were traversed; `false` otherwise.
      \throw whatever could throw `op`

      \see traverse(Node * p, Operation & operation)
   */
  template <class Itor, class Operation>
    requires Aleph::PredicateWith<Operation &, decltype(std::declval<Itor &>().get_curr())>
  bool traverse_arcs(Node *p, Operation & op) const
  {
    for (Itor it(p); it.has_curr(); it.next_ne())
      if (not op(graph_dry_detail::curr_ne(it)))
        return false;
    return true;
  }

  /// Perform `op` on each arc of node `p`
  template <class Itor, class Operation>
    requires Aleph::CallableWith<Operation &, decltype(std::declval<Itor &>().get_curr())>
  void for_each_arc(Node *p, Operation & op) const
  {
    for (Itor it(p); it.has_curr(); it.next_ne())
      op(graph_dry_detail::curr_ne(it));
  }

  /// Traverse the incoming arcs of node `p` executing the conditioned
  /// `operation`. On a digraph, which keeps each arc only in the list of
  /// its source, the arcs into `p` are looked for among those of the
  /// graph, in \f$O(E)\f$.
  template <class Op>
  bool traverse_in_arcs(Node *p, Op & op) const
  {
    if (digraph)
      return traverse_digraph_arcs_into(p, [&op] (Arc *a) -> bool { return op(a); });
    return traverse_arcs<In_Iterator, Op>(p, op);
  }

  /// Overload of `traverse_in_arcs(Node*, Op&)` that accepts rvalues.
  template <class Op>
  bool traverse_in_arcs(Node *p, Op && op = Op()) const
  {
    return traverse_in_arcs(p, op);
  }

  /// Perform `op` on each incoming arc of node `p`; on a digraph, among
  /// the arcs of the graph, in \f$O(E)\f$
  template <class Op>
  void for_each_in_arc(Node *p, Op & op) const
  {
    if (digraph)
      {
        traverse_digraph_arcs_into(p, [&op] (Arc *a)
                                     {
                                       op(a);
                                       return true;
                                     });
        return;
      }
    for_each_arc<In_Iterator>(p, op);
  }

  /// Overload of `for_each_in_arc(Node*, Op&)` that accepts rvalues.
  template <class Op>
  void for_each_in_arc(Node *p, Op && op = Op()) const
  {
    for_each_in_arc(p, op);
  }

  /// Return `true` if `op` is true for all the incoming arcs to node `p`
  template <class Op>
  bool all_in_arcs(Node *p, Op & op) const
  {
    return traverse_in_arcs(p, [&op](auto a) { return op(a); });
  }

  /// Overload of `all_in_arcs(Node*, Op&)` that accepts rvalues.
  template <class Op>
  bool all_in_arcs(Node *p, Op && op = Op()) const
  {
    return all_in_arcs(p, op);
  }

  /// Return true if it exists a incoming arc to `p` returning `true`
  /// for `op`
  template <class Op>
  bool exists_in_arc(Node *p, Op & op) const
  {
    return not traverse_in_arcs(p, [&op](auto a) { return not op(a); });
  }

  /// Overload of `exists_in_arc(Node*, Op&)` that accepts rvalues.
  template <class Op>
  bool exists_in_arc(Node *p, Op && op = Op()) const
  {
    return exists_in_arc(p, op);
  }

  /** Search an incoming arc to a node satisfaying a condition.

      `search_in_arc(p, op)` traveses the incoming arcs of `p` and
      search one for which `op` return `true`.

      \param[in] p pointer to the node.
      \param[in] op operation to be executed on each arc in order to
      match certain search criteria. `op` must return `true` when the
      arc satisfies the search criteria.
      \return a valid pointer to arc satisfaying the search criteria it
      this exists; `nullptr` otherwise
      \throw anything that `op` could throw
   */
  template <class Op>
  auto search_in_arc(Node *p, Op & op) const
  {
    Arc *ret = nullptr;
    traverse_in_arcs(p, [&op, &ret](auto a)
                       {
                         if (op(a))
                           {
                             ret = a;
                             return false;
                           }
                         return true;
                       });
    return ret;
  }

  /// Overload of `search_in_arc(Node*, Op&)` that accepts rvalues.
  template <class Op>
  auto search_in_arc(Node *p, Op && op = Op()) const
  {
    return search_in_arc(p, op);
  }

  /** Return a list of incoming arcs of a node mapped to items of type
      given by transformation `op`.

      This method is analogous to `arcs_map()` but only operates on the
      incoming arcs.

      \see arcs_map(Node * p, std::function<T(Arc *)> operation)
  */
  template <typename T, class Op>
    requires std::is_invocable_r_v<T, Op &, Arc *>
  auto in_arcs_map(Node *p, Op op) const
  {
    DynList<T> ret;
    for_each_in_arc(p, [&ret, &op](auto a) { ret.append(Aleph::concepts_detail::invoke_as<T(Arc *)>::call(op, a)); });
    return ret;
  }

  /** Fold the incoming arcs of a node.

       This method is analogous to `foldl_arcs()` but only operates on the
      incoming arcs.

      \see foldl_arcs(Node * p, const T & init, std::function<T(Arc *)> operation)
   */
  template <typename T = Arc_Type, class Op>
    requires std::is_invocable_r_v<T, Op &, const T &, Arc *>
  T foldl_in_arcs(Node *p, const T & init,
                  Op op) const
  {
    T ret = init;
    for_each_in_arc(p, [&ret, &op](auto a) { ret = Aleph::concepts_detail::invoke_as<T(const T &, Arc *)>::call(op, ret, a); });
    return ret;
  }

  /** Filter the incoming arcs of a node.

      This method is analogous to `filter_arcs()` but only operates on the
      incoming arcs.

     \see filter_arcs(Node * p, Operation & operation)
  */
  template <class Op>
  DynList<Arc *> filter_in_arcs(Node *p, Op & op) const
  {
    DynList<Arc *> ret;
    for_each_in_arc(p, [&ret, &op](auto a)
                      {
                        if (op(a))
                          ret.append(a);
                      });
    return ret;
  }

  /// Overload of `filter_in_arcs(Node*, Op&)` that accepts rvalues.
  template <class Op>
  auto filter_in_arcs(Node *p, Op && op = Op()) const
  {
    return filter_in_arcs(p, op);
  }

  /// Traverse the outcoming arcs of node `p` executing the conditioned
  /// `operation`
  template <class Op>
  bool traverse_out_arcs(Node *p, Op & op) const
  {
    return traverse_arcs<Out_Iterator>(p, op);
  }

  /// Overload of `traverse_out_arcs(Node*, Op&)` that accepts rvalues.
  template <class Op>
  bool traverse_out_arcs(Node *p, Op && op = Op()) const
  {
    return traverse_out_arcs(p, op);
  }

  /// Perform `op` on each outcoming arc of node `p`
  template <class Op>
  void for_each_out_arc(Node *p, Op & op) const
  {
    for_each_arc<Out_Iterator>(p, op);
  }

  /// Overload of `for_each_out_arc(Node*, Op&)` that accepts rvalues.
  template <class Op>
  void for_each_out_arc(Node *p, Op && op = Op()) const
  {
    for_each_out_arc(p, op);
  }

  /// Return `true` if `op` is true for all the outcoming arcs to node `p`
  template <class Op>
  bool all_out_arcs(Node *p, Op & op) const
  {
    return traverse_out_arcs(p, [&op](auto a) { return op(a); });
  }

  /// Overload of `all_out_arcs(Node*, Op&)` that accepts rvalues.
  template <class Op>
  bool all_out_arcs(Node *p, Op && op = Op()) const
  {
    return all_out_arcs(p, op);
  }

  /// Return true if it exists a outcoming arc to `p` returning `true`
  /// for `op`
  template <class Op>
  bool exists_out_arc(Node *p, Op & op) const
  {
    return not traverse_out_arcs(p, [&op](auto a) { return not op(a); });
  }

  /// Overload of `exists_out_arc(Node*, Op&)` that accepts rvalues.
  template <class Op>
  bool exists_out_arc(Node *p, Op && op = Op()) const
  {
    return exists_out_arc(p, op);
  }

  /** Search an outcoming arc to a node satisfaying a condition.

      `search_out_arc(p, op)` traveses the outcoming arcs of `p` and
      search one for which `op` return `true`.

      \param[in] p pointer to the node.
      \param[in] op operation to be executed on each arc in order to
      match certain search criteria. `op` must return `true` when the
      arc satisfies the search criteria.
      \return a valid pointer to arc satisfaying the search criteria it
      this exists; `nullptr` otherwise
      \throw anything that `op` could throw
  */
  template <class Op>
  auto search_out_arc(Node *p, Op & op) const
  {
    typename GT::Arc *ret = nullptr;
    traverse_out_arcs(p, [&op, &ret](auto a)
                        {
                          if (op(a))
                            {
                              ret = a;
                              return false;
                            }
                          return true;
                        });
    return ret;
  }

  /// Overload of `search_out_arc(Node*, Op&)` that accepts rvalues.
  template <class Op>
  auto search_out_arc(Node *p, Op && op = Op()) const
  {
    return search_out_arc(p, op);
  }

  /** Return a list of outcoming arcs of a node mapped to items of type
      given by transformation `op`.

      This method is analogous to `arcs_map()` but only operates on the
      outcoming arcs.

      \see arcs_map(Node * p, std::function<T(Arc *)> operation)
  */
  template <typename T = Arc_Type, class Op>
    requires std::is_invocable_r_v<T, Op &, Arc *>
  auto out_arcs_map(Node *p, Op op) const
  {
    DynList<T> ret;
    for_each_out_arc(p, [&ret, &op](auto a) { ret.append(Aleph::concepts_detail::invoke_as<T(Arc *)>::call(op, a)); });
    return ret;
  }

  /// Fold-left over outcoming arcs of a node.
  template <typename T = Arc_Type, class Op>
    requires std::is_invocable_r_v<T, Op &, const T &, Arc *>
  T foldl_out_arcs(Node *p, const T & init,
                   Op op) const
  {
    T ret = init;
    for_each_out_arc(p, [&ret, &op](auto a) { ret = Aleph::concepts_detail::invoke_as<T(const T &, Arc *)>::call(op, ret, a); });
    return ret;
  }

  /** Filter the outcoming arcs of a node.

      This method is analogous to `filter_arcs()` but only operates on the
      outcoming arcs.

      \see filter_arcs(Node * p, Operation & operation)
  */
  template <class Op>
  DynList<Arc *> filter_out_arcs(Node *p, Op & op) const
  {
    DynList<Arc *> ret;
    for_each_out_arc(p, [&ret, &op](auto a)
                       {
                         if (op(a))
                           ret.append(a);
                       });
    return ret;
  }

  /// Overload of `filter_out_arcs(Node*, Op&)` that accepts rvalues.
  template <class Op>
  auto filter_out_arcs(Node *p, Op && op = Op()) const
  {
    return filter_out_arcs(p, op);
  }

  // ===========================================================================
  // Arc Removal Helpers (protected, for use in remove_node implementations)
  // ===========================================================================

protected:
  /** Collect all arcs matching a predicate.

      This method traverses all arcs in the graph and collects those
      for which the predicate returns true. The collection is done
      without modifying the graph, making it safe for subsequent
      batch removal.

      @param pred Predicate with signature `bool pred(Arc*)`
      @return DynList<Arc*> containing pointers to matching arcs

      @note This is a helper for implementing remove_node in digraphs.
            It uses the "collect first, remove later" pattern to avoid
            iterator invalidation issues during arc removal.
  */
  template <class Predicate>
  DynList<Arc*> collect_arcs_if(Predicate pred) const
  {
    DynList<Arc*> result;
    for (typename GT::Arc_Iterator it(*const_me()); it.has_curr(); it.next_ne())
      if (pred(it.get_curr_ne()))
        result.append(it.get_curr_ne());
    return result;
  }

  /** Remove all arcs matching a predicate.

      This method removes all arcs for which the predicate returns true.
      It uses a safe two-phase approach:
      1. First, collect all matching arcs (no graph modification)
      2. Then, remove them in a batch (safe iteration)

      @param pred Predicate with signature `bool pred(Arc*)`

      @note This helper is primarily intended for the digraph case in
            remove_node, where all arcs connected to a node must be
            found by scanning the entire arc list.

      Example usage in remove_node:
      @code
      if (this->digraph)
        remove_arcs_if([this, node](auto a) {
          return this->get_src_node(a) == node || this->get_tgt_node(a) == node;
        });
      @endcode
  */
  template <class Predicate>
  void remove_arcs_if(Predicate pred)
  {
    collect_arcs_if(pred).for_each([this](auto a) { me()->remove_arc(a); });
  }

public:
  // ===========================================================================
  // Sorting Methods (for Dlink-based graphs)
  // ===========================================================================

  /// @brief Whether `U::get_node_dlink()` returns a `Dlink &`.
  template <class U>
  static constexpr bool has_node_dlink_v =
    requires(U & u) { { u.get_node_dlink() } -> std::same_as<Dlink&>; };

  template <class U>
  static constexpr bool has_arc_dlink_v =
    requires(U & u) { { u.get_arc_dlink() } -> std::same_as<Dlink&>; };

  // Whether cmp, which compares pointers to T, does not throw, nor the
  // conversion of what it returns to bool: what Cmp_Dlink_Node and
  // Cmp_Dlink_Arc do with it
  template <class Compare, class T>
  static constexpr bool nothrow_cmp_v =
    noexcept(static_cast<bool>(std::declval<Compare &>()(std::declval<T *&>(),
                                                         std::declval<T *&>())));

  /** Sort all the nodes of the graph according to a specific criteria.

      This method is available only for graph implementations that use
      Dlink-based storage (List_Graph, Array_Graph). It sorts the internal
      node list using mergesort.

      The comparison criteria should match the following signature:

          bool cmp(Node * n1, Node * n2);

      After execution of this method, provided that no new nodes are
      inserted or other sorts are not performed with a different
      criteria, **it is guaranteed that order of apparition of the
      nodes by the `Node_Iterator` will be sorted**.

      @param cmp comparison operation that defines the sorting criteria
      @throw anything that cmp throws. Then the graph keeps all its nodes,
      in an unspecified order.
      @note Not available for List_SGraph (uses DynSetTree instead of Dlink)
  */
  template <class Compare>
  void sort_nodes(Compare & cmp) noexcept(nothrow_cmp_v<Compare, Node>)
    requires(has_node_dlink_v<GT>)
  {
    Cmp_Dlink_Node<GT, Compare> c = cmp;
    mergesort(me()->get_node_dlink(), c);
  }

  /// @brief See `sort_nodes(Compare & cmp)`.
  template <class Compare>
  void sort_nodes(Compare && cmp = Compare()) noexcept(nothrow_cmp_v<Compare, Node>)
    requires(has_node_dlink_v<GT>)
  {
    sort_nodes(cmp);
  }

  /** Sort all the arcs of the graph according to a specific criteria.

      This method is available only for graph implementations that use
      Dlink-based storage (List_Graph, Array_Graph). It sorts the internal
      arc list using mergesort.

      The comparison criteria should match the following signature:

          bool cmp(Arc * a1, Arc * a2);

      After execution of this method, provided that no new arcs are
      inserted or other sorts are not performed with a different
      criteria, **it is guaranteed that order of apparition of the
      arcs by the `Arc_Iterator` will be sorted**.

      @param cmp comparison operation that defines the sorting criteria
      @throw anything that cmp throws. Then the graph keeps all its arcs,
      in an unspecified order.
      @note Not available for List_SGraph (uses DynSetTree instead of Dlink)
  */
  template <class Compare>
  void sort_arcs(Compare & cmp) noexcept(nothrow_cmp_v<Compare, Arc>)
    requires(has_arc_dlink_v<GT>)
  {
    Cmp_Dlink_Arc<GT, Compare> c = cmp;
    mergesort(me()->get_arc_dlink(), c);
  }

  /// @brief See `sort_arcs(Compare & cmp)`.
  template <class Compare>
  void sort_arcs(Compare && cmp = Compare()) noexcept(nothrow_cmp_v<Compare, Arc>)
    requires(has_arc_dlink_v<GT>)
  {
    sort_arcs(cmp);
  }
};


// ============================================================================
// Macro for Copy/Move/Swap Pattern
// ============================================================================

/** @brief Macro to generate copy/move constructors and assignment operators.

    This macro generates the standard copy constructor, move constructor,
    copy assignment operator, and move assignment operator for graph classes.

    Requirements for the graph class:
    - Must have a `swap(GraphClass&)` method
    - Must work with the free function `copy_graph(dest, src)`

    @param GraphClass The name of the graph class

    Usage example:
    @code
    class List_Graph : public GraphCommon<...> {
      // ... other members ...

      void swap(List_Graph & g) noexcept { ... }

      ALEPH_GRAPH_COPY_MOVE_CTORS(List_Graph)

      virtual ~List_Graph() { clear_graph(*this); }
    };
    @endcode

    @note This macro does NOT generate the destructor, as destruction logic
          varies between graph implementations.

    @ingroup Graphs
*/
#define ALEPH_GRAPH_COPY_MOVE_CTORS(GraphClass)                              \
  /** Copy constructor. Creates a deep copy of the graph. */                 \
  GraphClass(const GraphClass & g)                                           \
  {                                                                          \
    copy_graph(*this, g);                                                    \
  }                                                                          \
                                                                             \
  /** Move constructor. Transfers ownership from g, which is left empty,     \
      and as directed as it was: it may be the base of a digraph. */         \
  GraphClass(GraphClass && g) noexcept                                       \
  {                                                                          \
    swap(g);                                                                 \
    g.digraph = this->digraph;                                               \
  }                                                                          \
                                                                             \
  /** Copy assignment. Replaces contents with a deep copy of g, made         \
      first, so that if it throws the graph is as it was. The graph keeps    \
      its cookie, and whether it is directed. */                             \
  GraphClass & operator=(const GraphClass & g)                               \
  {                                                                          \
    if (this == &g)                                                          \
      return *this;                                                          \
    GraphClass copy;                                                         \
    copy.digraph = this->digraph;                                            \
    copy_graph(copy, g);                                                     \
    copy.cookie = this->cookie;                                              \
    swap(copy);                                                              \
    return *this;                                                            \
  }                                                                          \
                                                                             \
  /** Move assignment. Transfers ownership from g. */                        \
  GraphClass & operator=(GraphClass && g) noexcept                           \
  {                                                                          \
    swap(g);                                                                 \
    return *this;                                                            \
  }                                                                          \
                                                                             \
  /** Move assignment from a digraph, which is left empty, and directed,     \
      and not with what this graph had, which is freed: it takes O(V + E)    \
      of this graph. */                                                      \
  template <class D>                                                         \
    requires std::is_convertible_v<D *, Digraph<GraphClass> *>               \
  GraphClass & operator=(D && g) noexcept                                    \
  {                                                                          \
    GraphClass moved(std::move(g));                                          \
    swap(moved);                                                             \
    return *this;                                                            \
  }


namespace Aleph
{

/** Generic directed graph (digraph) wrapper template.

    This template wraps any undirected graph class and converts it into a
    directed graph by setting the `digraph` flag to `true`. This eliminates
    code duplication across the various digraph implementations
    (`List_Digraph`, `List_SDigraph`, `Array_Digraph`).

    The wrapper properly handles:
    - Default construction
    - Copy construction (deep copy via `copy_graph`)
    - Move construction (via swap)
    - Copy assignment
    - Move assignment

    A digraph is also an object of its base, and one given as such, by a
    `BaseGraph &`, is read as a digraph, since it says that it is one. But
    what is made from that reference is of the type `BaseGraph`:

    - a copy of it, by the constructor, copy_graph(), Copy_Graph or an
      assignment, is as directed as the graph that receives it was: a new
      `BaseGraph` is not, and each of its nodes sees also the arcs that
      arrive. The arcs keep their source and their target. For a digraph,
      make the copy with the type `Digraph`;
    - a graph that the move constructor makes from it is directed, and the
      digraph is left empty, and directed;
    - a move assignment to a graph, or a swap(), exchanges also the flags:
      the digraph is then as directed as the graph was. Move it, or swap it,
      with its own type.

    A node of a digraph sees only the arcs that leave it: see "A graph read as
    a digraph" in `List_Graph` for when a graph suits better.

    @tparam BaseGraph The undirected graph class to wrap (e.g., `List_Graph`,
            `List_SGraph`, `Array_Graph`).

    Example usage:
    ```cpp
    // Instead of defining a separate List_Digraph class:
    template <typename Node, typename Arc>
    using List_Digraph = Digraph<List_Graph<Node, Arc>>;
    ```

    @ingroup Graphs
    @see List_Graph List_SGraph Array_Graph
*/
template <class BaseGraph>
class Digraph : public BaseGraph
{
public:
  using GT = BaseGraph;
  using Node = typename BaseGraph::Node;
  using Arc = typename BaseGraph::Arc;

  /** Default constructor.

      Creates an empty directed graph.
  */
  Digraph() noexcept
  {
    this->digraph = true;
  }

  /** Copy constructor.

      Creates a deep copy of the given digraph. All nodes and arcs are
      duplicated, preserving the graph topology.

      @param[in] dg The digraph to copy.
  */
  Digraph(const Digraph & dg) : GT()
  {
    this->digraph = true;
    copy_graph(*this, dg, false);
  }

  /** Move constructor.

      Transfers ownership of all nodes and arcs from `dg` to this digraph.
      After the move, `dg` will be empty.

      @param[in] dg The digraph to move from.
  */
  Digraph(Digraph && dg) noexcept : GT()
  {
    this->digraph = true;
    this->swap(dg);
  }

  /** Swap in constant time this digraph with `g`.

      @param[in] g The digraph to swap with.
  */
  void swap(Digraph & g) noexcept
  {
    BaseGraph::swap(static_cast<BaseGraph &>(g)); // its swap with a digraph does not compile
  }

  /** A digraph does not swap with an undirected graph: the swap of the
      base graph would give this digraph the arcs of the other graph, and
      its flag, which says that it is not directed.
  */
  void swap(BaseGraph & g) = delete;

  /** Iterator on the arcs that go into a node of the digraph.

      A digraph keeps each arc only in the list of its source, so that
      `In_Iterator(g, p)` walks the arcs of the graph, in the order of its
      arc iterator, and keeps those whose target is `p`: to build it and
      go through all of them takes \f$O(E)\f$. `In_Iterator(p)`, which
      would walk the list of `p`, does not compile. To go through the arcs
      into many nodes, build an `In_Arcs_Index` once, in \f$O(V + E)\f$.
  */
  struct In_Iterator
    : Aleph::graph_dry_detail::In_Arcs_Walk<Digraph, Aleph::graph_dry_detail::Show_Every_Arc>
  {
    /// The walk of the arcs of the digraph into a node
    using Walk =
      Aleph::graph_dry_detail::In_Arcs_Walk<Digraph, Aleph::graph_dry_detail::Show_Every_Arc>;

    /// The forms of the walk: `In_Iterator(g, p)`, and `In_Iterator(p)`,
    /// which does not compile
    using Walk::Walk;
  };

  /** Return an iterator on the arcs that go into `p`: those of the arcs
      of the digraph whose target is `p`, in \f$O(E)\f$.

      @param[in] p a node of the digraph.
  */
  In_Iterator get_in_it(Node *p) const { return In_Iterator(*this, p); }

  /** Copy assignment operator.

      Replaces the contents of this digraph with a deep copy of `g`. The
      copy is made first, so that if it throws this digraph is as it was.
      The digraph keeps its cookie.

      @param[in] g The digraph to copy.
      @return Reference to this digraph.
      @throw bad_alloc if there is not enough memory for the copy.
  */
  Digraph & operator = (const Digraph & g)
  {
    if (this == &g)
      return *this;

    Digraph copy(g);
    copy.cookie = this->cookie;
    swap(copy);

    return *this;
  }

  /** Move assignment operator.

      Transfers ownership of all nodes and arcs from `g` to this digraph.
      After the move, `g` will be empty.

      @param[in] g The digraph to move from.
      @return Reference to this digraph.
  */
  Digraph & operator = (Digraph && g) noexcept
  {
    this->digraph = true;
    this->swap(g);

    return *this;
  }
};

} // namespace Aleph


# endif // GRAPH_DRY_H
