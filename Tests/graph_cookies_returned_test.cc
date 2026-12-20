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
 * @file graph_cookies_returned_test.cc
 * @brief An algorithm that only works with the cookies gives them back.
 *
 * The connectivities and the minimum cut of tpl_kgraph.H, Karger_Min_Cut,
 * the two bipartite matchings of tpl_bipartite.H and the canceling of
 * cycles of tpl_netcost.H keep in the cookies of the graph that they are
 * given what they need while they work: the image of each node in a
 * network or in a graph of their own, or the arc that matches it. Some of
 * them left the cookies in nullptr, also those that were there before the
 * call, and others left them pointing to the network or the graph that
 * they had just destroyed.
 *
 * On exit, by return or by exception, each node and each arc has the
 * cookie that it had on entry. The tests take a snapshot of the cookies
 * before each call and compare it with the cookies after it:
 *
 * - on every multigraph of up to 4 nodes and 4 arcs, with loops and
 *   parallel arcs, on each kind of graph that is not directed, with each
 *   way of calling each algorithm and with the cookies in each state: in
 *   nullptr, with the address of something out of the graph, with that of
 *   their own node or arc, and with the mapping that copy_graph() leaves.
 *   The four calls go on the same graph, and give the same result;
 * - on every digraph of up to 3 nodes and 3 arcs, which the
 *   connectivities reject and Karger_Min_Cut takes;
 * - on a graph for each exit of each algorithm, and on some larger ones,
 *   with what each algorithm gives there, and with their arcs inserted as
 *   written, from their other end and in the reverse order;
 * - with the filter of the arcs throwing at each one of its calls, and
 *   with each allocation failing;
 * - on networks that take the canceling of cycles through each of its
 *   exits, with each algorithm of maximum flow, with one of a user that
 *   writes in every cookie of the network, and with each allocation of
 *   the maximum flow failing.
 *
 * The algorithms that gave the cookies back before go through the same
 * check: the colorings of Graph_Coloring.H, the matchings of Blossom.H and
 * of Blossom_Weighted.H, the K shortest paths, and the maximum flows of
 * Dinic and of HLPP. Those that still reset the cookies, as a traversal
 * does, are a list in two tests, which only gets shorter: the bipartitions
 * of tpl_bipartite.H alone, and the maximum flows of tpl_net.H alone.
 *
 * The matchings work with the cookies of the nodes alone, and reset the
 * rest of the data of the nodes and of the arcs, the control bits, the
 * states and the counters, as the bipartition that they called before
 * did: a test sets that data before each call, and looks at it after.
 *
 * What the tests leave out, since something else fails there first:
 *
 * - vertex_connectivity() with loops or parallel arcs, with which it
 *   counts badly, throws and loses memory, and with an allocation that
 *   fails, with which it loses the arcs that it has out of its network;
 * - the matching of the flow on a digraph, where it reads a null pointer
 *   on some;
 * - the canceling of cycles with an allocation of the search of a cycle
 *   failing: Bellman_Ford deletes then what the cookies of the residual
 *   network point to, which is not its own: a node of the network of the
 *   caller, or what the maximum flow left in the cookie of one.
 */

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <limits>
#include <new>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <tuple>
#include <utility>

#include <gtest/gtest.h>

#include <tpl_array.H>
#include <htlist.H>
#include <tpl_graph.H>
#include <tpl_kgraph.H>
#include <Karger.H>
#include <tpl_bipartite.H>
#include <tpl_maxflow.H>
#include <tpl_netcost.H>
#include <Blossom.H>
#include <Blossom_Weighted.H>
#include <Graph_Coloring.H>
#include <K_Shortest_Paths.H>

#include "allocation_failure.H"
#include "graph_filter_catalog.H"
#include "graph_harness.H"

using namespace Aleph;
using namespace graph_harness;

namespace
{
  // ===========================================================================
  // The cookies before an algorithm, and whether it gave them back
  // ===========================================================================

  /// What the cookies of a graph have before an algorithm
  enum class Before
  {
    null,   ///< nothing
    marks,  ///< each one, the address of something of its own, out of the graph
    self,   ///< each node and each arc, its own address
    mapped  ///< the nodes and the arcs of a copy, as copy_graph() maps them
  };

  /// The states of the cookies of a graph, and those of a network, which
  /// copy_graph() does not copy
  constexpr Before Every_Before[] = {Before::null, Before::marks, Before::self, Before::mapped};
  constexpr Before Every_Before_Of_A_Net[] = {Before::null, Before::marks, Before::self};

  const char * name_of(const Before before) noexcept
  {
    switch (before)
      {
      case Before::null: return "in nullptr";
      case Before::marks: return "with marks";
      case Before::self: return "toward their own item";
      case Before::mapped: return "mapped to a copy";
      }
    return "?";
  }

  /// The cookies of the nodes and of the arcs of a graph, in its order
  template <class GT>
  struct Cookies
  {
    Array<void *> nodes;
    Array<void *> arcs;

    explicit Cookies(const GT & g)
    {
      for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne())
        nodes.append(NODE_COOKIE(it.get_curr()));
      for (typename GT::Arc_Iterator it(g); it.has_curr(); it.next_ne())
        arcs.append(ARC_COOKIE(it.get_curr()));
    }

    /// What g has now that these cookies do not say; empty if nothing
    [[nodiscard]] std::string differ_from(const GT & g) const
    {
      std::ostringstream s;
      size_t i = 0;
      for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne(), ++i)
        if (i >= nodes.size() or NODE_COOKIE(it.get_curr()) != nodes(i))
          {
            s << "the node " << i << " of " << nodes.size() << " had the cookie "
              << (i < nodes.size() ? nodes(i) : nullptr) << " and has " << NODE_COOKIE(it.get_curr());
            return s.str();
          }
      if (i != nodes.size())
        return "the graph lost nodes";

