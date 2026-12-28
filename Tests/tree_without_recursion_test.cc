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
 * @file tree_without_recursion_test.cc
 * @brief The functions of tpl_binNodeUtils.H that used to call themselves.
 *
 * Each one is compared with its recursive definition, written here apart,
 * over every shape of a few nodes: what it does depends on the shape of the
 * tree and on where a key falls among those of its nodes, and on nothing
 * else. Then each one goes through trees of a million nodes as deep as a
 * list, on which the recursion exhausted the call stack.
 */

# include <cstddef>
# include <functional>
# include <memory>
# include <new>
# include <sstream>
# include <stdexcept>
# include <string>

# include <gtest/gtest.h>

# include <tpl_array.H>
# include <tpl_binNode.H>
# include <tpl_binNodeUtils.H>
# include <tpl_binTreeOps.H>

using namespace Aleph;

namespace
{
  using Node = BinNode<int>;
  using Op = BinTree_Operation<Node>;
  Node * const nil = Node::NullPtr;

  // Build the tree whose links, in preorder, are the bits of `links`: a 1
  // is a node and a 0 an empty link. `length` counts the bits read.
  Node * tree_of_links(const unsigned links, int & length)
  {
    if (not ((links >> length++) & 1u))
      return nil;
    auto * p = new Node(0);
    LLINK(p) = tree_of_links(links, length);
    RLINK(p) = tree_of_links(links, length);
    return p;
  }

  int nodes_of(Node * p) { return p == nil ? 0 : nodes_of(LLINK(p)) + 1 + nodes_of(RLINK(p)); }

  // Give the keys 1, 3, 5... in order, which leaves a key for each gap
  void number(Node * p, int & key)
  {
    if (p == nil)
      return;
    number(LLINK(p), key);
    KEY(p) = key;
    key += 2;
    number(RLINK(p), key);
  }

  // Call `visit(make)` for each shape of up to `max` nodes, where `make()`
  // builds a new tree of that shape, a search tree. Return the shapes.
  size_t for_each_shape(const int max, const std::function<void(std::function<Node *()>)> & visit)
  {
    size_t shapes = 0;
    for (int n = 0; n <= max; ++n)
      for (unsigned links = 0; links < (1u << (2 * n + 1)); ++links)
        {
          int length = 0;
          Node * root = tree_of_links(links, length);
          const bool is_new = length == 2 * n + 1 and nodes_of(root) == n;
          destroyRec(root);
          if (not is_new)
            continue;
          ++shapes;
          visit([links]
                {
                  int len = 0, key = 1;
                  Node * tree = tree_of_links(links, len);
                  number(tree, key);
                  return tree;
                });
        }
    return shapes;
  }

  constexpr size_t shapes_up_to_4 = 23, shapes_up_to_6 = 197, shapes_up_to_7 = 626;

  // A tree written with its keys and its shape: "(2(1..)(3..))"
  std::string image(Node * p)
  {
    if (p == nil)
      return ".";
    return "(" + std::to_string(KEY(p)) + image(LLINK(p)) + image(RLINK(p)) + ")";
  }

  void destroy(Node * p) { destroyRec(p); }

  // ---- The recursive definitions

  enum Order { Pre, In, Post };

  std::string visits; // "key:level:position " of each visit

  void note(Node * p, int level, int pos)
  {
    visits += std::to_string(KEY(p)) + ":" + std::to_string(level) + ":" + std::to_string(pos) + " ";
  }

  void ref_visit(Node * p, const Order order, const int level, int & pos)
  {
    if (p == nil)
      return;
    if (order == Pre)
      note(p, level, pos++);
    ref_visit(LLINK(p), order, level + 1, pos);
    if (order == In)
      note(p, level, pos++);
    ref_visit(RLINK(p), order, level + 1, pos);
    if (order == Post)
      note(p, level, pos++);
  }

  void ref_keys(Node * p, const Order order, Array<int> & keys)
  {
    if (p == nil)
      return;
    if (order == Pre)
      keys.append(KEY(p));
    ref_keys(LLINK(p), order, keys);
    if (order == In)
      keys.append(KEY(p));
    ref_keys(RLINK(p), order, keys);
    if (order == Post)
      keys.append(KEY(p));
  }

