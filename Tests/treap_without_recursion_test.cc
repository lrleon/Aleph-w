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
 * @file treap_without_recursion_test.cc
 * @brief The insertion and the removal that the treaps and the randomized
 * trees share, against their recursive definitions with rotations.
 *
 * Every sequence of up to 4 insertions is tried, with every choice of keys
 * and of priorities, equal ones included: the tree depends on nothing else.
 */

# include <cstddef>
# include <functional>
# include <stdexcept>
# include <string>

# include <gtest/gtest.h>

# include <tpl_array.H>
# include <tpl_binNodeUtils.H>
# include <tpl_binNodeXt.H>
# include <tpl_rand_tree.H>
# include <tpl_treap.H>
# include <tpl_treapRk.H>

using namespace Aleph;

namespace
{
  using Node = Treap_Rk_Node<int>;
  Node * const nil = Node::NullPtr;

  size_t nodes_of(Node * p) { return p == nil ? 0 : nodes_of(LLINK(p)) + 1 + nodes_of(RLINK(p)); }

  // The tree with its keys, priorities and shape; with `counts`, also a mark
  // in each node whose count is wrong
  std::string image(Node * p, const bool counts)
  {
    if (p == nil)
      return ".";
    return "(" + std::to_string(KEY(p)) + "@" + std::to_string(PRIO(p)) +
      (counts and COUNT(p) != nodes_of(p) ? "#" : "") + image(LLINK(p), counts) + image(RLINK(p), counts) + ")";
  }

  Node * new_node(const int key, const unsigned long prio)
  {
    auto * p = new Node(key);
    PRIO(p) = prio;
    return p;
  }

  // ---- The definitions: insert as a leaf, and rotate up on the way back

  Node * ref_find(Node * r, const int key)
  {
    return r == nil or KEY(r) == key ? r : ref_find(key < KEY(r) ? LLINK(r) : RLINK(r), key);
  }

  Node * ref_insert(Node * r, Node * p)
  {
    if (r == nil)
      return p;
    if (KEY(p) < KEY(r))
      {
        LLINK(r) = ref_insert(LLINK(r), p);
        return PRIO(LLINK(r)) < PRIO(r) ? rotate_to_right(r) : r;
      }
    RLINK(r) = ref_insert(RLINK(r), p);
    return PRIO(RLINK(r)) < PRIO(r) ? rotate_to_left(r) : r;
  }

  Node * ref_join(Node * s, Node * g)
  {
    if (s == nil)
      return g;
    if (g == nil)
      return s;
    if (PRIO(s) < PRIO(g))
      {
        RLINK(s) = ref_join(RLINK(s), g);
        return s;
      }
    LLINK(g) = ref_join(s, LLINK(g));
    return g;
  }

  Node * ref_remove(Node * r, Node * p)
  {
    if (r == nil)
      return nil;
    if (r == p)
      return ref_join(LLINK(r), RLINK(r));
    LLINK(r) = ref_remove(LLINK(r), p);
    RLINK(r) = ref_remove(RLINK(r), p);
    return r;
  }

  Node * nth(Node * p, size_t & pos)
  {
    if (p == nil)
      return nil;
    if (Node * q = nth(LLINK(p), pos); q != nil)
      return q;
    return pos-- == 0 ? p : nth(RLINK(p), pos);
  }

  // Call `visit(keys, prios)` with every sequence of `n` of both
  void for_each_sequence(const int n, const std::function<void(const int *, const int *)> & visit)
  {
    int total = 1;
    for (int i = 0; i < 2 * n; ++i)
      total *= n;
    for (int code = 0; code < total; ++code)
      {
        int keys[4], prios[4];
        for (int i = 0, c = code; i < n; ++i)
          {
            keys[i] = c % n;
            c /= n;
            prios[i] = c % n;
            c /= n;
          }
        visit(keys, prios);
      }
  }

  Aleph::less<int> cmp;

  // Insert the sequence; stop at the first wrong step, and tell which one
  void check_insertions(const int n, const int * keys, const int * prios, const bool ranked, const bool dups)
  {
    Node * root = nil, * expected = nil;
    for (int i = 0; i < n; ++i)
      {
        Node * p = new_node(keys[i], prios[i]);
        Node * found = dups ? nil : ref_find(root, keys[i]);
        const auto above = goes_above_by_priority(p);
        Node * ret = nil;
        if (dups)
          ret = ranked ? insert_dup_above_xt(root, p, cmp, above) : insert_dup_above(root, p, cmp, above);
        else
          ret = ranked ? search_or_insert_above_xt(root, p, cmp, above) : search_or_insert_above(root, p, cmp, above);
        ASSERT_EQ(ret, found == nil ? p : found);
        if (found == nil)
          expected = ref_insert(expected, new_node(keys[i], prios[i]));
        else
          delete p;
        ASSERT_EQ(image(root, ranked), image(expected, false));
        if (dups) // it goes after its equals
          {
            Node * next = nil;
            for (size_t k = 0; k < nodes_of(root); ++k)
              {
                size_t pos = k;
                Node * q = nth(root, pos);
                if (next == p)
                  {
                    ASSERT_GT(KEY(q), KEY(p));
                  }
                next = q;
              }
          }
      }
    destroyRec(root);
    destroyRec(expected);
  }
} // namespace

