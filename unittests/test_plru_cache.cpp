//===-- plru_cache ------------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//
#include "midi2/adt/plru_cache.hpp"

// Standard Library
#include <array>
#include <cstdint>
#include <iterator>
#include <memory>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

// Google Test/Mock
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#if defined(MIDI2_FUZZTEST) && MIDI2_FUZZTEST
#include <fuzztest/fuzztest.h>
#endif

using midi2::adt::plru_cache;
// NOLINTNEXTLINE(google-build-using-namespace)
using namespace std::string_literals;

using testing::_;
using testing::ElementsAre;
using testing::MockFunction;
using testing::Return;
using testing::UnorderedElementsAre;

namespace {

TEST(PlruCache, Empty) {
  plru_cache<unsigned, int, 4, 2> cache;
  EXPECT_EQ(cache.max_size(), 4 * 2);
  EXPECT_EQ(cache.size(), 0);
}

TEST(PlruCache, InitialAccess) {
  plru_cache<unsigned, std::string, 4, 2> cache;
  auto const value = "str"s;
  MockFunction<std::string(unsigned, std::size_t)> mock_function;

  EXPECT_CALL(mock_function, Call(3U, _)).WillOnce(Return(value)).RetiresOnSaturation();
  {
    std::string const& actual1 = cache.access(3U, mock_function.AsStdFunction());
    EXPECT_EQ(actual1, value);
    EXPECT_EQ(std::size(cache), 1U);
  }
  {
    // A second call with the same key doesn't create a new member.
    std::string const& actual2 = cache.access(3U, mock_function.AsStdFunction());
    EXPECT_EQ(actual2, value);
    EXPECT_EQ(std::size(cache), 1U);
  }
}

TEST(PlruCache, Dirty) {
  plru_cache<unsigned, std::string, 4, 2> cache;
  MockFunction<std::string(unsigned, std::size_t)> miss;
  MockFunction<bool(std::string const&)> valid;

  EXPECT_CALL(miss, Call(3U, _)).WillOnce(Return("first")).WillOnce(Return("second")).RetiresOnSaturation();
  EXPECT_CALL(valid, Call("first")).WillOnce(Return(true)).WillOnce(Return(false)).RetiresOnSaturation();

  // Key is not in the cache: miss() is called
  EXPECT_EQ(cache.access(3U, miss.AsStdFunction(), valid.AsStdFunction()), "first");
  // Key is in the cache: valid() called and returns true
  EXPECT_EQ(cache.access(3U, miss.AsStdFunction(), valid.AsStdFunction()), "first");
  // Key is in the cache: valid() called and returns false so miss() is called a second time
  EXPECT_EQ(cache.access(3U, miss.AsStdFunction(), valid.AsStdFunction()), "second");
}

TEST(PlruCache, Fill) {
  plru_cache<unsigned, std::string, 4, 2> cache;

  MockFunction<std::string(unsigned, std::size_t)> mock_function;
  EXPECT_CALL(mock_function, Call(1, _)).WillOnce(Return("first"));
  EXPECT_CALL(mock_function, Call(2, _)).WillOnce(Return("second"));
  EXPECT_CALL(mock_function, Call(3, _)).WillOnce(Return("third"));
  EXPECT_CALL(mock_function, Call(4, _)).WillOnce(Return("fourth"));
  EXPECT_CALL(mock_function, Call(5, _)).WillOnce(Return("fifth"));
  EXPECT_CALL(mock_function, Call(6, _)).WillOnce(Return("sixth"));
  EXPECT_CALL(mock_function, Call(7, _)).WillOnce(Return("seventh"));
  EXPECT_CALL(mock_function, Call(8, _)).WillOnce(Return("eighth")).RetiresOnSaturation();

  std::string const& first = cache.access(1, mock_function.AsStdFunction());
  EXPECT_EQ(first, "first");
  EXPECT_EQ(cache.size(), 1);
  std::string const& second = cache.access(2, mock_function.AsStdFunction());
  EXPECT_EQ(second, "second");
  EXPECT_EQ(cache.size(), 2);
  std::string const& third = cache.access(3, mock_function.AsStdFunction());
  EXPECT_EQ(third, "third");
  EXPECT_EQ(cache.size(), 3);
  std::string const& fourth = cache.access(4, mock_function.AsStdFunction());
  EXPECT_EQ(fourth, "fourth");
  EXPECT_EQ(cache.size(), 4);
  std::string const& fifth = cache.access(5, mock_function.AsStdFunction());
  EXPECT_EQ(fifth, "fifth");
  EXPECT_EQ(cache.size(), 5);
  std::string const& sixth = cache.access(6, mock_function.AsStdFunction());
  EXPECT_EQ(sixth, "sixth");
  EXPECT_EQ(cache.size(), 6);
  std::string const& seventh = cache.access(7, mock_function.AsStdFunction());
  EXPECT_EQ(seventh, "seventh");
  EXPECT_EQ(cache.size(), 7);
  std::string const& eighth = cache.access(8, mock_function.AsStdFunction());
  EXPECT_EQ(eighth, "eighth");
  EXPECT_EQ(cache.size(), 8);
}

class PlruCacheParam : public testing::TestWithParam<unsigned> {};

TEST_P(PlruCacheParam, Key4x4Uint16) {
  // Check for the NEON SIMD with 4 ways and a tagged key-type of uint16_t.
  plru_cache<std::uint16_t, std::string, 4, 4> cache;
  auto const value = "str"s;
  MockFunction<std::string(std::uint16_t, std::size_t)> mock_function;

  auto const key = static_cast<std::uint16_t>(GetParam());
  EXPECT_CALL(mock_function, Call(key, _)).WillOnce(Return(value)).RetiresOnSaturation();

  EXPECT_EQ(cache.access(key, mock_function.AsStdFunction()), value);
  EXPECT_EQ(std::size(cache), 1U);

  // A second call with the same key doesn't create a new member.
  EXPECT_EQ(cache.access(key, mock_function.AsStdFunction()), value);
  EXPECT_EQ(std::size(cache), 1U);
}

TEST_P(PlruCacheParam, Key4x4Uint16TwoValues) {
  // Check for the NEON SIMD with 4 ways and a tagged key-type of uint16_t.
  plru_cache<std::uint16_t, std::string, 4, 4> cache;
  auto const value = "str"s;
  MockFunction<std::string(std::uint16_t, std::size_t)> mock_function;

  auto const key1 = static_cast<std::uint16_t>(GetParam());
  auto const key2 = static_cast<std::uint16_t>(key1 + 1);
  EXPECT_CALL(mock_function, Call(key1, _)).WillOnce(Return(value)).RetiresOnSaturation();
  EXPECT_CALL(mock_function, Call(key2, _)).WillOnce(Return(value)).RetiresOnSaturation();

  EXPECT_EQ(cache.access(key1, mock_function.AsStdFunction()), value);
  EXPECT_EQ(cache.access(key2, mock_function.AsStdFunction()), value);
  EXPECT_EQ(std::size(cache), 2U);

  // A second call with the same key doesn't create a new member.
  EXPECT_EQ(cache.access(key2, mock_function.AsStdFunction()), value);
  EXPECT_EQ(cache.access(key1, mock_function.AsStdFunction()), value);
  EXPECT_EQ(std::size(cache), 2U);
}

TEST_P(PlruCacheParam, Key2x8Uint16TwoValues) {
  // Check for the NEON SIMD with 4 ways and a tagged key-type of uint16_t.
  plru_cache<std::uint16_t, std::string, 2, 8> cache;
  auto const value = "str"s;
  MockFunction<std::string(std::uint16_t, std::size_t)> mock_function;

  auto const key1 = static_cast<std::uint16_t>(GetParam());
  auto const key2 = static_cast<std::uint16_t>(key1 + (1 << 3));
  EXPECT_CALL(mock_function, Call(key1, _)).WillOnce(Return(value)).RetiresOnSaturation();
  EXPECT_CALL(mock_function, Call(key2, _)).WillOnce(Return(value)).RetiresOnSaturation();

  EXPECT_EQ(cache.access(key1, mock_function.AsStdFunction()), value);
  EXPECT_EQ(cache.access(key2, mock_function.AsStdFunction()), value);
  EXPECT_EQ(std::size(cache), 2U);

  // A second call with the same key doesn't create a new member.
  EXPECT_EQ(cache.access(key2, mock_function.AsStdFunction()), value);
  EXPECT_EQ(cache.access(key1, mock_function.AsStdFunction()), value);
  EXPECT_EQ(std::size(cache), 2U);
}

TEST_P(PlruCacheParam, Key4x4Uint32TwoValues) {
  // Check for the NEON SIMD with 4 ways and a tagged key-type of uint16_t.
  plru_cache<std::uint32_t, std::string, 4, 4> cache;
  auto const value = "str"s;
  MockFunction<std::string(std::uint32_t, std::size_t)> mock_function;

  auto const key1 = static_cast<std::uint32_t>(GetParam());
  auto const key2 = static_cast<std::uint32_t>(key1 + (1 << 2));
  auto const key3 = static_cast<std::uint32_t>(key1 + (1 << 3));
  EXPECT_CALL(mock_function, Call(key1, _)).WillOnce(Return(value)).RetiresOnSaturation();
  EXPECT_CALL(mock_function, Call(key2, _)).WillOnce(Return(value)).RetiresOnSaturation();
  EXPECT_CALL(mock_function, Call(key3, _)).WillOnce(Return(value)).RetiresOnSaturation();

  EXPECT_EQ(cache.access(key1, mock_function.AsStdFunction()), value);
  EXPECT_EQ(cache.access(key2, mock_function.AsStdFunction()), value);
  EXPECT_EQ(cache.access(key3, mock_function.AsStdFunction()), value);
  EXPECT_EQ(std::size(cache), 3U);

  // A second call with the same key doesn't create a new member.
  EXPECT_EQ(cache.access(key3, mock_function.AsStdFunction()), value);
  EXPECT_EQ(cache.access(key1, mock_function.AsStdFunction()), value);
  EXPECT_EQ(std::size(cache), 3U);
}
INSTANTIATE_TEST_SUITE_P(PlruCacheParam, PlruCacheParam, testing::Range(/*begin=*/0U, /*end=*/32U, /*step=*/4U));

TEST(PlruCache, Key2x8Uint16) {
  // Check for the NEON SIMD with 8 ways and a tagged key-type of uint16_t.
  plru_cache<std::uint16_t, std::string, 2, 8> cache;
  auto const value = "str"s;
  MockFunction<std::string(std::uint16_t, std::size_t)> mock_function;

  EXPECT_CALL(mock_function, Call(3U, _)).WillOnce(Return(value)).RetiresOnSaturation();

  EXPECT_EQ(cache.access(3U, mock_function.AsStdFunction()), value);
  EXPECT_EQ(std::size(cache), 1U);
  EXPECT_EQ(std::distance(cache.begin(), cache.end()), 1);

  // A second call with the same key doesn't create a new member.
  EXPECT_EQ(cache.access(3U, mock_function.AsStdFunction()), value);
  EXPECT_EQ(std::size(cache), 1U);
}

TEST(PlruCache, EraseAbsent) {
  plru_cache<unsigned, int, 2, 4> cache;
  EXPECT_EQ(cache.erase(3U), 0U);
  cache.access(2U, [](unsigned, std::size_t) { return 2; });
  // Key 4 is in the same set as key 2; key 3 is in a different set.
  EXPECT_EQ(cache.erase(4U), 0U);
  EXPECT_EQ(cache.erase(3U), 0U);
  EXPECT_EQ(cache.size(), 1U);
  EXPECT_TRUE(cache.contains(2U));
}

TEST(PlruCache, ErasePresent) {
  plru_cache<unsigned, std::string, 4, 2> cache;
  MockFunction<std::string(unsigned, std::size_t)> miss;
  EXPECT_CALL(miss, Call(3U, _)).WillOnce(Return("first")).WillOnce(Return("second"));
  EXPECT_CALL(miss, Call(7U, _)).WillOnce(Return("seven"));

  EXPECT_EQ(cache.access(3U, miss.AsStdFunction()), "first");
  EXPECT_EQ(cache.access(7U, miss.AsStdFunction()), "seven");
  EXPECT_EQ(cache.size(), 2U);

  EXPECT_EQ(cache.erase(3U), 1U);
  EXPECT_FALSE(cache.contains(3U));
  EXPECT_TRUE(cache.contains(7U));
  EXPECT_EQ(cache.size(), 1U);
  EXPECT_THAT(cache, UnorderedElementsAre(std::pair{7U, "seven"s}));
  // A second erase finds nothing.
  EXPECT_EQ(cache.erase(3U), 0U);

  // Accessing the erased key calls miss() again.
  EXPECT_EQ(cache.access(3U, miss.AsStdFunction()), "second");
  EXPECT_EQ(cache.size(), 2U);
}

TEST(PlruCache, EraseDestroysValue) {
  auto const value = std::make_shared<int>(42);
  {
    plru_cache<unsigned, std::shared_ptr<int>, 2, 2> cache;
    cache.access(1U, [&value](unsigned, std::size_t) { return value; });
    EXPECT_EQ(value.use_count(), 2);
    EXPECT_EQ(cache.erase(1U), 1U);
    EXPECT_EQ(value.use_count(), 1) << "erase() must destroy the cached value";
  }
  EXPECT_EQ(value.use_count(), 1) << "An erased value must not be destroyed again";
}

TEST(PlruCache, EraseReusesFreedEntry) {
  // Fill set 0 of a cache with two sets of four ways, erase one of the keys, then add a new key to set 0. The new key
  // must take the erased key's entry so that none of the other keys is evicted.
  plru_cache<unsigned, unsigned, 2, 4> cache;
  std::array<std::size_t, 16> index_of{};
  auto const miss = [&index_of](unsigned const key, std::size_t const index) {
    index_of.at(key) = index;
    return key;
  };
  for (auto const key : {0U, 2U, 4U, 6U}) {
    cache.access(key, miss);
  }
  ASSERT_EQ(cache.size(), 4U);
  EXPECT_EQ(cache.erase(2U), 1U);
  cache.access(8U, miss);
  EXPECT_EQ(index_of[8], index_of[2]);
  EXPECT_THAT(cache, UnorderedElementsAre(std::pair{0U, 0U}, std::pair{4U, 4U}, std::pair{6U, 6U}, std::pair{8U, 8U}));
}

TEST(PlruCache, BeginEnd) {
  plru_cache<std::uint16_t, std::string, 2, 8> cache;
  EXPECT_EQ(cache.begin(), cache.end());
  EXPECT_EQ(std::begin(cache), std::end(cache));
}

TEST(PlruCache, ConstCBeginCEnd) {
  plru_cache<std::uint16_t, std::string, 2, 8> cache;
  auto const& ccache = cache;
  EXPECT_EQ(ccache.cbegin(), ccache.cend());
  cache.access(std::uint16_t{1}, [](std::uint16_t, std::size_t) { return "one"s; });
  ASSERT_NE(ccache.cbegin(), ccache.cend());
  EXPECT_EQ(*ccache.cbegin(), std::pair(std::uint16_t{1}, "one"s));
  EXPECT_EQ(std::next(ccache.cbegin()), ccache.cend());
}

TEST(PlruCache, EraseTwoReusesBothFreedEntries) {
  // Fill set 0 of a cache with two sets of four ways, erase two of the keys, then add two new keys to set 0. The new
  // keys must take the erased keys' entries so that neither of the other keys is evicted.
  plru_cache<unsigned, unsigned, 2, 4> cache;
  auto const miss = [](unsigned const key, std::size_t) { return key; };
  for (auto const key : {0U, 2U, 4U, 6U}) {
    cache.access(key, miss);
  }
  ASSERT_EQ(cache.size(), 4U);
  EXPECT_EQ(cache.erase(0U), 1U);
  EXPECT_EQ(cache.erase(4U), 1U);
  cache.access(8U, miss);
  cache.access(10U, miss);
  EXPECT_THAT(cache,
              UnorderedElementsAre(std::pair{2U, 2U}, std::pair{6U, 6U}, std::pair{8U, 8U}, std::pair{10U, 10U}));
}

TEST(PlruCache, EraseThreeReusesAllFreedEntries) {
  // As EraseTwoReusesBothFreedEntries, but with three keys erased and replaced.
  plru_cache<unsigned, unsigned, 2, 4> cache;
  auto const miss = [](unsigned const key, std::size_t) { return key; };
  for (auto const key : {0U, 2U, 4U, 6U}) {
    cache.access(key, miss);
  }
  ASSERT_EQ(cache.size(), 4U);
  EXPECT_EQ(cache.erase(0U), 1U);
  EXPECT_EQ(cache.erase(4U), 1U);
  EXPECT_EQ(cache.erase(6U), 1U);
  cache.access(8U, miss);
  cache.access(10U, miss);
  cache.access(12U, miss);
  EXPECT_THAT(cache,
              UnorderedElementsAre(std::pair{2U, 2U}, std::pair{8U, 8U}, std::pair{10U, 10U}, std::pair{12U, 12U}));
}

TEST(PlruCache, HitsDuringFillDontCauseEviction) {
  // All of the keys are in set 0. After three misses and two hits, member 3 is still empty. The fourth key must go
  // into the empty member rather than evict one of the others.
  plru_cache<unsigned, unsigned, 2, 4> cache;
  auto const miss = [](unsigned const key, std::size_t) { return key; };
  cache.access(0U, miss);
  cache.access(2U, miss);
  cache.access(4U, miss);
  cache.access(0U, miss);
  cache.access(2U, miss);
  cache.access(6U, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::pair{0U, 0U}, std::pair{2U, 2U}, std::pair{4U, 4U}, std::pair{6U, 6U}));
}

