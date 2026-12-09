/*
  Aleph-w: Data structures & Algorithms
  Copyright (c) 2026 Leandro Rabindranath Leon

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

/** @file strict_aliasing_cookie_test.cc
 *  @brief Tests of the low-link value kept in the cookie of a node, built
 *         under the rules of strict aliasing.
 *
 *  The algorithms of Tarjan.H and of tpl_cut_nodes.H keep the low-link
 *  value of a node, a `long`, in its cookie, a `void *`. `low<GT>()` gave
 *  the cookie as a reference to `long`. A `long` and a pointer are
 *  different types, so under strict aliasing a compiler may take a write
 *  of the value as unrelated to a read of the cookie, and a write of the
 *  cookie as unrelated to a read of the value.
 *
 *  `low<GT>()` and `set_low<GT>()` now read and write the cookie as the
 *  pointer that it is, and convert the value. With GCC and Clang,
 *  Tests/CMakeLists.txt builds this file with `-O2 -fstrict-aliasing` in
 *  every build type.
 *
 *  Each case reaches one node through two pointers, in a function that is
 *  not inlined: the value goes through one of them and the cookie through
 *  the other. The dimensions, and the classes that cover each one:
 *
 *  - Graph: `List_Graph`, `List_SGraph` and `Array_Graph`, whose nodes
 *    are three different classes.
 *  - Which of the two is written between two accesses to the other: the
 *    value between two reads of the cookie, and the cookie between two
 *    reads of the value; after a read, and after a write.
 *  - Where the write is: in the function that reads, in a function that
 *    is not inlined, and in a loop, with every number of rounds from 0 to
 *    8.
 *  - Value: the smallest and the largest `long`, -1, 0 and 1.
 *
 *  Each test is named after its graph: `StrictAliasingCookie/<graph>.<case>`.
 *
 *  With `low<GT>()` as a reference to `long`, every case but the one of
 *  the values failed with GCC 11 and 13 to 16, and those whose write is
 *  not in a callee, with Clang 14, 18, 20 and 22 too.
 */
# include <cstddef>
# include <cstdint>
# include <limits>
# include <string>
# include <type_traits>
# include <utility>

# include <gtest/gtest.h>

# include <tpl_agraph.H>
# include <tpl_graph.H>
# include <tpl_graph_utils.H>
# include <tpl_sgraph.H>

using namespace Aleph;

#if defined(__GNUC__) || defined(__clang__)
# define ALEPH_TEST_NOINLINE [[gnu::noinline]]
# define ALEPH_TEST_ALWAYS_INLINE [[gnu::always_inline]] inline
#else
# define ALEPH_TEST_NOINLINE
# define ALEPH_TEST_ALWAYS_INLINE inline
#endif

namespace
{
  /// A cookie, read twice
  using Cookies = std::pair<void *, void *>;

  /// A low-link value, read twice
  using Lows = std::pair<long, long>;

  /// The cookie that holds the low-link value `value`.
  void * as_cookie(const long value)
  {
    return reinterpret_cast<void *>(static_cast<std::intptr_t>(value));
  }

  /// The low-link value that the cookie `cookie` holds.
  long as_low(void * cookie)
  {
    return static_cast<long>(reinterpret_cast<std::intptr_t>(cookie));
  }

  /// Stores `value` as the low-link value of `p`.
  template <class GT>
  ALEPH_TEST_ALWAYS_INLINE void put_low(typename GT::Node * p, const long value)
  {
    set_low<GT>(p, value);
  }

  /// put_low(), in a function that is not inlined.
  template <class GT>
  ALEPH_TEST_NOINLINE void put_low_in_callee(typename GT::Node * p,
                                             const long value)
  {
    put_low<GT>(p, value);
  }

  /// Stores `cookie` as the cookie of `p`, in a function that is not
  /// inlined.
  template <class GT>
  ALEPH_TEST_NOINLINE void store_cookie_in_callee(typename GT::Node * p,
                                                  void * cookie)
  {
    NODE_COOKIE(p) = cookie;
  }

  // In what follows, `p` and `same` point to one node: the low-link value
  // goes through `p`, and the cookie through `same`

