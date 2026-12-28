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
 * @file ranked_tree_without_recursion_test.cc
 * @brief The functions of tpl_binNodeXt.H that used to call themselves.
 *
 * Each one is compared with its recursive definition, written here apart
 * and without counters, over every search tree of up to 6 nodes and every
 * place where a key falls among theirs; and over every tree of up to 5 with
 * every pattern of equal keys, if they are allowed. The counts are checked
 * apart, counting the nodes again. Then each one goes through trees of a
 * million nodes as deep as a list, on which the recursion exhausted the
 * call stack.
 */

# include <cstddef>
# include <functional>
# include <memory>
# include <stdexcept>
# include <string>

# include <gtest/gtest.h>

# include <tpl_array.H>
# include <tpl_binNodeUtils.H>
# include <tpl_binNodeXt.H>
# include <tpl_binTreeOps.H>
# include <tpl_splay_treeRk.H>

using namespace Aleph;

namespace
{
  using Node = BinNodeXt<int>;
  using Op = BinTreeXt_Operation<Node>;
  Node * const nil = Node::NullPtr;

  size_t nodes_of(Node * p) { return p == nil ? 0 : nodes_of(LLINK(p)) + 1 + nodes_of(RLINK(p)); }

  // Put the right counts, bottom up
  size_t recount(Node * p)
  {
    return p == nil ? 0 : COUNT(p) = recount(LLINK(p)) + 1 + recount(RLINK(p));
  }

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

  // Give in order the keys 1, 3, 5...; the one of position i repeats the
  // previous one if the bit i - 1 of `repeated` is set
  void number(Node * p, int & pos, int & key, const unsigned repeated)
  {
    if (p == nil)
      return;
    number(LLINK(p), pos, key, repeated);
    if (pos > 0 and not ((repeated >> (pos - 1)) & 1u))
      key += 2;
    ++pos;
    KEY(p) = key;
    number(RLINK(p), pos, key, repeated);
  }

  using Make = std::function<Node *()>;

  // Call `visit(make, n)` for each tree of up to `max` nodes, where `make()`
  // builds a new one. With `dups`, for each pattern of equal keys too.
  size_t for_each_tree(const int max, const bool dups, const std::function<void(const Make &, int)> & visit)
  {
    size_t trees = 0;
    for (int n = 0; n <= max; ++n)
      for (unsigned links = 0; links < (1u << (2 * n + 1)); ++links)
        {
          int length = 0;
          Node * root = tree_of_links(links, length);
          const bool is_new = length == 2 * n + 1 and nodes_of(root) == size_t(n);
          destroyRec(root);
          if (not is_new)
            continue;
          const unsigned patterns = dups and n > 1 ? 1u << (n - 1) : 1u;
          for (unsigned repeated = 0; repeated < patterns; ++repeated, ++trees)
            visit([=]
                  {
                    int len = 0, pos = 0, key = 1;
                    Node * tree = tree_of_links(links, len);
                    number(tree, pos, key, repeated);
                    recount(tree);
                    return tree;
                  }, n);
        }
    return trees;
  }

  constexpr size_t trees_up_to_6 = 197, trees_up_to_5_with_dups = 1 + 1 + 4 + 20 + 112 + 672;

  // A tree written with its keys and its shape: "(2(1..)(3..))"
  std::string image(Node * p)
  {
    return p == nil ? "." : "(" + std::to_string(KEY(p)) + image(LLINK(p)) + image(RLINK(p)) + ")";
  }

  // The image, with a mark in each node whose count is not that of its nodes
  std::string counted_image(Node * p)
  {
    if (p == nil)
      return ".";
    const bool right = COUNT(p) == nodes_of(p);
    return "(" + std::to_string(KEY(p)) + (right ? "" : "#" + std::to_string(COUNT(p))) +
      counted_image(LLINK(p)) + counted_image(RLINK(p)) + ")";
  }

