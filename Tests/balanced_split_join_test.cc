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

/** @file balanced_split_join_test.cc
 *  @brief The join and the split of the balanced trees, and the removal of
 *  the top-down ones that keep counters.
 *
 *  The join and the split only look at the shape of a tree and at its
 *  balance marks (differences of height or colors). So the shapes are what
 *  is enumerated: every AVL tree of up to 4 levels, 335 of them, and every
 *  red-black tree with up to 2 black nodes in each path whose root is black,
 *  and those of up to 1 whose root is red, 422 of them. Every one is joined
 *  with every other one and split by every place. Taller ones, whose shapes
 *  cannot be enumerated, are made with insertions and removals.
 */

#include <gtest/gtest.h>

#include <random>
#include <type_traits>

#include <tpl_array.H>
#include <tpl_dynSetTree.H>
#include <tpl_avl.H>
#include <tpl_avlRk.H>
#include <tpl_rb_tree.H>
#include <tpl_rbRk.H>
#include <tpl_hRbTree.H>
#include <tpl_hRbTreeRk.H>
#include <tpl_tdRbTree.H>
#include <tpl_tdRbTreeRk.H>
#include <tpl_balancedTree.H>

using namespace Aleph;

namespace
{
  // Nodes that are used again and again; the key of each one is given later.
  template <class Node>
  class Pool
  {
    Node nodes[80];
    size_t used = 0;

  public:
    void clear() { used = 0; }

    Node * make()
    {
      Node * p = &nodes[used++];
      p->reset();
      return p;
    }
  };

  // ------------------------- every AVL tree ----------------------------

  size_t num_avl(const int height)
  {
    if (height <= 0)
      return height == 0 ? 1 : 0;
    const size_t tall = num_avl(height - 1), low = num_avl(height - 2);
    return tall * tall + 2 * tall * low;
  }

  // The `i`-th AVL tree of `height` levels
  template <class Node>
  Node * make_avl(Pool<Node> & pool, const int height, size_t i)
  {
    if (height == 0)
      return Node::NullPtr;

    const size_t tall = num_avl(height - 1), low = num_avl(height - 2);
    Node * p = pool.make();
    if (i < tall * tall)
      {
        LLINK(p) = make_avl(pool, height - 1, i / tall);
        RLINK(p) = make_avl(pool, height - 1, i % tall);
        DIFF(p) = 0;
      }
    else if ((i -= tall * tall) < tall * low)
      {
        LLINK(p) = make_avl(pool, height - 1, i / low);
        RLINK(p) = make_avl(pool, height - 2, i % low);
        DIFF(p) = -1;
      }
    else
      {
        i -= tall * low;
        LLINK(p) = make_avl(pool, height - 2, i / tall);
        RLINK(p) = make_avl(pool, height - 1, i % tall);
        DIFF(p) = 1;
      }
    recount(p);
    return p;
  }

  template <class Node_Type>
  struct Avl_Family
  {
    using Node = Node_Type;
    using Subtree = Avl_Subtree<Node>;

    static constexpr size_t Num_Shapes = 1 + 1 + 3 + 15 + 315;

    static Node * make(Pool<Node> & pool, size_t i)
    {
      int height = 0;
      for (; i >= num_avl(height); ++height)
        i -= num_avl(height);
      return make_avl(pool, height, i);
    }

    // The height that the verifier of the library measures, or -1
    static int checked_height(Node * root)
    {
      if constexpr (RankedBinNodeLike<Node>)
        return checked_avl_height_rk(root);
      else
        return is_avl(root) ? static_cast<int>(computeHeightRec(root)) : -1;
    }
  };

  // ---------------------- every red-black tree --------------------------

  size_t num_black(const int height);

  size_t num_red(const int height) { return num_black(height) * num_black(height); }

  // With a black root, or empty
  size_t num_black(const int height)
  {
    if (height == 0)
      return 1;
    const size_t any = num_black(height - 1) + num_red(height - 1);
    return any * any;
  }

