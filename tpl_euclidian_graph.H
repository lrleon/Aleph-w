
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

/** @file tpl_euclidian_graph.H
 *  @brief Euclidean graph with 2D coordinates.
 *
 *  Graph where nodes have 2D positions and arc weights
 *  are Euclidean distances automatically computed from node positions.
 *  A copy of the graph keeps the positions of its nodes.
 *
 *  @par Example: City network with geographic positions
 *  @code
 *  using EG = Euclidian_Graph<Euclidian_Node<std::string>, Euclidian_Arc<Empty_Class>>;
 *
 *  EG city_map;
 *
 *  auto nyc = city_map.insert_node("NYC", Point(40.7128, -74.0060));
 *  auto boston = city_map.insert_node("Boston", Point(42.3601, -71.0589));
 *  auto dc = city_map.insert_node("DC", Point(38.9072, -77.0369));
 *
 *  // An arc has no weight of its own: its distance comes from the
 *  // positions of its nodes
 *  auto arc = city_map.insert_arc(nyc, boston);
 *  Geom_Number distance = city_map.get_distance(arc);
 *  @endcode
 *
 *  @par Example: Nearest neighbor search
 *  @code
 *  const Point query(41.0, -73.0);
 *
 *  EG::Node * nearest = nullptr;
 *  Geom_Number min_dist2 = 0;
 *  for (EG::Node_Iterator it(city_map); it.has_curr(); it.next_ne())
 *    {
 *      auto node = it.get_curr();
 *      const Geom_Number d2 = query.distance_squared_to(node->get_position());
 *      if (nearest == nullptr or d2 < min_dist2)
 *        {
 *          min_dist2 = d2;
 *          nearest = node;
 *        }
 *    }
 *  @endcode
 *
 *  @see point_utils.H Point utilities
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_EUCLIDIAN_GRAPH_H
#define TPL_EUCLIDIAN_GRAPH_H

#include <tpl_graph.H>
#include <point.H>
#include <ah-errors.H>

namespace Aleph {
/**

   @ingroup Graphs
 */
template <typename Node_Info>
class Euclidian_Node : public Graph_Node<Node_Info>
{
public:
  typedef Node_Info Item_Type;

  typedef Euclidian_Node Node;

  typedef Node_Info Node_Type;

private:
  Point position;

public:
  Euclidian_Node() : Graph_Node<Node_Info>(), position()
  {
    /* Empty */
  }

  Euclidian_Node(const Node_Info &info) : Graph_Node<Node_Info>(info), position()
  {
    /* Empty */
  }

  Euclidian_Node(const Point &_position) : Graph_Node<Node_Info>(), position(_position)
  {
    /* Empty */
  }

  Euclidian_Node(const Node_Info &info, const Point &_position)
    : Graph_Node<Node_Info>(info), position(_position)
  {
    /* Empty */
  }

  Euclidian_Node(Euclidian_Node *node) : Graph_Node<Node_Info>(node), position(node->get_position())
  {
    /* Empty */
  }

  Point &get_position()
  {
    return position;
  }

  const Point &get_position() const
  {
    return position;
  }
};  // End class Euclidian_Node

template <typename Arc_Info>
class Euclidian_Arc : public Graph_Arc<Arc_Info>
{
public:
  typedef Arc_Info Arc_Item;

  typedef Euclidian_Arc Arc;

  typedef Arc_Info Arc_Type;

  Euclidian_Arc() : Graph_Arc<Arc_Info>()
  {
    /* Empty */
  }

  Euclidian_Arc(const Arc_Info &info) : Graph_Arc<Arc_Info>(info)
  {
    /* Empty */
  }

  Euclidian_Arc(void *src, void *tgt, const Arc_Info &info) : Graph_Arc<Arc_Info>(src, tgt, info)
  {
    /* Empty */
  }

  Euclidian_Arc(void *src, void *tgt) : Graph_Arc<Arc_Info>(src, tgt)
  {
    /* Empty */
  }
};  // End class Euclidian_Arc

template <class __Euclidian_Node, class __Euclidian_Arc>
class Euclidian_Digraph;

template <class __Euclidian_Node, class __Euclidian_Arc>
class Euclidian_Graph : public List_Graph<__Euclidian_Node, __Euclidian_Arc>
{
public:
  typedef __Euclidian_Node Node;

  typedef __Euclidian_Arc Arc;