      size_t j = 0;
      for (typename GT::Arc_Iterator it(g); it.has_curr(); it.next_ne(), ++j)
        if (j >= arcs.size() or ARC_COOKIE(it.get_curr()) != arcs(j))
          {
            s << "the arc " << j << " of " << arcs.size() << " had the cookie "
              << (j < arcs.size() ? arcs(j) : nullptr) << " and has " << ARC_COOKIE(it.get_curr());
            return s.str();
          }
      return j == arcs.size() ? "" : "the graph lost arcs";
    }
  };

  /// Puts in the cookies of g what before says, but for Before::mapped;
  /// the marks have to live as long as the cookies are looked at
  template <class GT>
  void set_cookies(GT & g, const Before before, Array<char> & marks)
  {
    g.reset_cookie_nodes();
    g.reset_cookie_arcs();
    if (before == Before::null)
      return;

    marks = Array<char>::create(g.get_num_nodes() + g.get_num_arcs() + 1);
    size_t i = 0;
    for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne())
      NODE_COOKIE(it.get_curr()) = before == Before::self ? static_cast<void *>(it.get_curr()) : &marks(i++);
    for (typename GT::Arc_Iterator it(g); it.has_curr(); it.next_ne())
      ARC_COOKIE(it.get_curr()) = before == Before::self ? static_cast<void *>(it.get_curr()) : &marks(i++);
  }

  /// The cookies of a graph as before says, with what they point to
  template <class GT>
  struct Prior
  {
    Array<char> marks;
    GT copy;

    Prior(GT & g, const Before before)
    {
      if (before != Before::mapped)
        {
          set_cookies(g, before, marks);
          return;
        }
      g.reset_cookie_nodes();
      g.reset_cookie_arcs();
      copy_graph(copy, g, true);
    }

    Prior(const Prior &) = delete;
    Prior & operator = (const Prior &) = delete;
  };

  /// The failures of a property: how many, and the first ones as text
  struct Failures
  {
    size_t runs = 0;
    size_t count = 0;
    std::string first;

    void add(const std::string & what)
    {
      if (count++ < failures_shown())
        first += "\n  " + what;
    }
  };

  // ===========================================================================
  // The ways of calling the algorithms of a graph
  // ===========================================================================

  /// The numbers of the nodes, or of the arcs, of a container, as a set
  template <class Container>
  [[nodiscard]] unsigned long long set_of(const Container & c)
  {
    unsigned long long set = 0;
    c.for_each([&set] (auto * item) { set |= 1ULL << item->get_info(); });
    return set;
  }

  /// A result as text: a number, and the sets of a cut or of a matching
  template <class Number>
  [[nodiscard]] std::string text_of(const Number k, const unsigned long long a = 0,
                                    const unsigned long long b = 0, const unsigned long long c = 0)
  {
    std::ostringstream s;
    s << k << ' ' << a << ' ' << b << ' ' << c;
    return s.str();
  }

  /// The number that a result begins with
  [[nodiscard]] std::string number_of(const std::string & result)
  {
    return result.substr(0, result.find(' '));
  }

  /// One way of calling an algorithm: run(g) calls it on g and gives its
  /// result as text
  template <class GT>
  struct Call
  {
    std::string name;
    std::function<std::string(GT &)> run;
    bool simple_only = false;  ///< only on graphs without loops or parallel arcs
    bool loses_memory = false; ///< if an allocation of it fails
    bool no_digraph = false;   ///< it does not take every digraph
    bool matching = false;     ///< it is a matching
    Failures kept;             ///< the cookies are not those of before
    Failures same;             ///< the result is not that of the cookies in nullptr
  };

  /// The seed of the cuts of Karger
  constexpr unsigned long Karger_Seed = 735;

  /// The ways of calling the algorithms that give the cookies back, with
  /// the filter sa; those of Karger that take a number of iterations, with
  /// iterations
  template <class GT, class SA>
  DynList<Call<GT>> calls(const SA & sa, const size_t iterations)
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    DynList<Call<GT>> r;
    // vertex_connectivity() counts badly, throws and loses memory with
    // loops or parallel arcs, and loses the arcs that it has out of its
    // network when an allocation fails
    auto add = [&r] (const char * name, std::function<std::string(GT &)> run, const bool vertex = false)
      {
        Call<GT> c;
        c.name = name;
        c.run = std::move(run);
        c.simple_only = c.loses_memory = vertex;
        r.append(std::move(c));
      };

    add("edge_connectivity()", [sa] (GT & g)
      {
        return text_of(edge_connectivity<GT, Random_Preflow_Maximum_Flow, SA>(g, sa));
      });
    add("compute_min_cut()", [sa] (GT & g)
      {
        DynSetTree<Node *> l, r;
        DynDlist<Arc *> cut;
        const auto k = compute_min_cut<GT, Heap_Preflow_Maximum_Flow, SA>(g, l, r, cut, sa);
        return text_of(k, set_of(l), set_of(r), set_of(cut));
      });
    add("Compute_Min_Cut", [sa] (GT & g)
      {
        DynSetTree<Node *> l, r;
        DynDlist<Arc *> cut;
        const auto k = Compute_Min_Cut<GT, Ford_Fulkerson_Maximum_Flow, SA>(sa)(g, l, r, cut);
        return text_of(k, set_of(l), set_of(r), set_of(cut));
      });
    add("vertex_connectivity()", [sa] (GT & g)
      {
        return text_of(vertex_connectivity<GT, Random_Preflow_Maximum_Flow, SA>(g, sa));
      }, true);

    add("Karger_Min_Cut::operator()", [sa] (GT & g)
      {
        Karger_Min_Cut<GT, SA> karger(Karger_Seed, sa);
        DynList<Node *> vs, vt;
        DynList<Arc *> cut;
        const auto k = karger(g, vs, vt, cut);
        return text_of(k, set_of(vs), set_of(vt), set_of(cut));
      });
    add("Karger_Min_Cut::operator(), with a number of iterations", [sa, iterations] (GT & g)
      {
        Karger_Min_Cut<GT, SA> karger(Karger_Seed, sa);
        DynList<Node *> vs, vt;
        DynList<Arc *> cut;
        const auto k = karger(g, vs, vt, cut, iterations);
        return text_of(k, set_of(vs), set_of(vt), set_of(cut));
      });
    add("Karger_Min_Cut::operator(), with no iterations", [sa] (GT & g)
      {
        Karger_Min_Cut<GT, SA> karger(Karger_Seed, sa);
        DynList<Node *> vs, vt;
        DynList<Arc *> cut;
        const auto k = karger(g, vs, vt, cut, 0);
        return text_of(k == std::numeric_limits<size_t>::max() ? 0 : k, set_of(vs), set_of(vt), set_of(cut));
      });
    add("Karger_Min_Cut::fast()", [sa] (GT & g)
      {
        Karger_Min_Cut<GT, SA> karger(Karger_Seed, sa);
        DynList<Node *> vs, vt;
        DynList<Arc *> cut;
        const auto k = karger.fast(g, vs, vt, cut);
        return text_of(k, set_of(vs), set_of(vt), set_of(cut));
      });
    add("Karger_Min_Cut::fast(), with a number of iterations", [sa, iterations] (GT & g)
      {
        Karger_Min_Cut<GT, SA> karger(Karger_Seed, sa);
        DynList<Node *> vs, vt;
        DynList<Arc *> cut;
        const auto k = karger.fast(g, vs, vt, cut, iterations);
        return text_of(k, set_of(vs), set_of(vt), set_of(cut));
      });
    add("Karger_Min_Cut::compute_min_cut_size()", [sa] (GT & g)
      {
        return text_of(Karger_Min_Cut<GT, SA>(Karger_Seed, sa).compute_min_cut_size(g));
      });
    add("Karger_Min_Cut::compute_min_cut_size(), with a number of iterations", [sa, iterations] (GT & g)
      {
        return text_of(Karger_Min_Cut<GT, SA>(Karger_Seed, sa).compute_min_cut_size(g, iterations));
      });

    // Whether a matching takes a digraph is not said: that of the flow reads
    // a null pointer on some, and that of Hopcroft and Karp ends on all
    const size_t num_not_matchings = r.size();
    add("compute_maximum_cardinality_bipartite_matching()", [sa] (GT & g)
      {
        DynDlist<Arc *> matching;
        compute_maximum_cardinality_bipartite_matching<GT, Ford_Fulkerson_Maximum_Flow, SA>(g, matching, sa);
        return text_of(matching.size(), set_of(matching));
      });
    add("Compute_Maximum_Cardinality_Bipartite_Matching", [sa] (GT & g)
      {
        DynDlist<Arc *> matching;
        Compute_Maximum_Cardinality_Bipartite_Matching<GT, Dinic_Maximum_Flow, SA> match(sa);
        match(g, matching);
        return text_of(matching.size());
      });
    add("hopcroft_karp_matching()", [sa] (GT & g)
      {
        DynDlist<Arc *> matching;
        hopcroft_karp_matching<GT, SA>(g, matching, sa);
        return text_of(matching.size(), set_of(matching));
      });
    add("Hopcroft_Karp_Matching", [sa] (GT & g)
      {
        DynDlist<Arc *> matching;
        Hopcroft_Karp_Matching<GT, SA> match(sa);
        match(g, matching);
        return text_of(matching.size(), set_of(matching));
      });
    size_t i = 0;
    for (auto it = r.get_it(); it.has_curr(); it.next_ne(), ++i)
      {
        Call<GT> & c = it.get_curr();
        c.matching = i >= num_not_matchings;
        c.no_digraph = c.matching and (c.name.find("opcroft") == std::string::npos);
      }
    return r;
  }

  /// The call of Edge_Connectivity, which takes no filter
  template <class GT>
  Call<GT> call_of_edge_connectivity()
  {
    Call<GT> c;
    c.name = "Edge_Connectivity";
    c.run = [] (GT & g) { return text_of(Edge_Connectivity<GT>()(g)); };
    return c;
  }

  /// The ways of calling the algorithms that gave the cookies back before
  /// the rest did: the colorings, the matchings of Blossom and the K
  /// shortest paths, from the first node to the last one
  template <class GT, class SA>
  DynList<Call<GT>> calls_that_gave_them_back(const SA & sa)
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    DynList<Call<GT>> r;
    auto add = [&r] (const char * name, std::function<std::string(GT &)> run)
      {
        Call<GT> c;
        c.name = name;
        c.run = std::move(run);
        r.append(std::move(c));
      };

    add("greedy_coloring()", [sa] (GT & g)
      {
        DynMapTree<Node *, size_t> colors;
        return text_of(greedy_coloring<GT, SA>(g, colors, sa));
      });
    add("welsh_powell_coloring()", [sa] (GT & g)
      {
        DynMapTree<Node *, size_t> colors;
        return text_of(welsh_powell_coloring<GT, SA>(g, colors, sa));
      });
    add("dsatur_coloring()", [sa] (GT & g)
      {
        DynMapTree<Node *, size_t> colors;
        return text_of(dsatur_coloring<GT, SA>(g, colors, sa));
      });
    add("chromatic_number()", [sa] (GT & g)
      {
        DynMapTree<Node *, size_t> colors;
        return text_of(chromatic_number<GT, SA>(g, colors, sa));
      });
    add("blossom_maximum_cardinality_matching()", [sa] (GT & g)
      {
        DynDlist<Arc *> matching;
        const size_t size = blossom_maximum_cardinality_matching<GT, SA>(g, matching, sa);
        return text_of(size, set_of(matching));
      });
    add("blossom_maximum_weight_matching()", [sa] (GT & g)
      {
        DynDlist<Arc *> matching;
        const auto result = blossom_maximum_weight_matching<GT, Dft_Dist<GT>, SA>(g, matching, Dft_Dist<GT>(), sa);
        return text_of(result.total_weight, set_of(matching));
      });
    add("yen_k_shortest_paths()", [sa] (GT & g)
      {
        if (g.get_num_nodes() == 0)
          return std::string("no nodes");
        Node * first = nullptr, * last = nullptr;
        for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne())
          {
            first = first == nullptr ? it.get_curr() : first;
            last = it.get_curr();
          }
        const auto paths = yen_k_shortest_paths<GT, Dft_Dist<GT>, SA>(g, first, last, 3, Dft_Dist<GT>(), sa);
        long long cost = 0;
        paths.for_each([&cost] (const auto & item) { cost += item.total_cost; });
        return text_of(paths.size(), static_cast<unsigned long long>(cost));
      });
    add("eppstein_k_shortest_paths()", [sa] (GT & g)
      {
        if (g.get_num_nodes() == 0)
          return std::string("no nodes");
        Node * first = nullptr, * last = nullptr;
        for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne())
          {
            first = first == nullptr ? it.get_curr() : first;
            last = it.get_curr();
          }
        const auto paths = eppstein_k_shortest_paths<GT, Dft_Dist<GT>, SA>(g, first, last, 3, Dft_Dist<GT>(), sa);
        long long cost = 0;
        paths.for_each([&cost] (const auto & item) { cost += item.total_cost; });
        return text_of(paths.size(), static_cast<unsigned long long>(cost));
      });
    return r;
  }

  /// Whether s has neither loops nor parallel arcs
  [[nodiscard]] bool is_simple(const Spec & s)
  {
    for (size_t i = 0; i < s.arcs.size(); ++i)
      {
        if (s.arcs[i][0] == s.arcs[i][1])
          return false;
        for (size_t j = 0; j < i; ++j)
          if ((s.arcs[i][0] == s.arcs[j][0] and s.arcs[i][1] == s.arcs[j][1])
              or (s.arcs[i][0] == s.arcs[j][1] and s.arcs[i][1] == s.arcs[j][0]))
            return false;
      }
    return true;
  }

  /// Runs c on g, and gives its result, or domain_error if it throws it
  template <class GT>
  [[nodiscard]] std::string result_of(Call<GT> & c, GT & g)
  {
    try
      {
        return c.run(g);
      }
    catch (const std::domain_error &)
      {
        return "domain_error";
      }
  }

  /// Calls c on b.g, the graph of s, with its cookies in each state, and
  /// counts in c the calls that do not give them back, and those whose
  /// result is not that of the first call. seen is what c sees of s
  /// through its filter
  template <class GT>
  void check_call(Call<GT> & c, Built<GT> & b, const Spec & s, const Spec & seen)
  {
    if (c.simple_only and not is_simple(seen))
      return;

    std::string first;
    for (const Before before : Every_Before)
      {
        ++c.kept.runs;
        ++c.same.runs;
        const Prior<GT> prior(b.g, before);
        const Cookies<GT> was(b.g);
        const std::string got = result_of(c, b.g);
        if (const auto e = was.differ_from(b.g); not e.empty())
          c.kept.add(s.str() + ", cookies " + name_of(before) + ": " + e);
        if (before == Before::null)
          first = got;
        else if (got != first)
          c.same.add(s.str() + ", cookies " + name_of(before) + ": it gives " + got + ", and with them in nullptr "
                     + first);
      }
  }

  /// As check_call(), for a call that sees every arc of s
  template <class GT>
  void check_call(Call<GT> & c, Built<GT> & b, const Spec & s)
  {
    check_call(c, b, s, s);
  }

  /// Expects no failure of c
  template <class GT>
  void expect_none(const Call<GT> & c)
  {
    EXPECT_GT(c.kept.runs, 0U) << c.name << " was not called";
    EXPECT_EQ(c.kept.count, 0U) << c.name << " does not give back the cookies in " << c.kept.count << " of "
                                << c.kept.runs << " calls:" << c.kept.first;
    EXPECT_EQ(c.same.count, 0U) << c.name << " depends on the cookies that it finds in " << c.same.count << " of "
                                << c.same.runs << " calls:" << c.same.first;
  }

  /// A graph by its name, for the tests of a few graphs
  struct Named
  {
    const char * name;
    Spec spec;
  };

  Spec spec_of(const int n, std::initializer_list<std::array<int, 2>> arcs)
  {
    Spec s;
    s.n = n;
    for (const auto & a : arcs)
      s.arcs.push_back(a);
    return s;
  }

  /// The ways of inserting the arcs of a graph that is not directed
  enum class Insertion
  {
    as_written,
    from_the_other_end, ///< each arc, from its target
    in_reverse_order    ///< the last arc first
  };

  constexpr Insertion Every_Insertion[] = {Insertion::as_written, Insertion::from_the_other_end,
                                           Insertion::in_reverse_order};

  /// s with its arcs inserted as how says
  Spec inserted(Spec s, const Insertion how)
  {
    if (how == Insertion::from_the_other_end)
      for (auto & a : s.arcs)
        std::swap(a[0], a[1]);
    else if (how == Insertion::in_reverse_order)
      std::reverse(s.arcs.begin(), s.arcs.end());
    return s;
  }

  /// A graph for each exit of the algorithms, and some larger ones
  DynList<Named> named_graphs()
  {
    DynList<Named> r;
    r.append(Named{"no nodes", spec_of(0, {})});
    r.append(Named{"a node", spec_of(1, {})});
    r.append(Named{"two nodes apart", spec_of(2, {})});
    r.append(Named{"an arc", spec_of(2, {{0, 1}})});
    r.append(Named{"a path of three", spec_of(3, {{0, 1}, {1, 2}})});
    r.append(Named{"an arc and a node apart", spec_of(3, {{0, 1}})});
    r.append(Named{"a triangle", spec_of(3, {{0, 1}, {1, 2}, {2, 0}})});
    r.append(Named{"a square", spec_of(4, {{0, 1}, {1, 2}, {2, 3}, {3, 0}})});
    r.append(Named{"a triangle with a tail", spec_of(4, {{0, 1}, {1, 2}, {2, 0}, {2, 3}})});
    r.append(Named{"K4", spec_of(4, {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}})});
    r.append(Named{"two parallel arcs", spec_of(2, {{0, 1}, {0, 1}})});
    r.append(Named{"a loop", spec_of(1, {{0, 0}})});
    r.append(Named{"K33", spec_of(6, {{0, 3}, {0, 4}, {0, 5}, {1, 3}, {1, 4}, {1, 5}, {2, 3}, {2, 4}, {2, 5}})});
    r.append(Named{"a cube", spec_of(8, {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4},
                                          {0, 4}, {1, 5}, {2, 6}, {3, 7}})});
    r.append(Named{"two triangles and a bridge", spec_of(6, {{0, 1}, {1, 2}, {2, 0}, {3, 4}, {4, 5}, {5, 3}, {2, 3}})});
    return r;
  }

  /// What each named graph gives: the number that each result begins
  /// with, or domain_error; an empty one is not looked at
  struct Expected
  {
    const char * graph;
    const char * edge;      ///< edge_connectivity(), compute_min_cut() and their classes
    const char * vertex;    ///< vertex_connectivity()
    const char * karger;    ///< Karger_Min_Cut, with enough iterations
    const char * matching;  ///< the two matchings
  };

  constexpr Expected Expected_Results[] = {
    {"no nodes", "0", "0", "domain_error", "0"},
    {"a node", "0", "0", "domain_error", "0"},
    {"two nodes apart", "0", "0", "domain_error", "0"},
    {"an arc", "1", "1", "1", "1"},
    {"a path of three", "1", "1", "1", "1"},
    {"an arc and a node apart", "0", "0", "domain_error", "1"},
    {"a triangle", "2", "2", "2", "domain_error"},
    {"a square", "2", "2", "2", "2"},
    {"a triangle with a tail", "1", "1", "1", "domain_error"},
    {"K4", "3", "3", "3", "domain_error"},
    {"two parallel arcs", "2", "", "2", "1"},
    {"a loop", "", "", "domain_error", "domain_error"},
    {"K33", "3", "3", "3", "3"},
    {"a cube", "3", "3", "3", "4"},
    {"two triangles and a bridge", "1", "1", "1", "domain_error"},
  };

  /// What a call has to give on the graph of e; empty if it is not looked at
  [[nodiscard]] std::string expected_of(const Expected & e, const std::string & call)
  {
    if (call.find("Karger") != std::string::npos)
      {
        // Without iterations there is no cut, and a few may miss the minimum
        if (call.find("no iterations") != std::string::npos)
          return std::string(e.karger) == "domain_error" ? e.karger : "0";
        return call.find("with a number") != std::string::npos ? e.karger : "";
      }
    if (call.find("atching") != std::string::npos)
      return e.matching;
    return call.find("vertex") != std::string::npos ? e.vertex : e.edge;
  }
}

