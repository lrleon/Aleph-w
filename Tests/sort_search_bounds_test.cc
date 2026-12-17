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

/** @file sort_search_bounds_test.cc
 *  @brief The searches of tpl_sort_utils.H read no item past the last one.
 *
 *  bsearch(), bsearch_dup(), binary_search_dup() and binindex_dup() of a
 *  container take from binary_search() the position of the key, or the
 *  one where it would go, and read the item there. When the key goes after
 *  every item, that position is size(), one past the last item, and they
 *  read there; in an empty container they read the first item, which does
 *  not exist. With an Array, a build with assertions aborted; without
 *  them, the result depended on what lay past the last item.
 *
 *  Classes, all of them crossed:
 *  - search: the nine that read the item at that position: bsearch() of a
 *    container, of a const container and of a container of pointers;
 *    bsearch_dup() of the same three; binary_search_dup(); and
 *    binindex_dup() of items and of pointers;
 *  - size: every size from 0 to 7;
 *  - items: every sorted sequence of that size over 0, 2, ..., 2(n - 1),
 *    which gives every way of repeating them;
 *  - key: every integer from -1 to 2n: before every item, equal to each
 *    one, between two of them, and after every item;
 *  - order: increasing with the default comparison, and decreasing with a
 *    comparison that inverts it;
 *  - container: a sequence that counts each read outside its items and
 *    gives the key there, so that such a read also changes the result; an
 *    Array, which aborts on such a read in a build with assertions; and a
 *    DynArray.
 *
 *  The oracle is a scan of every item.
 */

#include <cstddef>
#include <string>
#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

#include <tpl_array.H>
#include <tpl_dynArray.H>
#include <tpl_sort_utils.H>

using namespace Aleph;

namespace
{
  /// The largest size of the sequences, all of which the tests go through.
  constexpr size_t Max_Size = 7;

  /// The count of searches that the tests check.
  constexpr size_t Num_Searches = 9;

  /// The names of the searches, in the order of their failures.
  const char *const Search_Names[Num_Searches] = {
    "bsearch(C<T> &)",       "bsearch(const C<T> &)",       "bsearch(const C<T *> &)",
    "bsearch_dup(C<T> &)",   "bsearch_dup(const C<T> &)",   "bsearch_dup(const C<T *> &)",
    "binary_search_dup()",   "binindex_dup(const C<T> &)",  "binindex_dup(const C<T *> &)"};

  /// A sorted sequence of items that counts each read outside them. Such a
  /// read gives `past`, the key of the search, so that it also changes the
  /// result.
  template <typename T>
  class Checked_Seq
  {
    Array<T> items;
    mutable T past = T();
    mutable size_t outside = 0;

  public:
    /// A sequence with the items of `a`.
    explicit Checked_Seq(const Array<T> &a) : items(a) {}

    /// The count of items.
    [[nodiscard]] size_t size() const noexcept { return items.size(); }

    /// The count of reads outside the items since the last set_past().
    [[nodiscard]] size_t reads_outside() const noexcept { return outside; }

    /// Makes a read outside the items give `x`, and counts from 0.
    void set_past(const T &x)
    {
      past = x;
      outside = 0;
    }

    /// The address of the item at `i`.
    [[nodiscard]] const T *address(const size_t i) const { return &items(i); }

    /// The item at `i`, or `past` if `i` is not the position of an item.
    const T &operator()(const std::ptrdiff_t i) const
    {
      if (i < 0 or static_cast<size_t>(i) >= items.size())
        {
          ++outside;
          return past;
        }
      return items(static_cast<size_t>(i));
    }

    /// The item at `i`, or `past` if `i` is not the position of an item.
    T &operator()(const std::ptrdiff_t i)
    {
      return const_cast<T &>(std::as_const(*this)(i));
    }
  };

  /// A sorted sequence of pointers to items that counts each read outside
  /// them. Such a read gives a pointer to `past`, the key of the search.
  template <typename P>
  class Checked_Ptr_Seq
  {
    using T = std::remove_pointer_t<P>;

