/**
 * @file euclidian_graph_test.cc
 * @brief Comprehensive tests for tpl_euclidian_graph.H
 */

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <utility>

#include <gtest/gtest.h>
#include <tpl_euclidian_graph.H>
#include <point.H>

using namespace Aleph;

// =============================================================================
// Type Definitions
// =============================================================================

using ENode = Euclidian_Node<int>;
using EArc = Euclidian_Arc<double>;
using EGraph = Euclidian_Graph<ENode, EArc>;
using EDigraph = Euclidian_Digraph<ENode, EArc>;

// =============================================================================
// Test Fixture
// =============================================================================

class EuclidianGraphTest : public ::testing::Test
{
protected:
  void SetUp() override {}
  void TearDown() override {}
};

// =============================================================================
// Node Tests
// =============================================================================

TEST_F(EuclidianGraphTest, NodeDefaultConstructor)
{
  ENode node;
  Point p = node.get_position();
  EXPECT_EQ(p.get_x(), 0.0);
  EXPECT_EQ(p.get_y(), 0.0);
}

TEST_F(EuclidianGraphTest, NodeWithInfo)
{
  ENode node(42);
  EXPECT_EQ(node.get_info(), 42);
}

TEST_F(EuclidianGraphTest, NodeWithPosition)
{
  Point p(10.5, 20.3);
  ENode node(p);
  
  Point retrieved = node.get_position();
  EXPECT_DOUBLE_EQ(retrieved.get_x().get_d(), 10.5);
  EXPECT_DOUBLE_EQ(retrieved.get_y().get_d(), 20.3);
}

TEST_F(EuclidianGraphTest, NodeWithInfoAndPosition)
{
  Point p(5.0, 15.0);
  ENode node(100, p);
  
  EXPECT_EQ(node.get_info(), 100);
  Point retrieved = node.get_position();
  EXPECT_DOUBLE_EQ(retrieved.get_x().get_d(), 5.0);
  EXPECT_DOUBLE_EQ(retrieved.get_y().get_d(), 15.0);
}

TEST_F(EuclidianGraphTest, NodeCopyConstructor)
{
  Point p(7.5, 8.5);
  ENode node1(50, p);
  ENode node2(&node1);
  
  EXPECT_EQ(node2.get_info(), 50);
  Point retrieved = node2.get_position();
  EXPECT_DOUBLE_EQ(retrieved.get_x().get_d(), 7.5);
  EXPECT_DOUBLE_EQ(retrieved.get_y().get_d(), 8.5);
}

// =============================================================================
// Arc Tests
// =============================================================================

TEST_F(EuclidianGraphTest, ArcDefaultConstructor)
{
  EArc arc;
  EXPECT_EQ(arc.get_info(), 0.0);
}

TEST_F(EuclidianGraphTest, ArcWithInfo)
{
  EArc arc(3.14);
  EXPECT_DOUBLE_EQ(arc.get_info(), 3.14);
}

// =============================================================================
// Graph Construction Tests
// =============================================================================

TEST_F(EuclidianGraphTest, EmptyGraph)
{
  EGraph g;
  EXPECT_EQ(g.get_num_nodes(), 0u);
  EXPECT_EQ(g.get_num_arcs(), 0u);
}

TEST_F(EuclidianGraphTest, InsertNodeWithInfo)
{
  EGraph g;
  auto node = g.insert_node(42);
  
  ASSERT_NE(node, nullptr);
  EXPECT_EQ(node->get_info(), 42);
  EXPECT_EQ(g.get_num_nodes(), 1u);
}

TEST_F(EuclidianGraphTest, InsertNodeWithPosition)
{
  EGraph g;
  Point p(10.0, 20.0);
  auto node = g.insert_node(p);
  
  ASSERT_NE(node, nullptr);
  Point retrieved = node->get_position();
  EXPECT_DOUBLE_EQ(retrieved.get_x().get_d(), 10.0);
  EXPECT_DOUBLE_EQ(retrieved.get_y().get_d(), 20.0);
  EXPECT_EQ(g.get_num_nodes(), 1u);
}

