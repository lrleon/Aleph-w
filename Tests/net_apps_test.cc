/* Tests for net_apps.H - Network flow applications
 *
 * Tests cover:
 * - Circulation with demands
 * - Project selection
 * - Baseball elimination
 * - Image segmentation
 * - Survey design
 */


#include <array>
#include <cmath>

#include <gtest/gtest.h>
#include <limits>
#include <map>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <ah-comb.H>
#include <net_apps.H>
#include <tpl_array.H>
#include <tpl_dynMapTree.H>

using namespace Aleph;


//==============================================================================
// Project Selection Tests
//==============================================================================

class ProjectSelectionTest : public ::testing::Test
{
protected:
};

TEST_F(ProjectSelectionTest, SimpleProjects)
{
  std::vector<Project<double>> projects = {
    {0, 100, {}, "Profitable A"},   // Pure profit
    {1, 50, {}, "Profitable B"},    // Pure profit
  };

  auto result = solve_project_selection(projects);

  EXPECT_DOUBLE_EQ(result.max_profit, 150.0);  // Select both
  EXPECT_EQ(result.selected.size(), 2);
}

TEST_F(ProjectSelectionTest, WithDependency)
{
  std::vector<Project<double>> projects = {
    {0, 100, {}, "Project A"},      // Profit 100
    {1, -30, {}, "Infra"},          // Cost 30
    {2, 50, {1}, "Project B"},      // Profit 50, needs Infra
  };

  auto result = solve_project_selection(projects);

  // Should select A (100) + Infra (-30) + B (50) = 120
  // Or just A (100) if B's dependency makes it not worth it
  // 50 - 30 = 20 > 0, so B + Infra is profitable
  // Total: 100 + 50 - 30 = 120
  EXPECT_GE(result.max_profit, 120.0);
}

TEST_F(ProjectSelectionTest, NoProfitableProjects)
{
  std::vector<Project<double>> projects = {
    {0, -50, {}, "Cost A"},
    {1, -30, {}, "Cost B"},
  };

  auto result = solve_project_selection(projects);

  EXPECT_DOUBLE_EQ(result.max_profit, 0.0);
  EXPECT_TRUE(result.selected.empty());
}

TEST_F(ProjectSelectionTest, EmptyProjects)
{
  std::vector<Project<double>> projects;

  auto result = solve_project_selection(projects);

  EXPECT_DOUBLE_EQ(result.max_profit, 0.0);
}

TEST_F(ProjectSelectionTest, CircularDependency)
{
  // Note: Circular dependencies are handled but don't make practical sense
  std::vector<Project<double>> projects = {
    {0, 100, {1}, "A needs B"},
    {1, 50, {0}, "B needs A"},
  };

  auto result = solve_project_selection(projects);

  // Both are selected together due to mutual dependency
  EXPECT_GE(result.max_profit, 150.0);
}

TEST_F(ProjectSelectionTest, ChainDependency)
{
  std::vector<Project<double>> projects = {
    {0, -10, {}, "Foundation"},
    {1, -10, {0}, "Level 1"},
    {2, -10, {1}, "Level 2"},
    {3, 100, {2}, "Payoff"},  // Profit 100, needs all previous
  };

  auto result = solve_project_selection(projects);

  // Net profit: 100 - 10 - 10 - 10 = 70
  EXPECT_GE(result.max_profit, 70.0);
}

namespace
{
  /// A selection of projects, as a text
  template <typename T>
  std::string text_of(const ProjectSelectionResult<T> & r)
  {
    std::ostringstream out;
    out << r.max_profit << " = " << r.total_revenue << " - " << r.total_cost << ':';
    for (const size_t project : r.selected)
      out << ' ' << project;
    return out.str();
  }
}

// A prerequisite that costs more than half the largest number of the type
// goes with the project that asks for it: the arc between them had that
// capacity, the min cut went through it, and the project was selected
// without its prerequisite, for a profit that no selection has. And the
// profits add up beyond an int, where each one of the selection fits
TEST_F(ProjectSelectionTest, APrerequisiteOfAGreatCostIsNotLeftOut)
{
  EXPECT_EQ(text_of(solve_project_selection<int>({{0, 1'500'000'000, {1}}, {1, -1'400'000'000}})),
            "100000000 = 1500000000 - 1400000000: 0 1");
  EXPECT_EQ(text_of(solve_project_selection<int>({{0, 2'000'000'000, {2}}, {1, 2'000'000'000, {3}},
                                                  {2, -1'000'000'000}, {3, -2'100'000'000}})),
            "1000000000 = 2000000000 - 1000000000: 0 2");
  EXPECT_EQ(text_of(solve_project_selection<double>({{0, 1.5e308, {1}}, {1, -1.25e308}})),
            "2.5e+307 = 1.5e+308 - 1.25e+308: 0 1");
  EXPECT_EQ(text_of(solve_project_selection<unsigned>({{0, 5U, {1}}, {1, 0U}})), "5 = 5 - 0: 0 1");
}

// The prerequisites and the selection are ids, whatever they are: they
// were places in the vector, where 42 was none, and 1 and 0, the other
// project
TEST_F(ProjectSelectionTest, TheProjectsGoByTheirIds)
{
  EXPECT_EQ(text_of(solve_project_selection<int>({{10, 9, {42}}, {42, -7}})), "2 = 9 - 7: 10 42");
  EXPECT_EQ(text_of(solve_project_selection<int>({{10, 9, {42}}, {42, -10}})), "0 = 0 - 0:");
  EXPECT_EQ(text_of(solve_project_selection<int>({{2, 9, {0}}, {1, 5}, {0, -7}, {std::numeric_limits<size_t>::max(), 1}})),
            "8 = 15 - 7: 2 1 0 " + std::to_string(std::numeric_limits<size_t>::max()));

  EXPECT_THROW((void) solve_project_selection<int>({{7, 1}, {8, 1}, {7, 1}}), std::domain_error);
  EXPECT_THROW((void) solve_project_selection<int>({{7, 1, {9}}, {8, 1}}), std::domain_error);
  EXPECT_THROW((void) solve_project_selection<int>({{7, 1, {0}}, {8, 1}}), std::domain_error);
}

// A loss is not selected for its rounding: 0.4 needs a cost of 0.6, that
// needs 0.1, that needs 0.4, so that they go together, at a loss of 0.1.
// With the cost cut down to the sum of the profits, what the rounding of
// 0.5 - 0.4 left took them for a profit of 0
TEST_F(ProjectSelectionTest, ALossOfTenthsIsNotSelected)
{
  EXPECT_EQ(text_of(solve_project_selection<double>({{0, 0.4, {1}}, {1, -0.6, {2}}, {2, 0.1, {0}}})), "0 = 0 - 0:");
}

namespace
{
  /// An amount of a user, with what a selection of projects asks for: it
  /// adds up only in place
  struct Units
  {
    long long value = 0;  ///< how many

    constexpr Units(const long long v = 0) : value(v) {}

    /// By value
    auto operator <=> (const Units &) const = default;

    Units & operator += (const Units & u) { value += u.value; return *this; }  ///< Adds u
    Units & operator -= (const Units & u) { value -= u.value; return *this; }  ///< Takes u away
    Units operator - (const Units & u) const { return value - u.value; }       ///< The difference
    Units operator - () const { return -value; }                               ///< The opposite
    Units operator / (const long long n) const { return value / n; }           ///< A part of n
  };
}

/// The largest amount, from which a flow takes the least slack of a path
template <>
struct std::numeric_limits<Units> : std::numeric_limits<long long>
{
  /// The largest one
  static constexpr Units max() noexcept { return std::numeric_limits<long long>::max(); }
};

// A type of the user takes part in a selection, as it did
TEST_F(ProjectSelectionTest, AnAmountOfAUserIsAProfit)
{
  const auto r = solve_project_selection<Units>({{0, 9, {1}}, {1, -7}, {2, -1}});
  EXPECT_EQ(r.max_profit.value, 2);
  EXPECT_EQ(r.total_revenue.value, 9);
  EXPECT_EQ(r.total_cost.value, 7);
  EXPECT_EQ(r.selected.size(), 2u);
}

