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
 * @file random_structures_test.cc
 * @brief The randomized structures make, for a seed, what they made with GSL.
 *
 * The treaps, the randomized trees, the skip lists, the random queue and the
 * interval trees took their numbers from GSL, and take them now from a
 * Gsl_Compatible_Rng. For six seeds, the shapes of the trees with their
 * priorities, the levels of the skip lists, the order of a random queue and
 * the next number of each generator after the operations must be those of
 * before: each line of output is compared, by its FNV-1a hash, with the one
 * of GSL. The deprecated accessors to a `gsl_rng` are checked too.
 *
 * Each structure draws from a Random_Source: without a seed, from a
 * SplitMix64 inside it; with one, from the Mersenne Twister of GSL. The
 * typed tests at the end build, seed, copy, move and swap each of the
 * seven, and look at the generator that each one is left with.
 *
 * tpl_skipList.H makes the header node of a SkipList with a zero-sized array
 * in a base class, which MSVC rejects, as it rejects skiplist_test, which is
 * not built on Windows: with MSVC, the SkipList is left out.
 */

#include <gtest/gtest.h>
#include <ah-random.H>
#include <ah_init_guard.H>
#include <tpl_dynSkipList.H>
#include <tpl_interval_tree.H>
#include <tpl_rand_tree.H>
#include <tpl_random_queue.H>
#include <tpl_treap.H>
#include <tpl_treapRk.H>

#if defined(_MSC_VER) && !defined(__clang__)
#  define TEST_SKIP_LIST 0
#else
#  define TEST_SKIP_LIST 1
#  include <tpl_skipList.H>
#endif

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

// The heap of malloc() is looked at where glibc reports it and no
// sanitizer replaces malloc(): there, a structure that makes a Mersenne
// Twister is seen to take its bytes
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#  define TEST_UNDER_A_SANITIZER 1
#elif defined(__has_feature)
#  if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || \
      __has_feature(memory_sanitizer)
#    define TEST_UNDER_A_SANITIZER 1
#  endif
#endif
#ifndef TEST_UNDER_A_SANITIZER
#  define TEST_UNDER_A_SANITIZER 0
#endif

#define TEST_SEES_THE_HEAP 0
#if defined(__GLIBC__) && !TEST_UNDER_A_SANITIZER
#  if __GLIBC_PREREQ(2, 33)
#    include <malloc.h>
#    undef TEST_SEES_THE_HEAP
#    define TEST_SEES_THE_HEAP 1
#  endif
#endif

// The tests call on purpose the deprecated accessors of the structures:
// rng(), gsl_rng_object() and get_rng()
#if defined(__GNUC__)
#  pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#  pragma warning(disable: 4996)
#endif

using namespace Aleph;

#if TEST_SKIP_LIST
// The sentinel key of a skip list of int, which its user gives
template <>
int SkipList<int, int>::Node::computeMaxKey() noexcept
{
  return std::numeric_limits<int>::max();
}
#endif

namespace
{
  // a fixed scramble of 0 .. n - 1
  std::vector<int> keys(const int n)
  {
    std::vector<int> k(n);
    for (int i = 0; i < n; ++i)
      k[i] = (i * 37 + 11) % n;
    return k;
  }

  void add(std::string & out, const char * fmt, unsigned long a)
  {
    char buf[64];
    std::snprintf(buf, sizeof buf, fmt, a);
    out += buf;
  }

  template <bool Prio, class Node>
  void pre(Node * p, std::string & out)
  {
    if (p == Node::NullPtr)
      return;
    add(out, " %lu", static_cast<unsigned long>(KEY(p)));
    if constexpr (Prio)
      add(out, "/%lu", static_cast<unsigned long>(PRIO(p)));
    pre<Prio>(LLINK(p), out);
    pre<Prio>(RLINK(p), out);
  }

  void interval_pre(Interval_Tree<int>::Node * p, std::string & out)
  {
    if (p == Interval_Tree<int>::Node::NullPtr)
      return;
    char buf[64];
    std::snprintf(buf, sizeof buf, " [%d,%d]/%lu", KEY(p).low, KEY(p).high,
                  static_cast<unsigned long>(PRIO(p)));
    out += buf;
    interval_pre(LLINK(p), out);
    interval_pre(RLINK(p), out);
  }

  std::uint64_t fnv1a(const std::string & s)
  {
    std::uint64_t h = 0xcbf29ce484222325ULL;
    for (const unsigned char c : s)
      {
        h ^= c;
        h *= 0x100000001b3ULL;
      }
    return h;
  }

  // The lines of output for a seed: the seed, and then each structure
  std::vector<std::string> lines_for(const unsigned long s)
  {
    std::vector<std::string> lines;
    std::string out = "== seed ";
    add(out, "%lu", s);
    lines.push_back(out);

    {
      Treap<int> t(s);
      for (int k : keys(40))
        t.insert(new Treap<int>::Node(k));
      out = "treap:";
      pre<true>(t.getRoot(), out);
      add(out, " next %lu", t.rng().get());
      lines.push_back(out);
      destroyRec(t.getRoot());
    }
    {
      Treap_Rk<int> t(s);
      for (int k : keys(40))
        t.insert(new Treap_Rk<int>::Node(k));
      out = "treap_rk:";
      pre<true>(t.getRoot(), out);
      lines.push_back(out);
      destroyRec(t.getRoot());
    }
    {
      Rand_Tree<int> t(static_cast<unsigned int>(s));
      for (int k : keys(60))
        t.insert(new Rand_Tree<int>::Node(k));
      for (int k = 0; k < 60; k += 7)
        delete t.remove(k);
      out = "rand_tree:";
      pre<false>(t.getRoot(), out);
      add(out, " next %lu", t.rng().get());
      lines.push_back(out);
      destroyRec(t.getRoot());
    }
    {
#if TEST_SKIP_LIST
      SkipList<int, int> l(s);
      out = "skiplist:";
      for (int i = 0; i < 64; ++i)
        add(out, " %lu", static_cast<unsigned long>(l.generateRandomLevel()));
      l.set_seed(s + 777);
      for (int i = 0; i < 64; ++i)
        add(out, " %lu", static_cast<unsigned long>(l.generateRandomLevel()));
#else
      out.clear(); // no SkipList: an empty line, which is not compared
#endif
      lines.push_back(out);
    }
    {
      DynSkipList<int> l(s);
      for (int k : keys(200))
        l.insert(k);
      out = "dynskiplist: next ";
      add(out, "%lu", l.rng().get());
      l.set_seed(s + 5);
      for (int k = 200; k < 260; ++k)
        l.insert(k);
      add(out, " next %lu", l.rng().get());
      lines.push_back(out);
    }
    {
      Random_Set<int> q;
      q.set_seed(s);
      for (int k = 0; k < 50; ++k)
        q.append(k);
      out = "random_set:";
      for (int k = 0; k < 20; ++k)
        add(out, " %lu", static_cast<unsigned long>(q.get()));
      for (int k = 50; k < 60; ++k)
        q.put(k);
      while (not q.is_empty())
        add(out, " %lu", static_cast<unsigned long>(q.get()));
      add(out, " next %lu", q.rng().get());
      lines.push_back(out);
    }
    {
      Interval_Tree<int> t(s);
      for (int k : keys(30))
        t.insert(new Interval_Tree<int>::Node(Interval<int>(k, k + (k % 5))));
      out = "interval_tree:";
      interval_pre(t.getRoot(), out);
      add(out, " next %lu", t.rng().get());
      lines.push_back(out);
      destroyRec(t.getRoot());
    }
    return lines;
  }
} // namespace

