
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

/** @file ah-random.H
 *  @brief The random number generators of Aleph: the one that gives the
 *  numbers of the `gsl_rng_mt19937` of GSL, without GSL, SplitMix64, and
 *  the source of random numbers of the randomized structures, which draws
 *  from one or the other.
 *
 *  Random_Source is what a randomized structure holds. By default it draws
 *  from a SplitMix64_Rng, whose state is a word inside the structure: it
 *  is built, moved and swapped without allocating. When it is asked for
 *  the Mersenne Twister, it draws from a Gsl_Compatible_Rng in dynamic
 *  memory.
 *
 *  Gsl_Compatible_Rng is the Mersenne Twister MT19937, the algorithm of
 *  `gsl_rng_mt19937` and of `std::mt19937`, whose output the standard
 *  fixes, seeded as GSL seeds it. Its draws follow the algorithms of GSL.
 *  So, for each seed, its integers and the reals of uniform() and
 *  uniform_pos() are those of GSL, bit by bit, on every platform, and a
 *  structure or a test that took its numbers from GSL takes the same ones
 *  from it.
 *
 *  It keeps the state of the Mersenne Twister itself, instead of in a
 *  `std::mt19937`, so that the step of each number is inline code, which
 *  a compiler inlines where a number is drawn: GCC does not inline the
 *  operator of `std::mt19937`, which is not declared inline, in a unit
 *  where it is called from several places.
 *
 *  flat(), gaussian() and exponential() take the logarithm and the square
 *  root of the C library, as GSL does; flat() and gaussian() round each
 *  product, so that a fused multiply-add of the compiler cannot change
 *  their draws, which do not depend on the options with which a program is
 *  built. On a platform, they are those of GSL where GSL rounds them too,
 *  as in the builds of the distributions for x86-64; where GSL is built
 *  with fused multiply-adds, as for arm64, a draw of flat() or gaussian()
 *  may differ from that of GSL in its last bits. So may a draw of
 *  gaussian() or exponential() where the program and GSL take the
 *  logarithm of different C libraries, as a program of MSVC, which takes
 *  that of the UCRT, and the GSL of MSYS2.
 *
 *  @ingroup Utilities
 */

# ifndef AH_RANDOM_H
# define AH_RANDOM_H

# include <algorithm>
# include <atomic>
# include <bit>
# include <cmath>
# include <cstdint>
# include <cstdlib>
# include <ctime>
# include <limits>
# include <memory>
# include <new>
# include <random>
# include <type_traits>
# include <utility>
# include <ah-errors.H>

/** @brief Whether the deprecated accessors to a `gsl_rng` of the
 *  randomized structures exist.
 *
 *  It is 1 if the headers of GSL can be included, unless it is defined
 *  before, as 0 to leave the accessors out. While it is 1, a structure
 *  whose `gsl_rng_object()` is called gives a `gsl_rng` whose numbers
 *  come from its Gsl_Compatible_Rng. Aleph built without GSL (the CMake
 *  option `ALEPH_WITH_GSL` set to OFF, its default from 8.0.0) defines
 *  it as 0 for itself and for the programs that link `Aleph::Aleph`, so
 *  that they neither include nor need GSL.
 */
# ifndef ALEPH_WITH_GSL
#   if __has_include(<gsl/gsl_rng.h>)
#     define ALEPH_WITH_GSL 1
#   else
#     define ALEPH_WITH_GSL 0
#   endif
# endif

# if ALEPH_WITH_GSL
#   include <gsl/gsl_rng.h>
# endif

namespace Aleph
{
  /** @brief A random number generator with the sequences of GSL's
   *  `gsl_rng_mt19937`.
   *
   *  For each seed, the numbers and the draws are those of the functions
   *  of GSL named on each member, bit by bit, but for what the
   *  documentation of the file says of flat() and gaussian():
   *
   *  | Member | GSL |
   *  |---|---|
   *  | Gsl_Compatible_Rng(), seed(s) | `gsl_rng_alloc(gsl_rng_mt19937)`, `gsl_rng_set(r, s)` |
   *  | operator()(), get() | `gsl_rng_get(r)` |
   *  | uniform_int(n) | `gsl_rng_uniform_int(r, n)` |
   *  | uniform() | `gsl_rng_uniform(r)` |
   *  | uniform_pos() | `gsl_rng_uniform_pos(r)` |
   *  | flat(a, b) | `gsl_ran_flat(r, a, b)` |
   *  | gaussian(sigma) | `gsl_ran_gaussian(r, sigma)` |
   *  | exponential(mu) | `gsl_ran_exponential(r, mu)` |
   *
   *  It satisfies `std::uniform_random_bit_generator`, so that it can feed
   *  the distributions and algorithms of the standard library too.
   *
   *  The numbers come from inline code, without the call through a
   *  pointer to a function that GSL makes for each one.
   *
   *  @note It holds the state of the Mersenne Twister, 624 words of 32
   *        bits and the position of the next one: about 2500 bytes. A
   *        structure that holds one may keep it in dynamic memory.
   *
   *  @ingroup Utilities
   */
  class Gsl_Compatible_Rng
  {
    // The Mersenne Twister MT19937, as std::mt19937 and gsl_rng_mt19937
    // define it: the words of its state, and the position of the next one
    // to temper, which is state_size when the words must be generated again
    static constexpr int state_size = 624;
    static constexpr int shift_size = 397;

    std::uint32_t mt[state_size];
    int mti;

    // A Random_Source seeds it with a word of 0, as GSL does where unsigned
    // long has 64 bits for a seed whose low 32 bits are 0, on every platform
    friend class Random_Source;

    // The state for a seed of the Mersenne Twister
    void init(const std::uint32_t s) noexcept
    {
      mt[0] = s;
      for (int i = 1; i < state_size; ++i)
        mt[i] = 1812433253u * (mt[i - 1] ^ (mt[i - 1] >> 30)) + static_cast<std::uint32_t>(i);
      mti = state_size;
    }

