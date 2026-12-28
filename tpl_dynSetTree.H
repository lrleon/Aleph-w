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


/** @file tpl_dynSetTree.H
 *  @brief Dynamic set implementations based on balanced binary search trees.
 *
 *  This file provides `DynSetTree`, a generic dynamic set backed by various
 *  balanced BST implementations (AVL, Treap, Red-Black, Splay, etc.). It offers
 *  logarithmic-time insertion, deletion, and search operations with support
 *  for ranked operations and functional programming patterns.
 *
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 *  @ingroup Sets
 */

# ifndef TPL_DYNSETTREE_H
# define TPL_DYNSETTREE_H

# include <cassert>
# include <concepts>
# include <cstddef>
# include <typeinfo>
# include <type_traits>
# include <utility>
# include <algorithm>
# include <memory>
# include <stdexcept>
# include <ah-errors.H>
# include <ah-args-ctor.H>
# include <ahIterator.H>
# include <ah-zip.H>
# include <ah-arena.H>
# include <tpl_binNodeUtils.H>
# include <tpl_binNodeXt.H>
# include <tpl_binTree.H>
# include <tpl_treap.H>
# include <tpl_treapRk.H>
# include <tpl_avl.H>
# include <tpl_avlRk.H>
# include <tpl_rand_tree.H>
# include <tpl_rb_tree.H>
# include <tpl_rbRk.H>
# include <tpl_tdRbTree.H>
# include <tpl_tdRbTreeRk.H>
# include <tpl_hRbTree.H>
# include <tpl_hRbTreeRk.H>
# include <tpl_splay_tree.H>
# include <tpl_splay_treeRk.H>
# include <ah-concepts.H>

using namespace Aleph;

namespace Aleph
{
  template <typename Node>
  class AbstractTreeNodeAllocator
  {
  public:
    AbstractTreeNodeAllocator() = default;

    virtual Node * alloc_lval(const typename Node::key_type & key) = 0;

    virtual Node * alloc_rval(typename Node::key_type && key) = 0;

    virtual void unalloc(Node *) = 0;

    virtual ~AbstractTreeNodeAllocator() = default;
  };

  template <typename Node>
  class DftTreeNodeAllocator : public AbstractTreeNodeAllocator<Node>
  {
  public:
    Node * alloc_lval(const typename Node::key_type & key) override
    {
      return new Node(key);
    }

    Node * alloc_rval(typename Node::key_type && key) override
    {
      return new Node(std::forward<typename Node::key_type>(key));
    }

    void unalloc(Node *p) override
    {
      delete p;
    }

    ~DftTreeNodeAllocator() override = default;
  };

  /** @brief Allocator of the nodes of a tree in an arena.

      The arena only takes back the last block that it gave. As every node
      has the same size, the allocator keeps the other released nodes in a
      list and gives them again before it takes more of the arena.

      A set may give its nodes to another one, with join() or a split. From
      then on its arena is pinned: those nodes live in it, so it is never
      reset. And a node of another arena is destroyed, but its room is
      never reused.

      @tparam Node the type of the nodes.
      @note The arena lasts as long as its set: a set that receives nodes
      from a set with an arena must be destroyed before it.
  */
  template <typename Node>
  struct ArenaTreeAllocator : public AbstractTreeNodeAllocator<Node>
  {
    AhArenaAllocator arena; ///< The memory of the nodes

    /// Build an arena of `sz` bytes
    ArenaTreeAllocator(const size_t & sz = 1024 * 1024)
      : arena(sz)
    {
      // empty
    }

    /// Build an arena on the `sz` bytes at `base_addr`, owned by the caller
    ArenaTreeAllocator(const char *base_addr, const size_t & sz)
      : arena(base_addr, sz)
    {
      // empty
    }

    /// Build a node with a copy of `key`; throw bad_alloc if it does not fit
    Node * alloc_lval(const typename Node::key_type & key) override
    {
      return build(key);
    }

    /// Build a node with `key` moved into it; throw bad_alloc if it does not fit
    Node * alloc_rval(typename Node::key_type && key) override
    {
      return build(std::forward<typename Node::key_type>(key));
    }

    /// Destroy the node `p` and keep its room, if it is of this arena
    void unalloc(Node *p) override
    {
      const bool own = arena.contains(p);
      p->~Node();
      if (own)
        give_back(p);
    }

    /// Note that some node of this arena is now in another set
    void pin() noexcept { pinned = true; }

    /// Return `true` if some node of this arena was given to another set
    [[nodiscard]] bool is_pinned() const noexcept { return pinned; }

    /** @brief Make the whole arena available again.
        @note Only for an arena that is not pinned and whose nodes are all
        destroyed, or have their keys destroyed.
    */
    void reset() noexcept
    {
      assert(not pinned);
      free_slots = nullptr;
      arena.reset();
    }

    /// Return the bytes taken from the arena, released nodes included
    [[nodiscard]] size_t allocated_size() const noexcept
    {
      return arena.allocated_size();
    }

    /// Return the bytes of the arena that were never taken
    [[nodiscard]] size_t available_size() const noexcept
    {
      return arena.available_size();
    }

    ~ArenaTreeAllocator() = default;

  private:
    /// The room of a released node, in the list of those to give again
    struct Free_Slot
    {
      Free_Slot * next; ///< The following free room
    };

    Free_Slot * free_slots = nullptr; ///< The released rooms
    bool pinned = false; ///< Whether some node was given to another set

    /// Return the room of a node, or nullptr if the arena has none left
    void * take() noexcept
    {
      if (free_slots == nullptr)
        return arena.alloc_aligned(sizeof(Node), alignof(Node));

      Free_Slot * slot = free_slots;
      free_slots = slot->next;
      return slot;
    }

    /// Release a room: the arena takes back its last block, the list any other
    void give_back(void * p) noexcept
    {
      static_assert(sizeof(Node) >= sizeof(Free_Slot) and
                    alignof(Node) >= alignof(Free_Slot));

      const size_t before = arena.allocated_size();
      arena.dealloc(p, sizeof(Node));
      if (arena.allocated_size() == before)
        free_slots = ::new (p) Free_Slot{free_slots};
    }

    /// Build a node of `key` in a free room; throw bad_alloc if there is none
    template <class K>
    Node * build(K && key)
    {
      void * room = take();
      ah_bad_alloc_if(room == nullptr);
      try
        {
          return ::new (room) Node(std::forward<K>(key));
        }
      catch (...)
        {
          give_back(room);
          throw;
        }
    }
  };

  template <typename Container, typename T>
  struct CmpContainer
  {
    bool operator ()(const Container & c1, const Container & c2) const
    {
      return std::lexicographical_compare(c1.begin(), c1.end(), c2.begin(), c2.end(),
                                          [](const T & item1, const T & item2)
                                            {
                                              return item1 < item2;
                                            });
    }
  };

