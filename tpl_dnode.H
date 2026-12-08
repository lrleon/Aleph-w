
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


/** @file tpl_dnode.H
 *  @brief Doubly linked list node with typed data.
 *
 *  This file provides Dnode<T>, a node for circular doubly linked lists
 *  that inherits from Dlink. Each node stores a value of type T.
 *
 *  ## Key Features
 *
 *  - Circular doubly linked structure
 *  - Inherits navigation from Dlink
 *  - O(1) insertion and removal
 *  - Bidirectional traversal
 *
 *  ## Memory Layout
 *
 *  ```
 *  +------+------+------+
 *  | prev | next | data |
 *  +------+------+------+
 *  ```
 *
 *  ## Complexity
 *
 *  | Operation | Time |
 *  |-----------|------|
 *  | insert/append | O(1) |
 *  | remove_next/prev | O(1) |
 *  | get_data | O(1) |
 *
 *  ## Usage Example
 *
 *  ```cpp
 *  Dnode<int> head;  // Header node (sentinel)
 *
 *  head.insert(new Dnode<int>(42));
 *  head.insert(new Dnode<int>(17));
 *
 *  // Traverse forward
 *  for (auto* p = head.get_next(); p != &head; p = p->get_next())
 *    std::cout << p->get_data() << " ";
 *  ```
 *
 *  ## Design Pattern
 *
 *  Uses a sentinel (header) node pattern: the list is never empty as
 *  the header always exists. This simplifies boundary conditions.
 *
 *  @see dlink.H Base doubly linked structure
 *  @see tpl_dynDlist.H High-level doubly linked list
 *  @see tpl_snode.H Singly linked node alternative
 *
 *  @ingroup Sequences
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_DNODE_H
# define TPL_DNODE_H

# include <type_traits>
# include <ahFunction.H>
# include <dlink.H>
# include <ah-aliasing.H>
 # include <ah-errors.H>

using namespace Aleph;

namespace Aleph {

    /** Node belonging to a double circular linked list with header node.

        @ingroup Sequences
        @see Dnode::Iterator
    */ 