    // The next words of the state, out of line, as they are generated once
    // every state_size numbers
    [[gnu::noinline]] void generate() noexcept
    {
      constexpr std::uint32_t upper = 0x80000000u, lower = 0x7fffffffu;
      constexpr std::uint32_t matrix = 0x9908b0dfu;
      int k = 0;
      for (; k < state_size - shift_size; ++k)
        {
          const std::uint32_t y = (mt[k] & upper) | (mt[k + 1] & lower);
          mt[k] = mt[k + shift_size] ^ (y >> 1) ^ ((y & 1u) ? matrix : 0u);
        }
      for (; k < state_size - 1; ++k)
        {
          const std::uint32_t y = (mt[k] & upper) | (mt[k + 1] & lower);
          mt[k] = mt[k + shift_size - state_size] ^ (y >> 1) ^ ((y & 1u) ? matrix : 0u);
        }
      const std::uint32_t y = (mt[state_size - 1] & upper) | (mt[0] & lower);
      mt[state_size - 1] = mt[shift_size - 1] ^ (y >> 1) ^ ((y & 1u) ? matrix : 0u);
      mti = 0;
    }

    // The number of a word of the state: the word, tempered
    static std::uint32_t tempered(std::uint32_t y) noexcept
    {
      y ^= y >> 11;
      y ^= (y << 7) & 0x9d2c5680u;
      y ^= (y << 15) & 0xefc60000u;
      y ^= y >> 18;
      return y;
    }

    // The next number: the next word, tempered
    std::uint32_t next() noexcept
    {
      if (mti >= state_size) [[unlikely]]
        generate();
      return tempered(mt[mti++]);
    }

    // uniform_int_ne() from its second number on, or from the first one
    // when the words must be generated: out of line, so that the usual
    // draw, of a number alone, calls nothing
    [[gnu::noinline]] unsigned long uniform_int_again(const unsigned long n, // long-interop: as in GSL
                                                      const unsigned long scale) noexcept // long-interop: as in GSL
    {
      unsigned long k; // long-interop: as in GSL
      do
        k = static_cast<unsigned long>(next()) / scale; // long-interop: as in GSL
      while (k >= n);

      return k;
    }

    // The seed of the Mersenne Twister for a seed of GSL: 4357 for 0, and
    // else its low 32 bits, which may be 0
    static std::uint32_t engine_seed(const unsigned long s) noexcept // long-interop: as in GSL
    {
      return s == 0 ? default_seed : static_cast<std::uint32_t>(s & 0xffffffffUL);
    }

    // The error of uniform_int(), out of line, so that a draw does not pay
    // for the frame of its message
    [[noreturn, gnu::noinline, gnu::cold]] static void throw_bad_range(const unsigned long n) // long-interop: as in GSL
    {
      ah_domain_error() << "Gsl_Compatible_Rng::uniform_int(): n is " << n
                        << ", outside [1, " << max() << "]";
    }

    // A product rounded to double: through a volatile, the compiler cannot
    // fuse it with an addition into a multiply-add, whose single rounding
    // would change a draw, and so how many numbers a rejection takes
    static double rounded(const double product) noexcept
    {
      volatile double v = product;
      return v;
    }

  public:
    /// The type of the numbers of operator()().
    using result_type = std::uint32_t;

    /// The seed of a new generator, as GSL takes 0.
    static constexpr std::uint32_t default_seed = 4357;

    /// The least number of operator()().
    [[nodiscard]] static constexpr result_type min() noexcept { return 0; }

    /// The greatest number of operator()(): 2^32 - 1.
    [[nodiscard]] static constexpr result_type max() noexcept { return 0xffffffffu; }

    /// A generator with the default seed, as `gsl_rng_alloc(gsl_rng_mt19937)`.
    Gsl_Compatible_Rng() noexcept { init(default_seed); }

    /** @brief A generator with a seed, as `gsl_rng_alloc()` followed by
     *  `gsl_rng_set(r, s)`.
     *
     *  @param[in] s The seed: 0 is taken as 4357, and else its low 32 bits
     *               count.
     */
    explicit Gsl_Compatible_Rng(const unsigned long s) noexcept { init(engine_seed(s)); } // long-interop: as in GSL

    /** @brief Seeds again, as `gsl_rng_set(r, s)`.
     *
     *  @param[in] s The seed: 0 is taken as 4357, and else its low 32 bits
     *               count.
     */
    void seed(const unsigned long s) noexcept { init(engine_seed(s)); } // long-interop: as in GSL

    /** @brief The next number, in [min(), max()], as `gsl_rng_get(r)`.
     *
     *  @return The number.
     */
    result_type operator () () noexcept { return next(); }

    /** @brief The next number, as operator()().
     *
     *  @return The number, in [min(), max()].
     */
    unsigned long get() noexcept { return next(); } // long-interop: as in GSL

    /** @brief An integer in [0, n), each with the same probability, as
     *  `gsl_rng_uniform_int(r, n)`.
     *
     *  It divides a number by (2^32 - 1) / n, and takes another one while
     *  the quotient is n or more.
     *
     *  @param[in] n The number of values, in [1, max()].
     *  @return The integer.
     *  @throw std::domain_error If n is 0 or greater than max(). GSL calls
     *         its error handler, which ends the program by default.
     */
    unsigned long uniform_int(const unsigned long n) // long-interop: as in GSL
    {
      if (n == 0 or n > max()) [[unlikely]]
        throw_bad_range(n);

      return uniform_int_ne(n);
    }

