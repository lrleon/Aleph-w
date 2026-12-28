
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


/**
 * @file tpl_matgraph_test.cc
 * @brief Comprehensive tests for adjacency matrix graph classes
 */

#include <gtest/gtest.h>
#include <ahSort.H>
#include <tpl_matgraph.H>
#include <tpl_array.H>
#include <tpl_graph.H>
#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

using namespace Aleph;

// =============================================================================
// Type Aliases
// =============================================================================

// Graph with int node attributes and int arc attributes
using IntGraph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
using IntDigraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
using StringGraph = List_Graph<Graph_Node<std::string>, Graph_Arc<double>>;

// =============================================================================
// Helper Functions
// =============================================================================

class MatGraphTestBase : public ::testing::Test
{
protected:
  IntGraph g;
  IntGraph::Node* n0 = nullptr;
  IntGraph::Node* n1 = nullptr;
  IntGraph::Node* n2 = nullptr;
  IntGraph::Node* n3 = nullptr;

  void SetUp() override
  {
    // Create a simple graph:
    // 0 -- 1 -- 2
    //      |
    //      3
    n0 = g.insert_node(0);
    n1 = g.insert_node(1);
    n2 = g.insert_node(2);
    n3 = g.insert_node(3);

    g.insert_arc(n0, n1, 10);
    g.insert_arc(n1, n2, 20);
    g.insert_arc(n1, n3, 30);
  }
};

class DigraphTestBase : public ::testing::Test
{
protected:
  IntDigraph g;
  IntDigraph::Node* n0 = nullptr;
  IntDigraph::Node* n1 = nullptr;
  IntDigraph::Node* n2 = nullptr;

  void SetUp() override
  {
    // Create a simple digraph:
    // 0 -> 1 -> 2
    //      ^    |
    //      |____|
    n0 = g.insert_node(0);
    n1 = g.insert_node(1);
    n2 = g.insert_node(2);

    g.insert_arc(n0, n1, 10);
    g.insert_arc(n1, n2, 20);
    g.insert_arc(n2, n1, 30);
  }
};

// =============================================================================
// matgraph_detail Helper Tests
// =============================================================================

TEST(MatgraphDetailTest, IndexArray)
{
  // Row-major indexing: i + j*n
  EXPECT_EQ(matgraph_detail::index_array(0L, 0L, 4L), 0L);
  EXPECT_EQ(matgraph_detail::index_array(1L, 0L, 4L), 1L);
  EXPECT_EQ(matgraph_detail::index_array(0L, 1L, 4L), 4L);
  EXPECT_EQ(matgraph_detail::index_array(3L, 3L, 4L), 15L);
}

TEST(MatgraphDetailTest, CheckedIndexArrayValid)
{
  EXPECT_NO_THROW((void)matgraph_detail::checked_index_array(0L, 0L, 4L));
  EXPECT_NO_THROW((void)matgraph_detail::checked_index_array(3L, 3L, 4L));
}

TEST(MatgraphDetailTest, CheckedIndexArrayOutOfRange)
{
  EXPECT_THROW((void)matgraph_detail::checked_index_array(4L, 0L, 4L), std::out_of_range);
  EXPECT_THROW((void)matgraph_detail::checked_index_array(0L, 4L, 4L), std::out_of_range);
  EXPECT_THROW((void)matgraph_detail::checked_index_array(-1L, 0L, 4L), std::out_of_range);
}

// =============================================================================
// Map_Matrix_Graph Tests
// =============================================================================

class MapMatrixGraphTest : public MatGraphTestBase
{
};

TEST_F(MapMatrixGraphTest, Constructor)
{
  Map_Matrix_Graph<IntGraph> mat(g);
  EXPECT_EQ(mat.get_num_nodes(), 4u);
}

TEST_F(MapMatrixGraphTest, GetNodeByIndex)
{
  Map_Matrix_Graph<IntGraph> mat(g);

  // Nodes are sorted by pointer, so order may vary
  EXPECT_NE(mat(0), nullptr);
  EXPECT_NE(mat(1), nullptr);
  EXPECT_NE(mat(2), nullptr);
  EXPECT_NE(mat(3), nullptr);
}

TEST_F(MapMatrixGraphTest, GetIndexByNode)
{
  Map_Matrix_Graph<IntGraph> mat(g);

  // Get indices and verify they're valid
  long idx0 = mat(n0);
  long idx1 = mat(n1);
  long idx2 = mat(n2);
  long idx3 = mat(n3);

  EXPECT_GE(idx0, 0);
  EXPECT_LT(idx0, 4);
  EXPECT_GE(idx1, 0);
  EXPECT_LT(idx1, 4);
  EXPECT_GE(idx2, 0);
  EXPECT_LT(idx2, 4);
  EXPECT_GE(idx3, 0);
  EXPECT_LT(idx3, 4);

  // All indices should be unique
  std::set<long> indices{idx0, idx1, idx2, idx3};
  EXPECT_EQ(indices.size(), 4u);
}

TEST_F(MapMatrixGraphTest, GetArcByIndices)
{
  Map_Matrix_Graph<IntGraph> mat(g);

  long i0 = mat(n0);
  long i1 = mat(n1);
  long i2 = mat(n2);
  long i3 = mat(n3);

  // Arc between n0 and n1 should exist (undirected)
  EXPECT_NE(mat(i0, i1), nullptr);
  EXPECT_NE(mat(i1, i0), nullptr);  // Undirected

  // Arc between n1 and n2
  EXPECT_NE(mat(i1, i2), nullptr);

  // No direct arc between n0 and n2
  EXPECT_EQ(mat(i0, i2), nullptr);
  EXPECT_EQ(mat(i2, i0), nullptr);

  // No arc between n0 and n3
  EXPECT_EQ(mat(i0, i3), nullptr);
}

