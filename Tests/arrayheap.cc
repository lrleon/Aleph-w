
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
 * @file arrayheap.cc
 * @brief Tests for Arrayheap
 */

#include <algorithm>
#include <array>
#include <bit>
#include <bitset>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <new>
#include <numeric>
#include <optional>
#include <ostream>
#include <random>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include <tpl_array.H>
#include <tpl_arrayHeap.H>

using namespace Aleph;
using namespace testing;

TEST(ArrayHeap, InsertAndExtract)
{
  ArrayHeap<int> heap(8);
  heap.insert(3);
  heap.insert(1);
  heap.insert(2);

  EXPECT_EQ(heap.size(), 3u);
  EXPECT_FALSE(heap.is_empty());
  EXPECT_EQ(heap.top(), 1);

  EXPECT_EQ(heap.getMin(), 1);
  EXPECT_EQ(heap.top(), 2);
  EXPECT_EQ(heap.get(), 2);
  EXPECT_EQ(heap.getMax(), 3); // alias of getMin when comparator flips
  EXPECT_TRUE(heap.is_empty());
}

TEST(ArrayHeap, UpdateAndRemove)
{
  ArrayHeap<int> heap(5);
  auto & ref = heap.insert(5);
  const auto & ref2 = heap.insert(7);

  ref = 1;
  heap.update(ref);
  EXPECT_EQ(heap.top(), 1);
  EXPECT_EQ(ref2, 7);

  heap.remove(ref);
  EXPECT_EQ(heap.size(), 1u);
  EXPECT_EQ(heap.top(), 7);
}

TEST(ArrayHeap, CapacityOverflow)
{
  ArrayHeap<int> heap(2);
  heap.insert(10);
  heap.insert(20);
  EXPECT_THROW(heap.insert(30), std::overflow_error);
}

TEST(ArrayHeap, ExtractsSortedOrder)
{
  ArrayHeap<int> heap(10);
  const std::vector<int> input{5, 3, 8, 1, 4, 9, 2, 7};
  for (int value : input)
    heap.insert(value);

  std::vector<int> drained;
  while (!heap.is_empty())
    drained.push_back(heap.getMin());

  std::vector<int> sorted = input;
  std::sort(sorted.begin(), sorted.end());
  EXPECT_EQ(drained, sorted);
  EXPECT_TRUE(heap.is_empty());
}

// ─────────────────────────────────────────────────────────────────
// A comparison that throws
// ─────────────────────────────────────────────────────────────────

namespace
{
  // An item with a priority, which the comparisons look at, and an
  // identity, which they do not: it tells apart the items of a priority.
  // A move takes the identity of its source away
  struct Item
  {
    static constexpr int gone = -1;

    int pri = 0;
    int id = 0;

    Item() = default;
    Item(const int p, const int i) noexcept : pri(p), id(i) {}
    Item(const Item &) = default;
    Item & operator=(const Item &) = default;
    Item(Item && o) noexcept : pri(o.pri), id(std::exchange(o.id, gone)) {}
    Item & operator=(Item && o) noexcept
    {
      pri = o.pri;
      id = std::exchange(o.id, gone);
      return *this;
    }
    bool operator==(const Item &) const = default;
  };

  void PrintTo(const Item & x, std::ostream *os) { *os << x.pri << '#' << x.id; }

  // The key of an insertion by move takes its item back by a move
  // assignment when the comparison throws: the heap promises to be as it
  // was only if that assignment does not throw, as with these items
  static_assert(std::is_nothrow_move_assignable_v<Item>);

  // An Item that owns something, for all that the heap can tell: its
  // destructor is not trivial. The sifts move a hole through the Items and
  // exchange the Owners, and must do the same with both. It counts the
  // Owners alive
  struct Owner
  {
    static constexpr int gone = Item::gone;
    static inline long alive = 0;

    int pri = 0;
    int id = 0;

    Owner() noexcept { ++alive; }
    Owner(const int p, const int i) noexcept : pri(p), id(i) { ++alive; }
    Owner(const Owner & o) noexcept : pri(o.pri), id(o.id) { ++alive; }
    Owner & operator=(const Owner &) = default;
    Owner(Owner && o) noexcept : pri(o.pri), id(std::exchange(o.id, gone)) { ++alive; }
    Owner & operator=(Owner && o) noexcept
    {
      pri = o.pri;
      id = std::exchange(o.id, gone);
      return *this;
    }
    ~Owner() { --alive; }
    bool operator==(const Owner &) const = default;
  };

  void PrintTo(const Owner & x, std::ostream *os) { *os << x.pri << '#' << x.id; }

  static_assert(arrayheap_detail::moves_a_hole<Item *>);
  static_assert(not arrayheap_detail::moves_a_hole<Owner *>);

  // The calls of a Counted_Less: how many, the one that throws (0: none),
  // and the identities of the two items of each one, in order
  struct Calls
  {
    size_t count = 0;
    size_t throw_at = 0;
    std::vector<std::pair<int, int>> items;
  };

  template <class X>
  struct Counted_Less_Of
  {
    Calls *calls;

    bool operator()(const X & a, const X & b) const
    {
      if (++calls->count == calls->throw_at)
        throw std::runtime_error("comparison");
      calls->items.emplace_back(a.id, b.id);
      return a.pri < b.pri;
    }
  };

  using Counted_Less = Counted_Less_Of<Item>;
  using Counted_Heap = ArrayHeap<Item, Counted_Less>;

  // The items of a heap, in the order of its array
  template <class X>
  std::vector<X> layout(const ArrayHeap<X, Counted_Less_Of<X>> & h)
  {
    std::vector<X> items;
    for (size_t i = 1; i <= h.size(); ++i)
      items.push_back(h[i]);
    return items;
  }

  // The heap of 7.7.5, on a vector whose entry 0 is not used: its sifts
  // exchanged an item with its parent or its child at each level, and its
  // operations stored and counted before they compared
  template <class X>
  struct Old_Heap_Of
  {
    std::vector<X> a = std::vector<X>(1);
    size_t n = 0;
    Counted_Less_Of<X> cmp;

    void sift_up(const size_t l, const size_t r)
    {
      for (size_t p, i = r; i > l; i = p)
        {
          p = i / 2;
          if (cmp(a[p], a[i]))
            return;
          std::swap(a[p], a[i]);
        }
    }

    void sift_down(const size_t l, const size_t r)
    {
      for (size_t i = l; ;)
        {
          size_t c = 2 * i;
          if (c > r)
            return;
          if (c + 1 <= r and cmp(a[c + 1], a[c]))
            ++c;
          if (cmp(a[i], a[c]))
            return;
          std::swap(a[c], a[i]);
          i = c;
        }
    }

    void sift_down_up(const size_t l, const size_t i, const size_t r)
    {
      sift_down(i, r);
      sift_up(l, i);
    }

    void insert(X && x)
    {
      a.resize(std::max(a.size(), n + 2));
      a[n + 1] = std::move(x); // x may be one of the items
      sift_up(1, ++n);
    }

    void insert(const X & x) { insert(X(x)); }

    X getMin()
    {
      const X ret = a[1];
      a[1] = a[n--];
      if (n > 0)
        sift_down(1, n);
      return ret;
    }

    void update(const size_t i) { sift_down_up(1, i, n); }

    void remove(const size_t i)
    {
      if (i == n)
        {
          --n;
          return;
        }
      a[i] = a[n--];
      sift_down_up(1, i, n);
    }

    std::vector<X> layout() const { return {a.begin() + 1, a.begin() + 1 + static_cast<long>(n)}; }
  };

  using Old_Heap = Old_Heap_Of<Item>;

  // An item whose move leaves in its source the priority `left`, which
  // each test chooses, and no identity
  struct Husk
  {
    static inline int left = 0;

    int pri = 0;
    int id = 0;

    Husk() = default;
    Husk(const int p, const int i) noexcept : pri(p), id(i) {}
    Husk(const Husk &) = default;
    Husk & operator=(const Husk &) = default;
    Husk(Husk && o) noexcept : pri(std::exchange(o.pri, left)), id(std::exchange(o.id, 0)) {}
    Husk & operator=(Husk && o) noexcept
    {
      pri = std::exchange(o.pri, left);
      id = std::exchange(o.id, 0);
      return *this;
    }
    bool operator==(const Husk &) const = default;
  };

  static_assert(std::is_nothrow_move_assignable_v<Husk>);

  void PrintTo(const Husk & x, std::ostream *os) { *os << x.pri << '#' << x.id; }

  using Husk_Less = Counted_Less_Of<Husk>;
  using Husk_Heap = ArrayHeap<Husk, Husk_Less>;
}

// The new sifts compare the same items in the same order as those of
// 7.7.5, and leave every item in the same place, those of a same priority
// too: in the insertions, of a copy and of a move, in the extractions, in
// the removals of any item and in the updates of an item whose priority
// changed. The sifts of 7.7.5 exchanged every item: so do those of the
// items that move a hole and those of the items that are still exchanged
template <class X> void expect_the_comparisons_and_the_places_of_the_old_sifts()
{
  std::mt19937 rng(77);
  std::uniform_int_distribution<int> values(0, 50); // many items of a same priority
  Calls calls, old_calls;
  ArrayHeap<X, Counted_Less_Of<X>> heap(6000, Counted_Less_Of<X>{&calls});
  Old_Heap_Of<X> old{.cmp = Counted_Less_Of<X>{&old_calls}};
  size_t updates = 0;
  size_t removals = 0;
  for (int k = 0; k < 6000; ++k)
    {
      const unsigned op = old.n == 0 ? 0 : rng() % 8;
      if (op < 4)
        {
          const X x(values(rng), k + 1);
          switch (op)
            {
            case 0: heap.insert(x); break;
            case 1: heap.insert(X(x)); break;
            case 2: heap.insert_ne(x); break;
            default: heap.insert_ne(X(x));
            }
          old.insert(x);
        }
      else if (op == 4)
        {
          const X min = heap.getMin();
          ASSERT_EQ(min, old.getMin());
        }
      else if (op == 5)
        {
          const size_t i = 1 + rng() % old.n;
          heap.remove(heap[i]);
          old.remove(i);
          ++removals;
        }
      else
        {
          const size_t i = 1 + rng() % old.n;
          const int pri = values(rng);
          heap[i].pri = pri;
          old.a[i].pri = pri;
          heap.update(heap[i]);
          old.update(i);
          ++updates;
        }
      ASSERT_EQ(calls.items, old_calls.items) << "operation " << k;
      calls.items.clear();
      old_calls.items.clear();
      ASSERT_EQ(layout(heap), old.layout()) << "operation " << k;
    }
  EXPECT_GT(updates, 1000u);
  EXPECT_GT(removals, 500u);
  EXPECT_GT(heap.size(), 100u);
}

TEST(ArrayHeapThrowingCompare, SameComparisonsAndPlacesAsTheOldSifts)
{
  {
    SCOPED_TRACE("an item that moves a hole");
    expect_the_comparisons_and_the_places_of_the_old_sifts<Item>();
  }
  {
    SCOPED_TRACE("an item that is exchanged");
    expect_the_comparisons_and_the_places_of_the_old_sifts<Owner>();
  }
  EXPECT_EQ(Owner::alive, 0);
}

