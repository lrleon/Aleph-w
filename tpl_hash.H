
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


/** @file tpl_hash.H
 *  @brief Unified hash table interface.
 *
 *  Provides HashMap and HashSet as convenient wrappers around
 *  DynSetHash and DynMapHash for STL-like hash container usage.
 *
 *  ## Features
 *  - Simple key-value and set interfaces
 *  - Automatic resizing
 *  - Configurable hash functions
 *
 *  @see tpl_dynSetHash.H Underlying implementation
 *  @ingroup Hash
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_HASH_H
# define TPL_HASH_H

# include <initializer_list>
# include <tpl_dynSetHash.H>
# include <tpl_dynMapOhash.H>
# include <ah-errors.H>

namespace Aleph
{
  template <typename Key,
            template <typename, class> class HashSetTable = OLhashTable,
            class Cmp = Aleph::equal_to<Key>>
  struct HashSet : public HashSetTable<Key, Cmp>
  {
    typedef HashSetTable<Key, Cmp> Base;
    using Base::Base;
    Derived_Build(HashSet);

    void add(const DynList<Key> & l)
    {
      l.for_each([this](const Key & k)
                   {
                     this->insert(k);
                   });
    }

    Special_Ctors(HashSet, Key);

    HashSet() : Base() {}

    const Key &get_first() const { return this->get_it().get_curr(); }

    const Key &get_last() const
    {
      auto it = this->get_it();
      it.reset_last();
      return it.get_curr();
    }

    /** @brief Empties the container. 
        
        @throws none
        @see empty()
    */
    void clear() { this->empty(); }

    using Base::contains;

    /** @brief Checks if the container is empty.
        
        @return true if empty, false otherwise.
        @throws none
    */
    bool is_empty() const noexcept { return this->Base::is_empty(); }
  };

  /** @brief Map on a hash table, which a template parameter chooses.
   *
   *  It has the operations of its table. So `map[key]` is the data of the
   *  key: one that the map does not have is inserted with a `Data()`, or
   *  throws `std::domain_error` if the map is constant.
   *
   *  @tparam Key Type of the keys.
   *  @tparam Data Type of the data of each key.
   *  @tparam HashMapTable The table: MapOLhash, MapODhash, or another map
   *          with the same three parameters.
   *  @tparam Cmp Equality of the keys.
   */
  template
  <typename Key, typename Data,
   template <typename, typename, class> class HashMapTable = MapOLhash,
   class Cmp = Aleph::equal_to<Key>>
  struct HashMap : public HashMapTable<Key, Data, Cmp>
  {
    typedef HashMapTable<Key, Data, Cmp> Base;
    using Base::Base;
    Derived_Build(HashMap);

    void add(std::initializer_list<Key> lk, std::initializer_list<Data> ld)
    {
      ah_range_error_if(lk.size() != ld.size())
        << "size mismatch between domain and range";

      auto itk = lk.begin();
      auto itd = ld.begin();
      for (; itk != lk.end(); ++itk, ++itd)
        this->insert(*itk, *itd);
    }

    HashMap() : Base() {}

    HashMap(std::initializer_list<Key> lk, std::initializer_list<Data> ld)
      : Base()
    {
      add(lk, ld);
    }

    /** @brief Build the map from the keys of a container and their data.
     *  @param[in] c The keys. Of those that are repeated, the first one
     *             stays.
     *  @param[in] ld The data, in the order of the keys.
     *  @throws std::range_error if there are not as many data as keys.
     *  @throws std::bad_alloc if there is not enough memory.
     */
    template <template <typename T> class Container = DynList>
    HashMap(const Container<Key> & c, std::initializer_list<Data> ld) : Base()
    {
      ah_range_error_if(c.size() != ld.size())
        << "size mismatch between domain and range";

      auto itd = ld.begin();
      c.for_each([this, &itd](const Key & key) { this->insert(key, *itd++); });
    }

    /** @brief Empties the container. 
        
        @throws none
        @see empty()
    */
    void clear() { this->empty(); }

    using Base::contains;

    /** @brief Checks if the container is empty.
        
        @return true if empty, false otherwise.
        @throws none
    */
    bool is_empty() const noexcept { return this->Base::is_empty(); }
  };

  /// @brief Alias for HashSet (for consistency with other Dyn containers).
  ///
  /// Defaults to OLhashTable (linear probing) for better cache locality.
  /// Use ODhashTable explicitly when double-hashing distribution is preferred.
  template <typename Key,
            template <typename, class> class HashSetTable = OLhashTable,
            class Cmp = Aleph::equal_to<Key>>
  using DynHashSet = HashSet<Key, HashSetTable, Cmp>;

  /// @brief Alias for HashMap (for consistency with other Dyn containers).
  ///
  /// Defaults to MapOLhash (linear probing) for better cache locality.
  /// Use MapODhash explicitly when double-hashing distribution is preferred.
  template <typename Key, typename Data,
            template <typename, typename, class> class HashMapTable = MapOLhash,
            class Cmp = Aleph::equal_to<Key>>
  using DynHashMap = HashMap<Key, Data, HashMapTable, Cmp>;

} // end namespace Aleph


# endif //  TPL_HASH_H
