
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

/** @file xml_graph_test.cc
 *  @brief Tests for xml_graph.H (built only when libxml++ 2.6 is available).
 */

# include <gtest/gtest.h>

# include <cstdio>
# include <filesystem>
# include <fstream>
# include <random>
# include <stdexcept>
# include <string>
# include <utility>

# include <ahSort.H>
# include <xml_graph.H>

using namespace Aleph;

namespace
{
  using G = List_Graph<Graph_Node<int>, Graph_Arc<int>>;

  struct NotAGraph
  {
    using Node = int;
  };

  template <class T>
  concept can_xml_graph = requires { typename Xml_Graph<T>; };

  static_assert(can_xml_graph<G>);
  static_assert(not can_xml_graph<NotAGraph> and not can_xml_graph<DynList<int>>);

  // Stateful writer: counts its calls so the tests can see whose copy ran.
  struct NodeWriter
  {
    int calls = 0;

    void operator()(G &, G::Node * p, DynArray<Attr> & attrs)
    {
      ++calls;
      attrs.append(Attr{"info", std::to_string(p->get_info())});
    }
  };

  struct NodeReader
  {
    void operator()(G &, G::Node * p, DynArray<Attr> & attrs)
    {
      for (size_t i = 0; i < attrs.size(); ++i)
        if (attrs(i).name == "info")
          p->get_info() = std::stoi(attrs(i).value);
    }
  };

  struct ArcWriter
  {
    void operator()(G &, G::Arc * a, DynArray<Attr> & attrs)
    {
      attrs.append(Attr{"w", std::to_string(a->get_info())});
    }
  };

  struct ArcReader
  {
    void operator()(G &, G::Arc * a, DynArray<Attr> & attrs)
    {
      for (size_t i = 0; i < attrs.size(); ++i)
        if (attrs(i).name == "w")
          a->get_info() = std::stoi(attrs(i).value);
    }
  };

  using XG = Xml_Graph<G, NodeReader, ArcReader, NodeWriter, ArcWriter>;

  // Order-independent description of a graph: node infos and
  // "src info -> tgt info : weight" for every arc.
  DynList<std::string> describe(G & g)
  {
    DynList<std::string> items;
    for (auto it = g.get_node_it(); it.has_curr(); it.next_ne())
      items.append("n" + std::to_string(it.get_curr()->get_info()));
    for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
      {
        auto * a = it.get_curr();
        items.append(std::to_string(g.get_src_node(a)->get_info()) + "->" +
                     std::to_string(g.get_tgt_node(a)->get_info()) + ":" +
                     std::to_string(a->get_info()));
      }
    return sort(items);
  }

  G sample_graph()
  {
    G g;
    G::Node * n[5];
    for (int i = 0; i < 5; ++i)
      n[i] = g.insert_node(10 * (i + 1));
    g.insert_arc(n[0], n[1], 1);
    g.insert_arc(n[1], n[2], 2);
    g.insert_arc(n[2], n[3], 3);
    g.insert_arc(n[3], n[4], 4);
    g.insert_arc(n[4], n[0], 5);
    g.insert_arc(n[0], n[2], 6);
    return g;
  }

  // ctest runs each case in its own process, possibly in parallel: every
  // case writes to files named after itself plus a random token.
  class XmlGraphTest : public ::testing::Test
  {
    std::string prefix;

  protected:
    void SetUp() override
    {
      prefix = std::string("aleph_xml_graph_test_") +
               ::testing::UnitTest::GetInstance()->current_test_info()->name() +
               "_" + std::to_string(std::random_device{}()) + "_";
    }

    std::string file(const std::string & name) const
    {
      return (std::filesystem::temp_directory_path() / (prefix + name)).string();
    }

    void TearDown() override
    {
      for (const char * name : {"owned.xml", "shared.xml", "copy.xml", "names.xml"})
        std::remove(file(name).c_str());
    }
  };
} // namespace

// The default constructor used to keep references to temporary functors,
// which dangled as soon as it returned.
TEST_F(XmlGraphTest, RoundTripWithOwnedFunctors)
{
  G g = sample_graph();
  XG xml;
  xml(g, file("owned.xml"));
  G h = xml(file("owned.xml"));

  EXPECT_EQ(h.get_num_nodes(), g.get_num_nodes());
  EXPECT_EQ(h.get_num_arcs(), g.get_num_arcs());
  EXPECT_EQ(describe(h), describe(g));
}

