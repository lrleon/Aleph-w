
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

/** @file tpl_tree_node.H
 *  @brief General tree (n-ary tree) node.
 *
 *  Node for general trees with arbitrary number of children.
 *  Uses first-child/next-sibling representation.
 *
 *  @see tpl_binNodeUtils.H Binary tree utilities
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_TREE_H
#define TPL_TREE_H

#include <cassert>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <dlink.H>
#include <ahDry.H>
#include <ah-dry-mixin.H>
#include <ahIterator.H>
#include <ahFunction.H>
#include <ahFunctional.H>
#include <htlist.H>
#include <tpl_dynListStack.H>
#include <tpl_dynListQueue.H>
#include <tpl_binNode.H>
#include <tpl_dfs_stack.H>
#include <ah-errors.H>

#define ISROOT(p) ((p)->is_root())
#define ISLEAF(p) ((p)->is_leaf())
#define ISLEFTMOST(p) ((p)->is_leftmost())
#define ISRIGHTMOST(p) ((p)->is_rightmost())

#define SIBLING_LIST(p) ((p)->get_sibling_list())
#define CHILD_LIST(p) ((p)->get_child_list())
#define SIBLING_LINK(p) ((p)->get_sibling_list())
#define LCHILD(p) ((p)->get_left_child())
#define RSIBLING(p) ((p)->get_right_sibling())
#define IS_UNIQUE_SIBLING(p) (SIBLING_LIST(p)->is_empty())

namespace Aleph {

namespace tree_node_detail
{
  /// Frees a tree that has no parent nor siblings, without recursion; it
  /// finds the nodes by their sibling links (see destroy_tree()).
  template <class Node>
  void free_detached_tree(Node *root) noexcept;
}

/// Forward declaration used by CRTP helpers before the full node definition.
template <class T>
class Tree_Node;  // Forward declaration for CRTP

/** Generic m-ary tree node.

    The Tree_Node<Key> class defines general trees of any order. Each
    node owns two intrusive Dlink members: `sibling`, which links the
    node with the other children of the same parent, and `child`, which
    serves as the header of the node's child list.

    @par Internal link invariants

    The representation deliberately avoids storing an explicit parent
    pointer. So that `get_parent()` needs none, the embedded `child` link also
    participates in the chain from a parent to its leftmost descendant.
    If a node is the leftmost child of its parent, that node's `child`
    link is connected with the parent's child-list header. Walking left
    across siblings to the leftmost node and then following this shared
    child-list spine yields the parent: O(1) from the first child and from
    the last one, and O(d) from the others of a node of d children.

    Consequently, functions that change the first child or the first
    sibling must preserve both structures at once:
    - the horizontal sibling list described by `sibling`;
    - the vertical leftmost-child spine described by `child`.

    In particular, `insert_leftmost_child()`, `insert_rightmost_child()`,
    `insert_left_sibling()`, `insert_right_sibling()`, `join()`, and
    `insert_tree_to_right()` must keep the manual root/leaf/leftmost/
    rightmost flags synchronized with the Dlink topology. A stale flag can
    make navigation such as `get_parent()` return the wrong node or trip an
    internal assertion.

    @tparam T data type stored in each tree node.

    @ingroup Trees
*/
template <class T>
class Tree_Node : public FunctionalMixin<Tree_Node<T>, Tree_Node<T> *>
{
  T data = T(); // not indeterminate in a node built by default
  Dlink child;
  Dlink sibling;

  struct Flags
  {
    unsigned int is_root : 1;
    unsigned int is_leaf : 1;
    unsigned int is_leftmost : 1;
    unsigned int is_rightmost : 1;
    Flags() noexcept : is_root(1), is_leaf(1), is_leftmost(1), is_rightmost(1) {}
  };

  Flags flags;

  LINKNAME_TO_TYPE(Tree_Node, child);
  LINKNAME_TO_TYPE(Tree_Node, sibling);

  // It finds the nodes of a tree by their sibling links
  template <class Node>
  friend void tree_node_detail::free_detached_tree(Node *root) noexcept;

  Tree_Node *upper_link() const noexcept
  {
    return child_to_Tree_Node(child.get_prev());
  }

  Tree_Node *lower_link() const noexcept
  {
    return child_to_Tree_Node(child.get_next());
  }

  Tree_Node *left_link() const noexcept
  {
    return sibling_to_Tree_Node(sibling.get_prev());
  }

  Tree_Node *right_link() const noexcept
  {
    return sibling_to_Tree_Node(sibling.get_next());
  }

public:
  using Item_Type = Tree_Node *;

  /// Returns a modifiable reference to the node contents.
  T &get_key() noexcept
  {
    return get_data();
  }

  [[nodiscard]] constexpr const T &get_key() const noexcept
  {
    return get_data();
  }

  /// Returns a modifiable reference to the node contents.
  T &get_data() noexcept
  {
    return data;
  }

  [[nodiscard]] constexpr const T &get_data() const noexcept
  {
    return data;
  }

  /// Generic data type stored in the node.
  using key_type = T;

  /** Returns the embedded child-list link.

      This is a low-level structural primitive used by tree algorithms and
      tests. It is not a stable child iterator. Mutating the returned Dlink
      directly requires preserving the child/sibling topology and the
      root/leaf/leftmost/rightmost flags described in the class invariants.

      @return pointer to the embedded Dlink used as this node's child-list
      header and, for leftmost children, as part of the upward spine.
  */
  Dlink *get_child_list() noexcept
  {
    return &child;
  }

  /** Returns the embedded sibling-list link.

      This is a low-level structural primitive used by tree algorithms and
      tests. It is not a public sibling iterator. Mutating the returned Dlink
      directly requires keeping neighboring sibling flags and parent-spine
      links consistent.

      @return pointer to the embedded Dlink that links this node with its
      left and right siblings, or with adjacent roots when this node belongs
      to a forest.
  */
  Dlink *get_sibling_list() noexcept
  {
    return &sibling;
  }

  /// Returns true if this is the root of the general tree.
  [[nodiscard]] constexpr bool is_root() const noexcept
  {
    return flags.is_root;
  }

  /// Returns true if this is a leaf node.
  [[nodiscard]] constexpr bool is_leaf() const noexcept
  {
    return flags.is_leaf;
  }

  /// Returns true if this is the leftmost node among its siblings.
  [[nodiscard]] constexpr bool is_leftmost() const noexcept
  {
    return flags.is_leftmost;
  }

  /// Returns true if this is the rightmost node among its siblings.
  [[nodiscard]] constexpr bool is_rightmost() const noexcept
  {
    return flags.is_rightmost;
  }

