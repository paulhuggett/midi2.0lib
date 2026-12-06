//===-- UMP to bytestream -----------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// DUT
#include "midi2/bytestream/ump_to_bytestream.hpp"

// Standard library
#include <array>
#include <cstdint>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

// Google test
#include <gmock/gmock.h>

namespace {

template <std::ranges::input_range Range>
std::vector<std::byte> convert(Range const& range, std::uint16_t group_bitmap = 0) {
  midi2::bytestream::to_bytestream ump2bs{group_bitmap};

  std::vector<std::byte> output;
  for (auto const ump : range) {
    ump2bs.push(ump);
    while (!ump2bs.empty()) {
      output.push_back(ump2bs.pop());
    }
  }
  return output;
}

using testing::ElementsAre;
using testing::ElementsAreArray;
using testing::IsEmpty;

using enum midi2::bytestream::status;

// NOLINTNEXTLINE
TEST(UMPToBytestream, NoteOff) {
  constexpr auto group = 0U;
  constexpr auto channel = 2U;
  constexpr auto note0 = 62;
  constexpr auto velocity0 = 0x7F;
  constexpr auto note1 = 74;
  constexpr auto velocity1 = 0x7F;

  std::vector<std::uint32_t> input;
  auto const push_back = [&input](auto const v) {
    input.push_back(std::uint32_t{v});
    return false;
  };
  midi2::ump::apply(midi2::ump::m1cvm::note_off{}.group(group).channel(channel).note(note0).velocity(velocity0),
                    push_back);
  midi2::ump::apply(midi2::ump::m1cvm::note_off{}.group(group).channel(channel).note(note1).velocity(velocity1),
                    push_back);

  constexpr std::array expected{
      midi2::to_byte(note_off) | std::byte{channel},
      std::byte{note0},
      std::byte{velocity0},
      std::byte{note1},
      std::byte{velocity1},
  };
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAreArray(expected));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, NoteOffFiltered) {
  constexpr auto group = 1U;
  constexpr auto channel = 2U;
  constexpr auto note0 = 62;
  constexpr auto velocity0 = 0x7F;
  constexpr auto note1 = 74;
  constexpr auto velocity1 = 0x7F;

  std::vector<std::uint32_t> input;
  auto const push_back = [&input](std::uint32_t const v) {
    input.push_back(v);
    return false;
  };

  // message should be filtered
  midi2::ump::apply(midi2::ump::m1cvm::note_off{}.group(group).channel(channel).note(note0).velocity(velocity0),
                    push_back);
  // message should not be filtered out
  midi2::ump::apply(midi2::ump::m1cvm::note_off{}.group(0).channel(channel).note(note1).velocity(velocity1), push_back);

  constexpr std::array expected{
      midi2::to_byte(note_off) | std::byte{channel},
      std::byte{note1},
      std::byte{velocity1},
  };
  auto const actual = convert(input, std::uint16_t{group});
  EXPECT_THAT(actual, ElementsAreArray(expected));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, NoteOn) {
  constexpr auto channel = 1;
  constexpr auto note0 = 62;
  constexpr auto velocity0 = 0x7F;
  constexpr auto note1 = 74;
  constexpr auto velocity1 = 0;

  std::vector<std::uint32_t> input;
  auto const push_back = [&input](std::uint32_t const v) {
    input.push_back(v);
    return false;
  };

  midi2::ump::apply(midi2::ump::m1cvm::note_on{}.channel(channel).note(note0).velocity(velocity0), push_back);
  midi2::ump::apply(midi2::ump::m1cvm::note_on{}.channel(channel).note(note1).velocity(velocity1), push_back);

  constexpr std::array expected{
      midi2::to_byte(note_on) | std::byte{channel},
      std::byte{note0},
      std::byte{velocity0},
      std::byte{note1},
      std::byte{velocity1},
  };
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAreArray(expected));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, ControlChange) {
  constexpr auto channel = 1U;
  constexpr auto controller = 17U;
  constexpr auto value = 0x71U;

  constexpr auto message =
      midi2::ump::m1cvm::control_change{}.group(1).channel(channel).controller(controller).value(value);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  constexpr std::array expected{
      midi2::to_byte(cc) | std::byte{channel},
      std::byte{controller},
      std::byte{value},
  };
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAreArray(expected));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, ControlChangeFilteredGroup) {
  constexpr auto group = 1U;
  constexpr auto message = midi2::ump::m1cvm::control_change{}.group(group).channel(1).controller(17).value(0x71);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  auto const actual = convert(input, std::uint16_t{group});
  EXPECT_THAT(actual, IsEmpty());
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, M1CVMChannelPressure) {
  constexpr auto group = 1U;
  constexpr auto channel = 3U;
  constexpr auto data = 0b0101010U;

  constexpr auto message = midi2::ump::m1cvm::channel_pressure{}.group(group).channel(channel).data(data);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(midi2::to_byte(channel_pressure) | std::byte{channel}, std::byte{data}));
  EXPECT_THAT(convert(input, std::uint16_t{group}), IsEmpty());
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, M1CVMPolyPressure) {
  constexpr auto group = 1U;
  constexpr auto channel = 3U;
  constexpr auto note = 0b0101010U;
  constexpr auto pressure = 0b0110011U;

  constexpr auto message =
      midi2::ump::m1cvm::poly_pressure{}.group(group).channel(channel).note(note).pressure(pressure);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  auto const actual = convert(input);
  EXPECT_THAT(actual,
              ElementsAre(midi2::to_byte(poly_pressure) | std::byte{channel}, std::byte{note}, std::byte{pressure}));
  EXPECT_THAT(convert(input, std::uint16_t{group}), IsEmpty());
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, M1CVMPitchBend) {
  constexpr auto group = 1U;
  constexpr auto channel = 2U;
  constexpr auto lsb = 0b00110011;
  constexpr auto msb = 0b01100110;

  constexpr auto message = midi2::ump::m1cvm::pitch_bend{}.group(group).channel(channel).lsb_data(lsb).msb_data(msb);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(midi2::to_byte(pitch_bend) | std::byte{channel}, std::byte{lsb}, std::byte{msb}));
  EXPECT_THAT(convert(input, std::uint16_t{group}), IsEmpty());
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, SystemTimeCode) {
  constexpr auto tc = 0b1010101;
  midi2::ump::system::midi_time_code message;
  message.time_code(tc);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(midi2::to_byte(timing_code), std::byte{tc}));
}
// NOLINTNEXTLINE
TEST(UMPToByteStream, SystemSongPositionPointer) {
  constexpr auto lsb = 0b01111000;
  constexpr auto msb = 0b00001111;
  constexpr auto message = midi2::ump::system::song_position_pointer{}.position_lsb(lsb).position_msb(msb);
  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  constexpr std::array expected{midi2::to_byte(spp), std::byte{lsb}, std::byte{msb}};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAreArray(expected));
}
// NOLINTNEXTLINE
TEST(UMPToByteStream, SystemSongSelect) {
  constexpr auto group = 1U;
  constexpr auto song = 0x64U;
  constexpr auto message = midi2::ump::system::song_select{}.group(group).song(song);
  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  constexpr std::array expected{midi2::to_byte(song_select), std::byte{song}};
  EXPECT_THAT(convert(input), ElementsAreArray(expected));
  EXPECT_THAT(convert(input, std::uint16_t{group}), IsEmpty());
}
// NOLINTNEXTLINE
TEST(UMPToByteStream, SystemSequenceStart) {
  constexpr auto group = 1U;
  midi2::ump::system::sequence_start message;
  message.group(group);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  constexpr std::array expected{midi2::to_byte(sequence_start)};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAreArray(expected));
  EXPECT_THAT(convert(input, std::uint16_t{group}), IsEmpty());
}
// NOLINTNEXTLINE
TEST(UMPToByteStream, SystemSequenceContinue) {
  constexpr auto group = 1U;
  constexpr auto message = midi2::ump::system::sequence_continue{}.group(group);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  constexpr std::array expected{midi2::to_byte(sequence_continue)};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAreArray(expected));
  EXPECT_THAT(convert(input, std::uint16_t{group}), IsEmpty());
}
// NOLINTNEXTLINE
TEST(UMPToByteStream, SystemSequenceStop) {
  constexpr auto group = 1U;
  constexpr auto message = midi2::ump::system::sequence_stop{}.group(group);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  constexpr std::array expected{midi2::to_byte(sequence_stop)};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAreArray(expected));
  EXPECT_THAT(convert(input, std::uint16_t{group}), IsEmpty());
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, SystemTuneRequest) {
  midi2::ump::system::tune_request message;
  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(midi2::to_byte(tune_request)));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, SystemTimingClock) {
  auto const [w0] = midi2::ump::system::timing_clock{};
  std::array const input{std::uint32_t{w0}};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(midi2::to_byte(timing_clock)));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, SystemActiveSensing) {
  constexpr auto group = 1U;
  constexpr auto message = midi2::ump::system::active_sensing{}.group(group);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(midi2::to_byte(active_sensing)));
  EXPECT_THAT(convert(input, std::uint16_t{group}), IsEmpty());
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, SystemReset) {
  constexpr auto group = 1U;
  constexpr auto message = midi2::ump::system::reset{}.group(group);

  static_assert(std::tuple_size_v<decltype(message)> == 1);
  std::array const input{std::uint32_t{get<0>(message)}};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(midi2::to_byte(system_reset)));
  EXPECT_THAT(convert(input, std::uint16_t{group}), IsEmpty());
}