TEST_F(MapMatrixGraphTest, GetArcByNodes)
{
  Map_Matrix_Graph<IntGraph> mat(g);

  EXPECT_NE(mat(n0, n1), nullptr);
  EXPECT_NE(mat(n1, n0), nullptr);
  EXPECT_NE(mat(n1, n2), nullptr);
  EXPECT_NE(mat(n1, n3), nullptr);
  EXPECT_EQ(mat(n0, n2), nullptr);
  EXPECT_EQ(mat(n0, n3), nullptr);
}

TEST_F(MapMatrixGraphTest, GetListGraph)
{
  Map_Matrix_Graph<IntGraph> mat(g);
  EXPECT_EQ(&mat.get_list_graph(), &g);
}

TEST_F(MapMatrixGraphTest, CopyConstructor)
{
  Map_Matrix_Graph<IntGraph> mat1(g);
  Map_Matrix_Graph<IntGraph> mat2(mat1);

  EXPECT_EQ(mat2.get_num_nodes(), mat1.get_num_nodes());
  EXPECT_EQ(&mat2.get_list_graph(), &mat1.get_list_graph());
}

TEST_F(MapMatrixGraphTest, AssignmentOperator)
{
  Map_Matrix_Graph<IntGraph> mat1(g);
  IntGraph g2;
  g2.insert_node(100);
  g2.insert_node(200);
  Map_Matrix_Graph<IntGraph> mat2(g2);

  mat2 = mat1;
  EXPECT_EQ(mat2.get_num_nodes(), 4u);
}

TEST_F(MapMatrixGraphTest, OutOfRangeIndex)
{
  Map_Matrix_Graph<IntGraph> mat(g);
  EXPECT_THROW((void)mat(10), std::out_of_range);
}

// =============================================================================
// Matrix_Graph Tests
// =============================================================================

class MatrixGraphTest : public MatGraphTestBase
{
};

TEST_F(MatrixGraphTest, Constructor)
{
  Matrix_Graph<IntGraph> mat(g, -1);
  EXPECT_EQ(mat.get_num_nodes(), 4u);
  EXPECT_EQ(mat.null_value(), -1);
}

TEST_F(MatrixGraphTest, GetNodeAttribute)
{
  Matrix_Graph<IntGraph> mat(g, -1);

  // Node attributes are stored by index
  std::set<int> values;
  for (size_t i = 0; i < 4; ++i)
    values.insert(mat(static_cast<long>(i)));

  // Should have node values 0, 1, 2, 3
  EXPECT_TRUE(values.count(0));
  EXPECT_TRUE(values.count(1));
  EXPECT_TRUE(values.count(2));
  EXPECT_TRUE(values.count(3));
}

TEST_F(MatrixGraphTest, GetArcAttribute)
{
  Matrix_Graph<IntGraph> mat(g, -1);

  // Find indices of nodes
  long idx0 = -1, idx1 = -1;
  for (size_t i = 0; i < 4; ++i)
    {
      if (mat(static_cast<long>(i)) == 0) idx0 = i;
      if (mat(static_cast<long>(i)) == 1) idx1 = i;
    }

  ASSERT_NE(idx0, -1);
  ASSERT_NE(idx1, -1);

  // Arc between nodes 0 and 1 has weight 10
  EXPECT_EQ(mat(idx0, idx1), 10);
  EXPECT_EQ(mat(idx1, idx0), 10);  // Undirected
}

TEST_F(MatrixGraphTest, NoArcReturnsNull)
{
  Matrix_Graph<IntGraph> mat(g, -1);

  long idx0 = -1, idx2 = -1;
  for (size_t i = 0; i < 4; ++i)
    {
      if (mat(static_cast<long>(i)) == 0) idx0 = i;
      if (mat(static_cast<long>(i)) == 2) idx2 = i;
    }

  EXPECT_EQ(mat(idx0, idx2), -1);
}

TEST_F(MatrixGraphTest, ModifyEntry)
{
  Matrix_Graph<IntGraph> mat(g, -1);

  mat(0, 3) = 999;
  EXPECT_EQ(mat(0, 3), 999);
}

TEST_F(MatrixGraphTest, CopyConstructor)
{
  Matrix_Graph<IntGraph> mat1(g, -1);
  Matrix_Graph<IntGraph> mat2(mat1);

  EXPECT_EQ(mat2.get_num_nodes(), mat1.get_num_nodes());
  EXPECT_EQ(mat2.null_value(), mat1.null_value());
}

// =============================================================================
// Ady_Mat Tests
// =============================================================================

class AdyMatTest : public DigraphTestBase
{
};

TEST_F(AdyMatTest, ConstructorWithoutNull)
{
  Ady_Mat<IntDigraph, double> mat(g);
  EXPECT_EQ(mat.get_num_nodes(), 3u);
}

TEST_F(AdyMatTest, ConstructorWithNull)
{
  Ady_Mat<IntDigraph, double> mat(g, -1.0);
  EXPECT_EQ(mat.get_num_nodes(), 3u);
  EXPECT_DOUBLE_EQ(mat.null_value(), -1.0);
}

TEST_F(AdyMatTest, GetNodeByIndex)
{
  Ady_Mat<IntDigraph, int> mat(g, -1);

  EXPECT_NE(mat(0), nullptr);
  EXPECT_NE(mat(1), nullptr);
  EXPECT_NE(mat(2), nullptr);
}

