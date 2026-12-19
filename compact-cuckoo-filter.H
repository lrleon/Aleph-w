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

/** @file compact-cuckoo-filter.H
 *  @brief Memory-optimized Cuckoo filter with bit-packed fingerprints.
 *
 *  This is a space-optimized variant of \ref Aleph::Cuckoo_Filter that uses
 *  bit-packing to store fingerprints compactly. Instead of storing each
 *  fingerprint in a full `uint32_t`, the fingerprints of all the buckets are
 *  packed, one after the other, into one array of 64-bit words, using
 *  exactly `FingerprintBits` bits per entry.
 *
 *  ## Space Savings
 *
 *  With 8-bit fingerprints and 4 entries per bucket:
 *  - Standard `Cuckoo_Filter`: 16 bytes/bucket (4 × 32 bits)
 *  - `Compact_Cuckoo_Filter`: 4 bytes/bucket (4 × 8 bits)
 *  - **75% memory reduction**
 *
 *  ## Speed
 *
 *  A search compares the fingerprint with all the slots of a bucket at
 *  once when they fit in a 64-bit word, as they do with 8-, 12- and 16-bit
 *  fingerprints and four slots. With those, and the filter 90% full, an
 *  insertion, a search or a removal took from 0.75 to 1.15 times what it
 *  takes in `Cuckoo_Filter` with up to 100,000 items, and from 0.3 to 0.65
 *  times with a million, where only the compact filter fits in the cache;
 *  with ten million, where neither does, from 0.85 to 1.6 times (GCC 14
 *  and Clang 18, on one machine).
 *
 *  @tparam T Item type.
 *  @tparam FingerprintBits Number of bits per fingerprint (e.g., 8, 12, 16).
 *  @tparam EntriesPerBucket Associativity (number of slots per bucket).
 *
 *  @par False Positive Rate
 *  The theoretical FP rate is approximately
 *  `2 * EntriesPerBucket / 2^FingerprintBits`.  With the defaults
 *  (8-bit fingerprints, 4 entries per bucket) this is ~3.1 %.
 *
 *  @note Inserting the **same item twice** stores two fingerprints.
 *  After a single `remove()` the filter will still report the item as
 *  present.  Callers that need set semantics should guard with
 *  `contains()` before inserting.
 *
 *  @see Cuckoo_Filter for the variant with a 32-bit word for each slot.
 *
 *  @ingroup Hash
 *  @author Leandro Rabindranath León
 */

#ifndef ALEPH_COMPACT_CUCKOO_FILTER_H
#define ALEPH_COMPACT_CUCKOO_FILTER_H

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <algorithm>
#include <bit>
#include <utility>
#include <hash-fct.H>
#include <ah-errors.H>
#include <ahUtils.H>
// Not used here since 7.11.1; for the programs that take them from this header
#include <tpl_array.H>
#include <bitArray.H>

