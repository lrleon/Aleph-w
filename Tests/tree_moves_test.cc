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
 * @file tree_moves_test.cc
 * @brief The move of each binary search tree takes the nodes of the other
 * tree, which is left empty and usable, with its comparison.
 */

// A tree does not own its nodes: its user allocates them and frees them.
// So the move of a tree must take the very nodes of the other tree, leave
// it without them, and leave the two trees usable. Until 7.9.0 four trees
// (Avl_Tree, Avl_Tree_Rk, Splay_Tree and Splay_Tree_Rk) had no move: the
// compiler wrote a copy for them, which std::move() took, and the two
// trees were left with the same nodes; BinTree had none at all; and the
// move of the others built the key of each header node by default and
// moved the comparison out of the other tree.
//
// These tests move every tree, and the one of each whose nodes have a
// virtual destructor, with the three kinds of key that a header node
// tells apart (see bin_node_detail::header_from()):
//
// | Key | Its default construction | Its move |
// |---|---|---|
// | int | cannot throw | cannot throw |
// | Heavy | allocates, may throw | cannot throw |
// | Copied | allocates, may throw | is a copy: allocates, may throw |
//
// in each state of the tree that is moved from: empty, with nodes, and
// moved from already.

#include <gtest/gtest.h>

#include <iterator>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include <tpl_array.H>
#include <tpl_avl.H>
#include <tpl_avlRk.H>
#include <tpl_binNodeUtils.H>
#include <tpl_binTree.H>
#include <tpl_hRbTree.H>
#include <tpl_hRbTreeRk.H>
#include <tpl_rand_tree.H>
#include <tpl_rb_tree.H>
#include <tpl_rbRk.H>
#include <tpl_splay_tree.H>
#include <tpl_splay_treeRk.H>
#include <tpl_tdRbTree.H>
#include <tpl_tdRbTreeRk.H>
#include <tpl_treap.H>
#include <tpl_treapRk.H>

using namespace Aleph;

namespace
{
  // A key whose default construction allocates, and may throw, and whose
  // move, the one that the compiler writes, does not
  struct Heavy
  {
    int id = 0;
    std::string weight;

    Heavy() : weight(40, 'x') {}

    Heavy(const int i) : id(i), weight(40, 'y') {}

    friend bool operator < (const Heavy & a, const Heavy & b) noexcept { return a.id < b.id; }
  };

  // As Heavy, with a copy written by hand and no move, as a class of
  // before C++11: moving it copies it, which allocates and may throw
  struct Copied
  {
    int id = 0;
    std::string weight;

    Copied() : weight(40, 'x') {}

    Copied(const int i) : id(i), weight(40, 'y') {}

    Copied(const Copied & o) : id(o.id), weight(o.weight) {}

    Copied & operator = (const Copied & o)
    {
      id = o.id;
      weight = o.weight;
      return *this;
    }

    friend bool operator < (const Copied & a, const Copied & b) noexcept { return a.id < b.id; }
  };

  int id_of(const int key) noexcept { return key; }

  int id_of(const Heavy & key) noexcept { return key.id; }

  int id_of(const Copied & key) noexcept { return key.id; }

  // A comparison with state: it orders down when it says so. Two of them
  // are told apart, and a tree that kept one built by default would order
  // up
  template <typename Key>
  struct Flag_Less
  {
    bool descending = false;

    bool operator () (const Key & a, const Key & b) const noexcept
    {
      return descending ? b < a : a < b;
    }
  };

  // A comparison that tells whether it was moved from: one that is not
  // trivial, as one that keeps a std::function, is left without what it
  // had
  template <typename Key>
  struct Less_That_Tells_A_Move
  {
    bool moved_from = false;

    Less_That_Tells_A_Move() noexcept = default;

    Less_That_Tells_A_Move(const Less_That_Tells_A_Move &) noexcept = default;

    Less_That_Tells_A_Move(Less_That_Tells_A_Move && o) noexcept { o.moved_from = true; }

    Less_That_Tells_A_Move & operator = (const Less_That_Tells_A_Move &) noexcept = default;

    bool operator () (const Key & a, const Key & b) const noexcept { return a < b; }
  };

  // What the comparison below throws when its copy is asked to fail
  struct Copy_Failure : std::runtime_error
  {
    Copy_Failure() : std::runtime_error("the copy of the comparison failed") {}
  };

  bool copies_fail = false;