  /** @brief Dynamic set backed by balanced binary search trees with automatic memory management.

      DynSetTree<Key, Tree, Compare> is a high-level dynamic set container that uses
      any of several balanced BST implementations (AVL, Red-Black, Treap, Splay, etc.)
      to maintain a sorted collection of unique keys.

      Unlike the low-level tree classes (e.g., Avl_Tree, Rb_Tree), DynSetTree
      automatically manages node memory, provides rich functional operations
      (map, filter, fold), and offers an STL-compatible interface.

      @tparam Key The type of keys stored in the set.
      @tparam Tree The underlying tree implementation template (default: Avl_Tree).
                   Can be Avl_Tree, Rb_Tree, Treap, TreapRk, Splay_Tree, Rand_Tree.
      @tparam Compare Comparison functor for ordering keys (default: Aleph::less<Key>).

      @par Complexity (depends on Tree type):
      - Search: O(log n) average/worst (AVL, RB); O(log n) amortized (Splay); O(log n) expected (Treap, Rand)
      - Insert: O(log n) with same characteristics as search
      - Delete: O(log n) with same characteristics as search
      - size(): O(1) - maintained by counter
      - Ranked operations (if Tree supports them, e.g., TreapRk, Avl_Tree_Rk): O(log n)

      @par Supported Tree Types:
      - Avl_Tree: Strictest balance, O(log n) worst-case, more rotations
      - Rb_Tree: Relaxed balance, O(log n) worst-case, fewer rotations
      - Treap: Randomized, O(log n) expected, simple implementation
      - TreapRk: Treap with rank (indexed access), O(log n) expected
      - Splay_Tree: Self-adjusting, O(log n) amortized, cache-friendly
      - Rand_Tree: Randomized tree, O(log n) expected
      - BinTree: Unbalanced (for testing/comparison, not recommended)

      @par Key Features:
      - Automatic node memory management (RAII)
      - STL-compatible iterators and interface
      - Rich functional operations (map, filter, fold, zip, etc.)
      - Support for ranked operations (if underlying tree supports them)
      - Duplicate handling variants (insert vs insert_dup)
      - Split/join operations
      - Set operations (union, intersection, difference)

      @par Example:
      @code
      // AVL-backed set (default)
      DynSetTree<int> avl_set = {5, 2, 8, 1, 9};

      // Red-Black backed set
      DynSetTree<int, Rb_Tree> rb_set;
      rb_set.insert(42);
      rb_set.insert(17);

      // Treap with rank (supports indexed access)
      DynSetTree<std::string, TreapRk> ranked_set;
      ranked_set.insert("apple");
      ranked_set.insert("banana");
      ranked_set.insert("cherry");
      auto second = ranked_set.select(1); // Get element at index 1

      // Functional operations
      auto doubled = avl_set.maps<int>([](int x) { return x * 2; });
      int sum = avl_set.foldl(0, [](int acc, int x) { return acc + x; });

      // STL compatibility
      for (const auto& key : avl_set)
        std::cout << key << " ";
      @endcode

      @par Ranked Operations:
      If the underlying tree supports rank (TreapRk, Avl_Tree_Rk, etc.),
      additional operations become available:
      - select(i): Get the i-th smallest element, O(log n)
      - position(key): Get the rank/position of a key, O(log n)
      - remove_pos(i): Remove element at position i, O(log n)

      @note Keys must be unique. For duplicate support, use insert_dup().
      @note The tree is automatically balanced according to the Tree policy.
      @note Memory is automatically managed - nodes are freed on destruction.

      @see Avl_Tree Low-level AVL tree (manual memory management).
      @see Rb_Tree Low-level Red-Black tree (manual memory management).
      @see TreapRk Low-level Treap with rank (manual memory management).
      @see FunctionalMethods Inherited functional operations.
      @ingroup Trees
  */
  template <typename Key,
            template <typename, class> class Tree = Avl_Tree,
            class Compare = Aleph::less<Key>>
    requires StrictWeakOrder<Compare, Key> &&
             BSTPolicy<Tree<Key, Compare>, Key>
  class DynSetTree
      : public LocateFunctions<DynSetTree<Key, Tree, Compare>, Key>,
        public FunctionalMethods<DynSetTree<Key, Tree, Compare>, Key>,
        public GenericKeys<DynSetTree<Key, Tree, Compare>, Key>,
        public EqualSortedMethod<DynSetTree<Key, Tree, Compare>>,
        public StlAlephIterator<DynSetTree<Key, Tree, Compare>>
  {
  public:
    /// Type of binary node used by the binary search tree
    /// internal.
    using Node = typename Tree<Key, Compare>::Node;

    using Tree_Type = Tree<Key, Compare>;

  private:
    template <typename T>
    struct Has_Range_Methods
    {
      // The const forms cover RB, AVL, etc.; the non-const ones cover the
      // splay tree, whose lookups restructure the tree.
      static constexpr bool has_select =
          requires(const T & t) { t.select(std::declval<size_t>()); } or
          requires(T & t) { t.select(std::declval<size_t>()); };
      static constexpr bool has_remove_pos =
          requires(T & t) { t.remove_pos(std::declval<size_t>()); };
      static constexpr bool has_split_pos =
          requires(T & t, T & l, T & r) { t.split_pos(std::declval<size_t>(), l, r); };
      static constexpr bool has_position =
          requires(const T & t, const Key & k) { t.position(k); } or
          requires(T & t, const Key & k) { t.position(k); };
      static constexpr bool has_find_position =
          requires(const T & t, const Key & k) { t.find_position(k); } or
          requires(T & t, const Key & k) { t.find_position(k); };
    };

    // call_select(), call_position() and call_find_position() take the
    // tree as `T &`, since the member `tree` is `mutable`, and are chosen
    // by their last argument, `0`: the overload with `int` calls the const
    // member of the tree (RB, AVL, etc.), and is the first choice; the one
    // with `unsigned`, the member that is not const (the splay tree, whose
    // lookups restructure it); the one with `...` throws.

    /// Calls the const `select()` of the tree.
    template <typename T>
    static auto call_select(T & t, const size_t i, int)
      -> decltype(std::as_const(t).select(i))
    {
      return std::as_const(t).select(i);
    }

    /// Calls the `select()` of the tree that is not const (the splay tree).
    template <typename T>
    static auto call_select(T & t, const size_t i, unsigned)
      -> decltype(t.select(i))
    {
      return t.select(i);
    }

    // call_select for non-const trees (Splay - mutates on access)
    template <typename T>
    static auto call_select_nc(T & t, const size_t i, int)
      -> decltype(t.select(i))
    {
      return t.select(i);
    }

    /// Throws `std::domain_error`: the tree has no `select()`.
    template <typename T>
    static Node * call_select(T &, const size_t, ...)
    {
      ah_domain_error() << "select is not supported by underlying tree";
      return nullptr;
    }

    template <typename T>
    static Node * call_select_nc(T &, const size_t, ...)
    {
      ah_domain_error() << "select is not supported by underlying tree";
      return nullptr;
    }

    template <typename T>
    static auto call_remove_pos(T & t, const size_t i, int)
      -> decltype(t.remove_pos(i))
    {
      return t.remove_pos(i);
    }

    template <typename T>
    static Node * call_remove_pos(T &, const size_t, ...)
    {
      ah_domain_error() << "remove_pos is not supported by underlying tree";
      return nullptr;
    }

    template <typename T>
    static auto call_split_pos(T & t, const size_t pos, T & l, T & r, int)
      -> decltype(t.split_pos(pos, l, r), void())
    {
      t.split_pos(pos, l, r);
    }

    template <typename T>
    static void call_split_pos(T &, const size_t, T &, T &, ...)
    {
      ah_domain_error() << "split_pos is not supported by underlying tree";
    }

    /// Calls the const `position()` of the tree.
    template <typename T>
    static auto call_position(T & t, const Key & key, int)
      -> decltype(std::as_const(t).position(key))
    {
      return std::as_const(t).position(key);
    }

    /// Calls the `position()` of the tree that is not const (the splay
    /// tree).
    template <typename T>
    static auto call_position(T & t, const Key & key, unsigned)
      -> decltype(t.position(key))
    {
      return t.position(key);
    }

    /// Throws `std::domain_error`: the tree has no `position()`.
    template <typename T>
    static std::pair<std::ptrdiff_t, Node *> call_position(T &, const Key &, ...)
    {
      ah_domain_error() << "position is not supported by underlying tree";
      return std::pair<std::ptrdiff_t, Node *>(0, nullptr);
    }

    /// Calls the const `find_position()` of the tree.
    template <typename T>
    static auto call_find_position(T & t, const Key & key, int)
      -> decltype(std::as_const(t).find_position(key))
    {
      return std::as_const(t).find_position(key);
    }

    /// Calls the `find_position()` of the tree that is not const (the
    /// splay tree).
    template <typename T>
    static auto call_find_position(T & t, const Key & key, unsigned)
      -> decltype(t.find_position(key))
    {
      return t.find_position(key);
    }

    /// Throws `std::domain_error`: the tree has no `find_position()`.
    template <typename T>
    static std::pair<std::ptrdiff_t, Node *> call_find_position(T &, const Key &, ...)
    {
      ah_domain_error() << "find_position is not supported by underlying tree";
      return std::pair<std::ptrdiff_t, Node *>(0, nullptr);
    }

    static constexpr size_t dim = 13;

    mutable Tree<Key, Compare> tree;
    size_t num_nodes;
    std::unique_ptr<ArenaTreeAllocator<Node>> arena_allocator;

    Node * alloc_node(const Key & key)
    {
      if (arena_allocator)
        return arena_allocator->alloc_lval(key);
      return new Node(key);
    }

    Node * alloc_node(Key && key)
    {
      if (arena_allocator)
        return arena_allocator->alloc_rval(std::forward<Key>(key));
      return new Node(std::forward<Key>(key));
    }

    void free_node(Node *p)
    {
      if (arena_allocator)
        arena_allocator->unalloc(p);
      else
        delete p;
    }

    /// The number of nodes of `t`: the counter of its root, in constant time,
    /// if its nodes have one. Otherwise it goes through the whole tree.
    [[nodiscard]] static size_t count_nodes(Tree_Type & t) noexcept
    {
      if constexpr (RankedBinNodeLike<Node>)
        return COUNT(t.getRoot());
      else
        return compute_cardinality_rec(t.getRoot());
    }

    /** Sets the sizes of the two parts of a split of `total` nodes.

        Without counters, only the nodes of `l` are counted: `r` has the others.
        But if the parts had nodes before the split, what is left of them
        depends on the tree, and both are counted; and so they are if they
        are the same set, which holds then what the tree left in it.
    */
    static void size_the_parts(DynSetTree & l, DynSetTree & r, const size_t total) noexcept
    {
      const bool were_empty = &l != &r and l.num_nodes == 0 and r.num_nodes == 0;
      l.num_nodes = count_nodes(l.tree);
      r.num_nodes = were_empty ? total - l.num_nodes : count_nodes(r.tree);
      assert(r.num_nodes == compute_cardinality_rec(r.tree.getRoot()));
    }

    /// Pin the arena, if any: nodes of this set are going to another one
    void pin_arena() noexcept
    {
      if (arena_allocator)
        arena_allocator->pin();
    }

    // A copy of the key of p, a node that left the tree, which it frees.
    // The node leaves the set even if the copy throws: freed, so that it
    // does not leak, and not counted, so that size() stays that of the tree
    Key release(Node *p)
    {
      struct Release
      {
        DynSetTree * set;
        Node * node;

        ~Release()
        {
          set->free_node(node);
          --set->num_nodes;
        }
      } release_p{this, p};

      return p->get_key();
    }

  public:
    typedef DynSetTree Set_Type;

    typedef Key Item_Type;

    typedef Key Key_Type;

    /** Exchange all elements of this set with dset
        in constant time (and extremely fast).

        @param[in] dset the set to exchange with this
    */
    void swap(DynSetTree & dset)
      noexcept(noexcept(tree.swap(dset.tree)) and
               noexcept(std::swap(num_nodes, dset.num_nodes)) and
               noexcept(std::swap(arena_allocator, dset.arena_allocator)))
    {
      tree.swap(dset.tree);
      std::swap(num_nodes, dset.num_nodes);
      std::swap(arena_allocator, dset.arena_allocator);
    }

  private:
    /** @brief Whether building an empty tree with a comparison built by
     *         default throws nothing.
     *
     *  The header nodes of the tree hold a key built by default, and it
     *  copies the comparison. A randomized tree allocates nothing: its
     *  generator of random numbers is inside it.
     */
    static constexpr bool nothrow_empty_tree =
      std::is_nothrow_default_constructible_v<Compare> and
      std::is_nothrow_constructible_v<Tree<Key, Compare>, Compare>;

  public:
    /** @brief Builds an empty set, with a comparison criteria built by
     *         default.
     *
     *  It is a constructor apart from the one that takes the comparison,
     *  and it builds the comparison itself, instead of leaving it to a
     *  default argument: GCC and Clang do not count a default argument in
     *  the `noexcept` of an implicit default constructor, as that of a
     *  class that inherits the constructors of this one, or that of a
     *  tree that inherits its own, and what the construction of the
     *  comparison threw would end the program there.
     *
     *  @throw what the default construction of the comparison throws, or
     *         what building the tree throws: the default construction of
     *         the key of its header nodes or the copy of the comparison.
     *         The constructor is noexcept exactly when none of them may
     *         throw.
     */
    DynSetTree() noexcept(nothrow_empty_tree)
      : tree(Compare()), num_nodes(0)
    {
      // empty
    }

    /** @brief Builds an empty set with the comparison criteria `cmp`.
     *  @param[in] cmp the comparison criteria, which the tree copies.
     *  @throw what building the tree throws: the default construction of
     *         the key of its header nodes or the copy of `cmp`. The
     *         constructor is noexcept exactly when none of them may throw.
     */
    DynSetTree(const Compare & cmp)
      noexcept(std::is_nothrow_constructible_v<Tree<Key, Compare>,
                                               const Compare &>)
      : tree(cmp), num_nodes(0)
    {
      // empty
    }

    /// Instantiate a dynamic set using an arena allocator with external buffer
    DynSetTree(const char *base_addr, const size_t & sz,
               const Compare & cmp = Compare())
      : tree(cmp), num_nodes(0),
        arena_allocator(std::make_unique<ArenaTreeAllocator<Node>>(base_addr, sz))
    {
      // empty
    }

    /// Instantiate a dynamic set using an arena allocator with dynamic buffer
    explicit DynSetTree(const size_t & arena_sz,
                        const Compare & cmp = Compare())
      : tree(cmp), num_nodes(0),
        arena_allocator(std::make_unique<ArenaTreeAllocator<Node>>(arena_sz))
    {
      // empty
    }

    /// instantiates a dynamic copy of srcTree
    DynSetTree(const DynSetTree & srcTree)
      : tree(srcTree.tree.get_compare()), num_nodes(srcTree.num_nodes)
    {
      Node *srcRoot = srcTree.tree.getRoot();
      try
        {
          tree.getRoot() = copyRec(srcRoot);
        }
      catch (...)
        {
          num_nodes = 0;
          throw;
        }
    }

    Special_Ctors(DynSetTree, Key);

    /** @brief Take the elements of another set, which is left empty: on a
     *         tree that cannot be copied, as those of the library.
     *
     *  The tree of this set takes the nodes of that of `srcTree`, with
     *  the move constructor of the tree, which leaves the tree that it
     *  moves from without nodes. No tree is built for `srcTree`, and no
     *  comparison by default. A tree that can be copied may have no move
     *  of its own, and the copy would leave its nodes in the two sets:
     *  the set moves it as the other constructor says.
     *
     *  @param[in,out] srcTree the set to move from. It can take elements
     *         again, in the order of its comparison criteria, which it
     *         keeps: the tree copies them, if they can be copied. A set
     *         with an arena allocator gives it away, and allocates its
     *         nodes with `new` from then on.
     *  @throw what the move of the tree throws: the copy of the
     *         comparison criteria, or their move if they cannot be
     *         copied; and, on a tree with header nodes, the default
     *         construction of a key, with a key whose move may throw too.
     *         Then `srcTree` keeps its elements. The move is noexcept
     *         exactly when that of the tree is: with comparison criteria
     *         whose copy cannot throw and, on a tree with header nodes, a
     *         key that can be built by default without throwing or moved
     *         without throwing. The key of a map is the pair of a key and
     *         a value: both built so, or both moved so.
     *  @note It does not allocate with such a key: the header nodes of
     *        the tree build theirs by default when that cannot throw,
     *        and else take those of the header nodes of the other tree.
     *        Nor on a randomized tree (Treap, Treap_Rk, Rand_Tree), which
     *        takes the generator of random numbers of the other one.
     */
    DynSetTree(DynSetTree && srcTree)
      noexcept(std::is_nothrow_move_constructible_v<Tree<Key, Compare>>)
      requires (not std::is_copy_constructible_v<Tree<Key, Compare>>)
      : tree(std::move(srcTree.tree)), num_nodes(srcTree.num_nodes),
        arena_allocator(std::move(srcTree.arena_allocator))
    {
      // the move of a tree leaves the other one without nodes
      assert(srcTree.tree.getRoot() == Node::NullPtr);
      srcTree.num_nodes = 0;
    }

    /** @brief Take the elements of another set, which is left empty: on a
     *         tree that can be copied, which may have no move of its own.
     *
     *  It builds an empty tree, with comparison criteria built by
     *  default, and swaps the two sets: the nodes go to this set alone,
     *  whatever the tree does when it is moved.
     *
     *  @param[in,out] srcTree the set to move from. It keeps the empty
     *         tree, with the comparison criteria of this one, and can take
     *         elements again.
     *  @throw what building the empty tree throws: the default
     *         construction of the comparison criteria and their copy, or
     *         the default construction of the key of a header node; or
     *         what swapping the trees throws. Then `srcTree` keeps its
     *         elements. The move is noexcept when none of them may throw.
     */
    DynSetTree(DynSetTree && srcTree)
      noexcept(nothrow_empty_tree and noexcept(swap(srcTree)))
      requires std::is_copy_constructible_v<Tree<Key, Compare>>
      : tree(Compare()), num_nodes(0)
    {
      // The comparison of the empty tree is built above, as the default
      // constructor does, and not as the default argument of the
      // constructor of the tree
      swap(srcTree);
    }

    /** @brief Remove all the elements of the set.

        @note A set with an arena makes the whole arena available again,
        unless it has given nodes to another set with join() or a split.
        Then it only reuses the room of the nodes that it still has.
    */
    void empty()
    {
      if (arena_allocator)
        {
          if (arena_allocator->is_pinned())
            {
              const auto release = [this] (Node *p) noexcept { free_node(p); };
              dispose_tree_nodes(tree.getRoot(), release);
            }
          else
            {
              // The keys are destroyed, and the arena takes back the nodes
              callKeyDestructorsRec(tree.getRoot());
              arena_allocator->reset();
            }

          tree.getRoot() = Node::NullPtr;
          num_nodes = 0;
          return;
        }

      destroyRec(tree.getRoot());
      tree.getRoot() = Node::NullPtr;
      num_nodes = 0;
    }

    /** @brief Empties the container. 
        
        @throws none
        @see empty()
    */
    void clear() { empty(); }

    DynSetTree &operator =(const DynList<Key> & list)
    {
      return *this = DynSetTree(list);
    }

    /** Assign a copy of `srcTree` to this set.

        The keys are copied together with the comparison criterion of
        `srcTree`, as the copy constructor does, so that a criterion with
        state orders this set as it orders `srcTree`. The copy is built
        apart and then swapped in: if it fails, this set is left as it was.

        @param[in] srcTree the set to copy
        @return a reference to this set
        @throw bad_alloc if there is no enough memory
        @note The copy allocates its nodes with `new`. A set that was using
        an arena allocator releases its arena and no longer uses one.
    */
    DynSetTree &operator =(const DynSetTree & srcTree)
    {
      if (this == &srcTree)
        return *this;

      DynSetTree copy(srcTree);
      swap(copy);

      return *this;
    }

    /** @brief Free the elements of this set, and take those of another,
     *         which is left empty.
     *  @param[in,out] srcTree the set to move from.
     *  @return this set.
     *  @throw what swapping the trees throws: the comparison of a tree may
     *         have a swap of its own that throws. The assignment is
     *         noexcept exactly when that swap is.
     */
    DynSetTree &operator =(DynSetTree && srcTree)
      noexcept(noexcept(swap(srcTree)))
    {
      if (this == &srcTree)
        return *this;

      empty();
      swap(srcTree);
      return *this;
    }

    /// Destroyer; all elements are released.
    virtual ~DynSetTree()
    {
      empty();
    }

  private:
    Key * __insert(Node *p)
    {
      Node *q = nullptr;
      try
        {
          q = tree.search_or_insert(p);
        }
      catch (...)
        {
          free_node(p);
          throw;
        }

      if (q != p)
        return nullptr;

      ++num_nodes;

      return &p->get_key();
    }

  public:
    /** Inserts a key into the dynamic set.

        Inserts the key into the dynamic set.

        @param[in] key key to insert.
        @return pointer to the inserted key if it is not inside
        of the tree; nullptr otherwise.
    */
    Key * insert(const Key & key)
    {
      Node *p = alloc_node(key);
      Key *key_p = __insert(p);
      if (key_p == nullptr) // was there insertion?
        { // No (KEY(p) is already in the tree) ==> free p and return nullptr
          free_node(p);
          return nullptr;
        }

      return key_p;
    }

    Key * insert(Key && key)
    {
      Node *p = alloc_node(std::forward<Key>(key));
      Key *key_p = __insert(p);
      if (key_p == nullptr) // was there insertion?
        {
          free_node(p);
          return nullptr;
        }

      return key_p;
    }

    Key * append(const Key & key)
    {
      return insert(key);
    }

    Key * append(Key && key)
    {
      return insert(std::forward<Key>(key));
    }

  private:
    Key * __search_or_insert(Node *p)
    {
      Node *q = nullptr;
      try
        {
          q = tree.search_or_insert(p);
        }
      catch (...)
        {
          free_node(p);
          throw;
        }
      if (q != p) // was there an insertion?
        free_node(p); // No (KEY(p) is already in the tree) ==> free
        // allocated node
      else
        ++num_nodes;

      return &q->get_key();
    }

    std::pair<Node *, bool> __contains_or_insert(Node *p)
    {
      Node *q = nullptr;
      try
        {
          q = tree.search_or_insert(p);
        }
      catch (...)
        {
          free_node(p);
          throw;
        }
      if (q != p)
        { // KEY(p) is already inside the tree
          free_node(p);
          return std::pair<Node *, bool>(q, true);
        }
      ++num_nodes;
      return std::pair<Node *, bool>(p, false);
    }

  public:
    /** Look for the key in the binary search tree or
        inserts it if it is not found.

        <code>search_or_insert(key)</code> searches the binary tree for a
        node whose key is <code>KEY(p)</code>. If the key is
        finds, then a pointer to it is returned; of what
        Otherwise <code>key</code> is inserted into the binary tree of
        search this.

        @param[in] key the key to search or insert.
        @return pointer to the key inside the tree
    */
    Key * search_or_insert(const Key & key)
    {
      return __search_or_insert(alloc_node(key));
    }

    Key * search_or_insert(Key && key)
    {
      return
          __search_or_insert(alloc_node(std::forward<Key>(key)));
    }

    /* Look for the key <code>key</code> in the binary search tree and
       eventually inserts it if it is not found.

       <code>contains_or_insert(key)</code> searches the tree for the key
       <code>key</code>. If the key is already found, then it is returned
       true. Otherwise, the key is inserted and false is returned.

       @param[in] key to find or insert
       @return a std::pair whose first field is a pointer to the found or
       inserted key, and the second field is a boolean whose value is
       `false` if the key was inserted; `true` otherwise, that is if the
       key is already present in the tree.
    */
    std::pair<Key *, bool> contains_or_insert(const Key & key)
    {
      auto p = __contains_or_insert(alloc_node(key));
      return std::pair<Key *, bool>(&p.first->get_key(), p.second);
    }

    std::pair<Key *, bool> contains_or_insert(Key && key)
    {
      auto p = __contains_or_insert(alloc_node(std::forward<Key>(key)));
      return std::pair<Key *, bool>(&p.first->get_key(), p.second);
    }

  private:
    Key * __insert_dup(Node *q)
    {
      try
        {
          Node *p = tree.insert_dup(q);
          ++num_nodes;
          return &p->get_key();
        }
      catch (...)
        {
          free_node(q);
          throw;
        }
    }

  public:
    Key * insert_dup(const Key & key)
    {
      return __insert_dup(alloc_node(key));
    }

    Key * insert_dup(Key && key)
    {
      return __insert_dup(alloc_node(std::forward<Key>(key)));
    }

    Key * put(const Key & key)
    {
      return insert(key);
    }

    Key * put(Key && key)
    {
      return insert(std::forward<Key>(key));
    }

    /** Removes a key from the dynamic set.

        remove(key) finds the key in the set and removes it.

        @param[in] key key to delete
        @return number of elements that the set has.
    */
    size_t remove(const Key & key)
    {
      Node *p = static_cast<Node *>(tree.remove(key));

      if (p == nullptr)
        return num_nodes;

      free_node(p);

      return --num_nodes;
    }

    /** Deletes `key` and returns a full copy of stored key

        This method is intended to be used with compound keys, by example
        pairs, whose searching is done by a particular member of compound
        data.

        @param[in] key key to be removed
        @return a full copy of stored key
        @throw domain_error if the `key` is not found in the set
        @throws anything that the copy of the stored key throws; the key
        leaves the set anyway, so that size() counts the keys that remain.
    */
    Key del(const Key & key)
    {
      Node *p = static_cast<Node *>(tree.remove(key));

      ah_domain_error_if(p == nullptr)
        << "DynSetTree::del key is not found in the tree";

      return release(p);
    }

    /** @brief Removes the key at the inorder position `i`.

        @param[in] i the inorder position of the key to remove.
        @return a copy of the removed key.
        @throws std::domain_error if the tree has no removal by position.
        @throws std::out_of_range if `i` is not less than size().
        @throws anything that the copy of the stored key throws; the key
        leaves the set anyway, so that size() counts the keys that remain.
    */
    Key remove_pos(const size_t i)
    {
      ah_domain_error_if_constexpr(not Has_Range_Methods<Tree_Type>::has_remove_pos)
        << "remove_pos is not supported by underlying tree";

      ah_out_of_range_error_if(i >= num_nodes)
        << "remove_pos index out of range";

      Node *p = static_cast<Node *>(call_remove_pos(tree, i, 0));
      ah_logic_error_if(p == nullptr)
        << "remove_pos returned nullptr";

      return release(p);
    }

    /// Returns true if key belongs to the dynamic set.
    bool exist(const Key & key) const
    {
      return search(key) != nullptr;
    }

    bool has(const Key & key) const
    {
      return exist(key);
    }

    /** @brief Checks if a key exists in the set.
        
        @param[in] key key to search for.
        @return true if key is present, false otherwise.
        @throws none
    */
    bool contains(const Key & key) const
    {
      return exist(key);
    }

    /** Returns a modifiable reference to an element within the
        set.

        find(key) looks for the key key in the set and returns a
        modifiable reference to the value contained in the set.

        @param[in] key key to search for.
        @return modifiable reference to the key contained within
        of the set.
        @throw domain_error if key is not within the set.

        @note Be very careful with altering the search order,
        since the reference is modifiable.
    */
    Key &find(const Key & key)
    {
      Node *node = static_cast<Node *>(tree.search(key));
      ah_domain_error_if(node == nullptr)
        << "key not found";
      return node->get_key();
    }

    /// \overload
    /// A reference to const.
    const Key &find(const Key & key) const
    {
      Node *node = static_cast<Node *>(tree.search(key));
      ah_domain_error_if(node == nullptr)
        << "key not found";
      return node->get_key();
    }

    /** Returns the inorder position of a key, or the one that it would
        have if it belonged to the set.

        find_position(key) searches the extended tree for `key` (which
        takes time \f$O(\lg n)\f$). If `key` is in the set, it gives its
        inorder position and a pointer to it. Otherwise:
        -# if `key` is less than every key, -1 and the first key;
        -# if `key` is greater than every key, the number of keys and the
           last key;
        -# else the position that `key` would have, the number of keys
           less than it, and the key at that position, the first one
           greater than `key`.

        On an empty set, 0 and `nullptr`.

        @param[in] key key to search for and determine infix position.
        @return a pair with the position and a pointer to the key, as
        above.

        @warning It only works if the tree handles ranges.
        @note Over a splay tree it splays the tree, as search() does, also
        on a constant set; and a comparison that throws ends the program,
        since the splay is `noexcept`.
        @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
        Windows, where a `long` has 32: see
        @ref ranked_tree_positions "the type of the positions".
    */
    std::pair<std::ptrdiff_t, Key *> find_position(const Key & key) const
    {
      ah_domain_error_if_constexpr(not Has_Range_Methods<Tree_Type>::has_find_position)
        << "find_position is not supported by underlying tree";

      if (num_nodes == 0)
        return std::pair<std::ptrdiff_t, Key *>(0, nullptr);

      auto p = call_find_position(tree, key, 0);
      if (p.second == nullptr)
        return std::pair<std::ptrdiff_t, Key *>(static_cast<std::ptrdiff_t>(p.first),
                                                nullptr);

      return std::pair<std::ptrdiff_t, Key *>(static_cast<std::ptrdiff_t>(p.first),
                                              &p.second->get_key());
    }

    /** Find an element in the set.

        search(key) searches for the key key in the set. If he
        element is found in the set, then a
        pointer to the value contained in the set; otherwise
        nullptr is returned.

        @param[in] key key to search for.
        @return pointer to the element in the set if it is
        found in it; nullptr of the opposite.

        @note Be very careful with altering the search order,
        because through the pointer the key is modifiable.
    */
    Key * search(const Key & key)
    {
      Node *node = static_cast<Node *>(tree.search(key));
      if (node == nullptr)
        return nullptr;
      return &(node->get_key());
    }

    /// \overload
    /// A pointer to const.
    const Key * search(const Key & key) const
    {
      Node *node = static_cast<Node *>(tree.search(key));
      if (node == nullptr)
        return nullptr;
      return &(node->get_key());
    }

    /// Returns the smallest key contained in the set according to the criterion
    /// comparison given.
    const Key &min() const
    {
      ah_domain_error_if(num_nodes == 0)
        << "set is empty";

      return find_min(tree.getRoot())->get_key();
    }

    /// @brief See `min`.
    const Key &get_first() const { return min(); }

    /// Returns the largest key contained in the set according to the criteria
    /// comparison given.
    const Key &max() const
    {
      ah_domain_error_if(num_nodes == 0)
        << "set is empty";

      return find_max(tree.getRoot())->get_key();
    }

    /// @brief See `max`.
    const Key &get_last() const { return max(); }

    /// Synonym of max
    const Key &get() const { return max(); }

    /// Returns the cardinality of the set.
    const size_t &size() const { return num_nodes; }

    /// returns true if the set is empty
    bool is_empty() const { return num_nodes == 0; }

    /// Returns true if the set is using an arena allocator
    [[nodiscard]] bool uses_arena() const noexcept
    {
      return arena_allocator != nullptr;
    }

    /// Returns the allocated size from the arena (0 if not using arena)
    [[nodiscard]] size_t arena_allocated_size() const noexcept
    {
      if (arena_allocator)
        return arena_allocator->allocated_size();
      return 0;
    }

    /// Returns the available size in the arena (0 if not using arena)
    [[nodiscard]] size_t arena_available_size() const noexcept
    {
      if (arena_allocator)
        return arena_allocator->available_size();
      return 0;
    }

    /// Calculates and returns the length of the internal path of the tree
    /// search binary.
    size_t internal_path_length() const
    {
      return Aleph::internal_path_length(tree.getRoot());
    }

    Node * get_root_node() const { return tree.getRoot(); }

    const Key &get_root() const
    {
      ah_domain_error_if(num_nodes == 0)
        << "Tree is empty";
      return KEY(tree.getRoot());
    }

    /// Returns any element of the set
    const Key &get_item() const { return get_root(); }

    /// Calculates and returns the height of the binary search tree.
    size_t height() const { return computeHeightRec(tree.getRoot()); }

    /// Performs a prefix traversal over all nodes in the tree and
    /// invokes the <code>visitFct</code> operation on each visit
    template <class Op>
    void for_each_in_preorder(void (*visitFct)(Node *, int, int))
    {
      Node *root = static_cast<Node *>(tree.getRoot());
      preOrderRec(root, visitFct);
    }

    /** Returns the infix (ordered) position of the key.

        position(key) searches the tree for the key (which
        takes time \f$O(\lg n)\f$) and returns the infix position
        of the node containing the key.

        @param[in] key key to search for and determine infix position.
        @return infix position of the key within the set
        sorted if key found; -1 otherwise

        @warning It only works if the tree handles ranges.
        @note Over a splay tree it splays the tree, as search() does, also
        on a constant set; and a comparison that throws ends the program,
        since the splay is `noexcept`.
        @note The position is a `std::ptrdiff_t`, of 64 bits also on 64-bit
        Windows, where a `long` has 32: see
        @ref ranked_tree_positions "the type of the positions".
    */
    std::ptrdiff_t position(const Key & key) const
    {
      ah_domain_error_if_constexpr(not Has_Range_Methods<Tree_Type>::has_position)
        << "position is not supported by underlying tree";

      auto p = call_position(tree, key, 0);
      return static_cast<std::ptrdiff_t>(p.first);
    }

    /** Returns the ith node in infix position

        @param[in] i desired position
        @return reference to the ith key inserted into the set
    */
    Key &select(size_t i)
    {
      ah_domain_error_if_constexpr(not Has_Range_Methods<Tree_Type>::has_select)
        << "select is not supported by underlying tree";

      ah_out_of_range_error_if(i >= num_nodes)
        << "select index out of range";

      // Try non-const first (for Splay trees), then const
      Node *p = call_select_nc(tree, i, 0);
      ah_logic_error_if(p == nullptr)
        << "select returned nullptr";
      return p->get_key();
    }

    /// \overload
    /// A reference to const, also over a splay tree, whose select() is not
    /// const.
    const Key &select(size_t i) const
    {
      ah_domain_error_if_constexpr(not Has_Range_Methods<Tree_Type>::has_select)
        << "select is not supported by underlying tree";

      ah_out_of_range_error_if(i >= num_nodes)
        << "select index out of range";

      // The const select() of the tree or, over a splay tree, the one that
      // is not const
      Node *p = call_select(tree, i, 0);
      ah_logic_error_if(p == nullptr)
        << "select returned nullptr";
      return p->get_key();
    }

    Key &operator ()(size_t i)
    {
      return select(i);
    }

    const Key &operator [](const Key & key) const
    {
      return find(key);
    }

    const Key &operator [](const Key & key)
    {
      return *search_or_insert(key);
    }

    Key &access(size_t i)
    {
      return select(i);
    }

    bool verify() const
    {
      return tree.verify() and check_bst(tree.getRoot(), tree.get_compare());
    }

  private:
    template <class Key_Op>
    struct Node_Op
    {
      Key_Op & key_op;

      Node_Op(Key_Op & __key_op) : key_op(__key_op)
      { /* empty */
      }

      Node_Op(Key_Op && __key_op) : key_op(__key_op)
      {
        /* empty */
      }

      void operator ()(Node *root)
      {
        assert(root != nullptr);
        key_op(KEY(root));
      }
    };

  public:
    /** Performs a prefix traversal over all keys in the set and
        invokes operation Op.

        <code>Op(p)</code> has the following structure:
        \code
        struct Key_Op
        {
        // state attributes to maintain

        Key_Op(...) // optional constructor if initialization is needed
        {
        // initialization
        }

        void operator () (const Key & key)
        {
        // operation on key
        }
        };
        \endcode

        @param[in] key_op operation to execute on each key
        \see For_Each_Preorder
    */
    template <class Key_Op>
    void for_each_preorder(Key_Op & key_op) const
    {
      Node *root = static_cast<Node *>(tree.getRoot());

      Node_Op<Key_Op> node_op(const_cast<Key_Op &>(key_op));

      For_Each_Preorder<Node>()(root, node_op);
    }

    /** \overload
     *
     *  Performs a preorder traversal over all keys using a temporary operation object.
     *
     *  @tparam Key_Op Operation type (default-constructible).
     *  @param[in] key_op Operation to execute on each key (default-constructed if not provided).
     */
    template <class Key_Op>
    void for_each_preorder(Key_Op && key_op = Key_Op()) const
    {
      for_each_preorder<Key_Op>(key_op);
    }

    /** Performs an infix traversal over all keys in the set and
        invokes operation Op.

        <code>Op(p)</code> has the following structure:
        \code
        struct Key_Op
        {
        // state attributes to maintain

        Key_Op(...) // optional constructor if initialization is needed
        {
        // initialization
        }

        void operator () (const Key & key)
        {
        // operation on key
        }
        };
        \endcode

        @param[in] key_op operation to execute on each key
        \see For_Each_In_Order
    */
    template <class Key_Op>
    void for_each_inorder(Key_Op & key_op) const
    {
      Node *root = static_cast<Node *>(tree.getRoot());

      Node_Op<Key_Op> node_op(const_cast<Key_Op &>(key_op));

      For_Each_In_Order<Node>()(root, node_op);
    }

    /** \overload
     *
     *  Performs an infix traversal over all keys using a temporary operation object.
     *
     *  @tparam Key_Op Operation type (default-constructible).
     *  @param[in] key_op Operation to execute on each key (default-constructed if not provided).
     */
    template <class Key_Op>
    void for_each_inorder(Key_Op && key_op = Key_Op()) const
    {
      for_each_inorder<Key_Op>(key_op);
    }

    /** Performs a postfix traversal over all keys in the set and
        invokes operation Op.

        <code>Op(p)</code> has the following structure:
        \code
        struct Key_Op
        {
        // state attributes to maintain

        Key_Op(...) // optional constructor if initialization is needed
        {
        // initialization
        }

        void operator () (const Key & key)
        {
        // operation on key
        }
        };
        \endcode

        @param[in] key_op operation to execute on each key
        \see For_Each_Postorder
    */
    template <class Key_Op>
    void for_each_postorder(Key_Op & key_op) const
    {
      Node *root = static_cast<Node *>(tree.getRoot());

      Node_Op<Key_Op> node_op(const_cast<Key_Op &>(key_op));

      For_Each_Postorder<Node>()(root, node_op);
    }

    /** \overload
     *
     *  Performs a postorder traversal over all keys using a temporary operation object.
     *
     *  @tparam Key_Op Operation type (default-constructible).
     *  @param[in] key_op Operation to execute on each key (default-constructed if not provided).
     */
    template <class Key_Op>
    void for_each_postorder(Key_Op && key_op = Key_Op()) const
    {
      for_each_postorder<Key_Op>(key_op);
    }

    /** Union of two binary search trees.

        join(t,dup) builds a binary search tree corresponding to the
        union of this with t. Duplicate keys are inserted in dup.

        @param[in] t binary search tree to join with this.
        @param[in,out] dup binary search tree where the duplicate keys go,
        also those that it already has.
        @note After the calls, tree t becomes empty and this becomes
        the union of both trees.
        @note With arenas, the arena of t is pinned, since its nodes go
        to this. The node of a key that both sets hold, which goes to
        dup, may be the one of this: the arena of this is pinned too
        when dup takes a node, so that emptying this keeps it.
        @return this
        @ingroup Trees
    */
    DynSetTree &join(DynSetTree & t, DynSetTree & dup)
    {
      t.pin_arena(); // its nodes go to this, and maybe to dup
      const size_t dup_before = dup.num_nodes;
      const size_t total = num_nodes + t.num_nodes + dup_before;
      tree.join(t.tree, dup.tree);
      t.tree.getRoot() = Node::NullPtr;
      t.num_nodes = 0;
      dup.num_nodes = count_nodes(dup.tree);
      num_nodes = total - dup.num_nodes; // no node is lost
      assert(num_nodes == compute_cardinality_rec(tree.getRoot()));
      if (dup.num_nodes != dup_before)
        pin_arena(); // the node that went to dup may be one of this
      return *this;
    }

    /** \overload
     *
     *  Union of two binary search trees using a move-constructed duplicate tree.
     *
     *  @param[in] t Binary search tree to join with this.
     *  @param[in] dup Binary search tree with duplicate keys (move-constructed, default empty).
     *  @return Reference to this tree.
     *  @note After the call, tree t becomes empty and this becomes the union of both trees.
     */
    DynSetTree &join(DynSetTree & t, DynSetTree && dup = DynSetTree())
    {
      return join(t, dup);
    }

    /** Union of two binary search trees.

        join_dup(t) builds a binary search tree
        corresponding to the union of this with t in which there may be
        duplicate keys.

        @param[in] t binary search tree that you want to join to this.
        @note After the calls the t-tree becomes empty and this becomes
        the union of both trees;
        @return this
        @ingroup Trees
    */
    DynSetTree &join_dup(DynSetTree & t)
    {
      t.pin_arena(); // its nodes come to this
      tree.join_dup(t.tree);
      num_nodes += t.num_nodes; // every node comes, also with repeated keys
      t.num_nodes = 0;
      t.tree.getRoot() = Node::NullPtr;
      assert(num_nodes == compute_cardinality_rec(tree.getRoot()));
      return *this;
    }

    /** Partitions the binary search tree based on a key.

        split_key(key,l,r) partitions, according to the key key, the
        binary search tree this in two trees l and r. After the
        operation the tree this becomes empty, l contains
        all keys less than key and r the major ones.

        @param[in] key partition key.
        @param[out] l tree with keys less than key.
        @param[out] r tree with keys greater than key.
        @pre `l` and `r` are two sets: a part is lost in most trees if they
        are the same one.
        @return true if key is not inside the binary tree; in which
        case the partition was done successfully. Otherwise, if
        key is located inside the tree, the tree is not partitioned and the
        result is false.
    */
    bool split_key(const Key & key, DynSetTree & l, DynSetTree & r)
    {
      if constexpr (std::is_same_v<decltype(tree.split_key(key, l.tree, r.tree)), bool>)
        {
          if (not tree.split_key(key, l.tree, r.tree))
            return false;
        }
      else  // the tree always splits, and takes out the node of the key
        {
          if (tree.search(key) != nullptr)
            return false;
          (void) tree.split_key(key, l.tree, r.tree);
        }

      pin_arena();
      tree.getRoot() = Node::NullPtr;
      size_the_parts(l, r, num_nodes);
      num_nodes = 0;

      return true;
    }

    /** Partitions the binary search tree based on an infix position.

        split_pos(pos,l,r) partitions the binary search tree this
        into two trees l and r. After the operation, tree this
        becomes empty, l contains the first pos+1 keys and r the
        remaining ones.

        @param[in] pos partition position
        @param[out] l tree with keys in interval [0,pos]
        @param[out] r tree with keys in interval (pos,N),
        where N is the number of keys
        @pre `l` and `r` are two sets, as in split_key().
    */
    void split_pos(const size_t pos, DynSetTree & l, DynSetTree & r)
    {
      ah_domain_error_if_constexpr(not Has_Range_Methods<Tree_Type>::has_split_pos)
        << "split_pos is not supported by underlying tree";

      ah_out_of_range_error_if(pos >= num_nodes)
        << "split_pos position out of range";

      // Underlying split_pos splits at [0, pos) and [pos, N)
      // But we want [0, pos] and (pos, N), so we split at pos+1
      if constexpr (Has_Range_Methods<Tree_Type>::has_split_pos)
        pin_arena();
      call_split_pos(tree, pos + 1, l.tree, r.tree, 0);
      tree.getRoot() = Node::NullPtr;
      size_the_parts(l, r, num_nodes);
      num_nodes = 0;
    }

    /** Partitions the binary search tree based on a key that
        may be present in the tree.

        split_key_dup(key,l,r) partitions, according to key, the
        binary search tree this into two trees l and r. After the
        operation, tree this becomes empty, l contains all keys
        less than or equal to key and r contains keys greater than key.

        @param[in] key partition key.
        @param[out] l tree with keys less than or equal to key.
        @param[out] r tree with keys greater than key.
        @pre `l` and `r` are two sets, as in split_key().
    */
    void split_key_dup(const Key & key, DynSetTree & l, DynSetTree & r)
    {
      pin_arena();
      tree.split_key_dup(key, l.tree, r.tree);
      tree.getRoot() = Node::NullPtr;
      size_the_parts(l, r, num_nodes);
      num_nodes = 0;
    }

    struct Iterator : public Tree_Type::Iterator
    {
      using Base = typename Tree_Type::Iterator;

      using Set_Type = DynSetTree;

      /// Default constructor creates an "end" iterator
      Iterator() noexcept = default;

      /// Iterator on the modifiable set `tree`.
      Iterator(DynSetTree & tree) : Base(tree.tree)
      { /* empty */
      }

      /// A constant set is iterated through Const_Iterator.
      Iterator(const DynSetTree &) = delete;

      const Key &get_curr_ne() const noexcept
      {
        return Base::get_curr_ne()->get_key();
      }

      Key &get_curr_ne() noexcept { return Base::get_curr_ne()->get_key(); }

      /** Return the current key.

          @return the key of the current node.
          @throws std::overflow_error if there is no current key.
      */
      const Key &get_curr() const { return current_node()->get_key(); }

      /** Return the current key.

          @return the key of the current node.
          @throws std::overflow_error if there is no current key.
      */
      Key &get_curr() { return current_node()->get_key(); }

    private:
      // The error of get_curr(), out of line, so that a read does not pay
      // for the frame of its message
      [[noreturn, gnu::noinline, gnu::cold]] static void throw_no_current_key()
      {
        ah_overflow_error() << "Iterator has no current key";
      }

      // The current node, checked here as well: where there is none, the
      // iterators of the trees that keep an inorder position (Avl_Tree_Rk,
      // Rb_Tree_Rk, Treap_Rk) do not throw, and give nullptr
      Node * current_node() const
      {
        Node *p = Base::get_curr();
        if (p == nullptr) [[unlikely]]
          throw_no_current_key();
        return p;
      }
    };

    /// Read-only iterator: the iterator of a constant set.
    using Const_Iterator = Aleph::Const_Iterator<Iterator>;

    /** Traverse all the set of pairs and for each key executes the operation op.

        Operation must have the signature

        \code
        bool operation(T & item)
        \endcode

        If \code operation() \endcode returns false then the traversal is
        aborted; otherwise the routine advance and so on

        @param[in] op operation to execute for each key; it receives a
                   modifiable reference. Modifying a key so that its order
                   changes corrupts the tree.
        @return true if all items are traversed; false otherwise
        @throw anything that `op` throws.
    */
    template <class Operation>
      requires Aleph::PredicateWith<Operation &, Key &>
    bool traverse(Operation & op)
    {
      return Aleph::traverse(tree.getRoot(), [&op](Node *p)
                               {
                                 return op(p->get_key());
                               });
    }

    /// @brief See `traverse(Operation & op)`.
    template <class Operation>
      requires Aleph::PredicateWith<Operation &, Key &>
    bool traverse(Operation && op = Operation())
    {
      return traverse<Operation>(op);
    }

    /** @brief Traverse a constant set in order; each key is handed out as
               a constant reference.
        @param[in] op operation to execute for each key; it must accept
                   `const Key &`.
        @return true if all items are traversed; false otherwise
        @throw anything that `op` throws.
    */
    template <class Operation>
      requires Aleph::PredicateWith<Operation &, const Key &>
    bool traverse(Operation & op) const
    {
      return Aleph::traverse(tree.getRoot(), [&op](Node *p)
                               {
                                 return op(static_cast<const Key &>(p->get_key()));
                               });
    }

    /// @brief See `traverse(Operation & op) const`.
    template <class Operation>
      requires Aleph::PredicateWith<Operation &, const Key &>
    bool traverse(Operation && op = Operation()) const
    {
      return traverse<Operation>(op);
    }

    /** @brief Return a copy of the comparator that orders the keys.
        @return the comparator, as `std::set::key_comp()` does.
        @throw anything that the copy of `Compare` throws.
    */
    [[nodiscard]] Compare key_comp() const
    {
      return tree.get_compare();
    }

  protected:
    /** @brief The comparator that orders the keys, as the tree gives it.

        For a derived class that searches by a part of the key, as
        DynMapTree, which compares a key with the first member of each
        pair instead of building a pair to search for.

        @return what get_compare() of the tree returns: a reference to its
        comparator, which the trees of the library give, or a copy, which a
        tree given by the user may give. A reference to that copy would
        outlive it.
        @throws anything that get_compare() of the tree throws, as the copy
        of a comparator that it gives by value.
    */
    [[nodiscard]] decltype(auto) get_compare() const
      noexcept(noexcept(tree.get_compare()))
    {
      return tree.get_compare();
    }
  };


# define SETTREE_ITOR(Name, Key, Cmp)                           \
  class Iterator : public DynSetTree<Key, Name, Cmp>::Iterator  \
  {                                                             \
  public:                                                       \
    Iterator() : DynSetTree<Key, Name, Cmp>::Iterator()         \
      { /* empty */ }                                           \
                                                                \
    Iterator(DynSetTree<Key, Name, Cmp> & tree)                 \
      : DynSetTree<Key, Name, Cmp>::Iterator(tree)              \
      { /* empty */ }                                           \
  };


