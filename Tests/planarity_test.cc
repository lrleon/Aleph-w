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
 * @file planarity_test.cc
 * @brief Tests for Planarity_Test.H.
 */

# include <gtest/gtest.h>

# include <algorithm>
# include <array>
# include <cstdlib>
# include <cstdint>
# include <filesystem>
# include <functional>
# include <fstream>
# include <limits>
# include <optional>
# include <random>
# include <sstream>
# include <string>
# include <tuple>
# include <unordered_map>
# include <utility>
# include <vector>

# include <Planarity_Test.H>
# include "marked_numbers.H"
# include <ah-errors.H>
# include <tpl_agraph.H>
# include <tpl_graph.H>

using namespace Aleph;

namespace
{
  using UGraph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  using DGraph = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
  using ArrayUGraph = Array_Graph<Graph_Anode<int>, Graph_Aarc<int>>;

  using UNode = UGraph::Node;
  using UArc = UGraph::Arc;

  using Edge = std::pair<size_t, size_t>;

  template <class GT>
  struct Built_Graph
  {
    GT g;
    std::vector<typename GT::Node *> nodes;
    std::vector<typename GT::Arc *> arcs;
  };


  Built_Graph<UGraph>
  build_ugraph(const size_t n,
               const std::vector<Edge> & edges)
  {
    Built_Graph<UGraph> built;
    built.nodes.reserve(n);
    built.arcs.reserve(edges.size());

    for (size_t i = 0; i < n; ++i)
      built.nodes.push_back(built.g.insert_node(static_cast<int>(i)));

    for (const auto & [u, v] : edges)
      if (u < n and v < n)
        built.arcs.push_back(built.g.insert_arc(built.nodes[u], built.nodes[v], 1));

    return built;
  }


  Built_Graph<DGraph>
  build_dgraph(const size_t n,
               const std::vector<Edge> & arcs)
  {
    Built_Graph<DGraph> built;
    built.nodes.reserve(n);
    built.arcs.reserve(arcs.size());

    for (size_t i = 0; i < n; ++i)
      built.nodes.push_back(built.g.insert_node(static_cast<int>(i)));

    for (const auto & [u, v] : arcs)
      if (u < n and v < n)
        built.arcs.push_back(built.g.insert_arc(built.nodes[u], built.nodes[v], 1));

    return built;
  }


  Built_Graph<ArrayUGraph>
  build_array_ugraph(const size_t n,
                     const std::vector<Edge> & edges)
  {
    Built_Graph<ArrayUGraph> built;
    built.nodes.reserve(n);
    built.arcs.reserve(edges.size());

    for (size_t i = 0; i < n; ++i)
      built.nodes.push_back(built.g.insert_node(static_cast<int>(i)));

    for (const auto & [u, v] : edges)
      if (u < n and v < n)
        built.arcs.push_back(built.g.insert_arc(built.nodes[u], built.nodes[v], 1));

    return built;
  }


  std::vector<Edge> complete_graph_edges(const size_t n)
  {
    std::vector<Edge> edges;
    for (size_t u = 0; u < n; ++u)
      for (size_t v = u + 1; v < n; ++v)
        edges.emplace_back(u, v);
    return edges;
  }


  std::vector<Edge> complete_bipartite_edges(const size_t left,
                                             const size_t right)
  {
    std::vector<Edge> edges;
    for (size_t u = 0; u < left; ++u)
      for (size_t v = 0; v < right; ++v)
        edges.emplace_back(u, left + v);
    return edges;
  }


  uint64_t dart_key(const int u, const int v)
  {
    return (static_cast<uint64_t>(static_cast<uint32_t>(u)) << 32)
           | static_cast<uint32_t>(v);
  }


  size_t component_count(const size_t n, const std::vector<Edge> & edges)
  {
    std::vector<std::vector<int>> adj(n);
    for (const auto & [u, v] : edges)
      {
        adj[u].push_back(static_cast<int>(v));
        adj[v].push_back(static_cast<int>(u));
      }

    std::vector<int> vis(n, 0);
    size_t comps = 0;

    for (size_t s = 0; s < n; ++s)
      {
        if (vis[s])
          continue;

        ++comps;
        std::vector<int> stack = {static_cast<int>(s)};
        vis[s] = 1;

        while (not stack.empty())
          {
            const int v = stack.back();
            stack.pop_back();
            for (const int w : adj[static_cast<size_t>(v)])
              if (not vis[static_cast<size_t>(w)])
                {
                  vis[static_cast<size_t>(w)] = 1;
                  stack.push_back(w);
                }
          }
      }

    return comps;
  }


  std::optional<bool>
  brute_force_planarity_oracle(const size_t n,
                               const std::vector<Edge> & edges,
                               const size_t max_combinations = 200000)
  {
    if (n <= 4)
      return true;

    if (edges.empty())
      return true;

    std::vector<std::vector<int>> adj(n);
    for (const auto & [u, v] : edges)
      {
        adj[u].push_back(static_cast<int>(v));
        adj[v].push_back(static_cast<int>(u));
      }

    const size_t m = edges.size();
    const size_t c = component_count(n, edges);

    // This bound is valid only for connected simple planar graphs.
    if (c == 1 and n >= 3 and m > 3 * n - 6)
      return false;

    std::vector<std::vector<std::vector<int>>> order_options(n);
    size_t combinations = 1;

    for (size_t v = 0; v < n; ++v)
      {
        auto neigh = adj[v];
        std::sort(neigh.begin(), neigh.end());

        const size_t d = neigh.size();
        if (d <= 2)
          {
            order_options[v].push_back(std::move(neigh));
            continue;
          }

        const int first = neigh.front();
        std::vector<int> tail(neigh.begin() + 1, neigh.end());
        std::sort(tail.begin(), tail.end());

        do
          {
            std::vector<int> order;
            order.reserve(d);
            order.push_back(first);
            order.insert(order.end(), tail.begin(), tail.end());
            order_options[v].push_back(std::move(order));
          }
        while (std::next_permutation(tail.begin(), tail.end()));

        combinations *= order_options[v].size();
        if (combinations > max_combinations)
          return std::nullopt;
      }

    std::vector<std::pair<int, int>> darts;
    darts.reserve(2 * m);
    std::unordered_map<uint64_t, int> dart_id;

    for (const auto & [u, v] : edges)
      {
        const int duv = static_cast<int>(darts.size());
        darts.emplace_back(static_cast<int>(u), static_cast<int>(v));
        dart_id.emplace(dart_key(static_cast<int>(u), static_cast<int>(v)), duv);

        const int dvu = static_cast<int>(darts.size());
        darts.emplace_back(static_cast<int>(v), static_cast<int>(u));
        dart_id.emplace(dart_key(static_cast<int>(v), static_cast<int>(u)), dvu);
      }

    std::vector<int> alpha(darts.size(), -1);
    for (size_t i = 0; i < darts.size(); ++i)
      {
        const auto [u, v] = darts[i];
        alpha[i] = dart_id.at(dart_key(v, u));
      }

    std::vector<size_t> selected(n, 0);
    std::vector<size_t> vars;
    vars.reserve(n);
    for (size_t v = 0; v < n; ++v)
      if (order_options[v].size() > 1)
        vars.push_back(v);

    std::sort(vars.begin(), vars.end(),
              [&order_options](const size_t a, const size_t b)
    {
      return order_options[a].size() > order_options[b].size();
    });

    std::function<bool()> evaluate = [&]() -> bool
    {
      std::vector<int> sigma(darts.size(), -1);

      for (size_t v = 0; v < n; ++v)
        {
          const auto & ord = order_options[v][selected[v]];
          if (ord.empty())
            continue;

          for (size_t i = 0; i < ord.size(); ++i)
            {
              const int to = ord[i];
              const int next = ord[(i + 1) % ord.size()];

              const int a = dart_id.at(dart_key(static_cast<int>(v), to));
              const int b = dart_id.at(dart_key(static_cast<int>(v), next));
              sigma[a] = b;
            }
        }

      for (const int s : sigma)
        if (s < 0)
          return false;

      std::vector<int> vis(darts.size(), 0);
      size_t faces = 0;
      for (size_t d = 0; d < darts.size(); ++d)
        {
          if (vis[d])
            continue;

          ++faces;
          size_t x = d;
          while (not vis[x])
            {
              vis[x] = 1;
              x = static_cast<size_t>(sigma[static_cast<size_t>(alpha[x])]);
            }
        }

      size_t isolated_vertices = 0;
      for (size_t v = 0; v < n; ++v)
        if (adj[v].empty())
          ++isolated_vertices;
      const size_t component_faces = faces + isolated_vertices;
      const size_t global_faces = component_faces - (c == 0 ? 0 : (c - 1));

      return static_cast<long long>(n)
             - static_cast<long long>(m)
             + static_cast<long long>(global_faces)
             == static_cast<long long>(c) + 1;
    };

    std::function<bool(size_t)> dfs = [&](const size_t pos) -> bool
    {
      if (pos == vars.size())
        return evaluate();

      const size_t v = vars[pos];
      for (size_t i = 0; i < order_options[v].size(); ++i)
        {
          selected[v] = i;
          if (dfs(pos + 1))
            return true;
        }

      return false;
    };

    return dfs(0);
  }


  // Whether the rotations of r are a planar embedding of the simple graph
  // of edges: each rotation is a permutation of the neighbors of its node,
  // and the faces that they trace satisfy Euler's formula in each component
  bool is_planar_embedding(const Built_Graph<UGraph> & built,
                           const std::vector<Edge> & edges,
                           const Planarity_Test_Result<UGraph> & r)
  {
    const size_t n = built.nodes.size();
    std::unordered_map<UNode *, size_t> idx;
    for (size_t i = 0; i < n; ++i)
      idx[built.nodes[i]] = i;

    std::vector<std::vector<size_t>> adj(n);
    std::vector<Edge> simple;
    for (const auto & [u, v] : edges)
      if (u != v and std::find(adj[u].begin(), adj[u].end(), v) == adj[u].end())
        {
          adj[u].push_back(v);
          adj[v].push_back(u);
          simple.emplace_back(u, v);
        }

    if (r.embedding_rotation.size() != n)
      return false;

    std::vector<std::vector<size_t>> rot(n);
    for (size_t i = 0; i < r.embedding_rotation.size(); ++i)
      {
        const auto & re = r.embedding_rotation[i];
        auto & ro = rot[idx.at(re.node)];
        for (size_t j = 0; j < re.cw_neighbors.size(); ++j)
          ro.push_back(idx.at(re.cw_neighbors[j]));
      }

    for (size_t u = 0; u < n; ++u)
      {
        auto a = rot[u], b = adj[u];
        std::sort(a.begin(), a.end());
        std::sort(b.begin(), b.end());
        if (a != b)
          return false;
      }

    // from the dart u -> v, the face goes on from v to the neighbor that
    // follows u around v
    std::unordered_map<uint64_t, bool> seen;
    size_t faces = 0;
    for (size_t u = 0; u < n; ++u)
      for (const size_t v : rot[u])
        {
          if (seen.count(dart_key(int(u), int(v))))
            continue;

          ++faces;
          size_t a = u, b = v;
          while (not seen.count(dart_key(int(a), int(b))))
            {
              seen[dart_key(int(a), int(b))] = true;
              const auto & rb = rot[b];
              const size_t pos = size_t(std::find(rb.begin(), rb.end(), a) - rb.begin());
              const size_t c = rb[(pos + 1) % rb.size()];
              a = b;
              b = c;
            }
        }

    size_t isolated = 0;
    for (size_t u = 0; u < n; ++u)
      isolated += adj[u].empty();

    const size_t with_edges = component_count(n, simple) - isolated;
    return long(n - isolated) - long(simple.size()) + long(faces) == 2 * long(with_edges);
  }

  // A maximal planar graph of n nodes: a triangle, and then each node in a
  // random face, joined to its three corners
  std::vector<Edge> random_maximal_planar_edges(const size_t n, std::mt19937 & gen)
  {
    std::vector<std::array<size_t, 3>> faces = {{0, 1, 2}, {0, 2, 1}};
    std::vector<Edge> edges = {{0, 1}, {1, 2}, {2, 0}};
    for (size_t d = 3; d < n; ++d)
      {
        const size_t f = gen() % faces.size();
        const auto [a, b, c] = faces[f];
        faces[f] = {a, b, d};
        faces.push_back({b, c, d});
        faces.push_back({c, a, d});
        edges.emplace_back(a, d);
        edges.emplace_back(b, d);
        edges.emplace_back(c, d);
      }
    return edges;
  }


  std::string
  shell_quote(const std::string & s)
  {
    std::string q = "'";
    for (size_t i = 0; i < s.size(); ++i)
      {
        const char c = s[i];
        if (c == '\'')
          q += "'\\''";
        else
          q += c;
      }
    q += "'";
    return q;
  }


  /// @brief Locate source assets independently of the test working directory.
  std::optional<std::filesystem::path>
  find_repo_root()
  {
    namespace fs = std::filesystem;
#ifdef ALEPH_TEST_SOURCE_DIR
    const fs::path configured_root(ALEPH_TEST_SOURCE_DIR);
    if (fs::exists(configured_root / "Planarity_Test.H")
        and fs::is_directory(configured_root / "scripts"))
      return configured_root;
#endif
    fs::path p = fs::current_path();

    for (size_t i = 0; i < 12; ++i)
      {
        if (fs::exists(p / "Planarity_Test.H") and fs::exists(p / "scripts"))
          return p;

        if (p == p.root_path())
          break;

        p = p.parent_path();
      }

    return std::nullopt;
  }


  /// @brief The directory of this run for the files of the tests.
  ///
  /// The runs of these tests at once, as those of two runners of a CI on
  /// one machine, which share its temporary directory, would write and
  /// read the same files under names that every run gives: each run makes
  /// a directory of its own, once, with a random name that no other run
  /// has taken, and removes it with what it holds when the program ends.
  class Scratch_Dir
  {
    std::filesystem::path path_;