  template <class Node>
  Node * make_rb(Pool<Node> & pool, const int height, const size_t i)
  {
    if (i == 0 and height == 0)
      return Node::NullPtr;

    Node * p = pool.make();
    if (i < num_black(height))
      {
        const size_t any = num_black(height - 1) + num_red(height - 1);
        LLINK(p) = make_rb(pool, height - 1, i / any);
        RLINK(p) = make_rb(pool, height - 1, i % any);
        COLOR(p) = BLACK;
      }
    else
      {
        const size_t black = num_black(height);
        LLINK(p) = make_rb(pool, height, (i - black) / black);
        RLINK(p) = make_rb(pool, height, (i - black) % black);
        COLOR(p) = RED;
      }
    recount(p);
    return p;
  }

  template <class Node_Type>
  struct Rb_Family
  {
    using Node = Node_Type;
    using Subtree = Rb_Subtree<Node>;

    static constexpr size_t Num_Shapes = 1 + 1 + 4 + 16 + 400;

    static Node * make(Pool<Node> & pool, size_t i)
    {
      int height = 0;
      for (; i >= num_black(height) + num_red(height); ++height)
        i -= num_black(height) + num_red(height);
      return make_rb(pool, height, i);
    }

    static int checked_height(Node * root)
    {
      if constexpr (RankedBinNodeLike<Node>)
        return red_black_height_rk(root);
      else
        return red_black_height(root);
    }
  };

  // Gives to the nodes of a tree, in order, the keys from `first` on
  template <class Node>
  int number_from(Node * root, int first)
  {
    infix_for_each(root, [&first] (Node * p) { KEY(p) = first++; });
    return first;
  }

  // True if the tree has the keys [first, last), in order
  template <class Node>
  bool has_range(Node * root, int first, const int last)
  {
    bool right = true;
    infix_for_each(root, [&] (Node * p) { right = right and KEY(p) == first++; });
    return right and first == last;
  }
}

template <class Family>
struct EveryShape : ::testing::Test {};

using Families = ::testing::Types<Avl_Family<AvlNode<int>>, Avl_Family<AvlNodeRk<int>>,
                                  Rb_Family<RbNode<int>>, Rb_Family<RbNodeRk<int>>>;
TYPED_TEST_SUITE(EveryShape, Families);

// The enumeration makes valid trees: all of them, and no two alike
TYPED_TEST(EveryShape, AreValidTrees)
{
  using Node = typename TypeParam::Node;
  Pool<Node> pool;
  for (size_t i = 0; i < TypeParam::Num_Shapes; ++i)
    {
      pool.clear();
      Node * root = TypeParam::make(pool, i);
      ASSERT_GE(TypeParam::checked_height(root), 0) << i;
      ASSERT_EQ(TypeParam::Subtree::whole(root).height, TypeParam::checked_height(root)) << i;
    }
}

TYPED_TEST(EveryShape, JoinWithEveryOther)
{
  using Node = typename TypeParam::Node;
  using Subtree = typename TypeParam::Subtree;

  Pool<Node> pool;
  for (size_t i = 0; i < TypeParam::Num_Shapes; ++i)
    for (size_t j = 0; j < TypeParam::Num_Shapes; ++j)
      {
        pool.clear();
        Node * left = TypeParam::make(pool, i);
        Node * pivot = pool.make();
        Node * right = TypeParam::make(pool, j);
        const int place = number_from(left, 0);
        KEY(pivot) = place;
        const int n = number_from(right, place + 1);

        const Subtree joined =
          Subtree::join(Subtree::whole(left), pivot, Subtree::whole(right));

        // the height that it says is the one that the next join trusts
        ASSERT_EQ(TypeParam::checked_height(joined.root), joined.height) << i << ' ' << j;
        ASSERT_TRUE(has_range(joined.root, 0, n)) << i << ' ' << j;
      }
}

