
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


# ifndef HASHDRY_H
# define HASHDRY_H

/** @file hashDry.H
    @brief Common operations for open addressing hash tables (CRTP mixin).

    This file provides the OhashCommon class template, which implements
    shared functionality for open addressing hash tables using the
    Curiously Recurring Template Pattern (CRTP). Both ODhashTable and
    OLhashTable inherit from this class.

    The mixin provides:
    - Insert operations (insert, search_or_insert, contains_or_insert)
    - Search and removal operations
    - Automatic resizing based on load factor
    - Iterator support
    - Functional programming methods (through inheritance)

    @see ODhashTable
    @see OLhashTable
    @ingroup Hash
 *  @author Leandro Rabindranath León
*/

# include <cstddef>
# include <limits>
# include <type_traits>
# include <utility>

# include <aleph.H>
# include <primes.H>
# include <tpl_dynArray.H>
# include <ah-errors.H>
# include <ah-iterator.H>

namespace hash_dry_detail
{
  /** @brief Checks that the bytes of a table of buckets fit in a `size_t`.

      For a count of buckets whose bytes do not fit, what `new[]` asks of
      the allocator depends on the compiler: some ask for the largest
      `size_t`, which under a sanitizer ends the program.

      @tparam Bucket the type of the buckets of the table.
      @param[in] len the count of buckets.
      @return `len`.
      @throw std::overflow_error if the bytes of `len` buckets do not fit in
             a `size_t`.
  */
  template <class Bucket>
  [[nodiscard]] inline size_t checked_table_len(const size_t len)
  {
    ah_overflow_error_if(len > std::numeric_limits<size_t>::max() / sizeof(Bucket))
      << "hash table: the bytes of " << len << " buckets do not fit in a size_t";
    return len;
  }

  /** @brief The length of a table for a request of `len` buckets: the next
      prime.

      The request is checked before it is taken to a prime, which past the
      table of primes is searched by trial division, and the prime after it.

      @tparam Bucket the type of the buckets of the table.
      @param[in] len the buckets asked for.
      @return The first prime that is `len` or more.
      @throw std::overflow_error if the bytes of `len` buckets, or of that
             prime, do not fit in a `size_t`.
  */
  template <class Bucket>
  [[nodiscard]] inline size_t prime_table_len(const size_t len)
  {
    return checked_table_len<Bucket>(Primes::next_prime(checked_table_len<Bucket>(len)));
  }
} // namespace hash_dry_detail

/** @brief CRTP mixin providing common operations for open addressing hash tables.

    This template class provides shared implementation for hash table operations
    that are common between ODhashTable (double hashing) and OLhashTable
    (linear probing). It uses CRTP to achieve static polymorphism, avoiding
    virtual function overhead while enabling code reuse.

    @tparam HashTbl The derived hash table class (ODhashTable or OLhashTable).
                    Must provide: allocate_bucket(), hard_allocate_bucket(),
                    deallocate_bucket(), test_resize(), search(), table, len, N,
                    deleted_buckets, lower_alpha, upper_alpha, with_resize,
                    current_alpha(), Bucket.
    @tparam Key The type of keys stored in the table.

    @par Provided Operations:
    - insert() - Insert a new key (fails if key already exists)
    - search_or_insert() - Search for key, insert if not found
    - contains_or_insert() - Like search_or_insert but returns pair with bool
    - has() / contains() - Check if key exists
    - find() - Get reference to key (throws if not found)
    - remove_ptr() - Remove key by pointer
    - resize() - Change table capacity
    - rehash() - Rebuild table with same capacity
    - keys() / items() - Get list of all keys
    - Iterator - Bidirectional iteration over entries

    @par Capacity:
    The table leaves at least one bucket without a key, so that a search
    that misses can stop at an empty bucket: it is full with
    `capacity() - 1` keys. A full table that does not resize itself takes
    no more keys: the insertions return nullptr and `operator[]` throws
    `std::overflow_error`.

    @par Automatic Resizing:
    When `with_resize` is enabled in the derived class, the table automatically:
    - Grows when it becomes nearly full (before insert would fail)
    - Shrinks when load factor drops below `lower_alpha` threshold, if the
      keys fit under `upper_alpha` in a table of half the capacity. Both
      `remove()` and `remove_ptr()` shrink it; the `del()` of an iterator
      does not, so that the iterator stays valid.
    set_with_resize() turns it on or off after construction.

    @par Removed keys:
    A removed key may leave its bucket marked, so that the searches that
    went through it still do. In a table that resizes itself, those buckets
    count as used to decide when it is full or over `upper_alpha`, and when
    they take it there, it is rebuilt without them: in place, if the keys
    alone fill less than half of `upper_alpha`, and twice as large
    otherwise. So it always keeps an empty bucket. A table that does not
    resize itself is never rebuilt by itself, so that its keys do not
    move: the buckets of its removed keys may take its empty buckets, and
    a search that misses then goes through all of them, until rehash()
    clears them.

    @par Thread Safety:
    This class is NOT thread-safe. External synchronization is required
    for concurrent access.

    @see ODhashTable
    @see OLhashTable
    @ingroup Hash
*/
template <class HashTbl, typename Key>
class OhashCommon
{
  /** @brief Returns a pointer to the derived class (CRTP pattern).
      @return Pointer to this object cast to HashTbl*.
  */
  HashTbl * me() { return static_cast<HashTbl*>(this); }

  /** @brief Returns a const pointer to the derived class (CRTP pattern).
      @return Const pointer to this object cast to const HashTbl*.
  */
  const HashTbl * const_me() const { return static_cast<const HashTbl*>(this); }

  /// Whether two keys can be swapped without throwing. The keys whose swap
  /// can throw are copied instead, so that a failure leaves the table as it
  /// was.
  static constexpr bool nothrow_key_swap =
    noexcept(std::swap(std::declval<Key &>(), std::declval<Key &>()));

  /** @brief Stores a copy of a key in the bucket reserved for it.

      If copying the key throws, the reservation is undone, so the table
      does not keep a bucket that counts as an entry and holds another key.

      @tparam Bucket The bucket type of the table. It is a parameter
              because the table is not a complete type here.
      @param bucket Bucket that allocate_bucket() or hard_allocate_bucket()
             has just reserved for `key`.
      @param key The key to store.
      @throw Anything that copying the key throws. The table is left as it
             was before the bucket was reserved.
  */
  template <class Bucket>
  void store_copy(Bucket * bucket, const Key & key)
  {
    if constexpr (std::is_nothrow_copy_assignable_v<Key>)
      bucket->key = key;
    else
      try
        {
          bucket->key = key;
        }
      catch (...)
        {
          me()->undo_allocate_bucket(bucket, key);
          throw;
        }
  }