TEST_F(EuclidianGraphTest, InsertNodeWithInfoAndPosition)
{
  EGraph g;
  Point p(5.5, 7.5);
  auto node = g.insert_node(100, p);
  
  ASSERT_NE(node, nullptr);
  EXPECT_EQ(node->get_info(), 100);
  Point retrieved = node->get_position();
  EXPECT_DOUBLE_EQ(retrieved.get_x().get_d(), 5.5);
  EXPECT_DOUBLE_EQ(retrieved.get_y().get_d(), 7.5);
  EXPECT_EQ(g.get_num_nodes(), 1u);
}

TEST_F(EuclidianGraphTest, InsertMultipleNodes)
{
  EGraph g;
  
  auto n1 = g.insert_node(Point(0.0, 0.0));
  auto n2 = g.insert_node(Point(10.0, 0.0));
  auto n3 = g.insert_node(Point(10.0, 10.0));
  
  ASSERT_NE(n1, nullptr);
  ASSERT_NE(n2, nullptr);
  ASSERT_NE(n3, nullptr);
  EXPECT_EQ(g.get_num_nodes(), 3u);
}

// =============================================================================
// Arc Insertion Tests
// =============================================================================

TEST_F(EuclidianGraphTest, InsertArc)
{
  EGraph g;
  auto n1 = g.insert_node(Point(0.0, 0.0));
  auto n2 = g.insert_node(Point(3.0, 4.0));
  
  auto arc = g.insert_arc(n1, n2);
  
  ASSERT_NE(arc, nullptr);
  EXPECT_EQ(g.get_num_arcs(), 1u);
  EXPECT_EQ(g.get_src_node(arc), n1);
  EXPECT_EQ(g.get_tgt_node(arc), n2);
}

TEST_F(EuclidianGraphTest, InsertArcWithInfo)
{
  EGraph g;
  auto n1 = g.insert_node(Point(0.0, 0.0));
  auto n2 = g.insert_node(Point(1.0, 1.0));
  
  auto arc = g.insert_arc(n1, n2, 99.9);
  
  ASSERT_NE(arc, nullptr);
  EXPECT_DOUBLE_EQ(arc->get_info(), 99.9);
}

TEST_F(EuclidianGraphTest, InsertMultipleArcs)
{
  EGraph g;
  auto n1 = g.insert_node(Point(0.0, 0.0));
  auto n2 = g.insert_node(Point(1.0, 0.0));
  auto n3 = g.insert_node(Point(1.0, 1.0));
  
  g.insert_arc(n1, n2);
  g.insert_arc(n2, n3);
  g.insert_arc(n1, n3);
  
  EXPECT_EQ(g.get_num_arcs(), 3u);
}

// =============================================================================
// Distance Calculation Tests
// =============================================================================

TEST_F(EuclidianGraphTest, CalculateDistance)
{
  EGraph g;
  auto n1 = g.insert_node(Point(0.0, 0.0));
  auto n2 = g.insert_node(Point(3.0, 4.0));
  
  auto arc = g.insert_arc(n1, n2);
  Geom_Number dist = g.get_distance(arc);
  
  // Distance = sqrt(3^2 + 4^2) = 5.0
  EXPECT_DOUBLE_EQ(dist.get_d(), 5.0);
}

TEST_F(EuclidianGraphTest, CalculateDistanceZero)
{
  EGraph g;
  auto n1 = g.insert_node(Point(5.0, 5.0));
  auto n2 = g.insert_node(Point(5.0, 5.0));
  
  auto arc = g.insert_arc(n1, n2);
  Geom_Number dist = g.get_distance(arc);
  
  EXPECT_DOUBLE_EQ(dist.get_d(), 0.0);
}

TEST_F(EuclidianGraphTest, CalculateDistanceHorizontal)
{
  EGraph g;
  auto n1 = g.insert_node(Point(0.0, 5.0));
  auto n2 = g.insert_node(Point(10.0, 5.0));
  
  auto arc = g.insert_arc(n1, n2);
  Geom_Number dist = g.get_distance(arc);
  
  EXPECT_DOUBLE_EQ(dist.get_d(), 10.0);
}