  std::string text(const Array<int> & keys)
  {
    std::string s;
    for (size_t i = 0; i < keys.size(); ++i)
      s += std::to_string(keys[i]) + " ";
    return s;
  }

  std::string ref_text(Node * p, const Order order)
  {
    Array<int> keys;
    ref_keys(p, order, keys);
    return text(keys);
  }

  size_t ref_path_length(Node * p, const size_t level)
  {
    return p == nil ? 0 : level + ref_path_length(LLINK(p), level + 1) +
      ref_path_length(RLINK(p), level + 1);
  }

  std::string ref_level(Node * p, const int level)
  {
    if (p == nil)
      return "";
    if (level == 0)
      return std::to_string(KEY(p)) + " ";
    return ref_level(LLINK(p), level - 1) + ref_level(RLINK(p), level - 1);
  }

  std::string ref_code(Node * p)
  {
    return p == nil ? "b" : "a" + ref_code(LLINK(p)) + ref_code(RLINK(p));
  }

  bool ref_check(Node * p, const int min, const int max)
  {
    return p == nil or (min <= KEY(p) and KEY(p) <= max and ref_check(LLINK(p), min, KEY(p)) and
                        ref_check(RLINK(p), KEY(p), max));
  }

  bool ref_has(Node * p, const int key)
  {
    return p != nil and (key == KEY(p) or ref_has(key < KEY(p) ? LLINK(p) : RLINK(p), key));
  }

  Node * ref_insert(Node * r, Node * p)
  {
    if (r == nil)
      return p;
    if (KEY(p) < KEY(r))
      LLINK(r) = ref_insert(LLINK(r), p);
    else
      RLINK(r) = ref_insert(RLINK(r), p);
    return r;
  }

  Node * ref_join_exclusive(Node * s, Node * g)
  {
    if (s == nil)
      return g;
    if (g == nil)
      return s;
    LLINK(g) = ref_join_exclusive(RLINK(s), LLINK(g));
    RLINK(s) = g;
    return s;
  }

  Node * ref_remove(Node * r, const int key)
  {
    if (KEY(r) == key)
      return ref_join_exclusive(LLINK(r), RLINK(r)); // the test frees the node
    Node *& link = key < KEY(r) ? LLINK(r) : RLINK(r);
    link = ref_remove(link, key);
    return r;
  }

  // The keys equal to `key` go to `g`
  void ref_split(Node * r, const int key, Node *& s, Node *& g)
  {
    if (r == nil)
      s = g = nil;
    else if (KEY(r) < key)
      {
        Node * rest = nil;
        ref_split(RLINK(r), key, rest, g);
        RLINK(r) = rest;
        s = r;
      }
    else
      {
        Node * rest = nil;
        ref_split(LLINK(r), key, s, rest);
        LLINK(r) = rest;
        g = r;
      }
  }

  // Insert as a leaf, and rotate up on the way back
  Node * ref_insert_root(Node * r, Node * p)
  {
    if (r == nil)
      return p;
    if (KEY(p) < KEY(r))
      {
        LLINK(r) = ref_insert_root(LLINK(r), p);
        return rotate_to_right(r);
      }
    RLINK(r) = ref_insert_root(RLINK(r), p);
    return rotate_to_left(r);
  }

  // A key that counts those alive, and whose construction throws when the
  // budget ends
  struct Counted
  {
    static inline int alive = 0;
    static inline int budget = -1;
    int value = 0;

    static void spend()
    {
      if (budget == 0)
        throw std::bad_alloc();
      if (budget > 0)
        --budget;
      ++alive;
    }
    Counted() { spend(); }
    explicit Counted(const int v) : value(v) { spend(); }
    Counted(const Counted & k) : value(k.value) { spend(); }
    Counted & operator = (const Counted &) = default;
    ~Counted() { --alive; }
    bool operator == (const Counted & k) const { return value == k.value; }
    bool operator < (const Counted & k) const { return value < k.value; }
  };

  struct Get_Key
  {
    std::string operator () (Node * p) const { return "k\"" + std::to_string(KEY(p)); }
  };

  // Set a key only on every other node, so that its string is kept for the
  // next one
  struct Load_Every_Other
  {
    static inline int calls = 0;
    bool operator () (Node * p, const char * str) const
    {
      KEY(p) = str[0];
      return ++calls % 2 == 0;
    }
  };
} // namespace

