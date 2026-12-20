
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
 * @file cookie_guard_test.cc
 * @brief Tests for Cookie Guard
 */
#include <gtest/gtest.h>
#include <cstdint>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <cookie_guard.H>
#include <tpl_array.H>
#include <tpl_graph.H>
#include "graph_harness.H"

using namespace Aleph;

using Graph = List_Graph<Graph_Node<int>, Graph_Arc<int>>;
using Node = Graph::Node;
using Arc = Graph::Arc;

class CookieGuardTest : public testing::Test
{
protected:
  Graph g;
  Node *n1, *n2, *n3;
  Arc *a1, *a2;

  void SetUp() override
  {
    n1 = g.insert_node(1);
    n2 = g.insert_node(2);
    n3 = g.insert_node(3);
    a1 = g.insert_arc(n1, n2, 10);
    a2 = g.insert_arc(n2, n3, 20);
  }

  bool all_node_cookies_null()
  {
    for (auto it = g.get_node_it(); it.has_curr(); it.next_ne())
      if (NODE_COOKIE(it.get_curr()) != nullptr)
        return false;
    return true;
  }

  bool all_arc_cookies_null()
  {
    for (auto it = g.get_arc_it(); it.has_curr(); it.next_ne())
      if (ARC_COOKIE(it.get_curr()) != nullptr)
        return false;
    return true;
  }
};

// =============================================================================
// Cookie_Guard Tests
// =============================================================================

TEST_F(CookieGuardTest, BasicCleanup)
{
  // Set some cookies
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);
  NODE_COOKIE(n2) = reinterpret_cast<void*>(0x2);
  ARC_COOKIE(a1) = reinterpret_cast<void*>(0x3);

  EXPECT_FALSE(all_node_cookies_null());
  EXPECT_FALSE(all_arc_cookies_null());

  {
    Cookie_Guard<Graph> guard(g);
    // Cookies should still be set inside the block
    EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0x1));
  }

  // After guard destructor, all cookies should be null
  EXPECT_TRUE(all_node_cookies_null());
  EXPECT_TRUE(all_arc_cookies_null());
}

TEST_F(CookieGuardTest, SelectiveCleanup)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);
  ARC_COOKIE(a1) = reinterpret_cast<void*>(0x2);

  {
    Cookie_Guard<Graph> guard(g, true, false);  // only clear nodes
  }

  EXPECT_TRUE(all_node_cookies_null());
  EXPECT_FALSE(all_arc_cookies_null());  // arcs should still have cookies
  EXPECT_EQ(ARC_COOKIE(a1), reinterpret_cast<void*>(0x2));
}

TEST_F(CookieGuardTest, Release)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);

  {
    Cookie_Guard<Graph> guard(g);
    guard.release();  // Don't clean on destruction
  }

  EXPECT_FALSE(all_node_cookies_null());
  EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0x1));
}

TEST_F(CookieGuardTest, ClearNow)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);

  Cookie_Guard<Graph> guard(g);
  EXPECT_FALSE(all_node_cookies_null());
  
  guard.clear_now();
  EXPECT_TRUE(all_node_cookies_null());

  // Set again - guard should not clear again (already inactive)
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x2);
  // guard goes out of scope but won't clear
}

TEST_F(CookieGuardTest, CustomDeleter)
{
  static int delete_count = 0;
  delete_count = 0;

  // Allocate some data
  NODE_COOKIE(n1) = new int(100);
  NODE_COOKIE(n2) = new int(200);

  {
    Cookie_Guard<Graph> guard(g, 
      [](Node* p) { 
        delete static_cast<int*>(NODE_COOKIE(p)); 
        delete_count++;
      },
      nullptr);
  }

  EXPECT_EQ(delete_count, 3);  // n1, n2, n3 (n3 has nullptr but deleter still called)
  EXPECT_TRUE(all_node_cookies_null());
}

TEST_F(CookieGuardTest, ExceptionSafety)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);
  NODE_COOKIE(n2) = reinterpret_cast<void*>(0x2);

  try
    {
      Cookie_Guard<Graph> guard(g);
      throw std::runtime_error("test exception");
    }
  catch (...)
    {
      // Exception caught
    }

  // Despite exception, cookies should be cleaned
  EXPECT_TRUE(all_node_cookies_null());
}

TEST_F(CookieGuardTest, MoveConstruction)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);

  Cookie_Guard<Graph> guard1(g);
  Cookie_Guard<Graph> guard2(std::move(guard1));

  // guard1 is now inactive, guard2 is active
  // Only guard2's destructor should clear cookies
}

// =============================================================================
// Cookie_Saver Tests
// =============================================================================

TEST_F(CookieGuardTest, BasicSaveRestore)
{
  // Set original cookies
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);
  NODE_COOKIE(n2) = reinterpret_cast<void*>(0x2);
  ARC_COOKIE(a1) = reinterpret_cast<void*>(0x3);

  {
    Cookie_Saver<Graph> saver(g);

    // Modify cookies
    NODE_COOKIE(n1) = reinterpret_cast<void*>(0xA);
    NODE_COOKIE(n2) = reinterpret_cast<void*>(0xB);
    ARC_COOKIE(a1) = reinterpret_cast<void*>(0xC);

    // Verify modification
    EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0xA));
  }

  // After saver destructor, original cookies should be restored
  EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0x1));
  EXPECT_EQ(NODE_COOKIE(n2), reinterpret_cast<void*>(0x2));
  EXPECT_EQ(ARC_COOKIE(a1), reinterpret_cast<void*>(0x3));
}

TEST_F(CookieGuardTest, SaveRestoreWithNullOriginal)
{
  // Start with null cookies
  EXPECT_TRUE(all_node_cookies_null());

  {
    Cookie_Saver<Graph> saver(g);

    // Use cookies
    NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);
  }

  // Should be restored to null
  EXPECT_TRUE(all_node_cookies_null());
}

TEST_F(CookieGuardTest, Discard)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);

  {
    Cookie_Saver<Graph> saver(g);
    NODE_COOKIE(n1) = reinterpret_cast<void*>(0xA);
    saver.discard();  // Don't restore
  }

  // New value should be kept
  EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0xA));
}

TEST_F(CookieGuardTest, RestoreNow)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);

  Cookie_Saver<Graph> saver(g);
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0xA);
  EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0xA));

  saver.restore_now();
  EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0x1));

  // Modify again - saver should not restore again
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0xB);
  // saver goes out of scope but won't restore
}

TEST_F(CookieGuardTest, SaverWithCleanup)
{
  static int cleanup_count = 0;
  cleanup_count = 0;

  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);

  {
    Cookie_Saver<Graph> saver(g,
      [](Node* node) { 
        cleanup_count++;
        // Free the allocated memory if it's a valid heap pointer
        // (not the sentinel value 0x1 or nullptr)
        void* cookie = NODE_COOKIE(node);
        if (cookie != nullptr && cookie != reinterpret_cast<void*>(0x1))
          delete static_cast<int*>(cookie);
      },
      nullptr);

    // Allocate temporary data
    NODE_COOKIE(n1) = new int(100);
    NODE_COOKIE(n2) = new int(200);
  }

  // Cleanup should have been called
  EXPECT_EQ(cleanup_count, 3);
  // Original should be restored
  EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0x1));
}

TEST_F(CookieGuardTest, SaverExceptionSafety)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);

  try
    {
      Cookie_Saver<Graph> saver(g);
      NODE_COOKIE(n1) = reinterpret_cast<void*>(0xA);
      throw std::runtime_error("test exception");
    }
  catch (...)
    {
      // Exception caught
    }

  // Despite exception, original cookies should be restored
  EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0x1));
}

TEST_F(CookieGuardTest, GetSavedCookies)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);
  NODE_COOKIE(n2) = reinterpret_cast<void*>(0x2);

  Cookie_Saver<Graph> saver(g);

  auto & saved = saver.get_saved_node_cookies();
  EXPECT_EQ(saved.size(), 3);  // 3 nodes

  // Find n1's saved cookie
  auto it = std::find_if(saved.begin(), saved.end(),
    [this](const auto & p) { return p.first == n1; });
  ASSERT_NE(it, saved.end());
  EXPECT_EQ(it->second, reinterpret_cast<void*>(0x1));
}

// =============================================================================
// Convenience Function Tests
// =============================================================================

TEST_F(CookieGuardTest, WithCleanCookies)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);

  int result = with_clean_cookies(g, [&]() {
    EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0x1));
    NODE_COOKIE(n1) = reinterpret_cast<void*>(0xA);
    return 42;
  });

  EXPECT_EQ(result, 42);
  EXPECT_TRUE(all_node_cookies_null());
}

TEST_F(CookieGuardTest, WithSavedCookies)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);

  int result = with_saved_cookies(g, [&]() {
    NODE_COOKIE(n1) = reinterpret_cast<void*>(0xA);
    return 42;
  });

  EXPECT_EQ(result, 42);
  EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0x1));  // restored
}

