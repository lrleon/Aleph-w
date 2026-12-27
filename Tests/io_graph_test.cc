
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


/** @file io_graph_test.cc
 *  @brief Comprehensive unit tests for io_graph.H
 */

#include <gtest/gtest.h>
#include <sstream>
#include <cstdio>
#include <algorithm>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <io_graph.H>
#include <tpl_graph.H>
#include "marked_numbers.H"
#if defined(_WIN32)
#  include <process.h>
#else
#  include <unistd.h>
#endif

using namespace Aleph;

namespace
{
/// Process ID of the current process, portable across POSIX and Windows.
/// Shared by `IOGraphTest` and `IODigraphTest` below to build a
/// unique-per-process temp file name in their `SetUp()`: each `TEST_F`
/// runs as its own process (`gtest_discover_tests`), and CI runs ctest
/// with `--parallel`, so a name that is only unique *within* a process
/// (e.g. a plain, unseeded `rand()`, which returns the same value in
/// every freshly-launched process) is not enough to keep two
/// concurrently-running test cases from racing on the same file.
long long process_id() noexcept
{
#if defined(_WIN32)
  return static_cast<long long>(_getpid());
#else
  return static_cast<long long>(getpid());
#endif
}

/// A place where so many characters fit, and no more, as a disk that fills
class Limited_Place : public std::streambuf
{
  size_t left;
  std::string got;

protected:
  int_type overflow(int_type c) override
  {
    if (traits_type::eq_int_type(c, traits_type::eof()))
      return traits_type::not_eof(c);
    const char one = traits_type::to_char_type(c);
    return xsputn(&one, 1) == 1 ? c : traits_type::eof();
  }

  std::streamsize xsputn(const char * s, std::streamsize n) override
  {
    const size_t k = std::min(static_cast<size_t>(n), left);
    got.append(s, k);
    left -= k;
    return static_cast<std::streamsize>(k);
  }

public:
  /// For n characters
  explicit Limited_Place(const size_t n) : left(n) {}

  /// What went in
  [[nodiscard]] const std::string & written() const { return got; }
};

/// A place that takes every character, but says that they went out only if
/// they are no more than so many, as a disk that fills behind a cache
class Cached_Place : public std::stringbuf
{
  size_t room;

protected:
  int sync() override { return str().size() <= room ? 0 : -1; }

public:
  /// For n characters
  explicit Cached_Place(const size_t n) : room(n) {}
};

/// Writes the info of a node or of an arc in a line, and does not flush it
struct Store_Line
{
  template <class GT, class Item>
  void operator () (std::ostream & out, GT &, Item * item) const { out << item->get_info() << '\n'; }

  template <class GT, class Item>
  void operator () (std::ofstream &, GT &, Item *) const {}
};
}  // namespace

//============================================================================
// Test Fixtures
//============================================================================

class IOGraphTest : public ::testing::Test
{
protected:
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<double>>;
  using Node = Graph::Node;
  using Arc = Graph::Arc;
  
  void SetUp() override
  {
    // Create a simple graph:
    // 0 --1.5--> 1 --2.5--> 2
    //            |
    //           3.5
    //            v
    //            3
    
    n0 = g.insert_node(100);
    n1 = g.insert_node(200);
    n2 = g.insert_node(300);
    n3 = g.insert_node(400);
    
    g.insert_arc(n0, n1, 1.5);
    g.insert_arc(n1, n2, 2.5);
    g.insert_arc(n1, n3, 3.5);
    
    // Unique per test case and process (see the `process_id()` comment
    // above for why a plain rand() is not enough).
    const auto *test_info = ::testing::UnitTest::GetInstance()->current_test_info();
    std::string base = std::string("aleph_io_graph_test_") + test_info->name() + "_" +
                        std::to_string(process_id());
    for (auto &ch : base)
      if (ch == '/' or ch == '\\' or ch == ' ')
        ch = '_';

    binary_file = (std::filesystem::temp_directory_path() / (base + ".bin")).string();
    text_file = (std::filesystem::temp_directory_path() / (base + ".txt")).string();
  }
  
  void TearDown() override
  {
    std::remove(binary_file.c_str());
    std::remove(text_file.c_str());
  }
  
  // Helper to collect node values
  std::vector<int> get_node_values(Graph & graph)
  {
    std::vector<int> values;
    for (typename Graph::Node_Iterator it(graph); it.has_curr(); it.next())
      values.push_back(it.get_curr()->get_info());
    std::sort(values.begin(), values.end());
    return values;
  }
  
  // Helper to collect arc values
  std::vector<double> get_arc_values(Graph & graph)
  {
    std::vector<double> values;
    for (typename Graph::Arc_Iterator it(graph); it.has_curr(); it.next())
      values.push_back(it.get_curr()->get_info());
    std::sort(values.begin(), values.end());
    return values;
  }
  
  Graph g;
  Node *n0, *n1, *n2, *n3;
  std::string binary_file;
  std::string text_file;
};

//============================================================================
// Constructor Tests
//============================================================================

TEST_F(IOGraphTest, ConstructFromReference)
{
  IO_Graph<Graph> io(g);
  EXPECT_FALSE(io.is_verbose());
}

TEST_F(IOGraphTest, ConstructFromPointer)
{
  IO_Graph<Graph> io(&g);
  EXPECT_FALSE(io.is_verbose());
}

TEST_F(IOGraphTest, VerboseMode)
{
  IO_Graph<Graph> io(g);
  
  EXPECT_FALSE(io.is_verbose());
  
  io.set_verbose(true);
  EXPECT_TRUE(io.is_verbose());
  
  io.set_verbose(false);
  EXPECT_FALSE(io.is_verbose());
}