// Each failed comparison of an insertion, an extraction, a removal or an
// update leaves the heap as it was: its items in the same places, none
// moved from, and its size, with the key of an insertion by move untouched.
// 7.7.5 left the item counted, or the minimum lost, and the heap out of
// order. Through a hole, a sift takes back each item that it moved; by
// exchanges, it exchanges them back
template <class X> void expect_every_failed_call_to_leave_the_heap_as_it_was()
{
  std::mt19937 rng(20261121);
  std::uniform_int_distribution<int> values(0, 30);
  size_t failed = 0;
  for (size_t n = 0; n <= 40; ++n)
    for (int op = 0; op < 7; ++op) // 0-3 insertions; 4 getMin; 5 remove; 6 update
      {
        if (op >= 4 and n == 0)
          continue;
        std::vector<X> items;
        for (size_t k = 0; k < n; ++k)
          items.emplace_back(values(rng), static_cast<int>(k + 1));
        const X key(values(rng), static_cast<int>(n + 1));
        const size_t where = n == 0 ? 0 : 1 + rng() % n; // of the removal and of the update
        const int new_pri = values(rng);
        for (size_t at = 1; ; ++at)
          {
            SCOPED_TRACE(testing::Message() << "n " << n << ", op " << op << ", call " << at);
            Calls calls;
            ArrayHeap<X, Counted_Less_Of<X>> heap(n + 2, Counted_Less_Of<X>{&calls});
            for (const X & x : items)
              heap.insert(x);
            if (op == 6)
              heap[where].pri = new_pri; // the heap is as its user left it
            const std::vector<X> before = layout(heap);
            calls.throw_at = calls.count + at;
            bool thrown = false;
            X moved = key;
            try
              {
                switch (op)
                  {
                  case 0: heap.insert(key); break;
                  case 1: heap.insert(std::move(moved)); break;
                  case 2: heap.insert_ne(key); break;
                  case 3: heap.insert_ne(std::move(moved)); break;
                  case 4: (void) heap.getMin(); break;
                  case 5: heap.remove(heap[where]); break;
                  default: heap.update(heap[where]);
                  }
              }
            catch (const std::runtime_error &)
              {
                thrown = true;
              }
            calls.throw_at = 0;
            if (not thrown)
              {
                ASSERT_TRUE(valid_heap(&heap[0], 1, heap.size(), Counted_Less_Of<X>{&calls}));
                break;
              }
            ++failed;
            EXPECT_EQ(heap.size(), n);
            EXPECT_EQ(layout(heap), before);
            EXPECT_EQ(moved, key);
          }
      }
  EXPECT_GT(failed, 500u);
}

TEST(ArrayHeapThrowingCompare, EveryFailedCallLeavesTheHeapAsItWas)
{
  {
    SCOPED_TRACE("an item that moves a hole");
    expect_every_failed_call_to_leave_the_heap_as_it_was<Item>();
  }
  {
    SCOPED_TRACE("an item that is exchanged");
    expect_every_failed_call_to_leave_the_heap_as_it_was<Owner>();
  }
  EXPECT_EQ(Owner::alive, 0);
}

// A comparison that throws once, as in the notes of 7.7.5 for
// DynArrayHeap: insert(1) on a heap that holds 5 left the size at 2 and the
// top at 5, and getMin() on 1, 2, 3 and 4 left the size at 3, lost the 1,
// and then gave 4, 2 and 3
TEST(ArrayHeapThrowingCompare, OneThrowLosesNothing)
{
  struct Once
  {
    bool *armed;

    bool operator()(const int a, const int b) const
    {
      if (std::exchange(*armed, false))
        throw std::runtime_error("comparison");
      return a < b;
    }
  };

  bool armed = false;
  {
    ArrayHeap<int, Once> heap(8, Once{&armed});
    heap.insert(5);
    armed = true;
    EXPECT_THROW(heap.insert(1), std::runtime_error);
    EXPECT_EQ(heap.size(), 1u);
    EXPECT_EQ(heap.top(), 5);
  }
  {
    ArrayHeap<int, Once> heap(8, Once{&armed});
    for (const int i : {1, 2, 3, 4})
      heap.insert(i);
    armed = true;
    EXPECT_THROW((void) heap.getMin(), std::runtime_error);
    EXPECT_EQ(heap.size(), 4u);
    std::vector<int> drained;
    while (not heap.is_empty())
      drained.push_back(heap.getMin());
    EXPECT_EQ(drained, (std::vector<int>{1, 2, 3, 4}));
  }
}

// The key of an insertion by move may be an item of the heap itself, which
// the move changes where it is. The key is moved before the comparisons, as
// in 7.7.5, so that they see that item as it is left: the same comparisons
// and the same places as then, whatever the place of the item, on the way
// of the new one or not, and whatever the move leaves in it, before the
// other items, among them or after them
TEST(ArrayHeapThrowingCompare, AKeyThatItsMoveChangesInTheHeap)
{
  for (const int left : {-1, 1, 99}) // the priorities are 0, 1 and 2
    for (const bool checked : {false, true})
      for (int n = 1; n <= 12; ++n)
        for (int place = 1; place <= n; ++place)
          {
            SCOPED_TRACE(testing::Message() << "left " << left << ", checked " << checked
                                            << ", n " << n << ", place " << place);
            Husk::left = left;
            Calls calls, old_calls;
            Husk_Heap heap(n + 2, Husk_Less{&calls});
            Old_Heap_Of<Husk> old{.cmp = Husk_Less{&old_calls}};
            for (int k = 1; k <= n; ++k)
              {
                const Husk x(k % 3, k);
                heap.insert(x);
                old.insert(x);
              }
            ASSERT_EQ(layout(heap), old.layout());

            if (checked)
              heap.insert(std::move(heap[place]));
            else
              heap.insert_ne(std::move(heap[place]));
            old.a.resize(n + 2); // before the reference to one of its items
            old.insert(std::move(old.a[place]));

            EXPECT_EQ(calls.items, old_calls.items);
            EXPECT_EQ(layout(heap), old.layout());
          }
}

// If the comparison throws in that insertion, the key, one of the items of
// the heap, takes back what was moved from it, and the heap is as it was
TEST(ArrayHeapThrowingCompare, AKeyThatItsMoveChangesStaysInTheHeap)
{
  size_t failed = 0;
  for (const int left : {-1, 99})
    for (const bool checked : {false, true})
      for (int n = 1; n <= 9; ++n)
        for (int place = 1; place <= n; ++place)
          for (size_t at = 1; ; ++at)
            {
              SCOPED_TRACE(testing::Message() << "left " << left << ", checked " << checked << ", n " << n
                                              << ", place " << place << ", call " << at);
              Husk::left = left;
              Calls calls;
              Husk_Heap heap(n + 2, Husk_Less{&calls});
              for (int k = 1; k <= n; ++k)
                heap.insert(Husk(k % 3, k));
              const std::vector<Husk> before = layout(heap);
              calls.throw_at = calls.count + at;
              bool thrown = false;
              try
                {
                  if (checked)
                    heap.insert(std::move(heap[place]));
                  else
                    heap.insert_ne(std::move(heap[place]));
                }
              catch (const std::runtime_error &)
                {
                  thrown = true;
                }
              calls.throw_at = 0;
              if (not thrown)
                break;
              ++failed;
              EXPECT_EQ(heap.size(), static_cast<size_t>(n));
              EXPECT_EQ(layout(heap), before);
            }
  EXPECT_GT(failed, 100u);
}

// A heapsort whose comparison throws leaves in the array the items that it
// had, in another order, and none of them moved from
TEST(ArrayHeapThrowingCompare, AFailedHeapsortKeepsEveryItem)
{
  std::mt19937 rng(5);
  std::uniform_int_distribution<int> values(0, 20);
  size_t failed = 0;
  for (const bool faster : {false, true})
    for (size_t n = 0; n <= 24; ++n)
      {
        std::vector<Item> items;
        for (size_t k = 0; k < n; ++k)
          items.emplace_back(values(rng), static_cast<int>(k + 1));
        for (size_t at = 1; ; ++at)
          {
            SCOPED_TRACE(testing::Message() << "faster " << faster << ", n " << n << ", call " << at);
            std::vector<Item> a = items;
            Calls calls;
            calls.throw_at = at;
            bool thrown = false;
            try
              {
                if (faster)
                  faster_heapsort(a.data(), a.size(), Counted_Less{&calls});
                else
                  heapsort(a.data(), a.size(), Counted_Less{&calls});
              }
            catch (const std::runtime_error &)
              {
                thrown = true;
              }
            // each item with its priority, whatever its place
            std::vector<Item> by_id = a;
            std::sort(by_id.begin(), by_id.end(),
                      [](const Item & x, const Item & y) { return x.id < y.id; });
            EXPECT_EQ(by_id, items);
            if (not thrown)
              {
                EXPECT_TRUE(std::is_sorted(a.begin(), a.end(),
                                           [](const Item & x, const Item & y) { return x.pri < y.pri; }));
                break;
              }
            ++failed;
          }
      }
  EXPECT_GT(failed, 1000u);
}

namespace
{
  // A comparison that contradicts itself: each call gives what a generator
  // of random bits says, whatever the items
  struct Random_Less
  {
    std::mt19937 *rng;

    bool operator()(const Item &, const Item &) const { return (*rng)() & 1; }
  };
}

// With a comparison that contradicts itself the heap cannot be in order,
// but it keeps its items after each operation, none lost, repeated or
// moved from: the places that the operations find are always in the array
TEST(ArrayHeapThrowingCompare, AComparisonThatContradictsItselfKeepsTheItems)
{
  std::mt19937 bits(99), rng(3);
  ArrayHeap<Item, Random_Less> heap(160, Random_Less{&bits});
  std::vector<int> ids; // of the items in the heap
  size_t removals = 0, updates = 0;
  for (int k = 0; k < 20000; ++k)
    {
      const unsigned op = heap.is_empty() ? 0 : rng() % 7;
      if (op < 3 and heap.size() < 150) // small, so that looking at all of it is cheap
        {
          if (k % 2 == 0)
            heap.insert(Item(k, k + 1));
          else
            heap.insert_ne(Item(k, k + 1));
          ids.push_back(k + 1);
        }
      else if (op <= 3)
        {
          const Item min = heap.getMin();
          const auto it = std::find(ids.begin(), ids.end(), min.id);
          ASSERT_NE(it, ids.end()) << "operation " << k;
          ids.erase(it);
        }
      else
        {
          const size_t i = 1 + rng() % heap.size();
          if (op == 4)
            {
              const auto it = std::find(ids.begin(), ids.end(), heap[i].id);
              ASSERT_NE(it, ids.end()) << "operation " << k;
              ids.erase(it);
              heap.remove(heap[i]);
              ++removals;
            }
          else
            {
              heap.update(heap[i]);
              ++updates;
            }
        }
      ASSERT_EQ(heap.size(), ids.size()) << "operation " << k;
      std::vector<int> now;
      for (size_t i = 1; i <= heap.size(); ++i)
        now.push_back(heap[i].id);
      std::sort(now.begin(), now.end());
      std::vector<int> sorted = ids;
      std::sort(sorted.begin(), sorted.end());
      ASSERT_EQ(now, sorted) << "operation " << k;
    }
  EXPECT_GT(removals, 1000u);
  EXPECT_GT(updates, 1000u);
}

namespace
{
  // An item whose copies throw while `armed`, and whose moves never do; it
  // counts its copies
  struct Fragile
  {
    static inline bool armed = false;
    static inline size_t copies = 0;

    int pri = 0;

    Fragile() = default;
    Fragile(const int p) noexcept : pri(p) {}
    Fragile(const Fragile & o) : pri(o.pri) { copied(); }
    Fragile & operator=(const Fragile & o)
    {
      copied();
      pri = o.pri;
      return *this;
    }
    Fragile(Fragile &&) noexcept = default;
    Fragile & operator=(Fragile &&) noexcept = default;

    static void copied()
    {
      if (armed)
        throw std::bad_alloc();
      ++copies;
    }

    bool operator<(const Fragile & o) const noexcept { return pri < o.pri; }
  };
}