// NOLINTNEXTLINE
TEST(UMPToBytestream, ProgramChangeTwoBytes) {
  constexpr std::array input{std::uint32_t{0x20C64000}};
  EXPECT_THAT(convert(input), ElementsAre(std::byte{0xC6}, std::byte{0x40}));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, SysexInOne) {
  constexpr auto message =
      midi2::ump::data64::sysex7_in_1{}.group(0).number_of_bytes(4).data0(0x7E).data1(0x7F).data2(0x07).data3(0x0D);
  std::array const input{std::uint32_t{get<0>(message)}, std::uint32_t{get<1>(message)}};
  EXPECT_THAT(convert(input), ElementsAre(std::byte{0xF0}, std::byte{0x7E}, std::byte{0x7F}, std::byte{0x07},
                                          std::byte{0x0D}, std::byte{0xF7}));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, Sysex) {
  constexpr std::array input{std::uint32_t{0x30167E7F}, std::uint32_t{0x0D70024B}, std::uint32_t{0x3026607A},
                             std::uint32_t{0x737F7F7F}, std::uint32_t{0x30267F7D}, std::uint32_t{0x00000000},
                             std::uint32_t{0x30260100}, std::uint32_t{0x00000300}, std::uint32_t{0x30360000},
                             std::uint32_t{0x10000000}};
  EXPECT_THAT(
      convert(input),
      ElementsAre(std::byte{0xF0}, std::byte{0x7E}, std::byte{0x7F}, std::byte{0x0D}, std::byte{0x70}, std::byte{0x02},
                  std::byte{0x4B}, std::byte{0x60}, std::byte{0x7A}, std::byte{0x73}, std::byte{0x7F}, std::byte{0x7F},
                  std::byte{0x7F}, std::byte{0x7F}, std::byte{0x7D}, std::byte{0x00}, std::byte{0x00}, std::byte{0x00},
                  std::byte{0x00}, std::byte{0x01}, std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x03},
                  std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x10}, std::byte{0x00}, std::byte{0x00},
                  std::byte{0x00}, std::byte{0xF7}));
}