  /** @brief Moves a key into the bucket reserved for it.

      The key and the previous content of the bucket are swapped. A key
      whose swap may throw is copied instead: a copy that fails leaves the
      key intact, so the reservation can be undone.

      @tparam Bucket The bucket type of the table.
      @param bucket Bucket that allocate_bucket() or hard_allocate_bucket()
             has just reserved for `key`.
      @param key The key to store.
      @throw Anything that copying the key throws, when it is copied. The
             table is left as it was before the bucket was reserved.
  */
  template <class Bucket>
  void store_move(Bucket * bucket, Key & key)
  {
    if constexpr (nothrow_key_swap)
      std::swap(bucket->key, key);
    else
      store_copy(bucket, key);
  }

protected:

  /** @brief Places the keys of the table in `new_len` new buckets.

      The keys are swapped into the new buckets. A key whose swap may throw
      is copied instead, so that the old buckets keep every key until all
      of them are placed. The buckets of removed keys are left behind.

      @param new_len Number of new buckets. It must leave an empty bucket.
      @throw std::overflow_error If the bytes of the new buckets do not fit
             in a `size_t`, std::bad_alloc if there is no memory for them,
             and anything that copying a key throws. The table is left as
             it was.
  */
  void rebuild(const size_t new_len)
  {
    auto * new_table =
      new typename HashTbl::Bucket[hash_dry_detail::checked_table_len<typename HashTbl::Bucket>(new_len)];
    typename HashTbl::Bucket * old_table = me()->table;
    const size_t old_len = me()->len;
    const size_t old_N = me()->N;
    const size_t old_deleted = me()->deleted_buckets;

    me()->table = new_table;
    me()->len   = new_len;
    me()->N     = 0;
    me()->deleted_buckets = 0;

    try
      {
        for (size_t i = 0, c = 0; i < old_len and c < old_N; ++i)
          if (old_table[i].status == HashTbl::BUSY)
            {
              Key & key = old_table[i].key;
              auto bucket = me()->allocate_bucket(key);
              if constexpr (nothrow_key_swap)
                std::swap(bucket->key, key);
              else
                bucket->key = key;
              ++c;
            }
      }
    catch (...)
      {
        me()->table = old_table;
        me()->len   = old_len;
        me()->N     = old_N;
        me()->deleted_buckets = old_deleted;
        delete [] new_table;
        throw;
      }

    assert(old_N == me()->N);

    delete [] old_table;
  }

  /** @brief Capacity to rebuild a table that resizes itself with, when its
      buckets in use are too many.

      The buckets in use include the ones of removed keys, which a search
      does not stop at, and a rebuild leaves behind. If the keys alone fill
      less than half of the upper threshold, the table keeps its capacity,
      so that many insertions come before it has to be rebuilt again;
      otherwise it doubles.

      @return The capacity for rebuild().
  */
  [[nodiscard]] size_t rebuild_capacity() const
  {
    const HashTbl * t = const_me();
    if (2.0f*t->N/t->len >= t->upper_alpha)
      return Primes::next_prime(2 * t->len);
    return t->len;
  }

  /** @brief Capacity that an insertion leaves the table with, or 0 if it
      keeps it.

      A table that resizes itself is rebuilt when its buckets in use, those
      of removed keys included, reach the upper threshold. Removing a key
      does not change how many buckets are in use, so it is enough to check
      after each insertion.

      @return 0, or the capacity for rebuild().
  */
  [[nodiscard]] size_t capacity_after_insertion() const
  {
    const HashTbl * t = const_me();
    if (not t->with_resize
        or 1.0f*(t->N + t->deleted_buckets)/t->len < t->upper_alpha)
      return 0;
    return rebuild_capacity();
  }

  /** @brief Shrinks a table that resizes itself, after a removal took its
      load factor under the lower threshold.

      The table goes to about half its capacity, provided the keys fit
      there under the upper threshold and leave an empty bucket. With a
      lower threshold over one half they may not fit; the table then keeps
      its capacity until enough keys are removed. If the smaller table
      cannot be built, because there is no memory for it or a key cannot
      be copied, the table keeps its capacity too: the removal stands.
  */
  void shrink_after_removal() noexcept
  {
    if (not me()->with_resize or me()->current_alpha() >= me()->lower_alpha)
      return;

    try
      {
        // resize() would refuse a size without room for the keys, and the
        // key is already gone; a size that leaves them over the upper
        // threshold would make the next insertion grow the table again.
        const size_t new_len = Primes::next_prime(me()->len/2 + 1);
        if (me()->N < new_len and 1.0f*me()->N/new_len < me()->upper_alpha)
          resize(new_len);
      }
    catch (...)
      {
        // resize() leaves the table as it was
      }
  }

public:

  /** @brief Returns the lower load factor threshold for automatic shrinking.
      
      When automatic resizing is enabled and the load factor drops below
      this value after a removal, the table shrinks.

      @return The lower alpha threshold (typically 0.25).
  */
  [[nodiscard]] constexpr float get_lower_alpha() const noexcept { return const_me()->lower_alpha; }

  /** @brief Returns the upper load factor threshold for automatic growing.
      
      When automatic resizing is enabled and the load factor would exceed
      this value, the table grows before insertion.

      @return The upper alpha threshold (typically 0.75).
  */
  [[nodiscard]] constexpr float get_upper_alpha() const noexcept { return const_me()->upper_alpha; }

  /** @brief Returns whether the table resizes itself.
      @return true if the table grows and shrinks by itself.
  */
  [[nodiscard]] constexpr bool get_with_resize() const noexcept { return const_me()->with_resize; }

  /** @brief Turns the automatic resizing on or off.

      The change applies from the next insertion or removal on: turning
      it on does not rebuild the table at once. Turned off, the table
      keeps its capacity and its keys do not move by themselves; a full
      table then takes no more keys.

      @param with_resize true for the table to grow and shrink by itself.
  */
  void set_with_resize(const bool with_resize) noexcept { me()->with_resize = with_resize; }