  public:
    /// @brief Makes the directory, under the temporary one of the system.
    /// @throw std::runtime_error if no name of the attempts is free.
    Scratch_Dir()
    {
      namespace fs = std::filesystem;
      std::random_device rd;
      for (int attempt = 0; attempt < 100; ++attempt)
        {
          std::ostringstream name;
          name << "aleph_planarity_" << std::hex << rd() << '_' << rd();
          const fs::path candidate = fs::temp_directory_path() / name.str();
          if (fs::create_directory(candidate)) // false if it exists
            {
              path_ = candidate;
              return;
            }
        }
      ah_runtime_error() << "no directory of its own for the planarity tests";
    }

    /// @brief Not copyable: a run has one directory.
    Scratch_Dir(const Scratch_Dir &) = delete;
    /// @brief Not assignable: a run has one directory.
    Scratch_Dir & operator=(const Scratch_Dir &) = delete;

    /// @brief Removes the directory and what it holds.
    ~Scratch_Dir()
    {
      std::error_code ec;
      std::filesystem::remove_all(path_, ec);
    }

    /// @brief The directory.
    [[nodiscard]] const std::filesystem::path & path() const noexcept { return path_; }
  };


  /// @brief The directory of this run, made at its first use.
  const std::filesystem::path &
  scratch_dir()
  {
    static const Scratch_Dir dir;
    return dir.path();
  }


  /// @brief A path in the directory of this run that no other call gives.
  std::string
  make_tmp_path(const std::string & stem,
                const std::string & ext)
  {
    static size_t seq = 0;
    std::ostringstream name;
    name << stem << "_" << ++seq << ext;
    return (scratch_dir() / name.str()).string();
  }


  /// @brief Where run_script_cmd() writes the standard output of the
  /// command of `label`, in the directory of this run.
  std::string
  validator_stdout_path(const std::string & label = "validator")
  {
    return (scratch_dir() / (label + ".stdout")).string();
  }


  void
  write_text_file(const std::string & path,
                  const std::string & content)
  {
    std::ofstream out(path);
    out << content;
  }


  std::string
  read_text_file(const std::string & path)
  {
    std::ifstream in(path);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }


  // Run a shell command, redirecting only stdout.  Stderr passes through
  // to the test output so that Ruby script errors are visible in CI logs.
  // Clears GITHUB_OUTPUT so scripts don't try to write to the CI output
  // file when invoked as test sub-processes.
  int
  run_script_cmd(const std::string & cmd_str, const std::string & label)
  {
    const std::string stdout_path = validator_stdout_path(label);
    const std::string full =
        "GITHUB_OUTPUT='' " + cmd_str + " > " + shell_quote(stdout_path);
    return std::system(full.c_str());
  }


  int
  run_external_certificate_validator(const std::vector<std::string> & inputs,
                                     const bool use_networkx = false,
                                     const bool require_networkx = false,
                                     const bool use_gephi = false,
                                     const bool require_gephi = false,
                                     const std::string & gephi_cmd = "",
                                     const std::string & extra_args = "",
                                     const std::string & label = "validator")
  {
    namespace fs = std::filesystem;
    const auto root = find_repo_root();
    if (not root.has_value())
      return -999;

    const fs::path script = *root / "scripts" / "planarity_certificate_validator.rb";
    if (not fs::exists(script))
      return -998;

    std::ostringstream cmd;
    cmd << "ruby " << shell_quote(script.string());

    for (size_t i = 0; i < inputs.size(); ++i)
      cmd << " --input " << shell_quote(inputs[i]);

    if (use_networkx)
      cmd << " --networkx";
    if (require_networkx)
      cmd << " --require-networkx";
    if (use_gephi)
      cmd << " --gephi";
    if (require_gephi)
      cmd << " --require-gephi";
    if (not gephi_cmd.empty())
      cmd << " --gephi-cmd " << shell_quote(gephi_cmd);
    if (not extra_args.empty())
      cmd << " " << extra_args;

    return run_script_cmd(cmd.str(), label);
  }


  int
  run_external_certificate_batch(const std::vector<std::string> & inputs,
                                 const std::string & report_path,
                                 const std::string & extra_args = "")
  {
    namespace fs = std::filesystem;
    const auto root = find_repo_root();
    if (not root.has_value())
      return -997;

    const fs::path script = *root / "scripts" / "planarity_certificate_ci_batch.rb";
    if (not fs::exists(script))
      return -996;

    std::ostringstream cmd;
    cmd << "ruby " << shell_quote(script.string());
    for (size_t i = 0; i < inputs.size(); ++i)
      cmd << " --input " << shell_quote(inputs[i]);
    cmd << " --report " << shell_quote(report_path);

    if (not extra_args.empty())
      cmd << " " << extra_args;

    return run_script_cmd(cmd.str(), "batch");
  }


  int
  run_external_certificate_visual_diff(const std::vector<std::string> & inputs,
                                       const std::vector<std::string> & profiles,
                                       const std::string & report_path,
                                       const std::string & extra_args = "")
  {
    namespace fs = std::filesystem;
    const auto root = find_repo_root();
    if (not root.has_value())
      return -995;

    const fs::path script = *root / "scripts" / "planarity_certificate_ci_visual_diff.rb";
    if (not fs::exists(script))
      return -994;

    std::ostringstream cmd;
    cmd << "ruby " << shell_quote(script.string());

    for (size_t i = 0; i < inputs.size(); ++i)
      cmd << " --input " << shell_quote(inputs[i]);

    for (size_t i = 0; i < profiles.size(); ++i)
      cmd << " --profile " << shell_quote(profiles[i]);

    cmd << " --report " << shell_quote(report_path);
    if (not extra_args.empty())
      cmd << " " << extra_args;

    return run_script_cmd(cmd.str(), "visual");
  }


  int
  run_gephi_nightly_comparison(const std::string & artifacts_root,
                               const std::string & report_json,
                               const std::string & report_md,
                               const std::string & extra_args = "")
  {
    namespace fs = std::filesystem;
    const auto root = find_repo_root();
    if (not root.has_value())
      return -993;

    const fs::path script = *root / "scripts" / "planarity_gephi_weekly_comparison.rb";
    if (not fs::exists(script))
      return -992;

    std::ostringstream cmd;
    cmd << "ruby " << shell_quote(script.string())
        << " --artifacts-root " << shell_quote(artifacts_root)
        << " --resolved-tags " << shell_quote("v0.9.7,v0.10.1")
        << " --run-id " << shell_quote("test-run")
        << " --run-attempt " << shell_quote("1")
        << " --git-sha " << shell_quote("deadbeef")
        << " --report-json " << shell_quote(report_json)
        << " --report-md " << shell_quote(report_md);

    if (not extra_args.empty())
      cmd << " " << extra_args;

    return run_script_cmd(cmd.str(), "gephi_comparison");
  }


  int
  run_gephi_regression_notify(const std::string & report_json,
                              const std::string & output_md,
                              const std::string & extra_args = "")
  {
    namespace fs = std::filesystem;
    const auto root = find_repo_root();
    if (not root.has_value())
      return -991;

    const fs::path script = *root / "scripts" / "planarity_gephi_regression_notify.rb";
    if (not fs::exists(script))
      return -990;

    std::ostringstream cmd;
    cmd << "ruby " << shell_quote(script.string())
        << " --report-json " << shell_quote(report_json)
        << " --output-md " << shell_quote(output_md)
        << " --repository " << shell_quote("lrleon/Aleph-w")
        << " --run-url " << shell_quote("https://example.invalid/run/123");

    if (not extra_args.empty())
      cmd << " " << extra_args;

    return run_script_cmd(cmd.str(), "gephi_notify");
  }


  // Returns true when the planarity_certificate_validator.rb script can be
  // found in the repository and Ruby is executable on this machine.
  bool
  has_ruby_and_validator_script()
  {
    namespace fs = std::filesystem;
    const auto root = find_repo_root();
    if (not root.has_value())
      return false;
    if (not fs::exists(*root / "scripts" / "planarity_certificate_validator.rb"))
      return false;
    return std::system("ruby --version > /dev/null 2>&1") == 0;
  }


  // Returns true when python3 is executable on this machine.
  bool
  has_python3()
  {
    return std::system("python3 --version > /dev/null 2>&1") == 0;
  }

} // namespace


TEST(PlanarityTest, EmptyGraphIsPlanar)
{
  UGraph g;
  const auto r = planarity_test(g);

  EXPECT_TRUE(r.is_planar);
  EXPECT_EQ(r.num_nodes, 0u);
  EXPECT_EQ(r.simplified_num_edges, 0u);
}


TEST(PlanarityTest, TreeIsPlanar)
{
  const std::vector<Edge> edges = {
      {0, 1}, {1, 2}, {1, 3}, {3, 4}, {3, 5}
  };

  auto built = build_ugraph(6, edges);
  EXPECT_TRUE(is_planar_graph(built.g));
}


TEST(PlanarityTest, K5IsNonPlanar)
{
  auto built = build_ugraph(5, complete_graph_edges(5));
  const auto r = planarity_test(built.g);

  EXPECT_FALSE(r.is_planar);
  EXPECT_TRUE(r.failed_euler_bound);
}


TEST(PlanarityTest, K33IsNonPlanar)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));
  const auto r = planarity_test(built.g);

  EXPECT_FALSE(r.is_planar);
}


TEST(PlanarityTest, K5CertificateIsExtractedWhenEnabled)
{
  auto built = build_ugraph(5, complete_graph_edges(5));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;

  const auto r = planarity_test(built.g, opts);

  EXPECT_FALSE(r.is_planar);
  EXPECT_TRUE(r.has_nonplanar_certificate);
  EXPECT_EQ(r.certificate_type, Planarity_Certificate_Type::K5_Subdivision);
  EXPECT_EQ(r.certificate_branch_nodes.size(), 5u);
  EXPECT_EQ(r.certificate_paths.size(), 10u);
}


TEST(PlanarityTest, K33CertificateIsExtractedWhenEnabled)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;

  const auto r = planarity_test(built.g, opts);

  EXPECT_FALSE(r.is_planar);
  EXPECT_TRUE(r.has_nonplanar_certificate);
  EXPECT_EQ(r.certificate_type, Planarity_Certificate_Type::K33_Subdivision);
  EXPECT_EQ(r.certificate_branch_nodes.size(), 6u);
  EXPECT_EQ(r.certificate_paths.size(), 9u);
}


TEST(PlanarityTest, CertificateObstructionEdgesMapToOriginalInputArcs)
{
  auto built = build_ugraph(5, complete_graph_edges(5));

  // Add extra parallel inputs for edge {0,1}.
  built.arcs.push_back(built.g.insert_arc(built.nodes[0], built.nodes[1], 1));
  built.arcs.push_back(built.g.insert_arc(built.nodes[1], built.nodes[0], 1));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;

  const auto r = planarity_test(built.g, opts);

  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);
  ASSERT_EQ(r.certificate_type, Planarity_Certificate_Type::K5_Subdivision);
  ASSERT_EQ(r.certificate_obstruction_edges.size(), 10u);

  bool found_01 = false;
  for (auto it = r.certificate_obstruction_edges.get_it(); it.has_curr(); it.next_ne())
    {
      const auto & w = it.get_curr_ne();
      EXPECT_NE(w.representative_input_arc, nullptr);
      EXPECT_GE(w.input_arcs.size(), 1u);

      const bool is_01 = (w.src == built.nodes[0] and w.tgt == built.nodes[1])
                         or (w.src == built.nodes[1] and w.tgt == built.nodes[0]);
      if (is_01)
        {
          found_01 = true;
          EXPECT_GE(w.input_arcs.size(), 3u);
        }
    }

  EXPECT_TRUE(found_01);
}


TEST(PlanarityTest, CertificatePathsExposeTraceableOriginalEdges)
{
  auto edges = complete_bipartite_edges(3, 3);

  // Replace edge (0,3) by 0-6-3 to force at least one subdivided witness path.
  auto it = std::find(edges.begin(), edges.end(), Edge{0, 3});
  ASSERT_NE(it, edges.end());
  edges.erase(it);
  edges.emplace_back(0, 6);
  edges.emplace_back(6, 3);

  auto built = build_ugraph(7, edges);

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;

  const auto r = planarity_test(built.g, opts);

  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);
  ASSERT_EQ(r.certificate_type, Planarity_Certificate_Type::K33_Subdivision);
  ASSERT_FALSE(r.certificate_paths.is_empty());

  bool found_subdivided_path = false;
  for (auto pit = r.certificate_paths.get_it(); pit.has_curr(); pit.next_ne())
    {
      const auto & p = pit.get_curr_ne();
      ASSERT_GE(p.nodes.size(), 2u);
      EXPECT_EQ(p.edges.size(), p.nodes.size() - 1);

      if (p.nodes.size() > 2)
        found_subdivided_path = true;

      for (auto eit = p.edges.get_it(); eit.has_curr(); eit.next_ne())
        {
          const auto & e = eit.get_curr_ne();
          EXPECT_NE(e.representative_input_arc, nullptr);
          EXPECT_GE(e.input_arcs.size(), 1u);
        }
    }

  EXPECT_TRUE(found_subdivided_path);
}


TEST(PlanarityTest, K5MinusEdgeIsPlanar)
{
  auto edges = complete_graph_edges(5);
  edges.erase(edges.begin());

  auto built = build_ugraph(5, edges);
  const auto r = planarity_test(built.g);

  EXPECT_TRUE(r.is_planar);
}


TEST(PlanarityTest, PlanarEmbeddingIsExtractedWhenEnabled)
{
  auto edges = complete_graph_edges(5);
  edges.erase(edges.begin()); // K5 - e, planar

  auto built = build_ugraph(5, edges);

  Planarity_Test_Options opts;
  opts.compute_embedding = true;

  const auto r = planarity_test(built.g, opts);

  EXPECT_TRUE(r.is_planar);
  EXPECT_TRUE(r.has_combinatorial_embedding);
  EXPECT_FALSE(r.embedding_search_truncated);
  EXPECT_EQ(r.embedding_rotation.size(), 5u);

  const size_t expected_faces = edges.size() - 5 + 2; // connected Euler
  EXPECT_EQ(r.embedding_num_faces, expected_faces);
}


