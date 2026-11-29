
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


/** @file tpl_dynSkipList.H
 *  @brief Dynamic ordered set implemented with a Skip List.
 *
 *  DynSkipList<Key, Compare> is a dynamic set that automatically manages
 *  memory for its elements. It uses a Skip List as the underlying data
 *  structure, providing expected O(log n) time for search, insert, and
 *  delete operations.
 *
 *  ## Features
 *  - Automatic memory management (RAII)
 *  - Expected O(log n) for all operations
 *  - Simple implementation (no rotations like balanced trees)
 *  - Good cache locality for sequential access
 *  - Functional programming operations (map, filter, fold, etc.)
 *
 *  ## Comparison with DynSetTree
 *  - DynSkipList uses randomization; DynSetTree uses deterministic balancing
 *  - Skip lists are simpler to implement and reason about
 *  - Both provide O(log n) operations (expected vs worst-case)
 *  - Skip lists are easier to make concurrent (not implemented here)
 *
 *  The levels come from a Random_Source: by default, from a SplitMix64
 *  inside the list, with a seed of its own; with a seed, from a
 *  Gsl_Compatible_Rng, the Mersenne twister with the numbers of the one of
 *  [GSL - GNU Scientific Library](https://www.gnu.org/software/gsl/), which
 *  it used before: for a seed, the levels are the same.
 *
 *  @see DynSetTree DynSetHash
 *  @see Pugh, W. "Skip Lists: A Probabilistic Alternative to Balanced Trees" (1990)
 *
 *  @ingroup Trees
 *  @ingroup Sets
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_DYNSKIPLIST_H
# define TPL_DYNSKIPLIST_H

# include <climits>
# include <ctime>
# include <type_traits>
# include <utility>
# include <initializer_list>
# include <ah-random.H>
# include <ah-errors.H>
# include <ah-args-ctor.H>
# include <ahDry.H>
# include <ahFunctional.H>
# include <ahIterator.H>
# include <ah-iterator.H>
# include <ah-dry.H>

namespace Aleph {

/** @brief Dynamic ordered set implemented with a Skip List.
 *
 *  DynSkipList<Key, Compare> is a dynamic set that automatically manages
 *  memory for its elements. It uses a Skip List as the underlying data
 *  structure, providing expected O(log n) time for search, insert, and
 *  delete operations.
 *
 *  The levels come from a Random_Source: by default, from a SplitMix64
 *  inside the list, with a seed of its own; with a seed, that of a
 *  constructor or of set_seed(), from a Gsl_Compatible_Rng, the Mersenne
 *  twister with the numbers of the one of [GSL - GNU Scientific
 *  Library](https://www.gnu.org/software/gsl/), which it used before: for a
 *  seed, the levels are the same. random_source() gives the source, which
 *  can be asked for a SplitMix64 with a seed.
 *
 *  @tparam Key Type of elements stored in the set.
 *  @tparam Compare Comparison functor (default: std::less<Key>).
 *
 *  @par Complexity
 *  - Search: O(log n) expected
 *  - Insert: O(log n) expected
 *  - Delete: O(log n) expected
 *  - Min/Max: O(1) / O(n)
 *  - size(): O(1)
 *
 *  @see DynSetTree DynSetHash
 *  @ingroup Sequences
 *
 *  @note A growing `std::vector` copies these objects instead of moving them:
 *  their move constructor is not `noexcept`, because it leaves the source
 *  empty and usable, which allocates its header, and `std::vector` moves only
 *  what cannot throw. The containers of Aleph do not copy them to grow:
 *  `Array` moves its items, and `DynList` and `DynArray` never relocate them.
 */