    Array<T> items;
    mutable T past = T();
    mutable size_t outside = 0;

  public:
    /// A sequence of pointers to copies of the items of `a`.
    explicit Checked_Ptr_Seq(const Array<T> &a) : items(a) {}

    /// The count of items.
    [[nodiscard]] size_t size() const noexcept { return items.size(); }

    /// The count of reads outside the items since the last set_past().
    [[nodiscard]] size_t reads_outside() const noexcept { return outside; }

    /// Makes a read outside the items give a pointer to `x`, and counts from 0.
    void set_past(const T &x)
    {
      past = x;
      outside = 0;
    }

    /// The address of the item at `i`.
    [[nodiscard]] const T *address(const size_t i) const { return &items(i); }

    /// A pointer to the item at `i`, or to `past` if `i` is not the
    /// position of an item.
    P operator()(const std::ptrdiff_t i) const
    {
      if (i < 0 or static_cast<size_t>(i) >= items.size())
        {
          ++outside;
          return &past;
        }
      return const_cast<P>(&items(static_cast<size_t>(i)));
    }
  };

  /// The failures of one search: how many, and the first one.
  struct Failures
  {
    size_t count = 0;   ///< The count of failed cases.
    std::string first;  ///< The first failed case.

    /// Counts a failed case, described by `what`.
    void add(const std::string &what)
    {
      if (count++ == 0)
        first = what;
    }
  };

  /// The case: the items in their order and the key.
  std::string describe(const Array<int> &a, const int x, const bool decreasing)
  {
    std::string s = decreasing ? "decreasing {" : "increasing {";
    for (size_t i = 0; i < a.size(); ++i)
      s += (i == 0 ? "" : ", ") + std::to_string(a(i));
    return s + "}, key " + std::to_string(x);
  }

  /// The positions of the items of `a` equivalent to `x` in the order of
  /// `cmp`, from the first one: the oracle.
  template <class Cmp>
  Array<size_t> equivalent_positions(const Array<int> &a, const int x, const Cmp &cmp)
  {
    Array<size_t> ret;
    for (size_t i = 0; i < a.size(); ++i)
      if (not cmp(a(i), x) and not cmp(x, a(i)))
        ret.append(i);
    return ret;
  }

  /// The positions of a list, whatever the integer type of its items.
  template <typename I>
  Array<size_t> as_positions(const DynList<I> &list)
  {
    Array<size_t> ret;
    list.for_each([&ret](const I i) { ret.append(static_cast<size_t>(i)); });
    return ret;
  }

  /// The addresses of a list of pointers.
  template <typename P>
  Array<const void *> as_addresses(const DynList<P> &list)
  {
    Array<const void *> ret;
    list.for_each([&ret](const P p) { ret.append(static_cast<const void *>(p)); });
    return ret;
  }

  /// The addresses of the items at `positions` of `seq`.
  template <class Seq>
  Array<const void *> addresses_at(const Seq &seq, const Array<size_t> &positions)
  {
    Array<const void *> ret;
    for (size_t i = 0; i < positions.size(); ++i)
      ret.append(static_cast<const void *>(seq.address(positions(i))));
    return ret;
  }

  /// True if `a` and `b` have the same items in the same order.
  template <typename X>
  bool same(const Array<X> &a, const Array<X> &b)
  {
    if (a.size() != b.size())
      return false;
    for (size_t i = 0; i < a.size(); ++i)
      if (a(i) != b(i))
        return false;
    return true;
  }

  /// True if `found` is what bsearch() must give: nullptr if no item is
  /// equivalent to the key, and otherwise the address of one that is.
  bool is_one_of(const void *found, const Array<const void *> &expected)
  {
    if (expected.size() == 0)
      return found == nullptr;
    for (size_t i = 0; i < expected.size(); ++i)
      if (found == expected(i))
        return true;
    return false;
  }

