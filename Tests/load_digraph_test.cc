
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
 * @file load_digraph_test.cc
 * @brief Tests for Load Digraph
 */

#include <gtest/gtest.h>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <utility>

#include "load_digraph.H"
#include "marked_numbers.H"

using namespace Aleph;

namespace
{
std::string make_nodes_csv()
{
  return
    "id|plazo|class|f3|nes|power|label\n"  // header (ignored)
    "A|cp|it|x|12|5|Alpha\n"
    "B|mp|ef|x|34|7|Beta\n"
    "C|lp|pp|x|56|9|Gamma\n";
}

std::string make_arcs_csv()
{
  return
    "A B\n"
    "B C\n"
    "C A\n"; // completes a cycle
}
} // namespace

struct FlagReset
{
  bool wp = with_power;
  bool wn = with_nes;
  bool on = only_num;
  bool wc = with_class;
  size_t fs = font_size;
  bool vl = vertical;

  FlagReset()
  {
    with_power = false;
    with_nes = false;
    only_num = false;
    with_class = false;
    font_size = 6;
    vertical = true;
  }

  ~FlagReset()
  {
    with_power = wp;
    with_nes = wn;
    only_num = on;
    with_class = wc;
    font_size = fs;
    vertical = vl;
  }
};

TEST(LoadDigraph, LoadsNodesAndArcsAndSkipsShortRows)
{
  FlagReset _;
  std::stringstream nodes(make_nodes_csv());
  nodes << "Z|cp|it\n"; // malformed, should be skipped
  std::stringstream arcs(make_arcs_csv());

  Digrafo g;
  load_digraph(g, nodes, arcs);

  EXPECT_EQ(g.get_num_nodes(), 3U);
  EXPECT_EQ(g.get_num_arcs(), 3U);

  auto *a = search_node(g, "A");
  ASSERT_NE(a, nullptr);
  EXPECT_EQ(a->get_info().first, "A");
  EXPECT_EQ(a->get_info().second[6], "Alpha");
}

TEST(LoadDigraph, CreatesMissingNodesWhenParsingArcs)
{
  FlagReset _;
  std::stringstream nodes;  // empty -> no nodes added
  std::stringstream arcs;
  arcs << "X Y\n";

  Digrafo g;
  load_digraph(g, nodes, arcs);

  EXPECT_EQ(g.get_num_nodes(), 2U);
  EXPECT_EQ(g.get_num_arcs(), 1U);

  // Nodes created from arcs have empty fields
  auto *x = search_node(g, "X");
  ASSERT_NE(x, nullptr);
  EXPECT_TRUE(x->get_info().second.is_empty());
}

TEST(LoadDigraph, EmptyInputsProduceEmptyGraph)
{
  FlagReset _;
  std::stringstream nodes;
  std::stringstream arcs;

  Digrafo g;
  load_digraph(g, nodes, arcs);

  EXPECT_EQ(g.get_num_nodes(), 0U);
  EXPECT_EQ(g.get_num_arcs(), 0U);
}

TEST(LoadDigraph, LinesWithExtraSeparatorsAreIgnored)
{
  FlagReset _;
  std::stringstream nodes;
  nodes << "id|plazo|class|f3|nes|power|label\n"; // header
  nodes << "D|||\n"; // too few fields
  nodes << "E|cp|it|x|44|11|Echo\n"; // valid

  std::stringstream arcs;
  arcs << "D E\n"; // arc creates D with empty fields

  Digrafo g;
  load_digraph(g, nodes, arcs);

  EXPECT_EQ(g.get_num_nodes(), 2U);
  EXPECT_EQ(g.get_num_arcs(), 1U);

  auto *d = search_node(g, "D");
  ASSERT_NE(d, nullptr);
  EXPECT_TRUE(d->get_info().second.is_empty()); // created from arc, ignored bad row

  auto *e = search_node(g, "E");
  ASSERT_NE(e, nullptr);
  EXPECT_EQ(e->get_info().second.size(), 7U); // valid row stored
}