TEST(TreeWithoutRecursion, TraversalsVisitInOrderWithLevelAndPosition)
{
  const size_t shapes = for_each_shape(7, [] (const auto & make)
    {
      Node * root = make();
      const int n = nodes_of(root);
      const auto expected = [root] (const Order order)
        {
          int pos = 0;
          visits.clear();
          ref_visit(root, order, 0, pos);
          return visits;
        };
      const auto got = [root, n] (int (* traverse)(Node *, void (*)(Node *, int, int)))
        {
          visits.clear();
          EXPECT_EQ(traverse(root, note), n);
          return visits;
        };
      EXPECT_EQ(expected(Pre), got(preOrderRec<Node>));
      EXPECT_EQ(expected(In), got(inOrderRec<Node>));
      EXPECT_EQ(expected(Post), got(postOrderRec<Node>));

      Array<int> pre, in, post;
      for_each_preorder(root, [&] (Node * p) { pre.append(KEY(p)); });
      for_each_in_order(root, [&] (Node * p) { in.append(KEY(p)); });
      for_each_postorder(root, [&] (Node * p) { post.append(KEY(p)); });
      EXPECT_EQ(text(pre), ref_text(root, Pre));
      EXPECT_EQ(text(in), ref_text(root, In));
      EXPECT_EQ(text(post), ref_text(root, Post));

      const auto keys = [] (const DynList<Node *> & l)
        {
          std::string s;
          l.for_each([&s] (Node * p) { s += std::to_string(KEY(p)) + " "; });
          return s;
        };
      EXPECT_EQ(keys(prefix(root)), ref_text(root, Pre));
      EXPECT_EQ(keys(infix(root)), ref_text(root, In));
      EXPECT_EQ(keys(suffix(root)), ref_text(root, Post));

      // a visit in postorder may free its node
      for_each_postorder(root, [] (Node * p) { delete p; });
    });
  EXPECT_EQ(shapes, shapes_up_to_7);
}

TEST(TreeWithoutRecursion, MeasuresAndCodesAreThoseOfTheDefinition)
{
  const size_t shapes = for_each_shape(7, [] (const auto & make)
    {
      Node * root = make();
      EXPECT_EQ(internal_path_length(root), ref_path_length(root, 0));
      for (int level = -1; level <= 8; ++level)
        {
          std::string s;
          compute_nodes_in_level(root, level).for_each([&s] (Node * p)
            { s += std::to_string(KEY(p)) + " "; });
          EXPECT_EQ(s, level < 0 ? "" : ref_level(root, level)) << level;
        }
      EXPECT_EQ(code(root), ref_code(root));

      std::stringstream stream;
      save_tree(root, stream);
      Node * back = load_tree<Node>(stream);
      EXPECT_EQ(image(back), image(root));
      destroy(back);

      std::stringstream array;
      save_tree_in_array_of_chars<Node, Get_Key>(root, "t", array);
      Array<int> keys;
      ref_keys(root, Pre, keys);
      std::string strings;
      for (size_t i = 0; i < keys.size(); ++i)
        strings += "\"k\\\"" + std::to_string(keys[i]) + "\", ";
      EXPECT_NE(array.str().find("_k[] = { \n" + strings + "nullptr };"), std::string::npos);

      // the second node of each pair gets the string that the first one left
      const char * strs[] = {"a", "b", "c", "d", "e"};
      int idx = 0;
      Load_Every_Other::calls = 0;
      load_tree_keys_from_array<Node, Load_Every_Other>(root, strs, idx);
      Array<int> loaded;
      ref_keys(root, Pre, loaded);
      EXPECT_EQ(idx, static_cast<int>(loaded.size() / 2));
      for (size_t i = 0; i < loaded.size(); ++i)
        EXPECT_EQ(loaded[i], 'a' + static_cast<int>(i / 2));
      destroy(root);
    });
  EXPECT_EQ(shapes, shapes_up_to_7);
}