// Functors passed by lvalue are shared: their state is visible to the caller,
// also through a copy of the reader/writer.
TEST_F(XmlGraphTest, SharedFunctorsStaySharedAcrossCopies)
{
  G g = sample_graph();
  NodeReader nr;
  ArcReader ar;
  NodeWriter nw;
  ArcWriter aw;
  XG shared(nr, ar, nw, aw);
  shared(g, file("shared.xml"));
  EXPECT_EQ(nw.calls, 5);

  XG copy = shared;
  G h = copy(file("shared.xml"));
  copy(h, file("copy.xml"));
  EXPECT_EQ(nw.calls, 10);
  EXPECT_EQ(describe(h), describe(g));
}

// A copy of an owning reader/writer owns its own functors.
TEST_F(XmlGraphTest, CopyOfOwnerOutlivesTheOriginal)
{
  G g = sample_graph();
  auto * original = new XG;
  XG copy = *original;
  delete original;

  copy(g, file("owned.xml"));
  G h = copy(file("owned.xml"));
  EXPECT_EQ(describe(h), describe(g));
}

namespace
{
  // Movable but not copyable, e.g. because it owns a resource.
  struct NonCopyableWriter
  {
    int calls = 0;
    NonCopyableWriter() = default;
    NonCopyableWriter(const NonCopyableWriter &) = delete;
    NonCopyableWriter(NonCopyableWriter &&) = default;

    void operator()(G &, G::Node * p, DynArray<Attr> & attrs)
    {
      ++calls;
      attrs.append(Attr{"info", std::to_string(p->get_info())});
    }
  };

  using XGNonCopyable = Xml_Graph<G, Dft_Node_Reader<G>, Dft_Arc_Reader<G>, NonCopyableWriter>;
} // namespace

// Copying an Xml_Graph used to require every functor type to be
// copy-constructible, even in shared mode, where no functor is ever actually
// copied: std::optional<F>'s copy constructor is deleted whenever F is not
// copy-constructible, regardless of whether the specific optional holds a
// value. Sharing (not owning) a non-copy-constructible functor must still
// allow the reader/writer itself to be copied.
TEST_F(XmlGraphTest, CopyOfSharedNonCopyableFunctorWorks)
{
  G g = sample_graph();
  Dft_Node_Reader<G> nr;
  Dft_Arc_Reader<G> ar;
  NonCopyableWriter nw;
  Dft_Arc_Writer<G> aw;

  XGNonCopyable shared(nr, ar, nw, aw);
  XGNonCopyable copy = shared;  // must not try to copy nw

  copy(g, file("owned.xml"));
  EXPECT_EQ(nw.calls, 5);
}

// Copying an Xml_Graph that *owns* a non-copy-constructible functor cannot
// duplicate that functor, so it must fail loudly, with a runtime error, not
// silently share it or refuse to compile for callers who never attempt this
// copy.
TEST_F(XmlGraphTest, CopyOfOwnedNonCopyableFunctorThrows)
{
  // `XGNonCopyable owner(A(), B(), C(), D());` would parse as a function
  // declaration (most vexing parse); `=` forces expression context.
  XGNonCopyable owner =
      XGNonCopyable(Dft_Node_Reader<G>(), Dft_Arc_Reader<G>(), NonCopyableWriter(), Dft_Arc_Writer<G>());
  EXPECT_THROW((XGNonCopyable(owner)), std::runtime_error);
}

namespace
{
  // Writes text to the file name
  void write_file(const std::string & name, const std::string & text)
  {
    std::ofstream out(name);
    out << text;
    ASSERT_TRUE(out.good());
  }
}

// The ends of an arc were its first two attributes, whatever their names:
// another program can write them in another order, or after others
TEST_F(XmlGraphTest, TheEndsOfAnArcGoByTheirNames)
{
  const std::string nodes = "<graph><nodes><node info=\"10\"/><node info=\"20\"/><node info=\"30\"/></nodes><arcs>";
  for (const std::string arc : {"<arc src=\"0\" tgt=\"2\" w=\"7\"/>", "<arc tgt=\"2\" src=\"0\" w=\"7\"/>",
                                "<arc w=\"7\" src=\"0\" tgt=\"2\"/>", "<arc tgt=\"2\" w=\"7\" src=\"0\"/>",
                                "<arc from=\"0\" to=\"2\" w=\"7\"/>"})
    {
      SCOPED_TRACE(arc);
      write_file(file("names.xml"), nodes + arc + "</arcs></graph>");
      G g = XG()(file("names.xml"));
      DynList<std::string> want;
      want.append("10->30:7");
      want.append("n10");
      want.append("n20");
      want.append("n30");
      EXPECT_EQ(describe(g), sort(want));
    }

  for (const std::string arc : {"<arc/>", "<arc src=\"0\"/>"})
    {
      SCOPED_TRACE(arc);
      write_file(file("names.xml"), nodes + arc + "</arcs></graph>");
      EXPECT_THROW((void) XG()(file("names.xml")), std::runtime_error);
    }
}