TEST(GenerateDotFile, ProducesWarningWhenCycleExists)
{
  FlagReset _;
  std::stringstream nodes(make_nodes_csv());
  std::stringstream arcs(make_arcs_csv()); // cycle
  Digrafo g;
  load_digraph(g, nodes, arcs);

  // Configure flags
  with_power = true;
  with_nes = true;
  only_num = false;
  with_class = true;
  font_size = 8;

  std::stringstream out;
  generate_dot_file(g, out);
  const auto dot = out.str();

  EXPECT_NE(dot.find("WARNING: Cycle detected"), std::string::npos);
  EXPECT_NE(dot.find("A [color=Green"), std::string::npos);
  EXPECT_NE(dot.find("\\nP=5"), std::string::npos);
  EXPECT_NE(dot.find("\\n12%"), std::string::npos);
  EXPECT_NE(dot.find("shape = box"), std::string::npos);
}

TEST(GenerateDotFile, EmitsTopologicalRanksWhenAcyclic)
{
  FlagReset _;
  std::stringstream nodes(make_nodes_csv());
  std::stringstream arcs;
  arcs << "A B\n"
       << "A C\n"; // DAG
  Digrafo g;
  load_digraph(g, nodes, arcs);

  with_power = false;
  with_nes = false;
  only_num = true;
  with_class = false;
  font_size = 6;

  std::stringstream out;
  generate_dot_file(g, out);
  const auto dot = out.str();

  EXPECT_EQ(dot.find("WARNING: Cycle detected"), std::string::npos);
  EXPECT_NE(dot.find("{ rank = same;"), std::string::npos);
  EXPECT_NE(dot.find("A -> B"), std::string::npos);
  EXPECT_NE(dot.find("A -> C"), std::string::npos);
}

TEST(GenerateDotFile, RespectsOnlyNumFlagWhenTrue)
{
  FlagReset _;
  std::stringstream nodes(make_nodes_csv());
  std::stringstream arcs;
  arcs << "A B\n"; // simple DAG
  Digrafo g;
  load_digraph(g, nodes, arcs);

  only_num = true;
  with_power = false;
  with_nes = false;
  with_class = false;
  font_size = 10;

  std::stringstream out;
  generate_dot_file(g, out);
  const auto dot = out.str();

  // Should not include labels or power/nes when only_num is true
  EXPECT_EQ(dot.find("Alpha"), std::string::npos);
  EXPECT_EQ(dot.find("P="), std::string::npos);
  EXPECT_EQ(dot.find("%"), std::string::npos);
  EXPECT_NE(dot.find("fontsize = 10"), std::string::npos);
}

// An id that DOT does not take as it is goes between quotes: without them,
// part-2 was two nodes, and Node gave attributes to every one
TEST(GenerateDotFile, QuotesAnIdOnlyIfDotNeedsIt)
{
  const std::pair<const char *, const char *> ids[] =
    {{"A", "A"}, {"part_2", "part_2"}, {"_", "_"}, {"12", "12"}, {"nodes", "nodes"}, {"Z9", "Z9"},
     {"part-2", "\"part-2\""}, {"-2", "\"-2\""}, {"12a", "\"12a\""}, {"a b", "\"a b\""}, {"", "\"\""},
     {"node", "\"node\""}, {"Node", "\"Node\""}, {"SUBGRAPH", "\"SUBGRAPH\""}, {"strict", "\"strict\""},
     {"The \"Start\"", "\"The \\\"Start\\\"\""}, {"a\\b", "\"a\\\\b\""}, {"a\\", "\"a\\\\\""},
     {"a\\\\", "\"a\\\\\\\\\""}, {"a\\\"", "\"a\\\\\\\"\""}, {"\xc3\xb1", "\"\xc3\xb1\""}};
  for (const auto & [id, written] : ids)
    {
      std::ostringstream out;
      write_dot_id(out, id);
      EXPECT_EQ(out.str(), written);
    }

  FlagReset _;
  std::stringstream nodes(make_nodes_csv()), arcs("A part-2\npart-2 B\n");
  Digrafo g;
  load_digraph(g, nodes, arcs);
  std::stringstream out;
  generate_dot_file(g, out);
  const auto dot = out.str();
  for (const char * line : {"\"part-2\" [ label=\"part-2\" ]\n", "A -> \"part-2\"\n", "\"part-2\" -> B\n",
                            "{ rank = same; \n\"part-2\" }\n"})
    EXPECT_NE(dot.find(line), std::string::npos) << line << dot;
}

