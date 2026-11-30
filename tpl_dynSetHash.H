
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


/** @file tpl_dynSetHash.H
 *  @brief Dynamic set implementations based on hash tables.
 *
 *  This file provides `DynSetHash` and related hash-based set implementations
 *  offering O(1) average-case insertion, deletion, and search. Multiple hash
 *  table variants are supported including linear probing and separate chaining.
 *
 *  @ingroup Sets
 *  @author Leandro Rabindranath León
 *  @ingroup Hash
 */

# ifndef TPL_DYNSETHASH_H
# define TPL_DYNSETHASH_H

# include <algorithm>
# include <typeinfo>
# include <type_traits>
# include <utility>
# include <ahDry.H>
# include <ahIterator.H>
# include <primes.H>
# include <htlist.H>
# include <tpl_dynArray.H>
# include <tpl_dynMapOhash.H>
# include <tpl_dynLhash.H>
# include <tpl_linHash.H>
# include <ah-concepts.H>


namespace Aleph
{
  /** Self-adjusting dynamic hash table

      DynHashTable<Key> implements a linear, dynamic hash table where the user
      does not need to worry about the table size; it is automatically adjusted
      according to load-factor thresholds defined at construction time.

      @param Key The domain type used to index the table.

      @see LinearHashTable
      @ingroup Hash
  */
  template <typename Key,
            template <typename, class> class HashTable = LhashTable,
            class Cmp = Aleph::equal_to<Key>>
    requires EqualityComparator<Cmp, Key>
  class DynHashTable
      : public HashTable<Key, Cmp>,
        public GenericTraverse<DynHashTable<Key, HashTable, Cmp>>,
        public LocateFunctions<DynHashTable<Key, HashTable, Cmp>, Key>,
        public FunctionalMethods<DynHashTable<Key, HashTable, Cmp>, Key>,
        public GenericKeys<DynHashTable<Key, HashTable, Cmp>, Key>,
        public EqualToMethod<DynHashTable<Key, HashTable, Cmp>>,
        public StlAlephIterator<DynHashTable<Key, HashTable, Cmp>>
  {
  protected:
    using Base = HashTable<Key, Cmp>;

    using Bucket = typename HashTable<Key, Cmp>::Bucket;

  public:
    /// Hash function type.
    using Hash_Fct = typename Base::Hash_Fct;

    using Hash_Fct_Ptr = typename Base::Hash_Fct_Ptr;

    using Key_Type = Key;

    using Item_Type = Key;

    /** Creates a dynamic linear hash table.

        @param[in] hash_fct Hash function.
        @param cmp Key comparison functor.
        @param[in] len Initial and minimum table size. The table will never
        shrink below this value.
        @param[in] lower_alpha Lower load threshold; the table shrinks when the
        load factor goes below this value.
        @param[in] upper_alpha Upper load threshold; the table grows when the
        load factor goes above this value.
    */
    DynHashTable(size_t len = Primes::DefaultPrime,
                 Hash_Fct_Ptr hash_fct = Aleph::dft_hash_ptr_fct<Key>,
                 Cmp cmp = Cmp(),
                 float lower_alpha = hash_default_lower_alpha,
                 float upper_alpha = hash_default_upper_alpha)
      : Base(len, hash_fct, cmp, lower_alpha, upper_alpha, true, true)
    {
      // empty
    }

    DynHashTable(size_t len, Hash_Fct hash_fct, Cmp cmp,
                 float lower_alpha, float upper_alpha)
      : Base(len, hash_fct, cmp, lower_alpha, upper_alpha, true, true)
    {
      // empty
    }

  private:
    void copy(const DynHashTable & other)
    {
      for (typename Base::Iterator it(other); it.has_curr(); it.next_ne())
        {
          auto *bucket = static_cast<Bucket *>(it.get_curr());
          insert(bucket->get_key());
        }
    }

  public:
    /** Copy constructor.

        Creates a copy with the same table size as the original. This preserves
        the performance characteristics and avoids the overhead of recalculating
        an optimal size.

        @note The copy will have the same table size (len) as the original, even
        if the original has been expanded and then shrunk through deletions. This
        may temporarily use more memory than strictly necessary, but the dynamic
        resizing will adjust the size automatically as elements are added or removed.
        The copy resizes itself if the original does (see set_with_resize()).

        @note The const_cast on get_compare() is necessary because the base
        class's get_compare() method is not marked const. This is a limitation
        of the base HashTable class.

        @note The copy of a table that a move left without lists has those
        of the default capacity.
    */
    DynHashTable(const DynHashTable & other)
      : Base(other.len == 0 ? Primes::DefaultPrime : other.len, other.hash_fct,
             const_cast<DynHashTable &>(other).get_compare(),
             other.lower_alpha, other.upper_alpha, true,
             other.get_with_resize())
    {
      copy(other);
    }

    /** @brief Move constructor over a table that a move of its own takes,
        as the one of chained lists (DynSetLhash): takes the lists and the
        keys of `other`.

        @param[in,out] other The table to move from. It is left empty and
        without lists, with capacity zero, and it keeps its hash function,
        its comparator, its load thresholds and its resizing policy. It
        is still usable: the first insertion gives it the lists of the
        default capacity.
        @note It allocates nothing: `other` is not given the lists of a
        table of its capacity, which could not be allocated without
        memory.
    */
    DynHashTable(DynHashTable && other) noexcept
      requires std::is_nothrow_move_constructible_v<Base>
      : Base(std::move(static_cast<Base &>(other)))
    {
      // empty
    }

    /** @brief Move constructor over a table that no move of its own
        takes, as the linear one (DynSetLinHash): builds an empty table
        of the capacity of `other` and swaps them.

        @param[in,out] other The table to move from. It is left empty,
        with its capacity, its hash function, its comparator and its load
        thresholds, and it resizes itself.
        @note On the linear table of the library (`LinearHashTable`), the
        table that is built allocates nothing and builds no key: its
        array makes its directory when it first writes, and the header of
        a list holds no key. The hash function and the comparator are
        copied, so that `other` keeps its own. A hash function that does
        not fit in the buffer of a `std::function` is copied in the heap,
        and the copy of a comparator may allocate or throw too, in this
        constructor that is noexcept: what they throw ends the program.
    */
    DynHashTable(DynHashTable && other) noexcept
      requires (not std::is_nothrow_move_constructible_v<Base>)
      : Base(other.len, other.hash_fct, other.get_compare(),
             other.lower_alpha, other.upper_alpha, true, true)
    {
      this->swap(other);
    }

    Special_Ctors(DynHashTable, Key);

    ~DynHashTable()
    {
      this->empty();
    }

    /** @brief Empties the container. 
        
        @throws none
        @see empty()
    */
    void clear() { this->empty(); }

    /// Return true if the key exists in the table
    /** @brief Checks if a key exists in the table.
        
        @param[in] key key to search for.
        @return true if key is present, false otherwise.
        @throws none
    */
    bool contains(const Key & key) const noexcept { return Base::contains(key); }

    /** @brief Checks if the container is empty.
        
        @return true if empty, false otherwise.
        @throws none
    */
    bool is_empty() const noexcept { return this->Base::is_empty(); }

    /** @brief Copy assignment.

        Leaves this table as a copy of `other`: the same keys, hash
        function, comparator and load thresholds.

        @param[in] other Table to copy.
        @return A reference to this table.
        @throw std::bad_alloc If there is no memory for the copy. This table
               is left as it was.
    */
    DynHashTable &operator =(const DynHashTable & other)
    {
      if (this == &other)
        return *this;

      DynHashTable tmp(other);
      this->swap(tmp);

      return *this;
    }

    DynHashTable &operator =(DynHashTable && other) noexcept
    {
      if (this == &other)
        return *this;

      this->empty();
      this->swap(other);
      return *this;
    }

  protected:
    // The table takes the bucket, or it is freed: when the key is in the
    // table already, and when the insertion throws before the bucket is
    // in a list
    Key * insert_bucket(Bucket *bucket)
    {
      Bucket *ret_val = nullptr;
      try
        {
          ret_val = static_cast<Bucket *>(this->Base::insert(bucket));
        }
      catch (...)
        {
          hash_dry_detail::free_bucket_not_taken(bucket);
          throw;
        }

      if (ret_val == nullptr) // is the key in the table?
        { // yes! ==> free bucket
          delete bucket;
          return nullptr;
        }

      return &ret_val->get_key();
    }

    // As insert_bucket(), for a search that inserts the key if it is not
    // in the table
    std::pair<Key *, bool> search_or_insert_bucket(Bucket *bucket)
    {
      Bucket *ret_val = nullptr;
      try
        {
          ret_val = static_cast<Bucket *>(this->Base::search_or_insert(bucket));
        }
      catch (...)
        {
          hash_dry_detail::free_bucket_not_taken(bucket);
          throw;
        }

      if (ret_val != bucket) // is the key in the table?
        { // yes! ==> free bucket
          delete bucket;
          return {&ret_val->get_key(), true};
        }

      return {&ret_val->get_key(), false};
    }

  public:
    /// Inserts key into the hash set. Returns a pointer to the stored key if
    /// it was inserted, or nullptr if the key was not inserted.
    Key * insert(const Key & key)
    {
      return insert_bucket(new Bucket(key));
    }

    Key * insert(Key && key)
    {
      return insert_bucket(new Bucket(std::forward<Key>(key)));
    }

    Key * search_or_insert(const Key & key)
    {
      return get<0>(search_or_insert_bucket(new Bucket(key)));
    }

    Key * search_or_insert(Key && key)
    {
      return get<0>(search_or_insert_bucket(new Bucket(std::forward<Key>(key))));
    }

    // Returns true if key is already in the table. Otherwise, inserts key and
    // returns false.
    std::pair<Key *, bool> contains_or_insert(const Key & key)
    {
      return search_or_insert_bucket(new Bucket(key));
    }

    std::pair<Key *, bool> contains_or_insert(Key && key)
    {
      return search_or_insert_bucket(new Bucket(std::forward<Key>(key)));
    }

    Key * add(const Key & key)
    {
      return insert_bucket(new Bucket(key));
    }

    Key * add(Key && key)
    {
      return insert_bucket(new Bucket(std::forward<Key>(key)));
    }

    Key * append(const Key & key)
    {
      return insert_bucket(new Bucket(key));
    }

    Key * append(Key && key)
    {
      return insert_bucket(new Bucket(std::forward<Key>(key)));
    }

    /** Searches for a key in the hash table.

        @param[in] key the key to search for
        @return pointer to the key if found, nullptr otherwise
        @note This method is noexcept if the hash function and comparison
        function do not throw exceptions.
    */
    Key * search(const Key & key) noexcept
    {
      auto *bucket = static_cast<Bucket *>(this->Base::search(key));
      return bucket != nullptr ? &bucket->get_key() : nullptr;
    }

    /// \overload
    /// A pointer to const.
    const Key * search(const Key & key) const noexcept
    {
      auto *bucket = static_cast<Bucket *>(this->Base::search(key));
      return bucket != nullptr ? &bucket->get_key() : nullptr;
    }

    /** Checks if a key exists in the hash table.

        @param[in] key the key to check
        @return true if the key exists, false otherwise
    */
    bool has(const Key & key) const noexcept
    {
      return this->Base::search(key) != nullptr;
    }

    const Key &find(const Key & key) const
    {
      auto *bucket = static_cast<Bucket *>(this->Base::search(key));
      ah_domain_error_if(bucket == nullptr) << "Key not found in hash";

      return bucket->get_key();
    }

    Key &find(const Key & key)
    {
      auto *bucket = static_cast<Bucket *>(this->Base::search(key));

      ah_domain_error_if(bucket == nullptr) << "Key not found in hash";

      return bucket->get_key();
    }

  protected:
    static Bucket * key_to_bucket(Key *key)
    {
      return static_cast<Bucket *>(Dnode<Key>::data_to_node(*key));
    }

  public:
    /** Removes a key from the hash table using its pointer.

        @warning The key pointer MUST be obtained from a previous call to
        insert() or search(). Passing any other pointer will result in
        undefined behavior and likely cause a segmentation fault.

        This method uses pointer arithmetic to recover the bucket containing
        the key, which only works if the pointer truly points to a key
        stored inside the hash table.

        @param[in] key pointer to the key to remove (must come from insert/search)

        @see remove(const Key &) for a safer alternative that searches by value
    */
    void remove(Key *key)
    {
      Bucket *bucket = key_to_bucket(key);
      this->Base::remove(bucket);
      delete bucket;
    }

    Key remove(const Key & key)
    {
      auto *bucket = static_cast<Bucket *>(this->Base::search(key));
      ah_domain_error_if(bucket == nullptr) << "Key not found in hash table";

      this->Base::remove(bucket);
      auto ret_val = bucket->get_key();
      delete bucket;
      return ret_val;
    }

    class Iterator : public Base::Iterator
    {
    public:
      using Item_Type = Key;

      using Set_Type = DynHashTable;

      /// Default constructor creates an "end" iterator
      Iterator() noexcept = default;

      /// Iterator on the modifiable table `table`.
      Iterator(DynHashTable & table) : Base::Iterator(table) {}

      /// A constant table is iterated through Const_Iterator.
      Iterator(const DynHashTable &) = delete;

      Key &get_curr_ne() noexcept
      {
        return this->Base::Iterator::get_curr_ne()->get_key();
      }

      const Key &get_curr_ne() const noexcept
      {
        return const_cast<Iterator *>(this)->get_curr_ne();
      }

      const Key &get_curr() const
      {
        return const_cast<Iterator *>(this)->get_curr();
      }

      Key &get_curr()
      {
        return this->Base::Iterator::get_curr()->get_key();
      }

      void del() { delete this->Base::Iterator::del(); }
    };

    /// Read-only iterator: the iterator of a constant table.
    using Const_Iterator = Aleph::Const_Iterator<Iterator>;

    const Key &get_first() const
    {
      return this->get_it().get_curr();
    }

    Key &get_first()
    {
      return this->get_it().get_curr();
    }

    const Key &get_last() const
    {
      auto it = this->get_it();
      it.reset_last();
      return it.get_curr();
    }

    Key &get_last()
    {
      auto it = this->get_it();
      it.reset_last();
      return it.get_curr();
    }
  };