/// Converts each of the given UMP messages to its constituent words and appends them to a vector.
template <typename... Messages> std::vector<std::uint32_t> words(Messages const&... messages) {
  std::vector<std::uint32_t> result;
  auto const push_back = [&result](auto const v) {
    result.push_back(std::uint32_t{v});
    return false;
  };
  (static_cast<void>(midi2::ump::apply(messages, push_back)), ...);
  return result;
}

// Running status applies only to channel messages. Every System Common message must carry its status byte, even if it
// is the same as that of the preceding message.
// NOLINTNEXTLINE
TEST(UMPToBytestream, RepeatedTimeCodeKeepsStatus) {
  constexpr auto tc0 = 0x23U;
  constexpr auto tc1 = 0x45U;
  auto const input =
      words(midi2::ump::system::midi_time_code{}.time_code(tc0), midi2::ump::system::midi_time_code{}.time_code(tc1));
  EXPECT_THAT(convert(input),
              ElementsAre(midi2::to_byte(timing_code), std::byte{tc0}, midi2::to_byte(timing_code), std::byte{tc1}));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, RepeatedSongPositionPointerKeepsStatus) {
  auto const input = words(midi2::ump::system::song_position_pointer{}.position_lsb(0x01).position_msb(0x02),
                           midi2::ump::system::song_position_pointer{}.position_lsb(0x03).position_msb(0x04));
  EXPECT_THAT(convert(input), ElementsAre(midi2::to_byte(spp), std::byte{0x01}, std::byte{0x02}, midi2::to_byte(spp),
                                          std::byte{0x03}, std::byte{0x04}));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, RepeatedSongSelectKeepsStatus) {
  auto const input = words(midi2::ump::system::song_select{}.song(0x10), midi2::ump::system::song_select{}.song(0x11));
  EXPECT_THAT(convert(input),
              ElementsAre(midi2::to_byte(song_select), std::byte{0x10}, midi2::to_byte(song_select), std::byte{0x11}));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, RepeatedTuneRequestKeepsStatus) {
  auto const input = words(midi2::ump::system::tune_request{}, midi2::ump::system::tune_request{});
  EXPECT_THAT(convert(input), ElementsAre(midi2::to_byte(tune_request), midi2::to_byte(tune_request)));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, RepeatedSysexInOneKeepsStatus) {
  auto const message = midi2::ump::data64::sysex7_in_1{}.number_of_bytes(1).data0(0x7D);
  auto const input = words(message, message);
  EXPECT_THAT(convert(input), ElementsAre(std::byte{0xF0}, std::byte{0x7D}, std::byte{0xF7}, std::byte{0xF0},
                                          std::byte{0x7D}, std::byte{0xF7}));
}
// A System Common message cancels running status, so the next channel message must carry its status byte.
// NOLINTNEXTLINE
TEST(UMPToBytestream, SystemCommonCancelsRunningStatus) {
  constexpr auto channel = 3U;
  auto const note = midi2::ump::m1cvm::note_on{}.channel(channel).note(60).velocity(100);
  auto const input = words(note, midi2::ump::system::tune_request{}, note);
  constexpr auto status = midi2::to_byte(note_on) | std::byte{channel};
  EXPECT_THAT(convert(input), ElementsAre(status, std::byte{60}, std::byte{100}, midi2::to_byte(tune_request), status,
                                          std::byte{60}, std::byte{100}));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, SysexCancelsRunningStatus) {
  constexpr auto channel = 3U;
  auto const note = midi2::ump::m1cvm::note_on{}.channel(channel).note(60).velocity(100);
  auto const input = words(note, midi2::ump::data64::sysex7_in_1{}.number_of_bytes(1).data0(0x7D), note);
  constexpr auto status = midi2::to_byte(note_on) | std::byte{channel};
  EXPECT_THAT(convert(input), ElementsAre(status, std::byte{60}, std::byte{100}, std::byte{0xF0}, std::byte{0x7D},
                                          std::byte{0xF7}, status, std::byte{60}, std::byte{100}));
}
// A System Real Time message does not affect running status.
// NOLINTNEXTLINE
TEST(UMPToBytestream, RealTimeKeepsRunningStatus) {
  constexpr auto channel = 3U;
  auto const input =
      words(midi2::ump::m1cvm::note_on{}.channel(channel).note(60).velocity(100), midi2::ump::system::timing_clock{},
            midi2::ump::m1cvm::note_on{}.channel(channel).note(62).velocity(101));
  EXPECT_THAT(convert(input), ElementsAre(midi2::to_byte(note_on) | std::byte{channel}, std::byte{60}, std::byte{100},
                                          midi2::to_byte(timing_clock), std::byte{62}, std::byte{101}));
}

