/* Tests for net_utils.H - Network flow utilities
 *
 * Tests cover:
 * - Random network generation
 * - Grid network generation
 * - Bipartite network generation
 * - DOT export
 * - JSON export/import
 * - DIMACS export/import
 * - Benchmarking utilities
 */

#include <gtest/gtest.h>
#include <net_utils.H>
#include <tpl_maxflow.H>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <random>
#if defined(_WIN32)
#  include <process.h>
#else
#  include <unistd.h>
#endif

#include "marked_numbers.H"

using namespace Aleph;

// Network type for tests
using TestNet = Net_Graph<Net_Node<Empty_Class>,
                          Net_Arc<Empty_Class, double>>;

class NetUtilsTest : public ::testing::Test
{
protected:
  std::filesystem::path dot_file;
  std::filesystem::path json_file;
  std::filesystem::path dimacs_file;

  static long long process_id() noexcept
  {
#if defined(_WIN32)
    return static_cast<long long>(_getpid());
#else
    return static_cast<long long>(getpid());
#endif
  }

  void SetUp() override
  {
    const auto *test_info = ::testing::UnitTest::GetInstance()->current_test_info();
    std::string base = std::string("alephw_") + test_info->test_suite_name() + "_" +
                       test_info->name() + "_" + std::to_string(process_id());

    for (auto &ch : base)
      if (ch == '/' || ch == '\\' || ch == ' ')
        ch = '_';

    auto dir = std::filesystem::temp_directory_path();
    dot_file = dir / (base + ".dot");
    json_file = dir / (base + ".json");
    dimacs_file = dir / (base + ".dimacs");
  }

  // Cleanup temp files
  void TearDown() override
  {
    std::error_code ec;
    std::filesystem::remove(dot_file, ec);
    std::filesystem::remove(json_file, ec);
    std::filesystem::remove(dimacs_file, ec);
  }
};


//==============================================================================
// Random Network Generator Tests
//==============================================================================

TEST_F(NetUtilsTest, GenerateRandomNetworkBasic)
{
  NetworkGenParams params;
  params.num_nodes = 10;
  params.num_arcs = 20;
  params.min_capacity = 1;
  params.max_capacity = 100;
  params.seed = 42;

  auto net = generate_random_network<TestNet>(params);

  EXPECT_EQ(net.vsize(), 10);
  EXPECT_GE(net.esize(), params.num_nodes - 1);  // At least path arcs
  // Note: Random networks may have multiple sources/sinks
  // Use make_super_source/make_super_sink if needed
}

TEST_F(NetUtilsTest, GenerateRandomNetworkConvenience)
{
  auto net = generate_random_network<TestNet>(50, 200, 10, 1000, 123);

  EXPECT_EQ(net.vsize(), 50);
  EXPECT_GT(net.esize(), 0);

  // Verify capacity bounds
  for (Arc_Iterator<TestNet> it(net); it.has_curr(); it.next_ne())
    {
      auto arc = it.get_curr();
      EXPECT_GE(arc->cap, 10.0);
      EXPECT_LE(arc->cap, 1000.0);
    }
}

TEST_F(NetUtilsTest, GenerateRandomNetworkConnected)
{
  NetworkGenParams params;
  params.num_nodes = 20;
  params.num_arcs = 50;
  params.ensure_connected = true;
  params.seed = 42;

  auto net = generate_random_network<TestNet>(params);

  // Verify connectivity was attempted
  EXPECT_GE(net.esize(), params.num_nodes - 1);
}

// A random network has one source, the first node, and one sink, the last
// one: an arc into the first one, or out of the last one, was enough for
// it to have none, and no maximum flow. Such an arc goes the other way, and
// the rest of the network of a seed is that of the same draws
TEST_F(NetUtilsTest, ARandomNetworkHasOneSourceAndOneSink)
{
  size_t turned = 0;
  for (size_t n = 2; n <= 8; ++n)
    for (const size_t m : {n - 1, n, 3 * n})
      for (unsigned seed = 1; seed <= 20; ++seed)
        for (const bool connected : {true, false})
          {
            SCOPED_TRACE(testing::Message() << n << " nodes, " << m << " arcs, seed " << seed << ", " << connected);
            NetworkGenParams params;
            params.num_nodes = n;
            params.num_arcs = m;
            params.min_capacity = 1;
            params.max_capacity = 9;
            params.ensure_connected = connected;
            params.seed = seed;
            auto net = generate_random_network<TestNet>(params);
            ASSERT_EQ(net.get_num_nodes(), n);
            ASSERT_EQ(net.get_num_arcs(), m);
            DynMapTree<TestNet::Node *, size_t> place;
            for (Node_Iterator<TestNet> it(net); it.has_curr(); it.next_ne())
              place.insert(it.get_curr_ne(), place.size());

            std::mt19937 gen(seed);
            std::uniform_real_distribution<double> cap(1, 9);
            std::uniform_int_distribution<size_t> node(0, n - 1);
            size_t i = 0;
            for (Arc_Iterator<TestNet> it(net); it.has_curr(); it.next_ne(), ++i)
              {
                auto a = it.get_curr_ne();
                size_t src = i, tgt = i + 1;
                if (not connected or i >= n - 1)
                  {
                    src = node(gen);
                    tgt = node(gen);
                    if (src == tgt)
                      tgt = (tgt + 1) % n;
                  }
                EXPECT_EQ(a->cap, cap(gen));
                const bool turn = tgt == 0 or src == n - 1;
                turned += turn;
                EXPECT_EQ(place.find(net.get_src_node(a)), turn ? tgt : src);
                EXPECT_EQ(place.find(net.get_tgt_node(a)), turn ? src : tgt);
              }

            auto first = net.get_first_node();
            EXPECT_EQ(net.get_in_degree(first), 0u);
            if (connected)
              {
                ASSERT_TRUE(net.is_single_source() and net.is_single_sink());
                EXPECT_EQ(net.get_source(), first);
                EXPECT_EQ(place.find(net.get_sink()), n - 1);
                EXPECT_GE(dinic_maximum_flow(net), 1);
              }
          }
  EXPECT_GT(turned, 0u);

  // The arguments one by one are those parameters
  auto short_form = generate_random_network<TestNet>(8, 24, 1, 9, 20);
  NetworkGenParams params;
  params.num_nodes = 8;
  params.num_arcs = 24;
  params.min_capacity = 1;
  params.max_capacity = 9;
  params.seed = 20;
  auto long_form = generate_random_network<TestNet>(params);
  Arc_Iterator<TestNet> other(long_form);
  for (Arc_Iterator<TestNet> it(short_form); it.has_curr(); it.next_ne(), other.next_ne())
    EXPECT_EQ(it.get_curr_ne()->cap, other.get_curr_ne()->cap);
  EXPECT_FALSE(other.has_curr());

  // Of one node, any arc would be a loop
  auto one = generate_random_network<TestNet>(1, 7, 1, 9, 5);
  EXPECT_EQ(one.get_num_nodes(), 1u);
  EXPECT_EQ(one.get_num_arcs(), 0u);
}


//==============================================================================
// Grid Network Generator Tests
//==============================================================================

