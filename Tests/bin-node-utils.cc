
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
 * @file bin-node-utils.cc
 * @brief Tests for Bin Node Utils
 */

#include <algorithm>
#include <bit>
#include <cctype>
#include <functional>
#include <new>
#include <random>
#include <sstream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <tpl_binNode.H>
#include <tpl_binNodeUtils.H>
#include <tpl_binTreeOps.H>
#include <tpl_dynArray.H>

using namespace Aleph;
using namespace testing;

namespace
{
  static std::vector<int> * g_visit_acc = nullptr;

  static void visit_push_key(BinNode<int> * p)
  {
    if (g_visit_acc != nullptr)
      g_visit_acc->push_back(KEY(p));
  }

  struct NodePool
  {
    std::vector<BinNode<int> *> allocated;

    BinNode<int> * make(int k)
    {
      auto * p = new BinNode<int>(k);
      allocated.push_back(p);
      return p;
    }
    ~NodePool()
    {
      for (const auto * p : allocated)
        delete p;
    }
  };

  template <class Node>
  std::vector<typename Node::key_type> inorder(Node * root)
  {
    std::vector<typename Node::key_type> keys;
    Aleph::infix_for_each<Node>(root, [&] (Node * p) { keys.push_back(KEY(p)); });
    return keys;
  }

  void assert_bst_and_inorder_sorted(BinNode<int> * root)
  {
    ASSERT_TRUE((check_bst<BinNode<int>>(root)));
    auto keys = inorder(root);
    ASSERT_TRUE(std::is_sorted(keys.begin(), keys.end()));
  }

  template <class Node>
  void delete_tree(Node * root) noexcept
  {
    if (root == Node::NullPtr)
      return;
    delete_tree(LLINK(root));
    delete_tree(RLINK(root));
    delete root;
  }

  struct LoadIntKey
  {
    bool operator()(BinNode<int> * p, const char * str) const
    {
      if (str == nullptr)
        return false;
      p->get_key() = std::stoi(str);
      return true;
    }
  };

  struct GetIntKey
  {
    std::string operator()(BinNode<int> * p) const
    {
      return std::to_string(KEY(p));
    }
  };

  std::vector<BinNode<int> *> as_vector(const DynList<BinNode<int> *> & l)
  {
    std::vector<BinNode<int> *> v;
    for (auto it = l.get_it(); it.has_curr(); it.next_ne())
      v.push_back(it.get_curr_ne());
    return v;
  }

  std::vector<BinNode<int> *> as_vector(const DynDlist<BinNode<int> *> & l)
  {
    std::vector<BinNode<int> *> v;
    for (auto it = l.get_it(); it.has_curr(); it.next_ne())
      v.push_back(it.get_curr_ne());
    return v;
  }

  std::vector<int> keys_from_nodes(const std::vector<BinNode<int> *> & nodes)
  {
    std::vector<int> out;
    out.reserve(nodes.size());
    for (auto * p : nodes)
      out.push_back(KEY(p));
    return out;
  }

  std::vector<unsigned char> parse_uc_array(const std::string & s, const std::string & var_name)
  {
    const std::string needle = "const unsigned char " + var_name;
    auto pos = s.find(needle);
    if (pos == std::string::npos)
      return {};

    pos = s.find('{', pos);
    if (pos == std::string::npos)
      return {};

    auto end = s.find('}', pos);
    if (end == std::string::npos)
      return {};

    std::vector<unsigned char> bytes;
    std::string inside = s.substr(pos + 1, end - pos - 1);
    std::stringstream ss(inside);
    while (ss)
      {
        int val;
        if (!(ss >> val))
          break;
        bytes.push_back(static_cast<unsigned char>(val));
        while (ss && (ss.peek() == ',' || std::isspace(ss.peek())))
          ss.get();
    }
    return bytes;
  }

  std::vector<std::string> parse_key_array(const std::string & s, const std::string & var_name)
  {
    const std::string needle = "const char * " + var_name + "[]";
    auto pos = s.find(needle);
    if (pos == std::string::npos)
      return {};

    pos = s.find('{', pos);
    if (pos == std::string::npos)
      return {};

    auto end = s.find("};", pos);
    if (end == std::string::npos)
      return {};

    std::string inside = s.substr(pos + 1, end - pos - 1);

    std::vector<std::string> storage;
    size_t i = 0;
    while (i < inside.size())
      {
        while (i < inside.size() &&
               (std::isspace(static_cast<unsigned char>(inside[i])) || inside[i] == ','))
          ++i;
        if (i >= inside.size())
          break;

        if (inside.compare(i, 7, "nullptr") == 0)
          {
            i += 7;
            break;
          }

        if (inside[i] != '"')
          break;
        ++i;

        std::string token;
        while (i < inside.size() && inside[i] != '"')
          {
            if (inside[i] == '\\' && i + 1 < inside.size())
              {
                char esc = inside[i + 1];
                if (esc == 'n')
                  token.push_back('\n');
                else if (esc == 't')
                  token.push_back('\t');
                else
                  token.push_back(esc);
                i += 2;
                continue;
              }
            token.push_back(inside[i++]);
          }
        if (i >= inside.size())
          break;
        ++i;
        storage.push_back(token);
      }
    return storage;
  }
}

TEST(BinNodeUtils, PrefixInfixSuffixLists)
{
  NodePool pool;
  auto * root = pool.make(2);
  LLINK(root) = pool.make(1);
  RLINK(root) = pool.make(3);

  auto pre_nodes = Aleph::prefix(root);
  auto in_nodes = Aleph::infix(root);
  auto post_nodes = Aleph::suffix(root);

  EXPECT_EQ(keys_from_nodes(as_vector(pre_nodes)), (std::vector<int>{2, 1, 3}));
  EXPECT_EQ(keys_from_nodes(as_vector(in_nodes)), (std::vector<int>{1, 2, 3}));
  EXPECT_EQ(keys_from_nodes(as_vector(post_nodes)), (std::vector<int>{1, 3, 2}));
}

TEST(BinNodeUtils, ForEachTraversals)
{
  NodePool pool;
  auto * root = pool.make(2);
  LLINK(root) = pool.make(1);
  RLINK(root) = pool.make(3);

  std::vector<int> in, pre, post;
  Aleph::for_each_in_order<BinNode<int>>(root, [&] (BinNode<int> * p) { in.push_back(KEY(p)); });
  Aleph::for_each_preorder<BinNode<int>>(root, [&] (BinNode<int> * p) { pre.push_back(KEY(p)); });
  Aleph::for_each_postorder<BinNode<int>>(root, [&] (BinNode<int> * p) { post.push_back(KEY(p)); });

  EXPECT_EQ(in, (std::vector<int>{1, 2, 3}));
  EXPECT_EQ(pre, (std::vector<int>{2, 1, 3}));
  EXPECT_EQ(post, (std::vector<int>{1, 3, 2}));
}

TEST(BinNodeUtils, ComputeNodesInLevel)
{
  NodePool pool;
  auto * root = pool.make(4);
  LLINK(root) = pool.make(2);
  RLINK(root) = pool.make(6);
  LLINK(LLINK(root)) = pool.make(1);
  RLINK(LLINK(root)) = pool.make(3);
  LLINK(RLINK(root)) = pool.make(5);
  RLINK(RLINK(root)) = pool.make(7);

  auto l0 = compute_nodes_in_level(root, 0);
  auto l1 = compute_nodes_in_level(root, 1);
  auto l2 = compute_nodes_in_level(root, 2);

  EXPECT_EQ(keys_from_nodes(as_vector(l0)), (std::vector<int>{4}));
  EXPECT_EQ(keys_from_nodes(as_vector(l1)), (std::vector<int>{2, 6}));
  EXPECT_EQ(keys_from_nodes(as_vector(l2)), (std::vector<int>{1, 3, 5, 7}));
}