TEST(RandomStructures, WhatTheyMadeWithGsl)
{
  // The hashes of the lines that the structures gave with GSL
  static const std::uint64_t golden[] = {
    // seed 0: the line of the seed, treap, treap_rk, rand_tree, skiplist,
    // dynskiplist, random_set and interval_tree
    0xbf6aeb12f149fed4ULL, 0xaf0b5ce48c61a393ULL, 0x1d6615e62a03143dULL,
    0x6a2166086b45a98cULL, 0x6c63d3b271929409ULL, 0xd12483814d06e78eULL,
    0xb24574a6225d43afULL, 0x7cf954f63b5b566cULL,
    // seed 1: the line of the seed, treap, treap_rk, rand_tree, skiplist,
    // dynskiplist, random_set and interval_tree
    0xbf6aec12f14a0087ULL, 0x9278d4c463049723ULL, 0x4a4d7bcbd6401c76ULL,
    0xc799efa20f1ddcc9ULL, 0x7d0232dce7b87affULL, 0xe9fc8e3d9141e44bULL,
    0x348d2efb0da28b7dULL, 0xe155284b0cd406abULL,
    // seed 12345: the line of the seed, treap, treap_rk, rand_tree, skiplist,
    // dynskiplist, random_set and interval_tree
    0x118e2e24d31a4c4fULL, 0x9371ee5b6011fe82ULL, 0x023bbd9db1128c32ULL,
    0x73f6f6e38ba2c668ULL, 0x99c9ec1e34beceadULL, 0x9a7271d69b2bb3f2ULL,
    0xc2282e94fa57e861ULL, 0x279881ccaeee8bb8ULL,
    // seed 4294967294: the line of the seed, treap, treap_rk, rand_tree, skiplist,
    // dynskiplist, random_set and interval_tree
    0x0d24555385f3f048ULL, 0x4f9361527a9e7f0bULL, 0xd30abfc5d0c391a5ULL,
    0xbd37d372779f3bccULL, 0x799d90ae07e107c6ULL, 0xc197f84291991cd4ULL,
    0xb18163959293eb53ULL, 0x25c23e87534c6092ULL,
    // seed 4294967295: the line of the seed, treap, treap_rk, rand_tree, skiplist,
    // dynskiplist, random_set and interval_tree
    0x0d24565385f3f1fbULL, 0xaf0b5ce48c61a393ULL, 0x1d6615e62a03143dULL,
    0x6a2166086b45a98cULL, 0x653c1a017fdf92a8ULL, 0x098538cb93321526ULL,
    0x57f5924f1a57c31bULL, 0x7cf954f63b5b566cULL,
    // seed 4294967301: the line of the seed, treap, treap_rk, rand_tree, skiplist,
    // dynskiplist, random_set and interval_tree
    0x042cb55380c9916dULL, 0x521310421689f20dULL, 0x4f50ad59636c17e3ULL,
    0xdcef84f3309fdf82ULL, 0xfe21fd5f50f37f28ULL, 0xbe5611ca7fbc90b9ULL,
    0xf18df4da3be551c4ULL, 0x491cadffd8e29cefULL,
  };

  // The last seed, above 32 bits, exists only where unsigned long has 64:
  // where it has 32, its lines are skipped
  const unsigned long long seeds[] = {0, 1, 12345, 0xfffffffeULL, 0xffffffffULL,
                                      0x100000005ULL};
  const size_t lines_per_seed = 8;
  size_t i = 0;
  for (const unsigned long long s : seeds)
    {
      if (s > std::numeric_limits<unsigned long>::max())
        {
          i += lines_per_seed;
          continue;
        }

      const std::vector<std::string> lines = lines_for(static_cast<unsigned long>(s));
      ASSERT_EQ(lines.size(), lines_per_seed);
      for (const std::string & line : lines)
        {
          ASSERT_LT(i, std::size(golden));
          if (not line.empty()) // that of a structure that is not built
            EXPECT_EQ(fnv1a(line), golden[i]) << line;
          ++i;
        }
    }
  EXPECT_EQ(i, std::size(golden));
}

#if ALEPH_WITH_GSL
TEST(RandomStructures, TheTreapPrioritiesAreTheNumbersOfGsl)
{
  // A treap seeded with s took its priorities, one per insertion, from a
  // gsl_rng_mt19937 seeded with s, through an unsigned int, modulo 2^32 - 1
  for (const unsigned long s : {0UL, 7UL, 0xfffffffeUL, 0xffffffffUL})
    {
      gsl_rng * r = gsl_rng_alloc(gsl_rng_mt19937);
      gsl_rng_set(r, static_cast<unsigned int>(s) % gsl_rng_max(r));
      Treap<int> t(s);
      std::vector<Treap<int>::Node *> nodes;
      for (int k : keys(100))
        {
          nodes.push_back(new Treap<int>::Node(k));
          t.insert(nodes.back());
        }
      for (auto * p : nodes)
        EXPECT_EQ(PRIO(p), gsl_rng_get(r)) << "seed " << s << ", key " << KEY(p);
      destroyRec(t.getRoot());
      gsl_rng_free(r);
    }
}

#  if defined(__GNUC__)
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#  elif defined(_MSC_VER)
#    pragma warning(push)
#    pragma warning(disable: 4996)
#  endif

namespace
{
  // The gsl_rng of a structure acts on its generator: a seed set through it
  // reseeds the generator, and the draws through it are those of a twin
  template <class S>
  void check_adapter(S & s, gsl_rng * r)
  {
    ASSERT_NE(r, nullptr);
    EXPECT_EQ(gsl_rng_min(r), 0UL);
    EXPECT_EQ(gsl_rng_max(r), 0xffffffffUL);
    gsl_rng_set(r, 99);
    EXPECT_EQ(s.rng(), Gsl_Compatible_Rng(99));
    Gsl_Compatible_Rng twin(99);
    for (int i = 0; i < 100; ++i)
      {
        EXPECT_EQ(gsl_rng_uniform_int(r, 1000), twin.uniform_int(1000));
        EXPECT_EQ(gsl_rng_get(r), twin.get());
        EXPECT_EQ(gsl_rng_uniform(r), twin.uniform());
      }
    EXPECT_EQ(s.rng(), twin);
  }
}