  // The keys, in preorder, of the nodes that count `more` nodes over those
  // that they have
  std::string that_count(Node * p, const int more)
  {
    if (p == nil)
      return "";
    const bool it_does = COUNT(p) == nodes_of(p) + size_t(more);
    return (it_does ? std::to_string(KEY(p)) + " " : "") +
      that_count(LLINK(p), more) + that_count(RLINK(p), more);
  }

  void free_tree(Node * p) { destroyRec(p); }

  // ---- The definitions

  Array<Node *> in_order(Node * p)
  {
    Array<Node *> nodes;
    const std::function<void(Node *)> visit = [&] (Node * q)
      {
        if (q == nil)
          return;
        visit(LLINK(q));
        nodes.append(q);
        visit(RLINK(q));
      };
    visit(p);
    return nodes;
  }

  Node * ref_find(Node * p, const int key)
  {
    return p == nil or KEY(p) == key ? p : ref_find(key < KEY(p) ? LLINK(p) : RLINK(p), key);
  }

  // An equal key goes to the right
  Node * ref_insert(Node * r, Node * p)
  {
    if (r == nil)
      return p;
    Node *& link = KEY(p) < KEY(r) ? LLINK(r) : RLINK(r);
    link = ref_insert(link, p);
    return r;
  }

  Node * ref_join(Node * s, Node * g)
  {
    if (s == nil)
      return g;
    if (g == nil)
      return s;
    LLINK(g) = ref_join(RLINK(s), LLINK(g));
    RLINK(s) = g;
    return s;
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

  // The first `num` nodes in order go to `s`, and the others to `g`
  void ref_split(Node * r, const size_t num, Node *& s, Node *& g)
  {
    if (r == nil)
      {
        s = g = nil;
        return;
      }
    Node * rest = nil;
    if (const size_t num_left = nodes_of(LLINK(r)); num <= num_left)
      {
        ref_split(LLINK(r), num, s, rest);
        LLINK(r) = rest;
        g = r;
      }
    else
      {
        ref_split(RLINK(r), num - num_left - 1, rest, g);
        RLINK(r) = rest;
        s = r;
      }
  }

  // How many keys of the tree meet a condition
  size_t how_many(Node * p, const std::function<bool(int)> & cond)
  {
    return p == nil ? 0 : how_many(LLINK(p), cond) + cond(KEY(p)) + how_many(RLINK(p), cond);
  }

  // The two parts of the split of a new tree, as `(s)(g)`
  std::string parts_of(const Make & make, const size_t num)
  {
    Node * s = nil, * g = nil;
    ref_split(make(), num, s, g);
    const std::string parts = image(s) + image(g);
    free_tree(s);
    free_tree(g);
    return parts;
  }

  // The tree that has a new node with `key` over the two parts
  std::string rooted(const Make & make, const size_t num, const int key)
  {
    return "(" + std::to_string(key) + parts_of(make, num) + ")";
  }

  // Compares, and throws in the comparison `left` counted from now
  struct Throwing_Less
  {
    int left;
    bool operator () (const int a, const int b)
    {
      if (left-- == 0)
        throw std::domain_error("comparison");
      return a < b;
    }
  };
} // namespace

TEST(RankedTreeWithoutRecursion, InsertAndRemoveGiveTheTreeOfTheDefinition)
{
  const size_t trees = for_each_tree(6, false, [] (const Make & make, const int n)
    {
      for (int key = 0; key <= 2 * n; ++key)
        {
          const bool present = key % 2 == 1;
          Node * t = make();
          const std::string same = image(t);
          free_tree(t);
          SCOPED_TRACE(same + " key " + std::to_string(key));

          Node * e = ref_insert(make(), new Node(key));
          const std::string inserted = image(e);
          free_tree(e);
          const size_t before = size_t(key / 2); // the keys lesser than an absent one

          const auto run = [&] (const std::function<Node *(Node *&, Node *)> & op, const std::string & expected,
                                const bool gives_found, const char * name)
            {
              Node * root = make();
              Node * p = new Node(key);
              Node * found = ref_find(root, key);
              Node * ret = op(root, p);
              EXPECT_EQ(ret, not present ? p : gives_found ? found : nil) << name;
              EXPECT_EQ(counted_image(root), present ? same : expected) << name;
              if (present)
                delete p;
              free_tree(root);
            };
          run([] (Node *& r, Node * p) { return insert_by_key_xt(r, p); }, inserted, false, "insert");
          run([] (Node *& r, Node * p) { return search_or_insert_by_key_xt(r, p); }, inserted, true,
              "search_or_insert");
          const std::string as_root = present ? "" : rooted(make, before, key);
          run([] (Node *& r, Node * p) { return insert_root_xt(r, p); }, as_root, false, "insert_root");
          run([] (Node *& r, Node * p) { return Op().insert_root(r, p); }, as_root, false, "Op::insert_root");
          run([] (Node *& r, Node * p)
              {
                Aleph::less<int> cmp;
                Node * ret = search_or_insert_root_rec_xt<Node, int>(r, p, cmp);
                if (ret == p)
                  r = p;
                return ret;
              }, as_root, true, "search_or_insert_root_rec");

          Node * root = make();
          Node * p = ref_find(root, key);
          Node * removed = remove_by_key_xt(root, key);
          EXPECT_EQ(removed, p);
          Node * expected = make();
          if (present)
            {
              EXPECT_EQ(counted_image(removed), "(" + std::to_string(key) + "..)");
              delete removed;
              Node * q = ref_find(expected, key);
              expected = ref_remove(expected, q);
              delete q;
            }
          EXPECT_EQ(counted_image(root), image(expected));
          free_tree(root);
          free_tree(expected);
        }
    });
  EXPECT_EQ(trees, trees_up_to_6);
}

TEST(RankedTreeWithoutRecursion, SplitByKeyGivesTheTreesOfTheDefinition)
{
  for_each_tree(6, false, [] (const Make & make, const int n)
    {
      for (int key = 0; key <= 2 * n; ++key)
        for (const bool with_op : {false, true})
          {
            Node * root = make(), * const mark = root, * s = mark, * g = mark;
            const std::string same = image(root);
            const bool done = with_op ? Op().split_key_rec(root, key, s, g) : split_key_rec_xt(root, key, s, g);
            ASSERT_EQ(done, key % 2 == 0) << same << " key " << key;
            if (not done)
              {
                EXPECT_EQ(counted_image(root), same) << "key " << key;
                EXPECT_TRUE(s == mark and g == mark) << "written by a split that failed";
                free_tree(root);
                continue;
              }
            if (not with_op)
              {
                EXPECT_EQ(root, nil);
              }
            EXPECT_EQ(counted_image(s) + counted_image(g), parts_of(make, size_t(key / 2)))
              << same << " key " << key;
            free_tree(s);
            free_tree(g);
          }
    });
}

// The keys equal to that of the split go with the lesser ones, and an equal
// key is inserted after those that are there
TEST(RankedTreeWithoutRecursion, EqualKeys)
{
  const size_t trees = for_each_tree(5, true, [] (const Make & make, const int n)
    {
      for (int key = 0; key <= 2 * n; ++key)
        {
          Node * t = make();
          const std::string same = image(t);
          const size_t num = how_many(t, [key] (const int k) { return k <= key; });
          free_tree(t);
          SCOPED_TRACE(same + " key " + std::to_string(key));

          for (const bool with_op : {false, true})
            {
              Node * root = make(), * s = nil, * g = nil;
              if (with_op)
                Op().split_key_dup_rec(root, key, s, g);
              else
                split_key_dup_rec_xt(root, key, s, g);
              EXPECT_EQ(counted_image(s) + counted_image(g), parts_of(make, num));
              free_tree(s);
              free_tree(g);

              root = make();
              Node * p = new Node(key);
              EXPECT_EQ(with_op ? Op().insert_dup_root(root, p) : insert_dup_root_xt(root, p), p);
              EXPECT_EQ(root, p);
              EXPECT_EQ(counted_image(root), rooted(make, num, key));
              free_tree(root);
            }

          Node * root = make();
          Node * p = new Node(key);
          EXPECT_EQ(insert_dup_by_key_xt(root, p), p);
          Node * expected = ref_insert(make(), new Node(key));
          EXPECT_EQ(counted_image(root), image(expected));
          EXPECT_EQ(in_order(root)[num], p);
          free_tree(root);
          free_tree(expected);
        }

      // each node is found by itself, and one that is not in the tree is not
      Aleph::less<int> cmp;
      Node * root = make();
      const Array<Node *> nodes = in_order(root);
      for (size_t i = 0; i < nodes.size(); ++i)
        EXPECT_EQ(inorder_position_of_node(root, nodes[i], cmp), std::ptrdiff_t(i)) << image(root);
      for (int key = 0; key <= 2 * n; ++key)
        {
          Node stranger(key);
          EXPECT_EQ(inorder_position_of_node(root, &stranger, cmp), -1) << image(root) << " key " << key;
        }
      free_tree(root);
    });
  EXPECT_EQ(trees, trees_up_to_5_with_dups);
}

TEST(RankedTreeWithoutRecursion, PositionsGiveTheNodesOfTheDefinition)
{
  for_each_tree(6, false, [] (const Make & make, const int n)
    {
      Node * t = make();
      const Array<Node *> nodes = in_order(t);
      const std::string same = image(t);
      SCOPED_TRACE(same);
      for (int key = 0; key <= 2 * n; ++key)
        for (const bool with_op : {false, true})
          {
            Node * p = nil;
            Aleph::less<int> cmp;
            const std::ptrdiff_t pos = with_op ? Op().inorder_position(t, key, p) : inorder_position(t, key, p, cmp);
            if (key % 2 == 0)
              EXPECT_EQ(pos, -1) << "key " << key;
            else
              {
                EXPECT_EQ(pos, key / 2);
                EXPECT_EQ(p, nodes[size_t(key / 2)]);
              }
          }
      EXPECT_THROW((void) select_rec(t, size_t(n)), std::out_of_range);
      EXPECT_THROW((void) remove_by_pos_xt(t, size_t(n)), std::out_of_range);
      Node * s = nil, * g = nil;
      EXPECT_THROW(split_pos_rec(t, size_t(n) + 1, s, g), std::out_of_range);
      EXPECT_EQ(counted_image(t), same);

      for (size_t pos = 0; pos <= size_t(n); ++pos)
        {
          Node * root = make();
          split_pos_rec(root, pos, s, g);
          EXPECT_EQ(root, nil);
          EXPECT_EQ(counted_image(s) + counted_image(g), parts_of(make, pos)) << "pos " << pos;
          free_tree(s);
          free_tree(g);

          root = make();
          insert_by_pos_xt(root, new Node(100), pos);
          EXPECT_EQ(counted_image(root), rooted(make, pos, 100)) << "pos " << pos;
          free_tree(root);
          if (pos == size_t(n))
            break;

          EXPECT_EQ(select_rec(t, pos), nodes[pos]);

          root = make();
          Node * p = in_order(root)[pos];
          Node * removed = remove_by_pos_xt(root, pos);
          EXPECT_EQ(removed, p);
          EXPECT_EQ(counted_image(removed), "(" + std::to_string(2 * pos + 1) + "..)");
          delete removed;
          Node * expected = make();
          Node * q = in_order(expected)[pos];
          expected = ref_remove(expected, q);
          delete q;
          EXPECT_EQ(counted_image(root), image(expected)) << "pos " << pos;
          free_tree(root);
          free_tree(expected);
        }
      free_tree(t);
    });
}

TEST(RankedTreeWithoutRecursion, JoinExclusiveOfEveryPairOfTrees)
{
  for_each_tree(4, false, [] (const Make & make, const int)
    {
      for_each_tree(4, false, [&] (const Make & make_other, const int)
        {
          const auto greater = [&]
            {
              Node * t = make_other();
              for (Node * p : in_order(t))
                KEY(p) += 100;
              return t;
            };
          Node * expected = ref_join(make(), greater());
          Node * s = make(), * g = greater();
          const bool both = s != nil and g != nil;
          Node * all = join_exclusive_xt(s, g);
          EXPECT_EQ(counted_image(all), image(expected));
          EXPECT_TRUE(not both or (s == nil and g == nil));
          free_tree(all);
          free_tree(expected);
        });
    });
}

// The verifier sees a wrong count in any node, by excess and by defect
TEST(RankedTreeWithoutRecursion, CheckRankTreeSeesEachWrongCount)
{
  for_each_tree(6, false, [] (const Make & make, const int)
    {
      Node * root = make();
      EXPECT_TRUE(check_rank_tree(root));
      for (Node * p : in_order(root))
        for (const int error : {-1, 1})
          {
            COUNT(p) += size_t(error);
            EXPECT_FALSE(check_rank_tree(root)) << counted_image(root);
            COUNT(p) -= size_t(error);
          }
      free_tree(root);
    });
}

// The way down to a key ends where a new node with it would hang, and it
// notes the nodes above that link, and only those: the counts that it
// changes. It gives the node that has the key, and it can go back to its
// link. The search of a position visits the nodes above its link
TEST(RankedTreeWithoutRecursion, WaysDownNoteTheNodesAboveTheirLink)
{
  for_each_tree(5, false, [] (const Make & make, const int n)
    {
      Node * root = make();
      Aleph::less<int> cmp;
      for (int key = 0; key <= 2 * n; ++key)
        {
          SCOPED_TRACE(image(root) + " key " + std::to_string(key));
          Node ** link = &root;           // the one where it ends
          Node ** link_of_it = nullptr;   // that of the node with the key
          std::string way, above_it;
          size_t length = 0;
          for (Node * p = root; p != nil; p = *link)
            {
              if (KEY(p) == key)
                {
                  link_of_it = link;
                  above_it = way;
                }
              way += std::to_string(KEY(p)) + " ";
              ++length;
              link = key < KEY(p) ? &LLINK(p) : &RLINK(p);
            }

          for (size_t first = 0; first <= length; ++first) // it goes down in two parts
            {
              Path_To_Key<Node> path(root);
              size_t met = 0;
              const auto stop = [&met, first] (Node *) { return met++ == first; };
              EXPECT_EQ(path.go_down(key, cmp, stop), first);
              EXPECT_EQ(path.go_down(key, cmp), length);
              EXPECT_EQ(&path.link(), link);
              path.count_one_more();
              EXPECT_EQ(that_count(root, 1), way);
              path.count_one_less();
              EXPECT_TRUE(check_rank_tree(root));

              Node * const it = link_of_it == nullptr ? nullptr : *link_of_it;
              EXPECT_EQ(path.node_with_key(key, cmp), it);
              if (it == nullptr)
                continue;
              path.end_at_key();
              EXPECT_EQ(&path.link(), link_of_it);
              path.count_one_less();
              EXPECT_EQ(that_count(root, -1), above_it);
              path.count_one_more();
              EXPECT_TRUE(check_rank_tree(root));
            }

          EXPECT_EQ(link_of_key(root, key, cmp), ref_find(root, key));
          EXPECT_EQ(link_for_dup_key(root, key, cmp), nil);
          if (link_of_it == nullptr)
            continue;
          std::string seen;
          const auto note = [&seen] (Node * p) { seen += std::to_string(KEY(p)) + " "; };
          EXPECT_EQ(&link_of_pos(root, size_t(key / 2), note), link_of_it);
          EXPECT_EQ(seen, above_it);
        }
      free_tree(root);
    });
}

// What a comparison throws reaches the caller, and the tree does not change
TEST(RankedTreeWithoutRecursion, AComparisonThatThrowsLeavesTheTree)
{
  using Action = std::function<void(Node *&, Node *, Throwing_Less &)>;
  const Action actions[] = {
    [] (Node *& r, Node * p, Throwing_Less & cmp) { (void) insert_root_xt(r, p, cmp); },
    [] (Node *& r, Node * p, Throwing_Less & cmp) { (void) insert_dup_root_xt(r, p, cmp); },
    [] (Node *& r, Node * p, Throwing_Less & cmp) { (void) split_key_rec_xt(r, KEY(p), LLINK(p), RLINK(p), cmp); },
    [] (Node *& r, Node * p, Throwing_Less & cmp) { split_key_dup_rec_xt(r, KEY(p), LLINK(p), RLINK(p), cmp); }
  };
  for_each_tree(4, false, [&] (const Make & make, const int n)
    {
      for (const auto & action : actions)
        for (int key = 0; key <= 2 * n; key += 2)
          for (int k = 0; ; ++k) // it throws in the k-th comparison
            {
              Node * root = make();
              const std::string same = image(root);
              Node p(key);
              Throwing_Less cmp{k};
              bool thrown = false;
              try
                {
                  action(root, &p, cmp);
                }
              catch (const std::domain_error &)
                {
                  thrown = true;
                }
              if (thrown)
                {
                  EXPECT_EQ(counted_image(root), same) << "key " << key << ", comparison " << k;
                  EXPECT_EQ(counted_image(&p), "(" + std::to_string(key) + "..)");
                  free_tree(root);
                  continue;
                }
              free_tree(LLINK(&p));
              free_tree(RLINK(&p));
              break;
            }
    });
}

// ---- Trees as deep as a list

namespace
{
  constexpr int deep = 1'000'000;