TEST_F(EuclidianGraphTest, CalculateDistanceVertical)
{
  EGraph g;
  auto n1 = g.insert_node(Point(5.0, 0.0));
  auto n2 = g.insert_node(Point(5.0, 8.0));
  
  auto arc = g.insert_arc(n1, n2);
  Geom_Number dist = g.get_distance(arc);
  
  EXPECT_DOUBLE_EQ(dist.get_d(), 8.0);
}

// =============================================================================
// Search Tests
// =============================================================================

TEST_F(EuclidianGraphTest, SearchNodeByPosition)
{
  EGraph g;
  Point p1(10.0, 20.0);
  Point p2(30.0, 40.0);
  
  auto n1 = g.insert_node(p1);
  auto n2 = g.insert_node(p2);
  
  auto found1 = g.search_node(p1);
  auto found2 = g.search_node(p2);
  
  EXPECT_EQ(found1, n1);
  EXPECT_EQ(found2, n2);
}

TEST_F(EuclidianGraphTest, SearchNodeNotFound)
{
  EGraph g;
  g.insert_node(Point(10.0, 20.0));
  
  Point search_point(99.0, 99.0);
  auto found = g.search_node(search_point);
  
  EXPECT_EQ(found, nullptr);
}

TEST_F(EuclidianGraphTest, SearchInEmptyGraph)
{
  EGraph g;
  Point p(5.0, 5.0);
  
  auto found = g.search_node(p);
  EXPECT_EQ(found, nullptr);
}

// =============================================================================
// Copy Constructor Tests
// =============================================================================

TEST_F(EuclidianGraphTest, CopyConstructor)
{
  EGraph g1;
  auto n1 = g1.insert_node(Point(0.0, 0.0));
  auto n2 = g1.insert_node(Point(1.0, 1.0));
  g1.insert_arc(n1, n2);
  
  EGraph g2(g1);
  
  EXPECT_EQ(g2.get_num_nodes(), g1.get_num_nodes());
  EXPECT_EQ(g2.get_num_arcs(), g1.get_num_arcs());
}

// =============================================================================
// Assignment Operator Tests
// =============================================================================

TEST_F(EuclidianGraphTest, AssignmentOperator)
{
  EGraph g1;
  auto n1 = g1.insert_node(Point(0.0, 0.0));
  auto n2 = g1.insert_node(Point(5.0, 5.0));
  g1.insert_arc(n1, n2);
  
  EGraph g2;
  g2 = g1;
  
  EXPECT_EQ(g2.get_num_nodes(), 2u);
  EXPECT_EQ(g2.get_num_arcs(), 1u);
}

TEST_F(EuclidianGraphTest, SelfAssignment)
{
  EGraph g;
  auto n1 = g.insert_node(Point(0.0, 0.0));
  auto n2 = g.insert_node(Point(1.0, 1.0));
  g.insert_arc(n1, n2);
  
  g = g;  // Self-assignment
  
  EXPECT_EQ(g.get_num_nodes(), 2u);
  EXPECT_EQ(g.get_num_arcs(), 1u);
}

// =============================================================================
// Digraph Tests
// =============================================================================

TEST_F(EuclidianGraphTest, DigraphConstruction)
{
  EDigraph dg;
  EXPECT_TRUE(dg.is_digraph());
  EXPECT_EQ(dg.get_num_nodes(), 0u);
}

TEST_F(EuclidianGraphTest, DigraphInsertNodes)
{
  EDigraph dg;
  dg.insert_node(Point(0.0, 0.0));
  dg.insert_node(Point(10.0, 10.0));
  
  EXPECT_EQ(dg.get_num_nodes(), 2u);
  EXPECT_TRUE(dg.is_digraph());
}

TEST_F(EuclidianGraphTest, DigraphInsertArcs)
{
  EDigraph dg;
  auto n1 = dg.insert_node(Point(0.0, 0.0));
  auto n2 = dg.insert_node(Point(5.0, 5.0));
  
  auto arc = dg.insert_arc(n1, n2);
  
  ASSERT_NE(arc, nullptr);
  EXPECT_EQ(dg.get_num_arcs(), 1u);
}