  /** @brief Copies all entries from another hash table.
      
      Copies all BUSY entries from the source table to this table.
      This table must be empty and have sufficient capacity.

      @param other Source hash table to copy from.

      @pre This table must be empty (N == 0).
      @pre This table must have capacity >= other.N.
      @post This table contains all entries from other.
  */
  void copy_from_table(const HashTbl & other)
  {
    assert(me()->N == 0 and me()->len >= other.N);
    for (size_t i = 0, c = 0; c < other.N; ++i)
      {
        auto & bucket = other.table[i];
        if (bucket.status != HashTbl::BUSY)
          continue;

        (void)me()->insert(bucket.key);
        ++c;
      }
    assert(me()->N == other.N);
  }

  /** @brief Removes all entries from the table without deallocating storage.
      
      Resets all buckets to their initial empty state and sets the
      entry count to zero. The table capacity remains unchanged.

      @post size() == 0
      @post capacity() unchanged
  */
  void clean_table()
  {
    for (size_t i = 0; i < me()->len; ++i)
      me()->table[i].reset();
    me()->N = 0;
    me()->deleted_buckets = 0;
  }

  /** @brief Makes room for one more key, if the table can take it.

      Called before each insert operation. The table leaves at least one
      bucket without a key, as a sentinel for probing, so it is full with
      `capacity() - 1` keys. A full table doubles its capacity if automatic
      resizing is enabled; otherwise it takes no more keys.

      The buckets of removed keys are not empty. If they would leave a
      table that resizes itself without an empty bucket, it is rebuilt
      without them. A table that does not resize itself is never rebuilt,
      so that its keys do not move.

      A table whose storage was taken by a move has no buckets. It gets
      here a table of the default capacity, whether or not automatic
      resizing is enabled.

      @return true if the table can take one more key; false if it is full
              and does not resize itself.
      @throw std::bad_alloc If there is no memory for the new buckets, and
             anything that copying a key throws when the table is rebuilt
             and its swap may throw. The table is left as it was.
  */
  bool check_resize_before_insert()
  {
    if (me()->len == 0) [[unlikely]]
      {
        empty();
        return true;
      }

    // Keep at least one EMPTY bucket as a sentinel.
    if (me()->N + me()->deleted_buckets < me()->len - 1) [[likely]]
      return true;

    if (not me()->with_resize)
      return me()->N < me()->len - 1; // its keys must not move

    if (me()->N < me()->len - 1) // the buckets of removed keys take the room
      rebuild(rebuild_capacity());
    else
      me()->resize(Primes::next_prime(2 * me()->len));
    return true;
  }

  /** @brief Inserts a key into the hash table (copy version).
      
      Attempts to insert a copy of the key. If the key already exists,
      the insertion fails and nullptr is returned.

      @param key The key to insert.
      @return Pointer to the inserted key, or nullptr if key already exists
              or the table is full and does not resize itself.

      @throw Anything that copying the key throws, and std::bad_alloc if the
             table cannot grow. The table is left as it was.

      @note This function is marked [[nodiscard]] - check the return value
            to detect insertion failures.

      @par Complexity:
      - Average case: O(1) amortized
      - Worst case: O(n) when rehashing is triggered
  */
  [[nodiscard]] Key * insert(const Key & key)
  {
    if (not check_resize_before_insert())
      return nullptr;

    auto bucket = me()->allocate_bucket(key);
    if (bucket == nullptr)
      return nullptr;

    store_copy(bucket, key);

    return me()->test_resize(bucket, key);
  }

  /** @brief Inserts a key into the hash table (move version).
      
      Attempts to insert a key using move semantics. If the key already
      exists, the insertion fails and nullptr is returned.

      @param key The key to insert (will be moved from on success).
      @return Pointer to the inserted key, or nullptr if key already exists
              or the table is full and does not resize itself.

      @throw std::bad_alloc If the table cannot grow, and anything that
             copying the key throws when the table has to copy it. The table
             is left as it was; `key` may have been moved from.

      @note This function is marked [[nodiscard]] - check the return value
            to detect insertion failures.

      @par Complexity:
      - Average case: O(1) amortized
      - Worst case: O(n) when rehashing is triggered
  */
  [[nodiscard]] Key * insert(Key && key)
  {
    if (not check_resize_before_insert())
      return nullptr;

    auto bucket = me()->allocate_bucket(key);
    if (bucket == nullptr)
      return nullptr;

    store_move(bucket, key);

    return me()->test_resize(bucket, bucket->key);
  }

  /** @brief Searches for a key, inserting it if not found (copy version).
      
      If the key exists, returns a pointer to it. Otherwise, inserts
      a copy of the key and returns a pointer to the newly inserted key.

      @param key The key to search for or insert.
      @return Pointer to the existing or newly inserted key, or nullptr
              if the key is not in the table and the table is full and
              does not resize itself.

      @throw Anything that copying the key throws, and std::bad_alloc if the
             table cannot grow. The table is left as it was.

      @note This function is marked [[nodiscard]] - the return value
            indicates success/failure and provides the key pointer.

      @par Complexity:
      - Average case: O(1) amortized
      - Worst case: O(n) when rehashing is triggered
  */
  [[nodiscard]] Key * search_or_insert(const Key & key)
  {
    if (not check_resize_before_insert())
      return me()->search(key); // full: only a key already there is found

    auto r = me()->hard_allocate_bucket(key);
    auto bucket = get<0>(r);
    if (bucket == nullptr)
      return nullptr;
    if (get<1>(r))
      return &bucket->key;

    store_copy(bucket, key);

    return me()->test_resize(bucket, bucket->key);
  }

  /** @brief Searches for a key, inserting it if not found (move version).
      
      If the key exists, returns a pointer to it. Otherwise, inserts
      the key using move semantics and returns a pointer to the newly
      inserted key.

      @param key The key to search for or insert (moved from on insert).
      @return Pointer to the existing or newly inserted key, or nullptr
              if the key is not in the table and the table is full and
              does not resize itself.

      @throw std::bad_alloc If the table cannot grow, and anything that
             copying the key throws when the table has to copy it. The table
             is left as it was; `key` may have been moved from.

      @note This function is marked [[nodiscard]] - the return value
            indicates success/failure and provides the key pointer.

      @par Complexity:
      - Average case: O(1) amortized
      - Worst case: O(n) when rehashing is triggered
  */
  [[nodiscard]] Key * search_or_insert(Key && key)
  {
    if (not check_resize_before_insert())
      return me()->search(key); // full: only a key already there is found

    auto r = me()->hard_allocate_bucket(key);
    auto bucket = get<0>(r);
    if (bucket == nullptr)
      return nullptr;
    if (get<1>(r))
      return &bucket->key;

    store_move(bucket, key);

    return me()->test_resize(bucket, bucket->key);
  }

