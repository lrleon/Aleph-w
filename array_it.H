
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

#ifndef ARRAY_IT_H
#define ARRAY_IT_H

/** @file array_it.H
    @brief Iterator wrapper for C++ raw arrays and circular buffers.

    Provides Array_Iterator for iterating over raw C arrays with bounds
    checking, including support for circular array regions. Also provides
    Array_Container as a lightweight wrapper that makes a raw array
    compatible with Aleph-w's functional interfaces.

    @ingroup Sequences
 *  @author Leandro Rabindranath León
*/

#include <cassert>
#include <cstddef>
#include <tuple>
#include <aleph.H>
#include <ahDefs.H>
#include <htlist.H>
#include <ah-errors.H>

namespace Aleph {

template <typename T>
class Array_Container;

/** @brief Iterator wrapper for C++ raw arrays.

    Provides a full iterator interface for raw C arrays, including support
    for circular buffers where the logical sequence wraps around the
    physical array boundaries.

    The iterator supports:
    - Forward and backward traversal
    - Bounds checking with exception throwing (or no-exception variants)
    - Circular array regions with arbitrary first/last indices
    - Position tracking

    @note Thread-safety: `Array_Iterator` is a mutable value type with no
          shared state; it does not synchronize access to its own state
          (`pos`, `idx`, ...). Reading (e.g. `is_last()`, `has_curr()`) and
          mutating (e.g. `next_ne()`, `reset_last()`, `set_pos()`) the same
          instance concurrently from different threads without external
          synchronization is a data race. The usual "distinct objects,
          distinct threads" rule applies.

    @tparam T Element type.

    @ingroup Sequences
*/
template <class T>
class Array_Iterator
{
  T *ptr = nullptr;
  std::ptrdiff_t dim = 0;
  std::ptrdiff_t num_items = 0;
  std::ptrdiff_t idx = 0;
  std::ptrdiff_t first = 0;
  std::ptrdiff_t last = 0;
  std::ptrdiff_t pos = 0;

  /// @cond INTERNAL
  static void ensure_base_pointer(T *p, const size_t sz)
  {
    ah_invalid_argument_if(sz > 0 and p == nullptr)
      << "Array_Iterator(): ptr == nullptr with dim > 0";
  }

  static void ensure_num_items(size_t sz, size_t n)
  {
    ah_domain_error_if(n > sz) << "Array_Iterator(): num_items greater than dim";
  }

  static void ensure_index_in_range(const size_t sz, const std::ptrdiff_t value, const char *msg)
  {
    ah_domain_error_if(value < 0 or static_cast<size_t>(value) >= sz) << msg;
  }

  static std::ptrdiff_t compute_last_index(const size_t n) noexcept
  {
    return n == 0 ? 0 : static_cast<std::ptrdiff_t>(n - 1);
  }
  /// @endcond

public:
  /// The type of elements being iterated.
  using Item_Type = T;

  /** @brief Get the base pointer of the array.
      @return Pointer to the underlying array.
  */
  T *get_base() noexcept
  {
    return ptr;
  }

  /** @brief Get the base pointer of the array (const version).
      @return Const pointer to the underlying array.
  */
  [[nodiscard]] constexpr const T *get_base() const noexcept
  {
    return ptr;
  }

  /// Default constructor - creates an invalid iterator.
  Array_Iterator() = default;

  /** @brief Construct an iterator over an array.

      Creates an iterator for elements [0, n) in an array of size sz.

      @param p Pointer to the array.
      @param sz Physical size of the array.
      @param n Number of valid items (logical size).

      @throw std::invalid_argument if p is null but sz > 0.
      @throw std::domain_error if n > sz.
  */
  Array_Iterator(T *p, const size_t sz, const size_t n)
    : ptr(p), dim(sz), num_items(n), last(compute_last_index(n))
  {
    ensure_base_pointer(ptr, sz);
    ensure_num_items(sz, n);
  }

  /** @brief Construct an iterator without exception checking.

      Same as the regular constructor but performs assertions instead
      of throwing exceptions. Use only when you are certain the
      parameters are valid.

      @param p Pointer to the array.
      @param sz Physical size of the array.
      @param n Number of valid items.
  */
  Array_Iterator(NoExceptionCtor, T *p, const size_t sz, const size_t n)
    : ptr(p), dim(sz), num_items(n), last(compute_last_index(n))
  {
    assert(ptr);
    assert(num_items <= dim);
  }

