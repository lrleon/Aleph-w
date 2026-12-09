/*
  Aleph-w: Data structures & Algorithms
  Copyright (c) 2026 Leandro Rabindranath Leon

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

/** @file strict_aliasing_nodes_test.cc
 *  @brief Tests of the link accessors of the nodes built under the rules of
 *         strict aliasing.
 *
 *  The link classes (`Slinknc`, `Slink`, `Slink_Nc` and `Dlink`) store their
 *  links as pointers to the link class. The nodes built on them
 *  (`Snodenc<T>`, `Snode<T>`, `Snode_Nc<T>` and `Dnode<T>`) give access to
 *  those links, by reference, as pointers to the node. Under
 *  `-fstrict-aliasing` a compiler assumes that an access through a "pointer
 *  to node" does not touch a "pointer to link": GCC 11 and 13 to 16 at `-O2`
 *  kept a link in a register across a write of it through the other type,
 *  or dropped the write. The type of the references that the accessors
 *  return is now marked with `ALEPH_MAY_ALIAS` (see ah-aliasing.H).
 *  With GCC and Clang, Tests/CMakeLists.txt builds this file with
 *  `-O2 -fstrict-aliasing` in every build type.
 *
 *  A link is reached in these ways:
 *
 *  -# by the functions of the link class (`insert()`, `remove_next()`, ...),
 *     and by its accessor used at once;
 *  -# through a reference to "pointer to link" that the program holds;
 *  -# through the accessor of the node, used at once;
 *  -# as a member, from a class derived from the node.
 *
 *  Two accesses to one link, of which one is of the third kind and the
 *  other is not, are a pair that the compiler could tell apart by type.
 *  The dimensions, and the classes that cover each one:
 *
 *  - Accessor: the ten that return a reference: `get_next()` and
 *    `get_first()` of `Snodenc`, `get_next()` of `Snode` and of `Snode_Nc`,
 *    and `get_next()`, `get_prev()`, `get_first_ne()`, `get_last_ne()`,
 *    `get_first()` and `get_last()` of `Dnode`. Each one is a type of the
 *    typed suite.
 *  - What the accessor does, and what the other access does: it reads what
 *    the other one wrote, or it writes what the other one reads.
 *  - The other access: of the first kind (an insertion, a removal, a read),
 *    of the second, or of the fourth, which only `Slink`, `Slink_Nc` and
 *    `Dlink` allow: the link of `Slinknc` is private.
 *  - Where the two accesses are: in one function, where the compiler could
 *    reuse a value that it read or forward one that it wrote; in a function
 *    and in one that it calls, which is not inlined, where it could drop a
 *    write that the other function seems not to read; and in a loop, out of
 *    which it could move a read.
 *  - How the result of the accessor is used: at once, at each access; or
 *    through a reference that keeps its mark, declared with `Link_Alias`
 *    or with `decltype` of the call. A reference declared with `auto`, or
 *    as a reference to a pointer to node, be it a variable or the
 *    parameter of a function, does not keep it, and is not tested: nothing
 *    can be asked of an access through it.
 *  - Size: one link, a list of three nodes walked by 1, 2 and 3 links, and
 *    every count of insertions from 0 to 8 in the loop.
 *
 *  Each test is named after its accessor:
 *  `StrictAliasingLinks/<node>_<accessor>.<case>`.
 *
 *  Before the mark, every case failed with GCC 11 and 13 to 16 for some
 *  accessor, and most of them with Clang 20 and 22 too; none with Clang 14
 *  or 18. No compiler failed in 13 cells of the matrix, all of them of
 *  `Dnode::get_first()` and `get_last()`, the two accessors that first
 *  check `is_empty()` and throw if it holds.
 */
# include <cstddef>
# include <string>
# include <utility>

# include <gtest/gtest.h>

# include <htlist.H>
# include <tpl_snode.H>
# include <tpl_snode_nc.H>
# include <tpl_dnode.H>

using namespace Aleph;