// By each node, and by each place between two of them
TYPED_TEST(EveryShape, SplitByEveryPlace)
{
  using Node = typename TypeParam::Node;
  using Subtree = typename TypeParam::Subtree;

  Pool<Node> pool;
  for (size_t i = 0; i < TypeParam::Num_Shapes; ++i)
    {
      pool.clear();
      const int n = number_from(TypeParam::make(pool, i), 0);

      for (int twice = -1; twice < 2 * n; ++twice)  // odd: between two nodes
        {
          pool.clear();
          Node * root = TypeParam::make(pool, i);
          number_from(root, 0);

          const auto parts = split_balanced(Subtree::whole(root), [twice] (Node * p)
            {
              return twice < 2 * KEY(p) ? Balanced_Split_Side::Left
                                        : twice > 2 * KEY(p) ? Balanced_Split_Side::Right
                                                             : Balanced_Split_Side::Here;
            });

          const bool at_node = twice % 2 == 0;
          const int place = at_node ? twice / 2 : (twice + 1) / 2;
          ASSERT_EQ(parts.here != nullptr, at_node);
          if (at_node)
            {
              ASSERT_EQ(KEY(parts.here), place);
              ASSERT_EQ(LLINK(parts.here), Node::NullPtr);
              ASSERT_EQ(RLINK(parts.here), Node::NullPtr);
            }
          ASSERT_EQ(TypeParam::checked_height(parts.before.root), parts.before.height);
          ASSERT_EQ(TypeParam::checked_height(parts.after.root), parts.after.height);
          ASSERT_TRUE(has_range(parts.before.root, 0, place));
          ASSERT_TRUE(has_range(parts.after.root, at_node ? place + 1 : place, n));
        }
    }
}

// --------------------------- the ranked trees -----------------------------

namespace
{
  template <class Tree>
  struct Owner  // frees the nodes that are still in the tree
  {
    Tree tree;
    ~Owner() { destroyRec(tree.getRoot()); }
  };

  template <class Tree>
  Array<typename Tree::Node *> nodes_of(Tree & tree)
  {
    Array<typename Tree::Node *> nodes;
    infix_for_each(tree.getRoot(), [&nodes] (typename Tree::Node * p) { nodes.append(p); });
    return nodes;
  }

  // The nodes of `a` and then those of `b`
  template <class T>
  Array<T> together(const Array<T> & a, const Array<T> & b)
  {
    Array<T> all = a;
    for (const T & x : b)
      all.append(x);
    return all;
  }

  // Puts in `tree` `n` keys, repeated `times` each, in some order; from
  // time to time it removes one, so that the shape is not one that only
  // insertions leave
  template <class Tree>
  void fill(Tree & tree, const int n, const int times, const unsigned seed, const int first = 0)
  {
    using Node = typename Tree::Node;
    std::mt19937 rng(seed);
    Array<int> keys;
    for (int i = 0; i < n; ++i)
      keys.append(first + i / times);
    for (int i = n - 1; i > 0 and seed != 0; --i)  // seed 0: in order
      std::swap(keys(i), keys(rng() % (i + 1)));

    for (const int k : keys)
      {
        (void) tree.insert_dup(new Node(k));
        if (seed != 0 and rng() % 3 == 0)
          {
            Node * p = tree.remove(keys(rng() % keys.size()));
            if (p != nullptr)
              {
                p->reset();
                (void) tree.insert_dup(p);
              }
          }
      }
  }
}

template <class Tree>
struct RankedBalancedTree : ::testing::Test {};

using Ranked_Trees = ::testing::Types<Avl_Tree_Rk<int>, Rb_Tree_Rk<int>,
                                      HtdRbTreeRk<int>, TdRbTreeRk<int>>;
TYPED_TEST_SUITE(RankedBalancedTree, Ranked_Trees);

// The nodes stay in their order, also those with the same key, which the
// splits lost: they took a node that was already there for a repeated one
TYPED_TEST(RankedBalancedTree, SplitByPositionKeepsEveryNode)
{
  for (const int n : {0, 1, 2, 3, 7, 20, 33, 100})
    for (const int times : {1, 3, 200})
      for (unsigned seed = 0; seed < 3; ++seed)
        for (int pos = 0; pos <= n; ++pos)
          {
            Owner<TypeParam> t, a, b;
            fill(t.tree, n, times, seed);
            const auto before = nodes_of(t.tree);

            t.tree.split_pos(pos, a.tree, b.tree);

            ASSERT_EQ(t.tree.size(), 0);
            ASSERT_EQ(a.tree.size(), static_cast<size_t>(pos));
            ASSERT_TRUE(a.tree.verify() and b.tree.verify());
            ASSERT_EQ(together(nodes_of(a.tree), nodes_of(b.tree)), before);
          }
}