  /** Sets the root flag.

      This is a low-level structural operation. It must only be used when the
      Dlink topology already represents the same root/non-root state.

      @param[in] value new root flag value.
  */
  void set_is_root(bool value) noexcept
  {
    flags.is_root = value;
  }

  /** Sets the leaf flag.

      This is a low-level structural operation. It must only be used when the
      child-list topology already represents the same leaf/non-leaf state.

      @param[in] value new leaf flag value.
  */
  void set_is_leaf(bool value) noexcept
  {
    flags.is_leaf = value;
  }

  /** Sets the leftmost-sibling flag.

      This is a low-level structural operation. It must only be used when the
      sibling list and the leftmost-child parent spine already represent the
      same state.

      @param[in] value new leftmost flag value.
  */
  void set_is_leftmost(bool value) noexcept
  {
    flags.is_leftmost = value;
  }

  /** Sets the rightmost-sibling flag.

      This is a low-level structural operation. It must only be used when the
      sibling list already represents the same rightmost/non-rightmost state.

      @param[in] value new rightmost flag value.
  */
  void set_is_rightmost(bool value) noexcept
  {
    flags.is_rightmost = value;
  }

  /** @brief Constructor of a node whose key is `T()`: zero for an
      arithmetic type or a pointer.

      A key built by default would be indeterminate for those types, and
      reading it, even to copy it, is undefined behavior.

      @throws what `T()` throws.
  */
  Tree_Node() = default;

  /// Constructor with data value __data
  Tree_Node(const T &d) : data(d)
  { /* empty */
  }

  Tree_Node(T &&d) : data(std::move(d))
  { /* empty */
  }

  /// Returns the left sibling of this.
  Tree_Node *get_left_sibling() const noexcept
  {
    if (is_leftmost())
      return nullptr;

    return left_link();
  }

  /// Returns the right sibling of this.
  Tree_Node *get_right_sibling() const noexcept
  {
    if (is_rightmost())
      return nullptr;

    return right_link();
  }

  /// Returns the leftmost child of this.
  Tree_Node *get_left_child() const noexcept
  {
    if (is_leaf())
      return nullptr;

    return lower_link();
  }

  /// Returns the rightmost child of this.
  Tree_Node *get_right_child() const noexcept
  {
    if (is_leaf())
      return nullptr;

    const Tree_Node *left_child = lower_link();

    assert(ISLEFTMOST(left_child));

    return left_child->left_link();
  }

  /** Returns the i-th child of this.

      Returns the i-th child of this.

      @param[in] i ordinal of the child to access.
      @return pointer to the i-th child of this; nullptr if it does not exist.
  */
  Tree_Node *get_child(const size_t i) const noexcept
  {
    Tree_Node *c = get_left_child();
    for (size_t j = 0; c != nullptr and j < i; ++j)
      c = c->get_right_sibling();

    return c;
  }

  /** Returns the parent of this.

      The first child gives the parent. It is reached by the left
      siblings, or at once from the last child, since the siblings make a
      circle.
  */
  Tree_Node *get_parent() const noexcept
  {
    if (is_root())
      return nullptr;

    auto *p = const_cast<Tree_Node *>(this);
    if (ISRIGHTMOST(p)) // the circle of siblings goes back to the first one
      p = p->right_link();

    while (not ISLEFTMOST(p))  // go down to the leftmost node
      p = p->left_link();

    assert(not ISROOT(p));
    assert(not CHILD_LIST(p)->is_empty());

    return p->upper_link();
  }

  /** Inserts p to the right of this node.

      If this node is not a root, `p` is inserted as the next sibling in the
      same child list and therefore stops being a root. If this node is a
      root, `p` is inserted as the next root in the same forest, preserving
      `p->is_root()`.

      @param[in] p node to insert as right sibling.
  */
  void insert_right_sibling(Tree_Node *p) noexcept
  {
    if (p == nullptr)
      return;

    assert(CHILD_LIST(p)->is_empty());
    assert(SIBLING_LIST(p)->is_empty());
    assert(p->is_rightmost() and p->is_leftmost() and p->is_root() and p->is_leaf());

    if (this->is_root())
      {
        this->insert_tree_to_right(p);
        return;
      }

    p->set_is_root(false);
    p->set_is_leftmost(false);

    Tree_Node *old_next_node = get_right_sibling();
    if (old_next_node != nullptr)
      {
        assert(not this->is_rightmost());
        p->set_is_rightmost(false);
      }
    else
      {
        assert(this->is_rightmost());
        p->set_is_rightmost(true);
      }

    this->set_is_rightmost(false);
    this->sibling.insert(SIBLING_LIST(p));
  }

  /** Inserts p as the left sibling of this.

      Inserts p as the left sibling of this.

      @param[in] p node to insert as left sibling.
  */
  void insert_left_sibling(Tree_Node *p)
  {
    if (p == nullptr)
      return;

    ah_domain_error_if(this->is_root()) << "Cannot insert sibling of a root";

    assert(CHILD_LIST(p)->is_empty());
    assert(SIBLING_LIST(p)->is_empty());
    assert(p->is_rightmost() and p->is_leftmost() and p->is_root() and p->is_leaf());

    p->set_is_root(false);
    p->set_is_rightmost(false);

    Tree_Node *old_prev_node = this->get_left_sibling();
    if (old_prev_node != nullptr)
      {
        assert(not this->is_leftmost());
        p->set_is_leftmost(false);
      }
    else
      {  // this is the leftmost ==> p must become the first child
        assert(this->is_leftmost());

        Tree_Node *parent = this->get_parent();

        // Find the tree root. To do so, we look for the leaf of this
        Tree_Node *leaf = this;
        while (not leaf->is_leaf())
          {
            leaf = leaf->get_left_child();
            assert(leaf != nullptr);
          }

        Tree_Node *root = leaf->lower_link();
        assert(root != nullptr);

        Dlink tree = CHILD_LIST(root)->cut_list(CHILD_LIST(this));
        tree.del();
        CHILD_LIST(parent)->insert(CHILD_LIST(p));
        p->set_is_leftmost(true);

        assert(p->get_parent() == parent);
      }

    this->set_is_leftmost(false);
    this->sibling.append(SIBLING_LIST(p));
  }