TEST_F(EuclidianGraphTest, DigraphCopyConstructor)
{
  EDigraph dg1;
  dg1.insert_node(Point(0.0, 0.0));
  dg1.insert_node(Point(1.0, 1.0));
  
  EDigraph dg2(dg1);
  
  EXPECT_TRUE(dg2.is_digraph());
  EXPECT_EQ(dg2.get_num_nodes(), dg1.get_num_nodes());
}

namespace
{
  // Whether each node of dg has its arcs, and only the arcs that leave it,
  // in its list, as the nodes of a digraph do
  bool each_arc_leaves_its_node(const EDigraph & dg, const size_t degree)
  {
    for (auto it = dg.get_node_it(); it.has_curr(); it.next_ne())
      {
        auto p = it.get_curr();
        size_t num = 0;
        for (Node_Arc_Iterator<EDigraph> ait(p); ait.has_curr(); ait.next_ne(), ++num)
          if (dg.get_src_node(ait.get_curr()) != p)
            return false;
        if (num != degree)
          return false;
      }
    return true;
  }

  // The positions of the nodes of g, in the order of its nodes
  template <class G>
  std::vector<std::string> positions(const G & g)
  {
    std::vector<std::string> ret;
    for (auto it = g.get_node_it(); it.has_curr(); it.next_ne())
      ret.push_back(it.get_curr()->get_position().to_string());
    return ret;
  }
}

// A copy, made by copy_graph(), which copies only the info of the nodes,
// put every node at the origin
TEST_F(EuclidianGraphTest, CopyAndAssignmentKeepThePositions)
{
  EGraph g1;
  auto n1 = g1.insert_node(Point(3.0, 4.0));
  auto n2 = g1.insert_node(Point(6.0, 8.0));
  g1.insert_arc(n1, n2);
  const std::vector<std::string> where = positions(g1);
  ASSERT_EQ(where.size(), 2u);

  const EGraph & source = g1;
  EGraph g2(source);
  EXPECT_EQ(positions(g2), where);

  EGraph g3;
  g3.insert_node(Point(1.0, 1.0));
  g3 = source;
  EXPECT_FALSE(g3.is_digraph());
  EXPECT_EQ(g3.get_num_arcs(), 1u);
  EXPECT_EQ(positions(g3), where);
  for (auto it = g3.get_arc_it(); it.has_curr(); it.next_ne())
    EXPECT_EQ(g3.get_distance(it.get_curr()), g1.get_distance(g1.get_first_arc()));
}

// The copy of a digraph was made as of an undirected graph, which puts each
// arc in the lists of its two nodes, and then marked directed: destroying
// the copy freed each arc twice. The assignment of a digraph did not
// compile.
TEST_F(EuclidianGraphTest, DigraphCopyAndAssignmentWithArcs)
{
  EDigraph dg1;
  auto n1 = dg1.insert_node(Point(0.0, 0.0));
  auto n2 = dg1.insert_node(Point(3.0, 4.0));
  auto n3 = dg1.insert_node(Point(6.0, 8.0));
  dg1.insert_arc(n1, n2);
  dg1.insert_arc(n2, n3);
  dg1.insert_arc(n3, n1);

  const EDigraph & source = dg1;
  EDigraph dg2(source);
  EXPECT_TRUE(dg2.is_digraph());
  EXPECT_EQ(dg2.get_num_nodes(), 3u);
  EXPECT_EQ(dg2.get_num_arcs(), 3u);
  EXPECT_TRUE(each_arc_leaves_its_node(dg2, 1));
  EXPECT_EQ(positions(dg2), positions(dg1));

  EDigraph dg3;
  dg3.insert_node(Point(1.0, 1.0));
  dg3 = source;
  EXPECT_TRUE(dg3.is_digraph());
  EXPECT_EQ(dg3.get_num_nodes(), 3u);
  EXPECT_EQ(dg3.get_num_arcs(), 3u);
  EXPECT_TRUE(each_arc_leaves_its_node(dg3, 1));
  EXPECT_EQ(positions(dg3), positions(dg1));
}

template <class A, class B>
constexpr bool can_swap = requires (A &a, B &b) { a.swap(b); };

