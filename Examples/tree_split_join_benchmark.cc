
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
 * @file tree_split_join_benchmark.cc
 * @brief Splits, joins and searches by position, against the standard library
 *
 * A balanced tree can be cut by a key, or joined with another one whose keys
 * are all greater, by touching only the nodes of one path: O(log n). A tree
 * whose nodes have counters also finds the i-th key, and the position of a
 * key, in O(log n).
 *
 * `std::set` has none of these operations. This program compares with the best
 * that can be done with it:
 *
 * | Operation    | Aleph-w          | std::set                               |
 * |--------------|------------------|----------------------------------------|
 * | split        | split_key()      | extract() and insert(), node by node   |
 * | join         | join_exclusive() | the same, or merge()                   |
 * | i-th key     | select()         | std::next() from begin()               |
 * | position     | position()       | std::distance() from begin()           |
 *
 * No node is copied or allocated in any of them. With libstdc++ there is one
 * more rival, the tree of its policy-based data structures
 * (`__gnu_pbds::tree`), which does have the four operations, although its
 * split counts again the nodes of one of the parts.
 *
 * Usage: tree_split_join_benchmark [-n keys] [-r rounds]
 *
 * The program checks each result, and ends with 1 if one is wrong.
 *
 * @ingroup Examples
 */

#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include <utility>

#include <ah-errors.H>
#include <htlist.H>
#include <tpl_array.H>
#include <ahSort.H>
#include <tpl_avlRk.H>
#include <tpl_rand_tree.H>
#include <tpl_rbRk.H>
#include <tpl_treapRk.H>

#if defined(__GLIBCXX__) && __has_include(<ext/pb_ds/assoc_container.hpp>)
# define HAS_PB_DS 1
# include <ext/pb_ds/assoc_container.hpp>
# include <ext/pb_ds/tree_policy.hpp>
#endif

using namespace std;
using namespace Aleph;

namespace
{
  bool all_right = true;

  void check(const bool condition, const string & what)
  {
    if (condition)
      return;
    all_right = false;
    cout << "WRONG: " << what << '\n';
  }

  /// Microseconds that `op()` takes.
  template <class Op>
  double microseconds(Op && op)
  {
    const auto start = chrono::steady_clock::now();
    op();
    const auto end = chrono::steady_clock::now();
    return chrono::duration<double, micro>(end - start).count();
  }

  double median(Array<double> times)
  {
    in_place_sort(times);
    return times(times.size() / 2);
  }

  // Each rival has the same operations: build(), split(), join(), select() and
  // position(). split() leaves the keys less than `key`, which is not in the
  // set, and join() brings the others back.

  template <class Tree>
  class Aleph_Rival
  {
    using Node = typename Tree::Node;

    Tree tree, greater_ones;

  public:
    void build(const Array<int> & keys)
    {
      for (size_t i = 0; i < keys.size(); ++i)
        (void) tree.insert(new Node(keys(i)));
    }

    Aleph_Rival() = default;
    Aleph_Rival(const Aleph_Rival &) = delete;
    Aleph_Rival & operator=(const Aleph_Rival &) = delete;

    ~Aleph_Rival()
    {
      destroyRec(tree.getRoot());
      destroyRec(greater_ones.getRoot());
    }

    void split(const int key)
    {
      Tree less_ones;
      (void) tree.split_key(key, less_ones, greater_ones);
      tree.swap(less_ones);
    }

    void join() { tree.join_exclusive(greater_ones); }

    [[nodiscard]] size_t size() { return COUNT(tree.getRoot()); }

    [[nodiscard]] int select(const size_t i) { return KEY(tree.select(i)); }

    [[nodiscard]] size_t position(const int key)
    {
      return static_cast<size_t>(tree.position(key).first);
    }
  };

  template <bool With_Merge>
  class Std_Set_Rival
  {
    set<int> s, greater_ones;

  public:
    void build(const Array<int> & keys)
    {
      for (size_t i = 0; i < keys.size(); ++i)
        s.insert(keys(i));
    }

    // Each node goes to the end, and the hint saves the search of its place
    static void move_nodes(set<int> & from, set<int>::iterator it, set<int> & to)
    {
      while (it != from.end())
        to.insert(to.end(), from.extract(it++));
    }

    void split(const int key) { move_nodes(s, s.lower_bound(key), greater_ones); }

    void join()
    {
      if constexpr (With_Merge)
        s.merge(greater_ones);
      else
        move_nodes(greater_ones, greater_ones.begin(), s);
    }

    [[nodiscard]] size_t size() { return s.size(); }

    [[nodiscard]] int select(const size_t i)
    {
      return *next(s.begin(), static_cast<ptrdiff_t>(i));
    }