namespace
{
  /// The id that Graphviz reads from one that is written in DOT: between
  /// quotes, a backslash takes the next character, and stays unless that is a
  /// quote. An empty text and false if the quotes are wrong
  std::pair<std::string, bool> id_that_graphviz_reads(const std::string & written)
  {
    if (written.empty() or written[0] != '"')
      return {written, not written.empty()};
    std::string id;
    for (size_t i = 1; i < written.size(); ++i)
      if (written[i] == '"')
        return {id, i + 1 == written.size()};
      else if (written[i] != '\\')
        id += written[i];
      else if (++i < written.size())
        id += written[i] == '"' ? "\"" : std::string("\\") + written[i];
    return {"", false};
  }
} // namespace

// Two ids are two nodes: every text of up to six characters of a quote, a
// backslash and a letter. An id with one backslash at the end was the same
// node as one with two
TEST(GenerateDotFile, EachIdIsANodeOfItsOwn)
{
  DynSetTree<std::string> nodes;
  size_t ids = 0;
  size_t texts = 1; // of that length
  for (size_t length = 0; length <= 6; ++length, texts *= 3)
    for (size_t k = 0; k < texts; ++k, ++ids)
      {
        std::string id;
        for (size_t i = 0, rest = k; i < length; ++i, rest /= 3)
          id += "\"\\a"[rest % 3];
        std::ostringstream out;
        write_dot_id(out, id);
        const auto [node, whole] = id_that_graphviz_reads(out.str());
        ASSERT_TRUE(whole) << id << " is written " << out.str();
        ASSERT_NE(nodes.insert(node), nullptr) << id << " is the node of another id, " << node;
      }
  EXPECT_EQ(ids, 1093u);
  EXPECT_EQ(nodes.size(), ids);
}

// A quote in the id or in a field ended the label, and Graphviz rejected
// the file
TEST(GenerateDotFile, EscapesTheQuotesOfALabel)
{
  FlagReset _;
  with_power = with_nes = true;
  std::stringstream nodes("header\nThe \"A\"|cp|it|x|1\"2|\"5|\"Alpha\\\n"), arcs("");
  Digrafo g;
  load_digraph(g, nodes, arcs);
  std::stringstream out;
  generate_dot_file(g, out);
  EXPECT_NE(out.str().find("label=\"The \\\"A\\\"\\n\\\"Alpha\\\\\\nP=\\\"5\\n1\\\"2%\" "), std::string::npos) << out.str();
}

// A node that only an arc names has no fields, and reading them threw: a
// digraph loaded from its arcs alone could not be written
TEST(GenerateDotFile, WritesTheNodesThatOnlyTheArcsName)
{
  FlagReset _;
  for (const char * text : {"1 2\n2 3\n1 3\n", "1 2\n2 1\n", "A 2\n2 A\n"})
    for (int flags = 0; flags < 16; ++flags)
      {
        SCOPED_TRACE(testing::Message() << text << "flags " << flags);
        std::stringstream nodes(make_nodes_csv()), arcs(text);
        Digrafo g;
        load_digraph(g, nodes, arcs);
        only_num = (flags & 1) != 0;
        with_power = (flags & 2) != 0;
        with_nes = (flags & 4) != 0;
        with_class = (flags & 8) != 0;

        std::stringstream out;
        ASSERT_NO_THROW(generate_dot_file(g, out));
        const auto dot = out.str();
        EXPECT_NE(dot.find("2 [ label=\"2\" ]\n"), std::string::npos) << dot;
        EXPECT_NE(dot.find("A [color=Green label=\"A"), std::string::npos) << dot;
        EXPECT_EQ(dot.find("color= "), std::string::npos) << dot; // no color is no attribute
      }
}

