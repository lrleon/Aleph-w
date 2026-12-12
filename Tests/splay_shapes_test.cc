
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
 * @file splay_shapes_test.cc
 * @brief Every operation of the splay trees on every tree of a few nodes.
 *
 * What a top-down splay does depends on the shape of the tree and on where
 * the key falls among those of its nodes, and on nothing else. These tests
 * go through every binary tree of up to eight nodes, with each key that is
 * in it and one in each gap between them; up to six nodes, with every way
 * of repeating keys too. On each one they run each operation that splays,
 * of the four trees, and compare what it leaves, node by node, with what
 * the top-down splay of Sleator and Tarjan leaves, written here apart, on
 * nodes of its own and with the header node of their paper.
 *
 * The trees used to build a whole node, with a key built by default, as
 * the header of each splay. They build none now: the same run counts the
 * keys that each operation builds, in any way, and another one runs them
 * with a key whose default construction throws. A test checks the
 * comparison itself, on what no case gives: a cycle, a key changed, and
 * pointers that are not nodes; and a last one, that the keys count each
 * way of building one.
 */

# include <cstddef>
# include <stdexcept>
# include <string>
# include <utility>

# include <gtest/gtest.h>

# include <tpl_splay_tree.H>
# include <tpl_splay_treeRk.H>

using namespace Aleph;

namespace
{
  // Every tree of up to this many nodes, with keys that are all different
  constexpr size_t Max_Nodes = 8;

  // And every one of up to this many with every way of repeating keys
  constexpr size_t Max_Nodes_With_Ties = 6;

  // The number of binary trees of 0, 1, ... nodes: the Catalan numbers
  constexpr size_t Shapes[] = {1, 1, 2, 5, 14, 42, 132, 429, 1430};

  // A node of the reference
  struct Ref
  {
    long key = 0;
    Ref *left = nullptr;
    Ref *right = nullptr;
  };

  size_t size_of(const Ref *p) noexcept
  {
    return p == nullptr ? 0 : size_of(p->left) + 1 + size_of(p->right);
  }

  // The top-down splay of Sleator and Tarjan ("Self-adjusting binary search
  // trees", 1985), as the code of Sleator writes it. The trees of what goes
  // before the key and of what goes after it hang from a header node;
  // `last_before` and `first_after` are the nodes where they grow.
  // `side(p)` says where the key falls from the node p: below zero, at its
  // left; above zero, at its right; zero, in it
  template <class Side>
  Ref *reference_splay(Ref *t, Side side)
  {
    Ref header;
    Ref *last_before = &header;
    Ref *first_after = &header;
    while (true)
      if (const int s = side(t); s < 0)
        {
          if (t->left == nullptr)
            break;
          if (side(t->left) < 0)  // zig-zig: rotate to the right
            {
              Ref *child = t->left;
              t->left = child->right;
              child->right = t;
              t = child;
              if (t->left == nullptr)
                break;
            }
          first_after->left = t;  // t and its right subtree go after the key
          first_after = t;
          t = t->left;
        }
      else if (s > 0)
        {
          if (t->right == nullptr)
            break;
          if (side(t->right) > 0)  // zig-zig: rotate to the left
            {
              Ref *child = t->right;
              t->right = child->left;
              child->left = t;
              t = child;
              if (t->right == nullptr)
                break;
            }
          last_before->right = t;  // t and its left subtree go before the key
          last_before = t;
          t = t->right;
        }
      else
        break;

    last_before->right = t->left;
    first_after->left = t->right;
    t->left = header.right;
    t->right = header.left;

    return t;
  }

  // What the operations of a splay tree do with that splay
  struct Reference
  {
    Ref *root = nullptr;

    // The tree that keeps counters removes a root that has no right
    // subtree without a splay: its left subtree is the tree
    bool ranked = false;

    static int side_of(const long key, const Ref *p) noexcept
    {
      return key < p->key ? -1 : (p->key < key ? 1 : 0);
    }

    // Splays `key`, and says where it falls from the new root
    int splay(const long key)
    {
      root = reference_splay(root, [key] (const Ref *p) { return side_of(key, p); });
      return side_of(key, root);
    }

    Ref *search(const long key)
    {
      return root != nullptr and splay(key) == 0 ? root : nullptr;
    }