// =============================================================================
// Every small multigraph, each way of calling and each state of the cookies
// =============================================================================

template <class GT>
class CookiesReturned : public ::testing::Test
{};

TYPED_TEST_SUITE(CookiesReturned, Undirected_Kinds);

TYPED_TEST(CookiesReturned, EveryCallOnEverySmallGraphGivesBackTheCookies)
{
  using GT = TypeParam;
  auto all = calls<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>(), 5);
  all.append(call_of_edge_connectivity<GT>());

  Domain d;
  d.max_nodes = heavy() ? 5 : 4;
  d.max_arcs = heavy() ? 5 : 4;
  d.directions = false; // the end from which an arc is inserted and the
  d.reversed = false;   // order of the arcs: on the graphs with a name
  const size_t specs = for_each_spec(d, false, [&all] (const Spec & s)
    {
      Built<GT> b(s);
      for (auto it = all.get_it(); it.has_curr(); it.next_ne())
        check_call(it.get_curr(), b, s);
    });
  if (not heavy())
    EXPECT_EQ(specs, 1252U); // 1, 5, 35, 210 and 1001 of 0 to 4 nodes

  for (auto it = all.get_it(); it.has_curr(); it.next_ne())
    expect_none(it.get_curr());
}

// The same with a filter that hides the first arc: other graphs for the
// same nodes, and the hidden arc keeps its cookie too
TYPED_TEST(CookiesReturned, EveryCallWithAFilterGivesBackTheCookies)
{
  using GT = TypeParam;
  using Filter = graph_filters::Hide_Mask<GT>;
  auto all = calls<GT, Filter>(Filter{1UL}, 5);

  Domain d;
  d.max_nodes = 4;
  d.max_arcs = heavy() ? 4 : 3;
  d.directions = false;
  d.reversed = false;
  for_each_spec(d, false, [&all] (const Spec & s)
    {
      if (s.arcs.empty())
        return;
      Spec seen = s; // what the filter shows
      seen.arcs.erase(seen.arcs.begin());
      Built<GT> b(s);
      for (auto it = all.get_it(); it.has_curr(); it.next_ne())
        check_call(it.get_curr(), b, s, seen);
    });

  for (auto it = all.get_it(); it.has_curr(); it.next_ne())
    expect_none(it.get_curr());
}

