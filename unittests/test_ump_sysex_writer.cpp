//===-- ump sysex writer ------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// DUT
#include "midi2/ump/ump_sysex_writer.hpp"

// MIDI2
#include "midi2/ci/ci_create_message.hpp"
#include "midi2/ci/ci_types.hpp"
#include "midi2/ump/ump_types.hpp"

// Standard library
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <ostream>
#include <type_traits>
#include <utility>
#include <vector>

// google mock/test/fuzz
#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace {

using testing::ElementsAre;
using testing::ElementsAreArray;
using testing::IsEmpty;

using midi2::ump::sysex7_traits;
using midi2::ump::sysex8_traits;

enum class kind : std::uint8_t { in_1, start, cont, end, abort };

// gtest uses the operator<< functions only to print the values in a failing assertion, so they are excluded from the
// coverage.
// LCOV_EXCL_START
std::ostream& operator<<(std::ostream& os, kind const k) {
  using enum kind;
  switch (k) {
  case in_1: return os << "in_1";
  case start: return os << "start";
  case cont: return os << "continue";
  case end: return os << "end";
  case abort: return os << "abort";
  }
  return os;
}
// LCOV_EXCL_STOP

/// A record of a message that was sent by the writer.
struct sent {
  kind k;
  std::uint8_t group = 0;
  std::uint8_t stream_id = 0;
  std::vector<std::uint8_t> data;
  bool operator==(sent const&) const = default;
  // LCOV_EXCL_START
  friend std::ostream& operator<<(std::ostream& os, sent const& s) {
    os << '{' << s.k << " group=" << unsigned{s.group} << " stream_id=" << unsigned{s.stream_id} << " data=[";
    auto const* sep = "";
    for (auto const b : s.data) {
      os << sep << unsigned{b};
      sep = " ";
    }
    return os << "]}";
  }
  // LCOV_EXCL_STOP
};

/// A function object for sysex_writer which records each message that it is passed.
/// \tparam Traits  The System Exclusive traits type of the writer.
template <midi2::ump::sysex_traits Traits> class recorder {
public:
  explicit recorder(std::vector<sent>& out) noexcept : out_{&out} {}

  /// Records a message.
  /// \tparam Message  One of the four message types defined by Traits.
  /// \param message  The message to be recorded.
  template <typename Message> void operator()(Message const& message) const {
    sent s{.k = kind_of<Message>(),
           .group = static_cast<std::uint8_t>(message.group()),
           .data = {message.begin(), message.end()}};
    if constexpr (std::is_same_v<Traits, sysex8_traits>) {
      s.stream_id = static_cast<std::uint8_t>(message.stream_id());
      if (s.k == kind::end && message.number_of_bytes() == 0xFU) {
        s.k = kind::abort;
      }
    }
    out_->push_back(std::move(s));
  }

private:
  /// \tparam Message  One of the four message types defined by Traits.
  /// \returns The kind of the message type.
  template <typename Message> [[nodiscard]] static constexpr kind kind_of() noexcept {
    using enum kind;
    if constexpr (std::is_same_v<Message, typename Traits::in_1_type>) {
      return in_1;
    } else if constexpr (std::is_same_v<Message, typename Traits::start_type>) {
      return start;
    } else if constexpr (std::is_same_v<Message, typename Traits::continue_type>) {
      return cont;
    } else {
      static_assert(std::is_same_v<Message, typename Traits::end_type>);
      return end;
    }
  }

  std::vector<sent>* out_;
};

template <typename Traits> using writer_type = midi2::ump::sysex_writer<Traits, recorder<Traits>>;

static_assert(std::output_iterator<writer_type<sysex7_traits>::iterator, std::byte>);
static_assert(std::output_iterator<writer_type<sysex8_traits>::iterator, std::byte>);
static_assert(std::sentinel_for<midi2::ci::trivial_sentinel, writer_type<sysex7_traits>::iterator>);
static_assert(midi2::ump::sysex_traits<sysex7_traits>);
static_assert(midi2::ump::sysex_traits<sysex8_traits>);
static_assert(midi2::ump::sysex_function<recorder<sysex7_traits>, sysex7_traits>);
static_assert(midi2::ump::sysex_function<recorder<sysex8_traits>, sysex8_traits>);

/// True if the writer type has an abort() member function.
/// \tparam Writer  A sysex_writer type.
template <typename Writer> constexpr bool has_abort = requires(Writer& w) { w.abort(); };
static_assert(!has_abort<writer_type<sysex7_traits>>);
static_assert(has_abort<writer_type<sysex8_traits>>);

/// Returns the bytes 0, 1, 2, ..., count - 1.
std::vector<std::uint8_t> iota_bytes(std::size_t const count) {
  std::vector<std::uint8_t> result(count);
  std::ranges::generate(result, [v = std::uint8_t{0}]() mutable { return v++; });
  return result;
}