template <typename Key, class Compare = std::less<Key>>
class DynSkipList
    : public GenericTraverse<DynSkipList<Key, Compare>>,
      public SpecialCtors<DynSkipList<Key, Compare>, Key>,
      public LocateFunctions<DynSkipList<Key, Compare>, Key>,
      public FunctionalMethods<DynSkipList<Key, Compare>, Key>,
      public GenericItems<DynSkipList<Key, Compare>, Key>,
      public StlAlephIterator<DynSkipList<Key, Compare>>
{
public:

  /// The type of container
  using Set_Type = DynSkipList;

  /// The type of element that stores the container
  using Item_Type = Key;

  /// The type of element that stores the container
  using Key_Type = Key;

  /// Maximum number of levels (supports up to 2^32 elements efficiently)
  static constexpr int maxLevel = 32;

  /// Default probability for level generation (0.5 = geometric distribution)
  static constexpr double defaultProbability = 0.5;

private:

  /// Internal node structure
  struct Node
  {
    Key key;
    int level;
    Node ** forward;

    Node(const Key & k, int lvl) : key(k), level(lvl)
    {
      forward = new Node*[lvl];
      for (int i = 0; i < lvl; ++i)
        forward[i] = nullptr;
    }

    Node(Key && k, int lvl) : key(std::move(k)), level(lvl)
    {
      forward = new Node*[lvl];
      for (int i = 0; i < lvl; ++i)
        forward[i] = nullptr;
    }

    // Dummy header node constructor
    explicit Node(int lvl) : level(lvl)
    {
      forward = new Node*[lvl];
      for (int i = 0; i < lvl; ++i)
        forward[i] = nullptr;
    }

    ~Node()
    {
      delete[] forward;
    }
  };

  Node * header;
  mutable Random_Source r;  // random number generator, drawn from by const members
  size_t num_nodes = 0;
  int current_level = 1;
  double probability;
  Compare cmp;

  // The seed of the generator, modulo 2^32 - 1, as it was taken for GSL
  static unsigned long generator_seed(const unsigned long seed) noexcept
  {
    return seed % static_cast<unsigned long>(Gsl_Compatible_Rng::max());
  }

  int random_level() const noexcept
  {
    int lvl = 1;
    while (r.uniform() < probability and lvl < maxLevel)
      ++lvl;
    return lvl;
  }

  // Check if two keys are equal using the comparator
  bool keys_equal(const Key & k1, const Key & k2) const noexcept
  {
    return not cmp(k1, k2) and not cmp(k2, k1);
  }

  // An empty list of probability p, whose comparison is a copy of c: the
  // one that a move builds, without a copy assignment of the comparison.
  // Its generator is not seeded
  DynSkipList(const double p, const Compare & c)
    : probability(p), cmp(c)
  {
    header = new Node(maxLevel);
  }

  // The same, with c moved: for a comparison that cannot be copied
  DynSkipList(const double p, Compare && c)
    : probability(p), cmp(std::move(c))
  {
    header = new Node(maxLevel);
  }

  // What a move takes of the comparison c: c to copy, if it can be copied,
  // so that the source keeps its own; else c to move
  static decltype(auto) comparison_to_take(Compare & c) noexcept
  {
    if constexpr (std::is_copy_constructible_v<Compare>)
      return static_cast<const Compare &>(c);
    else
      return std::move(c);
  }

  // Exchanges with other all but the comparison
  void swap_but_comparison(DynSkipList & other) noexcept
  {
    std::swap(header, other.header);
    r.swap(other.r);
    std::swap(num_nodes, other.num_nodes);
    std::swap(current_level, other.current_level);
    std::swap(probability, other.probability);
  }

public:

  /** @brief Seeds the Mersenne Twister of the list, as `gsl_rng_set()`
      did: the levels are from then on those of GSL for the seed.

      A list that was given no seed makes its Mersenne Twister here.

      @param[in] seed The seed.
      @throw std::bad_alloc If the list has no Mersenne Twister and there
             is not enough memory for it; then it is unchanged.
  */
  void set_seed(unsigned long seed)
  {
    r.seed(Random_Source::Engine::Mersenne_Twister, seed);
  }

  /// The source of random numbers, which draws the levels.
  [[nodiscard]] Random_Source & random_source() noexcept { return r; }

  /// The source of random numbers, to look at it: its engine, or whether
  /// it is equal to another one.
  [[nodiscard]] const Random_Source & random_source() const noexcept { return r; }

  /** @brief The Mersenne Twister of the list, which a list that was given
      no seed makes here, and draws from it from then on.

      @deprecated It makes a generator of some 2500 bytes in a list that
      has none; use random_source(). It goes in 8.0.0.
      @return The Mersenne Twister: Random_Source::mersenne_twister().
      @throw std::bad_alloc If the list has no Mersenne Twister and there
             is not enough memory for it.
  */
  [[deprecated("it makes a Mersenne Twister in a list that has none: "
               "use random_source(); it goes in 8.0.0")]]
  [[nodiscard]] Gsl_Compatible_Rng & rng() { return r.mersenne_twister(); }

# if ALEPH_WITH_GSL
  /** @brief A `gsl_rng` whose numbers come from the Mersenne Twister of
      the list, which a list that was given no seed makes here.

      @deprecated The generator is no longer of GSL; use random_source().
      It goes in 8.0.0.
      @return The `gsl_rng`, which the list frees.
      @throw std::bad_alloc If there is not enough memory, the first time.
  */
  [[deprecated("the generator is no longer of GSL: use random_source(); it goes in 8.0.0")]]
  gsl_rng * gsl_rng_object() { return r.gsl(); }
# endif

  /** @brief Construct a DynSkipList with given seed and probability, whose
   *         levels are those of GSL for the seed: it draws them from a
   *         Mersenne Twister, in dynamic memory.
   *  @param[in] seed Random seed for level generation, taken modulo
   *             2^32 - 1, as it was for GSL.
   *  @param[in] p Probability for level increase (default 0.5); it must be
   *             strictly between 0 and 1.
   *  @throw domain_error if `p` is not in (0, 1): with `p >= 1` every node
   *         would get the maximum level, and with `p <= 0` every node
   *         level 1; in both cases searches degrade to linear time.
   *  @throw bad_alloc if there is not enough memory.
   */
  DynSkipList(unsigned long seed, double p = defaultProbability)
    : r(Random_Source::Engine::Mersenne_Twister, generator_seed(seed)), probability(p)
  {
    ah_domain_error_if(not (p > 0.0 and p < 1.0))
      << "DynSkipList: probability " << p << " is not in (0, 1)";
    header = new Node(maxLevel);
  }

  /** @brief Construct a DynSkipList that draws its levels from a SplitMix64
   *         with a seed of its own.
   *  @param[in] p Probability for level increase (default 0.5); it must be
   *             strictly between 0 and 1.
   *  @throw domain_error if `p` is not in (0, 1), as the constructor with
   *         a seed.
   *  @throw bad_alloc if there is not enough memory for the header.
   */
  explicit DynSkipList(double p = defaultProbability)
    : probability(p)
  {
    ah_domain_error_if(not (p > 0.0 and p < 1.0))
      << "DynSkipList: probability " << p << " is not in (0, 1)";
    header = new Node(maxLevel);
  }

  Special_Ctors(DynSkipList, Key);

  /** @brief Copy constructor: the copy draws the levels of its nodes
   *         from a SplitMix64 with a seed of its own, whatever the
   *         generator of the list that it copies.
   *  @param[in] other the list to copy.
   *  @throw bad_alloc if there is not enough memory, or what the copy of a
   *         key throws; then the copy frees what it took.
   */
  DynSkipList(const DynSkipList & other)
    : GenericTraverse<DynSkipList<Key, Compare>>(),
      SpecialCtors<DynSkipList<Key, Compare>, Key>(),
      LocateFunctions<DynSkipList<Key, Compare>, Key>(),
      FunctionalMethods<DynSkipList<Key, Compare>, Key>(),
      GenericItems<DynSkipList<Key, Compare>, Key>(),
      StlAlephIterator<DynSkipList<Key, Compare>>(),
      probability(other.probability), cmp(other.cmp) // and a generator of its own
  {
    header = new Node(maxLevel);
    try
      {
        for (auto it = other.begin(); it.has_curr(); it.next())
          insert(it.get_curr());
      }
    catch (...)
      {
        // the copy is not built and its destructor does not run: what it
        // took is freed here
        empty();
        delete header;
        throw;
      }
  }

  /** @brief Move constructor: take the nodes, the generator and the
   *         comparison criterion of another list, which is left empty, and
   *         draws from then on from a SplitMix64 with a seed of its own, as
   *         a copy does.
   *
   *  The comparison criterion is copied, if it can be copied, so that
   *  @p other keeps its own; else it is moved, and @p other is left with
   *  one moved from.
   *
   *  @param[in,out] other the list to move from.
   *  @throw bad_alloc if there is not enough memory for the header left to
   *         @p other, or what the copy or the move of the comparison
   *         criterion throws; then @p other is unchanged, but for a
   *         comparison criterion that was moved.
   *  @note It allocates the header left to @p other, and no generator.
   */
  DynSkipList(DynSkipList && other)
    : DynSkipList(other.probability, comparison_to_take(other.cmp))
  {
    // the comparison is already taken from other: exchanging it again would
    // need its move assignment
    swap_but_comparison(other);
  }

  /// Destructor - frees all nodes and the random number generator
  ~DynSkipList()
  {
    empty();
    delete header;
  }

  /// Copy assignment operator
  DynSkipList & operator=(const DynSkipList & other)
  {
    if (this == &other)
      return *this;

    empty();
    probability = other.probability;
    cmp = other.cmp;
    // Keep our own random number generator
    
    for (auto it = other.begin(); it.has_curr(); it.next())
      insert(it.get_curr());

    return *this;
  }

  /** @brief Move assignment: free the nodes of this list, and exchange it
   *         with another, which is left empty with the generator of this
   *         one.
   *
   *  The previous assignment took the generator of @p other, which then
   *  drew levels from a null one. The nodes of this list are freed, as
   *  they were, so that @p other is left empty.
   *
   *  @param[in,out] other the list to move from.
   *  @return a reference to this list.
   *  @throw what swapping the comparisons throws; then this list is left
   *         empty, and @p other keeps its nodes.
   *  @note O(n), for the nodes of this list.
   */
  DynSkipList & operator=(DynSkipList && other) noexcept(noexcept(swap(other)))
  {
    if (this == &other)
      return *this;

    empty();
    swap(other);
    return *this;
  }

  /** @brief Swap contents with another DynSkipList.
   *  @param[in,out] other the list to exchange with.
   *  @throw what swapping the comparisons throws. They are exchanged first,
   *         so that, if that swap throws, nothing else is exchanged, and both
   *         lists are left as they were if it left its arguments as they
   *         were.
   */
  void swap(DynSkipList & other) noexcept(std::is_nothrow_swappable_v<Compare>)
  {
    // the swap that the specification evaluates: that of Compare found by
    // its arguments, else std::swap(); first, since it may throw
    using std::swap;
    swap(cmp, other.cmp);
    swap_but_comparison(other);
  }

  /** @brief Remove all elements from the set.
   *  After this call, the set is empty and size() returns 0.
   */
  void empty() noexcept
  {
    Node * curr = header->forward[0];
    while (curr != nullptr)
      {
        Node * next = curr->forward[0];
        delete curr;
        curr = next;
      }
    for (int i = 0; i < maxLevel; ++i)
      header->forward[i] = nullptr;
    num_nodes = 0;
    current_level = 1;
  }

  /** @brief Empties the container. 
      
      @throws none
      @see empty()
  */
  void clear() noexcept { empty(); }

  /// Return the number of elements in the set
  [[nodiscard]] size_t size() const noexcept { return num_nodes; }

  /// Return true if the set is empty
  [[nodiscard]] bool is_empty() const noexcept { return num_nodes == 0; }

  /// Get the comparison functor
  Compare & get_compare() noexcept { return cmp; }

  /// Get the comparison functor (const version)
  const Compare & get_compare() const noexcept { return cmp; }

  /** @brief Insert an element into the set.
   *
   *  If the key already exists, the insertion fails and nullptr is returned.
   *
   *  @param[in] key The key to insert.
   *  @return Pointer to the inserted key, or nullptr if already exists.
   *  @throw std::bad_alloc If memory allocation fails.
   */
  Key * insert(const Key & key)
  {
    Node * update[maxLevel];
    Node * x = header;

    // Find position
    for (int i = current_level - 1; i >= 0; --i)
      {
        while (x->forward[i] != nullptr and cmp(x->forward[i]->key, key))
          x = x->forward[i];
        update[i] = x;
      }

    x = x->forward[0];

    // Key already exists?
    if (x != nullptr and keys_equal(x->key, key))
      return nullptr;

    int lvl = random_level();

    if (lvl > current_level)
      {
        for (int i = current_level; i < lvl; ++i)
          update[i] = header;
        current_level = lvl;
      }

    Node * new_node = new Node(key, lvl);

    for (int i = 0; i < lvl; ++i)
      {
        new_node->forward[i] = update[i]->forward[i];
        update[i]->forward[i] = new_node;
      }

    ++num_nodes;
    return &new_node->key;
  }

  /** @brief Insert an element into the set (move version).
   *
   *  @param[in] key The key to insert (moved).
   *  @return Pointer to the inserted key, or nullptr if already exists.
   *  @throw std::bad_alloc If memory allocation fails.
   */
  Key * insert(Key && key)
  {
    Node * update[maxLevel];
    Node * x = header;

    for (int i = current_level - 1; i >= 0; --i)
      {
        while (x->forward[i] != nullptr and cmp(x->forward[i]->key, key))
          x = x->forward[i];
        update[i] = x;
      }

    x = x->forward[0];

    if (x != nullptr and keys_equal(x->key, key))
      return nullptr;

    int lvl = random_level();

    if (lvl > current_level)
      {
        for (int i = current_level; i < lvl; ++i)
          update[i] = header;
        current_level = lvl;
      }

    Node * new_node = new Node(std::move(key), lvl);

    for (int i = 0; i < lvl; ++i)
      {
        new_node->forward[i] = update[i]->forward[i];
        update[i]->forward[i] = new_node;
      }

    ++num_nodes;
    return &new_node->key;
  }

  /** @brief Insert an element, throwing if it already exists.
   *
   *  @param[in] key The key to insert.
   *  @return Reference to the inserted key.
   *  @throw std::domain_error If the key already exists.
   *  @throw std::bad_alloc If memory allocation fails.
   */
  Key & insert_unique(const Key & key)
  {
    Key * ptr = insert(key);
    ah_domain_error_if(ptr == nullptr)
      << "DynSkipList::insert_unique: key already exists";
    return *ptr;
  }

  /// Append method for Special_Ctors compatibility (aliases to insert)
  Key & append(const Key & key)
  {
    Key * ptr = insert(key);
    if (ptr == nullptr)
      return *search(key);  // Return existing if duplicate
    return *ptr;
  }

  /// @brief See `append(const Key & key)`.
  Key & append(Key && key)
  {
    if (Key * ptr = insert(std::move(key)); ptr != nullptr)
      return *ptr;

    // A repeated key: insert() moves the key only when it inserts it, so
    // `key` keeps its value here. As append(const Key &) does, return the
    // key already in the set.
    return *search(key);
  }

  /** @brief Search and insert if not found.
   *
   *  @param[in] key The key to search/insert.
   *  @return Pointer to existing or newly inserted key.
   */
  Key * search_or_insert(const Key & key)
  {
    Key * existing = search(key);
    if (existing != nullptr)
      return existing;
    return insert(key);
  }

  /** @brief Search for a key in the set.
   *
   *  @param[in] key The key to search for.
   *  @return Pointer to the key if found, nullptr otherwise.
   */
  [[nodiscard]] const Key * search(const Key & key) const noexcept
  {
    Node * x = header;
    
    for (int i = current_level - 1; i >= 0; --i)
      while (x->forward[i] != nullptr and cmp(x->forward[i]->key, key))
        x = x->forward[i];

    x = x->forward[0];
    
    if (x != nullptr and keys_equal(x->key, key))
      return &x->key;

    return nullptr;
  }

  /// \overload
  /// The same key, modifiable.
  [[nodiscard]] Key * search(const Key & key) noexcept
  {
    return const_cast<Key *>(std::as_const(*this).search(key));
  }

  /// Return true if the key exists in the set
  [[nodiscard]] bool has(const Key & key) const noexcept
  {
    return search(key) != nullptr;
  }

  /** @brief Checks if a key exists in the set.
      
      @param[in] key key to search for.
      @return true if key is present, false otherwise.
      @throws none
  */
  [[nodiscard]] bool contains(const Key & key) const noexcept { return has(key); }

  /// Alias for has()
  [[nodiscard]] bool exist(const Key & key) const noexcept { return has(key); }

  /** @brief Find a key, throwing if not found.
   *
   *  @param[in] key The key to find.
   *  @return Reference to the key.
   *  @throw std::domain_error If the key is not found.
   */
  [[nodiscard]] Key & find(const Key & key)
  {
    Key * ptr = search(key);
    ah_domain_error_if(ptr == nullptr)
      << "DynSkipList::find: key not found";
    return *ptr;
  }

  /// Const version of find()
  [[nodiscard]] const Key & find(const Key & key) const
  {
    const Key * ptr = search(key);
    ah_domain_error_if(ptr == nullptr)
      << "DynSkipList::find: key not found";
    return *ptr;
  }

  /** @brief Remove a key from the set.
   *
   *  @param[in] key The key to remove.
   *  @return 1 if the key was removed, 0 if not found.
   */
  size_t remove(const Key & key)
  {
    Node * update[maxLevel];
    Node * x = header;

    for (int i = current_level - 1; i >= 0; --i)
      {
        while (x->forward[i] != nullptr and cmp(x->forward[i]->key, key))
          x = x->forward[i];
        update[i] = x;
      }

    x = x->forward[0];

    if (x == nullptr or not keys_equal(x->key, key))
      return 0;

    for (int i = 0; i < current_level; ++i)
      {
        if (update[i]->forward[i] != x)
          break;
        update[i]->forward[i] = x->forward[i];
      }

    delete x;

    while (current_level > 1 and header->forward[current_level - 1] == nullptr)
      --current_level;

    --num_nodes;
    return 1;
  }

  /** @brief Remove and return a key.
   *
   *  @param[in] key The key to remove.
   *  @return The removed key.
   *  @throw std::domain_error If the key is not found.
   */
  Key del(const Key & key)
  {
    Node * update[maxLevel];
    Node * x = header;

    for (int i = current_level - 1; i >= 0; --i)
      {
        while (x->forward[i] != nullptr and cmp(x->forward[i]->key, key))
          x = x->forward[i];
        update[i] = x;
      }

    x = x->forward[0];

    ah_domain_error_if(x == nullptr or not keys_equal(x->key, key))
      << "DynSkipList::del: key not found";

    Key ret_val = std::move(x->key);

    for (int i = 0; i < current_level; ++i)
      {
        if (update[i]->forward[i] != x)
          break;
        update[i]->forward[i] = x->forward[i];
      }

    delete x;

    while (current_level > 1 and header->forward[current_level - 1] == nullptr)
      --current_level;

    --num_nodes;
    return ret_val;
  }

  /// Return the minimum element (first in sorted order)
  [[nodiscard]] const Key & min() const
  {
    ah_domain_error_if(is_empty()) << "DynSkipList::min: set is empty";
    return header->forward[0]->key;
  }

  /// Alias for min()
  [[nodiscard]] const Key & get_first() const { return min(); }

  /// Return the maximum element (last in sorted order)
  [[nodiscard]] const Key & max() const
  {
    ah_domain_error_if(is_empty()) << "DynSkipList::max: set is empty";
    
    Node * x = header->forward[0];
    while (x->forward[0] != nullptr)
      x = x->forward[0];
    return x->key;
  }

  /// Alias for max()
  [[nodiscard]] const Key & get_last() const { return max(); }

  // =========================================================================
  // Set operations
  // =========================================================================

  /** @brief Compute the union of two sets.
   *
   *  @param[in] other The other set.
   *  @return A new set containing all elements from both sets.
   */
  DynSkipList join(const DynSkipList & other) const
  {
    DynSkipList result(*this);
    for (auto it = other.begin(); it.has_curr(); it.next())
      result.insert(it.get_curr());
    return result;
  }

  /** @brief Compute the intersection of two sets.
   *
   *  @param[in] other The other set.
   *  @return A new set containing elements present in both sets.
   */
  DynSkipList intersect(const DynSkipList & other) const
  {
    DynSkipList result;
    for (auto it = begin(); it.has_curr(); it.next())
      if (other.has(it.get_curr()))
        result.insert(it.get_curr());
    return result;
  }

  /** @brief Compute the difference of two sets.
   *
   *  @param[in] other The other set.
   *  @return A new set containing elements in this but not in other.
   */
  DynSkipList diff(const DynSkipList & other) const
  {
    DynSkipList result;
    for (auto it = begin(); it.has_curr(); it.next())
      if (not other.has(it.get_curr()))
        result.insert(it.get_curr());
    return result;
  }

  // =========================================================================
  // Iterator
  // =========================================================================

  /** @brief Forward iterator for DynSkipList.
   *
   *  Iterates through elements in sorted order.
   */
  class Iterator
  {
    const DynSkipList * list_ptr = nullptr;
    Node * curr = nullptr;

  public:
    using Set_Type = DynSkipList;

    Iterator() noexcept = default;

    explicit Iterator(const DynSkipList & list) noexcept
      : list_ptr(&list), curr(list.header->forward[0])
    {}

    [[nodiscard]] bool has_curr() const noexcept { return curr != nullptr; }

    [[nodiscard]] bool is_last() const noexcept
    {
      return curr != nullptr and curr->forward[0] == nullptr;
    }

    [[nodiscard]] const Key & get_curr() const
    {
      ah_overflow_error_if(curr == nullptr) << "DynSkipList::Iterator overflow";
      return curr->key;
    }

    [[nodiscard]] const Key & get_curr_ne() const noexcept
    {
      return curr->key;
    }

    [[nodiscard]] const Key & get_key() const { return get_curr(); }

    void next()
    {
      ah_overflow_error_if(curr == nullptr) << "DynSkipList::Iterator::next overflow";
      next_ne();
    }

    void next_ne() noexcept
    {
      if (curr != nullptr)
        curr = curr->forward[0];
    }

    void reset_first() noexcept
    {
      if (list_ptr != nullptr)
        curr = list_ptr->header->forward[0];
    }

    void reset() noexcept { reset_first(); }

    Iterator & operator=(const Iterator &) noexcept = default;

    [[nodiscard]] bool operator==(const Iterator & it) const noexcept
    {
      return curr == it.curr;
    }

    [[nodiscard]] bool operator!=(const Iterator & it) const noexcept
    {
      return curr != it.curr;
    }

    Iterator & operator++() noexcept
    {
      next_ne();
      return *this;
    }

    Iterator operator++(int) noexcept
    {
      Iterator ret = *this;
      next_ne();
      return ret;
    }

    [[nodiscard]] const Key & operator*() const { return get_curr(); }
    [[nodiscard]] const Key * operator->() const { return &get_curr(); }
  };

  [[nodiscard]] Iterator begin() const noexcept { return Iterator(*this); }
  [[nodiscard]] Iterator end() const noexcept { return Iterator(); }

  /// Alias for begin() - for generic programming
  [[nodiscard]] Iterator get_it() const noexcept { return begin(); }

  // =========================================================================
  // Functional operations
  // =========================================================================

  /** @brief Traverse the keys in increasing order.

      The keys of a skip list are kept sorted and must not be modified, so
      every traversal hands them out as constant references; the members
      inherited from FunctionalMethods (for_each(), all(), exists(),
      none(), foldl(), ...) are built on it.

      @param[in] op operation with signature `bool(const Key &)`; the
                 traversal stops when it returns `false`.
      @return `true` if all keys were visited; `false` otherwise.
      @throw anything that `op` throws.
  */
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, const Key &>
  bool traverse(Operation & op) const
    noexcept(Aleph::NothrowPredicateWith<Operation &, const Key &>)
  {
    for (auto it = begin(); it.has_curr(); it.next_ne())
      if (not static_cast<bool>(op(static_cast<const Key &>(it.get_curr_ne()))))
        return false;
    return true;
  }

  /// @brief See `traverse(Operation & op) const`.
  template <class Operation>
    requires Aleph::PredicateWith<Operation &, const Key &>
  bool traverse(Operation && op = Operation()) const
    noexcept(Aleph::NothrowPredicateWith<Operation &, const Key &>)
  {
    return traverse<Operation>(op);
  }
};

} // end namespace Aleph

# endif // TPL_DYNSKIPLIST_H