    /** @brief The integer of uniform_int(), without checking `n`.
     *
     *  For a caller that knows that `n` is in range, as a structure that
     *  draws a position among its items.
     *
     *  @param[in] n The number of values.
     *  @return The integer, in [0, n).
     *  @pre `n` is in [1, max()]: with 0 it divides by zero.
     */
    unsigned long uniform_int_ne(const unsigned long n) noexcept // long-interop: as in GSL
    {
      const unsigned long scale = static_cast<unsigned long>(max()) / n; // long-interop: as in GSL
      if (mti < state_size) [[likely]]
        if (const unsigned long k = static_cast<unsigned long>(tempered(mt[mti++])) / scale; // long-interop: as in GSL
            k < n) [[likely]]
          return k;

      return uniform_int_again(n, scale);
    }

    /** @brief A real number in [0, 1), as `gsl_rng_uniform(r)`.
     *
     *  @return The next number divided by 2^32.
     */
    double uniform() noexcept { return next() / 4294967296.0; }

    /** @brief A real number in (0, 1), as `gsl_rng_uniform_pos(r)`.
     *
     *  @return The first number of uniform() that is not 0.
     */
    double uniform_pos() noexcept
    {
      double x;
      do
        x = uniform();
      while (x == 0);

      return x;
    }

    /** @brief A real number of the uniform distribution on [a, b), as
     *  `gsl_ran_flat(r, a, b)`.
     *
     *  @param[in] a The least value.
     *  @param[in] b The bound of the values.
     *  @return a (1 - u) + b u, for u of uniform(), with each product
     *          rounded.
     */
    double flat(const double a, const double b) noexcept
    {
      const double u = uniform();
      return rounded(a * (1 - u)) + rounded(b * u);
    }

    /** @brief A real number of the normal distribution of mean 0, as
     *  `gsl_ran_gaussian(r, sigma)`.
     *
     *  The polar method of Box and Muller: a point of the square
     *  (-1, 1)^2, of uniform_pos(), until it falls inside the unit circle
     *  and is not its center; the squares of its coordinates are rounded
     *  before their sum.
     *
     *  @param[in] sigma The standard deviation.
     *  @return The number.
     */
    double gaussian(const double sigma) noexcept
    {
      double x, y, r2;
      do
        {
          x = -1 + 2 * uniform_pos();
          y = -1 + 2 * uniform_pos();
          r2 = rounded(x * x) + rounded(y * y);
        }
      while (r2 > 1.0 or r2 == 0);

      return sigma * y * std::sqrt(-2.0 * std::log(r2) / r2);
    }

    /** @brief A real number of the exponential distribution, as
     *  `gsl_ran_exponential(r, mu)`.
     *
     *  @param[in] mu The mean.
     *  @return -mu log(1 - u), for u of uniform().
     */
    double exponential(const double mu) noexcept
    {
      return -mu * std::log1p(-uniform());
    }

    /** @brief Whether two generators give the same numbers from now on.
     *
     *  @param[in] a A generator.
     *  @param[in] b Another one.
     *  @return Whether their states are equal.
     */
    friend bool operator == (const Gsl_Compatible_Rng & a, const Gsl_Compatible_Rng & b)
    {
      return a.mti == b.mti and std::equal(a.mt, a.mt + state_size, b.mt);
    }
  };

  static_assert(std::uniform_random_bit_generator<Gsl_Compatible_Rng>);

# if ALEPH_WITH_GSL
  extern "C"
  {
    // The functions of the gsl_rng_type of a gsl_rng whose state is a
    // Gsl_Compatible_Rng

    /** @brief Seeds the generator: the `set` of its `gsl_rng_type`.
        @param[in,out] state the state of the `gsl_rng`, a `Gsl_Compatible_Rng`.
        @param[in] s the seed.
    */
    inline void aleph_gsl_compatible_rng_set(void * state, unsigned long s) // long-interop: as in GSL
    {
      static_cast<Gsl_Compatible_Rng *>(state)->seed(s);
    }

    /** @brief Gives the next number: the `get` of its `gsl_rng_type`.
        @param[in,out] state the state of the `gsl_rng`, a `Gsl_Compatible_Rng`.
        @return the next number of the generator, of 32 bits.
    */
    inline unsigned long aleph_gsl_compatible_rng_get(void * state) // long-interop: as in GSL
    {
      return static_cast<Gsl_Compatible_Rng *>(state)->get();
    }

    /** @brief Gives the next number of the interval [0, 1): the `get_double`
        of its `gsl_rng_type`.
        @param[in,out] state the state of the `gsl_rng`, a `Gsl_Compatible_Rng`.
        @return the next number of the generator, in [0, 1).
    */
    inline double aleph_gsl_compatible_rng_get_double(void * state)
    {
      return static_cast<Gsl_Compatible_Rng *>(state)->uniform();
    }
  }

  static_assert(std::is_trivially_copyable_v<Gsl_Compatible_Rng>
                and std::is_trivially_destructible_v<Gsl_Compatible_Rng>,
                "GSL copies the state of a gsl_rng by its bytes");

  namespace random_detail
  {
    // The type of the gsl_rng of gsl_rng_object(): that of
    // gsl_rng_mt19937, in its limits, but its state is a
    // Gsl_Compatible_Rng, which gsl_rng_clone(), gsl_rng_memcpy(),
    // gsl_rng_fwrite() and gsl_rng_fread() copy by its bytes
    inline const gsl_rng_type gsl_compatible_rng_type =
      {
        "aleph_gsl_compatible_rng",
        0xffffffffUL,
        0,
        sizeof(Gsl_Compatible_Rng),
        &aleph_gsl_compatible_rng_set,
        &aleph_gsl_compatible_rng_get,
        &aleph_gsl_compatible_rng_get_double
      };

    // A gsl_rng whose state is rng. It is made by hand, as gsl_rng_alloc()
    // would make another state and seed it, and so it is freed by hand too:
    // the free() of GSL may not be the one of this malloc(), as with a DLL
    // of GSL that has a CRT of its own on Windows.
    inline gsl_rng * make_gsl_adapter(Gsl_Compatible_Rng & rng)
    {
      auto * r = static_cast<gsl_rng *>(std::malloc(sizeof(gsl_rng)));
      if (r == nullptr)
        throw std::bad_alloc();
      r->type = &gsl_compatible_rng_type;
      r->state = &rng;
      return r;
    }