// An insertion whose copy of the key throws leaves the heap as it was: the
// item was counted before it was copied, so the heap had one item more,
// which was whatever its array held. And getMin() copies nothing: it copied
// the minimum, and then the last item over it after counting it out, so a
// copy that threw there lost the last item
TEST(ArrayHeapThrowingCompare, ACopyThatThrowsLeavesTheHeapAsItWas)
{
  ArrayHeap<Fragile> heap(8);
  for (const int p : {5, 3, 8, 1})
    heap.insert(Fragile(p));

  const Fragile key(0);
  Fragile::armed = true;
  EXPECT_THROW(heap.insert(key), std::bad_alloc);
  EXPECT_THROW(heap.insert_ne(key), std::bad_alloc);
  EXPECT_EQ(heap.size(), 4u);
  EXPECT_EQ(heap.top().pri, 1);

  std::vector<int> out; // with the copies still armed
  while (not heap.is_empty())
    out.push_back(heap.getMin().pri);
  Fragile::armed = false;
  EXPECT_EQ(out, (std::vector<int>{1, 3, 5, 8}));

  for (const int p : {5, 3, 8, 1})
    heap.insert(Fragile(p));
  Fragile::copies = 0;
  (void) heap.getMin();
  heap.remove(heap[2]);
  EXPECT_EQ(Fragile::copies, 0u);
}

namespace
{
  // A comparison of items that says that it does not throw
  struct Nothrow_Less
  {
    bool operator()(const Item & a, const Item & b) const noexcept { return a.pri < b.pri; }
  };

  // Orders shared pointers by what they point to; it may throw or not
  template <bool nothrow>
  struct Pointed_Less
  {
    bool operator()(const std::shared_ptr<int> & a, const std::shared_ptr<int> & b) const noexcept(nothrow)
    {
      return *a < *b;
    }
  };
}

// With a comparison that does not throw, remove() has nothing to undo and
// moves the last item over the removed one, as before. The heap keeps the
// other items, each one whole, and in order
TEST(ArrayHeap, RemoveWithAComparisonThatDoesNotThrow)
{
  std::mt19937 rng(17);
  std::uniform_int_distribution<int> values(0, 50);
  ArrayHeap<Item, Nothrow_Less> heap(300);
  std::vector<int> ids;
  size_t removals = 0;
  for (int k = 0; k < 6000; ++k)
    {
      if (heap.size() < 2 or (rng() % 2 == 0 and heap.size() < 290))
        {
          heap.insert(Item(values(rng), k + 1));
          ids.push_back(k + 1);
        }
      else
        {
          const size_t i = 1 + rng() % heap.size();
          ids.erase(std::find(ids.begin(), ids.end(), heap[i].id));
          heap.remove(heap[i]);
          ++removals;
        }
      std::vector<int> now;
      for (size_t i = 1; i <= heap.size(); ++i)
        now.push_back(heap[i].id);
      std::sort(now.begin(), now.end());
      std::vector<int> sorted = ids;
      std::sort(sorted.begin(), sorted.end());
      ASSERT_EQ(now, sorted) << "operation " << k;
      Nothrow_Less less;
      ASSERT_TRUE(valid_heap(&heap[0], 1, heap.size(), less)) << "operation " << k;
    }
  EXPECT_GT(removals, 2000u);
}

// As before, an item that remove() takes out from among the others holds
// nothing afterwards, whether the comparison may throw or not: the heap does
// not keep it alive in the entry that it no longer counts. The last item of
// the array, which is removed without moving anything, stays in its entry
// until another one takes it
TEST(ArrayHeap, RemoveReleasesTheItem)
{
  auto check = [](auto & heap)
  {
    std::vector<std::weak_ptr<int>> seen;
    for (const int v : {5, 3, 8, 1, 9, 2})
      {
        auto p = std::make_shared<int>(v);
        seen.push_back(p);
        heap.insert(std::move(p));
      }
    const std::weak_ptr<int> second = heap[2];
    heap.remove(heap[2]); // not the last one
    const auto alive_of = [&seen]
    {
      return std::count_if(seen.begin(), seen.end(), [](const auto & w) { return not w.expired(); });
    };
    EXPECT_TRUE(second.expired()); // that one, and no other
    EXPECT_EQ(alive_of(), 5);
    heap.remove(heap[heap.size()]); // the last one
    EXPECT_EQ(alive_of(), 5);
    EXPECT_EQ(heap.size(), 4u);
    size_t in_heap = 0;
    for (size_t i = 1; i <= heap.size(); ++i)
      in_heap += heap[i] != nullptr ? 1 : 0;
    EXPECT_EQ(in_heap, 4u);
  };
  ArrayHeap<std::shared_ptr<int>, Pointed_Less<true>> quiet(8);
  check(quiet);
  ArrayHeap<std::shared_ptr<int>, Pointed_Less<false>> loud(8);
  check(loud);
}

// The heapsorts moved their pointer one item back before they looked at the
// size. With nothing to sort the pointer may be null, as that of an empty
// vector, and moving a null pointer is undefined
TEST(ArrayHeap, HeapsortOfNothingAndOfOneItem)
{
  heapsort<int>(nullptr, 0);
  faster_heapsort<int>(nullptr, 0);
  std::vector<int> none;
  heapsort(none.data(), none.size());
  faster_heapsort(none.data(), none.size());
  int one = 7;
  heapsort(&one, 1);
  EXPECT_EQ(one, 7);
  faster_heapsort(&one, 1);
  EXPECT_EQ(one, 7);
  std::vector<int> two{2, 1};
  heapsort(two.data(), two.size());
  EXPECT_EQ(two, (std::vector<int>{1, 2}));
  two = {2, 1};
  faster_heapsort(two.data(), two.size());
  EXPECT_EQ(two, (std::vector<int>{1, 2}));
}

// The heapsorts number the items from 1, and took them through a pointer to
// one item before the array, which may not be formed. They take them now
// through From_One, whose items a constant expression gives: there, a
// pointer out of the array does not compile
namespace
{
  struct Constant_Less
  {
    constexpr bool operator () (const int & a, const int & b) const noexcept { return a < b; }
  };

  // The two heapsorts of eight items in a constant expression. There, a
  // pointer to an entry before the array is an error that the compiler
  // sees, and no sanitizer sees it in the program that runs
  constexpr bool the_heapsorts_sort()
  {
    int a[] = {5, 3, 8, 1, 9, 2, 7, 3};
    int b[] = {5, 3, 8, 1, 9, 2, 7, 3};
    heapsort(a, 8, Constant_Less());
    faster_heapsort(b, 8, Constant_Less());
    for (int i = 1; i < 8; ++i)
      if (a[i - 1] > a[i] or b[i - 1] > b[i])
        return false;
    return a[0] == 1 and a[7] == 9 and b[0] == 1 and b[7] == 9;
  }
  static_assert(the_heapsorts_sort());
}

TEST(ArrayHeap, TheHeapsortsTakeTheItemsFromOneInsideTheArray)
{
  static constexpr int three[] = {10, 20, 30};
  static_assert(arrayheap_detail::From_One<const int>{three}[1] == 10);
  static_assert(arrayheap_detail::From_One<const int>{three}[3] == 30);
  static_assert(&arrayheap_detail::From_One<const int>{three}[2] == three + 1);

  // each count of items from 2 to 70, with items that repeat. The state
  // has 64 bits wherever it is compiled: the items come from its high
  // bits, and a long has 32 on Windows
  std::uint64_t x = 20261125;
  for (size_t n = 2; n <= 70; ++n)
    for (int trial = 0; trial < 4; ++trial)
      {
        Array<int> items(n, 0), counts(16, 0);
        for (size_t i = 0; i < n; ++i)
          {
            x = x * 6364136223846793005ULL + 1442695040888963407ULL;
            items(i) = static_cast<int>((x >> 33) % 16);
            ++counts(static_cast<size_t>(items(i)));
          }
        Array<int> other = items;
        heapsort(&items(0), n);
        faster_heapsort(&other(0), n);
        Array<int> sorted;
        for (int v = 0; v < 16; ++v)
          for (int k = 0; k < counts(static_cast<size_t>(v)); ++k)
            sorted.append(v);
        ASSERT_EQ(items, sorted) << n << " items, trial " << trial;
        ASSERT_EQ(other, sorted) << n << " items, trial " << trial;
      }
}

namespace
{
  // What a comparison returns. Its implicit conversion to bool does not
  // throw; the explicit one, which a condition chooses for a result that
  // has no name, may
  struct Sly_Bool
  {
    bool value;
    long *conversions; // those of the conditions, so far
    long throw_at;     // the one that throws (0: none)

    operator bool() const & noexcept { return value; }

    explicit operator bool() &&
    {
      if (++*conversions == throw_at)
        throw std::runtime_error("conversion");
      return value;
    }
  };

  // A comparison that does not throw. For two items that are not const, as
  // a heap compares its own, the conversion of its result in a condition may
  struct Sly_Less
  {
    long *conversions;
    long *throw_at;

    bool operator()(const int & a, const int & b) const noexcept { return a < b; }

    Sly_Bool operator()(int & a, int & b) const noexcept { return {a < b, conversions, *throw_at}; }
  };

  static_assert(std::is_nothrow_invocable_r_v<bool, Sly_Less &, int &, int &>);
  static_assert(not noexcept(static_cast<bool>(std::declval<Sly_Less &>()(std::declval<int &>(),
                                                                         std::declval<int &>()))));
}

// remove() takes the way that has nothing to undo only if the comparison
// cannot throw, with the conversion to bool that the conditions of the
// sifts make of its result. It asked whether the implicit conversion could
// throw, which may be another function: with this comparison it lost the
// item that it took out
TEST(ArrayHeapThrowingCompare, AConversionInAConditionThatThrowsIsUndone)
{
  size_t failed = 0;
  for (size_t i = 1; i <= 5; ++i)
    for (long at = 1; ; ++at)
      {
        SCOPED_TRACE(testing::Message() << "item " << i << ", conversion " << at);
        long conversions = 0, throw_at = 0;
        ArrayHeap<int, Sly_Less> heap(8, Sly_Less{&conversions, &throw_at});
        for (const int v : {1, 2, 3, 4, 5, 6})
          heap.insert(v);
        const auto items_of = [&heap]
        {
          std::vector<int> items;
          for (size_t k = 1; k <= heap.size(); ++k)
            items.push_back(heap[k]);
          return items;
        };
        const std::vector<int> before = items_of();
        conversions = 0;
        throw_at = at;
        bool thrown = false;
        try
          {
            heap.remove(heap[i]);
          }
        catch (const std::runtime_error &)
          {
            thrown = true;
          }
        throw_at = 0;
        if (not thrown)
          {
            EXPECT_EQ(heap.size(), 5u);
            std::vector<int> left = items_of(), expected = before;
            expected.erase(expected.begin() + static_cast<long>(i - 1));
            std::sort(left.begin(), left.end());
            std::sort(expected.begin(), expected.end());
            EXPECT_EQ(left, expected);
            break;
          }
        ++failed;
        EXPECT_EQ(items_of(), before);
      }
  EXPECT_GT(failed, 5u);
}

namespace
{
  // An item that has no default constructor, and holds something that
  // tells whether it is alive
  struct Rooted
  {
    int pri;
    int id;
    std::shared_ptr<int> held;

    Rooted() = delete;
    Rooted(const int p, const int i) : pri(p), id(i), held(std::make_shared<int>(i)) {}
  };

  struct Rooted_Nothrow_Less
  {
    bool operator()(const Rooted & a, const Rooted & b) const noexcept { return a.pri < b.pri; }
  };

  // The six items of a test in a heap over a buffer, whose entry 0 a heap
  // does not use, and what tells whether each one is alive
  template <class Heap>
  std::vector<std::weak_ptr<int>> fill_rooted(Heap & heap)
  {
    std::vector<std::weak_ptr<int>> seen;
    int id = 0;
    for (const int v : {5, 3, 8, 1, 9, 2})
      {
        Rooted item(v, ++id);
        seen.push_back(item.held);
        heap.insert(std::move(item));
      }
    return seen;
  }

  size_t alive_of(const std::vector<std::weak_ptr<int>> & seen)
  {
    return static_cast<size_t>(std::count_if(seen.begin(), seen.end(),
                                             [](const auto & w) { return not w.expired(); }));
  }