TEST(BinNodeUtils, InternalPathLength)
{
  NodePool pool;
  auto * root = pool.make(2);
  LLINK(root) = pool.make(1);
  RLINK(root) = pool.make(3);

  EXPECT_EQ(internal_path_length(root), 0u + 1u + 1u);
}

TEST(BinNodeUtils, BuildTreeFromPreorderAndInorder)
{
  DynArray<int> pre(7);
  pre[0] = 4; pre[1] = 2; pre[2] = 1; pre[3] = 3; pre[4] = 6; pre[5] = 5; pre[6] = 7;
  DynArray<int> in(7);
  in[0] = 1; in[1] = 2; in[2] = 3; in[3] = 4; in[4] = 5; in[5] = 6; in[6] = 7;

  auto * root = build_tree<BinNode, int>(pre, 0, 6, in, 0, 6);
  EXPECT_EQ(inorder(root), (std::vector<int>{1, 2, 3, 4, 5, 6, 7}));
  EXPECT_TRUE(check_bst<BinNode<int>>(root));
  delete_tree(root);
}

TEST(BinNodeUtils, BuildTreeFromPostorderAndInorder)
{
  DynArray<int> post(7);
  post[0] = 1; post[1] = 3; post[2] = 2; post[3] = 5; post[4] = 7; post[5] = 6; post[6] = 4;
  DynArray<int> in(7);
  in[0] = 1; in[1] = 2; in[2] = 3; in[3] = 4; in[4] = 5; in[5] = 6; in[6] = 7;

  auto * root = build_postorder<BinNode, int>(post, 0, 6, in, 0, 6);
  EXPECT_EQ(inorder(root), (std::vector<int>{1, 2, 3, 4, 5, 6, 7}));
  EXPECT_TRUE(check_bst<BinNode<int>>(root));
  delete_tree(root);
}

TEST(BinNodeUtils, SaveTreeLoadTreeRoundtrip)
{
  NodePool pool;
  auto * root = pool.make(2);
  LLINK(root) = pool.make(1);
  RLINK(root) = pool.make(3);

  std::stringstream ss;
  save_tree(root, ss);
  auto * loaded = load_tree<BinNode<int>>(ss);

  EXPECT_EQ(inorder(loaded), (std::vector<int>{1, 2, 3}));
  EXPECT_TRUE(check_bst<BinNode<int>>(loaded));
  delete_tree(loaded);
}

TEST(BinNodeUtils, LoadTreeKeysInPrefixThrowsOnShortInput)
{
  auto * root = new BinNode<int>(0);
  LLINK(root) = new BinNode<int>(0);

  std::stringstream ss;
  ss << 1;

  EXPECT_THROW(load_tree_keys_in_prefix(root, ss), std::runtime_error);

  delete_tree(root);
}

TEST(BinNodeUtils, SaveTreeInArrayOfCharsLoadTreeFromArrayRoundtrip)
{
  NodePool pool;
  auto * root = pool.make(2);
  LLINK(root) = pool.make(1);
  RLINK(root) = pool.make(3);

  std::ostringstream out;
  const std::string name = "t";
  save_tree_in_array_of_chars<BinNode<int>, GetIntKey>(root, name, out);

  const std::string gen = out.str();

  auto bytes = parse_uc_array(gen, name + "_cdp");
  ASSERT_FALSE(bytes.empty());

  const std::string key_var = name + "_k";
  auto storage = parse_key_array(gen, key_var);
  ASSERT_FALSE(storage.empty());

  std::vector<const char *> keys;
  for (auto & s : storage)
    keys.push_back(s.c_str());
  keys.push_back(nullptr);

  auto * rebuilt = load_tree_from_array<BinNode<int>, LoadIntKey>(bytes.data(), tree_to_bits(root).size(), keys.data());
  EXPECT_EQ(inorder(rebuilt), (std::vector<int>{1, 2, 3}));
  EXPECT_TRUE(check_bst<BinNode<int>>(rebuilt));
  delete_tree(rebuilt);
}

TEST(BinNodeUtils, SaveTreeInArrayEscapesKeys)
{
  auto * root = new BinNode<std::string>("root");
  LLINK(root) = new BinNode<std::string>("a\"b");
  RLINK(root) = new BinNode<std::string>("c\\d");

  struct GetKey
  {
    std::string operator()(BinNode<std::string> * p) const { return KEY(p); }
  };

  struct LoadKey
  {
    bool operator()(BinNode<std::string> * p, const char * str) const
    {
      if (str == nullptr)
        return false;
      p->get_key() = str;
      return true;
    }
  };

  std::ostringstream out;
  const std::string name = "s";
  save_tree_in_array_of_chars<BinNode<std::string>, GetKey>(root, name, out);

  const std::string gen = out.str();
  auto bytes = parse_uc_array(gen, name + "_cdp");
  ASSERT_FALSE(bytes.empty());

  auto storage = parse_key_array(gen, name + "_k");
  ASSERT_FALSE(storage.empty());

  std::vector<const char *> keys;
  for (auto & s : storage)
    keys.push_back(s.c_str());
  keys.push_back(nullptr);

  auto * rebuilt = load_tree_from_array<BinNode<std::string>, LoadKey>(
      bytes.data(), tree_to_bits(root).size(), keys.data());

  EXPECT_EQ(inorder(rebuilt),
            (std::vector<std::string>{"a\"b", "root", "c\\d"}));

  delete_tree(root);
  delete_tree(rebuilt);
}

TEST(BinNodeUtils, ThreadedTraversalsDoNotCorruptTree)
{
  NodePool pool;
  auto * root = pool.make(4);
  LLINK(root) = pool.make(2);
  RLINK(root) = pool.make(6);
  LLINK(LLINK(root)) = pool.make(1);
  RLINK(LLINK(root)) = pool.make(3);
  LLINK(RLINK(root)) = pool.make(5);
  RLINK(RLINK(root)) = pool.make(7);

  auto before_bits = tree_to_bits(root);
  auto before_in = inorder(root);

  std::vector<int> visited_in;
  g_visit_acc = &visited_in;
  inOrderThreaded(root, &visit_push_key);
  g_visit_acc = nullptr;
  EXPECT_EQ(visited_in, before_in);

  std::vector<int> visited_pre;
  g_visit_acc = &visited_pre;
  preOrderThreaded(root, &visit_push_key);
  g_visit_acc = nullptr;
  EXPECT_EQ(visited_pre, (std::vector<int>{4, 2, 1, 3, 6, 5, 7}));

  EXPECT_EQ(inorder(root), before_in);
  EXPECT_EQ(tree_to_bits(root).size(), before_bits.size());
  EXPECT_TRUE(check_bst<BinNode<int>>(root));
}

TEST(BinNodeUtils, InsertInBstRejectsDuplicates)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;

  ASSERT_NE(insert_in_bst(root, pool.make(2)), BinNode<int>::NullPtr);
  ASSERT_NE(insert_in_bst(root, pool.make(1)), BinNode<int>::NullPtr);
  ASSERT_NE(insert_in_bst(root, pool.make(3)), BinNode<int>::NullPtr);

  auto * dup = pool.make(2);
  EXPECT_EQ(insert_in_bst(root, dup), BinNode<int>::NullPtr);

  assert_bst_and_inorder_sorted(root);
}

TEST(BinNodeUtils, InsertDupInBstAllowsDuplicates)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;

  ASSERT_NE(insert_dup_in_bst(root, pool.make(2)), BinNode<int>::NullPtr);
  ASSERT_NE(insert_dup_in_bst(root, pool.make(2)), BinNode<int>::NullPtr);
  ASSERT_NE(insert_dup_in_bst(root, pool.make(2)), BinNode<int>::NullPtr);

  EXPECT_TRUE(check_bst<BinNode<int>>(root));
  EXPECT_EQ(inorder(root), (std::vector<int>{2, 2, 2}));
}