  /** Inserts p as the leftmost child of this.

      @param[in] p node to insert.
  */
  void insert_leftmost_child(Tree_Node *p) noexcept
  {
    if (p == nullptr)
      return;

    assert(CHILD_LIST(p)->is_empty());
    assert(SIBLING_LIST(p)->is_empty());
    assert(p->is_rightmost() and p->is_leftmost() and p->is_root() and p->is_leaf());

    p->set_is_root(false);
    if (this->is_leaf())
      {
        this->set_is_leaf(false);
        CHILD_LIST(this)->insert(CHILD_LIST(p));
      }
    else
      {
        Tree_Node *old_left_child = this->lower_link();
        Tree_Node *leaf = old_left_child;
        while (not leaf->is_leaf())
          leaf = leaf->get_left_child();

        Tree_Node *root = leaf->lower_link();
        Dlink subtree = CHILD_LIST(root)->cut_list(CHILD_LIST(old_left_child));
        subtree.del();
        CHILD_LIST(this)->insert(CHILD_LIST(p));
        SIBLING_LIST(old_left_child)->append(SIBLING_LIST(p));
        old_left_child->set_is_leftmost(false);
        p->set_is_rightmost(false);
        assert(p->get_right_sibling() == old_left_child);
        assert(old_left_child->get_left_sibling() == p);
      }
    assert(p->is_leftmost());
  }

  /** Inserts p as the rightmost child of this.

      @param[in] p node to insert.
  */
  void insert_rightmost_child(Tree_Node *p) noexcept
  {
    if (p == nullptr)
      return;

    assert(CHILD_LIST(p)->is_empty());
    assert(SIBLING_LIST(p)->is_empty());
    assert(p->is_rightmost() and p->is_leftmost() and p->is_root() and p->is_leaf());

    p->set_is_root(false);

    if (this->is_leaf())
      {
        this->set_is_leaf(false);
        CHILD_LIST(this)->insert(CHILD_LIST(p));
      }
    else
      {
        Tree_Node *old_right_child_node = this->lower_link()->left_link();
        old_right_child_node->set_is_rightmost(false);
        p->set_is_leftmost(false);
        SIBLING_LIST(old_right_child_node)->insert(SIBLING_LIST(p));
      }
  }

  /// join `tree` as subtree of root `this`
  Tree_Node *join(Tree_Node *tree)
  {
    assert(this->is_root());
    assert(tree != nullptr);
    assert(tree->is_root() and tree->is_leftmost() and tree->is_rightmost());

    tree->set_is_root(false);

    if (this->is_leaf())
      {
        assert(CHILD_LIST(this)->is_empty()); // it may have other trees beside
        this->set_is_leaf(false);
        CHILD_LIST(this)->splice(CHILD_LIST(tree));
      }
    else
      {
        Tree_Node *right_child = this->lower_link()->left_link();
        right_child->set_is_rightmost(false);
        tree->set_is_leftmost(false);
        SIBLING_LINK(right_child)->splice(SIBLING_LINK(tree));
      }

    return this;
  }

  /** Insert `tree` to the right of `this`

      Assuming that `this` is part of a forest, this method
      inserts `tree` to the right of this.

      Be careful with the fact that `tree` will not always be
      inserted as the rightmost tree, but as the tree to right of
      `this`.

      @param[in] tree the tree to insert
      @throw domain_error if tree is not root
  */
  void insert_tree_to_right(Tree_Node *tree)
  {
    if (tree == nullptr)
      return;

    ah_domain_error_if(not this->is_root()) << "\"this\" is not root";

    tree->set_is_leftmost(false);
    Tree_Node *old_next_tree = this->get_right_tree();
    if (old_next_tree != nullptr)
      {
        assert(not this->is_rightmost());
        tree->set_is_rightmost(false);
      }

    this->set_is_rightmost(false);
    SIBLING_LIST(this)->insert(SIBLING_LIST(tree));
  }

  /// Returns the tree to the left of this.
  Tree_Node *get_left_tree() const noexcept
  {
    if (is_leftmost())
      return nullptr;
    assert(not is_leftmost());
    return left_link();
  }

  /// Returns the tree to the right of this.
  Tree_Node *get_right_tree() const noexcept
  {
    if (is_rightmost())
      return nullptr;

    assert(not is_rightmost());
    return right_link();
  }

  /// Returns the rightmost tree of the forest containing this.
  /// Throws range_error if this is not the leftmost tree of the forest.
  Tree_Node *get_last_tree() const
  {
    ah_range_error_if(not is_leftmost()) << "\"this\" is not the leftmost tree in the forest";

    return left_link();
  }

  /// Return a list with this tree of the forest and those to its right; all
  /// of them, if this is the leftmost one
  template <template <typename> class Container = DynList>
  Container<Tree_Node *> trees() const
  {
    Container<Tree_Node *> ret;
    for (auto t = const_cast<Tree_Node *>(this); t != nullptr; t = t->get_right_tree())
      ret.append(t);
    return ret;
  }

  /// Visits each child of this and executes the operation on the child node.
  template <typename Operation>
  void for_each_child(Operation &op) const
  {
    for (Tree_Node *child = get_left_child(); child != nullptr; child = child->get_right_sibling())
      op(child);
  }

  template <typename Operation>
  void for_each_child(Operation &&op = Operation()) const
  {
    for_each_child<Operation>(op);
  }

  /// Returns a list with the child nodes of this.
  template <template <typename> class Container = DynList>
  Container<Tree_Node *> children_nodes() const
  {
    Container<Tree_Node *> ret_val;
    this->for_each_child([&ret_val](Tree_Node *p)
      {
        ret_val.append(p);
      });
    return ret_val;
  }

  /// Returns a list with the contents of the children of this.
  template <template <typename> class Container = DynList>
  Container<T> children() const
  {
    Container<T> ret_val;
    this->for_each_child([&ret_val](Tree_Node *p)
      {
        ret_val.append(p->get_key());
      });
    return ret_val;
  }

private:
  // Visits root and the nodes below it in preorder while op gives true;
  // false if op gave false. op takes a Tree_Node *, as the operations of
  // FunctionalMixin give it. A path can be as long as the tree is deep,
  // too long for recursion: the next node is found through the links.
  template <class Operation>
  static bool preorder(const Tree_Node *root, Operation &op)
  {
    if (root == nullptr)
      return true;

    auto *p = const_cast<Tree_Node *>(root);
    if (p->is_leaf())
      return op(p);

    while (true)
      {
        if (not op(p))
          return false;

        while (not p->is_leaf()) // down the first children, which go first
          {
            p = p->lower_link();
            if (not op(p))
              return false;
          }

        // the right sibling of p, or of its lowest ancestor below root
        // that has one; the first sibling, to which the circle of the
        // siblings of the last one goes back, gives the parent
        while (p->is_rightmost())
          {
            p = p->right_link()->upper_link();
            if (p == root)
              return true;
          }

        p = p->right_link();
      }
  }

public:
  /// Preorder traversal over all nodes executing op.
  template <class Operation>
  bool traverse(Operation op)
  {
    return preorder(this, op);
  }