// UMPs addressed to different groups may be interleaved (M2-104 section 2.1.2), but a MIDI 1.0 bytestream can carry
// only one System Exclusive message at a time. Once a SysEx7 message from one group has started, SysEx7 messages from
// other groups are discarded until it ends.
// NOLINTNEXTLINE
TEST(UMPToBytestream, SysexFromAnotherGroupIsDiscarded) {
  using namespace midi2::ump::data64;
  auto const input =
      words(sysex7_start{}.group(0).number_of_bytes(2).data0(0x01).data1(0x02),
            sysex7_start{}.group(1).number_of_bytes(2).data0(0x03).data1(0x04),
            sysex7_end{}.group(0).number_of_bytes(1).data0(0x05), sysex7_end{}.group(1).number_of_bytes(1).data0(0x06));
  EXPECT_THAT(convert(input),
              ElementsAre(std::byte{0xF0}, std::byte{0x01}, std::byte{0x02}, std::byte{0x05}, std::byte{0xF7}));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, SysexInOneFromAnotherGroupIsDiscarded) {
  using namespace midi2::ump::data64;
  auto const input = words(sysex7_start{}.group(0).number_of_bytes(2).data0(0x01).data1(0x02),
                           sysex7_in_1{}.group(1).number_of_bytes(1).data0(0x03),
                           sysex7_end{}.group(0).number_of_bytes(1).data0(0x05));
  EXPECT_THAT(convert(input),
              ElementsAre(std::byte{0xF0}, std::byte{0x01}, std::byte{0x02}, std::byte{0x05}, std::byte{0xF7}));
}
// Once the System Exclusive message in progress has ended, a message from another group can start.
// NOLINTNEXTLINE
TEST(UMPToBytestream, SysexFromAnotherGroupAfterEndIsPassed) {
  using namespace midi2::ump::data64;
  auto const input = words(
      sysex7_start{}.group(0).number_of_bytes(1).data0(0x01), sysex7_end{}.group(0).number_of_bytes(1).data0(0x02),
      sysex7_start{}.group(1).number_of_bytes(1).data0(0x03), sysex7_end{}.group(1).number_of_bytes(1).data0(0x04));
  EXPECT_THAT(convert(input), ElementsAre(std::byte{0xF0}, std::byte{0x01}, std::byte{0x02}, std::byte{0xF7},
                                          std::byte{0xF0}, std::byte{0x03}, std::byte{0x04}, std::byte{0xF7}));
}
// A channel message from another group ends the System Exclusive message in progress with 0xF7. The rest of that
// message is discarded.
// NOLINTNEXTLINE
TEST(UMPToBytestream, ChannelMessageFromAnotherGroupEndsSysex) {
  using namespace midi2::ump::data64;
  auto const input = words(sysex7_start{}.group(0).number_of_bytes(2).data0(0x01).data1(0x02),
                           midi2::ump::m1cvm::note_on{}.group(1).channel(0).note(60).velocity(100),
                           sysex7_continue{}.group(0).number_of_bytes(1).data0(0x04),
                           sysex7_end{}.group(0).number_of_bytes(1).data0(0x05));
  EXPECT_THAT(convert(input), ElementsAre(std::byte{0xF0}, std::byte{0x01}, std::byte{0x02}, std::byte{0xF7},
                                          midi2::to_byte(note_on), std::byte{60}, std::byte{100}));
}
// A new System Exclusive message from the same group also ends the one in progress with 0xF7 (MIDI 1.0 Detailed
// Specification 4.2.1: an EOX should always be sent at the end of a System Exclusive message).
// NOLINTNEXTLINE
TEST(UMPToBytestream, SysexStartEndsSysexInProgress) {
  using namespace midi2::ump::data64;
  auto const input = words(sysex7_start{}.group(0).number_of_bytes(2).data0(0x01).data1(0x02),
                           sysex7_start{}.group(0).number_of_bytes(2).data0(0x03).data1(0x04),
                           sysex7_end{}.group(0).number_of_bytes(1).data0(0x05));
  EXPECT_THAT(convert(input),
              ElementsAre(std::byte{0xF0}, std::byte{0x01}, std::byte{0x02}, std::byte{0xF7}, std::byte{0xF0},
                          std::byte{0x03}, std::byte{0x04}, std::byte{0x05}, std::byte{0xF7}));
}
// A "complete in one" packet with six data bytes that interrupts a System Exclusive message produces nine bytes from a
// single UMP.
// NOLINTNEXTLINE
TEST(UMPToBytestream, SysexInOneEndsSysexInProgress) {
  using namespace midi2::ump::data64;
  auto const in_1 =
      sysex7_in_1{}.group(0).number_of_bytes(6).data0(0x03).data1(0x04).data2(0x05).data3(0x06).data4(0x07).data5(0x08);
  auto const input = words(sysex7_start{}.group(0).number_of_bytes(2).data0(0x01).data1(0x02), in_1);
  EXPECT_THAT(convert(input), ElementsAre(std::byte{0xF0}, std::byte{0x01}, std::byte{0x02}, std::byte{0xF7},
                                          std::byte{0xF0}, std::byte{0x03}, std::byte{0x04}, std::byte{0x05},
                                          std::byte{0x06}, std::byte{0x07}, std::byte{0x08}, std::byte{0xF7}));
}
// A System Real Time message may appear inside a System Exclusive message, so it doesn't end it.
// NOLINTNEXTLINE
TEST(UMPToBytestream, RealTimeFromAnotherGroupDoesNotEndSysex) {
  using namespace midi2::ump::data64;
  auto const input =
      words(sysex7_start{}.group(0).number_of_bytes(2).data0(0x01).data1(0x02),
            midi2::ump::system::timing_clock{}.group(1), sysex7_end{}.group(0).number_of_bytes(1).data0(0x05));
  EXPECT_THAT(convert(input), ElementsAre(std::byte{0xF0}, std::byte{0x01}, std::byte{0x02},
                                          midi2::to_byte(timing_clock), std::byte{0x05}, std::byte{0xF7}));
}
// A message from a group that is filtered out doesn't reach the output, so it doesn't end the System Exclusive message.
// NOLINTNEXTLINE
TEST(UMPToBytestream, FilteredGroupDoesNotEndSysex) {
  using namespace midi2::ump::data64;
  auto const input = words(sysex7_start{}.group(0).number_of_bytes(2).data0(0x01).data1(0x02),
                           midi2::ump::m1cvm::note_on{}.group(1).channel(0).note(60).velocity(100),
                           sysex7_end{}.group(0).number_of_bytes(1).data0(0x05));
  EXPECT_THAT(convert(input, std::uint16_t{1U << 0}),
              ElementsAre(std::byte{0xF0}, std::byte{0x01}, std::byte{0x02}, std::byte{0x05}, std::byte{0xF7}));
}