// At the bounds of long long: a cost of its least number, whose opposite
// does not fit, was no capacity, and it threw
TEST_F(ProjectSelectionTest, TheBoundsOfLongLongAreProfits)
{
  constexpr long long most = std::numeric_limits<long long>::max(), least = std::numeric_limits<long long>::min();
  EXPECT_EQ(text_of(solve_project_selection<long long>({{0, most, {1}}, {1, 7 - most}})),
            "7 = 9223372036854775807 - 9223372036854775800: 0 1");
  EXPECT_EQ(text_of(solve_project_selection<long long>({{0, 5, {1}}, {1, least}, {2, 3}})), "3 = 3 - 0: 2");
  EXPECT_EQ(text_of(solve_project_selection<long long>({{0, most, {1}}, {1, least}})), "0 = 0 - 0:");
}

// A sum that does not fit throws, instead of giving another one: that of
// all the profits in long long, or the revenue of the selection in its type
TEST_F(ProjectSelectionTest, ARevenueBeyondTheTypeThrows)
{
  EXPECT_THROW((void) solve_project_selection<int>({{0, 1'500'000'000}, {1, 1'500'000'000}}), std::overflow_error);
  constexpr long long most = std::numeric_limits<long long>::max();
  EXPECT_THROW((void) solve_project_selection<long long>({{0, most}, {1, 1, {2}}, {2, -2}}), std::overflow_error);
}


//==============================================================================
// Baseball Elimination Tests
//==============================================================================

class BaseballEliminationTest : public ::testing::Test
{
protected:
  std::vector<Team> create_simple_division()
  {
    // 4-team division
    std::vector<Team> teams(4);

    teams[0].name = "Atlanta";
    teams[0].wins = 83;
    teams[0].losses = 71;
    teams[0].remaining = 8;
    teams[0].against = {0, 1, 6, 1};

    teams[1].name = "Philly";
    teams[1].wins = 80;
    teams[1].losses = 79;
    teams[1].remaining = 3;
    teams[1].against = {1, 0, 0, 2};

    teams[2].name = "New York";
    teams[2].wins = 78;
    teams[2].losses = 78;
    teams[2].remaining = 6;
    teams[2].against = {6, 0, 0, 0};

    teams[3].name = "Montreal";
    teams[3].wins = 77;
    teams[3].losses = 82;
    teams[3].remaining = 3;
    teams[3].against = {1, 2, 0, 0};

    return teams;
  }
};

TEST_F(BaseballEliminationTest, NotEliminated)
{
  auto teams = create_simple_division();

  // Atlanta (team 0) is not eliminated
  auto result = check_baseball_elimination(teams, 0);

  EXPECT_FALSE(result.eliminated);
  EXPECT_EQ(result.max_possible_wins, 91);
}

TEST_F(BaseballEliminationTest, TrivialElimination)
{
  std::vector<Team> teams(3);

  teams[0].name = "Leader";
  teams[0].wins = 100;
  teams[0].remaining = 0;
  teams[0].against = {0, 0, 0};

  teams[1].name = "Middle";
  teams[1].wins = 50;
  teams[1].remaining = 40;
  teams[1].against = {0, 0, 40};

  teams[2].name = "Loser";
  teams[2].wins = 10;
  teams[2].remaining = 50;
  teams[2].against = {0, 40, 0};

  // Team 2 max wins = 60, Leader already has 100
  auto result = check_baseball_elimination(teams, 2);

  EXPECT_TRUE(result.eliminated);
}

TEST_F(BaseballEliminationTest, NonTrivialElimination)
{
  auto teams = create_simple_division();

  // Montreal (team 3) might be eliminated non-trivially
  auto result = check_baseball_elimination(teams, 3);

  // Montreal max wins = 77 + 3 = 80
  // Atlanta can reach 83 + 8 = 91
  // But we need to check if there's any scenario where Montreal can win
}

TEST_F(BaseballEliminationTest, InvalidTeamIndex)
{
  auto teams = create_simple_division();

  auto result = check_baseball_elimination(teams, 100);

  // Should handle gracefully
  EXPECT_FALSE(result.eliminated);
}


//==============================================================================
// Image Segmentation Tests
//==============================================================================

class ImageSegmentationTest : public ::testing::Test
{
protected:
};

TEST_F(ImageSegmentationTest, SimpleSegmentation)
{
  // 2x2 image
  std::vector<std::vector<std::array<double, 2>>> data(2,
    std::vector<std::array<double, 2>>(2));

  // Top-left strongly prefers foreground (label 1)
  data[0][0] = {100, 10};  // cost[0]=100 (background), cost[1]=10 (foreground)

  // Others prefer background
  data[0][1] = {10, 100};
  data[1][0] = {10, 100};
  data[1][1] = {10, 100};

  auto result = segment_image(2, 2, data, 50.0);

  EXPECT_EQ(result.labels.size(), 2);
  EXPECT_EQ(result.labels[0].size(), 2);

  // Top-left should be foreground if smoothness cost allows
  // With smoothness=50, need to evaluate trade-off
}

TEST_F(ImageSegmentationTest, UniformPreference)
{
  // 3x3 image all preferring foreground
  std::vector<std::vector<std::array<double, 2>>> data(3,
    std::vector<std::array<double, 2>>(3));

  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      data[i][j] = {100, 10};  // All prefer foreground

  auto result = segment_image(3, 3, data, 10.0);

  // All should be foreground
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      EXPECT_EQ(result.labels[i][j], 1);
}

TEST_F(ImageSegmentationTest, EmptyImage)
{
  std::vector<std::vector<std::array<double, 2>>> data;

  auto result = segment_image(0, 0, data, 10.0);

  EXPECT_TRUE(result.labels.empty());
}

TEST_F(ImageSegmentationTest, SinglePixel)
{
  std::vector<std::vector<std::array<double, 2>>> data(1,
    std::vector<std::array<double, 2>>(1));

  data[0][0] = {5, 10};  // Prefers background (lower cost)

  auto result = segment_image(1, 1, data, 100.0);

  EXPECT_EQ(result.labels[0][0], 0);  // Background
}


//==============================================================================
// Survey Design Tests
//==============================================================================

class SurveyDesignTest : public ::testing::Test
{
protected:
};

TEST_F(SurveyDesignTest, SimpleFeasible)
{
  std::vector<SurveyQuestion> questions = {
    {0, 1, 2},  // Question 0: needs 1-2 responses
    {1, 1, 2},  // Question 1: needs 1-2 responses
  };

  std::vector<SurveyRespondent> respondents = {
    {0, 1, 2, {0, 1}},  // Respondent 0: answers 1-2 questions, eligible for both
    {1, 1, 2, {0, 1}},  // Respondent 1: answers 1-2 questions, eligible for both
  };

  auto result = design_survey(questions, respondents);

  EXPECT_TRUE(result.feasible);
  EXPECT_GE(result.assignments.size(), 2);  // At least 2 assignments
}

TEST_F(SurveyDesignTest, Infeasible)
{
  std::vector<SurveyQuestion> questions = {
    {0, 5, 10},  // Needs at least 5 responses
  };

  std::vector<SurveyRespondent> respondents = {
    {0, 1, 1, {0}},  // Only 1 respondent who can answer 1 question
  };

  auto result = design_survey(questions, respondents);

  EXPECT_FALSE(result.feasible);
}

TEST_F(SurveyDesignTest, EligibilityConstraints)
{
  std::vector<SurveyQuestion> questions = {
    {0, 1, 3},  // Question 0
    {1, 1, 3},  // Question 1
  };

  std::vector<SurveyRespondent> respondents = {
    {0, 1, 2, {0}},     // Only eligible for Q0
    {1, 1, 2, {1}},     // Only eligible for Q1
    {2, 1, 2, {0, 1}},  // Eligible for both
  };

  auto result = design_survey(questions, respondents);

  EXPECT_TRUE(result.feasible);

  // Check assignments respect eligibility
  for (const auto& [r, q] : result.assignments)
    {
      bool eligible = false;
      for (size_t eq : respondents[r].eligible_questions)
        if (eq == q)
          eligible = true;
      EXPECT_TRUE(eligible);
    }
}

// A question that is twice in the list of a respondent counts once: it was
// two answers of one respondent, and met a minimum of two
TEST_F(SurveyDesignTest, AQuestionThatIsTwiceInAListIsOneAnswer)
{
  EXPECT_FALSE(design_survey({{0, 0, 2}}, {{0, 2, 2, {0, 0}}}).feasible);
  EXPECT_FALSE(design_survey({{0, 2, 2}}, {{0, 0, 2, {0, 0}}}).feasible);

  const auto r = design_survey({{0, 3, 3}, {1, 2, 3}}, {{0, 2, 2, {1, 0, 1}}, {1, 1, 2, {0, 0}}, {2, 2, 9, {0, 1, 1, 0}}});
  ASSERT_TRUE(r.feasible);
  std::string pairs;
  for (const auto & [respondent, question] : r.assignments)
    pairs += std::to_string(respondent) + std::to_string(question) + ' ';
  EXPECT_EQ(pairs, "01 00 10 20 21 ");
}