TEST_F(CookieGuardTest, NestedSavers)
{
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1);

  {
    Cookie_Saver<Graph> outer(g);
    NODE_COOKIE(n1) = reinterpret_cast<void*>(0xA);

    {
      Cookie_Saver<Graph> inner(g);
      NODE_COOKIE(n1) = reinterpret_cast<void*>(0xB);
      EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0xB));
    }

    // Inner restored to 0xA
    EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0xA));
  }

  // Outer restored to 0x1
  EXPECT_EQ(NODE_COOKIE(n1), reinterpret_cast<void*>(0x1));
}

// ============================================================================
// Scope_Guard Tests
// ============================================================================

TEST_F(CookieGuardTest, ScopeGuardBasicCleanup)
{
  bool cleanup_called = false;
  
  {
    Scope_Guard guard(g, [&cleanup_called](const Graph &) {
      cleanup_called = true;
    });
    EXPECT_TRUE(guard.is_active());
    EXPECT_FALSE(cleanup_called);
  }
  
  EXPECT_TRUE(cleanup_called);
}

TEST_F(CookieGuardTest, ScopeGuardRelease)
{
  bool cleanup_called = false;
  
  {
    Scope_Guard guard(g, [&cleanup_called](const Graph &) {
      cleanup_called = true;
    });
    guard.release();
    EXPECT_FALSE(guard.is_active());
  }
  
  EXPECT_FALSE(cleanup_called);
}

TEST_F(CookieGuardTest, ScopeGuardCleanupNow)
{
  int cleanup_count = 0;
  
  {
    Scope_Guard guard(g, [&cleanup_count](const Graph &) {
      cleanup_count++;
    });
    
    guard.cleanup_now();
    EXPECT_EQ(cleanup_count, 1);
    EXPECT_FALSE(guard.is_active());
    
    // Second call should not execute cleanup
    guard.cleanup_now();
    EXPECT_EQ(cleanup_count, 1);
  }
  
  // Destructor should not call cleanup again
  EXPECT_EQ(cleanup_count, 1);
}

TEST_F(CookieGuardTest, ScopeGuardMoveConstruction)
{
  bool cleanup_called = false;
  
  {
    Scope_Guard guard1(g, [&cleanup_called](const Graph &) {
      cleanup_called = true;
    });
    
    Scope_Guard guard2(std::move(guard1));
    EXPECT_FALSE(guard1.is_active());
    EXPECT_TRUE(guard2.is_active());
  }
  
  // Only guard2's destructor should have called cleanup
  EXPECT_TRUE(cleanup_called);
}

TEST_F(CookieGuardTest, ScopeGuardExceptionSafety)
{
  bool cleanup_called = false;
  
  try
  {
    Scope_Guard guard(g, [&cleanup_called](const Graph &) {
      cleanup_called = true;
    });
    throw std::runtime_error("test");
  }
  catch (...)
  {
    // Exception caught
  }
  
  EXPECT_TRUE(cleanup_called);
}

TEST_F(CookieGuardTest, ScopeGuardWithRealCleanup)
{
  // Simulate real usage: set cookies, use guard to clean them
  NODE_COOKIE(n1) = reinterpret_cast<void*>(0x1234);
  NODE_COOKIE(n2) = reinterpret_cast<void*>(0x5678);
  
  {
    Scope_Guard guard(g, [](const Graph & graph) {
      for (Node_Iterator<Graph> it(graph); it.has_curr(); it.next_ne())
        NODE_COOKIE(it.get_curr()) = nullptr;
    });
    
    // Cookies are set during scope
    EXPECT_NE(NODE_COOKIE(n1), nullptr);
    EXPECT_NE(NODE_COOKIE(n2), nullptr);
  }
  
  // After scope, cookies should be cleaned
  EXPECT_EQ(NODE_COOKIE(n1), nullptr);
  EXPECT_EQ(NODE_COOKIE(n2), nullptr);
}


// =============================================================================
// Move assignment: a guard that takes the job of the guard of another graph
// =============================================================================

namespace
{
  // A graph with its nodes and arcs by number: a path of n nodes
  template <class GT>
  struct Path_Graph
  {
    GT g;
    Array<typename GT::Node *> nodes;
    Array<typename GT::Arc *> arcs;

    explicit Path_Graph(const int n)
    {
      for (int i = 0; i < n; ++i)
        nodes.append(g.insert_node(i));
      for (int i = 0; i + 1 < n; ++i)
        arcs.append(g.insert_arc(nodes(i), nodes(i + 1), i));
    }

    // Gives the cookie of the node i the value base + i, and that of the
    // arc j the value base + 0x100 + j
    void set(const std::uintptr_t base)
    {
      for (size_t i = 0; i < nodes.size(); ++i)
        NODE_COOKIE(nodes(i)) = reinterpret_cast<void *>(base + i);
      for (size_t j = 0; j < arcs.size(); ++j)
        ARC_COOKIE(arcs(j)) = reinterpret_cast<void *>(base + 0x100 + j);
    }

    // Whether the cookie of every node is base + i, or null if base is 0
    [[nodiscard]] bool nodes_are(const std::uintptr_t base) const
    {
      for (size_t i = 0; i < nodes.size(); ++i)
        if (NODE_COOKIE(nodes(i)) != (base == 0 ? nullptr : reinterpret_cast<void *>(base + i)))
          return false;
      return true;
    }

    // Whether the cookie of every arc is base + 0x100 + j, or null if base
    // is 0
    [[nodiscard]] bool arcs_are(const std::uintptr_t base) const
    {
      for (size_t j = 0; j < arcs.size(); ++j)
        if (ARC_COOKIE(arcs(j)) != (base == 0 ? nullptr : reinterpret_cast<void *>(base + 0x100 + j)))
          return false;
      return true;
    }
  };

  // The calls of the functions given to the guards: the number of the
  // guard that each function was given to, the node or arc that it was
  // called on, and the cookie that the item had then
  struct Calls
  {
    struct Call
    {
      int owner;
      void * item;
      void * cookie;
    };

    Array<Call> made;

    void add(const int owner, void * item, void * cookie) { made.append(Call{owner, item, cookie}); }

    // How many calls the function of the guard owner got on item
    [[nodiscard]] size_t count(const int owner, void * item) const
    {
      size_t n = 0;
      for (size_t i = 0; i < made.size(); ++i)
        if (made(i).owner == owner and made(i).item == item)
          ++n;
      return n;
    }

    // Whether the function of the guard owner was called times times on
    // each node of the graph, if on_nodes, or on each of its arcs, and
    // found there the cookie that set(base) gives
    template <class GT>
    [[nodiscard]] bool on_each(const int owner, const Path_Graph<GT> & graph, const bool on_nodes,
                               const size_t times, const std::uintptr_t base) const
    {
      const size_t n = on_nodes ? graph.nodes.size() : graph.arcs.size();
      for (size_t i = 0; i < n; ++i)
        {
          void * item = on_nodes ? static_cast<void *>(graph.nodes(i)) : static_cast<void *>(graph.arcs(i));
          if (count(owner, item) != times)
            return false;
          void * cookie = reinterpret_cast<void *>(base + (on_nodes ? 0 : 0x100) + i);
          for (size_t k = 0; k < made.size(); ++k)
            if (made(k).owner == owner and made(k).item == item and made(k).cookie != cookie)
              return false;
        }
      return true;
    }

    // How many calls the function of the guard owner got
    [[nodiscard]] size_t of(const int owner) const
    {
      size_t n = 0;
      for (size_t i = 0; i < made.size(); ++i)
        if (made(i).owner == owner)
          ++n;
      return n;
    }
  };

  // How a guard is built: with the flags nodes and arcs, with a function
  // for the nodes (node_fn), or with one for the nodes and one for the arcs
  struct Config
  {
    bool nodes, arcs, node_fn, arc_fn;
  };

  constexpr Config Configs[] = {
    {true, true, false, false}, {true, false, false, false}, {false, true, false, false},
    {false, false, false, false}, {true, false, true, false}, {true, true, true, true}};

  // What a guard is doing when it is assigned, or assigned from: its job
  // is pending (active), it was told to leave it (released), it has done
  // it (done), or it gave it to another guard (moved_from)
  enum class State { active, released, done, moved_from };

  constexpr State States[] = {State::active, State::released, State::done, State::moved_from};

  // A Cookie_Guard of g built as c says, whose functions note their calls
  // as those of owner
  template <class GT>
  Cookie_Guard<GT> make_guard(GT & g, const Config & c, const int owner, Calls & calls)
  {
    auto nd = [owner, &calls] (typename GT::Node * p) { calls.add(owner, p, NODE_COOKIE(p)); };
    auto ad = [owner, &calls] (typename GT::Arc * a) { calls.add(owner, a, ARC_COOKIE(a)); };
    if (c.node_fn and c.arc_fn)
      return Cookie_Guard<GT>(g, nd, ad);
    if (c.node_fn)
      return Cookie_Guard<GT>(g, nd);
    return Cookie_Guard<GT>(g, c.nodes, c.arcs);
  }