// Every pair of shapes, and each shape with one of its keys changed
TEST(TreeWithoutRecursion, SimilarAndEquivalentTellEveryPairOfShapes)
{
  size_t similar = 0, pairs = 0;
  for_each_shape(4, [&] (const auto & make)
    {
      Node * t1 = make();
      for_each_shape(4, [&] (const auto & make_other)
        {
          Node * t2 = make_other();
          const bool equal = image(t1) == image(t2);
          EXPECT_EQ(areSimilar(t1, t2), equal);
          EXPECT_EQ(areEquivalents(t1, t2), equal);
          similar += equal;
          ++pairs;
          destroy(t2);
        });

      Node * copy = make();
      for_each_preorder(copy, [&] (Node * p)
        {
          ++KEY(p);
          EXPECT_TRUE(areSimilar(t1, copy));
          EXPECT_FALSE(areEquivalents(t1, copy));
          --KEY(p);
        });
      destroy(copy);
      destroy(t1);
    });
  EXPECT_EQ(similar, shapes_up_to_4);
  EXPECT_EQ(pairs, shapes_up_to_4 * shapes_up_to_4);
}

// Every shape with every way of giving its nodes the keys 0, 1 and 2
TEST(TreeWithoutRecursion, CheckBstTellsEveryAssignmentOfKeys)
{
  size_t good = 0, bad = 0;
  for_each_shape(4, [&] (const auto & make)
    {
      Node * root = make();
      int total = 1;
      for (int n = nodes_of(root); n > 0; --n)
        total *= 3;
      for (int digits = 0; digits < total; ++digits)
        {
          int rest = digits;
          for_each_preorder(root, [&] (Node * p) { KEY(p) = rest % 3; rest /= 3; });
          const bool expected = ref_check(root, 0, 2);
          EXPECT_EQ(check_bst(root), expected) << image(root);
          ++(expected ? good : bad);
        }
      destroy(root);
    });
  EXPECT_GT(good, 100u);
  EXPECT_GT(bad, 1000u);
}

TEST(TreeWithoutRecursion, BuildersGiveBackTheTreeOfTheTraversals)
{
  const size_t shapes = for_each_shape(7, [] (const auto & make)
    {
      Node * root = make();
      DynArray<int> pre, in, post;
      const auto fill = [root] (const Order order, DynArray<int> & a)
        {
          Array<int> keys;
          ref_keys(root, order, keys);
          for (size_t i = 0; i < keys.size(); ++i)
            a.append(keys[i]);
        };
      fill(Pre, pre);
      fill(In, in);
      fill(Post, post);
      const auto last = static_cast<std::ptrdiff_t>(pre.size()) - 1;

      Node * t = build_tree<BinNode, int>(pre, 0, last, in, 0, last);
      EXPECT_EQ(image(t), image(root));
      destroy(t);
      t = build_postorder<BinNode, int>(post, 0, last, in, 0, last);
      EXPECT_EQ(image(t), image(root));
      destroy(t);
      t = preorder_to_bst<Node>(pre, 0, static_cast<int>(last));
      EXPECT_EQ(image(t), image(root));
      destroy(t);
      t = bits_to_tree<Node>(tree_to_bits(root));
      EXPECT_TRUE(areSimilar(t, root));
      destroy(t);
      destroy(root);
    });
  EXPECT_EQ(shapes, shapes_up_to_7);
}

