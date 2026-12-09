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

/** @file strict_aliasing_heap_test.cc
 *  @brief Tests of the parent link of the nodes of `BinHeap` built under
 *         the rules of strict aliasing.
 *
 *  A node of `BinHeap` or of `BinHeapVtl` stores its parent in a link
 *  declared as a pointer to `BinHeapNode_Data`, its base class, and
 *  `getU()` gives that link by reference. The heap reads and writes it as
 *  a pointer to node. The two are different types, so under strict
 *  aliasing a compiler may take an access through one as unrelated to an
 *  access through the other.
 *
 *  The heap accesses the link through a reference to a type marked with
 *  `ALEPH_MAY_ALIAS` (see ah-aliasing.H), which tells the compiler that the
 *  access may touch an object of any type. With GCC and Clang,
 *  Tests/CMakeLists.txt builds this file with `-O2 -fstrict-aliasing` in
 *  every build type.
 *
 *  Each case reads the parent of a node through `getU()` before and after
 *  an operation of the heap, in one function that is not inlined. The
 *  dimensions, and the classes that cover each one:
 *
 *  - Node: `BinHeapNode` and `BinHeapNodeVtl`, the two that the heaps of
 *    the library use.
 *  - Operation: `insert()` of a key at every rank among those of the heap;
 *    `getMin()` and `getMin_ne()`; `remove()` of every node; and `update()`
 *    of every node, with its key changed to the smallest and to the largest
 *    of the heap. They are the ones that change the parent of a node.
 *  - Heap before the operation: every order of insertion of every number
 *    of keys from 0 to 6 (from 1 for the operations that need a node).
 *    That covers every shape of the tree up to three levels, with the last
 *    one full or not, and the heaps of 1, 2, 3 and more nodes, which the
 *    removal of the root tells apart.
 *  - Node that is read: every node of the heap, and the one that the
 *    operation inserts.
 *  - Where the operation runs: inlined in the function that reads, where
 *    the optimizer sees the reads and the writes together; and in a
 *    function that is not inlined, of which the optimizer has a summary of
 *    what it writes. The removals (`getMin()`, `getMin_ne()` and
 *    `remove()`) run only inlined: in a function of their own no compiler
 *    failed before the mark, because they hold a call that the optimizer
 *    does not see through, the one that reports an empty heap or a virtual
 *    one.
 *
 *  The parents that the function saw are compared with those that another
 *  function reads before and after the call, as the bytes of the link.
 *  Those are checked against the shape of the tree, taken from the links
 *  to the children: with the places numbered by levels from 1, the node at
 *  the place i has as parent the node at i / 2, and the root has the
 *  header node, whose right child is the root.
 *
 *  Each test is named after its heap, its operation and where it runs:
 *  `StrictAliasingHeap/<heap>.<operation><where>`.
 *
 *  Before the mark, every test failed with GCC 11 and 13 to 16, and none
 *  with Clang 14, 18, 20 or 22.
 */
# include <cstddef>
# include <cstring>
# include <sstream>
# include <string>
# include <type_traits>
# include <utility>

# include <gtest/gtest.h>

# include <ah-comb.H>
# include <tpl_array.H>
# include <tpl_binHeap.H>

using namespace Aleph;

#if defined(__GNUC__) || defined(__clang__)
# define ALEPH_TEST_NOINLINE [[gnu::noinline]]
# define ALEPH_TEST_NOINLINE_FLAT [[gnu::noinline, gnu::flatten]]
# define ALEPH_TEST_ALWAYS_INLINE [[gnu::always_inline]] inline
#else
# define ALEPH_TEST_NOINLINE
# define ALEPH_TEST_NOINLINE_FLAT
# define ALEPH_TEST_ALWAYS_INLINE inline
#endif

namespace
{
  /// The most keys of a heap before an operation
  constexpr size_t Max_Keys = 6;

  /// A parent link, as getU() gives it
  using Parent = BinHeapNode_Data *;

  /// The parent of a node before and after an operation
  using Parents = std::pair<Parent, Parent>;

  /// The operations of a heap that change the parent of a node
  enum class Op { Insert, Get_Min, Get_Min_Ne, Remove, Update };

  /// Where an operation runs, with respect to the function that reads
  enum class Where { Inlined, In_Callee };

  /// Runs the operation `op` on `heap`, for the node `p`, which the removal
  /// of the root does not take.
  template <Op op, class Heap>
  ALEPH_TEST_ALWAYS_INLINE void apply(Heap & heap, typename Heap::Node * p)
  {
    if constexpr (op == Op::Insert)
      (void) heap.insert(p);
    else if constexpr (op == Op::Get_Min)
      (void) heap.getMin();
    else if constexpr (op == Op::Get_Min_Ne)
      (void) heap.getMin_ne();
    else if constexpr (op == Op::Remove)
      (void) heap.remove(p);
    else
      heap.update(p);
  }