  // A Cookie_Saver of g built as c says, whose functions note their calls
  // as those of owner
  template <class GT>
  Cookie_Saver<GT> make_saver(GT & g, const Config & c, const int owner, Calls & calls)
  {
    auto nc = [owner, &calls] (typename GT::Node * p) { calls.add(owner, p, NODE_COOKIE(p)); };
    auto ac = [owner, &calls] (typename GT::Arc * a) { calls.add(owner, a, ARC_COOKIE(a)); };
    if (c.node_fn and c.arc_fn)
      return Cookie_Saver<GT>(g, nc, ac);
    if (c.node_fn)
      return Cookie_Saver<GT>(g, nc);
    return Cookie_Saver<GT>(g, c.nodes, c.arcs);
  }

  template <class GT>
  void put_in(Cookie_Guard<GT> & guard, const State s)
  {
    if (s == State::released)
      guard.release();
    else if (s == State::done)
      guard.clear_now();
    else if (s == State::moved_from)
      {
        Cookie_Guard<GT> taker(std::move(guard));
        taker.release();
      }
  }

  template <class GT>
  void put_in(Cookie_Saver<GT> & saver, const State s)
  {
    if (s == State::released)
      saver.discard();
    else if (s == State::done)
      saver.restore_now();
    else if (s == State::moved_from)
      {
        Cookie_Saver<GT> taker(std::move(saver));
        taker.discard();
      }
  }

  // The failures of a test over many cases: it counts them, and shows the
  // first ones
  struct Failures
  {
    size_t count = 0;
    std::string first;

    void add(const std::string & where, const char * what)
    {
      if (++count <= 8)
        first += "\n  " + where + ": " + what;
    }
  };

  template <class GT>
  struct GuardAssignment : public ::testing::Test
  {
    // The case of a test as text
    static std::string name(const size_t lc, const State ls, const size_t rc, const State rs, const bool same)
    {
      std::ostringstream s;
      s << "left config " << lc << " state " << int(ls) << ", right config " << rc << " state " << int(rs)
        << (same ? ", the same graph" : ", two graphs");
      return s.str();
    }
  };
}

TYPED_TEST_SUITE(GuardAssignment, graph_harness::All_Kinds);

// The universe: how each guard was built (Configs) and what it is doing
// (States), and whether the two guard the same graph. In each case the
// guard that is assigned finishes its job, on its graph and with its
// functions, and takes that of the other, which stays for the end; of two
// pending jobs on the same graph, only that of the other is done.
TYPED_TEST(GuardAssignment, AGuardFinishesItsJobAndTakesThatOfTheOther)
{
  using GT = TypeParam;
  constexpr std::uintptr_t Set = 0x1000;
  Failures failures;
  size_t cases = 0;
  for (size_t lc = 0; lc < std::size(Configs); ++lc)
    for (const State ls : States)
      for (size_t rc = 0; rc < std::size(Configs); ++rc)
        for (const State rs : States)
          for (const bool same : {false, true})
            {
              ++cases;
              const std::string where = TestFixture::name(lc, ls, rc, rs, same);
              const Config & l = Configs[lc], & r = Configs[rc];
              Path_Graph<GT> a(2), b(3);
              Path_Graph<GT> & other = same ? a : b;
              Calls calls;
              const bool left_works = ls == State::active, right_works = rs == State::active;
              {
                Cookie_Guard<GT> left = make_guard(a.g, l, 1, calls);
                put_in(left, ls);
                Cookie_Guard<GT> right = make_guard(other.g, r, 2, calls);
                put_in(right, rs);
                a.set(Set);
                b.set(Set);
                calls.made.empty();

                left = std::move(right);

                const bool clears = left_works and not (right_works and same);
                if (not a.nodes_are(clears and l.nodes ? 0 : Set))
                  failures.add(where, "the nodes of the graph of the guard, after the assignment");
                if (not a.arcs_are(clears and l.arcs ? 0 : Set))
                  failures.add(where, "the arcs of the graph of the guard, after the assignment");
                if (not same and not (b.nodes_are(Set) and b.arcs_are(Set)))
                  failures.add(where, "the graph of the other guard, after the assignment");
                if (not calls.on_each(1, a, true, clears and l.node_fn ? 1 : 0, Set) or
                    not calls.on_each(1, a, false, clears and l.arc_fn ? 1 : 0, Set) or
                    calls.made.size() != (clears and l.node_fn ? a.nodes.size() : 0) +
                                         (clears and l.arc_fn ? a.arcs.size() : 0))
                  failures.add(where, "the calls of the functions, after the assignment");

                a.set(Set);
                b.set(Set);
                calls.made.empty();
              }
              if (not other.nodes_are(right_works and r.nodes ? 0 : Set))
                failures.add(where, "the nodes of the graph of the other guard, at the end");
              if (not other.arcs_are(right_works and r.arcs ? 0 : Set))
                failures.add(where, "the arcs of the graph of the other guard, at the end");
              if (not same and not (a.nodes_are(Set) and a.arcs_are(Set)))
                failures.add(where, "the graph of the guard, at the end");
              if (not calls.on_each(2, other, true, right_works and r.node_fn ? 1 : 0, Set) or
                  not calls.on_each(2, other, false, right_works and r.arc_fn ? 1 : 0, Set) or
                  calls.made.size() != (right_works and r.node_fn ? other.nodes.size() : 0) +
                                       (right_works and r.arc_fn ? other.arcs.size() : 0))
                failures.add(where, "the calls of the functions, at the end");
            }
  EXPECT_EQ(cases, 6U * 4 * 6 * 4 * 2);
  EXPECT_EQ(failures.count, 0U) << failures.first;
}

// The same universe for the savers. A saver that is assigned restores
// its graph, after its functions, and takes the job of the other: what
// the other saved goes back at the end, after the functions of the other,
// on the graph of the other.
TYPED_TEST(GuardAssignment, ASaverRestoresItsGraphAndTakesTheJobOfTheOther)
{
  using GT = TypeParam;
  // The cookies before the savers, in the work of each, and after
  constexpr std::uintptr_t Before = 0x1000, First = 0x2000, Second = 0x3000, Later = 0x4000;
  Failures failures;
  size_t cases = 0;
  for (size_t lc = 0; lc < std::size(Configs); ++lc)
    for (const State ls : States)
      for (size_t rc = 0; rc < std::size(Configs); ++rc)
        for (const State rs : States)
          for (const bool same : {false, true})
            {
              ++cases;
              const std::string where = TestFixture::name(lc, ls, rc, rs, same);
              const Config & l = Configs[lc], & r = Configs[rc];
              Path_Graph<GT> a(2), b(3);
              Path_Graph<GT> & other = same ? a : b;
              Calls calls;
              const bool left_works = ls == State::active, right_works = rs == State::active;
              // What the graph of the left saver has when it is assigned,
              // and what the right saver found in its graph
              const std::uintptr_t at_assignment = same ? Second : First;
              const std::uintptr_t right_saved = same ? First : Before;
              a.set(Before);
              b.set(Before);
              {
                Cookie_Saver<GT> left = make_saver(a.g, l, 1, calls);
                put_in(left, ls);
                a.set(First);
                Cookie_Saver<GT> right = make_saver(other.g, r, 2, calls);
                put_in(right, rs);
                other.set(Second);
                calls.made.empty();

                left = std::move(right);

                if (not a.nodes_are(left_works and l.nodes ? Before : at_assignment))
                  failures.add(where, "the nodes of the graph of the saver, after the assignment");
                if (not a.arcs_are(left_works and l.arcs ? Before : at_assignment))
                  failures.add(where, "the arcs of the graph of the saver, after the assignment");
                if (not same and not (b.nodes_are(Second) and b.arcs_are(Second)))
                  failures.add(where, "the graph of the other saver, after the assignment");
                if (not calls.on_each(1, a, true, left_works and l.node_fn ? 1 : 0, at_assignment) or
                    not calls.on_each(1, a, false, left_works and l.arc_fn ? 1 : 0, at_assignment) or
                    calls.made.size() != (left_works and l.node_fn ? a.nodes.size() : 0) +
                                         (left_works and l.arc_fn ? a.arcs.size() : 0))
                  failures.add(where, "the calls of the functions, after the assignment");

                a.set(Later);
                b.set(Later);
                calls.made.empty();
              }
              if (not other.nodes_are(right_works and r.nodes ? right_saved : Later))
                failures.add(where, "the nodes of the graph of the other saver, at the end");
              if (not other.arcs_are(right_works and r.arcs ? right_saved : Later))
                failures.add(where, "the arcs of the graph of the other saver, at the end");
              if (not same and not (a.nodes_are(Later) and a.arcs_are(Later)))
                failures.add(where, "the graph of the saver, at the end");
              if (not calls.on_each(2, other, true, right_works and r.node_fn ? 1 : 0, Later) or
                  not calls.on_each(2, other, false, right_works and r.arc_fn ? 1 : 0, Later) or
                  calls.made.size() != (right_works and r.node_fn ? other.nodes.size() : 0) +
                                       (right_works and r.arc_fn ? other.arcs.size() : 0))
                failures.add(where, "the calls of the functions, at the end");
            }
  EXPECT_EQ(cases, 6U * 4 * 6 * 4 * 2);
  EXPECT_EQ(failures.count, 0U) << failures.first;
}