TEST(PlanarityTest, PlanarDualMetadataConnectedGraph)
{
  auto built = build_ugraph(5, {
      {0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}, {0, 2}
  });

  Planarity_Test_Options opts;
  opts.compute_embedding = true;
  opts.embedding_allow_bruteforce_fallback = false;

  const auto r = planarity_test(built.g, opts);
  ASSERT_TRUE(r.is_planar);
  ASSERT_TRUE(r.has_combinatorial_embedding);

  const auto md = planar_dual_metadata(r);
  EXPECT_TRUE(md.has_embedding);
  EXPECT_EQ(md.num_components, 1u);
  EXPECT_EQ(md.num_faces_local, r.embedding_num_faces);
  EXPECT_EQ(md.num_faces_global, r.embedding_num_faces);
  EXPECT_FALSE(md.faces_are_component_local);
  EXPECT_EQ(md.dual_edges.size(), r.simplified_num_edges);
  EXPECT_EQ(md.face_adjacency.size(), md.num_faces_local);
}


TEST(PlanarityTest, PlanarDualMetadataTreeHasSingleFaceAndLoops)
{
  auto built = build_ugraph(4, {
      {0, 1}, {1, 2}, {1, 3}
  });

  Planarity_Test_Options opts;
  opts.compute_embedding = true;
  opts.embedding_allow_bruteforce_fallback = false;

  const auto r = planarity_test(built.g, opts);
  ASSERT_TRUE(r.is_planar);
  ASSERT_TRUE(r.has_combinatorial_embedding);

  const auto md = planar_dual_metadata(r);
  EXPECT_EQ(md.num_faces_local, 1u);
  EXPECT_EQ(md.num_faces_global, 1u);
  EXPECT_EQ(md.dual_edges.size(), 3u);

  for (auto it = md.dual_edges.get_it(); it.has_curr(); it.next_ne())
    {
      const auto & e = it.get_curr_ne();
      EXPECT_EQ(e.face_a, 0u);
      EXPECT_EQ(e.face_b, 0u);
    }

  auto dual = build_planar_dual_graph<UGraph>(md);
  EXPECT_EQ(dual.get_num_nodes(), 1u);
  EXPECT_EQ(dual.get_num_arcs(), 3u);
}


TEST(PlanarityTest, PlanarDualMetadataDisconnectedUsesComponentLocalFaces)
{
  auto built = build_ugraph(3, {
      {0, 1}
  });

  Planarity_Test_Options opts;
  opts.compute_embedding = true;
  opts.embedding_allow_bruteforce_fallback = false;

  const auto r = planarity_test(built.g, opts);
  ASSERT_TRUE(r.is_planar);
  ASSERT_TRUE(r.has_combinatorial_embedding);

  const auto md = planar_dual_metadata(r);
  EXPECT_EQ(md.num_components, 2u);
  EXPECT_EQ(md.num_faces_local, 2u);
  EXPECT_EQ(md.num_faces_global, 1u);
  EXPECT_TRUE(md.faces_are_component_local);
}


TEST(PlanarityTest, PlanarDualMetadataRequiresEmbedding)
{
  auto built = build_ugraph(4, {
      {0, 1}, {1, 2}, {2, 3}
  });

  const auto r = planarity_test(built.g); // no embedding requested
  EXPECT_TRUE(r.is_planar);
  EXPECT_FALSE(r.has_combinatorial_embedding);

  EXPECT_ANY_THROW((void) planar_dual_metadata(r));
}


TEST(PlanarityTest, LinearLREmbeddingWorksOnSimplePlanarSample)
{
  auto built = build_ugraph(5, {
      {0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}, {0, 2}
  });

  Planarity_Test_Options opts;
  opts.compute_embedding = true;
  opts.embedding_allow_bruteforce_fallback = false;

  const auto r = planarity_test(built.g, opts);

  EXPECT_TRUE(r.is_planar);
  EXPECT_TRUE(r.has_combinatorial_embedding);
  EXPECT_TRUE(r.embedding_is_lr_linear);
}


TEST(PlanarityTest, K5MinusEdgeHasStrictLREmbeddingWithoutFallback)
{
  auto edges = complete_graph_edges(5);
  edges.erase(edges.begin()); // K5 - e, planar
  auto built = build_ugraph(5, edges);

  Planarity_Test_Options strict_opts;
  strict_opts.compute_embedding = true;
  strict_opts.embedding_allow_bruteforce_fallback = false;

  const auto r_strict = planarity_test(built.g, strict_opts);

  EXPECT_TRUE(r_strict.is_planar);
  EXPECT_TRUE(r_strict.has_combinatorial_embedding);
  EXPECT_TRUE(r_strict.embedding_is_lr_linear);
  EXPECT_FALSE(r_strict.embedding_search_truncated);

  Planarity_Test_Options robust_opts = strict_opts;
  robust_opts.embedding_allow_bruteforce_fallback = true;

  const auto r_robust = planarity_test(built.g, robust_opts);
  EXPECT_TRUE(r_robust.is_planar);
  EXPECT_TRUE(r_robust.has_combinatorial_embedding);
}


// The LR embedding of K5 - e needed local repairs, which a budget of one
// combination cut; the embedding phase of the LR algorithm needs none
TEST(PlanarityTest, StrictLREmbeddingNeedsNoRepairBudget)
{
  auto edges = complete_graph_edges(5);
  edges.erase(edges.begin()); // K5 - e, planar
  auto built = build_ugraph(5, edges);

  Planarity_Test_Options opts;
  opts.compute_embedding = true;
  opts.embedding_allow_bruteforce_fallback = false;
  opts.embedding_max_combinations = 0; // no local repair at all

  const auto r = planarity_test(built.g, opts);

  EXPECT_TRUE(r.is_planar);
  EXPECT_TRUE(r.has_combinatorial_embedding);
  EXPECT_TRUE(r.embedding_is_lr_linear);
  EXPECT_FALSE(r.embedding_search_truncated);
  EXPECT_EQ(r.embedding_num_faces, edges.size() - 5 + 2);
  EXPECT_TRUE(is_planar_embedding(built, edges, r));
}


namespace
{
  // The embedding of a planar graph, which the LR algorithm must give alone
  Planarity_Test_Result<UGraph> strict_lr_embedding(const Built_Graph<UGraph> & built)
  {
    Planarity_Test_Options opts;
    opts.compute_embedding = true;
    opts.embedding_allow_bruteforce_fallback = false;
    opts.embedding_max_combinations = 0;
    return planarity_test(built.g, opts);
  }

  std::vector<Edge> grid_edges(const size_t w)
  {
    std::vector<Edge> edges;
    for (size_t i = 0; i < w; ++i)
      for (size_t j = 0; j < w; ++j)
        {
          if (j + 1 < w)
            edges.emplace_back(i * w + j, i * w + j + 1);
          if (i + 1 < w)
            edges.emplace_back(i * w + j, (i + 1) * w + j);
        }
    return edges;
  }
}


// The LR embedding failed for every grid from 4 x 4 on, and the local
// repairs took long to give up: 0.8 s for that grid, 5 min for 40 x 40
TEST(PlanarityTest, StrictLREmbeddingOfGrids)
{
  for (const size_t w : {2u, 3u, 4u, 6u, 20u, 40u})
    {
      SCOPED_TRACE("grid " + std::to_string(w));
      const auto edges = grid_edges(w);
      auto built = build_ugraph(w * w, edges);
      const auto r = strict_lr_embedding(built);

      ASSERT_TRUE(r.is_planar);
      ASSERT_TRUE(r.has_combinatorial_embedding);
      EXPECT_TRUE(r.embedding_is_lr_linear);
      EXPECT_EQ(r.embedding_num_faces, (w - 1) * (w - 1) + 1);
      EXPECT_TRUE(is_planar_embedding(built, edges, r));
    }
}


// Maximal planar graphs, with all their edges or some of them, are the
// densest: each face of their embeddings is a triangle
TEST(PlanarityTest, StrictLREmbeddingOfMaximalPlanarGraphs)
{
  std::mt19937 gen(0x5EED);
  for (size_t trial = 0; trial < 60; ++trial)
    {
      const size_t n = 4 + gen() % 80;
      auto edges = random_maximal_planar_edges(n, gen);
      const bool all = trial % 3 == 0;
      if (not all)
        {
          std::shuffle(edges.begin(), edges.end(), gen);
          edges.resize(edges.size() - gen() % (edges.size() / 2));
        }

      SCOPED_TRACE("trial " + std::to_string(trial) + " n " + std::to_string(n));
      auto built = build_ugraph(n, edges);
      const auto r = strict_lr_embedding(built);

      ASSERT_TRUE(r.is_planar);
      ASSERT_TRUE(r.has_combinatorial_embedding);
      EXPECT_TRUE(r.embedding_is_lr_linear);
      EXPECT_TRUE(is_planar_embedding(built, edges, r));
      if (all)
        {
          EXPECT_EQ(r.embedding_num_faces, 2 * n - 4);
        }
    }
}


// Grids with a diagonal in each cell, and some of their edges
TEST(PlanarityTest, StrictLREmbeddingOfTriangulatedGrids)
{
  std::mt19937 gen(0xD1A6);
  for (size_t trial = 0; trial < 60; ++trial)
    {
      const size_t w = 2 + gen() % 12, h = 2 + gen() % 12;
      std::vector<Edge> edges;
      for (size_t i = 0; i < h; ++i)
        for (size_t j = 0; j < w; ++j)
          {
            if (j + 1 < w)
              edges.emplace_back(i * w + j, i * w + j + 1);
            if (i + 1 < h)
              edges.emplace_back(i * w + j, (i + 1) * w + j);
            if (i + 1 < h and j + 1 < w)
              {
                if (gen() % 2)
                  edges.emplace_back(i * w + j, (i + 1) * w + j + 1);
                else
                  edges.emplace_back(i * w + j + 1, (i + 1) * w + j);
              }
          }
      std::shuffle(edges.begin(), edges.end(), gen);
      edges.resize(edges.size() - gen() % (edges.size() / 3 + 1));

      SCOPED_TRACE("trial " + std::to_string(trial));
      auto built = build_ugraph(w * h, edges);
      const auto r = strict_lr_embedding(built);

      ASSERT_TRUE(r.is_planar);
      ASSERT_TRUE(r.has_combinatorial_embedding);
      EXPECT_TRUE(r.embedding_is_lr_linear);
      EXPECT_TRUE(is_planar_embedding(built, edges, r));
    }
}


TEST(PlanarityTest, EmbeddingCanBeTruncatedByCombinationBound)
{
  auto edges = complete_graph_edges(5);
  edges.erase(edges.begin()); // still enough rotation combinations
  auto built = build_ugraph(5, edges);

  Planarity_Test_Options opts;
  opts.compute_embedding = true;
  opts.embedding_prefer_lr_linear = false;
  opts.embedding_max_combinations = 1;

  const auto r = planarity_test(built.g, opts);

  EXPECT_TRUE(r.is_planar);
  EXPECT_FALSE(r.has_combinatorial_embedding);
  EXPECT_TRUE(r.embedding_search_truncated);
}


TEST(PlanarityTest, K33MinusEdgeIsPlanar)
{
  auto edges = complete_bipartite_edges(3, 3);
  edges.erase(edges.begin());

  auto built = build_ugraph(6, edges);
  const auto r = planarity_test(built.g);

  EXPECT_TRUE(r.is_planar);
}


TEST(PlanarityTest, SubdivisionOfK33IsNonPlanar)
{
  auto edges = complete_bipartite_edges(3, 3);

  // Replace edge (0,3) by 0-6-3
  auto it = std::find(edges.begin(), edges.end(), Edge{0, 3});
  ASSERT_NE(it, edges.end());
  edges.erase(it);
  edges.emplace_back(0, 6);
  edges.emplace_back(6, 3);

  auto built = build_ugraph(7, edges);
  const auto r = planarity_test(built.g);

  EXPECT_FALSE(r.is_planar);
}


TEST(PlanarityTest, CertificateCanBeTruncatedByEdgeBudget)
{
  auto built = build_ugraph(5, complete_graph_edges(5));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  opts.certificate_max_edges = 5; // K5 has 10 simplified edges

  const auto r = planarity_test(built.g, opts);

  EXPECT_FALSE(r.is_planar);
  EXPECT_FALSE(r.has_nonplanar_certificate);
  EXPECT_TRUE(r.certificate_search_truncated);
}


TEST(PlanarityTest, CertificateDetectsK5InsideBiggerGraph)
{
  auto built = build_ugraph(8, {
      {0, 1}, {0, 2}, {0, 3}, {0, 4},
      {1, 2}, {1, 3}, {1, 4},
      {2, 3}, {2, 4}, {3, 4}, // K5 on 0..4
      {2, 5}, {5, 6}, {6, 7} // extra planar tail
  });

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;

  const auto r = planarity_test(built.g, opts);

  EXPECT_FALSE(r.is_planar);
  EXPECT_TRUE(r.has_nonplanar_certificate);
  EXPECT_EQ(r.certificate_type, Planarity_Certificate_Type::K5_Subdivision);
  EXPECT_EQ(r.certificate_branch_nodes.size(), 5u);
  EXPECT_EQ(r.certificate_paths.size(), 10u);
}


TEST(PlanarityTest, CertificateDetectsK33InsideBiggerGraph)
{
  auto built = build_ugraph(9, {
      {0, 3}, {0, 4}, {0, 5},
      {1, 3}, {1, 4}, {1, 5},
      {2, 3}, {2, 4}, {2, 5}, // K3,3 on {0,1,2} x {3,4,5}
      {0, 8}, {8, 7}, {7, 6} // extra planar tail
  });

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;

  const auto r = planarity_test(built.g, opts);

  EXPECT_FALSE(r.is_planar);
  EXPECT_TRUE(r.has_nonplanar_certificate);
  EXPECT_EQ(r.certificate_type, Planarity_Certificate_Type::K33_Subdivision);
  EXPECT_EQ(r.certificate_branch_nodes.size(), 6u);
  EXPECT_EQ(r.certificate_paths.size(), 9u);
}


TEST(PlanarityTest, CertificateBranchSearchCanBeTruncated)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  opts.certificate_max_branch_nodes_search = 4;

  const auto r = planarity_test(built.g, opts);

  EXPECT_FALSE(r.is_planar);
  EXPECT_TRUE(r.has_nonplanar_certificate);
  EXPECT_EQ(r.certificate_type,
            Planarity_Certificate_Type::Minimal_NonPlanar_Obstruction);
  EXPECT_TRUE(r.certificate_search_truncated);
}