  // A comparison whose copy throws when the test asks it to
  template <typename Key>
  struct Less_Whose_Copy_Fails
  {
    Less_Whose_Copy_Fails() noexcept = default;

    Less_Whose_Copy_Fails(const Less_Whose_Copy_Fails &)
    {
      if (copies_fail)
        throw Copy_Failure();
    }

    Less_Whose_Copy_Fails & operator = (const Less_Whose_Copy_Fails &) noexcept = default;

    bool operator () (const Key & a, const Key & b) const noexcept { return a < b; }
  };

  // The keys of the tests, in an order of insertion that is not sorted
  constexpr int Ids[] = {50, 30, 80, 10, 40, 70, 90, 20, 60};
  constexpr size_t N = std::size(Ids);

  // The ids of the keys of the tree of root `root`, in order
  template <class Node>
  void ids_in_order(Node * root, Array<int> & ids)
  {
    if (root == Node::NullPtr)
      return;
    ids_in_order(LLINK(root), ids);
    ids.append(id_of(KEY(root)));
    ids_in_order(RLINK(root), ids);
  }

  template <class Tree>
  Array<int> ids_of(Tree & tree)
  {
    Array<int> ids;
    ids_in_order(tree.getRoot(), ids);
    return ids;
  }

  template <class Tree>
  size_t count_of(Tree & tree) { return ids_of(tree).size(); }

  // Inserts a node of its own of the key `id` and returns it. The tree
  // does not own it; a node that the tree does not take is freed here,
  // the test fails and the result is null
  template <class Tree>
  typename Tree::Node * insert_own(Tree & tree, const int id)
  {
    using Node = typename Tree::Node;
    using Key = typename Node::key_type;
    Node * p = new Node(Key(id));
    Node * q = tree.insert(p);
    if (q == nullptr)
      {
        delete p;
        ADD_FAILURE() << "the tree did not take " << id;
        return nullptr;
      }
    EXPECT_EQ(q, p) << "the tree took " << id << " and gave back another node";
    return p;
  }

  // Inserts a node of its own for each id from `first` to `last`, by
  // `step`, and returns how many
  template <class Tree>
  size_t insert_ids(Tree & tree, const int first, const int last, const int step = 1)
  {
    size_t n = 0;
    for (int id = first; id <= last; id += step, ++n)
      (void) insert_own(tree, id);
    return n;
  }

  // Takes every node out of the tree, through its own removal, and frees
  // it: the tree is left empty, and a tree that held a node that it should
  // not, or missed one, fails here or under a sanitizer
  template <class Tree>
  void free_nodes(Tree & tree)
  {
    using Key = typename Tree::Node::key_type;
    const Array<int> ids = ids_of(tree);
    for (size_t i = 0; i < ids.size(); ++i)
      {
        auto * p = tree.remove(Key(ids(i)));
        EXPECT_NE(p, nullptr) << "the tree does not find " << ids(i);
        delete p;
      }
    EXPECT_EQ(tree.getRoot(), Tree::Node::NullPtr);
  }

  // Frees, when it goes out of scope, the nodes that a tree holds then:
  // a fatal assertion that ends a test before the end frees them too
  template <class Tree>
  class Freeing_Nodes
  {
    Tree & tree;

  public:
    explicit Freeing_Nodes(Tree & t) noexcept : tree(t) {}

    ~Freeing_Nodes() { free_nodes(tree); }

    Freeing_Nodes(const Freeing_Nodes &) = delete;
    Freeing_Nodes & operator = (const Freeing_Nodes &) = delete;
  };

  template <class Tree>
  void expect_valid(Tree & tree, const char * which)
  {
    EXPECT_TRUE(tree.verify()) << which;
    if constexpr (requires { tree.size(); })
      EXPECT_EQ(tree.size(), count_of(tree)) << which << ": its count of nodes";
  }

  // A tree of the nine keys, and the node of each key
  template <class Tree>
  struct Filled
  {
    using Node = typename Tree::Node;

    Tree tree;
    Node * nodes[N];

    template <class... Args>
    explicit Filled(Args &&... args) : tree(std::forward<Args>(args)...)
    {
      for (size_t i = 0; i < N; ++i)
        nodes[i] = insert_own(tree, Ids[i]);
    }

    ~Filled() { free_nodes(tree); }

    Filled(const Filled &) = delete;
    Filled & operator = (const Filled &) = delete;
  };