// NOLINTNEXTLINE
TEST(PlruCache, EvictsFirstMemberNotRecentlyUsed) {
  // All of the keys are in set 0. Filling the set marks members 0 to 3 as recently used in turn. Marking member 3
  // would mark every member, so only member 3 stays marked. A hit on key 2 (member 0) then marks member 0 too.
  plru_cache<unsigned, unsigned, 2, 4> cache;
  auto const miss = [](unsigned const key, std::size_t) { return key; };
  cache.access(2U, miss);
  cache.access(4U, miss);
  cache.access(6U, miss);
  cache.access(8U, miss);
  cache.access(2U, miss);
  // Member 1 (key 4) is the first which has not been used recently.
  cache.access(10U, miss);
  EXPECT_THAT(cache,
              UnorderedElementsAre(std::pair{2U, 2U}, std::pair{10U, 10U}, std::pair{6U, 6U}, std::pair{8U, 8U}));
  // Then member 2 (key 6). Marking it marks every member, so only member 2 stays marked.
  cache.access(12U, miss);
  EXPECT_THAT(cache,
              UnorderedElementsAre(std::pair{2U, 2U}, std::pair{10U, 10U}, std::pair{12U, 12U}, std::pair{8U, 8U}));
  // So member 0 (key 2) is evicted next.
  cache.access(14U, miss);
  EXPECT_THAT(cache,
              UnorderedElementsAre(std::pair{14U, 14U}, std::pair{10U, 10U}, std::pair{12U, 12U}, std::pair{8U, 8U}));
}
// NOLINTNEXTLINE
TEST(PlruCache, OneWay) {
  // With one member per set, each new key in a set evicts the previous one.
  plru_cache<unsigned, unsigned, 2, 1> cache;
  auto const miss = [](unsigned const key, std::size_t) { return key; };
  cache.access(2U, miss);
  cache.access(3U, miss);
  cache.access(2U, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::pair{2U, 2U}, std::pair{3U, 3U}));
  cache.access(4U, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::pair{4U, 4U}, std::pair{3U, 3U}));
  cache.access(6U, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::pair{6U, 6U}, std::pair{3U, 3U}));
}