  /// \overload
  /// From a const tree too, op receives `Tree_Node *`, as the operations of
  /// FunctionalMixin do; it must not change the tree.
  template <class Operation>
  bool traverse(Operation op) const
  {
    return const_cast<Tree_Node *>(this)->traverse(op);
  }

  template <class Op>
  bool level_traverse(Op op)
  {
    DynListQueue<Tree_Node *> q;
    q.put(this);
    while (not q.is_empty())
      {
        Tree_Node *p = q.get();
        if (not op(p))
          return false;
        p->for_each_child([&q](auto cptr)
          {
            q.put(cptr);
          });
      }
    return true;
  }

  /// \overload
  /// From a const tree too, op receives `Tree_Node *`; it must not change
  /// the tree.
  template <class Op>
  bool level_traverse(Op op) const
  {
    return const_cast<Tree_Node *>(this)->level_traverse(op);
  }

  // Note: for_each(), all(), exists(), maps(), filter(), foldl(),
  // fold(), partition(), take(), drop(), rev(), length() are now
  // provided by FunctionalMixin<Tree_Node<T>, Tree_Node<T>*>

  /** Iterator over the children of this

   */
  class Children_Iterator
  {
    Tree_Node *curr = nullptr;

  public:
    Children_Iterator(const Tree_Node &p) noexcept : curr(p.get_left_child()) {}

    Children_Iterator(Tree_Node &p) noexcept : curr(p.get_left_child()) {}

    Children_Iterator(Tree_Node *p) noexcept : curr(p->get_left_child()) {}

    Children_Iterator(const Children_Iterator &it) noexcept
      : curr(it.curr)
    {}

    [[nodiscard]] bool has_curr() const noexcept
    {
      return curr != nullptr;
    }

    Tree_Node *get_curr_ne() const noexcept
    {
      return curr;
    }

    Tree_Node *get_curr() const
    {
      ah_overflow_error_if(curr == nullptr) << "Children_Iterator::get_curr()";
      return get_curr_ne();
    }

    void next_ne() noexcept
    {
      curr = curr->get_right_sibling();
    }

    void next()
    {
      ah_overflow_error_if(curr == nullptr) << "Children_Iterator::next()";
      next_ne();
    }
  };

  Children_Iterator children_it() const
  {
    return Children_Iterator(*this);
  }

  /** @brief Adapter that exposes a node's children through an Iterator type.

      This small wrapper exists for generic iterator utilities that expect a
      container-like type with a nested `Iterator`, such as Pair_Iterator-based
      code. It does not own nodes and does not change the tree.
  */
  struct Children_Set
  {
    Children_Set(const Tree_Node &&) {}
    Children_Set(const Tree_Node &) {}
    /// Child iterator adapter used by generic iterator utilities.
    struct Iterator : public Children_Iterator
    {
      using Children_Iterator::Children_Iterator;
    };
  };

  /** Preorder iterator over a tree rooted at a Tree_Node.

      The iterator owns an explicit stack of pending children and visits nodes
      in root-before-children order. It does not own or copy tree nodes, so the
      underlying tree must outlive the iterator.
  */
  class Iterator
  {
    Tree_Node *root = nullptr;
    Tree_Node *curr = nullptr;
    std::ptrdiff_t pos = 0;
    DynListStack<Tree_Node *> s;

  public:
    using Item_Type = Tree_Node *;

    void swap(Iterator &it) noexcept
    {
      std::swap(root, it.root);
      std::swap(curr, it.curr);
      std::swap(pos, it.pos);
      s.swap(it.s);
    }

    Iterator(Tree_Node *r = nullptr) noexcept : root(r), curr(root)
    {
      // empty
    }

    Iterator(Tree_Node &root) : Iterator(&root) {}

    Iterator(const Iterator &it) : root(it.root), curr(it.curr), pos(it.pos), s(it.s)
    {
      // empty
    }

    Iterator(Iterator &&it) noexcept : root(nullptr), curr(nullptr), pos(0), s()
    {
      swap(it);
    }

    Iterator &operator = (Iterator it)
    {
      it.swap(*this);
      return *this;
    }

    void reset_first() noexcept
    {
      s.empty();
      pos = 0;
      curr = root;
    }

    [[nodiscard]] bool has_curr() const noexcept
    {
      return curr != nullptr;
    }

    Tree_Node *get_curr_ne() const noexcept
    {
      return curr;
    }

    Tree_Node *get_curr() const
    {
      ah_overflow_error_if(not has_curr()) << "Iterator overflow";
      return get_curr_ne();
    }

    void next_ne() noexcept
    {
      ++pos;
      Tree_Node *lchild = curr->get_left_child();
      if (lchild == nullptr)
        {
          if (s.is_empty())
            curr = nullptr;
          else
            curr = s.pop();

          return;
        }

      for (auto p = curr->get_right_child(); p != lchild; p = p->get_left_sibling())
        s.push(p);

      curr = lchild;
    }

    void next()
    {
      ah_overflow_error_if(not has_curr()) << "Iterator overflow";
      next_ne();
    }

    void end()
    {
      curr = nullptr;
      s.empty();
      pos = -1;
    }

    /// Return the current position of the iterator. Only valid if
    // has_curr() == true
    [[nodiscard]] size_t get_pos() const
    {
      return pos;
    }
  };

  Iterator get_it() const
  {
    return Iterator(const_cast<Tree_Node *>(this));
  }

  STL_ALEPH_ITERATOR(Tree_Node);
};

/** @brief Tree_Node variant with a virtual destructor.

    Use this type when nodes are extended polymorphically and may be deleted
    through a pointer to the base tree-node type. Plain Tree_Node keeps the
    non-virtual destructor for minimal overhead.

    @tparam T data type stored in each tree node.
    @ingroup Trees
*/
template <typename T>
struct Tree_Node_Vtl : public Tree_Node<T>
{
  virtual ~Tree_Node_Vtl() = default;
};