// ==================== Additional Tests ====================

TEST(Split, BasicSplitWithSingleSeparator)
{
  DynDlist<std::string> words;
  split("a|b|c", "|", words);
  ASSERT_EQ(words.size(), 3U);
  EXPECT_EQ(words[0], "a");
  EXPECT_EQ(words[1], "b");
  EXPECT_EQ(words[2], "c");
}

TEST(Split, SplitWithMultipleSeparators)
{
  DynDlist<std::string> words;
  split("a,b c d", " ,", words);
  ASSERT_EQ(words.size(), 4U);
  EXPECT_EQ(words[0], "a");
  EXPECT_EQ(words[1], "b");
  EXPECT_EQ(words[2], "c");
  EXPECT_EQ(words[3], "d");
}

TEST(Split, EmptyString)
{
  DynDlist<std::string> words;
  split("", "|", words);
  EXPECT_EQ(words.size(), 0U);
}

TEST(Split, OnlySeparators)
{
  DynDlist<std::string> words;
  split("|||", "|", words);
  EXPECT_EQ(words.size(), 0U);
}

TEST(Split, NoSeparatorsFound)
{
  DynDlist<std::string> words;
  split("hello", "|", words);
  ASSERT_EQ(words.size(), 1U);
  EXPECT_EQ(words[0], "hello");
}

TEST(Split, LeadingAndTrailingSeparators)
{
  DynDlist<std::string> words;
  split("|a|b|", "|", words);
  ASSERT_EQ(words.size(), 2U);
  EXPECT_EQ(words[0], "a");
  EXPECT_EQ(words[1], "b");
}

TEST(EqualNode, ComparesById)
{
  Equal_Node eq;
  DynDlist<std::string> fields1, fields2;
  fields1.append("x");
  fields2.append("y");

  Info_Nodo n1("A", fields1);
  Info_Nodo n2("A", fields2);
  Info_Nodo n3("B", fields1);

  EXPECT_TRUE(eq(n1, n2));  // Same ID, different fields
  EXPECT_FALSE(eq(n1, n3)); // Different IDs
}

TEST(LoadDigraph, ArcsWithCommaSeparator)
{
  FlagReset _;
  std::stringstream nodes;
  std::stringstream arcs;
  arcs << "X,Y\n"   // comma-separated
       << "Y Z\n";  // space-separated

  Digrafo g;
  load_digraph(g, nodes, arcs);

  EXPECT_EQ(g.get_num_nodes(), 3U);
  EXPECT_EQ(g.get_num_arcs(), 2U);
}

TEST(LoadDigraph, DuplicateNodeIdsInArcs)
{
  FlagReset _;
  std::stringstream nodes(make_nodes_csv());
  std::stringstream arcs;
  arcs << "A A\n";  // Self-loop

  Digrafo g;
  load_digraph(g, nodes, arcs);

  EXPECT_EQ(g.get_num_nodes(), 3U);
  EXPECT_EQ(g.get_num_arcs(), 1U);

  // Verify self-loop
  bool found_self_loop = false;
  for (Arc_Iterator<Digrafo> it(g); it.has_curr(); it.next_ne())
    {
      auto *a = it.get_curr();
      if (g.get_src_node(a) == g.get_tgt_node(a))
        found_self_loop = true;
    }
  EXPECT_TRUE(found_self_loop);
}

TEST(LoadDigraph, MultipleArcsWithSameEndpoints)
{
  FlagReset _;
  std::stringstream nodes;
  std::stringstream arcs;
  arcs << "A B\n"
       << "A B\n";  // Duplicate arc

  Digrafo g;
  load_digraph(g, nodes, arcs);

  EXPECT_EQ(g.get_num_nodes(), 2U);
  EXPECT_EQ(g.get_num_arcs(), 2U);  // Both arcs are inserted
}