  /// The cookie before and after `value` is stored as the low-link value.
  template <class GT>
  ALEPH_TEST_NOINLINE Cookies cookie_set_low_cookie(typename GT::Node * p,
                                                    typename GT::Node * same,
                                                    const long value)
  {
    void * const before = NODE_COOKIE(same);
    put_low<GT>(p, value);
    void * const after = NODE_COOKIE(same);
    return { before, after };
  }

  /// cookie_set_low_cookie(), with the value stored by a callee.
  template <class GT>
  ALEPH_TEST_NOINLINE Cookies
  cookie_set_low_in_callee_cookie(typename GT::Node * p,
                                  typename GT::Node * same, const long value)
  {
    void * const before = NODE_COOKIE(same);
    put_low_in_callee<GT>(p, value);
    void * const after = NODE_COOKIE(same);
    return { before, after };
  }

  /// The cookie after `cookie` is stored in it and then `value` is stored
  /// as the low-link value.
  template <class GT>
  ALEPH_TEST_NOINLINE void *
  store_cookie_set_low_cookie(typename GT::Node * p, typename GT::Node * same,
                              void * cookie, const long value)
  {
    NODE_COOKIE(same) = cookie;
    put_low<GT>(p, value);
    return NODE_COOKIE(same);
  }

  /// The low-link value before and after `cookie` is stored in the cookie.
  template <class GT>
  ALEPH_TEST_NOINLINE Lows low_store_cookie_low(typename GT::Node * p,
                                                typename GT::Node * same,
                                                void * cookie)
  {
    const long before = low<GT>(p);
    NODE_COOKIE(same) = cookie;
    const long after = low<GT>(p);
    return { before, after };
  }

  /// low_store_cookie_low(), with the cookie stored by a callee.
  template <class GT>
  ALEPH_TEST_NOINLINE Lows
  low_store_cookie_in_callee_low(typename GT::Node * p,
                                 typename GT::Node * same, void * cookie)
  {
    const long before = low<GT>(p);
    store_cookie_in_callee<GT>(same, cookie);
    const long after = low<GT>(p);
    return { before, after };
  }

  /// The low-link value after `value` is stored as it and then `cookie` is
  /// stored in the cookie.
  template <class GT>
  ALEPH_TEST_NOINLINE long set_low_store_cookie_low(typename GT::Node * p,
                                                    typename GT::Node * same,
                                                    const long value,
                                                    void * cookie)
  {
    put_low<GT>(p, value);
    NODE_COOKIE(same) = cookie;
    return low<GT>(p);
  }

  /// The sum of the cookies, as low-link values, read after each of the
  /// values from 1 to `n` is stored as the low-link value: n (n + 1) / 2.
  template <class GT>
  ALEPH_TEST_NOINLINE long sum_cookies_after_lows(typename GT::Node * p,
                                                  typename GT::Node * same,
                                                  const long n)
  {
    long sum = 0;
    for (long k = 1; k <= n; ++k)
      {
        put_low<GT>(p, k);
        sum += as_low(NODE_COOKIE(same));
      }
    return sum;
  }

  /// The sum of the low-link values read after each of the values from 1
  /// to `n` is stored, as a cookie, in the cookie: n (n + 1) / 2.
  template <class GT>
  ALEPH_TEST_NOINLINE long sum_lows_after_cookies(typename GT::Node * p,
                                                  typename GT::Node * same,
                                                  const long n)
  {
    long sum = 0;
    for (long k = 1; k <= n; ++k)
      {
        NODE_COOKIE(same) = as_cookie(k);
        sum += low<GT>(p);
      }
    return sum;
  }

  /// The values of the cases: the ends of `long`, and those around zero.
  constexpr long Values[] = { std::numeric_limits<long>::min(), -1, 0, 1,
                              std::numeric_limits<long>::max() };

  /// The tests of one graph, with one node of it.
  template <class GT>
  class StrictAliasingCookie : public ::testing::Test
  {
  protected:
    GT g;                                         ///< The graph
    typename GT::Node * node = g.insert_node(7);  ///< Its node
    long anchor = 0;                              ///< Something to point to
    void * const cookie = &anchor;                ///< A cookie that points
  };

  using List_G = List_Graph<Graph_Node<long>, Graph_Arc<long>>;
  using List_SG = List_SGraph<Graph_Snode<long>, Graph_Sarc<long>>;
  using Array_G = Array_Graph<Graph_Anode<long>, Graph_Aarc<long>>;