  /**

     @ingroup Hash
  */
  template <typename Key, class Cmp = Aleph::equal_to<Key>>
    requires EqualityComparator<Cmp, Key>
  struct DynSetLhash : public DynHashTable<Key, LhashTable, Cmp>
  {
    typedef DynHashTable<Key, LhashTable, Cmp> Base;
    using Base::Base;
    Derived_Build(DynSetLhash);
  };

  /**

     @ingroup Hash
  */
  template <typename Key, class Cmp = Aleph::equal_to<Key>>
    requires EqualityComparator<Cmp, Key>
  struct DynSetLinHash : public DynHashTable<Key, LinearHashTable, Cmp>
  {
    typedef DynHashTable<Key, LinearHashTable, Cmp> Base;
    using Base::Base;
    Derived_Build(DynSetLinHash);
  };

  /**

     @ingroup Hash
  */
  template <typename Key, class Cmp = Aleph::equal_to<Key>>
  using DynSetHash = DynHashTable<Key, LhashTable, Cmp>;

  /**

     @ingroup Hash
  */
  template <typename Key, typename Data,
            template <class, class> class HashTable = LhashTable,
            class Cmp = Aleph::equal_to<Key>>
    requires EqualityComparator<Cmp, Key>
  class DynMapHashTable
      : public DynHashTable<std::pair<Key, Data>,
                            HashTable, Dft_Pair_Cmp<Key, Data, Cmp>>
  {
    using Pair = std::pair<Key, Data>;

    using Base =
    DynHashTable<std::pair<Key, Data>, HashTable, Dft_Pair_Cmp<Key, Data, Cmp>>;

    using Bucket = typename Base::Bucket;

  public:
    using Hash_Fct = std::function<size_t(const Key &)>;
    using Hash_Fct_Ptr = size_t (*)(const Key &);

  private:
    // The hash function of the keys, which the table applies to the first
    // member of each pair: search() finds a pair by it, without building
    // one. It is no_key_hash() after set_hash_fct() takes a function of
    // pairs, which gives no hash of a key alone
    Hash_Fct_Ptr original_hash_fct;

    // The hash of the keys while the table has a function of pairs. It
    // sends the search by the key to the list 0, which finds a pair only
    // if it is there; a miss then searches for a pair built from the key,
    // as the table places them. The search by the key, which is what the
    // maps do, so checks nothing while it finds pairs
    static size_t no_key_hash(const Key &) noexcept { return 0; }

    // Whether a search by a key that comes as K (const Key &, or Key for
    // the searches that take an rvalue) cannot throw. The search by the
    // hash of the keys builds nothing; after set_hash_fct() takes a
    // function of pairs, the search builds one from the key and a Data
    // built by default. A Data with no default constructor leaves only the
    // first search: set_hash_fct() then takes no function of pairs. The
    // members of the pair are checked apart, as libstdc++ 11 does not
    // declare the constructors of std::pair noexcept
    template <typename K>
    static constexpr bool nothrow_search =
      not std::is_default_constructible_v<Data> or
      (std::is_nothrow_constructible_v<Key, K> and
       std::is_nothrow_default_constructible_v<Data> and
       std::is_nothrow_move_constructible_v<Data>);

    // Whether the hash table can search by Key alone, without building a
    // Pair (and so without requiring a default-constructible Data). It is a
    // function, not a static data member: a function body is a
    // complete-class context, where DynMapHashTable is complete, while the
    // initializer of a static data member is not. MSVC evaluates such an
    // initializer while the class is still incomplete, so the member access
    // below failed there and the search fell back to Pair(key, Data()).
    static constexpr bool has_search_with_custom_hash() noexcept
    {
      return requires(const DynMapHashTable *self, Hash_Fct_Ptr hf, const Key & k)
        {
          self->search_with_custom_hash(hf, k);
        };
    }

  public:
    static Data &get_data(const Key & key)
    {
      return key_to_pair<Key, Data>(&const_cast<Key &>(key))->second;
    }

    static const Key &get_key(Data *data_ptr)
    {
      return data_to_pair<Key, Data>(data_ptr)->first;
    }

    using Value_Type = Data;

    // using Base::Base;  // no more need. But I don't remember why I put it
    using Base::insert; // in this way, insert with a pair is exported

    Derived_Build(DynMapHashTable);
    using Iterator = typename Base::Iterator;

    DynMapHashTable(size_t len = Primes::DefaultPrime,
                    Hash_Fct_Ptr hash_fct = dft_hash_ptr_fct<Key>,
                    Cmp cmp = Cmp(),
                    float lower_alpha = hash_default_lower_alpha,
                    float upper_alpha = hash_default_upper_alpha)
      : Base(len, hash_fct_detail::map_hash_of<Key, Data>(hash_fct),
             Dft_Pair_Cmp<Key, Data, Cmp>(cmp), lower_alpha, upper_alpha),
        original_hash_fct(hash_fct) {}

    /// Copy constructor: the same pairs and the same configuration.
    DynMapHashTable(const DynMapHashTable &) = default;

    /// Move constructor: takes the pairs of the other map, which is left
    /// empty and keeps its configuration.
    DynMapHashTable(DynMapHashTable &&) noexcept = default;

    /// Copy assignment: the same pairs and the same configuration.
    DynMapHashTable &operator =(const DynMapHashTable &) = default;

    /** @brief Move assignment.

        Takes the pairs and the configuration of `other`.

        @param[in,out] other Map to take the pairs from. It is left empty
        and with the configuration that this map had.
        @return A reference to this map.
    */
    DynMapHashTable &operator =(DynMapHashTable && other) noexcept
    {
      Base::operator =(std::move(other));
      std::swap(original_hash_fct, other.original_hash_fct);
      return *this;
    }

    /** @brief Swaps this map with `other` in constant time.

        The pairs travel with their hash function, so each map keeps
        finding its keys.

        @param[in,out] other Map to swap with.
    */
    void swap(DynMapHashTable & other) noexcept
    {
      Base::swap(other);
      std::swap(original_hash_fct, other.original_hash_fct);
    }

    /** @brief Sets the hash function of the keys.

        The map places and finds its pairs by the hash of their keys, as
        with the function given to the constructor, so search() goes on
        building nothing. On a map that is not empty, the table places the
        pairs again with it, or throws, as its set_hash_fct() does.

        @param[in] fct The hash function of the keys.
        @throws std::domain_error over a linear hash table (DynMapLinHash)
        that is not empty, which cannot place its pairs again, and
        std::bad_alloc if there is no memory for the function or to place
        the pairs again; the map then keeps its function and its pairs.
    */
    void set_hash_fct(Hash_Fct_Ptr fct)
    {
      Base::set_hash_fct(hash_fct_detail::map_hash_of<Key, Data>(fct));
      original_hash_fct = fct;
    }

    /** @brief Sets a hash function of the pairs, as the table takes it.

        A function of pairs gives no hash of a key alone, so from then on
        search() builds a pair from the key and a Data built by default, as
        the table places them; set_hash_fct() with a function of the keys
        searches again without building anything. On a map that is not
        empty, the table places the pairs again with it, or throws, as its
        set_hash_fct() does.

        @param[in] fct The hash function of the pairs.
        @throws std::domain_error over a linear hash table (DynMapLinHash)
        that is not empty, and std::bad_alloc if there is no memory to
        place the pairs again; the map then keeps its function and its
        pairs.
    */
    void set_hash_fct(typename Base::Hash_Fct fct)
      requires std::is_default_constructible_v<Data>
    {
      Base::set_hash_fct(std::move(fct));
      original_hash_fct = no_key_hash;
    }

    /// @overload
    void set_hash_fct(typename Base::Hash_Fct_Ptr fct)
      requires std::is_default_constructible_v<Data>
    {
      Base::set_hash_fct(fct);
      original_hash_fct = no_key_hash;
    }

    /// Inserts into the hash map the pair (key, record) indexed by key.
    /// Returns a pointer to the pair stored inside the table.
    /// Throws bad_alloc if there is not enough memory.
    Pair * insert(const Key & key, const Data & data)
    {
      return this->insert_bucket(new typename Base::Bucket(Pair(key, data)));
    }

    Pair * insert(const Key & key, Data && data)
    {
      return this->insert_bucket
          (new typename Base::Bucket(Pair(key, std::forward<Data>(data))));
    }

    Pair * insert(Key && key, Data && data)
    {
      return this->insert_bucket
          (new typename Base::Bucket(Pair(std::forward<Key>(key), std::forward<Data>(data))));
    }

    Pair * insert(Key && key, const Data & data)
    {
      return this->insert_bucket
          (new typename Base::Bucket(Pair(std::forward<Key>(key), data)));
    }

  private:

    // The search for a pair built from key, as the table places them:
    // after set_hash_fct() takes a function of pairs, which gives no hash
    // of a key alone, or over a table that cannot search by the key alone.
    // Out of line and cold, so that the search by the key, which builds
    // nothing, stays as short as it was
    template <typename K>
    [[gnu::noinline, gnu::cold]]
    const Pair * search_by_pair(K && key) const noexcept(nothrow_search<K>)
    {
      return Base::search(Pair(std::forward<K>(key), Data()));
    }

  public:

    /** @brief Searches for the pair whose key is `key`.

        It finds the pair by the hash of the keys, so it builds nothing: no
        copy of the key and no Data, which then need not have a default
        constructor. After set_hash_fct() takes a function of pairs, which
        gives no hash of a key alone, it searches for a pair built from
        `key` and a Data built by default, as the table places them.

        @param[in] key The key to search for.
        @return A pointer to the pair, or `nullptr` if there is none.
        @throws Only after set_hash_fct() took a function of pairs, what
        building that pair throws: the copy of `key` or the default
        constructor of Data. As the search of the table, it requires that
        the hash function and the comparator do not throw.
    */
    // Always inline, as the four searches: Clang leaves the search over a
    // linear table out of line once it checks a miss, and then pays a
    // call on every search
    [[gnu::always_inline]]
    Pair * search(const Key & key) noexcept(nothrow_search<const Key &>)
    {
      if constexpr (has_search_with_custom_hash())
        {
          auto *bucket = static_cast<Bucket *>(
            this->search_with_custom_hash(original_hash_fct, key));
          if (bucket != nullptr)
            return &bucket->get_key();

          if constexpr (std::is_default_constructible_v<Data>)
            if (original_hash_fct == no_key_hash) [[unlikely]]
              return const_cast<Pair *>(search_by_pair(key));
          return nullptr;
        }
      else
        return const_cast<Pair *>(search_by_pair(key));
    }

    /// @overload
    [[gnu::always_inline]]
    const Pair * search(const Key & key) const noexcept(nothrow_search<const Key &>)
    {
      if constexpr (has_search_with_custom_hash())
        {
          auto *bucket = static_cast<Bucket *>(
            this->search_with_custom_hash(original_hash_fct, key));
          if (bucket != nullptr)
            return &bucket->get_key();

          if constexpr (std::is_default_constructible_v<Data>)
            if (original_hash_fct == no_key_hash) [[unlikely]]
              return search_by_pair(key);
          return nullptr;
        }
      else
        return search_by_pair(key);
    }

    /// @overload
    /// The pair that it builds after set_hash_fct() took a function of
    /// pairs moves `key`.
    [[gnu::always_inline]]
    Pair * search(Key && key) noexcept(nothrow_search<Key>)
    {
      if constexpr (has_search_with_custom_hash())
        {
          auto *bucket = static_cast<Bucket *>(
            this->search_with_custom_hash(original_hash_fct, key));
          if (bucket != nullptr)
            return &bucket->get_key();

          if constexpr (std::is_default_constructible_v<Data>)
            if (original_hash_fct == no_key_hash) [[unlikely]]
              return const_cast<Pair *>(search_by_pair(std::move(key)));
          return nullptr;
        }
      else
        return const_cast<Pair *>(search_by_pair(std::move(key)));
    }

    /// @overload
    [[gnu::always_inline]]
    const Pair * search(Key && key) const noexcept(nothrow_search<Key>)
    {
      if constexpr (has_search_with_custom_hash())
        {
          auto *bucket = static_cast<Bucket *>(
            this->search_with_custom_hash(original_hash_fct, key));
          if (bucket != nullptr)
            return &bucket->get_key();

          if constexpr (std::is_default_constructible_v<Data>)
            if (original_hash_fct == no_key_hash) [[unlikely]]
              return search_by_pair(std::move(key));
          return nullptr;
        }
      else
        return search_by_pair(std::move(key));
    }

    /** @brief Checks if a key exists in the map.

        @param[in] key The key to search for.
        @return true if a pair has the key `key`, false otherwise.
        @throws What search() throws.
    */
    bool has(const Key & key) const noexcept(nothrow_search<const Key &>)
    {
      return search(key) != nullptr;
    }

    /// @overload
    bool has(Key && key) const noexcept(nothrow_search<Key>)
    {
      return search(std::forward<Key>(key)) != nullptr;
    }

    /** @brief Checks if a key exists in the map; an alias for has().

        @param[in] key The key to search for.
        @return true if a pair has the key `key`, false otherwise.
        @throws What search() throws.
    */
    bool contains(const Key & key) const noexcept(nothrow_search<const Key &>)
    {
      return has(key);
    }

    /// @overload
    bool contains(Key && key) const noexcept(nothrow_search<Key>)
    {
      return has(std::forward<Key>(key));
    }

    /** Finds and returns a reference to the value associated with key.

        @param[in] key the key to search for
        @return reference to the value associated with the key
        @throw std::domain_error if the key is not found

        @note This method does NOT require Data to have a default constructor.
    */
    Data &find(const Key & key)
    {
      auto *pair = search(key);
      ah_domain_error_if(pair == nullptr) << "Key not found in hash table";
      return pair->second;
    }

    const Data &find(const Key & key) const
    {
      auto *pair = search(key);
      ah_domain_error_if(pair == nullptr) << "Key not found in hash table";
      return pair->second;
    }

    /** Subscript operator for map access/insertion.

        @note This method REQUIRES Data to have a default constructor because
        it needs to insert a new element if the key doesn't exist.
        If Data is not default-constructible, use find() or search() instead.
    */
    Data &operator [](const Key & key)
    {
      return this->search_or_insert(Pair(key, Data()))->second;
    }

    const Data &operator [](const Key & key) const
    {
      return this->find(key);
    }

    Data &operator [](Key && key)
    {
      return this->search_or_insert(Pair(std::forward<Key>(key), Data()))->second;
    }

    const Data &operator [](Key && key) const
    {
      return this->find(std::forward<Key>(key));
    }

    /// Removes from the table the key whose pointer must be the result of a
    /// prior insertion or search.
    void remove_by_data(Data & data)
    {
      Base::remove(data_to_pair<Key, Data>(&data));
    }

    /** Removes a key-value pair from the map and returns the value.

        @param[in] key the key to remove
        @return the value associated with the removed key
        @throw std::domain_error if the key is not found

        @note Uses move semantics to return the value efficiently. If Data's
        move constructor is noexcept, this method provides strong exception safety.

        @note This method does NOT require Data to have a default constructor.
        It uses heterogeneous search to find the key.
    */
    Data remove(const Key & key)
    {
      auto *pair = search(key);
      ah_domain_error_if(pair == nullptr) << "Key not found in hash table";

      auto ret_val = std::move(pair->second);
      auto *bucket = Base::key_to_bucket(pair);
      this->Base::Base::remove(bucket);
      delete bucket;
      return ret_val;
    }

    Data remove(Key && key)
    {
      return remove(key); // Forward to const& version
    }

    DynList<Key> keys() const
    {
      return this->template maps<Key>([](const auto & p) -> const Key & { return p.first; });
    }

    /** @brief Returns the values of the map.

        @return A list with a copy of the value of every pair, in the order
        in which the table is traversed.
        @throw std::bad_alloc If there is no memory for the list.
    */
    DynList<Data> values() const
    {
      return this->template maps<Data>([](const auto & p) -> const Data & { return p.second; });
    }

    DynList<Data *> values_ptr()
    {
      DynList<Data *> ret;
      for (Iterator it(*this); it.has_curr(); it.next_ne())
        ret.append(&it.get_curr().second);
      return ret;
    }

    DynList<Pair *> items_ptr()
    {
      DynList<Pair *> ret;
      for (Iterator it(*this); it.has_curr(); it.next_ne())
        ret.append(&it.get_curr());
      return ret;
    }
  };