TEST(GenerateDotFile, AllColorsAndShapes)
{
  FlagReset _;
  std::stringstream nodes;
  nodes << "id|plazo|class|f3|nes|power|label\n"
        << "A|cp|it|x|10|1|Node1\n"   // Green, box
        << "B|mp|ef|x|20|2|Node2\n"   // Yellow, ellipse
        << "C|lp|pp|x|30|3|Node3\n"   // Red, hexagon
        << "D|unknown|unknown|x|40|4|Node4\n";  // Unknown color/shape

  std::stringstream arcs;
  arcs << "A B\n"
       << "B C\n"
       << "C D\n";

  Digrafo g;
  load_digraph(g, nodes, arcs);

  with_power = true;
  with_nes = true;
  with_class = true;
  only_num = false;
  font_size = 12;

  std::stringstream out;
  generate_dot_file(g, out);
  const auto dot = out.str();

  // Check all colors
  EXPECT_NE(dot.find("A [color=Green"), std::string::npos);
  EXPECT_NE(dot.find("B [color=Yellow"), std::string::npos);
  EXPECT_NE(dot.find("C [color=Red"), std::string::npos);

  // Check all shapes
  EXPECT_NE(dot.find("shape = box"), std::string::npos);
  EXPECT_NE(dot.find("shape = ellipse"), std::string::npos);
  EXPECT_NE(dot.find("shape = hexagon"), std::string::npos);

  // Check power and NES
  EXPECT_NE(dot.find("P=1"), std::string::npos);
  EXPECT_NE(dot.find("P=2"), std::string::npos);
  EXPECT_NE(dot.find("10%"), std::string::npos);
  EXPECT_NE(dot.find("20%"), std::string::npos);
}

TEST(GenerateDotFile, SingleNodeGraph)
{
  FlagReset _;
  std::stringstream nodes;
  nodes << "id|plazo|class|f3|nes|power|label\n"
        << "X|cp|it|x|50|5|Single\n";
  std::stringstream arcs;

  Digrafo g;
  load_digraph(g, nodes, arcs);

  only_num = false;

  std::stringstream out;
  generate_dot_file(g, out);
  const auto dot = out.str();

  EXPECT_NE(dot.find("X [color=Green"), std::string::npos);
  EXPECT_NE(dot.find("Single"), std::string::npos);
  EXPECT_EQ(dot.find("->"), std::string::npos);  // No arcs
}

TEST(GenerateDotFile, DisconnectedComponents)
{
  FlagReset _;
  std::stringstream nodes;
  nodes << "id|plazo|class|f3|nes|power|label\n"
        << "A|cp|it|x|10|1|A\n"
        << "B|mp|ef|x|20|2|B\n"
        << "C|lp|pp|x|30|3|C\n"
        << "D|cp|it|x|40|4|D\n";
  std::stringstream arcs;
  arcs << "A B\n"
       << "C D\n";  // Two disconnected components

  Digrafo g;
  load_digraph(g, nodes, arcs);

  only_num = false;

  std::stringstream out;
  generate_dot_file(g, out);
  const auto dot = out.str();

  EXPECT_EQ(dot.find("WARNING: Cycle"), std::string::npos);
  EXPECT_NE(dot.find("A -> B"), std::string::npos);
  EXPECT_NE(dot.find("C -> D"), std::string::npos);
}

TEST(SearchNode, FindsExistingNode)
{
  Digrafo g;
  g.insert_node(Info_Nodo("existing", DynDlist<std::string>()));

  auto *found = search_node(g, "existing");
  ASSERT_NE(found, nullptr);
  EXPECT_EQ(found->get_info().first, "existing");

  // Verify no new nodes were created
  EXPECT_EQ(g.get_num_nodes(), 1U);
}