  // The priority and the identity of each item of a heap, in the order of
  // its array: no copy of the items, which would keep alive what they hold
  template <class Heap>
  std::vector<std::pair<int, int>> rooted_in(const Heap & heap)
  {
    std::vector<std::pair<int, int>> items;
    for (size_t i = 1; i <= heap.size(); ++i)
      items.emplace_back(heap[i].pri, heap[i].id);
    return items;
  }
}

// A heap over a buffer of its caller takes items that have no default
// constructor, and remove() worked with them. It stopped compiling, since
// it built an empty item for the entry of the one that it takes out. Now
// it builds none with a comparison that cannot throw, and with one that
// may it takes the item out of its entry by a move where it cannot build
// an empty one
TEST(ArrayHeap, RemoveNeedsNoDefaultConstructor)
{
  {
    std::vector<Rooted> buffer(8, Rooted(0, 0));
    ArrayHeap<Rooted, Rooted_Nothrow_Less> heap(buffer.data(), 7);
    const auto seen = fill_rooted(heap);
    heap.remove(heap[2]); // not the last one
    EXPECT_EQ(heap.size(), 5u);
    EXPECT_EQ(alive_of(seen), 5u);
    int last = 0;
    while (not heap.is_empty())
      {
        const Rooted min = heap.getMin();
        EXPECT_LE(last, min.pri);
        last = min.pri;
      }
  }

  // with a comparison that may throw, at each of its calls in turn
  size_t failed = 0;
  for (size_t i = 1; i <= 5; ++i)
    for (size_t at = 1; ; ++at)
      {
        SCOPED_TRACE(testing::Message() << "item " << i << ", call " << at);
        std::vector<Rooted> buffer(8, Rooted(0, 0));
        Calls calls;
        ArrayHeap<Rooted, Counted_Less_Of<Rooted>> heap(buffer.data(), 7, Counted_Less_Of<Rooted>{&calls});
        const auto seen = fill_rooted(heap);
        const auto before = rooted_in(heap);
        calls.throw_at = calls.count + at;
        bool thrown = false;
        try
          {
            heap.remove(heap[i]);
          }
        catch (const std::runtime_error &)
          {
            thrown = true;
          }
        calls.throw_at = 0;
        if (not thrown)
          {
            EXPECT_EQ(heap.size(), 5u);
            EXPECT_EQ(alive_of(seen), 5u); // the one that left holds nothing
            break;
          }
        ++failed;
        EXPECT_EQ(rooted_in(heap), before);
        EXPECT_EQ(alive_of(seen), 6u);
      }
  EXPECT_GT(failed, 5u);
}

namespace
{
  // An item whose default constructor throws when it is told to
  struct Touchy
  {
    static inline bool armed = false;
    static inline long built = 0; // by default

    int pri = 0;
    int id = 0;

    Touchy()
    {
      ++built;
      if (armed)
        throw std::runtime_error("default constructor");
    }

    Touchy(const int p, const int i) noexcept : pri(p), id(i) {}
  };

  struct Touchy_Nothrow_Less
  {
    bool operator()(const Touchy & a, const Touchy & b) const noexcept { return a.pri < b.pri; }
  };
}

// With a comparison that may throw, remove() built an empty item for the
// entry of the one that it takes out, once that one was out: if the
// default constructor threw, the exception came out of a heap that had
// lost the item. Now it builds an item only if building it cannot throw,
// and none with a comparison that cannot throw
TEST(ArrayHeapThrowingCompare, RemoveBuildsNoItemWhoseConstructorMayThrow)
{
  static_assert(not std::is_nothrow_default_constructible_v<Touchy>);
  Calls calls;
  ArrayHeap<Touchy, Counted_Less_Of<Touchy>> heap(8, Counted_Less_Of<Touchy>{&calls});
  ArrayHeap<Touchy, Touchy_Nothrow_Less> quiet(8);
  int id = 0;
  for (const int v : {5, 3, 8, 1, 9, 2})
    {
      heap.insert(Touchy(v, ++id));
      quiet.insert(Touchy(v, id));
    }

  const long built = Touchy::built;
  Touchy::armed = true;
  EXPECT_NO_THROW(heap.remove(heap[2]));
  EXPECT_NO_THROW(quiet.remove(quiet[2]));
  Touchy::armed = false;
  EXPECT_EQ(Touchy::built, built);
  EXPECT_EQ(heap.size(), 5u);
  EXPECT_EQ(quiet.size(), 5u);
  int last = 0;
  while (not heap.is_empty())
    {
      const Touchy min = heap.getMin();
      EXPECT_LE(last, min.pri);
      last = min.pri;
    }
}

namespace
{
  // An item whose default constructor does not throw and whose move
  // assignment throws when its source is empty, as no item of a heap is.
  // A move leaves its source empty
  struct Fussy
  {
    int pri = 0;
    int id = 0; // none: empty

    Fussy() noexcept = default;
    Fussy(const int p, const int i) noexcept : pri(p), id(i) {}
    Fussy(const Fussy &) = default;
    Fussy & operator=(const Fussy &) = default;
    Fussy(Fussy && o) noexcept : pri(o.pri), id(std::exchange(o.id, 0)) {}

    Fussy & operator=(Fussy && o)
    {
      if (o.id == 0)
        throw std::runtime_error("move assignment from an empty item");
      pri = o.pri;
      id = std::exchange(o.id, 0);
      return *this;
    }
  };

  // The identities, in order, of the items that a heap gives, which must
  // come by priority: pri_and_id gives the two of an item
  template <class Heap, class Pri_And_Id>
  std::vector<int> drained_ids(Heap & heap, Pri_And_Id pri_and_id)
  {
    std::vector<int> ids;
    int last = 0;
    while (not heap.is_empty())
      {
        const auto min = heap.getMin();
        const std::pair<int, int> item = pri_and_id(min);
        EXPECT_LE(last, item.first);
        last = item.first;
        ids.push_back(item.second);
      }
    std::sort(ids.begin(), ids.end());
    return ids;
  }

  // The identities from 1 to n but one
  std::vector<int> all_but(const int n, const int out)
  {
    std::vector<int> ids;
    for (int i = 1; i <= n; ++i)
      if (i != out)
        ids.push_back(i);
    return ids;
  }
}

// With a comparison that may throw, remove() emptied the entry of the item
// that it takes out by assigning an empty item to it, once that one was
// out: if the assignment threw, the exception came out of a heap that had
// lost the item, where trying again with the same reference took another
// one out. Now nothing that may throw runs once the item is out: such an
// item is moved out of its entry
TEST(ArrayHeapThrowingCompare, RemoveAssignsNoEmptyItemIfThatMayThrow)
{
  static_assert(std::is_nothrow_default_constructible_v<Fussy>);
  static_assert(not std::is_nothrow_move_assignable_v<Fussy>);
  static_assert(std::is_nothrow_move_constructible_v<Fussy>);
  std::vector<Fussy> buffer(8);
  Calls calls;
  ArrayHeap<Fussy, Counted_Less_Of<Fussy>> heap(buffer.data(), 7, Counted_Less_Of<Fussy>{&calls});
  int id = 0;
  for (const int v : {5, 3, 8, 1, 9, 2})
    heap.insert(Fussy(v, ++id));
  const int removed = heap[2].id;
  ASSERT_NE(removed, 0);

  EXPECT_NO_THROW(heap.remove(heap[2]));
  EXPECT_EQ(heap.size(), 5u);
  EXPECT_EQ(buffer[6].id, 0); // the entry of the item that left, past the end
  EXPECT_EQ(drained_ids(heap, [](const Fussy & x) { return std::make_pair(x.pri, x.id); }),
            all_but(6, removed));
}

namespace
{
  // The part of an item that the standard library exchanges by its own
  // swap, with no move, and whose default and move constructors throw when
  // they are told to. It holds something that tells whether it is alive
  struct Welded
  {
    static inline bool armed = false;

    int pri = 0;
    int id = 0;
    std::shared_ptr<int> held;

    Welded()
    {
      if (armed)
        throw std::runtime_error("default constructor");
    }

    Welded(const int p, const int i) : pri(p), id(i), held(std::make_shared<int>(i)) {}
    Welded(const Welded &) = default;
    Welded & operator=(const Welded &) = default;

    Welded(Welded && o) : pri(o.pri), id(o.id), held(o.held)
    {
      if (armed)
        throw std::runtime_error("move constructor");
    }

    Welded & operator=(Welded &&) noexcept = default;

    friend void swap(Welded & a, Welded & b) noexcept
    {
      std::swap(a.pri, b.pri);
      std::swap(a.id, b.id);
      a.held.swap(b.held);
    }
  };

  // std::swap() of a pair calls the swap of each of its members: this item
  // is exchanged with no move, as a std::deque is, whose move constructor
  // may throw in some standard libraries
  using Welded_Item = std::pair<Welded, int>;

  struct Welded_Less
  {
    bool operator()(const Welded_Item & a, const Welded_Item & b) const // may throw
    {
      return a.first.pri < b.first.pri;
    }
  };
}

// With a comparison that may throw and an item that it could not empty
// otherwise, remove() moved the item out of its entry once it was out of
// the heap: if the move constructor threw, the exception came out of a
// heap that had lost the item. An exchange that does not throw, which is
// what the heap asks of its items, does not mean a move that does not. Now
// such an item stays in its entry until another one takes it
TEST(ArrayHeapThrowingCompare, RemoveMovesNoItemOutIfThatMayThrow)
{
  static_assert(noexcept(std::swap(std::declval<Welded_Item &>(), std::declval<Welded_Item &>())));
  static_assert(not std::is_nothrow_default_constructible_v<Welded_Item>);
  static_assert(not std::is_nothrow_move_constructible_v<Welded_Item>);
  std::vector<Welded_Item> buffer(8);
  ArrayHeap<Welded_Item, Welded_Less> heap(buffer.data(), 7);
  std::vector<std::weak_ptr<int>> seen;
  int id = 0;
  for (const int v : {5, 3, 8, 1, 9, 2})
    {
      Welded_Item item(Welded(v, ++id), v);
      seen.push_back(item.first.held);
      heap.insert(std::move(item));
    }
  const int removed = heap[2].first.id;

  Welded::armed = true;
  EXPECT_NO_THROW(heap.remove(heap[2]));
  Welded::armed = false;
  EXPECT_EQ(heap.size(), 5u);
  EXPECT_EQ(buffer[6].first.id, removed); // in its entry, which is past the end
  EXPECT_EQ(alive_of(seen), 6u);

  Welded_Item seventh(Welded(4, ++id), 4);
  seen.push_back(seventh.first.held);
  heap.insert(std::move(seventh)); // takes that entry
  EXPECT_EQ(alive_of(seen), 6u);
  EXPECT_TRUE(seen[static_cast<size_t>(removed) - 1].expired());
  EXPECT_EQ(drained_ids(heap, [](const Welded_Item & x) { return std::make_pair(x.first.pri, x.first.id); }),
            all_but(7, removed));
}

// ─────────────────────────────────────────────────────────────────
// The two ways of a sift: through a hole and by exchanges
// ─────────────────────────────────────────────────────────────────

// A sift moves a hole through the items that own nothing and whose moves
// do not throw, one move for each level, and exchanges the others. Both
// ways must compare the same items in the same order and leave each one in
// the same entry, those that the sifts of 7.7.5 did, and both must leave
// the array as it was when the comparison throws
namespace
{
  // An item that owns nothing and whose move constructor may throw
  struct Wary
  {
    int pri = 0;

    Wary() = default;
    Wary(const Wary &) = default;
    Wary & operator=(const Wary &) = default;
    Wary(Wary && o) : pri(o.pri) {}
    Wary & operator=(Wary &&) noexcept = default;
  };