TEST(PlanarityTest, DisconnectedWithNonPlanarComponentIsNonPlanar)
{
  std::vector<Edge> edges = complete_graph_edges(5); // non-planar component
  edges.emplace_back(6, 7); // independent planar component

  auto built = build_ugraph(8, edges);
  const auto r = planarity_test(built.g);

  EXPECT_FALSE(r.is_planar);
}


TEST(PlanarityTest, DisconnectedPlanarGraphIsNotRejectedByGlobalEulerBound)
{
  // Connected component {0,1,2,4} has n=4, m=4 and is planar.
  // Node 3 is isolated, so a naive global bound m <= 3n - 6c would fail here.
  auto built = build_ugraph(5, {
      {0, 2}, {1, 2}, {1, 4}, {2, 4}
  });

  const auto r = planarity_test(built.g);

  EXPECT_TRUE(r.is_planar);
  EXPECT_FALSE(r.failed_euler_bound);
}


TEST(PlanarityTest, LoopsAndParallelArcsAreIgnoredInNormalization)
{
  auto built = build_ugraph(3, {{0, 1}, {1, 2}, {2, 0}});

  // Add loops
  built.arcs.push_back(built.g.insert_arc(built.nodes[0], built.nodes[0], 1));
  built.arcs.push_back(built.g.insert_arc(built.nodes[2], built.nodes[2], 1));

  // Add parallel edges
  built.arcs.push_back(built.g.insert_arc(built.nodes[0], built.nodes[1], 1));
  built.arcs.push_back(built.g.insert_arc(built.nodes[1], built.nodes[0], 1));

  const auto r = planarity_test(built.g);

  EXPECT_TRUE(r.is_planar);
  EXPECT_GE(r.ignored_loops, 2u);
  EXPECT_GE(r.ignored_parallel_arcs, 2u);
}


TEST(PlanarityTest, DirectedInputUsesUnderlyingUndirectedGraph)
{
  // Oriented K3,3
  auto built = build_dgraph(6, {
      {0, 3}, {0, 4}, {0, 5},
      {1, 3}, {1, 4}, {1, 5},
      {2, 3}, {2, 4}, {2, 5}
  });

  const auto r = planarity_test(built.g);
  EXPECT_TRUE(r.input_is_digraph);
  EXPECT_FALSE(r.is_planar);
}


TEST(PlanarityTest, ArrayGraphBackendWorks)
{
  auto planar = build_array_ugraph(5, {
      {0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}, {0, 2}
  });
  auto non_planar = build_array_ugraph(5, complete_graph_edges(5));

  EXPECT_TRUE(is_planar_graph(planar.g));
  EXPECT_FALSE(is_planar_graph(non_planar.g));
}


TEST(PlanarityTest, FunctorApisMatchFreeFunctions)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  const bool b1 = is_planar_graph(built.g);
  const bool b2 = Is_Planar_Graph<UGraph>()(built.g);
  const auto r1 = planarity_test(built.g);
  const auto r2 = Planarity_Test<UGraph>()(built.g);

  EXPECT_EQ(b1, b2);
  EXPECT_EQ(r1.is_planar, r2.is_planar);
}


TEST(PlanarityTest, RandomSmallGraphsMatchBruteforceOracle)
{
  std::mt19937_64 rng(0xA11CE123456789ULL);
  std::uniform_int_distribution<int> n_dist(1, 7);
  std::bernoulli_distribution has_edge(0.35);

  size_t checked = 0;
  for (size_t trial = 0; trial < 3000 and checked < 70; ++trial)
    {
      const size_t n = static_cast<size_t>(n_dist(rng));
      std::vector<Edge> edges;

      for (size_t u = 0; u < n; ++u)
        for (size_t v = u + 1; v < n; ++v)
          if (has_edge(rng))
            edges.emplace_back(u, v);

      const auto oracle = brute_force_planarity_oracle(n, edges);
      if (not oracle.has_value())
        continue;

      auto built = build_ugraph(n, edges);
      const auto got = is_planar_graph(built.g);
      EXPECT_EQ(got, *oracle) << "trial=" << trial;
      ++checked;
    }

  EXPECT_GE(checked, 50u);
}


TEST(PlanarityTest, RandomSmallPlanarGraphsHaveStrictLREmbedding)
{
  std::mt19937_64 rng(0xD00D1234A11CEULL);
  std::uniform_int_distribution<int> n_dist(1, 7);
  std::bernoulli_distribution has_edge(0.36);

  Planarity_Test_Options strict_opts;
  strict_opts.compute_embedding = true;
  strict_opts.embedding_allow_bruteforce_fallback = false;
  Planarity_Test_Options robust_opts = strict_opts;
  robust_opts.embedding_allow_bruteforce_fallback = true;

  size_t checked = 0;
  for (size_t trial = 0; trial < 5000 and checked < 70; ++trial)
    {
      const size_t n = static_cast<size_t>(n_dist(rng));
      std::vector<Edge> edges;

      for (size_t u = 0; u < n; ++u)
        for (size_t v = u + 1; v < n; ++v)
          if (has_edge(rng))
            edges.emplace_back(u, v);

      const auto oracle = brute_force_planarity_oracle(n, edges);
      if (not oracle.has_value() or not *oracle)
        continue;

      auto built = build_ugraph(n, edges);
      const auto r_strict = planarity_test(built.g, strict_opts);
      const auto r_robust = planarity_test(built.g, robust_opts);

      SCOPED_TRACE("trial=" + std::to_string(trial)
                   + " n=" + std::to_string(n)
                   + " m=" + std::to_string(edges.size()));

      EXPECT_TRUE(r_strict.is_planar);
      EXPECT_TRUE(r_strict.has_combinatorial_embedding);
      EXPECT_TRUE(r_strict.embedding_is_lr_linear);
      EXPECT_FALSE(r_strict.embedding_search_truncated);

      EXPECT_TRUE(r_robust.is_planar);
      EXPECT_TRUE(r_robust.has_combinatorial_embedding);

      ++checked;
    }

  EXPECT_GE(checked, 50u);
}


TEST(PlanarityTest, PlanarGeometricDrawingRequiresEmbedding)
{
  auto built = build_ugraph(3, {
      {0, 1}, {1, 2}, {2, 0}
  });

  const auto r = planarity_test(built.g); // no embedding requested
  EXPECT_TRUE(r.is_planar);
  EXPECT_FALSE(r.has_combinatorial_embedding);
  EXPECT_ANY_THROW((void) planar_geometric_drawing(r));
}


TEST(PlanarityTest, PlanarGeometricDrawingConnectedIsCrossingFree)
{
  auto built = build_ugraph(5, {
      {0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}, {0, 2}
  });

  Planarity_Test_Options opts;
  opts.compute_embedding = true;
  opts.embedding_allow_bruteforce_fallback = false;

  const auto r = planarity_test(built.g, opts);
  ASSERT_TRUE(r.is_planar);
  ASSERT_TRUE(r.has_combinatorial_embedding);

  const auto d = planar_geometric_drawing(r);
  EXPECT_TRUE(d.drawing_available);
  EXPECT_TRUE(d.drawing_validated_no_crossings);
  EXPECT_EQ(d.crossing_count, 0u);
  EXPECT_EQ(d.node_positions.size(), r.simplified_num_nodes);

  bool distinct = false;
  for (size_t i = 1; i < d.node_positions.size(); ++i)
    if (std::abs(d.node_positions[i].x - d.node_positions[0].x) > 1e-9
        or std::abs(d.node_positions[i].y - d.node_positions[0].y) > 1e-9)
      {
        distinct = true;
        break;
      }
  EXPECT_TRUE(distinct);
}


TEST(PlanarityTest, PlanarGeometricDrawingDensePlanarSampleWorksInStrictMode)
{
  auto edges = complete_graph_edges(5);
  edges.erase(edges.begin()); // K5 - e
  auto built = build_ugraph(5, edges);

  Planarity_Test_Options opts;
  opts.compute_embedding = true;
  opts.embedding_allow_bruteforce_fallback = false;

  const auto r = planarity_test(built.g, opts);
  ASSERT_TRUE(r.is_planar);
  ASSERT_TRUE(r.has_combinatorial_embedding);

  const auto d = planar_geometric_drawing(r);
  EXPECT_TRUE(d.drawing_available);
  EXPECT_TRUE(d.drawing_validated_no_crossings);
  EXPECT_EQ(d.crossing_count, 0u);
  EXPECT_NE(d.chosen_outer_face, std::numeric_limits<size_t>::max());
}


TEST(PlanarityTest, PlanarGeometricDrawingDisconnectedComponentsAreSeparated)
{
  auto built = build_ugraph(6, {
      {0, 1}, {1, 2}, {2, 0}, // component 1
      {3, 4}, {4, 5}, {5, 3}  // component 2
  });

  Planarity_Test_Options opts;
  opts.compute_embedding = true;
  opts.embedding_allow_bruteforce_fallback = false;
  const auto r = planarity_test(built.g, opts);
  ASSERT_TRUE(r.is_planar);
  ASSERT_TRUE(r.has_combinatorial_embedding);

  const auto d = planar_geometric_drawing(r);
  EXPECT_TRUE(d.drawing_available);
  EXPECT_TRUE(d.drawing_validated_no_crossings);
  EXPECT_EQ(d.num_components, 2u);

  double min_x_a = std::numeric_limits<double>::max();
  double max_x_a = -std::numeric_limits<double>::max();
  double min_x_b = std::numeric_limits<double>::max();
  double max_x_b = -std::numeric_limits<double>::max();

  for (auto it = d.node_positions.get_it(); it.has_curr(); it.next_ne())
    {
      const auto & p = it.get_curr_ne();
      if (p.node == built.nodes[0] or p.node == built.nodes[1] or p.node == built.nodes[2])
        {
          min_x_a = std::min(min_x_a, p.x);
          max_x_a = std::max(max_x_a, p.x);
        }
      else
        {
          min_x_b = std::min(min_x_b, p.x);
          max_x_b = std::max(max_x_b, p.x);
        }
    }

  EXPECT_GT(min_x_b - max_x_a, 0.5);
}


TEST(PlanarityTest, PlanarGeometricDrawingCanBeTruncatedByFaceBudget)
{
  auto built = build_ugraph(5, {
      {0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}, {0, 2}
  });

  Planarity_Test_Options opts;
  opts.compute_embedding = true;
  opts.embedding_allow_bruteforce_fallback = false;
  const auto r = planarity_test(built.g, opts);
  ASSERT_TRUE(r.is_planar);
  ASSERT_TRUE(r.has_combinatorial_embedding);

  Planar_Geometric_Drawing_Options dopt;
  dopt.max_outer_faces_to_try = 0;

  const auto d = planar_geometric_drawing(r, dopt);
  EXPECT_FALSE(d.drawing_available);
  EXPECT_TRUE(d.drawing_search_truncated);
}


TEST(PlanarityTest, NonPlanarCertificateExportsToJsonAndDot)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;

  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const auto json = nonplanar_certificate_to_json(r);
  const auto dot = nonplanar_certificate_to_dot(r);

  EXPECT_NE(json.find("\"certificate_type\": \"K33_Subdivision\""), std::string::npos);
  EXPECT_NE(json.find("\"obstruction_edges\""), std::string::npos);
  EXPECT_NE(dot.find("graph NonPlanarCertificate"), std::string::npos);
  EXPECT_NE(dot.find("obs x"), std::string::npos);
}


TEST(PlanarityTest, NonPlanarCertificateExportSupportsCustomLabelsAndOptions)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;

  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  NonPlanar_Certificate_Export_Options eopt;
  eopt.pretty_json = false;
  eopt.dot_highlight_paths = false;

  const auto labeler = [](UGraph::Node *) -> std::string
    {
      return "q\"\\\n";
    };

  const auto json = nonplanar_certificate_to_json(r, labeler, eopt);
  const auto dot = nonplanar_certificate_to_dot(r, labeler, eopt);

  EXPECT_EQ(json.find('\n'), std::string::npos);
  EXPECT_NE(json.find("q\\\"\\\\\\n"), std::string::npos);
  EXPECT_NE(dot.find("q\\\"\\\\\\n"), std::string::npos);
  EXPECT_EQ(dot.find("label=\"p"), std::string::npos);
  EXPECT_NE(dot.find("obs x"), std::string::npos);
}


TEST(PlanarityTest, NonPlanarCertificateExportsToGraphmlAndGexf)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const auto graphml = nonplanar_certificate_to_graphml(r);
  const auto gexf = nonplanar_certificate_to_gexf(r);

  EXPECT_NE(graphml.find("<graphml"), std::string::npos);
  EXPECT_NE(graphml.find("kind"), std::string::npos);
  EXPECT_NE(graphml.find("obstruction"), std::string::npos);

  EXPECT_NE(gexf.find("<gexf"), std::string::npos);
  EXPECT_NE(gexf.find("defaultedgetype=\"undirected\""), std::string::npos);
  EXPECT_NE(gexf.find("obstruction"), std::string::npos);
}


// A control character went as a reference to it, as &#x01;, and XML 1.0 has
// neither: the file was rejected
TEST(PlanarityTest, NonPlanarCertificateHasNoControlCharacterInXml)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  for (int c = 0; c < 0x20; ++c)
    {
      SCOPED_TRACE(testing::Message() << "character " << c);
      const auto labeler = [c](UGraph::Node *) { return "<a" + std::string(1, static_cast<char>(c)) + "b"; };
      for (const std::string & text : {nonplanar_certificate_to_graphml(r, labeler), nonplanar_certificate_to_gexf(r, labeler)})
        {
          // One that XML has goes as a reference: a reader would change it
          const std::string in_xml = c == '\t' ? "&#x9;" : c == '\n' ? "&#xA;" : c == '\r' ? "&#xD;" : "&#xFFFD;";
          EXPECT_NE(text.find("&lt;a" + in_xml + "b"), std::string::npos);
          size_t references = 0;
          for (size_t i = text.find("&#"); i != std::string::npos; i = text.find("&#", i + 1), ++references)
            EXPECT_EQ(text.substr(i, in_xml.size()), in_xml);
          EXPECT_EQ(references, 6u);
          for (const char x : text)
            EXPECT_TRUE(static_cast<unsigned char>(x) >= 0x20 or x == '\n');
        }
    }
}