TEST(BinNodeUtils, CheckBstRejectsGlobalViolation)
{
  NodePool pool;
  auto * root = pool.make(10);
  LLINK(root) = pool.make(5);
  RLINK(root) = pool.make(15);
  RLINK(LLINK(root)) = pool.make(12);

  EXPECT_FALSE(check_bst<BinNode<int>>(root));
}

TEST(BinNodeUtils, SearchOrInsertInBst)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;

  auto * p = pool.make(5);
  EXPECT_EQ(search_or_insert_in_bst(root, p), p);

  auto * q = pool.make(5);
  auto * got = search_or_insert_in_bst(root, q);
  EXPECT_NE(got, q);
  EXPECT_EQ(KEY(got), 5);

  assert_bst_and_inorder_sorted(root);
}

TEST(BinNodeUtils, RemoveFromBstReturnsDetachedNode)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;

  for (int k : {3, 1, 4, 2})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  auto * removed = remove_from_bst(root, 1);
  ASSERT_NE(removed, BinNode<int>::NullPtr);
  EXPECT_EQ(KEY(removed), 1);
  EXPECT_EQ(LLINK(removed), BinNode<int>::NullPtr);
  EXPECT_EQ(RLINK(removed), BinNode<int>::NullPtr);

  assert_bst_and_inorder_sorted(root);

  ASSERT_NE(insert_in_bst(root, removed), BinNode<int>::NullPtr);
  assert_bst_and_inorder_sorted(root);
}

TEST(BinNodeUtils, JoinExclusiveEmptiesInputs)
{
  NodePool pool;
  BinNode<int> * a = BinNode<int>::NullPtr;
  BinNode<int> * b = BinNode<int>::NullPtr;

  for (int k : {1, 2, 3})
    ASSERT_NE(insert_in_bst(a, pool.make(k)), BinNode<int>::NullPtr);
  for (int k : {4, 5, 6})
    ASSERT_NE(insert_in_bst(b, pool.make(k)), BinNode<int>::NullPtr);

  auto * out = join_exclusive<BinNode<int>>(a, b);
  EXPECT_EQ(a, BinNode<int>::NullPtr);
  EXPECT_EQ(b, BinNode<int>::NullPtr);

  assert_bst_and_inorder_sorted(out);
  EXPECT_EQ(inorder(out), (std::vector<int>{1, 2, 3, 4, 5, 6}));
}

TEST(BinNodeUtils, JoinPreorderStoresDuplicates)
{
  NodePool pool;
  BinNode<int> * t1 = BinNode<int>::NullPtr;
  BinNode<int> * t2 = BinNode<int>::NullPtr;

  for (int k : {1, 2})
    ASSERT_NE(insert_in_bst(t1, pool.make(k)), BinNode<int>::NullPtr);
  for (int k : {2, 3})
    ASSERT_NE(insert_in_bst(t2, pool.make(k)), BinNode<int>::NullPtr);

  BinNode<int> * dup = BinNode<int>::NullPtr;
  auto * out = join_preorder(t1, t2, dup);

  assert_bst_and_inorder_sorted(out);
  EXPECT_EQ(inorder(out), (std::vector<int>{1, 2, 3}));
  ASSERT_NE(dup, BinNode<int>::NullPtr);
  EXPECT_EQ(inorder(dup), (std::vector<int>{2}));
}

TEST(BinNodeUtils, JoinStoresDuplicates)
{
  NodePool pool;
  BinNode<int> * t1 = BinNode<int>::NullPtr;
  BinNode<int> * t2 = BinNode<int>::NullPtr;

  for (int k : {2, 1})
    ASSERT_NE(insert_in_bst(t1, pool.make(k)), BinNode<int>::NullPtr);
  for (int k : {2, 3})
    ASSERT_NE(insert_in_bst(t2, pool.make(k)), BinNode<int>::NullPtr);

  BinNode<int> * dup = BinNode<int>::NullPtr;
  auto * out = join(t1, t2, dup);

  assert_bst_and_inorder_sorted(out);
  EXPECT_EQ(inorder(out), (std::vector<int>{1, 2, 3}));
  ASSERT_NE(dup, BinNode<int>::NullPtr);
  EXPECT_EQ(inorder(dup), (std::vector<int>{2}));
}

namespace
{
  // The keys of a small set, as the bits of a number: key k is the bit k.
  constexpr int num_keys = 4;

  // Every sequence of different keys in 0..num_keys-1, which gives every
  // search tree with those keys. A sequence has a digit k + 1 per key k.
  void for_each_sequence(const std::function<void(unsigned)> & visit, const unsigned digits = 0,
                         const unsigned used = 0)
  {
    visit(digits);
    for (unsigned k = 0; k < num_keys; ++k)
      if (not (used & (1u << k)))
        for_each_sequence(visit, digits * 8 + k + 1, used | (1u << k));
  }

  // Insert in `root` the keys of a sequence with nodes of `pool`, and
  // return the set of the keys
  unsigned insert_sequence(unsigned digits, BinNode<int> * pool, BinNode<int> *& root)
  {
    unsigned keys = 0;
    for (; digits != 0; digits /= 8)
      {
        const int k = static_cast<int>(digits % 8) - 1;
        KEY(&pool[k]) = k;
        pool[k].reset();
        insert_in_bst(root, &pool[k]);
        keys |= 1u << k;
      }
    return keys;
  }

  // The set of the keys of a tree if its nodes come in ascending order and
  // `right_node` holds for each one; otherwise, all the bits
  unsigned keys_from(BinNode<int> * root, const std::function<bool(BinNode<int> *)> & right_node)
  {
    unsigned keys = 0;
    int last = -1;
    bool valid = true;
    for_each_in_order(root, [&] (BinNode<int> * p)
                      {
                        valid = valid and KEY(p) > last and right_node(p);
                        last = KEY(p);
                        keys |= 1u << KEY(p);
                      });
    return valid ? keys : ~0u;
  }
} // namespace

// The four unions of two search trees, over every pair of trees with keys in
// 0..3: 65 * 65 pairs. The union has each key once, and dup the node of the
// second tree of each key that both had.
TEST(BinNodeUtils, UnionsOfEveryPairOfSmallTreesAreSearchTrees)
{
  using Node = BinNode<int>;
  using Union = std::function<Node *(Node *, Node *, Node *&)>;
  const std::pair<const char *, Union> unions[] =
    {
      {"join", [] (Node * a, Node * b, Node *& dup) { return join(a, b, dup); }},
      {"join_preorder",
       [] (Node * a, Node * b, Node *& dup) { return join_preorder(a, b, dup); }},
      {"BinTree_Operation::join", [] (Node * a, Node * b, Node *& dup)
       { return BinTree_Operation<Node>().join(a, b, dup); }},
      {"BinTree_Operation::join_preorder", [] (Node * a, Node * b, Node *& dup)
       { return BinTree_Operation<Node>().join_preorder(a, b, dup); }}
    };

  Node first[num_keys], second[num_keys];
  const auto is_of = [] (Node * pool, Node * p) { return p == &pool[KEY(p)]; };

  for (const auto & entry : unions)
    {
      const auto & name = entry.first; // Clang 14 does not capture a
      const auto & unite = entry.second; // structured binding in a lambda
      size_t pairs = 0, wrong = 0;
      for_each_sequence([&] (const unsigned a)
        {
          for_each_sequence([&] (const unsigned b)
            {
              Node * t1 = Node::NullPtr, * t2 = Node::NullPtr, * dup = Node::NullPtr;
              const unsigned keys1 = insert_sequence(a, first, t1);
              const unsigned keys2 = insert_sequence(b, second, t2);

              Node * all = unite(t1, t2, dup);

              const bool good =
                keys_from(all, [&] (Node * p) { return is_of(first, p) or is_of(second, p); }) ==
                  (keys1 | keys2) and
                keys_from(dup, [&] (Node * p) { return is_of(second, p); }) == (keys1 & keys2);
              if (not good)
                ++wrong;
              ++pairs;
            });
        });
      EXPECT_EQ(pairs, 65u * 65u) << name;
      EXPECT_EQ(wrong, 0u) << name;
    }
}