/** Copies the subtrees of the children of src as children of tgt.

    The children of a node are copied before the subtree of its first
    child, and the pairs of nodes go in preorder, as a recursion would take
    them. A path can be as long as the tree is deep, too long for
    recursion: the parent of a node is found through its left siblings and
    its first child.

    @param[in] src node whose subtrees are copied.
    @param[in] tgt node, without children, that takes the copies.
    @throw bad_alloc if there is not enough memory; anything that the copy
    of a key throws. Then tgt keeps the copies made so far.
    @ingroup Trees
*/
template <class Node>
static inline void clone_tree(Node *src, Node *tgt)
{
  Node *s = src, *t = tgt;
  while (true)
    {
      for (Node *c = s->get_left_child(); c != nullptr; c = c->get_right_sibling())
        t->insert_rightmost_child(new Node(c->get_key()));

      if (Node *child = s->get_left_child()) // its subtree goes first
        {
          s = child;
          t = t->get_left_child();
          continue;
        }

      // the right sibling of s, or of its lowest ancestor below src that
      // has one
      while (s != src and s->is_rightmost())
        {
          s = s->get_parent();
          t = t->get_parent();
        }

      if (s == src)
        return;

      s = s->get_right_sibling();
      t = t->get_right_sibling();
    }
}

/** Returns a copy of the tree rooted at root.

    @param[in] root root of the tree to copy; it may be nullptr.
    @return the root of the copy; nullptr if root is nullptr.
    @throw bad_alloc if there is not enough memory; anything that the copy
    of a key throws. Then nothing is left of the copy.
    @ingroup Trees
*/
template <class Node>
Node *clone_tree(Node *root)
{
  if (root == nullptr)
    return nullptr;

  Node *ret = new Node(root->get_key());
  try
    {
      clone_tree(root, ret);
    }
  catch (...)
    {
      destroy_tree(ret);
      throw;
    }

  return ret;
}

namespace tree_node_detail
{
  /// A node of a path that a traversal follows, and its position among
  /// its siblings
  template <class Node>
  struct Position
  {
    Node *node; ///< The node
    int index;  ///< Its position among its siblings
  };
} // namespace tree_node_detail

// Visits root and the nodes below it in preorder, as a recursion would.
// The ancestors of the visited node below root wait in a stack, with their
// positions: a path can be as long as the tree is deep, too long for
// recursion.
template <class Node>
static inline void __tree_preorder_traversal(Node *root, const int &level, const int &child_index,
                                             void (*visitFct)(Node *, int, int))
{
  Dfs_Stack<tree_node_detail::Position<Node>> path;
  Node *p = root;
  int depth = level, pos = child_index;
  while (true)
    {
      (*visitFct)(p, depth, pos);
      if (Node *child = p->get_left_child()) // its children go first
        {
          path.push(tree_node_detail::Position<Node>{p, pos});
          p = child;
          ++depth;
          pos = 0;
          continue;
        }

      // the right sibling of p, or of its lowest ancestor below root that
      // has one
      while (p != root and p->is_rightmost())
        {
          p = path.top().node;
          pos = path.top().index;
          path.pop();
          --depth;
        }

      if (p == root)
        return;

      p = p->get_right_sibling();
      ++pos;
    }
}

/** Preorder traversal of a tree.

    tree_preorder_traversal((root,visit) performs a preorder traversal
    over the tree rooted at root. If visitFct is specified,
    then for each visited node the function is invoked.

    The visit function has the following specification:

    void (*visitFct)(Node* p, int level, int pos)

    Where:
    -# p: pointer to the currently visited node.
    -# level: the level of p in the tree.
    -# child_index: index of p among its siblings.

    @param[in] root root of the tree to traverse.
    @param[in] visitFct pointer to the visit function.
    @see forest_preorder_traversal() tree_postorder_traversal()
    @see forest_postorder_traversal()
    @throw domain_error if root is not a root node of a tree.
    @throw bad_alloc if there is no memory for the ancestors of a node,
    which wait in a Dfs_Stack; the thread keeps up to 1 MiB of its room
    for its next stack.
    @ingroup Trees
*/
template <class Node>
inline void tree_preorder_traversal(Node *root, void (*visitFct)(Node *, int, int))
{
  ah_domain_error_if(not root->is_root()) << "root is not root";

  __tree_preorder_traversal(root, 0, 0, visitFct);
}

/** Preorder traversal of a forest.

    forest_preorder_traversal((root,visit) performs a preorder traversal
    over the forest whose first tree is root. If visitFct is specified,
    then for each visited node the function is invoked.

    The visit function has the following specification:

    void (*visitFct)(Node* p, int level, int pos)

    Where:
    -# p: pointer to the currently visited node.
    -# level: the level of p in the tree.
    -# child_index: index of p among its siblings.

    @param[in] root root of the first tree in the forest.
    @param[in] visitFct pointer to the visit function.
    @throw domain_error if root is not a root node of a tree.
    @throw bad_alloc if there is no memory for the ancestors of a node,
    which wait in a Dfs_Stack; the thread keeps up to 1 MiB of its room
    for its next stack.
    @see tree_preorder_traversal() tree_postorder_traversal()
    @see forest_postorder_traversal()
    @ingroup Trees
*/
template <class Node>
inline void forest_preorder_traversal(Node *root, void (*visitFct)(Node *, int, int))
{
  ah_domain_error_if(not root->is_root()) << "root is not root";

  for (int index = 0; root != nullptr; root = root->get_right_tree(), ++index)
    {
      assert(root->is_root());
      __tree_preorder_traversal(root, 0, index, visitFct);
    }
}

// Visits node and the nodes below it in postorder, as a recursion would.
// The ancestors of the visited node below node wait in a stack, with their
// positions: a path can be as long as the tree is deep, too long for
// recursion.
template <class Node>
static inline void __tree_postorder_traversal(Node *node, const int &level, const int &child_index,
                                              void (*visitFct)(Node *, int, int))
{
  Dfs_Stack<tree_node_detail::Position<Node>> path;
  Node *p = node;
  int depth = level, pos = child_index;
  while (true)
    {
      // down to the first leaf below p, whose visit goes first
      for (Node *child = p->get_left_child(); child != nullptr; child = p->get_left_child())
        {
          path.push(tree_node_detail::Position<Node>{p, pos});
          p = child;
          ++depth;
          pos = 0;
        }

      while (true)
        {
          (*visitFct)(p, depth, pos);
          if (p == node)
            return;

          if (not p->is_rightmost()) // the subtree of its right sibling
            break;

          // the last child: its parent goes next
          p = path.top().node;
          pos = path.top().index;
          path.pop();
          --depth;
        }

      p = p->get_right_sibling();
      ++pos;
    }
}