// An element without content can have its end tag: it was read as two nodes,
// or as two arcs
TEST_F(XmlGraphTest, AnElementWithAnEndTagIsOne)
{
  for (const std::string end : {"/>", "></node>", "> </node>"})
    for (const std::string end_arc : {"/>", "></arc>"})
      {
        SCOPED_TRACE(end + " " + end_arc);
        write_file(file("names.xml"), "<graph><nodes><node info=\"10\"" + end + "<node" + end + "<node info=\"30\"" + end
                   + "</nodes><arcs><arc src=\"0\" tgt=\"2\"" + end_arc + "<arc src=\"2\" tgt=\"1\" w=\"4\""
                   + end_arc + "</arcs></graph>");
        G g = XG()(file("names.xml"));
        EXPECT_EQ(g.get_num_nodes(), 3u);
        ASSERT_EQ(g.get_num_arcs(), 2u);
        auto it = g.get_arc_it();
        auto a = it.get_curr();
        it.next();
        auto b = it.get_curr();
        if (a->get_info() == 4)
          std::swap(a, b);
        EXPECT_EQ(g.get_src_node(a)->get_info(), 10);
        EXPECT_EQ(g.get_tgt_node(a)->get_info(), 30);
        EXPECT_EQ(g.get_src_node(b)->get_info(), 30);
        EXPECT_EQ(b->get_info(), 4);
      }
}

TEST_F(XmlGraphTest, CustomElementNamesRoundTrip)
{
  G g = sample_graph();
  XG xml;
  xml.set_graph_name("network");
  xml.set_node_name("vertex");
  xml.set_arc_name("edge");
  EXPECT_EQ(xml.get_node_name(), "vertex");
  xml(g, file("names.xml"));

  G h = xml(file("names.xml"));
  EXPECT_EQ(describe(h), describe(g));

  // With the default names nothing in the file is recognized.
  XG defaults;
  G empty = defaults(file("names.xml"));
  EXPECT_EQ(empty.get_num_nodes(), 0u);
}

// An end that is no number of a node was that of the first one, or the
// number with which it began
TEST_F(XmlGraphTest, AnEndThatIsNoNumberOfANodeIsRefused)
{
  const std::string nodes = "<graph><nodes><node info=\"10\"/><node info=\"20\"/></nodes><arcs>";
  auto load = [&] (const std::string & arc)
    {
      write_file(file("names.xml"), nodes + arc + "</arcs></graph>");
      return XG()(file("names.xml"));
    };
  for (const std::string end : {"x", "1x", "", " ", "-1", "0.5", "1 0", "0x1", "+", "+-1", "++1", "+ 1",
                                "99999999999999999999999"})
    for (const auto & [one, other] : {std::pair<std::string, std::string>{"src", "tgt"}, {"tgt", "src"}, {"from", "to"}})
      {
        const std::string arc = "<arc " + one + "=\"" + end + "\" " + other + "=\"1\"/>";
        EXPECT_THROW((void) load(arc), std::runtime_error) << arc;
      }
  for (const std::string arc : {"<arc src=\"2\" tgt=\"1\"/>", "<arc src=\"1\" tgt=\"2\"/>"}) // a number, but of no node
    EXPECT_THROW((void) load(arc), std::domain_error) << arc;
  for (const std::string arc : {"<arc src=\"0\" w=\"1\"/>", "<arc w=\"1\" tgt=\"0\"/>"}) // the weight was the other end
    EXPECT_THROW((void) load(arc), std::runtime_error) << arc;
  for (const std::string end : {"1", "01", "+1", " 1", "1 ", "\n1\t"})
    {
      G g = load("<arc src=\"" + end + "\" tgt=\"0\"/>");
      ASSERT_EQ(g.get_num_arcs(), 1u) << end;
      EXPECT_EQ(g.get_src_node(g.get_first_arc())->get_info(), 20) << end;
    }
}

// The names of the graph and of its lists can be those of a node or of an
// arc: the list of nodes was one more node
TEST_F(XmlGraphTest, TheNamesOfTheListsAreNoReservedOnes)
{
  G g = sample_graph(), none;
  const std::initializer_list<const char *> names = {"graph", "nodes", "arcs", "node", "arc", "x"};
  for (const std::string graph_name : names)
    for (const std::string node_name : names)
      for (const std::string arc_name : names)
        if (node_name != arc_name)
          {
            SCOPED_TRACE(graph_name + ' ' + node_name + ' ' + arc_name);
            XG xml;
            xml.set_graph_name(graph_name);
            xml.set_node_name(node_name);
            xml.set_arc_name(arc_name);
            for (G * p : {&g, &none})
              {
                xml(*p, file("names.xml"));
                G h = xml(file("names.xml"));
                EXPECT_EQ(describe(h), describe(*p));
              }
          }
}