  /** Dynamic set implemented using binary search trees
      of type BinTree<Key>.

      @see DynSetTree DynMapTree BinTree<Key>
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetBinTree : public DynSetTree<Key, BinTree, Compare>
  {
  public:
    using Base = DynSetTree<Key, BinTree, Compare>;
    using Base::Base;
    Derived_Build(DynSetBinTree);
  };


  /** Dynamic set implemented using AVL binary search trees
      of type Avl_Tree<Key>.

      @see DynSetTree DynMapTree Avl_Tree<Key>
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetAvlTree : public DynSetTree<Key, Avl_Tree, Compare>
  {
  public:
    using Base = DynSetTree<Key, Avl_Tree, Compare>;
    using Base::Base;
    Derived_Build(DynSetAvlTree);
  };


  /** Dynamic set implemented using splay binary search trees
      of type Splay_Tree<Key>.

      @see DynSetTree DynMapTree Splay_Tree<Key>
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetSplayTree : public DynSetTree<Key, Splay_Tree, Compare>
  {
  public:
    using Base = DynSetTree<Key, Splay_Tree, Compare>;
    using Base::Base;
    Derived_Build(DynSetSplayTree);
  };


  /** Dynamic set implemented using splay trees with rank support
      of type Splay_Tree_Rk<Key>.

      Splay trees are self-adjusting BSTs that move recently accessed
      elements to the root, providing amortized O(log n) for all operations.
      Frequently accessed elements have faster access times.

      This extended version maintains subtree counts for O(log n) rank
      operations (select, position). position() and find_position() splay
      the tree, also on a constant set, as search() does.

      @see DynSetTree DynMapTree Splay_Tree_Rk<Key> DynSetSplayTree
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetSplayRkTree : public DynSetTree<Key, Splay_Tree_Rk, Compare>
  {
  public:
    using Base = DynSetTree<Key, Splay_Tree_Rk, Compare>;
    using Base::Base;
    Derived_Build(DynSetSplayRkTree);
    SETTREE_ITOR(Splay_Tree_Rk, Key, Compare);
  };


  /** Dynamic set implemented using randomized binary search trees
      of type Rand_Tree<Key>.

      @see DynSetTree DynMapTree Rand_Tree<Key>
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetRandTree : public DynSetTree<Key, Rand_Tree, Compare>
  {
  public:
    using Base = DynSetTree<Key, Rand_Tree, Compare>;
    using Base::Base;
    Derived_Build(DynSetRandTree);

    class Iterator : public DynSetTree<Key, Rand_Tree, Compare>::Iterator
    {
    public:
      Iterator() : DynSetTree<Key, Rand_Tree, Compare>::Iterator()
      { /* empty */
      }

      Iterator(DynSetTree<Key, Rand_Tree, Compare> & tree)
        : DynSetTree<Key, Rand_Tree, Compare>::Iterator(tree)
      { /* empty */
      }
    };
  };


  /** Dynamic set implemented using randomized treap binary search trees
      of type Treap<Key>.

      @see DynSetTree DynMapTree Treap<Key>
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetTreap : public DynSetTree<Key, Treap, Compare>
  {
  public:
    using Base = DynSetTree<Key, Treap, Compare>;
    using Base::Base;
    Derived_Build(DynSetTreap);
  };

  /** Dynamic set implemented using extended treap binary search trees
      with rank support of type Treap_Rk<Key>.

      @see DynSetTree DynMapTree Treap_Rk<Key>
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetTreapRk : public DynSetTree<Key, Treap_Rk, Compare>
  {
  public:
    using Base = DynSetTree<Key, Treap_Rk, Compare>;
    using Base::Base;
    Derived_Build(DynSetTreapRk);
    SETTREE_ITOR(Treap_Rk, Key, Compare);
  };


  /** Dynamic set implemented using extended AVL binary search trees
      with rank support of type Avl_Tree_Rk<Key>.

      Supports O(log n) select and position operations.

      @see DynSetTree DynMapTree Avl_Tree_Rk<Key>
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetAvlRkTree : public DynSetTree<Key, Avl_Tree_Rk, Compare>
  {
  public:
    using Base = DynSetTree<Key, Avl_Tree_Rk, Compare>;
    using Base::Base;
    Derived_Build(DynSetAvlRkTree);
    SETTREE_ITOR(Avl_Tree_Rk, Key, Compare);
  };


  /** Dynamic set implemented using Red-Black binary search trees
      of type Rb_Tree<Key> (bottom-up implementation).

      @see DynSetTree DynMapTree Rb_Tree<Key>
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetRbTree : public DynSetTree<Key, Rb_Tree, Compare>
  {
  public:
    using Base = DynSetTree<Key, Rb_Tree, Compare>;
    using Base::Base;
    Derived_Build(DynSetRbTree);
  };


  /** Dynamic set implemented using Top-Down Red-Black binary search trees
      of type TdRbTree<Key>.

      The top-down implementation performs all balancing operations during
      a single pass down the tree, which can be more cache-friendly and
      avoids the need for a stack to track the ancestor path.

      @see DynSetTree DynMapTree TdRbTree<Key> DynSetRbTree
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetTdRbTree : public DynSetTree<Key, TdRbTree, Compare>
  {
  public:
    using Base = DynSetTree<Key, TdRbTree, Compare>;
    using Base::Base;
    Derived_Build(DynSetTdRbTree);
  };


  /** Dynamic set implemented using extended Red-Black binary search trees
      with rank support of type Rb_Tree_Rk<Key> (bottom-up implementation).

      Supports O(log n) select and position operations.

      @see DynSetTree DynMapTree Rb_Tree_Rk<Key>
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetRbRkTree : public DynSetTree<Key, Rb_Tree_Rk, Compare>
  {
  public:
    using Base = DynSetTree<Key, Rb_Tree_Rk, Compare>;
    using Base::Base;
    Derived_Build(DynSetRbRkTree);
    SETTREE_ITOR(Rb_Tree_Rk, Key, Compare);
  };


  /** Dynamic set implemented using Top-Down Red-Black binary search trees
      with rank support of type TdRbTreeRk<Key>.

      The top-down implementation performs all balancing operations during
      a single pass down the tree. Supports O(log n) select and position.

      @see DynSetTree DynMapTree TdRbTreeRk<Key> DynSetRbRkTree
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetTdRbRkTree : public DynSetTree<Key, TdRbTreeRk, Compare>
  {
  public:
    using Base = DynSetTree<Key, TdRbTreeRk, Compare>;
    using Base::Base;
    Derived_Build(DynSetTdRbRkTree);
    SETTREE_ITOR(TdRbTreeRk, Key, Compare);
  };


  /** Dynamic set implemented using Hybrid Top-Down/Bottom-Up Red-Black trees
      of type HtdRbTree<Key>.

      This hybrid approach combines:
      - Top-down insertion with proactive color flipping
      - Bottom-up deletion with stack-based ancestor tracking

      This can be more efficient than pure top-down for workloads with
      many deletions.

      @see DynSetTree DynMapTree HtdRbTree<Key> DynSetRbTree DynSetTdRbTree
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetHtdRbTree : public DynSetTree<Key, HtdRbTree, Compare>
  {
  public:
    using Base = DynSetTree<Key, HtdRbTree, Compare>;
    using Base::Base;
    Derived_Build(DynSetHtdRbTree);
    SETTREE_ITOR(HtdRbTree, Key, Compare);
  };


  /** Dynamic set implemented using Hybrid Red-Black trees with rank support
      of type HtdRbTreeRk<Key>.

      This is the only red-black implementation with rank support that achieves
      O(log n) for ALL operations including removal. Combines:
      - Top-down insertion with rank updates
      - Bottom-up deletion with rank updates during stack unwind

      Supports O(log n) select and position operations.

      @see DynSetTree DynMapTree HtdRbTreeRk<Key> DynSetRbRkTree DynSetTdRbRkTree
      @ingroup Trees
  */
  template <typename Key, class Compare = Aleph::less<Key>>
  class DynSetHtdRbRkTree : public DynSetTree<Key, HtdRbTreeRk, Compare>
  {
  public:
    using Base = DynSetTree<Key, HtdRbTreeRk, Compare>;
    using Base::Base;
    Derived_Build(DynSetHtdRbRkTree);
    SETTREE_ITOR(HtdRbTreeRk, Key, Compare);
  };


  template <typename T, class Op, class C>
  DynSetTree<T> set_unify(const C & c, Op op)
  {
    DynSetTree<T> ret;
    for (auto it = c.get_it(); it.has_curr(); it.next_ne())
      ret.insert(op(it.get_curr()));
    return ret;
  }
} // end namespace Aleph

# endif /* TPL_DYNSETTREE_H */