namespace Aleph {
/** @brief Memory-optimized Cuckoo Filter with bit-packed fingerprints.
 *
 *  @note Not thread-safe.  Concurrent reads (contains / size / etc.)
 *  are safe; any concurrent write (insert / remove / clear) requires
 *  external synchronisation.
 */
template <typename T, size_t FingerprintBits = 8, size_t EntriesPerBucket = 4> class Compact_Cuckoo_Filter
{
  static_assert(FingerprintBits > 0 and FingerprintBits <= 32, "Fingerprint bits must be between 1 and 32");
  static_assert(EntriesPerBucket > 0, "Entries per bucket must be > 0");

  using Fingerprint = uint32_t;
  using Word = std::uint64_t;

  static constexpr size_t bits_per_word = std::numeric_limits<Word>::digits;
  static constexpr size_t bits_per_bucket = EntriesPerBucket * FingerprintBits;

  // Mask to keep only the desired number of bits for fingerprint
  static constexpr Fingerprint fp_mask = (FingerprintBits == 32) ? 0xFFFFFFFF : (1U << FingerprintBits) - 1;

  /// The lowest bit of each slot of a bucket, if a word holds them all.
  static constexpr Word lowest_bits = []
  {
    Word bits = 0;
    if constexpr (bits_per_bucket <= bits_per_word)
      for (size_t i = 0; i < EntriesPerBucket; ++i)
        bits |= Word{1} << i * FingerprintBits;
    return bits;
  }();

  /// A bucket: its place in the words that hold the fingerprints of all of
  /// them. Its slots are the next EntriesPerBucket * FingerprintBits bits.
  struct Bucket
  {
    Word *words;       ///< The words of the filter
    size_t first_bit;  ///< Where the first slot of the bucket begins in them

    /// The `Bits` bits that begin at `bit`, which is a multiple of them, in
    /// the lowest bits of a word. Those above them are not theirs.
    template <size_t Bits> [[nodiscard]] Word read(const size_t bit) const noexcept
    {
      const size_t shift = bit % bits_per_word;
      const Word *word = words + bit / bits_per_word;
      if constexpr (bits_per_word % Bits == 0)  // they never go on in the next word
        return word[0] >> shift;
      else  // in two steps: to shift a word by all its bits is undefined
        return word[0] >> shift | word[1] << 1 << (bits_per_word - 1 - shift);
    }

    [[nodiscard]] Fingerprint get_slot(const size_t idx) const noexcept
    {
      return static_cast<Fingerprint>(read<FingerprintBits>(first_bit + idx * FingerprintBits)) & fp_mask;
    }

    void set_slot(const size_t idx, const Fingerprint fp) noexcept
    {
      const size_t bit = first_bit + idx * FingerprintBits;
      const size_t shift = bit % bits_per_word;
      Word *word = words + bit / bits_per_word;
      const Word change = get_slot(idx) ^ fp;
      word[0] ^= change << shift;
      if constexpr (bits_per_word % FingerprintBits != 0)
        word[1] ^= change >> 1 >> (bits_per_word - 1 - shift);
    }

    /// The first slot that holds `fp`, or EntriesPerBucket if none does.
    [[nodiscard]] size_t find(const Fingerprint fp) const noexcept
    {
      if constexpr (bits_per_bucket <= bits_per_word)  // all of them at once
        {
          // The slots that hold fp are zero in diff. A zero slot borrows from
          // the next one, which may then look like a zero too, but none
          // before the first zero does: the lowest bit of found is the
          // highest one of that first zero
          const Word diff = read<bits_per_bucket>(first_bit) ^ lowest_bits * fp;
          const Word found = (diff - lowest_bits) & ~diff & lowest_bits << (FingerprintBits - 1);
          return found == 0 ? EntriesPerBucket : static_cast<size_t>(std::countr_zero(found)) / FingerprintBits;
        }
      else
        {
          size_t i = 0;
          while (i < EntriesPerBucket and get_slot(i) != fp)
            ++i;
          return i;
        }
    }

    bool insert(const Fingerprint fp) noexcept
    {
      const size_t i = find(0);
      if (i == EntriesPerBucket)
        return false;
      set_slot(i, fp);
      return true;
    }

    [[nodiscard]] bool contains(const Fingerprint fp) const noexcept
    {
      return find(fp) != EntriesPerBucket;
    }

    bool remove(const Fingerprint fp) noexcept
    {
      const size_t i = find(fp);
      if (i == EntriesPerBucket)
        return false;
      set_slot(i, 0);
      return true;
    }

    void restore(Fingerprint fp, size_t idx)
    {
      set_slot(idx, fp);
    }

    [[nodiscard]] size_t swap_random_slot(Fingerprint &fp, std::mt19937 &rng)
    {
      std::uniform_int_distribution<size_t> dist(0, EntriesPerBucket - 1);
      const size_t idx = dist(rng);
      const Fingerprint old_fp = get_slot(idx);
      set_slot(idx, fp);
      fp = old_fp;
      return idx;
    }
  };

  /// Victim entry: a fingerprint that was displaced during a failed insert.
  struct Victim
  {
    size_t index = 0;
    Fingerprint fp = 0;
  };

  // The slots of all the buckets, in one array: an array in each bucket,
  // with a directory and blocks of its own, took hundreds of times the bits
  // that it held. Null in a moved-from filter, until it inserts.
  std::unique_ptr<Word[]> words;
  size_t num_items = 0;
  size_t num_buckets = 0;
  size_t bucket_mask = 0;
  mutable std::mt19937 rng_;

  static constexpr size_t max_kicks = 500;
  static constexpr size_t stash_size = 4;
  static constexpr double kTargetLoad = 0.9;
  Victim stash_[stash_size] = {};
  size_t stash_count_ = 0;

  /// The words that hold the slots of all the buckets, and one more: a
  /// slot is read together with the word after that where it begins.
  [[nodiscard]] size_t num_words() const noexcept
  {
    const size_t bits = num_buckets * bits_per_bucket;  // it fits: the constructor checks it
    return (bits - 1) / bits_per_word + 2;
  }

  /// The bucket `i`. The filter must have its words.
  [[nodiscard]] Bucket bucket(const size_t i) const noexcept
  {
    return {words.get(), i * bits_per_bucket};
  }

  [[nodiscard]] Fingerprint get_fingerprint(const T &item) const
  {
    auto fp = static_cast<Fingerprint>(dft_hash_fct(item, 0x12345678) & fp_mask);
    if (fp == 0)
      fp = 1;  // 0 is reserved for empty slot
    return fp;
  }

  [[nodiscard]] size_t index_hash(const T &item) const noexcept
  {
    return dft_hash_fct(item) & bucket_mask;
  }

  [[nodiscard]] size_t alt_index(const size_t i, Fingerprint fp) const
  {
    // h2(x) = h1(x) XOR hash(fp)
    // Both operands are in [0, bucket_mask], so the XOR result
    // stays in the same range, preserving perfect reversibility.
    return i ^ (murmur3hash(fp, 0x87654321) & bucket_mask);
  }

public:
  /**
   * @brief Construct a Compact Cuckoo Filter with a given capacity.
   * @param capacity Minimum number of items to support.
   * @param seed Optional RNG seed for deterministic kick sequences.
   *             Pass a fixed value in tests to eliminate flakiness.
   *             Defaults to a non-deterministic device seed.
   * @throws std::bad_alloc if memory allocation fails.
   * @throws std::overflow_error if the capacity asks for more buckets, or
   *         for more bits in them, than a size_t counts.
   * @note O(capacity / EntriesPerBucket).
   */
  explicit Compact_Cuckoo_Filter(size_t capacity, const std::optional<std::uint32_t> seed = std::nullopt)
    : rng_(seed.has_value() ? std::mt19937(seed.value())
                            : std::mt19937(std::random_device{}()))
  {
    // The buckets as a double first: for a capacity next to the largest
    // size_t they are more than a size_t counts, the conversion of such a
    // double is undefined, and past the largest power of two that a
    // size_t holds (2^63 where it has 64 bits), which a double holds
    // exactly, they have no next power of two
    constexpr double limit = static_cast<double>(std::numeric_limits<size_t>::max() / 2 + 1);
    const double needed = std::ceil(capacity / (EntriesPerBucket * kTargetLoad));
    ah_overflow_error_if(needed > limit)
      << "Compact_Cuckoo_Filter: " << capacity << " items ask for more buckets than a size_t counts";
    const auto needed_buckets = static_cast<size_t>(needed);
    // Round up to a power of 2 so that bucket_mask works as a modulo
    num_buckets = next_power_of_2(needed_buckets);
    if (num_buckets == 0)
      num_buckets = 1;
    bucket_mask = num_buckets - 1;
    ah_overflow_error_if(num_buckets > std::numeric_limits<size_t>::max() / bits_per_bucket)
      << "Compact_Cuckoo_Filter: " << capacity << " items ask for more bits than a size_t counts";
    words = std::make_unique<Word[]>(num_words());
  }

  /** @brief Copy the buckets, the stash and the generator of another filter.
   *  @param[in] other filter to copy.
   *  @throws std::bad_alloc if the buckets cannot be allocated.
   */
  Compact_Cuckoo_Filter(const Compact_Cuckoo_Filter & other)
    : words(other.words == nullptr ? nullptr : new Word[other.num_words()]),
      num_items(other.num_items), num_buckets(other.num_buckets), bucket_mask(other.bucket_mask),
      rng_(other.rng_), stash_count_(other.stash_count_)
  {
    if (words != nullptr)
      std::copy_n(other.words.get(), num_words(), words.get());
    std::copy(other.stash_, other.stash_ + stash_size, stash_);
  }

  /** @brief Take the items of another filter, which is left as an empty
   *         filter of the same capacity, with no buckets until it inserts.
   *
   *  The implicit move took the buckets but copied their count and their
   *  mask: the moved-from filter then indexed buckets that it no longer
   *  had. Now its first insertion allocates them, and it draws its kicks
   *  from a copy of its generator.
   *
   *  @param[in,out] other filter to move from.
   *  @note O(1).
   */
  Compact_Cuckoo_Filter(Compact_Cuckoo_Filter && other) noexcept
    : words(std::move(other.words)), num_items(std::exchange(other.num_items, 0)),
      num_buckets(other.num_buckets), bucket_mask(other.bucket_mask), rng_(other.rng_),
      stash_count_(std::exchange(other.stash_count_, 0))
  {
    std::copy(other.stash_, other.stash_ + stash_size, stash_);
  }

  /** @brief Copy the buckets, the stash and the generator of another filter.
   *  @param[in] other filter to copy.
   *  @return this filter.
   *  @throws std::bad_alloc if the buckets cannot be allocated. Then this
   *          filter is as it was.
   */
  Compact_Cuckoo_Filter & operator = (const Compact_Cuckoo_Filter & other)
  {
    Compact_Cuckoo_Filter copy(other);
    swap(copy);
    return *this;
  }

  /** @brief Exchange this filter with another, which is left with the
   *         previous state of this one.
   *  @param[in,out] other filter to move from.
   *  @return this filter.
   *  @note Complexity: O(1).
   */
  Compact_Cuckoo_Filter & operator = (Compact_Cuckoo_Filter && other) noexcept
  {
    swap(other);
    return *this;
  }

  /** @brief Exchange in O(1) the state of this filter and another.
   *  @param[in,out] other filter to exchange with.
   */
  void swap(Compact_Cuckoo_Filter & other) noexcept
  {
    words.swap(other.words);
    std::swap(num_items, other.num_items);
    std::swap(num_buckets, other.num_buckets);
    std::swap(bucket_mask, other.bucket_mask);
    std::swap(rng_, other.rng_);
    std::swap(stash_, other.stash_);
    std::swap(stash_count_, other.stash_count_);
  }

  /** @brief Return the number of items currently in the filter.
   *  @return Current item count.
   *  @throws none.
   */
  [[nodiscard]] size_t size() const noexcept
  {
    return num_items;
  }

  /** @brief Return whether the filter contains no items.
   *  @return `true` if the filter has no items.
   *  @throws none.
   */
  [[nodiscard]] bool empty() const noexcept
  {
    return num_items == 0;
  }

  /** @brief Synonym for empty() in traditional Aleph style.
   *  @return `true` if the filter has no items.
   *  @throws none.
   */
  [[nodiscard]] bool is_empty() const noexcept
  {
    return empty();
  }

  /** @brief Return the total number of fingerprint slots (including stash).
   *  @return Total slot count.
   *  @throws none.
   */
  [[nodiscard]] size_t capacity() const noexcept
  {
    return num_buckets * EntriesPerBucket + stash_size;
  }

  /** @brief Return the load factor of the filter (relative to capacity()).
   *  @return Ratio of stored items to total slots.
   *  @throws none.
   */
  [[nodiscard]] double load_factor() const noexcept
  {
    return 1.0 * num_items / capacity();
  }

  /** @brief Return the memory that the filter has allocated, in bytes.
   *  @return Byte count of the array of the buckets, which is all that the
   *          filter allocates; 0 in a moved-from filter, until it inserts.
   *          It does not include `sizeof(*this)`.
   *  @throws none.
   */
  [[nodiscard]] size_t memory_usage() const noexcept
  {
    return words == nullptr ? 0 : num_words() * sizeof(Word);
  }

  /**
   * @brief Insert an item into the filter.
   * @param item Item to insert.
   * @return `true` if insertion succeeded, `false` if filter is full.
   * @throws std::bad_alloc if the filter was moved from and its buckets
   *         cannot be allocated.
   * @note Amortised O(1); the first insertion into a moved-from filter
   *       allocates its buckets, in O(capacity / EntriesPerBucket).
   */
  bool insert(const T &item)
  {
    if (words == nullptr)  // moved from
      words = std::make_unique<Word[]>(num_words());

    const Fingerprint fp = get_fingerprint(item);
    size_t i1 = index_hash(item);
    size_t i2 = alt_index(i1, fp);

    if (bucket(i1).insert(fp))
      {
        ++num_items;
        return true;
      }

    if (bucket(i2).insert(fp))
      {
        ++num_items;
        return true;
      }

    // Both buckets full, start kicking
    std::uniform_int_distribution<int> coin(0, 1);
    size_t curr_idx = coin(rng_) ? i1 : i2;
    Fingerprint curr_fp = fp;
    struct Kick_Record
    {
      size_t bucket_idx = 0;
      size_t slot_idx = 0;
      Fingerprint original_fp = 0;
    };
    Kick_Record history[max_kicks];
    size_t history_size = 0;

    for (size_t kick = 0; kick < max_kicks; ++kick)
      {
        const size_t slot_idx = bucket(curr_idx).swap_random_slot(curr_fp, rng_);
        history[history_size++] = {curr_idx, slot_idx, curr_fp};
        curr_idx = alt_index(curr_idx, curr_fp);
        if (bucket(curr_idx).insert(curr_fp))
          {
            ++num_items;
            return true;
          }
      }

    // Kick chain exhausted — save the displaced fingerprint in the stash
    if (stash_count_ < stash_size)
      {
        stash_[stash_count_++] = {curr_idx, curr_fp};
        ++num_items;
        return true;
      }

    while (history_size > 0)
      {
        const Kick_Record & rec = history[--history_size];
        bucket(rec.bucket_idx).restore(rec.original_fp, rec.slot_idx);
      }

    return false;  // Filter and stash both full
  }

  /** @brief Alias for insert().
   *  @param item Item to insert.
   *  @return `true` if insertion succeeded, `false` if filter is full.
   *  @throws none.
   */
  bool append(const T &item)
  {
    return insert(item);
  }

  /**
   * @brief Test membership.
   * @param item Item to check.
   * @return `true` if item is likely present, `false` if definitely not.
   * @throws none.
   * @note O(1).
   */
  [[nodiscard]] bool contains(const T &item) const
  {
    if (num_items == 0)  // also a moved-from filter, which has no buckets
      return false;

    const Fingerprint fp = get_fingerprint(item);
    const size_t i1 = index_hash(item);
    const size_t i2 = alt_index(i1, fp);

    if (bucket(i1).contains(fp) or bucket(i2).contains(fp))
      return true;

    for (size_t i = 0; i < stash_count_; ++i)
      if (stash_[i].fp == fp and (stash_[i].index == i1 or stash_[i].index == i2))
        return true;

    return false;
  }

  /**
   * @brief Remove an item from the filter.
   * @param item Item to remove.
   * @return `true` if an instance of the item was removed.
   * @throws none.
   * @note O(1).
   */
  bool remove(const T &item)
  {
    if (num_items == 0)  // also a moved-from filter, which has no buckets
      return false;

    const Fingerprint fp = get_fingerprint(item);
    const size_t i1 = index_hash(item);
    const size_t i2 = alt_index(i1, fp);

    if (bucket(i1).remove(fp) or bucket(i2).remove(fp))
      {
        --num_items;
        return true;
      }

    // Check the stash
    for (size_t i = 0; i < stash_count_; ++i)
      if (stash_[i].fp == fp and (stash_[i].index == i1 or stash_[i].index == i2))
        {
          stash_[i] = stash_[--stash_count_];  // swap with last
          --num_items;
          return true;
        }

    return false;
  }

  /** @brief Clear the filter.
   *  @throws none.
   *  @note O(num_buckets * EntriesPerBucket).
   */
  void clear()
  {
    if (words != nullptr)  // a moved-from filter has none
      std::fill_n(words.get(), num_words(), Word{0});
    num_items = 0;
    stash_count_ = 0;
  }
};
}  // namespace Aleph

#endif  // ALEPH_COMPACT_CUCKOO_FILTER_H