/// Writes \p bytes through the writer's iterator without flushing it.
/// \tparam Writer  A sysex_writer type.
/// \param writer  The writer.
/// \param bytes  The bytes to be written.
template <typename Writer> void write(Writer& writer, std::vector<std::uint8_t> const& bytes) {
  auto out = writer.out();
  for (auto const b : bytes) {
    *out++ = std::byte{b};
  }
}

/// Writes \p bytes through the writer's iterator then flushes it.
/// \tparam Writer  A sysex_writer type.
/// \param writer  The writer.
/// \param bytes  The bytes to be written.
template <typename Writer> void write_all(Writer& writer, std::vector<std::uint8_t> const& bytes) {
  write(writer, bytes);
  writer.flush();
}

/// Joins the data carried by a series of messages.
std::vector<std::uint8_t> joined(std::vector<sent> const& messages) {
  std::vector<std::uint8_t> result;
  for (auto const& m : messages) {
    result.insert(result.end(), m.data.begin(), m.data.end());
  }
  return result;
}

/// Returns the subrange [first, first + count) of the bytes 0, 1, 2, ...
std::vector<std::uint8_t> iota_range(std::size_t const first, std::size_t const count) {
  auto all = iota_bytes(first + count);
  return {all.begin() + static_cast<std::ptrdiff_t>(first), all.end()};
}

template <typename Traits> class UMPSysexWriter : public testing::Test {
protected:
  static constexpr auto capacity = Traits::capacity;
  std::vector<sent> messages_;
  writer_type<Traits> writer_{Traits{.group = 3}, recorder<Traits>{messages_}};
};

using traits_types = testing::Types<sysex7_traits, sysex8_traits>;
// NOLINTNEXTLINE
TYPED_TEST_SUITE(UMPSysexWriter, traits_types);

// NOLINTNEXTLINE
TYPED_TEST(UMPSysexWriter, Empty) {
  this->writer_.flush();
  EXPECT_THAT(this->messages_, IsEmpty());
}

// NOLINTNEXTLINE
TYPED_TEST(UMPSysexWriter, OneByte) {
  write_all(this->writer_, {0x7E});
  EXPECT_THAT(this->messages_, ElementsAre(sent{.k = kind::in_1, .group = 3, .data = {0x7E}}));
}

// NOLINTNEXTLINE
TYPED_TEST(UMPSysexWriter, FullBufferIsASingleMessage) {
  auto const capacity = this->capacity;
  write(this->writer_, iota_bytes(capacity));
  // A full buffer is not sent until it is known whether more bytes follow.
  EXPECT_THAT(this->messages_, IsEmpty());
  this->writer_.flush();
  EXPECT_THAT(this->messages_, ElementsAre(sent{.k = kind::in_1, .group = 3, .data = iota_bytes(capacity)}));
}

// NOLINTNEXTLINE
TYPED_TEST(UMPSysexWriter, OneMoreThanFull) {
  auto const capacity = this->capacity;
  write_all(this->writer_, iota_bytes(capacity + 1));
  EXPECT_THAT(this->messages_, ElementsAre(sent{.k = kind::start, .group = 3, .data = iota_bytes(capacity)},
                                           sent{.k = kind::end, .group = 3, .data = iota_range(capacity, 1)}));
}

// NOLINTNEXTLINE
TYPED_TEST(UMPSysexWriter, TwoFull) {
  auto const capacity = this->capacity;
  write_all(this->writer_, iota_bytes(capacity * 2));
  EXPECT_THAT(this->messages_, ElementsAre(sent{.k = kind::start, .group = 3, .data = iota_bytes(capacity)},
                                           sent{.k = kind::end, .group = 3, .data = iota_range(capacity, capacity)}));
}

// NOLINTNEXTLINE
TYPED_TEST(UMPSysexWriter, TwoFullPlusOne) {
  auto const capacity = this->capacity;
  write_all(this->writer_, iota_bytes(capacity * 2 + 1));
  EXPECT_THAT(this->messages_, ElementsAre(sent{.k = kind::start, .group = 3, .data = iota_bytes(capacity)},
                                           sent{.k = kind::cont, .group = 3, .data = iota_range(capacity, capacity)},
                                           sent{.k = kind::end, .group = 3, .data = iota_range(capacity * 2, 1)}));
}

// NOLINTNEXTLINE
TYPED_TEST(UMPSysexWriter, IncrementWithoutWriteDoesNothing) {
  auto out = this->writer_.out();
  auto copy = out;
  std::ranges::advance(copy, 100, midi2::ci::trivial_sentinel{});
  ++copy;
  copy++;
  *out = std::byte{1};
  this->writer_.flush();
  EXPECT_THAT(this->messages_, ElementsAre(sent{.k = kind::in_1, .group = 3, .data = {1}}));
}

