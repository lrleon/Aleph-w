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

/** @file iterator_position_test.cc
 *  @brief The position that an iterator gives, after every move of it.
 *
 *  Some iterators of Aleph-w give their position with `get_pos()`: the
 *  count of items before the current one. This file checks, for every one
 *  of them, that the position and the current item follow each move.
 *
 *  The oracle is a model kept apart from the iterator: the identities of
 *  the items in the order of a first traversal, and a position `p` between
 *  -1 (before the first item) and `n`, the count of items (past the last
 *  one). After each move the iterator must say that it has a current item
 *  exactly when `0 <= p < n`, must give `p` as its position, and its
 *  current item must be the one of that position. Where it has an
 *  `is_last()`, it must be true exactly when `p` is `n - 1`, the position
 *  of the last item.
 *
 *  The dimensions, and the classes that cover each one:
 *
 *  - The iterator: each one that has `get_pos()`, one typed case for each,
 *    and the read-only wrapper `Const_Iterator` over five of them.
 *  - The count of items: 0, 1, 2 and 3 with every sequence of moves, and 9
 *    and 70 with long walks, which cross the units that the containers
 *    are made of.
 *  - The moves: `next()`, `next_ne()`, `prev()`, `prev_ne()`,
 *    `reset_first()`, `reset_last()`, `end()` and `set_pos(k)` for each `k`
 *    from 0 to `n`, those that the iterator has. Every sequence of up to
 *    five of them is run from the first position; each step works on a
 *    copy of the iterator, and an assignment is checked too.
 *  - The layout inside the container: a queue whose items go around the end
 *    of its array; a DynArray with blocks of four items; a BitArray of more
 *    than one byte; chained tables with one list, with lists of several
 *    buckets and with empty lists between them; open tables with a chain
 *    of probes, with deleted buckets between the busy ones, and with the
 *    first and the last bucket of the table busy.
 *  - A removal through the iterator, for those that have `del()`: every
 *    sequence of up to four moves, removals included, each one replayed on
 *    a container of its own.
 *  - An insertion through the iterator, which only the one of DynDlist has:
 *    each of its four members at each position of lists of 1 to 4 items.
 *  - A new iterator, built over memory filled with ones, as the stack may
 *    be: over 0, 1 and 3 items it is at the position zero, and so is one
 *    built without a container, where the iterator admits it.
 *  - The type of the position: `get_pos()` gives a `std::ptrdiff_t`, and
 *    `set_pos()` takes one, in each case.
 *  - Leaving the sequence and coming back: `prev()` from past the last
 *    item and `next()` from before the first one. The iterators of the
 *    arrays and of the open tables move to the last and to the first item;
 *    those of the lists and of the chained tables throw. Each case says
 *    which, and both are checked.
 *
 *  Not covered, and why:
 *
 *  - `next_ne()` and `prev_ne()` without a current item: their
 *    precondition.
 *  - The iterators of the trees with rank, whose `get_pos()` gives a
 *    `size_t`, and those of the graphs.
 *  - `get_pos()` of HTList after `end()`, which it leaves as it was: the
 *    list keeps no count of its items. The model stops checking the
 *    position there until the next reset.
 *  - Positions that do not fit in 32 bits: they need the sizes of
 *    `iterator_position_64_test.cc`.
 */

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

#include <tpl_array.H>
#include <tpl_memArray.H>
#include <tpl_arrayStack.H>
#include <tpl_arrayQueue.H>
#include <tpl_arrayHeap.H>
#include <tpl_dynArray.H>
#include <tpl_dynArrayHeap.H>
#include <bitArray.H>
#include <tpl_random_queue.H>
#include <tpl_olhash.H>
#include <tpl_odhash.H>
#include <tpl_lhash.H>
#include <tpl_linHash.H>
#include <tpl_dynSetHash.H>
#include <htlist.H>
#include <tpl_dynDlist.H>
#include <tpl_dynListQueue.H>
#include <tpl_dynListStack.H>

using namespace Aleph;

namespace
{
  /// What `next()` does from before the first item, and `prev()` from past
  /// the last one.
  enum class Outside
  {
    Moves,  ///< It goes to the first item, or to the last one.
    Throws  ///< It throws, as it does without a current item.
  };

  template <class It>
  concept Has_Next_Ne = requires(It it) { it.next_ne(); };

  template <class It>
  concept Has_Prev = requires(It it) { it.prev(); };

  template <class It>
  concept Has_Prev_Ne = requires(It it) { it.prev_ne(); };

  template <class It>
  concept Has_Is_Last = requires(const It it) { it.is_last(); };

  template <class It>
  concept Has_Set_Pos = requires(It it) { it.set_pos(0); };

  /// An iterator whose `set_pos()` takes every position: a parameter of
  /// fewer bits than `std::ptrdiff_t` would not take it between braces.
  template <class It>
  concept Takes_Every_Position = requires(It it, std::ptrdiff_t p) { it.set_pos({p}); };

  /// A case whose iterator removes its current item.
  template <class C>
  concept Removes = requires(C c, typename C::Iterator it) { c.del(it); };

  /// Whether the iterator of the case `C` throws from `next()` and from
  /// `prev()` wherever it is in an empty container, as Array_Iterator does.
  template <class C>
  constexpr bool never_moves_when_empty = requires { requires C::never_moves_when_empty; };

  /** The identity of the current item of `it`: its address, the pointer
      where the iterator gives pointers, and the value where it gives
      values, as the bits of a BitArray. */
  template <class It>
  std::uintptr_t identity(It & it)
  {
    using Item = decltype(it.get_curr());
    if constexpr (std::is_lvalue_reference_v<Item>)
      return reinterpret_cast<std::uintptr_t>(std::addressof(it.get_curr()));
    else if constexpr (std::is_pointer_v<Item>)
      return reinterpret_cast<std::uintptr_t>(it.get_curr());
    else
      return static_cast<std::uintptr_t>(it.get_curr());
  }

  /// The kinds of move of an iterator.
  enum class Kind
  {
    Next,
    Next_Ne,
    Prev,
    Prev_Ne,
    Reset_First,
    Reset_Last,
    End,
    Set_Pos,
    Del
  };

  /// A move of an iterator: its kind and, for `set_pos()`, the position.
  struct Move
  {
    Kind kind = Kind::Next;  ///< Which member is called.
    long long k = 0;         ///< The argument of `set_pos()`.
  };

