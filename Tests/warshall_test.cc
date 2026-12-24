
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
 * @file warshall_test.cc
 * @brief Tests for Warshall
 */

#include <gtest/gtest.h>

#include <tpl_graph.H>
#include <tpl_graph_utils.H>
#include <warshall.H>

using namespace Aleph;

using TestGraph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;

class WarshallTest : public ::testing::Test
{
protected:
  TestGraph g;
  Bit_Mat_Graph<TestGraph> mat;
  Warshall_Compute_Transitive_Clausure<TestGraph> warshall;
};

TEST_F(WarshallTest, EmptyGraph)
{
  EXPECT_NO_THROW(warshall_compute_transitive_clausure(g, mat));
  EXPECT_EQ(mat.get_num_nodes(), 0u);
}

TEST_F(WarshallTest, SingleNode)
{
  g.insert_node(0);

  warshall_compute_transitive_clausure(g, mat);

  EXPECT_EQ(mat.get_num_nodes(), 1u);
  EXPECT_EQ(mat(0L, 0L), 0);
}

TEST_F(WarshallTest, SingleNodeWithSelfLoop)
{
  auto n0 = g.insert_node(0);
  g.insert_arc(n0, n0, 1);

  warshall_compute_transitive_clausure(g, mat);

  EXPECT_EQ(mat.get_num_nodes(), 1u);
  EXPECT_EQ(mat(0L, 0L), 1);
}

TEST_F(WarshallTest, TwoNodesConnected)
{
  auto n0 = g.insert_node(0);
  auto n1 = g.insert_node(1);
  g.insert_arc(n0, n1, 1);

  warshall_compute_transitive_clausure(g, mat);

  EXPECT_EQ(mat.get_num_nodes(), 2u);
  EXPECT_EQ(mat(0L, 1L), 1);
  EXPECT_EQ(mat(1L, 0L), 1);
}

TEST_F(WarshallTest, TwoNodesDisconnected)
{
  g.insert_node(0);
  g.insert_node(1);

  warshall_compute_transitive_clausure(g, mat);

  EXPECT_EQ(mat.get_num_nodes(), 2u);
  EXPECT_EQ(mat(0L, 1L), 0);
  EXPECT_EQ(mat(1L, 0L), 0);
  EXPECT_EQ(mat(0L, 0L), 0);
  EXPECT_EQ(mat(1L, 1L), 0);
}

TEST_F(WarshallTest, SimpleChain)
{
  auto n0 = g.insert_node(0);
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);

  g.insert_arc(n0, n1, 1);
  g.insert_arc(n1, n2, 1);
  g.insert_arc(n2, n3, 1);

  warshall_compute_transitive_clausure(g, mat);

  EXPECT_EQ(mat(0L, 1L), 1);
  EXPECT_EQ(mat(1L, 2L), 1);
  EXPECT_EQ(mat(2L, 3L), 1);

  EXPECT_EQ(mat(0L, 2L), 1);
  EXPECT_EQ(mat(0L, 3L), 1);
  EXPECT_EQ(mat(1L, 3L), 1);
}

TEST_F(WarshallTest, Triangle)
{
  auto n0 = g.insert_node(0);
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);

  g.insert_arc(n0, n1, 1);
  g.insert_arc(n1, n2, 1);
  g.insert_arc(n2, n0, 1);

  warshall_compute_transitive_clausure(g, mat);

  for (long i = 0; i < 3; ++i)
    for (long j = 0; j < 3; ++j)
      if (i != j)
        EXPECT_EQ(mat(i, j), 1);
}

TEST_F(WarshallTest, CompleteGraph)
{
  auto n0 = g.insert_node(0);
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);

  g.insert_arc(n0, n1, 1);
  g.insert_arc(n0, n2, 1);
  g.insert_arc(n0, n3, 1);
  g.insert_arc(n1, n2, 1);
  g.insert_arc(n1, n3, 1);
  g.insert_arc(n2, n3, 1);

  warshall_compute_transitive_clausure(g, mat);

  for (long i = 0; i < 4; ++i)
    for (long j = 0; j < 4; ++j)
      if (i != j)
        EXPECT_EQ(mat(i, j), 1);
}