  /// apply(), in a function that is not inlined.
  template <Op op, class Heap>
  ALEPH_TEST_NOINLINE void apply_in_callee(Heap & heap, typename Heap::Node * p)
  {
    apply<op>(heap, p);
  }

  /// The parent of `q` before and after the operation `op` on `heap` for
  /// `p`, with the whole operation inlined between the two reads.
  template <Op op, class Heap>
  ALEPH_TEST_NOINLINE_FLAT Parents
  parents_around_inlined(Heap & heap, typename Heap::Node * p,
                         typename Heap::Node * q)
  {
    const Parent before = q->getU();
    apply<op>(heap, p);
    const Parent after = q->getU();
    return { before, after };
  }

  /// The parent of `q` before and after the operation `op` on `heap` for
  /// `p`, with the operation in a function that is not inlined.
  template <Op op, class Heap>
  ALEPH_TEST_NOINLINE Parents
  parents_around_call(Heap & heap, typename Heap::Node * p,
                      typename Heap::Node * q)
  {
    const Parent before = q->getU();
    apply_in_callee<op>(heap, p);
    const Parent after = q->getU();
    return { before, after };
  }

  /// The parent of `p`, read as the bytes of its link. A read of bytes may
  /// touch an object of any type, so the compiler cannot take it as
  /// unrelated to what the heap wrote: with a read as `Parent`, GCC gave
  /// to the two reads around a call the value of the first one.
  template <class Node>
  ALEPH_TEST_NOINLINE Parent parent_of(Node * p)
  {
    Parent parent;
    std::memcpy(&parent, &p->getU(), sizeof(parent));
    return parent;
  }

  /// The node that a parent link names. The link holds the address of the
  /// node, not that of its base class `BinHeapNode_Data`, which in a node
  /// with virtual functions is another one: the conversion goes through
  /// `void *`, which keeps the address.
  template <class Node>
  Node * as_node(const Parent parent)
  {
    return static_cast<Node *>(static_cast<void *>(parent));
  }

  /// Whether the parent of each node of `heap` is the one that the shape of
  /// the tree implies. The nodes are taken by their places, through the
  /// links to the children of the nodes that have them.
  template <class Heap>
  bool parents_follow_shape(Heap & heap)
  {
    using Node = typename Heap::Node;

    const size_t n = heap.size();
    if (n == 0)
      return true;

    Node * at[Max_Keys + 2] = {};
    at[1] = heap.getRoot();
    for (size_t i = 1; 2*i <= n; ++i)
      {
        at[2*i] = at[i]->getL();
        if (2*i + 1 <= n)
          at[2*i + 1] = at[i]->getR();
      }

    const Parent header = parent_of(at[1]);
    if (header == nullptr or as_node<Node>(header)->getR() != at[1])
      return false;

    for (size_t i = 2; i <= n; ++i)
      if (as_node<Node>(parent_of(at[i])) != at[i / 2])
        return false;

    return true;
  }

  /// A heap with the keys 2 i, for each i of an order, inserted in that
  /// order; and one node more, for an insertion.
  template <class Heap>
  struct Scenario
  {
    Heap heap;                                 ///< The heap
    typename Heap::Node nodes[Max_Keys + 1];   ///< Its nodes, and one more

    /// Builds the heap with the keys of `order`.
    explicit Scenario(const Array<long> & order)
    {
      for (size_t i = 0; i < order.size(); ++i)
        {
          nodes[i].get_key() = 2*order(i);
          (void) heap.insert(&nodes[i]);
        }
    }

    Scenario(const Scenario &) = delete;
    Scenario & operator = (const Scenario &) = delete;
  };

  /// The count of the cases of a test, and the ones that went wrong.
  struct Tally
  {
    size_t cases = 0;    ///< Cases run
    size_t wrong = 0;    ///< Cases with a wrong parent
    std::string first;   ///< What the first wrong case was
  };