  /// The text of a move, for the messages.
  std::string name_of(const Move & m)
  {
    switch (m.kind)
      {
      case Kind::Next: return "next()";
      case Kind::Next_Ne: return "next_ne()";
      case Kind::Prev: return "prev()";
      case Kind::Prev_Ne: return "prev_ne()";
      case Kind::Reset_First: return "reset_first()";
      case Kind::Reset_Last: return "reset_last()";
      case Kind::End: return "end()";
      case Kind::Set_Pos: return "set_pos(" + std::to_string(m.k) + ")";
      case Kind::Del: return "del()";
      }
    return "?";
  }

  /// Where the model says that the iterator is.
  struct State
  {
    long long p = 0;    ///< -1 before the first item, the count past the last one.
    bool known = true;  ///< Whether the iterator must give `p` as its position.
  };

  /// The result of replaying a sequence of moves.
  enum class Replay
  {
    Passed,
    Failed,
    Skipped  ///< A move of the sequence had its precondition unmet.
  };

  /** Drives the iterator of the case `C` beside the model. */
  template <class C>
  struct Walker
  {
    using It = typename C::Iterator;

    Array<std::uintptr_t> items;  ///< The identities, in the order of a first traversal.
    Array<Move> moves;            ///< The moves that the iterator has.
    Array<Move> path;             ///< The moves done so far.
    std::string failure;          ///< The first deviation; empty if there is none.

    /// The count of items of the model.
    long long n() const { return static_cast<long long>(items.size()); }

    /// Whether the model has a current item in `s`.
    bool has(const State & s) const { return s.p >= 0 and s.p < n(); }

    /// The deviation found and the moves that led to it.
    std::string report() const
    {
      std::string text = failure + ", after";
      for (size_t i = 0; i < path.size(); ++i)
        text += (i == 0 ? " " : ", ") + name_of(path(i));
      return path.size() == 0 ? failure + ", on a new iterator" : text;
    }

    /** Takes the items of `c` from a traversal with `next()`.

        @return whether the traversal gives `count` items, all different
        where the items have an identity. */
    bool learn(C & c, const size_t count)
    {
      items = Array<std::uintptr_t>();
      It it = c.it();
      for (; it.has_curr() and items.size() <= count; it.next())
        items.append(identity(it));
      if (items.size() != count)
        {
          failure = "a traversal with next() gives another count of items";
          return false;
        }
      if (C::items_have_identity)
        for (size_t i = 0; i < count; ++i)
          for (size_t j = i + 1; j < count; ++j)
            if (items(i) == items(j))
              {
                failure = "a traversal with next() gives an item twice";
                return false;
              }
      return true;
    }

    /// Fills `moves` with those that the iterator has; `with_del` adds the
    /// removal.
    void take_moves(const bool with_del)
    {
      moves = Array<Move>();
      moves.append(Move{Kind::Next});
      if constexpr (Has_Next_Ne<It>)
        moves.append(Move{Kind::Next_Ne});
      if constexpr (Has_Prev<It>)
        moves.append(Move{Kind::Prev});
      if constexpr (Has_Prev_Ne<It>)
        moves.append(Move{Kind::Prev_Ne});
      moves.append(Move{Kind::Reset_First});
      moves.append(Move{Kind::Reset_Last});
      moves.append(Move{Kind::End});
      if constexpr (Has_Set_Pos<It>)
        for (long long k = 0; k <= n(); ++k)
          moves.append(Move{Kind::Set_Pos, k});
      if (with_del)
        moves.append(Move{Kind::Del});
    }

    /// Whether the precondition of `m` holds in `s`.
    bool applicable(const Move & m, const State & s) const
    {
      switch (m.kind)
        {
        case Kind::Next_Ne:
        case Kind::Prev_Ne:
        case Kind::Del:
          return has(s);
        case Kind::Set_Pos:
          return m.k <= n();
        default:
          return true;
        }
    }

    /// Whether the iterator is where the model says.
    bool check(It & it, const State & s)
    {
      const bool current = has(s);
      if (it.has_curr() != current)
        {
          failure = std::string("has_curr() is ") + (current ? "false" : "true") + " at the position " +
                    std::to_string(s.p) + " of " + std::to_string(n()) + " items";
          return false;
        }
      if (s.known and static_cast<long long>(it.get_pos()) != s.p)
        {
          failure = "get_pos() is " + std::to_string(static_cast<long long>(it.get_pos())) + " at the position " +
                    std::to_string(s.p) + " of " + std::to_string(n()) + " items";
          return false;
        }
      if (current and identity(it) != items(static_cast<size_t>(s.p)))
        {
          failure = "the current item is not the one of the position " + std::to_string(s.p) + " of " +
                    std::to_string(n()) + " items";
          return false;
        }
      if constexpr (Has_Is_Last<It>)
        if (const bool last = current and s.p == static_cast<long long>(n()) - 1; it.is_last() != last)
          {
            failure = std::string("is_last() is ") + (last ? "false" : "true") + " at the position " +
                      std::to_string(s.p) + " of " + std::to_string(n()) + " items";
            return false;
          }
      return true;
    }

    /// Whether `f` throws an `E`.
    template <class E, class F>
    bool throws(F && f, const char *what)
    {
      try
        {
          f();
        }
      catch (const E &)
        {
          return true;
        }
      catch (const std::exception & e)
        {
          failure = std::string(what) + " throws another exception (" + e.what() + ")";
          return false;
        }
      failure = std::string(what) + " does not throw";
      return false;
    }

    /// Whether the model says that the iterator comes back into the
    /// sequence from outside of it, or throws.
    bool comes_back() const
    {
      return C::outside == Outside::Moves and not (n() == 0 and never_moves_when_empty<C>);
    }

    /** Applies `m` to the iterator and to the model, and compares them.

        @return false, with `failure` set, on a deviation. */
    bool step(C & c, It & it, State & s, const Move & m)
    {
      try
        {
          return checked_step(c, it, s, m);
        }
      catch (const std::exception & e)
        {
          failure = std::string("an exception that the model does not expect (") + e.what() + ")";
          return false;
        }
    }

