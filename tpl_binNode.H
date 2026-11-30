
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


/** @file tpl_binNode.H
 *  @brief Basic binary tree node definitions.
 *
 *  This file provides the fundamental binary tree node templates including
 *  `BinNode` (basic node) and `BinNodeVtl` (node with virtual destructor).
 *  These serve as building blocks for all binary tree implementations.
 *
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_BINNODE_H
# define TPL_BINNODE_H

# include <iostream>
# include <stdexcept>
# include <type_traits>
# include <utility>
# include <ahDefs.H>
# include <ahAssert.H>
 # include <ah-errors.H>

/** \addtogroup Trees
    @{

    General convention for binary trees
    -----------------------------------

    In `Aleph-w` (\f$\aleph_\omega\f$) the binary trees are managed by
    nodes, not by the keys that these contain. Many tree operations,
    concretely those modifying them, take as parameters nodes. For
    example, ig you have a binary search `tree` of integers, and you
    want to insert 10, then you must first allocate the node, put it the
    key and then insert into the tree. Some such as:

    Bintree<int>::Node * p = new Bintree<int>::Node(10);
    tree.insert(p);

    This usage is some complicated and tedious most of the
    time. However, it simplifies enormously the tree algorithms, since
    these do not need to worry by memory management. Eventually, it
    could also simplificate the user's life and definitively improve the
    performance. Suppose for example that you have two trees, and you
    need to remove a key from one and insert it into the another. In
    this case you could do as follows:

    auto ptr = tree.remove(10); // remove node with 10 and return ptr
    tree2.insert(ptr);

    If the tree managed the memory, then the removal from `tree1` would
    perform a `delete`. Afterward, in order to insert 10 into `tree2` it
    would be need to allocate the node, copy it the 10 and insert it
    into the tree. As you see

    If this sound some complicated, do not worry. `Aleph-w`
    (\f$\aleph_\omega\f$) exports other interfaces that wrappers and
    automatize the memory management.

    Extension by inheritance
    ------------------------

    Another advantage of `Aleph-w` (\f$\aleph_\omega\f$) approach for
    binary trees is that it allows to extend the data contained in the
    nodes by inheritance. Suppose that you search by a integer value,
    but that you have several types of data. Consider for example
    `Student` and `Professor` classes, then you could do:

    Professor_Node : public BinTree<int>::Node { ... };
    Student_Node : public BinTree<int>::Node { ... };

    Since that tree operations are by `BinTree<int>::Node`, you could then
    insert student and professors nodes, and eventually other derived
    types, without need of change your insertion code. Of course,
    specific code related to a specific class will need to cast from
    `BinTree<int>::Node` to the correspondent derived class for some
    operations.

    Virtual Destructors
    -------------------

    If you use the technique explained above and the derived class is
    enough complex, then perhaps you need to call to the destructor of
    derived class when you perform `delete` on a node pointer. In this
    case, you need that the destructor of `BinTree<int>::Node` is
    virtual. In this situation you must use `BinTreeVtl<int>` in order
    to indicate that the node destructor is virtual.

    The same approach is used for the remainder of binary trees: `Avl`,
    `Splay`, ...

    This separation is desirable because if you know that do not need to
    call to the derived destructor, then you can save memory by using
    nodes with simple destructors.

    @}
*/


namespace Aleph
{
  namespace bin_node_detail
  {
    /** @brief Whether building a `Key` by default throws nothing.
     *
     *  A `std::pair`, the key of the nodes of a map, is looked into: its
     *  default constructor builds its two members by default and nothing
     *  else, but the one of libstdc++ is not declared `noexcept`, and
     *  those of libc++ and of the library of MSVC are.
     *
     *  @tparam Key The type of the key of a node.
     */
    template <typename Key>
    inline constexpr bool nothrow_default_key_v =
      std::is_nothrow_default_constructible_v<Key>;

    /// A pair is built by default without throwing when its two members are
    template <typename First, typename Second>
    inline constexpr bool nothrow_default_key_v<std::pair<First, Second>> =
      nothrow_default_key_v<First> and nothrow_default_key_v<Second>;

    /** @brief The type of the key of a node, as its `get_key()` gives it.
     *  @tparam Node The type of the nodes of a tree.
     */
    template <class Node>
    using key_of_t = std::remove_cvref_t<decltype(std::declval<Node &>().get_key())>;

    /** @brief Whether a node is built without throwing from the key of
     *         another node, which is moved.
     *
     *  Its `get_key()` and its construction from a key that is moved
     *  cannot throw. Those of the nodes of the library cannot, but a node
     *  of the user may have a `get_key()` that throws.
     *
     *  @tparam Node The type of the nodes of a tree.
     */
    template <class Node>
    inline constexpr bool nothrow_from_key_of_v =
      noexcept(std::declval<Node &>().get_key()) and
      std::is_nothrow_constructible_v<Node, key_of_t<Node> &&>;