TEST(SearchNode, CreatesNewNodeIfNotFound)
{
  Digrafo g;

  auto *created = search_node(g, "new_node");
  ASSERT_NE(created, nullptr);
  EXPECT_EQ(created->get_info().first, "new_node");
  EXPECT_TRUE(created->get_info().second.is_empty());
  EXPECT_EQ(g.get_num_nodes(), 1U);
}

TEST(MinNodeFields, HasCorrectValue)
{
  EXPECT_EQ(MIN_NODE_FIELDS, 7U);
}

TEST(LoadDigraph, LargeGraph)
{
  FlagReset _;
  std::stringstream nodes;
  nodes << "id|plazo|class|f3|nes|power|label\n";

  constexpr size_t NUM_NODES = 100;
  for (size_t i = 0; i < NUM_NODES; ++i)
    {
      nodes << "N" << i << "|cp|it|x|10|5|Node" << i << "\n";
    }

  std::stringstream arcs;
  for (size_t i = 0; i < NUM_NODES - 1; ++i)
    {
      arcs << "N" << i << " N" << (i + 1) << "\n";
    }

  Digrafo g;
  load_digraph(g, nodes, arcs);

  EXPECT_EQ(g.get_num_nodes(), NUM_NODES);
  EXPECT_EQ(g.get_num_arcs(), NUM_NODES - 1);

  // Verify it's a chain (DAG)
  std::stringstream out;
  generate_dot_file(g, out);
  const auto dot = out.str();
  EXPECT_EQ(dot.find("WARNING: Cycle"), std::string::npos);
}

// With the lines of Windows, the last field of each one had its carriage
// return: the arc led to a node `B\r`, and not to `B`
// The size of the letters is a number of DOT, and not one of a region
TEST(LoadDigraph, TheSizeOfTheLettersIsTheSameInAnyRegion)
{
  FlagReset _;
  font_size = 1234;
  Digrafo g;
  std::ostringstream out;
  out.imbue(marked_numbers::locale_with('.', ','));
  generate_dot_file(g, out);
  EXPECT_NE(out.str().find("fontsize = 1234\n"), std::string::npos) << out.str();
}

TEST(LoadDigraph, TheLinesOfWindowsAreThoseOfUnix)
{
  FlagReset _;
  auto load = [] (const std::string & nodes, const std::string & arcs)
    {
      Digrafo g;
      std::istringstream nodes_input(nodes), arcs_input(arcs);
      load_digraph(g, nodes_input, arcs_input);
      std::string s;
      for (Node_Iterator<Digrafo> it(g); it.has_curr(); it.next_ne())
        {
          s += it.get_curr()->get_info().first;
          for (auto f = it.get_curr()->get_info().second.get_it(); f.has_curr(); f.next_ne())
            s += '|' + f.get_curr();
          s += '\n';
        }
      for (Arc_Iterator<Digrafo> it(g); it.has_curr(); it.next_ne())
        s += g.get_src_node(it.get_curr())->get_info().first + "->"
             + g.get_tgt_node(it.get_curr())->get_info().first + '\n';
      return s;
    };
  auto windows = [] (const std::string & text)
    {
      std::string s;
      for (const char c : text)
        s += c == '\n' ? "\r\n" : std::string(1, c);
      return s;
    };

  // The last field of C is empty
  const std::string nodes = "header\nA|1|2|3|4|5|6\nB|1|2|3|4|5|7\nC|1|2|3|4|5|\n\n";
  const std::string arcs = "A B\nB,A\n\nA D\n";
  const std::string want = "A|A|1|2|3|4|5|6\nB|B|1|2|3|4|5|7\nC|C|1|2|3|4|5|\nD\nA->B\nB->A\nA->D\n";
  EXPECT_EQ(load(nodes, arcs), want);
  EXPECT_EQ(load(windows(nodes), windows(arcs)), want);
  EXPECT_EQ(load(windows(nodes), "A B\r\nB,A\r\nA D\r"), want) << "without its last end of line";
}