    // p as the root, between what goes before its key and what goes after
    // it; a key equal to that of the root goes after it
    Ref *put_as_root(Ref *p) noexcept
    {
      if (p->key < root->key)
        {
          p->left = root->left;
          p->right = root;
          root->left = nullptr;
        }
      else
        {
          p->right = root->right;
          p->left = root;
          root->right = nullptr;
        }
      return root = p;
    }

    Ref *insert(Ref *p)
    {
      if (root == nullptr)
        return root = p;
      return splay(p->key) == 0 ? nullptr : put_as_root(p);
    }

    Ref *insert_dup(Ref *p)
    {
      if (root == nullptr)
        return root = p;
      (void) splay(p->key);
      return put_as_root(p);
    }

    Ref *search_or_insert(Ref *p)
    {
      if (root == nullptr)
        return root = p;
      return splay(p->key) == 0 ? root : put_as_root(p);
    }

    Ref *remove(const long key)
    {
      if (root == nullptr or splay(key) != 0)
        return nullptr;

      Ref *removed = root;
      if (root->left == nullptr)
        root = root->right;
      else if (ranked and root->right == nullptr)
        root = root->left;
      else
        {
          // the greatest of the left subtree, splayed, takes the right one
          root = reference_splay(root->left, [] (const Ref *) { return 1; });
          root->right = removed->right;
        }
      removed->left = removed->right = nullptr;

      return removed;
    }
  };

  // The operations that splay; the last two, of the trees that keep
  // counters
  enum class Op
  {
    Splay, Search, Insert, Insert_Dup, Search_Or_Insert, Remove, Position, Find_Position
  };

  constexpr Op Operations[] = {Op::Splay, Op::Search, Op::Insert, Op::Insert_Dup,
                               Op::Search_Or_Insert, Op::Remove, Op::Position,
                               Op::Find_Position};

  constexpr const char *Names[] = {"splay", "search", "insert", "insert_dup",
                                   "search_or_insert", "remove", "position",
                                   "find_position"};

  // What number_of() gives for what is not a node of a case: nullptr, which
  // an operation gives when it finds no node; `Node::NullPtr`, the sentinel
  // of the trees that keep counters, which is not nullptr; and a pointer to
  // none of the nodes. Each one has a number of its own, so that one of
  // them given for another is a failure
  constexpr long No_Node = -1;
  constexpr long Sentinel = -2;
  constexpr long Foreign = -3;

  // What an operation gives
  struct Outcome
  {
    long node = No_Node;  // the node that it returns, as number_of() numbers it
    long position = 0;    // and the position, of those that give one

    bool operator == (const Outcome &) const noexcept = default;
  };

  // A tree and its mirror of the reference. The nodes 0, 1, ..., n - 1 are
  // those of the tree, in order; the node n is one more, to insert
  template <class Tree>
  struct Case
  {
    using Node = typename Tree::Node;
    using Key = typename Tree::key_type;

    static constexpr bool ranked = requires (Node *p) { p->getCount(); };

    Tree tree;
    Node nodes[Max_Nodes + 1];
    Ref refs[Max_Nodes + 1];
    Reference reference;
    size_t n = 0;
    long greatest = 0;  // the greatest key, 0 without nodes
    long built = 0;     // the keys that the last operation built, in any way

    // The tree number `shape` of those of `count` nodes. The keys are 10,
    // 20, ...; the node i has the key of the one before it if the bit
    // i - 1 of `ties` is set
    Case(const size_t count, const size_t shape, const size_t ties) : n(count)
    {
      for (size_t i = 0; i < n; ++i)
        {
          if (i == 0 or (ties >> (i - 1) & 1) == 0)
            greatest += 10;
          KEY(&nodes[i]) = refs[i].key = greatest;
        }
      reference.ranked = ranked;
      tree.getRoot() = build(0, n, shape);
      reference.root = mirror_of(tree.getRoot());
    }

    Case(const Case &) = delete;
    Case & operator = (const Case &) = delete;

    // The number of p among the nodes of the case, or No_Node, Sentinel or
    // Foreign. It compares p with each node and subtracts no pointers: a
    // pointer to none of them is a failure, and not undefined behavior
    long number_of(const Node *p) const noexcept
    {
      if (p == nullptr)
        return No_Node;
      if (p == Node::NullPtr)
        return Sentinel;
      for (size_t i = 0; i <= n; ++i)
        if (p == &nodes[i])
          return static_cast<long>(i);
      return Foreign;
    }