template <class Tree>
struct JoinableTree : ::testing::Test {};

using Joinable_Trees = ::testing::Types<Avl_Tree_Rk<int>, Rb_Tree_Rk<int>>;
TYPED_TEST_SUITE(JoinableTree, Joinable_Trees);

TYPED_TEST(JoinableTree, SplitByKeyKeepsEveryNode)
{
  for (const int n : {0, 1, 2, 3, 7, 20, 60})
    for (const int times : {1, 3, 200})
      for (unsigned seed = 0; seed < 3; ++seed)
        for (int key = -1; key <= n / times + 1; ++key)
          {
            Owner<TypeParam> t, a, b;
            fill(t.tree, n, times, seed);
            const auto before = nodes_of(t.tree);

            Array<typename TypeParam::Node *> found;
            if (auto * p = t.tree.split_key(key, a.tree, b.tree); p != nullptr)
              {
                ASSERT_EQ(KEY(p), key);
                ASSERT_EQ(LLINK(p), TypeParam::Node::NullPtr);
                ASSERT_EQ(RLINK(p), TypeParam::Node::NullPtr);
                found.append(p);
              }

            ASSERT_EQ(found.is_empty(), key < 0 or key * times >= n);
            ASSERT_EQ(t.tree.size(), 0);
            ASSERT_TRUE(a.tree.verify() and b.tree.verify());
            ASSERT_EQ(together(together(nodes_of(a.tree), found), nodes_of(b.tree)), before);
            for (auto * p : nodes_of(a.tree))
              ASSERT_LE(KEY(p), key);
            for (auto * p : nodes_of(b.tree))
              ASSERT_GE(KEY(p), key);

            for (auto * p : found)
              delete p;
          }
}

TYPED_TEST(JoinableTree, SplitByRepeatedKeyKeepsEveryNode)
{
  for (const int n : {0, 1, 2, 3, 7, 20, 60})
    for (const int times : {1, 3, 200})
      for (unsigned seed = 0; seed < 3; ++seed)
        for (int key = -1; key <= n / times + 1; ++key)
          {
            Owner<TypeParam> t, a, b;
            fill(t.tree, n, times, seed);
            const auto before = nodes_of(t.tree);

            t.tree.split_key_dup(key, a.tree, b.tree);

            ASSERT_EQ(t.tree.size(), 0);
            ASSERT_TRUE(a.tree.verify() and b.tree.verify());
            ASSERT_EQ(together(nodes_of(a.tree), nodes_of(b.tree)), before);
            for (auto * p : nodes_of(a.tree))
              ASSERT_LE(KEY(p), key);
            for (auto * p : nodes_of(b.tree))
              ASSERT_GT(KEY(p), key);
          }
}

// Trees of every pair of these sizes, so of every difference of height; the
// last key of the first one may also be the first key of the second one
TYPED_TEST(JoinableTree, JoinKeepsEveryNode)
{
  const Array<int> sizes = {0, 1, 2, 3, 5, 9, 17, 40, 200, 3000};
  for (const int n : sizes)
    for (const int m : sizes)
      for (const int times : {1, 3})
        for (unsigned seed = 0; seed < 2; ++seed)
          {
            Owner<TypeParam> a, b;
            fill(a.tree, n, times, seed);
            fill(b.tree, m, times, seed, n == 0 ? 0 : (n - 1) / times);
            const auto before = together(nodes_of(a.tree), nodes_of(b.tree));

            a.tree.join_exclusive(b.tree);

            ASSERT_EQ(b.tree.size(), 0);
            ASSERT_TRUE(a.tree.verify()) << n << ' ' << m;
            ASSERT_EQ(nodes_of(a.tree), before) << n << ' ' << m;
          }
}