TEST(RandomStructures, TheDeprecatedGslRngActsOnTheGenerator)
{
  Treap<int> treap(1);
  check_adapter(treap, treap.gsl_rng_object());
  EXPECT_EQ(treap.gsl_rng_object(), treap.gsl_rng_object()); // made once

  Rand_Tree<int> rand_tree(1);
  check_adapter(rand_tree, rand_tree.gsl_rng_object());

#  if TEST_SKIP_LIST
  SkipList<int, int> skip_list(1UL);
  check_adapter(skip_list, skip_list.gsl_rng_object());
#  endif

  DynSkipList<int> dyn_skip_list(1UL);
  check_adapter(dyn_skip_list, dyn_skip_list.gsl_rng_object());

  Random_Set<int> random_set;
  check_adapter(random_set, random_set.get_rng());

  Interval_Tree<int> interval_tree(1);
  check_adapter(interval_tree, interval_tree.gsl_rng_object());
}

TEST(RandomStructures, TheDeprecatedGslRngFollowsItsGenerator)
{
  // after a swap, the gsl_rng of a treap reads from the generator that went
  // to the other one, as the gsl_rng itself went before
  Treap<int> a(1), b(2);
  gsl_rng * ra = a.gsl_rng_object();
  a.swap(b);
  Gsl_Compatible_Rng twin = b.rng();
  EXPECT_EQ(twin, Gsl_Compatible_Rng(1));
  EXPECT_EQ(gsl_rng_get(ra), twin.get());
  EXPECT_EQ(b.rng(), twin);
}

TEST(RandomStructures, TheDeprecatedGslRngCopiesSavesAndRestoresTheGenerator)
{
  // its state is the generator, which GSL copies, saves and restores by its
  // bytes
  Treap<int> t(7);
  gsl_rng * r = t.gsl_rng_object();
  EXPECT_EQ(gsl_rng_size(r), sizeof(Gsl_Compatible_Rng));
  EXPECT_EQ(gsl_rng_state(r), static_cast<void *>(&t.rng()));

  // a clone goes on with the same numbers, on its own
  gsl_rng * c = gsl_rng_clone(r);
  ASSERT_NE(c, nullptr);
  for (int i = 0; i < 1000; ++i)
    ASSERT_EQ(gsl_rng_get(c), gsl_rng_get(r)) << "at " << i;
  (void) gsl_rng_get(c);
  EXPECT_FALSE(*static_cast<const Gsl_Compatible_Rng *>(gsl_rng_state(c)) == t.rng());
  gsl_rng_free(c);

  // saved, advanced and restored, the generator of the treap gives the
  // same numbers again. Not with MSVC or clang-cl: their FILE is one of
  // the UCRT, which the GSL of MSYS2, of another C runtime, cannot write
#  if !defined(_MSC_VER)
  std::FILE * f = std::tmpfile();
  ASSERT_NE(f, nullptr);
  ASSERT_EQ(gsl_rng_fwrite(f, r), 0);
  const Gsl_Compatible_Rng saved = t.rng();
  std::vector<unsigned long> next(100);
  for (auto & x : next)
    x = t.rng().get();
  std::rewind(f);
  ASSERT_EQ(gsl_rng_fread(f, r), 0);
  std::fclose(f);
  EXPECT_EQ(t.rng(), saved);
  for (const auto x : next)
    EXPECT_EQ(gsl_rng_get(r), x);
#  endif

  // gsl_rng_memcpy() copies the generator of a treap into that of another
  Treap<int> u(8);
  ASSERT_EQ(gsl_rng_memcpy(u.gsl_rng_object(), r), 0);
  EXPECT_EQ(u.rng(), t.rng());
}

TEST(RandomStructures, TheDeprecatedGslRngIsMadeOnceFromSeveralThreads)
{
  // the gsl_rng of a const structure, which gsl_rng_object() makes the
  // first time, is one even if several threads ask for it at once
  for (int round = 0; round < 50; ++round)
    {
      const Interval_Tree<int> t(9);
      std::vector<gsl_rng *> got(4, nullptr);
      std::vector<std::thread> threads;
      for (size_t k = 0; k < got.size(); ++k)
        threads.emplace_back([&t, &got, k] { got[k] = t.gsl_rng_object(); });
      for (auto & th : threads)
        th.join();
      for (gsl_rng * p : got)
        ASSERT_EQ(p, got[0]) << "round " << round;
      EXPECT_EQ(gsl_rng_state(got[0]), static_cast<void *>(&t.rng()));
    }
}

#  if defined(__GNUC__)
#    pragma GCC diagnostic pop
#  elif defined(_MSC_VER)
#    pragma warning(pop)
#  endif
#else
// Without GSL (ALEPH_WITH_GSL is 0), the cases that compare with it
// report SKIPPED instead of disappearing from the run, as
// docs/ci_sanitizer_policy.md asks of a case that a configuration
// cannot run; the hashes of the other cases stand for GSL
TEST(RandomStructures, TheTreapPrioritiesAreTheNumbersOfGsl)
{
  GTEST_SKIP() << "without GSL (ALEPH_WITH_GSL is 0)";
}

TEST(RandomStructures, TheDeprecatedGslRngActsOnTheGenerator)
{
  GTEST_SKIP() << "without GSL (ALEPH_WITH_GSL is 0)";
}

TEST(RandomStructures, TheDeprecatedGslRngFollowsItsGenerator)
{
  GTEST_SKIP() << "without GSL (ALEPH_WITH_GSL is 0)";
}

TEST(RandomStructures, TheDeprecatedGslRngCopiesSavesAndRestoresTheGenerator)
{
  GTEST_SKIP() << "without GSL (ALEPH_WITH_GSL is 0)";
}

TEST(RandomStructures, TheDeprecatedGslRngIsMadeOnceFromSeveralThreads)
{
  GTEST_SKIP() << "without GSL (ALEPH_WITH_GSL is 0)";
}
#endif // ALEPH_WITH_GSL

TEST(RandomStructures, MovesAndSwapsKeepTheGenerators)
{
  Rand_Tree<int> a(5);
  const Gsl_Compatible_Rng twin = a.rng();
  Rand_Tree<int> b(std::move(a));
  EXPECT_EQ(b.rng(), twin);

  Rand_Tree<int> c(6);
  c = std::move(b);
  EXPECT_EQ(c.rng(), twin);

  DynSkipList<int> d(7UL), e(8UL);
  d.swap(e);
  EXPECT_EQ(d.rng(), Gsl_Compatible_Rng(8));
  EXPECT_EQ(e.rng(), Gsl_Compatible_Rng(7));

  // a copy of a DynSkipList makes its own generator; a copy assignment
  // keeps the one of the target
  DynSkipList<int> f(9UL);
  f.insert(1);
  const Gsl_Compatible_Rng before = f.rng();
  DynSkipList<int> g(10UL);
  f = g;
  EXPECT_EQ(f.rng(), before);

  Random_Set<int> q, r;
  q.set_seed(3);
  r.set_seed(4);
  q.swap(r);
  EXPECT_EQ(q.rng(), Gsl_Compatible_Rng(4));
  EXPECT_EQ(r.rng(), Gsl_Compatible_Rng(3));
  Random_Set<int> moved(std::move(q));
  EXPECT_EQ(moved.rng(), Gsl_Compatible_Rng(4));
}