// Two savers of one graph, one assigned to the other: the warning of the
// move assignment
TYPED_TEST(GuardAssignment, TwoSaversOfAGraphGiveTheCookiesBackInTheOrderOfTheAssignment)
{
  using GT = TypeParam;
  // The cookies of the caller, and those of the work of each saver, with
  // nothing written between the assignment and the end
  constexpr std::uintptr_t Caller = 0x1000, Of_Outer = 0x2000, Of_Inner = 0x3000;
  const Config both{true, true, true, true};
  for (const bool to_inner : {true, false})
    {
      Path_Graph<GT> a(3);
      Calls calls;
      a.set(Caller);
      {
        Cookie_Saver<GT> outer = make_saver(a.g, both, 1, calls);
        a.set(Of_Outer);
        Cookie_Saver<GT> inner = make_saver(a.g, both, 2, calls);
        a.set(Of_Inner);
        if (to_inner)
          inner = std::move(outer);
        else
          outer = std::move(inner);
      }
      // In the order that the documentation says, each cleanup gets the
      // work of its own saver; in the other one, that of inner gets the
      // cookies of the caller
      const std::uintptr_t got_outer = to_inner ? Of_Outer : Of_Inner;
      const std::uintptr_t got_inner = to_inner ? Of_Inner : Caller;
      const std::uintptr_t at_the_end = to_inner ? Caller : Of_Outer;
      const char * where = to_inner ? "inner = std::move(outer)" : "outer = std::move(inner)";
      EXPECT_TRUE(calls.on_each(1, a, true, 1, got_outer) and calls.on_each(1, a, false, 1, got_outer)) << where;
      EXPECT_TRUE(calls.on_each(2, a, true, 1, got_inner) and calls.on_each(2, a, false, 1, got_inner)) << where;
      EXPECT_TRUE(a.nodes_are(at_the_end) and a.arcs_are(at_the_end)) << where;
    }
}

// A guard assigned to itself keeps its job, and does it once, at the end
TYPED_TEST(GuardAssignment, AGuardAssignedToItselfKeepsItsJob)
{
  using GT = TypeParam;
  {
    Path_Graph<GT> a(2);
    Calls calls;
    a.set(0x1000);
    {
      Cookie_Guard<GT> guard = make_guard(a.g, Configs[5], 1, calls);
      Cookie_Guard<GT> & itself = guard;
      guard = std::move(itself);
      EXPECT_TRUE(a.nodes_are(0x1000) and a.arcs_are(0x1000));
      EXPECT_EQ(calls.made.size(), 0U);
    }
    EXPECT_TRUE(a.nodes_are(0) and a.arcs_are(0));
    EXPECT_TRUE(calls.on_each(1, a, true, 1, 0x1000) and calls.on_each(1, a, false, 1, 0x1000));
    EXPECT_EQ(calls.made.size(), a.nodes.size() + a.arcs.size());
  }
  {
    Path_Graph<GT> a(2);
    Calls calls;
    a.set(0x1000);
    {
      Cookie_Saver<GT> saver = make_saver(a.g, Configs[5], 1, calls);
      a.set(0x2000);
      Cookie_Saver<GT> & itself = saver;
      saver = std::move(itself);
      EXPECT_TRUE(a.nodes_are(0x2000) and a.arcs_are(0x2000));
      EXPECT_EQ(calls.made.size(), 0U);
      EXPECT_EQ(saver.get_saved_node_cookies().size(), a.nodes.size());
      EXPECT_EQ(saver.get_saved_arc_cookies().size(), a.arcs.size());
    }
    EXPECT_TRUE(a.nodes_are(0x1000) and a.arcs_are(0x1000));
    EXPECT_TRUE(calls.on_each(1, a, true, 1, 0x2000) and calls.on_each(1, a, false, 1, 0x2000));
    EXPECT_EQ(calls.made.size(), a.nodes.size() + a.arcs.size());
  }
}

// Three guards of three graphs, assigned in a chain: the job of each one
// is done once, on its graph and with its functions, when its guard is
// assigned or at the end
TYPED_TEST(GuardAssignment, AChainOfAssignmentsDoesEachJobOnItsGraph)
{
  using GT = TypeParam;
  {
    Path_Graph<GT> a(2), b(3), c(4);
    Calls calls;
    a.set(0x1000);
    b.set(0x1000);
    c.set(0x1000);
    {
      Cookie_Guard<GT> first = make_guard(a.g, Configs[5], 1, calls);
      Cookie_Guard<GT> second = make_guard(b.g, Configs[5], 2, calls);
      Cookie_Guard<GT> third = make_guard(c.g, Configs[5], 3, calls);

      first = std::move(second);
      EXPECT_TRUE(a.nodes_are(0) and a.arcs_are(0));
      EXPECT_TRUE(b.nodes_are(0x1000) and b.arcs_are(0x1000) and c.nodes_are(0x1000) and c.arcs_are(0x1000));
      EXPECT_EQ(calls.of(1), a.nodes.size() + a.arcs.size());
      EXPECT_EQ(calls.made.size(), calls.of(1));

      first = std::move(third);
      EXPECT_TRUE(b.nodes_are(0) and b.arcs_are(0));
      EXPECT_TRUE(c.nodes_are(0x1000) and c.arcs_are(0x1000));
      EXPECT_EQ(calls.of(2), b.nodes.size() + b.arcs.size());
      EXPECT_EQ(calls.made.size(), calls.of(1) + calls.of(2));
      a.set(0x1000); // none of the three guards has the first graph any more
    }
    EXPECT_TRUE(c.nodes_are(0) and c.arcs_are(0));
    EXPECT_TRUE(a.nodes_are(0x1000) and a.arcs_are(0x1000));
    EXPECT_TRUE(calls.on_each(1, a, true, 1, 0x1000) and calls.on_each(1, a, false, 1, 0x1000));
    EXPECT_TRUE(calls.on_each(2, b, true, 1, 0x1000) and calls.on_each(2, b, false, 1, 0x1000));
    EXPECT_TRUE(calls.on_each(3, c, true, 1, 0x1000) and calls.on_each(3, c, false, 1, 0x1000));
    EXPECT_EQ(calls.made.size(), a.nodes.size() + a.arcs.size() + b.nodes.size() + b.arcs.size() +
                                 c.nodes.size() + c.arcs.size());
  }
  {
    Path_Graph<GT> a(2), b(3), c(4);
    Calls calls;
    a.set(0x1000);
    b.set(0x1000);
    c.set(0x1000);
    {
      Cookie_Saver<GT> first = make_saver(a.g, Configs[5], 1, calls);
      Cookie_Saver<GT> second = make_saver(b.g, Configs[5], 2, calls);
      Cookie_Saver<GT> third = make_saver(c.g, Configs[5], 3, calls);
      a.set(0x2000);
      b.set(0x2000);
      c.set(0x2000);

      first = std::move(second);
      EXPECT_TRUE(a.nodes_are(0x1000) and a.arcs_are(0x1000));
      EXPECT_TRUE(b.nodes_are(0x2000) and b.arcs_are(0x2000) and c.nodes_are(0x2000) and c.arcs_are(0x2000));
      EXPECT_EQ(calls.made.size(), calls.of(1));

      first = std::move(third);
      EXPECT_TRUE(b.nodes_are(0x1000) and b.arcs_are(0x1000));
      EXPECT_TRUE(c.nodes_are(0x2000) and c.arcs_are(0x2000));
      EXPECT_EQ(calls.made.size(), calls.of(1) + calls.of(2));
      a.set(0x3000); // none of the three savers has the first graph any more
    }
    EXPECT_TRUE(c.nodes_are(0x1000) and c.arcs_are(0x1000));
    EXPECT_TRUE(a.nodes_are(0x3000) and a.arcs_are(0x3000));
    EXPECT_TRUE(calls.on_each(1, a, true, 1, 0x2000) and calls.on_each(1, a, false, 1, 0x2000));
    EXPECT_TRUE(calls.on_each(2, b, true, 1, 0x2000) and calls.on_each(2, b, false, 1, 0x2000));
    EXPECT_TRUE(calls.on_each(3, c, true, 1, 0x2000) and calls.on_each(3, c, false, 1, 0x2000));
    EXPECT_EQ(calls.made.size(), a.nodes.size() + a.arcs.size() + b.nodes.size() + b.arcs.size() +
                                 c.nodes.size() + c.arcs.size());
  }
}