template <unsigned Sets, unsigned Ways> void NeverCrashes(std::vector<std::uint16_t> const& keys) {
  plru_cache<std::uint16_t, std::uint16_t, Sets, Ways> cache;
  MockFunction<std::uint16_t(std::uint16_t, std::size_t)> mock_function;
  for (auto const key : keys) {
    if (!cache.contains(key)) {
      EXPECT_CALL(mock_function, Call(key, _)).WillOnce(Return(key)).RetiresOnSaturation();
    }
    EXPECT_EQ(cache.access(key, mock_function.AsStdFunction()), key);
  }
}

#if defined(MIDI2_FUZZTEST) && MIDI2_FUZZTEST
// NOLINTNEXTLINE
auto NeverCrashes2x4 = NeverCrashes<2, 4>;
FUZZ_TEST(PlruCacheFuzz, NeverCrashes2x4);
#endif
TEST(PlruCacheFuzz, Empty2x4) {
  NeverCrashes<2, 4>({1, 2, 3, 4, 5, 4, 3, 2, 1});
}
TEST(PlruCacheFuzz, Empty2x8) {
  NeverCrashes<2, 8>({1, 2, 3, 4, 5, 4, 3, 2, 1});
}

TEST(PlruCache, OverFill) {
  plru_cache<unsigned, unsigned, 4, 2> cache;

  auto count = 0U;
  auto miss = [&count](unsigned, std::size_t) { return ++count; };

  cache.access(1, miss);
  cache.access(2, miss);
  cache.access(3, miss);
  cache.access(4, miss);
  cache.access(5, miss);
  cache.access(6, miss);
  cache.access(7, miss);
  cache.access(8, miss);

  EXPECT_THAT(cache, UnorderedElementsAre(std::make_pair(1U, 1U), std::make_pair(2U, 2U), std::make_pair(3U, 3U),
                                          std::make_pair(4U, 4U), std::make_pair(5U, 5U), std::make_pair(6U, 6U),
                                          std::make_pair(7U, 7U), std::make_pair(8U, 8U)));
  // Accesses of items in the cache. These should now be most-recently used.
  cache.access(1, miss);
  cache.access(2, miss);
  cache.access(3, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::make_pair(1U, 1U), std::make_pair(2U, 2U), std::make_pair(3U, 3U),
                                          std::make_pair(4U, 4U), std::make_pair(5U, 5U), std::make_pair(6U, 6U),
                                          std::make_pair(7U, 7U), std::make_pair(8U, 8U)));

  // Accessing a new element will cause an eviction.
  cache.access(9, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::make_pair(1U, 1U), std::make_pair(2U, 2U), std::make_pair(3U, 3U),
                                          std::make_pair(4U, 4U), std::make_pair(6U, 6U), std::make_pair(7U, 7U),
                                          std::make_pair(8U, 8U), std::make_pair(9U, 9U)));

  cache.access(10, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::make_pair(1U, 1U), std::make_pair(2U, 2U), std::make_pair(3U, 3U),
                                          std::make_pair(4U, 4U), std::make_pair(7U, 7U), std::make_pair(8U, 8U),
                                          std::make_pair(9U, 9U), std::make_pair(10U, 10U)));
  cache.access(11, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::make_pair(1U, 1U), std::make_pair(2U, 2U), std::make_pair(3U, 3U),
                                          std::make_pair(4U, 4U), std::make_pair(8U, 8U), std::make_pair(9U, 9U),
                                          std::make_pair(10U, 10U), std::make_pair(11U, 11U)));
  cache.access(12, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::make_pair(1U, 1U), std::make_pair(2U, 2U), std::make_pair(3U, 3U),
                                          std::make_pair(8U, 8U), std::make_pair(9U, 9U), std::make_pair(10U, 10U),
                                          std::make_pair(11U, 11U), std::make_pair(12U, 12U)));
  cache.access(1, miss);
  cache.access(13, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::make_pair(1U, 1U), std::make_pair(2U, 2U), std::make_pair(3U, 3U),
                                          std::make_pair(8U, 8U), std::make_pair(10U, 10U), std::make_pair(11U, 11U),
                                          std::make_pair(12U, 12U), std::make_pair(13U, 13U)));
  cache.access(14, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::make_pair(1U, 1U), std::make_pair(3U, 3U), std::make_pair(8U, 8U),
                                          std::make_pair(10U, 10U), std::make_pair(11U, 11U), std::make_pair(12U, 12U),
                                          std::make_pair(13U, 13U), std::make_pair(14U, 14U)));
  cache.access(15, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::make_pair(1U, 1U), std::make_pair(8U, 8U), std::make_pair(10U, 10U),
                                          std::make_pair(11U, 11U), std::make_pair(12U, 12U), std::make_pair(13U, 13U),
                                          std::make_pair(14U, 14U), std::make_pair(15U, 15U)));
  cache.access(16, miss);
  EXPECT_THAT(cache, UnorderedElementsAre(std::make_pair(1U, 1U), std::make_pair(10U, 10U), std::make_pair(11U, 11U),
                                          std::make_pair(12U, 12U), std::make_pair(13U, 13U), std::make_pair(14U, 14U),
                                          std::make_pair(15U, 15U), std::make_pair(16U, 16U)));
}