#if defined(__GNUC__) || defined(__clang__)
# define ALEPH_TEST_NOINLINE [[gnu::noinline]]
# define ALEPH_TEST_ALWAYS_INLINE [[gnu::always_inline]] inline
#else
# define ALEPH_TEST_NOINLINE
# define ALEPH_TEST_ALWAYS_INLINE inline
#endif

namespace
{
  // A type of the suite: a node, one accessor of one of its links, and the
  // functions of its link class that touch that same link.
  //   Name: the name of the type; NodeT: the node; BaseT: its link class
  //   ACC(p): the accessor of the node, on the node *p
  //   BASE_ACC(b): the accessor of the link class for that link, on the link *b
  //   PUT(b, q): the insertion that makes q the node that the link of *b names
  //   TAKE(b): the removal of the node that the link of *b names
  //   MEMBER: the name of the link as a member of the link class
  //   RAW: 1 if a class derived from the node can name that member
# define ALEPH_LINK_TYPE(Name, NodeT, BaseT, ACC, BASE_ACC, PUT, TAKE,  \
                         MEMBER, RAW)                                   \
  struct Name                                                           \
  {                                                                     \
    using Node = NodeT; /**< The node */                                \
    using Base = BaseT; /**< Its link class */                          \
    /** The name of the type in the names of the tests. */              \
    static constexpr const char * name = #Name;                         \
    /** Whether a class derived from the node can name the link. */     \
    static constexpr bool has_raw = RAW;                                \
    /** The link of `p`, as the accessor of the node gives it. */       \
    ALEPH_TEST_ALWAYS_INLINE static decltype(ACC(std::declval<Node *>())) \
    link(Node * p) { return ACC(p); }                                   \
    /** The link of `p`, as a common reference to a pointer to its      \
        class, which does not carry the mark of its accessor. */        \
    ALEPH_TEST_ALWAYS_INLINE static Base *& base_link(Node * p)         \
    { return BASE_ACC(static_cast<Base *>(p)); }                        \
    /** The node that the link of `p` names, read through the accessor  \
        of the link class, used at once. */                             \
    ALEPH_TEST_ALWAYS_INLINE static Node * peek(Node * p)               \
    { return static_cast<Node *>(BASE_ACC(static_cast<Base *>(p))); }   \
    /** Makes `q` the node that the link of `p` names. */               \
    ALEPH_TEST_ALWAYS_INLINE static void put(Node * p, Node * q)        \
    { PUT(static_cast<Base *>(p), q); }                                 \
    /** Takes out the node that the link of `p` names. */               \
    ALEPH_TEST_ALWAYS_INLINE static void take(Node * p)                 \
    { TAKE(static_cast<Base *>(p)); }                                   \
    /** A node that writes the link as its own member. */               \
    struct Raw : Node                                                   \
    {                                                                   \
      using Node::Node;                                                 \
      /** Writes `q` to the link, as a member. */                       \
      template <typename Self = Raw>                                    \
      ALEPH_TEST_ALWAYS_INLINE void raw_set(Node * q) noexcept          \
      { static_cast<Self *>(this)->MEMBER = q; }                        \
    };                                                                  \
  }