  typedef List_Graph<Node, Arc> Graph;

  typedef typename Node::Node_Type Node_Type;

  typedef typename Arc::Arc_Type Arc_Type;

  Euclidian_Graph() : Graph()
  {
    /* Empty */
  }

  Euclidian_Graph(const Euclidian_Graph<Node, Arc> &euclidian_graph) : Graph()
  {
    copy_from(euclidian_graph);
  }

  /** Take in constant time the nodes and the arcs of `g`, which is left
      empty. The nodes are the same, so that what points to them, as the
      cookies of another graph, still does. This graph is as directed as `g`,
      which may be a digraph seen as its base.

      @param[in,out] g the graph.
  */
  Euclidian_Graph(Euclidian_Graph &&g) noexcept : Graph(static_cast<Graph &&>(g)) {}

  /** Copy a digraph to a graph, which is not directed; `g` stays as it was.

      @param[in] g the digraph.
      @throw bad_alloc if there is not enough memory for the copy.
  */
  Euclidian_Graph(Euclidian_Digraph<Node, Arc> &&g)
    : Euclidian_Graph(static_cast<const Euclidian_Graph &>(g)) {}

  Node *insert_node(Node *node) noexcept override
  {
    return Graph::insert_node(node);
  }

  Node *insert_node(const Node_Type &info)
  {
    return insert_node(new Node(info));
  }

  Node *insert_node(const Point &position)
  {
    return insert_node(new Node(position));
  }

  Node *insert_node(const Node_Type &info, const Point &position)
  {
    return insert_node(new Node(info, position));
  }

  Geom_Number get_distance(Arc *arc)
  {
    const Point &src_point = this->get_src_node(arc)->get_position();
    const Point &tgt_point = this->get_tgt_node(arc)->get_position();
    return src_point.distance_to(tgt_point);
  }

  /** Replaces the contents of this graph with a copy of `eg`. The copy
      is made first, as directed as this graph is, so that if it throws
      this graph is as it was; the graph keeps its cookie.

      @throw bad_alloc if there is not enough memory for the copy.
  */
  Euclidian_Graph<Node, Arc> &operator = (const Euclidian_Graph<Node, Arc> &eg)
  {
    if (this == &eg)
      return *this;

    Euclidian_Graph<Node, Arc> copy;
    copy.digraph = this->digraph;
    copy.copy_from(eg);
    copy.get_cookie() = this->get_cookie();
    this->swap(copy);
    return *this;
  }

  /** Take in constant time the nodes and the arcs of `g`, in exchange for
      those of this graph.

      If only one of the two is directed, as a digraph seen as its base,
      this graph gets a copy, as directed as this graph is, and `g` stays as
      it was: in exchange, the digraph would no longer be directed.

      @param[in,out] g the graph.
      @return this graph.
      @throw bad_alloc if it copies and there is not enough memory; both
             graphs are then as they were.
  */
  Euclidian_Graph &operator = (Euclidian_Graph &&g)
  {
    if (this->is_digraph() != g.is_digraph())
      return *this = static_cast<const Euclidian_Graph &>(g);

    Graph::operator = (static_cast<Graph &&>(g));
    return *this;
  }

  /** Replace the contents of this graph with a copy of a digraph, which
      stays as it was, as the assignment that copies does.

      @param[in] g the digraph.
      @return this graph.
      @throw bad_alloc if there is not enough memory for the copy.
  */
  Euclidian_Graph &operator = (Euclidian_Digraph<Node, Arc> &&g)
  {
    return *this = static_cast<const Euclidian_Graph &>(g);
  }

  ~Euclidian_Graph() override
  {
    clear_graph(*this);
  }

  Node *search_node(const Point &);

  using Graph::swap;

  /// A graph does not swap with a digraph, as List_Graph does not: the
  /// digraph would say that it is not directed
  void swap(Euclidian_Digraph<Node, Arc> &g) = delete;

protected:
  /** Copies into this graph, which must be empty, the nodes of `src`, with
      their positions, and its arcs. If it throws, this graph keeps what
      it copied, which its destructor frees.
  */
  void copy_from(const Euclidian_Graph<Node, Arc> &src)
  {
    DynMapTree<Node *, Node *> image;
    for (typename Graph::Node_Iterator it(src); it.has_curr(); it.next_ne())
      {
        Node *p = it.get_curr();
        image.insert(p, insert_node(new Node(p))); // its info and position
      }

    for (typename Graph::Arc_Iterator it(src); it.has_curr(); it.next_ne())
      {
        Arc *a = it.get_curr();
        Arc *copy = Graph::insert_arc(image.find(src.get_src_node(a)),
                                      image.find(src.get_tgt_node(a)));
        *copy = *a;
      }
  }
};  // End class Euclidian_Graph