//============================================================================
// Binary Mode Tests
//============================================================================

TEST_F(IOGraphTest, SaveAndLoadBinary)
{
  IO_Graph<Graph> io(g);
  
  // Save
  {
    std::ofstream out(binary_file, std::ios::binary);
    ASSERT_TRUE(out.is_open());
    io.save(out);
  }
  
  // Load into new graph
  Graph g2;
  IO_Graph<Graph> io2(g2);
  
  {
    std::ifstream in(binary_file, std::ios::binary);
    ASSERT_TRUE(in.is_open());
    io2.load(in);
  }
  
  // Verify
  EXPECT_EQ(g2.get_num_nodes(), 4u);
  EXPECT_EQ(g2.get_num_arcs(), 3u);
}

TEST_F(IOGraphTest, BinaryPreservesNodeData)
{
  IO_Graph<Graph> io(g);
  
  // Save
  {
    std::ofstream out(binary_file, std::ios::binary);
    io.save(out);
  }
  
  // Load
  Graph g2;
  IO_Graph<Graph> io2(g2);
  
  {
    std::ifstream in(binary_file, std::ios::binary);
    io2.load(in);
  }
  
  EXPECT_EQ(get_node_values(g), get_node_values(g2));
}

TEST_F(IOGraphTest, BinaryPreservesArcData)
{
  IO_Graph<Graph> io(g);
  
  // Save
  {
    std::ofstream out(binary_file, std::ios::binary);
    io.save(out);
  }
  
  // Load
  Graph g2;
  IO_Graph<Graph> io2(g2);
  
  {
    std::ifstream in(binary_file, std::ios::binary);
    io2.load(in);
  }
  
  EXPECT_EQ(get_arc_values(g), get_arc_values(g2));
}

//============================================================================
// Text Mode Tests
//============================================================================

TEST_F(IOGraphTest, SaveAndLoadText)
{
  IO_Graph<Graph> io(g);
  
  // Save
  {
    std::ofstream out(text_file);
    ASSERT_TRUE(out.is_open());
    io.save_in_text_mode(out);
  }
  
  // Load into new graph
  Graph g2;
  IO_Graph<Graph> io2(g2);
  
  {
    std::ifstream in(text_file);
    ASSERT_TRUE(in.is_open());
    io2.load_in_text_mode(in);
  }
  
  // Verify
  EXPECT_EQ(g2.get_num_nodes(), 4u);
  EXPECT_EQ(g2.get_num_arcs(), 3u);
}

TEST_F(IOGraphTest, TextPreservesNodeData)
{
  IO_Graph<Graph> io(g);
  
  // Save
  {
    std::ofstream out(text_file);
    io.save_in_text_mode(out);
  }
  
  // Load
  Graph g2;
  IO_Graph<Graph> io2(g2);
  
  {
    std::ifstream in(text_file);
    io2.load_in_text_mode(in);
  }
  
  EXPECT_EQ(get_node_values(g), get_node_values(g2));
}

TEST_F(IOGraphTest, TextModeToStringStream)
{
  IO_Graph<Graph> io(g);
  
  std::ostringstream out;
  io.save_in_text_mode(out);
  
  std::string content = out.str();
  
  // Should start with node count and arc count
  EXPECT_TRUE(content.find("4") != std::string::npos);  // 4 nodes
  EXPECT_TRUE(content.find("3") != std::string::npos);  // 3 arcs
}

//============================================================================
// Empty Graph Tests
//============================================================================

TEST_F(IOGraphTest, SaveAndLoadEmptyGraphBinary)
{
  Graph empty_g;
  IO_Graph<Graph> io(empty_g);
  
  // Save
  {
    std::ofstream out(binary_file, std::ios::binary);
    io.save(out);
  }
  
  // Load
  Graph g2;
  IO_Graph<Graph> io2(g2);
  
  {
    std::ifstream in(binary_file, std::ios::binary);
    io2.load(in);
  }
  
  EXPECT_EQ(g2.get_num_nodes(), 0u);
  EXPECT_EQ(g2.get_num_arcs(), 0u);
}

TEST_F(IOGraphTest, SaveAndLoadEmptyGraphText)
{
  Graph empty_g;
  IO_Graph<Graph> io(empty_g);
  
  // Save
  {
    std::ofstream out(text_file);
    io.save_in_text_mode(out);
  }
  
  // Load
  Graph g2;
  IO_Graph<Graph> io2(g2);
  
  {
    std::ifstream in(text_file);
    io2.load_in_text_mode(in);
  }
  
  EXPECT_EQ(g2.get_num_nodes(), 0u);
  EXPECT_EQ(g2.get_num_arcs(), 0u);
}

//============================================================================
// Single Node Graph Tests
//============================================================================

TEST_F(IOGraphTest, SaveAndLoadSingleNodeBinary)
{
  Graph single_g;
  single_g.insert_node(42);
  
  IO_Graph<Graph> io(single_g);
  
  // Save
  {
    std::ofstream out(binary_file, std::ios::binary);
    io.save(out);
  }
  
  // Load
  Graph g2;
  IO_Graph<Graph> io2(g2);
  
  {
    std::ifstream in(binary_file, std::ios::binary);
    io2.load(in);
  }
  
  EXPECT_EQ(g2.get_num_nodes(), 1u);
  EXPECT_EQ(g2.get_num_arcs(), 0u);
  
  typename Graph::Node_Iterator it(g2);
  EXPECT_EQ(it.get_curr()->get_info(), 42);
}

//============================================================================
// Digraph Tests
//============================================================================

class IODigraphTest : public ::testing::Test
{
protected:
  using Digraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  using Node = Digraph::Node;
  using Arc = Digraph::Arc;
  