TEST(PlanarityTest, NonPlanarCertificateExportExchangeFormatsCanDisablePathOverlay)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  NonPlanar_Certificate_Export_Options eopt;
  eopt.graphml_include_paths = false;
  eopt.gexf_include_paths = false;

  const auto graphml = nonplanar_certificate_to_graphml(r, Dft_Certificate_Node_Label<UGraph>(), eopt);
  const auto gexf = nonplanar_certificate_to_gexf(r, Dft_Certificate_Node_Label<UGraph>(), eopt);

  EXPECT_EQ(graphml.find(">path<"), std::string::npos);
  EXPECT_EQ(gexf.find("value=\"path\""), std::string::npos);
}


TEST(PlanarityTest, NonPlanarCertificateValidationAcceptsGeneratedCertificate)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const auto vr = validate_nonplanar_certificate(r);
  EXPECT_TRUE(vr.has_certificate);
  EXPECT_TRUE(vr.is_valid);
  EXPECT_EQ(vr.num_obstruction_edges, r.certificate_obstruction_edges.size());
  EXPECT_EQ(vr.num_paths, r.certificate_paths.size());
  EXPECT_EQ(vr.path_edge_not_in_obstruction, 0u);
}


TEST(PlanarityTest, NonPlanarCertificateValidationDetectsTamperedPathEdge)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);
  ASSERT_FALSE(r.certificate_paths.is_empty());
  ASSERT_FALSE(r.certificate_paths[0].edges.is_empty());

  r.certificate_paths[0].edges[0].src = nullptr;

  const auto vr = validate_nonplanar_certificate(r);
  EXPECT_TRUE(vr.has_certificate);
  EXPECT_FALSE(vr.is_valid);
  EXPECT_GT(vr.null_path_edge_endpoints, 0u);
  EXPECT_FALSE(nonplanar_certificate_is_valid(r));
}


TEST(PlanarityTest, ExternalCertificateValidatorAcceptsGraphmlAndGexf)
{
  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_valid", ".graphml");
  const std::string gexf_path = make_tmp_path("external_valid", ".gexf");

  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));
  write_text_file(gexf_path, nonplanar_certificate_to_gexf(r));

  const int rc = run_external_certificate_validator({graphml_path, gexf_path});
  EXPECT_EQ(rc, 0);
}


TEST(PlanarityTest, ExternalCertificateValidatorRejectsMissingObstruction)
{
  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  const std::string broken_graphml = make_tmp_path("external_invalid", ".graphml");
  write_text_file(broken_graphml, R"(<?xml version="1.0" encoding="UTF-8"?>
<graphml xmlns="http://graphml.graphdrawing.org/xmlns">
  <graph id="Broken" edgedefault="undirected">
    <node id="n0"/>
    <node id="n1"/>
    <edge id="e0" source="n0" target="n1">
      <data key="k_edge_kind">path</data>
      <data key="k_edge_path_id">0</data>
    </edge>
  </graph>
</graphml>
)");

  const int rc = run_external_certificate_validator({broken_graphml});
  EXPECT_NE(rc, 0);
}


TEST(PlanarityTest, ExternalCertificateValidatorNetworkxModeIsPortable)
{

    if (not has_ruby_and_validator_script() or not has_python3())
    {
      GTEST_SKIP() << "Skipped: Ruby, validator script, or python3 not found";
      return;
    }

  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_nx", ".graphml");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const int rc_optional = run_external_certificate_validator({graphml_path}, true, false);
  EXPECT_EQ(rc_optional, 0);

  const int has_nx = std::system(
      "python3 -c \"import importlib.util,sys; sys.exit(0 if importlib.util.find_spec('networkx') else 1)\"");
  const int rc_required = run_external_certificate_validator({graphml_path}, true, true);

  if (has_nx == 0)
    EXPECT_EQ(rc_required, 0);
  else
    EXPECT_NE(rc_required, 0);
}


TEST(PlanarityTest, ExternalCertificateValidatorGephiModeIsPortable)
{
  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_gephi", ".graphml");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const int rc_optional = run_external_certificate_validator(
      {graphml_path}, false, false, true, false);
  EXPECT_EQ(rc_optional, 0);

  const std::string lbl = "gephi_portable_mode";
  const int rc_required = run_external_certificate_validator(
      {graphml_path}, false, false, true, true, "", "", lbl);
  EXPECT_EQ(rc_required, 0);

  const std::string report = read_text_file(validator_stdout_path(lbl));
  EXPECT_NE(report.find("overall_valid=true"), std::string::npos);
  EXPECT_NE(report.find("running smoke check only"), std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateValidatorGephiCustomTemplateWorks)
{
  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_gephi_tpl", ".graphml");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const std::string cmd_template =
      "ruby -e \"File.stat(ARGV[0])\" {input}";

  const int rc = run_external_certificate_validator(
      {graphml_path}, false, false, true, true, cmd_template);
  EXPECT_EQ(rc, 0);
}


TEST(PlanarityTest, ExternalCertificateValidatorGephiTemplateSupportsInputPathWithSpaces)
{
  namespace fs = std::filesystem;

  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const fs::path dir = scratch_dir() / "aleph planarity gephi spaces";
  fs::create_directories(dir);
  const std::string graphml_path = (dir / "k33 certificate.graphml").string();
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const std::string cmd_template =
      "ruby -e \"File.stat(ARGV[0])\" {input}";

  const int rc = run_external_certificate_validator(
      {graphml_path}, false, false, true, true, cmd_template);
  EXPECT_EQ(rc, 0);
}


TEST(PlanarityTest, ExternalCertificateValidatorCanListGephiTemplates)
{
  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  const std::string lbl = "list_templates";
  const int rc = run_external_certificate_validator(
      {}, false, false, false, false, "", "--list-gephi-templates --json", lbl);
  EXPECT_EQ(rc, 0);

  const std::string out = read_text_file(validator_stdout_path(lbl));
  EXPECT_NE(out.find("\"templates\""), std::string::npos);
  EXPECT_NE(out.find("portable.ruby-file-exists"), std::string::npos);
  EXPECT_NE(out.find("linux.gephi-0.10.smoke"), std::string::npos);
  EXPECT_NE(out.find("macos.gephi-0.10.smoke"), std::string::npos);
  EXPECT_NE(out.find("windows.gephi-0.10.smoke"), std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateValidatorCanFilterGephiTemplatesByOs)
{
  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  const std::string lbl = "filter_templates_os";
  const int rc = run_external_certificate_validator(
      {}, false, false, false, false, "",
      "--list-gephi-templates --template-os windows --json", lbl);
  EXPECT_EQ(rc, 0);

  const std::string out = read_text_file(validator_stdout_path(lbl));
  EXPECT_NE(out.find("windows.gephi-0.10.smoke"), std::string::npos);
  EXPECT_EQ(out.find("linux.gephi-0.10.smoke"), std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateValidatorCanListGephiRenderProfiles)
{
  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  const std::string lbl = "list_profiles";
  const int rc = run_external_certificate_validator(
      {}, false, false, false, false, "",
      "--list-gephi-render-profiles --json", lbl);
  EXPECT_EQ(rc, 0);

  const std::string out = read_text_file(validator_stdout_path(lbl));
  EXPECT_NE(out.find("\"profiles\""), std::string::npos);
  EXPECT_NE(out.find("portable.ruby-render-svg"), std::string::npos);
  EXPECT_NE(out.find("linux.gephi-0.10.render-svg"), std::string::npos);
  EXPECT_NE(out.find("macos.gephi-0.10.render-svg"), std::string::npos);
  EXPECT_NE(out.find("windows.gephi-0.10.render-svg"), std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateValidatorCanFilterRenderProfilesByOs)
{
  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  const std::string lbl = "filter_profiles_os";
  const int rc = run_external_certificate_validator(
      {}, false, false, false, false, "",
      "--list-gephi-render-profiles --render-os windows --json", lbl);
  EXPECT_EQ(rc, 0);

  const std::string out = read_text_file(validator_stdout_path(lbl));
  EXPECT_NE(out.find("windows.gephi-0.10.render-svg"), std::string::npos);
  EXPECT_EQ(out.find("linux.gephi-0.10.render-svg"), std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateValidatorGephiCatalogTemplateWorks)
{
  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_gephi_catalog", ".graphml");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const int rc = run_external_certificate_validator(
      {graphml_path}, false, false, true, true, "",
      "--gephi-template portable.ruby-file-exists");
  EXPECT_EQ(rc, 0);
}


TEST(PlanarityTest, ExternalCertificateValidatorRenderSvgProfileProducesArtifact)
{
  namespace fs = std::filesystem;

  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_render_svg", ".graphml");
  const std::string output_dir = make_tmp_path("external_render_svg_dir", "");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const std::string lbl = "render_svg";
  const int rc = run_external_certificate_validator(
      {graphml_path}, false, false, false, false, "",
      "--render-gephi --require-render "
      "--render-profile portable.ruby-render-svg "
      "--render-output-dir " + shell_quote(output_dir),
      lbl);
  EXPECT_EQ(rc, 0);

  const fs::path out_path = fs::path(output_dir) /
                            (fs::path(graphml_path).stem().string() + ".svg");
  EXPECT_TRUE(fs::exists(out_path));
  EXPECT_GT(fs::file_size(out_path), 0u);

  const std::string out = read_text_file(validator_stdout_path(lbl));
  EXPECT_NE(out.find("render_output_kind"), std::string::npos);
  EXPECT_NE(out.find("svg"), std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateValidatorRenderPdfProfileProducesArtifact)
{
  namespace fs = std::filesystem;

  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_render_pdf", ".graphml");
  const std::string output_dir = make_tmp_path("external_render_pdf_dir", "");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const int rc = run_external_certificate_validator(
      {graphml_path}, false, false, false, false, "",
      "--render-gephi --require-render "
      "--render-profile portable.ruby-render-pdf "
      "--render-output-dir " + shell_quote(output_dir));
  EXPECT_EQ(rc, 0);

  const fs::path out_path = fs::path(output_dir) /
                            (fs::path(graphml_path).stem().string() + ".pdf");
  EXPECT_TRUE(fs::exists(out_path));
  EXPECT_GT(fs::file_size(out_path), 0u);
}


TEST(PlanarityTest, ExternalCertificateValidatorRenderSupportsInputPathWithSpaces)
{
  namespace fs = std::filesystem;

  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const fs::path dir = scratch_dir() / "aleph planarity render spaces";
  fs::create_directories(dir);
  const std::string graphml_path = (dir / "k33 certificate.graphml").string();
  const std::string output_dir = (dir / "render output").string();
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const int rc = run_external_certificate_validator(
      {graphml_path}, false, false, false, false, "",
      "--render-gephi --require-render "
      "--render-profile portable.ruby-render-svg "
      "--render-output-dir " + shell_quote(output_dir));
  EXPECT_EQ(rc, 0);

  const fs::path out_path = fs::path(output_dir) /
                            (fs::path(graphml_path).stem().string() + ".svg");
  EXPECT_TRUE(fs::exists(out_path));
  EXPECT_GT(fs::file_size(out_path), 0u);
}


TEST(PlanarityTest, ExternalCertificateValidatorRenderFailsOnUnknownProfile)
{
  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_render_bad", ".graphml");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const int rc = run_external_certificate_validator(
      {graphml_path}, false, false, false, false, "",
      "--render-gephi --require-render --render-profile missing.profile");
  EXPECT_NE(rc, 0);
}


TEST(PlanarityTest, ExternalCertificateBatchRunnerProducesReport)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_batch", ".graphml");
  const std::string gexf_path = make_tmp_path("external_batch", ".gexf");
  const std::string report_path = make_tmp_path("external_batch_report", ".json");

  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));
  write_text_file(gexf_path, nonplanar_certificate_to_gexf(r));

  const int rc = run_external_certificate_batch(
      {graphml_path, gexf_path}, report_path,
      "--gephi --require-gephi --gephi-template portable.ruby-file-exists --print-summary");
  EXPECT_EQ(rc, 0);

  const std::string report = read_text_file(report_path);
  EXPECT_NE(report.find("\"num_inputs\": 2"), std::string::npos);
  EXPECT_NE(report.find("\"overall_valid\": true"), std::string::npos);
  EXPECT_NE(report.find("\"gephi_template\": \"portable.ruby-file-exists\""),
            std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateBatchRunnerSupportsRenderProfiles)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_batch_render", ".graphml");
  const std::string report_path = make_tmp_path("external_batch_render_report", ".json");
  const std::string output_dir = make_tmp_path("external_batch_render_dir", "");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const int rc = run_external_certificate_batch(
      {graphml_path}, report_path,
      "--render-gephi --require-render "
      "--render-profile portable.ruby-render-svg "
      "--render-output-dir " + shell_quote(output_dir));
  EXPECT_EQ(rc, 0);

  const std::string report = read_text_file(report_path);
  EXPECT_NE(report.find("\"render_profile\": \"portable.ruby-render-svg\""),
            std::string::npos);
  EXPECT_NE(report.find("\"overall_valid\": true"), std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateVisualDiffRunnerPassesWithGoldenManifest)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_visual", ".graphml");
  const std::string report_path = make_tmp_path("external_visual_report", ".json");
  const std::string output_dir = make_tmp_path("external_visual_render_dir", "");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const int rc = run_external_certificate_visual_diff(
      {graphml_path},
      {"portable.ruby-render-svg", "portable.ruby-render-pdf"},
      report_path,
      "--render-output-dir " + shell_quote(output_dir) + " --print-summary");
  EXPECT_EQ(rc, 0);

  const std::string report = read_text_file(report_path);
  EXPECT_NE(report.find("\"overall_passed\": true"), std::string::npos);
  EXPECT_NE(report.find("\"profile_id\": \"portable.ruby-render-svg\""),
            std::string::npos);
  EXPECT_NE(report.find("\"profile_id\": \"portable.ruby-render-pdf\""),
            std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateVisualDiffRunnerDetectsGoldenMismatch)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_visual_bad", ".graphml");
  const std::string report_path = make_tmp_path("external_visual_bad_report", ".json");
  const std::string output_dir = make_tmp_path("external_visual_bad_render_dir", "");
  const std::string manifest_path = make_tmp_path("external_visual_bad_manifest", ".json");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));
  write_text_file(
      manifest_path,
      R"({
  "schema_version": 1,
  "entries": [
    {
      "profile_id": "portable.ruby-render-svg",
      "output_ext": "svg",
      "sha256": "0000000000000000000000000000000000000000000000000000000000000000",
      "bytes": 1
    }
  ]
}
)");

  const int rc = run_external_certificate_visual_diff(
      {graphml_path},
      {"portable.ruby-render-svg"},
      report_path,
      "--render-output-dir " + shell_quote(output_dir)
      + " --golden-manifest " + shell_quote(manifest_path));
  EXPECT_NE(rc, 0);

  const std::string report = read_text_file(report_path);
  EXPECT_NE(report.find("\"overall_passed\": false"), std::string::npos);
  EXPECT_NE(report.find("Golden hash mismatch"), std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateVisualDiffRunnerCanUpdateGoldenManifest)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  const auto r = planarity_test(built.g, opts);
  ASSERT_FALSE(r.is_planar);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  const std::string graphml_path = make_tmp_path("external_visual_upd", ".graphml");
  const std::string report_path = make_tmp_path("external_visual_upd_report", ".json");
  const std::string output_dir = make_tmp_path("external_visual_upd_render_dir", "");
  const std::string manifest_path = make_tmp_path("external_visual_upd_manifest", ".json");
  write_text_file(graphml_path, nonplanar_certificate_to_graphml(r));

  const int rc = run_external_certificate_visual_diff(
      {graphml_path},
      {"portable.ruby-render-svg"},
      report_path,
      "--render-output-dir " + shell_quote(output_dir)
      + " --golden-manifest " + shell_quote(manifest_path)
      + " --update-golden");
  EXPECT_EQ(rc, 0);

  const std::string report = read_text_file(report_path);
  const std::string manifest = read_text_file(manifest_path);

  if (manifest.find("portable.ruby-render-svg") == std::string::npos)
    {
      std::cerr << "[diag] manifest_path=" << manifest_path << "\n"
                << "[diag] manifest content (" << manifest.size() << " bytes):\n"
                << manifest << "\n"
                << "[diag] report content (" << report.size() << " bytes):\n"
                << report << "\n";
    }

  EXPECT_NE(manifest.find("\"profile_id\": \"portable.ruby-render-svg\""),
            std::string::npos);
  EXPECT_NE(manifest.find("0459f595d6268e7bdf9e8e273d4394fa50d23a89ec3d2449d10b7b47941b1327"),
            std::string::npos);
}