  // Each of the three things that a hole asks of an item, with an item
  // that lacks that one alone
  static_assert(not std::is_trivially_destructible_v<Owner> and std::is_nothrow_move_constructible_v<Owner>
                and std::is_nothrow_move_assignable_v<Owner>);
  static_assert(std::is_trivially_destructible_v<Wary> and not std::is_nothrow_move_constructible_v<Wary>
                and std::is_nothrow_move_assignable_v<Wary>);
  static_assert(std::is_trivially_destructible_v<Fussy> and std::is_nothrow_move_constructible_v<Fussy>
                and not std::is_nothrow_move_assignable_v<Fussy>);
  static_assert(not arrayheap_detail::moves_a_hole<Owner *>);
  static_assert(not arrayheap_detail::moves_a_hole<Wary *>);
  static_assert(not arrayheap_detail::moves_a_hole<Fussy *>);
  static_assert(not arrayheap_detail::moves_a_hole<arrayheap_detail::From_One<Owner>>);
  static_assert(not arrayheap_detail::moves_a_hole<std::string *>);
  static_assert(not arrayheap_detail::moves_a_hole<Welded_Item *>);

  // And items that have the three: a pair is not trivially copyable, for
  // its assignments are written, and it owns nothing
  static_assert(arrayheap_detail::moves_a_hole<int *>);
  static_assert(arrayheap_detail::moves_a_hole<std::pair<double, void *> *>);
  static_assert(arrayheap_detail::moves_a_hole<Husk *>);
  static_assert(arrayheap_detail::moves_a_hole<arrayheap_detail::From_One<Item>>);

  constexpr size_t Most_Sifted = 7;

  // Calls f(pri) with the priorities of each order that n items may have,
  // those of a same priority included: each tuple of n numbers whose
  // values are 0, 1, ..., m - 1 for some m. A sift only compares its
  // items: what it does with n of them depends on their order alone
  template <class F> void for_each_order(const size_t n, F f)
  {
    int pri[Most_Sifted] = {};
    while (true)
      {
        unsigned seen = 0;
        for (size_t k = 0; k < n; ++k)
          seen |= 1u << pri[k];
        if ((seen & (seen + 1)) == 0) // the values are 0, ..., m - 1
          f(static_cast<const int *>(pri));
        size_t k = 0;
        while (k < n and ++pri[k] == static_cast<int>(n))
          pri[k++] = 0;
        if (k == n)
          return;
      }
  }

  std::string order_of(const int *pri, const size_t n)
  {
    std::string order = "priorities";
    for (size_t k = 0; k < n; ++k)
      order += ' ' + std::to_string(pri[k]);
    return order;
  }

  // A call of a sift: sift_up(l, r), sift_down(l, r) or sift_down_up(1, l, r)
  struct Sift
  {
    enum Which { Up, Down, Down_Up };

    Which which;
    size_t l;
    size_t r;

    std::string name() const
    {
      return (which == Up ? ", sift_up(" : which == Down ? ", sift_down(" : ", sift_down_up(1, ") +
             std::to_string(l) + ", " + std::to_string(r) + ')';
    }
  };

  // Runs a sift, and gives the item that sift_up() says that it placed
  template <class X, class Compare> const X * run(const Sift sift, X *a, Compare & cmp)
  {
    switch (sift.which)
      {
      case Sift::Up: return &sift_up(a, sift.l, sift.r, cmp);
      case Sift::Down: sift_down(a, sift.l, sift.r, cmp); break;
      default: sift_down_up(a, 1, sift.l, sift.r, cmp);
      }
    return nullptr;
  }

  template <class X> void run(const Sift sift, Old_Heap_Of<X> & old)
  {
    switch (sift.which)
      {
      case Sift::Up: old.sift_up(sift.l, sift.r); break;
      case Sift::Down: old.sift_down(sift.l, sift.r); break;
      default: old.sift_down_up(1, sift.l, sift.r);
      }
  }

  // Calls f(sift) with each sift of an array of n items that ends at its
  // last item or at the one before it, which leaves an item out of the
  // range, of every priority: a sift must not look at it. Those of 7 items
  // end at the last one alone: the others would be as many again
  template <class F> void for_each_sift(const size_t n, F f)
  {
    for (size_t r = n == 1 or n == Most_Sifted ? n : n - 1; r <= n; ++r)
      for (size_t l = 1; l <= r; ++l)
        for (const Sift::Which which : {Sift::Up, Sift::Down, Sift::Down_Up})
          f(Sift{which, l, r});
  }

  // Every sift of every array of up to 7 items, in each order that they
  // may have: the comparisons and the places of the sift of 7.7.5. And
  // with each comparison of the sifts of up to 6 items throwing in turn
  // (the throws of those of 7 would take most of the time), the array as
  // it was, with no item moved from
  template <class X> void expect_every_sift_of_every_order_to_be_the_old_one()
  {
    // The calls and the old heap are the same ones for every sift: they
    // keep their memory, which would take most of the time of the test
    const auto restart = [] (Calls & c, const size_t throw_at)
    {
      c.count = 0;
      c.throw_at = throw_at;
      c.items.clear();
    };
    Calls calls, old_calls;
    Counted_Less_Of<X> cmp{&calls};
    Old_Heap_Of<X> old{.cmp = Counted_Less_Of<X>{&old_calls}};
    old.a.resize(Most_Sifted + 1);
    size_t sifts = 0, failed = 0;
    for (size_t n = 1; n <= Most_Sifted; ++n)
      for_each_order(n, [&] (const int *pri)
        {
          for_each_sift(n, [&] (const Sift sift)
            {
              if (testing::Test::HasFatalFailure())
                return;
              X items[Most_Sifted + 1]; // numbered from 1
              old.n = n;
              for (size_t k = 1; k <= n; ++k)
                old.a[k] = items[k] = X(pri[k - 1], static_cast<int>(k));
              restart(old_calls, 0);
              run(sift, old);

              const size_t none = old_calls.count + 1; // the call that throws when none does
              for (size_t at = n < Most_Sifted ? 1 : none; at <= none; ++at)
                {
                  X a[Most_Sifted + 1];
                  for (size_t k = 1; k <= n; ++k)
                    a[k] = items[k];
                  restart(calls, at);
                  bool thrown = false;
                  const X *placed = nullptr;
                  try
                    {
                      placed = run(sift, a, cmp);
                    }
                  catch (const std::runtime_error &)
                    {
                      thrown = true;
                    }
                  ASSERT_EQ(thrown, at <= old_calls.count) << order_of(pri, n) << sift.name() << ", call " << at;
                  if (not thrown)
                    {
                      ASSERT_EQ(calls.items, old_calls.items) << order_of(pri, n) << sift.name();
                      ASSERT_EQ(placed != nullptr, sift.which == Sift::Up);
                      ASSERT_TRUE(placed == nullptr or placed->id == static_cast<int>(sift.r))
                        << order_of(pri, n) << sift.name() << ": the item that sift_up() gives";
                    }
                  for (size_t k = 1; k <= n; ++k)
                    {
                      ASSERT_EQ(a[k], thrown ? items[k] : old.a[k])
                        << order_of(pri, n) << sift.name() << ", call " << at << ", entry " << k;
                    }
                  failed += thrown;
                }
              ++sifts;
            });
        });
    EXPECT_EQ(sifts, 1164099u);
    EXPECT_EQ(failed, 227136u); // the comparisons of the sifts of up to 6 items
  }

  // An item that counts its moves, which the sifts make through a hole
  struct Tally
  {
    static inline size_t moves = 0;

    int pri = 0;
    int id = 0;

    Tally() = default;
    Tally(const int p, const int i) noexcept : pri(p), id(i) {}
    Tally(const Tally &) = default;
    Tally & operator=(const Tally &) = default;
    Tally(Tally && o) noexcept : pri(o.pri), id(o.id) { ++moves; }
    Tally & operator=(Tally && o) noexcept
    {
      pri = o.pri;
      id = o.id;
      ++moves;
      return *this;
    }
  };

  static_assert(arrayheap_detail::moves_a_hole<Tally *>);

  // A comparison that does not throw: the sifts keep nothing to undo
  struct Tally_Less
  {
    bool operator()(const Tally & a, const Tally & b) const noexcept { return a.pri < b.pri; }
  };

  // A literal type whose destructor is not trivial: the sifts exchange it,
  // also in a constant expression, where those of an int move a hole
  struct Kept
  {
    int value = 0;

    constexpr Kept() = default;
    constexpr Kept(const int v) : value(v) {}
    constexpr ~Kept() {}
  };

  struct Kept_Less
  {
    constexpr bool operator () (const Kept & a, const Kept & b) const noexcept { return a.value < b.value; }
  };

  constexpr bool the_heapsorts_sort_what_they_exchange()
  {
    Kept a[] = {5, 3, 8, 1, 9, 2, 7, 3};
    Kept b[] = {5, 3, 8, 1, 9, 2, 7, 3};
    heapsort(a, 8, Kept_Less());
    faster_heapsort(b, 8, Kept_Less());
    for (int i = 1; i < 8; ++i)
      if (a[i - 1].value > a[i].value or b[i - 1].value > b[i].value)
        return false;
    return a[0].value == 1 and a[7].value == 9 and b[0].value == 1 and b[7].value == 9;
  }
  static_assert(not arrayheap_detail::moves_a_hole<Kept *>);
  static_assert(the_heapsorts_sort_what_they_exchange());
}

TEST(ArrayHeapSifts, EverySiftOfUpToSevenItemsThroughAHoleIsTheOldOne)
{
  expect_every_sift_of_every_order_to_be_the_old_one<Item>();
}

TEST(ArrayHeapSifts, EverySiftOfUpToSevenItemsByExchangesIsTheOldOne)
{
  expect_every_sift_of_every_order_to_be_the_old_one<Owner>();
  EXPECT_EQ(Owner::alive, 0);
}

// Through a hole, an item that goes k levels up or down takes k + 2 moves:
// its own out of its entry and into the last hole, and one of each item
// that it passes. An item that is in its place takes none. Every sift up
// and every sift down of every order of up to 7 items
TEST(ArrayHeapSifts, AHoleTakesOneMoveForEachLevelAndTwoMore)
{
  size_t in_place = 0, moved = 0;
  for (size_t n = 1; n <= Most_Sifted; ++n)
    for_each_order(n, [&] (const int *pri)
      {
        for_each_sift(n, [&] (const Sift sift)
          {
            if (sift.which == Sift::Down_Up or HasFatalFailure())
              return;
            Tally a[Most_Sifted + 1];
            for (size_t k = 1; k <= n; ++k)
              a[k] = Tally(pri[k - 1], static_cast<int>(k));
            const size_t from = sift.which == Sift::Up ? sift.r : sift.l;
            Tally_Less cmp;
            Tally::moves = 0;
            run(sift, a, cmp);
            const size_t made = Tally::moves;

            size_t to = 1;
            while (a[to].id != static_cast<int>(from))
              ++to;
            const int levels = sift.which == Sift::Up ? std::bit_width(from) - std::bit_width(to)
                                                      : std::bit_width(to) - std::bit_width(from);
            ASSERT_GE(levels, 0) << order_of(pri, n) << sift.name();
            ASSERT_EQ(made, levels == 0 ? 0u : static_cast<size_t>(levels) + 2) << order_of(pri, n) << sift.name();
            ++(levels == 0 ? in_place : moved);
          });
      });
  EXPECT_EQ(in_place, 475084u);
  EXPECT_EQ(moved, 300982u);
}