/// Checks that match_finder<> finds a key in each of the ways of a full set and reports a key that is not present as
/// a miss. On Arm, the configurations below select each of the NEON implementations.
template <typename Key, unsigned SetBits, unsigned Ways> void match_finder_finds_every_way() {
  using tagged_key = midi2::adt::details::tagged_key<Key, SetBits>;
  using match_finder = midi2::adt::details::match_finder<Key, SetBits, Ways>;
  std::array<tagged_key, Ways> keys;
  for (auto way = 0U; way < Ways; ++way) {
    keys[way] = tagged_key{static_cast<Key>((way + 1U) << SetBits)};
  }
  for (auto way = 0U; way < Ways; ++way) {
    EXPECT_EQ(match_finder::find(keys[way], keys), way) << "way " << way;
  }
  EXPECT_EQ(match_finder::find(tagged_key{static_cast<Key>((Ways + 1U) << SetBits)}, keys), Ways) << "absent key";
}
// NOLINTNEXTLINE
TEST(PlruCacheMatchFinder, Uint16Tag4Ways) {
  using tagged_key = midi2::adt::details::tagged_key<std::uint16_t, 2>;
  static_assert(std::is_same_v<tagged_key::value_type, std::uint16_t>);
  match_finder_finds_every_way<std::uint16_t, 2, 4>();
}
// NOLINTNEXTLINE
TEST(PlruCacheMatchFinder, Uint16Tag8Ways) {
  using tagged_key = midi2::adt::details::tagged_key<std::uint16_t, 1>;
  static_assert(std::is_same_v<tagged_key::value_type, std::uint16_t>);
  match_finder_finds_every_way<std::uint16_t, 1, 8>();
}
// NOLINTNEXTLINE
TEST(PlruCacheMatchFinder, Uint32Tag4Ways) {
  using tagged_key = midi2::adt::details::tagged_key<std::uint32_t, 2>;
  static_assert(std::is_same_v<tagged_key::value_type, std::uint32_t>);
  match_finder_finds_every_way<std::uint32_t, 2, 4>();
}
// NOLINTNEXTLINE
TEST(PlruCacheMatchFinder, Uint32Tag8Ways) {
  match_finder_finds_every_way<std::uint32_t, 2, 8>();
}