TEST(PlanarityTest, ExternalGephiNightlyComparisonReportHasNoRegressions)
{
  namespace fs = std::filesystem;

  const fs::path artifacts_root =
      fs::path(make_tmp_path("gephi_nightly_artifacts_ok", ""));
  fs::create_directories(artifacts_root);

  const auto write_case = [&](const std::string & dir_name,
                              const std::string & os_name,
                              const std::string & tag,
                              const int validator_exit_code,
                              const bool overall_valid,
                              const std::string & probe_kind = "launcher")
  {
    const fs::path dir = artifacts_root / dir_name;
    fs::create_directories(dir);

    write_text_file((dir / "downloaded_gephi_asset.txt").string(),
                    "tag=" + tag + "\n"
                    "runner_os=" + os_name + "\n"
                    "asset_name=gephi-package-" + tag + ".zip\n"
                    "gephi_probe_kind=" + probe_kind + "\n"
                    "gephi_executable=/tmp/gephi\n");

    std::ostringstream summary;
    summary << "{\n"
            << "  \"os\": \"" << os_name << "\",\n"
            << "  \"gephi_tag\": \"" << tag << "\",\n"
            << "  \"asset_name\": \"gephi-package-" << tag << ".zip\",\n"
            << "  \"gephi_probe_kind\": \"" << probe_kind << "\",\n"
            << "  \"validator_exit_code\": " << validator_exit_code << ",\n"
            << "  \"overall_valid\": " << (overall_valid ? "true" : "false") << "\n"
            << "}\n";
    write_text_file((dir / "weekly_case_summary.json").string(), summary.str());
  };

  write_case("gephi-nightly-ubuntu-24.04-v0.9.7", "ubuntu-24.04", "v0.9.7", 0, true);
  write_case("gephi-nightly-ubuntu-24.04-v0.10.1", "ubuntu-24.04", "v0.10.1", 0, true);
  write_case("gephi-nightly-windows-2022-v0.9.7", "windows-2022", "v0.9.7", 0, true,
             "installer");
  write_case("gephi-nightly-windows-2022-v0.10.1", "windows-2022", "v0.10.1", 0, true,
             "installer");

  const std::string report_json = make_tmp_path("gephi_nightly_report_ok", ".json");
  const std::string report_md = make_tmp_path("gephi_nightly_report_ok", ".md");

  const int rc = run_gephi_nightly_comparison(
      artifacts_root.string(), report_json, report_md, "--print-summary");
  EXPECT_EQ(rc, 0);

  const std::string json = read_text_file(report_json);
  EXPECT_NE(json.find("\"num_entries\": 4"), std::string::npos);
  EXPECT_NE(json.find("\"num_regressions\": 0"), std::string::npos);
  EXPECT_NE(json.find("\"has_regressions\": false"), std::string::npos);
  EXPECT_NE(json.find("\"gephi_probe_kind\": \"launcher\""), std::string::npos);
  EXPECT_NE(json.find("\"gephi_probe_kind\": \"installer\""), std::string::npos);

  const std::string markdown = read_text_file(report_md);
  EXPECT_NE(markdown.find("### Regression Alerts"), std::string::npos);
  EXPECT_NE(markdown.find("- none"), std::string::npos);
  EXPECT_NE(markdown.find("| Gephi tag | OS | valid | exit_code | probe |"),
            std::string::npos);
}


TEST(PlanarityTest, ExternalGephiNightlyComparisonDetectsRegressionAndCanFail)
{
  namespace fs = std::filesystem;

  const fs::path artifacts_root =
      fs::path(make_tmp_path("gephi_nightly_artifacts_bad", ""));
  fs::create_directories(artifacts_root);

  const auto write_case = [&](const std::string & dir_name,
                              const std::string & os_name,
                              const std::string & tag,
                              const int validator_exit_code,
                              const bool overall_valid,
                              const std::string & probe_kind = "launcher")
  {
    const fs::path dir = artifacts_root / dir_name;
    fs::create_directories(dir);

    write_text_file((dir / "downloaded_gephi_asset.txt").string(),
                    "tag=" + tag + "\n"
                    "runner_os=" + os_name + "\n"
                    "asset_name=gephi-package-" + tag + ".zip\n"
                    "gephi_probe_kind=" + probe_kind + "\n"
                    "gephi_executable=/tmp/gephi\n");

    std::ostringstream summary;
    summary << "{\n"
            << "  \"os\": \"" << os_name << "\",\n"
            << "  \"gephi_tag\": \"" << tag << "\",\n"
            << "  \"asset_name\": \"gephi-package-" << tag << ".zip\",\n"
            << "  \"gephi_probe_kind\": \"" << probe_kind << "\",\n"
            << "  \"validator_exit_code\": " << validator_exit_code << ",\n"
            << "  \"overall_valid\": " << (overall_valid ? "true" : "false") << "\n"
            << "}\n";
    write_text_file((dir / "weekly_case_summary.json").string(), summary.str());
  };

  write_case("gephi-nightly-ubuntu-24.04-v0.9.7", "ubuntu-24.04", "v0.9.7", 0, true);
  write_case("gephi-nightly-ubuntu-24.04-v0.10.1", "ubuntu-24.04", "v0.10.1", 2, false);

  const std::string report_json = make_tmp_path("gephi_nightly_report_bad", ".json");
  const std::string report_md = make_tmp_path("gephi_nightly_report_bad", ".md");

  const int rc = run_gephi_nightly_comparison(
      artifacts_root.string(), report_json, report_md, "--print-summary");
  EXPECT_EQ(rc, 0);

  const std::string json = read_text_file(report_json);
  EXPECT_NE(json.find("\"num_regressions\": 1"), std::string::npos);
  EXPECT_NE(json.find("\"has_regressions\": true"), std::string::npos);
  EXPECT_NE(json.find("overall_valid_regressed"), std::string::npos);
  EXPECT_NE(json.find("exit_code_regressed"), std::string::npos);

  const int rc_fail = run_gephi_nightly_comparison(
      artifacts_root.string(), report_json, report_md, "--fail-on-regressions");
  EXPECT_NE(rc_fail, 0);
}


TEST(PlanarityTest, ExternalGephiRegressionNotifierNoRegressionProducesSummary)
{
  const std::string report_json = make_tmp_path("gephi_notify_ok_report", ".json");
  const std::string output_md = make_tmp_path("gephi_notify_ok_alert", ".md");

  write_text_file(
      report_json,
      R"({
  "schema_version": 1,
  "run_id": "r1",
  "run_attempt": "1",
  "git_sha": "abc123",
  "resolved_tags": "v0.9.7,v0.10.1",
  "num_entries": 4,
  "entries": [],
  "num_regressions": 0,
  "has_regressions": false,
  "regressions": []
}
)");

  const int rc = run_gephi_regression_notify(report_json, output_md, "--print-summary");
  EXPECT_EQ(rc, 0);

  const std::string markdown = read_text_file(output_md);
  EXPECT_NE(markdown.find("Gephi Nightly Regression Alert"), std::string::npos);
  EXPECT_NE(markdown.find("No regressions detected."), std::string::npos);
}


TEST(PlanarityTest, ExternalGephiRegressionNotifierRegressionAndRequiredWebhookFailsWithoutWebhook)
{
  const std::string report_json = make_tmp_path("gephi_notify_bad_report", ".json");
  const std::string output_md = make_tmp_path("gephi_notify_bad_alert", ".md");

  write_text_file(
      report_json,
      R"({
  "schema_version": 1,
  "run_id": "r2",
  "run_attempt": "1",
  "git_sha": "def456",
  "resolved_tags": "v0.9.7,v0.10.1",
  "num_entries": 2,
  "entries": [],
  "num_regressions": 1,
  "has_regressions": true,
  "regressions": [
    {
      "os": "ubuntu-24.04",
      "from_tag": "v0.9.7",
      "to_tag": "v0.10.1",
      "from_overall_valid": true,
      "to_overall_valid": false,
      "from_exit_code": 0,
      "to_exit_code": 2,
      "reason_codes": ["overall_valid_regressed", "exit_code_regressed"]
    }
  ]
}
)");

  const int rc_optional = run_gephi_regression_notify(
      report_json, output_md, "--print-summary");
  EXPECT_EQ(rc_optional, 0);

  const std::string markdown = read_text_file(output_md);
  EXPECT_NE(markdown.find("Detected regression(s):"), std::string::npos);
  EXPECT_NE(markdown.find("overall_valid_regressed"), std::string::npos);
  EXPECT_NE(markdown.find("exit_code_regressed"), std::string::npos);
  EXPECT_NE(markdown.find("https://example.invalid/run/123"), std::string::npos);

  const int rc_required = run_gephi_regression_notify(
      report_json, output_md, "--require-webhook-success");
  EXPECT_NE(rc_required, 0);
}


TEST(PlanarityTest, ExternalCertificateBatchRunnerFailsOnInvalidInput)
{
  const std::string broken_graphml = make_tmp_path("external_batch_invalid", ".graphml");
  const std::string report_path = make_tmp_path("external_batch_invalid_report", ".json");

  write_text_file(broken_graphml, R"(<?xml version="1.0" encoding="UTF-8"?>
<graphml xmlns="http://graphml.graphdrawing.org/xmlns">
  <graph id="Broken" edgedefault="undirected">
    <node id="n0"/>
    <node id="n1"/>
    <edge id="e0" source="n0" target="n1">
      <data key="k_edge_kind">path</data>
    </edge>
  </graph>
</graphml>
)");

  const int rc = run_external_certificate_batch({broken_graphml}, report_path);
  EXPECT_NE(rc, 0);

  const std::string report = read_text_file(report_path);
  EXPECT_NE(report.find("\"num_inputs\": 1"), std::string::npos);
  EXPECT_NE(report.find("\"overall_valid\": false"), std::string::npos);
}


TEST(PlanarityTest, ExternalCertificateFixtureGraphmlIsValid)
{
  namespace fs = std::filesystem;

  if (not has_ruby_and_validator_script())
    {
      GTEST_SKIP() << "Skipped: Ruby or planarity_certificate_validator.rb not found";
      return;
    }

  const auto root = find_repo_root();
  ASSERT_TRUE(root.has_value());

  const fs::path fixture =
      *root / "scripts" / "fixtures" / "planarity_k33_certificate.graphml";
  ASSERT_TRUE(fs::exists(fixture));

  const int rc = run_external_certificate_validator({fixture.string()});
  EXPECT_EQ(rc, 0);
}


// The files of a run go to a directory of its own under the temporary one
// of the system, made once; another run gets another one, which goes with
// what it holds when it ends. Two runs at once, as those of two runners of
// a CI on one machine, write no file of the other
TEST(PlanarityTest, TheFilesOfARunAreInADirectoryOfItsOwn)
{
  namespace fs = std::filesystem;
  const std::string prefix = "aleph_planarity_";

  const fs::path & dir = scratch_dir();
  ASSERT_TRUE(fs::is_directory(dir));
  EXPECT_TRUE(fs::equivalent(dir.parent_path(), fs::temp_directory_path()));
  EXPECT_EQ(dir.filename().string().rfind(prefix, 0), 0u);
  EXPECT_GT(dir.filename().string().size(), prefix.size());
  EXPECT_EQ(&scratch_dir(), &dir);

  const fs::path a = make_tmp_path("own_directory", ".txt");
  const fs::path b = make_tmp_path("own_directory", ".txt");
  EXPECT_NE(a, b);
  EXPECT_TRUE(fs::equivalent(a.parent_path(), dir));
  EXPECT_TRUE(fs::equivalent(b.parent_path(), dir));
  EXPECT_TRUE(fs::equivalent(fs::path(validator_stdout_path("own_directory")).parent_path(), dir));

  fs::path other_dir;
  {
    const Scratch_Dir other; // as the directory of another run
    other_dir = other.path();
    ASSERT_TRUE(fs::is_directory(other_dir));
    EXPECT_FALSE(fs::equivalent(other_dir, dir));
    EXPECT_EQ(other_dir.filename().string().rfind(prefix, 0), 0u);
    write_text_file((other_dir / "file").string(), "content");
    EXPECT_EQ(read_text_file((other_dir / "file").string()), "content");
  }
  EXPECT_FALSE(fs::exists(other_dir)); // removed with what it held
  EXPECT_TRUE(fs::is_directory(dir));
}


