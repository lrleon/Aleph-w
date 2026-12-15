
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

/** @file tpl_dynDlist.H
 *  @brief Dynamic doubly linked list implementation.
 *
 *  This file provides `DynDlist`, a dynamic doubly linked list that supports
 *  efficient insertion and removal at both ends, bidirectional iteration,
 *  and a rich set of functional operations (map, filter, fold, etc.).
 *
 *  @ingroup Sequences
 *  @author Leandro Rabindranath León
 */

#ifndef TPL_DYNDLIST_H
#define TPL_DYNDLIST_H

#include <ahFunctional.H>
#include <ahDry.H>
#include <ah-dry.H>
#include <ah-args-ctor.H>
#include <ahIterator.H>
#include <ah-iterator.H>
#include <tpl_dnode.H>
#include <cstddef>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <ah-errors.H>

namespace Aleph {

/** @brief Dynamic doubly linked list with O(1) size and bidirectional access.

    DynDlist<T> is a doubly linked circular list that maintains a count
    of elements, enabling O(1) size queries. Unlike DynList (singly linked),
    DynDlist supports efficient operations at both ends and bidirectional
    iteration.

    This container combines the flexibility of linked lists with a rich set
    of functional programming operations inherited from FunctionalMethods.

    @tparam T The type of elements stored in the list (default: int).

    @par Complexity:
    - insert() / append(): O(1)
    - remove_first() / remove_last(): O(1)
    - size(): O(1) - maintained by counter
    - Access by index: O(n)
    - Search: O(n)

    @par Key Features:
    - O(1) insertion/removal at both ends
    - O(1) size query (unlike DynList)
    - Bidirectional iteration
    - Comprehensive functional operations (map, filter, fold, etc.)
    - Support for initializer lists and range construction

    @par Example:
    @code
    DynDlist<int> list = {1, 2, 3, 4, 5};

    // O(1) operations
    list.insert(0);           // Insert at head
    list.append(6);           // Insert at tail
    auto first = list.remove_first();
    auto last = list.remove_last();

    // Functional operations
    auto doubled = list.maps<int>([](int x) { return x * 2; });
    int sum = list.foldl(0, [](int acc, int x) { return acc + x; });

    // Bidirectional iteration
    for (auto it = list.get_it(); it.has_curr(); it.next())
      std::cout << it.get_curr() << " ";

    for (auto it = list.get_last_it(); it.has_curr(); it.prev())
      std::cout << it.get_curr() << " ";
    @endcode

    @note The size is maintained automatically, so size() is O(1).
    @note This is a circular doubly linked list with a sentinel header.

    @see DynList Singly linked list alternative (no size counter).
    @see Dlink Low-level doubly linked list node.
    @see FunctionalMethods Inherited functional operations.
    @ingroup Sequences
 */
template <typename T = int>
class DynDlist : public Dnode<T>,
                 public GenericTraverse<DynDlist<T>>,
                 public SpecialCtors<DynDlist<T>, T>,
                 public LocateFunctions<DynDlist<T>, T>,
                 public FunctionalMethods<DynDlist<T>, T>,
                 public GenericItems<DynDlist<T>, T>,
                 public EqualSequenceMethod<DynDlist<T>>,
                 public StlAlephIterator<DynDlist<T>>
{
  size_t num_elem = 0;

public:
  /// The type of container
  using Set_Type = DynDlist;

  /// The type of element that stores the container
  using Item_Type = T;

  /// The type of element that stores the container
  using Key_Type = T;

  /// Return the number of elements (constant time)
  [[nodiscard]] const size_t &size() const noexcept
  {
    return num_elem;
  }

  DynDlist() = default;

  // using CtorBase = SpecialCtors<DynDlist<T>, T>;
  // using CtorBase::CtorBase;

  // /** Construct a new list with copies of elements of list `l`

  //     \param[in] l list to be copied
  //     \throw bad_alloc if there is no enough memory
  // */
  // DynDlist(const DynList<T> & l) : Dnode<T>(), CtorBase(l) {}

  Special_Ctors(DynDlist, T);

  /** `@brief` Empties the container.

      Removes all elements from the list, leaving it empty. This operation
      is performed in O(n) time, where n is the number of elements in
      the list.

      @throws none
  */
  void empty() noexcept  /// Empty the list
  {
    while (not this->is_empty())
      delete this->Dnode<T>::remove_next();

    num_elem = 0;
  }

  /** `@brief` Empties the container.

     This is an alias of empty().

     @throws none
     @see empty()
   */
  void clear() noexcept
  {
    empty();
  }

  ~DynDlist()  /// Destructor
  {
    empty();
  }

private:
  T &_insert(Dnode<T> *p) noexcept
  {
    Dnode<T>::insert(p);
    ++num_elem;
    return p->get_data();
  }

  T &_append(Dnode<T> *p) noexcept
  {
    Dnode<T>::append(p);
    ++num_elem;
    return p->get_data();
  }

public:
  /** Insert a copy of item at the beginning of the list

      @param[in] item to be copied and inserted at the beginning
      @return a modifiable reference to the inserted item in the list
      \throw bad_alloc if there is no enough memory
  */
  T &insert(const T &item)
  {
    return _insert(new Dnode<T>(item));
  }

  /** Insert a moved item at the beginning of the list

      @param[in] item to be moved and inserted at the beginning of the list
      @return a modifiable reference to the inserted item in the list
      \throw bad_alloc if there is no enough memory
  */
  T &insert(T &&item)
  {
    return _insert(new Dnode<T>(std::forward<T>(item)));
  }

  /** Append a copied item at the end of the list.

      @param[in] item to be copied and appended at the end of the list
      @return a modifiable reference to the appended item in the list
      @throw bad_alloc if there is no memory for the new item.
   */
  T &append(const T &item)
  {
    return _append(new Dnode<T>(item));
  }

  /** Append a moved item at the end of the list.

      @param[in] item to be moved and appended at the end of the list
      @return a modifiable reference to the appended item in the list
      @throw bad_alloc if there is no memory for the new element.
  */
  T &append(T &&item)
  {
    return _append(new Dnode<T>(std::forward<T>(item)));
  }

private:
  void _insert(DynDlist<T> &list) noexcept
  {
    Dlink::insert_list(&list);
    num_elem += list.num_elem;
    list.num_elem = 0;

    assert(list.is_empty());
  }

  void _append(DynDlist<T> &list) noexcept
  {
    Dlink::append_list(&list);
    num_elem += list.num_elem;
    list.num_elem = 0;

    assert(list.is_empty());
  }

public:
  /** Insert all the elements of `list` before `this`.

      @param[in] list insert before `this`.
   */
  void insert(const DynDlist &list)
  {
    auto l = list;  // perform a copy of list
    _insert(l);
  }

  /// @brief See `insert(const DynDlist & list)`.
  void insert(DynDlist &&list) noexcept
  {
    _insert(list);
  }

  /** Append all the elements of `list` after `this`.

      @param[in] list to insert after `this`
  */
  void append(const DynDlist &list)
  {
    auto l = list;  // perform a copy of list
    _append(l);
  }

  /// @brief See `append(const DynDlist & list)`.
  void append(DynDlist &&list) noexcept
  {
    _append(list);
  }

  /// Return a modifiable reference to first item in the list
  T &get_first_ne() noexcept
  {
    return this->get_next()->get_data();
  }

  /// \overload
  /// A reference to const.
  const T &get_first_ne() const noexcept
  {
    return this->get_next()->get_data();
  }

  /// Return a modifiable reference to last item in the list
  T &get_last_ne() noexcept
  {
    return this->get_prev()->get_data();
  }

  /// \overload
  /// A reference to const.
  const T &get_last_ne() const noexcept
  {
    return this->get_prev()->get_data();
  }

  /// Return a modifiable reference to first item in the list
  T &get_first()
  {
    ah_underflow_error_if(this->is_empty()) << "DynDlist is empty";
    return get_first_ne();
  }

  /// \overload
  /// A reference to const.
  const T &get_first() const
  {
    ah_underflow_error_if(this->is_empty()) << "DynDlist is empty";
    return get_first_ne();
  }

  /// Return a modifiable reference to last item in the list
  T &get_last()
  {
    ah_underflow_error_if(this->is_empty()) << "DynDlist is empty";
    return get_last_ne();
  }

  /// \overload
  /// A reference to const.
  const T &get_last() const
  {
    ah_underflow_error_if(this->is_empty()) << "DynDlist is empty";
    return get_last_ne();
  }

private:
  // Frees the first node, or the last one
  template <bool First>
  void delete_end() noexcept
  {
    if constexpr (First)
      delete this->remove_next();
    else
      delete this->remove_prev();
    --num_elem;
  }

  // Removes the first item, or the last one. A move that can throw goes
  // straight into the result, which a named object could not guarantee,
  // and the node leaves when leave ends, after that move; if the move
  // throws, the node stays, and with it the item.
  template <bool First>
  T remove_end_ne() noexcept(std::is_nothrow_move_constructible_v<T>)
  {
    T &item = First ? get_first_ne() : get_last_ne();
    if constexpr (std::is_nothrow_move_constructible_v<T>)
      {
        T ret_val = std::move(item);
        delete_end<First>();
        return ret_val;
      }
    else
      {
        struct Leave
        {
          DynDlist &list;
          bool keep = false;

          ~Leave()
          {
            if (not keep)
              list.template delete_end<First>();
          }
        } leave{*this};

        try
          {
            return std::move(item);
          }
        catch (...)
          {
            leave.keep = true;
            throw;
          }
      }
  }

public:
  /** Remove the first item of the list, which must not be empty.

        The item moves out before its node leaves, so that if its move
        throws the list keeps it.

        @return the removed item
    */
  T remove_first_ne() noexcept(std::is_nothrow_move_constructible_v<T>)
  {
    return remove_end_ne<true>();
  }

  /** Remove the last item of the list, which must not be empty.

      The item moves out before its node leaves, so that if its move throws
      the list keeps it.

      @return the removed item
  */
  T remove_last_ne() noexcept(std::is_nothrow_move_constructible_v<T>)
  {
    return remove_end_ne<false>();
  }

  /** Remove the first item of the list; return a copy of removed item.

        @return a copy of removed item
        @throw underflow_error if `this` is empty
    */
  T remove_first()
  {
    ah_underflow_error_if(this->is_empty()) << "DynDlist is empty";
    return remove_first_ne();
  }

  /** Remove the last item of the list; return a copy of removed item.

      @return a copy of removed item
      @throw underflow_error if `this` is empty
  */
  T remove_last()
  {
    ah_underflow_error_if(this->is_empty()) << "DynDlist is empty";
    return remove_last_ne();
  }

  /// @brief See `append(const T & item)`.
  T &put(const T &item)
  {
    return append(item);
  }

  /// @brief See `append(T && item)`.
  T &put(T &&item)
  {
    return append(std::forward<T>(item));
  }

  /// @brief See `remove_first()`.
  T get()
  {
    return remove_first();
  }

  /// If `this` was treated as a queue, the it returns the most
  /// recently inserted item
  T &rear()
  {
    return get_last();
  }

  /// If `this` was treated as a queue, the it returns the most
  /// oldlest inserted item
  T &front()
  {
    return get_first();
  }

  /// @brief See `insert(const T & item)`.
  T &push(const T &item)
  {
    return insert(item);
  }

  /// @brief See `insert(T && item)`.
  T &push(T &&item)
  {
    return insert(std::forward<T>(item));
  }

  /// @brief See `remove_first()`.
  T pop()
  {
    return remove_first();
  }

  /// @brief See `get_first()`.
  T &top()
  {
    return get_first();
  }

  /// \overload
  /// A reference to const.
  const T &top() const
  {
    return get_first();
  }

  /** Assuming that data is a reference to the item in the list, it
      removes the item.

      This method can be more powerful given that allows to remove
      any item in constant time given a valid reference to it.

      \warning Unpredictable results if the reference is not valid. So
      be sure that you do not pass a reference to a copy of the
      item. It must be a reference to the item returned by some
      accessor methods of this class.

      \param[in] data valid reference to the item in the list.
   */
  void remove(T &data) noexcept
  {
    Dnode<T> *p = Dnode<T>::data_to_node(data);
    p->del();
    delete p;
    --num_elem;
  }

  /// @brief See `remove(T & data)`.
  void erase(T &data) noexcept
  {
    remove(data);
  }

  /// Swap in constant time all the items of `this` with all the
  /// items of `l` (very fast!)
  void swap(DynDlist &l) noexcept
  {
    std::swap(num_elem, l.num_elem);
    this->Dlink::swap(&l);
  }

  /** Split the list in two.

    This method takes the first n - n / 2 items of `this` and puts them,
    in the same order, in list `l`. The remainder items are put in list
    `r`. After operation `this` becomes empty. The order of items is
    preserved through `l` and `r`. The sizes of `l` and `r` follow from
    the number of items, without counting them.

    \param[out] l list containing the first n - n / 2 items (must be
    empty)
    \param[out] r list containing the last n / 2 items (must be empty)
   */
  void split_list_ne(DynDlist &l, DynDlist &r) noexcept
  {
    const size_t n = Dlink::split_list(l, r);  // l takes the first n - n / 2
    l.num_elem += n - n / 2;
    r.num_elem += n / 2;
    num_elem = 0;
  }

  /** Split the list in two.

  This method takes the first n - n / 2 items of `this` and puts them,
  in the same order, in list `l`. The remainder items are put in list
  `r`. After operation `this` becomes empty. The order of items is
  preserved through `l` and `r`.

  \param[out] l list containing the first n - n / 2 items (must be
  empty)
  \param[out] r list containing the last n / 2 items (must be empty)
  @throw domain_error if any of the lists is not empty
 */
  void split_list(DynDlist &l, DynDlist &r)
  {
    ah_domain_error_if((not l.is_empty()) or (not r.is_empty())) << "lists are not empty";
    split_list_ne(l, r);
  }

  /// \overload
  /// Alias for split_list. See split_list for parameter documentation.
  void split(DynDlist &l, DynDlist &r)
  {
    split_list(l, r);
  }

  /** Iterator dynamic list.

      @ingroup Sequences
  */
  class Iterator : public Dnode<T>::Iterator
  {
    DynDlist *list_ptr;  // Pointer to list
    std::ptrdiff_t pos = 0;  // Position of the current element in the sequence

    using Base = typename Dnode<T>::Iterator;

  public:
    /// The type of container
    using Set_Type = DynDlist;

    /// The type of element stored in the container
    using Item_Type = T;

    /// Return the ordinal position of the current item: the count of
    /// items before it; -1 before the first item and the count of items
    /// of the list past the last one
    ///
    /// The position is a `std::ptrdiff_t`: signed, for the -1 before the
    /// first item, and of 64 bits on every 64-bit system. It was a `long`,
    /// which has 32 bits on 64-bit Windows, where a container may hold
    /// 2^31 items or more; on Linux and on macOS `std::ptrdiff_t` is
    /// `long` itself, so nothing changes there.
    [[nodiscard]] std::ptrdiff_t get_pos() const noexcept
    {
      return pos;
    }

    /// Move the iterator one position forward guaranteeing no
    /// exception. Be careful.
    void next_ne() noexcept
    {
      Dnode<T>::Iterator::next_ne();
      pos++;
    }

    /// Move the iterator one item forward. Throw overflow_error if
    /// the iterator has no current item
    void next()
    {
      Dnode<T>::Iterator::next();
      pos++;
    }

    /// Move the iterator one item backward. Throw underflow_error if
    /// the iterator has no current item
    void prev()
    {
      Dnode<T>::Iterator::prev();
      pos--;
    }

    /// Move the iterator one position backward guaranteeing no
    /// exception. Be careful: there must be a current item.
    void prev_ne() noexcept
    {
      Dnode<T>::Iterator::prev_ne();
      pos--;
    }

    /// Reset the iterator to the first item
    void reset_first() noexcept
    {
      Dnode<T>::Iterator::reset_first();
      pos = 0;
    }

    /// Reset the iterator to the last item
    void reset_last() noexcept
    {
      Dnode<T>::Iterator::reset_last();
      pos = list_ptr->num_elem - 1;
    }

    /// Put the iterator at the end state (where there is no current
    /// item), whose position is the count of items of the list
    void end() noexcept
    {
      Dnode<T>::Iterator::end();
      pos = static_cast<std::ptrdiff_t>(list_ptr->num_elem);
    }

    /// Iterator on the first item of the modifiable list `list`.
    Iterator(DynDlist<T> &list) noexcept : Base(list), list_ptr(&list), pos(0)
    {
      // empty
    }

    /// A constant list is iterated through Const_Iterator.
    Iterator(const DynDlist<T> &) = delete;

    Iterator() noexcept : list_ptr(nullptr)
    { /* empty */
    }

    Iterator(const Iterator &) = default;

    Iterator &operator = (const Iterator &it) noexcept
    {
      if (this == &it)
        return *this;
      Dnode<T>::Iterator::operator = (it);
      list_ptr = it.list_ptr;
      pos = it.pos;

      return *this;
    }

    /// Return the current item; throw `overflow_error` if there is no
    /// current item
    T &get_curr() const
    {
      return Dnode<T>::Iterator::get_curr()->get_data();
    }

    T &get_curr_ne() const noexcept
    {
      return Dnode<T>::Iterator::get_curr_ne()->get_data();
    }

    /** Insert by copy an item after the current item.

        This method inserts a copy of `item` after the current item of
        iterator. The current item is not moved.

        @param[in] item the item to insert
        \throw bad_alloc if there is no enough memory
        \throw overflow_error if there is no current item
     */
    void insert(const T &item)
    {
      ah_overflow_error_if(not this->has_curr()) << "DynDlist Iterator has not current";

      Dnode<T>::Iterator::get_curr()->insert(new Dnode<T>(item));
      ++list_ptr->num_elem;
    }

    /** Insert by movement an item after the current item.

        This method inserts a new element in the list after the
        current and then `item` is moved. The current item is not
        moved.

        @param[in] item the item to insert
        \throw bad_alloc if there is no enough memory
        \throw overflow_error if there is no current item
    */
    void insert(T &&item)
    {
      ah_overflow_error_if(not this->has_curr()) << "DynDlist Iterator has not current";

      Dnode<T>::Iterator::get_curr()->insert(new Dnode<T>(std::forward<T>(item)));
      ++list_ptr->num_elem;
    }

    /** Append by copy an item before the current item.

        This method appends a copy of `item` before the current item
        of iterator. The iterator stays on the current item, whose
        position grows by one.

        @param[in] item the item to append
        \throw bad_alloc if there is no enough memory
        \throw overflow_error if there is no current item
    */
    void append(const T &item)
    {
      ah_overflow_error_if(not this->has_curr()) << "DynDlist Iterator has not current";

      Dnode<T>::Iterator::get_curr()->append(new Dnode<T>(item));
      ++list_ptr->num_elem;
      ++pos; // the current item has one more before it
    }

    /** Append by movement an item after the current item.

        This method appends a new element in the list before the
        current and then `item` is moved. The current item is not
        moved.

        @param[in] item the item to append
        \throw bad_alloc if there is no enough memory
        \throw overflow_error if there is no current item
    */
    void append(T &&item)
    {
      ah_overflow_error_if(not this->has_curr()) << "DynDlist Iterator has not current";

      Dnode<T>::Iterator::get_curr()->append(new Dnode<T>(std::forward<T>(item)));
      ++list_ptr->num_elem;
      ++pos; // the current item has one more before it
    }

    /** Move and insert all elements of `list` after the current item of
        iterator.

        This operation takes constant time and puts the element of
        `list` just after the current item. The current item of
        iterator is not moved. A `next()` operation will move forward
        the iterator to the first item of `list`.

        After operation `list` becomes empty, since all its items were
        moved to the list on which one is iterating.

        @param[in, out] list to insert after current item. It becomes
        empty.
        @throw overflow_error if there is no current item
    */
    void insert_list(DynDlist &list)
    {
      ah_overflow_error_if(not this->has_curr()) << "DynDlist Iterator has not current";

      Dnode<T>::Iterator::get_curr()->insert_list(&list);
      list_ptr->num_elem += list.num_elem;
      list.num_elem = 0;

      assert(list.is_empty());
    }

    /** Move and append all elements of `list` before the current item of
        iterator.

        This operation takes constant time and puts the element of
        `list` just before the current item. The current item of
        iterator is not moved. A `prev()` operation will move forward
        the iterator to the last item of `list`.

        After operation `list` becomes empty, since all its items were
        moved to the list on which one is iterating.

        @param[in, out] list to append after current item. It becomes
        empty.
        @throw overflow_error if there is no current item
    */
    void append_list(DynDlist &list)
    {
      ah_overflow_error_if(not this->has_curr()) << "DynDlist Iterator has not current";

      Dnode<T>::Iterator::get_curr()->append_list(&list);
      list_ptr->num_elem += list.num_elem;
      pos += static_cast<std::ptrdiff_t>(list.num_elem); // they all go before the current item
      list.num_elem = 0;

      assert(list.is_empty());
    }

    /** Remove from the list the current node and move the iterator one
        position forward.

        @return a copy to removed item
        \throw overflow_error if there is no current item
    */
    T del()
    {
      ah_overflow_error_if(not this->has_curr()) << "DynDlist Iterator has not current";

      Dnode<T> *ptr = Dnode<T>::Iterator::get_curr();
      T ret_val = ptr->get_data();
      Dnode<T>::Iterator::next();
      ptr->del();
      delete ptr;
      --list_ptr->num_elem;
      return ret_val;
    }
  };

  /// Read-only iterator: the iterator of a constant container.
  using Const_Iterator = Aleph::Const_Iterator<Iterator>;

  /** Assignment by copy.

      In this assignment `this` is emptied and the the items of
      `list` are copied to `this`. It takes since time proportional
      to the size of `list` more the old size of `this`

      @param[in] list to be copied
      \throw bad_alloc if there is no enough memory
  */
  DynDlist<T> &operator = (const DynDlist &list)
  {
    if (this == &list)
      return *this;

    empty();

    for (Iterator itor(const_cast<DynDlist &>(list)); itor.has_curr(); itor.next_ne())
      this->append(itor.get_curr());

    return *this;
  }

  /**  Copy constructor; all items of `list` are copied.

       The construction time is proportional to the number of items of `list`

       \param[in] list to be copied
       \throw bad_alloc if there is no enough memory
  */
  DynDlist(const DynDlist &list) : DynDlist()
  {
    assert(this->is_empty());

    for (Iterator itor(const_cast<DynDlist &>(list)); itor.has_curr(); itor.next_ne())
      this->append(itor.get_curr());
  }

  /** @brief Move constructor: takes in constant time the items of `list`,
      which is left empty.

      The header node of a list holds an item. This is the constructor for
      a `T` whose default construction cannot throw: the item of the new
      header node is built so.

      @param[in,out] list the list to move from.
  */
  DynDlist(DynDlist &&list) noexcept
    requires std::is_nothrow_default_constructible_v<T>
    : DynDlist()
  {
    swap(list);
  }

  /** @brief Move constructor for a `T` whose default construction may
      throw, as one that allocates, and that can be moved: takes in
      constant time the items of `list`, which is left empty.

      The header node of the new list takes the place of that of `list`,
      and its item by a move, so that no item is built.

      @param[in,out] list the list to move from.
      @throws what the move constructor of `T` throws, for the item of the
      header node; nothing when it is `noexcept`. Then `list` keeps its
      items.
  */
  DynDlist(DynDlist &&list) noexcept(std::is_nothrow_move_constructible_v<T>)
    requires (not std::is_nothrow_default_constructible_v<T> and
              std::is_move_constructible_v<T>)
    : Dnode<T>(std::move(static_cast<Dnode<T> &>(list))), num_elem(list.num_elem)
  {
    list.num_elem = 0;
  }

  /** @brief Move constructor for a `T` whose default construction may
      throw and that cannot be moved, as one whose move constructor is
      deleted: takes in constant time the items of `list`, which is left
      empty.

      The item of the header node cannot be taken from that of `list`, so
      it is built by default.

      @param[in,out] list the list to move from.
      @throws what the default construction of `T` throws, for the item of
      the header node. Then `list` keeps its items.
  */
  DynDlist(DynDlist &&list)
    requires (not std::is_nothrow_default_constructible_v<T> and
              not std::is_move_constructible_v<T>)
    : DynDlist()
  {
    swap(list);
  }

  /** Assignment by moving.

      In this assignment `this` is swapped with `list`. So, this takes
      constant time independently of list sizes.

      @param[in] list to be assigned by moving
      \throw bad_alloc if there is no enough memory
  */
  DynDlist<T> &operator = (DynDlist &&list) noexcept
  {
    swap(list);
    return *this;
  }

  /// Return a modifiable reference to the i-th item of the list.
  /// @throw out_of_range if `n` is greater than or equal to the list size.
  T &operator [] (const size_t n)
  {
    auto it = this->get_it();
    for (size_t i = 0; i < n && it.has_curr(); ++i)
      it.next_ne();

    ah_out_of_range_error_if(not it.has_curr()) << "DynDlist index out of range";

    return it.get_curr();
  }

  /// Return a reference to const to the i-th item of the list.
  /// @throw out_of_range if `n` is greater than or equal to the list size.
  const T &operator [] (const size_t n) const
  {
    auto it = this->get_it();
    for (size_t i = 0; i < n && it.has_curr(); ++i)
      it.next_ne();

    ah_out_of_range_error_if(not it.has_curr()) << "DynDlist index out of range";

    return it.get_curr();
  }

  DynDlist &reverse() noexcept
  {
    Dlink::reverse();
    return *this;
  }

  DynDlist &rev() noexcept
  {
    return reverse();
  }

  /** Return a reversed copy of `this`

      @note Not confuse with reverse without const, which is mutable
   */
  DynDlist<T> reverse() const
  {
    DynDlist<T> ret;
    for (auto it = this->get_it(); it.has_curr(); it.next_ne())
      ret.insert(it.get_curr());
    return ret;
  }

  DynDlist<T> rev() const
  {
    return reverse();
  }
};

}  // end namespace Aleph

#endif /* TPL_DYNDLIST_H */