// A graph for each exit of each algorithm, with what it gives there, and
// some larger graphs: the cut and the search of more than 6 nodes of
// Karger_Min_Cut::fast(), which copies its graph, and a matching of more
// than a phase. Each one, with its arcs inserted as written, from their
// other end and in the reverse order
TYPED_TEST(CookiesReturned, EveryExitOfEveryAlgorithmGivesBackTheCookies)
{
  using GT = TypeParam;
  auto all = calls<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>(), 200);
  all.append(call_of_edge_connectivity<GT>());

  size_t looked_at = 0;
  const auto graphs = named_graphs();
  for (auto g = graphs.get_it(); g.has_curr(); g.next_ne())
    {
      const Named & named = g.get_curr();
      const Expected * expected = nullptr;
      for (const Expected & e : Expected_Results)
        if (std::string(e.graph) == named.name)
          expected = &e;
      ASSERT_NE(expected, nullptr) << named.name;

      for (const Insertion how : Every_Insertion)
        {
          const Spec spec = inserted(named.spec, how);
          Built<GT> b(spec);
          for (auto it = all.get_it(); it.has_curr(); it.next_ne())
            {
              Call<GT> & c = it.get_curr();
              if (c.simple_only and not is_simple(spec))
                continue;
              check_call(c, b, spec);

              const std::string want = expected_of(*expected, c.name);
              if (want.empty())
                continue;
              ++looked_at;
              Array<char> marks;
              set_cookies(b.g, Before::null, marks);
              EXPECT_EQ(number_of(result_of(c, b.g)), want) << c.name << " on " << named.name << ", " << spec.str();
            }
        }
    }
  EXPECT_GT(looked_at, 300U);

  for (auto it = all.get_it(); it.has_curr(); it.next_ne())
    expect_none(it.get_curr());
}

// The algorithms that gave the cookies back before the rest did, on every
// multigraph of up to 4 nodes and 3 arcs: they still do
TYPED_TEST(CookiesReturned, TheAlgorithmsThatGaveThemBackStillDo)
{
  using GT = TypeParam;
  auto all = calls_that_gave_them_back<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>());

  Domain d;
  d.max_nodes = 4;
  d.max_arcs = heavy() ? 4 : 3;
  d.directions = false;
  d.reversed = false;
  for_each_spec(d, false, [&all] (const Spec & s)
    {
      Built<GT> b(s);
      for (auto it = all.get_it(); it.has_curr(); it.next_ne())
        check_call(it.get_curr(), b, s);
    });

  for (auto it = all.get_it(); it.has_curr(); it.next_ne())
    expect_none(it.get_curr());
}

// An exception, of a list that only gets shorter: the bipartition does not
// work with the cookies, and resets them with the rest of the data of the
// nodes and of the arcs, as a traversal does. The matchings do not call
// it: they reset the same but for the cookies of the arcs, and save those
// of the nodes
TYPED_TEST(CookiesReturned, TheBipartitionAloneStillResetsTheCookies)
{
  using GT = TypeParam;
  using Node = typename GT::Node;
  const char * shorter = " gives the cookies back now: take it out of this test, and say so where it is documented";

  for (int which = 0; which < 2; ++which)
    {
      Built<GT> b(spec_of(4, {{0, 1}, {1, 2}, {2, 3}, {3, 0}}));
      const Prior<GT> prior(b.g, Before::marks);
      const Cookies<GT> was(b.g);
      DynDlist<Node *> l, r;
      if (which == 0)
        compute_bipartite(b.g, l, r);
      else
        EXPECT_TRUE(compute_bipartite_all_components(b.g, l, r));
      EXPECT_EQ(l.size(), 2U);
      EXPECT_EQ(r.size(), 2U);
      EXPECT_NE(was.differ_from(b.g), "")
        << (which == 0 ? "compute_bipartite()" : "compute_bipartite_all_components()") << shorter;
      for (auto p : b.nodes)
        EXPECT_EQ(NODE_COOKIE(p), nullptr);
      for (auto a : b.arcs)
        EXPECT_EQ(ARC_COOKIE(a), nullptr);
    }
}

namespace
{
  /// Sets every control bit of bits, and its state
  void scribble(Bit_Fields & bits, const unsigned char state) noexcept
  {
    for (int bit = 0; bit < Num_Bits_Graph; ++bit)
      bits.set_bit(bit, 1);
    bits.set_state(state);
  }

  /// Whether bits has every control bit and the state in zero
  [[nodiscard]] bool is_reset(const Bit_Fields & bits) noexcept
  {
    for (int bit = 0; bit < Num_Bits_Graph; ++bit)
      if (bits.get_bit(bit))
        return false;
    return bits.get_state() == 0;
  }
}

// The rest of the data of the nodes and of the arcs, which a matching does
// not give back: it resets the control bits, the states and the counters,
// as the bipartition that it called before did. What it gives does not
// depend on those that it finds, which may be the colors of an earlier
// bipartition, and it leaves every control bit and every state in zero, and
// in the counters what it leaves on a graph that nobody used
TYPED_TEST(CookiesReturned, AMatchingResetsTheBitsTheStatesAndTheCountersThatItFinds)
{
  using GT = TypeParam;
  auto all = calls<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>(), 2);

  size_t matchings = 0;
  const auto graphs = named_graphs();
  for (auto g = graphs.get_it(); g.has_curr(); g.next_ne())
    for (auto it = all.get_it(); it.has_curr(); it.next_ne())
      {
        Call<GT> & c = it.get_curr();
        if (c.name.find("atching") == std::string::npos)
          continue;
        ++matchings;

        const Named & named = g.get_curr();
        Built<GT> b(named.spec);
        const std::string clean = result_of(c, b.g); // on the graph as it is built
        Array<long> clean_counters; // what it leaves in them there
        for (auto p : b.nodes)
          clean_counters.append(NODE_COUNTER(p));
        for (auto a : b.arcs)
          clean_counters.append(ARC_COUNTER(a));

        for (const int counter : {1, 2, -1}) // the two colors of a bipartition, and another number
          for (const unsigned char state : {Processing, Processed})
            {
              const std::string where = c.name + " on " + named.name + ", with the counters in "
                + std::to_string(counter) + " and the states in " + std::to_string(state);
              for (auto p : b.nodes)
                {
                  scribble(NODE_BITS(p), state);
                  NODE_COUNTER(p) = counter;
                }
              for (auto a : b.arcs)
                {
                  scribble(ARC_BITS(a), state);
                  ARC_COUNTER(a) = counter;
                }
              const Prior<GT> prior(b.g, Before::marks);
              const Cookies<GT> was(b.g);

              EXPECT_EQ(result_of(c, b.g), clean) << where;
              EXPECT_EQ(was.differ_from(b.g), "") << where;
              for (auto p : b.nodes)
                EXPECT_TRUE(is_reset(NODE_BITS(p))) << where << ": the node " << p->get_info();
              for (auto a : b.arcs)
                EXPECT_TRUE(is_reset(ARC_BITS(a))) << where << ": the arc " << a->get_info();
              size_t i = 0;
              for (auto p : b.nodes)
                EXPECT_EQ(NODE_COUNTER(p), clean_counters(i++)) << where << ": the node " << p->get_info();
              for (auto a : b.arcs)
                EXPECT_EQ(ARC_COUNTER(a), clean_counters(i++)) << where << ": the arc " << a->get_info();
            }
      }
  EXPECT_EQ(matchings, 4 * graphs.size());
}

// =============================================================================
// Exits by exception: a filter that throws, and an allocation that fails
// =============================================================================

namespace
{
  /// The graphs of the tests of the exceptions: each algorithm goes to
  /// its end on one of them at least
  DynList<Named> graphs_for_exceptions()
  {
    DynList<Named> r;
    r.append(Named{"a path of three", spec_of(3, {{0, 1}, {1, 2}})});
    r.append(Named{"a triangle", spec_of(3, {{0, 1}, {1, 2}, {2, 0}})});
    r.append(Named{"a square", spec_of(4, {{0, 1}, {1, 2}, {2, 3}, {3, 0}})});
    r.append(Named{"K4", spec_of(4, {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}})});
    return r;
  }

  /// The call number i of a list
  template <class GT>
  [[nodiscard]] Call<GT> & nth(DynList<Call<GT>> & l, size_t i)
  {
    auto it = l.get_it();
    for (; i > 0; --i)
      it.next();
    return it.get_curr();
  }
}

// The filter throws at each one of its calls, in the test of connectivity
// that goes before the cookies are touched and in the work that goes after
TYPED_TEST(CookiesReturned, AFilterThatThrowsAtAnyOfItsCallsLeavesTheCookies)
{
  using GT = TypeParam;
  const size_t num_calls = calls<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>(), 2).size();
  Failures kept;
  size_t thrown = 0;

  const auto graphs = graphs_for_exceptions();
  for (auto g = graphs.get_it(); g.has_curr(); g.next_ne())
    for (size_t i = 0; i < num_calls; ++i)
      for (const Before before : {Before::null, Before::marks})
        {
          const Named & named = g.get_curr();
          auto run = [&] (auto filter, const char *)
            {
              auto all = calls<GT, decltype(filter)>(filter, 2);
              Call<GT> & c = nth(all, i);
              Built<GT> b(named.spec);
              const Prior<GT> prior(b.g, before);
              const Cookies<GT> was(b.g);
              auto look = [&] (const char * exit)
                {
                  ++kept.runs;
                  if (const auto e = was.differ_from(b.g); not e.empty())
                    kept.add(c.name + " on " + named.name + ", cookies " + name_of(before) + ", " + exit + ": " + e);
                };
              try
                {
                  (void) result_of(c, b.g);
                }
              catch (const graph_filters::Thrown_By_Filter &)
                {
                  ++thrown;
                  look("the filter threw");
                  throw;
                }
              look("it returned");
            };
          with_each_throw(run, graph_filters::make_capturing_lambda<GT>(0), "Capturing_Lambda");
        }

  EXPECT_GT(thrown, 1000U);
  EXPECT_EQ(kept.count, 0U) << kept.count << " of " << kept.runs << " calls do not give back the cookies:"
                            << kept.first;
}