// NOLINTNEXTLINE
TYPED_TEST(UMPSysexWriter, Reuse) {
  auto const capacity = this->capacity;
  write_all(this->writer_, iota_bytes(capacity + 2));
  write_all(this->writer_, {0x10, 0x11});
  EXPECT_THAT(this->messages_, ElementsAre(sent{.k = kind::start, .group = 3, .data = iota_bytes(capacity)},
                                           sent{.k = kind::end, .group = 3, .data = iota_range(capacity, 2)},
                                           sent{.k = kind::in_1, .group = 3, .data = {0x10, 0x11}}));
}

// NOLINTNEXTLINE
TYPED_TEST(UMPSysexWriter, ResetDiscardsBufferedBytes) {
  auto const capacity = this->capacity;
  write(this->writer_, iota_bytes(capacity + 3));
  this->writer_.reset();
  this->writer_.flush();
  write_all(this->writer_, {0x20});
  EXPECT_THAT(this->messages_, ElementsAre(sent{.k = kind::start, .group = 3, .data = iota_bytes(capacity)},
                                           sent{.k = kind::in_1, .group = 3, .data = {0x20}}));
}

// NOLINTNEXTLINE
TYPED_TEST(UMPSysexWriter, AllLengths) {
  auto const capacity = this->capacity;
  for (auto length = std::size_t{0}; length <= capacity * 5; ++length) {
    SCOPED_TRACE(length);
    std::vector<sent> messages;
    writer_type<TypeParam> writer{TypeParam{}, recorder<TypeParam>{messages}};
    auto const bytes = iota_bytes(length);
    write_all(writer, bytes);

    EXPECT_THAT(joined(messages), ElementsAreArray(bytes));
    auto const expected_count = (length + capacity - 1) / capacity;
    ASSERT_EQ(messages.size(), expected_count);
    for (auto index = std::size_t{0}; index < messages.size(); ++index) {
      auto const& m = messages[index];
      auto const last = index == messages.size() - 1;
      EXPECT_EQ(m.data.size(), last ? length - index * capacity : capacity);
      if (messages.size() == 1) {
        EXPECT_EQ(m.k, kind::in_1);
      } else if (index == 0) {
        EXPECT_EQ(m.k, kind::start);
      } else {
        EXPECT_EQ(m.k, last ? kind::end : kind::cont);
      }
    }
  }
}

TEST(UMPSysex8Writer, StreamIDAndEightBitData) {
  std::vector<sent> messages;
  midi2::ump::sysex_writer writer{sysex8_traits{.group = 15, .stream_id = 0xA5}, recorder<sysex8_traits>{messages}};
  std::vector<std::uint8_t> bytes(14);
  std::ranges::generate(bytes, [v = std::uint8_t{0xF0}]() mutable { return v++; });
  write_all(writer, bytes);
  EXPECT_THAT(
      messages,
      ElementsAre(sent{.k = kind::start, .group = 15, .stream_id = 0xA5, .data = {bytes.begin(), bytes.begin() + 13}},
                  sent{.k = kind::end, .group = 15, .stream_id = 0xA5, .data = {0xFD}}));
}

TEST(UMPSysex8Writer, AbortAfterStart) {
  std::vector<sent> messages;
  midi2::ump::sysex_writer writer{sysex8_traits{.group = 1, .stream_id = 2}, recorder<sysex8_traits>{messages}};
  write(writer, iota_bytes(20));
  writer.abort();
  write_all(writer, {0x30});
  EXPECT_THAT(messages, ElementsAre(sent{.k = kind::start, .group = 1, .stream_id = 2, .data = iota_bytes(13)},
                                    sent{.k = kind::abort, .group = 1, .stream_id = 2, .data = {}},
                                    sent{.k = kind::in_1, .group = 1, .stream_id = 2, .data = {0x30}}));
}

TEST(UMPSysex8Writer, AbortBeforeStartSendsNothing) {
  std::vector<sent> messages;
  midi2::ump::sysex_writer writer{sysex8_traits{}, recorder<sysex8_traits>{messages}};
  write(writer, iota_bytes(5));
  writer.abort();
  writer.flush();
  EXPECT_THAT(messages, IsEmpty());
}

/// Returns a MIDI-CI Discovery message and its header.
[[nodiscard]] auto discovery_message() {
  using namespace midi2::literals;
  constexpr auto hdr = midi2::ci::header{
      .device_id = 0x7F_b7, .version = 2_b7, .remote_muid = 0x01234567_b28, .local_muid = midi2::ci::broadcast_muid};
  constexpr auto discovery = midi2::ci::discovery{.manufacturer = {0x12_b7, 0x23_b7, 0x34_b7},
                                                  .family = 0x1779_b14,
                                                  .model = 0x2B5D_b14,
                                                  .version = {0x4E_b7, 0x3C_b7, 0x2A_b7, 0x18_b7},
                                                  .capability = 0x7F_b7,
                                                  .max_sysex_size = 256_b28,
                                                  .output_path_id = 0x71_b7};
  return std::pair{hdr, discovery};
}