TEST_F(AdyMatTest, GetIndexByNode)
{
  Ady_Mat<IntDigraph, int> mat(g, -1);

  long i0 = mat(n0);
  long i1 = mat(n1);
  long i2 = mat(n2);

  EXPECT_GE(i0, 0);
  EXPECT_LT(i0, 3);
  EXPECT_GE(i1, 0);
  EXPECT_LT(i1, 3);
  EXPECT_GE(i2, 0);
  EXPECT_LT(i2, 3);
}

TEST_F(AdyMatTest, AccessByIndices)
{
  Ady_Mat<IntDigraph, int> mat(g, -1);

  mat(0L, 1L) = 100;
  mat(1L, 2L) = 200;

  EXPECT_EQ(mat(0L, 1L), 100);
  EXPECT_EQ(mat(1L, 2L), 200);
}

TEST_F(AdyMatTest, AccessByNodes)
{
  Ady_Mat<IntDigraph, int> mat(g, -1);

  mat(n0, n1) = 100;
  EXPECT_EQ(mat(n0, n1), 100);
}

TEST_F(AdyMatTest, ConstAccess)
{
  Ady_Mat<IntDigraph, int> mat(g, -1);
  mat(0L, 0L) = 42;

  const Ady_Mat<IntDigraph, int>& cmat = mat;
  EXPECT_EQ(cmat(0L, 0L), 42);
}

TEST_F(AdyMatTest, GetListGraph)
{
  Ady_Mat<IntDigraph, int> mat(g, -1);
  EXPECT_EQ(&mat.get_list_graph(), &g);
}

TEST_F(AdyMatTest, SetNullValue)
{
  Ady_Mat<IntDigraph, int> mat(g);
  mat.set_null_value(-999);
  EXPECT_EQ(mat.null_value(), -999);
}

// Operation functor for operate_all_arcs_list_graph
struct InitFromArc
{
  void operator()(Ady_Mat<IntDigraph, int>& mat,
                  IntDigraph::Arc* arc,
                  long i, long j,
                  int& entry)
  {
    (void)mat;
    (void)i;
    (void)j;
    entry = arc->get_info();
  }
};

TEST_F(AdyMatTest, OperateAllArcsListGraph)
{
  Ady_Mat<IntDigraph, int> mat(g, -1);
  mat.operate_all_arcs_list_graph<InitFromArc>();

  // Check that arc values were copied
  long i0 = mat(n0), i1 = mat(n1), i2 = mat(n2);

  EXPECT_EQ(mat(i0, i1), 10);  // Arc 0->1
  EXPECT_EQ(mat(i1, i2), 20);  // Arc 1->2
  EXPECT_EQ(mat(i2, i1), 30);  // Arc 2->1
}

// Operation functor for operate_all_arcs_matrix
struct InitAll
{
  void operator()(Ady_Mat<IntDigraph, int>& mat,
                  IntDigraph::Node* src, IntDigraph::Node* tgt,
                  long i, long j,
                  int& entry)
  {
    (void)mat;
    (void)src;
    (void)tgt;
    entry = i * 10 + j;
  }
};

TEST_F(AdyMatTest, OperateAllArcsMatrix)
{
  Ady_Mat<IntDigraph, int> mat(g, -1);
  mat.operate_all_arcs_matrix<InitAll>();

  EXPECT_EQ(mat(0L, 0L), 0);
  EXPECT_EQ(mat(0L, 1L), 1);
  EXPECT_EQ(mat(1L, 0L), 10);
  EXPECT_EQ(mat(2L, 2L), 22);
}

// =============================================================================
// Ady_Mat: the arcs that operate_all_arcs_list_graph() visits
// =============================================================================

namespace
{
  using Node_Pair = std::pair<IntGraph::Node *, IntGraph::Node *>;

  // The ends of the entries that an operation touched, in order: the
  // functor is built anew for each arc, so that it cannot keep them
  std::vector<Node_Pair> touched_entries;

  template <class Mat>
  struct Note_Entry
  {
    void operator()(Mat & mat, typename Mat::Arc * a, long i, long j, int & e)
    {
      e = a->get_info();
      touched_entries.emplace_back(mat(i), mat(j));
    }

    void operator()(Mat & mat, typename Mat::Arc * a, long i, long j, int & e,
                    void *)
    {
      (*this)(mat, a, i, j, e);
    }
  };

  // Hides the arcs whose info is hidden
  struct Hide_Info_Of
  {
    int hidden = 0;
    bool operator()(IntGraph::Arc * a) const { return a->get_info() != hidden; }
  };

  // The entries that each overload of operate_all_arcs_list_graph() touches,
  // sorted: first without ptr, then with it
  template <class Mat>
  std::pair<std::vector<Node_Pair>, std::vector<Node_Pair>> entries_of(Mat & mat)
  {
    touched_entries.clear();
    mat.template operate_all_arcs_list_graph<Note_Entry<Mat>>();
    std::vector<Node_Pair> without_ptr = touched_entries;
    touched_entries.clear();
    mat.template operate_all_arcs_list_graph<Note_Entry<Mat>>(nullptr);
    std::vector<Node_Pair> with_ptr = touched_entries;
    std::sort(without_ptr.begin(), without_ptr.end());
    std::sort(with_ptr.begin(), with_ptr.end());
    return {without_ptr, with_ptr};
  }