  /** @brief Searches for a key, inserting if not found, with existence flag (copy version).
      
      Similar to search_or_insert(), but also indicates whether the key
      was already present in the table.

      @param key The key to search for or insert.
      @return A pair containing:
              - first: Pointer to the key (existing or newly inserted),
                       or nullptr if the key is not in the table and the
                       table is full and does not resize itself.
              - second: true if the key was already present, false if inserted.

      @throw Anything that copying the key throws, and std::bad_alloc if the
             table cannot grow. The table is left as it was.

      @note This function is marked [[nodiscard]].
      
      @par Example:
      @code
      auto [ptr, existed] = table.contains_or_insert(key);
      if (ptr) {
          if (existed) std::cout << "Key already existed\n";
          else std::cout << "Key was inserted\n";
      }
      @endcode
      
      @par Complexity:
      - Average case: O(1) amortized
      - Worst case: O(n) when rehashing is triggered
  */
  [[nodiscard]] std::pair<Key*, bool> contains_or_insert(const Key & key)
  {
    if (not check_resize_before_insert())
      {
        Key * key_ptr = me()->search(key); // full: only a key already there
        return { key_ptr, key_ptr != nullptr };
      }

    auto r = me()->hard_allocate_bucket(key);
    auto bucket = get<0>(r);
    if (bucket == nullptr)
      return { nullptr, false };
    if (get<1>(r))
      return { &bucket->key, true };

    store_copy(bucket, key);
    auto key_ptr = me()->test_resize(bucket, bucket->key);

    return { key_ptr, false };
  }

  /** @brief Searches for a key, inserting if not found, with existence flag (move version).
      
      Similar to search_or_insert(), but also indicates whether the key
      was already present in the table.

      @param key The key to search for or insert (moved from on insert).
      @return A pair containing:
              - first: Pointer to the key (existing or newly inserted),
                       or nullptr if the key is not in the table and the
                       table is full and does not resize itself.
              - second: true if the key was already present, false if inserted.

      @throw std::bad_alloc If the table cannot grow, and anything that
             copying the key throws when the table has to copy it. The table
             is left as it was; `key` may have been moved from.

      @note This function is marked [[nodiscard]].
      
      @par Complexity:
      - Average case: O(1) amortized
      - Worst case: O(n) when rehashing is triggered
  */
  [[nodiscard]] std::pair<Key*, bool> contains_or_insert(Key && key)
  {
    if (not check_resize_before_insert())
      {
        Key * key_ptr = me()->search(key); // full: only a key already there
        return { key_ptr, key_ptr != nullptr };
      }

    auto r = me()->hard_allocate_bucket(key);
    auto bucket = get<0>(r);
    if (bucket == nullptr)
      return { nullptr, false };
    if (get<1>(r))
      return { &bucket->key, true };

    store_move(bucket, key);
    auto key_ptr = me()->test_resize(bucket, bucket->key);

    return { key_ptr, false };
  }

  /** @brief Alias for insert() (copy version).
      
      Provides STL-like naming for insert operations.

      @param key The key to append/insert.
      @return Pointer to the inserted key, or nullptr on failure.
      @see insert(const Key &)
  */
  [[nodiscard]] Key * append(const Key & key)
  {
    return this->insert(key);
  }

  /** @brief Alias for insert() (move version).
      
      Provides STL-like naming for insert operations.

      @param key The key to append/insert (will be moved from).
      @return Pointer to the inserted key, or nullptr on failure.
      @see insert(Key &&)
  */
  [[nodiscard]] Key * append(Key && key)
  {
    return this->insert(std::move(key));
  }

  /** @brief Checks if a key exists in the table.
      
      @param key The key to search for.
      @return true if the key exists, false otherwise.
      
      @par Complexity: O(1) average, O(n) worst case.
  */
  [[nodiscard]] constexpr bool has(const Key & key) const noexcept
  {
    return const_me()->search(key) != nullptr;
  }

  /** @brief Alias for has().
      
      @param key The key to search for.
      @return true if the key exists, false otherwise.
      @see has()
  */
  [[nodiscard]] constexpr bool contains(const Key & key) const noexcept { return has(key); }

  /** @brief Finds a key and returns a reference to it.
      
      Searches for the key and returns a reference to it. If the key
      is not found, throws an exception.

      @param key The key to find.
      @return Reference to the stored key.
      @throw std::domain_error If the key is not found.
      
      @par Complexity: O(1) average, O(n) worst case.
  */
  [[nodiscard]] Key & find(const Key & key)
  {
    auto key_ptr = me()->search(key);
    ah_domain_error_if(key_ptr == nullptr)
      << "Key not found in hash";

    return *key_ptr;
  }

  /** @brief Finds a key and returns a const reference to it.
      
      Const version of find().

      @param key The key to find.
      @return Const reference to the stored key.
      @throw std::domain_error If the key is not found.
      @see find(const Key &)
  */
  [[nodiscard]] const Key & find(const Key & key) const
  {
    return const_cast<OhashCommon*>(this)->find(key);
  }

  /** @brief Subscript operator for const access.
      
      Returns a const reference to the key. Equivalent to find().

      @param key The key to access.
      @return Const reference to the stored key.
      @throw std::domain_error If the key is not found.
  */
  const Key & operator [] (const Key & key) const
  {
    return find(key);
  }

  /** @brief Subscript operator with insertion semantics.
      
      Returns a reference to the key. If the key doesn't exist,
      it is inserted first.

      @param key The key to access or insert.
      @return Reference to the stored key.
      @throw std::overflow_error If the key is not in the table and the
             table is full and does not resize itself.
      @throw Anything that copying the key throws, and std::bad_alloc if the
             table cannot grow. The table is left as it was.
  */
  const Key & operator [] (const Key & key)
  {
    Key * key_ptr = search_or_insert(key);
    ah_overflow_error_if(key_ptr == nullptr)
      << "Hash table is full and does not resize itself";

    return *key_ptr;
  }

