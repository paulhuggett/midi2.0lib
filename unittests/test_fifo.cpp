//===-- fifo ------------------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// DUT
#include "midi2/adt/fifo.hpp"

// Standard library
#include <cstdint>
#include <queue>
#include <type_traits>
#include <utility>
#include <vector>

// Google Test/Mock
#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace {

TEST(IsPowerOfTwo, IsPowerOfTwo) {
  using midi2::is_power_of_two;
  EXPECT_FALSE(is_power_of_two(0U));
  EXPECT_TRUE(is_power_of_two(1U));
  EXPECT_TRUE(is_power_of_two(2U));
  EXPECT_FALSE(is_power_of_two(3U));
  EXPECT_TRUE(is_power_of_two(4U));
  EXPECT_FALSE(is_power_of_two(7U));
  EXPECT_TRUE(is_power_of_two(8U));
  EXPECT_TRUE(is_power_of_two(65536U));
  EXPECT_FALSE(is_power_of_two(65537U));
}

std::vector<unsigned> toVector(std::queue<unsigned> q) {
  std::vector<unsigned> result;
  result.reserve(q.size());
  while (!q.empty()) {
    result.push_back(q.front());
    q.pop();
  }
  return result;
}
template <std::size_t Elements> std::vector<unsigned> toVector(midi2::adt::fifo<unsigned, Elements> q) {
  std::vector<unsigned> result;
  result.reserve(q.size());
  while (!q.empty()) {
    result.push_back(q.pop_front());
  }
  return result;
}

template <typename Size> class Fifo : public testing::Test {};

// These types represent the maximum number of elements in the FIFO to be
// tested. They have to be std::integral_constant<> because we need them to be
// compile-time constants for use as template arguments. Values were chosen to
// exercise the boundary values for the choice of bitfield type in the FIFO
// instance.
using TestTypes = ::testing::Types<std::integral_constant<unsigned, 2>,    // 2 bits
                                   std::integral_constant<unsigned, 4>,    // 3 bits
                                   std::integral_constant<unsigned, 8>,    // 4 bits
                                   std::integral_constant<unsigned, 128>,  // 8 bits
                                   std::integral_constant<unsigned, 256>   // 9 bits
                                   >;
TYPED_TEST_SUITE(Fifo, TestTypes);

TYPED_TEST(Fifo, InitialState) {
  midi2::adt::fifo<unsigned, TypeParam::value> fifo;
  EXPECT_TRUE(fifo.empty());
  EXPECT_FALSE(fifo.full());
  EXPECT_EQ(fifo.size(), 0U);
  EXPECT_EQ(fifo.max_size(), TypeParam::value);
}

TYPED_TEST(Fifo, Push) {
  static constexpr auto elements = TypeParam::value;
  midi2::adt::fifo<unsigned, elements> fifo;
  auto ctr = 1U;
  // Push elements until there is space for only one more.
  for (; ctr < elements; ++ctr) {
    EXPECT_TRUE(fifo.push_back(ctr));
    EXPECT_FALSE(fifo.empty());
    EXPECT_FALSE(fifo.full());
    EXPECT_EQ(fifo.size(), ctr);
  }

  EXPECT_TRUE(fifo.push_back(ctr));
  EXPECT_FALSE(fifo.empty());
  EXPECT_TRUE(fifo.full()) << "Container should now be full";
  EXPECT_EQ(fifo.size(), fifo.max_size());

  EXPECT_FALSE(fifo.push_back(ctr)) << "A push when the FIFO is at maximum capacity should fail";
  EXPECT_FALSE(fifo.empty());
  EXPECT_TRUE(fifo.full());
  EXPECT_EQ(fifo.size(), fifo.max_size());
}