  // The ends of the arcs of the triangle a, b, c, both ways, but those of
  // the arc whose info is hidden
  template <class GT>
  std::vector<Node_Pair> both_ways(GT & g, int hidden = 0)
  {
    std::vector<Node_Pair> want;
    for (Arc_Iterator<GT> it(g); it.has_curr(); it.next_ne())
      if (auto * arc = it.get_curr_ne(); arc->get_info() != hidden)
        {
          want.emplace_back(g.get_src_node(arc), g.get_tgt_node(arc));
          if (not g.is_digraph())
            want.emplace_back(g.get_tgt_node(arc), g.get_src_node(arc));
        }
    std::sort(want.begin(), want.end());
    return want;
  }

  // A triangle, whose arcs have the infos 10, 20 and 30
  template <class GT>
  void triangle(GT & g)
  {
    auto * a = g.insert_node(0);
    auto * b = g.insert_node(1);
    auto * c = g.insert_node(2);
    g.insert_arc(a, b, 10);
    g.insert_arc(b, c, 20);
    g.insert_arc(c, a, 30);
  }
} // namespace

// On a graph that is not directed, the overload with ptr took the target of
// the arc for its other end: from the target it touched the diagonal
TEST(AdyMatArcs, BothOverloadsTouchTheEntriesOfTheArcs)
{
  IntGraph g;
  triangle(g);
  Ady_Mat<IntGraph, int> mat(g, -1);
  const auto [without_ptr, with_ptr] = entries_of(mat);
  EXPECT_EQ(without_ptr, both_ways(g));
  EXPECT_EQ(with_ptr, both_ways(g));

  IntDigraph dg;
  triangle(dg);
  Ady_Mat<IntDigraph, int> dmat(dg, -1);
  const auto [d_without_ptr, d_with_ptr] = entries_of(dmat);
  EXPECT_EQ(d_without_ptr, both_ways(dg));
  EXPECT_EQ(d_with_ptr, both_ways(dg));
}

// The matrix took the filter only as a type: the constructors take the
// object, which hides here the arc of info 20, as in a Bit_Mat_Graph
TEST(AdyMatArcs, TheFilterObjectChoosesTheArcs)
{
  IntGraph g;
  triangle(g);
  Ady_Mat<IntGraph, int, Hide_Info_Of> mat(g, -1, Hide_Info_Of{20});
  const auto [without_ptr, with_ptr] = entries_of(mat);
  EXPECT_EQ(without_ptr, both_ways(g, 20));
  EXPECT_EQ(with_ptr, both_ways(g, 20));

  Bit_Mat_Graph<IntGraph, Hide_Info_Of> bits(g, Hide_Info_Of{20});
  std::vector<Node_Pair> set;
  for (long i = 0; i < 3; ++i)
    for (long j = 0; j < 3; ++j)
      if (static_cast<int>(bits(i, j)) != 0)
        set.emplace_back(bits(i), bits(j));
  std::sort(set.begin(), set.end());
  EXPECT_EQ(without_ptr, set);

  Ady_Mat<IntGraph, int, Hide_Info_Of> without_null(g, Hide_Info_Of{30});
  EXPECT_EQ(entries_of(without_null).first, both_ways(g, 30));
}

// The copy constructor threw, since the new matrix had no graph, and the
// copies took none of the entries; a copy keeps the entries, the null value
// and the filter
TEST(AdyMatArcs, ACopyKeepsTheEntriesTheNullValueAndTheFilter)
{
  IntGraph g;
  triangle(g);
  Ady_Mat<IntGraph, int, Hide_Info_Of> mat(g, -1, Hide_Info_Of{20});
  mat(0L, 1L) = 7;

  Ady_Mat<IntGraph, int, Hide_Info_Of> copy(mat);
  EXPECT_EQ(std::as_const(copy)(0L, 1L), 7);
  EXPECT_EQ(copy.null_value(), -1);
  EXPECT_EQ(entries_of(copy).first, both_ways(g, 20));

  Ady_Mat<IntGraph, int, Hide_Info_Of> assigned(g, 0, Hide_Info_Of{10});
  assigned(0L, 1L) = 3;
  assigned = mat;
  EXPECT_EQ(std::as_const(assigned)(0L, 1L), std::as_const(mat)(0L, 1L));
  EXPECT_EQ(assigned.null_value(), -1);
  EXPECT_EQ(entries_of(assigned).first, both_ways(g, 20));

  // As before, the assignment takes a matrix of the same graph
  IntGraph h;
  h.insert_node(0);
  Ady_Mat<IntGraph, int, Hide_Info_Of> of_h(h, -1);
  EXPECT_THROW(of_h = mat, std::domain_error);
}

// =============================================================================
// Bit_Mat_Graph Tests
// =============================================================================

class BitMatGraphTest : public MatGraphTestBase
{
};

TEST_F(BitMatGraphTest, DefaultConstructor)
{
  Bit_Mat_Graph<IntGraph> mat;
  EXPECT_EQ(mat.get_num_nodes(), 0u);
  EXPECT_EQ(mat.get_list_graph(), nullptr);
}

TEST_F(BitMatGraphTest, ConstructFromGraph)
{
  Bit_Mat_Graph<IntGraph> mat(g);
  EXPECT_EQ(mat.get_num_nodes(), 4u);
  EXPECT_EQ(mat.get_list_graph(), &g);
}

TEST_F(BitMatGraphTest, ConstructWithDimension)
{
  Bit_Mat_Graph<IntGraph> mat(5);
  EXPECT_EQ(mat.get_num_nodes(), 5u);
  EXPECT_EQ(mat.get_list_graph(), nullptr);
}

TEST_F(BitMatGraphTest, GetNodeByIndex)
{
  Bit_Mat_Graph<IntGraph> mat(g);

  EXPECT_NE(mat(0), nullptr);
  EXPECT_NE(mat(1), nullptr);
}