    long number_of(const Ref *p) const noexcept
    {
      if (p == nullptr)
        return No_Node;
      for (size_t i = 0; i <= n; ++i)
        if (p == &refs[i])
          return static_cast<long>(i);
      return Foreign;
    }

    Ref *mirror_of(const Node *p) noexcept
    {
      const long i = number_of(p);
      return i < 0 ? nullptr : &refs[i];
    }

    // The number of the keys of the tree that are less than `key`: the gap
    // where it would go, for a key that is not in the tree
    long keys_less_than(const long key) const noexcept
    {
      long lt = 0;
      for (size_t i = 0; i < n; ++i)
        if (refs[i].key < key)
          ++lt;
      return lt;
    }

    // Builds on the nodes first, ..., first + count - 1, and on their
    // mirrors, the tree number `shape` of those of `count` nodes: those
    // whose root has no node at its left go first, each with every right
    // subtree, and so on
    Node *build(const size_t first, const size_t count, size_t shape)
    {
      if (count == 0)
        return Node::NullPtr;

      size_t at_left = 0;
      for (; shape >= Shapes[at_left] * Shapes[count - 1 - at_left]; ++at_left)
        shape -= Shapes[at_left] * Shapes[count - 1 - at_left];
      const size_t at_right = count - 1 - at_left;

      Node *p = &nodes[first + at_left];
      LLINK(p) = build(first, at_left, shape / Shapes[at_right]);
      RLINK(p) = build(first + at_left + 1, at_right, shape % Shapes[at_right]);
      refs[first + at_left].left = mirror_of(LLINK(p));
      refs[first + at_left].right = mirror_of(RLINK(p));
      if constexpr (ranked)
        COUNT(p) = count;

      return p;
    }

    // What `op` with `key` gives on the tree. The key and the node to
    // insert are made before, so that `built` counts the keys that the
    // operation itself builds: by default, from a long, by copy or by move
    Outcome done(const Op op, const long key)
    {
      Node *fresh = &nodes[n];
      KEY(fresh) = key;
      const Key k = key;
      const long built_before = Key::built;
      const Outcome outcome = run(op, k, fresh);
      built = Key::built - built_before;
      return outcome;
    }

    Outcome run(const Op op, const Key & key, Node *fresh)
    {
      switch (op)
        {
        case Op::Splay:
          tree.splay(key);
          return {};
        case Op::Search: return {number_of(tree.search(key))};
        case Op::Insert: return {number_of(tree.insert(fresh))};
        case Op::Insert_Dup: return {number_of(tree.insert_dup(fresh))};
        case Op::Search_Or_Insert: return {number_of(tree.search_or_insert(fresh))};
        case Op::Remove: return {number_of(tree.remove(key))};
        case Op::Position:
        case Op::Find_Position:
          if constexpr (ranked)
            {
              const auto found = op == Op::Position ? tree.position(key) : tree.find_position(key);
              return {number_of(found.second), found.first};
            }
        }
      return {};
    }

    // And on the reference. The nodes are numbered in order, so that the
    // number of a node is its position. A key that is not in the tree goes
    // in the gap after its `lt` keys less than it, between the nodes lt - 1
    // and lt. For such a key, position() gives -1 and no node, and
    // find_position() the node that the splay leaves at the root, one of
    // those two: lt with the node before the gap, and lt - 1 with the one
    // after it. So do all the trees that keep counters (DynSetRankedOps, in
    // dynsettree.cc), though the documentation of find_position() promises
    // lt with both: what it should give is a question apart from the
    // splay, and this test only asks that the splay keep what it gives
    Outcome expected(const Op op, const long key)
    {
      Ref *fresh = &refs[n];
      fresh->key = key;
      switch (op)
        {
        case Op::Splay:
          (void) reference.splay(key);
          return {};
        case Op::Search: return {number_of(reference.search(key))};
        case Op::Insert: return {number_of(reference.insert(fresh))};
        case Op::Insert_Dup: return {number_of(reference.insert_dup(fresh))};
        case Op::Search_Or_Insert: return {number_of(reference.search_or_insert(fresh))};
        case Op::Remove: return {number_of(reference.remove(key))};
        case Op::Position:
          if (const Ref *found = reference.search(key); found != nullptr)
            return {number_of(found), number_of(found)};
          return {No_Node, -1};
        case Op::Find_Position:
          if (reference.root == nullptr)
            return {No_Node, -1};
          else if (const int side = reference.splay(key); side == 0)
            return {number_of(reference.root), number_of(reference.root)};
          else if (const long lt = keys_less_than(key); side > 0)
            return {lt - 1, lt};  // the node before the gap
          else
            return {lt, lt - 1};  // the node after it
        }
      return {};
    }