  void SetUp() override
  {
    n0 = dg.insert_node(10);
    n1 = dg.insert_node(20);
    n2 = dg.insert_node(30);
    
    dg.insert_arc(n0, n1, 1);
    dg.insert_arc(n1, n2, 2);
    dg.insert_arc(n2, n0, 3);  // Cycle
    
    // Unique per test case and process (see the `process_id()` comment
    // near the top of the file for why a plain rand() is not enough).
    const auto *test_info = ::testing::UnitTest::GetInstance()->current_test_info();
    std::string base = std::string("aleph_io_digraph_test_") + test_info->name() + "_" +
                        std::to_string(process_id());
    for (auto &ch : base)
      if (ch == '/' or ch == '\\' or ch == ' ')
        ch = '_';

    binary_file = (std::filesystem::temp_directory_path() / (base + ".bin")).string();
    text_file = (std::filesystem::temp_directory_path() / (base + ".txt")).string();
  }
  
  void TearDown() override
  {
    std::remove(binary_file.c_str());
    std::remove(text_file.c_str());
  }
  
  Digraph dg;
  Node *n0, *n1, *n2;
  std::string binary_file;
  std::string text_file;
};

TEST_F(IODigraphTest, SaveAndLoadBinary)
{
  IO_Graph<Digraph> io(dg);
  
  // Save
  {
    std::ofstream out(binary_file, std::ios::binary);
    io.save(out);
  }
  
  // Load
  Digraph dg2;
  IO_Graph<Digraph> io2(dg2);
  
  {
    std::ifstream in(binary_file, std::ios::binary);
    io2.load(in);
  }
  
  EXPECT_EQ(dg2.get_num_nodes(), 3u);
  EXPECT_EQ(dg2.get_num_arcs(), 3u);
}

TEST_F(IODigraphTest, SaveAndLoadText)
{
  IO_Graph<Digraph> io(dg);
  
  // Save
  {
    std::ofstream out(text_file);
    io.save_in_text_mode(out);
  }
  
  // Load
  Digraph dg2;
  IO_Graph<Digraph> io2(dg2);
  
  {
    std::ifstream in(text_file);
    io2.load_in_text_mode(in);
  }
  
  EXPECT_EQ(dg2.get_num_nodes(), 3u);
  EXPECT_EQ(dg2.get_num_arcs(), 3u);
}

//============================================================================
// Default Functor Tests
//============================================================================

TEST(DftStoreNodeTest, TextMode)
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  Graph g;
  auto n = g.insert_node(12345);
  
  Dft_Store_Node<Graph> store;
  
  std::ostringstream ss;
  store(ss, g, n);
  
  EXPECT_TRUE(ss.str().find("12345") != std::string::npos);
}

TEST(DftStoreArcTest, TextMode)
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<double>>;
  Graph g;
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto a = g.insert_arc(n1, n2, 3.14159);
  
  Dft_Store_Arc<Graph> store;
  
  std::ostringstream ss;
  store(ss, g, a);
  
  EXPECT_TRUE(ss.str().find("3.14") != std::string::npos);
}

TEST(DftLoadNodeTest, TextMode)
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  Graph g;
  auto n = g.insert_node(0);
  
  Dft_Load_Node<Graph> load;
  
  std::istringstream ss("999");
  load(ss, g, n);
  
  EXPECT_EQ(n->get_info(), 999);
}

TEST(DftLoadArcTest, TextMode)
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<double>>;
  Graph g;
  auto n1 = g.insert_node(1);
  auto n2 = g.insert_node(2);
  auto a = g.insert_arc(n1, n2, 0.0);
  
  Dft_Load_Arc<Graph> load;
  
  std::istringstream ss("2.718");
  load(ss, g, a);
  
  EXPECT_NEAR(a->get_info(), 2.718, 0.001);
}

//============================================================================
// Setter Tests
//============================================================================

TEST_F(IOGraphTest, SetLoadNode)
{
  IO_Graph<Graph> io(g);
  Dft_Load_Node<Graph> ln;
  io.set_load_node(ln);  // Should not throw
  SUCCEED();
}

TEST_F(IOGraphTest, SetStoreNode)
{
  IO_Graph<Graph> io(g);
  Dft_Store_Node<Graph> sn;
  io.set_store_node(sn);  // Should not throw
  SUCCEED();
}

TEST_F(IOGraphTest, SetLoadArc)
{
  IO_Graph<Graph> io(g);
  Dft_Load_Arc<Graph> la;
  io.set_load_arc(la);  // Should not throw
  SUCCEED();
}

TEST_F(IOGraphTest, SetStoreArc)
{
  IO_Graph<Graph> io(g);
  Dft_Store_Arc<Graph> sa;
  io.set_store_arc(sa);  // Should not throw
  SUCCEED();
}

//============================================================================
// Error Handling Tests
//============================================================================

TEST_F(IOGraphTest, LoadFromBadFile)
{
  Graph g2;
  IO_Graph<Graph> io(g2);
  
  std::ifstream bad_file("/nonexistent_file_12345.bin", std::ios::binary);
  
  // Loading from a bad stream should throw
  EXPECT_THROW(io.load(bad_file), std::runtime_error);
}

TEST_F(IOGraphTest, LoadTextFromBadFile)
{
  Graph g2;
  IO_Graph<Graph> io(g2);
  
  std::ifstream bad_file("/nonexistent_file_12345.txt");
  
  EXPECT_THROW(io.load_in_text_mode(bad_file), std::runtime_error);
}

//============================================================================
// Round-Trip Tests
//============================================================================

