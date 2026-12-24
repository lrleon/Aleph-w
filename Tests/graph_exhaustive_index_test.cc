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
 * @file graph_exhaustive_index_test.cc
 * @brief Index_Graph on every small multigraph, on the six kinds of
 *        graph, against a model.
 *
 * Index_Graph keeps the nodes by their infos and the arcs by their ends,
 * one arc for each pair, unordered unless the graph is directed. The test
 * builds through it every multigraph of the domain of graph_harness.H: a
 * second arc between the same ends must throw domain_error, and the
 * others go in. Then every search must give what the graph has, after the
 * insertions, after the removal of each arc and after that of each node.
 * An index that keeps an arc that the graph freed would read it on a
 * search; the test sees it by the size of the index, without searching.
 *
 * And are_equal(), defined with the indexes, on every two small graphs with
 * infos in their nodes and in their arcs, in both orders, against the
 * sorted lists of those infos.
 */

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <tpl_graph.H>
#include <ahSort.H>
#include <tpl_array.H>
#include <tpl_indexGraph.H>

#include "graph_harness.H"
#include "graph_oracles.H"

using namespace Aleph;
using namespace graph_harness;

namespace
{
  /// The key of an arc in the index: its ends, unordered unless directed
  std::pair<int, int> key(int u, int v, bool directed)
  {
    return directed ? std::pair(u, v) : std::pair(std::min(u, v), std::max(u, v));
  }

  /// A graph built through an index from a spec: the arcs that went in,
  /// by number, and those that threw
  template <class GT>
  struct Indexed
  {
    GT g;
    Index_Graph<GT> idx;
    std::vector<typename GT::Node *> nodes;
    std::map<int, typename GT::Arc *> arcs; // the arcs that went in
    std::set<int> rejected;

    explicit Indexed(const Spec & s) : idx(g)
    {
      std::set<std::pair<int, int>> keys;
      for (int x = 0; x < s.n; ++x)
        nodes.push_back(idx.insert_node(x));
      for (size_t i = 0; i < s.arcs.size(); ++i)
        {
          const int u = s.arcs[i][0], v = s.arcs[i][1];
          try
            {
              arcs[int(i)] = idx.insert_arc(nodes[size_t(u)], nodes[size_t(v)], int(i));
              keys.insert(key(u, v, g.is_digraph()));
            }
          catch (const std::domain_error &)
            {
              rejected.insert(int(i));
            }
        }
    }
  };

  /// What is wrong with the index and the graph against the arcs and the
  /// nodes that are left; empty if nothing. With searches false, only the
  /// sizes are compared, which do not read the arcs.
  template <class GT>
  std::string index_error(Indexed<GT> & x, const Spec & s, const std::set<int> & nodes_left,
                          const std::map<int, typename GT::Arc *> & arcs_left, bool searches)
  {
    if (x.idx.get_num_nodes() != nodes_left.size() or x.idx.get_num_arcs() != arcs_left.size())
      return "the index has " + std::to_string(x.idx.get_num_nodes()) + " nodes and "
        + std::to_string(x.idx.get_num_arcs()) + " arcs, not " + std::to_string(nodes_left.size())
        + " and " + std::to_string(arcs_left.size());
    if (x.g.get_num_nodes() != nodes_left.size() or x.g.get_num_arcs() != arcs_left.size())
      return "the graph has " + std::to_string(x.g.get_num_nodes()) + " nodes and "
        + std::to_string(x.g.get_num_arcs()) + " arcs";
    if (not searches)
      return "";

    const bool directed = x.g.is_digraph();
    for (int v = 0; v < s.n; ++v)
      {
        auto * p = x.idx.search_node(v);
        if ((p != nullptr) != (nodes_left.count(v) > 0) or (p != nullptr and num(p) != v))
          return "search_node(" + std::to_string(v) + ") is wrong";
        if (p != nullptr and x.idx.search_node(p) != p)
          return "search_node(p) does not give p";
      }
    for (int u : nodes_left)
      for (int v : nodes_left)
        {
          int want = -1;
          for (const auto & [i, a] : arcs_left)
            if (key(s.arcs[size_t(i)][0], s.arcs[size_t(i)][1], directed) == key(u, v, directed))
              want = i;
          auto * a = x.idx.search_arc(x.nodes[size_t(u)], x.nodes[size_t(v)]);
          if ((a == nullptr ? -1 : num(a)) != want)
            return "search_arc(" + std::to_string(u) + ", " + std::to_string(v) + ") gives "
              + std::to_string(a == nullptr ? -1 : num(a)) + ", not " + std::to_string(want);
        }
    return "";
  }
}