    [[nodiscard]] size_t position(const int key)
    {
      return static_cast<size_t>(distance(s.begin(), s.find(key)));
    }
  };

#ifdef HAS_PB_DS
  class Pb_Ds_Rival
  {
    using Tree = __gnu_pbds::tree<int, __gnu_pbds::null_type, std::less<int>,
                                  __gnu_pbds::rb_tree_tag,
                                  __gnu_pbds::tree_order_statistics_node_update>;
    Tree tree, greater_ones;

  public:
    void build(const Array<int> & keys)
    {
      for (size_t i = 0; i < keys.size(); ++i)
        tree.insert(keys(i));
    }

    void split(const int key) { tree.split(key, greater_ones); }

    void join() { tree.join(greater_ones); }

    [[nodiscard]] size_t size() { return tree.size(); }

    [[nodiscard]] int select(const size_t i) { return *tree.find_by_order(i); }

    [[nodiscard]] size_t position(const int key) { return tree.order_of_key(key); }
  };
#endif

  struct Workload
  {
    Array<int> keys;       // 0, 2, 4, ..., in random order
    Array<int> cuts;       // odd keys, one per round
    Array<size_t> places;  // the positions to search
  };

  Workload make_workload(const size_t n, const size_t rounds)
  {
    Workload w;
    mt19937 generator(42);

    for (size_t i = 0; i < n; ++i)
      w.keys.append(2 * static_cast<int>(i));
    for (size_t i = n - 1; i > 0; --i)
      swap(w.keys(i), w.keys(generator() % (i + 1)));

    for (size_t i = 0; i < rounds; ++i)  // between a quarter and three quarters
      w.cuts.append(2 * static_cast<int>(n / 4 + generator() % (n / 2)) + 1);

    for (size_t i = 0; i < 1000; ++i)
      w.places.append(generator() % n);

    return w;
  }

  void put(const double value)
  {
    cout << setw(14) << fixed << setprecision(value < 10 ? 3 : 1) << value;
  }

  // The i-th key is 2i, so each answer is known
  template <class Rival>
  void run(const string & name, const Workload & w, const bool linear_search)
  {
    const size_t n = w.keys.size();
    Rival rival;
    rival.build(w.keys);

    Array<double> splits, joins;
    for (size_t i = 0; i < w.cuts.size(); ++i)
      {
        const int cut = w.cuts(i);
        splits.append(microseconds([&] { rival.split(cut); }));
        check(rival.size() == static_cast<size_t>(cut + 1) / 2, name + " split");
        joins.append(microseconds([&] { rival.join(); }));
        check(rival.size() == n, name + " join");
      }

    // The linear ones are too slow for all the searches
    const size_t searches = linear_search ? 20 : w.places.size();
    size_t wrong = 0;
    const double select_time = microseconds([&] {
      for (size_t i = 0; i < searches; ++i)
        wrong += rival.select(w.places(i)) != 2 * static_cast<int>(w.places(i));
    });
    const double position_time = microseconds([&] {
      for (size_t i = 0; i < searches; ++i)
        wrong += rival.position(2 * static_cast<int>(w.places(i))) != w.places(i);
    });
    check(wrong == 0, name + " select or position");

    cout << left << setw(26) << name << right;
    put(median(splits));
    put(median(joins));
    put(select_time / static_cast<double>(searches));
    put(position_time / static_cast<double>(searches));
    cout << '\n';
  }
}

int main(int argc, char * argv[])
{
  size_t n = 1000000, rounds = 11;

  for (int i = 1; i + 1 < argc; i += 2)
    {
      const string option = argv[i];
      const size_t value = strtoull(argv[i + 1], nullptr, 10);
      if (option == "-n")
        n = value;
      else if (option == "-r")
        rounds = value;
    }

  if (argc % 2 == 0 or n < 4 or n > 500000000 or rounds == 0)
    {
      cout << "Usage: " << argv[0] << " [-n keys, from 4 to 500000000] [-r rounds]\n";
      return 1;
    }

  const Workload w = make_workload(n, rounds);

  cout << n << " keys. Microseconds per operation; the median of " << rounds
       << " for split and join\n\n"
       << left << setw(26) << "" << right << setw(14) << "split" << setw(14) << "join"
       << setw(14) << "i-th key" << setw(14) << "position" << '\n';

  run<Aleph_Rival<Avl_Tree_Rk<int>>>("Avl_Tree_Rk", w, false);
  run<Aleph_Rival<Rb_Tree_Rk<int>>>("Rb_Tree_Rk", w, false);
  run<Aleph_Rival<Treap_Rk<int>>>("Treap_Rk", w, false);
  run<Aleph_Rival<Rand_Tree<int>>>("Rand_Tree", w, false);
#ifdef HAS_PB_DS
  run<Pb_Ds_Rival>("__gnu_pbds::tree", w, false);
#endif
  run<Std_Set_Rival<false>>("std::set, node by node", w, true);
  run<Std_Set_Rival<true>>("std::set, merge()", w, true);

  return all_right ? 0 : 1;
}