template <class __Euclidian_Node, class __Euclidian_Arc>
class Euclidian_Digraph : public Euclidian_Graph<__Euclidian_Node, __Euclidian_Arc>
{
public:
  Euclidian_Digraph()
  {
    Euclidian_Graph<__Euclidian_Node, __Euclidian_Arc>::digraph = true;
  }

  // Directed before the copy, as Digraph does, so that each arc goes only
  // in the list of its source
  Euclidian_Digraph(const Euclidian_Digraph<__Euclidian_Node, __Euclidian_Arc> &euclidian_digraph)
    : Euclidian_Graph<__Euclidian_Node, __Euclidian_Arc>()
  {
    Euclidian_Graph<__Euclidian_Node, __Euclidian_Arc>::digraph = true;
    this->copy_from(euclidian_digraph);
  }

  Euclidian_Digraph<__Euclidian_Node, __Euclidian_Arc> &operator = (
    const Euclidian_Digraph<__Euclidian_Node, __Euclidian_Arc> &eg)
  {
    Euclidian_Graph<__Euclidian_Node, __Euclidian_Arc>::operator = (eg);
    return *this;
  }

  /** Take in constant time the nodes and the arcs of `g`, which is left
      empty, and directed.

      @param[in,out] g the digraph.
  */
  Euclidian_Digraph(Euclidian_Digraph &&g) noexcept
    : Euclidian_Graph<__Euclidian_Node, __Euclidian_Arc>(
        static_cast<Euclidian_Graph<__Euclidian_Node, __Euclidian_Arc> &&>(g)) {}

  /** Take in constant time the nodes and the arcs of `g`, in exchange for
      those of this digraph.

      @param[in,out] g the digraph.
      @return this digraph.
  */
  Euclidian_Digraph &operator = (Euclidian_Digraph &&g) noexcept
  {
    swap(g);
    return *this;
  }

  /** Swap in constant time this digraph with `g`.

      @param[in,out] g the digraph to swap with.
  */
  void swap(Euclidian_Digraph &g) noexcept
  {
    using Base = List_Graph<__Euclidian_Node, __Euclidian_Arc>;
    Base::swap(static_cast<Base &>(g));
  }

  /** Swap in constant time this digraph with a List_Digraph of the same
      nodes and arcs.

      @param[in,out] g the digraph to swap with.
  */
  void swap(Digraph<List_Graph<__Euclidian_Node, __Euclidian_Arc>> &g) noexcept
  {
    using Base = List_Graph<__Euclidian_Node, __Euclidian_Arc>;
    Base::swap(static_cast<Base &>(g));
  }

  /// A digraph does not swap with a graph, as Digraph does not
  void swap(List_Graph<__Euclidian_Node, __Euclidian_Arc> &g) = delete;
};  // End class Euclidian_Digraph

template <class Node, class Arc>
Node *Euclidian_Graph<Node, Arc>::search_node(const Point &point)
{
  for (typename Euclidian_Graph<Node, Arc>::Node_Iterator it(*this); it.has_curr(); it.next_ne())
    if (auto *curr = it.get_curr(); curr->get_position() == point)
      return curr;
  return nullptr;
}

/** @brief The points of the nodes of a Euclidean graph, with the most
 *  extreme ones, to draw it.
 *
 *  A plane keeps a copy of each point, so that it does not need the graph
 *  once it is built, and a copy of a plane does not need the other one.
 *
 *  @note Before 7.11.2 the extreme points of a copy were those of the plane
 *        that was copied, also once this was destroyed.
 *
 *  @tparam __Euclidian_Graph the type of the graph, as `Euclidian_Graph`.
 *  @ingroup Graphs
 */
template <class __Euclidian_Graph>
class Abstract_Euclidian_Plane
{
  DynArray<Point> points;

  // The places in points of the most extreme ones, if there is a point
  size_t east_point = 0;
  size_t north_point = 0;
  size_t west_point = 0;
  size_t south_point = 0;