TYPED_TEST(Fifo, PushRValueRef) {
  static constexpr auto elements = TypeParam::value;
  midi2::adt::fifo<std::tuple<unsigned>, elements> fifo;
  auto ctr = 1U;
  // Push elements until there is space for only one more.
  for (; ctr < elements; ++ctr) {
    EXPECT_TRUE(fifo.push_back(ctr));
    EXPECT_FALSE(fifo.empty());
    EXPECT_FALSE(fifo.full());
    EXPECT_EQ(fifo.size(), ctr);
  }

  EXPECT_TRUE(fifo.push_back(ctr));
  EXPECT_FALSE(fifo.empty());
  EXPECT_TRUE(fifo.full()) << "Container should now be full";
  EXPECT_EQ(fifo.size(), fifo.max_size());

  EXPECT_FALSE(fifo.push_back(ctr)) << "A push when the FIFO is at maximum capacity should fail";
  EXPECT_FALSE(fifo.empty());
  EXPECT_TRUE(fifo.full());
  EXPECT_EQ(fifo.size(), fifo.max_size());
}

TYPED_TEST(Fifo, Pop) {
  static constexpr auto elements = TypeParam::value;
  midi2::adt::fifo<unsigned, elements> fifo;
  // Push elements onto the container to fill it.
  for (auto ctr = 0U; ctr < elements; ++ctr) {
    fifo.push_back(ctr);
  }
  // Pop those elements checking that we get the expected values.
  for (auto ctr = 0U; ctr < elements; ++ctr) {
    ASSERT_FALSE(fifo.empty());
    ASSERT_EQ(fifo.pop_front(), ctr);
  }
  EXPECT_TRUE(fifo.empty());
}

TYPED_TEST(Fifo, PushTwoPopOne) {
  static constexpr auto elements = TypeParam::value;

  // It's generally good practice to avoid putting logic into unit tests,
  // a guideline this test blatantly flaunts. The algorithm repeatedly pushes
  // two values into the FIFO then pops a single value out. This is done to
  // both a FIFO and to a std::queue<> instance. We expect their contents to
  // always match.
  //
  // The motivation is that, for 'elements' greater than two, we will cause
  // the FIFO's internal container to wrap and fully exercise the full/empty
  // conditions.
  midi2::adt::fifo<unsigned, elements> fifo;
  std::queue<unsigned> queue;
  // A monotonically increasing value for pushing into the containers.
  auto value = 0U;
  for (auto iteration = 0U; iteration < elements - 1U; ++iteration) {
    // Push two values
    EXPECT_LE(fifo.size() + 2U, elements) << "Not enough room to push two values";
    for (auto i = 0; i < 2; ++i) {
      ++value;
      EXPECT_TRUE(fifo.push_back(value));
      queue.push(value);
      EXPECT_EQ(fifo.size(), queue.size()) << "Queue and FIFO should have the same number of elements";
    }
    EXPECT_THAT(toVector(fifo), testing::ContainerEq(toVector(queue)));
    // Pop one.
    ASSERT_FALSE(fifo.empty());
    EXPECT_EQ(fifo.pop_front(), queue.front());
    queue.pop();
    EXPECT_THAT(toVector(fifo), testing::ContainerEq(toVector(queue)));
  }
}

TYPED_TEST(Fifo, PushUntilFullPopOne) {
  static constexpr auto elements = TypeParam::value;

  // This test is much like the PushTwoPopOne version except that this time we
  // push until the FIFO reports that it is full before popping all but one
  // element.
  midi2::adt::fifo<unsigned, elements> fifo;
  std::queue<unsigned> queue;
  // A monotonically increasing value for pushing into the containers.
  auto value = 0U;
  for (auto iteration = 0U; iteration < elements - 1U; ++iteration) {
    while (!fifo.full()) {
      ++value;
      EXPECT_TRUE(fifo.push_back(value));
      queue.push(value);
      EXPECT_EQ(fifo.size(), queue.size()) << "Queue and FIFO should have the same number of elements";
    }
    EXPECT_THAT(toVector(fifo), testing::ContainerEq(toVector(queue)));

    while (fifo.size() > 1) {
      EXPECT_EQ(fifo.pop_front(), queue.front());
      queue.pop();
      EXPECT_EQ(fifo.size(), queue.size()) << "Queue and FIFO should have the same number of elements";
    }
    EXPECT_THAT(toVector(fifo), testing::ContainerEq(toVector(queue)));
  }
}