# define ALEPH_GET_NEXT(p) (p)->get_next()
# define ALEPH_GET_PREV(p) (p)->get_prev()
# define ALEPH_GET_FIRST(p) (p)->get_first()
# define ALEPH_GET_LAST(p) (p)->get_last()
# define ALEPH_GET_FIRST_NE(p) (p)->get_first_ne()
# define ALEPH_GET_LAST_NE(p) (p)->get_last_ne()
# define ALEPH_INSERT(b, q) (b)->insert(q)
# define ALEPH_INSERT_NEXT(b, q) (b)->insert_next(q)
# define ALEPH_APPEND(b, q) (b)->append(q)
# define ALEPH_REMOVE_NEXT(b) (b)->remove_next()
# define ALEPH_REMOVE_PREV(b) (b)->remove_prev()

  ALEPH_LINK_TYPE(Snodenc_get_next, Snodenc<long>, Slinknc, ALEPH_GET_NEXT,
                  ALEPH_GET_NEXT, ALEPH_INSERT, ALEPH_REMOVE_NEXT, next, 0);
  ALEPH_LINK_TYPE(Snodenc_get_first, Snodenc<long>, Slinknc, ALEPH_GET_FIRST,
                  ALEPH_GET_NEXT, ALEPH_INSERT, ALEPH_REMOVE_NEXT, next, 0);
  ALEPH_LINK_TYPE(Snode_get_next, Snode<long>, Slink, ALEPH_GET_NEXT,
                  ALEPH_GET_NEXT, ALEPH_INSERT_NEXT, ALEPH_REMOVE_NEXT, next,
                  1);
  ALEPH_LINK_TYPE(Snode_Nc_get_next, Snode_Nc<long>, Slink_Nc, ALEPH_GET_NEXT,
                  ALEPH_GET_NEXT, ALEPH_INSERT, ALEPH_REMOVE_NEXT, next, 1);
  ALEPH_LINK_TYPE(Dnode_get_next, Dnode<long>, Dlink, ALEPH_GET_NEXT,
                  ALEPH_GET_NEXT, ALEPH_INSERT, ALEPH_REMOVE_NEXT, next, 1);
  ALEPH_LINK_TYPE(Dnode_get_prev, Dnode<long>, Dlink, ALEPH_GET_PREV,
                  ALEPH_GET_PREV, ALEPH_APPEND, ALEPH_REMOVE_PREV, prev, 1);
  ALEPH_LINK_TYPE(Dnode_get_first_ne, Dnode<long>, Dlink, ALEPH_GET_FIRST_NE,
                  ALEPH_GET_NEXT, ALEPH_INSERT, ALEPH_REMOVE_NEXT, next, 1);
  ALEPH_LINK_TYPE(Dnode_get_last_ne, Dnode<long>, Dlink, ALEPH_GET_LAST_NE,
                  ALEPH_GET_PREV, ALEPH_APPEND, ALEPH_REMOVE_PREV, prev, 1);
  ALEPH_LINK_TYPE(Dnode_get_first, Dnode<long>, Dlink, ALEPH_GET_FIRST,
                  ALEPH_GET_NEXT, ALEPH_INSERT, ALEPH_REMOVE_NEXT, next, 1);
  ALEPH_LINK_TYPE(Dnode_get_last, Dnode<long>, Dlink, ALEPH_GET_LAST,
                  ALEPH_GET_PREV, ALEPH_APPEND, ALEPH_REMOVE_PREV, prev, 1);