// Trees that already have nodes keep them, and take the new ones too
TYPED_TEST(JoinableTree, SplitIntoTreesWithNodes)
{
  for (const int pos : {0, 1, 10, 29, 30, 50})
    {
      Owner<TypeParam> t, a, b;
      fill(t.tree, 30, 2, 1);
      fill(a.tree, 8, 1, 2);
      fill(b.tree, 9, 1, 3, 10);

      t.tree.split_pos(pos, a.tree, b.tree);

      EXPECT_EQ(t.tree.size(), 0);
      EXPECT_EQ(a.tree.size(), 8 + std::min(pos, 30));
      EXPECT_EQ(b.tree.size(), 9 + 30 - std::min(pos, 30));
      EXPECT_TRUE(a.tree.verify() and b.tree.verify());
    }

  Owner<TypeParam> t, a;  // both parts to the same tree
  fill(t.tree, 30, 1, 1);
  t.tree.split_key_dup(11, a.tree, a.tree);
  EXPECT_EQ(a.tree.size(), 30);
  EXPECT_TRUE(a.tree.verify());

  Owner<TypeParam> b;  // the tree keeps the first part for itself
  a.tree.split_key_dup(11, a.tree, b.tree);
  EXPECT_EQ(a.tree.size(), 12);
  EXPECT_EQ(b.tree.size(), 18);
  EXPECT_TRUE(a.tree.verify() and b.tree.verify());
}

namespace
{
  size_t num_comparisons = 0;

  struct Counted_Less
  {
    bool operator () (const int a, const int b) const noexcept
    {
      ++num_comparisons;
      return a < b;
    }
  };

  template <class Tree>
  void expect_few_comparisons()
  {
    constexpr int n = 100000;
    Owner<Tree> t, a, b;
    fill(t.tree, n, 1, 0);

    num_comparisons = 0;
    t.tree.split_pos(n / 3, a.tree, b.tree);
    EXPECT_EQ(num_comparisons, 0);

    a.tree.join_exclusive(b.tree);
    EXPECT_EQ(num_comparisons, 0);
    EXPECT_EQ(a.tree.size(), static_cast<size_t>(n));

    delete a.tree.split_key(n / 2, t.tree, b.tree);
    EXPECT_LE(num_comparisons, 2 * 2 * 17);  // 2 in each level

    num_comparisons = 0;
    b.tree.split_key_dup(3 * n / 4, a.tree, b.tree);
    EXPECT_LE(num_comparisons, 2 * 17);
  }
}

// They moved the nodes one by one, with a search for each of them
TEST(JoinableTreeCost, OnlyTheSplitsByKeyCompare)
{
  expect_few_comparisons<Avl_Tree_Rk<int, Counted_Less>>();
  expect_few_comparisons<Rb_Tree_Rk<int, Counted_Less>>();
}

// ---------------------------- the removal -------------------------------

// Every tree of up to 7 keys that some order of insertion leaves, and each
// of its keys, or none of them, removed: the counters of verify()
TYPED_TEST(RankedBalancedTree, RemovalKeepsTheCounters)
{
  using Node = typename TypeParam::Node;
  for (int n = 1; n <= 7; ++n)
    {
      Array<int> order;
      for (int i = 0; i < n; ++i)
        order.append(2 * i);

      do
        for (int key = -1; key < 2 * n; ++key)
          {
            if (key >= 0 and key % 2 == 1 and key != 2 * n - 1 and n > 4)
              continue;  // an absent key in the middle, only in small trees

            Owner<TypeParam> t;
            for (const int k : order)
              (void) t.tree.insert(new Node(k));

            Node * p = t.tree.remove(key);
            const bool present = key >= 0 and key % 2 == 0;
            ASSERT_EQ(p != nullptr, present);
            ASSERT_TRUE(t.tree.verify()) << n << ' ' << key;
            ASSERT_EQ(t.tree.size(), static_cast<size_t>(present ? n - 1 : n));

            if (p != nullptr)  // what was removed can be inserted again
              {
                ASSERT_EQ(KEY(p), key);
                p->reset();
                ASSERT_EQ(t.tree.insert(p), p);
                ASSERT_TRUE(t.tree.verify());
              }
          }
      while (std::next_permutation(&order(0), &order(0) + n));
    }
}

template <class Tree>
struct EveryBalancedTree : ::testing::Test {};