TEST_F(IOGraphTest, MultipleRoundTripsBinary)
{
  // First save
  {
    IO_Graph<Graph> io(g);
    std::ofstream out(binary_file, std::ios::binary);
    io.save(out);
  }
  
  // First load
  Graph g2;
  {
    IO_Graph<Graph> io(g2);
    std::ifstream in(binary_file, std::ios::binary);
    io.load(in);
  }
  
  EXPECT_EQ(g2.get_num_nodes(), 4u);
  
  // Second save (from loaded graph)
  std::string second_file = binary_file + ".2";
  {
    IO_Graph<Graph> io(g2);
    std::ofstream out(second_file, std::ios::binary);
    io.save(out);
  }
  
  // Second load
  Graph g3;
  {
    IO_Graph<Graph> io(g3);
    std::ifstream in(second_file, std::ios::binary);
    io.load(in);
  }
  
  EXPECT_EQ(g3.get_num_nodes(), 4u);
  EXPECT_EQ(g3.get_num_arcs(), 3u);
  
  std::remove(second_file.c_str());
}

TEST_F(IOGraphTest, MultipleRoundTripsText)
{
  // First save
  {
    IO_Graph<Graph> io(g);
    std::ofstream out(text_file);
    io.save_in_text_mode(out);
  }
  
  // First load
  Graph g2;
  {
    IO_Graph<Graph> io(g2);
    std::ifstream in(text_file);
    io.load_in_text_mode(in);
  }
  
  EXPECT_EQ(g2.get_num_nodes(), 4u);
  EXPECT_EQ(g2.get_num_arcs(), 3u);
}

//============================================================================
// Main
//============================================================================

//============================================================================
// Corrupted streams: the load validates the indices and undoes itself
//============================================================================

namespace
{
  // A binary stream of the nodes `infos` and of one arc from `src` to `tgt`
  void write_binary_graph(const std::string & file, const std::vector<int> & infos,
                          int src, int tgt, bool with_arc_info = true)
  {
    std::ofstream out(file, std::ios::binary);
    const size_t num_nodes = infos.size();
    out.write(reinterpret_cast<const char *>(&num_nodes), sizeof(num_nodes));
    for (int info : infos)
      out.write(reinterpret_cast<const char *>(&info), sizeof(info));
    const size_t num_arcs = 1;
    out.write(reinterpret_cast<const char *>(&num_arcs), sizeof(num_arcs));
    out.write(reinterpret_cast<const char *>(&src), sizeof(src));
    out.write(reinterpret_cast<const char *>(&tgt), sizeof(tgt));
    if (with_arc_info)
      {
        const double w = 2.5;
        out.write(reinterpret_cast<const char *>(&w), sizeof(w));
      }
  }
}

TEST_F(IOGraphTest, LoadRejectsAnArcToANodeThatIsNotThere)
{
  // The indices of the arcs were not validated: an index beyond the nodes
  // of the stream read an entry of the table that holds no node
  for (int tgt : {7, 3, -1})
    {
      write_binary_graph(binary_file, {10, 20, 30}, 0, tgt);
      Graph g2;
      g2.insert_node(99);
      IO_Graph<Graph> io(g2);
      std::ifstream in(binary_file, std::ios::binary);
      EXPECT_THROW(io.load(in), std::runtime_error) << tgt;
      // The load undid itself: the graph is as it was
      EXPECT_EQ(g2.vsize(), 1u) << tgt;
      EXPECT_EQ(g2.esize(), 0u) << tgt;
      EXPECT_EQ(g2.get_first_node()->get_info(), 99) << tgt;
    }
}

TEST_F(IOGraphTest, LoadInTextModeRejectsAnArcToANodeThatIsNotThere)
{
  for (const char * text : {"3\n1\n10\n20\n30\n0 5 2.5\n", "2\n1\n10\n20\n-1 0 1.0\n"})
    {
      std::istringstream in(text);
      Graph g2;
      g2.insert_node(99);
      IO_Graph<Graph> io(g2);
      EXPECT_THROW(io.load_in_text_mode(in), std::runtime_error) << text;
      EXPECT_EQ(g2.vsize(), 1u) << text;
      EXPECT_EQ(g2.esize(), 0u) << text;
    }
}

TEST_F(IOGraphTest, AFailedLoadLeavesTheGraphAsItWas)
{
  // The nodes and arcs read before the failure stayed in the graph
  write_binary_graph(binary_file, {10, 20, 30}, 0, 2, false);  // no arc info
  Graph g2;
  g2.insert_node(99);
  IO_Graph<Graph> io(g2);
  std::ifstream in(binary_file, std::ios::binary);
  EXPECT_THROW(io.load(in), std::runtime_error);
  EXPECT_EQ(g2.vsize(), 1u);
  EXPECT_EQ(g2.esize(), 0u);

  std::istringstream text("3\n2\n10\n20\n30\n0 1 1.0\n1 2\n");  // the second arc has no info
  EXPECT_THROW(io.load_in_text_mode(text), std::runtime_error);
  EXPECT_EQ(g2.vsize(), 1u);
  EXPECT_EQ(g2.esize(), 0u);
}

TEST_F(IOGraphTest, ALoadAddsToTheGraph)
{
  // The documentation said that the load cleared the graph, which it does not
  {
    std::ofstream out(binary_file, std::ios::binary);
    IO_Graph<Graph>(g).save(out);
  }
  Graph g2;
  g2.insert_node(99);
  IO_Graph<Graph> io(g2);
  std::ifstream in(binary_file, std::ios::binary);
  io.load(in);
  EXPECT_EQ(g2.vsize(), 5u);
  EXPECT_EQ(g2.esize(), 3u);
}