// Whatever the point where a builder fails, it frees the nodes built
TEST(TreeWithoutRecursion, BuildersThatFailLeaveNoNodeBehind)
{
  using CNode = BinNode<Counted>;
  const int before = Counted::alive;
  size_t failures = 0;
  {
    DynArray<Counted> pre, post, in, wrong;
    for (const int k : {4, 2, 1, 3, 6, 5, 7})
      pre.append(Counted(k));
    for (const int k : {1, 3, 2, 5, 7, 6, 4})
      post.append(Counted(k));
    for (const int k : {1, 2, 3, 4, 5, 6, 7})
      in.append(Counted(k));
    for (const int k : {1, 9, 3, 4, 5, 9, 7}) // without 2 and 6
      wrong.append(Counted(k));
    const int inputs = Counted::alive;

    const std::function<CNode *()> builders[] =
      {
        [&] { return build_tree<BinNode, Counted>(pre, 0, 6, in, 0, 6); },
        [&] { return build_postorder<BinNode, Counted>(post, 0, 6, in, 0, 6); },
        [&] { return preorder_to_bst<CNode>(pre, 0, 6); },
        [&] {
          BitArray bits;
          for (const char c : std::string("aaabbabbaabbabb"))
            bits.push(c == 'b');
          return bits_to_tree<CNode>(bits);
        }
      };
    for (const auto & build : builders)
      for (int budget = 0;; ++budget)
        {
          Counted::budget = budget;
          CNode * t = CNode::NullPtr;
          bool failed = false;
          try { t = build(); }
          catch (const std::bad_alloc &) { failed = true; }
          Counted::budget = -1;
          if (not failed)
            {
              EXPECT_EQ(size(t), 7u);
              destroyRec(t);
              EXPECT_EQ(Counted::alive, inputs);
              break;
            }
          ++failures;
          ASSERT_EQ(Counted::alive, inputs) << "budget " << budget;
        }

    EXPECT_THROW((build_tree<BinNode, Counted>(pre, 0, 6, wrong, 0, 6)), std::domain_error);
    EXPECT_EQ(Counted::alive, inputs);
    EXPECT_THROW((build_postorder<BinNode, Counted>(post, 0, 6, wrong, 0, 6)), std::domain_error);
    EXPECT_EQ(Counted::alive, inputs);

    const std::string whole = "aaabbabbaabbabb";
    for (size_t n = 0; n < whole.size(); ++n) // each code cut short
      {
        BitArray bits;
        for (size_t i = 0; i < n; ++i)
          bits.push(whole[i] == 'b');
        EXPECT_THROW((void) bits_to_tree<CNode>(bits), std::domain_error) << n;
        EXPECT_EQ(Counted::alive, inputs) << n;
      }
  }
  EXPECT_GE(failures, 4u * 7u);
  EXPECT_EQ(Counted::alive, before);
}