/// Pops all of the bytes that are waiting in a translator's output.
std::vector<std::byte> drain(midi2::bytestream::to_bytestream& t) {
  std::vector<std::byte> output;
  while (!t.empty()) {
    output.push_back(t.pop());
  }
  return output;
}
/// Pushes each of the given words to a translator.
void push_all(midi2::bytestream::to_bytestream& t, std::vector<std::uint32_t> const& input) {
  for (auto const w : input) {
    t.push(w);
  }
}

static_assert(std::is_copy_constructible_v<midi2::bytestream::to_bytestream>);
static_assert(std::is_nothrow_move_constructible_v<midi2::bytestream::to_bytestream>);
static_assert(!std::is_copy_assignable_v<midi2::bytestream::to_bytestream>);
static_assert(!std::is_move_assignable_v<midi2::bytestream::to_bytestream>);

// A copy of a translator has its own output and state. Messages pushed to the copy must not appear in the output of the
// original (or vice versa).
// NOLINTNEXTLINE
TEST(UMPToBytestream, CopyConstructHasIndependentOutput) {
  constexpr auto channel = 3U;
  constexpr auto status = midi2::to_byte(note_on) | std::byte{channel};
  midi2::bytestream::to_bytestream original;
  push_all(original, words(midi2::ump::m1cvm::note_on{}.channel(channel).note(60).velocity(100)));

  midi2::bytestream::to_bytestream copy{original};  // NOLINT(performance-unnecessary-copy-initialization)
  EXPECT_FALSE(copy.empty());
  EXPECT_THAT(drain(copy), ElementsAre(status, std::byte{60}, std::byte{100}));
  EXPECT_THAT(drain(original), ElementsAre(status, std::byte{60}, std::byte{100}));

  // The copy has the original's running status.
  push_all(copy, words(midi2::ump::m1cvm::note_on{}.channel(channel).note(62).velocity(101)));
  EXPECT_TRUE(original.empty());
  EXPECT_THAT(drain(copy), ElementsAre(std::byte{62}, std::byte{101}));

  push_all(original, words(midi2::ump::system::tune_request{}));
  EXPECT_TRUE(copy.empty());
  EXPECT_THAT(drain(original), ElementsAre(midi2::to_byte(tune_request)));
}
// A copy made part way through a multi-word message completes that message independently of the original.
// NOLINTNEXTLINE
TEST(UMPToBytestream, CopyConstructMidMessage) {
  auto const input = words(midi2::ump::data64::sysex7_in_1{}.number_of_bytes(2).data0(0x7D).data1(0x01));
  ASSERT_EQ(input.size(), 2U);
  midi2::bytestream::to_bytestream original;
  original.push(input[0]);
  midi2::bytestream::to_bytestream copy{original};  // NOLINT(performance-unnecessary-copy-initialization)
  copy.push(input[1]);
  EXPECT_TRUE(original.empty());
  EXPECT_THAT(drain(copy), ElementsAre(std::byte{0xF0}, std::byte{0x7D}, std::byte{0x01}, std::byte{0xF7}));
  original.push(input[1]);
  EXPECT_THAT(drain(original), ElementsAre(std::byte{0xF0}, std::byte{0x7D}, std::byte{0x01}, std::byte{0xF7}));
}
// NOLINTNEXTLINE
TEST(UMPToBytestream, MoveConstruct) {
  midi2::bytestream::to_bytestream original;
  push_all(original, words(midi2::ump::system::tune_request{}));
  midi2::bytestream::to_bytestream moved{std::move(original)};
  EXPECT_THAT(drain(moved), ElementsAre(midi2::to_byte(tune_request)));
  push_all(moved, words(midi2::ump::system::tune_request{}));
  EXPECT_THAT(drain(moved), ElementsAre(midi2::to_byte(tune_request)));
}
// reset() discards a partly received multi-word message, so it can't corrupt the next input.
// NOLINTNEXTLINE
TEST(UMPToBytestream, ResetDiscardsPartialMessage) {
  midi2::bytestream::to_bytestream ump2bs;
  ump2bs.push(std::uint32_t{0x30167E7F});  // The first word of a two-word SysEx7 packet.
  ump2bs.reset();
  ump2bs.push(std::uint32_t{0x20903C40});  // A MIDI 1.0 Note On.
  EXPECT_THAT(drain(ump2bs), ElementsAre(midi2::to_byte(note_on), std::byte{0x3C}, std::byte{0x40}));
}
// reset() forgets the System Exclusive message in progress, so a message from another group can then start.
// NOLINTNEXTLINE
TEST(UMPToBytestream, ResetForgetsSysexInProgress) {
  using namespace midi2::ump::data64;
  midi2::bytestream::to_bytestream ump2bs;
  push_all(ump2bs, words(sysex7_start{}.group(0).number_of_bytes(1).data0(0x01)));
  ump2bs.reset();
  push_all(ump2bs, words(sysex7_start{}.group(1).number_of_bytes(1).data0(0x03),
                         sysex7_end{}.group(1).number_of_bytes(1).data0(0x04)));
  EXPECT_THAT(drain(ump2bs), ElementsAre(std::byte{0xF0}, std::byte{0x03}, std::byte{0x04}, std::byte{0xF7}));
}
static_assert(std::is_nothrow_default_constructible_v<midi2::bytestream::to_bytestream>);
static_assert(std::is_nothrow_constructible_v<midi2::bytestream::to_bytestream, std::uint16_t>);
// The constructor that takes a group bitmap passes only the messages of those groups.
// NOLINTNEXTLINE
TEST(UMPToBytestream, ConstructorSetsGroupFilter) {
  midi2::bytestream::to_bytestream ump2bs{std::uint16_t{1U << 1}};
  ump2bs.push(std::uint32_t{0x20903C40});  // A MIDI 1.0 Note On in group 0.
  ump2bs.push(std::uint32_t{0x21903C41});  // A MIDI 1.0 Note On in group 1.
  EXPECT_THAT(drain(ump2bs), ElementsAre(midi2::to_byte(note_on), std::byte{0x3C}, std::byte{0x41}));
}
// A group bitmap of 0 passes the messages of every group.
// NOLINTNEXTLINE
TEST(UMPToBytestream, ConstructorZeroSelectsEveryGroup) {
  midi2::bytestream::to_bytestream ump2bs{std::uint16_t{0}};
  ump2bs.push(std::uint32_t{0x2F903C40});  // A MIDI 1.0 Note On in group 15.
  EXPECT_THAT(drain(ump2bs), ElementsAre(midi2::to_byte(note_on), std::byte{0x3C}, std::byte{0x40}));
}
// reset() keeps the group filter.
// NOLINTNEXTLINE
TEST(UMPToBytestream, ResetKeepsGroupFilter) {
  midi2::bytestream::to_bytestream ump2bs;
  ump2bs.set_group_filter(std::uint16_t{1U << 1});
  ump2bs.reset();
  ump2bs.push(std::uint32_t{0x20903C40});  // A MIDI 1.0 Note On in group 0.
  ump2bs.push(std::uint32_t{0x21903C41});  // A MIDI 1.0 Note On in group 1.
  EXPECT_THAT(drain(ump2bs), ElementsAre(midi2::to_byte(note_on), std::byte{0x3C}, std::byte{0x41}));
}
// set_group_filter() resets the translator, so it forgets the running status.
// NOLINTNEXTLINE
TEST(UMPToBytestream, SetGroupFilterResets) {
  midi2::bytestream::to_bytestream ump2bs;
  ump2bs.push(std::uint32_t{0x21903C40});  // A MIDI 1.0 Note On in group 1.
  EXPECT_THAT(drain(ump2bs), ElementsAre(midi2::to_byte(note_on), std::byte{0x3C}, std::byte{0x40}));
  ump2bs.set_group_filter(std::uint16_t{1U << 1});
  ump2bs.push(std::uint32_t{0x21903C40});
  EXPECT_THAT(drain(ump2bs), ElementsAre(midi2::to_byte(note_on), std::byte{0x3C}, std::byte{0x40}));
}
// get_group_filter() returns the bitmap. Every group is 0xFFFF.
// NOLINTNEXTLINE
TEST(UMPToBytestream, GetGroupFilter) {
  midi2::bytestream::to_bytestream ump2bs;
  EXPECT_EQ(ump2bs.get_group_filter(), 0xFFFFU);
  ump2bs.set_group_filter(std::uint16_t{0b0110});
  EXPECT_EQ(ump2bs.get_group_filter(), 0b0110U);
  ump2bs.set_group_filter(std::uint16_t{0});
  EXPECT_EQ(ump2bs.get_group_filter(), 0xFFFFU);
  midi2::bytestream::to_bytestream const ump2bs2{std::uint16_t{0b1000}};
  EXPECT_EQ(ump2bs2.get_group_filter(), 0b1000U);
}

}  // end anonymous namespace