    // Whether the tree of root p is that of root q of the reference: the
    // same nodes in the same places, each with its key and, in a tree that
    // keeps counters, with the size of its tree. It goes down the
    // reference, which has no cycle, so that it ends whatever the links of
    // the tree are
    bool same(Node *p, const Ref *q) const noexcept
    {
      if (p == Node::NullPtr or q == nullptr)
        return p == Node::NullPtr and q == nullptr;
      if (number_of(p) != number_of(q) or KEY(p).value != q->key)
        return false;
      if constexpr (ranked)
        {
          if (COUNT(p) != size_of(q))
            return false;
        }
      return same(LLINK(p), q->left) and same(RLINK(p), q->right);
    }

    // Whether the node is as one out of a tree
    bool is_alone(Node *p) const noexcept
    {
      if constexpr (ranked)
        {
          if (COUNT(p) != 1)
            return false;
        }
      return LLINK(p) == Node::NullPtr and RLINK(p) == Node::NullPtr;
    }

    // A tree as text: each node as its number, with its key after an = if
    // it is not that of the reference, and its counter if it keeps one,
    // between its subtrees; a dot is an empty tree. A node met before, as
    // in a cycle, is its number after an @, and its links are not followed
    // again; what is not a node, its number after a !. So the text ends
    // whatever the links of the tree are
    std::string text_of(Node *p) const
    {
      unsigned long seen = 0;
      return text_of(p, seen);
    }

    std::string text_of(Node *p, unsigned long & seen) const
    {
      if (p == Node::NullPtr)
        return ".";
      const long i = number_of(p);
      if (i < 0)
        return "!" + std::to_string(i);
      if (seen >> i & 1)
        return "@" + std::to_string(i);
      seen |= 1ul << i;
      std::string s = "(" + text_of(LLINK(p), seen) + " " + std::to_string(i);
      if (KEY(p).value != refs[i].key)
        s += "=" + std::to_string(KEY(p).value);
      if constexpr (ranked)
        s += ":" + std::to_string(COUNT(p));
      return s + " " + text_of(RLINK(p), seen) + ")";
    }

    std::string text_of(const Ref *p) const
    {
      if (p == nullptr)
        return ".";
      std::string s = "(" + text_of(p->left) + " " + std::to_string(number_of(p));
      if (ranked)
        s += ":" + std::to_string(size_of(p));
      return s + " " + text_of(p->right) + ")";
    }

    // The text of a tree as this builds it
    static std::string text_of_new(const size_t count, const size_t shape, const size_t ties)
    {
      Case c(count, shape, ties);
      return c.text_of(c.tree.getRoot());
    }
  };

  // A key that counts how many of it are built, in any way, and whose
  // default construction throws when the test asks for it
  struct Counted_Key
  {
    static inline long built = 0;
    static inline bool throws = false;

    long value = 0;

    Counted_Key()
    {
      ++built;
      if (throws)
        throw std::runtime_error("a key was built by default");
    }

    Counted_Key(const long v) noexcept : value(v) { ++built; }

    Counted_Key(const Counted_Key & key) noexcept : value(key.value) { ++built; }

    Counted_Key(Counted_Key && key) noexcept : value(key.value) { ++built; }

    Counted_Key & operator = (const Counted_Key &) noexcept = default;

    Counted_Key & operator = (Counted_Key &&) noexcept = default;

    bool operator < (const Counted_Key & key) const noexcept { return value < key.value; }
  };

