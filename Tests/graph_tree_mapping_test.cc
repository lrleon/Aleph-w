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
 * @file graph_tree_mapping_test.cc
 * @brief What the trees of a graph leave in its marks and in its cookies.
 *
 * An arc has the mark Spanning_Tree if and only if it is of the tree, and
 * its cookie is then its image; the cookie of any other arc is nullptr,
 * whatever it had before, also if the tree fails midway. The filter sees,
 * in an arc that is not yet of the tree, the cookie of before. Bellman_Ford
 * does not free what the cookies of the graph that it is given point to.
 */
#include <cstddef>
#include <new>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include <tpl_array.H>
#include <tpl_graph.H>
#include <tpl_graph_utils.H>
#include <tpl_spanning_tree.H>
#include <Kruskal.H>
#include <Bellman_Ford.H>

#include "allocation_failure.H"
#include "graph_harness.H"

using namespace Aleph;

template <class GT>
struct BellmanFordCookies : public ::testing::Test {};
TYPED_TEST_SUITE(BellmanFordCookies, graph_harness::Directed_Kinds);

// With each allocation of a painting failing in turn, what the cookies of
// the nodes pointed to is still there: nodes of another graph, which the
// sanitizers see freed, and which are read and freed here
TYPED_TEST(BellmanFordCookies, APaintingThatFailsDoesNotFreeWhatItFound)
{
  using GT = TypeParam;
  // With 3 nodes, the array of the arcs has room from the beginning; with
  // 40, it needs memory before the data of the first node does
  for (const size_t n : {size_t(3), size_t(40)})
    {
      size_t failures = 0;
      for (bool thrown = true; thrown; )
        {
          GT g, other;
          Array<typename GT::Node *> p;
          for (size_t i = 0; i < n; ++i)
            p.append(g.insert_node(static_cast<int>(i)));
          for (size_t i = 1; i < n; ++i)
            g.insert_arc(p(i - 1), p(i), 1);
          g.for_each_node([&other] (auto q) { NODE_COOKIE(q) = other.insert_node(q->get_info()); });

          thrown = false;
          {
            Bellman_Ford<GT> bellman_ford(g);
            try
              {
                Fail_At fail(failures + 1);
                bellman_ford.paint_spanning_tree(p(0));
              }
            catch (const std::bad_alloc &)
              {
                thrown = true;
                ++failures;
              }
          }
          size_t sum = 0;
          other.for_each_node([&sum] (auto q) { sum += q->get_info(); });
          ASSERT_EQ(sum, n * (n - 1) / 2) << n << " nodes, failure " << failures;
          ASSERT_EQ(g.get_num_nodes(), n);
          ASSERT_EQ(g.get_num_arcs(), n - 1);
        }
      // the data of each node, and with 40 also the array of the arcs
      EXPECT_GE(failures, n == 3 ? n : n + 1) << n << " nodes";
    }
}