  /// Calls `f` with every sorted sequence of `n` items over 0, 2, ...,
  /// 2(n - 1), in increasing order.
  template <class F>
  void for_each_sorted_sequence(const size_t n, F f)
  {
    Array<int> seq;
    const int last = 2 * static_cast<int>(n) - 2;
    auto extend = [&](auto &self, const size_t count, const int least) -> void
    {
      if (count == n)
        {
          f(seq);
          return;
        }
      for (int v = least; v <= last; v += 2)
        {
          seq.append(v);
          self(self, count + 1, v);
          (void) seq.remove_last();
        }
    };
    extend(extend, 0, 0);
  }

  /// The items of `a` from the last one to the first.
  Array<int> reversed(const Array<int> &a)
  {
    Array<int> ret;
    for (size_t i = a.size(); i > 0; --i)
      ret.append(a(i - 1));
    return ret;
  }

  /// Calls `f(items, key, cmp, decreasing)` for every case of the classes:
  /// every size up to Max_Size, every sorted sequence of it, every key from
  /// -1 to 2n, in increasing and in decreasing order.
  template <class F>
  void for_each_case(F f)
  {
    const Aleph::less<int> increasing{};
    const auto decreasing = [](const int a, const int b) { return b < a; };
    for (size_t n = 0; n <= Max_Size; ++n)
      for_each_sorted_sequence(n, [&](const Array<int> &up)
        {
          const Array<int> down = reversed(up);
          for (int x = -1; x <= 2 * static_cast<int>(n); ++x)
            {
              f(up, x, increasing, false);
              f(down, x, decreasing, true);
            }
        });
  }

  /// Fails with the first case of each search that failed, and its count.
  void expect_none(const Failures (&fails)[Num_Searches])
  {
    for (size_t k = 0; k < Num_Searches; ++k)
      EXPECT_EQ(fails[k].count, 0U) << Search_Names[k] << ", first failed case: " << fails[k].first;
  }
} // namespace

// Each search reads only the items of the sequence, and gives what the
// scan of every item gives.
TEST(SortSearchBounds, TheNineSearchesReadOnlyTheItems)
{
  Failures fails[Num_Searches];
  size_t cases = 0;
  for_each_case([&](const Array<int> &a, const int x, const auto &cmp, const bool decreasing)
    {
      ++cases;
      const std::string what = describe(a, x, decreasing);
      const Array<size_t> expected = equivalent_positions(a, x, cmp);
      Checked_Seq<int> s(a);
      Checked_Ptr_Seq<int *> p(a);
      const Checked_Seq<int> &cs = s;
      const Array<const void *> in_s = addresses_at(s, expected);
      const Array<const void *> in_p = addresses_at(p, expected);

      s.set_past(x);
      if (const int *r = Aleph::bsearch(s, x, cmp); s.reads_outside() != 0 or not is_one_of(r, in_s))
        fails[0].add(what);

      s.set_past(x);
      if (const int *r = Aleph::bsearch(cs, x, cmp); s.reads_outside() != 0 or not is_one_of(r, in_s))
        fails[1].add(what);

      p.set_past(x);
      if (const int *r = Aleph::bsearch(p, x, cmp); p.reads_outside() != 0 or not is_one_of(r, in_p))
        fails[2].add(what);

      s.set_past(x);
      if (const auto r = Aleph::bsearch_dup(s, x, cmp);
          s.reads_outside() != 0 or not same(as_addresses(r), in_s))
        fails[3].add(what);

      s.set_past(x);
      if (const auto r = Aleph::bsearch_dup(cs, x, cmp);
          s.reads_outside() != 0 or not same(as_addresses(r), in_s))
        fails[4].add(what);

      p.set_past(x);
      if (const auto r = Aleph::bsearch_dup(p, x, cmp);
          p.reads_outside() != 0 or not same(as_addresses(r), in_p))
        fails[5].add(what);

      s.set_past(x);
      if (const auto r = Aleph::binary_search_dup(cs, x, cmp);
          s.reads_outside() != 0 or not same(as_positions(r), expected))
        fails[6].add(what);

      s.set_past(x);
      if (const auto r = Aleph::binindex_dup(cs, x, cmp);
          s.reads_outside() != 0 or not same(as_positions(r), expected))
        fails[7].add(what);

      p.set_past(x);
      if (const auto r = Aleph::binindex_dup(p, x, cmp);
          p.reads_outside() != 0 or not same(as_positions(r), expected))
        fails[8].add(what);
    });
  EXPECT_GT(cases, 0U);
  expect_none(fails);
}