TEST(PlanarityTest, FindRepoRootUsesConfiguredSourceDirOutsideTheTree)
{
#ifndef ALEPH_TEST_SOURCE_DIR
  GTEST_SKIP() << "Skipped: ALEPH_TEST_SOURCE_DIR is not defined for this build";
#else
  namespace fs = std::filesystem;

  // Restore the working directory even when an assertion below fails.
  struct Cwd_Guard
  {
    fs::path saved = fs::current_path();
    ~Cwd_Guard() { fs::current_path(saved); }
  } guard;

  const fs::path outside = fs::temp_directory_path();
  const fs::path configured(ALEPH_TEST_SOURCE_DIR);
  ASSERT_FALSE(fs::exists(outside / "Planarity_Test.H"));

  fs::current_path(outside);
  const auto root = find_repo_root();

  ASSERT_TRUE(root.has_value());
  EXPECT_TRUE(fs::equivalent(*root, configured));
  EXPECT_TRUE(fs::equivalent(fs::current_path(), outside));
#endif
}


TEST(PlanarityTest, NonPlanarCertificateExportRequiresCertificate)
{
  auto built = build_ugraph(6, complete_bipartite_edges(3, 3));

  const auto r = planarity_test(built.g); // no certificate requested
  ASSERT_FALSE(r.is_planar);
  ASSERT_FALSE(r.has_nonplanar_certificate);

  EXPECT_ANY_THROW((void) nonplanar_certificate_to_json(r));
  EXPECT_ANY_THROW((void) nonplanar_certificate_to_dot(r));
  EXPECT_ANY_THROW((void) nonplanar_certificate_to_graphml(r));
  EXPECT_ANY_THROW((void) nonplanar_certificate_to_gexf(r));

  const auto vr = validate_nonplanar_certificate(r);
  EXPECT_FALSE(vr.has_certificate);
  EXPECT_FALSE(vr.is_valid);
  EXPECT_FALSE(nonplanar_certificate_is_valid(r));
}
// satisfy CI policy

// Without the check, nothing says that no arcs cross
TEST(PlanarDrawing, WhatIsNotCheckedIsNotValidated)
{
  for (const size_t n : {0, 1, 5})
    {
      using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
      Graph g;
      Array<Graph::Node *> nodes;
      for (size_t i = 0; i < n; ++i)
        nodes.append(g.insert_node(static_cast<int>(i)));
      for (size_t i = 0; n > 1 and i < n; ++i)
        g.insert_arc(nodes(i), nodes((i + 1) % n), 1);
      Planarity_Test_Options opts;
      opts.compute_embedding = true;
      const auto r = planarity_test(g, opts);
      ASSERT_TRUE(r.is_planar) << n;
      ASSERT_TRUE(r.has_combinatorial_embedding) << n;
      for (const bool check : {true, false})
        {
          Planar_Geometric_Drawing_Options options;
          options.validate_crossings = check;
          const auto d = planar_geometric_drawing(r, options);
          EXPECT_TRUE(d.drawing_available) << n;
          EXPECT_EQ(d.drawing_validated_no_crossings, check) << n;
          EXPECT_EQ(d.crossing_count, 0u) << n;
        }
    }
}

// The arcs of a component are not checked against those of another, so that
// without a gap between their drawings nothing says that they do not cross
TEST(PlanarDrawing, ComponentsWithoutAGapAreNotValidated)
{
  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
  for (const int triangles : {1, 2, 3})
    {
      Graph g;
      for (int i = 0; i < triangles; ++i)
        {
          auto a = g.insert_node(3 * i), b = g.insert_node(3 * i + 1), c = g.insert_node(3 * i + 2);
          g.insert_arc(a, b, 1);
          g.insert_arc(b, c, 1);
          g.insert_arc(c, a, 1);
        }
      Planarity_Test_Options opts;
      opts.compute_embedding = true;
      const auto r = planarity_test(g, opts);
      ASSERT_TRUE(r.has_combinatorial_embedding) << triangles;
      for (const double gap : {-100.0, -1.0, 0.0, 0.5, 3.0})
        {
          Planar_Geometric_Drawing_Options options;
          options.component_spacing = gap;
          const auto d = planar_geometric_drawing(r, options);
          EXPECT_TRUE(d.drawing_available) << triangles << ' ' << gap;
          EXPECT_EQ(d.drawing_validated_no_crossings, triangles == 1 or gap > 0) << triangles << ' ' << gap;
        }
    }
}

// Each character of XML 1.0 goes as it is, and U+FFFD stands for U+FFFE, for
// U+FFFF, and for each byte that is of no character: those of a surrogate, of a
// longer form than the needed one, or of a text that is not in UTF-8
TEST(XmlEscape, WritesOnlyTheCharactersOfXml)
{
  using Aleph::planarity_detail::xml_escape_string;
  const std::string bad = "&#xFFFD;";
  auto utf8 = [](const uint32_t c, const size_t n)
  {
    // c in n bytes, needed or not
    std::string s;
    for (size_t i = n; i-- > 1;)
      s = static_cast<char>(0x80 | ((c >> 6 * (n - 1 - i)) & 0x3F)) + s;
    const uint32_t mark = n == 2 ? 0xC0 : n == 3 ? 0xE0 : 0xF0;
    return static_cast<char>(mark | (c >> 6 * (n - 1))) + s;
  };
  auto times = [&bad](const size_t n)
  {
    std::string s;
    for (size_t i = 0; i < n; ++i)
      s += bad;
    return s;
  };

  // Every character of up to 21 bits, in each size that has room for it
  for (uint32_t c = 0x80; c < 0x200000; c += c < 0x11000 ? 1 : 97)
    for (size_t n = 2; n <= 4; ++n)
      {
        if (c >= (n == 2 ? 0x800U : n == 3 ? 0x10000U : 0x200000U))
          continue;
        const size_t needed = c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
        const bool good = n == needed and not (c >= 0xD800 and c <= 0xDFFF) and c <= 0x10FFFF;
        const std::string s = utf8(c, n);
        const std::string as = not good ? times(n) : c == 0xFFFE or c == 0xFFFF ? bad : s;
        ASSERT_EQ(xml_escape_string("a" + s + "b"), "a" + as + "b") << c << " in " << n;
      }
  EXPECT_EQ(xml_escape_string(utf8(0x10FFFF, 4)), utf8(0x10FFFF, 4));
  EXPECT_EQ(xml_escape_string(utf8(0x110000, 4)), times(4));

  // A character that is cut, by another one or by the end of the text
  for (const uint32_t c : {0xE9U, 0x20ACU, 0x1F600U})
    {
      const std::string s = utf8(c, c < 0x800 ? 2 : c < 0x10000 ? 3 : 4);
      for (size_t n = 1; n < s.size(); ++n)
        {
          EXPECT_EQ(xml_escape_string(s.substr(0, n)), times(n));
          EXPECT_EQ(xml_escape_string(s.substr(0, n) + "<" + s), times(n) + "&lt;" + s);
          EXPECT_EQ(xml_escape_string(s.substr(n)), times(s.size() - n));
        }
    }
  for (int c = 0xF8; c <= 0xFF; ++c)
    {
      EXPECT_EQ(xml_escape_string(std::string(1, static_cast<char>(c)) + "a"), bad + "a");
      EXPECT_EQ(xml_escape_string(static_cast<char>(c) + std::string("\x90\x80\x80")), times(4)) << c;
    }

  EXPECT_EQ(xml_escape_string("a b\tc\nd\re\r\nf"), "a b&#x9;c&#xA;d&#xD;e&#xD;&#xA;f");
  EXPECT_EQ(xml_escape_string("<\"&'>"), "&lt;&quot;&amp;&apos;&gt;");
  EXPECT_EQ(xml_escape_string("\x7F"), "\x7F");
}

// The numbers of the four certificates followed the global locale: the node
// n1000 was declared as n1,000 or as n1.000, and the edges led to n1000
TEST(PlanarityTest, NonPlanarCertificateIsTheSameInAnyRegion)
{
  auto built = build_ugraph(5, complete_graph_edges(5));
  Planarity_Test_Options opts;
  opts.compute_nonplanar_certificate = true;
  auto r = planarity_test(built.g, opts);
  ASSERT_TRUE(r.has_nonplanar_certificate);

  // The first edge, 1234 times, and a path of more than a thousand nodes
  auto & many = r.certificate_obstruction_edges(0).input_arcs;
  while (many.size() < 1234)
    many.append(UGraph::Arc_Iterator(built.g).get_curr());
  auto & path = r.certificate_paths(0);
  for (int i = 0; i < 1005; ++i)
    {
      auto edge = r.certificate_obstruction_edges(1);
      edge.src = path.nodes.get_last();
      edge.tgt = built.g.insert_node(i);
      path.nodes.append(edge.tgt);
      path.edges.append(edge);
      r.certificate_obstruction_edges.append(edge);
    }

  auto texts = [&r] { return nonplanar_certificate_to_json(r) + nonplanar_certificate_to_dot(r)
                             + nonplanar_certificate_to_graphml(r) + nonplanar_certificate_to_gexf(r); };
  const std::string want = texts();
  ASSERT_NE(want.find("n1000"), std::string::npos);
  ASSERT_NE(want.find("1234"), std::string::npos);
  for (const auto & [thousand, fraction] : {std::pair('.', ','), std::pair(',', '.')})
    {
      const marked_numbers::Global_Numbers _(thousand, fraction);
      EXPECT_TRUE(texts() == want) << "1" << thousand << "234";
    }
}

namespace
{
  using Drawn_Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;

  // The graph of n nodes whose arcs are the bits of arcs, taken by pairs
  Array<Drawn_Graph::Node *> graph_of_pairs(Drawn_Graph & g, const size_t n, const uint64_t arcs)
  {
    Array<Drawn_Graph::Node *> nodes;
    for (size_t i = 0; i < n; ++i)
      nodes.append(g.insert_node(int(i)));
    size_t bit = 0;
    for (size_t i = 0; i < n; ++i)
      for (size_t j = i + 1; j < n; ++j, ++bit)
        if (((arcs >> bit) & 1) != 0)
          g.insert_arc(nodes(i), nodes(j), 1);
    return nodes;
  }

  struct Point { double x, y; };

  // The distance from a point to the segment from a to b
  double distance_to(const Point p, const Point a, const Point b)
  {
    const double dx = b.x - a.x, dy = b.y - a.y, size = dx*dx + dy*dy;
    const double t = size > 0 ? std::clamp(((p.x - a.x)*dx + (p.y - a.y)*dy)/size, 0.0, 1.0) : 0.0;
    return std::hypot(p.x - a.x - t*dx, p.y - a.y - t*dy);
  }

  bool to_the_left(const Point a, const Point b, const Point c)
  {
    return (b.x - a.x)*(c.y - a.y) - (b.y - a.y)*(c.x - a.x) > 0;
  }

  // The least distance between two things of the drawing that are apart:
  // two nodes, a node and an arc of others, and two arcs without a common
  // end, which is zero if they cross
  double least_gap(const Drawn_Graph & g, const Planar_Geometric_Drawing<Drawn_Graph> & d)
  {
    Array<Point> at;
    for (size_t i = 0; i < d.node_positions.size(); ++i)
      at.append(Point{0, 0});
    for (const auto & p : d.node_positions)
      at(p.node->get_info()) = Point{p.x, p.y};

    double least = std::numeric_limits<double>::max();
    for (size_t i = 0; i < at.size(); ++i)
      for (size_t j = 0; j < i; ++j)
        least = std::min(least, std::hypot(at(i).x - at(j).x, at(i).y - at(j).y));

    for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
      {
        const int a = g.get_src_node(it.get_curr())->get_info(), b = g.get_tgt_node(it.get_curr())->get_info();
        for (int i = 0; i < int(at.size()); ++i)
          if (i != a and i != b)
            least = std::min(least, distance_to(at(i), at(a), at(b)));
        for (auto jt = g.get_arc_it(); jt.has_curr(); jt.next_ne())
          {
            const int c = g.get_src_node(jt.get_curr())->get_info(), e = g.get_tgt_node(jt.get_curr())->get_info();
            if (a != c and a != e and b != c and b != e
                and to_the_left(at(a), at(b), at(c)) != to_the_left(at(a), at(b), at(e))
                and to_the_left(at(c), at(e), at(a)) != to_the_left(at(c), at(e), at(b)))
              return 0;
          }
      }
    return least;
  }

  Planarity_Test_Result<Drawn_Graph> embedding_of(const Drawn_Graph & g)
  {
    Planarity_Test_Options options;
    options.compute_embedding = true;
    return planarity_test(g, options);
  }

  // Draws a planar graph with each outer face, or with the one that the
  // drawing takes, and checks that nothing is on anything else
  void expect_a_drawing(const Drawn_Graph & g, const Planarity_Test_Result<Drawn_Graph> & r,
                        const bool each_face, const std::string & what)
  {
    constexpr size_t automatic = std::numeric_limits<size_t>::max();
    const size_t faces = each_face ? planar_dual_metadata(r).num_faces_local : 0;
    for (size_t face = 0; face <= faces; ++face)
      for (const bool check : {true, false})
        {
          Planar_Geometric_Drawing_Options options;
          options.validate_crossings = check;
          options.preferred_outer_face = face == faces ? automatic : face;
          options.max_outer_faces_to_try = 1; // the preferred one
          const auto d = planar_geometric_drawing(r, options);
          EXPECT_EQ(d.drawing_validated_no_crossings, check) << what << ' ' << face;
          EXPECT_EQ(d.crossing_count, 0u) << what << ' ' << face;
          EXPECT_GT(least_gap(g, d), 1e-6) << what << ' ' << face << ' ' << check;
        }
  }
}