TEST_F(IOGraphTest, ALoadDoesNotTrustTheCountOfTheStream)
{
  // The count of nodes of the stream reserved the table of the load: a
  // corrupted one, huge, asked for more memory than there is
  const size_t huge = std::numeric_limits<size_t>::max();
  {
    std::ofstream out(binary_file, std::ios::binary);
    out.write(reinterpret_cast<const char *>(&huge), sizeof(huge));
  }
  Graph g2;
  g2.insert_node(99);
  IO_Graph<Graph> io(g2);
  std::ifstream in(binary_file, std::ios::binary);
  EXPECT_THROW(io.load(in), std::runtime_error);
  EXPECT_EQ(g2.vsize(), 1u);
  EXPECT_EQ(g2.esize(), 0u);

  std::istringstream text(std::to_string(huge) + "\n0\n");
  EXPECT_THROW(io.load_in_text_mode(text), std::runtime_error);
  EXPECT_EQ(g2.vsize(), 1u);
  EXPECT_EQ(g2.esize(), 0u);
}

TEST_F(IOGraphTest, ALoadGrowsBeyondWhatItReserves)
{
  // A load reserves for 2^20 nodes at most, and grows as it reads more:
  // an arc from a node beyond that limit
  const size_t n = (size_t(1) << 20) + 2;
  {
    std::ofstream out(binary_file, std::ios::binary);
    out.write(reinterpret_cast<const char *>(&n), sizeof(n));
    for (size_t i = 0; i < n; ++i)
      {
        const int info = static_cast<int>(i);
        out.write(reinterpret_cast<const char *>(&info), sizeof(info));
      }
    const size_t num_arcs = 1;
    out.write(reinterpret_cast<const char *>(&num_arcs), sizeof(num_arcs));
    const int src = static_cast<int>(n - 1), tgt = 0;
    out.write(reinterpret_cast<const char *>(&src), sizeof(src));
    out.write(reinterpret_cast<const char *>(&tgt), sizeof(tgt));
    const double w = 2.5;
    out.write(reinterpret_cast<const char *>(&w), sizeof(w));
  }
  Graph g2;
  IO_Graph<Graph> io(g2);
  std::ifstream in(binary_file, std::ios::binary);
  io.load(in);
  EXPECT_EQ(g2.vsize(), n);
  ASSERT_EQ(g2.esize(), 1u);
  auto * a = g2.get_first_arc();
  EXPECT_EQ(g2.get_src_node(a)->get_info(), static_cast<int>(n - 1));
  EXPECT_EQ(g2.get_tgt_node(a)->get_info(), 0);
  EXPECT_DOUBLE_EQ(a->get_info(), 2.5);
}

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

//============================================================================
// Streams that fail, and texts without their last end of line
//============================================================================

// The saves say that they throw if they cannot write, and they did not look:
// with a place for each number of characters less than those of the graph
TEST_F(IOGraphTest, ASaveThatDoesNotFitThrows)
{
  IO_Graph<Graph> io(g);
  auto save = [&io] (const bool binary, Limited_Place & place)
    {
      if (binary)
        {
          std::ofstream out;
          static_cast<std::ios &>(out).rdbuf(&place);
          io.save(out);
        }
      else
        {
          std::ostream out(&place);
          io.save_in_text_mode(out);
        }
    };

  for (const bool binary : {true, false})
    {
      Limited_Place large(1U << 20);
      ASSERT_NO_THROW(save(binary, large));
      const size_t size = large.written().size();
      ASSERT_GT(size, 20U);
      for (size_t n = 0; n < size; ++n)
        {
          Limited_Place small(n);
          EXPECT_THROW(save(binary, small), std::runtime_error)
            << (binary ? "binary, " : "text, ") << n << " characters of " << size;
        }
      Limited_Place exact(size);
      EXPECT_NO_THROW(save(binary, exact));
      EXPECT_EQ(exact.written(), large.written());
    }
}

TEST_F(IOGraphTest, ASaveToAStreamThatFailsThrows)
{
  IO_Graph<Graph> io(g);
  std::ofstream closed, closed2;
  EXPECT_THROW(io.save(closed), std::runtime_error);
  EXPECT_THROW(io.save_in_text_mode(closed2), std::runtime_error);

  std::ostringstream bad;
  bad.setstate(std::ios::badbit);
  EXPECT_THROW(io.save_in_text_mode(bad), std::runtime_error);

  // One that was read up to its end ignores what is written in it
  std::stringstream read("5");
  int five = 0;
  read >> five;
  ASSERT_TRUE(read.eof() and not read.fail());
  EXPECT_THROW(io.save_in_text_mode(read), std::runtime_error);

  // A place that keeps what it takes says at the end that it did not go out
  using Lines = IO_Graph<Graph, Dft_Load_Node<Graph>, Store_Line, Dft_Load_Arc<Graph>, Store_Line>;
  std::ostringstream whole;
  Lines lines(g);
  lines.save_in_text_mode(whole);
  const size_t size = whole.str().size(), counts = std::string("5\n3\n").size();
  for (size_t n = counts; n <= size; ++n)
    {
      Cached_Place place(n);
      std::ostream out(&place);
      if (n < size)
        EXPECT_THROW(lines.save_in_text_mode(out), std::runtime_error) << n << " of " << size;
      else
        EXPECT_NO_THROW(lines.save_in_text_mode(out));
    }

  // A disk without space takes what the stream keeps, and fails when it goes
  // out. Only Linux has this file
  if (std::ofstream full("/dev/full", std::ios::binary); full.is_open())
    {
      EXPECT_THROW(io.save(full), std::runtime_error);
    }
}