    /// step(), which reports what this lets out.
    bool checked_step(C & c, It & it, State & s, const Move & m)
    {
      switch (m.kind)
        {
        case Kind::Next:
          if (s.p == n() or (s.p == -1 and not comes_back()))
            {
              if (not throws<std::overflow_error>([&it] { it.next(); }, "next() without a next item"))
                return false;
            }
          else
            {
              it.next();
              ++s.p;
            }
          break;
        case Kind::Next_Ne:
          if constexpr (Has_Next_Ne<It>)
            {
              it.next_ne();
              ++s.p;
            }
          break;
        case Kind::Prev:
          if constexpr (Has_Prev<It>)
            {
              if (s.p == -1 or (s.p == n() and not comes_back()))
                {
                  if (not throws<std::underflow_error>([&it] { it.prev(); }, "prev() without a previous item"))
                    return false;
                }
              else
                {
                  it.prev();
                  --s.p;
                }
            }
          break;
        case Kind::Prev_Ne:
          if constexpr (Has_Prev_Ne<It>)
            {
              it.prev_ne();
              --s.p;
            }
          break;
        case Kind::Reset_First:
          it.reset_first();
          s.p = 0;
          s.known = true;
          break;
        case Kind::Reset_Last:
          it.reset_last();
          s.p = n() - 1;
          s.known = true;
          break;
        case Kind::End:
          it.end();
          s.p = n();
          s.known = C::end_gives_the_count;
          break;
        case Kind::Set_Pos:
          if constexpr (Has_Set_Pos<It>)
            {
              it.set_pos(static_cast<std::ptrdiff_t>(m.k));
              s.p = m.k;
              s.known = true;
            }
          break;
        case Kind::Del:
          if constexpr (Removes<C>)
            {
              c.del(it); // the next item takes the position
              for (size_t i = static_cast<size_t>(s.p); i + 1 < items.size(); ++i)
                items(i) = items(i + 1);
              (void) items.remove_last();
            }
          break;
        }
      return check(it, s);
    }

    /** Runs every sequence of up to `depth` moves from the state `s` of
        `it`, each step on a copy of the iterator.

        @return false, with `failure` set, at the first deviation. */
    bool explore(C & c, const It & it, const State & s, const size_t depth)
    {
      for (size_t i = 0; i < moves.size(); ++i)
        {
          const Move m = moves(i);
          if (not applicable(m, s))
            continue;
          It moved = it; // the copy keeps the position
          State t = s;
          path.append(m);
          if (not step(c, moved, t, m))
            return false;
          It assigned = it;
          assigned = moved; // and so does the assignment
          if (not check(assigned, t))
            {
              failure += " (in an iterator assigned from it)";
              return false;
            }
          if (depth > 1 and not explore(c, moved, t, depth - 1))
            return false;
          (void) path.remove_last();
        }
      return true;
    }

    /// Applies `path` to a new iterator on a new container of `count` items.
    Replay replay(const size_t count)
    {
      C c(count);
      if (not learn(c, count))
        return Replay::Failed;
      It it = c.it();
      State s;
      for (size_t i = 0; i < path.size(); ++i)
        {
          if (not applicable(path(i), s))
            return Replay::Skipped;
          if (not step(c, it, s, path(i)))
            return Replay::Failed;
        }
      return Replay::Passed;
    }

    /** Runs every sequence of up to `depth` more moves, removals included,
        each one on a container of its own with `count` items.

        @return false, with `failure` set, at the first deviation. */
    bool explore_with_removals(const size_t count, const size_t depth)
    {
      for (size_t i = 0; i < moves.size(); ++i)
        {
          path.append(moves(i));
          const Replay result = replay(count);
          if (result == Replay::Failed)
            return false;
          if (result == Replay::Passed and depth > 1 and not explore_with_removals(count, depth - 1))
            return false;
          (void) path.remove_last();
        }
      return true;
    }
  };

  // The hash functions of the tables of the cases

  size_t same_key(const int & k) { return static_cast<size_t>(k); }
  size_t all_at_zero(const int &) { return 0; }
  size_t always_one(const int &) { return 1; }
  size_t in_three_lists(const int & k) { return static_cast<size_t>((k / 3) % 3); }

  /// A capacity for the tables that holds `n` keys far from their load limit.
  size_t table_len(const size_t n) { return 4 * n + 11; }

  /// The i-th key of the cases.
  int key(const size_t i) { return static_cast<int>(3 * i + 1); }

  // The cases: a container of `n` items and an iterator on its first item