TEST_F(BitMatGraphTest, GetIndexByNode)
{
  Bit_Mat_Graph<IntGraph> mat(g);

  long i0 = mat(n0);
  long i1 = mat(n1);

  EXPECT_GE(i0, 0);
  EXPECT_LT(i0, 4);
  EXPECT_GE(i1, 0);
  EXPECT_LT(i1, 4);
  EXPECT_NE(i0, i1);
}

TEST_F(BitMatGraphTest, CheckConnectivity)
{
  Bit_Mat_Graph<IntGraph> mat(g);

  long i0 = mat(n0), i1 = mat(n1), i2 = mat(n2), i3 = mat(n3);

  // Arc between n0 and n1
  EXPECT_EQ(static_cast<int>(mat(i0, i1)), 1);
  EXPECT_EQ(static_cast<int>(mat(i1, i0)), 1);

  // Arc between n1 and n2
  EXPECT_EQ(static_cast<int>(mat(i1, i2)), 1);

  // Arc between n1 and n3
  EXPECT_EQ(static_cast<int>(mat(i1, i3)), 1);

  // No arc between n0 and n2
  EXPECT_EQ(static_cast<int>(mat(i0, i2)), 0);
}

TEST_F(BitMatGraphTest, ModifyEntries)
{
  Bit_Mat_Graph<IntGraph> mat(g);

  long i0 = mat(n0), i2 = mat(n2);

  EXPECT_EQ(static_cast<int>(mat(i0, i2)), 0);

  mat(i0, i2) = 1;
  EXPECT_EQ(static_cast<int>(mat(i0, i2)), 1);

  mat(i0, i2) = 0;
  EXPECT_EQ(static_cast<int>(mat(i0, i2)), 0);
}

TEST_F(BitMatGraphTest, AccessByNodes)
{
  Bit_Mat_Graph<IntGraph> mat(g);

  EXPECT_EQ(static_cast<int>(mat(n0, n1)), 1);
  EXPECT_EQ(static_cast<int>(mat(n0, n2)), 0);
}

TEST_F(BitMatGraphTest, SetListGraph)
{
  Bit_Mat_Graph<IntGraph> mat;
  EXPECT_EQ(mat.get_num_nodes(), 0u);

  mat.set_list_graph(g);
  EXPECT_EQ(mat.get_num_nodes(), 4u);
}

// The bits are those of the arcs of the graph alone: none is kept from the
// graph that the matrix had, of the same order
TEST_F(BitMatGraphTest, AnotherGraphKeepsNoBitOfTheFormer)
{
  IntGraph h;
  for (int i = 0; i < 4; ++i)
    h.insert_node(i);

  auto bits_set = [] (Bit_Mat_Graph<IntGraph> & mat)
    {
      int count = 0;
      for (long i = 0; i < 4; ++i)
        for (long j = 0; j < 4; ++j)
          count += static_cast<int>(mat(i, j));
      return count;
    };

  Bit_Mat_Graph<IntGraph> mat(g);
  ASSERT_EQ(bits_set(mat), 6); // three arcs, both ways
  mat.set_list_graph(h);
  EXPECT_EQ(bits_set(mat), 0);

  Bit_Mat_Graph<IntGraph> assigned(g);
  assigned = h;
  EXPECT_EQ(bits_set(assigned), 0);
}

// Only the arcs that the filter object shows set a bit
TEST_F(BitMatGraphTest, TheFilterObjectChoosesTheArcs)
{
  struct Hide_Info
  {
    int hidden = 0;
    bool operator () (IntGraph::Arc * a) const { return a->get_info() != hidden; }
  };

  Bit_Mat_Graph<IntGraph, Hide_Info> mat(g, Hide_Info{20});
  EXPECT_EQ(static_cast<int>(mat(n0, n1)), 1);
  EXPECT_EQ(static_cast<int>(mat(n1, n2)), 0);
  EXPECT_EQ(static_cast<int>(mat(n1, n3)), 1);

  mat.set_list_graph(g, Hide_Info{10});
  EXPECT_EQ(static_cast<int>(mat(n0, n1)), 0);
  EXPECT_EQ(static_cast<int>(mat(n1, n2)), 1);
}

// The assignment from a graph takes the filter SA(), and the arcs that the
// graph has now, also when the matrix is already of that graph: it kept the
// bits of the filter given before
TEST_F(BitMatGraphTest, AssigningItsOwnGraphTakesTheDefaultFilter)
{
  struct Hide_Info
  {
    int hidden = 0;
    bool operator () (IntGraph::Arc * a) const { return a->get_info() != hidden; }
  };

  Bit_Mat_Graph<IntGraph, Hide_Info> mat(g, Hide_Info{20});
  ASSERT_EQ(static_cast<int>(mat(n1, n2)), 0);
  mat = g;
  EXPECT_EQ(static_cast<int>(mat(n1, n2)), 1);

  g.insert_arc(n2, n3, 40);
  ASSERT_EQ(static_cast<int>(mat(n2, n3)), 0);
  mat = g;
  EXPECT_EQ(static_cast<int>(mat(n2, n3)), 1);
  EXPECT_EQ(static_cast<int>(mat(n0, n1)), 1);
}

TEST_F(BitMatGraphTest, CopyConstructor)
{
  Bit_Mat_Graph<IntGraph> mat1(g);
  Bit_Mat_Graph<IntGraph> mat2(mat1);

  EXPECT_EQ(mat2.get_num_nodes(), mat1.get_num_nodes());

  long i0 = mat1(n0), i1 = mat1(n1);
  EXPECT_EQ(static_cast<int>(mat2(i0, i1)), static_cast<int>(mat1(i0, i1)));
}