TEST_F(NetUtilsTest, GenerateGridNetwork)
{
  // Use unidirectional to ensure single source/sink
  auto net = generate_grid_network<TestNet>(5, 5, 10.0, false);

  EXPECT_EQ(net.vsize(), 25);
  EXPECT_TRUE(net.is_single_source());
  EXPECT_TRUE(net.is_single_sink());

  // Unidirectional: 4*5 + 5*4 = 40 arcs
  EXPECT_EQ(net.esize(), 40);
}

TEST_F(NetUtilsTest, GenerateGridNetworkUnidirectional)
{
  auto net = generate_grid_network<TestNet>(3, 3, 5.0, false);

  EXPECT_EQ(net.vsize(), 9);

  // Unidirectional: 2*3 + 3*2 = 12 arcs
  EXPECT_EQ(net.esize(), 12);
}

TEST_F(NetUtilsTest, GenerateGridNetworkFlowComputation)
{
  // Use unidirectional to ensure single source/sink
  auto net = generate_grid_network<TestNet>(4, 4, 100.0, false);

  auto flow = dinic_maximum_flow(net);
  EXPECT_GT(flow, 0.0);
}

// A grid has one source, its first node, and one sink, the last one, also
// with its arcs in both directions: the arcs into the first one and out of
// the last one left it without any
TEST_F(NetUtilsTest, AGridHasOneSourceAndOneSink)
{
  for (size_t rows = 1; rows <= 5; ++rows)
    for (size_t cols = 1; cols <= 5; ++cols)
      for (const bool both : {true, false})
        {
          if (rows * cols == 1)
            continue; // the source is the sink
          SCOPED_TRACE(testing::Message() << rows << " x " << cols << (both ? ", both ways" : ""));
          auto net = generate_grid_network<TestNet>(rows, cols, 10.0, both);
          ASSERT_EQ(net.get_num_nodes(), rows * cols);
          ASSERT_TRUE(net.is_single_source() and net.is_single_sink());
          EXPECT_EQ(net.get_source(), net.get_first_node());

          // The neighbors of a corner, and the arcs back that the source
          // and the sink do not have: one of them is that between both
          const size_t neighbors = (rows > 1) + (cols > 1);
          const size_t edges = rows * (cols - 1) + cols * (rows - 1);
          const size_t missing = 2 * neighbors - (rows * cols == 2 ? 1 : 0);
          EXPECT_EQ(net.get_num_arcs(), both ? 2 * edges - missing : edges);
          EXPECT_EQ(net.get_out_degree(net.get_source()), neighbors);
          EXPECT_EQ(net.get_in_degree(net.get_sink()), neighbors);
          EXPECT_EQ(dinic_maximum_flow(net), 10.0 * double(neighbors));
        }
}

// A network of size zero is empty: a grid without rows or without columns,
// and one at random without nodes, took 1 from 0, and fell
TEST_F(NetUtilsTest, ANetworkOfSizeZeroIsEmpty)
{
  for (const auto & [rows, cols] : {std::pair(0, 0), std::pair(0, 3), std::pair(3, 0)})
    for (const bool both : {true, false})
      EXPECT_EQ(generate_grid_network<TestNet>(rows, cols, 10.0, both).get_num_nodes(), 0u) << rows << " x " << cols;
  for (const bool connected : {true, false})
    {
      NetworkGenParams params;
      params.num_nodes = 0;
      params.ensure_connected = connected;
      EXPECT_EQ(generate_random_network<TestNet>(params).get_num_nodes(), 0u);
    }
}

// Three nodes are not connected by one arc: the arcs left to add were a
// number below 0, and it went on until there was no memory
TEST_F(NetUtilsTest, TooFewArcsDoNotConnectANetwork)
{
  NetworkGenParams params;
  params.seed = 5;
  for (params.num_nodes = 1; params.num_nodes <= 5; ++params.num_nodes)
    for (params.num_arcs = 0; params.num_arcs <= 5; ++params.num_arcs)
      {
        SCOPED_TRACE(testing::Message() << params.num_nodes << " nodes, " << params.num_arcs << " arcs");
        params.ensure_connected = true;
        if (params.num_arcs + 1 < params.num_nodes)
          EXPECT_THROW((void) generate_random_network<TestNet>(params), std::domain_error);
        else
          EXPECT_NO_THROW((void) generate_random_network<TestNet>(params));
        params.ensure_connected = false;
        EXPECT_EQ(generate_random_network<TestNet>(params).get_num_arcs(), params.num_nodes == 1 ? 0 : params.num_arcs);
      }
}


//==============================================================================
// Bipartite Network Generator Tests
//==============================================================================

TEST_F(NetUtilsTest, GenerateBipartiteNetwork)
{
  auto net = generate_bipartite_network<TestNet>(10, 10, 0.5, 42);

  // Source + sink + 10 left + 10 right = 22 nodes
  EXPECT_EQ(net.vsize(), 22);
  EXPECT_TRUE(net.is_single_source());
  EXPECT_TRUE(net.is_single_sink());
}

TEST_F(NetUtilsTest, GenerateBipartiteNetworkMatching)
{
  auto net = generate_bipartite_network<TestNet>(5, 5, 1.0, 42);

  // With probability 1.0, all edges exist
  auto flow = dinic_maximum_flow(net);

  // Max matching can be at most min(left, right) = 5
  EXPECT_LE(flow, 5.0);
}

namespace
{
  /// The most edges of a bipartite network without a common node, among
  /// those of the left nodes from i on, with the right ones that are free
  size_t most_pairs(const TestNet & net, const Array<TestNet::Node *> & left, const size_t i,
                    DynSetTree<TestNet::Node *> & taken)
  {
    if (i == left.size())
      return 0;
    size_t most = most_pairs(net, left, i + 1, taken);
    for (TestNet::Node_Arc_Iterator it(left(i)); it.has_curr(); it.next_ne())
      if (auto a = it.get_curr_ne(); a->cap == 1 and net.get_src_node(a) == left(i)
          and taken.insert(net.get_tgt_node(a)) != nullptr)
        {
          most = std::max(most, 1 + most_pairs(net, left, i + 1, taken));
          taken.remove(net.get_tgt_node(a));
        }
    return most;
  }
}

// A bipartite network has one source and one sink also if a node has no
// edges, which was another one, and its flow is the size of a maximum
// matching
TEST_F(NetUtilsTest, ABipartiteNetworkHasOneSourceAndOneSink)
{
  for (size_t nl = 0; nl <= 4; ++nl)
    for (size_t nr = 0; nr <= 4; ++nr)
      for (const double prob : {0.0, 0.3, 1.0})
        for (unsigned seed = 1; seed <= 10; ++seed)
          {
            SCOPED_TRACE(testing::Message() << nl << " + " << nr << ", " << prob << ", seed " << seed);
            auto net = generate_bipartite_network<TestNet>(nl, nr, prob, seed);
            ASSERT_EQ(net.get_num_nodes(), 2 + nl + nr);
            ASSERT_TRUE(net.is_single_source() and net.is_single_sink());
            Array<TestNet::Node *> left;
            size_t place = 0;
            for (Node_Iterator<TestNet> it(net); it.has_curr(); it.next_ne(), ++place)
              {
                auto p = it.get_curr_ne();
                if (place == 0)
                  EXPECT_EQ(net.get_source(), p);
                else if (place == 1)
                  EXPECT_EQ(net.get_sink(), p);
                else if (place < 2 + nl)
                  left.append(p);
              }
            // Only a node without edges has an arc of capacity 0
            for (Node_Iterator<TestNet> it(net); it.has_curr(); it.next_ne())
              if (auto p = it.get_curr_ne(); p != net.get_source() and p != net.get_sink())
                {
                  size_t edges = 0, none = 0;
                  for (TestNet::Node_Arc_Iterator jt(p); jt.has_curr(); jt.next_ne())
                    if (jt.get_curr_ne()->cap == 0)
                      ++none;
                    else if (auto q = jt.get_tgt_node_ne(); q != net.get_source() and q != net.get_sink())
                      ++edges;
                  EXPECT_EQ(none, edges == 0 ? 1u : 0u);
                }
            DynSetTree<TestNet::Node *> taken;
            EXPECT_EQ(dinic_maximum_flow(net), double(most_pairs(net, left, 0, taken)));
          }
}


