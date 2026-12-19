
#include <gtest/gtest.h>
#include <hash-fct.H>
#include <tpl_dynSetTree.H>

#include <cstdint>
#include <random>
#include <string>

using namespace Aleph;

namespace
{
  // jsw_hash() as its author defines it: each character turns the hash by a
  // bit and mixes into it the number of the table that belongs to it. The
  // numbers are those of the Mersenne Twister, the same on every platform
  class Reference
  {
    std::uint32_t table[256];

  public:

    explicit Reference(const std::uint32_t seed)
    {
      std::mt19937 numbers(seed);
      for (std::uint32_t & number : table)
        number = static_cast<std::uint32_t>(numbers());
    }

    size_t operator () (const std::string & key) const
    {
      size_t h = 16777551;
      for (const char c : key)
        h = ((h << 1) | (h >> 31)) ^ table[static_cast<unsigned char>(c)];
      return h;
    }
  };

  // The hash of `key`, that of its two overloads
  size_t hash_of(const std::string & key)
  {
    const size_t h = jsw_hash(key.data(), key.size());
    EXPECT_EQ(jsw_hash(key.c_str()), h) << key;
    return h;
  }

  // How many hashes have the keys `before` n `after`, for n in [0, 10000)
  size_t different_hashes(const std::string & before, const std::string & after)
  {
    DynSetTree<size_t> hashes;
    for (int n = 0; n < 10000; ++n)
      hashes.insert(hash_of(before + std::to_string(n) + after));
    return hashes.size();
  }
}

TEST(JSWInitTest, LazyInitialization)
{
  // Note: This test assumes it's the first one to run in its process
  // or that jsw was not initialized yet.
  // Since we cannot easily reset static state, we just check consistency.
  
  const std::string key = "test_key";
  
  // This should not throw anymore, even if init_jsw wasn't called
  size_t h1 = jsw_hash(key);
  EXPECT_TRUE(is_jsw_initialized());
  
  size_t h2 = jsw_hash(key);
  EXPECT_EQ(h1, h2);
}

TEST(JSWInitTest, Reinitialization)
{
  const std::string key = "test_key";
  
  init_jsw(12345);
  size_t h1 = jsw_hash(key);
  
  init_jsw(12345); // Same seed
  size_t h2 = jsw_hash(key);
  EXPECT_EQ(h1, h2);
  
  init_jsw(54321); // Different seed
  size_t h3 = jsw_hash(key);
  EXPECT_NE(h1, h3);
}

TEST(JSWHashTest, IsTheOneOfItsDefinition)
{
  for (const std::uint32_t seed : {Default_Hash_Seed, 1u, 12345u, 0xfffffffeu})
    {
      init_jsw(seed);
      const Reference reference(seed);
      std::string key;
      for (int n = 0; n < 200; ++n)
        {
          ASSERT_EQ(hash_of(key), reference(key))
            << "seed " << seed << ", " << n << " characters";
          key += static_cast<char>(1 + n * 131 % 255); // none is zero
        }
    }
  init_jsw(Default_Hash_Seed);
}

// The table was of long, which has 32 bits on Windows: half of its numbers
// were negative there, and each one wiped what the hash had of the
// characters before. The keys of each line had 1060, 72 and 12 hashes
TEST(JSWHashTest, KeepsTheFirstCharactersOfAKey)
{
  init_jsw(Default_Hash_Seed);
  EXPECT_GT(different_hashes("", ""), 9900u);
  EXPECT_GT(different_hashes("/home/user/", "/documents/report.txt"), 9900u);
  EXPECT_GT(different_hashes("", std::string(100, 'x')), 9900u);
}
