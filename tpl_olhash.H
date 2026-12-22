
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


/** @file tpl_olhash.H
 *  @brief Open addressing hash table with linear probing.
 *
 *  This file implements an open-addressed hash table using linear probing
 *  for collision resolution. Linear probing offers excellent cache
 *  performance due to sequential memory access patterns.
 *
 *  ## Linear Probing Strategy
 *
 *  When a collision occurs at position h(k), the probe sequence is:
 *  ```
 *  h(k, i) = (h(k) + i) mod m
 *  ```
 *  Simply checking the next slot until an empty one is found.
 *
 *  ## Key Features
 *
 *  - Excellent cache locality (sequential access)
 *  - Simple implementation
 *  - Automatic resizing based on load factor
 *  - Supports deletion with tombstones
 *
 *  ## Complexity
 *
 *  | Operation | Average | Worst Case |
 *  |-----------|---------|------------|
 *  | insert | O(1) | O(n) |
 *  | search | O(1) | O(n) |
 *  | remove | O(1) | O(n) |
 *
 *  ## Primary Clustering
 *
 *  Linear probing suffers from primary clustering: consecutive occupied
 *  slots form clusters that grow over time. Keep load factor < 0.5 to
 *  minimize this effect.
 *
 *  ## Usage Example
 *
 *  ```cpp
 *  OLhashTable<int> table;
 *
 *  table.insert(42);
 *  table.insert(17);
 *
 *  if (table.search(42) != nullptr)
 *    std::cout << "Found 42\n";
 *
 *  table.remove(42);
 *  ```
 *
 *  ## When to Use
 *
 *  - Small to medium tables
 *  - Cache performance is critical
 *  - Keys are uniformly distributed
 *
 *  @see tpl_odhash.H Double hashing (less clustering)
 *  @see tpl_lhash.H Chaining (no clustering)
 *  @see hashDry.H Common open addressing utilities
 *
 *  @ingroup Hash
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_OLHASH_H
# define TPL_OLHASH_H

# include <iostream>
# include <cstddef>
# include <cstdint>
# include <primes.H>
# include <dlink.H>
# include <ahDry.H>
# include <utility>
# include <hash-dry.H>
# include <hashDry.H>
# include <hash-fct.H>
# include <ah-errors.H>
# include <ah-concepts.H>

using namespace Primes;

using namespace Aleph;

# ifdef N
# define NBACKUP N
# undef N
# endif

# ifdef M
# define MBACKUP M
# undef M
# endif

namespace Aleph
{

  /** @brief Open addressing hash table with linear probing collision resolution.

      This class implements a closed hash table (contiguous memory array)
      that resolves collisions using linear probing. When a collision occurs,
      consecutive buckets are checked sequentially until an empty slot is found.

      Linear probing has better cache locality than double hashing but may
      suffer from primary clustering. It is simpler and often faster for
      small to medium-sized tables.

      @tparam Key The type of keys stored in the table.
      @tparam Cmp Comparison functor for keys (default: Aleph::equal_to<Key>).
                  Must return true if two keys are equal.

      @par Collision Resolution Strategy:
      Linear probing from hash_fct(key) % len, incrementing by 1 until
      an empty bucket is found.

      @par Example:
      @code
      OLhashTable<std::string> table;
      table.insert("hello");
      table.insert("world");
      auto ptr = table.search("hello");
      if (ptr != nullptr)
        std::cout << "Found: " << *ptr << '\n';
      @endcode

      @par Changing the hash function:
      `set_hash_fct()` places the stored keys again with the new function,
      as `rehash()` does: on a table that is not empty it takes O(n).

      @see ODhashTable for double hashing variant.
      @see OhashCommon for shared hash table operations.
      @ingroup Hash
  */
  template <typename Key, class Cmp = Aleph::equal_to<Key>>
    requires EqualityComparator<Cmp, Key>
  class OLhashTable
    : public OhashCommon<OLhashTable<Key, Cmp>, Key>,
      public GenericTraverse<OLhashTable<Key, Cmp>>,
      public LocateFunctions<OLhashTable<Key, Cmp>, Key>,
      public FunctionalMethods<OLhashTable<Key, Cmp>, Key>,
      public EqualToMethod<OLhashTable<Key, Cmp>>,
      public StlAlephIterator<OLhashTable<Key, Cmp>>
  {
    friend class OhashCommon<OLhashTable<Key, Cmp>, Key>;

   public:

    using Key_Type = Key;

    using Item_Type = Key;

    using Hash_Fct = std::function<size_t(const Key &)>;

    using Hash_Fct_Ptr = size_t (*)(const Key &);

    enum Status
    {
      EMPTY, BUSY, DELETED
    };

    struct Bucket
    {
      Key key;
      char status = EMPTY;

      Bucket() noexcept(std::is_nothrow_default_constructible_v<Key>) : status(EMPTY) {}
      void reset() noexcept { status = EMPTY; }
    };

    [[nodiscard]] static Bucket *key_to_bucket(Key *rec) noexcept
    {
      // Note: cannot be constexpr due to reinterpret_cast
      const auto base = reinterpret_cast<std::uintptr_t>(rec);
      const auto offset = offsetof(Bucket, key);
      return reinterpret_cast<Bucket *>(base - offset);
    }

    Bucket *table = nullptr;
    size_t N = 0;

   protected:

    size_t len;
    float lower_alpha;
    float upper_alpha;
    Cmp cmp;

   private:

    Hash_Fct hash_fct;
    bool with_resize;
    size_t deleted_buckets = 0; // buckets marked as the ones of removed keys

    [[nodiscard]] bool is_valid_bucket(Bucket *bucket) const noexcept
    {
      if (table == nullptr)
        return false;

      const auto begin = reinterpret_cast<std::uintptr_t>(&table[0]);
      const auto end   = reinterpret_cast<std::uintptr_t>(&table[len]);
      const auto addr  = reinterpret_cast<std::uintptr_t>(bucket);

      if (addr < begin or addr >= end)
        return false;

      const auto offset_with_base =
        static_cast<std::ptrdiff_t>(addr - begin);

      return offset_with_base % sizeof(*bucket) == 0;
    }

   public:

    [[nodiscard]] constexpr const Cmp &get_compare() const noexcept { return cmp; }

    [[nodiscard]] constexpr Cmp &get_compare() noexcept { return cmp; }

   public:

    /// Instantiate a hash table with hash function __hash_fct and
    /// dimension len. It throws overflow_error if the bytes of that many
    /// buckets do not fit in a size_t.
    OLhashTable(const size_t l, Hash_Fct hash_f, Cmp cmp_f,
                const float l_alpha, const float u_alpha, const bool resize)
      : table(nullptr), N(0), len(hash_dry_detail::prime_table_len<Bucket>(l)),
        lower_alpha(l_alpha), upper_alpha(u_alpha), cmp(cmp_f),
        hash_fct(hash_f), with_resize(resize)
    {
      table = new Bucket[len];
    }

    OLhashTable(size_t len, Hash_Fct hash_fct, Hash_Fct, Cmp cmp,
                float lower_alpha, float upper_alpha, bool with_resize)
      : OLhashTable(len, hash_fct, cmp, lower_alpha, upper_alpha, with_resize) {}

    using Base = OhashCommon<OLhashTable<Key, Cmp>, Key>;

    using Base::contains;

    OLhashTable(size_t len = Primes::DefaultPrime,
                Hash_Fct_Ptr hash_fct = Aleph::dft_hash_ptr_fct<Key>,
                Cmp cmp = Cmp(),
                float lower_alpha = hash_default_lower_alpha,
                float upper_alpha = 0.70f,
                bool with_resize = true)
      : OLhashTable(len, Hash_Fct(hash_fct), cmp,
                    lower_alpha, upper_alpha, with_resize) {}

    OLhashTable(size_t len, Hash_Fct_Ptr hash_fct, Hash_Fct_Ptr,
                Cmp cmp, float lower_alpha, float upper_alpha, bool with_resize)
      : OLhashTable(len, Hash_Fct(hash_fct), cmp,
                    lower_alpha, upper_alpha, with_resize) {}

    /** Constructor with two hash functions for metaprogramming
        compatibility with ODhashTable type
    */
    OLhashTable(size_t len, Hash_Fct hash_fct, Hash_Fct_Ptr, Cmp cmp,
                float lower_alpha, float upper_alpha, bool with_resize)
      : OLhashTable(len, hash_fct, cmp,
                    lower_alpha, upper_alpha, with_resize) {}

    /** @brief Builds a table whose hash function is a lambda without
        captures.

        A lambda without captures converts both to `Hash_Fct` and to
        `Hash_Fct_Ptr`, so with every parameter given it fitted two
        constructors and the call was ambiguous. This one takes it as it is.

        @param[in] len Requested capacity; the next prime is used.
        @param[in] hash_fct Lambda without captures, or another object that
        converts to `Hash_Fct_Ptr`.
        @param[in] cmp Equality comparator for keys.
        @param[in] lower_alpha Load factor under which the table shrinks.
        @param[in] upper_alpha Load factor over which the table grows.
        @param[in] with_resize Whether the table resizes itself.
        @throw std::bad_alloc If there is no memory for the buckets.
    */
    template <typename H>
      requires hash_table_detail::Class_Convertible_To_Ptr<H, Hash_Fct_Ptr>
    OLhashTable(size_t len, H && hash_fct, Cmp cmp,
                float lower_alpha, float upper_alpha, bool with_resize)
      : OLhashTable(len, Hash_Fct(static_cast<Hash_Fct_Ptr>(hash_fct)), cmp,
                    lower_alpha, upper_alpha, with_resize) {}

    /** @brief Builds a table from two hash functions when one of them is a
        lambda without captures.

        It takes the same parameters as ODhashTable; the second hash
        function is not used. See the constructor above for the reason why
        a lambda without captures needs an overload of its own.

        @param[in] len Requested capacity; the next prime is used.
        @param[in] hash_fct Hash function.
        @param[in] cmp Equality comparator for keys.
        @param[in] lower_alpha Load factor under which the table shrinks.
        @param[in] upper_alpha Load factor over which the table grows.
        @param[in] with_resize Whether the table resizes itself.
        @throw std::bad_alloc If there is no memory for the buckets.
    */
    template <typename H1, typename H2>
      requires (std::is_constructible_v<Hash_Fct, H1>
                and std::is_constructible_v<Hash_Fct, H2>
                and (hash_table_detail::Class_Convertible_To_Ptr<H1, Hash_Fct_Ptr>
                     or hash_table_detail::Class_Convertible_To_Ptr<H2, Hash_Fct_Ptr>))
    OLhashTable(size_t len, H1 && hash_fct, H2 &&, Cmp cmp,
                float lower_alpha, float upper_alpha, bool with_resize)
      : OLhashTable(len, Hash_Fct(std::forward<H1>(hash_fct)), cmp,
                    lower_alpha, upper_alpha, with_resize) {}

    Special_Ctors(OLhashTable, Key);

    /// Release all occupied memory.
    ~OLhashTable()
    {
      if (table != nullptr)
        delete[] table;
    }

    /** @brief Swaps this table with `other` in constant time.

        The keys travel with everything that rules them: the hash
        function, the comparator, the load thresholds and the resizing
        policy.

        @param[in,out] other Table to swap with.
        @note A comparator that can be copied and not moved is swapped
        through its copies; if one of them throws, `std::terminate` is
        called.
    */
    void swap(OLhashTable &other) noexcept
    {
      std::swap(table, other.table);
      std::swap(N, other.N);
      std::swap(len, other.len);
      hash_dry_detail::swap_compare(cmp, other.cmp);
      std::swap(hash_fct, other.hash_fct);
      std::swap(lower_alpha, other.lower_alpha);
      std::swap(upper_alpha, other.upper_alpha);
      std::swap(with_resize, other.with_resize);
      std::swap(deleted_buckets, other.deleted_buckets);
    }

    /** @brief Copy constructor.

        The copy has the keys, the hash function, the comparator, the load
        thresholds and the resizing policy of `other`, and its capacity. A
        table whose storage was taken by a move is copied as a table of the
        default capacity.

        @param[in] other Table to copy.
        @throw std::bad_alloc If there is no memory for the buckets.
    */
    OLhashTable(const OLhashTable &other)
      : OLhashTable(other.len == 0 ? Primes::DefaultPrime : other.len,
                    other.hash_fct, other.cmp,
                    other.lower_alpha, other.upper_alpha, other.with_resize)
    {
      this->copy_from_table(other);
    }

    /** @brief Move constructor.

        Takes the buckets of `other` in constant time and without
        allocating them. The new table also gets a copy of the hash
        function, the comparator, the load thresholds and the resizing
        policy, which `other` keeps.

        @param[in,out] other Table to take the keys from. It is left empty,
        with capacity zero. It is still usable: the first insertion gives it
        a table of the default capacity.

        @note Only the hash function and the comparator are copied. If
        copying one of them throws, `std::terminate` is called. A function
        pointer and a comparator without state never throw.
    */
    OLhashTable(OLhashTable &&other) noexcept
      : table(other.table), N(other.N), len(other.len),
        lower_alpha(other.lower_alpha), upper_alpha(other.upper_alpha),
        cmp(other.cmp), hash_fct(other.hash_fct),
        with_resize(other.with_resize), deleted_buckets(other.deleted_buckets)
    {
      other.table = nullptr;
      other.N = 0;
      other.len = 0;
      other.deleted_buckets = 0;
    }

    /** @brief Copy assignment.

        Leaves this table as a copy of `other`: the same keys, hash
        function, comparator, load thresholds, resizing policy and capacity.

        @param[in] other Table to copy.
        @return A reference to this table.
        @throw std::bad_alloc If there is no memory for the copy. This table
               is left as it was.
    */
    OLhashTable &operator=(const OLhashTable &other)
    {
      if (this == &other)
        return *this;

      OLhashTable tmp(other);
      swap(tmp);

      return *this;
    }

    OLhashTable &operator=(OLhashTable &&other) noexcept
    {
      swap(other);
      return *this;
    }

    /// \overload
    /// The same record, modifiable.
    [[nodiscard]] Key * search(const Key & key) noexcept
    {
      return const_cast<Key *>(std::as_const(*this).search(key));
    }

    /// Finds the key and returns the associated record if key is
    /// find inside the table; otherwise, nullptr is returned.
    [[nodiscard]] const Key *search(const Key &key) const noexcept
    {
      if (len == 0) [[unlikely]]
        return nullptr; // the storage was taken by a move

      size_t i = hash_fct(key) % len;
      for (size_t c = 0; c < len; ++c)
        {
          // Prefetch next bucket for better cache performance
          __builtin_prefetch(&table[(i + 1 < len) ? i + 1 : 0], 0, 1);

          if (table[i].status == EMPTY) [[unlikely]]
            return nullptr;

          if (table[i].status == BUSY and cmp(table[i].key, key)) [[likely]]
            return &table[i].key;

          if (++i == len)
            i = 0;
        }

      return nullptr; // Key not found
    }

   protected:

    /// Gives `bucket`, empty or the one of a removed key, to a new key.
    Bucket *occupy(Bucket *bucket) noexcept
    {
      if (bucket->status == DELETED)
        --deleted_buckets;
      bucket->status = BUSY;
      ++N;
      return bucket;
    }

    Bucket *allocate_bucket(const Key &key) noexcept
    {
      Bucket * first_deleted = nullptr;
      size_t i = hash_fct(key) % len;

      for (size_t c = 0; c < len; ++c)
        {
          // Prefetch next bucket for better cache performance
          __builtin_prefetch(&table[(i + 1 < len) ? i + 1 : 0], 0, 1);

          auto & b = table[i];
          if (b.status == EMPTY) [[likely]]
            return occupy(first_deleted != nullptr ? first_deleted : &b);
          if (b.status == BUSY)
            {
              if (cmp(key, b.key)) [[unlikely]]
                  return nullptr;  // Duplicate
            }
          else // DELETED
            {
              if (first_deleted == nullptr)
                first_deleted = &b;
            }

          if (++i == len)
            i = 0;
        }

      if (first_deleted != nullptr) [[unlikely]]
        return occupy(first_deleted);

      return nullptr;
    }

    // Allocate a new bucket for storing key. It always returns a
    // pointer to the bucket entry into the table. If the key is
    // already inserted in the table, then second value is true,
    // otherwise, not allocation is done, and false is returned as second
    std::tuple<Bucket *, bool> hard_allocate_bucket(const Key &key) noexcept
    {
      Bucket * first_deleted = nullptr;
      size_t i = hash_fct(key) % len;

      for (size_t c = 0; c < len; ++c)
        {
          // Prefetch next bucket for better cache performance
          __builtin_prefetch(&table[(i + 1 < len) ? i + 1 : 0], 0, 1);

          auto & b = table[i];
          if (b.status == EMPTY) [[likely]]
            return {occupy(first_deleted != nullptr ? first_deleted : &b), false};
          else if (b.status == BUSY)
            {
              if (cmp(key, b.key))
                return {&b, true};  // Found existing
            }
          else // DELETED
            {
              if (first_deleted == nullptr)
                first_deleted = &b;
            }

          if (++i == len)
            i = 0;
        }

      if (first_deleted != nullptr) [[unlikely]]
        return {occupy(first_deleted), false};

      return {nullptr, false};
    }

    /// Index of previous bucket (handles wrap-around)
    [[nodiscard]] size_t prev_index(const size_t i) const noexcept
    {
      return (i == 0) ? len - 1 : i - 1;
    }

    /// Index of next bucket (handles wrap-around)
    [[nodiscard]] size_t next_index(const size_t i) const noexcept
    {
      return (i + 1 == len) ? 0 : i + 1;
    }

    /// Cleanup DELETED entries that are at the end of collision chains.
    /// If the bucket at idx has a following EMPTY bucket, it can be marked
    /// EMPTY instead of DELETED. Then propagate backwards to clean any
    /// DELETED buckets that now also end in EMPTY.
    /// This implements Knuth's optimization to avoid tombstone accumulation.
    void cleanup_deleted_chain(size_t idx) noexcept
    {
      // If next bucket is not EMPTY, we must keep this as DELETED
      if (table[next_index(idx)].status != EMPTY)
        return;

      // Next is EMPTY, so we can mark this as EMPTY
      table[idx].status = EMPTY;
      --deleted_buckets;

      // Propagate backwards: any DELETED bucket whose next is now EMPTY
      // can also become EMPTY
      size_t prev = prev_index(idx);
      size_t count = 0;
      while (table[prev].status == DELETED and count < len)
        {
          table[prev].status = EMPTY;
          --deleted_buckets;
          prev = prev_index(prev);
          ++count;
        }
    }

    /// Removes the key of `bucket`, a busy bucket of the table. The callers
    /// make sure of it: remove_ptr() checks the bucket first, and
    /// Iterator::del() passes the one of its current key.
    void deallocate_bucket(Bucket *bucket) noexcept
    {
      assert(is_valid_bucket(bucket) and bucket->status == BUSY);

      --N;
      const auto idx = static_cast<size_t>(bucket - &table[0]);
      table[idx].status = DELETED;
      ++deleted_buckets;
      cleanup_deleted_chain(idx);
    }

    /// Undoes what allocate_bucket() or hard_allocate_bucket() did when
    /// they reserved `bucket` for a key that is not to stay in it.
    ///
    /// The bucket was empty or the one of a removed key. It stays marked
    /// as removed only if a key stored after it, in the same run of
    /// buckets that are not empty, was placed by a probe sequence that
    /// went through it; otherwise it is empty again, and so are the
    /// removed keys' buckets right before it. An empty bucket is never
    /// lost: the searches that reached it stop there as before.
    void undo_allocate_bucket(Bucket *bucket, const Key &) noexcept
    {
      assert(is_valid_bucket(bucket) and bucket->status == BUSY);

      --N;
      const auto idx = static_cast<size_t>(bucket - &table[0]);
      size_t i = idx;
      for (size_t steps = 1; steps < len; ++steps)
        {
          i = next_index(i);
          const Bucket & b = table[i];
          if (b.status == EMPTY)
            break;
          if (b.status != BUSY)
            continue; // a removed key's bucket: the run goes on

          // The probe sequence of b's key started `displacement` buckets
          // before i, so it went through `bucket` if that is `steps` or more
          const size_t displacement = (i + len - hash_fct(b.key) % len) % len;
          if (displacement >= steps)
            {
              bucket->status = DELETED;
              ++deleted_buckets;
              return;
            }
        }

      bucket->status = EMPTY;
      size_t prev = prev_index(idx);
      for (size_t count = 0; table[prev].status == DELETED and count < len;
           ++count)
        {
          table[prev].status = EMPTY;
          --deleted_buckets;
          prev = prev_index(prev);
        }
    }

   public:

    /** Remove the key referenced by key. key must be a valid reference
        to the key previously inserted or retrieved in the table. If
        the key is not in the table, then a domain_error exception is
        thrown. A table that resizes itself may then shrink, as with
        remove_ptr(), so that its keys move. */
    void remove(const Key &key)
    {
      ah_domain_error_if(len == 0) << "Key not in hash table";

      size_t i = hash_fct(key) % len;
      for (size_t c = 0; c < len; ++c)
        {
          // Prefetch next bucket for better cache performance
          __builtin_prefetch(&table[(i + 1 < len) ? i + 1 : 0], 0, 1);

          // An if with [[unlikely]], and not ah_domain_error_if(): Clang does
          // not take the throw of the macro as unlikely (AH_ERROR_UNLIKELY),
          // and it would test each bucket for empty before testing it for busy
          if (table[i].status == EMPTY) [[unlikely]]
            ah_domain_error() << "Key not in hash table";

          if (table[i].status == BUSY and cmp(table[i].key, key)) [[likely]]
            {
              table[i].status = DELETED;
              ++deleted_buckets;
              --N;
              cleanup_deleted_chain(i);
              this->shrink_after_removal();
              return;
            }

          if (++i == len)
            i = 0;
        }

      ah_domain_error() << "Key not in hash table";
    }

   OHASH_COMMON(OLhashTable);

    using Stats = typename OhashCommon<OLhashTable<Key, Cmp>, Key>::Stats;

    [[nodiscard]] Stats stats() const
    {
      DynArray<size_t> lens;
      size_t num_busy = 0;
      size_t num_deleted = 0;
      size_t num_empty = 0;
      size_t max_len = std::numeric_limits<size_t>::min();
      for (size_t i = 0; i < len; ++i)
        switch (table[i].status)
          {
            case BUSY:
              {
                ++num_busy;
                const Key &key = table[i].key;
                size_t i = hash_fct(key) % len;
                size_t count = 1;

                while (true)
                  {
                    if (table[i].status == BUSY and cmp(table[i].key, key))
                      break;
                    ++count;
                    if (++i == len)
                      i = 0;
                  }

                max_len = std::max(max_len, count);
                update_stat_len(lens, count);
                break;
              }
            case EMPTY:
              ++num_empty;
            update_stat_len(lens, 0);
            break;
            case DELETED:
              ++num_deleted;
            break;
          }
      assert(num_deleted == deleted_buckets);

      float avg = 0;
      float sum = 0;
      for (size_t i = 0; i < lens.size(); ++i)
        {
          avg += lens(i) * i;
          sum += lens(i);
        }

      // A table whose storage was taken by a move has no bucket to
      // average over: its average and its variance are zero.
      if (sum > 0)
        avg /= sum;
      float var = 0;
      for (size_t i = 0; i < lens.size(); ++i)
        {
          const float s = i - avg;
          var += lens(i) * s * s;
        }
      if (sum > 0)
        var /= sum;

      Stats stats;
      stats.num_busy = num_busy;
      stats.num_deleted = num_deleted;
      stats.num_empty = num_empty;
      std::swap(lens, stats.lens);
      stats.avg = avg;
      stats.var = var;
      stats.max_len = max_len;

      return stats;
    }
  };

  template <typename Key, class Cmp = Aleph::equal_to<Key>>
  using SetOLhash = OLhashTable<Key, Cmp>;

}
# endif // TPL_OLHASH_H