using Balanced_Trees =
  ::testing::Types<Avl_Tree<int>, Avl_Tree_Rk<int>, Rb_Tree<int>, Rb_Tree_Rk<int>,
                   HtdRbTree<int>, HtdRbTreeRk<int>, TdRbTree<int>, TdRbTreeRk<int>>;
TYPED_TEST_SUITE(EveryBalancedTree, Balanced_Trees);

// Avl_Tree_Rk gave the node with its counter in 0, and the tree where it
// went in again counted wrong
TYPED_TEST(EveryBalancedTree, TakesARemovedNodeAsItCameOut)
{
  using Node = typename TypeParam::Node;
  Owner<TypeParam> t;
  fill(t.tree, 40, 1, 1);

  for (int round = 0; round < 3; ++round)
    for (int key = 0; key < 40; ++key)
      {
        Node * p = t.tree.remove(key);
        ASSERT_NE(p, nullptr);
        ASSERT_EQ(LLINK(p), Node::NullPtr);
        ASSERT_EQ(RLINK(p), Node::NullPtr);
        if constexpr (RankedBinNodeLike<Node>)
          ASSERT_EQ(COUNT(p), 1);

        ASSERT_TRUE(t.tree.verify());
        ASSERT_EQ(t.tree.insert(p), p);
        ASSERT_TRUE(t.tree.verify()) << round << ' ' << key;
      }
}

// Larger trees, until nothing is left, also with repeated keys
TYPED_TEST(RankedBalancedTree, RemovalUntilEmptyKeepsTheCounters)
{
  for (const int times : {1, 4})
    for (unsigned seed = 0; seed < 4; ++seed)
      {
        constexpr int n = 600;
        Owner<TypeParam> t;
        fill(t.tree, n, times, seed);
        std::mt19937 rng(seed + 10);

        for (size_t left = n; left > 0; --left)
          {
            auto * p = t.tree.select(rng() % left);
            if constexpr (requires { t.tree.remove_pos(left); })
              p = rng() % 2 == 0 ? t.tree.remove_pos(rng() % left) : t.tree.remove(KEY(p));
            else
              p = t.tree.remove(KEY(p));
            ASSERT_NE(p, nullptr);
            delete p;
            ASSERT_EQ(t.tree.size(), left - 1);
            ASSERT_TRUE(t.tree.verify());
          }
      }
}

// ------------------------------ the sets --------------------------------

template <class Set>
struct SplitSet : ::testing::Test {};

using Sets = ::testing::Types<DynSetTree<int, Avl_Tree_Rk>, DynSetTree<int, Rb_Tree_Rk>,
                              DynSetTree<int, Treap>, DynSetTree<int, Treap_Rk>,
                              DynSetTree<int, Rand_Tree>>;
TYPED_TEST_SUITE(SplitSet, Sets);

// split_key() of a set does nothing if the key is there. Over the trees that
// give the node of the key it did the opposite: it lost the key, and with an
// absent one it said that it had not split, and left the set without nodes
TYPED_TEST(SplitSet, SplitsOnlyByAnAbsentKey)
{
  for (int key = -1; key <= 40; ++key)
    {
      TypeParam set, l, r;
      for (int i = 0; i < 20; ++i)
        set.insert(2 * i);

      const bool absent = key < 0 or key >= 40 or key % 2 == 1;
      ASSERT_EQ(set.split_key(key, l, r), absent) << key;

      const size_t less = key < 0 ? 0 : std::min(20, (key + 1) / 2);
      ASSERT_EQ(set.size(), absent ? 0 : 20) << key;
      ASSERT_EQ(l.size(), absent ? less : 0) << key;
      ASSERT_EQ(r.size(), absent ? 20 - less : 0) << key;
      for (int i = 0; i < 20; ++i)
        {
          const TypeParam & holder = not absent ? set : 2 * i < key ? l : r;
          ASSERT_NE(holder.search(2 * i), nullptr) << key << ' ' << i;
        }
    }
}