/// Fills every way of set 0 of a cache, then checks that each key is found with its own value without a further
/// call to the miss function and that iterating the cache yields each of the keys.
template <std::unsigned_integral Key, std::size_t Sets, std::size_t Ways> void fill_one_set() {
  plru_cache<Key, unsigned, Sets, Ways> cache;
  std::vector<std::pair<Key, unsigned>> expected;
  for (auto way = 0U; way < Ways; ++way) {
    // Multiples of Sets are all members of set 0.
    expected.emplace_back(static_cast<Key>((way + 1U) * Sets), way);
  }

  auto misses = 0U;
  for (auto const& [key, value] : expected) {
    EXPECT_EQ(cache.access(key,
                           [&misses, value](Key, std::size_t) {
                             ++misses;
                             return value;
                           }),
              value);
  }
  EXPECT_EQ(misses, Ways);
  EXPECT_EQ(cache.size(), Ways);

  for (auto const& [key, value] : expected) {
    EXPECT_TRUE(cache.contains(key)) << "key " << +key;
    EXPECT_EQ(cache.access(key,
                           [&misses](Key, std::size_t) {
                             ++misses;
                             return 0xFFFFU;
                           }),
              value)
        << "key " << +key;
  }
  EXPECT_EQ(misses, Ways) << "a key in the cache should not cause a miss";
  EXPECT_EQ(cache.size(), Ways);
  EXPECT_THAT(cache, testing::UnorderedElementsAreArray(expected));
}
// NOLINTNEXTLINE
TEST(PlruCache, FillOneSet2x4Uint16) {
  fill_one_set<std::uint16_t, 2, 4>();
}
// NOLINTNEXTLINE
TEST(PlruCache, FillOneSet4x4Uint16) {
  fill_one_set<std::uint16_t, 4, 4>();
}
// NOLINTNEXTLINE
TEST(PlruCache, FillOneSet2x8Uint16) {
  fill_one_set<std::uint16_t, 2, 8>();
}
// NOLINTNEXTLINE
TEST(PlruCache, FillOneSet4x4Uint32) {
  fill_one_set<std::uint32_t, 4, 4>();
}

}  // end anonymous namespace