  /** @brief Removes an entry by pointer.
      
      Removes the entry pointed to by the given pointer. The pointer
      must have been obtained from this table (via insert, search, etc.).
      
      If automatic resizing is enabled and the load factor drops below
      the lower threshold, the table shrinks to about half its capacity,
      provided the keys fit there under the upper threshold and leave an
      empty bucket. With a lower threshold over one half they may not fit;
      the table then keeps its capacity until enough keys are removed. If
      there is no memory for the smaller table, the table keeps its
      capacity too, and the key stays removed.

      @param key Pointer to the key to remove (must be in this table).

      @throw std::invalid_argument If key does not point into the table.
      @throw std::domain_error If the key of its bucket was removed.
      @post The entry is removed and size() decreases by 1.

      @par Complexity: O(1) amortized.
  */
  void remove_ptr(Key * key)
  {
    auto bucket = HashTbl::key_to_bucket(key);
    ah_invalid_argument_if(not me()->is_valid_bucket(bucket))
      << "remove_ptr(): key does not point into the table";
    ah_domain_error_if(bucket->status != HashTbl::BUSY)
      << "remove_ptr(): the key of the bucket was removed";
    me()->deallocate_bucket(bucket);
    shrink_after_removal();
  }

  /** @brief Resizes the hash table to a new capacity.
      
      Changes the table capacity to the specified size and rehashes
      all entries. The new size must be large enough to hold all
      current entries plus at least one empty sentinel bucket.

      @param new_size The new capacity (should be a prime number).
      @return The actual new capacity (may differ from requested if
              new_size was 0 or equal to current capacity).
      @throw std::overflow_error If new_size is too small for current entries,
             or the bytes of that many buckets do not fit in a `size_t`.
      @throw std::bad_alloc If there is no memory for the new buckets, and
             anything that copying a key throws when its swap may throw.
             The table is left as it was.

      @par Complexity: O(n) where n is the number of entries.
  */
  size_t resize(size_t new_size)
  {
    if (new_size == 0 or new_size == me()->len)
      return me()->len;

    // new_size must leave at least one EMPTY bucket as sentinel
    ah_overflow_error_if(me()->N >= new_size)
      << "New size is not enough for current number of entries";

    rebuild(new_size);

    return me()->len;
  }

  /** @brief Rebuilds the hash table with the same capacity.
      
      Creates a new internal table with the same capacity and
      re-inserts all entries. This can help improve performance
      after many deletions by eliminating deleted bucket markers.
      A table that does not resize itself never does it by itself.

      @throw std::bad_alloc If there is no memory for the new buckets, and
             anything that copying a key throws when its swap may throw.
             The table is left as it was.

      @par Complexity: O(n) where n is the number of entries.
  */
  void rehash()
  {
    if (me()->len == 0)
      return; // the storage was taken by a move: nothing to rebuild

    rebuild(me()->len);
  }

  /** @brief Clears all entries and resets to default capacity.
      
      Removes all entries and resets the table to its default
      initial capacity (Primes::DefaultPrime).
      
      @post size() == 0
      @post capacity() == Primes::DefaultPrime
      @throw std::bad_alloc If there is no memory for the new buckets. The
             table is left as it was.
  */
  void empty()
  {
    auto * new_table = new typename HashTbl::Bucket [Primes::DefaultPrime];
    delete [] me()->table;
    me()->table = new_table;
    me()->N = 0;
    me()->deleted_buckets = 0;
    me()->len = Primes::DefaultPrime;
  }

  /** @brief Empties the container. 
      
      @throw std::bad_alloc If there is no memory for the new buckets. The
             table is left as it was.
      @see empty()
  */
  void clear() { empty(); }

  /** @brief Returns the number of entries in the table.
      @return The number of stored keys.
  */
  [[nodiscard]] constexpr size_t size() const noexcept { return const_me()->N; }

  /** @brief Checks if the table is empty.
      @return true if size() == 0, false otherwise.
  */
  [[nodiscard]] constexpr bool is_empty() const noexcept { return const_me()->N == 0; }

  /** @brief Returns the current capacity of the table.
      @return The number of buckets in the internal array.
  */
  [[nodiscard]] constexpr size_t capacity() const noexcept { return const_me()->len; }

  /** @brief Bidirectional iterator for traversing hash table entries.
      
      This iterator provides sequential access to all BUSY (occupied)
      buckets in the hash table. Iteration order is based on internal
      bucket positions and is not related to key ordering.
      
      @par Supported Operations:
      - reset_first() / reset_last() - Position at first/last entry
      - next() / prev() - Move forward/backward
      - get_curr() - Access current entry
      - has_curr() - Check if positioned at valid entry
      - del() - Delete current entry (invalidates iterator position)
      
      @par Example:
      @code
      for (auto it = table.get_it(); it.has_curr(); it.next())
          std::cout << it.get_curr() << "\n";
      @endcode
      
      @warning Modifying the table (except via del()) during iteration
               invalidates the iterator.
  */
  class Iterator
  {
    HashTbl * table_ptr = nullptr;  ///< Pointer to the hash table being iterated.
    /// Index of the bucket of the current entry; -1 before the first
    /// entry and the capacity of the table past the last one.
    std::ptrdiff_t curr_idx = 0;
    /// Logical position: the count of entries before the current one; -1
    /// before the first entry and the count of entries past the last one.
    std::ptrdiff_t ordinal = 0;

    /** @brief Validates iterator state (debug only).
        @return true if iterator state is consistent.
    */
    [[nodiscard]] bool check() const noexcept
    {
      assert(table_ptr != nullptr);
      const auto len = static_cast<std::ptrdiff_t>(table_ptr->len);
      const auto n = static_cast<std::ptrdiff_t>(table_ptr->size());
      if (ordinal == -1)
        return curr_idx == -1;
      if (ordinal == n)
        return curr_idx == len;
      return ordinal > -1 and ordinal < n and curr_idx >= 0 and curr_idx < len;
    }