  enum Shape { Left, Right, Zigzag };

  class DeepRankedTree : public ::testing::TestWithParam<Shape>
  {
  protected:
    std::unique_ptr<Node[]> pool;
    Node * root = nil;
    int bottom = 0; // a key in the gap of the two deepest nodes

    // One node per level, with the keys 0, 2, 4... in order
    void SetUp() override
    {
      pool.reset(new Node[deep]);
      int low = 0, high = 2 * (deep - 1);
      Node ** link = &root;
      for (int i = 0; i < deep; ++i)
        {
          Node * p = *link = &pool[i];
          p->reset();
          COUNT(p) = size_t(deep - i);
          if (GetParam() == Left or (GetParam() == Zigzag and i % 2 == 0))
            {
              KEY(p) = high; // the others are lesser
              high -= 2;
              link = &LLINK(p);
              bottom = KEY(p) - 1;
            }
          else
            {
              KEY(p) = low; // the others are greater
              low += 2;
              link = &RLINK(p);
              bottom = KEY(p) + 1;
            }
        }
    }
  };
} // namespace

TEST_P(DeepRankedTree, InsertAndRemove)
{
  Node p(bottom), q(bottom), r(bottom);
  EXPECT_EQ(insert_by_key_xt(root, &p), &p);
  EXPECT_EQ(search_or_insert_by_key_xt(root, &q), &p);
  EXPECT_EQ(insert_dup_by_key_xt(root, &r), &r);
  EXPECT_EQ(COUNT(root), size_t(deep) + 2);
  EXPECT_TRUE(check_rank_tree(root));
  EXPECT_NE(remove_by_key_xt(root, bottom), nil);
  EXPECT_NE(remove_by_key_xt(root, bottom), nil);
  EXPECT_EQ(COUNT(root), size_t(deep));
  EXPECT_TRUE(check_rank_tree(root));
}

TEST_P(DeepRankedTree, Positions)
{
  Node * const last = &pool[deep - 1];
  const std::ptrdiff_t pos = KEY(last) / 2;
  Aleph::less<int> cmp;
  Node * p = nil;
  EXPECT_EQ(select_rec(root, size_t(pos)), last);
  EXPECT_EQ(inorder_position(root, KEY(last), p, cmp), pos);
  EXPECT_EQ(p, last);
  EXPECT_EQ(Op().inorder_position(root, KEY(last), p), pos);
  EXPECT_EQ(inorder_position_of_node(root, last, cmp), pos);
  EXPECT_EQ(remove_by_pos_xt(root, size_t(pos)), last);
  EXPECT_EQ(COUNT(root), size_t(deep) - 1);
  EXPECT_TRUE(check_rank_tree(root));
}

TEST_P(DeepRankedTree, SplitAndJoinExclusive)
{
  Node * s = nil, * g = nil;
  const size_t num = size_t(bottom + 1) / 2; // the keys lesser than bottom
  const auto parts_are_right = [&]
    {
      EXPECT_EQ(COUNT(s), num);
      EXPECT_EQ(COUNT(g), size_t(deep) - num);
      EXPECT_TRUE(check_rank_tree(s) and check_rank_tree(g));
      root = s == nil or g == nil ? (s == nil ? g : s) : join_exclusive_xt(s, g);
      EXPECT_EQ(COUNT(root), size_t(deep));
      EXPECT_TRUE(check_rank_tree(root));
    };
  ASSERT_TRUE(split_key_rec_xt(root, bottom, s, g));
  parts_are_right();
  split_key_dup_rec_xt(root, bottom, s, g);
  parts_are_right();
  split_pos_rec(root, num, s, g);
  parts_are_right();
}

TEST_P(DeepRankedTree, AllEqualKeys)
{
  for (int i = 0; i < deep; ++i)
    KEY(&pool[i]) = 7;
  Aleph::less<int> cmp;
  EXPECT_GE(inorder_position_of_node(root, &pool[deep - 1], cmp), 0);
  Node stranger(7);
  EXPECT_EQ(inorder_position_of_node(root, &stranger, cmp), -1);
}

TEST_P(DeepRankedTree, InsertAsRoot)
{
  Node p(bottom), q(2 * deep + 1);
  ASSERT_EQ(insert_root_xt(root, &p), &p);
  EXPECT_EQ(COUNT(&p), size_t(deep) + 1);
  EXPECT_TRUE(check_rank_tree(root));
  ASSERT_EQ((search_or_insert_root_rec_xt<Node, int>(root, &q)), &q);
  EXPECT_EQ(COUNT(&q), size_t(deep) + 2);
  EXPECT_TRUE(check_rank_tree(&q));
}

INSTANTIATE_TEST_SUITE_P(Shapes, DeepRankedTree, ::testing::Values(Left, Right, Zigzag));

// Ascending insertions leave a splay tree as deep as a list
TEST(DeepRankedTrees, VerifyOfASplayTree)
{
  Splay_Tree_Rk<int> tree;
  std::unique_ptr<Splay_Tree_Rk<int>::Node[]> pool(new Splay_Tree_Rk<int>::Node[deep]);
  for (int i = 0; i < deep; ++i)
    {
      KEY(&pool[i]) = i;
      ASSERT_NE(tree.insert(&pool[i]), nullptr);
    }
  EXPECT_TRUE(tree.verify());
}

// ---- Ways down around the room of a path

namespace
{
  // A new tree of `depth` nodes, one per level, with the keys 0, 2, 4...
  // in order and the shape of DeepRankedTree; `deepest` is the key of the
  // node at the bottom
  Node * list_tree(const int depth, const Shape shape, int & deepest)
  {
    Node * root = nil;
    int low = 0, high = 2 * (depth - 1);
    Node ** link = &root;
    for (int i = 0; i < depth; ++i)
      {
        Node * p = *link = new Node(0);
        COUNT(p) = size_t(depth - i);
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
        deepest = KEY(p);
      }
    return root;
  }
} // namespace

// A way down has room for Bin_Tree_Depth_Bound nodes, and it takes twice as
// much from the heap if it is longer, and again. Whatever its length, the
// trees of a split by key are those of the definition, and a key that is in
// the tree or a comparison that throws leave it as it was; and a node goes
// in at any level, and out
TEST(RankedTreeWithoutRecursion, WaysDownAroundTheRoomOfAPath)
{
  constexpr int bound = int(Bin_Tree_Depth_Bound);
  for (const int depth : {bound - 1, bound, bound + 1, 2 * bound - 1, 2 * bound, 2 * bound + 1})
    for (const Shape shape : {Left, Right, Zigzag})
      {
        const int step = depth > bound + 1 ? 17 : 1; // the longest ones take their time
        int deepest = 0;
        const Make make = [depth, shape, &deepest] { return list_tree(depth, shape, deepest); };
        Node * t = make();
        const std::string same = image(t);
        free_tree(t);
        SCOPED_TRACE("depth " + std::to_string(depth) + ", shape " + std::to_string(int(shape)));

        for (int key = -1; key <= 2 * depth - 1; key += step)
          for (const bool dup : {false, true})
            {
              Node * root = make(), * s = nil, * g = nil;
              const size_t num = how_many(root, [key, dup] (const int k) { return dup ? k <= key : k < key; });
              const bool done = dup ? (split_key_dup_rec_xt(root, key, s, g), true) : split_key_rec_xt(root, key, s, g);
              if (not done)
                {
                  ASSERT_TRUE(key % 2 == 0) << "key " << key;
                  EXPECT_EQ(image(root), same) << "key " << key;
                  EXPECT_TRUE(check_rank_tree(root)) << "key " << key;
                  EXPECT_TRUE(s == nil and g == nil) << "written by a split that failed";
                  free_tree(root);
                  continue;
                }
              ASSERT_TRUE(dup or key % 2 != 0) << "key " << key;
              EXPECT_EQ(root, nil);
              EXPECT_EQ(image(s) + image(g), parts_of(make, num)) << "key " << key << (dup ? " dup" : "");
              EXPECT_TRUE(check_rank_tree(s) and check_rank_tree(g)) << "key " << key;
              free_tree(s);
              free_tree(g);
            }

        // the deepest key is in the tree, and the gaps beside it are not
        Node * root = make();
        Node p(deepest);
        EXPECT_EQ(insert_root_xt(root, &p), nil);
        EXPECT_EQ(insert_by_key_xt(root, &p), nil);
        EXPECT_EQ(KEY(search_or_insert_by_key_xt(root, &p)), deepest);
        EXPECT_EQ(remove_by_key_xt(root, deepest + 1), nil);
        EXPECT_EQ(image(root), same);
        EXPECT_TRUE(check_rank_tree(root));

        // a new node goes in with `above` nodes above it, and out
        for (const int above : {0, 1, depth / 2, depth - 1, depth})
          {
            Node q(deepest + 1);
            Aleph::less<int> less;
            int met = 0;
            const auto goes_above = [&met, above] (Node *) { return met++ == above; };
            EXPECT_EQ(search_or_insert_above_xt(root, &q, less, goes_above), &q);
            EXPECT_EQ(COUNT(root), size_t(depth) + 1) << "above " << above;
            EXPECT_TRUE(check_rank_tree(root)) << "above " << above;
            Node * r = root;
            for (int i = 0; i < above; ++i)
              r = KEY(&q) < KEY(r) ? LLINK(r) : RLINK(r);
            EXPECT_EQ(r, &q) << "above " << above;
            EXPECT_EQ(remove_by_key_xt(root, deepest + 1), &q);
            EXPECT_EQ(COUNT(root), size_t(depth)) << "above " << above;
            EXPECT_TRUE(check_rank_tree(root)) << "above " << above;
            free_tree(root);
            root = make();
          }
        free_tree(root);

        for (const int key : {deepest - 1, deepest, deepest + 1})
          for (const bool dup : {false, true})
            for (int k = 0; ; k += step) // it throws in the k-th comparison
              {
                root = make();
                Node * const mark = &p, * s = mark, * g = mark;
                Throwing_Less cmp{k};
                bool thrown = false;
                try
                  {
                    if (dup)
                      split_key_dup_rec_xt(root, key, s, g, cmp);
                    else
                      (void) split_key_rec_xt(root, key, s, g, cmp);
                  }
                catch (const std::domain_error &)
                  {
                    thrown = true;
                  }
                if (thrown)
                  {
                    ASSERT_EQ(image(root), same) << "key " << key << ", comparison " << k;
                    ASSERT_TRUE(check_rank_tree(root)) << "key " << key << ", comparison " << k;
                    ASSERT_TRUE(s == mark and g == mark) << "key " << key << ", comparison " << k;
                    free_tree(root);
                    continue;
                  }
                free_tree(root);
                if (s != mark)
                  free_tree(s);
                if (g != mark)
                  free_tree(g);
                break;
              }
      }
}