// A type which records the value of each instance as it is destroyed and
// counts the number of its instances which are alive.
class counted {
public:
  explicit counted(int v) noexcept : v_{v} { ++live_; }
  counted(counted const& other) noexcept : v_{other.v_} { ++live_; }
  counted(counted&& other) noexcept : v_{other.v_} { ++live_; }
  ~counted() noexcept {
    --live_;
    try {
      destroyed_.push_back(v_);
    } catch (...) { // LCOV_EXCL_LINE
      // do nothing
      assert(false); // LCOV_EXCL_LINE
    }
  }

  [[maybe_unused]] counted& operator=(counted const&) noexcept = default;
  [[maybe_unused]] counted& operator=(counted&&) noexcept = default;

  [[nodiscard]] int get() const noexcept { return v_; }
  [[nodiscard]] static int live() noexcept { return live_; }
  // The values of the instances destroyed since the last call to reset().
  [[nodiscard]] static std::vector<int> const& destroyed() noexcept { return destroyed_; }
  static void reset() noexcept { destroyed_.clear(); }

private:
  static inline int live_ = 0;
  static inline std::vector<int> destroyed_;
  int v_;
};

// A fifo of trivially destructible elements is itself trivially destructible, so a static fifo (or a translator
// which contains one) needs no destructor to run at the end of the program.
static_assert(std::is_trivially_destructible_v<midi2::adt::fifo<std::uint32_t, 4>>);
static_assert(!std::is_trivially_destructible_v<midi2::adt::fifo<counted, 4>>);

TYPED_TEST(Fifo, ClearDestroysEachElementOnce) {
  constexpr auto elements = TypeParam::value;
  ASSERT_EQ(counted::live(), 0);
  {
    midi2::adt::fifo<counted, elements> fifo;
    // Fill the FIFO with 0..elements-1 then pop an element and push another
    // so that the write index wraps around. The FIFO then holds 1..elements.
    for (auto ctr = 0U; ctr < elements; ++ctr) {
      ASSERT_TRUE(fifo.emplace_back(static_cast<int>(ctr)));
    }
    EXPECT_EQ(fifo.pop_front().get(), 0);
    ASSERT_TRUE(fifo.emplace_back(static_cast<int>(elements)));
    ASSERT_TRUE(fifo.full());
    EXPECT_EQ(counted::live(), static_cast<int>(elements));

    std::vector<int> expected;
    for (auto ctr = 1U; ctr <= elements; ++ctr) {
      expected.push_back(static_cast<int>(ctr));
    }
    counted::reset();
    fifo.clear();
    // Each element must be destroyed exactly once.
    EXPECT_THAT(counted::destroyed(), testing::UnorderedElementsAreArray(expected));
    EXPECT_EQ(counted::live(), 0);
    EXPECT_TRUE(fifo.empty());
    EXPECT_FALSE(fifo.full());
    EXPECT_EQ(fifo.size(), 0U);

    // The FIFO is usable after clear().
    ASSERT_TRUE(fifo.emplace_back(42));
    ASSERT_TRUE(fifo.emplace_back(43));
    EXPECT_EQ(fifo.size(), 2U);
    EXPECT_EQ(fifo.pop_front().get(), 42);
    EXPECT_EQ(fifo.pop_front().get(), 43);
    EXPECT_TRUE(fifo.empty());
    EXPECT_EQ(counted::live(), 0);
  }
  EXPECT_EQ(counted::live(), 0);
}