# undef ALEPH_LINK_TYPE

  /// The types of the suite: every accessor that returns a reference.
  using Accessors = ::testing::Types<Snodenc_get_next, Snodenc_get_first,
                                     Snode_get_next, Snode_Nc_get_next,
                                     Dnode_get_next, Dnode_get_prev,
                                     Dnode_get_first_ne, Dnode_get_last_ne,
                                     Dnode_get_first, Dnode_get_last>;

  /// The name of a type of the suite.
  struct Accessor_Name
  {
    /// The name of the type `P`.
    template <typename P>
    static std::string GetName(int) { return P::name; }
  };

  /// Two items read one after the other.
  using Two = std::pair<long, long>;

  // --- The accessor reads what the link class writes ---

  // In the functions that take `p` and `same`, both point to one node: the
  // accessor is used on `p` and the other access is made through `same`.
  // The compiler cannot see that they are one address, as it could with a
  // single pointer, and it is left with the types of the two accesses.

  /// The item of the node that the link of `p` names, read through the
  /// accessor before and after the link class makes `q` that node.
  template <class P>
  ALEPH_TEST_NOINLINE Two read_put_read(typename P::Node * p,
                                        typename P::Node * same,
                                        typename P::Node * q)
  {
    const long before = P::link(p)->get_data();
    P::put(same, q);
    const long after = P::link(p)->get_data();
    return { before, after };
  }

  /// The item of the node that the link of `p` names, read through the
  /// accessor before and after the link class takes that node out.
  template <class P>
  ALEPH_TEST_NOINLINE Two read_take_read(typename P::Node * p,
                                         typename P::Node * same)
  {
    const long before = P::link(p)->get_data();
    P::take(same);
    const long after = P::link(p)->get_data();
    return { before, after };
  }

  /// The item of the node that the link of `p` names, read through the
  /// accessor, in a function that the one that wrote the link calls.
  template <class P>
  ALEPH_TEST_NOINLINE long linked_item(typename P::Node * p)
  {
    return P::link(p)->get_data();
  }

  /// Links two nodes of its own by the link class and reads the link in
  /// linked_item(), which is not inlined.
  template <class P>
  ALEPH_TEST_NOINLINE long put_then_read_in_callee(const long item)
  {
    typename P::Node head(7), node(item);
    P::put(&head, &node);
    return linked_item<P>(&head);
  }

  /// The sum of the items of the first `n` nodes of `nodes`, each one read
  /// through the accessor of `head` right after the link class makes it
  /// the node that the link of `head` names.
  template <class P>
  ALEPH_TEST_NOINLINE long put_in_loop(typename P::Node * head,
                                       typename P::Node * same,
                                       typename P::Node * nodes,
                                       const size_t n)
  {
    long sum = 0;
    for (size_t k = 0; k < n; ++k)
      {
        P::put(same, nodes + k);
        sum += P::link(head)->get_data();
      }
    return sum;
  }

  /// Makes a list of three nodes of its own by the link class, and gives
  /// the item of the node `steps` links away from its head, each link read
  /// through the accessor.
  template <class P>
  ALEPH_TEST_NOINLINE long walk_after_puts(const long first, const size_t steps)
  {
    typename P::Node head(7), a(first), b(first + 1), c(first + 2);
    P::put(&head, &a);
    P::put(&head, &b);
    P::put(&head, &c); // head, c, b, a
    typename P::Node * p = &head;
    for (size_t i = 0; i < steps; ++i)
      p = P::link(p);
    return p->get_data();
  }

  // --- The accessor writes what the link class reads ---

  /// The item of the node that the link of `p` names, read by the link
  /// class after it made `q` that node and the accessor then made `r` that
  /// node.
  template <class P>
  ALEPH_TEST_NOINLINE long put_set_peek(typename P::Node * p,
                                        typename P::Node * same,
                                        typename P::Node * q,
                                        typename P::Node * r)
  {
    P::put(same, q);
    P::link(p) = r;
    return P::peek(same)->get_data();
  }

  /// The item of the node that the link of `p` names, read by the link
  /// class before and after the accessor makes `r` that node.
  template <class P>
  ALEPH_TEST_NOINLINE Two peek_set_peek(typename P::Node * p,
                                        typename P::Node * same,
                                        typename P::Node * r)
  {
    const long before = P::peek(same)->get_data();
    P::link(p) = r;
    const long after = P::peek(same)->get_data();
    return { before, after };
  }

  /// Makes `r` the node that the link of `p` names, through the accessor,
  /// in a function that the one that reads the link calls.
  template <class P>
  ALEPH_TEST_NOINLINE void set_link(typename P::Node * p, typename P::Node * r)
  {
    P::link(p) = r;
  }

  /// The item of the node that the link of a node of its own names, read by
  /// the link class before and after set_link(), which is not inlined,
  /// changes it.
  template <class P>
  ALEPH_TEST_NOINLINE Two peek_set_in_callee_peek(const long first)
  {
    typename P::Node head(7), a(first), b(first + 1);
    P::put(&head, &a);
    const long before = P::peek(&head)->get_data();
    set_link<P>(&head, &b);
    const long after = P::peek(&head)->get_data();
    return { before, after };
  }

  /// Chains three nodes of its own after a head through the accessor, and
  /// gives the item of the node `steps` links away from the head, each link
  /// read by the link class. Every node has a node linked before, as
  /// `Dnode::get_first()` and `get_last()` need.
  template <class P>
  ALEPH_TEST_NOINLINE long peek_after_sets(const long first, const size_t steps)
  {
    typename P::Node head(7), a(first), b(first + 1), c(first + 2);
    typename P::Node spare_head(0), spare_a(0), spare_b(0);
    P::put(&head, &spare_head);
    P::put(&a, &spare_a);
    P::put(&b, &spare_b);
    P::link(&head) = &a;
    P::link(&a) = &b;
    P::link(&b) = &c;
    typename P::Node * p = &head;
    for (size_t i = 0; i < steps; ++i)
      p = P::peek(p);
    return p->get_data();
  }

  // --- The other access is through a reference to "pointer to link" ---

  /// Writes `q` to a link held as a reference to a pointer to its class.
  template <class P>
  ALEPH_TEST_NOINLINE void store_base(typename P::Base *& held,
                                      typename P::Node * q)
  {
    held = q;
  }

  /// The node that a link held as a reference to a pointer to its class
  /// names.
  template <class P>
  ALEPH_TEST_NOINLINE typename P::Node * load_base(typename P::Base *& held)
  {
    return static_cast<typename P::Node *>(held);
  }

  /// The item of the node that the link of `p` names, read through the
  /// accessor before and after store_base() writes `q` to that link.
  template <class P>
  ALEPH_TEST_NOINLINE Two read_store_base_read(typename P::Node * p,
                                               typename P::Node * same,
                                               typename P::Node * q)
  {
    const long before = P::link(p)->get_data();
    store_base<P>(P::base_link(same), q);
    const long after = P::link(p)->get_data();
    return { before, after };
  }

  /// The item of the node that load_base() finds in the link of `p` after
  /// the accessor makes `r` that node; the accessor then makes `s` that
  /// node.
  template <class P>
  ALEPH_TEST_NOINLINE long set_load_base_set(typename P::Node * p,
                                             typename P::Node * same,
                                             typename P::Node * r,
                                             typename P::Node * s)
  {
    P::link(p) = r;
    const long item = load_base<P>(P::base_link(same))->get_data();
    P::link(p) = s;
    return item;
  }

  /// As read_store_base_read(), with the link held as a reference declared
  /// with `Link_Alias`, which keeps the mark of the accessor.
  template <class P>
  ALEPH_TEST_NOINLINE Two alias_read_store_base_read(typename P::Node * p,
                                                     typename P::Node * same,
                                                     typename P::Node * q)
  {
    typename P::Node::Link_Alias & held = P::link(p);
    const long before = held->get_data();
    store_base<P>(P::base_link(same), q);
    const long after = held->get_data();
    return { before, after };
  }

  // --- The other access is to the link as a member ---

  /// The item of the node that the link of `p` names, read through the
  /// accessor before and after `same` writes `q` to that link as a member.
  template <class P>
  ALEPH_TEST_NOINLINE Two read_raw_set_read(typename P::Node * p,
                                            typename P::Raw * same,
                                            typename P::Node * q)
  {
    const long before = P::link(p)->get_data();
    same->raw_set(q);
    const long after = P::link(p)->get_data();
    return { before, after };
  }

  // --- The link is held as a reference that keeps the mark ---
  //
  // A reference declared with `Link_Alias`, or with the type of the call of
  // the accessor, carries the mark of the accessor. One declared with
  // `auto`, or as a reference to a pointer to node, does not: an access
  // through it is not among the ones that these tests can ask for.

  // The cases of one way of declaring the reference.
  //   Kind: the name of the way
  //   DECL(name, link): the declaration of the reference name, bound to link