    inline void free_gsl_adapter(void * r) noexcept
    {
      std::free(r); // the state is the generator, which is not its own
    }
  } // namespace random_detail
# endif

  /** @brief A Gsl_Compatible_Rng in dynamic memory, so that what holds it
   *  grows only by a pointer, as with the `gsl_rng` of before.
   *
   *  It is the generator of the classes that draw always from the Mersenne
   *  Twister, as those that make random graphs, and the one that a
   *  Random_Source makes when it is asked for it.
   *
   *  It moves and swaps with its holder; it is not copied, since each
   *  holder makes its own generator. While `ALEPH_WITH_GSL` is 1, gsl()
   *  gives a `gsl_rng` whose state is the generator, for the deprecated
   *  `gsl_rng_object()` of the structures: the functions of GSL on it act
   *  on the generator of the structure.
   *
   *  @ingroup Utilities
   */
  class Gsl_Compatible_Rng_Owner
  {
    // The generator, and a gsl_rng whose state it is, made the first time
    // that gsl() is called, with the function that frees it; untyped, so
    // that the layout does not depend on ALEPH_WITH_GSL. Atomic, so that
    // calls to gsl() from several threads make one.
    struct Block
    {
      using Free = void (*)(void *) noexcept;

      Gsl_Compatible_Rng rng;
      std::atomic<void *> adapter{nullptr};
      std::atomic<Free> free_adapter{nullptr};

      explicit Block(const unsigned long s) noexcept : rng(s) {} // long-interop: as in GSL

      ~Block()
      {
        if (void * a = adapter.load(std::memory_order_acquire); a != nullptr)
          free_adapter.load(std::memory_order_relaxed)(a);
      }

      Block(const Block &) = delete;
      Block & operator = (const Block &) = delete;
    };

    // The block is in memory of malloc(), as the gsl_rng of before was, so
    // that it does not count among the allocations of operator new
    struct Free_Block
    {
      void operator () (Block * b) const noexcept
      {
        b->~Block();
        std::free(b);
      }
    };

    std::unique_ptr<Block, Free_Block> block;

  public:
    /// An owner without a generator, as after a move; it can take one by a
    /// move or a swap.
    Gsl_Compatible_Rng_Owner() noexcept = default;

    /** @brief Makes a generator seeded with `s`, as Gsl_Compatible_Rng(s).
     *
     *  @param[in] s The seed.
     *  @throw std::bad_alloc If there is not enough memory: the generator
     *         is in memory of `malloc()`, as the `gsl_rng` of GSL was.
     */
    explicit Gsl_Compatible_Rng_Owner(const unsigned long s) // long-interop: as in GSL
    {
      void * mem = std::malloc(sizeof(Block));
      if (mem == nullptr)
        throw std::bad_alloc();
      block.reset(::new (mem) Block(s));
    }

    Gsl_Compatible_Rng_Owner(const Gsl_Compatible_Rng_Owner &) = delete;

    Gsl_Compatible_Rng_Owner & operator = (const Gsl_Compatible_Rng_Owner &) = delete;

    /// Takes the generator of `o`, which keeps none.
    Gsl_Compatible_Rng_Owner(Gsl_Compatible_Rng_Owner && o) noexcept = default;

    /** @brief Frees the generator, and takes that of `o`, which keeps none.
     *
     *  @param[in] o The other one.
     *  @return `*this`.
     */
    Gsl_Compatible_Rng_Owner & operator = (Gsl_Compatible_Rng_Owner && o) noexcept = default;

    /** @brief Swaps the generators, with their `gsl_rng`.
     *
     *  @param[in] o The other one.
     */
    void swap(Gsl_Compatible_Rng_Owner & o) noexcept { block.swap(o.block); }

    /// The generator.
    [[nodiscard]] Gsl_Compatible_Rng & operator * () const noexcept { return block->rng; }

    /// The generator.
    [[nodiscard]] Gsl_Compatible_Rng * operator -> () const noexcept { return &block->rng; }

    /// The generator, or nullptr after a move.
    [[nodiscard]] Gsl_Compatible_Rng * get() const noexcept
    {
      return block == nullptr ? nullptr : &block->rng;
    }

# if ALEPH_WITH_GSL
    /** @brief A `gsl_rng` whose state is the generator.
     *
     *  It is made the first time, once even if several threads call it,
     *  and freed with the generator, so that it must not be passed to
     *  `gsl_rng_free()`. As its state is the generator, `gsl_rng_clone()`,
     *  `gsl_rng_memcpy()`, `gsl_rng_fwrite()` and `gsl_rng_fread()` copy,
     *  save and restore the generator, as they do the state of a `gsl_rng`
     *  of GSL; a file of `gsl_rng_fwrite()` holds the words of the state in
     *  the byte order of the machine, and is read back on a machine of the
     *  same order.
     *
     *  @return The `gsl_rng`.
     *  @throw std::bad_alloc If there is not enough memory.
     */
    [[nodiscard]] gsl_rng * gsl() const
    {
      void * a = block->adapter.load(std::memory_order_acquire);
      if (a == nullptr)
        {
          gsl_rng * made = random_detail::make_gsl_adapter(block->rng);
          block->free_adapter.store(&random_detail::free_gsl_adapter, std::memory_order_relaxed);
          if (block->adapter.compare_exchange_strong(a, made, std::memory_order_acq_rel,
                                                     std::memory_order_acquire))
            a = made;
          else // another thread made one first, which a is now
            random_detail::free_gsl_adapter(made);
        }
      return static_cast<gsl_rng *>(a);
    }
# endif
  };

  static_assert(sizeof(Gsl_Compatible_Rng_Owner) == sizeof(void *));