// Maximums that stand for no limit add up: that of two respondents went
// beyond an int, and threw, as did two large minimums, which no survey has
TEST_F(SurveyDesignTest, BoundsAsLargeAsAnIntAddUp)
{
  constexpr int most = std::numeric_limits<int>::max();
  EXPECT_TRUE(design_survey({{0, 1, most}, {1, 2, most}}, {{0, 0, most, {0, 1}}, {1, 1, most, {1}}}).feasible);
  EXPECT_FALSE(design_survey({{0, most, most}, {1, most, most}}, {{0, 0, 2, {0, 1}}}).feasible);
}

TEST_F(SurveyDesignTest, EmptySurvey)
{
  std::vector<SurveyQuestion> questions;
  std::vector<SurveyRespondent> respondents;

  auto result = design_survey(questions, respondents);

  // Empty survey is trivially feasible but not considered feasible here
  EXPECT_FALSE(result.feasible);
}


//==============================================================================
// Circulation Tests (Basic)
//==============================================================================

class CirculationTest : public ::testing::Test
{
protected:
  using TestNet = Net_Graph<Net_Node<Empty_Class>,
                            Net_Arc<Empty_Class, double>>;
};

TEST_F(CirculationTest, NoDemands)
{
  TestNet net;
  auto a = net.insert_node();
  auto b = net.insert_node();
  net.insert_arc(a, b, 10);

  auto result = solve_circulation(net,
    [](auto*) { return 0.0; },
    [](auto*) { return 0.0; });

  EXPECT_TRUE(result.feasible);
}

TEST_F(CirculationTest, SimpleFeasible)
{
  // Simple network: source produces 5 units, sink consumes 5 units
  //   s ---(10)---> t
  // demand(s) = -5 (produces), demand(t) = +5 (consumes)
  TestNet net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0);  // capacity 10

  std::map<TestNet::Node*, double> demands;
  demands[s] = -5.0;  // produces 5
  demands[t] = 5.0;   // consumes 5

  auto result = solve_circulation(net,
    [&](auto* n) { return demands.count(n) ? demands[n] : 0.0; },
    [](auto*) { return 0.0; });

  EXPECT_TRUE(result.feasible);
  EXPECT_DOUBLE_EQ(result.excess_flow, 5.0);

  // Check flow on the arc
  ASSERT_TRUE(result.flow.contains(arc));
  EXPECT_DOUBLE_EQ(result.flow[arc], 5.0);
}

TEST_F(CirculationTest, InfeasibleDemands)
{
  // Demand exceeds capacity
  //   s ---(5)---> t
  // demand(t) = +10 (needs 10), but capacity is only 5
  TestNet net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  net.insert_arc(s, t, 5.0);

  std::map<TestNet::Node*, double> demands;
  demands[s] = -10.0;  // wants to produce 10
  demands[t] = 10.0;   // needs 10

  auto result = solve_circulation(net,
    [&](auto* n) { return demands.count(n) ? demands[n] : 0.0; },
    [](auto*) { return 0.0; });

  EXPECT_FALSE(result.feasible);
}

TEST_F(CirculationTest, WithLowerBounds)
{
  // Network with lower bounds on arcs
  //   s ---(cap=10, lower=3)---> t
  // Flow must be at least 3, at most 10
  TestNet net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0);

  std::map<TestNet::Node*, double> demands;
  demands[s] = -5.0;  // produces 5
  demands[t] = 5.0;   // consumes 5

  std::map<TestNet::Arc*, double> lower_bounds;
  lower_bounds[arc] = 3.0;  // minimum flow of 3

  auto result = solve_circulation(net,
    [&](auto* n) { return demands.count(n) ? demands[n] : 0.0; },
    [&](auto* a) { return lower_bounds.count(a) ? lower_bounds[a] : 0.0; });

  EXPECT_TRUE(result.feasible);

  // Flow should be 5 (satisfies demand and >= lower bound of 3)
  ASSERT_TRUE(result.flow.contains(arc));
  EXPECT_GE(result.flow[arc], 3.0);  // At least lower bound
  EXPECT_LE(result.flow[arc], 10.0); // At most capacity
}

TEST_F(CirculationTest, LowerBoundTooHigh)
{
  // Lower bound exceeds what's possible given demands
  //   s ---(cap=10, lower=8)---> t
  // But we only need 5 flow, and lower bound requires 8
  // This should still be feasible if capacity allows
  TestNet net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0);

  std::map<TestNet::Node*, double> demands;
  demands[s] = -5.0;
  demands[t] = 5.0;

  std::map<TestNet::Arc*, double> lower_bounds;
  lower_bounds[arc] = 8.0;  // minimum 8, but only 5 demanded

  auto result = solve_circulation(net,
    [&](auto* n) { return demands.count(n) ? demands[n] : 0.0; },
    [&](auto* a) { return lower_bounds.count(a) ? lower_bounds[a] : 0.0; });

  // This might or might not be feasible depending on exact algorithm
  // Lower bound forces more flow than demand requires
  // With proper circulation, excess flow needs to go somewhere
}

TEST_F(CirculationTest, BalancedNetwork)
{
  // Three nodes in a triangle, balanced demands
  //   a ---> b ---> c ---> a
  // All demands are 0, so any circulation is valid
  TestNet net;
  auto a = net.insert_node();
  auto b = net.insert_node();
  auto c = net.insert_node();

  auto ab = net.insert_arc(a, b, 10.0);
  auto bc = net.insert_arc(b, c, 10.0);
  auto ca = net.insert_arc(c, a, 10.0);

  auto result = solve_circulation(net,
    [](auto*) { return 0.0; },
    [](auto*) { return 0.0; });

  EXPECT_TRUE(result.feasible);

  // With zero demands and zero lower bounds, zero flow is a valid circulation
  EXPECT_DOUBLE_EQ(result.flow[ab], 0.0);
  EXPECT_DOUBLE_EQ(result.flow[bc], 0.0);
  EXPECT_DOUBLE_EQ(result.flow[ca], 0.0);
}

TEST_F(CirculationTest, NetworkUnmodified)
{
  // Verify that the network is not modified after solve_circulation
  TestNet net;
  auto s = net.insert_node();
  auto t = net.insert_node();
  auto arc = net.insert_arc(s, t, 10.0);

  size_t num_nodes_before = net.get_num_nodes();
  size_t num_arcs_before = net.get_num_arcs();
  double cap_before = arc->cap;

  std::map<TestNet::Node*, double> demands;
  demands[s] = -5.0;
  demands[t] = 5.0;

  auto result = solve_circulation(net,
    [&](auto* n) { return demands.count(n) ? demands[n] : 0.0; },
    [](auto*) { return 0.0; });

  // Network should be unchanged
  EXPECT_EQ(net.get_num_nodes(), num_nodes_before);
  EXPECT_EQ(net.get_num_arcs(), num_arcs_before);
  EXPECT_DOUBLE_EQ(arc->cap, cap_before);
  EXPECT_DOUBLE_EQ(arc->flow, 0.0);  // Flow should be reset
}

TEST_F(CirculationTest, MultiplePathsRequired)
{
  // Network where multiple paths are needed to satisfy demand:
  //   s -> b -> t
  //   s -> c -> t
  // (Diamond shape with s as source, t as sink, b and c as intermediate)
  // s produces 10, t consumes 10
  // Each path has capacity 6, so both paths needed
  TestNet net;
  auto s = net.insert_node();
  auto b = net.insert_node();
  auto c = net.insert_node();
  auto t = net.insert_node();

  auto sb = net.insert_arc(s, b, 6.0);
  auto sc = net.insert_arc(s, c, 6.0);
  auto bt = net.insert_arc(b, t, 6.0);
  auto ct = net.insert_arc(c, t, 6.0);

  std::map<TestNet::Node*, double> demands;
  demands[s] = -10.0;  // produces 10
  demands[t] = 10.0;   // consumes 10

  auto result = solve_circulation(net,
    [&](auto* n) { return demands.count(n) ? demands[n] : 0.0; },
    [](auto*) { return 0.0; });

  EXPECT_TRUE(result.feasible);
  EXPECT_DOUBLE_EQ(result.excess_flow, 10.0);

  // Both paths should be used
  double total_to_t = result.flow[bt] + result.flow[ct];
  EXPECT_DOUBLE_EQ(total_to_t, 10.0);

  // Verify flow on all arcs
  double total_from_s = result.flow[sb] + result.flow[sc];
  EXPECT_DOUBLE_EQ(total_from_s, 10.0);
}