// Each allocation of each call fails in turn, up to the call that asks for
// none that fails
TYPED_TEST(CookiesReturned, AnAllocationThatFailsLeavesTheCookies)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";

  using GT = TypeParam;
  auto all = calls<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>(), 2);
  all.append(call_of_edge_connectivity<GT>());
  Failures kept;

  const auto graphs = graphs_for_exceptions();
  for (auto it = all.get_it(); it.has_curr(); it.next_ne())
    {
      Call<GT> & c = it.get_curr();
      if (c.loses_memory)
        continue;

      size_t failed = 0;
      for (auto g = graphs.get_it(); g.has_curr(); g.next_ne())
        for (const Before before : {Before::null, Before::marks})
          {
            const Named & named = g.get_curr();
            Built<GT> b(named.spec);
            const Prior<GT> prior(b.g, before);
            const Cookies<GT> was(b.g);
            for (size_t k = 1; ; ++k)
              {
                ASSERT_LT(k, 100000U) << c.name << " on " << named.name << " never ends";
                size_t refused = 0;
                bool threw = false;
                {
                  const Fail_At fail(k);
                  try
                    {
                      (void) result_of(c, b.g);
                    }
                  catch (const std::bad_alloc &)
                    {
                      threw = true;
                    }
                  refused = refused_allocations;
                }
                ++kept.runs;
                failed += threw ? 1 : 0;
                if (const auto e = was.differ_from(b.g); not e.empty())
                  kept.add(c.name + " on " + named.name + ", cookies " + name_of(before) + ", at the allocation "
                           + std::to_string(k) + (threw ? ", which it threw: " : ": ") + e);
                if (refused == 0)
                  break; // it did not reach the allocation k
              }
          }
      EXPECT_GT(failed, 0U) << c.name << " threw no bad_alloc";
    }

  EXPECT_GT(kept.runs, 1000U);
  EXPECT_EQ(kept.count, 0U) << kept.count << " of " << kept.runs << " calls do not give back the cookies:"
                            << kept.first;
}

// =============================================================================
// The cases of the audit
// =============================================================================

// B13: the minimum cut of a triangle left the cookie of each node pointing
// to a node of its network, which it had destroyed
TYPED_TEST(CookiesReturned, TheMinimumCutOfATriangleLeavesNoCookieTowardItsNetwork)
{
  using GT = TypeParam;
  Built<GT> b(spec_of(3, {{0, 1}, {1, 2}, {2, 0}}));
  DynSetTree<typename GT::Node *> l, r;
  DynDlist<typename GT::Arc *> cut;

  EXPECT_EQ(compute_min_cut(b.g, l, r, cut), 2);
  EXPECT_EQ(cut.size(), 2U);
  EXPECT_EQ(l.size() + r.size(), 3U);
  for (auto p : b.nodes)
    EXPECT_EQ(NODE_COOKIE(p), nullptr) << "node " << p->get_info();
  for (auto a : b.arcs)
    EXPECT_EQ(ARC_COOKIE(a), nullptr) << "arc " << a->get_info();
}

// O4: a cut of Karger left the cookies of the nodes pointing to the nodes
// of its graph of contractions, which it had destroyed, and a copy with
// its mapping, which composes with a cookie that it finds, mapped then
// each node of the copy to one of those, and not to its original
TYPED_TEST(CookiesReturned, ACopyAfterACutOfKargerMapsEachNodeToItsOriginal)
{
  using GT = TypeParam;
  using Node = typename GT::Node;
  using Arc = typename GT::Arc;

  for (int way = 0; way < 3; ++way)
    {
      Built<GT> b(spec_of(4, {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {0, 2}}));
      Karger_Min_Cut<GT> karger(Karger_Seed);
      DynList<Node *> vs, vt;
      DynList<Arc *> cut;
      if (way == 0)
        EXPECT_EQ(karger(b.g, vs, vt, cut, 200), 2U);
      else if (way == 1)
        EXPECT_EQ(karger.fast(b.g, vs, vt, cut, 200), 2U);
      else
        EXPECT_EQ(karger.compute_min_cut_size(b.g, 200), 2U);

      GT copy;
      copy_graph(copy, b.g, true);
      ASSERT_EQ(copy.get_num_nodes(), 4U);
      ASSERT_EQ(copy.get_num_arcs(), 5U);
      for (auto p : b.nodes)
        {
          auto image = static_cast<Node *>(NODE_COOKIE(p));
          ASSERT_NE(image, nullptr) << "way " << way;
          EXPECT_NE(image, p);
          EXPECT_EQ(image->get_info(), p->get_info()) << "way " << way;
          EXPECT_EQ(NODE_COOKIE(image), p) << "way " << way << ", node " << p->get_info();
        }
      for (auto a : b.arcs)
        {
          auto image = static_cast<Arc *>(ARC_COOKIE(a));
          ASSERT_NE(image, nullptr) << "way " << way;
          EXPECT_EQ(image->get_info(), a->get_info()) << "way " << way;
          EXPECT_EQ(ARC_COOKIE(image), a) << "way " << way << ", arc " << a->get_info();
        }
    }
}

// What a caller that counted on cookies in nullptr still finds: each
// algorithm leaves in nullptr the cookies that it found in nullptr
TYPED_TEST(CookiesReturned, CookiesInNullptrStayInNullptr)
{
  using GT = TypeParam;
  auto all = calls<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>(), 20);
  all.append(call_of_edge_connectivity<GT>());
  const auto graphs = named_graphs();
  for (auto g = graphs.get_it(); g.has_curr(); g.next_ne())
    for (auto it = all.get_it(); it.has_curr(); it.next_ne())
      {
        if (it.get_curr().simple_only and not is_simple(g.get_curr().spec))
          continue;
        Built<GT> b(g.get_curr().spec);
        (void) result_of(it.get_curr(), b.g);
        for (auto p : b.nodes)
          EXPECT_EQ(NODE_COOKIE(p), nullptr) << it.get_curr().name << " on " << g.get_curr().name;
        for (auto a : b.arcs)
          EXPECT_EQ(ARC_COOKIE(a), nullptr) << it.get_curr().name << " on " << g.get_curr().name;
      }
}

// =============================================================================
// The cookies that only some items have, and what a matching reserves
// =============================================================================

// A matching looks whether some node has a cookie, to know whether it has
// something to keep. Each named graph, with a cookie in each arc and in no
// node, and with one in each node alone, with those of the arcs and without
// them: every algorithm gives them back, and gives what it gives with all
// of them in nullptr
TYPED_TEST(CookiesReturned, TheCookiesThatOnlySomeItemsHaveComeBack)
{
  using GT = TypeParam;
  auto all = calls<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>(), 20);
  all.append(call_of_edge_connectivity<GT>());

  const auto graphs = named_graphs();
  for (auto g = graphs.get_it(); g.has_curr(); g.next_ne())
    {
      const Named & named = g.get_curr();
      Built<GT> b(named.spec);
      const size_t n = b.nodes.size();
      Array<char> marks = Array<char>::create(n + b.arcs.size() + 1);
      for (auto it = all.get_it(); it.has_curr(); it.next_ne())
        {
          Call<GT> & c = it.get_curr();
          if (c.simple_only and not is_simple(named.spec))
            continue;

          b.g.reset_cookie_nodes();
          b.g.reset_cookie_arcs();
          const std::string first = result_of(c, b.g);

          // with a cookie in the node number node; if it is n, in no node
          for (size_t node = 0; node <= n; ++node)
            for (const bool arcs : {false, true})
              {
                if (node == n and not arcs)
                  continue; // all of them in nullptr
                b.g.reset_cookie_nodes();
                b.g.reset_cookie_arcs();
                if (node < n)
                  NODE_COOKIE(b.nodes[node]) = &marks(node);
                if (arcs)
                  for (size_t j = 0; j < b.arcs.size(); ++j)
                    ARC_COOKIE(b.arcs[j]) = &marks(n + j);

                ++c.kept.runs;
                ++c.same.runs;
                const Cookies<GT> was(b.g);
                const std::string got = result_of(c, b.g);
                const std::string where = std::string(named.name) + ", with a cookie in "
                  + (node < n ? "the node " + std::to_string(node) + " alone" : "no node")
                  + (arcs ? " and in each arc" : " and in no arc");
                if (const auto e = was.differ_from(b.g); not e.empty())
                  c.kept.add(where + ": " + e);
                if (got != first)
                  c.same.add(where + ": it gives " + got + ", and with them in nullptr " + first);
              }
        }
    }

  for (auto it = all.get_it(); it.has_curr(); it.next_ne())
    expect_none(it.get_curr());
}