// No union loses a node, also if dup already has its key or if a tree has
// repeated keys: a node that dup refused was in no tree. Over every sequence
// of up to three insertions in each tree, and of up to two in dup, with the
// keys 0..2: 40 * 40 * 13 cases.
TEST(BinNodeUtils, UnionsLoseNoNodeWithRepeatedKeys)
{
  using Node = BinNode<int>;
  using Union = Node * (*)(Node *, Node *, Node *&);
  const std::pair<const char *, Union> unions[] =
    {
      {"join", [] (Node * a, Node * b, Node *& dup) { return join(a, b, dup); }},
      {"join_preorder",
       [] (Node * a, Node * b, Node *& dup) { return join_preorder(a, b, dup); }},
      {"BinTree_Operation::join", [] (Node * a, Node * b, Node *& dup)
       { return BinTree_Operation<Node>().join(a, b, dup); }},
      {"BinTree_Operation::join_preorder", [] (Node * a, Node * b, Node *& dup)
       { return BinTree_Operation<Node>().join_preorder(a, b, dup); }}
    };

  // The sequences of n keys are the numbers of n digits in base 3
  struct Sequence { int length, digits; };
  DynArray<Sequence> sequences;
  size_t up_to_two = 0;
  for (int n = 0, how_many = 1; n <= 3; ++n, how_many *= 3)
    {
      for (int digits = 0; digits < how_many; ++digits)
        sequences.append(Sequence{n, digits});
      if (n == 2)
        up_to_two = sequences.size();
    }
  ASSERT_EQ(sequences.size(), 40u);
  ASSERT_EQ(up_to_two, 13u);

  // How many nodes of each key a tree has; negative if they are out of order
  struct Keys
  {
    int times[3] = {0, 0, 0};

    void see(Node * root)
    {
      int last = 0;
      for_each_in_order(root, [&] (Node * p)
                        {
                          if (KEY(p) < last)
                            times[0] = times[1] = times[2] = -100;
                          last = KEY(p);
                          ++times[KEY(p)];
                        });
    }
  };

  const auto grow = [] (Sequence s, Node * pool, Keys & keys)
  {
    Node * root = Node::NullPtr;
    for (int i = 0; i < s.length; ++i, s.digits /= 3)
      {
        pool[i].reset();
        KEY(&pool[i]) = s.digits % 3;
        ++keys.times[s.digits % 3];
        insert_dup_in_bst(root, &pool[i]);
      }
    return root;
  };

  Node first[3], second[3], third[2];
  for (const auto & [name, unite] : unions)
    {
      size_t wrong = 0;
      for (size_t a = 0; a < sequences.size(); ++a)
        for (size_t b = 0; b < sequences.size(); ++b)
          for (size_t d = 0; d < up_to_two; ++d)
            {
              Keys united, all;
              Node * t1 = grow(sequences(a), first, united);
              Node * t2 = grow(sequences(b), second, united);
              all = united;
              Node * dup = grow(sequences(d), third, all);

              Keys joined, left;
              joined.see(unite(t1, t2, dup));
              left.see(dup);

              bool good = true;
              for (int k = 0; k < 3; ++k)
                good = good and joined.times[k] + left.times[k] == all.times[k] and
                  (joined.times[k] > 0) == (united.times[k] > 0);
              wrong += not good;
            }
      EXPECT_EQ(wrong, 0u) << name;
    }
}

// What build_tree() and build_postorder() give has the two traversals that
// they took, and if no tree has them both throw: they took a leaf without
// looking for its key in the inorder. Over every pair of arrays of up to three
// keys in 0..2, and every array of four in 0..3 with the inorder 0 1 2 3: with
// different keys in the inorder, another order only gives them other names,
// and the preorders and the postorders that a tree has are the Catalan
// numbers. With repeated keys the builders look only at the first place where
// the root may be, so that they refuse some traversals that a tree has: 6 of
// the 87 of three keys.
TEST(BinNodeUtils, ATreeIsBuiltOnlyFromTheTwoTraversalsOfOne)
{
  using Node = BinNode<int>;
  using Builder = Node * (*)(const DynArray<int> &, const DynArray<int> &);
  using Visit = void (*)(Node *, DynArray<int> &);
  struct Order
  {
    static void pre(Node * p, DynArray<int> & keys)
    {
      if (p == Node::NullPtr)
        return;
      keys.append(KEY(p));
      pre(LLINK(p), keys);
      pre(RLINK(p), keys);
    }

    static void post(Node * p, DynArray<int> & keys)
    {
      if (p == Node::NullPtr)
        return;
      post(LLINK(p), keys);
      post(RLINK(p), keys);
      keys.append(KEY(p));
    }

    // Whether a tree has the n keys of `keys` from `first` on as its preorder,
    // or postorder, and those of `in` from `first_in` on as its inorder: it
    // tries the root in every place
    static bool admits(const bool is_pre, const DynArray<int> & keys, const int first,
                       const DynArray<int> & in, const int first_in, const int n)
    {
      if (n == 0)
        return true;
      const int root = is_pre ? first : first + n - 1;
      const int left = is_pre ? first + 1 : first;
      for (int k = 0; k < n; ++k)
        if (in(size_t(first_in + k)) == keys(size_t(root)) and
            admits(is_pre, keys, left, in, first_in, k) and
            admits(is_pre, keys, left + k, in, first_in + k + 1, n - k - 1))
          return true;
      return false;
    }
  };

  struct Case { const char * name; Builder build; Visit visit; };
  const Case cases[] =
    {
      {"build_tree", [] (const DynArray<int> & a, const DynArray<int> & in)
       {
         const std::ptrdiff_t last = static_cast<std::ptrdiff_t>(in.size()) - 1;
         return build_tree<BinNode, int>(a, 0, last, in, 0, last);
       }, &Order::pre},
      {"build_postorder", [] (const DynArray<int> & a, const DynArray<int> & in)
       {
         const std::ptrdiff_t last = static_cast<std::ptrdiff_t>(in.size()) - 1;
         return build_postorder<BinNode, int>(a, 0, last, in, 0, last);
       }, &Order::post}
    };

  // The n keys that are the digits in the given base of a number
  const auto keys_of = [] (int digits, int n, const int base)
  {
    DynArray<int> keys;
    for (; n > 0; --n, digits /= base)
      keys.append(digits % base);
    return keys;
  };
  const auto same = [] (const DynArray<int> & a, const DynArray<int> & b)
  {
    bool equal = a.size() == b.size();
    for (size_t i = 0; equal and i < a.size(); ++i)
      equal = a(i) == b(i);
    return equal;
  };

  constexpr size_t catalan[] = {1, 1, 2, 5, 14};
  for (const auto & [name, build, visit] : cases)
    for (int n = 0; n <= 4; ++n)
      {
        const int base = n < 4 ? 3 : 4;
        int how_many = 1;
        for (int k = 0; k < n; ++k)
          how_many *= base;

        size_t wrong = 0, refused = 0, built_from_ascending = 0;
        for (int j = 0; j < how_many; ++j)
          {
            const DynArray<int> in = keys_of(j, n, base);
            bool ascending = true;
            for (int k = 0; k < n; ++k)
              ascending = ascending and in(static_cast<size_t>(k)) == k;
            if (n == 4 and not ascending)
              continue;

            DynArray<int> other;
            for (int i = 0; i < how_many; ++i)
              try
                {
                  other = keys_of(i, n, base);
                  Node * root = build(other, in);
                  DynArray<int> inorder_keys, other_keys;
                  for_each_in_order(root, [&] (Node * p) { inorder_keys.append(KEY(p)); });
                  visit(root, other_keys);
                  wrong += not (same(inorder_keys, in) and same(other_keys, other));
                  built_from_ascending += ascending;
                  destroyRec(root);
                }
              catch (const std::domain_error &)
                {
                  refused += Order::admits(visit == &Order::pre, other, 0, in, 0, n);
                }
          }
        EXPECT_EQ(wrong, 0u) << name << " with " << n << " keys";
        EXPECT_LE(refused, n == 3 ? 6u : 0u) << name << " with " << n << " keys";
        EXPECT_EQ(built_from_ascending, catalan[n]) << name << " with " << n << " keys";
      }
}