  // Whether `tree` holds the nine nodes of `filled`, and no other
  template <class Tree>
  void expect_the_nodes_of(const Filled<Tree> & filled, Tree & tree, const char * which)
  {
    using Key = typename Tree::Node::key_type;
    EXPECT_EQ(count_of(tree), N) << which;
    for (size_t i = 0; i < N; ++i)
      EXPECT_EQ(tree.search(Key(Ids[i])), filled.nodes[i]) << which << ", key " << Ids[i];
    expect_valid(tree, which);
  }

  template <class Tree>
  void expect_empty(Tree & tree, const char * which)
  {
    using Key = typename Tree::Node::key_type;
    EXPECT_EQ(tree.getRoot(), Tree::Node::NullPtr) << which;
    EXPECT_EQ(tree.search(Key(Ids[0])), nullptr) << which;
    expect_valid(tree, which);
  }

  // A tree takes nodes, finds them, gives them back and is left empty
  template <class Tree>
  void expect_usable(Tree & tree, const char * which)
  {
    using Key = typename Tree::Node::key_type;
    const size_t before = count_of(tree);
    const size_t added = insert_ids(tree, 101, 119, 2);
    EXPECT_EQ(count_of(tree), before + added) << which;
    expect_valid(tree, which);
    for (int id = 101; id <= 119; id += 2)
      {
        auto * p = tree.remove(Key(id));
        ASSERT_NE(p, nullptr) << which << ", key " << id;
        EXPECT_EQ(id_of(KEY(p)), id) << which;
        delete p;
      }
    EXPECT_EQ(count_of(tree), before) << which;
    expect_valid(tree, which);
  }

  // The checks of a tree template with each of the three kinds of key
  template <template <typename, class> class T>
  struct Of
  {
    template <typename Key, class Compare = Aleph::less<Key>>
    using Tree = T<Key, Compare>;
  };

  template <class Kind>
  class Tree_Move : public ::testing::Test {};

  using Tree_Kinds = ::testing::Types<
    Of<BinTree>, Of<BinTreeVtl>, Of<Avl_Tree>, Of<Avl_Tree_Vtl>,
    Of<Avl_Tree_Rk>, Of<Avl_Tree_Rk_Vtl>, Of<Rb_Tree>, Of<Rb_Tree_Vtl>,
    Of<Rb_Tree_Rk>, Of<Rb_Tree_Rk_Vtl>, Of<HtdRbTree>, Of<HtdRbTreeVtl>,
    Of<HtdRbTreeRk>, Of<HtdRbTreeRkVtl>, Of<TdRbTree>, Of<TdRbTreeVtl>,
    Of<TdRbTreeRk>, Of<TdRbTreeRkVtl>, Of<Splay_Tree>, Of<Splay_Tree_Vtl>,
    Of<Splay_Tree_Rk>, Of<Splay_Tree_Rk_Vtl>, Of<Treap>, Of<Treap_Vtl>,
    Of<Treap_Rk>, Of<Treap_Rk_Vtl>, Of<Rand_Tree>, Of<Rand_Tree_Vtl>>;
  TYPED_TEST_SUITE(Tree_Move, Tree_Kinds);

  // The move of a tree with nodes: the new tree holds those very nodes,
  // the other one is empty, and both take and give nodes
  template <class Tree>
  void check_the_move_of_a_tree_with_nodes()
  {
    Filled<Tree> filled;
    Tree taken(std::move(filled.tree));
    const Freeing_Nodes<Tree> freeing_taken(taken);
    expect_the_nodes_of(filled, taken, "the tree that took the nodes");
    expect_empty(filled.tree, "the tree that was moved from");
    expect_usable(filled.tree, "the tree that was moved from");
    expect_usable(taken, "the tree that took the nodes");
    expect_the_nodes_of(filled, taken, "the tree that took the nodes, after its use");
  }