// To give back the cookies of the nodes, a matching reserves an array only
// if some node has one: with none, to clear them at the end gives them
// back. That array is the only allocation that the cookies add: one for
// those of the nodes, and none for those of the arcs, which no matching
// touches
TYPED_TEST(CookiesReturned, AMatchingReservesAnArrayForTheCookiesOnlyIfSomeNodeHasOne)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";

  using GT = TypeParam;
  auto all = calls<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>(), 2);
  size_t looked_at = 0;
  const auto graphs = named_graphs();
  for (auto g = graphs.get_it(); g.has_curr(); g.next_ne())
    for (auto it = all.get_it(); it.has_curr(); it.next_ne())
      {
        Call<GT> & c = it.get_curr();
        const Named & named = g.get_curr();
        if (not c.matching or named.spec.n == 0)
          continue; // not a matching, or one with nothing to do

        Built<GT> b(named.spec);
        const size_t n = b.nodes.size();
        Array<char> marks = Array<char>::create(n + b.arcs.size());
        // The allocations of c with a cookie in the node number node, or in
        // no node if it is n, and with one in each arc, if arcs
        auto allocations_with = [&b, &c, &marks, n] (const size_t node, const bool arcs)
          {
            b.g.reset_cookie_nodes();
            b.g.reset_cookie_arcs();
            if (node < n)
              NODE_COOKIE(b.nodes[node]) = &marks(node);
            if (arcs)
              for (size_t j = 0; j < b.arcs.size(); ++j)
                ARC_COOKIE(b.arcs[j]) = &marks(n + j);
            const size_t before = allocations;
            (void) result_of(c, b.g);
            return allocations - before;
          };

        (void) allocations_with(n, false); // what a first call may reserve once
        const size_t none = allocations_with(n, false);
        const std::string where = c.name + " on " + named.name;
        EXPECT_EQ(allocations_with(n, false), none) << where << ": two calls alike do not allocate the same";
        EXPECT_EQ(allocations_with(n, true), none) << where << ", with a cookie in each arc and in no node";
        for (size_t i = 0; i < n; ++i)
          {
            EXPECT_EQ(allocations_with(i, false), none + 1) << where << ", with a cookie in the node " << i;
            EXPECT_EQ(allocations_with(i, true), none + 1)
              << where << ", with a cookie in the node " << i << " and in each arc";
          }
        ++looked_at;
      }
  EXPECT_GE(looked_at, 56U); // the four matchings, on each named graph with a node
}

// The same by the size of that array, on a path of 61 nodes, where nothing
// else takes as many bytes: not one more, and none without a cookie, also
// if it does not change with the cookies
TYPED_TEST(CookiesReturned, AMatchingReservesOneArrayForTheCookiesAtMost)
{
  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    GTEST_SKIP() << "ThreadSanitizer replaces the global operator new";

  using GT = TypeParam;
  constexpr int n = 61; // set_of() has bits for 64 arcs
  Spec path;
  path.n = n;
  for (int i = 0; i + 1 < n; ++i)
    path.arcs.push_back({i, i + 1});
  Built<GT> b(path);

  auto all = calls<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>(), 2);
  size_t matchings = 0;
  for (auto it = all.get_it(); it.has_curr(); it.next_ne())
    {
      Call<GT> & c = it.get_curr();
      if (not c.matching)
        continue;
      ++matchings;
      for (const bool cookies : {false, true})
        {
          const Prior<GT> prior(b.g, cookies ? Before::marks : Before::null);
          allocations_of_size = 0;
          watched_size = n * sizeof(std::pair<typename GT::Node *, void *>);
          const std::string got = result_of(c, b.g);
          watched_size = 0;
          EXPECT_EQ(number_of(got), "30") << c.name;
          EXPECT_EQ(allocations_of_size, cookies ? 1U : 0U) << c.name << (cookies ? ", with cookies" : ", without them");
        }
    }
  EXPECT_EQ(matchings, 4U);
}

// =============================================================================
// What a filter sees, and what a graph of a user adds
// =============================================================================

namespace
{
  /// Shows the arcs whose cookie is not at
  template <class GT>
  struct Show_Unless_Cookie
  {
    const void * at = nullptr;

    bool operator () (typename GT::Arc * a) const noexcept { return ARC_COOKIE(a) != at; }
  };

  /// A graph with a search by a value of its own, which hides those of the
  /// library: a function pointer converts to its argument
  template <class GT>
  struct Searches_By_Flag : public GT
  {
    using GT::GT;
    mutable size_t searches = 0;

    bool exists_node(const bool) const
    {
      ++searches;
      return false;
    }
  };
}

// The filter of a matching finds in the cookie of an arc what the caller
// has there: it hides here the arc in the middle of a path of 4 nodes, or
// one at its end
TYPED_TEST(CookiesReturned, TheFilterOfAMatchingSeesTheCookiesOfTheArcs)
{
  using GT = TypeParam;
  using Filter = Show_Unless_Cookie<GT>;
  for (size_t hidden = 0; hidden < 3; ++hidden)
    {
      Built<GT> b(spec_of(4, {{0, 1}, {1, 2}, {2, 3}}));
      const Prior<GT> prior(b.g, Before::marks);
      const Cookies<GT> was(b.g);
      auto all = calls<GT, Filter>(Filter{ARC_COOKIE(b.arcs[hidden])}, 2);
      for (auto it = all.get_it(); it.has_curr(); it.next_ne())
        if (it.get_curr().matching)
          {
            const std::string where = it.get_curr().name + ", with the arc " + std::to_string(hidden) + " hidden";
            EXPECT_EQ(number_of(result_of(it.get_curr(), b.g)), hidden == 1 ? "2" : "1") << where;
            EXPECT_EQ(was.differ_from(b.g), "") << where;
          }
    }
}

// Whether a node has a cookie is looked at node by node, and not with the
// searches of the graph, which a graph of a user may have of its own
TYPED_TEST(CookiesReturned, AGraphWithItsOwnSearchGetsTheCookiesBack)
{
  using GT = Searches_By_Flag<TypeParam>;
  GT g;
  auto * p = g.insert_node(0);
  auto * q = g.insert_node(1);
  g.insert_arc(p, q, 0);
  const Prior<GT> prior(g, Before::marks);
  const Cookies<GT> was(g);

  DynDlist<typename GT::Arc *> by_flow, by_paths;
  compute_maximum_cardinality_bipartite_matching<GT>(g, by_flow);
  EXPECT_EQ(was.differ_from(g), "") << "compute_maximum_cardinality_bipartite_matching()";
  hopcroft_karp_matching<GT>(g, by_paths);
  EXPECT_EQ(was.differ_from(g), "") << "hopcroft_karp_matching()";
  EXPECT_EQ(by_flow.size(), 1U);
  EXPECT_EQ(by_paths.size(), 1U);
  EXPECT_EQ(g.searches, 0U);
}

// =============================================================================
// Digraphs: the connectivities do not take them, and most of the rest do
// =============================================================================

template <class GT>
class CookiesReturnedOnDigraphs : public ::testing::Test
{};

TYPED_TEST_SUITE(CookiesReturnedOnDigraphs, Directed_Kinds);

// The connectivities throw that the graph is a digraph before they touch a
// cookie, and Karger_Min_Cut and the matching of Hopcroft and Karp, which do
// not look at it, give them back: every digraph of up to 3 nodes and 3 arcs.
// The matching of the flow reads a null pointer on some: it is left out
TYPED_TEST(CookiesReturnedOnDigraphs, EveryCallOnEverySmallDigraphGivesBackTheCookies)
{
  using GT = TypeParam;
  using Node = typename GT::Node;
  using Arc = typename GT::Arc;

  for (const Before before : Every_Before)
    {
      Built<GT> b(spec_of(3, {{0, 1}, {1, 2}, {2, 0}, {0, 2}}));
      const Prior<GT> prior(b.g, before);
      const Cookies<GT> was(b.g);
      DynSetTree<Node *> l, r;
      DynDlist<Arc *> cut;

      EXPECT_THROW((void) edge_connectivity(b.g), std::domain_error);
      EXPECT_THROW((void) Edge_Connectivity<GT>()(b.g), std::domain_error);
      EXPECT_THROW((void) compute_min_cut(b.g, l, r, cut), std::domain_error);
      EXPECT_THROW((void) Compute_Min_Cut<GT>()(b.g, l, r, cut), std::domain_error);
      EXPECT_THROW((void) vertex_connectivity(b.g), std::domain_error);
      EXPECT_EQ(was.differ_from(b.g), "") << "cookies " << name_of(before);
    }

  auto all = calls<GT, Dft_Show_Arc<GT>>(Dft_Show_Arc<GT>(), 5);
  all.append(call_of_edge_connectivity<GT>());

  Domain d;
  d.max_nodes = 3;
  d.max_arcs = 3;
  d.reversed = false; // the order of the arcs changes no cookie
  const size_t specs = for_each_spec(d, true, [&all] (const Spec & s)
    {
      Built<GT> b(s);
      for (auto it = all.get_it(); it.has_curr(); it.next_ne())
        if (not it.get_curr().no_digraph)
          check_call(it.get_curr(), b, s);
    });
  EXPECT_GT(specs, 200U);

  for (auto it = all.get_it(); it.has_curr(); it.next_ne())
    if (not it.get_curr().no_digraph)
      expect_none(it.get_curr());
}

// =============================================================================
// The canceling of cycles, on a network
// =============================================================================

namespace
{
  /// The networks of the tests of the canceling: one for each of its exits
  enum class Net_Case
  {
    one_arc,        ///< nothing to cancel
    two_routes,     ///< a maximum flow by the dear route, or by the cheap one
    cycle_apart,    ///< a cycle of negative cost apart from the source
    two_cycles,     ///< two of them, and a route to choose
    unbounded,      ///< a cycle of negative cost without capacity: cancel_cycle() throws
    infinite_flow,  ///< a maximum flow that is infinite: it is refused
    two_sources,    ///< not a network of one source: the maximum flow throws
    node_apart      ///< a node without arcs, which is a source and a sink
  };

  constexpr Net_Case Every_Net_Case[] = {Net_Case::one_arc, Net_Case::two_routes, Net_Case::cycle_apart,
                                         Net_Case::two_cycles, Net_Case::unbounded, Net_Case::infinite_flow,
                                         Net_Case::two_sources, Net_Case::node_apart};

  /// The name of a network, and what the canceling gives on it: the value
  /// and the cost of its flow, or domain_error
  struct Net_Result
  {
    const char * name;
    const char * result;
  };