// The guards as the types say: the assignment by move does not throw,
// and nothing copies them
TYPED_TEST(GuardAssignment, TheGuardsMoveWithoutThrowingAndDoNotCopy)
{
  using Guard = Cookie_Guard<TypeParam>;
  using Saver = Cookie_Saver<TypeParam>;
  EXPECT_TRUE(std::is_nothrow_move_assignable_v<Guard>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Guard>);
  EXPECT_FALSE(std::is_copy_constructible_v<Guard>);
  EXPECT_FALSE(std::is_copy_assignable_v<Guard>);
  EXPECT_TRUE(std::is_nothrow_move_assignable_v<Saver>);
  EXPECT_TRUE(std::is_nothrow_move_constructible_v<Saver>);
  EXPECT_FALSE(std::is_copy_constructible_v<Saver>);
  EXPECT_FALSE(std::is_copy_assignable_v<Saver>);
}

// =============================================================================
// The constructors that take functions: every kind of callable
// =============================================================================

namespace
{
  // The calls of the functions without state: a lambda without captures
  // and a function have nowhere else to note them
  struct Counts
  {
    static inline size_t nodes = 0;
    static inline size_t arcs = 0;
  };

  template <class GT>
  void count_node(typename GT::Node *) { ++Counts::nodes; }

  template <class GT>
  void count_arc(typename GT::Arc *) { ++Counts::arcs; }

  template <class GT>
  struct Count_Node
  {
    void operator()(typename GT::Node *) const { ++Counts::nodes; }
  };

  template <class GT>
  struct Count_Arc
  {
    void operator()(typename GT::Arc *) const { ++Counts::arcs; }
  };

  // A function object that can be called only as an lvalue, which is how
  // a guard calls the function that it keeps
  template <class GT>
  struct Count_Node_As_Lvalue
  {
    void operator()(typename GT::Node *) & { ++Counts::nodes; }
  };

  // One that can be called only as an rvalue: a guard cannot call it on
  // each item
  template <class GT>
  struct Count_Node_As_Rvalue
  {
    void operator()(typename GT::Node *) && { ++Counts::nodes; }
  };

  // One that counts the times that it is copied and moved
  template <class GT>
  struct Count_Copies
  {
    static inline size_t copies = 0;
    static inline size_t moves = 0;

    Count_Copies() = default;
    Count_Copies(const Count_Copies &) { ++copies; }
    Count_Copies(Count_Copies &&) { ++moves; }

    void operator()(typename GT::Node *) const { ++Counts::nodes; }
    void operator()(typename GT::Arc *) const { ++Counts::arcs; }
  };

  // What a guard did to a graph of 3 nodes and 2 arcs: whether it could
  // be built, whether it cleared the cookies (a Cookie_Guard) or gave back
  // those that it found (a Cookie_Saver), and the calls of the functions
  struct Done
  {
    bool built, nodes, arcs;
    size_t node_calls, arc_calls;

    bool operator==(const Done &) const = default;
  };

  std::ostream & operator<<(std::ostream & out, const Done & d)
  {
    return out << "{built " << d.built << ", nodes " << d.nodes << ", arcs " << d.arcs << ", calls on nodes "
               << d.node_calls << ", on arcs " << d.arc_calls << "}";
  }

  // What a Cookie_Guard built with args does. If the arguments do not
  // build one, built is false: the test fails, instead of not compiling
  template <class GT, class... Args>
  Done guard_with(Args... args)
  {
    Path_Graph<GT> graph(3);
    graph.set(0x1000);
    Counts::nodes = Counts::arcs = 0;
    if constexpr (std::is_constructible_v<Cookie_Guard<GT>, const GT &, Args...>)
      {
        {
          Cookie_Guard<GT> guard(std::as_const(graph.g), std::move(args)...);
        }
        EXPECT_TRUE(graph.nodes_are(0) or graph.nodes_are(0x1000));
        EXPECT_TRUE(graph.arcs_are(0) or graph.arcs_are(0x1000));
        return Done{true, graph.nodes_are(0), graph.arcs_are(0), Counts::nodes, Counts::arcs};
      }
    else
      return Done{false, false, false, 0, 0};
  }

  // What a Cookie_Saver built with args does, in a graph whose cookies
  // change after it is built
  template <class GT, class... Args>
  Done saver_with(Args... args)
  {
    Path_Graph<GT> graph(3);
    graph.set(0x1000);
    Counts::nodes = Counts::arcs = 0;
    if constexpr (std::is_constructible_v<Cookie_Saver<GT>, const GT &, Args...>)
      {
        {
          Cookie_Saver<GT> saver(std::as_const(graph.g), std::move(args)...);
          graph.set(0x2000);
        }
        EXPECT_TRUE(graph.nodes_are(0x1000) or graph.nodes_are(0x2000));
        EXPECT_TRUE(graph.arcs_are(0x1000) or graph.arcs_are(0x2000));
        return Done{true, graph.nodes_are(0x1000), graph.arcs_are(0x1000), Counts::nodes, Counts::arcs};
      }
    else
      return Done{false, false, false, 0, 0};
  }

  template <class GT>
  struct GuardFunctions : public ::testing::Test
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;

    // What a guard does with a function for its nodes, with functions for
    // its nodes and arcs, with one for its arcs only, and with none
    static constexpr Done Nodes{true, true, false, 3, 0};
    static constexpr Done Both{true, true, true, 3, 2};
    static constexpr Done Arcs{true, true, true, 0, 2};
    static constexpr Done None{true, true, false, 0, 0};

    // Checks with guard_with() or saver_with(), given as with, each way to
    // give the functions
    template <class With>
    static void check_every_callable(With with)
    {
      auto node = [] (Node *) { ++Counts::nodes; };
      auto arc = [] (Arc *) { ++Counts::arcs; };
      int state = 0; // a capture
      auto node_c = [&state] (Node *) { ++Counts::nodes; ++state; };
      auto arc_c = [&state] (Arc *) { ++Counts::arcs; ++state; };
      auto generic = [] (auto *) { ++Counts::nodes; };
      const std::function<void(Node *)> node_f = node;
      const std::function<void(Arc *)> arc_f = arc;
      void (*node_p)(Node *) = &count_node<GT>;
      void (*arc_p)(Arc *) = &count_arc<GT>;
      void (*no_node_p)(Node *) = nullptr;
      void (*no_arc_p)(Arc *) = nullptr;
      const Count_Node<GT> node_o;
      const Count_Arc<GT> arc_o;

      // One function: for the nodes, and the arcs are left
      EXPECT_EQ(with(node), Nodes) << "a lambda without captures";
      EXPECT_EQ(with(node_c), Nodes) << "a lambda with captures";
      EXPECT_EQ(with(generic), Nodes) << "a generic lambda";
      EXPECT_EQ(with(node_p), Nodes) << "a pointer to a function";
      EXPECT_EQ(with(node_o), Nodes) << "a function object";
      EXPECT_EQ(with(std::cref(node_o)), Nodes) << "a reference to a function object";
      EXPECT_EQ(with(Count_Node_As_Lvalue<GT>()), Nodes) << "a function object that is called only as an lvalue";
      EXPECT_EQ(with(Count_Node_As_Lvalue<GT>(), arc), Both) << "one that is called only as an lvalue, and a lambda";
      EXPECT_EQ(with(node_f), Nodes) << "a std::function";

      // Two functions
      EXPECT_EQ(with(node, arc), Both) << "two lambdas without captures";
      EXPECT_EQ(with(node_c, arc_c), Both) << "two lambdas with captures";
      EXPECT_EQ(with(node, arc_c), Both) << "a lambda without captures and one with them";
      EXPECT_EQ(with(node_c, arc), Both) << "a lambda with captures and one without them";
      EXPECT_EQ(with(node_p, arc_p), Both) << "two pointers to functions";
      EXPECT_EQ(with(node_o, arc_o), Both) << "two function objects";
      EXPECT_EQ(with(node_f, arc_f), Both) << "two std::function";
      EXPECT_EQ(with(node_f, arc), Both) << "a std::function and a lambda";
      EXPECT_EQ(with(node, arc_f), Both) << "a lambda and a std::function";
      EXPECT_EQ(with(node_p, arc), Both) << "a pointer to a function and a lambda";
      EXPECT_EQ(with(node, arc_p), Both) << "a lambda and a pointer to a function";

      // No function in a place: nullptr, or a function that is empty
      EXPECT_EQ(with(node, nullptr), Nodes) << "a lambda and nullptr";
      EXPECT_EQ(with(node_p, nullptr), Nodes) << "a pointer to a function and nullptr";
      EXPECT_EQ(with(node_f, nullptr), Nodes) << "a std::function and nullptr";
      EXPECT_EQ(with(node, no_arc_p), Nodes) << "a lambda and a null pointer to a function";
      EXPECT_EQ(with(node, std::function<void(Arc *)>()), Nodes) << "a lambda and an empty std::function";
      EXPECT_EQ(with(nullptr, arc), Arcs) << "nullptr and a lambda";
      EXPECT_EQ(with(nullptr, arc_p), Arcs) << "nullptr and a pointer to a function";
      EXPECT_EQ(with(nullptr, arc_f), Arcs) << "nullptr and a std::function";
      EXPECT_EQ(with(std::function<void(Node *)>(), arc), Arcs) << "an empty std::function and a lambda";
      EXPECT_EQ(with(no_node_p, arc), Arcs) << "a null pointer to a function and a lambda";
      EXPECT_EQ(with(nullptr), None) << "nullptr";
      EXPECT_EQ(with(nullptr, nullptr), None) << "nullptr twice";
      EXPECT_EQ(with(no_node_p), None) << "a null pointer to a function";
      EXPECT_EQ(with(std::function<void(Node *)>()), None) << "an empty std::function";

      // The flags, which no function takes away
      EXPECT_EQ(with(), (Done{true, true, true, 0, 0})) << "no flags";
      EXPECT_EQ(with(true), (Done{true, true, true, 0, 0})) << "true";
      EXPECT_EQ(with(false), (Done{true, false, true, 0, 0})) << "false";
      EXPECT_EQ(with(true, true), (Done{true, true, true, 0, 0})) << "true, true";
      EXPECT_EQ(with(true, false), (Done{true, true, false, 0, 0})) << "true, false";
      EXPECT_EQ(with(false, true), (Done{true, false, true, 0, 0})) << "false, true";
      EXPECT_EQ(with(false, false), (Done{true, false, false, 0, 0})) << "false, false";
      EXPECT_EQ(with(1, 0), (Done{true, true, false, 0, 0})) << "1, 0";
      EXPECT_EQ(with(0, 1), (Done{true, false, true, 0, 0})) << "0, 1";
    }
  };
}