namespace
{
  // One of two treaps, by value: the copy cannot be elided, so that the one
  // returned is moved
  template <class Tree>
  Tree one_of_two(const bool first, typename Tree::Node * p, Gsl_Compatible_Rng & twin)
  {
    Tree a(12), b(13);
    Tree & t = first ? a : b;
    t.insert(p);
    twin = t.rng();
    if (first)
      return a;
    return b;
  }

  // Whether the root of a treap is in the treap, and not in the one that it
  // was moved from
  template <class Tree>
  bool owns_its_root(Tree & t)
  {
    const auto self = reinterpret_cast<std::uintptr_t>(&t);
    const auto root = reinterpret_cast<std::uintptr_t>(&t.getRoot());
    return root >= self and root < self + sizeof(t);
  }

  template <class Tree>
  void check_moves()
  {
    for (const bool first : {true, false})
      {
        typename Tree::Node n1(1), n2(2);
        Gsl_Compatible_Rng twin;
        Tree t = one_of_two<Tree>(first, &n1, twin);
        EXPECT_TRUE(owns_its_root(t));
        EXPECT_EQ(t.rng(), twin);
        EXPECT_EQ(t.search(1), &n1);
        t.insert(&n2);
        EXPECT_EQ(t.search(2), &n2);

        Tree u(std::move(t));
        EXPECT_TRUE(owns_its_root(u));
        EXPECT_EQ(u.search(1), &n1);
        EXPECT_EQ(u.search(2), &n2);
        EXPECT_EQ(t.getRoot(), Tree::Node::NullPtr);

        // the moved one takes nodes and a generator again by a swap
        Tree v(14);
        t.swap(v);
        EXPECT_EQ(t.rng(), Gsl_Compatible_Rng(14));
        EXPECT_EQ(v.getRoot(), Tree::Node::NullPtr);
      }
  }
} // namespace

TEST(RandomStructures, AMovedTreapTakesItsNodesAndItsGenerator)
{
  // before, a move was a copy: the treap kept the head of the one that it
  // came from, and both freed the same gsl_rng
  check_moves<Treap<int>>();
  check_moves<Treap_Rk<int>>();
}

TEST(RandomStructures, TheSeedsAreTakenAsForGsl)
{
  // through an unsigned int, modulo 2^32 - 1, in the constructors of the
  // treaps and of the interval tree; set_seed() takes the seed as is
  Treap<int> t(0xffffffffUL);
  EXPECT_EQ(t.rng(), Gsl_Compatible_Rng(0)); // 2^32 - 1 modulo itself
  t.set_seed(0xffffffffUL);
  EXPECT_EQ(t.rng(), Gsl_Compatible_Rng(0xffffffffUL));

  Interval_Tree<int> it(0xffffffffUL);
  EXPECT_EQ(it.rng(), Gsl_Compatible_Rng(0));

  // the randomized tree and the skip lists, modulo 2^32 - 1 also in set_seed()
  // of the randomized tree
  Rand_Tree<int> rt(0xffffffffU);
  EXPECT_EQ(rt.rng(), Gsl_Compatible_Rng(0));
  rt.set_seed(0xffffffffUL);
  EXPECT_EQ(rt.rng(), Gsl_Compatible_Rng(0));

#if TEST_SKIP_LIST
  SkipList<int, int> sl(0xffffffffUL);
  EXPECT_EQ(sl.rng(), Gsl_Compatible_Rng(0));
  sl.set_seed(0xffffffffUL);
  EXPECT_EQ(sl.rng(), Gsl_Compatible_Rng(0xffffffffUL));
#endif
}

// ---------------------------------------------------------------------------
// The source of random numbers of each structure
// ---------------------------------------------------------------------------

namespace
{
  using Engine = Random_Source::Engine;

  // The seed that the Mersenne Twister of a structure takes for the seed
  // of its constructor or of its set_seed(), as each one took it for GSL
  unsigned long through_an_unsigned_int(const unsigned long s)
  {
    return static_cast<unsigned int>(s) % 0xffffffffUL;
  }

  unsigned long modulo_the_greatest_number(const unsigned long s) { return s % 0xffffffffUL; }

  unsigned long as_it_is(const unsigned long s) { return s; }

  // What the tests need of each randomized structure: how it is built with
  // a seed, in place, as some cannot be moved; the seeds that it takes;
  // how it takes an item; whether it is right; a line with what it holds,
  // if that depends on its numbers; and how the nodes that it does not
  // own are freed
  template <class S> struct Randomized;

  // The trees that take and give nodes
  template <class Tree, bool Priorities>
  struct Of_A_Tree
  {
    static void build_with_seed(std::optional<Tree> & tree, const unsigned long s)
    {
      tree.emplace(s);
    }
    static unsigned long seed_of_the_constructor(const unsigned long s)
    {
      return through_an_unsigned_int(s);
    }
    static unsigned long seed_of_set_seed(const unsigned long s) { return as_it_is(s); }
    static void put(Tree & tree, const int k) { (void) tree.insert(new typename Tree::Node(k)); }
    static bool is_right(const Tree & tree) { return tree.verify(); }
    static std::string shape(Tree & tree)
    {
      std::string out;
      pre<Priorities>(tree.getRoot(), out);
      return out;
    }
    static void empty(Tree & tree) { destroyRec(tree.getRoot()); }
    static constexpr bool has_a_shape = true;
    // read only where the heap of malloc() is seen
    [[maybe_unused]] static constexpr bool allocates_when_built = false;
  };

  template <> struct Randomized<Treap<int>> : Of_A_Tree<Treap<int>, true> {};

  template <> struct Randomized<Treap_Rk<int>> : Of_A_Tree<Treap_Rk<int>, true> {};

  template <> struct Randomized<Rand_Tree<int>> : Of_A_Tree<Rand_Tree<int>, false>
  {
    static void build_with_seed(std::optional<Rand_Tree<int>> & tree, const unsigned long s)
    {
      tree.emplace(static_cast<unsigned int>(s));
    }
    static unsigned long seed_of_set_seed(const unsigned long s)
    {
      return modulo_the_greatest_number(s);
    }
  };

#if TEST_SKIP_LIST
  // Its user allocates the nodes, with the room for their pointers: the
  // tests draw their levels
  template <> struct Randomized<SkipList<int, int>>
  {
    using List = SkipList<int, int>;

    static void build_with_seed(std::optional<List> & list, const unsigned long s)
    {
      list.emplace(s);
    }
    static unsigned long seed_of_the_constructor(const unsigned long s)
    {
      return modulo_the_greatest_number(s);
    }
    static unsigned long seed_of_set_seed(const unsigned long s) { return as_it_is(s); }
    static void put(List & list, int) { (void) list.generateRandomLevel(); }
    static bool is_right(const List & list) { return list.checkSkipList(); }
    static std::string shape(List &) { return ""; }
    static void empty(List &) {}
    static constexpr bool has_a_shape = false;
    // read only where the heap of malloc() is seen
    [[maybe_unused]] static constexpr bool allocates_when_built = false;
  };
#endif