// A graph swapped with a digraph, which was left saying that it was not
// directed
TEST_F(EuclidianGraphTest, AGraphAndADigraphDoNotSwap)
{
  static_assert(can_swap<EGraph, EGraph> and can_swap<EDigraph, EDigraph>);
  static_assert(not can_swap<EGraph, EDigraph> and not can_swap<EDigraph, EGraph>);

  EDigraph a, b;
  auto p = a.insert_node(Point(1, 2));
  auto q = a.insert_node(Point(3, 4));
  a.insert_arc(p, q);
  a.swap(b);
  EXPECT_TRUE(a.is_digraph());
  EXPECT_TRUE(b.is_digraph());
  EXPECT_EQ(a.get_num_nodes(), 0u);
  EXPECT_EQ(b.get_num_arcs(), 1u);
  EXPECT_EQ(b.get_num_arcs(q), 0u); // a directed arc is only in its source

  // With a digraph that is not Euclidean, of the same nodes and arcs
  List_Digraph<ENode, EArc> lists;
  b.swap(lists);
  EXPECT_TRUE(b.is_digraph() and lists.is_digraph());
  EXPECT_EQ(b.get_num_nodes(), 0u);
  EXPECT_EQ(lists.get_num_arcs(p), 1u);
  EXPECT_EQ(lists.get_num_arcs(q), 0u);
  EXPECT_TRUE(q->get_position() == Point(3, 4));
  static_assert(not can_swap<EDigraph, List_Graph<ENode, EArc>>);
}

// =============================================================================
// Plane
// =============================================================================

using Plane = Abstract_Euclidian_Plane<EGraph>;

// Whether the extreme points of the plane are those of the given
// coordinates, in the order west, north, east and south
static void expect_extremes(const Plane & plane, const Point & west, const Point & north,
                            const Point & east, const Point & south)
{
  EXPECT_TRUE(plane.get_west_point() == west);
  EXPECT_TRUE(plane.get_north_point() == north);
  EXPECT_TRUE(plane.get_east_point() == east);
  EXPECT_TRUE(plane.get_south_point() == south);
  EXPECT_EQ(plane.get_width(), east.get_x() - west.get_x());
  EXPECT_EQ(plane.get_height(), north.get_y() - south.get_y());
}

// In every order of five points: each one but the last is an extreme point
TEST_F(EuclidianGraphTest, ThePlaneFindsTheExtremePoints)
{
  const Point points[] = {Point(-3, 1), Point(1, 7), Point(9, 2), Point(2, -5), Point(1, 1)};
  int order[] = {0, 1, 2, 3, 4};
  size_t orders = 0;
  do
    {
      ++orders;
      EGraph g1;
      Plane added;
      for (const int i : order)
        added.add_point(g1.insert_node(points[i]));
      expect_extremes(added, points[0], points[1], points[2], points[3]);
      expect_extremes(Plane(g1), points[0], points[1], points[2], points[3]);
    }
  while (std::next_permutation(std::begin(order), std::end(order)));
  EXPECT_EQ(orders, 120u);
}

// Of the points of a square two tie on each side: the first one that goes in
// is the extreme one, in every order
TEST_F(EuclidianGraphTest, ThePlaneKeepsTheFirstOfTheExtremePointsThatTie)
{
  const Point points[] = {Point(0, 0), Point(0, 3), Point(3, 3), Point(3, 0)};
  int order[] = {0, 1, 2, 3};
  do
    {
      auto first_of = [&] (const int i, const int j)
        {
          return points[*std::find_if(std::begin(order), std::end(order), [=] (int k) { return k == i or k == j; })];
        };
      EGraph g1;
      Plane added;
      for (const int i : order)
        added.add_point(g1.insert_node(points[i]));
      expect_extremes(added, first_of(0, 1), first_of(1, 2), first_of(2, 3), first_of(3, 0));
      expect_extremes(Plane(g1), first_of(0, 1), first_of(1, 2), first_of(2, 3), first_of(3, 0));
    }
  while (std::next_permutation(std::begin(order), std::end(order)));
}