  [[nodiscard]] Net_Result result_of(const Net_Case c) noexcept
  {
    switch (c)
      {
      case Net_Case::one_arc: return {"an arc", "3 6"};
      case Net_Case::two_routes: return {"two routes", "1 2"};
      case Net_Case::cycle_apart: return {"a cycle apart", "1 -2"};
      case Net_Case::two_cycles: return {"two cycles apart and two routes", "1 -3"};
      case Net_Case::unbounded: return {"a cycle without capacity", "domain_error"};
      case Net_Case::infinite_flow: return {"an infinite flow", "domain_error"};
      case Net_Case::two_sources: return {"two sources", "domain_error"};
      case Net_Case::node_apart: return {"a node apart", "domain_error"};
      }
    return {"?", "?"};
  }

  /// A network of a case
  template <class Net>
  struct Built_Net
  {
    using Flow = typename Net::Flow_Type;

    Net net;
    Array<typename Net::Node *> nodes;

    /// The capacity of an arc that has none
    [[nodiscard]] static Flow none() noexcept
    {
      return std::numeric_limits<Flow>::has_infinity ? std::numeric_limits<Flow>::infinity()
                                                     : std::numeric_limits<Flow>::max();
    }

    void arc(const int src, const int tgt, const Flow cap, const Flow cost)
    {
      net.insert_arc(nodes(size_t(src)), nodes(size_t(tgt)), cap, cost);
    }

    explicit Built_Net(const Net_Case c)
    {
      const int n = c == Net_Case::one_arc ? 2 : c == Net_Case::two_routes ? 5 : c == Net_Case::two_cycles ? 9
        : c == Net_Case::two_sources or c == Net_Case::node_apart ? 3 : c == Net_Case::infinite_flow ? 2 : 4;
      for (int i = 0; i < n; ++i)
        nodes.append(net.insert_node(i));

      switch (c)
        {
        case Net_Case::one_arc:
          arc(0, 1, 3, 2);
          break;
        case Net_Case::two_routes: // 0 -> 1 -> 3 costs 20, and 0 -> 2 -> 3 costs 2; 3 -> 4 takes one of them
          arc(0, 1, 1, 10);
          arc(1, 3, 1, 10);
          arc(0, 2, 1, 1);
          arc(2, 3, 1, 1);
          arc(3, 4, 1, 0);
          break;
        case Net_Case::cycle_apart: // 2 -> 3 -> 2 costs -1, twice
          arc(0, 1, 1, 0);
          arc(2, 3, 2, -1);
          arc(3, 2, 2, 0);
          break;
        case Net_Case::two_cycles: // as two_routes, of cost 2; 5 -> 6 -> 5 costs -2 and 7 -> 8 -> 7, three times -1
          arc(0, 1, 1, 10);
          arc(1, 3, 1, 10);
          arc(0, 2, 1, 1);
          arc(2, 3, 1, 1);
          arc(3, 4, 1, 0);
          arc(5, 6, 1, -3);
          arc(6, 5, 1, 1);
          arc(7, 8, 3, -2);
          arc(8, 7, 3, 1);
          break;
        case Net_Case::unbounded:
          arc(0, 1, 1, 0);
          arc(2, 3, none(), -1);
          arc(3, 2, none(), 0);
          break;
        case Net_Case::infinite_flow:
          arc(0, 1, none(), 1);
          break;
        case Net_Case::two_sources:
          arc(0, 2, 1, 1);
          arc(1, 2, 1, 1);
          break;
        case Net_Case::node_apart:
          arc(0, 1, 1, 1);
          break;
        }
    }

    Built_Net(const Built_Net &) = delete;
    Built_Net & operator = (const Built_Net &) = delete;
  };

  /// A maximum flow of a user, which leaves something of its own in every
  /// cookie of the network
  template <class Net>
  struct Scribbling_Maximum_Flow
  {
    typename Net::Flow_Type operator () (Net & net) const
    {
      const auto flow = Ford_Fulkerson_Maximum_Flow<Net>()(net);
      static char scribble;
      for (typename Net::Node_Iterator it(net); it.has_curr(); it.next_ne())
        NODE_COOKIE(it.get_curr()) = &scribble;
      for (typename Net::Arc_Iterator it(net); it.has_curr(); it.next_ne())
        ARC_COOKIE(it.get_curr()) = &scribble;
      return flow;
    }
  };

  /// The allocation of a starved maximum flow that fails, counted from 1
  size_t starved_at = 0;

  /// The maximum flows of the library, with one of their allocations
  /// failing: the one of number starved_at of each call. The allocations
  /// of the rest of the canceling do not fail
  template <template <class> class Algo>
  struct Starved
  {
    /// Algo, with its allocation of number starved_at failing
    template <class Net>
    struct Maximum_Flow
    {
      typename Net::Flow_Type operator () (Net & net) const
      {
        const Fail_At fail(starved_at);
        return Algo<Net>()(net);
      }
    };
  };

  /// A maximum flow that throws when it has its flow, and has written in
  /// every cookie of the network
  template <class Net>
  struct Throwing_Maximum_Flow
  {
    typename Net::Flow_Type operator () (Net & net) const
    {
      (void) Scribbling_Maximum_Flow<Net>()(net);
      throw std::bad_alloc();
    }
  };

  /// One way of calling the canceling: run(net) gives the value and the
  /// cost of the flow that it leaves
  template <class Net>
  struct Canceling
  {
    std::string name;
    std::function<std::string(Net &)> run;
  };

  template <class Net>
  [[nodiscard]] std::string flow_of(const Net & net)
  {
    std::ostringstream s;
    s << net.flow_value() << ' ' << net.flow_cost();
    return s.str();
  }

  template <class Net, template <class> class Max_Flow>
  void add_canceling(DynList<Canceling<Net>> & r, const std::string & max_flow)
  {
    r.append(Canceling<Net>{"max_flow_min_cost_by_cycle_canceling<" + max_flow + ">()", [] (Net & net)
      {
        (void) max_flow_min_cost_by_cycle_canceling<Net, Max_Flow>(net);
        return flow_of(net);
      }});
    r.append(Canceling<Net>{"Max_Flow_Min_Cost_By_Cycle_Canceling<" + max_flow + ">", [] (Net & net)
      {
        (void) Max_Flow_Min_Cost_By_Cycle_Canceling<Net, Max_Flow>()(net);
        return flow_of(net);
      }});
  }

  /// The canceling with each maximum flow of the library, and with that of
  /// a user
  template <class Net>
  DynList<Canceling<Net>> cancelings()
  {
    DynList<Canceling<Net>> r;
    r.append(Canceling<Net>{"max_flow_min_cost_by_cycle_canceling()", [] (Net & net)
      {
        (void) max_flow_min_cost_by_cycle_canceling(net);
        return flow_of(net);
      }});
    add_canceling<Net, Ford_Fulkerson_Maximum_Flow>(r, "Ford_Fulkerson_Maximum_Flow");
    add_canceling<Net, Edmonds_Karp_Maximum_Flow>(r, "Edmonds_Karp_Maximum_Flow");
    add_canceling<Net, Fifo_Preflow_Maximum_Flow>(r, "Fifo_Preflow_Maximum_Flow");
    add_canceling<Net, Heap_Preflow_Maximum_Flow>(r, "Heap_Preflow_Maximum_Flow");
    add_canceling<Net, Random_Preflow_Maximum_Flow>(r, "Random_Preflow_Maximum_Flow");
    add_canceling<Net, Dinic_Maximum_Flow>(r, "Dinic_Maximum_Flow");
    add_canceling<Net, Capacity_Scaling_Maximum_Flow>(r, "Capacity_Scaling_Maximum_Flow");
    add_canceling<Net, HLPP_Maximum_Flow>(r, "HLPP_Maximum_Flow");
    add_canceling<Net, Scribbling_Maximum_Flow>(r, "Scribbling_Maximum_Flow");
    return r;
  }

  template <class Net, template <class> class Max_Flow>
  void add_starved(DynList<Canceling<Net>> & r, const std::string & max_flow)
  {
    r.append(Canceling<Net>{"max_flow_min_cost_by_cycle_canceling<" + max_flow + ">()", [] (Net & net)
      {
        (void) max_flow_min_cost_by_cycle_canceling<Net, Starved<Max_Flow>::template Maximum_Flow>(net);
        return flow_of(net);
      }});
  }

  /// The canceling with each maximum flow of the library, starved
  template <class Net>
  DynList<Canceling<Net>> starved_cancelings()
  {
    DynList<Canceling<Net>> r;
    add_starved<Net, Ford_Fulkerson_Maximum_Flow>(r, "Ford_Fulkerson_Maximum_Flow");
    add_starved<Net, Edmonds_Karp_Maximum_Flow>(r, "Edmonds_Karp_Maximum_Flow");
    add_starved<Net, Fifo_Preflow_Maximum_Flow>(r, "Fifo_Preflow_Maximum_Flow");
    add_starved<Net, Heap_Preflow_Maximum_Flow>(r, "Heap_Preflow_Maximum_Flow");
    add_starved<Net, Random_Preflow_Maximum_Flow>(r, "Random_Preflow_Maximum_Flow");
    add_starved<Net, Dinic_Maximum_Flow>(r, "Dinic_Maximum_Flow");
    add_starved<Net, Capacity_Scaling_Maximum_Flow>(r, "Capacity_Scaling_Maximum_Flow");
    add_starved<Net, HLPP_Maximum_Flow>(r, "HLPP_Maximum_Flow");
    return r;
  }