TEST(TreapWithoutRecursion, InsertionsGiveTheTreeOfTheRotations)
{
  for (int n = 1; n <= 4; ++n)
    for_each_sequence(n, [n] (const int * keys, const int * prios)
      {
        for (const bool ranked : {false, true})
          for (const bool dups : {false, true})
            check_insertions(n, keys, prios, ranked, dups);
      });
}

TEST(TreapWithoutRecursion, RemovalsGiveTheTreeOfTheDefinition)
{
  for_each_sequence(4, [] (const int * keys, const int * prios)
    {
      const auto make = [&]
        {
          Node * root = nil;
          for (int i = 0; i < 4; ++i)
            {
              Node * p = new_node(keys[i], prios[i]);
              if (search_or_insert_above_xt(root, p, cmp, goes_above_by_priority(p)) != p)
                delete p;
            }
          return root;
        };
      const auto join = [] (Node * l, Node * r) { return join_by_priority(l, r, count_absorbed<Node>); };

      size_t pos = 0;
      for (int key = 0; key < 4; ++key)
        {
          Node * expected = make();
          Node * q = ref_find(expected, key);
          expected = ref_remove(expected, q);
          for (const bool by_pos : {false, true})
            {
              Node * root = make();
              Node * p = ref_find(root, key);
              if (by_pos and p == nil)
                {
                  destroyRec(root);
                  continue;
                }
              Node * removed = by_pos ? take_out_pos_xt(root, pos, join) : take_out_key_xt(root, key, cmp, join);
              EXPECT_EQ(removed, p);
              EXPECT_EQ(image(root, true), image(expected, false)) << "key " << key;
              if (removed != nil)
                {
                  EXPECT_TRUE(LLINK(removed) == nil and RLINK(removed) == nil and COUNT(removed) == 1);
                  delete removed;
                }
              destroyRec(root);
            }
          if (q != nil)
            {
              ++pos;
              delete q;
            }
          destroyRec(expected);
        }
    });
}

// Every range of positions of up to 6 keys, and those that are not valid
TEST(TreapWithoutRecursion, RemovalOfARange)
{
  using Tree = Treap_Rk<int>;
  for (size_t n = 0; n <= 6; ++n)
    for (size_t beg = 0; beg <= n + 1; ++beg)
      for (size_t end = 0; end <= n + 1; ++end)
        {
          SCOPED_TRACE(std::to_string(n) + " keys, from " + std::to_string(beg) + " to " + std::to_string(end));
          Tree tree(1);
          for (size_t i = 0; i < n; ++i)
            (void) tree.insert(new Tree::Node(int(i)));
          if (beg > end or end >= n)
            {
              EXPECT_THROW((void) tree.remove(beg, end), std::range_error);
              EXPECT_EQ(tree.size(), n);
            }
          else
            {
              Tree::Node * removed = tree.remove(beg, end);
              EXPECT_EQ(COUNT(removed), end - beg + 1);
              EXPECT_TRUE(check_rank_tree(removed));
              for (size_t i = beg; i <= end; ++i)
                EXPECT_EQ(KEY(select(removed, i - beg)), int(i));
              EXPECT_EQ(tree.size(), n - (end - beg + 1));
              for (size_t i = 0; i < tree.size(); ++i)
                EXPECT_EQ(KEY(tree.select(i)), int(i < beg ? i : i + end - beg + 1));
              destroyRec(removed);
            }
          EXPECT_TRUE(tree.verify());
          destroyRec(tree.getRoot());
        }
}

// A node that is removed by its position can go to another tree
template <class Tree> class RemovedNodes : public ::testing::Test {};
using Ranked_Trees = ::testing::Types<Treap_Rk<int>, Rand_Tree<int>>;
TYPED_TEST_SUITE(RemovedNodes, Ranked_Trees);