// An empty field was left out, and those after it took the numbers of
// others. Every row with 7 to 9 fields, each one empty or not
TEST(LoadDigraph, AnEmptyFieldKeepsItsPlace)
{
  for (size_t many = MIN_NODE_FIELDS; many <= 9; ++many)
    for (unsigned empty = 0; empty < 1u << (many - 1); ++empty) // all but the ID
      {
        std::string row = "A";
        for (size_t i = 1; i < many; ++i)
          row += '|' + (((empty >> (i - 1)) & 1) != 0 ? "" : std::to_string(i));
        std::istringstream nodes("header\n" + row + "\n"), arcs("");
        Digrafo g;
        load_digraph(g, nodes, arcs);
        ASSERT_EQ(g.get_num_nodes(), 1u) << row;
        const auto & fields = g.get_first_node()->get_info().second;
        ASSERT_EQ(fields.size(), many) << row;
        std::string got;
        for (auto it = fields.get_it(); it.has_curr(); it.next_ne())
          got += (it.get_pos() == 0 ? "" : "|") + it.get_curr();
        EXPECT_EQ(got, row);
      }
}

namespace
{
  // A stream that fails, as a disk may, after a text
  struct Failing_Buffer : std::streambuf
  {
    std::string text;
    explicit Failing_Buffer(std::string t) : text(std::move(t)) { setg(text.data(), text.data(), text.data() + text.size()); }
    int_type underflow() override { throw std::runtime_error("the disk"); } // which sets badbit
  };

  // Loads both streams in a digraph with a node and an arc, and checks that
  // it throws an E and that the digraph is as it was
  template <class E>
  void expect_nothing_loaded(std::istream & nodes, std::istream & arcs, const std::string & what)
  {
    Digrafo g;
    auto z = search_node(g, "Z");
    g.insert_arc(z, z);
    EXPECT_THROW(load_digraph(g, nodes, arcs), E) << what;
    EXPECT_EQ(g.get_num_nodes(), 1u) << what;
    EXPECT_EQ(g.get_num_arcs(), 1u) << what;
  }
}

// Two rows with the same ID gave two nodes, and the DOT of the digraph, one
TEST(LoadDigraph, AnIdOfTwoNodesIsRefused)
{
  const std::string rest = "|1|2|3|4|5|6\n";
  for (const std::string & rows : {"A" + rest + "A" + rest, "A" + rest + "B" + rest + "A" + rest,
                                   "Z" + rest, rest})
    {
      std::istringstream nodes("header\n" + rows), arcs("A B\n");
      expect_nothing_loaded<std::domain_error>(nodes, arcs, rows);
    }

  // Rows that are skipped have no ID, and the arcs name each node many times
  std::istringstream nodes("header\nA|1\nA" + rest + "A|2\nB" + rest), arcs("A B\nB A\nA A\n");
  Digrafo g;
  load_digraph(g, nodes, arcs);
  EXPECT_EQ(g.get_num_nodes(), 2u);
  EXPECT_EQ(g.get_num_arcs(), 3u);
}

// A stream that failed gave the part that was read, as if it had no more
TEST(LoadDigraph, AStreamThatFailsLoadsNothing)
{
  const std::string rows = "header\nA|1|2|3|4|5|6\nB|1|2|3|4|5|6\n", ends = "A B\nB A\n";
  for (size_t cut = 0; cut <= rows.size(); cut += 5)
    {
      Failing_Buffer buffer(rows.substr(0, cut));
      std::istream nodes(&buffer);
      std::istringstream arcs(ends);
      expect_nothing_loaded<std::runtime_error>(nodes, arcs, "nodes " + std::to_string(cut));
    }
  for (size_t cut = 0; cut <= ends.size(); ++cut)
    {
      Failing_Buffer buffer(ends.substr(0, cut));
      std::istream arcs(&buffer);
      std::istringstream nodes(rows);
      expect_nothing_loaded<std::runtime_error>(nodes, arcs, "arcs " + std::to_string(cut));
    }

  // The state of a stream may say from the start that it cannot be read
  for (const std::ios_base::iostate state : {std::ios_base::failbit, std::ios_base::badbit | std::ios_base::eofbit})
    for (const bool in_the_nodes : {true, false})
      {
        std::istringstream nodes(rows), arcs(ends);
        (in_the_nodes ? nodes : arcs).setstate(state);
        expect_nothing_loaded<std::runtime_error>(nodes, arcs, "a state");
      }

  // A file that was not opened, or that was closed, reads as an empty one
  for (const bool ask : {true, false})
    for (const bool in_the_nodes : {true, false})
      {
        std::ifstream none;
        if (ask)
          none.open("/a/file/that/does/not/exist");
        std::istringstream nodes(rows), arcs(ends);
        expect_nothing_loaded<std::runtime_error>(in_the_nodes ? static_cast<std::istream &>(none) : nodes,
                                                  in_the_nodes ? static_cast<std::istream &>(arcs) : none,
                                                  "no file");
      }
}

