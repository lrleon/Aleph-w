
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


/** @file tpl_linHash.H
 *  @brief Linear hashing with chaining.
 *
 *  Hash table with linear expansion and separate chaining.
 *  Combines benefits of chaining and incremental growth.
 *
 *  ## Features
 *  - Incremental bucket splitting
 *  - Handles high load factors
 *  - No clustering
 *
 *  @see tpl_lhash.H Separate chaining that rebuilds the table to resize
 *  @see tpl_odhash.H Open addressing
 *  @ingroup Hash
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_LINHASH_H
# define TPL_LINHASH_H

# include <cstddef>
# include <iostream>
# include <new>
# include <primes.H>
# include <dlink.H>
# include <tpl_dynArray.H>
# include <tpl_dnode.H>
# include <htlist.H>
# include <hashDry.H>
# include <hash-fct.H>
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


using namespace Aleph;

namespace Aleph {

# define LINBUCKET_BODY(BUCKETNAME)                     \
                                                        \
  Dlink link;                                           \
                                                        \
public:                                                 \
                                                        \
 BUCKETNAME(const BUCKETNAME & bucket)                  \
   : Dnode<Key>(bucket) {}                              \
                                                        \
 BUCKETNAME() {}                                        \
                                                        \
 BUCKETNAME(const Key & key)                            \
   : Dnode<Key>(key) {}                                 \
                                                        \
 Key & get_key() noexcept { return this->get_data(); }  \
                                                        \
 Dlink * get_link() noexcept { return &link; }          \
                                                        \
 DLINK_TO_BASE(BUCKETNAME, link);


    /** Bucket without virtual destructor for a hash table with collision
        resolution by separate chaining.

        @param Key hash search key
        @see LhashTable
        @ingroup Hash
     */
    template <typename Key>
class LinHashBucket : public Dnode<Key>
{
  LINBUCKET_BODY(LinHashBucket);
};

    /** Bucket with virtual destructor for a hash table with collision
        resolution by separate chaining.

        @param Key hash search key
        @see LhashTable
        @ingroup Hash
     */
    template <typename Key>
class LinHashBucketVtl : public Dnode<Key>
{
  LINBUCKET_BODY(LinHashBucketVtl);

      /// virtual destructor.
  virtual ~LinHashBucketVtl() {}
};


   /** Generic linear hash table.

        Basically, a linear hash table is a hash table with collision
        resolution by separate chaining but with the difference that
        the table size increases dynamically to ensure that the load
        factor, typically called \f$\alpha\f$, is bounded between two
        lower and upper values, respectively.

        Internally, the table uses a dynamic array of type DynArray.
        This leads to memory savings for table entries that have not
        been written.

        This type is generic and is not intended to be used directly.
        Instead, use LinearHashTable or LinearHashTableVtl depending on
        whether you want buckets without or with a virtual destructor.

        @param Key the key type by which the table is indexed.
        @param BucketType the bucket type between LinHashBucket or
        LinHashBucketVtl.
        @param Cmp comparison class between keys.

        @see DynArray LinearHashTable LinearHashTableVtl
        @ingroup Hash
    */
  template <typename Key, template <class> class BucketType,
            class Cmp = Aleph::equal_to<Key>>
    requires EqualityComparator<Cmp, Key>