TEST_F(EuclidianGraphTest, APlaneWithoutPoints)
{
  EGraph none;
  for (const Plane & plane : {Plane(), Plane(none)})
    {
      EXPECT_THROW((void) plane.get_west_point(), std::logic_error);
      EXPECT_THROW((void) plane.get_north_point(), std::logic_error);
      EXPECT_THROW((void) plane.get_east_point(), std::logic_error);
      EXPECT_THROW((void) plane.get_south_point(), std::logic_error);
      EXPECT_EQ(plane.get_width(), 0);
      EXPECT_EQ(plane.get_height(), 0);
    }
  EXPECT_THROW((void) Plane().add_point(nullptr), std::domain_error);
}

// The extreme points of a copy were pointers to those of the plane that was
// copied, also after its end
TEST_F(EuclidianGraphTest, ACopyOfAPlaneHasItsOwnPoints)
{
  EGraph g1;
  const Point first(-3, 1), second(9, 7);
  auto n1 = g1.insert_node(first);
  auto n2 = g1.insert_node(second);

  Plane plane;
  Point & west = plane.add_point(n1);
  plane.add_point(n2);
  Plane copy(plane), assigned;
  assigned = plane;
  EXPECT_NE(&copy.get_west_point(), &plane.get_west_point());
  EXPECT_NE(&assigned.get_west_point(), &plane.get_west_point());

  // Neither the points that change in the first one nor its end change them
  west = Point(-100, -100);
  plane = Plane();
  expect_extremes(copy, first, second, second, first);
  expect_extremes(assigned, first, second, second, first);

  // A move leaves both planes right, whatever each one had
  const Point third(20, 20), fourth(10, 10), fifth(15, 15);
  Plane other;
  other.add_point(g1.insert_node(third));
  other.add_point(g1.insert_node(fourth));
  other = std::move(copy);
  expect_extremes(other, first, second, second, first);
  const Plane before(copy);
  copy.add_point(g1.insert_node(fifth));
  EXPECT_TRUE(copy.get_east_point() == fifth);
  EXPECT_TRUE(copy.get_west_point() == before.get_west_point());
  const Plane moved(std::move(assigned));
  expect_extremes(moved, first, second, second, first);
}

// =============================================================================
// Stress Tests
// =============================================================================

TEST_F(EuclidianGraphTest, ManyNodes)
{
  EGraph g;
  const size_t n = 1000;
  
  for (size_t i = 0; i < n; ++i)
  {
    double x = static_cast<double>(i);
    double y = static_cast<double>(i * 2);
    g.insert_node(Point(x, y));
  }
  
  EXPECT_EQ(g.get_num_nodes(), n);
}

TEST_F(EuclidianGraphTest, ManyArcs)
{
  EGraph g;
  const size_t n = 100;
  
  std::vector<ENode*> nodes;
  for (size_t i = 0; i < n; ++i)
  {
    nodes.push_back(g.insert_node(Point(static_cast<double>(i), static_cast<double>(i))));
  }
  
  // Create complete graph
  for (size_t i = 0; i < n; ++i)
  {
    for (size_t j = i + 1; j < n; ++j)
    {
      g.insert_arc(nodes[i], nodes[j]);
    }
  }
  
  size_t expected_arcs = n * (n - 1) / 2;
  EXPECT_EQ(g.get_num_arcs(), expected_arcs);
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST_F(EuclidianGraphTest, NegativeCoordinates)
{
  EGraph g;
  auto n1 = g.insert_node(Point(-5.0, -10.0));
  auto n2 = g.insert_node(Point(-1.0, -2.0));
  
  ASSERT_NE(n1, nullptr);
  ASSERT_NE(n2, nullptr);
  
  auto arc = g.insert_arc(n1, n2);
  Geom_Number dist = g.get_distance(arc);
  
  EXPECT_GT(dist.get_d(), 0.0);
}

TEST_F(EuclidianGraphTest, LargeCoordinates)
{
  EGraph g;
  auto n1 = g.insert_node(Point(1e6, 1e6));
  auto n2 = g.insert_node(Point(1e6 + 1, 1e6 + 1));
  
  auto arc = g.insert_arc(n1, n2);
  Geom_Number dist = g.get_distance(arc);
  
  EXPECT_DOUBLE_EQ(dist.get_d(), std::sqrt(2.0));
}