// The size that a set says, against its keys counted one by one
template <class Set>
void expect_keys(const Set & set, const size_t n, const long long sum)
{
  size_t counted = 0;
  long long total = 0;
  set.for_each([&] (const int key) { ++counted; total += key; });
  ASSERT_EQ(counted, n);
  ASSERT_EQ(total, sum);
  ASSERT_EQ(set.size(), n);
}

// The sizes come from those of before, and not from counting the nodes, or
// from the counter of the root
TYPED_TEST(SplitSet, KnowsItsSizeAfterEachOperation)
{
  using Tree = typename TypeParam::Tree_Type;
  // Treap::split_key_dup() is the only one that says otherwise
  constexpr bool equal_goes_left = not std::is_same_v<Tree, Treap<int, Aleph::less<int>>>;

  for (const int n : {0, 1, 2, 3, 40})
    for (const int m : {0, 1, 2, 3, 40})
      for (const int step : {1, 2, 100})  // almost all in both, some, few
        {
          const auto filled = [] (TypeParam & set, const int count, const int by)
          {
            long long sum = 0;
            for (int i = 0; i < count; ++i)
              {
                set.insert(i * by);
                sum += i * by;
              }
            return sum;
          };

          int common = 0;
          long long common_sum = 0;
          for (int i = 0; i < m; ++i)
            if (i * step < n)
              {
                ++common;
                common_sum += i * step;
              }

          if constexpr (requires (Tree & x) { x.join(x, x); })
            for (const int before : {0, 1, 5})  // the nodes that dup has
              {
                TypeParam s, t, dup;
                const long long sum = filled(s, n, 1) + filled(t, m, step);
                long long dup_sum = 0;
                for (int i = 0; i < before; ++i)
                  {
                    dup.insert(1000000 + i);
                    dup_sum += 1000000 + i;
                  }
                s.join(t, dup);
                expect_keys(s, n + m - common, sum - common_sum);
                expect_keys(t, 0, 0);
                expect_keys(dup, before + common, dup_sum + common_sum);
              }

          if constexpr (requires (Tree & x) { x.join_dup(x); })
            {
              TypeParam s, t;
              const long long sum = filled(s, n, 1) + filled(t, m, step);
              s.join_dup(t);
              expect_keys(s, n + m, sum);
              expect_keys(t, 0, 0);

              for (int key = -1; key <= n; ++key)
                {
                  TypeParam all, u, l, r;
                  const long long whole = filled(all, n, 1) + filled(u, m, step);
                  all.join_dup(u);
                  size_t less = 0;
                  long long less_sum = 0;
                  all.for_each([&] (const int k)
                               {
                                 if (equal_goes_left ? k <= key : k < key)
                                   {
                                     ++less;
                                     less_sum += k;
                                   }
                               });
                  all.split_key_dup(key, l, r);
                  expect_keys(all, 0, 0);
                  expect_keys(l, less, less_sum);
                  expect_keys(r, n + m - less, whole - less_sum);
                }
            }
        }
}

// The parts may have nodes already: only the ranked balanced trees keep them
template <class Set>
struct SplitIntoSetsWithKeys : ::testing::Test {};

using Keeping_Sets = ::testing::Types<DynSetTree<int, Avl_Tree_Rk>, DynSetTree<int, Rb_Tree_Rk>>;
TYPED_TEST_SUITE(SplitIntoSetsWithKeys, Keeping_Sets);

TYPED_TEST(SplitIntoSetsWithKeys, KnowTheirSizes)
{
  for (const int in_l : {0, 3})
    for (const int in_r : {0, 3})
      {
        TypeParam set, l, r;
        for (int i = 0; i < 20; ++i)
          set.insert(2 * i);  // they add up to 380
        for (int i = 0; i < in_l; ++i)
          l.insert(-1 - i);
        for (int i = 0; i < in_r; ++i)
          r.insert(100 + i);

        ASSERT_TRUE(set.split_key(9, l, r));  // 0, 2, 4, 6 and 8 to l
        expect_keys(set, 0, 0);
        expect_keys(l, 5 + in_l, 20 - (in_l == 3 ? 6 : 0));
        expect_keys(r, 15 + in_r, 360 + (in_r == 3 ? 303 : 0));
      }
}

int main(int argc, char ** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