class GenLinearHashTable
    : public HashStats<GenLinearHashTable<Key, BucketType, Cmp>>
{
  friend class HashStats<GenLinearHashTable<Key, BucketType, Cmp>>;

public:

      /// The hash function type. Must return pseudo-random positive values,
      /// between zero and the largest possible number.
  using Hash_Fct     = std::function<size_t(const Key &)>;
  using Hash_Fct_Ptr = size_t (*) (const Key &);

  /// The bucket type.
  using Bucket = BucketType<Key>;

  using Key_Type = Key;

  using Item_Type = Key;

private:

  // The header of a list holds no key: only the buckets do. So the array
  // of the table builds, copies and swaps no key, and the table allocates
  // nothing for a list until a bucket goes into it
  using BucketList = Dlink;

  using BucketItor = typename Dnode<Key>::Iterator;

  static size_t multiply_by_two(size_t n) noexcept { return n << 1; }

  static size_t divide_by_two(size_t n) noexcept { return n >> 1; }

  DynArray<BucketList> table;
  Dlink                entries_list;

protected:

  Hash_Fct             hash_fct;
  Cmp                  cmp;

private:

  size_t               M; // Table size
  size_t               N; // Number of elements in the table
  size_t               busy_slots_counter; // Number of occupied entries
  bool                 remove_all_buckets; // Indicates if destructor should free
                                           // the buckets
  bool                 with_resize; // whether the table expands and contracts

protected:

  float upper_alpha; // upper load factor
  float lower_alpha; // lower load factor

private:

  size_t p; // index of the list being partitioned (or expanded)
  size_t l; // number of times the table has been doubled
  size_t MP; // stores the value p + M
  size_t MM; // product 2*M

protected:

  mutable size_t len;

private:

  // The index of the list of the keys whose hash is hash
  size_t list_index(const size_t hash) const noexcept
  {
    const auto i = hash % M;
    return i < p ? hash % MM : i;
  }

  size_t call_hash_fct(const Key & key) const
  {
    return list_index(hash_fct(key));
  }

  void expand()
  { // expand the table until load is below upper_alpha
    for (float alpha = current_alpha(); alpha >= upper_alpha; alpha = current_alpha())
      {
        BucketList * src_list_ptr = table.test(p);
        if (src_list_ptr != nullptr) // is table[p] written?
          if (not src_list_ptr->is_empty()) // is table[p] not empty?
            {
              BucketList * tgt_list_ptr = nullptr;

                  // traverse collision list and move buckets to table[p+M]
              for (BucketItor it(*src_list_ptr); it.has_curr(); /* nothing */)
                {
                  Bucket * bucket = static_cast<Bucket*>(it.get_curr());

                  it.next_ne(); // advance to the next element in the list

                  const Key & key = bucket->get_key();
                  const size_t i = hash_fct(key) % MM;
                  if (i == p) // does this key belong to table[p]?
                    continue; // yes ==> key stays in table[p] ==> next

                  if (tgt_list_ptr == nullptr)
                    tgt_list_ptr = &table.touch(MP);

                    // bucket does not belong to table[p] but to table[p+m] ==>
                    // remove bucket from table[i] and insert it in table[p+m]
                  bucket->del();
                  tgt_list_ptr->append(bucket);
                }

              if (src_list_ptr->is_empty()) // did table[p] become empty?
                --busy_slots_counter; // yes ==> one empty slot

              if (tgt_list_ptr != nullptr) // did some key go to table[p+M]?
                ++busy_slots_counter; // yes ==> one new busy slot
            }
        ++p;
        ++MP;
        if (p == M) // (p == 2*M) should the table size be doubled?
          {     // yes ==> change table size to 2*M
            ++l;   // Number of times the table has been doubled
            p = 0;
            MP = M = MM; // assign 2*M to them
            MM = multiply_by_two(MM);
          }
      }
  }

  // Contracts the table while its load is at or under lower_alpha. Merging
  // the last list into its buddy may allocate the buddy, which may throw
  // std::bad_alloc; that is done before the step changes anything, so the
  // table is then as the last complete step left it. Cutting the array at
  // the end of a step copies no key: the header of a list holds none.
  void contract()
  { // contract the table until load is below lower_alpha
    for (float alpha = current_alpha(); alpha <= lower_alpha and MP > len;
         alpha = current_alpha())
      {
        // the last list, table[MP - 1], goes into table[new_p]
        const size_t new_p = p == 0 ? divide_by_two(M) - 1 : p - 1;
        BucketList * src_list_ptr =
          MP - 1 < table.size() ? table.test(MP - 1) : nullptr;
        BucketList * tgt_list_ptr = nullptr;
        if (src_list_ptr != nullptr and not src_list_ptr->is_empty())
          tgt_list_ptr = &table.touch(new_p); // allocate table[new_p]

        if (p == 0) // should the table size be halved?
          {     // yes ==> update table size to M/2
            --l; // Number of times the table has been doubled decreases
            MM = M; // divide by two
            M = divide_by_two(M);
            p = M - 1;
          }
        else
          --p;   // no ==> just reduce index p

        --MP;
        assert(p == new_p);
        if (src_list_ptr != nullptr) // does entry for table[p+M] exist?
          {
            if (tgt_list_ptr != nullptr) // is table[p+M] not empty?
              {     // yes ==> merge the lists
                const bool tgt_was_busy = not tgt_list_ptr->is_empty();
                tgt_list_ptr->concat_list(src_list_ptr);
                if (tgt_was_busy) // otherwise table[p] takes its place
                  --busy_slots_counter; // table[p+M] became empty
              }
            table.cut_ne(MP); // eventually free memory of table[p+M]
          }
      }
  }

public:

  /** @brief Sets the hash function of an empty table.

      @param[in] fct The new hash function.
      @throws std::domain_error if the table is not empty: the buckets
      already stored would stay in the lists of the old function, where
      their keys may not be found, and linear hashing has no operation
      that places them again. The table then keeps its function.
  */
  void set_hash_fct(Hash_Fct fct)
  {
    ah_domain_error_if(not is_empty())
      << "LinearHashTable::set_hash_fct(): the table is not empty";
    hash_fct = std::move(fct);
  }

  /// @overload
  void set_hash_fct(Hash_Fct_Ptr fct)
  {
    ah_domain_error_if(not is_empty())
      << "LinearHashTable::set_hash_fct(): the table is not empty";
    hash_fct = Hash_Fct(fct);
  }

  Hash_Fct get_hash_fct() const noexcept { return hash_fct; }

  Cmp & get_compare() noexcept { return cmp; }

  const Cmp & get_compare() const noexcept { return cmp; }

  /// return the current table load
  float current_alpha() const noexcept { return static_cast<float>(1.0*N/MP); }

 protected:

  GenLinearHashTable(size_t __len, Hash_Fct __hash_fct, Cmp __cmp,
                     float __lower_alpha, float __upper_alpha,
                     bool __remove_all_buckets, bool __with_resize)
  : table(__len), hash_fct(__hash_fct), cmp(__cmp), M(__len), N(0),
      busy_slots_counter(0), remove_all_buckets(__remove_all_buckets),
      with_resize(__with_resize),
      upper_alpha(__upper_alpha), lower_alpha(__lower_alpha),
      p(0), l(0), MP(M), MM(multiply_by_two(M)), len(__len)
  {
    ah_length_error_if(M == 0) << "table's length is zero";

    ah_length_error_if(MM > table.max_size()) << "table's length too big";

    ah_domain_error_if(upper_alpha <= lower_alpha)
      << "upper alpha must be greater than lower alpha";
  }

 public:

  /** Instantiate a generic linear hash table.

      Instantiate a generic linear hash table of size `len`.

      @param[in] len initial and minimum table size.
      @param[in] hash_fct hash function.
      @param[in] cmp comparison functor for keys.
      @param[in] lower_alpha lower threshold at which the table should
      contract.
      @param[in] upper_alpha upper threshold at which the table should
      expand.
      @param[in] remove_all_buckets if true, then the table's buckets
      are freed. Otherwise, they remain intact. By default the value is true.
      @param[in] with_resize if true, the table will resize automatically
      based on load factors; set_with_resize() changes it later.

      @throw length_error if `len` is equal or greater than the maximum
      dimension allowed for a dynamic array.
      @throw domain_error if `upper_alpha` is less than or equal to
      `lower_alpha`.
      @throw bad_alloc if there is not enough memory
      @throw overflow_error if an overflow occurs from DynArray
      (caused by its internal calculations).
  */
  GenLinearHashTable(size_t       len                = Primes::DefaultPrime,
                     Hash_Fct_Ptr hash_fct           = Aleph::dft_hash_ptr_fct<Key>,
                     Cmp          cmp                = Cmp(),
                     float        lower_alpha        = hash_default_lower_alpha,
                     float        upper_alpha        = hash_default_upper_alpha,
                     bool         remove_all_buckets = true,
                     bool         with_resize        = true)
  : GenLinearHashTable(len, Hash_Fct(hash_fct), cmp,
                       lower_alpha, upper_alpha,
                       remove_all_buckets, with_resize) {}

  /** @brief Swaps this table with `other` in constant time.

      The buckets travel with everything that rules them: the hash
      function, the comparator, the load thresholds, the resizing policy
      and the state of the expansion.

      @param[in,out] other Table to swap with.
      @note A comparator that can be copied and not moved is swapped
      through its copies; if one of them throws, `std::terminate` is
      called.
  */
  void swap(GenLinearHashTable & other) noexcept
  {
    // Not std::swap(), which goes through a third array
    table.swap(other.table);
    entries_list.swap(other.entries_list);
    std::swap(hash_fct, other.hash_fct);
    hash_dry_detail::swap_compare(cmp, other.cmp);
    std::swap(M, other.M);
    std::swap(N, other.N);
    std::swap(busy_slots_counter, other.busy_slots_counter);
    std::swap(remove_all_buckets, other.remove_all_buckets);
    std::swap(with_resize, other.with_resize);
    std::swap(upper_alpha, other.upper_alpha);
    std::swap(lower_alpha, other.lower_alpha);
    std::swap(p, other.p);
    std::swap(l, other.l);
    std::swap(MP, other.MP);
    std::swap(MM, other.MM);
    std::swap(len, other.len);
  }


  /** @brief Empties the table: frees every bucket and gives the table its
      initial size.

      @throws none
      @note It copies no key: the header of a list holds none, so that
      cutting the array of the table, which resets the lists that leave
      it, cannot throw.
  */
  void empty() noexcept
  {
    while (not entries_list.is_empty())
      {
        Bucket * bucket = Bucket::dlink_to_base(entries_list.remove_first_ne());
        bucket->del();             // remove from the list in the array
        bucket->get_link()->del(); // remove from entries list
        delete bucket;
      }

    M = MP = len;
    MM = multiply_by_two(M);
    N = p = l = 0;
    busy_slots_counter = 0;
    try
      {
        table.cut_ne(len);
      }
    catch (...)
      {
        // cut_ne() is not declared noexcept; with lists without a key it
        // has nothing that throws
      }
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

  ~GenLinearHashTable()
  {
    if (remove_all_buckets)
      empty();
  }

  /** @brief Not copyable: the copy that the compiler would write copies
      the links of the lists, which would point to the buckets of the
      other table: destroying one table frees the buckets that the other
      one still holds.

      The table has no moves of its own either; `swap()` exchanges two
      tables in constant time.
  */
  GenLinearHashTable(const GenLinearHashTable &) = delete;

  /// Not copyable, for the same reason as the copy constructor.
  GenLinearHashTable & operator = (const GenLinearHashTable &) = delete;

private:

  // The bucket of list whose key is equivalent to key, which may be of
  // another type that the comparator compares with a Key
  template <typename SearchKey>
  Bucket *
  search_in_bucket_list(BucketList * list, const SearchKey & key) const
  {
    for (BucketItor it(*list); it.has_curr(); it.next_ne())
      {
        Bucket * bucket = static_cast<Bucket*>(it.get_curr());
        if (cmp (key, bucket->get_key()))
          return bucket;
      }

    return nullptr;
  }

public:

      /// Search for key in the linear hash table. Returns a pointer to
      /// the bucket containing key if it is found in the table;
      /// nullptr otherwise.
  Bucket * search(const Key & key) const noexcept
  {
    auto i = call_hash_fct(key);
    BucketList * list = table.test(i);
    if (list == nullptr) // Has table[i] ever been written?
      return nullptr; // No ==> element is not in the table

    if (list->is_empty())
      return nullptr;

    return search_in_bucket_list(list, key);
  }

protected:

  /** @brief Searches for a key of another type, without building a `Key`.

      For the derived classes whose keys hold what they search by, as
      DynMapHashTable, whose keys are pairs: it searches by the first
      member alone, so it neither copies that member nor builds a
      `Data`, which may allocate or throw.

      @param[in] hash_func the hash of `search_key`, which must be the hash
      that the table gives to the keys equivalent to `search_key`. It is
      taken by reference: a copy of a function object may allocate.
      @param[in] search_key what to search for; the comparator of the table
      must compare it with a `Key`.
      @return the bucket whose key is equivalent to `search_key`, or
      `nullptr` if there is none.
      @throws none: as search(), it requires that the hash function and the
      comparator do not throw.
  */
  template <typename HashFunc, typename SearchKey>
  Bucket * search_with_custom_hash(const HashFunc & hash_func,
                                   const SearchKey & search_key) const noexcept
  {
    BucketList * list = table.test(list_index(hash_func(search_key)));
    if (list == nullptr or list->is_empty())
      return nullptr;

    return search_in_bucket_list(list, search_key);
  }

public:

     /// Returns the number of elements in the table.
  const size_t & size() const noexcept { return N; }

      /// return true is table is empty
  bool is_empty() const noexcept { return N == 0; }

      /// Returns the table capacity.
  const size_t & capacity() const noexcept { return MP; }

      /// Returns the number of busy slots in the table.
  const size_t & busy_slots() const noexcept { return busy_slots_counter; }

      /// Returns the expansion level performed on the table.
  const size_t & expansions() const noexcept { return l; }

      /// Insert bucket in the table. Return bucket if bucket->get_key()
      /// is not in the table, nullptr otherwise
  Bucket * insert(Bucket * bucket)
  {
    const size_t i = call_hash_fct(bucket->get_key());
    BucketList & list = table.touch(i); // allocates memory for table[i]
    if (list.is_empty())
      ++busy_slots_counter;

    if (search_in_bucket_list(&list, bucket->get_key()) != nullptr)
      return nullptr; // duplicated key

    list.append(bucket);
    entries_list.append(bucket->get_link());
    ++N;
    if (with_resize)
      expand();

    return bucket;
  }

  Bucket * search_or_insert(Bucket * bucket)
  {
    const size_t i = call_hash_fct(bucket->get_key());
    BucketList & list = table.touch(i); // allocates memory for table[i]
    if (list.is_empty())
      ++busy_slots_counter;

    Bucket * p = search_in_bucket_list(&list, bucket->get_key());
    if (p != nullptr)
      return p; // duplicated key

    list.append(bucket);
    entries_list.append(bucket->get_link());
    ++N;
    if (with_resize)
      expand();

    return bucket;
  }

  /// Provided for generic programming compatibility
  size_t resize(size_t) noexcept { return MP; }

private:

  // This routine deletes bucket from hash table EXCEPT from
  // entries_list. The end of this routine is to dry the deletion and to
  // allow remove from other places; ofor instance, from the del()
  // method of Iterator class
  Bucket * remove_bucket(Bucket * bucket) noexcept
  {
    assert(bucket != nullptr);
    assert(search(bucket->get_key()) == bucket);

    Bucket * next = static_cast<Bucket*>(bucket->get_next());

    bucket->del();             // remove from collision list

    if (next->is_empty()) // collision list empty?
      --busy_slots_counter; // yes ==> one empty slot

    --N;
    if (with_resize)
      try
        {
          contract();
        }
      catch (...) // std::bad_alloc (see contract())
        {
          // the table keeps the capacity of the last complete step
        }

    return bucket;
  }

public:

  /** @brief Removes `bucket` from the table, without freeing it.

      @param[in] bucket the bucket to remove.
      @return `bucket`.
      @throws none
      @pre `bucket` is in the table; it is not checked.
      @note The table may contract afterwards, which may need memory. If
      there is none, the table keeps the capacity of the last complete
      step of the contraction, so the removal never ends the program.
  */
  Bucket * remove(Bucket * bucket) noexcept
  {
    bucket->get_link()->del(); // remove from entries_list
    return remove_bucket(bucket);
  }

  void print()
  {
    for (size_t i = 0; i < MP; ++i)
      {
        std::cout << "table[" << i << "] = [ ";

        if (table.exist(i))
          {
            BucketList & list = table.access(i);

            if (not list.is_empty())
              for (BucketItor it(list); it.has_curr(); it.next_ne())
                {
                  Bucket * bucket = static_cast<Bucket*>(it.get_curr());
                  const Key & key = bucket->get_key();
                  std::cout << key << ",";
                }
          }
        std::cout << "]" << '\n';
      }
  }

  class Iterator : public Dlink::Iterator
  {
  private:

    GenLinearHashTable * hash_table = nullptr;
    std::ptrdiff_t pos = 0;

  public:

       /// The set type being iterated over.
    using Set_Type = GenLinearHashTable;

      /// The element type returned by get_curr().
    using Item_Type = Bucket *;

        /// Instantiate an iterator over the hash table.
    Iterator(const GenLinearHashTable & table) noexcept
      : Dlink::Iterator(const_cast<Dlink &>(table.entries_list)),
        hash_table(& const_cast<GenLinearHashTable &>(table))
    {
      // Empty
    }

        /// Instantiate an empty iterator.
    Iterator() noexcept { /* Empty */ }

    Bucket * get_curr_ne() noexcept
    {
      return Bucket::dlink_to_base(this->Dlink::Iterator::get_curr_ne());
    }

        /// Return the current bucket.
    Bucket * get_curr()
    {
      return Bucket::dlink_to_base(this->Dlink::Iterator::get_curr());
    }

    Bucket * del()
    {
      Bucket * bucket = Bucket::dlink_to_base(this->Dlink::Iterator::del());
      return (Bucket *) hash_table->remove_bucket(bucket);
    }

    void next_ne() noexcept
    {
      this->Dlink::Iterator::next_ne();
      pos++;
    }

    void next()
    {
      this->Dlink::Iterator::next();
      pos++;
    }

    /** @brief Moves the iterator to the previous bucket.

        @throw std::underflow_error if there is no current bucket.
    */
    void prev()
    {
      this->Dlink::Iterator::prev();
      pos--;
    }

    /** @brief Moves the iterator to the previous bucket, without checking
        that there is a current one.

        @pre has_curr().
    */
    void prev_ne() noexcept
    {
      this->Dlink::Iterator::prev_ne();
      pos--;
    }

    /// Puts the iterator on the first bucket, at the position zero.
    void reset_first() noexcept
    {
      this->Dlink::Iterator::reset_first();
      pos = 0;
    }

    /// Puts the iterator on the last bucket, at the position of the count
    /// of buckets minus one, which is -1 in an empty table.
    void reset_last() noexcept
    {
      this->Dlink::Iterator::reset_last();
      pos = static_cast<std::ptrdiff_t>(hash_table->size()) - 1;
    }

    /// Puts the iterator past the last bucket, at the position of the
    /// count of buckets.
    void end() noexcept
    {
      this->Dlink::Iterator::end();
      pos = static_cast<std::ptrdiff_t>(hash_table->size());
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
    std::ptrdiff_t get_pos() const noexcept { return pos; }
  };
};


    /** Linear hash table with buckets without virtual destructor.

        Basically, a linear hash table is a hash table with collision
        resolution by separate chaining but with the difference that
        the table size increases dynamically to ensure that the load
        factor, typically called \f$\alpha\f$, is bounded between two
        lower and upper values, respectively.

        Internally, the table uses a dynamic array of type DynArray.
        This leads to memory savings for table entries that have not
        been written.

        @param Key the key type by which the table is indexed.
        @param Cmp comparison class between keys.

        @see DynArray LinearHashTableVtl
        @ingroup Hash
    */
template <typename Key, class Cmp = Aleph::equal_to<Key>>
using LinearHashTable = GenLinearHashTable<Key, LinHashBucket, Cmp>;


    /** Linear hash table with virtual destructor in its buckets.

        Basically, a linear hash table is a hash table with collision
        resolution by separate chaining but with the difference that
        the table size increases dynamically to ensure that the load
        factor, typically called \f$\alpha\f$, is bounded between two
        lower and upper values, respectively.

        Internally, the table uses a dynamic array of type DynArray.
        This leads to memory savings for table entries that have not
        been written.

        @param Key the key type by which the table is indexed.
        @param Cmp comparison class between keys.

        @see DynArray LinearHashTable
        @ingroup Hash
    */
  template <typename Key, class Cmp = Aleph::equal_to<Key>>
using LinearHashTableVtl = GenLinearHashTable<Key, LinHashBucketVtl, Cmp>;


} // end namespace Aleph

# ifdef NBACKUP
# define N NBACKUP
# undef NBACKUP
# endif

# ifdef MBACKUP
# define M MBACKUP
# undef MBACKUP
# endif

# endif // TPL_LINHASH_H