TEST_F(BitMatGraphTest, AssignmentOperator)
{
  Bit_Mat_Graph<IntGraph> mat1(g);
  Bit_Mat_Graph<IntGraph> mat2;

  mat2 = mat1;
  EXPECT_EQ(mat2.get_num_nodes(), 4u);
}

TEST_F(BitMatGraphTest, NoGraphThrows)
{
  Bit_Mat_Graph<IntGraph> mat;

  EXPECT_THROW((void)mat(0), std::domain_error);
  EXPECT_THROW((void)mat(n0), std::domain_error);
}

// =============================================================================
// Digraph Tests
// =============================================================================

class DigraphMatrixTest : public DigraphTestBase
{
};

TEST_F(DigraphMatrixTest, MapMatrixDirected)
{
  Map_Matrix_Graph<IntDigraph> mat(g);

  long i0 = mat(n0), i1 = mat(n1), i2 = mat(n2);

  // 0 -> 1 exists
  EXPECT_NE(mat(i0, i1), nullptr);
  // 1 -> 0 does not exist (directed)
  EXPECT_EQ(mat(i1, i0), nullptr);

  // 1 -> 2 exists
  EXPECT_NE(mat(i1, i2), nullptr);
  // 2 -> 1 exists
  EXPECT_NE(mat(i2, i1), nullptr);
}