  /** @brief SplitMix64: a random number generator whose state is a word
   *  of 64 bits.
   *
   *  It is the generator of Steele, Lea and Flood ("Fast splittable
   *  pseudorandom number generators", OOPSLA 2014) with a fixed increment,
   *  as the `splitmix64.c` of Vigna and the `SplittableRandom` of Java
   *  built with a seed: the state advances by an odd constant, so that it
   *  goes through its 2^64 values before it repeats, and each number is
   *  the state scrambled by a bijection. For each seed, the numbers are
   *  those of these implementations, on every platform.
   *
   *  It is the generator of a Random_Source that is not asked for the
   *  Mersenne Twister: it takes a word, where a Gsl_Compatible_Rng takes
   *  about 2500 bytes, and seeding it is storing that word.
   *
   *  It satisfies `std::uniform_random_bit_generator`, and every member is
   *  `constexpr`.
   *
   *  @note It is not a generator for cryptography: a number gives away the
   *        state.
   *
   *  @ingroup Utilities
   */
  class SplitMix64_Rng
  {
    std::uint64_t state;

  public:
    /// The type of the numbers of operator()().
    using result_type = std::uint64_t;

    /// The seed of a generator that is given none.
    static constexpr std::uint64_t default_seed = 0;

    /// What the state advances for each number: 2^64 divided by the golden
    /// ratio, as an odd integer.
    static constexpr std::uint64_t increment = 0x9e3779b97f4a7c15ULL;

    /// The least number of operator()().
    [[nodiscard]] static constexpr result_type min() noexcept { return 0; }

    /// The greatest number of operator()(): 2^64 - 1.
    [[nodiscard]] static constexpr result_type max() noexcept { return ~std::uint64_t{0}; }

    /** @brief The number of a state: a bijection of the 64-bit integers
     *  that scrambles its bits.
     *
     *  @param[in] z The state.
     *  @return The number.
     */
    [[nodiscard]] static constexpr std::uint64_t mix(std::uint64_t z) noexcept
    {
      z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
      z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
      return z ^ (z >> 31);
    }

    /// A generator with the default seed.
    constexpr SplitMix64_Rng() noexcept : state(default_seed) {}

    /** @brief A generator with a seed.
     *
     *  @param[in] s The seed: the state before the first number.
     */
    constexpr explicit SplitMix64_Rng(const std::uint64_t s) noexcept : state(s) {}

    /** @brief Seeds again.
     *
     *  @param[in] s The seed: the state before the next number.
     */
    constexpr void seed(const std::uint64_t s) noexcept { state = s; }

    /** @brief The next number, in [min(), max()].
     *
     *  @return The state, advanced by increment and scrambled by mix().
     */
    constexpr result_type operator () () noexcept { return mix(state += increment); }

    /** @brief Whether two generators give the same numbers from now on.
     *
     *  @param[in] a A generator.
     *  @param[in] b Another one.
     *  @return Whether their states are equal.
     */
    friend constexpr bool operator == (const SplitMix64_Rng & a,
                                       const SplitMix64_Rng & b) noexcept
    {
      return a.state == b.state;
    }
  };

  static_assert(std::uniform_random_bit_generator<SplitMix64_Rng>);

  namespace random_detail
  {
    /// Whether SplitMix64_Rng gives, for the seeds 0 and 1234567, the first
    /// numbers of the `SplittableRandom` of Java and of `splitmix64.c`.
    constexpr bool splitmix64_gives_the_numbers_of_its_reference() noexcept
    {
      SplitMix64_Rng zero(0), other(1234567);
      return zero() == 0xe220a8397b1dcdafULL and zero() == 0x6e789e6aa1b965f4ULL
        and zero() == 0x06c45d188009454fULL and zero() == 0xf88bb8a8724c81ecULL
        and other() == 0x599ed017fb08fc85ULL and other() == 0x2c73f08458540fa5ULL
        and other() == 0x883ebce5a3f27c77ULL and other() == 0x3fbef740e9177b3fULL;
    }

    static_assert(splitmix64_gives_the_numbers_of_its_reference(),
                  "SplitMix64_Rng does not give the numbers of SplitMix64");

    /** @brief An integer in [0, n), each with the same probability, from
     *  numbers of the bits of `Word`: the method of Lemire.
     *
     *  The integer is the high word of the product of a number by `n`. A
     *  number whose product has its low word among the first 2^w mod n
     *  values, for words of w bits, is rejected, and another one is
     *  taken: each integer is then that of as many numbers. It divides
     *  only when the low word is below `n`, which bounded() leaves to
     *  this function, out of line, so that its usual draw calls nothing.
     *
     *  @tparam Word The unsigned type of the numbers and of the integer.
     *  @tparam Wide An unsigned type with twice the bits of `Word`.
     *  @param[in] next What gives the numbers, uniform in the range of
     *             `Word`.
     *  @param[in] n The number of values.
     *  @param[in] product The product by `n` of the first number, whose
     *             low word is below `n`.
     *  @return The integer.
     *  @pre `n` is not 0.
     */
    template <std::unsigned_integral Word, std::unsigned_integral Wide, class Next>
    [[gnu::noinline]] constexpr Word bounded_after_a_low_product(Next & next, const Word n,
                                                                 Wide product)
      noexcept(noexcept(next()))
    {
      // the casts undo the promotion to int of the types below it
      const auto rejected = static_cast<Word>(static_cast<Word>(Word{0} - n) % n);
      while (static_cast<Word>(product) < rejected)
        product = static_cast<Wide>(static_cast<Wide>(next()) * n);

      return static_cast<Word>(product >> std::numeric_limits<Word>::digits);
    }