TEST(BinNodeUtils, SplitKeyRecOnlySplitsWhenKeyAbsent)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {1, 2, 3, 4, 5})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  BinNode<int> * l = BinNode<int>::NullPtr;
  BinNode<int> * r = BinNode<int>::NullPtr;

  EXPECT_FALSE(split_key_rec(root, 3, l, r));
  EXPECT_NE(root, BinNode<int>::NullPtr);
  EXPECT_EQ(l, BinNode<int>::NullPtr);
  EXPECT_EQ(r, BinNode<int>::NullPtr);

  EXPECT_TRUE(check_bst<BinNode<int>>(root));
  EXPECT_EQ(inorder(root), (std::vector<int>{1, 2, 3, 4, 5}));
}

TEST(BinNodeUtils, SplitKeyDupRecSplitsAndEmptiesRoot)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {1, 2, 3, 4, 5})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  BinNode<int> * l = BinNode<int>::NullPtr;
  BinNode<int> * r = BinNode<int>::NullPtr;

  split_key_dup_rec(root, 3, l, r);
  EXPECT_EQ(root, BinNode<int>::NullPtr);

  assert_bst_and_inorder_sorted(l);
  assert_bst_and_inorder_sorted(r);

  EXPECT_EQ(inorder(l), (std::vector<int>{1, 2}));
  EXPECT_EQ(inorder(r), (std::vector<int>{3, 4, 5}));
}

TEST(BinNodeUtils, SplitKeyIterativeSplits)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {1, 2, 3, 5, 6})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  BinNode<int> * l = BinNode<int>::NullPtr;
  BinNode<int> * r = BinNode<int>::NullPtr;

  split_key(root, 4, l, r);
  EXPECT_EQ(root, BinNode<int>::NullPtr);

  assert_bst_and_inorder_sorted(l);
  assert_bst_and_inorder_sorted(r);

  EXPECT_EQ(inorder(l), (std::vector<int>{1, 2, 3}));
  EXPECT_EQ(inorder(r), (std::vector<int>{5, 6}));
}

TEST(BinNodeUtils, InfixIteratorTraversesInSortedOrder)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;

  for (int k : {5, 3, 7, 2, 4, 6, 8})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  BinNodeInfixIterator<BinNode<int>> it(root);
  std::vector<int> got;
  while (it.has_curr())
    {
      got.push_back(KEY(it.get_curr_ne()));
      it.next_ne();
    }

  EXPECT_EQ(got, (std::vector<int>{2, 3, 4, 5, 6, 7, 8}));
}

TEST(BinNodeUtils, IteratorsHandleTreesDeeperThanMaxHeight)
{
  // MaxHeight is only an estimate: an unbalanced tree can be deeper. Build a
  // left spine s_0 ... s_{n-1}, deeper than MaxHeight, where each s_i also has
  // a right leaf r_i. Key of s_i is 2 i and key of r_i is 2 i + 1.
  const int n = 2 * static_cast<int>(BinNode<int>::MaxHeight) + 1;
  NodePool pool;
  std::vector<BinNode<int> *> spine(n);
  for (int i = 0; i < n; ++i)
    {
      spine[i] = pool.make(2 * i);
      RLINK(spine[i]) = pool.make(2 * i + 1);
      if (i > 0)
        LLINK(spine[i - 1]) = spine[i];
    }

  // Preorder: s_0 ... s_{n-1}, then r_{n-1} ... r_0
  std::vector<int> expected;
  for (int i = 0; i < n; ++i)
    expected.push_back(2 * i);
  for (int i = n - 1; i >= 0; --i)
    expected.push_back(2 * i + 1);

  std::vector<int> got;
  for (BinNodePrefixIterator<BinNode<int>> it(spine[0]); it.has_curr(); it.next_ne())
    got.push_back(KEY(it.get_curr_ne()));
  EXPECT_EQ(got, expected);

  // Inorder: s_{n-1}, r_{n-1}, s_{n-2}, r_{n-2}, ..., s_0, r_0
  expected.clear();
  for (int i = n - 1; i >= 0; --i)
    {
      expected.push_back(2 * i);
      expected.push_back(2 * i + 1);
    }

  got.clear();
  for (BinNodeInfixIterator<BinNode<int>> it(spine[0]); it.has_curr(); it.next_ne())
    got.push_back(KEY(it.get_curr_ne()));
  EXPECT_EQ(got, expected);
}

TEST(BinNodeUtils, RotationsPreserveInorder)
{
  NodePool pool;

  auto * p = pool.make(2);
  LLINK(p) = pool.make(1);
  RLINK(p) = pool.make(3);

  auto before = inorder(p);
  auto * q = rotate_to_right(p);
  auto after = inorder(q);
  EXPECT_EQ(before, after);

  auto * r = rotate_to_left(q);
  auto after2 = inorder(r);
  EXPECT_EQ(before, after2);
}

TEST(BinNodeUtils, FindMinMax)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {5, 3, 7, 2, 4, 6, 8})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  EXPECT_EQ(KEY(find_min(root)), 2);
  EXPECT_EQ(KEY(find_max(root)), 8);
}

TEST(BinNodeUtils, FindSuccessorAndPredecessor)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {5, 3, 7, 2, 4, 6, 8})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  auto * p = searchInBinTree(root, 5);
  ASSERT_NE(p, BinNode<int>::NullPtr);

  BinNode<int> * parent = BinNode<int>::NullPtr;
  auto * succ = find_successor(p, parent);
  ASSERT_NE(succ, BinNode<int>::NullPtr);
  EXPECT_EQ(KEY(succ), 6);

  auto * q = searchInBinTree(root, 5);
  BinNode<int> * parent2 = BinNode<int>::NullPtr;
  auto * pred = find_predecessor(q, parent2);
  ASSERT_NE(pred, BinNode<int>::NullPtr);
  EXPECT_EQ(KEY(pred), 4);
}

TEST(BinNodeUtils, SearchParentReturnsNodeAndUpdatesParent)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {5, 3, 7, 2, 4, 6, 8})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  BinNode<int> head;
  head.reset();
  RLINK(&head) = root;

  BinNode<int> * parent = &head;
  auto * got = search_parent(root, 4, parent);
  ASSERT_NE(got, BinNode<int>::NullPtr);
  EXPECT_EQ(KEY(got), 4);
  EXPECT_NE(parent, BinNode<int>::NullPtr);
  EXPECT_EQ(KEY(parent), 3);
}

TEST(BinNodeUtils, SearchRankParent)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {5, 3, 7, 2, 4, 6, 8})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  auto * p1 = search_rank_parent(root, 6);
  ASSERT_NE(p1, BinNode<int>::NullPtr);
  EXPECT_EQ(KEY(p1), 6);

  auto * p2 = search_rank_parent(root, 1);
  ASSERT_NE(p2, BinNode<int>::NullPtr);
  EXPECT_EQ(KEY(p2), 2);
}

TEST(BinNodeUtils, InsertRootRecInsertsAndRotatesToRoot)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {2, 1, 3})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  auto * p = pool.make(4);
  auto * new_root = insert_root_rec(root, p);
  ASSERT_NE(new_root, BinNode<int>::NullPtr);
  root = new_root;

  EXPECT_EQ(KEY(root), 4);
  assert_bst_and_inorder_sorted(root);
}