    /** @brief Whether header_from() builds a header node without throwing.
     *
     *  It does when the node is built by default without throwing, or
     *  when it is built without throwing from the key of another node.
     *
     *  @tparam Node The type of the nodes of a tree.
     */
    template <class Node>
    inline constexpr bool nothrow_header_from_v =
      std::is_nothrow_default_constructible_v<Node> or nothrow_from_key_of_v<Node>;

    /** @brief Builds a header node of a tree that takes the nodes of
     *         another tree.
     *
     *  A header node is a node, and so it holds a key, which no tree
     *  reads. A tree that is built empty builds that node by default, and
     *  with it its key and its control data. A tree that takes the place
     *  of another builds no key, if it can:
     *
     *  | Default construction of the node | Construction from the key of `other`, moved | The key of the header |
     *  |---|---|---|
     *  | cannot throw | any | built by default |
     *  | may throw | cannot throw | that of `other`, moved |
     *  | may throw | may throw | built by default |
     *
     *  The node built by default builds its key and its control data by
     *  default; the one built from a key builds its control data by
     *  default too. With the nodes of the library, whose control data are
     *  built without throwing, the rows go by the key: no key is built,
     *  and nothing is allocated, with a key whose default construction
     *  allocates and whose move does not, as an `Array`; and a key that is
     *  built by default without throwing is built as it always was. In
     *  the second row, `other` keeps a key that was moved from, which
     *  nobody reads either.
     *
     *  @tparam Node The type of the nodes of the tree.
     *  @param[in,out] other The same header node of the tree to move from.
     *  @return The header node, with its two links to `Node::NullPtr` and
     *          the control data of a node built by default.
     *  @throw What the default construction of the node throws, in the
     *         third row: that of its key or of its control data. Nothing
     *         in the other two.
     */
    template <class Node>
    [[nodiscard]] Node header_from([[maybe_unused]] Node & other)
      noexcept(nothrow_header_from_v<Node>)
    {
      if constexpr (std::is_nothrow_default_constructible_v<Node> or
                    not nothrow_from_key_of_v<Node>)
        return Node();
      else
        return Node(std::move(other.get_key()));
    }

    /** @brief What a tree that takes the nodes of another takes of its
     *         comparison criteria.
     *
     *  The criteria to copy, from a const one if they have that copy, or
     *  else from one that is not const: the tree to move from keeps its
     *  own, and takes nodes again in the same order. Criteria that cannot
     *  be copied are moved, and that tree keeps criteria that were moved
     *  from.
     *
     *  @tparam Compare The type of the comparison criteria.
     *  @param[in,out] cmp The comparison criteria of the tree to move from.
     *  @return `cmp`: a reference to const, or to non-const, to copy it,
     *          or an rvalue, to move it.
     */
    template <class Compare>
    [[nodiscard]] constexpr decltype(auto) compare_to_take(Compare & cmp) noexcept
    {
      if constexpr (std::is_copy_constructible_v<Compare>)
        return static_cast<const Compare &>(cmp);
      else if constexpr (std::is_constructible_v<Compare, Compare &>)
        return static_cast<Compare &>(cmp);
      else
        return std::move(cmp);
    }

    /** @brief Whether a tree takes without throwing the comparison
     *         criteria that compare_to_take() gives it.
     *  @tparam Compare The type of the comparison criteria of a tree.
     */
    template <class Compare>
    inline constexpr bool nothrow_compare_taken_v =
      std::is_nothrow_constructible_v<Compare,
                                      decltype(compare_to_take(std::declval<Compare &>()))>;
  } // namespace bin_node_detail

  struct Empty_Node
  {
    Empty_Node() = default;

    explicit Empty_Node(SentinelCtor) noexcept
    { /* empty */
    }

    static void reset() noexcept
    { /* empty */
    }