template <typename T> class Dnode : public Dlink 
{
private:

  T data;

public:

  /** Pointer to a node, as the type of the references to the links that
      get_next(), get_prev(), get_first(), get_last(), get_first_ne() and
      get_last_ne() return.

      The links are stored as pointers to `Dlink`. This type is marked with
      `ALEPH_MAY_ALIAS`, so that the compiler sees that an access through a
      reference to it touches those links. For the language it is the same
      type as `Dnode *`, and a reference declared without this name does not
      carry the mark:

      @code
      p->get_next() = q;                          // sees the link
      Dnode<int>::Link_Alias & r = p->get_next(); // sees the link
      auto & s = p->get_next();                   // a common reference
      @endcode

      Use the accessor at each access, or keep this name in the declaration
      of the reference. A function that takes the pointer by reference has
      a common reference too: give it a copy. See ah-aliasing.H.
  */
  using Link_Alias ALEPH_MAY_ALIAS = Dnode *;

  /** Return the next node to `this`

      @return a reference to the link of `this`, so that assigning to it
      changes the list. See `Link_Alias` before binding it to a reference.
  */
  Link_Alias & get_next() const noexcept
  {
    return reinterpret_cast<Link_Alias &>(next);
  }

  /** Return the previous node to `this`

      @return a reference to the link of `this`, so that assigning to it
      changes the list. See `Link_Alias` before binding it to a reference.
  */
  Link_Alias & get_prev() const noexcept
  {
    return reinterpret_cast<Link_Alias &>(prev);
  }

  /// Remove the previous node to `this`; return its address
  Dnode<T>* remove_prev() noexcept { return (Dnode<T>*) Dlink::remove_prev(); }

  /// Remove the next node to `this`; return its address
  Dnode<T>* remove_next() noexcept { return (Dnode<T>*) Dlink::remove_next(); }

  /** Get the first node

      @return a reference to the link of `this`, as get_next()
  */
  Link_Alias & get_first_ne() const noexcept { return get_next(); }

  /** Get the last node

      @return a reference to the link of `this`, as get_prev()
  */
  Link_Alias & get_last_ne() const noexcept { return get_prev(); }

  /** Get the first node

      @return a reference to the link of `this`, as get_next()
      @throw std::underflow_error if the list is empty
  */
  Link_Alias & get_first() const
  {
    ah_underflow_error_if(this->is_empty()) << "Dnode is empty";
    return get_first_ne();
  }

  /** Get the last node

      @return a reference to the link of `this`, as get_prev()
      @throw std::underflow_error if the list is empty
  */
  Link_Alias & get_last() const
  {
    ah_underflow_error_if(this->is_empty()) << "Dnode is empty";
    return get_last_ne();
  }

  /// Remove the last node and return its address
  Dnode<T>* remove_last_ne() noexcept 
  { 
    return static_cast<Dnode<T>*>(Dlink::remove_prev()); 
  }

  /// Remove the first node and return its address
  Dnode<T>* remove_first_ne() noexcept
  {
    return static_cast<Dnode<T>*>(Dlink::remove_next()); 
  }

  /// Remove the last node and return its address
  Dnode<T>* remove_last()
  {
    ah_underflow_error_if(this->is_empty()) << "Dnode is empty";
    return remove_last_ne();
  }

  /// Remove the first node and return its address
  Dnode<T>* remove_first()
  {
    ah_underflow_error_if(this->is_empty()) << "Dnode is empty";
    return remove_first_ne();
  }
  
  /** @brief Construct a node, or the header of an empty list, whose item
      is `T()`: zero for an arithmetic type or a pointer.

      An item built by default would be indeterminate for those types,
      and reading it, even to copy it, is undefined behavior.

      @throws what `T()` throws; nothing when it is `noexcept`, as for the
      arithmetic types and `std::string`.
      @note The `noexcept` follows `T()` so that its exception reaches the
      caller instead of ending the program.
  */
  Dnode() noexcept(std::is_nothrow_default_constructible_v<T>)
    : data()
  {
    static_assert(std::is_default_constructible<T>::value, 
		  "No default constructor for T");
  }

      /// Construct a node with a copy of `item`
  Dnode(const T & item) : data(item) 
  {
    static_assert(std::is_copy_constructible<T>::value, 
		  "No copy constructor for T");
  }

  /// Construct a new node with the item moved
  Dnode(T && item) : data(std::move(item))
  {
    static_assert(std::is_move_constructible<T>::value,
		  "No move constructor for T");
  }

  /// Swap `this` with `p`
  Dnode & swap(Dnode & p)
  {
    
    Dlink::swap(p);
    std::swap(data, p.data);
    return *this;
  }

  /// Copy constructor
  Dnode(const Dnode & node)
  : Dlink(node), data(node.data) 
  {
    static_assert(std::is_copy_constructible<T>::value, 
		  "No copy constructor for T");
  }

  /** @brief Move constructor: takes the place of `node` in its list and
      moves its item, which cannot throw.

      @param[in] node the node to move from.
  */
  Dnode(Dnode && node) noexcept requires std::is_nothrow_move_constructible_v<T>
  : Dlink(std::move(node)), data(std::move(node.data))
  {
    /* empty */
  }

  /** @brief Move constructor for an item whose move may throw: moves the
      item of `node` and then takes its place in its list.

      @param[in] node the node to move from.
      @throws what the move constructor of `T` throws (its copy
      constructor, if `T` has no move one). Then `node` stays in its list
      and nothing is linked to `this`.
      @note It is not `noexcept`, so that the exception reaches the caller
      instead of ending the program; the links are taken after the item,
      so that an exception leaves no list pointing to a node that was
      never built.
  */
  Dnode(Dnode && node) requires (not std::is_nothrow_move_constructible_v<T>)
  : data(std::move(node.data))
  {
    Dlink::swap(node);
  }

  /// Copy assigment
  Dnode & operator = (const Dnode & p) 
  {
     static_assert(std::is_copy_assignable<T>::value,
		  "No copy assign for T");
    data = p.data;
    return *this;
  }

  /// Move asignment
  Dnode & operator = (Dnode && p) 
  {
    std::swap(data, p.data);
    return *this;
  }

    /// Return a modifiable reference to the data contained in the node
  T & get_data() noexcept { return data; }

    /// Return a modifiable reference to the data contained in the node
  const T & get_data() const noexcept { return data; }

     /// The data type 
  using key_type = T;

  /// @brief See `get_data()`.
  T & get_key() noexcept { return data; }

  /// @brief See `get_data()`.
  const T & get_key() const noexcept { return data; }

 /// Given an reference to the data in the node, returns a pointer to
 /// the `Dnode` object that contains it.
  static Dnode * data_to_node(T & data) noexcept
  {
    const size_t offset = __builtin_offsetof(Dnode<T>, data);
    // A char * may point into any object: here, into the node of the item
    // cppcheck-suppress invalidPointerCast
    char * addr = reinterpret_cast<char *>(&data);
    return reinterpret_cast<Dnode *>(addr - offset);
  }

      /** Iterator on a list of `Dnode` objects

          @ingroup Sequences
       */
  class Iterator : public Dlink::Iterator
  {
  public:
    
        /// The type of set
    using Set_Type = Dnode<T>;
    
        /// The type of element of set
    using Item_Type = Dnode<T>*;

    using Base = Dlink::Iterator;

    using Base::Base;

        /// Return the current link guaranteeing no exception. Be careful.
    Dnode<T> * get_curr_ne() const noexcept
    {
      return static_cast<Dnode<T>*>(this->Dlink::Iterator::get_curr_ne()); 
    }

    /** Return a pointer to the current node.

	\throw overflow_error if the iterator is not positioned on a
	current node
    */
    Dnode<T> * get_curr() const 
    {
      return static_cast<Dnode<T>*>(this->Dlink::Iterator::get_curr()); 
    }

    /** Remove the current node of the list a return a pointer to the
	removed node. 

	The iterator is moved on position forward.

	\throw overflow_error if the iterator is not positioned on a
	current node
    */
    Dnode * del() 
    { return static_cast<Dnode*>(Dlink::Iterator::del()); }

    /// Same as del() but without exception check
    Dnode * del_ne() noexcept
    { return static_cast<Dnode*>(Dlink::Iterator::del_ne()); }
  };
};

template <typename T> Dnode<T> * Dlink::to_dnode() noexcept
{
  return static_cast<Dnode<T>*>(this);
}

template <typename T> const Dnode<T> * Dlink::to_dnode() const noexcept
{
  return static_cast<const Dnode<T>*>(this);
}

template <typename T> T & Dlink::to_data() noexcept
{
  return to_dnode<T>()->get_data();
}

template <typename T> const T & Dlink::to_data() const noexcept
{
  return to_dnode<T>()->get_data();
}


}

# endif /* TPL_DNODE_H */