TEST_F(WarshallTest, DisconnectedComponents)
{
  auto n0 = g.insert_node(0);
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);

  g.insert_arc(n0, n1, 1);
  g.insert_arc(n2, n3, 1);

  warshall_compute_transitive_clausure(g, mat);

  EXPECT_EQ(mat.get_num_nodes(), 4u);

  EXPECT_EQ(mat(n0, n1), 1);
  EXPECT_EQ(mat(n1, n0), 1);
  EXPECT_EQ(mat(n2, n3), 1);
  EXPECT_EQ(mat(n3, n2), 1);

  EXPECT_EQ(mat(n0, n2), 0);
  EXPECT_EQ(mat(n0, n3), 0);
  EXPECT_EQ(mat(n1, n2), 0);
  EXPECT_EQ(mat(n1, n3), 0);
  EXPECT_EQ(mat(n2, n0), 0);
  EXPECT_EQ(mat(n2, n1), 0);
  EXPECT_EQ(mat(n3, n0), 0);
  EXPECT_EQ(mat(n3, n1), 0);
}

TEST_F(WarshallTest, DiamondGraph)
{
  auto n0 = g.insert_node(0);
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto n3 = g.insert_node(3);

  g.insert_arc(n0, n1, 1);
  g.insert_arc(n0, n2, 1);
  g.insert_arc(n1, n3, 1);
  g.insert_arc(n2, n3, 1);

  warshall_compute_transitive_clausure(g, mat);

  EXPECT_EQ(mat(0L, 1L), 1);
  EXPECT_EQ(mat(0L, 2L), 1);
  EXPECT_EQ(mat(0L, 3L), 1);
  EXPECT_EQ(mat(1L, 3L), 1);
  EXPECT_EQ(mat(2L, 3L), 1);
}

TEST_F(WarshallTest, LargeGraph)
{
  constexpr int N = 50;
  std::vector<TestGraph::Node *> nodes;

  for (int i = 0; i < N; ++i)
    nodes.push_back(g.insert_node(i));

  for (int i = 0; i < N - 1; ++i)
    g.insert_arc(nodes[i], nodes[i + 1], 1);

  warshall_compute_transitive_clausure(g, mat);

  EXPECT_EQ(mat.get_num_nodes(), static_cast<size_t>(N));
  EXPECT_EQ(mat(0L, static_cast<long>(N - 1)), 1);
  EXPECT_EQ(mat(static_cast<long>(N - 1), 0L), 1);
}

TEST_F(WarshallTest, ClassWrapper)
{
  auto n0 = g.insert_node(0);
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);

  g.insert_arc(n0, n1, 1);
  g.insert_arc(n1, n2, 1);

  warshall(g, mat);

  EXPECT_EQ(mat(0L, 1L), 1);
  EXPECT_EQ(mat(1L, 2L), 1);
  EXPECT_EQ(mat(0L, 2L), 1);
}

TEST_F(WarshallTest, Idempotence)
{
  auto n0 = g.insert_node(0);
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);

  g.insert_arc(n0, n1, 1);
  g.insert_arc(n1, n2, 1);

  Bit_Mat_Graph<TestGraph> mat1;
  Bit_Mat_Graph<TestGraph> mat2;

  warshall_compute_transitive_clausure(g, mat1);
  warshall_compute_transitive_clausure(g, mat2);

  for (size_t i = 0; i < mat1.get_num_nodes(); ++i)
    for (size_t j = 0; j < mat1.get_num_nodes(); ++j)
      EXPECT_EQ(mat1(static_cast<long>(i), static_cast<long>(j)),
                mat2(static_cast<long>(i), static_cast<long>(j)));
}