# define ALEPH_HELD_CASES(Kind, DECL)                                   \
  /** The item of the node that the link of `p` names, read through a   \
      held reference before and after the link class makes `q` that     \
      node. */                                                          \
  template <class P>                                                    \
  ALEPH_TEST_NOINLINE Two held_read_put_read_##Kind(typename P::Node * p, \
                                                    typename P::Node * same, \
                                                    typename P::Node * q) \
  {                                                                     \
    DECL(held, P::link(p));                                             \
    const long before = held->get_data();                               \
    P::put(same, q);                                                    \
    const long after = held->get_data();                                \
    return { before, after };                                           \
  }                                                                     \
  /** The item of the node that the link of `p` names, read by the link \
      class after it made `q` that node and a held reference then made  \
      `r` that node. */                                                 \
  template <class P>                                                    \
  ALEPH_TEST_NOINLINE long held_put_set_peek_##Kind(typename P::Node * p, \
                                                    typename P::Node * same, \
                                                    typename P::Node * q, \
                                                    typename P::Node * r) \
  {                                                                     \
    P::put(same, q);                                                    \
    DECL(held, P::link(p));                                             \
    held = r;                                                           \
    return P::peek(same)->get_data();                                   \
  }

# define ALEPH_DECL_ALIAS_REF(name, link)       \
  typename P::Node::Link_Alias & name = link