  // Makes the default construction of a Counted_Key throw while it lives,
  // if asked to
  struct Throwing_Keys
  {
    explicit Throwing_Keys(const bool throwing) noexcept { Counted_Key::throws = throwing; }
    ~Throwing_Keys() { Counted_Key::throws = false; }
    Throwing_Keys(const Throwing_Keys &) = delete;
    Throwing_Keys & operator = (const Throwing_Keys &) = delete;
  };

  // What a run through every case counts
  struct Tally
  {
    size_t trees_and_keys = 0;  // pairs of a tree and a key
    size_t cases = 0;           // operations on them
    size_t built_a_key = 0;     // those that built a key, in any way
    std::string first_that_built;
  };

  // Runs each operation that splays, with each key, on each tree of up to
  // `max_nodes` nodes: it must leave the tree that the reference leaves,
  // and give what it gives. With `keys_throw`, the default construction of
  // a key throws while the operation runs
  template <class Tree>
  void run_every_case(const size_t max_nodes, const bool keys_throw, Tally & tally)
  {
    using This_Case = Case<Tree>;

    for (size_t n = 0; n <= max_nodes; ++n)
      {
        const size_t tie_patterns =
          n >= 2 and n <= Max_Nodes_With_Ties ? size_t(1) << (n - 1) : 1;
        for (size_t shape = 0; shape < Shapes[n]; ++shape)
          for (size_t ties = 0; ties < tie_patterns; ++ties)
            {
              const long greatest = This_Case(n, shape, ties).greatest;
              // each key of the tree, and one in each gap: 5, 10, 15, ...
              for (long key = 5; key <= greatest + 5; key += 5)
                {
                  ++tally.trees_and_keys;
                  for (const Op op : Operations)
                    {
                      // splay() asks for a tree that has nodes
                      if ((op == Op::Splay and n == 0) or
                          (not This_Case::ranked and
                           (op == Op::Position or op == Op::Find_Position)))
                        continue;

                      // the case, for a message: written only when one is given
                      const auto what = [&]
                        {
                          return std::string(Names[static_cast<size_t>(op)]) + "(" +
                                 std::to_string(key) + ") on the tree number " +
                                 std::to_string(shape) + " of " + std::to_string(n) +
                                 " nodes, ties " + std::to_string(ties);
                        };

                      This_Case c(n, shape, ties);
                      Outcome done;
                      {
                        const Throwing_Keys throwing(keys_throw);
                        done = c.done(op, key);
                      }
                      const Outcome expected = c.expected(op, key);

                      ++tally.cases;
                      if (c.built != 0 and tally.built_a_key++ == 0)
                        tally.first_that_built = what() + ", which built " + std::to_string(c.built);

                      const bool out_is_alone =
                        op != Op::Remove or done.node < 0 or c.is_alone(&c.nodes[done.node]);
                      // same() before verify(), which follows the links: on a
                      // cycle it can go round until the stack runs out
                      ASSERT_TRUE(done == expected and out_is_alone and
                                  c.same(c.tree.getRoot(), c.reference.root) and
                                  c.tree.verify())
                        << what() << ": " << This_Case::text_of_new(n, shape, ties)
                        << "\n  leaves   " << c.text_of(c.tree.getRoot()) << " and gives the node "
                        << done.node << ", position " << done.position
                        << "\n  expected " << c.text_of(c.reference.root) << " and the node "
                        << expected.node << ", position " << expected.position
                        << (out_is_alone ? "" : "\n  the node removed keeps links or its counter");
                    }
                }
            }
      }
  }

  // A tree template of the splay ones, and its tree of a key
  template <template <typename, class> class T>
  struct Kind
  {
    template <typename Key>
    using Tree = T<Key, Aleph::less<Key>>;
  };

  template <class K>
  struct Splay_Shapes : public ::testing::Test {};

  using Kinds = ::testing::Types<Kind<Splay_Tree>, Kind<Splay_Tree_Vtl>,
                                 Kind<Splay_Tree_Rk>, Kind<Splay_Tree_Rk_Vtl>>;
  TYPED_TEST_SUITE(Splay_Shapes, Kinds);
} // namespace