  /** @brief Construct an iterator over a circular array region.

      Creates an iterator for a circular array where the logical
      sequence starts at index f and ends at index l, possibly
      wrapping around the array boundaries.

      @param p Pointer to the array.
      @param sz Physical size of the array.
      @param n Number of valid items.
      @param f First index (starting position).
      @param l Last index (ending position).

      @throw std::invalid_argument if p is null but sz > 0.
      @throw std::domain_error if parameters are inconsistent.
  */
  Array_Iterator(T *p, const size_t sz, const size_t n, const std::ptrdiff_t f, const std::ptrdiff_t l)
    : ptr(p), dim(sz), num_items(n), idx(f), first(f), last(n == 0 ? f : l)
  {
    ensure_base_pointer(ptr, sz);
    ensure_num_items(sz, n);
    ah_domain_error_if(dim == 0 and num_items > 0)
      << "Array_Iterator(): dim == 0 but num_items > 0";
    if (dim > 0)
      {
        ensure_index_in_range(dim, first, "Array_Iterator(): first >= dim");
        ensure_index_in_range(dim, last, "Array_Iterator(): last >= dim");
      }
  }

  /** @brief Construct a circular iterator without exception checking.

      @param p Pointer to the array.
      @param sz Physical size of the array.
      @param n Number of valid items.
      @param f First index.
      @param l Last index.
  */
  Array_Iterator(NoExceptionCtor, T *p, const size_t sz, const size_t n, const std::ptrdiff_t f,
                 const std::ptrdiff_t l)
    : ptr(p), dim(sz), num_items(n), idx(f), first(f), last(n == 0 ? f : l)
  {
    assert(ptr);
    assert(num_items <= dim);
    assert(dim == 0 or (first >= 0 and first < dim));
    assert(dim == 0 or (last >= 0 and last < dim));
  }

  /** @brief Construct an iterator from an Array_Container.
      @param c Container to iterate over.
  */
  explicit Array_Iterator(const Array_Container<T> &c)
    : Array_Iterator(c.get_base(), c.capacity(), c.size())
  {}

  /** @brief Check if there is a current valid item.
      @return true if positioned at a valid item, false otherwise.
  */
  [[nodiscard]] bool has_curr() const noexcept
  {
    return pos >= 0 and pos < num_items;
  }

  /** @brief Check if positioned at the last item.
      @return `true` only if there is a current item and it is the last one;
              `false` for empty or singular iterators.
      @note Complexity: O(1).
  */
  [[nodiscard]] bool is_last() const noexcept
  {
    return has_curr() and pos == num_items - 1;
  }

  /** @brief Get the current position index.
      @return Logical position (0 to num_items-1).

      The position is a `std::ptrdiff_t`: signed, for the -1 before the
      first item, and of 64 bits on every 64-bit system. It was a `long`,
      which has 32 bits on 64-bit Windows, where a container may hold
      2^31 items or more; on Linux and on macOS `std::ptrdiff_t` is
      `long` itself, so nothing changes there.
  */
  [[nodiscard]] constexpr std::ptrdiff_t get_pos() const noexcept
  {
    return pos;
  }

  /** @brief Get the current item without bounds checking.
      @return Reference to the current item.
      @warning Does not check bounds - use only when you know the iterator is valid.
  */
  T &get_curr_ne() const noexcept
  {
    return ptr[idx];
  }

  /** @brief Get the current item with bounds checking.
      @return Reference to the current item.
      @throw std::underflow_error if positioned before the first item.
      @throw std::overflow_error if positioned past the last item.
  */
  T &get_curr() const
  {
    ah_underflow_error_if(pos < 0) << "Array_Iterator::get_curr(): no current item";

    ah_overflow_error_if(pos >= num_items) << "Array_Iterator::get_curr(): no current item";

    return ptr[idx];
  }

  /** @brief Advance to the next item without bounds checking.
      @warning Does not check bounds.
  */
  void next_ne() noexcept
  {
    if (++idx == dim)
      idx = 0;
    ++pos;
  }

  /** @brief Advance to the next item with bounds checking.
      @throw std::overflow_error if already at or past the end.
  */
  void next()
  {
    ah_overflow_error_if(num_items == 0 or pos >= num_items)
      << "Array_Iterator::next(): no current item";
    next_ne();
  }

  /** @brief Move to the previous item without bounds checking.
      @warning Does not check bounds.
  */
  void prev_ne() noexcept
  {
    if (--idx < 0)
      idx = dim - 1;
    --pos;
  }

  /** @brief Move to the previous item with bounds checking.
      @throw std::underflow_error if already at or before the beginning.
  */
  void prev()
  {
    ah_underflow_error_if(num_items == 0 or pos < 0) << "Array_Iterator::prev(): no current item";
    prev_ne();
  }

  /// Reset the iterator to the first item.
  void reset() noexcept
  {
    idx = first;
    pos = 0;
  }

  /// Reset the iterator to the first item (alias for reset()).
  void reset_first() noexcept
  {
    reset();
  }

  /// Reset the iterator to the last item.
  void reset_last() noexcept
  {
    idx = last;
    pos = num_items - 1;
  }