  // The move of an empty tree, and of one that was moved from, whose
  // header nodes may hold keys that were moved from
  template <class Tree>
  void check_the_move_of_a_tree_without_nodes()
  {
    Tree empty;
    const Freeing_Nodes<Tree> freeing_empty(empty);
    Tree from_empty(std::move(empty));
    const Freeing_Nodes<Tree> freeing_from_empty(from_empty);
    expect_empty(empty, "the empty tree that was moved from");
    expect_empty(from_empty, "the tree built from an empty one");
    expect_usable(empty, "the empty tree that was moved from");
    expect_usable(from_empty, "the tree built from an empty one");

    Filled<Tree> filled;
    Tree taken(std::move(filled.tree));
    const Freeing_Nodes<Tree> freeing_taken(taken);
    Tree from_moved(std::move(filled.tree)); // moved from already
    const Freeing_Nodes<Tree> freeing_from_moved(from_moved);
    expect_empty(filled.tree, "the tree that was moved from twice");
    expect_empty(from_moved, "the tree built from one that was moved from");
    expect_usable(filled.tree, "the tree that was moved from twice");
    expect_usable(from_moved, "the tree built from one that was moved from");

    Tree last(std::move(taken)); // and the nodes go on, to a third tree
    const Freeing_Nodes<Tree> freeing_last(last);
    expect_empty(taken, "the second tree");
    expect_the_nodes_of(filled, last, "the third tree");
    expect_usable(taken, "the second tree");
  }
} // namespace

TYPED_TEST(Tree_Move, TakesTheNodesAndLeavesTheOtherTreeEmptyAndUsable)
{
  check_the_move_of_a_tree_with_nodes<typename TypeParam::template Tree<int>>();
  check_the_move_of_a_tree_with_nodes<typename TypeParam::template Tree<Heavy>>();
  check_the_move_of_a_tree_with_nodes<typename TypeParam::template Tree<Copied>>();
}

TYPED_TEST(Tree_Move, OfAnEmptyTreeAndOfOneThatWasMovedFrom)
{
  check_the_move_of_a_tree_without_nodes<typename TypeParam::template Tree<int>>();
  check_the_move_of_a_tree_without_nodes<typename TypeParam::template Tree<Heavy>>();
  check_the_move_of_a_tree_without_nodes<typename TypeParam::template Tree<Copied>>();
}

// The tree that is moved from keeps its comparison, which the other one
// copies: both go on ordering as the tree did. It kept one that was moved
// from, or one built by default
TYPED_TEST(Tree_Move, BothTreesKeepTheComparison)
{
  using Less = Flag_Less<int>;
  using Tree = typename TypeParam::template Tree<int, Less>;
  Filled<Tree> filled(Less{true});
  Tree taken(std::move(filled.tree));
  const Freeing_Nodes<Tree> freeing_taken(taken);
  EXPECT_TRUE(taken.get_compare().descending);
  EXPECT_TRUE(filled.tree.get_compare().descending);
  expect_the_nodes_of(filled, taken, "the tree that took the nodes");

  // both order down: the root of a tree of two nodes that are inserted in
  // this order has the greater one at its left only if it orders down
  (void) insert_ids(filled.tree, 1, 2);
  Array<int> ids = ids_of(filled.tree);
  ASSERT_EQ(ids.size(), 2u);
  EXPECT_EQ(ids(0), 2);
  EXPECT_EQ(ids(1), 1);
  expect_valid(filled.tree, "the tree that was moved from");

  ids = ids_of(taken);
  ASSERT_EQ(ids.size(), N);
  for (size_t i = 1; i < N; ++i)
    EXPECT_GT(ids(i - 1), ids(i));
}

// The comparison of the tree that is moved from is copied, and not moved:
// one whose move leaves it without what it had is whole after the move of
// its tree
TYPED_TEST(Tree_Move, TheComparisonOfTheOtherTreeIsNotMovedFrom)
{
  using Tree = typename TypeParam::template Tree<int, Less_That_Tells_A_Move<int>>;
  Filled<Tree> filled;
  ASSERT_FALSE(filled.tree.get_compare().moved_from);
  Tree taken(std::move(filled.tree));
  const Freeing_Nodes<Tree> freeing_taken(taken);
  EXPECT_FALSE(filled.tree.get_compare().moved_from);
  EXPECT_FALSE(taken.get_compare().moved_from);
  expect_the_nodes_of(filled, taken, "the tree that took the nodes");
}

// A copy of the comparison that throws leaves the tree that was to be
// moved from with its nodes, in order, and usable
TYPED_TEST(Tree_Move, ACopyOfTheComparisonThatThrowsLeavesTheOtherTreeAsItWas)
{
  using Tree = typename TypeParam::template Tree<Heavy, Less_Whose_Copy_Fails<Heavy>>;
  ASSERT_FALSE(std::is_nothrow_move_constructible_v<Tree>);
  Filled<Tree> filled;
  copies_fail = true;
  EXPECT_THROW(Tree taken(std::move(filled.tree)), Copy_Failure);
  copies_fail = false;
  expect_the_nodes_of(filled, filled.tree, "the tree whose move threw");
  expect_usable(filled.tree, "the tree whose move threw");

  Tree taken(std::move(filled.tree)); // and it moves once the copy does not throw
  const Freeing_Nodes<Tree> freeing_taken(taken);
  expect_the_nodes_of(filled, taken, "the tree that took the nodes");
  expect_empty(filled.tree, "the tree that was moved from");
}