TEST(BinNodeUtils, InsertRootRecRejectsDuplicate)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {2, 1, 3})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  const auto before = inorder(root);
  auto * dup = pool.make(2);
  EXPECT_EQ(insert_root_rec(root, dup), BinNode<int>::NullPtr);
  EXPECT_EQ(inorder(root), before);
}

TEST(BinNodeUtils, InsertRootRequiresKeyAbsent)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {2, 1, 3})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  auto * existing = pool.make(2);
  EXPECT_EQ(insert_root(root, existing), BinNode<int>::NullPtr);

  auto * fresh = pool.make(4);
  ASSERT_NE(insert_root(root, fresh), BinNode<int>::NullPtr);
  EXPECT_EQ(KEY(root), 4);
  assert_bst_and_inorder_sorted(root);
}

TEST(BinNodeUtils, InsertDupRootAlwaysInserts)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (int k : {2, 1, 3})
    ASSERT_NE(insert_in_bst(root, pool.make(k)), BinNode<int>::NullPtr);

  auto * dup = pool.make(2);
  ASSERT_NE(insert_dup_root(root, dup), BinNode<int>::NullPtr);
  assert_bst_and_inorder_sorted(root);
}

TEST(BinNodeUtils, RemoveFromBstRespectsComparator)
{
  struct Greater
  {
    bool operator()(int a, int b) const noexcept { return a > b; }
  };

  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;
  for (const int k : {1, 2, 3, 4, 5})
    {
      auto * inserted = insert_in_bst<BinNode<int>, Greater>(root, pool.make(k), Greater());
      ASSERT_NE(inserted, BinNode<int>::NullPtr);
    }

  auto * removed = remove_from_bst<BinNode<int>, Greater>(root, 4, Greater());
  ASSERT_NE(removed, BinNode<int>::NullPtr);
  EXPECT_EQ(KEY(removed), 4);

  EXPECT_TRUE((check_bst<BinNode<int>, Greater>(root, Greater())));
}

TEST(BinNodeUtils, TreeToBitsAndBitsToTreeRoundtripShapeAndKeys)
{
  NodePool pool;

  // Build a small explicit shape:
  //     2
  //    /  right
  //   1   3
  auto * root = pool.make(2);
  LLINK(root) = pool.make(1);
  RLINK(root) = pool.make(3);

  BitArray bits;
  tree_to_bits(root, bits);

  int idx = 0;
  BinNode<int> * rebuilt = bits_to_tree<BinNode<int>>(bits, idx);

  const char * keys[] = {"2", "1", "3", nullptr};
  int key_idx = 0;
  load_tree_keys_from_array<BinNode<int>, LoadIntKey>(rebuilt, keys, key_idx);

  EXPECT_EQ(inorder(rebuilt), (std::vector<int>{1, 2, 3}));
  EXPECT_EQ(tree_to_bits(rebuilt).size(), bits.size());

  delete_tree(rebuilt);
}

TEST(BinNodeUtils, BitsToTreeThrowsOnInvalidBits)
{
  BitArray bits;
  bits.push(0);

  // bits_to_tree should throw domain_error on malformed/truncated bit array
  EXPECT_THROW((bits_to_tree<BinNode<int>>(bits)), std::domain_error);
}

TEST(BinNodeUtils, PreorderToBstBuildsValidTree)
{
  DynArray<int> pre(7);
  pre[0] = 5;
  pre[1] = 3;
  pre[2] = 2;
  pre[3] = 4;
  pre[4] = 7;
  pre[5] = 6;
  pre[6] = 8;

  BinNode<int> * root = preorder_to_bst<BinNode<int>>(pre, 0, 6);
  assert_bst_and_inorder_sorted(root);
  EXPECT_EQ(inorder(root), (std::vector<int>{2, 3, 4, 5, 6, 7, 8}));

  delete_tree(root);
}

TEST(BinNodeUtils, Property_InsertRemoveRandom_StableInvariants)
{
  NodePool pool;
  BinNode<int> * root = BinNode<int>::NullPtr;

  std::mt19937 rng(12345);
  std::uniform_int_distribution<int> dist(0, 200);

  std::set<int> present;

  for (int i = 0; i < 200; ++i)
    {
      int k = dist(rng);
      auto * p = pool.make(k);
      auto * ins = insert_in_bst(root, p);
      if (ins != BinNode<int>::NullPtr)
        present.insert(k);
    }

  assert_bst_and_inorder_sorted(root);

  for (int i = 0; i < 100; ++i)
    {
      int k = dist(rng);
      auto * removed = remove_from_bst(root, k);
      if (removed != BinNode<int>::NullPtr)
        {
          EXPECT_EQ(KEY(removed), k);
          present.erase(k);
        }
      assert_bst_and_inorder_sorted(root);
    }
}

namespace
{
  // Key that counts the instances alive and whose copies throw once a budget
  // of them is spent.
  struct Counted_Key
  {
    static inline long alive = 0;
    static inline long copies_left = -1; // -1 means that copies never throw

    int value = 0;

    Counted_Key() { ++alive; }
    Counted_Key(const int v) : value(v) { ++alive; }
    Counted_Key(const Counted_Key & key) : value(key.value)
    {
      if (copies_left == 0)
        throw std::runtime_error("copy of key");
      if (copies_left > 0)
        --copies_left;
      ++alive;
    }
    Counted_Key & operator = (const Counted_Key &) = default;
    ~Counted_Key() { --alive; }

    bool operator < (const Counted_Key & key) const noexcept
    {
      return value < key.value;
    }
  };

  // Chain of n nodes with the keys 0, 1, ..., n - 1 from the root down.
  // Node i hangs on the left of node i - 1 if goes_left(i), else on its right.
  BinNode<int> * build_chain(const int n, const std::function<bool(int)> & goes_left)
  {
    auto * root = new BinNode<int>(0);
    auto * last = root;
    for (int i = 1; i < n; ++i)
      {
        auto * p = new BinNode<int>(i);
        (goes_left(i) ? LLINK(last) : RLINK(last)) = p;
        last = p;
      }
    return root;
  }

  // Number of nodes of a chain that differ, in key or in side, from the
  // chain that build_chain(n, goes_left) builds. Walks without recursion.
  size_t chain_mismatches(BinNode<int> * root, const int n,
                          const std::function<bool(int)> & goes_left)
  {
    size_t mismatches = 0;
    auto * p = root;
    for (int i = 0; i < n; ++i)
      {
        if (p == BinNode<int>::NullPtr)
          return mismatches + static_cast<size_t>(n - i);
        if (KEY(p) != i)
          ++mismatches;
        const bool left = i + 1 < n and goes_left(i + 1);
        const bool right = i + 1 < n and not goes_left(i + 1);
        if ((LLINK(p) != BinNode<int>::NullPtr) != left or
            (RLINK(p) != BinNode<int>::NullPtr) != right)
          ++mismatches;
        p = left ? LLINK(p) : RLINK(p);
      }
    return mismatches;
  }
} // namespace

// A recursion as deep as the tree exhausts the call stack with degenerate
// trees of this size, and the destruction is in the path of the destructors.
TEST(BinNodeUtils, DegenerateTreesAreMeasuredCopiedAndDestroyedWithoutRecursion)
{
  constexpr int n = 1'000'000;
  const std::function<bool(int)> shapes[] =
    {
      [] (int) { return true; },           // left chain
      [] (int) { return false; },          // right chain
      [] (const int i) { return i % 2 == 0; } // zigzag
    };

  for (const auto & goes_left : shapes)
    {
      auto * root = build_chain(n, goes_left);
      EXPECT_EQ(size(root), static_cast<size_t>(n));
      EXPECT_EQ(computeHeightRec(root), static_cast<size_t>(n));

      auto * copy = copyRec(root);
      EXPECT_EQ(chain_mismatches(copy, n, goes_left), 0u);
      EXPECT_EQ(chain_mismatches(root, n, goes_left), 0u); // the source is intact
      EXPECT_EQ(computeHeightRec(copy), static_cast<size_t>(n));

      destroyRec(copy);
      EXPECT_EQ(copy, BinNode<int>::NullPtr);
      destroyRec(root);
      EXPECT_EQ(root, BinNode<int>::NullPtr);
    }
}