template <class GT>
class ExhaustiveIndex : public ::testing::Test {};

TYPED_TEST_SUITE(ExhaustiveIndex, All_Kinds);

TYPED_TEST(ExhaustiveIndex, SearchesMatchWhatTheGraphHas)
{
  using GT = TypeParam;
  const bool directed = GT().is_digraph();
  Check build("Index_Graph, the insertions");
  Check arcs("Index_Graph::remove_arc()");
  Check nodes("Index_Graph::remove_node()");
  Check arcs_in("Index_Graph::remove_node() of a node with arcs in");

  for_each_spec(domain(4, 3), directed, [&] (const Spec & s)
    {
      {
        build.run();
        Indexed<GT> x(s);
        // A second arc between the same ends is the one rejected
        std::set<std::pair<int, int>> seen;
        bool ok = true;
        for (size_t i = 0; i < s.arcs.size(); ++i)
          {
            const bool repeated
              = not seen.insert(key(s.arcs[i][0], s.arcs[i][1], directed)).second;
            ok = ok and repeated == (x.rejected.count(int(i)) > 0);
          }
        std::set<int> all;
        for (int v = 0; v < s.n; ++v)
          all.insert(v);
        if (not ok)
          build.fail(s, "it takes a repeated pair of ends, or rejects a new one");
        else if (auto e = index_error(x, s, all, x.arcs, true); not e.empty())
          build.fail(s, e);
      }

      // Each arc that went in, removed
      for (size_t i = 0; i < s.arcs.size(); ++i)
        {
          Indexed<GT> x(s);
          if (not x.arcs.count(int(i)))
            continue;
          arcs.run();
          auto left = x.arcs;
          x.idx.remove_arc(left[int(i)]);
          left.erase(int(i));
          std::set<int> all;
          for (int v = 0; v < s.n; ++v)
            all.insert(v);
          if (auto e = index_error(x, s, all, left, true); not e.empty())
            arcs.fail(s, "without the arc " + std::to_string(i) + ": " + e);
        }

      // Each node removed, with its arcs
      for (int v = 0; v < s.n; ++v)
        {
          Indexed<GT> x(s);
          auto left = x.arcs;
          bool in_from_others = false;
          for (auto it = left.begin(); it != left.end(); )
            {
              const auto & a = s.arcs[size_t(it->first)];
              in_from_others = in_from_others or (a[1] == v and a[0] != v);
              it = a[0] == v or a[1] == v ? left.erase(it) : std::next(it);
            }
          Check & check = in_from_others ? arcs_in : nodes;
          check.run();
          x.idx.remove_node(x.nodes[size_t(v)]);
          std::set<int> rest;
          for (int y = 0; y < s.n; ++y)
            if (y != v)
              rest.insert(y);
          // A search would read the arcs that the index kept and the graph
          // freed: only the sizes, if the sizes are wrong
          if (auto e = index_error(x, s, rest, left, false); not e.empty())
            check.fail(s, "without the node " + std::to_string(v) + ": " + e);
          else if (auto e2 = index_error(x, s, rest, left, true); not e2.empty())
            check.fail(s, "without the node " + std::to_string(v) + ": " + e2);
        }
    });

  build.expect();
  arcs.expect();
  nodes.expect();
  arcs_in.expect();
}