// A leaf in an inner face was drawn on its parent, and the drawing was given
// as valid
TEST(PlanarDrawing, ALeafIsNotOnItsParent)
{
  Drawn_Graph g;
  const auto p = graph_of_pairs(g, 5, 0);
  g.insert_arc(p(0), p(1), 1);
  g.insert_arc(p(1), p(2), 1);
  g.insert_arc(p(2), p(0), 1);
  g.insert_arc(p(1), p(3), 1);
  g.insert_arc(p(0), p(4), 1);
  const auto r = embedding_of(g);
  ASSERT_TRUE(r.is_planar);
  expect_a_drawing(g, r, true, "the triangle with two leaves");
}

// Every planar graph of five nodes, with each of its faces outside
TEST(PlanarDrawing, EveryGraphOfFiveNodes)
{
  size_t planar = 0;
  for (uint64_t arcs = 0; arcs < 1024; ++arcs)
    {
      Drawn_Graph g;
      (void) graph_of_pairs(g, 5, arcs);
      const auto r = embedding_of(g);
      if (not r.is_planar)
        continue;
      ++planar;
      expect_a_drawing(g, r, true, std::to_string(arcs));
      if (HasFailure())
        return;
    }
  EXPECT_EQ(planar, 1023u); // all but that of the ten arcs
}

// Parts that hang from one node, or from two, in the faces of a larger graph
TEST(PlanarDrawing, GraphsAtRandomWithEachFaceOutside)
{
  std::mt19937_64 rng(20261229);
  size_t planar = 0;
  for (size_t trial = 0; trial < 150; ++trial)
    {
      const size_t n = 6 + trial%4, pairs = n*(n - 1)/2;
      uint64_t arcs = 0;
      for (size_t i = 0; i < n + rng()%(n/2 + 1); ++i)
        arcs |= uint64_t{1} << rng()%pairs;
      Drawn_Graph g;
      (void) graph_of_pairs(g, n, arcs);
      const auto r = embedding_of(g);
      if (not r.is_planar)
        continue;
      ++planar;
      expect_a_drawing(g, r, true, std::to_string(n) + ' ' + std::to_string(arcs));
      if (HasFailure())
        return;
    }
  EXPECT_GT(planar, 100u);
}

// A long path into an inner face gets so small that its arcs are one on the
// other: the drawing says so
TEST(PlanarDrawing, WhatCannotBeToldApartIsCounted)
{
  Drawn_Graph g;
  auto a = g.insert_node(0), b = g.insert_node(1), c = g.insert_node(2);
  g.insert_arc(a, b, 1);
  g.insert_arc(b, c, 1);
  g.insert_arc(c, a, 1);
  for (int i = 3; i < 120; ++i)
    {
      auto next = g.insert_node(i);
      g.insert_arc(c, next, 1);
      c = next;
    }
  const auto r = embedding_of(g);
  const auto md = planar_dual_metadata(r);
  for (size_t face = 0; face < md.num_faces_local; ++face)
    {
      Planar_Geometric_Drawing_Options options;
      options.preferred_outer_face = face;
      options.max_outer_faces_to_try = 1;
      const auto d = planar_geometric_drawing(r, options);
      const bool clear = least_gap(g, d) > 1e-6;
      EXPECT_EQ(clear, md.faces[face].darts.size() > 3) << face;
      EXPECT_EQ(d.drawing_validated_no_crossings, clear) << face;
      EXPECT_EQ(d.crossing_count == 0, clear) << face;
    }
}

// If the relaxation is not done, two arcs may go one on the other out of a
// node although others are between them in the embedding
TEST(PlanarDrawing, TheArcsThatOverlapNeedNotFollowEachOther)
{
  Drawn_Graph g;
  const auto p = graph_of_pairs(g, 7, 0);
  for (const auto & [u, v] : {std::pair<int, int>{0, 2}, {0, 4}, {0, 6}, {1, 2}, {1, 3}, {1, 4},
                              {2, 4}, {2, 6}, {3, 4}, {4, 6}, {5, 6}})
    g.insert_arc(p(u), p(v), 1);
  const auto r = embedding_of(g);
  size_t clear = 0, wrong = 0;
  for (size_t face = 0; face < planar_dual_metadata(r).num_faces_local; ++face)
    {
      Planar_Geometric_Drawing_Options options;
      options.preferred_outer_face = face;
      options.max_outer_faces_to_try = 1;
      options.max_relaxation_iterations = 1;
      const auto d = planar_geometric_drawing(r, options);
      const bool well = least_gap(g, d) > 1e-6;
      ++(well ? clear : wrong);
      EXPECT_EQ(d.drawing_validated_no_crossings, well) << face;
      EXPECT_EQ(d.crossing_count == 0, well) << face;
    }
  EXPECT_GT(clear, 0u);
  EXPECT_GT(wrong, 0u);
}

// With a single face to try, the drawing is the same with the validation and
// without it, also if the relaxation is not done: without it, a layout with
// a crossing took the place of one with none
TEST(PlanarDrawing, TheValidationDoesNotChangeTheDrawingOfAFace)
{
  for (uint64_t arcs = 0; arcs < 1024; ++arcs)
    {
      Drawn_Graph g;
      (void) graph_of_pairs(g, 5, arcs);
      auto extra = g.insert_node(5); // a leaf of the last one, inside or outside
      g.insert_arc(g.get_first_node(), extra, 1);
      const auto r = embedding_of(g);
      if (not r.is_planar)
        continue;
      const size_t faces = planar_dual_metadata(r).num_faces_local;
      for (size_t i = 0; i < (arcs % 4 == 3 ? 4*faces : 2*faces); ++i) // some of them, also with it done
        {
          const size_t face = i % faces;
          Planar_Geometric_Drawing_Options options;
          options.preferred_outer_face = face;
          options.max_outer_faces_to_try = 1;
          options.max_relaxation_iterations = i < 2*faces ? i / faces : 600; // none, one or as many as it takes
          if (i >= 3*faces)
            options.relaxation_tolerance = 0.1;
          const auto with = planar_geometric_drawing(r, options);
          options.validate_crossings = false;
          const auto without = planar_geometric_drawing(r, options);
          EXPECT_EQ(without.crossing_count, 0u);
          EXPECT_FALSE(without.drawing_validated_no_crossings);
          for (size_t k = 0; k < with.node_positions.size(); ++k)
            {
              ASSERT_EQ(with.node_positions[k].x, without.node_positions[k].x) << arcs << ' ' << face;
              ASSERT_EQ(with.node_positions[k].y, without.node_positions[k].y) << arcs << ' ' << face;
            }
        }
    }
}

// The same with the two graphs of a review, for which a layout with crossings
// was taken because its nodes had stopped, or had not begun, to move
TEST(PlanarDrawing, ALayoutThatStopsEarlyMayHaveCrossings)
{
  auto expect_the_same = [] (const size_t n, const uint64_t arcs, const size_t face, const size_t iterations,
                             const double tolerance)
    {
      Drawn_Graph g;
      (void) graph_of_pairs(g, n, arcs);
      const auto r = embedding_of(g);
      Planar_Geometric_Drawing_Options options;
      options.preferred_outer_face = face;
      options.max_outer_faces_to_try = 1;
      options.max_relaxation_iterations = iterations;
      options.relaxation_tolerance = tolerance;
      const auto with = planar_geometric_drawing(r, options);
      options.validate_crossings = false;
      const auto without = planar_geometric_drawing(r, options);
      ASSERT_EQ(with.node_positions.size(), n);
      for (size_t k = 0; k < n; ++k)
        {
          EXPECT_EQ(with.node_positions[k].x, without.node_positions[k].x) << n << ' ' << k;
          EXPECT_EQ(with.node_positions[k].y, without.node_positions[k].y) << n << ' ' << k;
        }
    };
  expect_the_same(7, 1412618, 1, 0, 1e-10);
  expect_the_same(6, 14910, 3, 600, 0.1);
}

// With few iterations a leaf is still on its way to its parent, farther from
// it than the tolerance: it gets a place of its own all the same
TEST(PlanarDrawing, ALayoutThatStopsEarlyGivesEachNodeItsPlace)
{
  for (const auto & [arcs, face] : {std::pair<uint64_t, size_t>(221, 1), std::pair<uint64_t, size_t>(238, 0)})
    for (const size_t iterations : {3, 10})
      {
        Drawn_Graph g;
        (void) graph_of_pairs(g, 5, arcs);
        Planar_Geometric_Drawing_Options options;
        options.preferred_outer_face = face;
        options.max_outer_faces_to_try = 1;
        options.max_relaxation_iterations = iterations;
        EXPECT_GT(least_gap(g, planar_geometric_drawing(embedding_of(g), options)), 0.1) << arcs << ' ' << iterations;
      }
}

// The layout that gives a place to each node may have crossings if it stops
// early: then the first one stays
TEST(PlanarDrawing, ALayoutThatStopsEarlyIsNotForTheWorse)
{
  for (const auto & [arcs, face, iterations] : {std::tuple<uint64_t, size_t, size_t>(9694, 0, 1),
                                                std::tuple<uint64_t, size_t, size_t>(11766, 3, 3)})
    {
      Drawn_Graph g;
      (void) graph_of_pairs(g, 6, arcs);
      Planar_Geometric_Drawing_Options options;
      options.preferred_outer_face = face;
      options.max_outer_faces_to_try = 1;
      options.max_relaxation_iterations = iterations;
      const auto d = planar_geometric_drawing(embedding_of(g), options);
      EXPECT_EQ(d.crossing_count, 0u) << arcs;
      EXPECT_GT(least_gap(g, d), 0.01) << arcs;
    }
}

// A drawing where each node has its place is the one of before 7.12.1: in
// that of a cube, a square is in another one three times as large
TEST(PlanarDrawing, WhatHadNoOverlapsIsDrawnAsBefore)
{
  Drawn_Graph g;
  const auto nodes = graph_of_pairs(g, 8, 0);
  for (size_t i = 0; i < 8; ++i)
    for (const size_t bit : {1, 2, 4})
      if ((i & bit) == 0)
        g.insert_arc(nodes(i), nodes(i | bit), 1);
  const auto d = planar_geometric_drawing(embedding_of(g), Planar_Geometric_Drawing_Options());
  double x = 0, y = 0, most = 0; // the center, and how far from it a node is
  for (const auto & p : d.node_positions)
    {
      x += p.x / 8;
      y += p.y / 8;
    }
  for (const auto & p : d.node_positions)
    most = std::max(most, std::hypot(p.x - x, p.y - y));

  size_t outer = 0, inner = 0;
  for (const auto & p : d.node_positions)
    {
      const double part = std::hypot(p.x - x, p.y - y) / most;
      outer += std::abs(part - 1) < 1e-6;
      inner += std::abs(3 * part - 1) < 1e-6;
    }
  EXPECT_EQ(outer, 4u);
  EXPECT_EQ(inner, 4u);
}

// Two arcs that go to the left in the same direction, at a height of 0 and of
// -0, have the angles pi and -pi: two triangles that share a node, without
// iterations, have two pairs of arcs one on the other
TEST(PlanarDrawing, TwoArcsToTheLeftOverlap)
{
  Drawn_Graph g;
  (void) graph_of_pairs(g, 5, 543);
  const auto r = embedding_of(g);
  Planar_Geometric_Drawing_Options options;
  options.preferred_outer_face = 1;
  options.max_outer_faces_to_try = 1;
  options.max_relaxation_iterations = 0;
  options.relaxation_tolerance = 0;
  options.outer_face_radius = -1;
  EXPECT_EQ(planar_geometric_drawing(r, options).crossing_count, 2u);
}

// What is in the same place goes by the size of the drawing: a triangle as
// small as the tolerance is a triangle, and one of radius zero is a point
TEST(PlanarDrawing, ASmallTriangleIsATriangle)
{
  Drawn_Graph g;
  const auto nodes = graph_of_pairs(g, 3, 7);
  const auto r = embedding_of(g);
  for (const double radius : {1e-10, 1e-200, -1e-10, 1.0, 1e10})
    {
      Planar_Geometric_Drawing_Options options;
      options.outer_face_radius = radius;
      const auto d = planar_geometric_drawing(r, options);
      EXPECT_EQ(d.crossing_count, 0u) << radius;
      EXPECT_TRUE(d.drawing_validated_no_crossings) << radius;
    }
  Planar_Geometric_Drawing_Options options;
  options.outer_face_radius = 0;
  EXPECT_EQ(planar_geometric_drawing(r, options).crossing_count, 3u);

  // A drawing so small that a double has not the squares of its lengths, and
  // its relaxation does not begin: 3 hangs from 0 and 1, and was on their arc
  auto between = g.insert_node(3);
  g.insert_arc(nodes(0), between, 1);
  g.insert_arc(between, nodes(1), 1);
  const auto diamond = embedding_of(g);
  for (size_t face = 0; face < planar_dual_metadata(diamond).num_faces_local; ++face)
    {
      options.preferred_outer_face = face;
      options.max_outer_faces_to_try = 1;
      options.outer_face_radius = 1e-200;
      auto d = planar_geometric_drawing(diamond, options);
      EXPECT_TRUE(d.drawing_validated_no_crossings) << face;
      for (size_t i = 0; i < d.node_positions.size(); ++i)
        {
          d.node_positions(i).x *= 1e200;
          d.node_positions(i).y *= 1e200;
        }
      EXPECT_GT(least_gap(g, d), 1e-6) << face;
    }
}

// A NUL character in the text of a node was copied to the DOT file
TEST(PlanarityTest, ACertificateWithANulCharacterIsNoDot)
{
  using Aleph::planarity_detail::dot_escape_string;
  EXPECT_THROW((void) dot_escape_string(std::string("a\0z", 3)), std::domain_error);
  EXPECT_EQ(dot_escape_string("a\"\\\n"), "a\\\"\\\\\\n");

  Drawn_Graph g;
  (void) graph_of_pairs(g, 5, 1023);
  Planarity_Test_Options options;
  options.compute_nonplanar_certificate = true;
  const auto r = planarity_test(g, options);
  ASSERT_TRUE(r.has_nonplanar_certificate);
  const auto nul = [] (Drawn_Graph::Node *) { return std::string("a\0z", 3); };
  const auto plain = [] (Drawn_Graph::Node *) { return std::string("az"); };
  EXPECT_THROW((void) nonplanar_certificate_to_dot(r, nul), std::domain_error);
  EXPECT_NE(nonplanar_certificate_to_dot(r, plain).find("az"), std::string::npos);
}
