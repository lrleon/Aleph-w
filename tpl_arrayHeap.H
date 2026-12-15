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


/** @file tpl_arrayHeap.H
    @brief Fixed-capacity binary heap and heapsort algorithms.

    This file provides:
    - `sift_up` and `sift_down` heap operations
    - `heapsort` and `faster_heapsort` sorting algorithms
    - `ArrayHeap<T, Compare>` fixed-capacity priority queue

    All operations use 1-based indexing internally for simpler
    parent/child arithmetic.

    @ingroup Trees
 *  @author Leandro Rabindranath León
*/

#ifndef TPL_ARRAYHEAP_H
#define TPL_ARRAYHEAP_H

#include <ah-concepts.H>
#include <algorithm>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>

#include <ahFunction.H>
#include <ahUtils.H>
#include <ahDefs.H>
#include <ahAssert.H>
#include <array_it.H>
#include <htlist.H>
#include <tpl_dynDlist.H>
#include <ah-args-ctor.H>
#include <ahDry.H>
#include <ah-dry.H>
#include <ah-errors.H>
#include <ah-iterator.H>

#include <array>
#include <bit>
#include <memory>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace Aleph
{
  // The sifts take an item up or down level by level, as they compare. An
  // item that owns nothing leaves its entry, which is then a hole: each
  // item that it passes takes the hole and leaves its own entry as the next
  // one, one move for each level, and the item takes the last hole. Any
  // other item is exchanged with each item that it passes, which is all
  // that the heap asks of it. Both ways compare the same items in the same
  // order and leave each one in the same entry, and both are undone by
  // their moves, or exchanges, in reverse, which compare nothing: if the
  // comparison throws, the items go back to their entries before the
  // exception goes on, so that the range is as it was. A comparison that
  // does not throw leaves nothing to undo, and the compiler drops that part.
  namespace arrayheap_detail
  {
    /** @brief The items of an array, numbered from 1.
     *
     *  The sifts number the items of a heap from 1. An array whose first
     *  item is the item 1 has no entry 0, and a pointer to it may not be
     *  formed: this gives the items by their numbers instead.
     *
     *  @tparam T the type of the items.
     */
    template <typename T>
    struct From_One
    {
      T *first; ///< The item 1.

      /** @brief The item of a number.
       *  @param[in] i the number of the item, from 1.
       *  @return the item.
       */
      constexpr T & operator [] (const size_t i) const noexcept { return first[i - 1]; }
    };

    /// The type of the items of an array numbered from 1: of a pointer to
    /// its entry 0 or of a From_One.
    template <class A>
    using Item_Of = std::remove_reference_t<decltype(std::declval<A &>()[size_t()])>;

    /** @brief Whether an item is a reference to a bit, as that of a
     *  `std::vector<bool>` or that of a `std::bitset`: it flips, and it
     *  converts to bool.
     *
     *  @tparam T the type of an item, or of a member of one.
     */
    template <class T>
    concept Bit_Reference = requires (T & r) { r.flip(); static_cast<bool>(r); };

    /** @brief The swap that the exchange of a class of the standard calls
     *         for each of its members.
     *
     *  The exchange of a std::pair, a std::tuple, a std::array, a
     *  std::optional or a std::variant calls `swap(a, b)` for each of its
     *  members, after `using std::swap`: a swap of the member's own, if
     *  argument-dependent lookup finds one, and std::swap() if not.
     *
     *  A stand-in of std::swap() that is as general as it and deleted
     *  tells whether lookup finds one, as the test of std::ranges::swap()
     *  does: a call is ill-formed unless argument-dependent lookup finds a
     *  swap that wins over the stand-in. Where std::swap() is
     *  constrained, as in libstdc++ 16 in C++20, it wins over the
     *  stand-in too, as a swap of the member's own would; a second
     *  stand-in, which is constrained, tells them apart there: no swap of
     *  the standard wins over it.
     */
    namespace own_swap
    {
      /// The stand-in that is not constrained, as that of the test of
      /// std::ranges::swap().
      namespace loose
      {
        /** @brief What ordinary lookup finds, in place of std::swap().
         *
         *  As general as std::swap() and deleted: a call is ill-formed
         *  unless argument-dependent lookup finds a swap that wins over
         *  it: one of the type's own, a template more specialized, as that
         *  of a class of the standard (a std::pair), or one as general
         *  that is constrained, which the exchange of a class of the
         *  standard prefers as well to a std::swap() that is not. Where
         *  std::swap() is constrained, it wins too.
         */
        template <class T>
        void swap(T &, T &) = delete;

        /** @brief Whether lookup finds, for an item of type T, a swap that
         *         wins over the stand-in.
         *
         *  @tparam T the type of the item.
         */
        template <class T>
        concept Wins = requires (T & a, T & b) { swap(a, b); };

        /** @brief A class whose associated namespaces are this one and
         *         that of its argument.
         *
         *  For a Probe of a std::byte, argument-dependent lookup finds no
         *  swap but those of the standard, of which only the generic one,
         *  std::swap() itself, takes it.
         */
        template <class>
        struct Probe {};
      }

      /// The stand-in that is constrained.
      namespace tight
      {
        /** @brief What ordinary lookup finds, in place of std::swap(),
         *         constrained.
         *
         *  As general as std::swap() and deleted. A swap of the type's own
         *  or a template more specialized wins over it, but not a swap as
         *  general that is constrained, as the std::swap() of libstdc++ 16
         *  or one of the user: neither wins over the other, and the call is
         *  ambiguous.
         */
        template <class T> requires true
        void swap(T &, T &) = delete;

        /** @brief Whether lookup finds, for an item of type T, a swap that
         *         wins over the stand-in.
         *
         *  @tparam T the type of the item.
         */
        template <class T>
        concept Wins = requires (T & a, T & b) { swap(a, b); };
      }

      /** @brief Whether std::swap() wins over the stand-in that is not
       *         constrained.
       *
       *  It does where it is constrained, as in libstdc++ 16 in C++20;
       *  not with the libstdc++ up to 15, with libc++, nor with the
       *  library of MSVC.
       */
      inline constexpr bool std_swap_wins = loose::Wins<loose::Probe<std::byte>>;

      /** @brief Whether an item of type T has a swap of its own.
       *
       *  Whether a swap wins over the stand-in that is not constrained
       *  and, where std::swap() wins over it too (std_swap_wins), over the
       *  constrained one as well, which no swap of the standard does. A
       *  swap of the user that is as general as std::swap() and
       *  constrained is then not found either, but with such a library the
       *  exchange of a class of the standard that holds a member with one
       *  is ambiguous, and does not compile: no exchange calls it.
       *
       *  @tparam T the type of the item.
       */
      template <class T>
      concept Found = loose::Wins<T> and (not std_swap_wins or tight::Wins<T>);
    }

    /** @brief Whether the assignment of an item writes through a reference.
     *
     *  A reference does, and so does a std::pair, a std::tuple, a
     *  std::array, a std::optional or a std::variant that holds one: its
     *  move constructor refers to what its source refers to, and its move
     *  assignment writes there (that of a std::optional or a std::variant,
     *  when both hold an item of the same kind). So does a reference to a
     *  bit (Bit_Reference). Through a hole, the first item that took the
     *  entry of the element would write over the element.
     *
     *  The sifts exchange such items with std::swap(), as they did before
     *  they moved holes, and it exchanges what they refer to, member by
     *  member. Two bits it exchanges with libc++, but not with libstdc++,
     *  where a qualified call finds no swap of them.
     *
     *  A member of one of those classes writes through as well if it has a
     *  swap of its own (own_swap::Found), as a proxy that writes through
     *  has: the exchange of the class calls that swap for the member, where
     *  a hole would move it. Not so an item: the exchange of any other item
     *  is three of its moves, whatever swap of its own it has, for the
     *  sifts call std::swap() by its qualified name, and a hole makes moves
     *  of the same kinds.
     *
     *  @tparam T the type of an item, or of a member of one.
     *  @tparam In_A_Class whether T is a member of a std::pair, a
     *          std::tuple, a std::array, a std::optional or a std::variant.
     */
    template <class T, bool In_A_Class = false>
    struct Writes_Through
      : std::bool_constant<std::is_reference_v<T> or Bit_Reference<T> or
                           (In_A_Class and own_swap::Found<T>)> {};

    /// A std::pair writes through if one of its members does, as a member.
    template <class T1, class T2, bool In_A_Class>
    struct Writes_Through<std::pair<T1, T2>, In_A_Class>
      : std::disjunction<Writes_Through<T1, true>, Writes_Through<T2, true>> {};

    /// A std::tuple writes through if one of its members does, as a member.
    template <bool In_A_Class, class... T>
    struct Writes_Through<std::tuple<T...>, In_A_Class>
      : std::disjunction<Writes_Through<T, true>...> {};

    /// A std::array writes through if its items do, as members.
    template <class T, size_t N, bool In_A_Class>
    struct Writes_Through<std::array<T, N>, In_A_Class> : Writes_Through<T, true> {};

    /// A std::optional writes through if the item that it may hold does, as a member.
    template <class T, bool In_A_Class>
    struct Writes_Through<std::optional<T>, In_A_Class> : Writes_Through<T, true> {};

    /// A std::variant writes through if one of its alternatives does, as a member.
    template <bool In_A_Class, class... T>
    struct Writes_Through<std::variant<T...>, In_A_Class>
      : std::disjunction<Writes_Through<T, true>...> {};

    /** @brief Whether the sifts move a hole through the items of an array.
     *
     *  They do when the items own nothing, which a trivial destructor
     *  tells, neither their move constructor nor their move assignment
     *  throws, and their assignment does not write through a reference
     *  (Writes_Through). Such an item moves as its fields are copied: an
     *  exchange is three of those moves, where the hole takes one for each
     *  level, and nothing can fail between the first move of a sift and its
     *  last one, nor when it takes the items back.
     *
     *  The other items are exchanged. One that owns memory has as a rule an
     *  exchange of its own that costs less than three moves, which is what
     *  a hole takes to move an item one level: with `std::string`, the
     *  insertions, the updates and the removals were slower through a hole.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     */
    template <class A>
    inline constexpr bool moves_a_hole =
      std::is_trivially_destructible_v<Item_Of<A>> and
      std::is_nothrow_move_constructible_v<Item_Of<A>> and
      std::is_nothrow_move_assignable_v<Item_Of<A>> and
      not Writes_Through<Item_Of<A>>::value;

    /** @brief The child of an entry that goes first.
     *
     *  The comparison that a sift makes at each level, on its way down,
     *  between the two children of an entry that has both.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     *  @param[in] ptr the items of the heap.
     *  @param[in] i the entry.
     *  @param[in] r right boundary (inclusive).
     *  @param[in] cmp comparison criteria.
     *  @return the child of `i` that goes first, the left one if neither
     *          goes before the other; an entry after `r` if `i` has no
     *          child.
     *  @throws what the comparison throws.
     */
    template <class A, class Compare>
    inline constexpr
    size_t first_child(A ptr, const size_t i, const size_t r, Compare & cmp)
    {
      size_t c = l_index(i); // left child index (c = 2 * i)
      if (c > r) [[unlikely]] // does it have a left child?
        return c; // no

      // Prefetch grandchildren for next iteration, in the program that runs
      if (const size_t gc = l_index(c); gc <= r and not std::is_constant_evaluated())
        __builtin_prefetch(std::addressof(ptr[gc]), 0, 1);

      if (c + 1 <= r) // does it have a right child?
        if (cmp(ptr[c + 1], ptr[c])) // yes ==> pick the smaller child
          c++;

      return c;
    }

    /** @brief The parent of an entry.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     *  @param[in] ptr the items of the heap.
     *  @param[in] i the entry.
     *  @param[in] l left boundary (inclusive).
     *  @return the parent of `i`, which is in the range only if `i > l`.
     */
    template <class A>
    inline constexpr
    size_t parent_of(A ptr, const size_t i, const size_t l)
    {
      const size_t p = u_index(i); // parent index (p = i / 2)

      // Prefetch grandparent for next iteration, in the program that runs
      if (const size_t gp = u_index(p); gp >= l and not std::is_constant_evaluated())
        __builtin_prefetch(std::addressof(ptr[gp]), 0, 1);

      return p;
    }

    /** @brief Whether a direct initialization moves an item with no throw,
     *         and a copy initialization may throw or cannot be made.
     *
     *  So it is when the move constructor of the item is explicit and does
     *  not throw, and its copy constructor may throw or is deleted: a
     *  direct initialization, `T x(std::move(y))`, takes the move
     *  constructor, and a copy initialization, `T x = std::move(y)`, takes
     *  no constructor that is explicit.
     *
     *  @tparam T the type of the item.
     */
    template <class T>
    inline constexpr bool moves_only_directly =
      std::is_nothrow_constructible_v<T, T &&> and not std::is_nothrow_convertible_v<T &&, T>;

    /** @brief Exchange two items.
     *
     *  By std::swap(), but for an item that moves_only_directly says, which
     *  is exchanged by three moves, with a direct initialization. The
     *  generic std::swap() of libstdc++ and that of the library of MSVC
     *  initialize their temporary by copy: they would copy such an item,
     *  or could not be instantiated, and they say that they do not throw,
     *  so that a copy that throws would end the program. That of libc++
     *  initializes it directly, as this one does.
     *
     *  @tparam T the type of the items.
     *  @param[in,out] a an item.
     *  @param[in,out] b another item.
     *  @throws what the moves of the items throw, if std::swap() says that
     *          they may: for such an item, what its move assignment throws.
     */
    template <class T>
    inline constexpr
    void swap_items(T & a, T & b) noexcept(noexcept(std::swap(a, b)))
    {
      if constexpr (moves_only_directly<T>)
        {
          T tmp(std::move(a));
          a = std::move(b);
          b = std::move(tmp);
        }
      else
        std::swap(a, b);
    }

    /** @brief Take back down an item that sift_up() took up.
     *
     *  The item is exchanged with each item of its way, which the indexes
     *  give: the ancestors of an entry are its index without its last bits.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     *  @param[in,out] ptr the items of the heap.
     *  @param[in] i the entry where the item is.
     *  @param[in] r the entry where it was: `i`, or one below it.
     */
    template <class A>
    inline constexpr
    void undo_sift_up(A ptr, size_t i, const size_t r)
    {
      for (auto levels = std::bit_width(r) - std::bit_width(i); levels != 0; )
        {
          const size_t c = r >> --levels; // the child of i on the way to r
          arrayheap_detail::swap_items(ptr[i], ptr[c]);
          i = c;
        }
    }

    /** @brief Take back up an item that sift_down() took down.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     *  @param[in,out] ptr the items of the heap.
     *  @param[in] i the entry where the item is.
     *  @param[in] l the entry where it was: `i`, or one above it.
     */
    template <class A>
    inline constexpr
    void undo_sift_down(A ptr, size_t i, const size_t l)
    {
      for (; i != l; i = u_index(i))
        arrayheap_detail::swap_items(ptr[i], ptr[u_index(i)]);
    }

    /** @brief Move the element at position `l` downwards to its place, by
     *         exchanges.
     *
     *  What sift_down() does with the items that do not move a hole: the
     *  element is exchanged with a child at each level.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     *  @param[in,out] ptr the items of the heap.
     *  @param[in] l left boundary (inclusive) / starting index.
     *  @param[in] r right boundary (inclusive).
     *  @param[in] cmp comparison criteria.
     *  @return the entry where the element went: `l`, or one below it.
     *  @throws what the comparison throws, with the range as it was if the
     *          exchange of two items does not throw.
     */
    template <class A, class Compare>
    inline constexpr
    size_t exchange_down(A ptr, const size_t l, const size_t r, Compare & cmp)
    {
      size_t i = l;
      try
        {
          while (true)
            {
              size_t c = l_index(i); // left child index (c = 2 * i)
              if (c > r) [[unlikely]] // does it have a left child?
                return i; // no ==> stop

              // Prefetch grandchildren for next iteration, in the program that runs
              if (const size_t gc = l_index(c); gc <= r and not std::is_constant_evaluated())
                __builtin_prefetch(std::addressof(ptr[gc]), 0, 1);

              if (c + 1 <= r) // does it have a right child?
                if (cmp(ptr[c + 1], ptr[c])) // yes ==> pick the smaller child
                  c++;

              if (cmp(ptr[i], ptr[c])) [[likely]] // does the heap property hold?
                return i; // yes ==> stop

              arrayheap_detail::swap_items(ptr[c], ptr[i]);
              i = c;
            }
        }
      catch (...)
        {
          undo_sift_down(ptr, i, l);
          throw;
        }
    }

    /** @brief Move the element at position `r` upwards to its place, by
     *         exchanges.
     *
     *  What sift_up() does with the items that do not move a hole: the
     *  element is exchanged with its parent at each level.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     *  @param[in,out] ptr the items of the heap.
     *  @param[in] l left boundary (inclusive).
     *  @param[in] r right boundary (inclusive) / starting index.
     *  @param[in] cmp comparison criteria.
     *  @return a mutable reference to the element after it has been placed.
     *  @throws what the comparison throws, with the range as it was if the
     *          exchange of two items does not throw.
     */
    template <class A, class Compare>
    inline constexpr
    decltype(auto) exchange_up(A ptr, const size_t l, const size_t r, Compare & cmp)
    {
      size_t i = r;
      try
        {
          for (size_t p; i > l; i = p)
            {
              p = u_index(i); // parent index (p = i / 2)

              // Prefetch grandparent for next iteration, in the program that runs
              if (const size_t gp = u_index(p); gp >= l and not std::is_constant_evaluated())
                __builtin_prefetch(std::addressof(ptr[gp]), 0, 1);

              if (cmp(ptr[p], ptr[i])) [[likely]] // does the heap property hold?
                return ptr[i]; // yes, the entire range is already a heap

              arrayheap_detail::swap_items(ptr[p], ptr[i]); // swap nodes and restore level p
            }
        }
      catch (...)
        {
          undo_sift_up(ptr, i, r);
          throw;
        }

      return ptr[i];
    }

    /** @brief Move the element at position `l` downwards to its place,
     *         through a hole.
     *
     *  What sift_down() does with the items that move a hole. It makes the
     *  comparisons of exchange_down(), in the same order, and leaves each
     *  item in the same entry: the element leaves its entry, each child
     *  that goes first takes the hole above it, and the element takes the
     *  last hole. Nothing moves if the element is in its place.
     *
     *  The result of each comparison is converted to bool before `or`,
     *  `and` or `not` take it: those of its type, if it had them, would not
     *  stop before comparing an entry out of the range. And the element
     *  leaves its entry by the move constructor that moves_a_hole asks
     *  about, also when it is explicit.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     *  @param[in,out] ptr the items of the heap.
     *  @param[in] l left boundary (inclusive) / starting index.
     *  @param[in] r right boundary (inclusive).
     *  @param[in] cmp comparison criteria.
     *  @return the entry where the element went: `l`, or one below it.
     *  @throws what the comparison throws, with the range as it was.
     */
    template <class A, class Compare>
    inline constexpr
    size_t hole_down(A ptr, const size_t l, const size_t r, Compare & cmp)
    {
      size_t c = first_child(ptr, l, r, cmp);
      if (c > r or static_cast<bool>(cmp(ptr[l], ptr[c]))) // does the heap property hold?
        return l; // yes ==> stop: nothing moves

      Item_Of<A> item(std::move(ptr[l])); // its entry is the hole
      size_t i = l; // the hole
      try
        {
          do
            {
              ptr[i] = std::move(ptr[c]); // the child takes the hole
              i = c;
              c = first_child(ptr, i, r, cmp);
            }
          while (c <= r and not static_cast<bool>(cmp(item, ptr[c])));
        }
      catch (...)
        { // each item that went up goes back down, and the element to `l`
          for (; i != l; i = u_index(i))
            ptr[i] = std::move(ptr[u_index(i)]);
          ptr[l] = std::move(item);
          throw;
        }

      ptr[i] = std::move(item);
      return i;
    }

    /** @brief Move the element at position `r` upwards to its place,
     *         through a hole.
     *
     *  What sift_up() does with the items that move a hole. It makes the
     *  comparisons of exchange_up(), in the same order, and leaves each
     *  item in the same entry: the element leaves its entry, each parent
     *  that goes after it takes the hole below it, and the element takes
     *  the last hole. Nothing moves if the element is in its place.
     *
     *  The result of each comparison is converted to bool before `or`,
     *  `and` or `not` take it: those of its type, if it had them, would not
     *  stop before comparing an entry out of the range. And the element
     *  leaves its entry by the move constructor that moves_a_hole asks
     *  about, also when it is explicit.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     *  @param[in,out] ptr the items of the heap.
     *  @param[in] l left boundary (inclusive).
     *  @param[in] r right boundary (inclusive) / starting index.
     *  @param[in] cmp comparison criteria.
     *  @return a mutable reference to the element after it has been placed.
     *  @throws what the comparison throws, with the range as it was.
     */
    template <class A, class Compare>
    inline constexpr
    decltype(auto) hole_up(A ptr, const size_t l, const size_t r, Compare & cmp)
    {
      size_t p = parent_of(ptr, r, l);
      if (r <= l or static_cast<bool>(cmp(ptr[p], ptr[r]))) // does the heap property hold?
        return ptr[r]; // yes ==> stop: nothing moves

      Item_Of<A> item(std::move(ptr[r])); // its entry is the hole
      size_t i = r; // the hole
      try
        {
          do
            {
              ptr[i] = std::move(ptr[p]); // the parent takes the hole
              i = p;
              p = parent_of(ptr, i, l);
            }
          while (i > l and not static_cast<bool>(cmp(ptr[p], item)));
        }
      catch (...)
        { // each item that went down goes back up, and the element to `r`
          for (auto levels = std::bit_width(r) - std::bit_width(i); levels != 0; )
            {
              const size_t c = r >> --levels; // the child of i on the way to r
              ptr[i] = std::move(ptr[c]);
              i = c;
            }
          ptr[r] = std::move(item);
          throw;
        }

      ptr[i] = std::move(item);
      return ptr[i];
    }

    /** @brief Move the element at position `l` downwards to its place.
     *
     *  What sift_down() does, with its result: through a hole or by
     *  exchanges, as moves_a_hole says of the items.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     *  @param[in,out] ptr the items of the heap.
     *  @param[in] l left boundary (inclusive) / starting index.
     *  @param[in] r right boundary (inclusive).
     *  @param[in] cmp comparison criteria.
     *  @return the entry where the element went: `l`, or one below it.
     *  @throws what the comparison throws, with the range as it was if the
     *          exchange of two items does not throw.
     */
    template <class A, class Compare>
    inline constexpr
    size_t sift_down(A ptr, const size_t l, const size_t r, Compare & cmp)
    {
      if constexpr (moves_a_hole<A>)
        return hole_down(ptr, l, r, cmp);
      else
        return exchange_down(ptr, l, r, cmp);
    }

    /** @brief Move the element at position `r` upwards to its place.
     *
     *  What sift_up() does, on the items of any array numbered from 1:
     *  through a hole or by exchanges, as moves_a_hole says of the items.
     *
     *  @tparam A the items numbered from 1: a pointer to the entry 0 of
     *          the array, or a From_One.
     *  @param[in,out] ptr the items of the heap.
     *  @param[in] l left boundary (inclusive).
     *  @param[in] r right boundary (inclusive) / starting index.
     *  @param[in] cmp comparison criteria.
     *  @return a mutable reference to the element after it has been placed.
     *  @throws what the comparison throws, with the range as it was if the
     *          exchange of two items does not throw.
     */
    template <class A, class Compare>
    inline constexpr
    decltype(auto) sift_up(A ptr, const size_t l, const size_t r, Compare & cmp)
    {
      if constexpr (moves_a_hole<A>)
        return hole_up(ptr, l, r, cmp);
      else
        return exchange_up(ptr, l, r, cmp);
    }
  }

  /** Restore the heap property by moving the element at position `r` upwards.

      This operation assumes the range `[l, r-1]` already satisfies the heap
      property and then restores it for the whole range `[l, r]`. If the
      comparison throws, the element goes back to `r`.

      @tparam T element type
      @tparam Compare comparator defining the heap order
      @param[in,out] ptr 1-based array backing the heap
      @param[in] l left boundary (inclusive)
      @param[in] r right boundary (inclusive)
      @param[in] cmp comparison criteria
      @return a mutable reference to the element after it has been placed
      @throws what the comparison throws, with the range as it was if the
              exchange of two items does not throw.
      @ingroup Algorithms
  */
  template <typename T, class Compare>
  inline
  T &sift_up(T *ptr, const size_t l, const size_t r, Compare & cmp)
  {
    return arrayheap_detail::sift_up(ptr, l, r, cmp);
  }

  /** Restore the heap property by moving the element at position `l` downwards.

      This operation assumes the subtrees below `l` satisfy the heap property
      and then restores it for the whole range `[l, r]`. If the comparison
      throws, the element goes back to `l`.

      @tparam T element type
      @tparam Compare comparator defining the heap order
      @param[in,out] ptr 1-based array backing the heap
      @param[in] l left boundary (inclusive) / starting index
      @param[in] r right boundary (inclusive)
      @param[in] cmp comparison criteria
      @throws what the comparison throws, with the range as it was if the
              exchange of two items does not throw.
      @ingroup Algorithms
  */
  template <typename T, class Compare>
  inline
  void sift_down(T *ptr, const size_t l, const size_t r, Compare & cmp)
  {
    arrayheap_detail::sift_down(ptr, l, r, cmp);
  }

  /** Restore the heap property by sifting down and then sifting up.

      Used when the element at `i` might need to move in either direction.

      @tparam T element type
      @tparam Compare comparator defining the heap order
      @param[in,out] ptr 1-based array backing the heap
      @param[in] l left boundary (inclusive)
      @param[in] i position to update
      @param[in] r right boundary (inclusive)
      @param[in] cmp comparison criteria
      @throws what the comparison throws, with the range as it was if the
              exchange of two items does not throw.
      @ingroup Algorithms
  */
  template <typename T, class Compare>
  inline
  void sift_down_up(T *ptr, const size_t l, const size_t i, const size_t r,
                    Compare & cmp)
  {
    const size_t down = arrayheap_detail::sift_down(ptr, i, r, cmp);
    try
      {
        sift_up<T, Compare>(ptr, l, i, cmp);
      }
    catch (...)
      { // sift_up() left the range as sift_down() left it
        arrayheap_detail::undo_sift_down(ptr, down, i);
        throw;
      }
  }

  /** Sort an array using the heapsort algorithm.

      `heapsort(array, n)` builds a heap on top of the range and performs
      repeated extractions. The running time is \f$O(n \log n)\f$ and does
      not require additional memory.

      @tparam T element type
      @tparam Compare comparator defining the heap order
      @param[in,out] array pointer to the first element to sort
      @param[in] n number of elements in the range
      @param[in] cmp comparison function (default: Aleph::less<T>)
      @see insertion_sort() quicksort_rec() mergesort()
      @see selection_sort() faster_heapsort()
      @ingroup Algorithms
  */
  template <typename T, class Compare = Aleph::less<T>>
    requires StrictWeakOrder<Compare, T>
  inline constexpr
  void heapsort(T *array, const size_t n, const Compare & cmp = Compare())
  {
    if (n < 2)
      return; // nothing to sort: array may be null, and is not moved

    Inversed_Compare<T, Compare> inv_cmp(cmp);

    // the items from 1, with no pointer to an entry before the array
    const arrayheap_detail::From_One<T> items{array};
    for (size_t i = 2; i <= n; ++i)
      arrayheap_detail::sift_up(items, 1, i, inv_cmp);
    for (size_t i = n; i > 1; --i)
      {
        arrayheap_detail::swap_items(items[1], items[i]); // place the i-th item at the root
        arrayheap_detail::sift_down(items, 1, i - 1, inv_cmp);
      }
  }

  /** Optimized version of heapsort.

      `faster_heapsort(array, n)` builds the heap bottom-up (starting at
      `n / 2`) and therefore performs fewer comparisons during the build
      phase.

      @tparam T element type
      @tparam Compare comparator defining the heap order
      @param[in,out] array pointer to the first element to sort
      @param[in] n number of elements in the range
      @param[in] cmp comparison function (default: Aleph::less<T>)
      @see insertion_sort() quicksort_rec() mergesort() heapsort()
      @see selection_sort()
      @ingroup Algorithms
  */
  template <typename T, class Compare = Aleph::less<T>>
    requires StrictWeakOrder<Compare, T>
  inline constexpr
  void faster_heapsort(T *array, const size_t n, const Compare & cmp = Compare())
  {
    if (n < 2)
      return; // nothing to sort: array may be null, and is not moved

    Inversed_Compare<T, Compare> inv_cmp(cmp);

    // the items from 1, with no pointer to an entry before the array
    const arrayheap_detail::From_One<T> items{array};
    for (size_t i = n / 2; i >= 1; --i)
      arrayheap_detail::sift_down(items, i, n, inv_cmp);
    for (size_t i = n; i > 1; --i)
      {
        arrayheap_detail::swap_items(items[1], items[i]); // place the i-th item at the root
        arrayheap_detail::sift_down(items, 1, i - 1, inv_cmp);
      }
  }

  /** Check whether a range satisfies the heap property.

      @tparam T element type
      @tparam Compare comparator defining the heap order
      @param[in] array 1-based array backing the heap
      @param[in] l left boundary (inclusive)
      @param[in] r right boundary (inclusive)
      @param[in] cmp comparison criteria
      @return true if `[l, r]` satisfies the heap property under `cmp`
      @ingroup Algorithms
  */
  template <typename T, class Compare = Aleph::less<T>>
    requires StrictWeakOrder<Compare, T>
  bool valid_heap(T *array, const size_t l, const size_t r,
                  const Compare & cmp = Compare())
  {
    size_t i;
    for (i = l_index(l) /* i = 2*l */; i <= r; i++)
      if (cmp(array[i], array[u_index(i)]))
        break;
    return i > r;
  }

  /** Fixed-capacity binary heap backed by a raw array.

      The heap stores elements from index 1 to `num_items` and keeps
      index 0 as sentinel, which simplifies the `parent/child`
      arithmetic.

      @par What an exception leaves
      Each operation says what it leaves when the comparison throws: the
      heap as it was, if the exchange of two items does not throw. When an
      operation of an item throws, its copy, its move or its exchange with
      another item, the guarantee is the basic one, as in the containers
      of the standard library: the heap has the count that it had or the
      one that the operation was giving it, which is that of the other
      heap in a copy assignment and one item fewer in remove(), and each
      of its entries holds an item in the state in which that operation
      left it. An item may then be lost or moved from, and the items may
      be out of order, so that the heap no longer gives its least item
      first: it may be destroyed or assigned to. A heap of items whose move
      and exchange do not throw, as nearly all are, comes to that only in
      its copy assignment, when the copy of an item throws.

      @tparam T element type
      @tparam Compare comparator defining the priority order

      @see DynArrayHeap BinHeap DynBinHeap
      @ingroup Trees
  */
  template <typename T, class Compare = Aleph::less<T>>
    requires StrictWeakOrder<Compare, T>
  class ArrayHeap : public LocateFunctions<ArrayHeap<T, Compare>, T>,
                    public FunctionalMethods<ArrayHeap<T, Compare>, T>,
                    public GenericItems<ArrayHeap<T, Compare>, T>,
                    public StlAlephIterator<ArrayHeap<T, Compare>>
  {
    T *array = nullptr;
    mutable size_t dim = 0;
    size_t num_items = 0;

    mutable bool array_allocated = false;

    Compare cmp;

    // Whether neither the comparison of two items nor the conversion of its
    // result to bool can throw: the conversion that a condition makes, which
    // for a result of a class type may be another function than that of an
    // implicit conversion
    static constexpr bool nothrow_cmp =
      noexcept(static_cast<bool>(std::declval<Compare &>()(std::declval<T &>(),
                                                           std::declval<T &>())));

    static size_t r_index(const size_t & i)
    {
      return (i << 1) + 1; // multiply i by 2 and add 1
    }

  public:
    /** Allocate internal storage and reset the heap.

        @param[in] new_dim new capacity (number of usable heap slots)
        @throw invalid_argument if `new_dim == 0`
        @throw overflow_error if the array of `new_dim` + 1 entries, with
               the entry 0 that a heap does not use, does not fit in a
               `size_t`. Then the heap is as it was.
        @throw bad_alloc if there is no memory for the array; the heap is
               then as it was.
    */
    void allocate_storage(const size_t new_dim)
    {
      ah_invalid_argument_if(new_dim == 0) << "Heap capacity must be positive";
      // Before new[]: its count new_dim + 1 wraps for the maximum of size_t,
      // and for a count whose bytes do not fit, what new[] asks of the
      // allocator depends on the compiler
      ah_overflow_error_if(new_dim >= std::numeric_limits<size_t>::max() / sizeof(T))
        << "ArrayHeap: capacity " << new_dim << " and the entry 0 do not fit in a size_t";

      T *ptr = new T[new_dim + 1];
      if (array_allocated)
        delete [] array;

      array = ptr;
      dim = new_dim;
      num_items = 0;
      array_allocated = true;
    }

    /** Swap all state with another heap.

        @param[in,out] h other heap
    */
    void swap(ArrayHeap & h) noexcept
    {
      std::swap(array, h.array);
      std::swap(dim, h.dim);
      std::swap(num_items, h.num_items);
      std::swap(array_allocated, h.array_allocated);
      std::swap(cmp, h.cmp);
    }

    using Item_Type = T;

    using Key_Type = T;

    Special_Ctors(ArrayHeap, T);

    /** Construct an empty heap with internal storage.

        @param[in] d capacity (number of usable heap slots)
        @param[in] cmp_fct comparator
        @throw invalid_argument if `d == 0`
        @throw overflow_error if the array of `d` + 1 entries, with the
               entry 0 that a heap does not use, does not fit in a `size_t`
        @throw bad_alloc if there is no memory for the array
    */
    ArrayHeap(const size_t d = 1024, Compare cmp_fct = Compare())
      : array(nullptr), cmp(cmp_fct)
    {
      allocate_storage(d);
    }

    /** Construct an empty heap using an external buffer.

        The heap will not manage the lifetime of `ptr`.

        @param[in] ptr external buffer (must have at least `d + 1` elements)
        @param[in] d capacity (number of usable heap slots)
        @param[in] cmp_fct comparator
        @throw invalid_argument if `ptr == nullptr` or `d == 0`
    */
    ArrayHeap(T *ptr, const size_t & d, Compare cmp_fct = Compare())
      : array(ptr), dim(d), cmp(cmp_fct)
    {
      ah_invalid_argument_if(ptr == nullptr or d == 0) << "ArrayHeap requires non-null buffer";
    }

    ArrayHeap(const ArrayHeap & h)
      : array(nullptr), cmp(h.cmp)
    {
      allocate_storage(h.dim);
      num_items = h.num_items;
      for (size_t i = 1; i <= num_items; ++i)
        array[i] = h.array[i];
    }

    ArrayHeap(ArrayHeap && h) noexcept
      : cmp(h.cmp)
    {
      swap(h);
    }

    ArrayHeap &operator =(const ArrayHeap & h)
    {
      if (this == &h)
        return *this;

      if (dim < h.dim)
        allocate_storage(h.dim);

      num_items = h.num_items;
      for (size_t i = 1; i <= num_items; ++i)
        array[i] = h.array[i];
      cmp = h.cmp;

      return *this;
    }

    ArrayHeap &operator =(ArrayHeap && h)
      noexcept
    {
      swap(h);
      return *this;
    }

    /** Destructor. */
    virtual ~ArrayHeap()
    {
      if (array_allocated and array != nullptr)
        delete [] array;
    }

    /** Return a mutable reference to the minimum element.

        @throw underflow_error if the heap is empty
    */
    T &top()
    {
      ah_underflow_error_if(num_items == 0) << "Heap is empty";

      return array[1];
    }

    /** Return a const reference to the minimum element.

        @throw underflow_error if the heap is empty
    */
    const T &top() const
    {
      ah_underflow_error_if(num_items == 0) << "Heap is empty";

      return array[1];
    }

    /** Insert an element without checking capacity.

        @param[in] key value to insert
        @return a mutable reference to the inserted element
        @throws what the comparison or the copy of @p key throw, with the
                heap as it was if the exchange of two items does not throw.
        @warning This method does not check for overflow.
        @see insert()
    */
    T &insert_ne(const T & key)
    {
      // The element is counted once it is in its place: if the comparison
      // throws, sift_up() takes it back to the entry after the last one,
      // which is not of the heap
      const size_t r = num_items + 1;
      array[r] = key;
      T & ret = sift_up(array, 1, r, cmp);
      num_items = r;
      return ret;
    }

    /** Insert an element without checking capacity (move overload).

        @param[in] key value to insert
        @return a mutable reference to the inserted element
        @throws what the comparison throws, with the heap as it was if the
                exchange of two items does not throw, and @p key too, which
                takes its item back by a move assignment. If that
                assignment throws too, what it throws goes out instead, and
                the item of @p key is lost.
        @note @p key may be an item of this heap. The move, which comes
              before the comparisons, changes that item where it is, and the
              heap does not put that item in order again.
        @warning This method does not check for overflow.
        @see insert()
    */
    T &insert_ne(T && key)
    {
      const size_t r = num_items + 1;
      T & entry = array[r]; // not of the heap until it is counted
      entry = std::move(key);
      try
        {
          T & ret = sift_up(array, 1, r, cmp);
          num_items = r;
          return ret;
        }
      catch (...)
        { // sift_up() took the element back to its entry
          key = std::move(entry);
          throw;
        }
    }

    /** Insert an element into the heap.

        `insert(key)` stores a copy of `key` inside the heap.

        @param[in] key value to insert.
        @return a mutable reference to the inserted element.
        @throw overflow_error if the internal array is full.
    */
    T &insert(const T & key)
    {
      ah_overflow_error_if(num_items >= dim) << "Heap out of capacity";
      return insert_ne(key);
    }

    /** Insert an element into the heap (move overload).

        @param[in] key value to insert
        @return a mutable reference to the inserted element
        @throw overflow_error if the internal array is full
        @see insert(const T &)
    */
    T &insert(T && key)
    {
      ah_overflow_error_if(num_items >= dim) << "Heap out of capacity";
      return insert_ne(std::move(key));
    }

    /** Synonym for insert().

        @param[in] key value to insert
        @return a mutable reference to the inserted element
        @see insert()
    */
    T &put(const T & key) { return insert(key); }

    /** Synonym for insert().

        @param[in] key value to insert
        @return a mutable reference to the inserted element
        @see insert()
    */
    T &append(const T & key) { return insert(key); }

    /** Synonym for insert() (move overload).

        @param[in] key value to insert
        @return a mutable reference to the inserted element
        @see insert(T &&)
    */
    T &put(T && key) { return insert(std::move(key)); }

    /** Synonym for insert() (move overload).

        @param[in] key value to insert
        @return a mutable reference to the inserted element
        @see insert(T &&)
    */
    T &append(T && key) { return insert(std::move(key)); }

    /** Remove the smallest element in the heap and return a copy of its value.

        `getMin()` extracts the element with the lowest value according to the
        configured comparator.

        @throw underflow_error if the heap is empty.
        @throws what the comparison throws, with the heap as it was if the
                move of the items and the exchange of two of them do not
                throw.
        @return the removed value.
    */
    T getMin()
    {
      ah_underflow_error_if(num_items == 0) << "Heap is empty";

      // The last item takes the place of the minimum and goes down from it.
      // If the comparison throws, sift_down() takes it back to the root,
      // and the two go back to their entries
      const size_t n = num_items - 1; // the items that stay
      T ret_val(std::move(array[1])); // by the move constructor, explicit or not
      if (n > 0)
        {
          T & last = array[n + 1];
          array[1] = std::move(last);
          try
            {
              sift_down(array, 1, n, cmp);
            }
          catch (...)
            {
              last = std::move(array[1]);
              array[1] = std::move(ret_val);
              throw;
            }
        }
      num_items = n;
      return ret_val;
    }

    /** @brief See `getMin()`. */
    T get()
    {
      return getMin();
    }

    /** @brief See `getMin()`. */
    T getMax()
    {
      return getMin();
    }

    /** Return the number of elements currently stored. */
    [[nodiscard]] constexpr size_t size() const noexcept { return num_items; }

    /** Return true if the heap is empty. */
    [[nodiscard]] constexpr bool is_empty() const noexcept { return num_items == 0; }

    /** Return the maximum number of elements that can be stored.

        This excludes the sentinel slot at index 0.
    */
    [[nodiscard]] constexpr size_t capacity() const noexcept { return dim; }

    /** Update the priority of an element stored in the heap.

        `update(data)` takes a reference to an element inside the heap,
        presumably modified, and updates its priority inside the heap.

        The reference must have been obtained via a previous call to
        `insert()`.

        @param[in] data reference to the element inside the heap to update
        @throws what the comparison throws. Then no item has moved, if the
                exchange of two items does not throw: the heap is as it was
                before the call, with @p data at its place, where its new
                priority may be out of order.
        @see insert()
        @note It is essential that `data` is a valid reference into this heap.
        Results are unpredictable (and probably fatal) if this is not the case.
    */
    void update(T & data)
    {
      ah_underflow_error_if(num_items == 0) << "Heap is empty";

      assert(std::addressof(data) >= array + 1 and std::addressof(data) <= array + num_items);

      const auto i = static_cast<size_t>(std::addressof(data) - array);
      sift_down_up(array, 1, i, num_items, cmp);
    }

    /** Remove an element from the heap given a reference to it.

        The reference must refer to an element stored in this heap.

        @param[in,out] item reference to the element to remove
        @throw underflow_error if the heap is empty
        @throws what the comparison throws, with the heap as it was if the
                exchange of two items does not throw.
        @note It is essential that `item` is a valid reference into this heap.
        @note The items need no default constructor.
        @note The last item of the array is removed where it is: it stays in
              its entry, with what it holds, until another item takes the
              entry or the array is destroyed. With a comparison that may
              throw, so does any other item that is removed, unless it can be
              emptied with no throw: by a default constructor and a move
              assignment that do not throw or, failing that, by a move
              constructor that does not.
    */
    void remove(T & item)
    {
      ah_underflow_error_if(num_items == 0) << "Heap is empty";

      assert(std::addressof(item) >= array + 1 and std::addressof(item) <= array + num_items);

      const auto idx = static_cast<size_t>(std::addressof(item) - array);
      if (idx == num_items)
        {
          --num_items;
          return;
        }

      const size_t n = num_items - 1; // the items that stay
      T & last = array[n + 1];
      if constexpr (nothrow_cmp)
        { // nothing to undo: the last item takes the place of the removed one
          item = std::move(last);
          num_items = n;
          sift_down_up(array, 1, idx, n, cmp);
        }
      else
        {
          // The removed item must outlive the comparisons: it exchanges its
          // entry with the last one, which goes to its place from there. If
          // the comparison throws, sift_down_up() takes it back there, and
          // the two exchange their entries again
          arrayheap_detail::swap_items(item, last);
          try
            {
              sift_down_up(array, 1, idx, n, cmp);
            }
          catch (...)
            {
              arrayheap_detail::swap_items(item, last);
              throw;
            }
          num_items = n;

          // The item is out, and nothing may throw any more. Its entry is
          // emptied by what cannot throw: it takes an empty item or, failing
          // that, the item is moved out of it. With neither, the item stays
          // there until another one takes the entry
          if constexpr (std::is_nothrow_default_constructible_v<T> and
                        std::is_nothrow_move_assignable_v<T>)
            last = T();
          else if constexpr (std::is_nothrow_move_constructible_v<T>)
            [[maybe_unused]] T taken(std::move(last));
        }
    }

    /** Return a mutable reference to the i-th entry (1-based).

        No bounds checking is performed.

        @param[in] i index
        @return mutable reference to entry `i`
    */
    T &operator [](const size_t i)
    {
      return array[i];
    }

    /** Const overload of operator[] (1-based).

        @param[in] i index
        @return const reference to entry `i`
    */
    const T &operator [](const size_t i) const
    {
      return array[i];
    }

    struct Iterator : public Array_Iterator<T>
    {
      Iterator(const ArrayHeap & h) noexcept
        : Array_Iterator<T>(no_exception_ctor, h.array + 1, h.dim, h.num_items)
      { /* empty */
      }

      /// The current item, read-only: the heap order must not be broken.
      [[nodiscard]] const T & get_curr() const { return Array_Iterator<T>::get_curr(); }

      /// @brief See `get_curr()`.
      [[nodiscard]] const T & get_curr_ne() const noexcept
      {
        return Array_Iterator<T>::get_curr_ne();
      }
    };

    /// Read-only iterator: the iterator of a constant container.
    using Const_Iterator = Aleph::Const_Iterator<Iterator>;

  private:
    // superfast array traversal
    template <class Operation>
    bool traverse_impl(Operation & operation)
    {
      for (size_t i = 1; i <= num_items; ++i)
        if (not static_cast<bool>(operation(array[i])))
          return false;

      return true;
    }

    // Constant traversal: each item is handed out as a constant reference
    template <class Operation>
    bool const_traverse_impl(Operation & operation) const
    {
      for (size_t i = 1; i <= num_items; ++i)
        if (not static_cast<bool>(operation(static_cast<const T &>(array[i]))))
          return false;

      return true;
    }

  public:
    /** Traverse all elements (const overload).

        Iterates over indices `[1, size()]` and applies `operation` to each
        element until it returns false.

        @tparam Operation callable type
        @param[in,out] operation functor to apply
        @return false if traversal was stopped early, true otherwise
    */
    template <class Operation>
      requires Aleph::PredicateWith<Operation &, const T &>
    bool traverse(Operation & operation) const
      noexcept(Aleph::NothrowPredicateWith<Operation &, const T &>)
    {
      return const_traverse_impl(operation);
    }

    /** Traverse all elements.

        @tparam Operation callable type
        @param[in,out] operation functor to apply
        @return false if traversal was stopped early, true otherwise
    */
    template <class Operation>
      requires Aleph::PredicateWith<Operation &, T &>
    bool traverse(Operation & operation)
      noexcept(Aleph::NothrowPredicateWith<Operation &, T &>)
    {
      return traverse_impl(operation);
    }

    /** Traverse all elements (const forwarding overload).

        @tparam Operation callable type
        @param[in] operation functor to apply
        @return false if traversal was stopped early, true otherwise
    */
    template <class Operation>
      requires Aleph::PredicateWith<Operation &, const T &>
    bool traverse(Operation && operation = Operation()) const
      noexcept(Aleph::NothrowPredicateWith<Operation &, const T &>)
    {
      return const_traverse_impl(operation);
    }

    /** Traverse all elements (forwarding overload).

        @tparam Operation callable type
        @param[in] operation functor to apply
        @return false if traversal was stopped early, true otherwise
    */
    template <class Operation>
      requires Aleph::PredicateWith<Operation &, T &>
    bool traverse(Operation && operation = Operation())
      noexcept(Aleph::NothrowPredicateWith<Operation &, T &>)
    {
      return traverse_impl(operation);
    }
  };
} // end namespace Aleph
# endif /* TPL_ARRAYHEAP_H */