// A second node with an info that the index has was in the graph and not in
// the index, and its removal took the first one out of the index
TYPED_TEST(ExhaustiveIndex, ARepeatedInfoGivesTheNodeThatIsThere)
{
  using GT = TypeParam;
  GT g;
  Index_Graph<GT> idx(g);
  auto * p = idx.insert_node(42);
  auto * q = idx.insert_node(7);
  auto * a = idx.insert_arc(p, q, 1);

  EXPECT_EQ(idx.insert_node(42), p);
  EXPECT_EQ(idx.insert_node(7), q);
  EXPECT_EQ(g.get_num_nodes(), 2u);
  EXPECT_EQ(idx.get_num_nodes(), 2u);
  EXPECT_EQ(idx.search_node(42), p);
  EXPECT_EQ(idx.search_arc(p, q), a);

  idx.remove_node(p);
  EXPECT_EQ(idx.search_node(42), nullptr);
  EXPECT_EQ(idx.search_node(7), q);
  EXPECT_EQ(g.get_num_nodes(), 1u);
  EXPECT_EQ(g.get_num_arcs(), 0u);
  EXPECT_EQ(idx.get_num_arcs(), 0u);
}

// The graph can get, apart from the index, a node with the info of another
// that the index has: it is not the one of the index, whose removal it was
TYPED_TEST(ExhaustiveIndex, ANodeThatTheIndexDoesNotHaveIsNotRemoved)
{
  using GT = TypeParam;
  GT g;
  Index_Graph<GT> idx(g);
  auto * p = idx.insert_node(42);
  auto * other = g.insert_node(42);
  g.insert_arc(p, other, 1);

  EXPECT_THROW(idx.remove_node(other), std::domain_error);
  EXPECT_EQ(idx.search_node(42), p);
  EXPECT_EQ(g.get_num_nodes(), 2u);
  EXPECT_EQ(g.get_num_arcs(), 1u);

  IndexNode<GT> nodes(g);
  auto * kept = nodes.search(42);
  auto * lost = kept == p ? other : p;
  EXPECT_EQ(nodes.insert(lost), kept);
  EXPECT_THROW(nodes.remove_from_graph(lost), std::domain_error);
  nodes.remove(lost);
  EXPECT_EQ(nodes.search(42), kept);
  EXPECT_EQ(nodes.size(), 1u);
}

// A node with the key of one of the index was taken for it as the end of an
// arc, which then joined two graphs
TYPED_TEST(ExhaustiveIndex, AnArcTakesOnlyNodesOfTheIndex)
{
  using GT = TypeParam;
  GT g, h;
  Index_Graph<GT> idx(g), of_h(h);
  auto * p = idx.insert_node(42);
  auto * q = idx.insert_node(7);
  auto * foreign = of_h.insert_node(42);
  auto * apart = g.insert_node(42); // of the graph, but not of the index
  for (auto * end : {foreign, apart})
    {
      EXPECT_THROW(idx.insert_arc(end, q, 1), std::domain_error);
      EXPECT_THROW(idx.insert_arc(q, end, 1), std::domain_error);
      EXPECT_THROW(idx.insert_arc(end, end, 1), std::domain_error);
    }
  EXPECT_EQ(g.get_num_arcs(), 0u);
  EXPECT_EQ(h.get_num_arcs(), 0u);
  EXPECT_EQ(h.get_num_arcs(foreign), 0u);
  EXPECT_EQ(idx.get_num_arcs(), 0u);

  auto * a = idx.insert_arc(p, q, 1);
  EXPECT_EQ(idx.search_arc(p, q), a);
}

// A null node is not in the index. The search of one in an empty index gives
// null too, which was taken for a node that the index had
TYPED_TEST(ExhaustiveIndex, ANullNodeIsNotInTheIndex)
{
  using GT = TypeParam;
  typename GT::Node * const null = nullptr;
  for (int n : {0, 1, 2})
    {
      GT g;
      Index_Graph<GT> idx(g);
      Aleph::Array<typename GT::Node *> p;
      for (int i = 0; i < n; ++i)
        p.append(idx.insert_node(i));
      EXPECT_THROW(idx.insert_arc(null, null, 1), std::domain_error) << n;
      for (size_t i = 0; i < p.size(); ++i)
        {
          EXPECT_THROW(idx.insert_arc(p(i), null, 1), std::domain_error) << n << ' ' << i;
          EXPECT_THROW(idx.insert_arc(null, p(i), 1), std::domain_error) << n << ' ' << i;
        }
      EXPECT_THROW(idx.remove_node(null), std::domain_error) << n;
      EXPECT_EQ(idx.get_num_nodes(), size_t(n));
      EXPECT_EQ(idx.get_num_arcs(), 0u) << n;

      IndexNode<GT> nodes(g);
      EXPECT_THROW(nodes.remove_from_graph(null), std::domain_error) << n;
      nodes.remove(null);
      EXPECT_EQ(nodes.size(), size_t(n));
      EXPECT_EQ(g.get_num_nodes(), size_t(n));
      EXPECT_EQ(g.get_num_arcs(), 0u) << n;
    }
}