# define ALEPH_DECL_DECLTYPE_REF(name, link) decltype(link) name = link

  ALEPH_HELD_CASES(alias_ref, ALEPH_DECL_ALIAS_REF)
  ALEPH_HELD_CASES(decltype_ref, ALEPH_DECL_DECLTYPE_REF)

# undef ALEPH_HELD_CASES

  /// The tests of one accessor.
  template <class P>
  class StrictAliasingLinks : public ::testing::Test
  {
  };
} // namespace

TYPED_TEST_SUITE(StrictAliasingLinks, Accessors, Accessor_Name);

// The accessor sees the node that an insertion of the link class linked
TYPED_TEST(StrictAliasingLinks, ReadPutRead)
{
  typename TypeParam::Node head(7), a(1), b(2);
  TypeParam::put(&head, &a);
  EXPECT_EQ(read_put_read<TypeParam>(&head, &head, &b), Two(1, 2));
}

// The accessor sees the node that a removal of the link class left linked
TYPED_TEST(StrictAliasingLinks, ReadTakeRead)
{
  typename TypeParam::Node head(7), a(1), b(2);
  TypeParam::put(&head, &a);
  TypeParam::put(&head, &b); // head, b, a
  EXPECT_EQ(read_take_read<TypeParam>(&head, &head), Two(2, 1));
}

// The accessor, in a function that is not inlined, sees the node that its
// caller linked: the caller must not drop the writes of the link class
TYPED_TEST(StrictAliasingLinks, PutThenReadInCallee)
{
  for (long item = 0; item < 100; ++item)
    ASSERT_EQ(put_then_read_in_callee<TypeParam>(item), item);
}

// The accessor sees, in each turn of a loop, the node linked in that turn
TYPED_TEST(StrictAliasingLinks, PutInLoop)
{
  for (size_t n = 0; n <= 8; ++n)
    {
      using Node = typename TypeParam::Node;
      Node head(7);
      Node nodes[8] = { Node(1), Node(2), Node(4), Node(8),
                        Node(16), Node(32), Node(64), Node(128) };
      EXPECT_EQ(put_in_loop<TypeParam>(&head, &head, nodes, n), (1L << n) - 1)
        << "with " << n << " nodes";
    }
}

// A walk through the accessor goes over a list that the link class made
TYPED_TEST(StrictAliasingLinks, WalkAfterPuts)
{
  for (long first = 0; first < 300; first += 3)
    {
      ASSERT_EQ(walk_after_puts<TypeParam>(first, 0), 7);
      ASSERT_EQ(walk_after_puts<TypeParam>(first, 1), first + 2);
      ASSERT_EQ(walk_after_puts<TypeParam>(first, 2), first + 1);
      ASSERT_EQ(walk_after_puts<TypeParam>(first, 3), first);
    }
}

// The link class sees the node that the accessor linked, not the one that
// the link class linked before
TYPED_TEST(StrictAliasingLinks, PutSetPeek)
{
  typename TypeParam::Node head(7), a(1), b(2);
  EXPECT_EQ(put_set_peek<TypeParam>(&head, &head, &a, &b), 2);
}