// The heapsorts of every order of up to 7 items, of an item that moves a
// hole and of one that is exchanged: the same comparisons, and the same
// item in each entry; in order, each item once and with its priority. And
// with each comparison of the orders of up to 5 items throwing in turn,
// every item is still in the array
TEST(ArrayHeapSifts, TheHeapsortsOfEveryOrderAreTheSameThroughAHoleAndByExchanges)
{
  size_t sorted = 0, failed = 0;
  for (const bool faster : {false, true})
    for (size_t n = 0; n <= Most_Sifted; ++n)
      for_each_order(n, [&] (const int *pri)
        {
          if (HasFatalFailure())
            return;
          size_t comparisons = 0; // of the sort that does not fail
          for (size_t at = 0; ; ++at) // the comparison that throws; 0: none
            {
              Item holes[Most_Sifted];
              Owner exchanged[Most_Sifted];
              for (size_t k = 0; k < n; ++k)
                {
                  holes[k] = Item(pri[k], static_cast<int>(k + 1));
                  exchanged[k] = Owner(pri[k], static_cast<int>(k + 1));
                }
              Calls calls, other_calls;
              calls.throw_at = other_calls.throw_at = at;
              int thrown = 0;
              try
                {
                  if (faster)
                    faster_heapsort(holes, n, Counted_Less_Of<Item>{&calls});
                  else
                    heapsort(holes, n, Counted_Less_Of<Item>{&calls});
                }
              catch (const std::runtime_error &)
                {
                  ++thrown;
                }
              try
                {
                  if (faster)
                    faster_heapsort(exchanged, n, Counted_Less_Of<Owner>{&other_calls});
                  else
                    heapsort(exchanged, n, Counted_Less_Of<Owner>{&other_calls});
                }
              catch (const std::runtime_error &)
                {
                  ++thrown;
                }
              ASSERT_EQ(thrown, at == 0 ? 0 : 2) << order_of(pri, n) << ", faster " << faster << ", call " << at;
              ASSERT_EQ(calls.items, other_calls.items) << order_of(pri, n) << ", faster " << faster << ", call " << at;
              unsigned seen = 0;
              for (size_t k = 0; k < n; ++k)
                {
                  ASSERT_EQ(holes[k].id, exchanged[k].id)
                    << order_of(pri, n) << ", faster " << faster << ", call " << at << ", entry " << k;
                  ASSERT_TRUE(holes[k].id >= 1 and holes[k].id <= static_cast<int>(n));
                  ASSERT_EQ(holes[k].pri, pri[holes[k].id - 1]);
                  ASSERT_EQ(exchanged[k].pri, holes[k].pri);
                  if (at == 0 and k > 0)
                    {
                      ASSERT_LE(holes[k - 1].pri, holes[k].pri) << order_of(pri, n) << ", faster " << faster;
                    }
                  seen |= 1u << holes[k].id;
                }
              ASSERT_EQ(seen, ((1u << n) - 1) << 1) << order_of(pri, n) << ", faster " << faster << ", call " << at;
              ++(at == 0 ? sorted : failed);
              if (at == 0)
                comparisons = calls.count;
              if (n > 5 or at == comparisons)
                break;
            }
        });
  EXPECT_EQ(sorted, 2 * 52610u); // the orders of 0 to 7 items
  EXPECT_EQ(failed, 13153u); // the comparisons of the sorts of up to 5 items
  EXPECT_EQ(Owner::alive, 0);
}

// ─────────────────────────────────────────────────────────────────
// What a hole asks of the items and of the comparison
// ─────────────────────────────────────────────────────────────────

// A std::pair, a std::tuple, a std::array, a std::optional or a
// std::variant that holds a reference is assigned through it: its move
// constructor refers to what its source refers to, and its move assignment
// writes there. Through a hole, the first item that took the entry of the
// element would write over the element; std::swap() exchanges what they
// refer to, and so the sifts exchange them. Each class that holds a
// reference, and the same classes without one, which move a hole
namespace
{
  // An item that refers to its priority and holds its identity
  using Bound = std::pair<int &, int>;

  static_assert(std::is_trivially_destructible_v<Bound>
                and std::is_nothrow_move_constructible_v<Bound>
                and std::is_nothrow_move_assignable_v<Bound>);
  static_assert(std::is_nothrow_move_assignable_v<std::pair<int &&, int>>);
  static_assert(not arrayheap_detail::moves_a_hole<Bound *>);
  static_assert(not arrayheap_detail::moves_a_hole<arrayheap_detail::From_One<Bound>>);
  static_assert(not arrayheap_detail::moves_a_hole<std::pair<int, int &> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::pair<int &&, int> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::tuple<int, double, int &> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::tuple<int, Bound> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::pair<std::tuple<long, int &>, int> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::array<Bound, 2> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::optional<Bound> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::variant<long, Bound> *>);

  // A reference to a bit, as that of a std::vector<bool> or that of a
  // std::bitset, writes the bit: the sifts exchange it, as they did before
  // they moved holes. What flips and is not a bool, or is a bool and does
  // not flip, moves a hole
  using Vector_Bit = std::vector<bool>::reference; // std-interop: the class that it checks
  static_assert(not arrayheap_detail::moves_a_hole<Vector_Bit *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::bitset<8>::reference *>);
  static_assert(arrayheap_detail::moves_a_hole<std::bitset<8> *>);
  static_assert(arrayheap_detail::moves_a_hole<bool *>);

  // Whether std::swap() is constrained, which the sifts probe for: it is
  // in libstdc++ 16 in C++20, and not in the libstdc++ up to 15, in libc++
  // nor in the library of MSVC. Where it is, lookup prefers it to the
  // stand-in of the test of std::ranges::swap(), as it would a swap of the
  // member's own
#if defined(_GLIBCXX_RELEASE) and _GLIBCXX_RELEASE >= 16
  constexpr bool std_swap_is_constrained = true;
#else
  constexpr bool std_swap_is_constrained = false;
#endif
  static_assert(arrayheap_detail::own_swap::std_swap_wins == std_swap_is_constrained);

  // The same classes without a reference move a hole, and so does a pair
  // of a reference_wrapper, which is assigned by referring to what its
  // source refers to, as a pointer is
  static_assert(arrayheap_detail::moves_a_hole<std::pair<long, long> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::tuple<int, double, void *> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::tuple<> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::pair<std::tuple<long, int>, int> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::array<std::pair<long, long>, 2> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::optional<std::pair<long, long>> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::variant<long, std::pair<long, long>> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::pair<std::reference_wrapper<int>, int> *>);

  // A class of the user that refers to an int, as a reference to a bit
  // refers to its bit: its assignment writes there, and a swap of its own
  // exchanges the ints. An item of it moves a hole, as the sifts exchanged
  // it by its moves: they call std::swap() by its qualified name, which
  // does not find that swap. But the exchange of a class of the standard
  // calls it for each member, and a hole would write over the element:
  // the sifts exchange such a class
  class Int_Ref
  {
    int *p;

  public:
    explicit Int_Ref(int & i) noexcept : p(&i) {}

    Int_Ref(const Int_Ref &) = default;

    Int_Ref & operator=(const Int_Ref & r) noexcept
    {
      *p = *r.p;
      return *this;
    }

    int & get() const noexcept { return *p; }

    friend void swap(Int_Ref & a, Int_Ref & b) noexcept { std::swap(*a.p, *b.p); }
  };

  // A record with a swap of its own, which exchanges its field as its
  // moves would: a class of the standard that holds one is exchanged as
  // well, for its exchange calls that swap, whatever it does. Nothing here
  // calls it: the tests ask only whether lookup finds it
  struct Swapped
  {
    long x;

    [[maybe_unused]] friend void swap(Swapped & a, Swapped & b) noexcept { std::swap(a.x, b.x); }
  };

  static_assert(arrayheap_detail::moves_a_hole<Int_Ref *>);
  static_assert(arrayheap_detail::moves_a_hole<Swapped *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::pair<Int_Ref, int> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::pair<long, Int_Ref> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::tuple<long, Int_Ref> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::pair<std::tuple<long, Int_Ref>, int> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::array<Int_Ref, 2> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::optional<Int_Ref> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::variant<long, Int_Ref> *>);
  static_assert(not arrayheap_detail::moves_a_hole<std::pair<Swapped, int> *>);

  // A member without a swap of its own moves a hole: a record of the user,
  // a pointer to a class with a swap of its own, and the members of the
  // standard for which lookup finds std::swap() alone, constrained or not:
  // an enumeration, a duration and a time point, a string_view and a
  // bitset
  static_assert(arrayheap_detail::moves_a_hole<std::pair<Item, int> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::pair<Int_Ref *, int> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::pair<std::byte, int> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::pair<std::chrono::nanoseconds, int> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::tuple<long, std::chrono::steady_clock::time_point> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::pair<std::string_view, int> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::array<std::bitset<8>, 2> *>);

  // A swap of its own that is a template as general as std::swap(), but
  // constrained to the class, as a namespace may give one to several of
  // its classes: the exchange of a std::pair prefers it to a std::swap()
  // that is not constrained, and the sifts exchange such a pair. Where
  // std::swap() is constrained, neither wins over the other: that exchange
  // is ambiguous, and does not compile, and the sifts move a hole
  namespace by_template
  {
    struct Record { long x; };

    template <class T> requires std::is_same_v<T, Record>
    void swap(T & a, T & b) noexcept { std::swap(a.x, b.x); }
  }

  static_assert(arrayheap_detail::moves_a_hole<std::pair<by_template::Record, int> *>
                == std_swap_is_constrained);

  // What each stand-in tells: a swap of the type's own wins over both; a
  // template as general that is constrained, only over the one that is
  // not; std::swap(), over that one where it is constrained, and never
  // over the constrained one
  namespace own_swap = arrayheap_detail::own_swap;
  static_assert(own_swap::loose::Wins<Int_Ref> and own_swap::tight::Wins<Int_Ref>);
  static_assert(own_swap::loose::Wins<by_template::Record>
                and not own_swap::tight::Wins<by_template::Record>);
  static_assert(own_swap::loose::Wins<std::byte> == std_swap_is_constrained
                and not own_swap::tight::Wins<std::byte>);
  static_assert(not own_swap::loose::Wins<long> and not own_swap::tight::Wins<long>);

  // A member that is itself a class of the standard is looked into, as the
  // item is, although lookup finds a swap of its own for it: without a
  // member that writes through, it moves a hole
  static_assert(arrayheap_detail::moves_a_hole<std::pair<std::array<long, 2>, int> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::pair<std::optional<long>, int> *>);
  static_assert(arrayheap_detail::moves_a_hole<std::pair<std::variant<long, double>, int> *>);

  // The same item, with its priority in it
  using Held = std::pair<int, int>;

  struct Held_Less
  {
    bool operator()(const Held & a, const Held & b) const noexcept { return a.first < b.first; }
  };

  // Each class of the standard that may hold a Bound: an item of it, made
  // from the int that it refers to and its identity, and its Bound. And a
  // pair of an Int_Ref, whose Bound is made of what the Int_Ref refers to
  struct In_Pair
  {
    using Item = Bound;
    static constexpr const char *name = "Pair";
    static Item make(int & p, const int id) { return {p, id}; }
    static const Bound & bound(const Item & x) noexcept { return x; }
  };

  struct In_Tuple
  {
    using Item = std::tuple<Bound>;
    static constexpr const char *name = "Tuple";
    static Item make(int & p, const int id) { return Item(Bound(p, id)); }
    static const Bound & bound(const Item & x) noexcept { return std::get<0>(x); }
  };

  struct In_Array
  {
    using Item = std::array<Bound, 1>;
    static constexpr const char *name = "Array";
    static Item make(int & p, const int id) { return {Bound(p, id)}; }
    static const Bound & bound(const Item & x) noexcept { return x[0]; }
  };

  struct In_Optional
  {
    using Item = std::optional<Bound>;
    static constexpr const char *name = "Optional";
    static Item make(int & p, const int id) { return Item(std::in_place, p, id); }
    static const Bound & bound(const Item & x) noexcept { return *x; }
  };

  struct In_Variant
  {
    using Item = std::variant<long, Bound>;
    static constexpr const char *name = "Variant";
    static Item make(int & p, const int id) { return Item(std::in_place_index<1>, p, id); }
    static const Bound & bound(const Item & x) { return std::get<1>(x); }
  };

  struct In_Pair_Of_Int_Ref
  {
    using Item = std::pair<Int_Ref, int>;
    static constexpr const char *name = "PairOfAProxy";
    static Item make(int & p, const int id) { return {Int_Ref(p), id}; }
    static Bound bound(const Item & x) noexcept { return {x.first.get(), x.second}; }
  };

  template <class In>
  class ArrayHeapItemsThatWriteThrough : public ::testing::Test {};