    static Empty_Node &get_data()
    {
      ah_domain_error() << "Empty_Node has no data";
# if defined(__GNUC__) || defined(__clang__)
      __builtin_unreachable();
# elif defined(_MSC_VER)
      __assume(0);
# endif
    }
  };

# define INIT_CLASS_BINNODE(Name, height, Control_Data)               \
  template <typename Key>                                             \
  class Name : public Control_Data                                    \
  {                                                                   \
public:                                                               \
 static const size_t MaxHeight = height;                              \
 static Name * const NullPtr;                                         \
 typedef Key key_type;                                                \
 typedef Key Key_Type;                                                \
                                                                      \
private:                                                              \
                                                                      \
 Key    key = Key();                                                  \
 Name * lLink;                                                        \
 Name * rLink;                                                        \
                                                                      \
public:                                                               \
                                                                      \
 Key & get_key() noexcept { return key; }                             \
 const Key & get_key() const noexcept { return key; }                 \
 Name *& getL() noexcept { return lLink; }                            \
 Name *& getR() noexcept { return rLink; }                            \
 const Name * getL() const noexcept { return lLink; }                 \
 const Name * getR() const noexcept { return rLink; }                 \
 Name(const Key& k)                              \
   : key(k), lLink(NullPtr), rLink(NullPtr)                           \
 {                                                                    \
   static_assert(std::is_copy_constructible<Key>::value,              \
                 "No copy constructor for Key");                      \
 }                                                                    \
 /* noexcept as the move of Key and the default construction of the   \
    base: a key without a move constructor is copied, and what that   \
    copy, or a base given to the macro, throws must reach the caller */ \
 Name(Key && k)                                                       \
   noexcept(std::is_nothrow_move_constructible_v<Key> and             \
            std::is_nothrow_default_constructible_v<Control_Data>)    \
   : key(std::move(k)), lLink(NullPtr), rLink(NullPtr)                \
 {                                                                    \
   static_assert(std::is_move_constructible<Key>::value,              \
                 "No move constructor for Key");                      \
 }                                                                    \
 Name(const Control_Data & control_data, const Key & k)               \
   : Control_Data(control_data),                                      \
     key(k), lLink(NullPtr), rLink(NullPtr)                           \
 {                                                                    \
   /* Empty */                                                        \
 }                                                                    \
 Name(const Name & node)                          \
   : Control_Data(node),                                              \
     key(node.key), lLink(NullPtr), rLink(NullPtr)                    \
 {                                                                    \
   /* Empty */                                                        \
 }                                                                    \
 Name(Name && node)                                                   \
   : Control_Data(std::move(static_cast<Control_Data &>(node))),      \
     key(std::move(node.key)), lLink(NullPtr), rLink(NullPtr)         \
 {                                                                    \
   /* Empty */                                                        \
 }                                                                    \
 /* noexcept as the default construction of Key, which this builds, \
    and the copy of the base, which a base given to the macro may     \
    make throw */                                                     \
 Name(const Control_Data & control_data)                              \
   noexcept(Aleph::bin_node_detail::nothrow_default_key_v<Key> and    \
            std::is_nothrow_copy_constructible_v<Control_Data>) :     \
   Control_Data(control_data),                                        \
   lLink(NullPtr), rLink(NullPtr)                                     \
 {                                                                    \
   /* Empty */                                                        \
 }                                                                    \
 /* noexcept as the default construction of Key, which this builds, \
    and that of the base. That of a std::pair is seen in its members */ \
 Name()                                                               \
   noexcept(Aleph::bin_node_detail::nothrow_default_key_v<Key> and    \
            std::is_nothrow_default_constructible_v<Control_Data>)    \
 : lLink(NullPtr), rLink(NullPtr)                                     \
 {                                                                    \
   static_assert(std::is_default_constructible<Key>::value,           \
                 "No default constructor for Key");                   \
 }                                                                    \
 void reset() noexcept                                                \
 {                                                                    \
   Control_Data::reset();                                             \
   rLink = lLink = NullPtr;                                           \
 }                                                                    \
 static Name * key_to_node(Key & __key) noexcept                      \
 {                                                                    \
   const size_t offset = __builtin_offsetof(Name, key);               \
   char * addr = reinterpret_cast<char *>(&__key);                    \
   return reinterpret_cast<Name *>(addr - offset);                    \
 }


  /** Specify tree node for a binary tree.

      `DECLARE_BINNODE(Name, height, Control_Data)` generates two
      classes of binary nodes called `Name` and `NameVtl`,
      respectevely. The only difference is expressed by the fact that
      for `NameVtl` its destructor is virtual.

      Each node has an attribute called `key`, accessible through
      `KEY(p)` or `p->get_key()`, where `p` is a pointer to the node.

      A binary node has two static attributes:

      -# `NullPtr` which represents to the empty tree
      -# `MaxHeight`: an estimated value of maximum height of tree. This
      value is used as helper for recursive and stack based
      algorithms for allocate enough stack space.

      @param Name the name of class defining the node.
      @param height maximum height that could have the tree
      @param Control_Data control data according to tree type
      @see DECLARE_BINNODE_SENTINEL
      @ingroup Trees
  */
# define DECLARE_BINNODE(Name, height, Control_Data)                    \
  INIT_CLASS_BINNODE(Name, height, Control_Data)                        \
};                                                                      \
  template <typename Key> Name<Key> * const Name<Key>::NullPtr = nullptr; \
  INIT_CLASS_BINNODE(Name##Vtl, height, Control_Data)                   \
  virtual ~Name##Vtl() { /* empty */ }                                  \
};                                                                      \
  template <typename Key> Name##Vtl<Key> *                              \
  const Name##Vtl<Key>::NullPtr = nullptr