TEST_F(CirculationTest, EmptyNetwork)
{
  TestNet net;

  auto result = solve_circulation(net,
    [](auto*) { return 0.0; },
    [](auto*) { return 0.0; });

  EXPECT_TRUE(result.feasible);
}

namespace
{
  template <class F>
  using Plain_Net = Net_Graph<Net_Node<Empty_Class>, Net_Arc<Empty_Class, F>>;

  // Two pairs that do not touch, each one a node that gives an amount and
  // one that needs it: big through an arc, and 1 through an arc of
  // capacity link. Beside them, if idle, an arc of a capacity that stands
  // for one without a bound, that carries nothing
  template <class F>
  bool small_pair_circulates(F big, F link, bool idle)
  {
    Plain_Net<F> net;
    auto p = net.insert_node(), c = net.insert_node(), q = net.insert_node(), d = net.insert_node();
    net.insert_arc(p, c, big);
    net.insert_arc(q, d, link);
    if (idle)
      net.insert_arc(net.insert_node(), net.insert_node(),
                     std::is_floating_point_v<F> ? F(1e18) : std::numeric_limits<F>::max() / 2);
    auto demand = [&] (typename Plain_Net<F>::Node * n)
      {
        return n == p ? -big : n == c ? big : n == q ? F(-1) : n == d ? F(1) : F(0);
      };
    return solve_circulation(net, demand, [] (auto *) { return F(0); }).feasible;
  }

  // A circulation at random, in tenths for a double flow and in units of a
  // tenth for a long long one, the same: some capacities, lower bounds and
  // demands are 1e9 times the others
  struct Tenths_Circulation
  {
    Plain_Net<double> real;
    Plain_Net<long long> exact;
    Array<Plain_Net<double>::Node *> rnodes;
    Array<Plain_Net<long long>::Node *> enodes;
    Array<Plain_Net<double>::Arc *> rarcs;
    Array<Plain_Net<long long>::Arc *> earcs;
    Array<long long> demand, lower;  // in tenths