// The matrix was made again only for another graph: when its graph had more
// nodes, it kept the dimension of before, and its entries were others
TEST_F(WarshallTest, AUsedMatrixIsThatOfTheGraphNow)
{
  TestGraph g;
  Bit_Mat_Graph<TestGraph> used;
  auto expect_as_new = [&g, &used] (const char * what)
    {
      SCOPED_TRACE(what);
      warshall_compute_transitive_clausure(g, used);
      Bit_Mat_Graph<TestGraph> fresh;
      warshall_compute_transitive_clausure(g, fresh);
      ASSERT_EQ(used.get_num_nodes(), g.get_num_nodes());
      for (Node_Iterator<TestGraph> p(g); p.has_curr(); p.next_ne())
        for (Node_Iterator<TestGraph> q(g); q.has_curr(); q.next_ne())
          EXPECT_EQ(int(used(p.get_curr(), q.get_curr())), int(fresh(p.get_curr(), q.get_curr())));
    };

  expect_as_new("no nodes");
  auto a = g.insert_node(1), b = g.insert_node(2);
  auto ab = g.insert_arc(a, b);
  expect_as_new("two nodes");
  auto c = g.insert_node(3), d = g.insert_node(4);
  g.insert_arc(b, c);
  g.insert_arc(c, d);
  expect_as_new("two nodes more");
  g.remove_arc(ab);
  expect_as_new("an arc less");
  g.remove_node(b);
  expect_as_new("a node less");

  Bit_Mat_Graph<TestGraph> of_dimension(9);
  warshall_compute_transitive_clausure(g, of_dimension);
  EXPECT_EQ(of_dimension.get_num_nodes(), 3u);
  EXPECT_EQ(int(of_dimension(c, d)), 1);
  EXPECT_EQ(int(of_dimension(d, a)), 0);
}

// Shows the arcs up to an attribute
struct UpTo
{
  int limit = 100;

  bool operator () (TestGraph::Arc * a) const noexcept { return a->get_info() <= limit; }
};

// The middle of a path is any node, also the last one of the matrix
TEST_F(WarshallTest, TheMiddleOfAPathIsAnyNode)
{
  constexpr int paths[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
  for (const auto & [from, middle, to] : paths)
    {
      SCOPED_TRACE(testing::Message() << from << " -> " << middle << " -> " << to);
      TestGraph h;
      TestGraph::Node * p[3] = {h.insert_node(0), h.insert_node(1), h.insert_node(2)};
      h.insert_arc(p[from], p[middle], 1);
      h.insert_arc(p[middle], p[to], 1);
      Bit_Mat_Graph<TestGraph> mat;
      warshall_compute_transitive_clausure(h, mat);
      EXPECT_EQ(int(mat(p[from], p[to])), 1);
      EXPECT_EQ(int(mat(p[to], p[from])), 1); // the graph is not directed
    }
}

// The closure is that of the filter of the call, whatever the matrix had
TEST_F(WarshallTest, AUsedMatrixIsThatOfTheFilterNow)
{
  auto a = g.insert_node(1), b = g.insert_node(2), c = g.insert_node(3);
  g.insert_arc(a, b, 1);
  g.insert_arc(b, c, 2);

  Bit_Mat_Graph<TestGraph, UpTo> used;
  for (const int limit : {100, 1, 0, 100, 1})
    {
      SCOPED_TRACE(testing::Message() << "arcs up to " << limit);
      warshall_compute_transitive_clausure(g, used, UpTo{limit});
      EXPECT_EQ(int(used(a, b)), limit >= 1);
      EXPECT_EQ(int(used(b, c)), limit >= 2);
      EXPECT_EQ(int(used(a, c)), limit >= 2);
    }
}

TEST_F(WarshallTest, StarGraph)
{
  auto center = g.insert_node(0);
  std::vector<TestGraph::Node *> leaves;

  for (int i = 1; i <= 5; ++i)
    {
      auto leaf = g.insert_node(i);
      leaves.push_back(leaf);
      g.insert_arc(center, leaf, 1);
    }

  warshall_compute_transitive_clausure(g, mat);

  for (long i = 1; i <= 5; ++i)
    EXPECT_EQ(mat(0L, i), 1);

  for (long i = 1; i <= 5; ++i)
    {
      EXPECT_EQ(mat(i, 0L), 1);
      for (long j = 1; j <= 5; ++j)
        if (i != j)
          EXPECT_EQ(mat(i, j), 1);
    }
}

int main(int argc, char ** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
