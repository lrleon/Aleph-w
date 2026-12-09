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

/** @file strict_aliasing_test.cc
 *  @brief Tests of DynList built under the rules of strict aliasing.
 *
 *  Until 7.10.1 Aleph-w turned strict aliasing off (`-fno-strict-aliasing`)
 *  and passed the option to whoever linked it through its CMake. It no
 *  longer does, and an optimized build follows the rules. With GCC and
 *  Clang, so does this file in every build type, also in those that do not
 *  optimize: Tests/CMakeLists.txt builds it with `-O2 -fstrict-aliasing`.
 *
 *  `DynList` writes the links of its nodes as `Slinknc *`. Its `empty()`,
 *  which the destructor calls, read them as `Snodenc<T> *`, through
 *  `Snodenc::get_next()`. GCC 11 and 13 to 16 at `-O2` then miscompiled the
 *  walk of a list filled and dropped in one function, and the program
 *  crashed.
 *
 *  Each case fills a list and drops its nodes in one function that is not
 *  inlined, where the optimizer sees both the writes of the links and
 *  their reads. The dimensions, and the classes that cover each one:
 *
 *  - How the links were written last: by `insert()`, by `append()`, by
 *    every sequence of both up to 7 items, by joining two lists with
 *    `append(DynList &&)` or `insert(DynList &&)`, by `remove_first()`, by
 *    `reverse()`, and by filling again a list that `empty()` emptied.
 *  - What drops the nodes: the destructor, `empty()`, `clear()`, the copy
 *    assignment, which empties the list first, and the move assignment,
 *    which hands the nodes to a temporary that the destructor drops.
 *  - Size: every one from 0 to 7, which covers the empty list, one node
 *    (where the loop of `empty()` does not run) and several; and 1000.
 *  - Item: `long`, trivially destroyed, and a class that counts its live
 *    instances, so that every node is seen destroyed once.
 *
 *  Each cell of item × fill × drop is a test of its own, named after it:
 *  `<item>_<drop>/StrictAliasingDynList/<fill>.FillAndDrop`.
 */
# include <string>
# include <type_traits>
# include <utility>

# include <gtest/gtest.h>

# include <htlist.H>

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
  /// An item that counts its live instances.
  struct Counted
  {
    static inline long live = 0; ///< The instances alive now

    long value = 0; ///< The value of the item

    /// Build an item worth `v`.
    explicit Counted(const long v) noexcept : value(v) { ++live; }

    /// Copy an item.
    Counted(const Counted & other) noexcept : value(other.value) { ++live; }

    /// Assign an item.
    Counted & operator = (const Counted & other) noexcept = default;

    /// Destroy an item.
    ~Counted() { --live; }
  };

  /// How the links of the list are written last.
  enum class Fill
  {
    Insert,        ///< `insert()` of each item
    Append,        ///< `append()` of each item
    Mixed,         ///< `insert()` or `append()`, as the bits of a mask say
    Appended_List, ///< two halves joined by `append(DynList &&)`
    Inserted_List, ///< two halves joined by `insert(DynList &&)`
    Removed_First, ///< two items more, taken out by `remove_first()`
    Reversed,      ///< `append()` of each item, then `reverse()`
    Refilled       ///< filled, emptied by `empty()` and filled again
  };

  /// How the nodes of the list are dropped.
  enum class Drop
  {
    Destructor,  ///< the end of the scope of the list
    Empty,       ///< `empty()`
    Clear,       ///< `clear()`
    Assign_Copy, ///< the copy assignment of an empty list
    Assign_Move  ///< the move assignment of an empty list
  };

  /// What a case saw of its list.
  struct Seen
  {
    size_t size = 0;     ///< The size before the nodes were dropped
    bool emptied = true; ///< Whether the list was empty after that
  };

  /// Put `n` items from `first` on into `list`, all by `insert()` or all by
  /// `append()`, as `how` says; with `Fill::Mixed`, the k-th one by
  /// `insert()` when the bit `k % 64` of `inserts` is set, else by
  /// `append()`. Always inlined, so that the writes of the links are seen
  /// where the list is dropped.
  template <Fill how, typename Item>
  ALEPH_TEST_ALWAYS_INLINE void put(DynList<Item> & list, const long first,
                                    const size_t n,
                                    const unsigned long long inserts = 0)
  {
    for (size_t k = 0; k < n; ++k)
      if (how == Fill::Insert
          or (how == Fill::Mixed and ((inserts >> (k % 64)) & 1)))
        list.insert(Item(first + static_cast<long>(k)));
      else
        list.append(Item(first + static_cast<long>(k)));
  }

  /// Fill a list with `n` items from `first` on, as `fill` says, and drop
  /// its nodes as `drop` says, in this same function.
  /// @param[in] mask the items put by `insert()`, for `Fill::Mixed` and
  ///            `Fill::Refilled` (see `put()`)
  template <typename Item, Fill fill, Drop drop>
  ALEPH_TEST_NOINLINE Seen fill_and_drop(const long first, const size_t n,
                                         const unsigned long long mask)
  {
    DynList<Item> list;
    if constexpr (fill == Fill::Insert)
      put<Fill::Insert>(list, first, n);
    else if constexpr (fill == Fill::Append)
      put<Fill::Append>(list, first, n);
    else if constexpr (fill == Fill::Mixed)
      put<Fill::Mixed>(list, first, n, mask);
    else if constexpr (fill == Fill::Appended_List or fill == Fill::Inserted_List)
      {
        DynList<Item> other;
        put<Fill::Append>(list, first, n / 2);
        put<Fill::Append>(other, first + static_cast<long>(n / 2), n - n / 2);
        if constexpr (fill == Fill::Appended_List)
          list.append(std::move(other));
        else
          list.insert(std::move(other));
      }
    else if constexpr (fill == Fill::Removed_First)
      {
        put<Fill::Append>(list, first, n + 2);
        list.remove_first();
        list.remove_first();
      }
    else if constexpr (fill == Fill::Reversed)
      {
        put<Fill::Append>(list, first, n);
        list.reverse();
      }
    else
      {
        put<Fill::Mixed>(list, first, n, mask);
        list.empty();
        put<Fill::Mixed>(list, first, n, ~mask);
      }

    Seen seen;
    seen.size = list.size();
    if constexpr (drop == Drop::Empty)
      list.empty();
    else if constexpr (drop == Drop::Clear)
      list.clear();
    else if constexpr (drop == Drop::Assign_Copy)
      {
        const DynList<Item> none;
        list = none;
      }
    else if constexpr (drop == Drop::Assign_Move)
      list = DynList<Item>();
    if constexpr (drop != Drop::Destructor)
      seen.emptied = list.is_empty() and list.size() == 0;
    return seen; // with Drop::Destructor, the nodes are dropped here
  }

  /// A cell of the matrix: the item, how the list is filled and how its
  /// nodes are dropped.
  template <typename I, Fill f, Drop d>
  struct Case
  {
    using Item = I;                     ///< The type of the items
    static constexpr Fill fill = f;     ///< How the list is filled
    static constexpr Drop drop = d;     ///< How its nodes are dropped
  };

  /// Every way of filling, with one item and one way of dropping: a row of
  /// cells. Each row is a list of types of its own: with the 80 cells in one
  /// list, GCC 13 to 16 with UBSan at -O2 kept taking memory and crashed in
  /// their inliner (GCC 14 went past 12 GB); in rows of 8, the file takes
  /// half a gigabyte.
  template <typename Item, Drop d>
  using Row = ::testing::Types<Case<Item, Fill::Insert, d>,
                               Case<Item, Fill::Append, d>,
                               Case<Item, Fill::Mixed, d>,
                               Case<Item, Fill::Appended_List, d>,
                               Case<Item, Fill::Inserted_List, d>,
                               Case<Item, Fill::Removed_First, d>,
                               Case<Item, Fill::Reversed, d>,
                               Case<Item, Fill::Refilled, d>>;

  /// The name of a cell in its row: its fill.
  struct Fill_Name
  {
    /// The name of the cell `C`.
    template <typename C>
    static std::string GetName(int)
    {
      static constexpr const char * fills[] = {
        "Insert", "Append", "Mixed", "Appended_List", "Inserted_List",
        "Removed_First", "Reversed", "Refilled"
      };
      return fills[static_cast<int>(C::fill)];
    }
  };

  /// The tests of one cell.
  template <typename C>
  class StrictAliasingDynList : public ::testing::Test
  {
  };
} // namespace