// Every search tree of up to 6 nodes with each key: those of its nodes, and
// one in each gap
TEST(TreeWithoutRecursion, SearchTreeOperationsGiveTheTreeOfTheDefinition)
{
  const size_t shapes = for_each_shape(6, [] (const auto & make)
    {
      Node * sample = make();
      const int n = nodes_of(sample);
      const std::string same = image(sample);

      for (int key = 0; key <= 2 * n; ++key)
        {
          const bool present = ref_has(sample, key);
          // Run `op(root, p)` of each kind on a new tree. `expected` gives
          // the tree, and `value` tells whether what it returned is right
          const auto run = [&] (const std::function<Node *(Node *&, Node *)> & op,
                                const std::function<Node *(Node *, Node *)> & expected,
                                const std::function<bool(Node *, Node *)> & value, const char * name)
            {
              Node * root = make();
              Node * p = new Node(key);
              Node * ret = op(root, p);
              EXPECT_TRUE(value(ret, p)) << name << " " << same << " key " << key;

              Node * q = new Node(key);
              Node * r = make();
              if (Node * e = expected(r, q); e != nil)
                {
                  EXPECT_EQ(image(root), image(e)) << name << " key " << key;
                  destroy(e);
                }
              else
                {
                  EXPECT_EQ(image(root), same) << name << " key " << key;
                  destroy(r);
                  delete q;
                  delete p;
                }
              destroy(root);
            };

          const auto insert = [&] (Node * r, Node * p) { return present ? nil : ref_insert(r, p); };
          const auto as_root = [&] (Node * r, Node * p)
            { return present ? nil : ref_insert_root(r, p); };
          const auto p_or_nil = [&] (Node * ret, Node * p) { return ret == (present ? nil : p); };
          const auto p_or_found = [&] (Node * ret, Node * p)
            { return present ? ret != p and KEY(ret) == key : ret == p; };

          run([] (Node *& r, Node * p) { return insert_in_bst(r, p); }, insert, p_or_nil, "insert_in_bst");
          run([] (Node *& r, Node * p) { return Op().insert(r, p); }, insert, p_or_nil, "insert");
          run([] (Node *& r, Node * p) { return search_or_insert_in_bst(r, p); }, insert, p_or_found,
              "search_or_insert_in_bst");
          run([] (Node *& r, Node * p) { return Op().search_or_insert(r, p); }, insert, p_or_found,
              "search_or_insert");
          const auto always = [] (Node * ret, Node * p) { return ret == p; };
          run([] (Node *& r, Node * p) { return insert_dup_in_bst(r, p); }, ref_insert, always,
              "insert_dup_in_bst");
          run([] (Node *& r, Node * p) { return Op().insert_dup(r, p); }, ref_insert, always,
              "insert_dup");

          // these take the root by value, so the result is what they return
          const auto by_value = [] (Node *(* f)(Node *, Node *))
            {
              return [f] (Node *& r, Node * p)
                {
                  Node * ret = f(r, p);
                  if (ret == p)
                    r = p;
                  return ret;
                };
            };
          run(by_value([] (Node * r, Node * p) { return insert_root_rec(r, p); }), as_root, p_or_nil,
              "insert_root_rec");
          run(by_value([] (Node * r, Node * p) { return Op().insert_root_rec(r, p); }), as_root,
              p_or_nil, "Op::insert_root_rec");
          run(by_value([] (Node * r, Node * p) { return search_or_insert_root_rec(r, p); }), as_root,
              p_or_found, "search_or_insert_root_rec");
          run(by_value([] (Node * r, Node * p) { return Op().search_or_insert_root_rec(r, p); }),
              as_root, p_or_found, "Op::search_or_insert_root_rec");

          for (const bool with_op : {false, true})
            {
              Node * root = make();
              Node * removed = with_op ? Op().remove(root, key) : remove_from_bst(root, key);
              Node * expected = make();
              if (present)
                {
                  Node * node = searchInBinTree(expected, key);
                  expected = ref_remove(expected, key);
                  delete node;
                  ASSERT_NE(removed, nil);
                  EXPECT_EQ(image(removed), "(" + std::to_string(key) + "..)");
                  delete removed;
                }
              else
                EXPECT_EQ(removed, nil);
              EXPECT_EQ(image(root), image(expected)) << "remove " << key << " from " << same;
              destroy(root);

              // the split, without and with repeated keys
              Node * s = nil, * g = nil, * other = make(), * const mark = other;
              ref_split(other, key, s, g);
              const std::string parts = image(s) + image(g);
              destroy(s);
              destroy(g);

              root = make();
              s = g = mark; // it must not be written if the split fails
              const bool done = with_op ? Op().split_key_rec(root, key, s, g)
                                        : split_key_rec(root, key, s, g);
              EXPECT_EQ(done, not present);
              if (done)
                {
                  EXPECT_EQ(root, nil);
                  EXPECT_EQ(image(s) + image(g), parts) << "split of " << same << " by " << key;
                  destroy(s);
                  destroy(g);
                }
              else
                {
                  EXPECT_EQ(s, mark);
                  EXPECT_EQ(g, mark);
                  EXPECT_EQ(image(root), same);
                  destroy(root);
                }

              root = make();
              if (with_op)
                Op().split_key_dup_rec(root, key, s, g);
              else
                split_key_dup_rec(root, key, s, g);
              EXPECT_EQ(root, nil);
              EXPECT_EQ(image(s) + image(g), parts) << "split of " << same << " by " << key;
              destroy(s);
              destroy(g);
              destroy(expected);
            }
        }
      destroy(sample);
    });
  EXPECT_EQ(shapes, shapes_up_to_6);
}

TEST(TreeWithoutRecursion, JoinExclusiveOfEveryPairOfShapes)
{
  for_each_shape(4, [] (const auto & make)
    {
      for_each_shape(4, [&] (const auto & make_other)
        {
          const auto greater = [&]
            {
              Node * t = make_other();
              for_each_preorder(t, [] (Node * p) { KEY(p) += 100; });
              return t;
            };
          Node * expected = ref_join_exclusive(make(), greater());
          Node * s = make(), * g = greater();
          const bool both = s != nil and g != nil;
          Node * all = join_exclusive(s, g);
          EXPECT_EQ(image(all), image(expected));
          if (both)
            {
              EXPECT_EQ(s, nil);
              EXPECT_EQ(g, nil);
            }
          destroy(all);
          destroy(expected);
        });
    });
}

// ---- Trees as deep as a list

namespace
{
  constexpr int deep = 1'000'000;

  enum Shape { Left, Right, Zigzag };