TYPED_TEST_SUITE(GuardFunctions, graph_harness::All_Kinds);

// The universe: what is given for the nodes and for the arcs (a lambda
// with captures or without them, a generic one, a pointer to a function,
// a function object, a std::function, an empty one of each, nullptr and
// nothing), and the flags. A Cookie_Guard calls each function once on
// each item, clears the cookies of the nodes, and those of the arcs if it
// has a function for them.
TYPED_TEST(GuardFunctions, ACookieGuardTakesEveryCallable)
{
  TestFixture::check_every_callable([] (auto... args) { return guard_with<TypeParam>(args...); });
}

// A Cookie_Saver calls each function once on each item, gives back the
// cookies of the nodes, and those of the arcs if it has a function for
// them.
TYPED_TEST(GuardFunctions, ACookieSaverTakesEveryCallable)
{
  TestFixture::check_every_callable([] (auto... args) { return saver_with<TypeParam>(args...); });
}

// A function given as an lvalue is copied and moved as many times as by the
// std::function that a guard keeps, and no more, so that a guard takes
// every function that a std::function takes. A const one is called as the
// copy that the guard keeps. The name of a function is one more lvalue
TYPED_TEST(GuardFunctions, AFunctionGivenAsAnLvalueIsCopied)
{
  using GT = TypeParam;
  const auto check = [] (auto build, const size_t nodes, const size_t arcs, const char * what)
    {
      Path_Graph<GT> graph(3);
      graph.set(0x1000);
      Counts::nodes = Counts::arcs = 0;
      build(graph.g);
      EXPECT_EQ(Counts::nodes, nodes) << what;
      EXPECT_EQ(Counts::arcs, arcs) << what;
    };
  Count_Copies<GT> f;
  const Count_Copies<GT> cf;
  const Count_Node_As_Lvalue<GT> only_lvalue;

  check([&f] (GT & g) { Cookie_Guard<GT> c(g, f); }, 3, 0, "a Cookie_Guard with a function for the nodes");
  check([&f] (GT & g) { Cookie_Guard<GT> c(g, f, f); }, 3, 2, "a Cookie_Guard with two functions");
  check([&cf] (GT & g) { Cookie_Guard<GT> c(g, cf, cf); }, 3, 2, "a Cookie_Guard with two that are const");
  check([&f] (GT & g) { Cookie_Guard<GT> c(g, nullptr, f); }, 0, 2, "a Cookie_Guard with one for the arcs");
  check([&f] (GT & g) { Cookie_Saver<GT> c(g, f); }, 3, 0, "a Cookie_Saver with a function for the nodes");
  check([&f] (GT & g) { Cookie_Saver<GT> c(g, f, f); }, 3, 2, "a Cookie_Saver with two functions");
  check([&cf] (GT & g) { Cookie_Saver<GT> c(g, cf, cf); }, 3, 2, "a Cookie_Saver with two that are const");
  check([&f] (GT & g) { Cookie_Saver<GT> c(g, nullptr, f); }, 0, 2, "a Cookie_Saver with one for the arcs");

  check([&only_lvalue] (GT & g) { Cookie_Guard<GT> c(g, only_lvalue); }, 3, 0, "a const one whose call is not const");
  check([&only_lvalue] (GT & g) { Cookie_Saver<GT> c(g, only_lvalue); }, 3, 0, "a const one whose call is not const");
  check([] (GT & g) { Cookie_Guard<GT> c(g, count_node<GT>, count_arc<GT>); }, 3, 2, "the names of two functions");
  check([] (GT & g) { Cookie_Saver<GT> c(g, count_node<GT>, count_arc<GT>); }, 3, 2, "the names of two functions");

  // Against the same guard, given the std::function
  using On_Node = std::function<void(typename GT::Node *)>;
  using On_Arc = std::function<void(typename GT::Arc *)>;
  const auto cost = [] (auto build)
    {
      GT g;
      Count_Copies<GT>::copies = Count_Copies<GT>::moves = 0;
      build(g);
      return std::pair(Count_Copies<GT>::copies, Count_Copies<GT>::moves);
    };
  EXPECT_EQ(cost([&f] (GT & g) { Cookie_Guard<GT> c(g, f, f); }),
            cost([&f] (GT & g) { Cookie_Guard<GT> c(g, On_Node(f), On_Arc(f)); })) << "two lvalues for a Cookie_Guard";
  EXPECT_EQ(cost([&f] (GT & g) { Cookie_Saver<GT> c(g, f, f); }),
            cost([&f] (GT & g) { Cookie_Saver<GT> c(g, On_Node(f), On_Arc(f)); })) << "two lvalues for a Cookie_Saver";
  EXPECT_EQ(cost([&f] (GT & g) { Cookie_Guard<GT> c(g, std::move(f), std::move(f)); }),
            cost([&f] (GT & g) { Cookie_Guard<GT> c(g, On_Node(std::move(f)), On_Arc(std::move(f))); }))
    << "two rvalues for a Cookie_Guard";
  EXPECT_EQ(cost([&f] (GT & g) { Cookie_Saver<GT> c(g, std::move(f), std::move(f)); }),
            cost([&f] (GT & g) { Cookie_Saver<GT> c(g, On_Node(std::move(f)), On_Arc(std::move(f))); }))
    << "two rvalues for a Cookie_Saver";

  const std::nullptr_t none = nullptr;
  check([&f, &none] (GT & g) { Cookie_Guard<GT> c(g, f, none); }, 3, 0, "a function and a const nullptr_t");
  check([&f, &none] (GT & g) { Cookie_Saver<GT> c(g, f, none); }, 3, 0, "a function and a const nullptr_t");
}

// The constructors as the types say
TYPED_TEST(GuardFunctions, WhatIsNotAFunctionOfAnItemIsNotTakenForOne)
{
  using Guard = Cookie_Guard<TypeParam>;

  // The flags do not throw; the functions may need memory
  EXPECT_TRUE((std::is_nothrow_constructible_v<Guard, const TypeParam &, bool, bool>));
  EXPECT_TRUE((std::is_nothrow_constructible_v<Guard, const TypeParam &>));

  using Node = typename TypeParam::Node;
  using Arc = typename TypeParam::Arc;
  EXPECT_FALSE((cookie_guard_detail::Item_Function<bool, Node>));
  EXPECT_FALSE((cookie_guard_detail::Item_Function<std::nullptr_t, Node>));
  EXPECT_FALSE((cookie_guard_detail::Item_Function<void (*)(int), Node>));
  EXPECT_TRUE((cookie_guard_detail::Item_Function<void (*)(Node *), Node>));

  // A guard calls the function that it keeps, an lvalue, once on each item
  EXPECT_TRUE((cookie_guard_detail::Item_Function<Count_Node_As_Lvalue<TypeParam>, Node>));
  EXPECT_FALSE((cookie_guard_detail::Item_Function<Count_Node_As_Rvalue<TypeParam>, Node>));
  EXPECT_FALSE((std::is_constructible_v<Guard, const TypeParam &, Count_Node_As_Rvalue<TypeParam>>));
  EXPECT_FALSE((std::is_constructible_v<Cookie_Saver<TypeParam>, const TypeParam &, Count_Node_As_Rvalue<TypeParam>>));
  EXPECT_FALSE((std::is_constructible_v<Guard, const TypeParam &, std::nullptr_t, Count_Node_As_Rvalue<TypeParam>>));
  EXPECT_TRUE((cookie_guard_detail::Optional_Item_Function<std::nullptr_t, Arc>));
  EXPECT_TRUE((cookie_guard_detail::Optional_Item_Function<void (*)(Arc *), Arc>));
  EXPECT_FALSE((cookie_guard_detail::Optional_Item_Function<bool, Arc>));
}