  using Writing_Items =
    ::testing::Types<In_Pair, In_Tuple, In_Array, In_Optional, In_Variant, In_Pair_Of_Int_Ref>;

  struct Writing_Item_Name
  {
    template <class In>
    static std::string GetName(int) { return In::name; }
  };
}

TYPED_TEST_SUITE(ArrayHeapItemsThatWriteThrough, Writing_Items, Writing_Item_Name);

// Every sift of every order of up to 7 items: the items that refer to
// their priorities end as those that hold them, which move a hole, and
// they refer to the same ints
TYPED_TEST(ArrayHeapItemsThatWriteThrough, AreExchanged)
{
  using In = TypeParam;
  using Item = typename In::Item;
  static_assert(not arrayheap_detail::moves_a_hole<Item *>);
  size_t sifts = 0;
  for (size_t n = 1; n <= Most_Sifted; ++n)
    for_each_order(n, [&] (const int *pri)
      {
        for_each_sift(n, [&] (const Sift sift)
          {
            if (::testing::Test::HasFatalFailure())
              return;
            int p[Most_Sifted + 1] = {}; // the priorities that the items refer to
            auto items = [&p] <size_t... k> (std::index_sequence<k...>)
              {
                return std::array<Item, sizeof...(k)>{In::make(p[k], static_cast<int>(k))...};
              }(std::make_index_sequence<Most_Sifted + 1>());
            Held held[Most_Sifted + 1];
            for (size_t k = 1; k <= n; ++k)
              {
                p[k] = pri[k - 1];
                held[k] = Held(pri[k - 1], static_cast<int>(k));
              }
            auto item_less = [] (const Item & a, const Item & b)
              {
                return In::bound(a).first < In::bound(b).first;
              };
            Held_Less held_less;
            const Item *placed = run(sift, items.data(), item_less);
            run(sift, held, held_less);
            for (size_t k = 1; k <= n; ++k)
              {
                const Bound & b = In::bound(items[k]);
                ASSERT_EQ(&b.first, &p[k]) << order_of(pri, n) << sift.name() << ", entry " << k;
                ASSERT_EQ(std::make_pair(p[k], b.second), held[k])
                  << order_of(pri, n) << sift.name() << ", entry " << k;
              }
            ASSERT_TRUE(placed == nullptr or In::bound(*placed).second == static_cast<int>(sift.r))
              << order_of(pri, n) << sift.name() << ": the item that sift_up() gives";
            ++sifts;
          });
      });
  EXPECT_EQ(sifts, 1164099u);
}

// A comparison whose result is not a bool, but of a type with an `or`, an
// `and` and a `not` of its own (the operators ||, && and !), which do not
// stop after their first operand, as those of bool do: a sift that gave
// them a result would make a comparison that a bool would have spared, of
// an item out of its range
namespace
{
  struct Verdict
  {
    bool value;

    explicit operator bool() const noexcept { return value; }

    friend bool operator or(const bool a, const Verdict & b) noexcept { return a or b.value; }
    friend bool operator and(const bool a, const Verdict & b) noexcept { return a and b.value; }
    friend Verdict operator not(const Verdict & a) noexcept { return {not a.value}; }
  };

  // A comparison of ints that gives a Result and writes down the entries
  // of its array that it compares: -1 for the element that a hole holds,
  // which is in none
  template <class Result>
  struct Logged_Less
  {
    const int *a; // the entry 0
    size_t size;
    Array<std::pair<long, long>> *log;

    long entry(const int & x) const noexcept
    {
      const std::less<const int *> before;
      return before(&x, a) or not before(&x, a + size) ? -1 : static_cast<long>(&x - a);
    }

    Result operator()(const int & x, const int & y) const
    {
      log->append(std::make_pair(entry(x), entry(y)));
      return Result{x < y};
    }
  };
}

// Every sift of every order of up to 7 items: the comparisons of a bool,
// in the same order, and the same items in the same entries
TEST(ArrayHeapSifts, AComparisonWhoseResultHasItsOwnOrAndAndNotComparesWhatABoolDoes)
{
  // The `or` and the `and` of a bool and a Verdict, and the `not` of a
  // Verdict, are those of Verdict, which take both operands
  int made = 0;
  const auto made_verdict = [&made] (const bool value)
    {
      ++made;
      return Verdict{value};
    };
  const bool yes = true;
  const bool no = false;
  EXPECT_TRUE(yes or made_verdict(false));
  EXPECT_FALSE(no and made_verdict(true));
  EXPECT_FALSE(static_cast<bool>(not made_verdict(true)));
  EXPECT_EQ(made, 3);

  Array<std::pair<long, long>> verdicts, bools;
  verdicts.reserve(64);
  bools.reserve(64);
  size_t sifts = 0;
  for (size_t n = 1; n <= Most_Sifted; ++n)
    for_each_order(n, [&] (const int *pri)
      {
        for_each_sift(n, [&] (const Sift sift)
          {
            if (HasFatalFailure())
              return;
            int a[2 * Most_Sifted + 2] = {}; // the children of the last entry, were they compared
            int b[2 * Most_Sifted + 2] = {};
            for (size_t k = 1; k <= n; ++k)
              a[k] = b[k] = pri[k - 1];
            verdicts.clear();
            bools.clear();
            Logged_Less<Verdict> verdict{a, std::size(a), &verdicts};
            Logged_Less<bool> plain{b, std::size(b), &bools};
            run(sift, a, verdict);
            run(sift, b, plain);
            ASSERT_EQ(verdicts, bools) << order_of(pri, n) << sift.name();
            for (size_t k = 1; k <= n; ++k)
              ASSERT_EQ(a[k], b[k]) << order_of(pri, n) << sift.name() << ", entry " << k;
            ++sifts;
          });
      });
  EXPECT_EQ(sifts, 1164099u);
}

// An item whose move constructor is explicit and does not throw, as the
// trait asks, and whose copy constructor may throw and counts the copies:
// a hole takes the element out of its entry by that move. A copy would be
// the one thing in the sift that could throw
namespace
{
  struct Explicit
  {
    static inline size_t copies = 0;

    int pri = 0;
    int id = 0;

    Explicit() = default;
    Explicit(const int p, const int i) noexcept : pri(p), id(i) {}
    explicit Explicit(Explicit && o) noexcept : pri(o.pri), id(o.id) {}
    Explicit(const Explicit & o) : pri(o.pri), id(o.id) { ++copies; }
    Explicit & operator=(Explicit &&) noexcept = default;
    Explicit & operator=(const Explicit &) = default;
  };

  static_assert(arrayheap_detail::moves_a_hole<Explicit *>);
  // A direct initialization takes the explicit move constructor, which
  // does not throw; a copy initialization, "auto x = std::move(y)", cannot
  // take it, and takes the copy constructor, which may throw
  static_assert(std::is_nothrow_constructible_v<Explicit, Explicit &&>);
  static_assert(not std::is_nothrow_convertible_v<Explicit &&, Explicit>);

  struct Explicit_Less
  {
    bool operator()(const Explicit & a, const Explicit & b) const noexcept { return a.pri < b.pri; }
  };
}

// Every sift of every order of up to 7 items, with no copy
TEST(ArrayHeapSifts, AHoleTakesTheElementOutByItsExplicitMoveConstructor)
{
  size_t sifts = 0, copies = 0;
  for (size_t n = 1; n <= Most_Sifted; ++n)
    for_each_order(n, [&] (const int *pri)
      {
        for_each_sift(n, [&] (const Sift sift)
          {
            Explicit a[Most_Sifted + 1];
            for (size_t k = 1; k <= n; ++k)
              a[k] = Explicit(pri[k - 1], static_cast<int>(k));
            Explicit_Less cmp;
            Explicit::copies = 0;
            run(sift, a, cmp);
            copies += Explicit::copies;
            ++sifts;
          });
      });
  EXPECT_EQ(sifts, 1164099u);
  EXPECT_EQ(copies, 0u);
}

// The exchanges of the heap and getMin() move an item whose move
// constructor is explicit, as a hole does: the std::swap() of libstdc++
// and that of MSVC initialize their temporary by copy, which takes the copy
// constructor of such an item, though they say that they do not throw, and
// `T x = std::move(y)` takes it with any library. Before, with libstdc++,
// a heapsort of 7 items that move a hole copied them 6 times, and
// getMin() copied the minimum with any library
namespace
{
  // Explicit, with a destructor of its own: the sifts exchange it
  struct Explicit_Owner : Explicit
  {
    Explicit_Owner() = default;
    Explicit_Owner(const int p, const int i) noexcept : Explicit(p, i) {}
    explicit Explicit_Owner(Explicit_Owner && o) noexcept : Explicit(static_cast<Explicit &&>(o)) {}
    Explicit_Owner(const Explicit_Owner &) = default;
    Explicit_Owner & operator=(Explicit_Owner &&) noexcept = default;
    Explicit_Owner & operator=(const Explicit_Owner &) = default;
    ~Explicit_Owner() {}
  };

  static_assert(not arrayheap_detail::moves_a_hole<Explicit_Owner *>);
  static_assert(std::is_nothrow_constructible_v<Explicit_Owner, Explicit_Owner &&>);
  static_assert(not std::is_nothrow_convertible_v<Explicit_Owner &&, Explicit_Owner>);

  // A comparison that may throw, and throws at the call that `calls` says
  struct Explicit_Throwing_Less
  {
    Calls *calls;

    bool operator()(const Explicit & a, const Explicit & b) const
    {
      if (++calls->count == calls->throw_at)
        throw std::runtime_error("comparison");
      return a.pri < b.pri;
    }
  };

  // The orders of more items than these do not throw: their throws would
  // take most of the time
  constexpr size_t Most_Thrown = 5;

  // The priorities and the identities of the entries 1 to n of an array
  struct Contents
  {
    int pri[Most_Sifted + 1] = {};
    int id[Most_Sifted + 1] = {};

    template <class X> Contents(const X *a, const size_t n)
    {
      for (size_t k = 1; k <= n; ++k)
        {
          pri[k] = a[k].pri;
          id[k] = a[k].id;
        }
    }

    bool operator==(const Contents &) const = default;
  };

  // Whether the identities of the n items from a are 1 to n, each once
  template <class X> bool each_once(const X *a, const size_t n)
  {
    unsigned seen = 0;
    for (size_t k = 0; k < n; ++k)
      seen |= 1u << a[k].id;
    return seen == (2u << n) - 2;
  }