/** Postorder traversal of a tree.

    tree_postorder_traversal((root,visit) performs a postorder traversal
    over the tree rooted at root. If visitFct is specified,
    then for each visited node the function is invoked.

    The visit function has the following specification:

    void (*visitFct)(Node* p, int level, int pos)

    Where:
    -# p: pointer to the currently visited node.
    -# level: the level of p in the tree.
    -# child_index: index of p among its siblings.

    @param[in] root root of the tree to traverse.
    @param[in] visitFct pointer to the visit function.
    @see forest_preorder_traversal() tree_preorder_traversal()
    @see forest_postorder_traversal()
    @throw bad_alloc if there is no memory for the ancestors of a node,
    which wait in a Dfs_Stack; the thread keeps up to 1 MiB of its room
    for its next stack.
    @ingroup Trees
*/
template <class Node>
inline void tree_postorder_traversal(Node *root, void (*visitFct)(Node *, int, int))
{
  __tree_postorder_traversal(root, 0, 0, visitFct);
}

/** Postorder traversal of a forest.

    forest_postorder_traversal((root,visit) performs a postorder traversal
    over the forest whose first tree is root. If visitFct is specified,
    then for each visited node the function is invoked.

    The visit function has the following specification:

    void (*visitFct)(Node* p, int level, int pos)

    Where:
    -# p: pointer to the currently visited node.
    -# level: the level of p in the tree.
    -# child_index: index of p among its siblings.

    @param[in] root root of the tree to traverse.
    @param[in] visitFct pointer to the visit function.
    @see forest_preorder_traversal() tree_preorder_traversal()
    @see tree_postorder_traversal()
    @throw domain_error if root is not the root node of the leftmost tree
    of the forest.
    @throw bad_alloc if there is no memory for the ancestors of a node,
    which wait in a Dfs_Stack; the thread keeps up to 1 MiB of its room
    for its next stack.
    @ingroup Trees
*/
template <class Node>
inline void forest_postorder_traversal(Node *root, void (*visitFct)(Node *, int, int))
{
  ah_domain_error_if(not root->is_leftmost()) << "root is not the leftmost node of forest";

  ah_domain_error_if(not root->is_root()) << "root is not root";

  for (int index = 0; root != nullptr; root = root->get_right_sibling(), ++index)
    {
      assert(root->is_root());
      __tree_postorder_traversal(root, 0, index, visitFct);
    }
}

/** Returns true if t1 is equal to t2.

    The trees are equal if they have the same shape and eq takes as equal
    the keys of their nodes at the same places. The nodes go in preorder,
    as a recursion would take them: the keys of two nodes are compared
    before their numbers of children, and these before their subtrees. A
    path can be as long as the tree is deep, too long for recursion: the
    parent of a node is found through its left siblings and its first child.

    @param[in] t1 root of a tree; it may be nullptr.
    @param[in] t2 root of the other tree; it may be nullptr.
    @param[in] eq comparison of two keys.
    @return true if the trees are equal; two empty trees are.
    @throw anything that eq throws.
    @ingroup Trees
*/
template <class Node, class Eq>
inline bool are_tree_equal(Node *t1, Node *t2, Eq &eq)
{
  if (t1 == nullptr)
    return t2 == nullptr;

  if (t2 == nullptr)
    return false;

  Node *p = t1, *q = t2;
  while (true)
    {
      if (not eq(p->get_key(), q->get_key()))
        return false;

      Node *a = p->get_left_child(), *b = q->get_left_child();
      while (a != nullptr and b != nullptr) // as many children
        {
          a = a->get_right_sibling();
          b = b->get_right_sibling();
        }

      if (a != b)
        return false;

      if (Node *child = p->get_left_child()) // their subtrees go first
        {
          p = child;
          q = q->get_left_child();
          continue;
        }

      // the right siblings of p and q, or of their lowest ancestors that
      // have them
      while (p != t1 and p->is_rightmost())
        {
          p = p->get_parent();
          q = q->get_parent();
        }

      if (p == t1)
        return true;

      p = p->get_right_sibling();
      q = q->get_right_sibling();
    }
}

template <class Node, class Eq = std::equal_to<typename Node::key_type>>
inline bool are_tree_equal(Node *t1, Node *t2, Eq &&eq = Eq())
{
  return are_tree_equal<Node, Eq>(t1, t2, eq);
}

namespace tree_node_detail
{
  /* Frees root and every node below it. root has no parent nor siblings,
     and the nodes below it are not linked with others: the links among
     them, which are left as they are, need not keep the invariants of the
     class while they go. The roots of the subtrees that wait to go are kept
     in a list, by their sibling links: when a node goes, its children,
     which a circle of sibling links already joins, join the list as a
     whole. */
  // GCC 12 and on warn that the address of pending, a local list, is
  // stored in root, as the list links it; the list is empty again before
  // the function ends, so that nothing dangles. GCC 11 does not know the
  // warning.
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 12
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wdangling-pointer"
#endif
  template <class Node>
  void free_detached_tree(Node *root) noexcept
  {
    using Base = Tree_Node<typename Node::key_type>;

    Dlink pending;
    pending.append(SIBLING_LIST(root));
    while (not pending.is_empty())
      {
        auto *p = static_cast<Node *>(Base::sibling_to_Tree_Node(pending.remove_next()));
        if (not p->is_leaf())
          {
            Dlink children; // the header of the circle of the children of p
            children.wrap_header(SIBLING_LIST(p->get_left_child()));
            pending.concat_list(children);
          }
        delete p;
      }
  }
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 12
#  pragma GCC diagnostic pop
#endif

  /* Takes root, with the nodes below it, out of its tree, or out of its
     forest if root is a tree of one: what is left is as if root had not
     been inserted. If root is the leftmost child, its right sibling takes
     its place, and the spine of that sibling goes below the parent (see
     the class-level note); if root is the only child, the parent becomes
     a leaf. */
  template <class Node>
  void detach_tree(Node *root) noexcept
  {
    if (not root->is_root() and root->is_leftmost())
      {
        // root and its leftmost descendants leave the spine of the parent:
        // they are from root to the leaf at the bottom of the spine
        auto *parent = root->get_parent();
        Node *leaf = root;
        while (not leaf->is_leaf())
          leaf = static_cast<Node *>(leaf->get_left_child());

        Dlink *top = CHILD_LIST(leaf)->get_next(); // of the spine of parent
        Dlink below = top->cut_list(CHILD_LIST(root));
        below.del();

        if (IS_UNIQUE_SIBLING(root))
          parent->set_is_leaf(true);
        else
          {
            auto *next = root->get_right_sibling();
            next->set_is_leftmost(true);
            CHILD_LIST(parent)->splice(CHILD_LIST(next));
            SIBLING_LIST(root)->del();
          }
      }
    else if (not IS_UNIQUE_SIBLING(root))
      {
        // a sibling that is not the leftmost child, or a tree of a forest
        if (root->is_rightmost())
          root->get_left_sibling()->set_is_rightmost(true);
        if (root->is_leftmost())
          root->get_right_sibling()->set_is_leftmost(true);
        SIBLING_LIST(root)->del();
      }
  }
} // namespace tree_node_detail