// A buffer of a class that derives from that of a file, which is closed, but
// has its text in memory
TEST(LoadDigraph, ABufferThatDerivesFromThatOfAFile)
{
  struct In_Memory : std::filebuf
  {
    std::string text;

    explicit In_Memory(std::string t) : text(std::move(t))
    {
      setg(text.data(), text.data(), text.data() + text.size());
    }

    int_type underflow() override { return traits_type::eof(); }
  };

  In_Memory nodes("header\nA|1|2|3|4|5|6\nB|1|2|3|4|5|6\n"), arcs("A B\n");
  ASSERT_FALSE(nodes.is_open());
  std::istream nodes_input(&nodes), arcs_input(&arcs);
  Digrafo g;
  EXPECT_NO_THROW(load_digraph(g, nodes_input, arcs_input));
  EXPECT_EQ(g.get_num_nodes(), 2u);
  EXPECT_EQ(g.get_num_arcs(), 1u);
}

// The flag that sets the layout did not change it
TEST(GenerateDotFile, TheLayoutIsVerticalOrHorizontal)
{
  FlagReset _;
  Digrafo g;
  g.insert_arc(search_node(g, "A"), search_node(g, "B"));
  for (const bool down : {true, false})
    {
      vertical = down;
      std::ostringstream out;
      generate_dot_file(g, out);
      EXPECT_EQ(out.str().find("rankdir = LR\n") != std::string::npos, not down) << out.str();
    }
}

// Graphviz cannot read a file with a NUL character
TEST(GenerateDotFile, ANulCharacterIsRefused)
{
  FlagReset _;
  for (const bool in_the_id : {true, false})
    {
      Digrafo g;
      auto p = search_node(g, in_the_id ? std::string("a\0z", 3) : "a");
      for (int i = 0; i < 7; ++i)
        p->get_info().second.append(in_the_id ? "x" : std::string("a\0z", 3));
      std::ostringstream out;
      EXPECT_THROW(generate_dot_file(g, out), std::domain_error) << in_the_id;
    }

  // the name goes also in the warning of a cycle, in a comment
  only_num = true;
  Digrafo g;
  auto p = search_node(g, "a");
  for (int i = 0; i < 7; ++i)
    p->get_info().second.append(std::string("a\0z", 3));
  std::ostringstream out;
  EXPECT_NO_THROW(generate_dot_file(g, out)) << "the name goes nowhere";
  g.insert_arc(p, p);
  EXPECT_THROW(generate_dot_file(g, out), std::domain_error);
}

// The warning of a cycle is a comment, which an end of line ends: the rest
// of a name of two lines was read as DOT
TEST(GenerateDotFile, TheWarningOfACycleIsALine)
{
  FlagReset _;
  Digrafo g;
  auto p = search_node(g, "a\nb");
  for (int i = 0; i < 7; ++i)
    p->get_info().second.append("one\ntwo");
  g.insert_arc(p, p);
  std::ostringstream out;
  generate_dot_file(g, out);
  EXPECT_NE(out.str().find("\n// WARNING: Cycle detected in (a b)one two->(a b)one two\n"), std::string::npos)
    << out.str();
}