    /** @brief An integer in [0, n), each with the same probability, from
     *  numbers of the bits of `Word`: the method of Lemire, which
     *  bounded_after_a_low_product() describes.
     *
     *  @tparam Word The unsigned type of the numbers and of the integer.
     *  @tparam Wide An unsigned type with twice the bits of `Word`.
     *  @param[in] next What gives the numbers, uniform in the range of
     *             `Word`.
     *  @param[in] n The number of values.
     *  @return The integer.
     *  @pre `n` is not 0.
     */
    template <std::unsigned_integral Word, std::unsigned_integral Wide, class Next>
    constexpr Word bounded(Next && next, const Word n) noexcept(noexcept(next()))
    {
      static_assert(std::numeric_limits<Wide>::digits == 2 * std::numeric_limits<Word>::digits);

      const auto product = static_cast<Wide>(static_cast<Wide>(next()) * n);
      if (static_cast<Word>(product) >= n) [[likely]]
        return static_cast<Word>(product >> std::numeric_limits<Word>::digits);

      return bounded_after_a_low_product<Word, Wide>(next, n, product);
    }

    /** @brief An integer in [0, n), each with the same probability, from
     *  numbers of the bits of `Word`, without a product of twice the
     *  bits: a number under the least mask of ones that covers n - 1,
     *  until one is below `n`.
     *
     *  It keeps more than half of the numbers.
     *
     *  @tparam Word The unsigned type of the numbers and of the integer.
     *  @param[in] next What gives the numbers, uniform in the range of
     *             `Word`.
     *  @param[in] n The number of values.
     *  @return The integer.
     *  @pre `n` is not 0.
     */
    template <std::unsigned_integral Word, class Next>
    constexpr Word masked(Next && next, const Word n) noexcept(noexcept(next()))
    {
      if (n == 1)
        return 0; // no bit to cover, and no shift by all the bits

      const auto mask = static_cast<Word>(static_cast<Word>(~Word{0})
                                          >> std::countl_zero(static_cast<Word>(n - 1)));
      Word k = static_cast<Word>(next() & mask);
      while (k >= n)
        k = static_cast<Word>(next() & mask);

      return k;
    }

    /// A number that changes from a run of the program to another: the
    /// time, to the precision of the clock; the processor time that the
    /// program has taken; and the address of a variable of the stack,
    /// which the system may place at random. The clocks are those of the
    /// C library: `<chrono>` would be included by nearly every header of
    /// Aleph, through the trees, and their units would take half as long
    /// again to compile.
    inline std::uint64_t entropy_of_the_run() noexcept
    {
      std::timespec now{}; // zeros, if the clock cannot be read
      (void) std::timespec_get(&now, TIME_UTC);
      const auto address = reinterpret_cast<std::uintptr_t>(&now);
      constexpr std::uint64_t step = SplitMix64_Rng::increment;
      return SplitMix64_Rng::mix(static_cast<std::uint64_t>(now.tv_sec))
        ^ SplitMix64_Rng::mix(static_cast<std::uint64_t>(now.tv_nsec) + step)
        ^ SplitMix64_Rng::mix(static_cast<std::uint64_t>(std::clock()) + 2 * step)
        ^ SplitMix64_Rng::mix(static_cast<std::uint64_t>(address) + 3 * step);
    }

    /// The seed of a Random_Source that is given none: the next number of
    /// a SplitMix64 of the process, which is seeded with
    /// entropy_of_the_run() when it gives the first one. Each call takes
    /// another number, from whatever thread.
    inline std::uint64_t seed_of_its_own() noexcept
    {
      static std::atomic<std::uint64_t> state{entropy_of_the_run()};
      return SplitMix64_Rng::mix(state.fetch_add(SplitMix64_Rng::increment,
                                                 std::memory_order_relaxed)
                                 + SplitMix64_Rng::increment);
    }
  } // namespace random_detail

  /** @brief The source of random numbers of a randomized structure, which
   *  draws from one of two generators.
   *
   *  | Engine | Generator | Its state | Who asks for it |
   *  |---|---|---|---|
   *  | Engine::SplitMix64 | SplitMix64_Rng | A word, inside the source | Random_Source(), Random_Source(s), seed(s) |
   *  | Engine::Mersenne_Twister | Gsl_Compatible_Rng | About 2500 bytes, in dynamic memory | Random_Source(engine, s), seed(engine, s), mersenne_twister() |
   *
   *  A source built by default draws from a SplitMix64 with a seed of its
   *  own: one that no other source of the program is given, and that
   *  changes from a run of the program to another. Such a source is built,
   *  moved and swapped without allocating and without throwing; what a
   *  structure that holds one does in those operations, it says itself. A
   *  source built with a seed alone draws from the SplitMix64 of that seed:
   *  the same numbers on every run and on every platform, without
   *  allocating either.
   *
   *  A source that is asked for the Mersenne Twister keeps it in memory of
   *  `malloc()`, which the constructor or the member that asks for it
   *  takes, and which may throw `std::bad_alloc`. Its numbers, and its
   *  draws of uniform() and of uniform_int() up to 2^32 - 1 values, are
   *  those of GSL for the seed, bit by bit: see Gsl_Compatible_Rng.
   *
   *  The numbers of operator()() and get() have 32 bits with both engines:
   *  those of the Mersenne Twister, and the high half of those of
   *  SplitMix64. It satisfies `std::uniform_random_bit_generator`.
   *
   *  It is not copied: a structure that is copied makes a source of its
   *  own. A source that is moved from goes back to a SplitMix64 with a
   *  seed of its own, and can be drawn from.
   *
   *  @note A draw changes the state of the generator, and
   *        mersenne_twister() may make one: as any generator, a source
   *        must not be used from two threads at once.
   *
   *  @ingroup Utilities
   */
  class Random_Source
  {
    SplitMix64_Rng small;         // the generator while big holds none
    Gsl_Compatible_Rng_Owner big; // the Mersenne Twister, when it is the engine

    // A number of 64 bits: one of SplitMix64, or two of the Mersenne
    // Twister, the high half first
    std::uint64_t next64() noexcept
    {
      Gsl_Compatible_Rng * const g = big.get();
      if (g == nullptr)
        return small();

      const std::uint64_t high = (*g)();
      return (high << 32) | (*g)();
    }