TYPED_TEST(Fifo, DestructorDestroysEachElementOnce) {
  ASSERT_EQ(counted::live(), 0);
  {
    midi2::adt::fifo<counted, TypeParam::value> fifo;
    ASSERT_TRUE(fifo.emplace_back(1));
    ASSERT_TRUE(fifo.emplace_back(2));
    EXPECT_EQ(counted::live(), 2);
    counted::reset();
  }
  // Each element must be destroyed exactly once.
  EXPECT_THAT(counted::destroyed(), testing::UnorderedElementsAre(1, 2));
  EXPECT_EQ(counted::live(), 0);
}

class no_copy {
public:
  explicit no_copy(int v) : v_{v} {}
  no_copy(no_copy const&) = delete;
  no_copy(no_copy&& v) noexcept : v_{v.v_} {}
  ~no_copy() noexcept = default;

  no_copy& operator=(no_copy const&) = delete;
  no_copy& operator=(no_copy&& v) noexcept {
    v_ = v.v_;
    return *this;
  }

  [[nodiscard]] int get() const { return v_; }

private:
  int v_;
};

TEST(FifoNoCopy, Empty) {
  midi2::adt::fifo<no_copy, 4> const fifo;
  EXPECT_TRUE(fifo.empty());
  EXPECT_EQ(fifo.size(), 0U);
}
TEST(FifoNoCopy, Push) {
  midi2::adt::fifo<no_copy, 4> fifo;
  bool const ok = fifo.push_back(no_copy{3});
  EXPECT_TRUE(ok);
  EXPECT_EQ(fifo.size(), 1U);
  no_copy const nc = fifo.pop_front();
  EXPECT_EQ(nc.get(), 3);
  EXPECT_EQ(fifo.size(), 0U);
}
TEST(FifoNoCopy, Emplace) {
  midi2::adt::fifo<no_copy, 4> fifo;
  bool const ok = fifo.emplace_back(3);
  EXPECT_TRUE(ok);
  EXPECT_EQ(fifo.size(), 1U);
  no_copy const nc = fifo.pop_front();
  EXPECT_EQ(nc.get(), 3);
  EXPECT_EQ(fifo.size(), 0U);
}

// The fifo can be used in constant expressions.
constexpr unsigned push_two_pop_two() {
  midi2::adt::fifo<unsigned, 4> fifo;
  fifo.push_back(1U);
  fifo.push_back(2U);
  auto const first = fifo.pop_front();
  return first * 10U + fifo.pop_front();
}
static_assert(push_two_pop_two() == 12U);

constexpr unsigned copy_then_pop() {
  midi2::adt::fifo<unsigned, 4> fifo;
  fifo.push_back(3U);
  auto copy = fifo;
  return copy.pop_front();
}
static_assert(copy_then_pop() == 3U);

constexpr unsigned move_then_pop() {
  midi2::adt::fifo<unsigned, 4> fifo;
  fifo.push_back(4U);
  auto moved = std::move(fifo);
  return moved.pop_front();
}
static_assert(move_then_pop() == 4U);

// An element type with no default constructor and a non-trivial destructor, which counts how many times it is called.
class destroy_counter {
public:
  constexpr explicit destroy_counter(unsigned* const count) noexcept : count_{count} {}
  constexpr destroy_counter(destroy_counter const&) noexcept = default;
  constexpr destroy_counter(destroy_counter&&) noexcept = default;
  constexpr ~destroy_counter() noexcept { ++*count_; }
  destroy_counter& operator=(destroy_counter const&) = delete;
  destroy_counter& operator=(destroy_counter&&) noexcept = delete;

private:
  unsigned* count_;
};
static_assert(!std::is_default_constructible_v<destroy_counter>);

constexpr unsigned clear_destroys_each_element() {
  auto count = 0U;
  midi2::adt::fifo<destroy_counter, 4> fifo;
  fifo.emplace_back(&count);
  fifo.emplace_back(&count);
  fifo.clear();
  return count;
}
static_assert(clear_destroys_each_element() == 2U);

}  // end anonymous namespace