// Each operation that splays, with each key, on each tree, leaves the
// tree that the reference leaves and gives what it gives; and it builds no
// key, by default, from a long, by copy or by move. A splay keeps the two
// trees that it sets apart in two pointers: it used to keep them in a
// header node, a whole node, whose key it built by default each time
TYPED_TEST(Splay_Shapes, EveryOperationOnEveryTreeIsThatOfTheReferenceAndBuildsNoKey)
{
  using Tree = typename TypeParam::template Tree<Counted_Key>;
  Tally tally;
  run_every_case<Tree>(Max_Nodes, false, tally);
  if (this->HasFatalFailure())
    return;

  // 1, 3, 16, 100, 672, 4704 and 33792 with 0 to 6 nodes and their ties;
  // 429 * 15 and 1430 * 17 with 7 and 8 nodes
  EXPECT_EQ(tally.trees_and_keys, 70033u);
  // each operation on each, but splay() on the tree without nodes
  EXPECT_EQ(tally.cases, tally.trees_and_keys * (Case<Tree>::ranked ? 8 : 6) - 1);
  EXPECT_EQ(tally.built_a_key, 0u)
    << "of " << tally.cases << " cases; the first: " << tally.first_that_built;
}

// So a key whose default construction throws stops none of them. The
// splay is `noexcept`: what that construction threw ended the program
TYPED_TEST(Splay_Shapes, AKeyWhoseDefaultConstructionThrowsStopsNoOperation)
{
  using Tree = typename TypeParam::template Tree<Counted_Key>;
  {
    const Throwing_Keys throwing(true);
    ASSERT_THROW(Counted_Key(), std::runtime_error);  // the keys do throw
  }

  Tally tally;
  run_every_case<Tree>(5, true, tally);
  if (this->HasFatalFailure())
    return;

  EXPECT_EQ(tally.trees_and_keys, 5496u);  // those of 0 to 5 nodes
  EXPECT_EQ(tally.built_a_key, 0u);
}

// The comparison of these tests, on what no case gives: a cycle fails it,
// and the text of the tree ends; a key changed fails it, and the text
// shows it; and neither the sentinel of the trees that keep counters nor
// a pointer to none of the nodes passes for nullptr
TYPED_TEST(Splay_Shapes, TheComparisonTellsACycleAKeyChangedAndWhatIsNotANode)
{
  using This_Case = Case<typename TypeParam::template Tree<Counted_Key>>;
  using Node = typename This_Case::Node;

  This_Case c(2, 0, 0);  // the node 0 at the root, and the node 1 at its right
  ASSERT_TRUE(c.same(c.tree.getRoot(), c.reference.root) and c.tree.verify());

  RLINK(&c.nodes[1]) = &c.nodes[0];  // and the node 0 at the right of the node 1
  EXPECT_FALSE(c.same(c.tree.getRoot(), c.reference.root));
  EXPECT_EQ(c.text_of(c.tree.getRoot()),
            This_Case::ranked ? "(. 0:2 (. 1:1 @0))" : "(. 0 (. 1 @0))");
  RLINK(&c.nodes[1]) = Node::NullPtr;

  KEY(&c.nodes[1]) = 15;  // 20 in the reference, and still after 10
  EXPECT_FALSE(c.same(c.tree.getRoot(), c.reference.root));
  EXPECT_EQ(c.text_of(c.tree.getRoot()),
            This_Case::ranked ? "(. 0:2 (. 1=15:1 .))" : "(. 0 (. 1=15 .))");
  KEY(&c.nodes[1]) = 20;
  EXPECT_TRUE(c.same(c.tree.getRoot(), c.reference.root));

  EXPECT_EQ(c.number_of(static_cast<const Node *>(nullptr)), No_Node);
  EXPECT_EQ(c.number_of(Node::NullPtr), This_Case::ranked ? Sentinel : No_Node);
  const Node other;
  EXPECT_EQ(c.number_of(&other), Foreign);
}

// The keys of these tests count each way of building one: by default,
// from a long, by copy and by move
TEST(Splay_Counted_Key, CountsEachWayOfBuildingOne)
{
  const long before = Counted_Key::built;
  const Counted_Key by_default;
  Counted_Key from_long = 10;
  const Counted_Key copied = from_long;
  const Counted_Key moved = std::move(from_long);
  EXPECT_EQ(Counted_Key::built - before, 4);
  EXPECT_EQ(by_default.value + copied.value + moved.value, 20);
}