// The trees that count their nodes, or that select them by their
// position, do so after a move: the counts are in the nodes, and the one
// of the tree goes with them
TYPED_TEST(Tree_Move, TheCountsOfTheNodesGoWithThem)
{
  using Tree = typename TypeParam::template Tree<int>;
  Filled<Tree> filled;
  Tree taken(std::move(filled.tree));
  const Freeing_Nodes<Tree> freeing_taken(taken);
  if constexpr (requires (Tree & t) { t.size(); })
    {
      EXPECT_EQ(taken.size(), N);
      EXPECT_EQ(filled.tree.size(), 0u);
    }
  if constexpr (requires (Tree & t) { t.select(size_t{0}); })
    {
      const Array<int> ids = ids_of(taken);
      for (size_t i = 0; i < ids.size(); ++i)
        EXPECT_EQ(KEY(taken.select(i)), ids(i)) << "position " << i;
    }
}

// The tree without header nodes had the assignments that the compiler
// wrote, which copied its root. Its move assignment exchanges the two
// trees, as its swap, since a tree does not own the nodes that it would
// drop
TEST(Tree_Move_Assignment, OfTheRankedSplayTreeExchangesTheTrees)
{
  using Tree = Splay_Tree_Rk<int>;
  static_assert(std::is_nothrow_move_assignable_v<Tree>);
  static_assert(not std::is_copy_assignable_v<Tree>);
  Filled<Tree> filled;
  Tree other;
  const Freeing_Nodes<Tree> freeing_other(other);
  (void) insert_ids(other, 1, 3);
  other = std::move(filled.tree);
  expect_the_nodes_of(filled, other, "the tree that was assigned");
  const Array<int> ids = ids_of(filled.tree);
  ASSERT_EQ(ids.size(), 3u);
  EXPECT_EQ(ids(0), 1);
  EXPECT_EQ(ids(2), 3);
  expect_usable(filled.tree, "the tree that was moved from");
}

namespace
{
  // A comparison whose only copy is from one that is not const: that from a
  // const one is deleted, as some functors of the user do, and it has a move
  // of its own, which leaves the one moved from ordering up. A tree is built
  // with it, by default or from it, and a tree that takes the nodes of
  // another copies it from the one that is not const: the other tree keeps
  // its order. Copied from a const one, the move did not compile; moved, the
  // other tree would order up
  struct Less_Copied_From_Non_Const
  {
    bool descending = false;

    Less_Copied_From_Non_Const() noexcept = default;

    Less_Copied_From_Non_Const(Less_Copied_From_Non_Const & o) noexcept
      : descending(o.descending) {}

    Less_Copied_From_Non_Const(const Less_Copied_From_Non_Const &) = delete;

    Less_Copied_From_Non_Const(Less_Copied_From_Non_Const && o) noexcept
      : descending(std::exchange(o.descending, false)) {}

    Less_Copied_From_Non_Const & operator = (Less_Copied_From_Non_Const && o) noexcept
    {
      descending = std::exchange(o.descending, false);
      return *this;
    }

    bool operator () (const int a, const int b) const noexcept
    {
      return descending ? b < a : a < b;
    }
  };

  // A comparison that is only moved: a tree that is built by default
  // builds it, and a tree that takes the nodes of another moves it, so
  // that the other tree keeps one that was moved from, which orders up
  struct Less_Only_Moved
  {
    bool descending = false;

    Less_Only_Moved() noexcept = default;

    Less_Only_Moved(Less_Only_Moved && o) noexcept : descending(std::exchange(o.descending, false)) {}

    Less_Only_Moved & operator = (Less_Only_Moved && o) noexcept
    {
      descending = std::exchange(o.descending, false);
      return *this;
    }

    bool operator () (const int a, const int b) const noexcept
    {
      return descending ? b < a : a < b;
    }
  };