  /// The names of the graphs, for the names of the tests.
  struct Graph_Name
  {
    /// The name of the graph `GT`.
    template <class GT>
    static std::string GetName(int)
    {
      if (std::is_same_v<GT, List_G>)
        return "List_Graph";
      return std::is_same_v<GT, List_SG> ? "List_SGraph" : "Array_Graph";
    }
  };

  using Graphs = ::testing::Types<List_G, List_SG, Array_G>;
}

TYPED_TEST_SUITE(StrictAliasingCookie, Graphs, Graph_Name);

// A low-link value is read as it was stored
TYPED_TEST(StrictAliasingCookie, ValuesRoundTrip)
{
  for (const long value : Values)
    {
      set_low<TypeParam>(this->node, value);
      EXPECT_EQ(low<TypeParam>(this->node), value);
      EXPECT_EQ(NODE_COOKIE(this->node), as_cookie(value));
    }
}

// A read of the cookie sees the low-link value stored after another read
TYPED_TEST(StrictAliasingCookie, CookieSetLowCookie)
{
  for (const long value : Values)
    {
      NODE_COOKIE(this->node) = this->cookie;
      EXPECT_EQ(cookie_set_low_cookie<TypeParam>(this->node, this->node, value),
                Cookies(this->cookie, as_cookie(value))) << value;
    }
}

// ... and the one that a callee stored
TYPED_TEST(StrictAliasingCookie, CookieSetLowInCalleeCookie)
{
  for (const long value : Values)
    {
      NODE_COOKIE(this->node) = this->cookie;
      EXPECT_EQ(cookie_set_low_in_callee_cookie<TypeParam>(this->node,
                                                           this->node, value),
                Cookies(this->cookie, as_cookie(value))) << value;
    }
}

// ... and the one stored after a write of the cookie
TYPED_TEST(StrictAliasingCookie, StoreCookieSetLowCookie)
{
  for (const long value : Values)
    EXPECT_EQ(store_cookie_set_low_cookie<TypeParam>(this->node, this->node,
                                                     this->cookie, value),
              as_cookie(value)) << value;
}

// A read of the low-link value sees the cookie stored after another read
TYPED_TEST(StrictAliasingCookie, LowStoreCookieLow)
{
  for (const long value : Values)
    {
      set_low<TypeParam>(this->node, value);
      EXPECT_EQ(low_store_cookie_low<TypeParam>(this->node, this->node,
                                                this->cookie),
                Lows(value, as_low(this->cookie))) << value;
    }
}

// ... and the one that a callee stored
TYPED_TEST(StrictAliasingCookie, LowStoreCookieInCalleeLow)
{
  for (const long value : Values)
    {
      set_low<TypeParam>(this->node, value);
      EXPECT_EQ(low_store_cookie_in_callee_low<TypeParam>(this->node,
                                                          this->node,
                                                          this->cookie),
                Lows(value, as_low(this->cookie))) << value;
    }
}

// ... and the one stored after a write of the low-link value
TYPED_TEST(StrictAliasingCookie, SetLowStoreCookieLow)
{
  for (const long value : Values)
    EXPECT_EQ(set_low_store_cookie_low<TypeParam>(this->node, this->node,
                                                  value, this->cookie),
              as_low(this->cookie)) << value;
}

// In a loop, each read of the cookie sees the low-link value of its round
TYPED_TEST(StrictAliasingCookie, CookiesAfterLowsInLoop)
{
  for (long n = 0; n <= 8; ++n)
    {
      NODE_COOKIE(this->node) = this->cookie;
      EXPECT_EQ(sum_cookies_after_lows<TypeParam>(this->node, this->node, n),
                n*(n + 1)/2) << n;
    }
}

// ... and each read of the low-link value sees the cookie of its round
TYPED_TEST(StrictAliasingCookie, LowsAfterCookiesInLoop)
{
  for (long n = 0; n <= 8; ++n)
    {
      set_low<TypeParam>(this->node, -1);
      EXPECT_EQ(sum_lows_after_cookies<TypeParam>(this->node, this->node, n),
                n*(n + 1)/2) << n;
    }
}