/// Returns the bytes of a MIDI-CI Discovery message as written by create_message() to a vector.
std::vector<std::uint8_t> discovery_bytes() {
  auto const [hdr, discovery] = discovery_message();
  std::vector<std::byte> bytes;
  auto const success =
      midi2::ci::create_message(std::back_inserter(bytes), midi2::ci::trivial_sentinel{}, hdr, discovery).success;
  EXPECT_TRUE(success);
  std::vector<std::uint8_t> result;
  std::ranges::transform(bytes, std::back_inserter(result),
                         [](std::byte const b) { return std::to_integer<std::uint8_t>(b); });
  return result;
}

TEST(UMPSysex7Writer, CreateMessage) {
  auto const [hdr, discovery] = discovery_message();
  std::vector<sent> messages;
  midi2::ump::sysex_writer writer{sysex7_traits{.group = 5}, recorder<sysex7_traits>{messages}};
  ASSERT_TRUE(midi2::ci::create_message(writer.out(), midi2::ci::trivial_sentinel{}, hdr, discovery).success);
  writer.flush();

  EXPECT_THAT(joined(messages), ElementsAreArray(discovery_bytes()));
  ASSERT_GE(messages.size(), 2U);
  EXPECT_EQ(messages.front().k, kind::start);
  EXPECT_EQ(messages.back().k, kind::end);
  EXPECT_TRUE(std::ranges::all_of(messages, [](sent const& m) { return m.group == 5; }));
}

TEST(UMPSysex8Writer, CreateMessage) {
  auto const [hdr, discovery] = discovery_message();
  std::vector<sent> messages;
  midi2::ump::sysex_writer writer{sysex8_traits{.group = 5}, recorder<sysex8_traits>{messages}};
  // SysEx8 uses a 16-bit Manufacturer ID: Universal System Exclusive 0x7E becomes 0x00 0x7E.
  auto out = writer.out();
  *out++ = std::byte{0x00};
  ASSERT_TRUE(midi2::ci::create_message(out, midi2::ci::trivial_sentinel{}, hdr, discovery).success);
  writer.flush();

  auto expected = discovery_bytes();
  expected.insert(expected.begin(), 0x00);
  EXPECT_THAT(joined(messages), ElementsAreArray(expected));
  ASSERT_GE(messages.size(), 2U);
  EXPECT_EQ(messages.front().k, kind::start);
  EXPECT_EQ(messages.back().k, kind::end);
  EXPECT_TRUE(std::ranges::all_of(messages, [](sent const& m) { return m.group == 5 && m.stream_id == 0; }));
}

TEST(UMPSysex7Writer, Shorthand) {
  std::vector<sent> messages;
  midi2::ump::sysex7_writer writer{9, recorder<sysex7_traits>{messages}};
  static_assert(std::is_base_of_v<writer_type<sysex7_traits>, decltype(writer)>);
  write_all(writer, iota_bytes(7));
  EXPECT_THAT(messages, ElementsAre(sent{.k = kind::start, .group = 9, .data = iota_bytes(6)},
                                    sent{.k = kind::end, .group = 9, .data = {6}}));
}

TEST(UMPSysex8Writer, Shorthand) {
  std::vector<sent> messages;
  midi2::ump::sysex8_writer writer{9, recorder<sysex8_traits>{messages}};
  static_assert(std::is_base_of_v<writer_type<sysex8_traits>, decltype(writer)>);
  write_all(writer, {0x80});
  EXPECT_THAT(messages, ElementsAre(sent{.k = kind::in_1, .group = 9, .stream_id = 0, .data = {0x80}}));
}

TEST(UMPSysex8Writer, ShorthandWithStreamID) {
  std::vector<sent> messages;
  midi2::ump::sysex8_writer writer{9, 0x42, recorder<sysex8_traits>{messages}};
  write(writer, iota_bytes(14));
  writer.abort();
  EXPECT_THAT(messages, ElementsAre(sent{.k = kind::start, .group = 9, .stream_id = 0x42, .data = iota_bytes(13)},
                                    sent{.k = kind::abort, .group = 9, .stream_id = 0x42, .data = {}}));
}

TEST(UMPSysex7Writer, ShorthandWithGenericLambda) {
  auto count = std::size_t{0};
  midi2::ump::sysex7_writer writer{0, [&count](auto const& message) noexcept { count += message.size(); }};
  static_assert(noexcept(writer.flush()));
  write_all(writer, iota_bytes(20));
  EXPECT_EQ(count, 20U);
}

}  // end anonymous namespace