  // Moves a tree that orders down, with the comparison Less, and checks
  // the order of the two trees after the move: the one that took the nodes
  // orders down, and the other one orders as `the_other_orders_down` says
  template <class Tree>
  void check_the_move_with_a_comparison_that_is_not_copied_from_const(const bool the_other_orders_down)
  {
    using Node = typename Tree::Node;
    Tree tree;
    const Freeing_Nodes<Tree> freeing_tree(tree);
    tree.get_compare().descending = true;
    for (const int id : Ids)
      ASSERT_NE(insert_own(tree, id), nullptr);

    Tree taken(std::move(tree));
    const Freeing_Nodes<Tree> freeing_taken(taken);
    EXPECT_TRUE(taken.get_compare().descending);
    EXPECT_EQ(tree.get_compare().descending, the_other_orders_down);
    EXPECT_EQ(tree.getRoot(), Node::NullPtr);
    Array<int> ids = ids_of(taken);
    ASSERT_EQ(ids.size(), N);
    for (size_t i = 1; i < N; ++i)
      EXPECT_GT(ids(i - 1), ids(i));
    EXPECT_TRUE(taken.verify());

    // the other tree takes nodes again, in its order
    (void) insert_ids(tree, 1, 2);
    ids = ids_of(tree);
    ASSERT_EQ(ids.size(), 2u);
    EXPECT_EQ(ids(0), the_other_orders_down ? 2 : 1);
    EXPECT_TRUE(tree.verify());
  }
} // namespace

// The trees that can be built with a comparison copied only from one that
// is not const: Splay_Tree, Splay_Tree_Rk, Treap and Rand_Tree cannot, nor
// can TdRbTree and TdRbTreeRk from a comparison
TEST(Tree_Move_Comparison, CopiedFromOneThatIsNotConst)
{
  using Less = Less_Copied_From_Non_Const;
  static_assert(not std::is_copy_constructible_v<Less>);
  static_assert(std::is_constructible_v<Less, Less &>);
  static_assert(std::is_nothrow_move_constructible_v<Avl_Tree<int, Less>>);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<BinTree<int, Less>>(true);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<Avl_Tree<int, Less>>(true);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<Avl_Tree_Rk<int, Less>>(true);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<Rb_Tree<int, Less>>(true);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<Rb_Tree_Rk<int, Less>>(true);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<HtdRbTree<int, Less>>(true);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<HtdRbTreeRk<int, Less>>(true);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<TdRbTree<int, Less>>(true);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<TdRbTreeRk<int, Less>>(true);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<Treap_Rk<int, Less>>(true);
}

// The trees that can be built with a comparison that is only moved: those
// whose default constructor builds it in place
TEST(Tree_Move_Comparison, OnlyMoved)
{
  using Less = Less_Only_Moved;
  static_assert(not std::is_constructible_v<Less, Less &>);
  static_assert(std::is_nothrow_move_constructible_v<TdRbTree<int, Less>>);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<TdRbTree<int, Less>>(false);
  check_the_move_with_a_comparison_that_is_not_copied_from_const<TdRbTreeRk<int, Less>>(false);
}

namespace
{
  // What a node of the user may be: a get_key() that may throw, a default
  // construction that may throw, and a construction from a key that cannot
  struct Node_Whose_Key_May_Throw
  {
    int key = 0;

    Node_Whose_Key_May_Throw() {}

    explicit Node_Whose_Key_May_Throw(int && k) noexcept : key(k) {}

    int & get_key() { return key; }
  };
} // namespace

// header_from() takes the key of the other header node only when reading it
// and building a node from it cannot throw: with a get_key() that may
// throw, it builds the node by default, and its noexcept says that it may
// throw, instead of ending the program inside it
TEST(Tree_Move_Header, TheKeyOfTheOtherHeaderIsTakenOnlyWhenNothingThrows)
{
  using Node = Node_Whose_Key_May_Throw;
  static_assert(not bin_node_detail::nothrow_from_key_of_v<Node>);
  static_assert(not bin_node_detail::nothrow_header_from_v<Node>);
  static_assert(not noexcept(bin_node_detail::header_from(std::declval<Node &>())));

  Node other;
  other.key = 7;
  const Node header = bin_node_detail::header_from(other);
  EXPECT_EQ(header.key, 0) << "the key of the other header node was taken";
  EXPECT_EQ(other.key, 7);

  // and with the nodes of the library, which read their key without
  // throwing, it takes it when building one by default may throw
  static_assert(bin_node_detail::nothrow_from_key_of_v<AvlNode<std::string>>);
  static_assert(bin_node_detail::nothrow_header_from_v<AvlNode<std::string>>);
}