namespace
{
  void takes_an_int(int) {}

  /// Converts to `bool` by its own operator, and can be called: a flag, as
  /// std::true_type is
  struct Flag_With_A_Call
  {
    operator bool() const { return true; }
    void operator()(int) const {}
  };

  /// Whether a guard of the class G, on a graph GT, is built with args
  template <class G, class GT, class... Args>
  bool is_built_with(Args &&...)
  {
    return std::is_constructible_v<G, const GT &, Args...>;
  }

  /// Expects that no guard of the class G takes wrong, a function of
  /// something else than an item, for the nodes nor for the arcs, with each
  /// thing that may go in the other place
  template <class G, class GT, class Wrong>
  void expect_not_taken(Wrong && wrong, const std::string & what)
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    auto node = [] (Node *) {};
    auto arc = [] (Arc *) {};
    const std::function<void(Node *)> node_f = node;
    const std::function<void(Arc *)> arc_f = arc;

    EXPECT_FALSE((is_built_with<G, GT>(wrong))) << what << ", for the nodes";
    EXPECT_FALSE((is_built_with<G, GT>(wrong, nullptr))) << what << ", for the nodes, and nullptr";
    EXPECT_FALSE((is_built_with<G, GT>(wrong, arc))) << what << ", for the nodes, and a lambda";
    EXPECT_FALSE((is_built_with<G, GT>(wrong, arc_f))) << what << ", for the nodes, and a std::function";
    EXPECT_FALSE((is_built_with<G, GT>(wrong, true))) << what << ", for the nodes, and a flag";
    EXPECT_FALSE((is_built_with<G, GT>(wrong, wrong))) << what << ", for the nodes and for the arcs";
    EXPECT_FALSE((is_built_with<G, GT>(nullptr, wrong))) << what << ", for the arcs, and nullptr";
    EXPECT_FALSE((is_built_with<G, GT>(node, wrong))) << what << ", for the arcs, and a lambda";
    EXPECT_FALSE((is_built_with<G, GT>(node_f, wrong))) << what << ", for the arcs, and a std::function";
    EXPECT_FALSE((is_built_with<G, GT>(true, wrong))) << what << ", for the arcs, and a flag";
    EXPECT_FALSE((is_built_with<G, GT>(1, wrong))) << what << ", for the arcs, and an integer";
  }

  /// The above, with each kind of function that converts to `bool`
  template <class G, class GT>
  void expect_no_wrong_function()
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    expect_not_taken<G, GT>([] (int) {}, "a lambda that takes an int");
    expect_not_taken<G, GT>([] {}, "a lambda that takes nothing");
    expect_not_taken<G, GT>([] (Node *, Arc *) {}, "a lambda that takes two items");
    expect_not_taken<G, GT>([] (int) mutable {}, "a mutable lambda");
    expect_not_taken<G, GT>([] (int) noexcept {}, "a lambda that does not throw");
    const auto constant = [] (int) {};
    expect_not_taken<G, GT>(constant, "a const lambda");
    expect_not_taken<G, GT>(&takes_an_int, "a pointer to a function");
    expect_not_taken<G, GT>(takes_an_int, "the name of a function");

    // That of the other item
    auto node = [] (Node *) {};
    auto arc = [] (Arc *) {};
    EXPECT_FALSE((is_built_with<G, GT>(arc))) << "a function of an arc, for the nodes";
    EXPECT_FALSE((is_built_with<G, GT>(arc, node))) << "the two functions, each in the place of the other";
    EXPECT_FALSE((is_built_with<G, GT>(node, node))) << "a function of a node, for the arcs";
    EXPECT_FALSE((is_built_with<G, GT>(&count_arc<GT>))) << "a pointer to a function of an arc, for the nodes";
    EXPECT_TRUE((is_built_with<G, GT>(node, arc)));
  }
}

// A lambda without captures and a pointer to a function convert to bool: one
// that cannot be called on an item was taken for the flag true, and never
// called. No guard is built with it
TYPED_TEST(GuardFunctions, AFunctionOfSomethingElseIsNotTakenForAFlag)
{
  expect_no_wrong_function<Cookie_Guard<TypeParam>, TypeParam>();
  expect_no_wrong_function<Cookie_Saver<TypeParam>, TypeParam>();
}

namespace
{
  /// Expects that no guard of the class G takes node, a function of a node,
  /// nor arc, one of an arc, with a flag in the other place
  template <class G, class GT, class NF, class AF>
  void expect_not_beside_a_flag(NF && node, AF && arc, const std::string & what)
  {
    int x = 0;
    int * pointer = &x;
    const auto check = [&] (auto flag, const char * name)
      {
        EXPECT_FALSE((is_built_with<G, GT>(node, flag))) << what << ", for the nodes, and " << name;
        EXPECT_FALSE((is_built_with<G, GT>(flag, arc))) << what << ", for the arcs, and " << name;
      };
    check(true, "a bool");
    check(0, "an integer");
    check(0.5, "a number");
    check(pointer, "a pointer to an object");
    check(std::false_type(), "std::false_type");
    check(Flag_With_A_Call(), "a class with an operator bool");
    EXPECT_TRUE((is_built_with<G, GT>(node))) << what << ", for the nodes alone";
    EXPECT_TRUE((is_built_with<G, GT>(node, nullptr))) << what << ", for the nodes, and nullptr";
    EXPECT_TRUE((is_built_with<G, GT>(nullptr, arc))) << what << ", for the arcs, and nullptr";
    EXPECT_TRUE((is_built_with<G, GT>(node, arc))) << what << ", for the nodes and for the arcs";
  }

  /// The above, with each kind of function
  template <class G, class GT>
  void expect_no_function_beside_a_flag()
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;
    int state = 0; // a capture
    const auto node = [] (Node *) {};
    const auto arc = [] (Arc *) {};
    expect_not_beside_a_flag<G, GT>([] (Node *) {}, [] (Arc *) {}, "a lambda");
    expect_not_beside_a_flag<G, GT>(node, arc, "a const lambda");
    expect_not_beside_a_flag<G, GT>([] (Node *) mutable {}, [] (Arc *) mutable {}, "a mutable lambda");
    expect_not_beside_a_flag<G, GT>([] (Node *) noexcept {}, [] (Arc *) noexcept {}, "a lambda that does not throw");
    expect_not_beside_a_flag<G, GT>(&count_node<GT>, &count_arc<GT>, "a pointer to a function");
    expect_not_beside_a_flag<G, GT>(count_node<GT>, count_arc<GT>, "the name of a function");

    // These do not convert to bool
    expect_not_beside_a_flag<G, GT>([] (auto *) {}, [] (auto *) {}, "a generic lambda");
    expect_not_beside_a_flag<G, GT>([&state] (Node *) { ++state; }, [&state] (Arc *) { ++state; },
                                    "a lambda with captures");
    expect_not_beside_a_flag<G, GT>(std::function<void(Node *)>(node), std::function<void(Arc *)>(arc),
                                    "a std::function");
  }

  /// Converts to a std::function and is not one, nor can be called
  template <class Item>
  struct Gives_A_Function
  {
    void (*function)(Item *);

    operator std::function<void(Item *)>() const { return function; }
  };

  /// Converts to `bool` by its own operator, and can be called on a node
  template <class GT>
  struct Flag_That_Takes_A_Node
  {
    operator bool() const { return true; }
    void operator()(typename GT::Node *) const { ++Counts::nodes; }
  };
}

// Beside a flag, a function of a node or of an arc was taken for the flag
// true, and never called. No guard is built with the two
TYPED_TEST(GuardFunctions, AFunctionBesideAFlagIsNotTakenForAnother)
{
  expect_no_function_beside_a_flag<Cookie_Guard<TypeParam>, TypeParam>();
  expect_no_function_beside_a_flag<Cookie_Saver<TypeParam>, TypeParam>();
}