  /// Runs c on net, and gives its result, or domain_error
  template <class Net>
  [[nodiscard]] std::string result_of(const Canceling<Net> & c, Net & net)
  {
    try
      {
        return c.run(net);
      }
    catch (const std::domain_error &)
      {
        return "domain_error";
      }
  }
}

namespace
{
  /// What the maximum flow Algo changes in the cookies of the network of
  /// net_case, which has them as before says; empty if nothing
  template <class Net, template <class> class Algo>
  [[nodiscard]] std::string cookies_after(const Net_Case net_case, const Before before)
  {
    Built_Net<Net> b(net_case);
    Array<char> marks;
    set_cookies(b.net, before, marks);
    const Cookies<Net> was(b.net);
    (void) Algo<Net>()(b.net);
    return was.differ_from(b.net);
  }
}

template <class Net>
class CancelingReturnsCookies : public ::testing::Test
{};

using Cost_Nets = ::testing::Types<Net_Cost_Graph<Net_Cost_Node<int>, Net_Cost_Arc<Empty_Class, double>>,
                                   Net_Cost_Graph<Net_Cost_Node<int>, Net_Cost_Arc<Empty_Class, long long>>>;
TYPED_TEST_SUITE(CancelingReturnsCookies, Cost_Nets);

// Each exit of the canceling, with each maximum flow and each state of the
// cookies: the flow is the one of least cost, and the cookies those of
// before
TYPED_TEST(CancelingReturnsCookies, EveryExitWithEveryMaximumFlowGivesBackTheCookies)
{
  using Net = TypeParam;
  const auto all = cancelings<Net>();
  Failures kept;

  for (const Net_Case net_case : Every_Net_Case)
    for (auto it = all.get_it(); it.has_curr(); it.next_ne())
      for (const Before before : Every_Before_Of_A_Net)
        {
          if (net_case == Net_Case::infinite_flow and not std::numeric_limits<typename Net::Flow_Type>::has_infinity)
            continue; // a flow of integers is never infinite

          const Canceling<Net> & c = it.get_curr();
          const std::string where = c.name + " on " + result_of(net_case).name + ", cookies " + name_of(before);
          Built_Net<Net> b(net_case);
          Array<char> marks;
          set_cookies(b.net, before, marks);
          const Cookies<Net> was(b.net);

          EXPECT_EQ(result_of(c, b.net), result_of(net_case).result) << where;
          ++kept.runs;
          if (const auto e = was.differ_from(b.net); not e.empty())
            kept.add(where + ": " + e);

          // Again on the same network, which has its flow
          EXPECT_EQ(result_of(c, b.net), result_of(net_case).result) << where << ", again";
          ++kept.runs;
          if (const auto e = was.differ_from(b.net); not e.empty())
            kept.add(where + ", again: " + e);
        }

  EXPECT_EQ(kept.count, 0U) << kept.count << " of " << kept.runs << " calls do not give back the cookies:"
                            << kept.first;
}

// Each allocation of the maximum flow of the canceling fails in turn, with
// each maximum flow of the library, which change the cookies in their own
// ways, and a maximum flow throws when it has written in them all.
//
// The allocations of the search of the cycles do not fail here: with one
// of them failing, Bellman_Ford deletes what the cookies of the residual
// network point to, which is not its own: a node of the network that the
// canceling is given, or what the maximum flow left in the cookie of one
TYPED_TEST(CancelingReturnsCookies, AMaximumFlowThatThrowsLeavesTheCookies)
{
  using Net = TypeParam;

  for (const Net_Case net_case : {Net_Case::one_arc, Net_Case::two_cycles})
    for (const Before before : Every_Before_Of_A_Net)
      {
        Built_Net<Net> b(net_case);
        Array<char> marks;
        set_cookies(b.net, before, marks);
        const Cookies<Net> was(b.net);
        EXPECT_THROW((void) (max_flow_min_cost_by_cycle_canceling<Net, Throwing_Maximum_Flow>(b.net)), std::bad_alloc);
        EXPECT_EQ(was.differ_from(b.net), "") << result_of(net_case).name << ", cookies " << name_of(before);
        EXPECT_THROW((void) (Max_Flow_Min_Cost_By_Cycle_Canceling<Net, Throwing_Maximum_Flow>()(b.net)),
                     std::bad_alloc);
        EXPECT_EQ(was.differ_from(b.net), "") << result_of(net_case).name << ", cookies " << name_of(before);
      }

  if (ALEPH_ALLOCATION_FAILURE_UNDER_TSAN)
    return; // ThreadSanitizer replaces the global operator new

  const auto all = starved_cancelings<Net>();
  Failures kept;
  for (auto it = all.get_it(); it.has_curr(); it.next_ne())
    {
      const Canceling<Net> & c = it.get_curr();
      size_t failed = 0;
      for (const Net_Case net_case : {Net_Case::two_routes, Net_Case::two_cycles})
        for (const Before before : {Before::null, Before::marks})
          for (starved_at = 1; ; ++starved_at)
            {
              ASSERT_LT(starved_at, 100000U) << c.name << " never ends";
              Built_Net<Net> b(net_case);
              Array<char> marks;
              set_cookies(b.net, before, marks);
              const Cookies<Net> was(b.net);
              bool threw = false;
              std::string got;
              try
                {
                  got = result_of(c, b.net);
                }
              catch (const std::bad_alloc &)
                {
                  threw = true;
                }
              const size_t refused = refused_allocations; // of the Fail_At of the maximum flow
              ++kept.runs;
              failed += threw ? 1 : 0;
              if (const auto e = was.differ_from(b.net); not e.empty())
                kept.add(c.name + " on " + result_of(net_case).name + ", cookies " + name_of(before)
                         + ", at the allocation " + std::to_string(starved_at) + (threw ? ", which it threw: " : ": ")
                         + e);
              if (refused == 0)
                {
                  // The maximum flow did not reach the allocation: the canceling went to its end
                  EXPECT_EQ(got, result_of(net_case).result) << c.name << " on " << result_of(net_case).name;
                  break;
                }
            }
      EXPECT_GT(failed, 0U) << c.name << " threw no bad_alloc";
    }
  starved_at = 0;

  EXPECT_EQ(kept.count, 0U) << kept.count << " of " << kept.runs << " calls do not give back the cookies:"
                            << kept.first;
}

// The maximum flows alone. Dinic and HLPP work with the cookies of the
// nodes and gave them back before the rest of this file did, and the
// capacity scaling does not touch them: they still do. The others are
// exceptions, of a list that only gets shorter: they start with
// reset_nodes(), which resets the cookies of the nodes with their control
// bits and their counters
TYPED_TEST(CancelingReturnsCookies, TheMaximumFlowsThatGaveThemBackStillDo)
{
  using Net = TypeParam;
  for (const Net_Case net_case : {Net_Case::one_arc, Net_Case::two_routes, Net_Case::two_cycles})
    for (const Before before : Every_Before_Of_A_Net)
      {
        const std::string where = std::string(" on ") + result_of(net_case).name + ", cookies " + name_of(before);
        EXPECT_EQ((cookies_after<Net, Dinic_Maximum_Flow>(net_case, before)), "") << "Dinic_Maximum_Flow" << where;
        EXPECT_EQ((cookies_after<Net, HLPP_Maximum_Flow>(net_case, before)), "") << "HLPP_Maximum_Flow" << where;
        EXPECT_EQ((cookies_after<Net, Capacity_Scaling_Maximum_Flow>(net_case, before)), "")
          << "Capacity_Scaling_Maximum_Flow" << where;
      }

  const char * shorter = " gives the cookies back now: take it out of this list, and say so where it is documented";
  const Net_Case net_case = Net_Case::two_routes;
  EXPECT_NE((cookies_after<Net, Ford_Fulkerson_Maximum_Flow>(net_case, Before::marks)), "")
    << "Ford_Fulkerson_Maximum_Flow" << shorter;
  EXPECT_NE((cookies_after<Net, Edmonds_Karp_Maximum_Flow>(net_case, Before::marks)), "")
    << "Edmonds_Karp_Maximum_Flow" << shorter;
  EXPECT_NE((cookies_after<Net, Fifo_Preflow_Maximum_Flow>(net_case, Before::marks)), "")
    << "Fifo_Preflow_Maximum_Flow" << shorter;
  EXPECT_NE((cookies_after<Net, Heap_Preflow_Maximum_Flow>(net_case, Before::marks)), "")
    << "Heap_Preflow_Maximum_Flow" << shorter;
  EXPECT_NE((cookies_after<Net, Random_Preflow_Maximum_Flow>(net_case, Before::marks)), "")
    << "Random_Preflow_Maximum_Flow" << shorter;
}

// The canceling left the cookie of each node pointing to its image in the
// residual network, which it had destroyed, also when it threw that a
// cycle has no bound
TYPED_TEST(CancelingReturnsCookies, NoCookiePointsToTheResidualNetworkThatWent)
{
  using Net = TypeParam;
  for (const Net_Case net_case : {Net_Case::two_cycles, Net_Case::unbounded})
    {
      Built_Net<Net> b(net_case);
      if (net_case == Net_Case::unbounded)
        EXPECT_THROW((void) max_flow_min_cost_by_cycle_canceling(b.net), std::domain_error);
      else
        EXPECT_GT(std::get<0>(max_flow_min_cost_by_cycle_canceling(b.net)), 0U);

      for (typename Net::Node_Iterator it(b.net); it.has_curr(); it.next_ne())
        EXPECT_EQ(NODE_COOKIE(it.get_curr()), nullptr) << result_of(net_case).name;
      for (typename Net::Arc_Iterator it(b.net); it.has_curr(); it.next_ne())
        EXPECT_EQ(ARC_COOKIE(it.get_curr()), nullptr) << result_of(net_case).name;
    }
}