    explicit Tenths_Circulation(std::mt19937 & rng)
    {
      const int n = std::uniform_int_distribution<int>(2, 7)(rng);
      std::uniform_int_distribution<int> node(0, n - 1), coin(0, 2);
      std::uniform_int_distribution<long long> tenths(1, 40);
      auto amount = [&] { return tenths(rng) * (coin(rng) == 0 ? 1'000'000'000LL : 1LL); };
      for (int i = 0; i < n; ++i)
        {
          rnodes.append(real.insert_node());
          enodes.append(exact.insert_node());
          demand.append(0);
        }
      for (int i = 0, m = std::uniform_int_distribution<int>(0, 2*n)(rng); i < m; ++i)
        if (const int u = node(rng), v = node(rng); u != v)
          {
            const long long cap = amount();
            const long long low = coin(rng) == 0 ? std::uniform_int_distribution<long long>(0, cap)(rng) : 0;
            rarcs.append(real.insert_arc(rnodes(u), rnodes(v), double(cap) / 10));
            earcs.append(exact.insert_arc(enodes(u), enodes(v), cap));
            lower.append(low);
          }
      for (int i = 0, k = std::uniform_int_distribution<int>(1, n)(rng); i < k; ++i)
        {
          const long long d = amount();
          demand(node(rng)) -= d;  // gives it
          demand(node(rng)) += d;  // needs it
        }
    }

    template <class Net, class Nodes, class Arcs>
    bool circulates(Net & net, const Nodes & nodes, const Arcs & arcs, double scale) const
    {
      using F = typename Net::Flow_Type;
      return solve_circulation(net,
        [&] (typename Net::Node * p)
          {
            for (size_t i = 0; i < nodes.size(); ++i)
              if (nodes(i) == p)
                return F(double(demand(i)) / scale);
            return F(0);
          },
        [&] (typename Net::Arc * a)
          {
            for (size_t i = 0; i < arcs.size(); ++i)
              if (arcs(i) == a)
                return F(double(lower(i)) / scale);
            return F(0);
          }).feasible;
    }
  };
}

// A demand of 1 that nothing reaches, beside one of 1e12 that is met: the
// total that flows is within 1e-9 of what the nodes need, and still there
// is no circulation, nor beside an arc of a capacity of 1e18 that carries
// nothing; with an arc to it, there is
TEST_F(CirculationTest, ADemandFarSmallerThanTheOthersCounts)
{
  for (const bool idle : {false, true})
    {
      EXPECT_FALSE(small_pair_circulates(1e12, 0.0, idle)) << "idle " << idle;
      EXPECT_TRUE(small_pair_circulates(1e12, 1.0, idle)) << "idle " << idle;
      EXPECT_FALSE(small_pair_circulates(1'000'000'000'000LL, 0LL, idle)) << "idle " << idle;
      EXPECT_TRUE(small_pair_circulates(1'000'000'000'000LL, 1LL, idle)) << "idle " << idle;
    }
}

// Networks in tenths, with amounts of two scales 1e9 apart and lower
// bounds: a double flow circulates exactly when the same network in units
// of a tenth does
TEST_F(CirculationTest, TheVerdictIsThatOfTheExactNetwork)
{
  size_t feasible = 0, infeasible = 0;
  for (unsigned seed = 0; seed < 3000; ++seed)
    {
      std::mt19937 rng(seed);
      Tenths_Circulation t(rng);
      const bool want = t.circulates(t.exact, t.enodes, t.earcs, 1);
      ASSERT_EQ(t.circulates(t.real, t.rnodes, t.rarcs, 10), want) << "seed " << seed;
      ++(want ? feasible : infeasible);
    }
  EXPECT_GT(feasible, 300u);
  EXPECT_GT(infeasible, 300u);
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

namespace
{
  // The least number of F is no demand of a circulation, nor an adjusted
  // one, and an adjusted one beyond F does not fit: range_error, before
  // anything changes. One above the least is a demand
  template <class F>
  void the_least_circulation_demand_of()
  {
    constexpr F least = std::numeric_limits<F>::min(), most = std::numeric_limits<F>::max();
    using Net = Plain_Net<F>;
    auto zero = [] (auto *) { return F(0); };
    {
      // p gives the least, or one more, and c needs the largest
      for (const F d : {least, F(least + 1)})
        {
          Net net;
          auto p = net.insert_node(), c = net.insert_node();
          auto a = net.insert_arc(p, c, most);
          a->flow = F(3);
          auto demand = [&] (typename Net::Node *n) { return n == p ? d : most; };
          if (d == least)
            {
              EXPECT_THROW((void) solve_circulation(net, demand, zero), std::range_error);
              EXPECT_EQ(a->flow, F(3));
              EXPECT_EQ(a->cap, most);
              EXPECT_EQ(net.get_num_nodes(), 2u);
              continue;
            }
          const auto r = solve_circulation(net, demand, zero);
          EXPECT_TRUE(r.feasible);
          EXPECT_EQ(r.flow.find(a), most);
        }
    }
    // an arc into p of a lower bound of 1 makes its adjusted demand the
    // least, of 2, one beyond F; an arc out of c of a lower bound of 1
    // makes its adjusted demand one beyond the largest
    for (const F lb : {F(1), F(2)})
      {
        Net net;
        auto p = net.insert_node(), c = net.insert_node();
        net.insert_arc(p, c, most);
        net.insert_arc(c, p, F(5));
        auto demand = [&] (typename Net::Node *n) { return n == p ? F(least + 1) : n == c ? most : F(0); };
        auto lower = [&] (typename Net::Arc *e) { return net.get_src_node(e) == c ? lb : F(0); };
        EXPECT_THROW((void) solve_circulation(net, demand, lower), std::range_error) << +lb;

        Net up;
        auto u = up.insert_node(), v = up.insert_node();
        up.insert_arc(u, v, F(5));
        auto demand_up = [&] (typename Net::Node *n) { return n == u ? most : n == v ? F(-most) : F(0); };
        auto lower_up = [&] (typename Net::Arc *) { return lb; };
        EXPECT_THROW((void) solve_circulation(up, demand_up, lower_up), std::range_error) << +lb;
      }
    // the least itself is no demand, also when an arc out of its node,
    // of a lower bound of 1, adjusts it to one above the least
    {
      Net net;
      auto p = net.insert_node(), c = net.insert_node();
      net.insert_arc(p, c, most);
      auto demand = [&] (typename Net::Node *n) { return n == p ? least : most; };
      auto lower = [] (typename Net::Arc *) { return F(1); };
      EXPECT_THROW((void) solve_circulation(net, demand, lower), std::range_error);
    }
  }
}

// The least number of a signed integer type is no demand of a
// circulation, nor one adjusted by the lower bounds: their negations do
// not fit. An adjusted one beyond the type does not fit either.
// solve_circulation() refuses them with range_error before anything
// changes; one above the least is a demand. In a short, the negation went
// through an int, and came back as SHRT_MIN
TEST_F(CirculationTest, TheLeastIntegerIsNoDemand)
{
  the_least_circulation_demand_of<int>();
  the_least_circulation_demand_of<short>();
  the_least_circulation_demand_of<long long>();
}

// Without bounds in order there is no circulation, and the demands are
// not read: a lower bound of 6 on an arc of capacity 5 reads none, and
// one that is the least number of the type does not throw
TEST_F(CirculationTest, BoundsOutOfOrderReadNoDemand)
{
  Plain_Net<int> net;
  auto u = net.insert_node(), v = net.insert_node();
  net.insert_arc(u, v, 5);
  size_t reads = 0;
  const auto r = solve_circulation(net,
    [&] (Plain_Net<int>::Node *) { ++reads; return std::numeric_limits<int>::min(); },
    [] (Plain_Net<int>::Arc *) { return 6; });
  EXPECT_FALSE(r.feasible);
  EXPECT_EQ(reads, 0u);
}

// The demand adjusted by the lower bounds does not hang on the order of
// the arcs: a demand of SHRT_MAX - 50 beside an arc of bound 100 that
// leaves its node and one that enters it threw if the one that leaves
// came first; in both orders there is no circulation. Bounds that leave a
// node and add up beyond the type throw
TEST_F(CirculationTest, TheAdjustedDemandDoesNotHangOnTheOrderOfTheArcs)
{
  using Net = Plain_Net<short>;
  const short most = std::numeric_limits<short>::max();
  for (const bool leaving_first : {false, true})
    {
      Net net;
      auto v = net.insert_node(), w = net.insert_node(), x = net.insert_node();
      if (leaving_first)
        {
          net.insert_arc(v, w, 100);
          net.insert_arc(w, v, 100);
        }
      else
        {
          net.insert_arc(w, v, 100);
          net.insert_arc(v, w, 100);
        }
      const auto r = solve_circulation(net,
        [&] (Net::Node * p) -> short { return p == v ? most - 50 : p == x ? -(most - 50) : 0; },
        [] (Net::Arc *) -> short { return 100; });
      EXPECT_FALSE(r.feasible) << leaving_first;
    }
  Net net;
  auto v = net.insert_node(), w = net.insert_node(), x = net.insert_node();
  net.insert_arc(v, w, 20000);
  net.insert_arc(v, x, 20000);
  EXPECT_THROW(solve_circulation(net, [] (Net::Node *) -> short { return 0; },
                                 [] (Net::Arc *) -> short { return 20000; }),
               std::range_error);
}

// Lower bounds that balance but for rounding are a circulation: through
// two arcs u -> v of bounds 0.1 and 0.2, and one v -> u of 0.3, each of
// them full, the adjusted demands, about 5.6e-17, are within the rounding
// of the bounds of their nodes, and go to 0; within that of the demands
// alone, of 0, they stayed, and nothing could carry them
TEST_F(CirculationTest, LowerBoundsThatBalanceButForRoundingAreACirculation)
{
  Plain_Net<double> net;
  auto u = net.insert_node(), v = net.insert_node();
  net.insert_arc(u, v, 0.1);
  net.insert_arc(u, v, 0.2);
  net.insert_arc(v, u, 0.3);
  const auto r = solve_circulation(net, [] (Plain_Net<double>::Node *) { return 0.0; },
                                   [] (Plain_Net<double>::Arc * a) { return a->cap; });
  EXPECT_TRUE(r.feasible);
}

// Each lower bound is read once, with the arcs: a functor that gives 1
// the first time and 0 after was read three times for one arc, and the
// flow of 1 that it got, which the demands of 0 of its nodes do not
// balance, was taken for a circulation
TEST_F(CirculationTest, EachLowerBoundIsReadOnce)
{
  Plain_Net<int> net;
  auto u = net.insert_node(), v = net.insert_node();
  net.insert_arc(u, v, 1);
  size_t reads = 0;
  const auto r = solve_circulation(net, [] (Plain_Net<int>::Node *) { return 0; },
                                   [&] (Plain_Net<int>::Arc *) { return ++reads == 1 ? 1 : 0; });
  EXPECT_EQ(reads, 1u);
  EXPECT_FALSE(r.feasible);
}

namespace
{
  /// A network of the user whose Node_Arc_Iterator is its own: a facade
  /// of that of the network, with what the library reads of it, but
  /// without an Item_Type.
  class Net_With_Its_Own_Arc_Iterator : public Plain_Net<int>
  {
  public:
    /// The arcs of a node, through the iterator of the network
    class Node_Arc_Iterator
    {
      Plain_Net<int>::Node_Arc_Iterator it;  ///< The iterator of the network

    public:
      /// An iterator over the arcs of `p`
      explicit Node_Arc_Iterator(Node * p) : it(p) {}

      /// Whether there is a current arc
      bool has_curr() const { return it.has_curr(); }

      /// The current arc
      Arc * get_curr() const { return it.get_curr(); }

      /// The current arc, which there is
      Arc * get_curr_ne() const noexcept { return it.get_curr_ne(); }

      /// Moves to the next arc
      void next_ne() noexcept { it.next_ne(); }
    };
  };
}

// solve_circulation() reads the arcs of the super nodes with the
// Node_Arc_Iterator of the network: through Out_Iterator and In_Iterator,
// which need its Item_Type, a network of the user with an iterator of its
// own did not compile
TEST_F(CirculationTest, ANetWithAnArcIteratorOfItsOwnCirculates)
{
  using Net = Net_With_Its_Own_Arc_Iterator;
  Net net;
  auto p = net.insert_node(), c = net.insert_node();
  net.insert_arc(p, c, 1);
  const auto r = solve_circulation(net, [&] (Net::Node * n) { return n == p ? -1 : 1; },
                                   [] (Net::Arc *) { return 0; });
  EXPECT_TRUE(r.feasible);
}

namespace
{
  /// A floating network of the user that hides the tolerance of its nodes,
  /// which FlowNetwork does not ask for.
  class Net_Without_A_Public_Tolerance : public Plain_Net<double>
  {
    using Plain_Net<double>::node_tolerance;
  };

  /// The maximum flow of Net_Without_A_Public_Tolerance, as that of the
  /// network that it hides its tolerance from.
  template <class N>
  struct Flow_Of_The_Base
  {
    /// The value of a maximum flow of `net`
    double operator()(N & net) const
    {
      return Dinic_Maximum_Flow<Plain_Net<double>>{}(net);
    }
  };
}

// A circulation asks of the network no more than FlowNetwork, with a
// maximum flow of the user: through Net::node_tolerance(), one that hid it
// did not compile
TEST_F(CirculationTest, ANetWithoutAPublicToleranceCirculates)
{
  using Net = Net_Without_A_Public_Tolerance;
  static_assert(FlowNetwork<Net>);
  Net net;
  auto p = net.insert_node(), c = net.insert_node();
  auto a = net.insert_arc(p, c, 2.0);
  auto demand = [&] (Net::Node * n) { return n == p ? -2.0 : 2.0; };
  auto lower = [] (Net::Arc *) { return 0.0; };
  const auto r = solve_circulation<Net, decltype(demand), decltype(lower), Flow_Of_The_Base>(net, demand, lower);
  EXPECT_TRUE(r.feasible);
  EXPECT_EQ(r.flow.find(a), 2.0);
}

// A flow of bool circulates: GCC does not let the builtins that check a
// sum take a bool, and a circulation of one did not compile
TEST_F(CirculationTest, ABoolFlowCirculates)
{
  Plain_Net<bool> net;
  auto u = net.insert_node(), v = net.insert_node();
  auto uv = net.insert_arc(u, v, true);
  auto vu = net.insert_arc(v, u, true);
  const auto r = solve_circulation(net, [] (Plain_Net<bool>::Node *) { return false; },
                                   [] (Plain_Net<bool>::Arc *) { return false; });
  EXPECT_TRUE(r.feasible);
  EXPECT_FALSE(r.flow.find(uv));
  EXPECT_FALSE(r.flow.find(vu));
}

// The bounds that leave a node, and those that enter it, subtract as the
// numbers they add up, in whatever order the arcs are: bounds of 1e9 into
// a and out of it, beside one of 1e-5 from a to c, left a with a demand of
// 1.0013580322265625e-05, which the 1e-5 that c gives back did not
// balance, and that circulation was lost
TEST_F(CirculationTest, BoundsOfFarApartSizesSubtractAsTheyAre)
{
  using Net = Plain_Net<double>;
  struct Bounded { size_t src, tgt; double cap, lower; };
  const Array<Bounded> arcs = {{0, 1, 1e9, 1e9}, {1, 0, 1e9, 1e9}, {0, 2, 1e-5, 1e-5}, {2, 0, 1e-5, 0}};
  Array<size_t> order = {0, 1, 2, 3};
  size_t orders = 0;
  do
    {
      Net net;
      Net::Node * nodes[3] = {net.insert_node(), net.insert_node(), net.insert_node()};
      DynMapTree<Net::Arc *, double> lower;
      Net::Arc * inserted[4];
      for (size_t i : order)
        {
          inserted[i] = net.insert_arc(nodes[arcs(i).src], nodes[arcs(i).tgt], arcs(i).cap);
          lower[inserted[i]] = arcs(i).lower;
        }
      const auto r = solve_circulation(net, [] (Net::Node *) { return 0.0; },
                                       [&] (Net::Arc * a) { return lower[a]; });
      ASSERT_TRUE(r.feasible) << "order " << orders;
      for (size_t i = 0; i < 4; ++i)
        EXPECT_EQ(r.flow.find(inserted[i]), arcs(i).cap) << "order " << orders << ", arc " << i;
      ++orders;
    }
  while (next_permutation(order, Aleph::less<size_t>(), false));
  EXPECT_EQ(orders, 24u);
}

// A demand that cancels the large part of the bounds of its node keeps
// the small part, in whatever order the arcs are: a bound of 1e9 between
// u and v, which leaves u or enters it, with the demands of u and v that
// it meets, beside one of 1e-5 between u and w, either way, and an arc
// back of capacity 1e-5. The demand of u went in after what the roundings
// of its bounds took, and lost it: u needed 1.0013580322265625e-05, which
// the 1e-5 of w did not balance, and that circulation was lost
TEST_F(CirculationTest, ADemandThatCancelsTheBoundsKeepsTheirSmallPart)
{
  using Net = Plain_Net<double>;
  constexpr double big = 1e9, small = 1e-5;
  for (const bool big_leaves_u : {true, false})
    for (const bool small_leaves_u : {true, false})
      {
        Array<size_t> order = {0, 1, 2};
        size_t orders = 0;
        do
          {
            Net net;
            auto u = net.insert_node(), v = net.insert_node(), w = net.insert_node();
            DynMapTree<Net::Arc *, double> lower;
            Net::Arc * arcs[3];
            for (size_t i : order)
              if (i == 0)
                lower[arcs[0] = big_leaves_u ? net.insert_arc(u, v, big) : net.insert_arc(v, u, big)] = big;
              else if (i == 1)
                lower[arcs[1] = small_leaves_u ? net.insert_arc(u, w, small) : net.insert_arc(w, u, small)] = small;
              else
                lower[arcs[2] = small_leaves_u ? net.insert_arc(w, u, small) : net.insert_arc(u, w, small)] = 0.0;
            const double d = big_leaves_u ? big : -big;  // what v receives
            const auto r = solve_circulation(net, [&] (Net::Node * n) { return n == u ? -d : n == v ? d : 0.0; },
                                             [&] (Net::Arc * a) { return lower[a]; });
            ASSERT_TRUE(r.feasible) << big_leaves_u << small_leaves_u << ", order " << orders;
            EXPECT_EQ(r.flow.find(arcs[0]), big) << big_leaves_u << small_leaves_u << ", order " << orders;
            EXPECT_EQ(r.flow.find(arcs[1]), small) << big_leaves_u << small_leaves_u << ", order " << orders;
            EXPECT_EQ(r.flow.find(arcs[2]), small) << big_leaves_u << small_leaves_u << ", order " << orders;
            ++orders;
          }
        while (next_permutation(order, Aleph::less<size_t>(), false));
        EXPECT_EQ(orders, 6u);
      }
}

// A floating sum of lower bounds beyond the type, as of two of 0.75
// DBL_MAX that leave a node, or a demand that the bounds adjust beyond it,
// throws range_error, as an integer one does, before anything changes;
// they were no circulation. An infinite bound is not a sum beyond the type
TEST_F(CirculationTest, FloatingSumsBeyondTheTypeThrow)
{
  using Net = Plain_Net<double>;
  const double large = 0.75 * std::numeric_limits<double>::max();
  for (const bool two_bounds : {true, false})
    {
      Net net;
      auto u = net.insert_node(), v = net.insert_node();
      net.insert_arc(u, v, large);
      if (two_bounds)
        net.insert_arc(u, v, large);
      const double d = two_bounds ? 0.0 : large;
      EXPECT_THROW(solve_circulation(net, [&] (Net::Node * n) { return n == u ? d : -d; },
                                     [] (Net::Arc * a) { return a->cap; }),
                   std::range_error) << two_bounds;
      EXPECT_EQ(net.get_num_nodes(), 2u);
      for (Arc_Iterator<Net> it(net); it.has_curr(); it.next_ne())
        EXPECT_EQ(it.get_curr_ne()->flow, 0.0);
    }

  constexpr double inf = std::numeric_limits<double>::infinity();
  Net net;
  auto u = net.insert_node(), v = net.insert_node();
  net.insert_arc(u, v, inf);
  net.insert_arc(u, v, 1.0);
  EXPECT_NO_THROW(solve_circulation(net, [] (Net::Node *) { return 0.0; },
                                    [] (Net::Arc * a) { return a->cap; }));
}

namespace
{
  /// An arc between two nodes, v and w: whether it leaves v, and its lower
  /// bound, which is its capacity too
  struct Full_Arc
  {
    bool leaves;   ///< whether it goes from v to w, or from w to v
    double bound;  ///< its lower bound, and its capacity
  };

  /// What solve_circulation() says of a node v that needs d and a node w
  /// that gives it, with those arcs in every order and one without a bound
  /// from w to v, of capacity DBL_MAX: each answer, once
  std::string answers_in_any_order(const double d, const Array<Full_Arc> & arcs)
  {
    using Net = Plain_Net<double>;
    Array<size_t> order;
    for (size_t i = 0; i < arcs.size(); ++i)
      order.append(i);
    DynMapTree<std::string, size_t> answers;
    do
      {
        Net net;
        auto v = net.insert_node(), w = net.insert_node();
        DynMapTree<Net::Arc *, double> lower;
        for (const size_t i : order)
          lower[arcs(i).leaves ? net.insert_arc(v, w, arcs(i).bound) : net.insert_arc(w, v, arcs(i).bound)] = arcs(i).bound;
        lower[net.insert_arc(w, v, std::numeric_limits<double>::max())] = 0;
        std::string answer = "range_error";
        try
          {
            answer = solve_circulation(net, [&] (Net::Node * p) { return p == v ? d : -d; },
                                       [&] (Net::Arc * a) { return lower[a]; }).feasible ? "yes" : "no";
          }
        catch (const std::range_error &)
          {
            // it is the answer
          }
        ++answers[answer];
      }
    while (next_permutation(order, Aleph::less<size_t>(), false));
    std::string text;
    answers.for_each([&] (const auto & p) { text += p.first + ' '; });
    return text;
  }
}

// Whether a floating sum fits in the type is told when it is whole, with
// what its roundings took, in whatever order the arcs are. A demand and
// three bounds that add up to DBL_MAX and 0.375 of its ulp, which rounds
// to it, or a demand and two bounds that add up to DBL_MAX itself, threw,
// as the first sum of the demand did not fit. A demand and four bounds
// that add up to 2^1024 but for a quarter of an ulp of DBL_MAX, which
// rounds to 2^1024, were no circulation, without an error. And bounds of
// DBL_MAX and three quarters of its ulp, in three parts, which leave a
// node, threw only if the large one was not the first
TEST_F(CirculationTest, AFloatingSumIsJudgedWhenItIsWhole)
{
  constexpr double most = std::numeric_limits<double>::max(), quarter = 0x1p969;  // of an ulp of most
  EXPECT_EQ(answers_in_any_order(0x1.dffffffffffffp+1023, {{true, 0x1.0000000000001p+1020},
                                                           {true, 0x1.0000000000001p+1021}, {false, 0x1p+1021}}), "yes ");
  EXPECT_EQ(answers_in_any_order(0x1.ffffffffffffbp+1022, {{true, 0x1p+1023}, {true, 0x1.8p+971}}), "yes ");
  EXPECT_EQ(answers_in_any_order(0x1p+1023 - 0x1p+971, {{true, 0x1p+1023}, {true, quarter}, {true, quarter}, {true, quarter}}),
            "range_error ");
  EXPECT_EQ(answers_in_any_order(0, {{true, most}, {true, quarter}, {true, quarter}, {true, quarter}}), "range_error ");
  EXPECT_EQ(answers_in_any_order(0, {{true, most}, {true, quarter}, {false, most}}), "yes ");
}

namespace
{
  /// What solve_circulation() says of a node with an arc to or from each of
  /// as many others, in every order: each answer, once. The bounds of the
  /// arcs in `out` leave it, and those of `in` enter it; each other node
  /// takes, or gives, what its arc has to carry, and the node needs d, the
  /// difference of the two sums: the bounds are the circulation, if they fit
  template <class F>
  std::string answers_of_a_hub(const F d, const Array<F> & out, const Array<F> & in)
  {
    using Net = Net_Graph<Net_Node<F>, Net_Arc<Empty_Class, F>>; // the info of a node is its demand
    Array<size_t> order;
    for (size_t i = 0; i < out.size() + in.size(); ++i)
      order.append(i);
    DynMapTree<std::string, size_t> answers;
    do
      {
        Net net;
        auto hub = net.insert_node(d);
        for (const size_t i : order)
          if (i < out.size())
            net.insert_arc(hub, net.insert_node(out(i)), out(i));
          else
            net.insert_arc(net.insert_node(F(-in(i - out.size()))), hub, in(i - out.size()));
        std::string answer = "range_error";
        try
          {
            answer = solve_circulation(net, [] (typename Net::Node * p) { return p->get_info(); },
                                       [] (typename Net::Arc * a) { return a->cap; }).feasible ? "yes" : "no";
          }
        catch (const std::range_error &)
          {
            // it is the answer
          }
        ++answers[answer];
      }
    while (next_permutation(order, Aleph::less<size_t>(), false));
    std::string text;
    answers.for_each([&] (const auto & p) { text += p.first + ' '; });
    return text;
  }

  /// The bounds of a side that add up to the largest number of F fit, and
  /// those that go beyond it, by the least or by far, do not
  template <class F>
  void expect_each_side_judged_apart(const F half)
  {
    constexpr F most = std::numeric_limits<F>::max(); // less than twice half
    const F rest = most - half;
    EXPECT_EQ(answers_of_a_hub<F>(rest, {half}, {half, rest}), "yes ");
    EXPECT_EQ(answers_of_a_hub<F>(-rest, {half, rest}, {half}), "yes ");
    EXPECT_EQ(answers_of_a_hub<F>(half, {half}, {half, half}), "range_error ");
    EXPECT_EQ(answers_of_a_hub<F>(-half, {half, half}, {half}), "range_error ");
    EXPECT_EQ(answers_of_a_hub<F>(0, {most, most, most}, {most, most, most}), "range_error ");
  }

  /// The same, where only what the roundings took says that the bounds of a
  /// side go beyond the type: a quarter of an ulp of its largest number, by
  /// itself, rounds to it, and three of them do not
  template <class F>
  void expect_what_the_roundings_took_judged()
  {
    using Limits = std::numeric_limits<F>;
    constexpr F most = Limits::max();
    const F quarter = std::ldexp(F(1), Limits::max_exponent - Limits::digits - 2);
    EXPECT_EQ(answers_of_a_hub<F>(quarter, {most}, {most, quarter}), "yes ");
    EXPECT_EQ(answers_of_a_hub<F>(-quarter, {most, quarter}, {most}), "yes ");
    EXPECT_EQ(answers_of_a_hub<F>(3 * quarter, {most}, {most, quarter, quarter, quarter}), "range_error ");
    EXPECT_EQ(answers_of_a_hub<F>(-3 * quarter, {most, quarter, quarter, quarter}, {most}), "range_error ");
  }
}

// The bounds that leave a node, and those that enter it, have to fit in the
// type each by themselves, also if the demand that they adjust does: the
// network adds up the flows of each side of a node
TEST_F(CirculationTest, TheBoundsOfEachSideAreJudgedApart)
{
  expect_each_side_judged_apart<int>(1 << 30);
  expect_each_side_judged_apart<long long>(1LL << 62);
  expect_each_side_judged_apart<double>(0x1p+1023);
  expect_each_side_judged_apart<long double>(std::ldexp(1.0L, std::numeric_limits<long double>::max_exponent - 1));
  expect_what_the_roundings_took_judged<double>();
  expect_what_the_roundings_took_judged<long double>();
}

// The flow of an arc is within its bounds, also as it rounds: through one of
// capacity 0.9 and lower bound 0.3 it was 0.9000000000000001, which no arc of
// that capacity takes
TEST_F(CirculationTest, AFlowOfTenthsIsWithinItsBounds)
{
  using Net = Plain_Net<double>;
  for (int cap = 1; cap <= 30; ++cap)
    for (int lower = 0; lower <= cap; ++lower)
      {
        const double most = cap / 10.0, least = lower / 10.0;
        Net net;
        auto u = net.insert_node(), v = net.insert_node();
        auto arc = net.insert_arc(u, v, most);
        const auto r = solve_circulation(net, [&] (Net::Node * p) { return p == u ? -most : most; },
                                         [&] (Net::Arc *) { return least; });
        ASSERT_TRUE(r.feasible) << cap << " tenths, " << lower << " at least";
        EXPECT_LE(r.flow.find(arc), most) << cap << " tenths, " << lower << " at least";
        EXPECT_GE(r.flow.find(arc), least) << cap << " tenths, " << lower << " at least";
        EXPECT_NEAR(r.flow.find(arc), most, 1e-15) << cap << " tenths, " << lower << " at least";
      }
}

// A node that gives without end, and no one that needs it, is no
// circulation: the infinite total was the same as one of 0
TEST_F(CirculationTest, AnInfiniteSupplyAloneIsNoCirculation)
{
  constexpr double inf = std::numeric_limits<double>::infinity();
  for (const double d : {inf, -inf})
    {
      Plain_Net<double> net;
      auto u = net.insert_node(), v = net.insert_node();
      net.insert_arc(u, v, 1.0);
      EXPECT_FALSE(solve_circulation(net, [&] (Plain_Net<double>::Node * p) { return p == u ? d : 0.0; },
                                     [] (Plain_Net<double>::Arc *) { return 0.0; }).feasible) << d;
    }
}

// The least numbers of the type, below the normal ones, circulate as any
// other, as demands and as lower bounds, also beside nodes whose bounds add
// up beyond the type: only the sums of these are of numbers made smaller
TEST_F(CirculationTest, TheLeastNumbersCirculate)
{
  using Net = Plain_Net<double>;
  constexpr double least = std::numeric_limits<double>::denorm_min(), most = std::numeric_limits<double>::max();
  for (const bool linked : {true, false})
    for (const bool beside : {false, true})
      {
        SCOPED_TRACE(testing::Message() << linked << beside);
        // Two nodes with an arc full of flow from each one to the other
        auto two_full_arcs = [&] (Net & net)
          {
            if (not beside)
              return;
            auto p = net.insert_node(), q = net.insert_node();
            net.insert_arc(p, q, most);
            net.insert_arc(q, p, most);
          };

        Net net;
        auto u = net.insert_node(), v = net.insert_node(), w = net.insert_node();
        two_full_arcs(net);
        Net::Arc * to_v = linked ? net.insert_arc(u, v, 1.0) : nullptr;
        net.insert_arc(u, w, 1.0);
        const auto r = solve_circulation(net, [&] (Net::Node * p)
                                         { return p == u ? -9 * least : p == v ? least : p == w ? 8 * least : 0; },
                                         [&] (Net::Arc * a) { return a->cap == most ? most : 0; });
        EXPECT_EQ(r.feasible, linked);
        if (linked)
          {
            EXPECT_EQ(r.flow.find(to_v), least);
          }

        // The flow of a lower bound needs a way back
        Net bounded;
        u = bounded.insert_node(), v = bounded.insert_node();
        two_full_arcs(bounded);
        Net::Arc * to = bounded.insert_arc(u, v, 1.0);
        Net::Arc * back = linked ? bounded.insert_arc(v, u, 1.0) : nullptr;
        const auto b = solve_circulation(bounded, [] (Net::Node *) { return 0.0; },
                                         [&] (Net::Arc * a) { return a->cap == most ? most : a == to ? least : 0; });
        EXPECT_EQ(b.feasible, linked);
        if (linked)
          {
            EXPECT_EQ(b.flow.find(to), least);
            EXPECT_EQ(b.flow.find(back), least);
          }
      }
}

// What some nodes need, in all, and what others give are not the same if
// they differ in a number of times the type: in a short, needs of 32767,
// 32767 and 2 were 0, and a circulation, though nobody gives. If they are
// the same, that flow does not fit, and it throws before anything changes,
// where the one of a wider type circulates
TEST_F(CirculationTest, TotalsBeyondTheTypeAreNotOthers)
{
  auto circulates = [] (const Array<short> & demands)
    {
      Plain_Net<short> net;
      DynMapTree<Plain_Net<short>::Node *, short> demand;
      for (const short d : demands)
        demand[net.insert_node()] = d;
      return solve_circulation(net, [&] (Plain_Net<short>::Node * p) { return demand[p]; },
                               [] (Plain_Net<short>::Arc *) -> short { return 0; }).feasible;
    };
  EXPECT_FALSE(circulates({32767, 32767, 2}));
  EXPECT_FALSE(circulates({32767, -32767, -32767, -2}));
  EXPECT_FALSE(circulates({32767, 32767, 2, -32767, -32767, -1}));
  EXPECT_THROW((void) circulates({32767, 32767, 2, -32767, -32767, -2}), std::range_error);

  auto two_pairs = [] <typename F> (const F each)
    {
      Plain_Net<F> net;
      DynMapTree<typename Plain_Net<F>::Node *, F> demand;
      for (int i = 0; i < 2; ++i)
        {
          auto gives = net.insert_node(), needs = net.insert_node();
          net.insert_arc(gives, needs, each)->flow = F(1);
          demand[gives] = -each;
          demand[needs] = each;
        }
      try
        {
          return solve_circulation(net, [&] (typename Plain_Net<F>::Node * p) { return demand[p]; },
                                   [] (typename Plain_Net<F>::Arc *) { return F(0); }).feasible;
        }
      catch (const std::range_error &)
        {
          EXPECT_EQ(net.get_num_nodes(), 4u);
          for (Arc_Iterator<Plain_Net<F>> it(net); it.has_curr(); it.next_ne())
            EXPECT_EQ(it.get_curr_ne()->flow, F(1));
          throw;
        }
    };
  EXPECT_THROW((void) two_pairs(1'500'000'000), std::range_error);
  EXPECT_TRUE(two_pairs(1'500'000'000LL));
  EXPECT_TRUE(two_pairs(1'000'000'000));
  EXPECT_THROW((void) two_pairs(0.75 * std::numeric_limits<double>::max()), std::range_error);
  EXPECT_TRUE(two_pairs(0.5 * std::numeric_limits<double>::max()));
}

// The cookies of the nodes are those of the user when a circulation ends,
// also when it throws, and while it reads the demands: the sums of the
// lower bounds of each node use them for a while, without code of the
// user between
TEST_F(CirculationTest, TheCookiesOfTheNodesStayTheirs)
{
  using Net = Plain_Net<short>;
  for (const bool fits : {true, false})
    {
      Net net;
      Array<Net::Node *> nodes;
      int marks[3];
      for (int i = 0; i < 3; ++i)
        {
          nodes.append(net.insert_node());
          NODE_COOKIE(nodes(i)) = &marks[i];
        }
      const short bound = fits ? 10 : 20000;
      net.insert_arc(nodes(0), nodes(1), bound);
      net.insert_arc(nodes(0), nodes(2), bound);
      net.insert_arc(nodes(1), nodes(0), bound);
      net.insert_arc(nodes(2), nodes(0), bound);
      size_t seen = 0, theirs = 0;
      auto demand = [&] (Net::Node * p)
        {
          ++seen;
          for (int i = 0; i < 3; ++i)
            if (p == nodes(i) and NODE_COOKIE(p) == &marks[i])
              ++theirs;
          return short(0);
        };
      auto lower = [] (Net::Arc * a) { return a->cap; };
      if (fits)
        EXPECT_TRUE(solve_circulation(net, demand, lower).feasible);
      else
        EXPECT_THROW(solve_circulation(net, demand, lower), std::range_error);
      EXPECT_EQ(theirs, seen) << fits;
      for (int i = 0; i < 3; ++i)
        EXPECT_EQ(NODE_COOKIE(nodes(i)), &marks[i]) << fits << ' ' << i;
    }
}

// An infinite demand is no residue of rounding: within an epsilon of its
// own infinite scale, it went to 0, and an infinite supply and demand
// over an arc of capacity 5 were a circulation. There is none, nor
// through an arc of an infinite capacity, nor against a finite supply
TEST_F(CirculationTest, AnInfiniteDemandIsNoResidue)
{
  constexpr double inf = std::numeric_limits<double>::infinity();
  for (const double cap : {5.0, inf})
    for (const double give : {inf, 5.0})
      {
        Plain_Net<double> net;
        auto p = net.insert_node(), c = net.insert_node();
        net.insert_arc(p, c, cap);
        const auto r = solve_circulation(net,
          [&] (Plain_Net<double>::Node *n) { return n == p ? -give : inf; },
          [] (auto *) { return 0.0; });
        EXPECT_FALSE(r.feasible) << cap << ' ' << give;
      }
}

// The tolerance of the network, of its largest flow, about 22 with one of
// 1e14, forgives at most a thousandth of the capacity of an arc: a node
// that needs 1, which nothing reaches, beside a flow of 1e14, does not get
// it, nor do 5000 that need 21 beside 5000 that give it, without arcs,
// which it took as met
TEST_F(CirculationTest, TheNetworkForgivesAThousandthOfAnArcAtMost)
{
  constexpr double large = 1e14;
  auto zero = [] (auto *) { return 0.0; };
  {
    Plain_Net<double> net;
    auto u = net.insert_node(), v = net.insert_node(), alone = net.insert_node();
    net.insert_arc(u, v, large);
    const auto r = solve_circulation(net, [&] (Plain_Net<double>::Node *p)
      {
        return p == u ? -large - 1 : p == alone ? 1.0 : large;
      }, zero);
    EXPECT_FALSE(r.feasible);
  }
  {
    Plain_Net<double> net;
    DynMapTree<Plain_Net<double>::Node *, double> demand;
    auto u = net.insert_node(), v = net.insert_node();
    net.insert_arc(u, v, large);
    demand[u] = -large;
    demand[v] = large;
    for (int i = 0; i < 5000; ++i)
      {
        demand[net.insert_node()] = 21.0;
        demand[net.insert_node()] = -21.0;
      }
    const auto r = solve_circulation(net, [&] (Plain_Net<double>::Node *p) { return demand.find(p); }, zero);
    EXPECT_FALSE(r.feasible);
  }
}

// The tolerance of a node, 1e-9 of its flows, forgives the rounding of
// many paths, beyond that of the network: a node that gives 1024 to b,
// in the first phase of Dinic, and then, two arcs farther, to t through
// 3000 arcs of 1.49 ulps of 1024, each of which comes out an ulp in the
// flow of its arc from the super-source, which ends 1470 ulps short,
// beyond the 1000 of the network
TEST_F(CirculationTest, TheToleranceOfANodeForgivesTheRoundingOfManyPaths)
{
  constexpr int paths = 3000;
  const double d = 1.49 * std::ldexp(1.0, -42);  // an ulp of 1024 is 2^-42
  double small = 0;
  for (int i = 0; i < paths; ++i)
    small += d;
  Plain_Net<double> net;
  auto s = net.insert_node(), b = net.insert_node(), w = net.insert_node(), t = net.insert_node();
  net.insert_arc(s, b, 2048.0);
  net.insert_arc(s, w, 1.0);
  for (int i = 0; i < paths; ++i)
    net.insert_arc(w, t, d);
  const auto r = solve_circulation(net, [&] (Plain_Net<double>::Node *p)
    {
      return p == s ? -(1024.0 + small) : p == b ? 1024.0 : p == t ? small : 0.0;
    }, [] (auto *) { return 0.0; });
  EXPECT_TRUE(r.feasible);
}