// The link class sees the node that the accessor linked, not the one that
// the link class read before
TYPED_TEST(StrictAliasingLinks, PeekSetPeek)
{
  typename TypeParam::Node head(7), a(1), b(2);
  TypeParam::put(&head, &a);
  EXPECT_EQ(peek_set_peek<TypeParam>(&head, &head, &b), Two(1, 2));
}

// The link class sees the node that the accessor linked in a function that
// is not inlined
TYPED_TEST(StrictAliasingLinks, PeekSetInCalleePeek)
{
  for (long first = 0; first < 100; ++first)
    ASSERT_EQ(peek_set_in_callee_peek<TypeParam>(first), Two(first, first + 1));
}

// A walk by the link class goes over a chain that the accessor made
TYPED_TEST(StrictAliasingLinks, PeekAfterSets)
{
  for (long first = 0; first < 300; first += 3)
    {
      ASSERT_EQ(peek_after_sets<TypeParam>(first, 0), 7);
      ASSERT_EQ(peek_after_sets<TypeParam>(first, 1), first);
      ASSERT_EQ(peek_after_sets<TypeParam>(first, 2), first + 1);
      ASSERT_EQ(peek_after_sets<TypeParam>(first, 3), first + 2);
    }
}

// The accessor sees a write through a reference to a pointer to the link
// class
TYPED_TEST(StrictAliasingLinks, ReadStoreBaseRead)
{
  typename TypeParam::Node head(7), a(1), b(2);
  TypeParam::put(&head, &a);
  EXPECT_EQ(read_store_base_read<TypeParam>(&head, &head, &b), Two(1, 2));
}

// A read through a reference to a pointer to the link class sees the write
// of the accessor, which is not dropped for the write that follows it
TYPED_TEST(StrictAliasingLinks, SetLoadBaseSet)
{
  typename TypeParam::Node head(7), spare(0), a(1), b(2);
  TypeParam::put(&head, &spare);
  EXPECT_EQ(set_load_base_set<TypeParam>(&head, &head, &a, &b), 1);
  EXPECT_EQ(TypeParam::peek(&head)->get_data(), 2);
}

// A reference declared with Link_Alias keeps the mark of the accessor
TYPED_TEST(StrictAliasingLinks, AliasReadStoreBaseRead)
{
  typename TypeParam::Node head(7), a(1), b(2);
  TypeParam::put(&head, &a);
  EXPECT_EQ(alias_read_store_base_read<TypeParam>(&head, &head, &b), Two(1, 2));
}

// The accessor sees a write to the link as a member of a derived class
TYPED_TEST(StrictAliasingLinks, ReadRawSetRead)
{
  if constexpr (TypeParam::has_raw)
    {
      typename TypeParam::Raw head(7);
      typename TypeParam::Node a(1), b(2);
      TypeParam::put(&head, &a);
      EXPECT_EQ(read_raw_set_read<TypeParam>(&head, &head, &b), Two(1, 2));
    }
  else
    GTEST_SKIP() << "the link of this node is private to its class";
}

// The tests of one way of holding the link as a reference that keeps the
// mark: it sees the node that the link class linked, and the link class
// sees the node linked through it
# define ALEPH_HELD_TESTS(Kind, Name)                                   \
  TYPED_TEST(StrictAliasingLinks, Held##Name##ReadPutRead)              \
  {                                                                     \
    typename TypeParam::Node head(7), a(1), b(2);                       \
    TypeParam::put(&head, &a);                                          \
    EXPECT_EQ(held_read_put_read_##Kind<TypeParam>(&head, &head, &b),   \
              Two(1, 2));                                               \
  }                                                                     \
  TYPED_TEST(StrictAliasingLinks, Held##Name##PutSetPeek)               \
  {                                                                     \
    typename TypeParam::Node head(7), a(1), b(2);                       \
    EXPECT_EQ(held_put_set_peek_##Kind<TypeParam>(&head, &head, &a, &b), 2); \
  }

ALEPH_HELD_TESTS(alias_ref, AliasRef)
ALEPH_HELD_TESTS(decltype_ref, DecltypeRef)

# undef ALEPH_HELD_TESTS