TEST_F(DigraphMatrixTest, BitMatDirected)
{
  Bit_Mat_Graph<IntDigraph> mat(g);

  long i0 = mat(n0), i1 = mat(n1), i2 = mat(n2);

  EXPECT_EQ(static_cast<int>(mat(i0, i1)), 1);
  EXPECT_EQ(static_cast<int>(mat(i1, i0)), 0);
  EXPECT_EQ(static_cast<int>(mat(i1, i2)), 1);
  EXPECT_EQ(static_cast<int>(mat(i2, i1)), 1);
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST(MatGraphEdgeCases, SingleNodeGraph)
{
  IntGraph g;
  g.insert_node(42);

  Map_Matrix_Graph<IntGraph> mat(g);
  EXPECT_EQ(mat.get_num_nodes(), 1u);
  EXPECT_EQ(mat(0L, 0L), nullptr);  // No self-loop

  Ady_Mat<IntGraph, int> amat(g, -1);
  EXPECT_EQ(amat.get_num_nodes(), 1u);
  amat(0L, 0L) = 100;
  EXPECT_EQ(amat(0L, 0L), 100);
}

TEST(MatGraphEdgeCases, DisconnectedGraph)
{
  IntGraph g;
  auto* n0 = g.insert_node(0);
  auto* n1 = g.insert_node(1);
  auto* n2 = g.insert_node(2);
  (void)n0; (void)n1; (void)n2;
  // No arcs

  Map_Matrix_Graph<IntGraph> mat(g);
  EXPECT_EQ(mat.get_num_nodes(), 3u);

  for (long i = 0; i < 3; ++i)
    for (long j = 0; j < 3; ++j)
      EXPECT_EQ(mat(i, j), nullptr);
}

TEST(MatGraphEdgeCases, CompleteGraph)
{
  IntGraph g;
  IntGraph::Node* nodes[4];
  for (int i = 0; i < 4; ++i)
    nodes[i] = g.insert_node(i);

  // Add all edges
  for (int i = 0; i < 4; ++i)
    for (int j = i + 1; j < 4; ++j)
      g.insert_arc(nodes[i], nodes[j], i * 10 + j);

  Map_Matrix_Graph<IntGraph> mat(g);
  EXPECT_EQ(mat.get_num_nodes(), 4u);

  // All pairs should have arcs (undirected)
  for (long i = 0; i < 4; ++i)
    for (long j = 0; j < 4; ++j)
      if (i != j)
        EXPECT_NE(mat(i, j), nullptr);
}

TEST(MatGraphEdgeCases, SelfLoop)
{
  IntDigraph g;
  auto* n = g.insert_node(0);
  g.insert_arc(n, n, 99);  // Self-loop

  Map_Matrix_Graph<IntDigraph> mat(g);
  long idx = mat(n);
  EXPECT_NE(mat(idx, idx), nullptr);
  EXPECT_EQ(mat(idx, idx)->get_info(), 99);
}

// =============================================================================
// Performance / Stress Tests
// =============================================================================

TEST(MatGraphStress, LargeGraph)
{
  constexpr int N = 100;

  IntDigraph g;
  std::vector<IntDigraph::Node*> nodes(N);

  for (int i = 0; i < N; ++i)
    nodes[i] = g.insert_node(i);

  // Create chain: 0 -> 1 -> 2 -> ... -> N-1
  for (int i = 0; i < N - 1; ++i)
    g.insert_arc(nodes[i], nodes[i + 1], i);

  Map_Matrix_Graph<IntDigraph> mat(g);
  EXPECT_EQ(mat.get_num_nodes(), static_cast<size_t>(N));

  Ady_Mat<IntDigraph, int> amat(g, -1);
  amat.operate_all_arcs_list_graph<InitFromArc>();

  // Verify chain structure
  for (int i = 0; i < N - 1; ++i)
    {
      long si = amat(nodes[i]);
      long ti = amat(nodes[i + 1]);
      EXPECT_EQ(amat(si, ti), i);
    }
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

// =============================================================================
// A matrix that is assigned another graph
// =============================================================================

namespace
{
  // A digraph of n nodes, with an arc from the node i to the node j if every
  // divides i + j, of attribute 10 i + j; without arcs if every is 0
  struct Digraph_Of
  {
    IntDigraph g;

    Digraph_Of(int n, int every)
    {
      Array<IntDigraph::Node *> p;
      for (int i = 0; i < n; ++i)
        p.append(g.insert_node(100 * every + i));
      for (int i = 0; every > 0 and i < n; ++i)
        for (int j = 0; j < n; ++j)
          if ((i + j) % every == 0)
            g.insert_arc(p(size_t(i)), p(size_t(j)), 10 * i + j);
    }
  };
}

// The entries are those of the arcs of the new graph alone, and so are the
// nodes: Matrix_Graph kept the entries of the former one where the new one
// has no arc
TEST(AssignedMatrices, EachOneIsThatOfTheNewGraph)
{
  constexpr int sizes[] = {0, 1, 2, 4, 5};
  constexpr int steps[] = {0, 1, 2, 3};
  for (const int n1 : sizes)
    for (const int every1 : steps)
      for (const int n2 : sizes)
        for (const int every2 : steps)
          {
            SCOPED_TRACE(testing::Message() << "of " << n1 << " nodes and step " << every1 << ", assigned that of "
                         << n2 << " nodes and step " << every2);
            Digraph_Of one(n1, every1), other(n2, every2);

            Matrix_Graph<IntDigraph> copied(one.g, -1), copied2(one.g, -1), want(other.g, -1);
            copied = other.g;
            copied2 = want;
            Map_Matrix_Graph<IntDigraph> mapped(one.g), want_mapped(other.g);
            mapped = other.g;
            Bit_Mat_Graph<IntDigraph> bits(one.g), want_bits(other.g);
            bits = other.g;
            ASSERT_EQ(copied.get_num_nodes(), size_t(n2));
            ASSERT_EQ(copied2.get_num_nodes(), size_t(n2));
            ASSERT_EQ(mapped.get_num_nodes(), size_t(n2));
            ASSERT_EQ(bits.get_num_nodes(), size_t(n2));
            for (int i = 0; i < n2; ++i)
              {
                EXPECT_EQ(copied(i), want(i));
                EXPECT_EQ(copied2(i), want(i));
                for (int j = 0; j < n2; ++j)
                  {
                    EXPECT_EQ(std::as_const(copied)(i, j), std::as_const(want)(i, j));
                    EXPECT_EQ(std::as_const(copied2)(i, j), std::as_const(want)(i, j));
                    EXPECT_EQ(mapped(i, j), want_mapped(i, j));
                    EXPECT_EQ(int(bits(i, j)), int(want_bits(i, j)));
                  }
              }
          }
}

// The infos of the nodes of the former graph go too, and what they hold
TEST(AssignedMatrices, NoInfoOfTheFormerNodesIsKept)
{
  using G = List_Digraph<Graph_Node<std::shared_ptr<int>>, Graph_Arc<int>>;
  const auto held = std::make_shared<int>(7);
  G none;
  Matrix_Graph<G> mat(none, -1);
  {
    G g;
    for (int i = 0; i < 9; ++i)
      g.insert_node(held);
    mat = g;
    EXPECT_EQ(held.use_count(), 19); // this one, the nodes and the matrix
  }
  EXPECT_EQ(held.use_count(), 10);
  mat = none;
  EXPECT_EQ(mat.get_num_nodes(), 0u);
  EXPECT_EQ(held.use_count(), 1);
}

namespace
{
  // Hides the arcs of an attribute
  struct Hide_Info
  {
    int hidden = -1;

    bool operator () (IntGraph::Arc * a) const noexcept { return a->get_info() != hidden; }
  };
}

// The filter goes with the matrix: Map_Matrix_Graph looked at the arcs of the
// other one through its own filter, and Matrix_Graph left the filter behind
TEST_F(MatGraphTestBase, AMatrixIsAssignedAndCopiedWithItsFilter)
{
  auto arcs_of = [] (auto & m)
    {
      int count = 0;
      for (long i = 0; i < 4; ++i)
        for (long j = 0; j < 4; ++j)
          {
            const auto entry = std::as_const(m)(i, j);
            if constexpr (std::is_pointer_v<decltype(m(i, j))>)
              count += entry != nullptr;
            else
              count += entry != -1;
          }
      return count;
    };

  Map_Matrix_Graph<IntGraph, Hide_Info> hides(g, Hide_Info{20}), shows(g);
  ASSERT_EQ(arcs_of(hides), 4); // two arcs, from both ends
  ASSERT_EQ(arcs_of(shows), 6);
  shows = hides;
  EXPECT_EQ(arcs_of(shows), 4);
  shows = g;
  EXPECT_EQ(arcs_of(shows), 4);
  auto & same = hides;
  hides = same;
  EXPECT_EQ(arcs_of(hides), 4);

  Matrix_Graph<IntGraph, Hide_Info> hidden(g, -1, Hide_Info{20}), shown(g, -1);
  ASSERT_EQ(arcs_of(hidden), 4);
  shown = hidden;
  EXPECT_EQ(arcs_of(shown), 4);
  shown = g; // through the filter that came with the other one
  EXPECT_EQ(arcs_of(shown), 4);
  Matrix_Graph<IntGraph, Hide_Info> copy(hidden);
  copy = g;
  EXPECT_EQ(arcs_of(copy), 4);
}

// A filter that cannot be assigned: the matrix says that it cannot either,
// and it can still be copied, and assigned a graph
TEST_F(MatGraphTestBase, AMatrixIsAssignedOnlyIfItsFilterIs)
{
  const int hidden = 20;
  auto filter = [hidden] (IntGraph::Arc * a) noexcept { return a->get_info() != hidden; };
  using SA = decltype(filter);
  using Map = Map_Matrix_Graph<IntGraph, SA>;
  using Mat = Matrix_Graph<IntGraph, SA>;
  static_assert(not std::is_assignable_v<Map &, Map &> and not std::is_assignable_v<Mat &, Mat &>);
  using Shown = Map_Matrix_Graph<IntGraph>;
  static_assert(std::is_assignable_v<Shown &, Shown &>);

  Mat mat(g, -1, filter);
  Mat copy(mat);
  copy = g;
  int arcs = 0;
  for (long i = 0; i < 4; ++i)
    for (long j = 0; j < 4; ++j)
      arcs += std::as_const(copy)(i, j) != -1;
  EXPECT_EQ(arcs, 4); // two arcs, from both ends
}

// A node of another graph has no place in the matrix: its index is -1, and
// an entry of it throws. The place where the search ends, that of another
// node, was given instead
TEST(MatrixOfNodes, ANodeOfAnotherGraphIsNotInIt)
{
  Array<IntGraph::Node *> nodes;
  for (int i = 0; i < 9; ++i)
    nodes.append(new IntGraph::Node(i));
  // Those of odd places go to the graph, with others before, between and
  // after them in memory
  in_place_sort(nodes);
  IntGraph g;
  for (size_t i = 1; i < nodes.size(); i += 2)
    g.insert_node(nodes(i));
  for (size_t i = 3; i < nodes.size(); i += 2)
    g.insert_arc(nodes(i - 2), nodes(i), 1);

  Map_Matrix_Graph<IntGraph> map(g);
  Matrix_Graph<IntGraph> mat(g, -1);
  Ady_Mat<IntGraph, int> ady(g, -1);
  Bit_Mat_Graph<IntGraph> bits(g);
  const auto & const_ady = ady;
  const auto & const_bits = bits;
  for (size_t i = 0; i < nodes.size(); ++i)
    {
      const auto p = nodes(i);
      const auto place = i % 2 == 1 ? static_cast<long long>(i / 2) : -1;
      EXPECT_EQ(map(p), place) << i;
      EXPECT_EQ(ady(p), place) << i;
      EXPECT_EQ(bits(p), place) << i;
      if (place >= 0)
        continue;
      for (const auto & [s, t] : {std::pair(p, nodes(3)), std::pair(nodes(3), p), std::pair(p, p)})
        {
          EXPECT_THROW((void) map(s, t), std::out_of_range) << i;
          EXPECT_THROW((void) ady(s, t), std::out_of_range) << i;
          EXPECT_THROW((void) const_ady(s, t), std::out_of_range) << i;
          EXPECT_THROW((void) int(bits(s, t)), std::out_of_range) << i;
          EXPECT_THROW((void) int(const_bits(s, t)), std::out_of_range) << i;
        }
    }
  EXPECT_NE(map(nodes(1), nodes(3)), nullptr);

  IntGraph empty;
  Map_Matrix_Graph<IntGraph> none(empty);
  EXPECT_EQ(none(nodes(0)), -1);
  for (size_t i = 0; i < nodes.size(); i += 2)
    delete nodes(i);
}

// An operation of Ady_Mat that leaves in each entry the info of its arc
struct Keep_Info
{
  using Mat = Ady_Mat<IntGraph, int>;

  void operator()(Mat &, IntGraph::Arc * arc, long, long, int & entry) const
  {
    entry = arc->get_info();
  }
};

// The index of an entry in the array of the matrix takes 64 bits: the matrix
// of 46,342 nodes has 2,147,580,964 entries, 97,316 more than a signed number
// of 32 bits can index, which is what a long holds on 64-bit Windows. Only
// the entries of the arcs take memory.
TEST(MatGraphLargeTest, TheLastEntriesAreBeyond32Bits)
{
  constexpr long n = 46342;
  static_assert(std::int64_t{n} * n > std::numeric_limits<std::int32_t>::max());

  IntGraph g;
  for (long i = 0; i < n; ++i)
    g.insert_node(static_cast<int>(i));

  // The two last nodes of the matrix, which sorts them by address
  Map_Matrix_Graph<IntGraph> no_arcs(g);
  auto * before = no_arcs(n - 2);
  auto * last = no_arcs(n - 1);
  auto * arc = g.insert_arc(before, last, 7);
  auto * loop = g.insert_arc(last, last, 9);

  Map_Matrix_Graph<IntGraph> map(g);
  EXPECT_EQ(map(last), n - 1);
  EXPECT_EQ(map(n - 2, n - 1), arc);
  EXPECT_EQ(map(n - 1, n - 2), arc);
  EXPECT_EQ(map(n - 1, n - 1), loop);
  EXPECT_EQ(map(n - 2, n - 2), nullptr);

  Matrix_Graph<IntGraph> copy(g, -1);
  EXPECT_EQ(copy(n - 2, n - 1), 7);
  EXPECT_EQ(copy(n - 1, n - 1), 9);
  EXPECT_EQ(copy(n - 2, n - 2), -1);

  Ady_Mat<IntGraph, int> ady(g, -1);
  ady.operate_all_arcs_list_graph<Keep_Info>();
  EXPECT_EQ(ady(n - 2, n - 1), 7);
  EXPECT_EQ(ady(n - 1, n - 2), 7);
  EXPECT_EQ(ady(n - 1, n - 1), 9);
}