// A right spine with a leaf on the left of every node. It is much taller
// than the bound of the recursions, and a traversal that follows the spine
// defers one subtree per level, many more than the stacks keep inline.
TEST(BinNodeUtils, CombTreeIsTallerThanTheBoundOfTheRecursions)
{
  constexpr int levels = 100'000;
  ASSERT_GT(static_cast<size_t>(levels), Bin_Tree_Depth_Bound);

  auto * root = new BinNode<int>(0);
  auto * spine = root;
  for (int i = 0; i < levels; ++i)
    {
      LLINK(spine) = new BinNode<int>(-i - 1);
      if (i + 1 < levels)
        {
          RLINK(spine) = new BinNode<int>(i + 1);
          spine = RLINK(spine);
        }
    }

  EXPECT_EQ(size(root), 2 * static_cast<size_t>(levels));
  EXPECT_EQ(computeHeightRec(root), static_cast<size_t>(levels) + 1);

  auto * copy = copyRec(root);
  size_t mismatches = 0;
  auto * p = copy;
  for (int i = 0; i < levels; ++i)
    {
      ASSERT_NE(p, BinNode<int>::NullPtr);
      auto * leaf = LLINK(p);
      if (KEY(p) != i or leaf == BinNode<int>::NullPtr or KEY(leaf) != -i - 1 or
          LLINK(leaf) != BinNode<int>::NullPtr or RLINK(leaf) != BinNode<int>::NullPtr)
        ++mismatches;
      p = RLINK(p);
    }
  EXPECT_EQ(mismatches, 0u);
  EXPECT_EQ(p, BinNode<int>::NullPtr);

  destroyRec(copy);
  destroyRec(root);
  EXPECT_EQ(copy, BinNode<int>::NullPtr);
  EXPECT_EQ(root, BinNode<int>::NullPtr);
}

namespace
{
  // Build the tree whose links, in preorder, are the bits of `links` from
  // the lowest one: a 1 is a link to a node and a 0 an empty link. `length`
  // counts the bits that were read.
  BinNode<int> * tree_of_links(const unsigned links, int & length)
  {
    const bool is_node = (links >> length) & 1u;
    ++length;
    if (not is_node)
      return BinNode<int>::NullPtr;

    auto * p = new BinNode<int>(length);
    LLINK(p) = tree_of_links(links, length);
    RLINK(p) = tree_of_links(links, length);
    return p;
  }
} // namespace

// Every shape of up to 8 nodes. A tree of n nodes has 2n + 1 links in
// preorder, counting that to its root; a number whose bits are not the
// links of one tree gives, with fewer bits, one that was already counted
TEST(BinNodeUtils, SizeCountsEveryShapeOfUpToEightNodes)
{
  const size_t shapes_of[] = {1, 1, 2, 5, 14, 42, 132, 429, 1430}; // Catalan
  for (int n = 0; n <= 8; ++n)
    {
      size_t shapes = 0;
      for (unsigned links = 0; links < (1u << (2 * n + 1)); ++links)
        {
          if (std::popcount(links) != n)
            continue;

          int length = 0;
          auto * root = tree_of_links(links, length);
          if (length == 2 * n + 1)
            {
              ++shapes;
              EXPECT_EQ(size(root), static_cast<size_t>(n)) << "links " << links;
            }
          destroyRec(root);
        }
      EXPECT_EQ(shapes, shapes_of[n]) << n << " nodes";
    }
}

// A left spine with a leaf on the right of every node leaves one subtree
// pending per level: these are around the number that needs no heap
TEST(BinNodeUtils, SizeCountsAroundTheSubtreesThatItKeepsInline)
{
  constexpr int bound = static_cast<int>(Bin_Tree_Depth_Bound);
  for (int levels = bound - 2; levels <= 2 * bound + 2; ++levels)
    {
      auto * root = BinNode<int>::NullPtr;
      for (int i = 0; i < levels; ++i)
        {
          auto * p = new BinNode<int>(i);
          LLINK(p) = root;
          RLINK(p) = new BinNode<int>(-i);
          root = p;
        }
      EXPECT_EQ(size(root), 2 * static_cast<size_t>(levels));
      destroyRec(root);
    }
}

TEST(BinNodeUtils, CopyAndDestroyAccountForEveryNode)
{
  using Node = BinNode<Counted_Key>;
  ASSERT_EQ(Counted_Key::alive, 0);

  std::mt19937 rng(20261013);
  std::vector<int> keys(63);
  for (size_t i = 0; i < keys.size(); ++i)
    keys[i] = static_cast<int>(i);
  std::shuffle(keys.begin(), keys.end(), rng);

  Node * root = Node::NullPtr;
  for (const int k : keys)
    ASSERT_NE(insert_in_bst(root, new Node(Counted_Key(k))), Node::NullPtr);
  const long nodes = static_cast<long>(keys.size());
  ASSERT_EQ(Counted_Key::alive, nodes);

  // a copy interrupted at any node frees the nodes that it had built
  for (long budget = 0; budget < nodes; ++budget)
    {
      Counted_Key::copies_left = budget;
      EXPECT_THROW((void) copyRec(root), std::runtime_error) << "budget " << budget;
      Counted_Key::copies_left = -1;
      EXPECT_EQ(Counted_Key::alive, nodes) << "budget " << budget;
    }

  Node * copy = copyRec(root);
  EXPECT_EQ(Counted_Key::alive, 2 * nodes);
  EXPECT_TRUE(areSimilar(root, copy));
  EXPECT_EQ(computeHeightRec(copy), computeHeightRec(root));
  std::vector<int> copied;
  infix_for_each<Node>(copy, [&copied] (Node * p) { copied.push_back(KEY(p).value); });
  std::sort(keys.begin(), keys.end());
  EXPECT_EQ(copied, keys);

  destroyRec(copy);
  EXPECT_EQ(copy, Node::NullPtr);
  EXPECT_EQ(Counted_Key::alive, nodes);
  destroyRec(root);
  EXPECT_EQ(root, Node::NullPtr);
  EXPECT_EQ(Counted_Key::alive, 0);
}

// The nodes live in storage that the test owns, as the nodes of an arena
// do: only the destructors of the keys must run, once each.
TEST(BinNodeUtils, KeyDestructorsRunOnceOnADegenerateTreeWithoutRecursion)
{
  using Node = BinNode<Counted_Key>;
  constexpr int n = 1'000'000;
  ASSERT_EQ(Counted_Key::alive, 0);

  std::vector<void *> storage;
  storage.reserve(n);
  Node * root = Node::NullPtr;
  Node * last = nullptr;
  for (int i = 0; i < n; ++i)
    {
      storage.push_back(::operator new(sizeof(Node)));
      auto * p = new (storage.back()) Node(Counted_Key(i));
      if (last == nullptr)
        root = p;
      else if (i % 3 == 0)
        RLINK(last) = p;
      else
        LLINK(last) = p;
      last = p;
    }
  ASSERT_EQ(Counted_Key::alive, n);

  callKeyDestructorsRec(root);

  EXPECT_EQ(root, Node::NullPtr);
  EXPECT_EQ(Counted_Key::alive, 0);
  for (void * mem : storage)
    ::operator delete(mem);
}

namespace
{
  // Key whose destructor records its value, to observe the order in which
  // the nodes of a tree are destroyed.
  struct Recorded_Key
  {
    static inline std::vector<int> destroyed;