// The end of the text after the last number is not a failure
TEST_F(IOGraphTest, ATextWithoutItsLastEndOfLineLoads)
{
  Graph none, nodes;
  nodes.insert_node(5);
  nodes.insert_node(6);
  for (Graph * graph : {&none, &nodes, &g})
    {
      SCOPED_TRACE(testing::Message() << graph->get_num_nodes() << " nodes");
      std::ostringstream out;
      IO_Graph<Graph>(*graph).save_in_text_mode(out);
      std::string text = out.str();
      ASSERT_EQ(text.back(), '\n');
      text.pop_back();

      Graph loaded;
      std::istringstream in(text);
      ASSERT_NO_THROW(IO_Graph<Graph>(loaded).load_in_text_mode(in));
      EXPECT_EQ(get_node_values(loaded), get_node_values(*graph));
      EXPECT_EQ(get_arc_values(loaded), get_arc_values(*graph));
    }
}

// A text that is cut at any place loads all the nodes and arcs that it says,
// or it throws and leaves the graph as it was
TEST_F(IOGraphTest, ATextThatIsCutLoadsWholeOrNotAtAll)
{
  std::ostringstream out;
  IO_Graph<Graph>(g).save_in_text_mode(out);
  const std::string text = out.str();
  for (size_t n = 0; n <= text.size(); ++n)
    {
      SCOPED_TRACE(testing::Message() << "the first " << n << " characters of " << text.size());
      Graph graph;
      graph.insert_node(-1);
      std::istringstream in(text.substr(0, n));
      try
        {
          IO_Graph<Graph>(graph).load_in_text_mode(in);
          EXPECT_EQ(graph.get_num_nodes(), 5U);
          EXPECT_EQ(graph.get_num_arcs(), 3U);
        }
      catch (const std::runtime_error &)
        {
          EXPECT_LT(n, text.size());
          EXPECT_EQ(graph.get_num_nodes(), 1U);
          EXPECT_EQ(graph.get_num_arcs(), 0U);
        }
    }
}

namespace
{
  using marked_numbers::locale_with;

  /// Saves an arc of info x between two nodes of info x, and loads them.
  /// The three infos that were loaded, or none if the load throws
  template <typename T>
  Array<T> saved_and_loaded(const T & x, const std::locale & to_write, const std::locale & to_read)
  {
    using G = List_Graph<Graph_Node<T>, Graph_Arc<T>>;
    G g, loaded;
    auto a = g.insert_node(x), b = g.insert_node(x);
    g.insert_arc(a, b, x);
    std::stringstream text;
    text.imbue(to_write);
    IO_Graph<G>(g).save_in_text_mode(text);
    EXPECT_TRUE(text.getloc() == to_write);

    text.imbue(to_read);
    Array<T> infos;
    try
      {
        IO_Graph<G>(loaded).load_in_text_mode(text);
        loaded.for_each_node([&infos] (auto p) { infos.append(p->get_info()); });
        loaded.for_each_arc([&infos] (auto q) { infos.append(q->get_info()); });
      }
    catch (const std::runtime_error &)
      {
        EXPECT_EQ(loaded.get_num_nodes(), 0U);
      }
    EXPECT_TRUE(text.getloc() == to_read);
    return infos;
  }

  /// Checks that a text has each number, whatever the locales of who writes
  /// it and of who reads it
  template <typename T>
  void expect_text_keeps(std::initializer_list<T> numbers)
  {
    for (const auto & to_write : {std::locale::classic(), locale_with('.', ','), locale_with(',', '.')})
      for (const auto & to_read : {std::locale::classic(), locale_with('.', ','), locale_with(',', '.')})
        for (const T & x : numbers)
          {
            const Array<T> infos = saved_and_loaded(x, to_write, to_read);
            ASSERT_EQ(infos.size(), 3U) << x;
            for (size_t i = 0; i < 3; ++i)
              EXPECT_EQ(infos(i), x);
          }
  }

  /// What a graph of integers has after it loads a text, or "error"
  std::string loaded_from(const std::string & text)
  {
    using G = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
    G g;
    std::istringstream in(text);
    try
      {
        IO_Graph<G>(g).load_in_text_mode(in);
      }
    catch (const std::runtime_error &)
      {
        EXPECT_EQ(g.get_num_nodes(), 0U);
        return "error";
      }
    std::string infos;
    g.for_each_node([&infos] (auto p) { infos += std::to_string(p->get_info()) + ' '; });
    g.for_each_arc([&infos] (auto a) { infos += "arc " + std::to_string(a->get_info()) + ' '; });
    return infos;
  }
}

// A floating info had six digits, so that 1.000001 was 1; and the numbers
// followed the locale of the stream, whose 1.234,5 was a 1.234 elsewhere
TEST(TextOfNumbers, IsReadBackAsItWasInAnyRegion)
{
  expect_text_keeps<double>({0, 0.1, -1.0 / 3, 1.000001, 1234.5, 1234567, 1.23456789,
                             std::numeric_limits<double>::max(), std::numeric_limits<double>::min()});
  expect_text_keeps<float>({0.1F, 1234567, std::numeric_limits<float>::max()});
  expect_text_keeps<long double>({0.1L, 1.0L / 3, 1234567.5L});
  expect_text_keeps<int>({0, -7, 1234567, std::numeric_limits<int>::max()});
  expect_text_keeps<std::string>({"one", "1234,5"});
}

// More than a thousand nodes, whose counts and indices have marks too
TEST(TextOfNumbers, HasNoMarksInCountsNorIndices)
{
  using G = List_Digraph<Graph_Node<int>, Graph_Arc<double>>;
  G g, loaded;
  auto first = g.insert_node(0), last = first;
  for (int i = 1; i <= 1001; ++i)
    last = g.insert_node(i);
  g.insert_arc(first, last, 1234.5);
  std::ostringstream plain, marked;
  marked.imbue(locale_with(',', '.'));
  IO_Graph<G>(g).save_in_text_mode(plain);
  IO_Graph<G>(g).save_in_text_mode(marked);
  EXPECT_EQ(plain.str(), marked.str());
  std::istringstream in(marked.str());
  in.imbue(locale_with('.', ','));
  IO_Graph<G>(loaded).load_in_text_mode(in);
  EXPECT_EQ(loaded.get_num_nodes(), 1002U);
  EXPECT_EQ(loaded.get_first_arc()->get_info(), 1234.5);
}