  /**

     @ingroup Hash
  */
  template <typename Key, typename Data,
            class Cmp = Aleph::equal_to<Key>>
  using DynMapLinHash = DynMapHashTable<Key, Data, LinearHashTable, Cmp>;

  /**

     @ingroup Hash
  */
  template <typename Key, typename Data,
            class Cmp = Aleph::equal_to<Key>>
  using DynMapHash = DynMapHashTable<Key, Data, LhashTable, Cmp>;


  // Implementation coming from ahFunctional.H

  template <typename T, template <typename> class Container>
  inline
  DynList<T> join(const Container<T> & c1, const Container<T> & c2)
  {
    DynSetLhash<T> table(c1);
    c2.for_each([&table](const T & item)
                  {
                    table.insert(item);
                  });
    return table.keys();
  }

  template <typename T, template <typename> class Container = DynList>
  inline
  DynList<T> intercept(const Container<T> & c1, const Container<T> & c2)
  {
    DynSetLhash<T> set1 = c1;
    DynSetLhash<T> set2 = c2;
    return set1.filter([&set2](const T & i) { return set2.contains(i); });
  }

  template <typename T, template <typename> class Container>
  inline
  DynList<T> unique(const Container<T> & c)
  {
    return DynSetLhash<T>(c).keys();
  }

  template <typename T, template <typename> class Container>
  inline
  DynList<T> repeated(const Container<T> & c)
  {
    DynList<T> ret;
    DynSetLhash<T> table;

    c.for_each([&table, &ret](const T & i)
                 {
                   auto *ptr = table.insert(i);
                   if (ptr == nullptr)
                     ret.append(i);
                 });

    return ret;
  }

  template <typename T, template <typename> class Container>
  inline
  DynList<std::pair<T, size_t>> repeated_with_index(const Container<T> & c)
  {
    DynList<std::pair<T, size_t>> ret;
    DynSetLhash<T> table;

    size_t i = 0;
    c.for_each([&table, &ret, &i](const T & item)
                 {
                   auto *ptr = table.insert(item);
                   if (ptr == nullptr)
                     ret.append(std::pair<T, size_t>(item, i));
                   ++i;
                 });

    return ret;
  }
} // end namespace Aleph

# endif // TPL_DYNSETHASH_H