  template <> struct Randomized<DynSkipList<int>>
  {
    using List = DynSkipList<int>;

    static void build_with_seed(std::optional<List> & list, const unsigned long s)
    {
      list.emplace(s);
    }
    static unsigned long seed_of_the_constructor(const unsigned long s)
    {
      return modulo_the_greatest_number(s);
    }
    static unsigned long seed_of_set_seed(const unsigned long s) { return as_it_is(s); }
    static void put(List & list, const int k) { (void) list.insert(k); }
    static bool is_right(const List & list)
    {
      size_t count = 0;
      long last = std::numeric_limits<long>::min();
      for (auto it = list.begin(); it.has_curr(); it.next())
        {
          if (it.get_curr() <= last)
            return false;
          last = it.get_curr();
          ++count;
        }
      return count == list.size();
    }
    static std::string shape(List &) { return ""; }
    static void empty(List & list) { list.empty(); }
    static constexpr bool has_a_shape = false;
    // read only where the heap of malloc() is seen
    [[maybe_unused]] static constexpr bool allocates_when_built = true; // its header
  };

  template <> struct Randomized<Random_Set<int>>
  {
    using Set = Random_Set<int>;

    // it has no constructor with a seed
    static void build_with_seed(std::optional<Set> & set, const unsigned long s)
    {
      set.emplace();
      set->set_seed(s);
    }
    static unsigned long seed_of_the_constructor(const unsigned long s) { return as_it_is(s); }
    static unsigned long seed_of_set_seed(const unsigned long s) { return as_it_is(s); }
    static void put(Set & set, const int k) { (void) set.append(k); }
    static bool is_right(const Set &) { return true; }
    static std::string shape(Set & set)
    {
      std::string out;
      set.for_each([&out] (const int k) { add(out, " %lu", static_cast<unsigned long>(k)); });
      return out;
    }
    static void empty(Set &) {}
    static constexpr bool has_a_shape = true;
    // read only where the heap of malloc() is seen
    [[maybe_unused]] static constexpr bool allocates_when_built = true; // its array
  };

  template <> struct Randomized<Interval_Tree<int>>
  {
    using Tree = Interval_Tree<int>;

    static void build_with_seed(std::optional<Tree> & tree, const unsigned long s)
    {
      tree.emplace(s);
    }
    static unsigned long seed_of_the_constructor(const unsigned long s)
    {
      return through_an_unsigned_int(s);
    }
    static unsigned long seed_of_set_seed(const unsigned long s) { return as_it_is(s); }
    static void put(Tree & tree, const int k)
    {
      (void) tree.insert(new Tree::Node(Interval<int>(k, k + (k % 5))));
    }
    static bool is_right(const Tree & tree) { return tree.verify(); }
    static std::string shape(Tree & tree)
    {
      std::string out;
      interval_pre(tree.getRoot(), out);
      return out;
    }
    static void empty(Tree & tree) { destroyRec(tree.getRoot()); }
    static constexpr bool has_a_shape = true;
    // read only where the heap of malloc() is seen
    [[maybe_unused]] static constexpr bool allocates_when_built = false;
  };

  template <class S> class Randomized_Structure : public ::testing::Test {};

#if TEST_SKIP_LIST
  using Randomized_Structures = ::testing::Types<Treap<int>, Treap_Rk<int>, Rand_Tree<int>,
                                                 SkipList<int, int>, DynSkipList<int>,
                                                 Random_Set<int>, Interval_Tree<int>>;
#else
  using Randomized_Structures = ::testing::Types<Treap<int>, Treap_Rk<int>, Rand_Tree<int>,
                                                 DynSkipList<int>, Random_Set<int>,
                                                 Interval_Tree<int>>;
#endif
  TYPED_TEST_SUITE(Randomized_Structure, Randomized_Structures);

  // n keys from `first` on, in a fixed scramble
  template <class S>
  void fill(S & s, const int first, const int n)
  {
    for (int i = 0; i < n; ++i)
      Randomized<S>::put(s, first + (i * 37 + 11) % n);
  }

  // What a structure built by default is given before it is used
  enum class Given { nothing, a_seed_for_splitmix64, a_seed_for_the_mersenne_twister };

  constexpr Given every_gift[] = {Given::nothing, Given::a_seed_for_splitmix64,
                                  Given::a_seed_for_the_mersenne_twister};

  template <class S>
  void give(S & s, const Given what, const unsigned long seed)
  {
    if (what == Given::a_seed_for_splitmix64)
      s.random_source().seed(seed);
    else if (what == Given::a_seed_for_the_mersenne_twister)
      s.set_seed(seed);
  }

  Engine engine_of(const Given what)
  {
    return what == Given::a_seed_for_the_mersenne_twister ? Engine::Mersenne_Twister
                                                          : Engine::SplitMix64;
  }

#if TEST_SEES_THE_HEAP
  // The bytes of malloc() in use, those of operator new included
  size_t heap_in_use()
  {
    const struct mallinfo2 m = mallinfo2();
    return m.uordblks + m.hblkhd;
  }
#endif
} // namespace

TYPED_TEST(Randomized_Structure, BuiltWithoutASeedItDrawsFromASplitMix64OfItsOwn)
{
  using R = Randomized<TypeParam>;
  TypeParam a, b;
  EXPECT_EQ(a.random_source().engine(), Engine::SplitMix64);
  EXPECT_EQ(b.random_source().engine(), Engine::SplitMix64);
  EXPECT_FALSE(a.random_source() == b.random_source());

  // drawing makes no Mersenne Twister, and each one draws its own numbers
  fill(a, 0, 200);
  fill(b, 0, 200);
  EXPECT_EQ(a.random_source().engine(), Engine::SplitMix64);
  EXPECT_EQ(b.random_source().engine(), Engine::SplitMix64);
  EXPECT_FALSE(a.random_source() == b.random_source());
  EXPECT_TRUE(R::is_right(a));
  EXPECT_TRUE(R::is_right(b));
  if (R::has_a_shape)
    EXPECT_NE(R::shape(a), R::shape(b));
  R::empty(a);
  R::empty(b);

  // a constant one gives its source to read
  const TypeParam & c = a;
  static_assert(std::is_same_v<decltype(c.random_source()), const Random_Source &>);
  static_assert(std::is_same_v<decltype(a.random_source()), Random_Source &>);
  EXPECT_EQ(c.random_source().engine(), Engine::SplitMix64);
}