// The format that the user gives to the stream is there at the end, and a
// functor of the user writes with it, but in the classic locale
TEST(TextOfNumbers, LeavesTheFormatOfTheStream)
{
  using G = List_Graph<Graph_Node<double>, Graph_Arc<double>>;
  G g;
  auto a = g.insert_node(1234.5), b = g.insert_node(0.1);
  g.insert_arc(a, b, 1234.0625);

  struct Store_Arc
  {
    void operator () (std::ofstream &, G &, G::Arc *) {}
    void operator () (std::ostream & out, G &, G::Arc * arc) { out << arc->get_info() << std::endl; }
  };
  std::ostringstream out;
  out.imbue(locale_with('.', ','));
  out << std::fixed;
  out.precision(2);
  IO_Graph<G, Dft_Load_Node<G>, Dft_Store_Node<G>, Dft_Load_Arc<G>, Store_Arc>(g).save_in_text_mode(out);
  EXPECT_EQ(out.str(), "2\n1\n1234.5\n0.10000000000000001\n0 1 1234.06\n");
  out.str("");
  out << 1234.5;
  EXPECT_EQ(out.str(), "1.234,50");
  EXPECT_EQ(out.exceptions(), std::ios::goodbit);
}

// A stream that throws when it fails, in another region: the exception of the
// stream goes out, and not the program
TEST(TextOfNumbers, AStreamThatThrowsWithMarksThrows)
{
  using G = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  G g, loaded;
  for (int i = 0; i < 9; ++i)
    g.insert_node(i);
  Limited_Place place(5);
  std::ostream out(&place);
  out.imbue(locale_with('.', ','));
  out.exceptions(std::ios::badbit | std::ios::failbit);
  EXPECT_THROW(IO_Graph<G>(g).save_in_text_mode(out), std::runtime_error);
  EXPECT_TRUE(out.getloc() != std::locale::classic());

  std::istringstream in("2 0 7 8x");
  in.imbue(locale_with('.', ','));
  in.exceptions(std::ios::badbit | std::ios::failbit);
  EXPECT_THROW(IO_Graph<G>(loaded).load_in_text_mode(in), std::runtime_error);
  EXPECT_EQ(loaded.get_num_nodes(), 0U);
  EXPECT_TRUE(in.getloc() != std::locale::classic());
}

// Its format stays too, wherever the place ends: before a number, in it or
// after it. The one of the numbers stayed in the stream
TEST(TextOfNumbers, AStreamThatThrowsKeepsItsFormat)
{
  using G = List_Graph<Graph_Node<double>, Graph_Arc<double>>;
  G g;
  auto a = g.insert_node(0.1), b = g.insert_node(1234.5);
  g.insert_arc(a, b, 1.0 / 3);
  std::ostringstream whole;
  IO_Graph<G>(g).save_in_text_mode(whole);

  for (size_t n = 0; n < whole.str().size(); ++n)
    {
      Limited_Place place(n);
      std::ostream out(&place);
      out << std::fixed;
      out.precision(2);
      const auto flags = out.flags();
      out.exceptions(std::ios::badbit | std::ios::failbit);
      EXPECT_THROW(IO_Graph<G>(g).save_in_text_mode(out), std::ios_base::failure) << n;
      EXPECT_EQ(out.precision(), 2) << n;
      EXPECT_EQ(out.flags(), flags) << n;
    }
}

// One that comes with its error throws before it changes, and keeps the
// locale: its own was lost
TEST(TextOfNumbers, AStreamThatHadFailedKeepsItsLocale)
{
  using G = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  G g, loaded;
  g.insert_node(7);
  std::stringstream stream("1 0 7");
  const auto locale = locale_with('.', ',');
  stream.imbue(locale);
  stream.exceptions(std::ios::failbit);
  EXPECT_THROW(stream.setstate(std::ios::failbit), std::ios_base::failure);

  EXPECT_THROW(IO_Graph<G>(g).save_in_text_mode(stream), std::ios_base::failure);
  EXPECT_TRUE(stream.getloc() == locale) << "save";
  EXPECT_THROW(IO_Graph<G>(loaded).load_in_text_mode(stream), std::ios_base::failure);
  EXPECT_TRUE(stream.getloc() == locale) << "load";
  EXPECT_EQ(stream.exceptions(), std::ios::failbit);
  EXPECT_EQ(stream.rdstate(), std::ios::failbit);

  // Without its error, it works
  stream.clear();
  IO_Graph<G>(loaded).load_in_text_mode(stream);
  EXPECT_EQ(loaded.get_num_nodes(), 1U);
  EXPECT_TRUE(stream.getloc() == locale);
}