  // The nodes cannot be assigned, so an Array cannot hold them
  using Pool = std::unique_ptr<Node[]>;

  // A tree of `deep` nodes with one node per level and the keys 0, 2, 4... in
  // order. Its nodes are those of `pool`, which owns them.
  Node * list_tree(Pool & pool, const Shape shape)
  {
    pool.reset(new Node[deep]);
    int low = 0, high = 2 * (deep - 1);
    Node * root = nil;
    Node ** link = &root;
    for (int i = 0; i < deep; ++i)
      {
        Node * p = &pool[i];
        p->reset();
        *link = p;
        if (shape == Left or (shape == Zigzag and i % 2 == 0))
          {
            KEY(p) = high; // the others are lesser
            high -= 2;
            link = &LLINK(p);
          }
        else
          {
            KEY(p) = low; // the others are greater
            low += 2;
            link = &RLINK(p);
          }
      }
    return root;
  }

  size_t counted_visits = 0;
  void count_visit(Node *, int, int) { ++counted_visits; }

  class DeepTree : public ::testing::TestWithParam<Shape>
  {
  protected:
    Pool pool;
    Node * root = nil;
    // a key in the gap of the two deepest nodes, so its search visits all
    int bottom = 0;

    void SetUp() override
    {
      root = list_tree(pool, GetParam());
      bottom = KEY(&pool[deep - 1]) + 1;
    }
  };

  INSTANTIATE_TEST_SUITE_P(Shapes, DeepTree, ::testing::Values(Left, Right, Zigzag));
} // namespace

TEST_P(DeepTree, Preorder)
{
  counted_visits = 0;
  EXPECT_EQ(preOrderRec(root, count_visit), deep);
  EXPECT_EQ(counted_visits, size_t(deep));
  EXPECT_EQ(prefix(root).get_last(), &pool[deep - 1]);
}

TEST_P(DeepTree, Inorder)
{
  EXPECT_EQ(inOrderRec(root, count_visit), deep);
  int last = -2;
  size_t wrong = 0;
  for_each_in_order(root, [&] (Node * p) { wrong += KEY(p) != last + 2; last = KEY(p); });
  EXPECT_EQ(wrong, 0u);
  EXPECT_EQ(last, 2 * (deep - 1));
}

TEST_P(DeepTree, Postorder)
{
  EXPECT_EQ(postOrderRec(root, count_visit), deep);
  EXPECT_EQ(suffix(root).get_last(), root);
}

TEST_P(DeepTree, Measures)
{
  EXPECT_EQ(internal_path_length(root), size_t(deep) * (deep - 1) / 2);
  EXPECT_EQ(compute_nodes_in_level(root, deep - 1).get_first(), &pool[deep - 1]);
}

TEST_P(DeepTree, CheckBst)
{
  EXPECT_TRUE(check_bst(root));
  KEY(&pool[deep - 1]) = -1;
  EXPECT_FALSE(check_bst(root) and GetParam() != Left);
}

TEST_P(DeepTree, SaveLoadAndCompare)
{
  std::stringstream stream;
  save_tree(root, stream);
  Node * back = load_tree<Node>(stream);
  EXPECT_TRUE(areSimilar(root, back));
  EXPECT_TRUE(areEquivalents(root, back));
  KEY(&pool[deep - 1]) = -1;
  EXPECT_FALSE(areEquivalents(root, back));
  destroy(back);
}

TEST_P(DeepTree, KeysInArrays)
{
  std::stringstream out;
  put_tree_keys_in_array<Node, Get_Key>(root, out);
  EXPECT_GT(out.str().size(), size_t(deep));
  const char * strs[] = {"a"};
  struct Same { bool operator () (Node * p, const char * s) const { KEY(p) = *s; return false; } };
  int idx = 0;
  load_tree_keys_from_array<Node, Same>(root, strs, idx);
  EXPECT_EQ(KEY(&pool[deep - 1]), 'a');
}