TYPED_TEST(Randomized_Structure, WithASeedItDrawsFromTheMersenneTwisterOfThatSeed)
{
  using R = Randomized<TypeParam>;
  // 0, which GSL takes as 4357; the ends of the 32 bits, where the seeds
  // of the constructors wrap around; and one above them, where unsigned
  // long has the bits
  for (const unsigned long long seed : {0ULL, 1ULL, 12345ULL, 0xfffffffeULL, 0xffffffffULL,
                                        0x100000005ULL})
    {
      if (seed > std::numeric_limits<unsigned long>::max())
        continue;
      const auto s = static_cast<unsigned long>(seed);

      std::optional<TypeParam> built;
      R::build_with_seed(built, s);
      EXPECT_EQ(built->random_source().engine(), Engine::Mersenne_Twister) << "seed " << s;
      EXPECT_EQ(built->random_source(),
                Random_Source(Engine::Mersenne_Twister, R::seed_of_the_constructor(s)))
        << "seed " << s;

      // set_seed() makes the Mersenne Twister of one built without a seed
      const Random_Source expected(Engine::Mersenne_Twister, R::seed_of_set_seed(s));
      TypeParam seeded_later;
      seeded_later.set_seed(s);
      EXPECT_EQ(seeded_later.random_source(), expected) << "seed " << s;

      // and seeds again, where it is, that of one that has it
      const Gsl_Compatible_Rng * const mt = &built->random_source().mersenne_twister();
      fill(*built, 0, 20);
      built->set_seed(s);
      EXPECT_EQ(built->random_source(), expected) << "seed " << s;
      EXPECT_EQ(&built->random_source().mersenne_twister(), mt) << "seed " << s;
      R::empty(*built);
    }

  // neither may be noexcept: they may make a Mersenne Twister
  TypeParam s;
  static_assert(not noexcept(s.set_seed(1UL)));
  static_assert(not noexcept(s.rng()));
  static_assert(noexcept(s.random_source()));
}

TYPED_TEST(Randomized_Structure, WithTheSameSeedTwoMakeTheSameWithEachEngine)
{
  using R = Randomized<TypeParam>;
  for (const Engine engine : {Engine::SplitMix64, Engine::Mersenne_Twister})
    {
      TypeParam a, b, c;
      a.random_source().seed(engine, 42);
      b.random_source().seed(engine, 42);
      c.random_source().seed(engine, 43);
      fill(a, 0, 200);
      fill(b, 0, 200);
      fill(c, 0, 200);
      EXPECT_EQ(a.random_source().engine(), engine);
      EXPECT_EQ(a.random_source(), b.random_source());
      EXPECT_FALSE(a.random_source() == c.random_source());
      EXPECT_FALSE(a.random_source() == Random_Source(engine, 42)); // it drew
      if (R::has_a_shape)
        {
          EXPECT_EQ(R::shape(a), R::shape(b));
          EXPECT_NE(R::shape(a), R::shape(c));
        }
      EXPECT_TRUE(R::is_right(a));
      EXPECT_TRUE(R::is_right(c));
      R::empty(a);
      R::empty(b);
      R::empty(c);
    }
}

TYPED_TEST(Randomized_Structure, TheDeprecatedRngMakesTheMersenneTwisterOfOneWithoutASeed)
{
  using R = Randomized<TypeParam>;
  // a SplitMix64 with a seed, so that the Mersenne Twister that it makes
  // is known: that of a source with the same seed
  TypeParam a;
  a.random_source().seed(7);
  Random_Source twin(7);
  Gsl_Compatible_Rng & mt = a.rng();
  EXPECT_EQ(a.random_source().engine(), Engine::Mersenne_Twister);
  EXPECT_EQ(mt, twin.mersenne_twister());
  EXPECT_EQ(&mt, &a.random_source().mersenne_twister());
  EXPECT_EQ(&a.rng(), &mt); // one alone

  // it is the generator of the structure: seeded through it, the
  // structure makes what one seeded with set_seed() makes
  mt.seed(99);
  TypeParam b;
  b.set_seed(99);
  fill(a, 0, 100);
  fill(b, 0, 100);
  EXPECT_EQ(a.random_source(), b.random_source());
  if (R::has_a_shape)
    EXPECT_EQ(R::shape(a), R::shape(b));
  R::empty(a);
  R::empty(b);

  // and so on a constant one, where rng() is a member of constant ones
  if constexpr (requires (const TypeParam & c) { c.rng(); })
    {
      const TypeParam c;
      (void) c.rng();
      EXPECT_EQ(c.random_source().engine(), Engine::Mersenne_Twister);
    }
}

TYPED_TEST(Randomized_Structure, TheDeprecatedGslRngMakesTheMersenneTwisterOfOneWithoutASeed)
{
#if ALEPH_WITH_GSL
  TypeParam a;
  gsl_rng * r = nullptr;
  if constexpr (requires { a.gsl_rng_object(); })
    r = a.gsl_rng_object();
  else if constexpr (requires { a.get_rng(); })
    r = a.get_rng();
  else
    {
      // the treap with ranks alone never gave a gsl_rng
      EXPECT_TRUE((std::is_same_v<TypeParam, Treap_Rk<int>>));
      return;
    }

  ASSERT_NE(r, nullptr);
  EXPECT_EQ(a.random_source().engine(), Engine::Mersenne_Twister);
  EXPECT_EQ(gsl_rng_state(r), static_cast<void *>(&a.random_source().mersenne_twister()));
  gsl_rng_set(r, 99);
  EXPECT_EQ(a.random_source(), Random_Source(Engine::Mersenne_Twister, 99));
#else
  GTEST_SKIP() << "without GSL (ALEPH_WITH_GSL is 0)";
#endif
}

TYPED_TEST(Randomized_Structure, ACopyDrawsFromASplitMix64OfItsOwn)
{
  using R = Randomized<TypeParam>;
  // the two that are copied, as before
  const bool copied = std::is_same_v<TypeParam, DynSkipList<int>>
    or std::is_same_v<TypeParam, Random_Set<int>>;
  EXPECT_EQ(std::is_copy_constructible_v<TypeParam>, copied);
  EXPECT_EQ(std::is_copy_assignable_v<TypeParam>, copied);

  if constexpr (std::is_copy_constructible_v<TypeParam>)
    for (const Given what : every_gift)
      {
        TypeParam a, twin;
        give(a, what, 5);
        give(twin, what, 5);
        fill(a, 0, 50);
        fill(twin, 0, 50);

        // the copy holds the items, and draws from a generator of its
        // own, whatever that of the one copied, which keeps its own
        TypeParam c(a);
        EXPECT_EQ(c.size(), a.size());
        EXPECT_EQ(c.random_source().engine(), Engine::SplitMix64);
        EXPECT_FALSE(c.random_source() == a.random_source());
        EXPECT_EQ(a.random_source().engine(), engine_of(what));
        if (what != Given::nothing)
          EXPECT_EQ(a.random_source(), twin.random_source());
        fill(c, 1000, 50);
        EXPECT_TRUE(R::is_right(c));

        // a copy assignment keeps the engine of the target, whichever
        // the one of the source
        for (const Given target : every_gift)
          {
            TypeParam d;
            give(d, target, 6);
            d = a;
            EXPECT_EQ(d.size(), a.size());
            EXPECT_EQ(d.random_source().engine(), engine_of(target));
            EXPECT_FALSE(d.random_source() == a.random_source());
            if (what != Given::nothing)
              EXPECT_EQ(a.random_source(), twin.random_source());
          }
      }
}