  /// Array.
  struct Array_Case
  {
    using Iterator = Array<int>::Iterator;
    static constexpr const char *name = "Array";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool never_moves_when_empty = true;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    Array<int> c;
    explicit Array_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.append(key(i));
    }
    Iterator it() { return Iterator(c); }
  };

  /// MemArray.
  struct MemArray_Case
  {
    using Iterator = MemArray<int>::Iterator;
    static constexpr const char *name = "MemArray";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool never_moves_when_empty = true;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    MemArray<int> c;
    explicit MemArray_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.put(key(i));
    }
    Iterator it() { return Iterator(c); }
  };

  /// ArrayStack.
  struct ArrayStack_Case
  {
    using Iterator = ArrayStack<int>::Iterator;
    static constexpr const char *name = "ArrayStack";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool never_moves_when_empty = true;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    ArrayStack<int> c;
    explicit ArrayStack_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.push(key(i));
    }
    Iterator it() { return Iterator(c); }
  };

  /// FixedStack.
  struct FixedStack_Case
  {
    using Iterator = FixedStack<int>::Iterator;
    static constexpr const char *name = "FixedStack";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool never_moves_when_empty = true;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    FixedStack<int> c;
    explicit FixedStack_Case(const size_t n) : c(n + 4)
    {
      for (size_t i = 0; i < n; ++i)
        c.push(key(i));
    }
    Iterator it() { return Iterator(c); }
  };

  /** A queue over an array, with its first item at the start of the array
      or, with `Around`, at its last entry, so that from two items on they
      go around the end of the array.

      The queue turns with as many items as it will have, one out and one
      in at a time: an ArrayQueue that got nearly empty would shrink, and
      one that grew would be laid out from the start again. */
  template <class Queue, bool Around>
  struct Queue_Case
  {
    using Iterator = typename Queue::Iterator;
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool never_moves_when_empty = true;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    Queue c;

    /// The capacity for `n` items: the first power of two above them.
    static size_t capacity_for(const size_t n)
    {
      size_t capacity = 4;
      while (capacity <= n)
        capacity *= 2;
      return capacity;
    }

    explicit Queue_Case(const size_t n) : c(capacity_for(n))
    {
      if (not Around or n == 0)
        {
          for (size_t i = 0; i < n; ++i)
            c.put(key(i));
          return;
        }
      const size_t turns = capacity_for(n) - 1;
      for (size_t i = 0; i < n; ++i)
        c.put(0);
      for (size_t j = 0; j < turns; ++j)
        { // the last n that go in are the keys
          (void) c.get();
          c.put(j + n >= turns ? key(j + n - turns) : 0);
        }
    }
    Iterator it() { return Iterator(c); }
  };

  /// ArrayQueue from the start of its array.
  struct ArrayQueue_Case : Queue_Case<ArrayQueue<int>, false>
  {
    static constexpr const char *name = "ArrayQueue";
    using Queue_Case::Queue_Case;
  };

  /// ArrayQueue whose second item is at the start of its array.
  struct ArrayQueue_Around_Case : Queue_Case<ArrayQueue<int>, true>
  {
    static constexpr const char *name = "ArrayQueue_Around";
    using Queue_Case::Queue_Case;
  };

  /// FixedQueue from the start of its array.
  struct FixedQueue_Case : Queue_Case<FixedQueue<int>, false>
  {
    static constexpr const char *name = "FixedQueue";
    using Queue_Case::Queue_Case;
  };

  /// FixedQueue whose second item is at the start of its array.
  struct FixedQueue_Around_Case : Queue_Case<FixedQueue<int>, true>
  {
    static constexpr const char *name = "FixedQueue_Around";
    using Queue_Case::Queue_Case;
  };

  /// ArrayHeap.
  struct ArrayHeap_Case
  {
    using Iterator = ArrayHeap<int>::Iterator;
    static constexpr const char *name = "ArrayHeap";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool never_moves_when_empty = true;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    ArrayHeap<int> c;
    explicit ArrayHeap_Case(const size_t n) : c(n + 4)
    {
      for (size_t i = 0; i < n; ++i)
        c.insert(key(i));
    }
    Iterator it() { return Iterator(c); }
  };

  /// DynArray with blocks of four items and segments of four blocks.
  struct DynArray_Case
  {
    using Iterator = DynArray<int>::Iterator;
    static constexpr const char *name = "DynArray";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynArray<int> c;
    explicit DynArray_Case(const size_t n) : c(4, 2, 2)
    {
      for (size_t i = 0; i < n; ++i)
        c.append(key(i));
    }
    Iterator it() { return c.get_it(); }
  };

  /// The iterator that a constant DynArray gives.
  struct DynArray_Const_Case
  {
    using Iterator = decltype(std::declval<const DynArray<int> &>().get_it());
    static constexpr const char *name = "DynArray_Const";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynArray<int> c;
    explicit DynArray_Const_Case(const size_t n) : c(4, 2, 2)
    {
      for (size_t i = 0; i < n; ++i)
        c.append(key(i));
    }
    Iterator it() { return std::as_const(c).get_it(); }
  };

  /// DynArrayHeap.
  struct DynArrayHeap_Case
  {
    using Iterator = DynArrayHeap<int>::Iterator;
    static constexpr const char *name = "DynArrayHeap";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynArrayHeap<int> c;
    explicit DynArrayHeap_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.insert(key(i));
    }
    Iterator it() { return Iterator(c); }
  };

  /// BitArray, whose items are values: bits with no period.
  struct BitArray_Case
  {
    using Iterator = BitArray::Iterator;
    static constexpr const char *name = "BitArray";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = false;
    BitArray c;
    explicit BitArray_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.push(static_cast<unsigned int>((i * i + i / 3 + 1) % 2));
    }
    Iterator it() { return Iterator(c); }
  };

  /// Random_Set.
  struct Random_Set_Case
  {
    using Iterator = Random_Set<int>::Iterator;
    static constexpr const char *name = "Random_Set";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    Random_Set<int> c;
    explicit Random_Set_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.put(key(i));
    }
    Iterator it() { return Iterator(c); }
  };

  /// How the keys of an open table are laid out.
  enum class Layout
  {
    Apart,     ///< Each key in its own bucket, with empty ones between.
    One_Chain, ///< Every key collides: one chain of probes.
    Deleted,   ///< One chain where every other key was removed.
    Ends       ///< The first and the last bucket of the table are busy.
  };

  /// The hash function of an open table in the layout `layout`.
  constexpr auto hash_of(const Layout layout)
  {
    return layout == Layout::Apart or layout == Layout::Ends ? same_key : all_at_zero;
  }

  /// Fills an open table with `n` keys in the layout `layout`.
  template <class Table>
  void fill_open(Table & c, const size_t n, const Layout layout)
  {
    if (layout == Layout::Ends)
      { // the last bucket of the table, then the first one, then the rest apart
        if (n > 0)
          (void) c.insert(static_cast<int>(c.capacity()) - 1);
        if (n > 1)
          (void) c.insert(0);
        for (size_t i = 2; i < n; ++i)
          (void) c.insert(key(i));
        return;
      }
    if (layout != Layout::Deleted)
      {
        for (size_t i = 0; i < n; ++i)
          (void) c.insert(key(i));
        return;
      }
    for (size_t i = 0; i < 2 * n; ++i)
      (void) c.insert(key(i));
    for (size_t i = 0; i < 2 * n; i += 2)
      c.remove(key(i));
  }

  /// OLhashTable in the layout `L`.
  template <Layout L>
  struct OLhash_Layout_Case
  {
    using Iterator = OLhashTable<int>::Iterator;
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    OLhashTable<int> c;
    explicit OLhash_Layout_Case(const size_t n)
      : c(table_len(n), hash_of(L), Aleph::equal_to<int>(), 0.01f, 0.95f, false)
    {
      fill_open(c, n, L);
    }
    Iterator it() { return Iterator(c); }
    void del(Iterator & i) { i.del(); }
  };

  /// OLhashTable with its keys apart.
  struct OLhash_Case : OLhash_Layout_Case<Layout::Apart>
  {
    static constexpr const char *name = "OLhashTable";
    using OLhash_Layout_Case::OLhash_Layout_Case;
  };

  /// OLhashTable with one chain of probes.
  struct OLhash_Chain_Case : OLhash_Layout_Case<Layout::One_Chain>
  {
    static constexpr const char *name = "OLhashTable_Chain";
    using OLhash_Layout_Case::OLhash_Layout_Case;
  };

  /// OLhashTable with deleted buckets between the busy ones.
  struct OLhash_Deleted_Case : OLhash_Layout_Case<Layout::Deleted>
  {
    static constexpr const char *name = "OLhashTable_Deleted";
    using OLhash_Layout_Case::OLhash_Layout_Case;
  };

  /// OLhashTable with the first and the last bucket of its table busy.
  struct OLhash_Ends_Case : OLhash_Layout_Case<Layout::Ends>
  {
    static constexpr const char *name = "OLhashTable_Ends";
    using OLhash_Layout_Case::OLhash_Layout_Case;
  };

  /// The read-only iterator of OLhashTable.
  struct OLhash_Const_Case
  {
    using Iterator = OLhashTable<int>::Const_Iterator;
    static constexpr const char *name = "OLhashTable_Const";
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    OLhashTable<int> c;
    explicit OLhash_Const_Case(const size_t n)
      : c(table_len(n), same_key, Aleph::equal_to<int>(), 0.01f, 0.95f, false)
    {
      fill_open(c, n, Layout::Apart);
    }
    Iterator it() { return Iterator(std::as_const(c)); }
  };

  /// ODhashTable in the layout `L`.
  template <Layout L>
  struct ODhash_Layout_Case
  {
    using Iterator = ODhashTable<int>::Iterator;
    static constexpr Outside outside = Outside::Moves;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    ODhashTable<int> c;
    explicit ODhash_Layout_Case(const size_t n)
      : c(table_len(n), hash_of(L), always_one, Aleph::equal_to<int>(), 0.01f, 0.95f, false)
    {
      fill_open(c, n, L);
    }
    Iterator it() { return Iterator(c); }
    void del(Iterator & i) { i.del(); }
  };

  /// ODhashTable with its keys apart.
  struct ODhash_Case : ODhash_Layout_Case<Layout::Apart>
  {
    static constexpr const char *name = "ODhashTable";
    using ODhash_Layout_Case::ODhash_Layout_Case;
  };

  /// ODhashTable with one chain of probes.
  struct ODhash_Chain_Case : ODhash_Layout_Case<Layout::One_Chain>
  {
    static constexpr const char *name = "ODhashTable_Chain";
    using ODhash_Layout_Case::ODhash_Layout_Case;
  };

  /// ODhashTable with deleted buckets between the busy ones.
  struct ODhash_Deleted_Case : ODhash_Layout_Case<Layout::Deleted>
  {
    static constexpr const char *name = "ODhashTable_Deleted";
    using ODhash_Layout_Case::ODhash_Layout_Case;
  };

  /// ODhashTable with the first and the last bucket of its table busy.
  struct ODhash_Ends_Case : ODhash_Layout_Case<Layout::Ends>
  {
    static constexpr const char *name = "ODhashTable_Ends";
    using ODhash_Layout_Case::ODhash_Layout_Case;
  };

  /// LhashTable, which owns its buckets, with the hash function `Hash`.
  template <size_t (*Hash)(const int &)>
  struct Lhash_With_Case
  {
    using Iterator = LhashTable<int>::Iterator;
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    LhashTable<int> c;
    explicit Lhash_With_Case(const size_t n)
      : c(table_len(n), Hash, Aleph::equal_to<int>(), 0.01f, 100.0f, true, false)
    {
      for (size_t i = 0; i < n; ++i)
        c.insert(new LhashTable<int>::Bucket(key(i)));
    }
    Iterator it() { return Iterator(c); }
    void del(Iterator & i) { delete i.del(); }
  };

  /// LhashTable with a bucket in each list, and empty lists between them.
  struct Lhash_Case : Lhash_With_Case<same_key>
  {
    static constexpr const char *name = "LhashTable";
    using Lhash_With_Case::Lhash_With_Case;
  };

  /// LhashTable with every bucket in one list.
  struct Lhash_One_List_Case : Lhash_With_Case<all_at_zero>
  {
    static constexpr const char *name = "LhashTable_One_List";
    using Lhash_With_Case::Lhash_With_Case;
  };

  /// LhashTable with its buckets in three lists.
  struct Lhash_Three_Lists_Case : Lhash_With_Case<in_three_lists>
  {
    static constexpr const char *name = "LhashTable_Three_Lists";
    using Lhash_With_Case::Lhash_With_Case;
  };

  /// DynSetLhash.
  struct DynSetLhash_Case
  {
    using Iterator = DynSetLhash<int>::Iterator;
    static constexpr const char *name = "DynSetLhash";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynSetLhash<int> c;
    explicit DynSetLhash_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.insert(key(i));
    }
    Iterator it() { return Iterator(c); }
    void del(Iterator & i) { i.del(); }
  };

  /// LinearHashTable, which owns its buckets.
  struct LinearHash_Case
  {
    using Iterator = LinearHashTable<int>::Iterator;
    static constexpr const char *name = "LinearHashTable";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    LinearHashTable<int> c;
    explicit LinearHash_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.insert(new LinearHashTable<int>::Bucket(key(i)));
    }
    Iterator it() { return Iterator(c); }
    void del(Iterator & i) { delete i.del(); }
  };

  /// DynSetLinHash.
  struct DynSetLinHash_Case
  {
    using Iterator = DynSetLinHash<int>::Iterator;
    static constexpr const char *name = "DynSetLinHash";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynSetLinHash<int> c;
    explicit DynSetLinHash_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.insert(key(i));
    }
    Iterator it() { return Iterator(c); }
    void del(Iterator & i) { i.del(); }
  };

  /// The read-only iterator of DynSetLinHash.
  struct DynSetLinHash_Const_Case
  {
    using Iterator = DynSetLinHash<int>::Const_Iterator;
    static constexpr const char *name = "DynSetLinHash_Const";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynSetLinHash<int> c;
    explicit DynSetLinHash_Const_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.insert(key(i));
    }
    Iterator it() { return Iterator(std::as_const(c)); }
  };

  /// HTList, of nodes that the case owns. Its end() does not know the count.
  struct HTList_Case
  {
    using Iterator = HTList::Iterator;
    static constexpr const char *name = "HTList";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = false;
    static constexpr bool items_have_identity = true;
    HTList c;
    explicit HTList_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.append(new Snodenc<int>(key(i)));
    }
    HTList_Case(const HTList_Case &) = delete;
    HTList_Case & operator = (const HTList_Case &) = delete;
    ~HTList_Case()
    {
      while (not c.is_empty())
        delete static_cast<Snodenc<int> *>(c.remove_first());
    }
    Iterator it() { return Iterator(c); }
    void del(Iterator & i) { delete static_cast<Snodenc<int> *>(i.del()); }
  };

  /// DynList.
  struct DynList_Case
  {
    using Iterator = DynList<int>::Iterator;
    static constexpr const char *name = "DynList";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynList<int> c;
    explicit DynList_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.append(key(i));
    }
    Iterator it() { return Iterator(c); }
    void del(Iterator & i) { (void) i.del(); }
  };

  /// The read-only iterator of DynList.
  struct DynList_Const_Case
  {
    using Iterator = DynList<int>::Const_Iterator;
    static constexpr const char *name = "DynList_Const";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynList<int> c;
    explicit DynList_Const_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.append(key(i));
    }
    Iterator it() { return Iterator(std::as_const(c)); }
  };

  /// DynListQueue.
  struct DynListQueue_Case
  {
    using Iterator = DynListQueue<int>::Iterator;
    static constexpr const char *name = "DynListQueue";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynListQueue<int> c;
    explicit DynListQueue_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.put(key(i));
    }
    Iterator it() { return Iterator(c); }
  };

  /// DynListStack.
  struct DynListStack_Case
  {
    using Iterator = DynListStack<int>::Iterator;
    static constexpr const char *name = "DynListStack";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynListStack<int> c;
    explicit DynListStack_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.push(key(i));
    }
    Iterator it() { return Iterator(c); }
  };

  /// DynDlist.
  struct DynDlist_Case
  {
    using Iterator = DynDlist<int>::Iterator;
    static constexpr const char *name = "DynDlist";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynDlist<int> c;
    explicit DynDlist_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.append(key(i));
    }
    Iterator it() { return Iterator(c); }
    void del(Iterator & i) { (void) i.del(); }
  };

  /// The read-only iterator of DynDlist.
  struct DynDlist_Const_Case
  {
    using Iterator = DynDlist<int>::Const_Iterator;
    static constexpr const char *name = "DynDlist_Const";
    static constexpr Outside outside = Outside::Throws;
    static constexpr bool end_gives_the_count = true;
    static constexpr bool items_have_identity = true;
    DynDlist<int> c;
    explicit DynDlist_Const_Case(const size_t n)
    {
      for (size_t i = 0; i < n; ++i)
        c.append(key(i));
    }
    Iterator it() { return Iterator(std::as_const(c)); }
  };

  /// The names of the cases, for the names of the tests.
  struct Case_Names
  {
    /// The name of the case `C`.
    template <class C>
    static std::string GetName(int)
    {
      return C::name;
    }
  };

  /// The fixture of the tests of a case.
  template <class C>
  class Iterator_Position : public ::testing::Test
  {
  };

  using Cases = ::testing::Types<
    Array_Case, MemArray_Case, ArrayStack_Case, FixedStack_Case, ArrayQueue_Case, ArrayQueue_Around_Case,
    FixedQueue_Case, FixedQueue_Around_Case, ArrayHeap_Case, DynArray_Case, DynArray_Const_Case, DynArrayHeap_Case,
    BitArray_Case, Random_Set_Case, OLhash_Case, OLhash_Chain_Case, OLhash_Deleted_Case, OLhash_Ends_Case,
    OLhash_Const_Case, ODhash_Case, ODhash_Chain_Case, ODhash_Deleted_Case, ODhash_Ends_Case, Lhash_Case,
    Lhash_One_List_Case, Lhash_Three_Lists_Case, DynSetLhash_Case, LinearHash_Case, DynSetLinHash_Case,
    DynSetLinHash_Const_Case, HTList_Case, DynList_Case, DynList_Const_Case, DynListQueue_Case, DynListStack_Case,
    DynDlist_Case, DynDlist_Const_Case>;

  TYPED_TEST_SUITE(Iterator_Position, Cases, Case_Names);

  // Every sequence of up to five moves, on 0 to 3 items.
  TYPED_TEST(Iterator_Position, FollowsEverySequenceOfMoves)
  {
    for (size_t n = 0; n <= 3; ++n)
      {
        TypeParam c(n);
        Walker<TypeParam> w;
        ASSERT_TRUE(w.learn(c, n)) << TypeParam::name << " with " << n << " items: " << w.failure;
        w.take_moves(false);
        auto it = c.it();
        State s;
        ASSERT_TRUE(w.check(it, s)) << TypeParam::name << " with " << n << " items: " << w.report();
        EXPECT_TRUE(w.explore(c, it, s, 5)) << TypeParam::name << " with " << n << " items: " << w.report();
      }
  }

  // Long walks over 9 and 70 items: to each end and back with the checked
  // moves and with the unchecked ones, and each jump of set_pos().
  TYPED_TEST(Iterator_Position, FollowsLongWalks)
  {
    using It = typename TypeParam::Iterator;
    for (const size_t n : {size_t(9), size_t(70)})
      {
        TypeParam c(n);
        Walker<TypeParam> w;
        ASSERT_TRUE(w.learn(c, n)) << TypeParam::name << " with " << n << " items: " << w.failure;
        const auto count = static_cast<long long>(n);

        Array<Move> walk;
        const auto repeat = [&walk](const Kind kind, const long long times) {
          for (long long i = 0; i < times; ++i)
            walk.append(Move{kind});
        };
        repeat(Kind::Next, count + 1); // to the end, and one more, which throws
        if constexpr (Has_Prev<It>)
          {
            if (TypeParam::outside == Outside::Throws)
              walk.append(Move{Kind::Reset_Last});
            else
              walk.append(Move{Kind::Prev}); // from the end to the last item
            repeat(Kind::Prev, count + 1);   // before the first one, and one more, which throws
          }
        walk.append(Move{Kind::Reset_First});
        if constexpr (Has_Next_Ne<It>)
          repeat(Kind::Next_Ne, count);
        walk.append(Move{Kind::Reset_Last});
        if constexpr (Has_Prev_Ne<It>)
          repeat(Kind::Prev_Ne, count);
        walk.append(Move{Kind::End});
        walk.append(Move{Kind::Reset_Last});
        walk.append(Move{Kind::Next});
        walk.append(Move{Kind::Reset_First});
        if constexpr (Has_Set_Pos<It>)
          {
            for (long long k = 0; k <= count; ++k)
              walk.append(Move{Kind::Set_Pos, k});
            for (long long k = count; k >= 0; --k)
              walk.append(Move{Kind::Set_Pos, k});
            for (long long k = 0; k <= count; ++k)
              {
                walk.append(Move{Kind::Set_Pos, (7 * k + 3) % (count + 1)});
                if (k % 3 == 0)
                  walk.append(Move{Kind::Next});
              }
          }

        auto it = c.it();
        State s;
        for (size_t i = 0; i < walk.size(); ++i)
          {
            ASSERT_TRUE(w.applicable(walk(i), s)) << TypeParam::name << ": the walk is wrong at its step " << i;
            w.path.append(walk(i));
            ASSERT_TRUE(w.step(c, it, s, walk(i)))
              << TypeParam::name << " with " << n << " items, at the step " << i << " of the walk: " << w.failure
              << ", after " << name_of(walk(i));
          }
      }
  }

  // Every sequence of up to four moves, removals through the iterator
  // included, on 1 to 3 items.
  TYPED_TEST(Iterator_Position, FollowsRemovalsThroughTheIterator)
  {
    if constexpr (Removes<TypeParam>)
      for (size_t n = 1; n <= 3; ++n)
        {
          Walker<TypeParam> w;
          {
            TypeParam c(n);
            ASSERT_TRUE(w.learn(c, n)) << TypeParam::name << " with " << n << " items: " << w.failure;
            w.take_moves(true);
          }
          EXPECT_TRUE(w.explore_with_removals(n, 4)) << TypeParam::name << " with " << n << " items: " << w.report();
        }
    else
      GTEST_SKIP() << "the iterator of " << TypeParam::name << " removes nothing";
  }

  /// Builds in `room` the iterator that the case `c` gives.
  template <class C>
  typename C::Iterator * build_in(void *room, C & c)
  {
    using It = typename C::Iterator;
    return new (room) It(c.it()); // built in the room, not copied into it
  }

  /// Builds in `room` an iterator without a container.
  template <class It>
  It * build_alone_in(void *room)
  {
    return new (room) It;
  }

  // A new iterator is at the position zero, and so is one built without a
  // container, whatever there was in the memory where it is built: its room
  // is filled with ones first, as the stack may be. Each iterator is built
  // through a volatile pointer to function, so that the compiler does not
  // see its constructor from here: one that sees it knows that a member
  // left without a value has none, and may take it from anywhere but the
  // room, as GCC 14 does at -O1.
  TYPED_TEST(Iterator_Position, IsAtZeroWhenBuiltOverUsedMemory)
  {
    using It = typename TypeParam::Iterator;
    alignas(It) unsigned char room[sizeof(It)];
    It *(*volatile with_a_container)(void *, TypeParam &) = &build_in<TypeParam>;
    for (const size_t n : {size_t(0), size_t(1), size_t(3)})
      {
        TypeParam c(n);
        std::memset(room, 0xff, sizeof room);
        It *it = with_a_container(room, c);
        EXPECT_EQ(it->get_pos(), 0) << TypeParam::name << " with " << n << " items";
        EXPECT_EQ(it->has_curr(), n > 0) << TypeParam::name << " with " << n << " items";
        it->~It();
      }
    if constexpr (std::is_default_constructible_v<It>)
      {
        It *(*volatile without_one)(void *) = &build_alone_in<It>;
        std::memset(room, 0xff, sizeof room);
        It *it = without_one(room);
        EXPECT_EQ(it->get_pos(), 0) << TypeParam::name << ", built without a container";
        it->~It();
      }
  }

  /// The bytes from the first item of the case `c` to its second one.
  template <class C>
  std::ptrdiff_t gap_of_the_first_two(C & c)
  {
    auto first = c.it();
    auto second = c.it();
    second.next();
    return reinterpret_cast<const char *>(std::addressof(second.get_curr())) -
           reinterpret_cast<const char *>(std::addressof(first.get_curr()));
  }

  /// The bytes from the first item of the case `c` to its last one.
  template <class C>
  std::ptrdiff_t gap_of_the_ends(C & c)
  {
    auto first = c.it();
    auto last = c.it();
    last.reset_last();
    return reinterpret_cast<const char *>(std::addressof(last.get_curr())) -
           reinterpret_cast<const char *>(std::addressof(first.get_curr()));
  }

  // The position is a std::ptrdiff_t, which holds the count of items of any
  // container; where there is a set_pos(), it takes one. A long has 32 bits
  // on 64-bit Windows.
  TYPED_TEST(Iterator_Position, GivesItsPositionInAPtrdiff)
  {
    using It = typename TypeParam::Iterator;
    EXPECT_TRUE((std::same_as<decltype(std::declval<const It &>().get_pos()), std::ptrdiff_t>))
      << TypeParam::name << ": get_pos() gives a type of " << sizeof(std::declval<const It &>().get_pos())
      << " bytes";
    if constexpr (Has_Set_Pos<It>)
      {
        EXPECT_TRUE(Takes_Every_Position<It>) << TypeParam::name << ": set_pos() takes fewer bits";
      }
  }

  // The layouts that the cases promise: without them the cases above would
  // not cover what they say.
  TEST(Iterator_Position_Layouts, TheQueuesGoAroundTheEndOfTheirArray)
  {
    for (const size_t n : {size_t(2), size_t(3), size_t(9), size_t(70)})
      {
        ArrayQueue_Around_Case dynamic(n);
        EXPECT_LT(gap_of_the_first_two(dynamic), 0) << n << " items";
        FixedQueue_Around_Case fixed(n);
        EXPECT_LT(gap_of_the_first_two(fixed), 0) << n << " items";
        ArrayQueue_Case from_the_start(n);
        EXPECT_EQ(gap_of_the_first_two(from_the_start), static_cast<std::ptrdiff_t>(sizeof(int))) << n << " items";
      }
  }

  TEST(Iterator_Position_Layouts, TheOpenTablesHaveTheirChainsAndTheirDeletedBuckets)
  {
    for (const size_t n : {size_t(2), size_t(3), size_t(9), size_t(70)})
      {
        OLhash_Chain_Case chain(n);
        const std::ptrdiff_t bucket = gap_of_the_first_two(chain); // one bucket after the other
        EXPECT_GT(bucket, 0) << n << " items";
        OLhash_Case apart(n);
        EXPECT_EQ(gap_of_the_first_two(apart), 3 * bucket) << n << " items"; // keys 1 and 4
        OLhash_Deleted_Case deleted(n);
        EXPECT_EQ(deleted.c.size(), n);
        EXPECT_EQ(gap_of_the_first_two(deleted), 2 * bucket) << n << " items"; // a deleted bucket between

        ODhash_Chain_Case dchain(n);
        const std::ptrdiff_t dbucket = gap_of_the_first_two(dchain);
        EXPECT_GT(dbucket, 0) << n << " items";
        ODhash_Case dapart(n);
        EXPECT_EQ(gap_of_the_first_two(dapart), 3 * dbucket) << n << " items";
        ODhash_Deleted_Case ddeleted(n);
        EXPECT_EQ(ddeleted.c.size(), n);
        EXPECT_EQ(gap_of_the_first_two(ddeleted), 2 * dbucket) << n << " items";
      }
  }

  // The first item in the first bucket of the table and the last item in
  // its last bucket: an iterator that looks for an entry from one bucket
  // beside the right one misses them.
  TEST(Iterator_Position_Layouts, TheOpenTablesHaveTheirEndsBusy)
  {
    for (const size_t n : {size_t(2), size_t(3), size_t(9), size_t(70)})
      {
        OLhash_Chain_Case chain(n);
        OLhash_Ends_Case ends(n);
        EXPECT_EQ(ends.c.size(), n);
        EXPECT_EQ(gap_of_the_ends(ends),
                  static_cast<std::ptrdiff_t>(ends.c.capacity() - 1) * gap_of_the_first_two(chain))
          << n << " items";

        ODhash_Chain_Case dchain(n);
        ODhash_Ends_Case dends(n);
        EXPECT_EQ(dends.c.size(), n);
        EXPECT_EQ(gap_of_the_ends(dends),
                  static_cast<std::ptrdiff_t>(dends.c.capacity() - 1) * gap_of_the_first_two(dchain))
          << n << " items";
      }
  }

  TEST(Iterator_Position_Layouts, TheChainedTablesHaveTheirLists)
  {
    for (const size_t n : {size_t(3), size_t(9), size_t(70)})
      {
        EXPECT_EQ(Lhash_Case(n).c.get_num_busy_slots(), n);
        EXPECT_EQ(Lhash_One_List_Case(n).c.get_num_busy_slots(), 1u);
        EXPECT_EQ(Lhash_Three_Lists_Case(n).c.get_num_busy_slots(), 3u);
      }
  }

  TEST(Iterator_Position_Layouts, TheDynArrayHasBlocksOfFourItems)
  {
    DynArray_Case c(70);
    EXPECT_EQ(c.c.get_block_size(), 4u);
    EXPECT_EQ(c.c.get_seg_size(), 4u);
  }

  /// The members of the iterator of DynDlist that insert through it.
  enum class Insertion
  {
    Insert_Copy,
    Insert_Move,
    Append_Copy,
    Append_Move,
    Insert_List,
    Append_List
  };

  // insert() and insert_list() put items after the current one, which keeps
  // its position; append() and append_list() put them before it, and its
  // position grows by their count. The oracle counts from the first item
  // with another iterator.
  TEST(Iterator_Position_DynDlist, FollowsInsertionsThroughTheIterator)
  {
    for (const Insertion op : {Insertion::Insert_Copy, Insertion::Insert_Move, Insertion::Append_Copy,
                               Insertion::Append_Move, Insertion::Insert_List, Insertion::Append_List})
      for (size_t n = 1; n <= 4; ++n)
        for (size_t at = 0; at < n; ++at)
          for (const size_t extra : {size_t(0), size_t(1), size_t(3)})
            {
              const bool takes_a_list = op == Insertion::Insert_List or op == Insertion::Append_List;
              if (extra != 1 and not takes_a_list)
                continue; // the others insert one item
              DynDlist<int> list;
              for (size_t i = 0; i < n; ++i)
                list.append(key(i));
              DynDlist<int> other;
              for (size_t i = 0; i < extra; ++i)
                other.append(-1 - static_cast<int>(i));

              DynDlist<int>::Iterator it(list);
              for (size_t i = 0; i < at; ++i)
                it.next();
              const int *current = std::addressof(it.get_curr());
              const int item = -100;
              switch (op)
                {
                case Insertion::Insert_Copy: it.insert(item); break;
                case Insertion::Insert_Move: it.insert(-100); break;
                case Insertion::Append_Copy: it.append(item); break;
                case Insertion::Append_Move: it.append(-100); break;
                case Insertion::Insert_List: it.insert_list(other); break;
                case Insertion::Append_List: it.append_list(other); break;
                }
              const std::string where = "member " + std::to_string(static_cast<int>(op)) + " at " +
                                        std::to_string(at) + " of " + std::to_string(n) + " items, with " +
                                        std::to_string(extra);
              ASSERT_EQ(list.size(), n + extra) << where;
              ASSERT_EQ(std::addressof(it.get_curr()), current) << where;

              long long before = 0; // the items before the current one, counted from the first
              DynDlist<int>::Iterator counter(list);
              for (; counter.has_curr() and std::addressof(counter.get_curr()) != current; counter.next())
                ++before;
              ASSERT_TRUE(counter.has_curr()) << where;
              const bool goes_before = op == Insertion::Append_Copy or op == Insertion::Append_Move or
                                       op == Insertion::Append_List;
              EXPECT_EQ(before, static_cast<long long>(at + (goes_before ? extra : 0))) << where;
              EXPECT_EQ(static_cast<long long>(it.get_pos()), before) << where;

              // and it goes on following the moves, to each end
              DynDlist<int>::Iterator back = it;
              for (long long p = before; p >= 0; --p, back.prev())
                EXPECT_EQ(static_cast<long long>(back.get_pos()), p) << where;
              EXPECT_EQ(static_cast<long long>(back.get_pos()), -1) << where;
              for (long long p = before; p < static_cast<long long>(n + extra); ++p, it.next())
                EXPECT_EQ(static_cast<long long>(it.get_pos()), p) << where;
              EXPECT_EQ(static_cast<long long>(it.get_pos()), static_cast<long long>(n + extra)) << where;
              EXPECT_FALSE(it.has_curr()) << where;
            }
  }
} // namespace