TEST_P(DeepTree, InsertAndRemove)
{
  Node p(bottom), q(bottom), r(bottom);
  EXPECT_EQ(insert_in_bst(root, &p), &p);
  EXPECT_EQ(insert_in_bst(root, &q), nil);
  EXPECT_EQ(search_or_insert_in_bst(root, &q), &p);
  EXPECT_EQ(insert_dup_in_bst(root, &q), &q);
  EXPECT_EQ(Op().insert_dup(root, &r), &r);
  for (int i = 0; i < 3; ++i)
    EXPECT_NE(i == 0 ? remove_from_bst(root, bottom) : Op().remove(root, bottom), nil);
  EXPECT_EQ(remove_from_bst(root, bottom), nil);
  EXPECT_EQ(size(root), size_t(deep));
}

TEST_P(DeepTree, SplitAndJoinExclusive)
{
  Node * s = nil, * g = nil;
  EXPECT_TRUE(split_key_rec(root, bottom, s, g));
  EXPECT_EQ(size(s) + size(g), size_t(deep));
  root = join_exclusive(s, g);
  EXPECT_TRUE(check_bst(root));

  split_key_dup_rec(root, bottom, s, g);
  EXPECT_EQ(size(s) + size(g), size_t(deep));
  EXPECT_TRUE(check_bst(s) and check_bst(g));
}

TEST_P(DeepTree, InsertAsRoot)
{
  Node p(bottom), q(bottom);
  root = insert_root_rec(root, &p);
  EXPECT_EQ(root, &p);
  EXPECT_EQ(search_or_insert_root_rec(root, &q), &p);
  EXPECT_TRUE(check_bst(root));
  EXPECT_EQ(size(root), size_t(deep) + 1);
}

// Two lists to the right, whose keys alternate: each split of join() is of
// the root, and the union is a list of both
TEST(DeepTrees, Join)
{
  for (const bool with_op : {false, true})
    {
      Pool pool1, pool2;
      Node * t1 = list_tree(pool1, Right), * t2 = list_tree(pool2, Right), * dup = nil;
      for (int i = 0; i < deep; ++i)
        ++KEY(&pool2[i]);
      Node * all = with_op ? Op().join(t1, t2, dup) : join(t1, t2, dup);
      EXPECT_EQ(size(all), 2 * size_t(deep));
      EXPECT_TRUE(check_bst(all));
      EXPECT_EQ(dup, nil);
    }
}

// The second tree is a list, and has each key twice in a row in its preorder:
// one of the two nodes goes to the first tree, and the other one to `dup`.
// The keys are the numbers with their bits in the opposite order, so that
// both trees grow balanced and each insertion ends soon
TEST(DeepTrees, JoinPreorder)
{
  constexpr int num_keys = deep / 2;
  constexpr int bits = 19;
  static_assert(num_keys <= 1 << bits);
  const auto reversed = [] (int number)
  {
    int key = 0;
    for (int bit = 0; bit < bits; ++bit, number /= 2)
      key = 2 * key + number % 2;
    return key;
  };

  for (const bool with_op : {false, true})
    {
      Pool pool;
      Node * t2 = list_tree(pool, Left), * dup = nil;
      for (int i = 0; i < deep; ++i)
        KEY(&pool[i]) = reversed(i / 2);
      Node one(-1);
      Node * all = with_op ? Op().join_preorder(&one, t2, dup) : join_preorder(&one, t2, dup);
      EXPECT_EQ(all, &one);
      EXPECT_EQ(size(all), size_t(num_keys) + 1);
      EXPECT_EQ(size(dup), size_t(num_keys));
      EXPECT_TRUE(check_bst(all));
      EXPECT_TRUE(check_bst(dup));
    }
}

// Lists to the right: the root is the first key of the inorder
TEST(DeepTrees, Builders)
{
  DynArray<int> up, down;
  for (int i = 0; i < deep; ++i)
    {
      up.append(i);
      down.append(deep - 1 - i);
    }
  Node * t = build_tree<BinNode, int>(up, 0, deep - 1, up, 0, deep - 1);
  EXPECT_EQ(computeHeightRec(t), size_t(deep));
  destroy(t);
  t = build_postorder<BinNode, int>(down, 0, deep - 1, up, 0, deep - 1);
  EXPECT_EQ(computeHeightRec(t), size_t(deep));
  destroy(t);
  t = preorder_to_bst<Node>(up, 0, deep - 1);
  EXPECT_EQ(computeHeightRec(t), size_t(deep));
  destroy(t);
}