TYPED_TEST(Randomized_Structure, AMoveTakesTheGeneratorAndTheOneMovedFromDrawsFromAnother)
{
  using R = Randomized<TypeParam>;
  // all but the interval tree, as before
  const bool moved = not std::is_same_v<TypeParam, Interval_Tree<int>>;
  EXPECT_EQ(std::is_move_constructible_v<TypeParam>, moved);

  if constexpr (std::is_move_constructible_v<TypeParam>)
    for (const Given what : every_gift)
      {
        TypeParam a, twin;
        give(a, what, 5);
        give(twin, what, 5);
        fill(a, 0, 50);
        fill(twin, 0, 50);

        TypeParam b(std::move(a));
        EXPECT_EQ(b.random_source().engine(), engine_of(what));
        if (what != Given::nothing)
          EXPECT_EQ(b.random_source(), twin.random_source());

        // the one moved from draws from a SplitMix64 of its own
        EXPECT_EQ(a.random_source().engine(), Engine::SplitMix64);
        EXPECT_FALSE(a.random_source() == b.random_source());
        if (what == Given::a_seed_for_splitmix64)
          EXPECT_FALSE(a.random_source() == Random_Source(5));

        // both take items again: the target goes on as its twin
        fill(a, 1000, 50);
        fill(b, 2000, 50);
        fill(twin, 2000, 50);
        EXPECT_TRUE(R::is_right(a));
        EXPECT_TRUE(R::is_right(b));
        EXPECT_EQ(a.random_source().engine(), Engine::SplitMix64);
        if (what != Given::nothing)
          {
            EXPECT_EQ(b.random_source(), twin.random_source());
            if (R::has_a_shape)
              EXPECT_EQ(R::shape(b), R::shape(twin));
          }

        // a move assignment, where there is one, gives the generator too,
        // and leaves the source with one of SplitMix64
        if constexpr (std::is_move_assignable_v<TypeParam>)
          {
            TypeParam c;
            c = std::move(b);
            EXPECT_EQ(c.random_source().engine(), engine_of(what));
            if (what != Given::nothing)
              EXPECT_EQ(c.random_source(), twin.random_source());
            EXPECT_EQ(b.random_source().engine(), Engine::SplitMix64);
            EXPECT_FALSE(b.random_source() == c.random_source());
            fill(b, 3000, 20);
            EXPECT_TRUE(R::is_right(b));
            EXPECT_TRUE(R::is_right(c));
            R::empty(c);
          }
        R::empty(a);
        R::empty(b);
        R::empty(twin);
      }
}

TYPED_TEST(Randomized_Structure, ASwapExchangesTheGenerators)
{
  using R = Randomized<TypeParam>;
  TypeParam a, b, twin;
  a.set_seed(5);
  twin.set_seed(5);
  b.random_source().seed(6);
  fill(a, 0, 30);
  fill(twin, 0, 30);

  a.swap(b);
  EXPECT_EQ(b.random_source().engine(), Engine::Mersenne_Twister);
  EXPECT_EQ(b.random_source(), twin.random_source());
  EXPECT_EQ(a.random_source(), Random_Source(6));
  EXPECT_TRUE(R::is_right(a));
  EXPECT_TRUE(R::is_right(b));
  R::empty(a);
  R::empty(b);
  R::empty(twin);
}

#if TEST_SEES_THE_HEAP
namespace
{
  // What a structure built by default holds in the heap of malloc() at
  // each step, counted from before it is built, and what a move takes
  struct Heap_Seen
  {
    long built = 0;             // once it is built
    long after_drawing = 0;     // once it has drawn numbers
    long with_a_generator = 0;  // once it is asked for the Mersenne Twister
    long back = 0;              // once its source goes back to SplitMix64
    long with_a_seeded_one = 0; // with another one, built with a seed
    long at_the_end = 0;        // once both are destroyed
    long of_a_move = 0;         // what the move of another one takes
    long after_the_move = 0;    // once the two of the move are destroyed
  };

  template <class S>
  Heap_Seen look_at_the_heap()
  {
    Heap_Seen seen;
    const auto since = [before = heap_in_use()]
      {
        return static_cast<long>(heap_in_use()) - static_cast<long>(before);
      };
    {
      std::optional<S> s;
      s.emplace();
      seen.built = since();
      for (int i = 0; i < 100; ++i)
        (void) s->random_source().uniform_int(1000);
      seen.after_drawing = since();
      s->set_seed(1);
      seen.with_a_generator = since();
      s->random_source().seed(1);
      seen.back = since();
      std::optional<S> seeded;
      Randomized<S>::build_with_seed(seeded, 1);
      seen.with_a_seeded_one = since();
    }
    seen.at_the_end = since();

    if constexpr (std::is_move_constructible_v<S>)
      {
        std::optional<S> a, b;
        a.emplace();
        const long with_one = since();
        b.emplace(std::move(*a));
        seen.of_a_move = since() - with_one;
      }
    seen.after_the_move = since();
    return seen;
  }
} // namespace
#endif

TYPED_TEST(Randomized_Structure, ItHoldsNoMersenneTwisterUntilItIsAskedForOne)
{
#if TEST_SEES_THE_HEAP
  using R = Randomized<TypeParam>;
  constexpr long generator = sizeof(Gsl_Compatible_Rng);

  // glibc keeps the small blocks that a thread frees in a cache of the
  // thread, and reports them as in use. A first round leaves there those
  // that a structure takes for itself, as its header; the second one,
  // which is the one looked at, takes them from the cache and gives them
  // back to it, so that the heap moves only with what the cache does not
  // keep: a Mersenne Twister, of 2500 bytes. That holds with the cache as
  // glibc sizes it by default: its tunables may make it keep larger blocks
  if (std::getenv("GLIBC_TUNABLES") != nullptr)
    GTEST_SKIP() << "GLIBC_TUNABLES is set: the cache of malloc() may keep a Mersenne Twister";
  (void) look_at_the_heap<TypeParam>();
  const Heap_Seen seen = look_at_the_heap<TypeParam>();

  // built, it holds no generator, and its numbers take nothing
  if (not R::allocates_when_built)
    EXPECT_EQ(seen.built, 0);
  EXPECT_LT(seen.built, generator);
  EXPECT_EQ(seen.after_drawing, seen.built);

  // asked for the Mersenne Twister, it takes its bytes, which it gives
  // back when its source goes back to SplitMix64
  EXPECT_GE(seen.with_a_generator, seen.built + generator);
  EXPECT_EQ(seen.back, seen.built);

  // one built with a seed holds it from the start
  EXPECT_GE(seen.with_a_seeded_one, 2 * seen.built + generator);
  EXPECT_LT(seen.with_a_seeded_one, 2 * seen.built + 2 * generator);
  EXPECT_EQ(seen.at_the_end, 0);

  // a move builds what one built by default holds, for the one that it
  // moves from, and no generator
  if constexpr (std::is_move_constructible_v<TypeParam>)
    EXPECT_EQ(seen.of_a_move, seen.built);
  EXPECT_EQ(seen.after_the_move, 0);
#else
  GTEST_SKIP() << "the heap of malloc() is not seen: not glibc, or under a sanitizer";
#endif
}