  /// One case: on the heap of `order`, the operation `op` for the node
  /// `ip`, whose key becomes `key` first if `op` inserts or updates, with
  /// the parent of the node `iq` read around it.
  template <Op op, Where where, class Heap>
  void run_case(const Array<long> & order, const size_t ip, const long key,
                const size_t iq, Tally & tally)
  {
    Scenario<Heap> s(order);
    typename Heap::Node * const p = &s.nodes[ip];
    typename Heap::Node * const q = &s.nodes[iq];
    if (op == Op::Insert or op == Op::Update)
      p->get_key() = key;

    const bool shape_before = parents_follow_shape(s.heap);
    const Parent before = parent_of(q);
    const Parents seen = where == Where::Inlined ?
      parents_around_inlined<op>(s.heap, p, q) :
      parents_around_call<op>(s.heap, p, q);
    const Parent after = parent_of(q);

    ++tally.cases;
    if (seen.first == before and seen.second == after and shape_before and
        parents_follow_shape(s.heap))
      return;

    if (tally.wrong++ > 0)
      return;

    std::ostringstream out;
    out << "order";
    for (size_t i = 0; i < order.size(); ++i)
      out << ' ' << order(i);
    out << ", node " << ip << ", key " << key << ", read node " << iq
        << ": before " << (seen.first == before ? "ok" : "wrong")
        << ", after " << (seen.second == after ? "ok" : "wrong")
        << ", shape before " << (shape_before ? "ok" : "wrong")
        << ", shape after " << (parents_follow_shape(s.heap) ? "ok" : "wrong");
    tally.first = out.str();
  }

  /// Every case of the operation `op`, run `where`, on the heaps of `Heap`
  /// of up to Max_Keys keys.
  template <Op op, Where where, class Heap>
  Tally run_cases()
  {
    Tally tally;
    for (size_t n = op == Op::Insert ? 0 : 1; n <= Max_Keys; ++n)
      {
        Array<long> order;
        for (size_t i = 1; i <= n; ++i)
          order.append(static_cast<long>(i));

        do
          {
            if (op == Op::Insert)
              // the new node is the one after those of the heap
              for (size_t rank = 0; rank <= n; ++rank)
                for (size_t iq = 0; iq <= n; ++iq)
                  run_case<op, where, Heap>(order, n, 2*rank + 1, iq, tally);
            else if (op == Op::Get_Min or op == Op::Get_Min_Ne)
              for (size_t iq = 0; iq < n; ++iq)
                run_case<op, where, Heap>(order, 0, 0, iq, tally);
            else if (op == Op::Remove)
              for (size_t ip = 0; ip < n; ++ip)
                for (size_t iq = 0; iq < n; ++iq)
                  run_case<op, where, Heap>(order, ip, 0, iq, tally);
            else
              for (size_t ip = 0; ip < n; ++ip)
                for (const long key : { 1L, static_cast<long>(2*n + 1) })
                  for (size_t iq = 0; iq < n; ++iq)
                    run_case<op, where, Heap>(order, ip, key, iq, tally);
          }
        while (next_permutation(order));
      }

    return tally;
  }

  /// The tests of one heap.
  template <class Heap>
  class StrictAliasingHeap : public ::testing::Test {};

  /// The names of the heaps, for the names of the tests.
  struct Heap_Name
  {
    /// The name of the heap `Heap`.
    template <class Heap>
    static std::string GetName(int)
    {
      return std::is_same_v<Heap, BinHeap<long>> ? "BinHeap" : "BinHeapVtl";
    }
  };

  using Heaps = ::testing::Types<BinHeap<long>, BinHeapVtl<long>>;
}

TYPED_TEST_SUITE(StrictAliasingHeap, Heaps, Heap_Name);

// The parent that a function reads after an operation of the heap is the
// one that the operation left
# define ALEPH_HEAP_TEST(Name, op, where, expected_cases)               \
  TYPED_TEST(StrictAliasingHeap, Name)                                  \
  {                                                                     \
    const Tally tally = run_cases<op, where, TypeParam>();              \
    EXPECT_EQ(tally.cases, static_cast<size_t>(expected_cases));        \
    EXPECT_EQ(tally.wrong, 0u) << "first: " << tally.first;             \
  }

// The cases of the heaps of n keys, with n! orders each, for n up to 6:
//   insert:              n + 1 ranks, n + 1 nodes read
//   getMin, getMin_ne:   n nodes read
//   remove:              n nodes, n nodes read
//   update:              n nodes, 2 keys, n nodes read
ALEPH_HEAP_TEST(InsertInlined, Op::Insert, Where::Inlined, 40319)
ALEPH_HEAP_TEST(InsertInCallee, Op::Insert, Where::In_Callee, 40319)
ALEPH_HEAP_TEST(GetMinInlined, Op::Get_Min, Where::Inlined, 5039)
ALEPH_HEAP_TEST(GetMinNeInlined, Op::Get_Min_Ne, Where::Inlined, 5039)
ALEPH_HEAP_TEST(RemoveInlined, Op::Remove, Where::Inlined, 29367)
ALEPH_HEAP_TEST(UpdateInlined, Op::Update, Where::Inlined, 58734)
ALEPH_HEAP_TEST(UpdateInCallee, Op::Update, Where::In_Callee, 58734)

# undef ALEPH_HEAP_TEST