    /** @brief Advances to next entry without bounds checking.

        From before the first entry it goes to the first one.

        @pre The iterator is not past the last entry.
    */
    void locate_next_available_entry_ne() noexcept
    {
      assert(check());
      assert(ordinal < static_cast<std::ptrdiff_t>(table_ptr->size()));
      if (++ordinal == static_cast<std::ptrdiff_t>(table_ptr->size()))
        { // past the last entry: prev() looks from the end of the table
          curr_idx = static_cast<std::ptrdiff_t>(table_ptr->len);
          return;
        }

      while (table_ptr->table[++curr_idx].status != HashTbl::BUSY);
    }

    /** @brief Moves to previous entry without bounds checking.

        From past the last entry it goes to the last one.

        @pre The iterator is not before the first entry.
    */
    void locate_prev_available_entry_ne() noexcept
    {
      assert(check());
      assert(ordinal > -1);
      if (--ordinal == -1)
        { // before the first entry: next() looks from the start of the table
          curr_idx = -1;
          return;
        }

      while (table_ptr->table[--curr_idx].status != HashTbl::BUSY);
    }

    /** @brief Advances to next entry with bounds checking.
        @throw std::overflow_error If already at end.
    */
    void locate_next_available_entry()
    {
      ah_overflow_error_if(ordinal >= static_cast<std::ptrdiff_t>(table_ptr->size()))
        << "Iterator next() overflow";
      locate_next_available_entry_ne();
    }

    /** @brief Moves to previous entry with bounds checking.
        @throw std::underflow_error If already at beginning.
    */
    void locate_prev_available_entry()
    {
      ah_underflow_error_if(ordinal <= -1)
        << "Iterator next() underflow";
      locate_prev_available_entry_ne();
    }

  public:

    /** @brief Positions the iterator at the first entry.
        
        Resets the iterator to point to the first BUSY bucket in the table.
        If the table is empty, the iterator is positioned at end().
    */
    void reset_first() noexcept
    {
      assert(table_ptr != nullptr);
      curr_idx = 0;
      ordinal = -1;
      if (table_ptr->is_empty())
        {
          curr_idx = table_ptr->len;
          ordinal = 0;
          return;
        }

      while (table_ptr->table[curr_idx].status != HashTbl::BUSY)
        ++curr_idx;

      ordinal = 0;
      assert(check());
    }

    /** @brief Positions the iterator at the last entry.
        
        Resets the iterator to point to the last BUSY bucket in the table.
        If the table is empty, the iterator is positioned before begin().
    */
    void reset_last() noexcept
    {
      assert(table_ptr != nullptr);
      if (table_ptr->is_empty())
        {
          curr_idx = -1;
          ordinal = -1;
          return;
        }

      curr_idx = table_ptr->len - 1;
      while (table_ptr->table[curr_idx].status != HashTbl::BUSY)
        --curr_idx;

      ordinal = table_ptr->size() - 1;
      assert(check());
    }

    /** @brief Positions the iterator at the end (past-the-last element).

        After calling this, has_curr() will return false, and get_pos()
        the count of entries of the table. It takes constant time.
    */
    void end() noexcept
    {
      assert(table_ptr != nullptr);
      curr_idx = static_cast<std::ptrdiff_t>(table_ptr->len);
      ordinal = static_cast<std::ptrdiff_t>(table_ptr->size());
    }

    /** @brief Returns the current logical position.
        @return The 0-based ordinal position of the current entry; -1
        before the first entry and the count of entries past the last one.

        The position is a `std::ptrdiff_t`: signed, for the -1 before the
        first entry, and of 64 bits on every 64-bit system. It was a `long`,
        which has 32 bits on 64-bit Windows, where a container may hold
        2^31 items or more; on Linux and on macOS `std::ptrdiff_t` is
        `long` itself, so nothing changes there.
    */
    [[nodiscard]] constexpr std::ptrdiff_t get_pos() const noexcept { return ordinal; }

    /** @brief Returns a reference to the current entry without checking.
        @return Reference to the current key.
        @pre has_curr() must be true.
    */
    Key & get_curr_ne() noexcept
    {
      assert(table_ptr->table[curr_idx].status == HashTbl::BUSY);
      return table_ptr->table[curr_idx].key;
    }

    /** @brief Returns a const reference to the current entry without checking.
        @return Const reference to the current key.
        @pre has_curr() must be true.
    */
    const Key & get_curr_ne() const noexcept
    {
      return const_cast<Iterator*>(this)->get_curr_ne();
    }

    /** @brief Returns a reference to the current entry with bounds checking.
        @return Reference to the current key.
        @throw std::overflow_error If iterator is past the end.
        @throw std::underflow_error If iterator is before the beginning.
    */
    Key & get_curr()
    {
      ah_overflow_error_if(ordinal == table_ptr->size())
        << "O hash::Iterator next() overflow";

      ah_underflow_error_if(ordinal == -1)
        << "O hash::Iterator next() underflow";

      assert(check());

      return get_curr_ne();
    }

    /** @brief Returns a const reference to the current entry with bounds checking.
        @return Const reference to the current key.
        @throw std::overflow_error If iterator is past the end.
        @throw std::underflow_error If iterator is before the beginning.
    */
    const Key & get_curr() const
    {
      return const_cast<Iterator*>(this)->get_curr();
    }

    /** @brief Checks if the iterator is at a valid position.
        @return true if pointing to a valid entry, false otherwise.
    */
    bool has_curr() const noexcept
    {
      assert(table_ptr != nullptr);
      if (table_ptr->is_empty())
        return false;
      return ordinal >= 0 and static_cast<size_t>(ordinal) < table_ptr->size();
    }

    /** @brief Checks if the iterator is at the last entry.
        @return true only if there is a current entry and it is the last
        one; false in an empty table.
    */
    [[nodiscard]] constexpr bool is_last() const noexcept
    {
      return ordinal >= 0 and static_cast<size_t>(ordinal) == table_ptr->size() - 1;
    }

    /** @brief Advances to the next entry with bounds checking.

        From before the first entry it goes to the first one.

        @throw std::overflow_error If already at end.
    */
    void next() { locate_next_available_entry(); }

    /** @brief Advances to the next entry without bounds checking.
        @pre The iterator is not past the last entry.
    */
    void next_ne() noexcept { locate_next_available_entry_ne(); }

    /** @brief Moves to the previous entry without bounds checking.

        From the first entry it goes before it, where has_curr() is false.

        @pre The iterator is not before the first entry.
    */
    void prev_ne() noexcept { locate_prev_available_entry_ne(); }