  Geom_Number x_node_ratio = 0;
  Geom_Number y_node_ratio = 0;

  Geom_Number x_scale = 1;
  Geom_Number y_scale = 1;

  // Adds p, which is an extreme point where it goes beyond the ones that
  // there are
  void add(const Point &p)
  {
    const size_t last = points.size();
    points.append(p);
    if (last == 0)
      return; // it is the four of them, in the place 0

    if (p.get_x() < points.access(west_point).get_x())
      west_point = last;
    if (p.get_y() > points.access(north_point).get_y())
      north_point = last;
    if (p.get_x() > points.access(east_point).get_x())
      east_point = last;
    if (p.get_y() < points.access(south_point).get_y())
      south_point = last;
  }

  // The point in the place at, if there is a point
  const Point &extreme(const size_t at) const
  {
    ah_logic_error_if(points.size() < 1) << "There are no points on plane";
    return points.access(at);
  }

public:
  /// A plane without points
  Abstract_Euclidian_Plane() = default;

  /// A copy of a plane, with its own points. A move copies too: that of the
  /// array of points exchanges them, and the places of the extreme ones
  /// would stay
  Abstract_Euclidian_Plane(const Abstract_Euclidian_Plane &) = default;

  /// Copy a plane, as the constructor does
  Abstract_Euclidian_Plane &operator = (const Abstract_Euclidian_Plane &) = default;

  /** @brief A plane with the point of each node of a graph.
   *
   *  @param[in] graph the graph.
   *  @throw std::bad_alloc if there is not enough memory.
   */
  Abstract_Euclidian_Plane(__Euclidian_Graph &graph)
  {
    for (typename __Euclidian_Graph::Node_Iterator itor(graph); itor.has_curr(); itor.next_ne())
      add(itor.get_curr()->get_position());
  }

  /** @brief Add the point of a node.
   *
   *  The extreme points are chosen as the points go in; of those that tie,
   *  the first one. A change through the reference that it returns does not
   *  choose them again.
   *
   *  @param[in] node the node.
   *  @return the copy of its point that the plane keeps.
   *  @throw std::domain_error if `node` is null.
   *  @throw std::bad_alloc if there is not enough memory; then the plane is
   *         as it was.
   */
  Point &add_point(typename __Euclidian_Graph::Node *node)
  {
    ah_domain_error_if(node == nullptr) << "node is nullptr";
    add(node->get_position());
    return points.top();
  }

  /// The point that went in with the least x; std::logic_error if there are
  /// no points
  const Point &get_west_point() const { return extreme(west_point); }

  /// The point that went in with the greatest y; std::logic_error if there
  /// are no points
  const Point &get_north_point() const { return extreme(north_point); }

  /// The point that went in with the greatest x; std::logic_error if there
  /// are no points
  const Point &get_east_point() const { return extreme(east_point); }

  /// The point that went in with the least y; std::logic_error if there are
  /// no points
  const Point &get_south_point() const { return extreme(south_point); }

  /// The difference of x between the east and the west points; 0 without points
  Geom_Number get_width() const
  {
    if (points.size() < 1)
      return Geom_Number(0);
    return get_east_point().get_x() - get_west_point().get_x();
  }

  /// The difference of y between the north and the south points; 0 without points
  Geom_Number get_height() const
  {
    if (points.size() < 1)
      return Geom_Number(0);
    return get_north_point().get_y() - get_south_point().get_y();
  }

  const Geom_Number &get_x_node_ratio() const
  {
    return x_node_ratio;
  }

  void set_x_node_ratio(const Geom_Number &_x_node_ratio)
  {
    x_node_ratio = _x_node_ratio;
  }

  const Geom_Number &get_y_node_ratio() const
  {
    return y_node_ratio;
  }

  void set_y_node_ratio(const Geom_Number &_y_node_ratio)
  {
    y_node_ratio = _y_node_ratio;
  }

  const Geom_Number &get_x_scale() const
  {
    return x_scale;
  }

  void set_x_scale(const Geom_Number &_x_scale)
  {
    x_scale = _x_scale;
  }

  const Geom_Number &get_y_scale() const
  {
    return y_scale;
  }

  void set_y_scale(const Geom_Number &_y_scale)
  {
    y_scale = _y_scale;
  }
};  // End class Abstract_Euclidian_Plane
}  // End namespace Aleph

#endif  // TPL_EUCLIDIAN_GRAPH_H
