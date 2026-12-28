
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


/** @file tpl_lhash.H
 *  @brief Hash tables with collision resolution by separate chaining.
 *
 *  This file implements GenLhashTable and its two forms, LhashTable and
 *  LhashTableVtl, whose buckets have no virtual destructor or have one.
 *  The table is an array of doubly linked lists: each key lives in a
 *  bucket, linked into the list that its hash value selects. The caller
 *  allocates the buckets, and the table only links them in and out: it
 *  never copies a key or moves a bucket, so a bucket keeps its address
 *  while it is in the table, even when the table resizes.
 *
 *  ## Key Features
 *
 *  - Unique keys: `insert()` returns `nullptr` if the key is already in
 *    the table, and the bucket stays with the caller
 *  - `remove()` unlinks a bucket of the table and returns it; the caller
 *    frees it
 *  - The destructor frees the buckets left in the table, unless the table
 *    was built with `remove_all_buckets` set to false
 *  - Automatic resizing, on by default; `set_with_resize()` turns it on
 *    or off
 *
 *  ## Resizing
 *
 *  The load factor is the average number of keys per list. A table that
 *  resizes itself rebuilds its array of lists when the load factor
 *  crosses one of two thresholds, and links every bucket again:
 *
 *  - `upper_alpha` (0.9 by default): when an insertion brings the load
 *    factor to it, the table grows to about twice as many lists.
 *  - `lower_alpha` (0.25 by default): when a removal leaves the load
 *    factor below it, the table shrinks to about half as many lists,
 *    provided that its load factor stays below `upper_alpha` there. If
 *    there is no memory for the smaller array, the table keeps its
 *    capacity.
 *
 *  The constructor rounds the requested capacity up to a prime, and the
 *  table grows and shrinks to primes. `resize()` takes the capacity it is
 *  given, unless the table resizes itself and its load factor there
 *  reaches `upper_alpha`: then it takes the capacity that the table would
 *  grow to as it inserted the keys, and allocates it before a key moves.
 *  Removing through `Iterator::del()` never resizes the table. A
 *  table that does not resize itself keeps its capacity, and its lists
 *  get longer as keys come in. For linear hashing, which grows one list
 *  at a time instead of rebuilding the table, see tpl_linHash.H.
 *
 *  ## Complexity
 *
 *  | Operation | Average | Worst Case |
 *  |-----------|---------|------------|
 *  | insert | O(1) | O(n) |
 *  | search | O(1) | O(n) |
 *  | remove | O(1) | O(1) |
 *  | resize | O(n + m) | O(n^2 + m) |
 *
 *  Here n is the number of keys and m the number of lists. A resize
 *  inserts every bucket again, and each insertion looks for its key in
 *  its list: when all the keys fall in one list, that is quadratic. An
 *  insertion or a removal that resizes the table costs as much as a
 *  resize.
 *
 *  ## Usage Example
 *
 *  ```cpp
 *  using Table = LhashTable<int>;
 *  using Bucket = Table::Bucket;
 *
 *  Table table;
 *  table.insert(new Bucket(42));
 *  table.insert(new Bucket(17));
 *
 *  auto * repeated = new Bucket(17);
 *  if (table.insert(repeated) == nullptr) // 17 is already in the table
 *    delete repeated;
 *
 *  if (Bucket * found = table.search(42); found != nullptr)
 *    {
 *      std::cout << "Found: " << found->get_key() << "\n";
 *      delete table.remove(found);
 *    }
 *  ```
 *
 *  ## Comparison with Other Hash Tables
 *
 *  | Feature | LhashTable | ODhashTable | OLhashTable |
 *  |---------|------------|-------------|-------------|
 *  | Collision | Chaining | Double hash | Linear probe |
 *  | Keys move on resize | No | Yes | Yes |
 *  | Memory | Extra pointers | Compact | Compact |
 *
 *  @see tpl_linHash.H Linear hashing with chaining
 *  @see tpl_odhash.H Open addressing with double hashing
 *  @see tpl_olhash.H Open addressing with linear probing
 *  @see tpl_dynSetHash.H High-level hash set interface
 *
 *  @ingroup Hash
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_LHASH_H
# define TPL_LHASH_H

# include <cstddef>
# include <iostream>
# include <new>
# include <primes.H>
# include <dlink.H>
# include <htlist.H>
# include <tpl_dynArray.H>
# include <hashDry.H>
# include <hash-fct.H>
# include <tpl_dynArray.H>
# include <hash-dry.H>
# include <ah-errors.H>
# include <ah-concepts.H>

# ifdef N
# define NBACKUP N
# undef N
# endif

# ifdef M
# define MBACKUP M
# undef M
# endif

using namespace Primes;

using namespace Aleph;

namespace Aleph
{
  /** Generic hash table with collision resolution by separate chaining.

      The GenLhashTable type implements a generic hash table with
      collision resolution by separate chaining, where the bucket type is a
      type parameter.

      Normally, this is intended as the back-end of the LhashTable and
      LhashTableVtl types, which are fundamentally the same, except that they
      already define their bucket classes without or with a virtual destructor.

      @param Key indexing key type of the table.
      @param BucketType bucket type.
      @param Cmp key comparison class.

      @see LhashTable LhashTableVtl
      @ingroup Hash
  */
  template <typename Key, class BucketType, class Cmp>
    requires EqualityComparator<Cmp, Key>
  class GenLhashTable : public HashStats<GenLhashTable<Key, BucketType, Cmp>>
  {
    friend class HashStats<GenLhashTable<Key, BucketType, Cmp>>;

  public:
    using Bucket = BucketType;

    using Hash_Fct = std::function<size_t(const Key &)>;

    using Hash_Fct_Ptr = size_t (*)(const Key &);

    using Key_Type = Key;

    using Item_Type = Key;

  protected:
    Hash_Fct hash_fct;

  private:
    using BucketList = Dlink; // Bucket list type
    using BucketItor = typename Dnode<Key>::Iterator; // Bucket iterator
    using Node = Dnode<Key>; // Node alias

    BucketList *table;

  protected:
    size_t len; // Table size
    Cmp cmp;
    float lower_alpha;
    float upper_alpha;

  private:
    size_t N; // Number of elements in the table
    size_t busy_slots_counter; // Number of occupied entries
    bool remove_all_buckets; // free buckets in destructor
    bool with_resize;

  public:
    Cmp &get_compare() { return cmp; }

    const Cmp &get_compare() const { return cmp; }

  protected:
    GenLhashTable(const size_t table_size, Hash_Fct hash_f, Cmp cpm_fct,
                  const float lower, const float upper,
                  const bool remove_all, const bool resize)
      : hash_fct(hash_f), table(nullptr),
        len(hash_dry_detail::prime_table_len<BucketList>(table_size)), cmp(cpm_fct),
        lower_alpha(lower), upper_alpha(upper),
        N(0), busy_slots_counter(0), remove_all_buckets(remove_all),
        with_resize(resize)
    {
      table = new BucketList [len];
    }

  public:
    /** Instantiate a generic hash table.

        @param[in] hash_fct hash function.
        @param cmp key comparison functor.
        @param[in] lower_alpha lower load factor.
        @param[in] upper_alpha upper load factor.
        @param[in] table_size table size.
        @param[in] remove_all_buckets if true, then all buckets are freed when
        the destructor is invoked.
        @param with_resize if true, the table is resized when the load factor
        exceeds upper_alpha.
        @throw overflow_error if the bytes of `table_size` lists do not fit
        in a `size_t`.
        @throw bad_alloc if there is not enough memory to allocate the table.
    */
    GenLhashTable(size_t table_size = Primes::DefaultPrime,
                  Hash_Fct_Ptr hash_fct = Aleph::dft_hash_ptr_fct<Key>,
                  Cmp cmp = Cmp(),
                  float lower_alpha = hash_default_lower_alpha,
                  float upper_alpha = hash_default_upper_alpha,
                  bool remove_all_buckets = true,
                  bool with_resize = true)
      : GenLhashTable(table_size, Hash_Fct(hash_fct), cmp,
                      lower_alpha, upper_alpha, remove_all_buckets, with_resize)
    {}

    /** @brief Swaps this table with `other` in constant time.

        The buckets travel with everything that rules them: the hash
        function, the comparator, the load thresholds and the resizing
        policy.

        @param[in,out] other Table to swap with.
        @note A comparator that can be copied and not moved is swapped
        through its copies; if one of them throws, `std::terminate` is
        called.
    */
    void swap(GenLhashTable & other) noexcept
    {
      std::swap(hash_fct, other.hash_fct);
      std::swap(table, other.table);
      std::swap(len, other.len);
      hash_dry_detail::swap_compare(cmp, other.cmp);
      std::swap(lower_alpha, other.lower_alpha);
      std::swap(upper_alpha, other.upper_alpha);
      std::swap(N, other.N);
      std::swap(busy_slots_counter, other.busy_slots_counter);
      std::swap(remove_all_buckets, other.remove_all_buckets);
      std::swap(with_resize, other.with_resize);
    }

    GenLhashTable(const GenLhashTable &) = delete;

    GenLhashTable &operator=(const GenLhashTable &) = delete;

    /** @brief Takes the lists and the buckets of `other`.

        @param[in,out] other Table to take the buckets from. It is left
        empty and without lists, with capacity zero. It is still usable:
        the first insertion gives it the lists of the default capacity.

        @note Only the hash function and the comparator are copied, so
        that `other` keeps them: a table that took keys again with another
        hash function, or with another comparator, than the one that it
        was built with would not find them. If copying one of them throws,
        `std::terminate` is called. A function pointer and a comparator
        without state never throw. The copy of a hash function allocates
        when what it holds does not fit in the buffer of a
        `std::function`, as a function object with more state than a
        pointer or two: without memory for it, the program ends. The move
        assignment copies nothing but a comparator that cannot be moved.
    */
    GenLhashTable(GenLhashTable && other) noexcept
      : hash_fct(other.hash_fct),
        table(other.table),
        len(other.len),
        cmp(other.cmp),
        lower_alpha(other.lower_alpha),
        upper_alpha(other.upper_alpha),
        N(other.N),
        busy_slots_counter(other.busy_slots_counter),
        remove_all_buckets(other.remove_all_buckets),
        with_resize(other.with_resize)
    {
      other.table = nullptr;
      other.len = 0;
      other.N = 0;
      other.busy_slots_counter = 0;
    }

    /** @brief Frees the buckets and the lists of this table, and takes
        those of `other`, with what rules them: the hash function, the
        comparator, the load thresholds and the policies.

        @param[in,out] other Table to take the buckets from. It is left
        empty, without lists and usable, with what ruled this table: the
        two tables swap their hash functions, their comparators, their
        load thresholds and their policies, so that nothing is copied
        and nothing is allocated. Only a comparator that can be copied and
        not moved is copied: swap() swaps it through its copies.
        @return A reference to this table.
    */
    GenLhashTable &operator=(GenLhashTable && other) noexcept
    {
      if (this != &other)
        {
          if (remove_all_buckets && table != nullptr)
            empty();
          delete [] table;

          // this table is now one without lists, as a move leaves one;
          // the swap gives it what other has, and other what rules it
          table = nullptr;
          len = 0;
          N = 0;
          busy_slots_counter = 0;
          swap(other);
        }
      return *this;
    }

    /// Empties the hash table; frees memory of all buckets.
    void empty() noexcept
    {
      for (size_t i = 0; i < len; ++i)
        for (BucketItor itor(table[i]); itor.has_curr(); /* nothing */)
          delete static_cast<Bucket *>(itor.del_ne());
      busy_slots_counter = N = 0;
    }

    /** @brief Empties the container. 
        
        @throws none
        @see empty()
    */
    void clear() noexcept { empty(); }

    /** @brief Checks if a key exists in the table.
        
        @param[in] key key to search for.
        @return true if key is present, false otherwise.
        @throws none
    */
    bool contains(const Key & key) const noexcept { return search(key) != nullptr; }

  private:
    Bucket *
    search_in_bucket_list(BucketList & list, const Key & key) const
    {
      for (BucketItor it(list); it.has_curr(); it.next_ne())
          if (auto *bucket = static_cast<Bucket *>(it.get_curr()); cmp(key, bucket->get_key()))
            return bucket;

      return nullptr;
    }

  protected:
    /** Helper method for derived classes to perform custom heterogeneous searches.

        This method allows derived classes (such as DynMapHashTable) to search
        for elements using a different type than the stored key type, without
        needing to construct the full key object. This is particularly useful
        for map-like wrappers that store pairs but want to search by key only.

        @param hash_func Function to compute the hash of the search key
        @param search_key The key to search for (can be different type than Key)
        @return Pointer to the bucket if found, nullptr otherwise

        @note The comparator (cmp) must support comparison between the stored
        Key type and the SearchKey type for this to work. For example,
        Dft_Pair_Cmp supports comparing Pair with Key.

        Example usage in DynMapHashTable:
        @code
        Pair * search(const Key & key) const {
          return this->search_with_custom_hash(original_hash_fct, key);
        }
        @endcode
    */
    template <typename HashFunc, typename SearchKey>
    Bucket * search_with_custom_hash(HashFunc hash_func,
                                       const SearchKey & search_key) const noexcept
    {
      if (len == 0) [[unlikely]] // a table that a move left without lists
        return nullptr;

      const auto bucket_idx = hash_func(search_key) % len;

      for (BucketItor it(table[bucket_idx]); it.has_curr(); it.next_ne())
        if (auto *bucket = static_cast<Bucket *>(it.get_curr());
            cmp(bucket->get_key(), search_key))
          return bucket;

      return nullptr;
    }

  public:
    Hash_Fct get_hash_fct() const noexcept { return hash_fct; }

    /** @brief Sets the hash function.

        On a table that is not empty, it places every bucket again with the
        new function, as resize() does, so the keys already stored are
        still found; a table that resizes itself, with a load factor at
        `upper_alpha` or above, then grows as resize() says.

        @param[in] fct The new hash function.
        @throws std::bad_alloc if there is no memory for the lists where the
        buckets go again; the table then keeps its function and its lists.
        @pre The new function and the comparison of the table do not throw,
        as in every search of the table, which is `noexcept`: if one threw
        while the buckets are placed again, some of them would be left out
        of the table.
        @note It takes O(1) on an empty table and O(n) otherwise.
    */
    void set_hash_fct(Hash_Fct fct)
    {
      Hash_Fct old = std::move(hash_fct);
      hash_fct = std::move(fct);
      if (N == 0)
        return;

      try
        {
          resize(len); // it allocates the new lists before it moves a bucket
        }
      catch (...)
        {
          hash_fct = std::move(old);
          throw;
        }
    }

    /// @overload
    void set_hash_fct(Hash_Fct_Ptr fct)
    {
      set_hash_fct(Hash_Fct(fct));
    }

    /// return the current table load; zero for a table without lists
    float current_alpha() const noexcept { return len == 0 ? 0.0f : load(); }

  private:
    // The load of a table that has lists
    float load() const noexcept { return static_cast<float>(1.0 * N / len); }

    // The lists of the default capacity, for a table that a move left
    // without them and that a bucket is about to enter
    [[gnu::cold, gnu::noinline]] void make_default_lists()
    {
      const size_t default_len = Primes::next_prime(Primes::DefaultPrime);
      table = new BucketList [default_len];
      len = default_len;
    }

  public:

    /// Inserts bucket into the table and returns its address if the key is not
    /// already in the table; otherwise returns nullptr.
    /// @throws std::bad_alloc if there is no memory for the lists of a
    /// table that a move left without them: the bucket is then not in
    /// the table. Or if there is none for the lists that the table grows
    /// to: the bucket is then in the table, which keeps the lists that it
    /// had, and the table owns it as any other.
    Bucket * insert(Bucket *bucket)
    {
      if (table == nullptr) [[unlikely]]
        make_default_lists();

      const auto i = hash_fct(bucket->get_key()) % len;
      auto & list = table[i];

      if (list.is_empty()) // is table[i] list empty?
        ++busy_slots_counter; // yes ==> update occupied counter

      if (search_in_bucket_list(list, bucket->get_key()) != nullptr)
        return nullptr;

      list.append(bucket); // insert bucket at the end
      ++N;

      if (with_resize and load() >= upper_alpha)
        resize(next_prime(2 * len));

      return bucket;
    }

    // Search bucket->key. If found, returns the bucket address inside the table.
    // Otherwise, inserts and returns bucket. It throws std::bad_alloc as
    // insert() does, with the bucket out of the table or in it
    Bucket * search_or_insert(Bucket *bucket)
    {
      if (table == nullptr) [[unlikely]]
        make_default_lists();

      const auto i = hash_fct(bucket->get_key()) % len;
      auto & list = table[i];

      if (list.is_empty()) // is table[i] list empty?
        ++busy_slots_counter; // yes ==> update occupied counter

      auto *p = search_in_bucket_list(list, bucket->get_key());
      if (p != nullptr)
        return p;

      list.append(bucket); // insert bucket at the end
      ++N;

      if (with_resize and load() >= upper_alpha)
        resize(next_prime(2 * len));

      return bucket;
    }

    /// Search in the table for a bucket with key. Returns a pointer to the
    /// bucket if found; otherwise nullptr.
    Bucket * search(const Key & key) const noexcept
    {
      if (len == 0) [[unlikely]] // a table that a move left without lists
        return nullptr;

      const auto i = hash_fct(key) % len;
      return search_in_bucket_list(table[i], key);
    }

  private:
    // Remove without perform resizing. This is strictly required inside
    // the del() method of Iterator. In addition, dries the code
    Bucket * remove_bucket(Bucket *bucket) noexcept
    {
      const auto idx = hash_fct(bucket->get_key()) % len;
      bucket->del(); // remove from its collision list

      if (table[idx].is_empty()) // did the list become empty?
        --busy_slots_counter; // yes ==> update occupied lists counter

      --N;

      return bucket;
    }

  public:
    /// Removes bucket from the table. Returns the bucket address.
    /// A table that resizes itself then shrinks to about half its capacity
    /// if its load factor dropped below the lower threshold, provided the
    /// keys stay there under the upper one; if there is no memory for the
    /// smaller table, it keeps its capacity.
    /// WARNING: it is not verified that the bucket belongs to the table.
    Bucket * remove(Bucket *bucket) noexcept
    { // save next collision
      remove_bucket(bucket);

      // next_prime() gives a prime of its table, so half of 211 is 211;
      // over the upper threshold, resize() would grow the table again
      if (with_resize and load() < lower_alpha)
        if (const size_t new_len = next_prime(len / 2);
            new_len < len and 1.0f*N/new_len < upper_alpha)
          try
            {
              resize(new_len);
            }
          catch (const std::bad_alloc &)
            {
              // resize() allocates the new lists before it touches the table
            }

      return bucket;
    }

    /** @brief Resizes the table to `new_size` lists and places every
        bucket again.

        If the table resizes itself and its load factor would reach
        `upper_alpha` with `new_size` lists, it takes the capacity that it
        would grow to as it placed the buckets: twice as many lists, to a
        prime, until the load factor stays below `upper_alpha`. The whole
        capacity is allocated before a bucket moves, so the buckets are
        placed without growing on the way.

        @param[in] new_size The number of lists; 0 leaves the table as it
        is. A table that a move left without lists takes them here.
        @return The capacity of the table.
        @throws std::overflow_error if the bytes of the lists do not fit
        in a `size_t`, and std::bad_alloc if there is no memory for them;
        the table is then left as it was.
        @pre The hash function and the comparison do not throw, as in every
        operation of the table.
    */
    size_t resize(const size_t new_size)
    {
      if (new_size == 0)
        return len;

      // the load factor as current_alpha() computes it, which insert()
      // compares with upper_alpha: below it with size lists, none of the
      // insertions below grows the table
      // The size is checked before it grows, and each time that it does:
      // one that no table has is refused at once, and twice a size that
      // a table has is a size_t
      size_t size = hash_dry_detail::checked_table_len<BucketList>(new_size);
      if (with_resize and upper_alpha > 0)
        while (static_cast<float>(1.0 * N / size) >= upper_alpha)
          size = hash_dry_detail::prime_table_len<BucketList>(2 * size);

      auto *new_table = new BucketList [size];
      BucketList *old_table = table; // save current table state
      const size_t old_size = len;
      table = new_table; // empty table with new array
      len = size;
      busy_slots_counter = N = 0;

      for (size_t i = 0; i < old_size; ++i) // reinsert buckets
        // traverse collision list in old_table[i]
        for (BucketItor it(old_table[i]); it.has_curr(); /* Nothing */)
          insert(static_cast<Bucket *>(it.del_ne())); // remove and insert into table[]

      delete [] old_table; // free old table memory

      return len;
    }

    /// Frees the table memory and, if remove_all_buckets is true
    /// (specified in the constructor), also frees memory of all buckets.
    virtual ~GenLhashTable()
    {
      if (remove_all_buckets)
        empty();

      delete [] table;
    }

    /// Returns the next bucket that collides with bucket. If it does not exist,
    /// then nullptr is returned.
    Bucket * search_next(Bucket *bucket) const
    {
      assert(bucket != nullptr);

      const auto i = hash_fct(bucket->get_key()) % len;

      BucketItor itor(table[i]);
      itor.set(bucket);

      while (true)
        {
          itor.next_ne();

          if (not itor.has_curr())
            return nullptr;

          if (auto *node = static_cast<Bucket *>(itor.get_curr()); cmp(bucket->get_key(), node->get_key()))
            return node;
        }
    }

    /// Returns the table capacity.
    const size_t &capacity() const noexcept { return len; }

    /// Returns the number of elements contained in the table.
    const size_t &size() const noexcept { return N; }

    /// Returns the number of occupied entries in the array.
    const size_t &
    get_num_busy_slots() const noexcept { return busy_slots_counter; }

    [[nodiscard]] constexpr bool is_empty() const noexcept { return N == 0; }

    /** Iterator over a GenLhashTable hash table.

        @note The observation sequence produced by the iterator is not ordered.
        @ingroup Hash
    */
    class Iterator
    {
      std::ptrdiff_t curr_index = -1; // index in table
      std::ptrdiff_t curr_pos = 0;
      BucketItor curr_itor; // Iterator over table[curr_index]
      GenLhashTable *hash_table = nullptr;

      // Advance to the next available entry in table
      void locate_next_available_entry_ne() noexcept
      {
        while (true)
          {
            if (curr_index == hash_table->len - 1)
              { // remain in overflow state
                curr_index = hash_table->len;
                return;
              }

            ++curr_index;

            if (not hash_table->table[curr_index].is_empty())
              {
                BucketItor itor(hash_table->table[curr_index]);
                curr_itor = itor;
                return;
              }
          }
      }

      void locate_next_available_entry()
      {
        while (true)
          {
            ah_overflow_error_if(curr_index == hash_table->len)
              << "hash table iterator overflow";

            if (curr_index == hash_table->len - 1)
              { // remain in overflow state
                curr_index = hash_table->len;
                return;
              }

            ++curr_index;

            if (not hash_table->table[curr_index].is_empty())
              {
                BucketItor itor(hash_table->table[curr_index]);
                curr_itor = itor;
                return;
              }
          }
      }

      void locate_next_available_bucket_ne() noexcept
      {
        curr_itor.next_ne();
        if (not curr_itor.has_curr())
          locate_next_available_entry_ne();
        curr_pos++;
      }

      void locate_next_available_bucket()
      {
        curr_itor.next();
        if (not curr_itor.has_curr())
          locate_next_available_entry();
        curr_pos++;
      }

      void locate_prev_available_entry_ne() noexcept
      {
        while (true)
          {
            if (curr_index == 0)
              { // remain in underflow state
                curr_index = -1;
                return;
              }

            --curr_index;

            if (not hash_table->table[curr_index].is_empty())
              {
                BucketItor itor(hash_table->table[curr_index]);
                curr_itor = itor;
                curr_itor.reset_last();
                return;
              }
          }
      }

      void locate_prev_available_entry()
      {
        while (true)
          {
            ah_underflow_error_if(curr_index == -1)
              << "hash table iterator underflow";

            if (curr_index == 0)
              { // remain in underflow state
                curr_index = -1;
                return;
              }

            --curr_index;

            if (not hash_table->table[curr_index].is_empty())
              {
                BucketItor itor(hash_table->table[curr_index]);
                curr_itor = itor;
                curr_itor.reset_last();
                return;
              }
          }
      }

      void locate_prev_available_bucket_ne() noexcept
      {
        curr_itor.prev_ne();
        if (not curr_itor.has_curr())
          locate_prev_available_entry_ne();
        curr_pos--;
      }

      void locate_prev_available_bucket()
      {
        curr_itor.prev();
        if (not curr_itor.has_curr())
          locate_prev_available_entry();
        curr_pos--;
      }

    public:
      /// Set type over which iteration occurs.
      using Set_Type = GenLhashTable;

      /// Item type returned by get_curr().
      using Item_Type = Bucket *;

      /// Instantiate an iterator over the hash table.
      Iterator(const GenLhashTable & table) noexcept
        : hash_table(&const_cast<GenLhashTable &>(table))
      {
        try
          {
            locate_next_available_entry();
          }
        catch (const std::overflow_error &)
          { /* nothing to do */
          }
      }

      /// Instantiate an empty iterator.
      Iterator() = default;

      /// Reset the iterator to the first bucket.
      void reset_first() noexcept
      {
        curr_index = -1;
        curr_pos = 0;
        locate_next_available_entry();
      }

      /// Reset the iterator to the last bucket.
      void reset_last() noexcept
      {
        if (hash_table->is_empty())
          {
            curr_index = -1;
            curr_pos = -1;
            return;
          }
        curr_index = hash_table->len;
        curr_pos = static_cast<std::ptrdiff_t>(hash_table->N) - 1;
        locate_prev_available_entry();
      }

      /** @brief Puts the iterator past the last bucket.

          After it has_curr() is false and get_pos() is the count of
          buckets of the table, zero in an empty one.
      */
      void end() noexcept
      {
        if (hash_table->is_empty())
          reset_first(); // the first position of an empty table is its end
        else
          put_itor_at_the_end(*this);
      }

      /** @brief Returns true if the iterator has a current bucket. */
      bool has_curr() const noexcept
      {
        return curr_index >= 0 and static_cast<size_t>(curr_index) < hash_table->len;
      }

      /** @brief Returns the current bucket without exception.
       *
       *  If `has_curr()` is true, returns a pointer to the current bucket.
       *  Otherwise, returns `nullptr`.
       *
       *  @return Pointer to the current bucket, or `nullptr` if there is no
       *          current bucket (i.e., `has_curr()` is false).
       */
      Bucket * get_curr_ne() noexcept
      {
        if (not has_curr())
          return nullptr;

        return static_cast<Bucket *>(curr_itor.get_curr_ne());
      }

      /// Returns the current bucket.
      Bucket * get_curr()
      {
        ah_underflow_error_if(curr_index == -1)
          << "hash table iterator underflow";

        ah_overflow_error_if(curr_index == hash_table->len)
          << "hash table iterator overflow";

        return static_cast<Bucket *>(curr_itor.get_curr());
      }

      /** @brief Returns the position of the current bucket.

          @return the count of buckets before the current one; -1 before
          the first bucket and the count of buckets past the last one.

          The position is a `std::ptrdiff_t`: signed, for the -1 before the
          first bucket, and of 64 bits on every 64-bit system. It was a `long`,
          which has 32 bits on 64-bit Windows, where a container may hold
          2^31 items or more; on Linux and on macOS `std::ptrdiff_t` is
          `long` itself, so nothing changes there.
      */
      std::ptrdiff_t get_pos() const noexcept { return curr_pos; }

      /// Advances the iterator by one bucket.
      void next_ne() noexcept
      {
        locate_next_available_bucket_ne();
      }

      /** @brief Advances the iterator by one bucket.

          @throw std::overflow_error if there is no current bucket.
      */
      void next()
      {
        ah_overflow_error_if(not has_curr())
          << "hash table iterator overflow";
        next_ne();
      }

      /// Moves the iterator back by one bucket.
      void prev_ne() noexcept
      {
        locate_prev_available_bucket_ne();
      }

      /** @brief Moves the iterator back by one bucket.

          @throw std::underflow_error if there is no current bucket.
      */
      void prev()
      {
        ah_underflow_error_if(not has_curr())
          << "hash table iterator underflow";
        locate_prev_available_bucket();
      }

      /** @brief Removes the current bucket from the table and goes to the
          next one, which takes its position.

          @return the removed bucket, which the caller owns.
          @throw std::underflow_error if the iterator is before the first
          bucket.
          @throw std::overflow_error if the iterator is past the last one.
      */
      Bucket * del()
      {
        Bucket *ret_val = get_curr();
        next();
        hash_table->remove_bucket(ret_val);
        --curr_pos; // the next bucket takes the position of the removed one
        return ret_val;
      }
    };
  };

  /** Bucket without virtual destructor for a hash table with collision
      resolution by separate chaining.

      @param Key hash lookup key type
      @see LhashTable
      @ingroup Hash
  */
  template <typename Key>
  using LhashBucket = Dnode<Key>;


  /** Bucket with virtual destructor for a hash table with collision
      resolution by separate chaining.

      @param Key hash lookup key type
      @see LhashTable
      @ingroup Hash
  */
  template <typename Key>
  struct LhashBucketVtl : public Dnode<Key>
  {
    using Base = Dnode<Key>;
    using Base::Base;

    /// Virtual destructor.
    virtual ~LhashBucketVtl() = default;
  };

  /** Generic hash table with collision resolution by separate chaining and
      buckets without virtual destructor.

      The LhashTable type implements a generic hash table with collision
      resolution by separate chaining where buckets do not have a virtual
      destructor.

      @param Key indexing key type of the table.
      @param Cmp key comparison class; must return true if keys are equal.

      @see GenLhashTable LhashTableVtl
      @ingroup Hash
  */
  template <typename Key, class Cmp = Aleph::equal_to<Key>>
    requires EqualityComparator<Cmp, Key>
  struct LhashTable : public GenLhashTable<Key, LhashBucket<Key>, Cmp>
  {
    using Base = GenLhashTable<Key, LhashBucket<Key>, Cmp>;
    using Base::Base;
  };

  /** Generic hash table with collision resolution by separate chaining and
      buckets with virtual destructor.

      The LhashTableVtl type implements a generic hash table with collision
      resolution by separate chaining where buckets have a virtual destructor.

      @param Key indexing key type of the table.
      @param Cmp key comparison class; must return true if keys are equal.

      @see GenLhashTable LhashTable
      @ingroup Hash
  */
  template <typename Key, class Cmp = Aleph::equal_to<Key>>
    requires EqualityComparator<Cmp, Key>
  struct LhashTableVtl : public GenLhashTable<Key, LhashBucketVtl<Key>, Cmp>
  {
    using Base = GenLhashTable<Key, LhashBucketVtl<Key>, Cmp>;
    using Base::Base;
  };
} // end namespace Aleph

# ifdef NBACKUP
# define N NBACKUP
# undef NBACKUP
# endif

# ifdef MBACKUP
# define M MBACKUP
# undef MBACKUP
# endif

# endif/* TPL_LHASH_H */