  /**  Specify tree node for a binary tree.

       `DECLARE_BINNODE_SENTINEL(Name, height, Control_Data)` generates
       two classes of binary nodes called `Name` and `NameVtl`,
       respectively. The only difference is expressed by the fact that
       for `NameVtl` its destructor is virtual.

       In this version, a special static member called `sentinel_node` is
       declared. In this context, a sentinel node is a node representing
       the empty tree whose state is initialized by the call to
       `Control_Data(sentinelCtor)`.

       The two classes have a public constructor that takes
       `sentinelCtor`, which builds a node with the control data of the
       sentinel and a key built by default: a tree builds so the header
       node that one of its operations needs, as the splay of
       `Splay_Tree_Rk` does. It was private in `NameVtl`, so that
       `Splay_Tree_Rk_Vtl` did not compile when a node was inserted,
       searched or removed.

       Each node has an attribute called `key`, accessible through
       `KEY(p)` or `p->get_key()`, where `p` is a pointer to the node.

       A binary node has two static attributes:

       -# `NullPtr` which represents to the empty tree
       -# `MaxHeight`: an estimated value of maximun height of tree. This
       value is used as helper for recursive and stack based
       algorithms for allocate enough stack space.

       @param Name the name of class defining the node.
       @param height maximun height that could have the tree
       @param Control_Data control data according to tree type

       @see DECLARE_BINNODE
       @ingroup Trees
  */
# define DECLARE_BINNODE_SENTINEL(Name, height, Control_Data)       \
  INIT_CLASS_BINNODE(Name, height, Control_Data)                    \
  Name(SentinelCtor) :                                              \
  Control_Data(sentinelCtor), lLink(NullPtr), rLink(NullPtr) {}     \
  static Name sentinel_node;                                        \
};                                                                  \
  template <typename Key>                                           \
  Name<Key> Name<Key>::sentinel_node(sentinelCtor);                 \
  template <typename Key>                                           \
  Name<Key> * const Name<Key>::NullPtr = &Name<Key>::sentinel_node;    \
  INIT_CLASS_BINNODE(Name##Vtl, height, Control_Data)               \
  virtual ~Name##Vtl() { /* empty */ }                              \
 Name##Vtl(SentinelCtor) :                                          \
 Control_Data(sentinelCtor), lLink(NullPtr), rLink(NullPtr) {}      \
 static Name##Vtl sentinel_node;                                    \
};                                                                  \
  template <typename Key>                                           \
  Name##Vtl<Key> Name##Vtl<Key>::sentinel_node(sentinelCtor);       \
  template <typename Key>                                           \
  Name##Vtl<Key> * const Name##Vtl<Key>::NullPtr =                  \
    &Name##Vtl<Key>::sentinel_node

  /** Return a pointer to left subtree
      @ingroup Trees
  */
  template <class Node>
  constexpr inline Node *&LLINK(Node *p) noexcept
  {
    return p->getL();
  }

  template <class Node>
  constexpr inline const Node *LLINK(const Node *p) noexcept
  {
    return p->getL();
  }

  /** Return the right tree of p

      @ingroup Trees
  */
  template <class Node>
  constexpr inline Node *&RLINK(Node *p) noexcept
  {
    return p->getR();
  }

  template <class Node>
  constexpr inline const Node *RLINK(const Node *p) noexcept
  {
    return p->getR();
  }

  /** Return a modifiable reference to the key stored in the node.

      @ingroup Trees
  */
  template <class Node>
  constexpr inline
  typename Node::Key_Type &KEY(Node *p) noexcept
  {
    return p->get_key();
  }

  template <class Node>
  constexpr inline
  const typename Node::Key_Type &KEY(const Node *p) noexcept
  {
    return p->get_key();
  }

  template <class Node>
  struct node_traits
  {
    using node_type = Node;
    using key_type = typename Node::Key_Type;

    static constexpr node_type * null() noexcept { return node_type::NullPtr; }

    static constexpr node_type *& left(node_type * p) noexcept { return p->getL(); }
    static constexpr node_type *& right(node_type * p) noexcept { return p->getR(); }

    static const node_type * left(const node_type * p) noexcept { return p->getL(); }
    static const node_type * right(const node_type * p) noexcept { return p->getR(); }

    static key_type & key(node_type * p) noexcept { return p->get_key(); }
    static const key_type & key(const node_type * p) noexcept { return p->get_key(); }
  };

  /** \brief Node for binary search tree

      \class BinNode

      @ingroup Trees
      @ingroup Trees
  */
  DECLARE_BINNODE(BinNode, 2048, Empty_Node);
} // end namespace Aleph
# endif