  // Each operation on every order of up to 7 items, with each comparison
  // of those of up to 5 items throwing in turn: heapsort() and
  // faster_heapsort(), insert() of the last item in a heap of the others,
  // getMin(), update() of each entry to a first priority and to a last
  // one, and remove() of each entry, with that comparison and with one that
  // does not throw. A throw leaves the heap as it was, and a sort keeps
  // every item. The copies of each operation, which must be none, and the
  // runs of all, the throws among them
  template <class X> void expect_no_operation_to_copy(const size_t expected_runs, const size_t expected_throws)
  {
    enum { Sort, Faster_Sort, Insert, Get_Min, Update, Remove, Safe_Remove, Operations };
    const char * const name[Operations] = {"heapsort()", "faster_heapsort()", "insert()", "getMin()",
                                           "update()", "remove()", "remove() with a comparison that does not throw"};
    size_t copies[Operations] = {};
    size_t runs = 0, throws = 0;
    for (size_t n = 1; n <= Most_Sifted; ++n)
      for_each_order(n, [&] (const int *pri)
        {
          // Runs run(at) with its comparison throwing at its call at, from
          // 1 while it throws, and at last with none (at 0 for the orders
          // of more items than Most_Thrown); run() says whether it threw
          const auto each_throw = [&] (auto run)
          {
            for (size_t at = n <= Most_Thrown ? 1 : 0; ; ++at)
              {
                ++runs;
                if (not run(at))
                  return;
                ++throws;
              }
          };

          for (const int which : {Sort, Faster_Sort})
            each_throw([&] (const size_t at)
              {
                X a[Most_Sifted];
                for (size_t k = 0; k < n; ++k)
                  a[k] = X(pri[k], static_cast<int>(k + 1));
                Calls calls;
                calls.throw_at = at;
                const Explicit_Throwing_Less cmp{&calls};
                Explicit::copies = 0;
                bool thrown = false;
                try
                  {
                    if (which == Sort)
                      heapsort(a, n, cmp);
                    else
                      faster_heapsort(a, n, cmp);
                  }
                catch (const std::runtime_error &)
                  {
                    thrown = true;
                  }
                copies[which] += Explicit::copies;
                EXPECT_TRUE(each_once(a, n)) << name[which] << ", " << order_of(pri, n);
                for (size_t k = 1; k < n and not thrown; ++k)
                  EXPECT_LE(a[k - 1].pri, a[k].pri) << name[which] << ", " << order_of(pri, n);
                return thrown;
              });

          // op(heap) on a heap of the first m items, after prepare(heap)
          const auto on_heap = [&] (const int which, const size_t m, auto prepare, auto op)
          {
            each_throw([&] (const size_t at)
              {
                Calls calls;
                ArrayHeap<X, Explicit_Throwing_Less> heap(Most_Sifted + 1, Explicit_Throwing_Less{&calls});
                for (size_t k = 0; k < m; ++k)
                  heap.insert(X(pri[k], static_cast<int>(k + 1)));
                prepare(heap);
                const Contents before(&heap[0], m);
                calls.throw_at = at == 0 ? 0 : calls.count + at;
                Explicit::copies = 0;
                try
                  {
                    op(heap);
                  }
                catch (const std::runtime_error &)
                  {
                    copies[which] += Explicit::copies;
                    EXPECT_EQ(heap.size(), m) << name[which] << ", " << order_of(pri, n);
                    EXPECT_TRUE(Contents(&heap[0], m) == before) << name[which] << ", " << order_of(pri, n);
                    return true;
                  }
                copies[which] += Explicit::copies;
                calls.throw_at = 0;
                EXPECT_TRUE(valid_heap(&heap[0], 1, heap.size(), Explicit_Throwing_Less{&calls}))
                  << name[which] << ", " << order_of(pri, n);
                return false;
              });
          };
          const auto as_built = [] (auto &) {};

          on_heap(Insert, n - 1, as_built, [&] (auto & heap) { heap.insert(X(pri[n - 1], static_cast<int>(n))); });
          on_heap(Get_Min, n, as_built, [&] (auto & heap) { EXPECT_EQ(heap.getMin().pri, 0); });
          for (size_t e = 1; e <= n; ++e)
            {
              for (const int to : {-1, static_cast<int>(n)})
                on_heap(Update, n, [&] (auto & heap) { heap[e].pri = to; }, [&] (auto & heap) { heap.update(heap[e]); });
              on_heap(Remove, n, as_built, [&] (auto & heap) { heap.remove(heap[e]); });

              ArrayHeap<X, Explicit_Less> heap(Most_Sifted + 1);
              for (size_t k = 0; k < n; ++k)
                heap.insert(X(pri[k], static_cast<int>(k + 1)));
              Explicit::copies = 0;
              heap.remove(heap[e]);
              copies[Safe_Remove] += Explicit::copies;
              ++runs;
              EXPECT_TRUE(valid_heap(&heap[0], 1, heap.size(), Explicit_Less())) << order_of(pri, n);
            }
        });
    for (int which = 0; which < Operations; ++which)
      EXPECT_EQ(copies[which], 0u) << name[which];
    EXPECT_EQ(runs, expected_runs);
    EXPECT_EQ(throws, expected_throws);
  }
}

TEST(ArrayHeapThrowingCompare, NoOperationCopiesAnItemWhoseMoveConstructorIsExplicit)
{
  {
    SCOPED_TRACE("an item that moves a hole");
    expect_no_operation_to_copy<Explicit>(1691014, 31778);
  }
  {
    SCOPED_TRACE("an item that is exchanged");
    expect_no_operation_to_copy<Explicit_Owner>(1691014, 31778);
  }
}

// An item whose move constructor is explicit and that has no copy
// constructor: the std::swap() of libstdc++ and that of MSVC cannot be
// instantiated with it, and with libstdc++ the heapsorts and the heap did
// not compile with it. Through a hole and by exchanges, with a comparison
// that may throw, as a comparison that does not throw leaves out the code
// that undoes a sift. getMin() cannot return such an item: a function
// that returns a variable by its name initializes its result by copy, if
// it does not build the variable in it
namespace
{
  struct Moved_Only_Directly
  {
    int pri = 0;
    int id = 0;

    Moved_Only_Directly() = default;
    Moved_Only_Directly(const int p, const int i) noexcept : pri(p), id(i) {}
    explicit Moved_Only_Directly(Moved_Only_Directly && o) noexcept : pri(o.pri), id(o.id) {}
    Moved_Only_Directly(const Moved_Only_Directly &) = delete;
    Moved_Only_Directly & operator=(Moved_Only_Directly &&) noexcept = default;
  };

  // The same, with a destructor of its own: the sifts exchange it
  struct Moved_Only_Directly_Owner : Moved_Only_Directly
  {
    Moved_Only_Directly_Owner() = default;
    Moved_Only_Directly_Owner(const int p, const int i) noexcept : Moved_Only_Directly(p, i) {}
    explicit Moved_Only_Directly_Owner(Moved_Only_Directly_Owner && o) noexcept
      : Moved_Only_Directly(static_cast<Moved_Only_Directly &&>(o)) {}
    Moved_Only_Directly_Owner & operator=(Moved_Only_Directly_Owner &&) noexcept = default;
    ~Moved_Only_Directly_Owner() {}
  };

  static_assert(arrayheap_detail::moves_a_hole<Moved_Only_Directly *>);
  static_assert(not arrayheap_detail::moves_a_hole<Moved_Only_Directly_Owner *>);
  static_assert(not std::is_convertible_v<Moved_Only_Directly &&, Moved_Only_Directly>);
  static_assert(not std::is_convertible_v<Moved_Only_Directly_Owner &&, Moved_Only_Directly_Owner>);

  // A comparison that may throw
  struct Directly_Less
  {
    bool operator()(const Moved_Only_Directly & a, const Moved_Only_Directly & b) const { return a.pri < b.pri; }
  };

  template <class X> void expect_the_heap_to_take_an_item_with_no_copy()
  {
    constexpr int n = 9;
    const int pri[n] = {5, 3, 8, 1, 9, 2, 7, 3, 6};

    X a[n], b[n];
    for (int k = 0; k < n; ++k)
      {
        a[k] = X(pri[k], k);
        b[k] = X(pri[k], k);
      }
    heapsort(a, n, Directly_Less());
    faster_heapsort(b, n, Directly_Less());
    for (int k = 1; k < n; ++k)
      {
        EXPECT_LE(a[k - 1].pri, a[k].pri);
        EXPECT_LE(b[k - 1].pri, b[k].pri);
      }

    ArrayHeap<X, Directly_Less> heap(n);
    for (int k = 0; k < n; ++k)
      heap.insert(X(pri[k], k));
    heap[4].pri = 0;
    heap.update(heap[4]); // up to the root
    heap[1].pri = 10;
    heap.update(heap[1]); // down to a leaf
    heap.remove(heap[3]);
    ASSERT_EQ(heap.size(), size_t(n - 1));
    ASSERT_TRUE(valid_heap(&heap[0], 1, heap.size(), Directly_Less()));
    for (int last = -1; not heap.is_empty(); )
      {
        EXPECT_LE(last, heap.top().pri);
        last = heap.top().pri;
        heap.remove(heap.top());
      }
  }
}

TEST(ArrayHeap, AnItemWhoseMoveConstructorIsExplicitNeedsNoCopyConstructor)
{
  {
    SCOPED_TRACE("an item that moves a hole");
    expect_the_heap_to_take_an_item_with_no_copy<Moved_Only_Directly>();
  }
  {
    SCOPED_TRACE("an item that is exchanged");
    expect_the_heap_to_take_an_item_with_no_copy<Moved_Only_Directly_Owner>();
  }
}

// The items that the exchanges of the heap move, with a direct
// initialization, and those that they leave to std::swap(): an explicit
// move constructor that does not throw, with a copy constructor that may
// throw or with none, and no other. With a copy constructor that does not
// throw either, std::swap() copies the item with libstdc++, as nothing
// tells which constructor a copy initialization takes when neither throws
namespace
{
  struct Explicit_With_Safe_Copy
  {
    int pri = 0;

    Explicit_With_Safe_Copy() = default;
    explicit Explicit_With_Safe_Copy(Explicit_With_Safe_Copy && o) noexcept : pri(o.pri) {}
    Explicit_With_Safe_Copy(const Explicit_With_Safe_Copy & o) noexcept : pri(o.pri) {}
    Explicit_With_Safe_Copy & operator=(Explicit_With_Safe_Copy &&) noexcept = default;
    Explicit_With_Safe_Copy & operator=(const Explicit_With_Safe_Copy &) = default;
  };

  struct Explicit_That_May_Throw
  {
    int pri = 0;

    Explicit_That_May_Throw() = default;
    explicit Explicit_That_May_Throw(Explicit_That_May_Throw && o) : pri(o.pri) {}
    Explicit_That_May_Throw(const Explicit_That_May_Throw & o) noexcept : pri(o.pri) {}
    Explicit_That_May_Throw & operator=(Explicit_That_May_Throw &&) noexcept = default;
    Explicit_That_May_Throw & operator=(const Explicit_That_May_Throw &) = default;
  };

  static_assert(arrayheap_detail::moves_only_directly<Explicit>);
  static_assert(arrayheap_detail::moves_only_directly<Explicit_Owner>);
  static_assert(arrayheap_detail::moves_only_directly<Moved_Only_Directly>);
  static_assert(arrayheap_detail::moves_only_directly<Moved_Only_Directly_Owner>);
  static_assert(not arrayheap_detail::moves_only_directly<Explicit_With_Safe_Copy>);
  static_assert(not arrayheap_detail::moves_only_directly<Explicit_That_May_Throw>);
  static_assert(not arrayheap_detail::moves_only_directly<Item>);
  static_assert(not arrayheap_detail::moves_only_directly<Wary>);
  static_assert(not arrayheap_detail::moves_only_directly<Kept>);
  static_assert(not arrayheap_detail::moves_only_directly<int>);
  static_assert(not arrayheap_detail::moves_only_directly<std::string>);
  static_assert(not arrayheap_detail::moves_only_directly<std::pair<long, long>>);

  // The exchange of the items says whether it may throw as std::swap()
  // does, also when it exchanges them by their moves: it may if the move
  // assignment may
  struct Explicit_That_May_Throw_On_Assignment
  {
    int pri = 0;

    Explicit_That_May_Throw_On_Assignment() = default;
    explicit Explicit_That_May_Throw_On_Assignment(Explicit_That_May_Throw_On_Assignment && o) noexcept : pri(o.pri) {}
    Explicit_That_May_Throw_On_Assignment(const Explicit_That_May_Throw_On_Assignment & o) : pri(o.pri) {}
    Explicit_That_May_Throw_On_Assignment & operator=(Explicit_That_May_Throw_On_Assignment && o)
    {
      pri = o.pri;
      return *this;
    }
  };

  template <class X>
  inline constexpr bool exchanged_with_no_throw =
    noexcept(arrayheap_detail::swap_items(std::declval<X &>(), std::declval<X &>()));

  static_assert(arrayheap_detail::moves_only_directly<Explicit_That_May_Throw_On_Assignment>);
  static_assert(not exchanged_with_no_throw<Explicit_That_May_Throw_On_Assignment>);
  static_assert(exchanged_with_no_throw<Explicit>);
  static_assert(exchanged_with_no_throw<Moved_Only_Directly>);
  static_assert(exchanged_with_no_throw<int>);
  static_assert(exchanged_with_no_throw<Item>);
  static_assert(not exchanged_with_no_throw<Wary>);
}