/** Destroys (frees memory) the tree whose root is root.

    destroy_tree(root) frees all the memory occupied by the
    tree whose root is root. If root has a parent, the tree of the parent
    is left as if root had not been inserted in it; if root is a tree of
    a forest, it leaves the forest.

    The nodes are freed without recursion and without memory, so that the
    depth of the tree does not matter.

    @param[in] root root of the tree to be freed.
    @ingroup Trees
*/
template <class Node>
inline void destroy_tree(Node *root)
{
  if (root == nullptr)
    return;

  tree_node_detail::detach_tree(root);
  tree_node_detail::free_detached_tree(root);
}

/** Destroys (frees memory) the forest whose first tree is root.

    destroy_forest(root) frees all the memory occupied by the
    forest whose first tree has root as its root.

    @param[in] root root of the first tree of the forest
    to be destroyed.
    @throw domain_error if root is not the root node of the leftmost
    tree of the forest.
    @ingroup Trees
*/
template <class Node>
inline void destroy_forest(Node *root)
{
  if (root == nullptr)
    return;

  ah_domain_error_if(not root->is_leftmost()) << "root is not the leftmost tree of forest";

  ah_domain_error_if(not root->is_root()) << "root is not root";

  while (root != nullptr)  // traverse trees from left to right
    {
      Node *to_delete = root;                     // backup root
      root = (Node *) root->get_right_sibling();  // advance to next tree
      SIBLING_LIST(to_delete)->del();             // remove from tree list
      destroy_tree(to_delete);                    // delete the tree
    }
}

/** Computes the height of the tree root.

    @param[in] root tree root.
    @return height of the tree rooted at root.
    @ingroup Trees
*/
template <class Node>
size_t compute_height(Node *root)
{
  if (root == nullptr)
    return 0;

  // In preorder, with the depth of each node. A path can be as long as the
  // tree is deep, too long for recursion: the parent of a node is found
  // through its left siblings and its first child.
  size_t depth = 1, height = 1;
  Node *p = root;
  while (true)
    {
      if (auto *child = static_cast<Node *>(p->get_left_child()))
        {
          p = child;
          if (++depth > height)
            height = depth;
          continue;
        }

      // the right sibling of p, or of its lowest ancestor below root that
      // has one
      while (p != root and p->is_rightmost())
        {
          p = static_cast<Node *>(p->get_parent());
          --depth;
        }

      if (p == root)
        return height;

      p = static_cast<Node *>(p->get_right_sibling());
    }
}

// Follows the positions of path from idx on, a level at a time, from node
template <class Node>
static inline Node *__deway_search(Node *node, int path[], const int &idx, const size_t &size)
{
  for (int level = idx; node != nullptr; ++level)
    {
      ah_out_of_range_error_if(static_cast<size_t>(level) >= size) << "index out of maximum range";

      if (path[level] < 0)  // check whether the node has been reached
        return node;

      // advance to the child path[level]
      Node *child = node->get_left_child();
      for (int i = 0; i < path[level] and child != nullptr; ++i)
        child = child->get_right_sibling();

      node = child; // next level
    }

  return nullptr;
}

/** Returns a node of a forest given its Dewey number.

    deway_search(root,path,size) takes the Dewey number stored
    in path, of length size, and searches in the forest whose first
    tree is root for the node that corresponds to the given Dewey number.

    @param[in] root root of the first tree of the forest.
    The number ends in a negative item, as {1, 0, -1} for the first child
    of the second tree. search_deway() does not write it: after it, do
    `path[n] = -1`, in an array with room for it, and give `n + 1` here.

    @param[in] path array containing the Dewey number and its negative end.
    @param[in] size length of the Dewey number, its end included.
    @return pointer to the node corresponding to the given Dewey number;
    nullptr if it does not exist,
    @throw out_of_range if the first size items have no negative one, and
    the nodes that they lead to exist.
    @ingroup Trees
*/
template <class Node>
inline Node *deway_search(Node *root, int path[], const size_t &size)
{
  for (int i = 0; root != nullptr; i++, root = root->get_right_sibling())
    if (path[0] == i)
      return __deway_search(root, path, 1, size);

  return nullptr;
}

template <class Node, class Equal>
inline static Node *__search_deway(Node *root, const typename Node::key_type &key,
                                   const size_t &current_level, int deway[], const size_t &size,
                                   size_t &n);

/** Searches key in a forest and computes the Dewey number of the
    node containing the key.

    search_deway(root,key,deway,n) searches in the forest
    whose first tree is root a node containing the key.
    If the node is found, then the routine stores in deway[]
    the Dewey number of the found node.

    The search is performed using the equality criterion Equal()().

    @param[in] root root of the first tree of the forest.
    @param[in] key key to search.
    @param[out] deway array that stores the Dewey number.
    @param[in] size maximum length of the Dewey number.
    @param[out] n length of the computed Dewey number (if the node is
    found), without the negative end that deway_search() asks for.
    @return pointer to the node containing key;
    nullptr if there is no node with key,
    @throw overflow_error if size is not sufficient to store the Dewey sequence.
    @ingroup Trees
*/
template <class Node, class Equal = Aleph::equal_to<typename Node::key_type>>
inline Node *search_deway(Node *root, const typename Node::key_type &key, int deway[],
                          const size_t &size, size_t &n)
{
  n = 1;  // initial length value of the Dewey number

  ah_overflow_error_if(size < n) << "there is no enough space for deway array";

  for (int i = 0; root != nullptr; i++, root = root->get_right_sibling())
    {
      deway[0] = i;
      Node *result = __search_deway<Node, Equal>(root, key, 0, deway, size, n);
      if (result != nullptr)
        return result;
    }

  return nullptr;
}