// The same searches on an Array, an Array of pointers and a DynArray, which
// these functions are for: a read past the last item aborts an Array in a
// build with assertions, and is reported by the address sanitizer.
TEST(SortSearchBounds, TheSearchesOfArraysGiveTheOracle)
{
  Failures fails[Num_Searches];
  Failures dyn_fails[Num_Searches];
  for_each_case([&](const Array<int> &a, const int x, const auto &cmp, const bool decreasing)
    {
      const std::string what = describe(a, x, decreasing);
      const Array<size_t> expected = equivalent_positions(a, x, cmp);

      Array<int> arr = a;
      const Array<int> &carr = arr;
      Array<int *> ptrs;
      for (size_t i = 0; i < arr.size(); ++i)
        ptrs.append(&arr(i));
      DynArray<int> dyn;
      for (size_t i = 0; i < a.size(); ++i)
        dyn.append(a(i));
      const DynArray<int> &cdyn = dyn;

      Array<const void *> in_arr, in_dyn;
      for (size_t i = 0; i < expected.size(); ++i)
        {
          in_arr.append(&arr(expected(i)));
          in_dyn.append(&dyn(expected(i)));
        }

      if (not is_one_of(Aleph::bsearch(arr, x, cmp), in_arr))
        fails[0].add(what);
      if (not is_one_of(Aleph::bsearch(carr, x, cmp), in_arr))
        fails[1].add(what);
      if (not is_one_of(Aleph::bsearch(ptrs, x, cmp), in_arr))
        fails[2].add(what);
      if (not same(as_addresses(Aleph::bsearch_dup(arr, x, cmp)), in_arr))
        fails[3].add(what);
      if (not same(as_addresses(Aleph::bsearch_dup(carr, x, cmp)), in_arr))
        fails[4].add(what);
      if (not same(as_addresses(Aleph::bsearch_dup(ptrs, x, cmp)), in_arr))
        fails[5].add(what);
      if (not same(as_positions(Aleph::binary_search_dup(carr, x, cmp)), expected))
        fails[6].add(what);
      if (not same(as_positions(Aleph::binindex_dup(carr, x, cmp)), expected))
        fails[7].add(what);
      if (not same(as_positions(Aleph::binindex_dup(ptrs, x, cmp)), expected))
        fails[8].add(what);

      if (not is_one_of(Aleph::bsearch(dyn, x, cmp), in_dyn))
        dyn_fails[0].add(what);
      if (not is_one_of(Aleph::bsearch(cdyn, x, cmp), in_dyn))
        dyn_fails[1].add(what);
      if (not same(as_addresses(Aleph::bsearch_dup(dyn, x, cmp)), in_dyn))
        dyn_fails[3].add(what);
      if (not same(as_addresses(Aleph::bsearch_dup(cdyn, x, cmp)), in_dyn))
        dyn_fails[4].add(what);
      if (not same(as_positions(Aleph::binary_search_dup(cdyn, x, cmp)), expected))
        dyn_fails[6].add(what);
      if (not same(as_positions(Aleph::binindex_dup(cdyn, x, cmp)), expected))
        dyn_fails[7].add(what);
    });
  expect_none(fails);
  expect_none(dyn_fails);
}