    /** @brief Moves to the previous entry with bounds checking.

        From past the last entry it goes to the last one.

        @throw std::underflow_error If already at beginning.
    */
    void prev() { locate_prev_available_entry(); }

    /** @brief Default constructor creates an "end" iterator.
    */
    Iterator() noexcept = default;

    /** @brief Constructs an iterator positioned at the first entry.
        @param table The modifiable hash table to iterate over.
    */
    Iterator(HashTbl & table) noexcept
      : table_ptr(&table), curr_idx(0), ordinal(-1)
    {
      reset_first();
    }

    /// A constant table is iterated through Const_Iterator.
    Iterator(const HashTbl &) = delete;

    /** @brief Deletes the current entry and advances to the next.

        Removes the current entry from the table. After deletion,
        the iterator is positioned at the next entry, or at the end if
        the entry was the last one.

        @throw std::overflow_error If not at a valid position.

        @warning After del(), the logical positions of subsequent
                 entries change.
    */
    void del()
    {
      ah_overflow_error_if(not has_curr())
        << "Overflow in del() of iterator";

      table_ptr->deallocate_bucket(&table_ptr->table[curr_idx]);
      // the last entry has no next one: looking for it went past the end
      if (ordinal == static_cast<std::ptrdiff_t>(table_ptr->size()))
        {
          curr_idx = static_cast<std::ptrdiff_t>(table_ptr->len);
          return;
        }

      while (table_ptr->table[++curr_idx].status != HashTbl::BUSY);
    }
  };

  /// Read-only iterator: the iterator of a constant table.
  using Const_Iterator = Aleph::Const_Iterator<Iterator>;

  /** @brief Returns a list containing all keys in the table.
      
      Creates and returns a DynList containing copies of all keys
      stored in the hash table.
      
      @return DynList<Key> containing all keys.
      
      @par Complexity: O(n) where n is the number of entries.
  */
  [[nodiscard]] DynList<Key> keys() const
  {
    return const_me()->template maps<Key> ([] (const Key & key) { return key; });
  }

  /** @brief Alias for keys().
      @return DynList<Key> containing all keys.
      @see keys()
  */
  [[nodiscard]] auto items() const { return keys(); }

  /** @brief Statistics about hash table performance.
      
      Contains metrics about bucket utilization and collision
      distribution, useful for analyzing hash function quality
      and table sizing decisions.
  */
  struct Stats
  {
    size_t num_busy = 0;     ///< Number of occupied buckets.
    size_t num_deleted = 0;  ///< Number of buckets marked as deleted.
    size_t num_empty = 0;    ///< Number of empty buckets.
    DynArray<size_t> lens;   ///< Distribution of probe sequence lengths.
    float avg = 0;           ///< Average probe sequence length.
    float var = 0;           ///< Variance of probe sequence lengths.
    size_t max_len = 0;      ///< Maximum probe sequence length.

    /** @brief Default constructor initializing max_len to minimum. */
    Stats() : max_len(std::numeric_limits<size_t>::min())
    {
      assert(lens.size() == 0);
    }
  };

  /** @brief Prints statistics to standard output.
      
      Displays formatted statistics including capacity, size,
      bucket states, load factor, and probe length distribution.
      
      @param stats Statistics object to print.
  */
  void print_stats(const Stats & stats) const
  {
    std::cout << "M             = " << this->capacity() << '\n'
              << "N             = " << this->size() << '\n'
              << "busy slots    = " << stats.num_busy << '\n'
              << "deleted slots = " << stats.num_deleted << '\n'
              << "empty slots   = " << stats.num_empty << '\n'
              << "alpha         = " << const_me()->current_alpha() << '\n'
              << "max length    = " << stats.max_len << '\n';
    for (size_t i = 0; i < stats.lens.size(); ++i)
      std::cout << "    " << i << " = " << stats.lens(i) << '\n';
  }

  /** @brief Returns the current load factor (alpha).
      
      The load factor is the ratio of stored entries to table capacity.
      A higher load factor means more efficient memory usage but
      potentially longer probe sequences.
      
      @return The load factor as N/capacity, or zero if the table has no
              buckets because a move took them.
  */
  [[nodiscard]] constexpr float current_alpha() const noexcept 
  {
    if (const_me()->len == 0) [[unlikely]]
      return 0;
    return 1.0f*const_me()->N/const_me()->len; 
  }
};


namespace hash_dry_detail
{
  /** @brief Frees a bucket that a hash table of lists was given and did not
      take.

      The insertion of a bucket may throw before it puts the bucket in a list
      of the table: without memory for the lists of a table that a move left
      without them, or for those of a linear table. Then nothing else holds
      the bucket. It may also throw afterwards, without memory to grow the
      table, and then the bucket is in the table, which owns it.

      @tparam Bucket The type of the bucket, which derives from Dlink through
      the node of its list.
      @param[in] bucket The bucket that the insertion that threw was given.
      @ingroup Hash
  */
  template <class Bucket>
  inline void free_bucket_not_taken(Bucket * bucket) noexcept
  {
    if (static_cast<Aleph::Dlink *>(bucket)->is_empty())
      delete bucket;
  }

  /** @brief Swaps the comparators of two hash tables.

      `std::swap()` asks for a type that can be moved. A comparator that
      can be copied and not moved, which `EqualityComparator` admits, is
      swapped through its copies: one copy construction and two copy
      assignments.

      @tparam Cmp The type of the comparators.
      @param[in,out] a A comparator.
      @param[in,out] b The other comparator.
      @note If a move or a copy throws, `std::terminate` is called, as in
      the moves of the tables.
      @ingroup Hash
  */
  template <class Cmp>
  inline void swap_compare(Cmp & a, Cmp & b) noexcept
  {
    if constexpr (std::is_move_constructible_v<Cmp>
                  and std::is_move_assignable_v<Cmp>)
      std::swap(a, b);
    else
      {
        Cmp t(a);
        a = b;
        b = t;
      }
  }
} // namespace hash_dry_detail