TYPED_TEST(RemovedNodes, HaveNoLinks)
{
  using Tree_Node = typename TypeParam::Node;
  for (unsigned seed = 1; seed <= 50; ++seed)
    {
      TypeParam tree(seed), other(seed);
      for (int i = 0; i < 20; ++i)
        (void) tree.insert(new Tree_Node(i));
      for (size_t pos = 19; not tree.is_empty(); pos = pos * 7 % (tree.is_empty() ? 1 : tree.size()))
        {
          Tree_Node * p = tree.remove_pos(pos);
          EXPECT_TRUE(LLINK(p) == Tree_Node::NullPtr and RLINK(p) == Tree_Node::NullPtr and COUNT(p) == 1);
          p->reset();
          ASSERT_EQ(other.insert(p), p);
          ASSERT_TRUE(tree.verify() and other.verify());
        }
      EXPECT_EQ(other.size(), 20u);
      destroyRec(other.getRoot());
    }
}

// The union of two trees, whose keys are the bits of two numbers
template <class Tree> class Unions : public ::testing::Test {};
using Random_Trees = ::testing::Types<Treap<int>, Treap_Rk<int>, Rand_Tree<int>>;
TYPED_TEST_SUITE(Unions, Random_Trees);

TYPED_TEST(Unions, OfEveryPairOfSets)
{
  using Tree = TypeParam;
  using Tree_Node = typename Tree::Node;
  constexpr int bits = 6;
  for (unsigned a = 0; a < (1u << bits); ++a)
    for (unsigned b = 0; b < (1u << bits); ++b)
      for (const bool dups : {false, true})
        {
          Tree s(a * 64 + b + 1), g(b + 1), dup(a + 1);
          for (int k = 0; k < bits; ++k)
            {
              if ((a >> k) & 1u)
                (void) s.insert(new Tree_Node(k));
              if ((b >> k) & 1u)
                (void) g.insert(new Tree_Node(k));
            }
          if (dups)
            s.join_dup(g);
          else
            s.join(g, dup);
          std::string keys, expected, repeated, expected_repeated;
          for_each_in_order(s.getRoot(), [&] (Tree_Node * p) { keys += std::to_string(KEY(p)); });
          for_each_in_order(dup.getRoot(), [&] (Tree_Node * p) { repeated += std::to_string(KEY(p)); });
          for (int k = 0; k < bits; ++k)
            {
              const bool in_a = (a >> k) & 1u, in_b = (b >> k) & 1u;
              if (in_a or in_b)
                expected += std::to_string(k);
              if (in_a and in_b)
                (dups ? expected : expected_repeated) += std::to_string(k);
            }
          ASSERT_EQ(keys, expected) << a << " " << b;
          ASSERT_EQ(repeated, expected_repeated) << a << " " << b;
          ASSERT_TRUE(s.verify() and dup.verify()) << a << " " << b;
          EXPECT_EQ(g.getRoot(), Tree_Node::NullPtr);
          destroyRec(s.getRoot());
          destroyRec(dup.getRoot());
        }
}

// Every tree of up to 6 keys of {1, 3, 5}, with repeated ones, split by each
// key from 0 to 6. The equal ones go to the first part, on the three trees:
// Treap put them in the second one. No node is lost, and those with the same
// key keep their order
TYPED_TEST(Unions, SplitByRepeatedKeyPutsTheEqualOnesFirst)
{
  using Tree = TypeParam;
  using Tree_Node = typename Tree::Node;
  for (int n = 0, sequences = 1; n <= 6; ++n, sequences *= 3)
    for (int code = 0; code < sequences; ++code)
      for (int key = 0; key <= 6; ++key)
        {
          Tree_Node nodes[6];
          Tree tree(code + 1), first(1), second(1);
          for (int i = 0, rest = code; i < n; ++i, rest /= 3)
            {
              KEY(nodes + i) = 1 + 2 * (rest % 3);
              (void) tree.insert_dup(nodes + i);
            }

          const auto put = [] (Tree & t, Array<Tree_Node *> & all)
          {
            for_each_in_order(t.getRoot(), [&all] (Tree_Node * p) { all.append(p); });
          };
          Array<Tree_Node *> before, after;
          put(tree, before);

          tree.split_key_dup(key, first, second);

          put(first, after);
          const size_t in_first = after.size();
          put(second, after);
          ASSERT_EQ(before, after) << code << ' ' << key;
          for (size_t i = 0; i < after.size(); ++i)
            ASSERT_EQ(KEY(after(i)) <= key, i < in_first) << code << ' ' << key;
          ASSERT_TRUE(first.verify() and second.verify());
          ASSERT_EQ(tree.getRoot(), Tree_Node::NullPtr);
        }
}