TEST(RandomStructures, ThePrioritiesAreTheNumbersOfTheSource)
{
  // a treap takes a number of its source for each node that it is given,
  // with each engine: the priorities are those of a twin source
  for (const Engine engine : {Engine::SplitMix64, Engine::Mersenne_Twister})
    {
      Treap<int> treap;
      Treap_Rk<int> treap_rk;
      Interval_Tree<int> interval_tree;
      treap.random_source().seed(engine, 2026);
      treap_rk.random_source().seed(engine, 2026);
      interval_tree.random_source().seed(engine, 2026);
      Random_Source twin(engine, 2026);
      // the trees, which do not own their nodes, free them also when an
      // assertion ends the test; a node that its tree does not take is
      // freed at once
      Init_Guard free_the_nodes([&]
        {
          destroyRec(treap.getRoot());
          destroyRec(treap_rk.getRoot());
          destroyRec(interval_tree.getRoot());
        });
      const auto put = [] (auto & tree, auto * node)
        {
          const bool taken = tree.insert(node) == node;
          if (not taken)
            delete node;
          return taken;
        };
      for (const int k : keys(100))
        {
          auto * p = new Treap<int>::Node(k);
          ASSERT_TRUE(put(treap, p)) << "key " << k;
          auto * q = new Treap_Rk<int>::Node(k);
          ASSERT_TRUE(put(treap_rk, q)) << "key " << k;
          auto * i = new Interval_Tree<int>::Node(Interval<int>(k, k + 1));
          ASSERT_TRUE(put(interval_tree, i)) << "key " << k;
          const unsigned long priority = twin.get();
          ASSERT_EQ(PRIO(p), priority) << "key " << k;
          ASSERT_EQ(PRIO(q), priority) << "key " << k;
          ASSERT_EQ(PRIO(i), priority) << "key " << k;
        }
      EXPECT_TRUE(treap.verify());
      EXPECT_TRUE(treap_rk.verify());
      EXPECT_TRUE(interval_tree.verify());
    }
}

TEST(RandomStructures, TheTreesWithoutASeedAreBalanced)
{
  // 4096 keys in order, the worst case of a tree that is not balanced:
  // with the numbers of SplitMix64, a treap and a randomized tree are as
  // shallow as with those of the Mersenne Twister, well under the 60
  // levels that a tree of that size reaches once in 10^9 times. Without a
  // seed they draw from SplitMix64, which is seeded here, so that a
  // failure can be reproduced
  const int n = 4096;
  for (const bool mersenne : {false, true})
    {
      Treap<int> treap;
      Treap_Rk<int> treap_rk;
      Rand_Tree<int> rand_tree;
      EXPECT_EQ(treap.random_source().engine(), Engine::SplitMix64);
      EXPECT_EQ(treap_rk.random_source().engine(), Engine::SplitMix64);
      EXPECT_EQ(rand_tree.random_source().engine(), Engine::SplitMix64);
      if (mersenne)
        {
          treap.set_seed(1);
          treap_rk.set_seed(1);
          rand_tree.set_seed(1);
        }
      else
        {
          treap.random_source().seed(2026);
          treap_rk.random_source().seed(2026);
          rand_tree.random_source().seed(2026);
        }
      for (int k = 0; k < n; ++k)
        {
          (void) treap.insert(new Treap<int>::Node(k));
          (void) treap_rk.insert(new Treap_Rk<int>::Node(k));
          (void) rand_tree.insert(new Rand_Tree<int>::Node(k));
        }
      const char * const engine = mersenne ? "Mersenne Twister" : "SplitMix64";
      EXPECT_LT(computeHeightRec(treap.getRoot()), 60u) << engine;
      EXPECT_LT(computeHeightRec(treap_rk.getRoot()), 60u) << engine;
      EXPECT_LT(computeHeightRec(rand_tree.getRoot()), 60u) << engine;
      EXPECT_EQ(treap.random_source().engine(),
                mersenne ? Engine::Mersenne_Twister : Engine::SplitMix64);
      destroyRec(treap.getRoot());
      destroyRec(treap_rk.getRoot());
      destroyRec(rand_tree.getRoot());
    }
}

TEST(RandomStructures, TheTreesAreBuiltAndMovedWithoutThrowing)
{
  // a tree that is given no seed allocates nothing: with a key and a
  // comparison that do not throw, it is built and moved without throwing,
  // and so are a set and a map on it
  static_assert(std::is_nothrow_default_constructible_v<Treap<int>>);
  static_assert(std::is_nothrow_default_constructible_v<Treap_Vtl<int>>);
  static_assert(std::is_nothrow_default_constructible_v<Treap_Rk<int>>);
  static_assert(std::is_nothrow_default_constructible_v<Treap_Rk_Vtl<int>>);
  static_assert(std::is_nothrow_default_constructible_v<Rand_Tree<int>>);
  static_assert(std::is_nothrow_default_constructible_v<Rand_Tree_Vtl<int>>);
  static_assert((std::is_nothrow_constructible_v<Treap<int>, const Aleph::less<int> &>));
  static_assert((std::is_nothrow_constructible_v<Treap_Rk<int>, Aleph::less<int>>));
  static_assert((std::is_nothrow_constructible_v<Rand_Tree<int>, const Aleph::less<int> &>));
  static_assert(std::is_nothrow_move_constructible_v<Treap<int>>);
  static_assert(std::is_nothrow_move_constructible_v<Treap_Rk<int>>);
  static_assert(std::is_nothrow_move_constructible_v<Rand_Tree<int>>);
  // one built with a seed makes its Mersenne Twister, and may throw
  static_assert(not std::is_nothrow_constructible_v<Treap<int>, unsigned long>);
  static_assert(not std::is_nothrow_constructible_v<Treap_Rk<int>, unsigned long>);
  static_assert(not std::is_nothrow_constructible_v<Rand_Tree<int>, unsigned int>);
  SUCCEED();
}