  /** @brief Move the iterator to the logical position `new_pos`.

      Sets the logical position and recomputes the physical (possibly
      circular) index as `idx = (first + new_pos) % dim`. This mapping is
      consistent with the wraparound performed by `next_ne()`/`prev_ne()` and
      with the end state produced by `end()` (`pos == num_items`), enabling
      O(1) random-access positioning.

      @param[in] new_pos Logical position in `[0, num_items]`, where
             `num_items` denotes the end state.
      @note Complexity: O(1).
      @warning No bounds checking: `new_pos` outside `[0, num_items]` yields an
               iterator with no current item.
  */
  void set_pos(const std::ptrdiff_t new_pos) noexcept
  {
    pos = new_pos;
    if (dim > 0)
      idx = (first + new_pos) % dim;
  }

  /** @brief Put the iterator at the end (past the last item).

      The end state is defined as the logical position `num_items`, so that
      `get_pos()` distances remain consistent for random-access adapters even
      when the container is empty (`begin` and `end` are both position 0).
  */
  void end() noexcept
  {
    set_pos(num_items);
  }
};

/** @brief Create an iterator for a raw array.

    @tparam T Element type.
    @param array Pointer to the array.
    @param n Number of elements.
    @return Array_Iterator for the array.

    @ingroup Sequences
*/
template <typename T>
[[nodiscard]] inline Array_Iterator<T> get_array_it(const T *array, size_t n)
{
  return Array_Iterator<T>(const_cast<T *>(array), n, n);
}

/** @brief Create an Array_Container from a raw array.

    @tparam T Element type.
    @param array Pointer to the array.
    @param n Number of elements.
    @return Array_Container wrapping the array.

    @ingroup Sequences
*/
template <typename T>
[[nodiscard]] inline Array_Container<T> make_array_container(T *array, size_t n)
{
  return Array_Container<T>(array, n);
}

/** @brief Lightweight wrapper that provides Aleph-w container interface for raw arrays.

    This class wraps a raw C array pointer and size, providing:
    - Size and capacity queries
    - First/last element access
    - Iterator access
    - Compatibility with Aleph-w functional methods (map, filter, fold, etc.)

    The container does not own the array - it is a non-owning view.

    @note Constness is shallow, as in `std::span`: a `const Array_Container<T>`
          still gives mutable access to the elements through `get_first()`,
          `get_last()`, `get_base()` and its iterators. For read-only access use
          `Array_Container<const T>`.

    @tparam T Element type.

    @ingroup Sequences
*/
template <typename T>
class Array_Container : public GenericTraverse<Array_Container<T>>,
                        public LocateFunctions<Array_Container<T>, T>,
                        public FunctionalMethods<Array_Container<T>, T>,
                        public GenericKeys<Array_Container<T>, T>,
                        public EqualSequenceMethod<Array_Container<T>>,
                        public StlAlephIterator<Array_Container<T>>
{
  T *base = nullptr;
  size_t n = 0;

public:
  /// The type of elements in the container.
  using Item_Type = T;

  /** @brief Get the base pointer.
      @return Pointer to the underlying array.
  */
  T *get_base() const noexcept
  {
    return base;
  }

  /** @brief Construct a container wrapping a raw array.

      @param base_ptr Pointer to the array.
      @param d Size of the array.
  */
  Array_Container(T *base_ptr, const size_t d) : base(base_ptr), n(d)
  {
    // empty
  }

  /** @brief Check if the container is empty.
      @return true if size is 0.
  */
  [[nodiscard]] constexpr bool is_empty() const noexcept
  {
    return n == 0;
  }

  /** @brief Get the number of elements.
      @return Number of elements.
  */
  [[nodiscard]] constexpr size_t size() const noexcept
  {
    return n;
  }

  /** @brief Get the capacity.
      @return Same as size() for this container.
  */
  [[nodiscard]] constexpr size_t capacity() const noexcept
  {
    return n;
  }

  /** @brief Get the first element.
      @return Reference to the first element.
      @throw std::underflow_error if empty.
  */
  T &get_first() const
  {
    ah_underflow_error_if(n == 0) << "Array_Container::get_first(): n == 0";
    return base[0];
  }

  /** @brief Get the last element.
      @return Reference to the last element.
      @throw std::underflow_error if empty.
  */
  T &get_last() const
  {
    ah_underflow_error_if(n == 0) << "Array_Container::get_last(): n == 0";
    return base[n - 1];
  }

  /** @brief Iterator type for Array_Container. */
  struct Iterator : public Array_Iterator<T>
  {
    /// Construct an iterator for the given container.
    Iterator(const Array_Container &c) : Array_Iterator<T>(c.base, c.n, c.n) {}
  };

  /** @brief Get an iterator to the beginning.
      @return Iterator positioned at the first element.
  */
  Iterator get_it() const
  {
    return Iterator(*this);
  }
};

}  // end namespace Aleph

#endif  // ARRAY_IT_H