//==============================================================================
// Layered Network Generator Tests
//==============================================================================

TEST_F(NetUtilsTest, GenerateLayeredNetwork)
{
  // Use probability 1.0 to ensure all nodes are connected
  std::vector<size_t> layers = {1, 5, 10, 5, 1};
  auto net = generate_layered_network<TestNet>(layers, 10.0, 1.0, 42);

  EXPECT_EQ(net.vsize(), 22);
  EXPECT_GT(net.esize(), 0);
}

TEST_F(NetUtilsTest, GenerateLayeredNetworkFlow)
{
  std::vector<size_t> layers = {1, 3, 3, 1};
  auto net = generate_layered_network<TestNet>(layers, 10.0, 1.0, 42);

  auto flow = dinic_maximum_flow(net);
  EXPECT_GT(flow, 0.0);
}

TEST_F(NetUtilsTest, GenerateLayeredNetworkRejectsEmptyInteriorLayer)
{
  std::vector<size_t> layers = {1, 0, 1};
  EXPECT_THROW(
    (generate_layered_network<TestNet>(layers, 10.0, 0.5, 42)),
    std::invalid_argument);
}


//==============================================================================
// DOT Export Tests
//==============================================================================

TEST_F(NetUtilsTest, ExportToDotBasic)
{
  auto net = generate_grid_network<TestNet>(3, 3, 10.0, false);  // unidirectional
  dinic_maximum_flow(net);

  export_network_to_dot(net, dot_file.string());

  std::ifstream file(dot_file);
  EXPECT_TRUE(file.good());

  std::string content((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());

  EXPECT_TRUE(content.find("digraph") != std::string::npos);
  EXPECT_TRUE(content.find("->") != std::string::npos);
}

TEST_F(NetUtilsTest, ExportToDotWithOptions)
{
  auto net = generate_grid_network<TestNet>(2, 2, 10.0, false);  // unidirectional
  dinic_maximum_flow(net);

  DotExportOptions options;
  options.show_flow = true;
  options.show_capacity = true;
  options.highlight_saturated = true;

  export_network_to_dot(net, dot_file.string(), options);

  std::ifstream file(dot_file);
  EXPECT_TRUE(file.good());
}

TEST_F(NetUtilsTest, NetworkToDotString)
{
  auto net = generate_grid_network<TestNet>(2, 2, 10.0);

  std::string dot = network_to_dot_string(net);

  EXPECT_TRUE(dot.find("digraph") != std::string::npos);
  EXPECT_TRUE(dot.find("rankdir=LR") != std::string::npos);
}


//==============================================================================
// JSON Export Tests
//==============================================================================

TEST_F(NetUtilsTest, ExportToJsonBasic)
{
  auto net = generate_grid_network<TestNet>(2, 2, 10.0);

  export_network_to_json(net, json_file.string());

  std::ifstream file(json_file);
  EXPECT_TRUE(file.good());

  std::string content((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());

  EXPECT_TRUE(content.find("\"num_nodes\"") != std::string::npos);
  EXPECT_TRUE(content.find("\"arcs\"") != std::string::npos);
  EXPECT_TRUE(content.find("\"cap\"") != std::string::npos);
}

TEST_F(NetUtilsTest, NetworkToJsonString)
{
  auto net = generate_grid_network<TestNet>(2, 2, 10.0, false);  // unidirectional

  std::string json = network_to_json_string(net);

  EXPECT_TRUE(json.find("\"num_nodes\": 4") != std::string::npos);
  EXPECT_TRUE(json.find("\"source\"") != std::string::npos);
  EXPECT_TRUE(json.find("\"sink\"") != std::string::npos);
}


namespace
{
  /// An amount in cents, which converts to them and is written in units
  struct Cents
  {
    int cents; ///< the amount

    /// The cents
    operator int() const { return cents; }

    /// Writes the units
    friend std::ostream & operator << (std::ostream & out, Cents & c) { return out << c.cents / 100.0; }
  };
}

namespace
{
  using marked_numbers::Global_Numbers;

  /// All that a file has
  std::string text_of(const std::filesystem::path & path)
  {
    std::ifstream file(path);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  }
}

// The numbers of a file, and of the labels of its arcs, are those of its
// format, whatever the global locale of the program: with one that marks
// the thousands, 1234.5 was 1,234.5, or 1.234,5, and the node 1000, 1,000
TEST_F(NetUtilsTest, TheFilesDoNotHaveTheNumbersOfTheGlobalLocale)
{
  TestNet net;
  auto first = net.insert_node(), last = first;
  for (int i = 1; i <= 1001; ++i)
    {
      auto p = net.insert_node();
      net.insert_arc(last, p, 1234.5);
      last = p;
    }
  auto files = [&]
    {
      export_network_to_dot(net, dot_file.string());
      export_network_to_json(net, json_file.string());
      export_network_to_dimacs(net, dimacs_file.string());
      return text_of(dot_file) + network_to_dot_string(net) + text_of(json_file)
             + network_to_json_string(net) + text_of(dimacs_file);
    };
  const std::string want = files();
  EXPECT_NE(want.find("999 -> 1000 [label=\"0/1234.5\""), std::string::npos);
  for (const auto & [thousand, fraction] : {std::pair(',', '.'), std::pair('.', ',')})
    {
      SCOPED_TRACE(testing::Message() << "1" << thousand << "234" << fraction << "5");
      const Global_Numbers _(thousand, fraction);
      EXPECT_TRUE(files() == want);
      EXPECT_EQ(import_network_from_dimacs<TestNet>(dimacs_file.string()).get_first_arc()->cap, 1234);
    }

  // One with those marks, as an older version wrote there, is no DIMACS: it
  // was read there, and elsewhere its 1,234 was a 1
  for (const auto & [thousand, fraction] : {std::pair(',', '.'), std::pair('.', ',')})
    {
      const Global_Numbers _(thousand, fraction);
      std::ofstream(dimacs_file) << "p max 2 1\na 1 2 1" << thousand << "234\n";
      EXPECT_THROW((void) import_network_from_dimacs<TestNet>(dimacs_file.string()), std::runtime_error);
    }
}

// An infinite capacity was written as inf, which is no JSON
TEST_F(NetUtilsTest, JsonHasNoInfiniteNumber)
{
  const double inf = std::numeric_limits<double>::infinity();
  TestNet net;
  auto a = net.insert_node(), b = net.insert_node(), c = net.insert_node();
  net.insert_arc(a, b, inf);
  net.insert_arc(b, c, 2.5);
  net.insert_arc(a, c, inf)->flow = inf;
  net.insert_arc(a, c, 1)->flow = std::numeric_limits<double>::quiet_NaN();
  export_network_to_json(net, json_file.string());
  std::ifstream file(json_file);
  const std::string saved((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

  const std::string json = network_to_json_string(net);
  EXPECT_EQ(saved, json);
  EXPECT_NE(json.find("{\"src\": 0, \"tgt\": 1, \"cap\": null, \"flow\": 0}"), std::string::npos) << json;
  EXPECT_NE(json.find("{\"src\": 1, \"tgt\": 2, \"cap\": 2.5, \"flow\": 0}"), std::string::npos) << json;
  EXPECT_NE(json.find("{\"src\": 0, \"tgt\": 2, \"cap\": null, \"flow\": null}"), std::string::npos) << json;
  EXPECT_NE(json.find("{\"src\": 0, \"tgt\": 2, \"cap\": 1, \"flow\": null}"), std::string::npos) << json;
  EXPECT_EQ(json.find("inf"), std::string::npos) << json;
  EXPECT_EQ(json.find("nan"), std::string::npos) << json;

  // A capacity of a byte is a number, and not a character
  Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, unsigned char>> bytes;
  auto u = bytes.insert_node(), v = bytes.insert_node();
  bytes.insert_arc(u, v, 65, 10);
  EXPECT_NE(network_to_json_string(bytes).find("\"cap\": 65, \"flow\": 10}"), std::string::npos);

  // and another type is written by its operator <<, which may change it
  Cents price{1250};
  std::ostringstream out;
  net_utils_detail::write_json_number(out, price);
  EXPECT_EQ(out.str(), "12.5");
}


//==============================================================================
// DIMACS Export/Import Tests
//==============================================================================

TEST_F(NetUtilsTest, ExportToDimacsBasic)
{
  auto net = generate_grid_network<TestNet>(3, 3, 10.0, false);

  export_network_to_dimacs(net, dimacs_file.string());

  std::ifstream file(dimacs_file);
  EXPECT_TRUE(file.good());

  std::string content((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());

  EXPECT_TRUE(content.find("p max 9") != std::string::npos);
  EXPECT_TRUE(content.find("n") != std::string::npos);
  EXPECT_TRUE(content.find("a") != std::string::npos);
}

TEST_F(NetUtilsTest, DimacsRoundTrip)
{
  // Create and export
  auto net1 = generate_grid_network<TestNet>(3, 3, 10.0, false);
  export_network_to_dimacs(net1, dimacs_file.string());

  // Import
  auto net2 = import_network_from_dimacs<TestNet>(dimacs_file.string());

  EXPECT_EQ(net2.vsize(), net1.vsize());
  EXPECT_EQ(net2.esize(), net1.esize());
  EXPECT_TRUE(net2.is_single_source());
  EXPECT_TRUE(net2.is_single_sink());
}

TEST_F(NetUtilsTest, DimacsFlowEquivalence)
{
  // Create network, compute flow, export
  auto net1 = generate_grid_network<TestNet>(4, 4, 10.0, false);
  auto flow1 = dinic_maximum_flow(net1);

  export_network_to_dimacs(net1, dimacs_file.string());

  // Import and compute flow
  auto net2 = import_network_from_dimacs<TestNet>(dimacs_file.string());
  auto flow2 = dinic_maximum_flow(net2);

  // Flows should be equal
  EXPECT_DOUBLE_EQ(flow1, flow2);
}

// Comments, blank lines and lines of other types are skipped
TEST_F(NetUtilsTest, DimacsImportSkipsCommentsAndBlankLines)
{
  std::ofstream(dimacs_file) << "c a network\n\n   \np max 3 2\nc between\n"
                             << "n 1 s\nn 3 t\na 1 2 5\nx unknown\na 2 3 4\n";
  auto net = import_network_from_dimacs<TestNet>(dimacs_file.string());
  EXPECT_EQ(net.vsize(), 3u);
  EXPECT_EQ(net.esize(), 2u);
  EXPECT_DOUBLE_EQ(dinic_maximum_flow(net), 4.0);
}

// A malformed file throws instead of indexing past the nodes or reading
// fields that were never set, which crashed
TEST_F(NetUtilsTest, DimacsImportRejectsMalformedFiles)
{
  for (const char *text : {"p max 3 1\na 1 9 5\n",           // node out of range
                           "p max 3 1\na 0 2 5\n",           // nodes start at 1
                           "p max 3 1\na 1 -1 5\n",          // negative node
                           "a 1 2 5\np max 3 1\n",           // arc before the problem
                           "n 1 s\np max 3 1\n",             // node before the problem
                           "p max\na 1 2 5\n",               // incomplete problem line
                           "p max 3 1\np max 3 1\n",         // a second problem line
                           "p max 3 1\na 1 2\n",             // arc without capacity
                           "p max 3 1\nn 4 s\n",             // designated node out of range
                           "p max 3 1\nn 1 x\n"})            // neither s nor t
    {
      std::ofstream(dimacs_file) << text;
      EXPECT_THROW(import_network_from_dimacs<TestNet>(dimacs_file.string()),
                   std::runtime_error) << text;
    }
}


// A capacity that does not fit in the type of the flow was cut down to its
// bits: 2^32 + 1 was 1 in an int
TEST_F(NetUtilsTest, DimacsImportRejectsACapacityThatDoesNotFit)
{
  using IntNet = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, int>>;
  auto load = [this] (const std::string & cap)
    {
      std::ofstream(dimacs_file) << "p max 2 1\na 1 2 " << cap << "\n";
      return import_network_from_dimacs<IntNet>(dimacs_file.string());
    };

  for (const char * cap : {"0", "7", "2147483647"})
    EXPECT_EQ(std::to_string(load(cap).get_first_arc()->cap), cap);
  EXPECT_EQ(load("+7\r").get_first_arc()->cap, 7);
  for (const char * cap : {"2147483648", "4294967295", "4294967296", "4294967297", "9223372036854775807",
                           "-2147483649", "9223372036854775808", "2.5", "5x", "x", "+", "-", "+-0", ""})
    EXPECT_THROW((void) load(cap), std::runtime_error) << cap;

  // In a double, as in the other tests, any capacity of the format fits
  std::ofstream(dimacs_file) << "p max 2 1\na 1 2 4294967297\n";
  EXPECT_EQ(import_network_from_dimacs<TestNet>(dimacs_file.string()).get_first_arc()->cap, 4294967297.0);
  std::ofstream(dimacs_file) << "p max 2 1\na 1 2 x\n";
  EXPECT_THROW((void) import_network_from_dimacs<TestNet>(dimacs_file.string()), std::runtime_error);
}

namespace
{
  /// Saves in DIMACS an arc of each capacity, with a flow of type F, and
  /// loads it: those of an unsigned flow from 2^63 on were written as
  /// negative numbers
  template <typename F>
  void dimacs_keeps(const std::filesystem::path & file, std::initializer_list<F> caps)
  {
    using Net = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, F>>;
    for (const F cap : caps)
      {
        Net net;
        auto a = net.insert_node(), b = net.insert_node();
        net.insert_arc(a, b, cap);
        export_network_to_dimacs(net, file.string());
        EXPECT_EQ(import_network_from_dimacs<Net>(file.string()).get_first_arc()->cap, cap);
      }

    // A negative number is no capacity of an unsigned flow, nor one more
    // than the largest
    std::ostringstream most;
    most << +std::numeric_limits<F>::max();
    for (const std::string & cap : {std::string("-1"), most.str() + "0"})
      {
        std::ofstream(file) << "p max 2 1\na 1 2 " << cap << "\n";
        EXPECT_THROW((void) import_network_from_dimacs<Net>(file.string()), std::runtime_error) << cap;
      }
  }
}

TEST_F(NetUtilsTest, DimacsKeepsEveryCapacityOfAnUnsignedFlow)
{
  constexpr unsigned long long most = std::numeric_limits<unsigned long long>::max();
  dimacs_keeps<unsigned long long>(dimacs_file, {0, 7, most / 2, most / 2 + 1, most - 1, most});
  dimacs_keeps<unsigned int>(dimacs_file, {0, 65, 2147483648U, 4294967295U});
  dimacs_keeps<unsigned char>(dimacs_file, {0, 10, 65, 255});
  dimacs_keeps<bool>(dimacs_file, {false, true});
}

// The format has only integers: an infinite capacity was written as another
// number, which no network took back
TEST_F(NetUtilsTest, DimacsHasNoInfiniteCapacity)
{
  const double inf = std::numeric_limits<double>::infinity();
  for (const double cap : {inf, std::numeric_limits<double>::quiet_NaN(), 0x1p63, 1e300})
    {
      std::filesystem::remove(dimacs_file);
      TestNet net;
      auto a = net.insert_node(), b = net.insert_node();
      net.insert_arc(a, b, 1.0)->cap = cap;
      EXPECT_THROW(export_network_to_dimacs(net, dimacs_file.string()), std::runtime_error) << cap;
      EXPECT_FALSE(std::filesystem::exists(dimacs_file)) << cap;
    }
  const double most = 0x1.fffffffffffffp62; // the largest that fits
  TestNet net;
  auto a = net.insert_node(), b = net.insert_node();
  net.insert_arc(a, b, most);
  export_network_to_dimacs(net, dimacs_file.string());
  EXPECT_EQ(import_network_from_dimacs<TestNet>(dimacs_file.string()).get_first_arc()->cap, most);
}


//==============================================================================
// Benchmark Utilities Tests
//==============================================================================

TEST_F(NetUtilsTest, BenchmarkMaxFlow)
{
  auto net = generate_grid_network<TestNet>(5, 5, 10.0, false);  // unidirectional

  auto result = benchmark_maxflow(net, [](auto& n) {
    return dinic_maximum_flow(n);
  }, "Dinic");

  EXPECT_GT(result.flow_value, 0.0);
  EXPECT_GE(result.elapsed_ms, 0.0);
  EXPECT_EQ(result.algorithm_name, "Dinic");
}

TEST_F(NetUtilsTest, PrintBenchmarkResults)
{
  std::vector<MaxFlowBenchmarkResult<double>> results;

  results.push_back({100.0, 1.5, "Algorithm A"});
  results.push_back({100.0, 2.3, "Algorithm B"});

  // Just verify it doesn't crash
  testing::internal::CaptureStdout();
  print_benchmark_results(results);
  std::string output = testing::internal::GetCapturedStdout();

  EXPECT_TRUE(output.find("Algorithm A") != std::string::npos);
  EXPECT_TRUE(output.find("Algorithm B") != std::string::npos);
}


//==============================================================================
// Stress Tests
//==============================================================================

TEST_F(NetUtilsTest, LargeRandomNetwork)
{
  NetworkGenParams params;
  params.num_nodes = 100;
  params.num_arcs = 500;
  params.seed = 42;

  auto net = generate_random_network<TestNet>(params);

  EXPECT_EQ(net.vsize(), 100);
  EXPECT_GE(net.esize(), 99);  // At least connected path
  // Don't run flow since multi-source/multi-sink
}

TEST_F(NetUtilsTest, LargeGridNetwork)
{
  auto net = generate_grid_network<TestNet>(20, 20, 100.0, false);  // unidirectional

  EXPECT_EQ(net.vsize(), 400);

  // Should complete in reasonable time
  auto flow = dinic_maximum_flow(net);
  EXPECT_GT(flow, 0.0);
}


int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

namespace
{
  // The arcs of a random network: their ends, by the order of the nodes
  template <class Net>
  DynArray<std::pair<size_t, size_t>> ends_of(const Net & net)
  {
    DynMapTree<typename Net::Node *, size_t> place;
    for (Node_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      place.insert(it.get_curr_ne(), place.size());
    DynArray<std::pair<size_t, size_t>> ends;
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
      ends.append({place.find(net.get_src_node(it.get_curr_ne())), place.find(net.get_tgt_node(it.get_curr_ne()))});
    return ends;
  }

  // Checks the costs of a random network of a type, between two bounds, and
  // that its arcs and capacities are those of the network without costs
  template <class Net>
  void check_random_costs(const double least, const double most)
  {
    using Flow = typename Net::Flow_Type;
    NetworkGenParams params;
    params.num_nodes = 6;
    params.num_arcs = 40;
    params.min_cost = least;
    params.max_cost = most;
    params.seed = 11;
    auto net = generate_random_network<Net>(params);
    auto plain = generate_random_network<Net_Graph<Net_Node<>, Net_Arc<Empty_Class, Flow>>>(params);
    ASSERT_EQ(net.get_num_arcs(), 40u);
    const auto ends = ends_of(net), plain_ends = ends_of(plain);
    ASSERT_EQ(ends.size(), plain_ends.size());
    for (size_t i = 0; i < ends.size(); ++i)
      EXPECT_EQ(ends.access(i), plain_ends.access(i)) << i;

    auto jt = plain.get_arc_it();
    DynSetTree<Flow> costs;
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne(), jt.next_ne())
      {
        auto a = it.get_curr_ne();
        EXPECT_EQ(a->cap, jt.get_curr_ne()->cap);
        EXPECT_EQ(a->flow, 0);
        EXPECT_GE(static_cast<double>(a->cost), least);
        EXPECT_LE(static_cast<double>(a->cost), most);
        costs.insert(a->cost);
      }
    EXPECT_GT(costs.size(), std::floor(most) > std::ceil(least) ? 1u : 0u);

    auto again = generate_random_network<Net>(params); // the same seed, the same costs
    auto kt = again.get_arc_it();
    for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne(), kt.next_ne())
      EXPECT_EQ(it.get_curr_ne()->cost, kt.get_curr_ne()->cost);
  }
}

// The arcs with a cost take one of the interval, in a network of the
// library with costs, which did not compile, and in one of arcs with a
// cost, where all were 0
TEST_F(NetUtilsTest, ARandomNetworkHasRandomCosts)
{
  using Bounds = std::pair<double, double>;
  for (const auto & [least, most] : {Bounds{7, 9}, Bounds{-2.5, 3.5}, Bounds{-2.5, -1.5}, Bounds{0, 0}})
    {
      SCOPED_TRACE(testing::Message() << least << " to " << most);
      check_random_costs<Net_Cost_Graph<>>(least, most);
      check_random_costs<Net_Cost_Graph<Net_Node<>, Net_Cost_Arc<Empty_Class, int>>>(least, most);
      check_random_costs<Net_Graph<Net_Node<>, Net_Cost_Arc<>>>(least, most);
      check_random_costs<Net_Graph<Net_Node<>, Net_Cost_Arc<Empty_Class, long long>>>(least, most);
    }
}

// Each integer capacity is of the interval, whose least number may not be
// an integer: between 1.2 and 2.1 they were 1. Without integers between
// 1.2 and 1.8, it is the next one
TEST_F(NetUtilsTest, AnIntegerCapacityIsNotBelowTheLeastOne)
{
  using Net = Net_Graph<Net_Node<>, Net_Arc<Empty_Class, int>>;
  struct Case
  {
    double least, most;
    int first, last;
  };
  for (const Case c : {Case{1.2, 2.1, 2, 2}, Case{1.5, 3.5, 2, 3}, Case{1.2, 1.8, 2, 2}, Case{0.5, 1.5, 1, 1},
                       Case{3, 3, 3, 3}, Case{1, 4, 1, 3}, Case{0, 2.5, 0, 2}})
    {
      SCOPED_TRACE(testing::Message() << c.least << " to " << c.most);
      auto net = generate_random_network<Net>(5, 200, c.least, c.most, 3);
      int first = std::numeric_limits<int>::max(), last = -1;
      for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        {
          first = std::min(first, it.get_curr_ne()->cap);
          last = std::max(last, it.get_curr_ne()->cap);
        }
      EXPECT_EQ(first, c.first);
      EXPECT_EQ(last, c.last);
    }
}

// A capacity or a cost beyond its integer type is an error: the conversion
// of 2^31 to an int of 32 bits is not defined. The last ones that fit do
TEST_F(NetUtilsTest, ANumberBeyondItsTypeIsNotDrawn)
{
  using Whole = Net_Cost_Graph<Net_Node<>, Net_Cost_Arc<Empty_Class, std::int32_t>>;
  using Wide = Net_Graph<Net_Node<>, Net_Arc<Empty_Class, std::int64_t>>;
  using Natural = Net_Graph<Net_Node<>, Net_Arc<Empty_Class, std::uint32_t>>;
  using Open = Net_Graph<Net_Node<>, Net_Arc<Empty_Class, bool>>;
  auto draw = [] <class Net> (const Net *, const double least, const double most, const bool cost = false)
    {
      NetworkGenParams params;
      params.num_nodes = 2;
      params.num_arcs = 1;
      params.seed = 3;
      (cost ? params.min_cost : params.min_capacity) = least;
      (cost ? params.max_cost : params.max_capacity) = most;
      const auto net = generate_random_network<Net>(params);
      if constexpr (requires { net.get_first_arc()->cost; })
        if (cost)
          return static_cast<long long>(net.get_first_arc()->cost);
      return static_cast<long long>(net.get_first_arc()->cap);
    };
  const Whole * whole = nullptr;
  const Wide * wide = nullptr;
  const Natural * natural = nullptr;
  const Open * open = nullptr;
  for (const bool cost : {false, true})
    {
      EXPECT_EQ(draw(whole, 2147483646.5, 2147483647.75, cost), 2147483647);
      EXPECT_THROW(draw(whole, 2147483647.25, 2147483647.75, cost), std::domain_error);
      EXPECT_THROW(draw(whole, 1e10, 2e10, cost), std::domain_error);
    }
  EXPECT_EQ(draw(whole, -2147483648.5, -2147483647.5, true), -2147483648LL);
  EXPECT_THROW(draw(whole, -2147483650.5, -2147483649.5, true), std::domain_error);
  EXPECT_EQ(draw(natural, 4294967295.0, 4294967295.5), 4294967295LL);
  EXPECT_THROW(draw(natural, 4294967296.0, 4294967296.0), std::domain_error);
  EXPECT_EQ(draw(wide, 9223372036854774784.0, 9223372036854774784.0), 9223372036854774784LL);
  EXPECT_THROW(draw(wide, 9223372036854775808.0, 9223372036854775808.0), std::domain_error);
  EXPECT_EQ(draw(open, 0, 0), 0);
  EXPECT_EQ(draw(open, 1, 100), 1); // any number but 0 is true
}

// A network of the user, whose only insert_arc() takes the capacity and
// hides the others, had its random networks, and still has them
struct Net_With_One_Insertion : Net_Graph<>
{
  Arc *insert_arc(Node *from, Node *to, const Flow_Type &cap)
  {
    ++insertions;
    return Net_Graph<>::insert_arc(from, to, cap);
  }

  size_t insertions = 0;
};

TEST_F(NetUtilsTest, ARandomNetworkOfTheUserInsertsItsArcs)
{
  auto net = generate_random_network<Net_With_One_Insertion>(5, 20, 2.0, 3.0, 7);
  EXPECT_EQ(net.get_num_arcs(), 20u);
  EXPECT_EQ(net.insertions, 20u);
  for (Arc_Iterator<Net_With_One_Insertion> it(net); it.has_curr(); it.next_ne())
    {
      EXPECT_GE(it.get_curr_ne()->cap, 2.0);
      EXPECT_LE(it.get_curr_ne()->cap, 3.0);
    }
}

namespace
{
  /// The network that a text in DIMACS gives, or the message of the error
  template <class Net = TestNet>
  std::string what_loads(const std::filesystem::path & file, const std::string & text)
  {
    std::ofstream(file, std::ios::binary) << text;
    try
      {
        const Net net = import_network_from_dimacs<Net>(file.string());
        std::ostringstream out;
        out.precision(std::numeric_limits<double>::max_digits10);
        out << net.vsize();
        for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
          out << ' ' << +it.get_curr_ne()->cap;
        return out.str();
      }
    catch (const std::runtime_error &)
      {
        return "error";
      }
  }
}

// A file that was cut, that is of another problem, or that cannot be read
// gave the network of what there was. Cut at any place, but its last end of
// line, it is rejected now
TEST_F(NetUtilsTest, DimacsIsWholeOrIsRejected)
{
  const std::string text = "c a network\np max 3 2\nn 1 s\nn 3 t\na 1 2 57\na 2 3 4\n";
  EXPECT_EQ(what_loads(dimacs_file, text), "3 57 4");
  EXPECT_EQ(what_loads(dimacs_file, text.substr(0, text.size() - 1)), "3 57 4");
  for (size_t n = 0; n + 1 < text.size(); ++n)
    EXPECT_EQ(what_loads(dimacs_file, text.substr(0, n)), "error") << text.substr(0, n);

  EXPECT_EQ(what_loads(dimacs_file, text + "a 1 3 4\n"), "error") << "an arc more";
  for (const char * bad : {"", "c only a comment\n", "p min 2 1\na 1 2 5\n", "p min 2 1\na 1 2 0 8 3\n",
                           "p max 2 1 7\na 1 2 5\n", "p max 2 1x\na 1 2 5\n", "p max 2 1\nn 1 s t\na 1 2 5\n",
                           "p max 2 1\nn 1 sx\na 1 2 5\n", "p max 2 1\na 1 2 5 8\n",
                           // Fields that touch, and numbers that wrapped around
                           "p max 2+1\na 1 2 5\n", "pmax 2 1\na 1 2 5\n", "p max 2 1\nn1 s\na 1 2 5\n",
                           "p max 2 1\nn 1s\na 1 2 5\n", "p max 2 1\na1 2 5\n", "p max 3 1\na1 2 3 5\n",
                           "p max 2 1\nn1 1 s\na 1 2 5\n", "p max 2 1\na 1 2+5\n",
                           "p max 2 1\na 1+2 5\n", "p max -18446744073709551614 1\na 1 2 5\n",
                           "p max 2 1\na 1 -18446744073709551614 5\n", "p max 2 1\nn -18446744073709551614 t\na 1 2 5\n",
                           "p max 2 1x\na 1 2 5\n", "p max 2 -18446744073709551615\na 1 2 5\n"})
    EXPECT_EQ(what_loads(dimacs_file, bad), "error") << bad;

  for (const char * good : {"p max 0 0\n", "p max 0 0", "p  max\t0  0 \r\n"})
    EXPECT_EQ(what_loads(dimacs_file, good), "0") << good;
  EXPECT_EQ(what_loads(dimacs_file, "p max 2 1\r\nn 1 s\r\nn 2 t\r\na 1 2 5\r\n"), "2 5");

  // A directory opens in some systems, and then its read fails
  EXPECT_THROW((void) import_network_from_dimacs<TestNet>(std::filesystem::temp_directory_path().string()),
               std::runtime_error);
}

// The network takes its sources and its sinks from its arcs: a file that gives
// others was the network of another problem. In the first one, the maximum
// flow from 2 to 3 is 9, and that of the network was 2
TEST_F(NetUtilsTest, DimacsHasTheTerminalsOfItsNetwork)
{
  const std::string chain = "a 1 2 2\na 2 3 9\na 3 4 2\n";
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 2 s\nn 3 t\n" + chain), "error");
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 1 s\nn 3 t\n" + chain), "error");
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 2 s\nn 4 t\n" + chain), "error");
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 4 s\nn 1 t\n" + chain), "error");
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 1 s\nn 1 t\n" + chain), "error");
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 1 s\nn 4 t\n" + chain), "4 2 9 2");
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\n" + chain + "n 4 t\nn 1 s\n"), "4 2 9 2") << "at the end";
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 1 s\n" + chain), "4 2 9 2") << "without a sink";
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 4 t\n" + chain), "4 2 9 2") << "without a source";
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\n" + chain), "4 2 9 2") << "without them";
  EXPECT_EQ(what_loads(dimacs_file, "p max 5 3\n" + chain + "n 5 s\nn 1 s\nn 4 t\n"), "5 2 9 2") << "one without arcs";
  for (const char * both : {"n 1 s\nn 5 s\nn 4 t\nn 5 t\n", "n 1 s\nn 5 t\nn 4 t\nn 5 s\n"})
    EXPECT_EQ(what_loads(dimacs_file, "p max 5 3\n" + chain + both), "error") << "one node for both";

  // The source has an arc into it; or another node would be one more source,
  // or one more sink
  EXPECT_EQ(what_loads(dimacs_file, "p max 3 3\nn 1 s\nn 3 t\na 1 2 7\na 2 3 6\na 2 1 1\n"), "error");
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 1 s\nn 3 t\na 1 2 7\na 2 3 6\na 4 2 1\n"), "error");
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 1 s\nn 3 t\na 1 2 7\na 2 3 6\na 2 4 1\n"), "error");
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 3\nn 1 s\nn 4 s\nn 3 t\na 1 2 7\na 2 3 6\na 4 2 1\n"), "4 7 6 1");

  // A node without arcs carries no flow
  EXPECT_EQ(what_loads(dimacs_file, "p max 4 2\nn 1 s\nn 3 t\na 1 2 7\na 2 3 6\n"), "4 7 6");
  EXPECT_EQ(what_loads(dimacs_file, "p max 2 0\nn 1 s\nn 2 t\n"), "2");
}

// What the format has are integers, and the type of the flow must have each
// one: 2.5 was 2, 1e3 was 1, and 2^53 + 1 was 2^53
TEST_F(NetUtilsTest, DimacsHasTheCapacityThatItSays)
{
  auto load = [this] <class F> (F, const std::string & cap)
    {
      using Net = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, F>>;
      return what_loads<Net>(dimacs_file, "p max 2 1\na 1 2 " + cap + "\n");
    };

  for (const char * cap : {"2.5", "2.0", "5x", "1e3", "x", "-", "", "1,234", "1.234", "9223372036854775808",
                           "9007199254740993", "9223372036854775807", "-9007199254740993"})
    EXPECT_EQ(load(0.0, cap), "error") << cap;
  EXPECT_EQ(load(0.0, "16777217"), "2 16777217");
  EXPECT_EQ(load(0.0, "9007199254740992"), "2 9007199254740992");
  EXPECT_EQ(load(0.0, "9223372036854774784"), "2 9.2233720368547748e+18") << "the last double below 2^63";
  EXPECT_EQ(load(0LL, "9223372036854775807"), "2 9223372036854775807");
  EXPECT_EQ(load(0ULL, "18446744073709551615"), "2 18446744073709551615");
  EXPECT_EQ(load(0ULL, "-1"), "error");

  // A float has no 2^24 + 1
  auto as_float = [] (const char * cap)
    {
      std::istringstream in(cap);
      float x = 0;
      return net_utils_detail::read_dimacs_capacity(in, x) ? x : -1.0F;
    };
  EXPECT_EQ(as_float("16777216"), 16777216.0F);
  EXPECT_EQ(as_float("16777217"), -1.0F);
  EXPECT_EQ(as_float("9223372036854775807"), -1.0F);
}

// A maximum flow has no negative capacity, whatever the type, and the error
// says the line of the file
TEST_F(NetUtilsTest, DimacsHasNoNegativeCapacity)
{
  auto error_of = [this] <class F> (F, const std::string & cap) -> std::string
    {
      using Net = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, F>>;
      std::ofstream(dimacs_file) << "p max 2 1\na 1 2 " + cap + "\n";
      try
        {
          return "loaded " + std::to_string(import_network_from_dimacs<Net>(dimacs_file.string()).get_first_arc()->cap);
        }
      catch (const std::runtime_error & e)
        {
          return e.what();
        }
    };

  for (const char * cap : {"-1", "-2147483648", "-9223372036854775808"})
    for (const std::string & error : {error_of(0, cap), error_of(0LL, cap), error_of(0.0, cap), error_of(0U, cap)})
      EXPECT_NE(error.find(dimacs_file.string() + ":2: "), std::string::npos) << cap << ": " << error;
  EXPECT_EQ(error_of(0, "-0"), "loaded 0");
}

// A node without arcs is a source and a sink. If it was the only one of each,
// the file gave it as both, which the import rejects. Here is each digraph of
// up to three nodes, with loops
TEST_F(NetUtilsTest, DimacsLoadsWhatItSaves)
{
  size_t num_alone = 0;
  for (size_t n = 0; n <= 3; ++n)
    for (size_t arcs = 0; arcs < size_t(1) << n * n; ++arcs)
      {
        TestNet net;
        Array<TestNet::Node *> nodes;
        std::ostringstream want;
        for (size_t i = 0; i < n; ++i)
          nodes.append(net.insert_node());
        want << n;
        for (size_t i = 0; i < n * n; ++i)
          if (arcs >> i & 1)
            {
              net.insert_arc(nodes(i / n), nodes(i % n), i + 1.0);
              want << ' ' << i + 1;
            }

        // The only node without arcs into it, or out of them, has a line if
        // it has arcs
        std::string lines;
        for (const char kind : {'s', 't'})
          {
            size_t num = 0, one = 0, num_arcs = 0;
            for (size_t i = 0; i < n; ++i)
              {
                size_t in = 0, out = 0;
                for (size_t k = 0; k < n; ++k)
                  {
                    out += arcs >> (i * n + k) & 1;
                    in += arcs >> (k * n + i) & 1;
                  }
                if ((kind == 's' ? in : out) == 0)
                  {
                    ++num;
                    one = i + 1;
                    num_arcs = in + out;
                  }
              }
            if (num == 1 and num_arcs > 0)
              lines += "n " + std::to_string(one) + ' ' + kind + '\n';
            num_alone += num == 1 and num_arcs == 0;
          }

        export_network_to_dimacs(net, dimacs_file.string());
        std::ostringstream text;
        text << std::ifstream(dimacs_file).rdbuf();
        std::string saved, line;
        for (std::istringstream in(text.str()); std::getline(in, line);)
          if (line[0] == 'n')
            saved += line + '\n';
        EXPECT_EQ(saved, lines) << text.str();
        EXPECT_EQ(what_loads(dimacs_file, text.str()), want.str()) << text.str();
      }
  EXPECT_GT(num_alone, 2U) << "by itself, and beside a cycle";
}

// The exports returned as if they had saved the network. A directory cannot
// be opened to write, nor can a file whose directory is none
TEST_F(NetUtilsTest, AnExportThatDoesNotSaveThrows)
{
  auto net = generate_grid_network<TestNet>(2, 2, 10.0, false);
  // Nothing can be inside a file that is there
  std::ofstream(dimacs_file) << "a file\n";
  for (const std::filesystem::path & place : {std::filesystem::temp_directory_path(), dimacs_file / "file"})
    {
      EXPECT_THROW(export_network_to_dot(net, place.string()), std::runtime_error) << place;
      EXPECT_THROW(export_network_to_json(net, place.string()), std::runtime_error) << place;
      EXPECT_THROW(export_network_to_dimacs(net, place.string()), std::runtime_error) << place;
    }

  // A device that is always full takes the characters, and fails at the end
  if (not std::filesystem::exists("/dev/full"))
    return;
  EXPECT_THROW(export_network_to_dot(net, "/dev/full"), std::runtime_error);
  EXPECT_THROW(export_network_to_json(net, "/dev/full"), std::runtime_error);
  EXPECT_THROW(export_network_to_dimacs(net, "/dev/full"), std::runtime_error);
}

namespace
{
  /// Whether JSON has the capacity and the flow of an arc, digit by digit
  template <typename F>
  void expect_json_keeps(std::initializer_list<F> numbers)
  {
    using Net = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, F>>;
    for (const F x : numbers)
      {
        Net net;
        auto a = net.insert_node(), b = net.insert_node();
        net.insert_arc(a, b, x)->flow = x;
        const std::string json = network_to_json_string(net);
        for (const std::string key : {"\"cap\": ", "\"flow\": "})
          {
            std::istringstream in(json.substr(json.find(key) + key.size()));
            in.imbue(std::locale::classic());
            F got = 0;
            in >> got;
            EXPECT_EQ(got, x) << json;
          }
      }
  }
}

// Six digits made a full arc of one with a unit left: 1234567 and 1234566
// were both 1234570
TEST_F(NetUtilsTest, JsonHasTheDigitsOfAFloatingFlow)
{
  expect_json_keeps<double>({1234567, 1234566, 1.23456789, 0.1, 1.0 / 3, 9007199254740991.0,
                             std::numeric_limits<double>::max(), std::numeric_limits<double>::min()});
  expect_json_keeps<int>({0, 1234567, std::numeric_limits<int>::max()});
}

// A flow of a byte was a character, a zero among them; a name with blanks and
// a color with # went without quotes; and the cost was not there
TEST_F(NetUtilsTest, DotHasNumbersNamesAndCosts)
{
  Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, unsigned char>> bytes;
  auto p = bytes.insert_node(), q = bytes.insert_node();
  bytes.insert_arc(p, q, 65);
  EXPECT_NE(network_to_dot_string(bytes).find("0 -> 1 [label=\"0/65\"]"), std::string::npos);

  Net_Cost_Graph<> net;
  auto a = net.insert_node(), b = net.insert_node();
  net.insert_arc(a, b, 8, 17)->flow = 8;
  auto arc = [&net] (const bool flow, const bool cap, const bool cost)
    {
      DotExportOptions options;
      options.show_flow = flow;
      options.show_capacity = cap;
      options.show_cost = cost;
      options.use_colors = false;
      const std::string dot = network_to_dot_string(net, options);
      const size_t from = dot.find("0 -> 1 ");
      return dot.substr(from + 7, dot.find(';', from) - from - 7);
    };
  EXPECT_EQ(arc(true, true, false), "[label=\"8/8\"]");
  EXPECT_EQ(arc(true, true, true), "[label=\"8/8 cost=17\"]");
  EXPECT_EQ(arc(true, false, true), "[label=\"8 cost=17\"]");
  EXPECT_EQ(arc(false, true, true), "[label=\"8 cost=17\"]");
  EXPECT_EQ(arc(false, false, true), "[label=\"cost=17\"]");
  EXPECT_EQ(arc(false, false, false), "[]");

  DotExportOptions options;
  options.show_cost = true;
  options.graph_name = "Red de Cali";
  options.source_color = "#ff0000";
  options.sink_color = "\"#00ff00\"";
  options.saturated_color = "0.5 1 1";
  EXPECT_EQ(network_to_dot_string(net, options),
            "digraph \"Red de Cali\" {\n  rankdir=LR;\n  node [shape=circle];\n"
            "  0 [style=filled, fillcolor=\"#ff0000\"];\n  1 [style=filled, fillcolor=\"#00ff00\"];\n"
            "  0 -> 1 [label=\"8/8 cost=17\", color=\"0.5 1 1\"];\n}\n");
  export_network_to_dot(net, dot_file.string(), options);
  EXPECT_EQ(text_of(dot_file), network_to_dot_string(net, options));

  // A name that needs no quotes has none, and a graph can have no name
  EXPECT_EQ(network_to_dot_string(net).find("digraph Network {\n"), 0u);
  options.graph_name = "";
  EXPECT_EQ(network_to_dot_string(net, options).find("digraph {\n"), 0u);
}