    // uniform_int_ne() for more than 2^32 - 1 values, out of line: a
    // number of 64 bits under a mask
    [[gnu::noinline, gnu::cold]] std::uint64_t wide_uniform_int(const std::uint64_t n) noexcept
    {
      return random_detail::masked<std::uint64_t>([this] () noexcept { return next64(); }, n);
    }

    // The error of uniform_int(), out of line, so that a draw does not pay
    // for the frame of its message
    [[noreturn, gnu::noinline, gnu::cold]] static void throw_no_values()
    {
      ah_domain_error() << "Random_Source::uniform_int(): n is 0";
    }

    // The word that seeds the Mersenne Twister for a seed of 64 bits, as
    // GSL takes an unsigned long of 64 bits: 4357 for 0, and else its low
    // 32 bits, which may be 0. Where unsigned long has 32 bits, as on
    // Windows, the conversion to it would make 0 of a seed whose low 32
    // bits are 0, and so 4357
    static std::uint32_t mersenne_word(const std::uint64_t s) noexcept
    {
      return s == 0 ? Gsl_Compatible_Rng::default_seed : static_cast<std::uint32_t>(s);
    }

    // A Mersenne Twister seeded with the word w
    static Gsl_Compatible_Rng_Owner mersenne_twister_of(const std::uint32_t w)
    {
      Gsl_Compatible_Rng_Owner made(static_cast<unsigned long>(w)); // 0 would be 4357 // long-interop: as in GSL
      if (w == 0)
        made->init(0);
      return made;
    }

  public:
    /// The type of the numbers of operator()().
    using result_type = std::uint32_t;

    /// The generators that a source draws from.
    enum class Engine
    {
      SplitMix64,      ///< A SplitMix64_Rng, inside the source.
      Mersenne_Twister ///< A Gsl_Compatible_Rng, in dynamic memory.
    };

    /// The least number of operator()().
    [[nodiscard]] static constexpr result_type min() noexcept { return 0; }

    /// The greatest number of operator()(): 2^32 - 1.
    [[nodiscard]] static constexpr result_type max() noexcept { return 0xffffffffu; }

    /// A source that draws from a SplitMix64 with a seed of its own, which
    /// changes from a run of the program to another. It does not allocate.
    Random_Source() noexcept : small(random_detail::seed_of_its_own()) {}

    /** @brief A source that draws from the SplitMix64 of a seed.
     *
     *  It does not allocate.
     *
     *  @param[in] s The seed, as that of SplitMix64_Rng(s).
     */
    explicit Random_Source(const std::uint64_t s) noexcept : small(s) {}

    /** @brief A source that draws from a generator with a seed.
     *
     *  @param[in] engine The generator.
     *  @param[in] s The seed: of SplitMix64_Rng(s), or of the Mersenne
     *             Twister as GSL takes a seed where unsigned long has 64
     *             bits: 0 as 4357, and else its low 32 bits, which may be
     *             0. So, on every platform, a seed below 2^32 is that of
     *             Gsl_Compatible_Rng(s), and one above it gives the same
     *             numbers.
     *  @throw std::bad_alloc If the engine is the Mersenne Twister and
     *         there is not enough memory for it.
     */
    Random_Source(const Engine engine, const std::uint64_t s)
      : small(s),
        big(engine == Engine::Mersenne_Twister ? mersenne_twister_of(mersenne_word(s))
                                               : Gsl_Compatible_Rng_Owner())
    {
      // empty
    }

    /// A source is not copied: what holds it makes one of its own.
    Random_Source(const Random_Source &) = delete;

    /// A source is not copied: what holds it makes one of its own.
    Random_Source & operator = (const Random_Source &) = delete;

    /** @brief Takes the generator of `o`, with its state, and leaves `o`
     *  with a SplitMix64 with a seed of its own.
     *
     *  @param[in,out] o The source to move from.
     */
    Random_Source(Random_Source && o) noexcept
      : small(o.small), big(std::move(o.big))
    {
      o.small.seed(random_detail::seed_of_its_own());
    }

    /** @brief Frees the Mersenne Twister, if it has one, takes the
     *  generator of `o`, with its state, and leaves `o` with a SplitMix64
     *  with a seed of its own.
     *
     *  @param[in,out] o The source to move from.
     *  @return `*this`.
     */
    Random_Source & operator = (Random_Source && o) noexcept
    {
      if (this != &o)
        {
          small = o.small;
          big = std::move(o.big);
          o.small.seed(random_detail::seed_of_its_own());
        }

      return *this;
    }

    /** @brief Swaps the generators, with their states.
     *
     *  @param[in,out] o The other source.
     */
    void swap(Random_Source & o) noexcept
    {
      std::swap(small, o.small);
      big.swap(o.big);
    }

    /// The generator that the source draws from.
    [[nodiscard]] Engine engine() const noexcept
    {
      return big.get() == nullptr ? Engine::SplitMix64 : Engine::Mersenne_Twister;
    }

    /** @brief Draws from now on from the SplitMix64 of a seed.
     *
     *  It frees the Mersenne Twister, if it has one, with the `gsl_rng`
     *  that gsl() gave.
     *
     *  @param[in] s The seed, as that of SplitMix64_Rng(s).
     */
    void seed(const std::uint64_t s) noexcept
    {
      big = Gsl_Compatible_Rng_Owner();
      small.seed(s);
    }

    /** @brief Draws from now on from a generator with a seed.
     *
     *  A Mersenne Twister that the source already has is seeded again
     *  where it is: a reference to it, and the `gsl_rng` of gsl(), are
     *  still valid.
     *
     *  @param[in] engine The generator.
     *  @param[in] s The seed, as in Random_Source(engine, s).
     *  @throw std::bad_alloc If the engine is the Mersenne Twister, the
     *         source has none and there is not enough memory for it; then
     *         the source is unchanged.
     */
    void seed(const Engine engine, const std::uint64_t s)
    {
      if (engine == Engine::SplitMix64)
        seed(s);
      else if (Gsl_Compatible_Rng * const g = big.get(); g != nullptr)
        g->init(mersenne_word(s));
      else
        big = mersenne_twister_of(mersenne_word(s));
    }