/** @brief CRTP mixin providing statistics and configuration for chained hash tables.
    
    This class provides statistics gathering and load factor configuration
    for hash tables using separate chaining (linked lists per bucket).
    It uses CRTP for static polymorphism.
    
    @tparam HashTbl The derived hash table class.
    
    @par Provided Operations:
    - stats() - Compute chain length statistics
    - print_stats() - Display statistics
    - set_lower_alpha() / set_upper_alpha() - Configure load factor thresholds
    - get_lower_alpha() / get_upper_alpha() - Query thresholds
    - get_with_resize() / set_with_resize() - Query or turn on and off
      the automatic resizing
    
    @see LhashTable
    @ingroup Hash
*/
template <class HashTbl>
class HashStats
{
  /** @brief Returns a pointer to the derived class (CRTP pattern).
      @return Pointer to this object cast to HashTbl*.
  */
  HashTbl * me() { return static_cast<HashTbl*>(this); }

  /** @brief Returns a const pointer to the derived class (CRTP pattern).
      @return Const pointer to this object cast to const HashTbl*.
  */
  const HashTbl * const_me() const { return static_cast<const HashTbl*>(this); }

public:

  /** @brief Statistics about chain length distribution.
      
      Contains metrics about how entries are distributed across
      chains (buckets), useful for analyzing hash function quality.
  */
  struct Stats
  {
    float avg;              ///< Average chain length.
    float var;              ///< Variance of chain lengths.
    DynArray<size_t> lens;  ///< Distribution: lens[i] = number of chains with length i.
  };

private:

  /** @brief Updates chain length histogram.
      @param lens The histogram array to update.
      @param i The chain length to record.
      @note touch() also extends lens.size() to i + 1, so every recorded
            length is inside the range that the statistics traverse. New
            entries start at zero.
  */
  static void update_stat_len(DynArray<size_t> & lens, size_t i)
  {
    lens.touch(i) += 1;
  }

  /** @brief Returns the length of the collision chain of bucket i.
      @param i Bucket index, smaller than capacity().
      @return Number of entries stored in bucket i.
      @note A lazily allocated table (a DynArray, as in linear hashing) may
            contain buckets that were never written. Such a bucket is empty,
            so it counts as zero instead of being read, which would throw.
  */
  size_t bucket_length(const size_t i) const
  {
    const auto & table = const_me()->table;
    Dlink * list;
    if constexpr (requires { table.test(i); })
      {
        list = table.test(i);
        if (list == nullptr)
          return 0;
      }
    else
      list = &table[i];

    size_t count = 0;
    for (typename HashTbl::BucketItor it(*list); it.has_curr(); it.next())
      ++count;
    return count;
  }

public:

  /** @brief Computes statistics about chain length distribution.
      
      Iterates through all buckets to compute the distribution
      of chain lengths, along with mean and variance.
      
      @return Stats object containing chain length statistics.

      @par Complexity: O(n + m) where n is entries and m is capacity.
      @note Buckets that a lazily allocated table never wrote count as
            empty chains; computing the statistics does not allocate them.
  */
  Stats stats() const
  {
    DynArray<size_t> lens;
    for (size_t i = 0; i < const_me()->capacity(); ++i)
      update_stat_len(lens, bucket_length(i));
    lens.reserve(lens.size());  // no unwritten gaps: every length is readable

    float avg = 0, sum = 0;
    for (size_t i = 0; i < lens.size(); ++i)
      {
        avg += lens(i)*i;
        sum += lens(i);
      }
    if (sum > 0) // a table without lists, as a moved-from one, has no chains
      avg /= sum;

    float var = 0;
    for (size_t i = 0; i < lens.size(); ++i)
      {
        float s = i - avg;
        var += lens(i)*s*s;
      }
    if (sum > 0)
      var /= sum;

    Stats stats;
    stats.avg = avg;
    stats.var = var;
    std::swap(lens, stats.lens);

    return stats;
  }

  /** @brief Prints statistics to standard output.
      
      Displays formatted statistics including capacity, size,
      busy slots, average chain length, standard deviation,
      load factor, and chain length distribution.
      
      @param stats Statistics object to print.
  */
  void print_stats(const Stats & stats) const
  {
    std::cout << "M          = " << const_me()->capacity() << '\n'
         << "N          = " << const_me()->size() << '\n'
         << "busy slots = " << const_me()->busy_slots_counter << '\n'
         << "Average    = " << stats.avg << '\n'
         << "Desv       = " << sqrt(stats.var) << '\n'
         << "alpha      = " << const_me()->current_alpha()
         << '\n';
    for (size_t i = 0; i < stats.lens.size(); ++i)
      std::cout << "    " << i << " = " << stats.lens(i) << '\n';
  }

  /** @brief Sets the upper load factor threshold.
      
      When the load factor exceeds this value, the table
      automatically grows (if auto-resize is enabled).
      
      @param _upper_alpha New upper threshold.
      @throw std::domain_error If _upper_alpha <= lower_alpha.
  */
  void set_upper_alpha(float _upper_alpha)
  {
    ah_domain_error_if(_upper_alpha <= me()->lower_alpha)
      << "upper_alpha lower than lower_alpha";

    me()->upper_alpha = _upper_alpha;
  }

  /** @brief Sets the lower load factor threshold.
      
      When the load factor drops below this value after a removal,
      the table automatically shrinks (if auto-resize is enabled).
      
      @param _lower_alpha New lower threshold.
      @throw std::domain_error If _lower_alpha >= upper_alpha.
  */
  void set_lower_alpha(float _lower_alpha)
  {
    ah_domain_error_if(_lower_alpha >= me()->upper_alpha)
      << "lower_alpha greater than upper_alpha";

    me()->lower_alpha = _lower_alpha;
  }

  /** @brief Returns the lower load factor threshold.
      @return The lower alpha threshold.
  */
  [[nodiscard]] constexpr float get_lower_alpha() const noexcept { return const_me()->lower_alpha; }

  /** @brief Returns the upper load factor threshold.
      @return The upper alpha threshold.
  */
  [[nodiscard]] constexpr float get_upper_alpha() const noexcept { return const_me()->upper_alpha; }

  /** @brief Returns whether the table resizes itself.
      @return true if the table grows and shrinks by itself.
  */
  [[nodiscard]] constexpr bool get_with_resize() const noexcept { return const_me()->with_resize; }

  /** @brief Turns the automatic resizing on or off.

      As with the thresholds, the change applies from the next insertion
      or removal on: turning it on does not resize the table at once.
      Turned off, the table keeps its capacity, and its lists get longer
      as keys come in.

      @param with_resize true for the table to grow and shrink by itself.
  */
  void set_with_resize(const bool with_resize) noexcept { me()->with_resize = with_resize; }
};


# endif // HASHDRY_H