namespace
{
  /// An arc of a graph with infos: the numbers of its ends, and its info
  using Labeled_Arc = std::array<int, 3>;

  /// A graph with infos, and what are_equal() has to compare of it
  template <class GT>
  struct Labeled
  {
    GT g;                  ///< the graph
    std::string nodes;     ///< the infos of its nodes, in order
    std::string arcs;      ///< its arcs, by the infos of their ends and theirs, in order
    size_t num_arcs;       ///< how many arcs it has
    bool repeated = false; ///< whether two nodes have the same info

    /// The graph with a node for each info of `node`, and the arcs of `arc`
    Labeled(const Array<int> & node, const Array<Labeled_Arc> & arc) : num_arcs(arc.size())
    {
      Array<typename GT::Node *> p;
      for (size_t i = 0; i < node.size(); ++i)
        p.append(g.insert_node(node(i)));
      Array<int> infos = node;
      in_place_sort(infos);
      for (size_t i = 0; i < infos.size(); ++i)
        {
          nodes += std::to_string(infos(i)) + ' ';
          repeated = repeated or (i > 0 and infos(i - 1) == infos(i));
        }

      Array<int> codes; // src, tgt and info, a digit each
      for (size_t i = 0; i < arc.size(); ++i)
        {
          const Labeled_Arc & a = arc(i);
          g.insert_arc(p(size_t(a[0])), p(size_t(a[1])), a[2]);
          int src = node(size_t(a[0])), tgt = node(size_t(a[1]));
          if (not g.is_digraph() and tgt < src)
            std::swap(src, tgt);
          codes.append(100 * src + 10 * tgt + a[2]);
        }
      in_place_sort(codes);
      for (size_t i = 0; i < codes.size(); ++i)
        arcs += std::to_string(codes(i)) + ' ';
    }

    Labeled(const Labeled &) = delete;
    Labeled & operator = (const Labeled &) = delete;

    /// The graph as text
    [[nodiscard]] std::string str() const { return "nodes " + nodes + ", arcs " + arcs; }
  };

  /// Calls f(node, arc) with the infos of the nodes and with the arcs of
  /// every graph of n nodes, whose infos are less than node_infos, and of up
  /// to max_arcs arcs, whose infos are less than arc_infos
  template <class F>
  void for_each_labeled(int n, int node_infos, int max_arcs, int arc_infos, F && f)
  {
    int all_nodes = 1;
    for (int i = 0; i < n; ++i)
      all_nodes *= node_infos;
    const int one_arc = n * n * arc_infos;
    for (int x = 0; x < all_nodes; ++x)
      {
        Array<int> node;
        for (int i = 0, rest = x; i < n; ++i, rest /= node_infos)
          node.append(rest % node_infos);
        for (int m = 0, all_arcs = 1; m <= max_arcs; ++m, all_arcs *= one_arc)
          for (int y = 0; y < all_arcs; ++y)
            {
              Array<Labeled_Arc> arc;
              for (int i = 0, rest = y; i < m; ++i, rest /= one_arc)
                {
                  const int c = rest % one_arc;
                  arc.append(Labeled_Arc{c % n, c / n % n, c / (n * n)});
                }
              f(node, arc);
            }
      }
  }

  /// What are_equal() says of two graphs, as text
  template <class GT>
  std::string equality(const GT & g1, const GT & g2)
  {
    try
      {
        return are_equal(g1, g2) ? "equal" : "different";
      }
    catch (const std::domain_error &)
      {
        return "domain_error";
      }
  }

  /// What it has to say of two graphs that are not the same one
  template <class GT>
  std::string wanted(const Labeled<GT> & x, const Labeled<GT> & y)
  {
    if (x.nodes != y.nodes or x.num_arcs != y.num_arcs)
      return "different";
    if (x.repeated)
      return "domain_error";
    return x.arcs == y.arcs ? "equal" : "different";
  }
}