    int value = 0;

    Recorded_Key() = default;
    Recorded_Key(const int v) : value(v) {}
    ~Recorded_Key() { destroyed.push_back(value); }
  };

  int key_value(const int key) { return key; }

  int key_value(const Recorded_Key & key) { return key.value; }

  // The nodes of a tree in postorder, found without recursion: the order
  // node, right, left is the reverse one.
  template <class Node>
  std::vector<Node *> postorder_nodes(Node * root)
  {
    std::vector<Node *> nodes;
    std::vector<Node *> pending;
    if (root != Node::NullPtr)
      pending.push_back(root);
    while (not pending.empty())
      {
        Node * p = pending.back();
        pending.pop_back();
        nodes.push_back(p);
        if (LLINK(p) != Node::NullPtr)
          pending.push_back(LLINK(p));
        if (RLINK(p) != Node::NullPtr)
          pending.push_back(RLINK(p));
      }
    std::reverse(nodes.begin(), nodes.end());
    return nodes;
  }

  template <class Node>
  std::vector<int> keys_of(const std::vector<Node *> & nodes)
  {
    std::vector<int> keys;
    keys.reserve(nodes.size());
    for (Node * p : nodes)
      keys.push_back(key_value(KEY(p)));
    return keys;
  }

  // Trees whose nodes hang, most of them, deeper than the bound of the
  // recursions. The keys are distinct; the trees need not be ordered.
  template <class Node>
  std::vector<Node *> deep_trees()
  {
    constexpr int depth = 3 * static_cast<int>(Bin_Tree_Depth_Bound);
    int next_key = 0;
    const auto chain = [&next_key] (const int n, const std::function<bool(int)> & goes_left,
                                    Node *& last)
      {
        auto * root = new Node(next_key++);
        last = root;
        for (int i = 1; i < n; ++i)
          {
            auto * p = new Node(next_key++);
            (goes_left(i) ? LLINK(last) : RLINK(last)) = p;
            last = p;
          }
        return root;
      };
    const auto left = [] (int) { return true; };
    const auto right = [] (int) { return false; };
    const auto zigzag = [] (const int i) { return i % 2 == 0; };

    std::vector<Node *> trees;
    Node * last = nullptr;
    trees.push_back(chain(depth, left, last));
    trees.push_back(chain(depth, right, last));
    trees.push_back(chain(depth, zigzag, last));

    // a right spine with a leaf on the left of every node, and its mirror
    for (const bool leaves_on_left : {true, false})
      {
        auto * root = new Node(next_key++);
        auto * spine = root;
        for (int i = 0; i < depth; ++i)
          {
            auto * leaf = new Node(next_key++);
            auto * below = new Node(next_key++);
            LLINK(spine) = leaves_on_left ? leaf : below;
            RLINK(spine) = leaves_on_left ? below : leaf;
            spine = below;
          }
        trees.push_back(root);
      }

    // a tree of random shape below each kind of chain
    std::mt19937 rng(20261013);
    for (const auto & goes_left : {std::function<bool(int)>(left),
                                   std::function<bool(int)>(right),
                                   std::function<bool(int)>(zigzag)})
      {
        auto * root = chain(depth, goes_left, last);
        std::vector<Node *> open = {last}; // nodes with a free link
        for (int i = 0; i < 2000; ++i)
          {
            const size_t at = std::uniform_int_distribution<size_t>(0, open.size() - 1)(rng);
            Node * parent = open[at];
            auto * p = new Node(next_key++);
            const bool free_left = LLINK(parent) == Node::NullPtr;
            const bool free_right = RLINK(parent) == Node::NullPtr;
            const bool on_left = free_left and (not free_right or rng() % 2 == 0);
            (on_left ? LLINK(parent) : RLINK(parent)) = p;
            if (LLINK(parent) != Node::NullPtr and RLINK(parent) != Node::NullPtr)
              {
                open[at] = open.back();
                open.pop_back();
              }
            open.push_back(p);
          }
        trees.push_back(root);
      }

    return trees;
  }
} // namespace

// The recursions of 7.0.0 disposed of a node after the nodes below it, the
// left subtree first, and with its links already cleared. A node whose
// destructor looks at its links, or at what hung from them, depends on it.
TEST(BinNodeUtils, NodesAreDisposedInPostorderWithClearedLinksWhateverTheDepth)
{
  using Node = BinNode<int>;

  for (const size_t levels : {Bin_Tree_Depth_Bound, size_t(0), size_t(1), size_t(7)})
    {
      const auto trees = deep_trees<Node>();
      for (size_t t = 0; t < trees.size(); ++t)
        {
          const auto nodes = postorder_nodes(trees[t]);
          const auto expected = keys_of(nodes);

          std::vector<int> disposed;
          size_t with_links = 0;
          const auto dispose = [&] (Node * p) noexcept
            {
              if (LLINK(p) != Node::NullPtr or RLINK(p) != Node::NullPtr)
                ++with_links;
              disposed.push_back(KEY(p));
            };
          dispose_tree_nodes(trees[t], dispose, levels);

          EXPECT_EQ(disposed, expected) << "tree " << t << ", levels " << levels;
          EXPECT_EQ(with_links, 0u) << "tree " << t << ", levels " << levels;
          for (Node * p : nodes)
            delete p;
        }
    }

  // the method of the deep subtrees, on its own
  const auto trees = deep_trees<Node>();
  for (size_t t = 0; t < trees.size(); ++t)
    {
      const auto nodes = postorder_nodes(trees[t]);
      std::vector<int> disposed;
      const auto dispose = [&disposed] (Node * p) noexcept { disposed.push_back(KEY(p)); };
      dispose_tree_by_link_inversion(trees[t], dispose);
      EXPECT_EQ(disposed, keys_of(nodes)) << "tree " << t;
      for (Node * p : nodes)
        delete p;
    }

  size_t calls = 0;
  const auto count = [&calls] (Node *) noexcept { ++calls; };
  dispose_tree_by_link_inversion(Node::NullPtr, count);
  dispose_tree_nodes(Node::NullPtr, count);
  EXPECT_EQ(calls, 0u);
}

TEST(BinNodeUtils, DestroyRecFreesTheNodesInPostorderWhateverTheDepth)
{
  using Node = BinNode<Recorded_Key>;

  auto trees = deep_trees<Node>();
  for (size_t t = 0; t < trees.size(); ++t)
    {
      const auto expected = keys_of(postorder_nodes(trees[t]));
      Recorded_Key::destroyed.clear();
      destroyRec(trees[t]);
      EXPECT_EQ(trees[t], Node::NullPtr);
      EXPECT_EQ(Recorded_Key::destroyed, expected) << "tree " << t;
    }
  Recorded_Key::destroyed.clear();
}

// With the nodes in an arena only the keys are destroyed, and the nodes
// stay where they are: their links must not be left pointing to each other.
TEST(BinNodeUtils, KeyDestructorsRunInPostorderAndLeaveTheLinksCleared)
{
  using Node = BinNode<Recorded_Key>;

  auto trees = deep_trees<Node>();
  for (size_t t = 0; t < trees.size(); ++t)
    {
      const auto nodes = postorder_nodes(trees[t]);
      const auto expected = keys_of(nodes);
      Recorded_Key::destroyed.clear();
      callKeyDestructorsRec(trees[t]);
      EXPECT_EQ(trees[t], Node::NullPtr);
      EXPECT_EQ(Recorded_Key::destroyed, expected) << "tree " << t;

      size_t with_links = 0;
      for (Node * p : nodes)
        {
          if (LLINK(p) != Node::NullPtr or RLINK(p) != Node::NullPtr)
            ++with_links;
          ::operator delete(p); // the key is already destroyed
        }
      EXPECT_EQ(with_links, 0u) << "tree " << t;
    }
  Recorded_Key::destroyed.clear();
}