TYPED_TEST_SUITE_P(StrictAliasingDynList);

// fill_and_drop() 2000 times with sizes from 0 to 7, each one with every
// mask of its size (2^7 = 128 < 2000 / 8), and once with 1000 items: the
// sizes add up, every list is left empty and no item is left alive
TYPED_TEST_P(StrictAliasingDynList, FillAndDrop)
{
  using Item = typename TypeParam::Item;
  constexpr Fill fill = TypeParam::fill;
  constexpr Drop drop = TypeParam::drop;

  const long live_before = Counted::live;
  size_t total = 0;
  size_t expected = 0;
  size_t not_emptied = 0;
  for (long i = 0; i < 2000; ++i)
    {
      const auto n = static_cast<size_t>(i % 8);
      const auto mask = static_cast<unsigned long long>(i / 8);
      const Seen seen = fill_and_drop<Item, fill, drop>(i, n, mask);
      total += seen.size;
      expected += n;
      not_emptied += seen.emptied ? 0 : 1;
    }
  const Seen seen = fill_and_drop<Item, fill, drop>(-1, 1000, 0x5555555555555555ULL);
  total += seen.size;
  expected += 1000;
  not_emptied += seen.emptied ? 0 : 1;

  EXPECT_EQ(total, expected);
  EXPECT_EQ(not_emptied, 0u);
  if constexpr (std::is_same_v<Item, Counted>)
    EXPECT_EQ(Counted::live, live_before);
}

REGISTER_TYPED_TEST_SUITE_P(StrictAliasingDynList, FillAndDrop);

// The rows of the matrix, named after their item and their way of dropping:
// the test of a cell is <item>_<drop>/StrictAliasingDynList/<fill>
# define ALEPH_ROW(item, drop)                                          \
  using Row_##item##_##drop = Row<item, Drop::drop>;                   \
  INSTANTIATE_TYPED_TEST_SUITE_P(item##_##drop, StrictAliasingDynList,  \
                                 Row_##item##_##drop, Fill_Name)

ALEPH_ROW(long, Destructor);
ALEPH_ROW(long, Empty);
ALEPH_ROW(long, Clear);
ALEPH_ROW(long, Assign_Copy);
ALEPH_ROW(long, Assign_Move);
ALEPH_ROW(Counted, Destructor);
ALEPH_ROW(Counted, Empty);
ALEPH_ROW(Counted, Clear);
ALEPH_ROW(Counted, Assign_Copy);
ALEPH_ROW(Counted, Assign_Move);

# undef ALEPH_ROW