// are_equal() found equal the nodes 1 and 1 to 1 and 2, and not 1 and 2 to 1
// and 1, and different a graph with two parallel arcs from its copy
TYPED_TEST(ExhaustiveIndex, EqualityIsThatOfTheInfosInBothOrders)
{
  using GT = TypeParam;
  Array<std::unique_ptr<Labeled<GT>>> all;
  Check pairs("are_equal(), every two graphs");
  Check copies("are_equal(), a graph and a copy in the reverse order");
  Check itself("are_equal(), a graph and itself");

  auto add = [&] (const Array<int> & node, const Array<Labeled_Arc> & arc)
    {
      if (arc.size() == 2 and arc(1) < arc(0))
        return; // the other order of the arcs is that of the copy
      all.append(std::make_unique<Labeled<GT>>(node, arc));
      const Labeled<GT> & x = *all(all.size() - 1);

      itself.run();
      if (const auto got = equality(x.g, x.g); got != "equal")
        itself.fail(Spec(), x.str() + ": " + got);

      Array<int> back_nodes;
      for (size_t i = node.size(); i > 0; --i)
        back_nodes.append(node(i - 1));
      Array<Labeled_Arc> back_arcs;
      const int last = int(node.size()) - 1;
      for (size_t i = arc.size(); i > 0; --i)
        back_arcs.append(Labeled_Arc{last - arc(i - 1)[0], last - arc(i - 1)[1], arc(i - 1)[2]});
      const Labeled<GT> back(back_nodes, back_arcs);
      copies.run();
      if (const auto got = equality(x.g, back.g); got != (x.repeated ? "domain_error" : "equal"))
        copies.fail(Spec(), x.str() + ": " + got);
    };
  for_each_labeled(0, 1, 0, 1, add);
  for_each_labeled(1, 2, 2, 2, add);
  for_each_labeled(2, 2, 2, 2, add);
  for_each_labeled(3, 3, 1, 1, add);

  for (size_t i = 0; i < all.size(); ++i)
    for (size_t j = 0; j < all.size(); ++j)
      if (i != j)
        {
          pairs.run();
          const auto got = equality(all(i)->g, all(j)->g), want = wanted(*all(i), *all(j));
          if (got != want)
            pairs.fail(Spec(), all(i)->str() + " and " + all(j)->str() + ": " + got + ", not " + want);
        }

  pairs.expect();
  copies.expect();
  itself.expect();
}

// Each node is looked for among those in order, by halves: of nine, the end
// of an arc is the one that it is, and no other
TYPED_TEST(ExhaustiveIndex, EqualityFindsEachNodeAmongMany)
{
  using GT = TypeParam;
  constexpr int n = 9;
  Array<int> infos, back;
  for (int i = 0; i < n; ++i)
    {
      infos.append(i);
      back.append(n - 1 - i);
    }
  for (int i = 0; i < n; ++i)
    for (int j = 0; j < n; ++j)
      {
        Array<Labeled_Arc> to_i, to_j;
        to_i.append(Labeled_Arc{4, i, 0});
        to_j.append(Labeled_Arc{4, n - 1 - j, 0}); // to j: these nodes go backwards
        const Labeled<GT> x(infos, to_i), y(back, to_j);
        EXPECT_EQ(equality(x.g, y.g), i == j ? "equal" : "different") << i << ' ' << j;
      }
}

// It mapped the nodes of one graph to those of the other through their cookies
TYPED_TEST(ExhaustiveIndex, EqualityLeavesTheCookies)
{
  using GT = TypeParam;
  Spec s;
  s.n = 3;
  s.arcs = {{0, 1}, {0, 1}, {1, 2}, {2, 2}};
  Built<GT> x(s), y(s);
  int mark = 0;
  for (Built<GT> * b : {&x, &y})
    for (auto * p : b->nodes)
      NODE_COOKIE(p) = &mark;

  EXPECT_TRUE(are_equal(x.g, y.g));
  EXPECT_TRUE(are_equal(y.g, x.g));
  for (Built<GT> * b : {&x, &y})
    for (auto * p : b->nodes)
      EXPECT_EQ(NODE_COOKIE(p), static_cast<void *>(&mark));
}