    /** @brief The Mersenne Twister of the source, which is its engine
     *  from now on.
     *
     *  A source that draws from SplitMix64 makes it, seeded with the high
     *  32 bits of the next number of its SplitMix64, and draws from it
     *  from then on. What is
     *  done to it through the reference, as seeding it or drawing from
     *  it, is done to the generator of the source.
     *
     *  @return The Mersenne Twister. The reference follows it: when the
     *          source is moved or swapped, it is that of the source to
     *          which the generator went. It is no longer valid once the
     *          source that has the generator is destroyed, is given
     *          SplitMix64 with seed(), or is the target of a move
     *          assignment, which frees it; a move assignment of the source
     *          to itself frees nothing.
     *  @throw std::bad_alloc If the source has none and there is not
     *         enough memory for it; then the source is unchanged.
     */
    [[nodiscard]] Gsl_Compatible_Rng & mersenne_twister()
    {
      if (big.get() == nullptr)
        big = Gsl_Compatible_Rng_Owner(static_cast<unsigned long>(SplitMix64_Rng(small)() >> 32)); // long-interop: as in GSL

      return *big;
    }

# if ALEPH_WITH_GSL
    /** @brief A `gsl_rng` whose state is mersenne_twister(), for the
     *  deprecated `gsl_rng_object()` of the structures. It goes in 8.0.0.
     *
     *  @return The `gsl_rng` of Gsl_Compatible_Rng_Owner::gsl(), which the
     *          source frees with its Mersenne Twister.
     *  @throw std::bad_alloc If there is not enough memory for the
     *         Mersenne Twister or, the first time, for the `gsl_rng`.
     */
    [[nodiscard]] gsl_rng * gsl()
    {
      (void) mersenne_twister();
      return big.gsl();
    }
# endif

    /** @brief The next number, in [min(), max()].
     *
     *  @return That of the Mersenne Twister, as `gsl_rng_get()`, or the
     *          high 32 bits of that of SplitMix64.
     */
    result_type operator () () noexcept
    {
      if (Gsl_Compatible_Rng * const g = big.get(); g != nullptr)
        return (*g)();

      return static_cast<result_type>(small() >> 32);
    }

    /** @brief The next number, as operator()().
     *
     *  @return The number, in [min(), max()].
     */
    unsigned long get() noexcept { return (*this)(); } // long-interop: as in GSL

    /** @brief An integer in [0, n), each with the same probability,
     *  without checking `n`.
     *
     *  For a caller that knows that `n` is not 0, as a structure that
     *  draws a position among its items.
     *
     *  | Engine | n | The integer |
     *  |---|---|---|
     *  | Mersenne Twister | Up to 2^32 - 1 | That of `gsl_rng_uniform_int()`: Gsl_Compatible_Rng::uniform_int() |
     *  | SplitMix64 | Up to 2^32 - 1 | The method of Lemire on a number of 32 bits |
     *  | Both | Above 2^32 - 1 | A number of 64 bits under a mask, until one is below n; with the Mersenne Twister, of two of its numbers |
     *
     *  @param[in] n The number of values.
     *  @return The integer.
     *  @pre `n` is not 0: with 0, what it returns is not specified, and
     *       with the Mersenne Twister it divides by zero.
     */
    [[gnu::always_inline]] std::uint64_t uniform_int_ne(const std::uint64_t n) noexcept
    {
      if (n > max()) [[unlikely]]
        return wide_uniform_int(n);

      if (Gsl_Compatible_Rng * const g = big.get(); g != nullptr)
        return g->uniform_int_ne(static_cast<unsigned long>(n)); // long-interop: as in GSL

      return random_detail::bounded<std::uint32_t, std::uint64_t>
        ([this] () noexcept { return static_cast<std::uint32_t>(small() >> 32); },
         static_cast<std::uint32_t>(n));
    }

    /** @brief An integer in [0, n), each with the same probability.
     *
     *  @param[in] n The number of values, which may take the 64 bits with
     *             both engines.
     *  @return The integer of uniform_int_ne().
     *  @throw std::domain_error If `n` is 0.
     */
    std::uint64_t uniform_int(const std::uint64_t n)
    {
      if (n == 0) [[unlikely]]
        throw_no_values();

      return uniform_int_ne(n);
    }

    /** @brief A real number in [0, 1).
     *
     *  @return With the Mersenne Twister, its next number divided by
     *          2^32, as `gsl_rng_uniform()`; with SplitMix64, the high 53
     *          bits of its next number divided by 2^53.
     */
    double uniform() noexcept
    {
      if (Gsl_Compatible_Rng * const g = big.get(); g != nullptr)
        return g->uniform();

      return static_cast<double>(small() >> 11) * 0x1.0p-53;
    }

    /** @brief Whether two sources give the same numbers from now on.
     *
     *  @param[in] a A source.
     *  @param[in] b Another one.
     *  @return Whether they draw from the same engine, and the states of
     *          their generators are equal.
     */
    friend bool operator == (const Random_Source & a, const Random_Source & b)
    {
      const Gsl_Compatible_Rng * const ga = a.big.get();
      const Gsl_Compatible_Rng * const gb = b.big.get();
      if (ga == nullptr or gb == nullptr)
        return ga == gb and a.small == b.small;

      return *ga == *gb;
    }
  };

  static_assert(std::uniform_random_bit_generator<Random_Source>);
  static_assert(std::is_nothrow_default_constructible_v<Random_Source>
                and std::is_nothrow_move_constructible_v<Random_Source>
                and std::is_nothrow_move_assignable_v<Random_Source>
                and not std::is_copy_constructible_v<Random_Source>);
} // namespace Aleph

# endif // AH_RANDOM_H