// What followed a number was ignored, or it was the next one: 8x was 8, 12.5
// an arc of 12, and 0x arcs, none
TEST(TextOfNumbers, EndsInABlank)
{
  EXPECT_EQ(loaded_from("2 1\n7\n8\n0 1 12\n"), "7 8 arc 12 ");
  EXPECT_EQ(loaded_from("2 1\r\n7\r\n8\r\n0 1 12\r\n"), "7 8 arc 12 ");
  EXPECT_EQ(loaded_from("2 1 7 8 0 1 12"), "7 8 arc 12 ");
  EXPECT_EQ(loaded_from("0 0"), "");
  for (const char * bad : {"2 0\n7\n8x\n", "2 0\n7x\n8\n", "2 0\n7\n8.5\n", "2 1\n7\n8\n0 1 12.5\n", "1 0x\n7\n",
                           "1 0,5\n7\n", "2 1\n7\n8\n0 1.5\n", "2 1\n7\n8\n0 1x 5\n", "2 1\n7\n8\n0x 1 5\n",
                           "1,000 0\n7\n", "1+0\n7\n", "2 1\n7\n8\n0+1 52\n"})
    EXPECT_EQ(loaded_from(bad), "error") << bad;

  // The info of the arc is a text, which would take what follows the target
  using S = List_Graph<Graph_Node<int>, Graph_Arc<std::string>>;
  S whole, cut;
  std::istringstream good("2 1\n7\n8\n0 1 abc\n"), bad("2 1\n7\n8\n0 1abc\n");
  IO_Graph<S>(whole).load_in_text_mode(good);
  EXPECT_EQ(whole.get_first_arc()->get_info(), "abc");
  EXPECT_THROW(IO_Graph<S>(cut).load_in_text_mode(bad), std::runtime_error);

  // One graph after another in the same stream
  using G = List_Graph<Graph_Node<double>, Graph_Arc<double>>;
  G g, one, two;
  g.insert_node(0.1);
  std::stringstream text;
  IO_Graph<G>(g).save_in_text_mode(text);
  IO_Graph<G>(g).save_in_text_mode(text);
  IO_Graph<G>(one).load_in_text_mode(text);
  IO_Graph<G>(two).load_in_text_mode(text);
  EXPECT_EQ(one.get_first_node()->get_info(), 0.1);
  EXPECT_EQ(two.get_first_node()->get_info(), 0.1);
}

namespace
{
  /// Shows the first two that it is asked for, and no other
  struct First_Two
  {
    static inline size_t asked = 0;
    size_t shown = 0;

    template <class T>
    bool operator () (T *) { ++asked; return shown++ < 2; }
  };
}

// A filter whose answers change, as one that takes a sample, was asked once
// to count and again to write: the file did not have the nodes, or the arcs,
// that it said
TEST(FiltersOfASave, AreAskedOnceForEachNodeAndArc)
{
  using G = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  G g;
  auto a = g.insert_node(7), b = g.insert_node(8), c = g.insert_node(9);
  g.insert_arc(a, b, 10);
  g.insert_arc(b, a, 11);
  g.insert_arc(a, a, 12);
  g.insert_arc(b, c, 13);

  auto expect_a_sample = [] (auto load, const size_t arcs)
    {
      G h;
      ASSERT_NO_THROW(load(IO_Graph<G>(h)));
      EXPECT_EQ(h.get_num_nodes(), 2u);
      EXPECT_EQ(h.get_num_arcs(), arcs);
      int sum = 0;
      h.for_each_node([&sum] (auto p) { sum += p->get_info(); });
      EXPECT_EQ(sum, 15);
    };

  using Dft = Dft_Show_Arc<G>;
  const std::string file = (std::filesystem::temp_directory_path()
                            / ("aleph_sample_" + std::to_string(::testing::UnitTest::GetInstance()->random_seed())
                               + "_" + std::to_string(reinterpret_cast<uintptr_t>(&g)) + ".bin")).string();
  auto check = [&] <class AF> (AF, const size_t questions, const size_t arcs)
    {
      using IO = IO_Graph<G, Dft_Load_Node<G>, Dft_Store_Node<G>, Dft_Load_Arc<G>, Dft_Store_Arc<G>, First_Two, AF>;
      First_Two::asked = 0;
      std::stringstream text;
      IO(g).save_in_text_mode(text);
      EXPECT_EQ(First_Two::asked, questions);
      expect_a_sample([&text] (IO_Graph<G> io) { io.load_in_text_mode(text); }, arcs);

      First_Two::asked = 0;
      {
        std::ofstream out(file, std::ios::binary);
        IO(g).save(out);
      }
      EXPECT_EQ(First_Two::asked, questions);
      expect_a_sample([&file] (IO_Graph<G> io)
                      {
                        std::ifstream in(file, std::ios::binary);
                        io.load(in);
                      }, arcs);
    };
  check(Dft(), 3, 3);
  check(First_Two(), 3 + 4, 2);
  std::filesystem::remove(file);
}

// The first node may be read by lines: that of the counts, with the end of
// line of Windows, left its last character for it, which got an empty name
TEST(TextOfNumbers, TheCountsTakeTheirWholeLine)
{
  using G = List_Graph<Graph_Node<std::string>, Graph_Arc<int>>;
  struct Line
  {
    void operator () (std::istream & in, G &, G::Node * p)
    {
      std::getline(in, p->get_info());
      if (not p->get_info().empty() and p->get_info().back() == '\r')
        p->get_info().pop_back();
    }
    void operator () (std::ifstream &, G &, G::Node *) { /* not in binary */ }
  };
  for (const char * text : {"2 0\nof two words\nb\n", "2 0\r\nof two words\r\nb\r\n", "2\r\n0\r\nof two words\r\nb"})
    {
      G g;
      std::istringstream in(text);
      IO_Graph<G, Line>(g).load_in_text_mode(in);
      ASSERT_EQ(g.get_num_nodes(), 2u) << text;
      DynList<std::string> names;
      g.for_each_node([&names] (auto p) { names.append(p->get_info()); });
      EXPECT_TRUE(names.exists([] (const auto & s) { return s == "of two words"; })) << text;
      EXPECT_TRUE(names.exists([] (const auto & s) { return s == "b"; })) << text;
    }
}