// What is beside a function and is not a flag is taken as before, and so is
// a class with an operator bool beside a flag, even if it can be called
TYPED_TEST(GuardFunctions, WhatIsBesideAFunctionAndIsNotAFlagIsStillTaken)
{
  using Node = typename TypeParam::Node;
  using Arc = typename TypeParam::Arc;
  using Fixture = TestFixture;
  const auto check = [] (auto with)
    {
      auto node = [] (Node *) { ++Counts::nodes; };
      auto arc = [] (Arc *) { ++Counts::arcs; };
      const Gives_A_Function<Node> gives_node{&count_node<TypeParam>};
      const Gives_A_Function<Arc> gives_arc{&count_arc<TypeParam>};
      EXPECT_EQ(with(node, gives_arc), Fixture::Both) << "a lambda, and what converts to a std::function";
      EXPECT_EQ(with(gives_node, arc), Fixture::Both) << "what converts to a std::function, and a lambda";
      EXPECT_EQ(with(Flag_That_Takes_A_Node<TypeParam>(), false), (Done{true, true, false, 0, 0}))
        << "a class with an operator bool that can be called on a node, and a flag";
    };
  check([] (auto... args) { return guard_with<TypeParam>(args...); });
  check([] (auto... args) { return saver_with<TypeParam>(args...); });
}

// What converts to bool and is not a function is a flag, as before
TYPED_TEST(GuardFunctions, WhatIsNotAFunctionIsStillAFlag)
{
  int x = 0;
  int * pointer = &x;
  int * null = nullptr;
  const auto check = [pointer, null] (auto with)
    {
      EXPECT_EQ(with(std::true_type(), std::false_type()), (Done{true, true, false, 0, 0})) << "std::true_type";
      EXPECT_EQ(with(std::false_type(), std::true_type()), (Done{true, false, true, 0, 0})) << "std::false_type";
      EXPECT_EQ(with(Flag_With_A_Call(), false), (Done{true, true, false, 0, 0})) << "a class with an operator bool";
      EXPECT_EQ(with(false, Flag_With_A_Call()), (Done{true, false, true, 0, 0})) << "a class with an operator bool";
      EXPECT_EQ(with(pointer, null), (Done{true, true, false, 0, 0})) << "pointers to an object";
      EXPECT_EQ(with(null, pointer), (Done{true, false, true, 0, 0})) << "pointers to an object";
      EXPECT_EQ(with(0.5, 0.0), (Done{true, true, false, 0, 0})) << "numbers";
    };
  check([] (auto... args) { return guard_with<TypeParam>(args...); });
  check([] (auto... args) { return saver_with<TypeParam>(args...); });
}

// =============================================================================
// The examples of the documentation, as cookie_guard.H writes them
// =============================================================================

namespace
{
  // The data of the examples, which counts those that live
  struct My_Data
  {
    static inline long long alive = 0;

    My_Data() { ++alive; }
    My_Data(const My_Data &) { ++alive; }
    My_Data & operator=(const My_Data &) = default;
    ~My_Data() { --alive; }
  };

  using Temp_Data = My_Data;
  using MyNodeData = My_Data;
  using MyArcData = My_Data;
  using TempData = My_Data;

  // What stands for the logic of an algorithm: it throws at its call
  // number fail_at, counted from 1, or never if fail_at is 0
  struct Step
  {
    size_t fail_at, calls = 0;

    void operator()()
    {
      if (++calls == fail_at)
        throw std::runtime_error("the algorithm fails");
    }
  };

  // The example of the file for Cookie_Guard
  template <class GT>
  void my_algorithm(GT & g, Step & step)
  {
    Array<My_Data> data = Array<My_Data>::create(g.get_num_nodes());
    Cookie_Guard<GT> guard(g);  // will clear cookies on exit

    // Use cookies for algorithm...
    size_t i = 0;
    g.for_each_node([&data, &i] (auto p) { NODE_COOKIE(p) = &data(i++); });

    step(); // ... algorithm logic that might throw ...

  } // guard destructor clears all cookies, before data goes

  // The example of the file for Cookie_Saver
  template <class GT>
  void nested_algorithm(GT & g, Step & step)
  {
    Array<Temp_Data> data = Array<Temp_Data>::create(g.get_num_nodes());

    // Another algorithm already stored data in cookies
    Cookie_Saver<GT> saver(g);  // saves current cookies

    // Now we can use cookies freely
    size_t i = 0;
    g.for_each_node([&data, &i] (auto p) { NODE_COOKIE(p) = &data(i++); });

    step(); // ... do work that might throw ...

  } // saver destructor restores original cookies, before data goes

  // The example of the constructor of Cookie_Guard with deleters, and an
  // algorithm that allocates the data of each node and arc
  template <class GT>
  void algorithm_with_deleters(GT & g, Step & step)
  {
    using Node = typename GT::Node;
    using Arc = typename GT::Arc;

    g.reset_cookie_nodes(); // nothing of another algorithm for the deleters
    g.reset_cookie_arcs();
    Cookie_Guard<GT> guard(g,
      [](Node* p) { delete static_cast<MyNodeData*>(NODE_COOKIE(p)); },
      [](Arc* a) { delete static_cast<MyArcData*>(ARC_COOKIE(a)); }
    );

    for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne())
      {
        step();
        NODE_COOKIE(it.get_curr()) = new MyNodeData;
      }
    for (typename GT::Arc_Iterator it(g); it.has_curr(); it.next_ne())
      {
        step();
        ARC_COOKIE(it.get_curr()) = new MyArcData;
      }
    step();
  }

  // The example of the constructor of Cookie_Saver with a cleanup, and an
  // algorithm that allocates the data of each node
  template <class GT>
  void algorithm_with_cleanup(GT & g, Step & step)
  {
    using Node = typename GT::Node;

    Cookie_Saver<GT> saver(g,
      [](Node* p) { delete static_cast<TempData*>(NODE_COOKIE(p)); },
      nullptr  // no arc cleanup needed
    );
    g.reset_cookie_nodes(); // saved: nothing of another algorithm for the cleanup

    for (typename GT::Node_Iterator it(g); it.has_curr(); it.next_ne())
      {
        step();
        NODE_COOKIE(it.get_curr()) = new TempData;
      }
    step();
  }

  template <class GT>
  struct GuardExamples : public ::testing::Test
  {
    // Calls algorithm(g, step) on a graph whose cookies point to data of
    // somebody else, with the algorithm failing at each of its steps and
    // at none, and checks that no data is lost or freed twice, and that
    // the cookies end as kept says: given back, or cleared
    template <class Algorithm>
    static void check(Algorithm algorithm, const bool kept_nodes, const bool kept_arcs)
    {
      for (size_t fail_at = 0; fail_at <= 8; ++fail_at)
        {
          SCOPED_TRACE("the algorithm fails at its step " + std::to_string(fail_at));
          Path_Graph<GT> graph(3);
          Array<My_Data> of_another = Array<My_Data>::create(5);
          for (size_t i = 0; i < 3; ++i)
            NODE_COOKIE(graph.nodes(i)) = &of_another(i);
          for (size_t j = 0; j < 2; ++j)
            ARC_COOKIE(graph.arcs(j)) = &of_another(3 + j);
          const long long alive = My_Data::alive;

          Step step{fail_at};
          bool thrown = false;
          try
            {
              algorithm(graph.g, step);
            }
          catch (const std::runtime_error &)
            {
              thrown = true;
            }

          EXPECT_EQ(thrown, fail_at != 0 and fail_at <= step.calls);
          EXPECT_EQ(My_Data::alive, alive) << "the data that lives is not that of before";
          for (size_t i = 0; i < 3; ++i)
            EXPECT_EQ(NODE_COOKIE(graph.nodes(i)), kept_nodes ? &of_another(i) : nullptr) << "node " << i;
          for (size_t j = 0; j < 2; ++j)
            EXPECT_EQ(ARC_COOKIE(graph.arcs(j)), kept_arcs ? &of_another(3 + j) : nullptr) << "arc " << j;
        }
    }
  };
}

TYPED_TEST_SUITE(GuardExamples, graph_harness::All_Kinds);

TYPED_TEST(GuardExamples, TheExampleOfTheFileForCookieGuard)
{
  TestFixture::check(my_algorithm<TypeParam>, false, false);
}

TYPED_TEST(GuardExamples, TheExampleOfTheFileForCookieSaver)
{
  TestFixture::check(nested_algorithm<TypeParam>, true, true);
}

// The example of the constructor: two lambdas without captures, which
// before 7.11.2 were ambiguous between the flags and the functions. With
// the cookies set to nullptr first, the deleters free the data of the
// algorithm and nothing else, wherever it fails.
TYPED_TEST(GuardExamples, TheExampleOfTheDeletersFreesOnlyTheDataOfTheAlgorithm)
{
  TestFixture::check(algorithm_with_deleters<TypeParam>, false, false);
}

// With the cookies set to nullptr once they are saved, the cleanup frees
// the data of the algorithm and nothing else, wherever it fails; the
// cookies of the arcs, which it does not save, stay.
TYPED_TEST(GuardExamples, TheExampleOfTheCleanupFreesOnlyTheDataOfTheAlgorithm)
{
  TestFixture::check(algorithm_with_cleanup<TypeParam>, true, true);
}