// Searches key in preorder below root, as a recursion would; deway holds
// the positions of the nodes of the path. A path can be as long as the
// tree is deep, too long for recursion: the parent of a node is found
// through its left siblings and its first child.
template <class Node, class Equal>
inline static Node *__search_deway(Node *root, const typename Node::key_type &key,
                                   const size_t &current_level, int deway[], const size_t &size,
                                   size_t &n)
{
  ah_overflow_error_if(current_level >= size) << "there is no enough space for deway array";

  if (root == nullptr)
    return nullptr;

  Node *p = root;
  size_t level = current_level;
  while (true)
    {
      if (Equal()(p->get_key(), key))
        {
          n = level + 1;  // length of the deway array
          return p;
        }

      if (Node *child = p->get_left_child()) // its children go first
        {
          ah_overflow_error_if(level + 1 >= size) << "there is no enough space for deway array";
          deway[level + 1] = 0;
          p = child;
          ++level;
          continue;
        }

      // the right sibling of p, or of its lowest ancestor below root that
      // has one
      while (p != root and p->is_rightmost())
        {
          p = p->get_parent();
          --level;
        }

      if (p == root)
        return nullptr;

      p = p->get_right_sibling();
      ++deway[level];
    }
}

namespace tree_node_detail
{
  /// A node of a forest and its node in the binary tree
  template <class TNode, class BNode>
  struct Bin_Pair
  {
    TNode *tnode; ///< The node of the forest
    BNode *bnode; ///< Its node in the binary tree
  };

  /// Frees the binary tree root without recursion nor memory: a node with
  /// a left child turns into the right child of that child first
  template <class BNode>
  void free_bin_tree(BNode *root) noexcept
  {
    while (root != BNode::NullPtr)
      if (LLINK(root) != BNode::NullPtr)
        {
          BNode *left = LLINK(root);
          LLINK(root) = RLINK(left);
          RLINK(left) = root;
          root = left;
        }
      else
        {
          BNode *right = RLINK(root);
          delete root;
          root = right;
        }
  }
} // namespace tree_node_detail

/** Converts a forest to its equivalent binary tree.

    forest_to_bin(root) takes a forest derived from Tree_Node
    and converts it to its equivalent binary tree.

    The routine takes two type parameters:
    -# TNode: tree type based on Tree_Node.
    -# BNode: binary tree type based on BinNode.

    The procedure assumes that both types share the same key type.

    The binary nodes are made in preorder, as a recursion would make them.
    A path can be as long as the forest is deep, too long for recursion,
    and the right siblings of a node as many as the nodes.

    @param[in] root root of the first tree belonging to
    the forest to convert.
    @return root of the binary tree equivalent to the given forest.
    @throw bad_alloc if there is not enough memory; anything that the copy
    of a key throws. Then nothing is left of the binary tree.
    @see bin_to_forest()
    @ingroup Trees
*/
template <class TNode, class BNode>
BNode *forest_to_bin(TNode *root)
{
  if (root == nullptr)
    return BNode::NullPtr;

  auto *result = new BNode(root->get_key());
  try
    {
      // The nodes of the path whose right siblings wait, with their
      // binary nodes
      Dfs_Stack<tree_node_detail::Bin_Pair<TNode, BNode>> path;
      TNode *p = root;
      BNode *b = result;
      while (true)
        {
          if (TNode *child = p->get_left_child()) // its children go first
            {
              auto *bchild = new BNode(child->get_key());
              LLINK(b) = bchild;
              path.push(tree_node_detail::Bin_Pair<TNode, BNode>{p, b});
              p = child;
              b = bchild;
              continue;
            }

          // the right sibling of p, or of its lowest ancestor that has one
          while (p->is_rightmost() and not path.is_empty())
            {
              p = path.top().tnode;
              b = path.top().bnode;
              path.pop();
            }

          if (p->is_rightmost())
            return result;

          TNode *sibling = p->get_right_sibling();
          auto *bsibling = new BNode(sibling->get_key());
          RLINK(b) = bsibling;
          p = sibling;
          b = bsibling;
        }
    }
  catch (...)
    {
      tree_node_detail::free_bin_tree(result);
      throw;
    }
}

template <class TNode, class BNode>
inline static void insert_child(BNode *lnode, TNode *tree_node)
{
  if (lnode == BNode::NullPtr)
    return;

  auto *child = new TNode(KEY(lnode));
  tree_node->insert_leftmost_child(child);
}

template <class TNode, class BNode>
inline static void insert_sibling(BNode *rnode, TNode *tree_node)
{
  if (rnode == BNode::NullPtr)
    return;

  auto *sibling = new TNode(KEY(rnode));
  tree_node->insert_right_sibling(sibling);
}

// Makes the children and the right siblings of troot from the subtrees of
// broot, in the order of a recursion. The binary nodes whose right
// subtrees wait for their left ones are kept in a stack, with the nodes
// made of them: a path can be as long as the binary tree is deep, too long
// for recursion.
template <class TNode, class BNode>
inline static void bin_to_tree(BNode *broot, TNode *troot)
{
  if (broot == BNode::NullPtr)
    return;

  Dfs_Stack<tree_node_detail::Bin_Pair<TNode, BNode>> pending;
  BNode *b = broot;
  TNode *t = troot;
  while (true)
    {
      if (LLINK(b) != BNode::NullPtr) // the left subtree goes first
        {
          insert_child(LLINK(b), t);
          pending.push(tree_node_detail::Bin_Pair<TNode, BNode>{t, b});
          t = t->get_left_child();
          b = LLINK(b);
          continue;
        }

      // the right subtree of b, or of the lowest one that waits
      while (RLINK(b) == BNode::NullPtr)
        {
          if (pending.is_empty())
            return;

          t = pending.top().tnode;
          b = pending.top().bnode;
          pending.pop();
        }

      insert_sibling(RLINK(b), t);
      t = t->get_right_sibling();
      b = RLINK(b);
    }
}

/** Converts a binary tree to its equivalent forest.

    bin_to_forest(root) takes a binary tree derived from BinNode
    and converts it to its equivalent forest.

    The routine takes two type parameters:
    -# TNode: tree type based on Tree_Node.
    -# BNode: binary tree type based on BinNode.

    The procedure assumes that both types share the same key type.

    The nodes are made in the order of a recursion. A path can be as long
    as the binary tree is deep, too long for recursion.

    @param[in] broot root of the binary tree to convert.
    @return root of the first tree equivalent to the given binary tree.
    @throw bad_alloc if there is not enough memory; anything that the copy
    of a key throws. Then nothing is left of the forest.
    @see forest_to_bin()
    @ingroup Trees
*/
template <class TNode, class BNode>
inline TNode *bin_to_forest(BNode *broot)
{
  if (broot == BNode::NullPtr)
    return nullptr;

  auto *troot = new TNode(KEY(broot));
  try
    {
      bin_to_tree(broot, troot);
    }
  catch (...)
    {
      destroy_forest(troot);
      throw;
    }

  return troot;
}

}  // end namespace Aleph

#endif  // TPL_TREE_H
