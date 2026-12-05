//===-- UMP Dispatcher --------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// DUT
#include "midi2/dispatcher.hpp"
#include "midi2/ump/ump_dispatcher.hpp"

// MIDI2 library
#include "midi2/ump/ump_types.hpp"

// Standard library
#include <algorithm>
#include <bit>
#include <functional>
#include <memory>
#include <numeric>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

// google mock/test/fuzz
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#if defined(MIDI2_FUZZTEST) && MIDI2_FUZZTEST
#include <fuzztest/fuzztest.h>
#endif

namespace {

using testing::ElementsAre;
using testing::ElementsAreArray;
using testing::InSequence;
using testing::StrictMock;

using fake_message = midi2::ump::utility::noop::word0;

TEST(UMPMessageSize, AllMessageTypes) {
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::utility), 1U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::system), 1U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::m1cvm), 1U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::data64), 2U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::m2cvm), 2U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::data128), 4U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::reserved32_06), 1U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::reserved32_07), 1U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::reserved64_08), 2U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::reserved64_09), 2U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::reserved64_0a), 2U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::reserved96_0b), 3U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::reserved96_0c), 3U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::flex_data), 4U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::reserved128_0e), 4U);
  EXPECT_EQ(ump_message_size(midi2::ump::message_type::stream), 4U);
}

TEST(UMPApply, AlwaysTrue) {
  std::vector<std::uint32_t> values;
  midi2::ump::apply(std::tuple{fake_message{1}, fake_message{2}}, [&values](std::uint32_t const v) {
    values.push_back(v);
    return false;
  });
  EXPECT_THAT(values, ElementsAre(1U, 2U));
}

TEST(UMPApply, ErrorCodeAlwaysSuccess) {
  std::vector<std::uint32_t> values;
  midi2::ump::apply(std::tuple{fake_message{1}, fake_message{2}}, [&values](std::uint32_t const v) {
    values.push_back(v);
    return std::error_code{};
  });
  EXPECT_THAT(values, ElementsAre(1U, 2U));
}

TEST(UMPApply, ErrorCodeFails) {
  std::vector<std::uint32_t> values;
  auto const result = midi2::ump::apply(std::tuple{fake_message{1}, fake_message{2}}, [&values](std::uint32_t const v) {
    values.push_back(v);
    return std::make_error_code(std::errc::io_error);
  });
  EXPECT_EQ(result, std::make_error_code(std::errc::io_error));
  EXPECT_THAT(values, ElementsAre(1))
      << "Expected a single element because the lambda returned an error to stop processing";
}

using context_type = int;

class UtilityMocks : public midi2::ump::dispatcher_backend::utility_pure<context_type> {
public:
  MOCK_METHOD(void, noop, (context_type&), (override));
  MOCK_METHOD(void, jr_clock, (context_type&, midi2::ump::utility::jr_clock const&), (override));
  MOCK_METHOD(void, jr_timestamp, (context_type&, midi2::ump::utility::jr_timestamp const&), (override));
  MOCK_METHOD(void, delta_clockstamp_tpqn, (context_type&, midi2::ump::utility::delta_clockstamp_tpqn const&),
              (override));
  MOCK_METHOD(void, delta_clockstamp, (context_type&, midi2::ump::utility::delta_clockstamp const&), (override));

  MOCK_METHOD(void, unknown, (context_type&, std::span<std::uint32_t>), (override));
};
class SystemMocks : public midi2::ump::dispatcher_backend::system_pure<context_type> {
public:
  MOCK_METHOD(void, midi_time_code, (context_type&, midi2::ump::system::midi_time_code const&), (override));
  MOCK_METHOD(void, song_position_pointer, (context_type&, midi2::ump::system::song_position_pointer const&),
              (override));
  MOCK_METHOD(void, song_select, (context_type&, midi2::ump::system::song_select const&), (override));
  MOCK_METHOD(void, tune_request, (context_type&, midi2::ump::system::tune_request const&), (override));
  MOCK_METHOD(void, timing_clock, (context_type&, midi2::ump::system::timing_clock const&), (override));
  MOCK_METHOD(void, seq_start, (context_type&, midi2::ump::system::sequence_start const&), (override));
  MOCK_METHOD(void, seq_continue, (context_type&, midi2::ump::system::sequence_continue const&), (override));
  MOCK_METHOD(void, seq_stop, (context_type&, midi2::ump::system::sequence_stop const&), (override));
  MOCK_METHOD(void, active_sensing, (context_type&, midi2::ump::system::active_sensing const&), (override));
  MOCK_METHOD(void, reset, (context_type&, midi2::ump::system::reset const&), (override));
};
class M1CVMMocks : public midi2::ump::dispatcher_backend::m1cvm_pure<context_type> {
public:
  MOCK_METHOD(void, note_off, (context_type&, midi2::ump::m1cvm::note_off const&), (override));
  MOCK_METHOD(void, note_on, (context_type&, midi2::ump::m1cvm::note_on const&), (override));
  MOCK_METHOD(void, poly_pressure, (context_type&, midi2::ump::m1cvm::poly_pressure const&), (override));
  MOCK_METHOD(void, control_change, (context_type&, midi2::ump::m1cvm::control_change const&), (override));
  MOCK_METHOD(void, program_change, (context_type&, midi2::ump::m1cvm::program_change const&), (override));
  MOCK_METHOD(void, channel_pressure, (context_type&, midi2::ump::m1cvm::channel_pressure const&), (override));
  MOCK_METHOD(void, pitch_bend, (context_type&, midi2::ump::m1cvm::pitch_bend const&), (override));
};
class Data64Mocks : public midi2::ump::dispatcher_backend::data64_pure<context_type> {
public:
  MOCK_METHOD(void, sysex7_in_1, (context_type&, midi2::ump::data64::sysex7_in_1 const&), (override));
  MOCK_METHOD(void, sysex7_start, (context_type&, midi2::ump::data64::sysex7_start const&), (override));
  MOCK_METHOD(void, sysex7_continue, (context_type&, midi2::ump::data64::sysex7_continue const&), (override));
  MOCK_METHOD(void, sysex7_end, (context_type&, midi2::ump::data64::sysex7_end const&), (override));
};
class M2CVMMocks : public midi2::ump::dispatcher_backend::m2cvm_pure<context_type> {
public:
  MOCK_METHOD(void, note_off, (context_type&, midi2::ump::m2cvm::note_off const&), (override));
  MOCK_METHOD(void, note_on, (context_type&, midi2::ump::m2cvm::note_on const&), (override));
  MOCK_METHOD(void, poly_pressure, (context_type&, midi2::ump::m2cvm::poly_pressure const&), (override));
  MOCK_METHOD(void, program_change, (context_type&, midi2::ump::m2cvm::program_change const&), (override));
  MOCK_METHOD(void, channel_pressure, (context_type&, midi2::ump::m2cvm::channel_pressure const&), (override));

  MOCK_METHOD(void, rpn_per_note_controller, (context_type&, midi2::ump::m2cvm::rpn_per_note_controller const&),
              (override));
  MOCK_METHOD(void, nrpn_per_note_controller, (context_type&, midi2::ump::m2cvm::nrpn_per_note_controller const&),
              (override));
  MOCK_METHOD(void, rpn_controller, (context_type&, midi2::ump::m2cvm::rpn_controller const&), (override));
  MOCK_METHOD(void, nrpn_controller, (context_type&, midi2::ump::m2cvm::nrpn_controller const&), (override));
  MOCK_METHOD(void, rpn_relative_controller, (context_type&, midi2::ump::m2cvm::rpn_relative_controller const&),
              (override));
  MOCK_METHOD(void, nrpn_relative_controller, (context_type&, midi2::ump::m2cvm::nrpn_relative_controller const&),
              (override));

  MOCK_METHOD(void, per_note_management, (context_type&, midi2::ump::m2cvm::per_note_management const&), (override));
  MOCK_METHOD(void, control_change, (context_type&, midi2::ump::m2cvm::control_change const&), (override));
  MOCK_METHOD(void, pitch_bend, (context_type&, midi2::ump::m2cvm::pitch_bend const&), (override));
  MOCK_METHOD(void, per_note_pitch_bend, (context_type&, midi2::ump::m2cvm::per_note_pitch_bend const&), (override));
};
class Data128Mocks : public midi2::ump::dispatcher_backend::data128_pure<context_type> {
public:
  MOCK_METHOD(void, sysex8_in_1, (context_type&, midi2::ump::data128::sysex8_in_1 const&), (override));
  MOCK_METHOD(void, sysex8_start, (context_type&, midi2::ump::data128::sysex8_start const&), (override));
  MOCK_METHOD(void, sysex8_continue, (context_type&, midi2::ump::data128::sysex8_continue const&), (override));
  MOCK_METHOD(void, sysex8_end, (context_type&, midi2::ump::data128::sysex8_end const&), (override));
  MOCK_METHOD(void, mds_header, (context_type&, midi2::ump::data128::mds_header const&), (override));
  MOCK_METHOD(void, mds_payload, (context_type&, midi2::ump::data128::mds_payload const&), (override));
};
class UMPStreamMocks : public midi2::ump::dispatcher_backend::stream_pure<context_type> {
public:
  MOCK_METHOD(void, endpoint_discovery, (context_type&, midi2::ump::stream::endpoint_discovery const&), (override));
  MOCK_METHOD(void, endpoint_info_notification, (context_type&, midi2::ump::stream::endpoint_info_notification const&),
              (override));
  MOCK_METHOD(void, device_identity_notification,
              (context_type&, midi2::ump::stream::device_identity_notification const&), (override));
  MOCK_METHOD(void, endpoint_name_notification, (context_type&, midi2::ump::stream::endpoint_name_notification const&),
              (override));
  MOCK_METHOD(void, product_instance_id_notification,
              (context_type&, midi2::ump::stream::product_instance_id_notification const&), (override));

  MOCK_METHOD(void, jr_configuration_request, (context_type&, midi2::ump::stream::jr_configuration_request const&),
              (override));
  MOCK_METHOD(void, jr_configuration_notification,
              (context_type&, midi2::ump::stream::jr_configuration_notification const&), (override));

  MOCK_METHOD(void, function_block_discovery, (context_type&, midi2::ump::stream::function_block_discovery const&),
              (override));
  MOCK_METHOD(void, function_block_info_notification,
              (context_type&, midi2::ump::stream::function_block_info_notification const&), (override));
  MOCK_METHOD(void, function_block_name_notification,
              (context_type&, midi2::ump::stream::function_block_name_notification const&), (override));

  MOCK_METHOD(void, start_of_clip, (context_type&, midi2::ump::stream::start_of_clip const&), (override));
  MOCK_METHOD(void, end_of_clip, (context_type&, midi2::ump::stream::end_of_clip const&), (override));
};
class FlexDataMocks : public midi2::ump::dispatcher_backend::flex_data_pure<context_type> {
public:
  MOCK_METHOD(void, set_tempo, (context_type&, midi2::ump::flex_data::set_tempo const&), (override));
  MOCK_METHOD(void, set_time_signature, (context_type&, midi2::ump::flex_data::set_time_signature const&), (override));
  MOCK_METHOD(void, set_metronome, (context_type&, midi2::ump::flex_data::set_metronome const&), (override));
  MOCK_METHOD(void, set_key_signature, (context_type&, midi2::ump::flex_data::set_key_signature const&), (override));
  MOCK_METHOD(void, set_chord_name, (context_type&, midi2::ump::flex_data::set_chord_name const&), (override));
  MOCK_METHOD(void, text, (context_type&, midi2::ump::flex_data::text_common const&), (override));
};

}  // end anonymous namespace

namespace {

class UMPDispatcher : public testing::Test {
public:
  UMPDispatcher() : dispatcher_{std::ref(config_)} {}

  void apply(auto const& message) {
    midi2::ump::apply(message, [this](std::uint32_t const v) {
      dispatcher_.dispatch(v);
      return false;
    });
  }
  /// Dispatches \p message and expects that its words are passed to the utility.unknown() handler.
  /// \tparam Message  The type of the message.
  /// \param message  The message to be dispatched.
  template <typename Message> void expect_unknown(Message const& message) {
    std::vector<std::uint32_t> words;
    midi2::ump::apply(message, [&words](std::uint32_t const v) {
      words.push_back(v);
      return false;
    });
    EXPECT_CALL(config_.utility, unknown(config_.context, ElementsAreArray(words)));
    this->apply(message);
  }

  struct mocked_config {
    context_type context = 42;
    StrictMock<UtilityMocks> utility;
    StrictMock<SystemMocks> system;
    StrictMock<M1CVMMocks> m1cvm;
    StrictMock<Data64Mocks> data64;
    StrictMock<M2CVMMocks> m2cvm;
    StrictMock<Data128Mocks> data128;
    StrictMock<UMPStreamMocks> stream;
    StrictMock<FlexDataMocks> flex;
  };
  mocked_config config_;
  midi2::ump::ump_dispatcher<std::reference_wrapper<mocked_config>> dispatcher_;
  static_assert(midi2::dispatcher<std::reference_wrapper<mocked_config>, std::uint32_t, decltype(dispatcher_)>);
};

//*       _   _ _ _ _         *
//*  _  _| |_(_) (_) |_ _  _  *
//* | || |  _| | | |  _| || | *
//*  \_,_|\__|_|_|_|\__|\_, | *
//*                     |__/  *
class UMPDispatcherUtility : public UMPDispatcher {};

// NOLINTNEXTLINE
TEST_F(UMPDispatcherUtility, Noop) {
  EXPECT_CALL(config_.utility, noop(config_.context)).Times(1);
  this->apply(midi2::ump::utility::noop{});
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherUtility, JRClock) {
  constexpr auto message = midi2::ump::utility::jr_clock{}.sender_clock_time(0b1010101010101010);
  EXPECT_CALL(config_.utility, jr_clock(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherUtility, JRTimestamp) {
  midi2::ump::utility::jr_timestamp message{};
  message.timestamp((1U << 16) - 1U);
  EXPECT_CALL(config_.utility, jr_timestamp(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherUtility, DeltaClockstampTqpn) {
  midi2::ump::utility::delta_clockstamp_tpqn message;
  message.ticks_pqn(0b1010101010101010);
  EXPECT_CALL(config_.utility, delta_clockstamp_tpqn(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherUtility, DeltaClockstampTqpnZeroIsUnknown) {
  // 0 ticks per quarter note is reserved (M2-104 section 7.2.3.1).
  this->expect_unknown(midi2::ump::utility::delta_clockstamp_tpqn{}.ticks_pqn(0));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherUtility, DeltaClockstamp) {
  midi2::ump::utility::delta_clockstamp message{};
  message.num_ticks((1U << decltype(message)::word0::num_ticks::bits()) - 1U);
  EXPECT_CALL(config_.utility, delta_clockstamp(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherUtility, BadMessage) {
  constexpr std::uint32_t message =
      (std::to_underlying(midi2::ump::message_type::utility) << 28) | (std::uint32_t{0xF} << 20);
  EXPECT_CALL(config_.utility, unknown(config_.context, ElementsAre(message)));
  dispatcher_.dispatch(message);
}

//*  ___         _              *
//* / __|_  _ __| |_ ___ _ __   *
//* \__ \ || (_-<  _/ -_) '  \  *
//* |___/\_, /__/\__\___|_|_|_| *
//*      |__/                   *
class UMPDispatcherSystem : public UMPDispatcher {};
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, MIDITimeCode) {
  constexpr auto message = midi2::ump::system::midi_time_code{}.group(0).time_code(0b1010101);
  EXPECT_CALL(config_.system, midi_time_code(config_.context, message));
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, SongPositionPointer) {
  constexpr auto message =
      midi2::ump::system::song_position_pointer{}.group(0).position_lsb(0b1010101).position_msb(0b1111111);
  EXPECT_CALL(config_.system, song_position_pointer(config_.context, message));
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, SongSelect) {
  constexpr auto message = midi2::ump::system::song_select{}.group(3).song(0b1010101);
  EXPECT_CALL(config_.system, song_select(config_.context, message));
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, TuneRequest) {
  constexpr auto message = midi2::ump::system::tune_request{}.group(1);
  EXPECT_CALL(config_.system, tune_request(config_.context, message));
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, TimingClock) {
  midi2::ump::system::timing_clock message;
  message.group(0);
  EXPECT_CALL(config_.system, timing_clock(config_.context, message));
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, Start) {
  midi2::ump::system::sequence_start message;
  message.group(0);
  EXPECT_CALL(config_.system, seq_start(config_.context, message));
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, Continue) {
  midi2::ump::system::sequence_continue message;
  message.group(0);
  EXPECT_CALL(config_.system, seq_continue(config_.context, message));
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, Stop) {
  midi2::ump::system::sequence_stop message;
  message.group(0);
  EXPECT_CALL(config_.system, seq_stop(config_.context, message));
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, ActiveSensing) {
  midi2::ump::system::active_sensing message;
  message.group(0);
  EXPECT_CALL(config_.system, active_sensing(config_.context, message));
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, Reset) {
  midi2::ump::system::reset message;
  message.group(0);
  EXPECT_CALL(config_.system, reset(config_.context, message));
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherSystem, BadStatus) {
  constexpr std::uint32_t message =
      (std::uint32_t{std::to_underlying(midi2::ump::message_type::system)} << 28) | (std::uint32_t{0xF} << 20);
  EXPECT_CALL(config_.utility, unknown(config_.context, ElementsAre(message)));
  dispatcher_.dispatch(message);
}

//*        _    _ _   _   __   *
//*  _ __ (_)__| (_) / | /  \  *
//* | '  \| / _` | | | || () | *
//* |_|_|_|_\__,_|_| |_(_)__/  *
//*                            *
class UMPDispatcherMIDI1 : public UMPDispatcher {};
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI1, NoteOn) {
  constexpr auto message = midi2::ump::m1cvm::note_on{}.group(0).channel(3).note(60).velocity(0x43);
  EXPECT_CALL(config_.m1cvm, note_on(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI1, NoteOff) {
  constexpr auto message = midi2::ump::m1cvm::note_off{}.group(0).channel(3).note(60).velocity(0x43);
  EXPECT_CALL(config_.m1cvm, note_off(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI1, PolyPressure) {
  constexpr auto message = midi2::ump::m1cvm::poly_pressure{}.group(0).channel(3).note(60).pressure(0x43);
  EXPECT_CALL(config_.m1cvm, poly_pressure(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI1, ControlChange) {
  constexpr auto message = midi2::ump::m1cvm::control_change{}.group(0).channel(3).controller(60).value(127);
  EXPECT_CALL(config_.m1cvm, control_change(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI1, ChannelPressure) {
  constexpr auto message = midi2::ump::m1cvm::channel_pressure{}.group(0).channel(3).data(0b01010101);
  EXPECT_CALL(config_.m1cvm, channel_pressure(config_.context, message)).Times(1);
  this->apply(message);
}

//*     _      _           __ _ _   *
//*  __| |__ _| |_ __ _   / /| | |  *
//* / _` / _` |  _/ _` | / _ \_  _| *
//* \__,_\__,_|\__\__,_| \___/ |_|  *
//*                                 *
// NOLINTNEXTLINE
TEST_F(UMPDispatcher, Data64SysExIn1) {
  constexpr auto message =
      midi2::ump::data64::sysex7_in_1{}.group(0).number_of_bytes(4).data0(2).data1(3).data2(5).data3(7);
  EXPECT_CALL(config_.data64, sysex7_in_1(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcher, Data64SysExTooManyBytesIsUnknown) {
  // A SysEx7 UMP holds at most 6 bytes (M2-104 section 7.7).
  this->expect_unknown(midi2::ump::data64::sysex7_in_1{}.number_of_bytes(7));
  this->expect_unknown(midi2::ump::data64::sysex7_end{}.number_of_bytes(15));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcher, Data64Sysex8StartAndEnd) {
  constexpr auto group = std::uint8_t{1};
  constexpr auto m0 = midi2::ump::data64::sysex7_start{}
                          .group(group)
                          .number_of_bytes(6)
                          .data0(2)
                          .data1(3)
                          .data2(5)
                          .data3(7)
                          .data4(11)
                          .data5(13);
  constexpr auto m1 = midi2::ump::data64::sysex7_continue{}
                          .group(group)
                          .number_of_bytes(6)
                          .data0(17)
                          .data1(19)
                          .data2(23)
                          .data3(29)
                          .data4(31)
                          .data5(37);
  constexpr auto m2 =
      midi2::ump::data64::sysex7_end{}.group(group).number_of_bytes(4).data0(41).data1(43).data2(47).data3(53);
  {
    InSequence _;
    EXPECT_CALL(config_.data64, sysex7_start(config_.context, m0)).Times(1);
    EXPECT_CALL(config_.data64, sysex7_continue(config_.context, m1)).Times(1);
    EXPECT_CALL(config_.data64, sysex7_end(config_.context, m2)).Times(1);
  }
  this->apply(m0);
  this->apply(m1);
  this->apply(m2);
}

//*        _    _ _   ___                 *
//*  _ __ (_)__| (_) |_  )  ____ ___ __   *
//* | '  \| / _` | |  / /  / _\ V / '  \  *
//* |_|_|_|_\__,_|_| /___| \__|\_/|_|_|_| *
//*                                       *
class UMPDispatcherMIDI2CVM : public UMPDispatcher {};

// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI2CVM, NoteOn) {
  midi2::ump::m2cvm::note_on message;
  message.group(0).channel(3).note(60).velocity(0x432);
  EXPECT_CALL(config_.m2cvm, note_on(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI2CVM, NoteOff) {
  midi2::ump::m2cvm::note_off message;
  message.group(0).channel(3).note(60).attribute_type(0).velocity(0x432).attribute(0);
  EXPECT_CALL(config_.m2cvm, note_off(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI2CVM, ProgramChange) {
  constexpr auto message = midi2::ump::m2cvm::program_change{}
                               .group(0)
                               .channel(3)
                               .option_flags(0)
                               .bank_valid(true)
                               .program(0b1010101)
                               .bank_msb(0b01010101)
                               .bank_lsb(0b00101010);
  EXPECT_CALL(config_.m2cvm, program_change(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI2CVM, ControlChange) {
  constexpr auto message = midi2::ump::m2cvm::control_change{}.group(0).channel(3).controller(2).value(0xF0F0E1E1);
  EXPECT_CALL(config_.m2cvm, control_change(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI2CVM, ChannelPressure) {
  constexpr auto message = midi2::ump::m2cvm::channel_pressure{}.group(0).channel(3).value(0xF0F0E1E1);
  EXPECT_CALL(config_.m2cvm, channel_pressure(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI2CVM, RPNPerNoteController) {
  constexpr auto message =
      midi2::ump::m2cvm::rpn_per_note_controller{}.group(0).channel(3).note(60).index(1).value(0xF0F0E1E1);
  EXPECT_CALL(config_.m2cvm, rpn_per_note_controller(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI2CVM, NRPNPerNoteController) {
  constexpr auto message =
      midi2::ump::m2cvm::nrpn_per_note_controller{}.group(0).channel(3).note(60).index(1).value(0xF0F0E1E1);
  EXPECT_CALL(config_.m2cvm, nrpn_per_note_controller(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI2CVM, RPNController) {
  constexpr auto message = midi2::ump::m2cvm::rpn_controller{}.group(0).channel(3).bank(23).index(31).value(0xF0F0E1E1);
  EXPECT_CALL(config_.m2cvm, rpn_controller(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI2CVM, NRPNController) {
  constexpr auto message =
      midi2::ump::m2cvm::nrpn_controller{}.group(0).channel(3).bank(23).index(31).value(0xF0F0E1E1);
  EXPECT_CALL(config_.m2cvm, nrpn_controller(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherMIDI2CVM, BadStatus) {
  // Status 0x7 is not assigned to a MIDI 2.0 Channel Voice message.
  constexpr std::uint32_t word0 =
      (std::uint32_t{std::to_underlying(midi2::ump::message_type::m2cvm)} << 28) | (std::uint32_t{0x7} << 20);
  constexpr std::uint32_t word1 = 0x12345678;
  EXPECT_CALL(config_.utility, unknown(config_.context, ElementsAre(word0, word1)));
  dispatcher_.dispatch(word0);
  dispatcher_.dispatch(word1);
}

//*     _      _          _ ___ ___  *
//*  __| |__ _| |_ __ _  / |_  | _ ) *
//* / _` / _` |  _/ _` | | |/ // _ \ *
//* \__,_\__,_|\__\__,_| |_/___\___/ *
//*                                  *
class UMPDispatcherData128 : public UMPDispatcher {};

// NOLINTNEXTLINE
TEST_F(UMPDispatcherData128, Sysex8In1) {
  constexpr auto group = std::uint8_t{0};
  constexpr auto stream_id = std::uint8_t{0};

  constexpr auto message = midi2::ump::data128::sysex8_in_1{}
                               .group(group)
                               .number_of_bytes(10)
                               .stream_id(stream_id)
                               .data0(2)
                               .data1(3)
                               .data2(5)
                               .data3(7)
                               .data4(11)
                               .data5(13)
                               .data6(17)
                               .data7(19)
                               .data8(23)
                               .data9(29);
  EXPECT_CALL(config_.data128, sysex8_in_1(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherData128, Sysex8ZeroBytesIsUnknown) {
  // The number of bytes includes the mandatory stream ID, so 0 is not valid (M2-104 section 7.8).
  this->expect_unknown(midi2::ump::data128::sysex8_in_1{}.number_of_bytes(0));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherData128, Sysex8AbortOnlyInEnd) {
  // 0xF aborts a SysEx8 message, but only in an End UMP (M2-104 section 7.8.1).
  constexpr auto end = midi2::ump::data128::sysex8_end{}.number_of_bytes(0xF);
  EXPECT_CALL(config_.data128, sysex8_end(config_.context, end)).Times(1);
  this->apply(end);
  this->expect_unknown(midi2::ump::data128::sysex8_start{}.number_of_bytes(0xF));
  this->expect_unknown(midi2::ump::data128::sysex8_continue{}.number_of_bytes(0xF));
  this->expect_unknown(midi2::ump::data128::sysex8_in_1{}.number_of_bytes(0xF));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherData128, Sysex8StartAndEnd) {
  constexpr auto group = std::uint8_t{0};
  constexpr auto stream_id = std::uint8_t{0};

  constexpr auto part0 = midi2::ump::data128::sysex8_start{}
                             .group(group)
                             .number_of_bytes(13)
                             .stream_id(stream_id)
                             .data0(2)
                             .data1(3)
                             .data2(5)
                             .data3(7)
                             .data4(11)
                             .data5(13)
                             .data6(17)
                             .data7(19)
                             .data8(23)
                             .data9(29)
                             .data10(31)
                             .data11(37)
                             .data12(41);
  constexpr auto part1 = midi2::ump::data128::sysex8_continue{}
                             .group(group)
                             .number_of_bytes(13)
                             .stream_id(stream_id)
                             .data0(43)
                             .data1(47)
                             .data2(53)
                             .data3(59)
                             .data4(61)
                             .data5(67)
                             .data6(71)
                             .data7(73)
                             .data8(79)
                             .data9(83)
                             .data10(89)
                             .data11(97)
                             .data12(101);
  constexpr auto part2 = midi2::ump::data128::sysex8_end{}
                             .group(group)
                             .number_of_bytes(4)
                             .stream_id(stream_id)
                             .data0(103)
                             .data1(107)
                             .data2(109)
                             .data2(113);

  {
    InSequence _;
    EXPECT_CALL(config_.data128, sysex8_start(config_.context, part0)).Times(1);
    EXPECT_CALL(config_.data128, sysex8_continue(config_.context, part1)).Times(1);
    EXPECT_CALL(config_.data128, sysex8_end(config_.context, part2)).Times(1);
  }
  this->apply(part0);
  this->apply(part1);
  this->apply(part2);
}

// NOLINTNEXTLINE
TEST_F(UMPDispatcherData128, MixedDatSet) {
  constexpr auto group = std::uint8_t{0};
  constexpr auto mds_id = std::uint8_t{0b1010};

  constexpr auto header = midi2::ump::data128::mds_header{}
                              .group(group)
                              .mds_id(mds_id)
                              .bytes_in_chunk(2)
                              .chunks_in_mds(1)
                              .chunk_num(1)
                              .manufacturer_id(43)
                              .device_id(61)
                              .sub_id_1(19)
                              .sub_id_2(23);

  constexpr auto payload = midi2::ump::data128::mds_payload{}
                               .group(group)
                               .mds_id(mds_id)
                               .value0(std::uint16_t{0xFFFF})
                               .value1(0xFFFFFFFF)
                               .value2(0xFFFFFFFF)
                               .value3(0xFFFFFFFF);
  {
    InSequence _;
    EXPECT_CALL(config_.data128, mds_header(config_.context, header)).Times(1);
    EXPECT_CALL(config_.data128, mds_payload(config_.context, payload)).Times(1);
  }
  this->apply(header);
  this->apply(payload);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherData128, MixedDataSetChunkZero) {
  // A final chunk numbered 0 ends a Mixed Data Set whose data may not be valid (M2-104 section 7.9.1).
  constexpr auto header = midi2::ump::data128::mds_header{}.bytes_in_chunk(16).chunks_in_mds(3).chunk_num(0);
  EXPECT_CALL(config_.data128, mds_header(config_.context, header)).Times(1);
  this->apply(header);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherData128, MixedDataSetChunkAfterLastIsUnknown) {
  // The set ends when the number of this chunk equals the number of chunks (M2-104 section 7.9).
  this->expect_unknown(midi2::ump::data128::mds_header{}.bytes_in_chunk(16).chunks_in_mds(3).chunk_num(4));
}

// NOLINTNEXTLINE
TEST_F(UMPDispatcher, PartialMessageThenClear) {
  constexpr auto channel = std::uint8_t{3};
  constexpr auto note_number = std::uint8_t{60};
  constexpr auto velocity = std::uint16_t{0x43};  // 7 bits
  constexpr auto group = std::uint8_t{0};

  midi2::ump::m1cvm::note_on message;
  message.group(group).channel(channel).note(note_number).velocity(velocity);

  EXPECT_CALL(config_.m1cvm, note_on(config_.context, message)).Times(1);

  // The first half of a 64-bit MIDI 2 note-on message.
  constexpr auto m2on = midi2::ump::m2cvm::note_on{}.group(group).channel(channel).note(note_number);
  dispatcher_.dispatch(std::uint32_t{get<0>(m2on)});
  dispatcher_.reset();

  // An entire 32-bit MIDI 1 note-on message.
  constexpr auto m1on = midi2::ump::m1cvm::note_on{}.group(group).channel(channel).note(note_number).velocity(velocity);
  dispatcher_.dispatch(std::uint32_t{get<0>(m1on)});
}

//*  _   _ __  __ ___   ___ _                       *
//* | | | |  \/  | _ \ / __| |_ _ _ ___ __ _ _ __   *
//* | |_| | |\/| |  _/ \__ \  _| '_/ -_) _` | '  \  *
//*  \___/|_|  |_|_|   |___/\__|_| \___\__,_|_|_|_| *
//*                                                 *
class UMPDispatcherStream : public UMPDispatcher {};

// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, EndpointDiscovery) {
  constexpr auto message =
      midi2::ump::stream::endpoint_discovery{}.format(0x00).version_major(0x01).version_minor(0x01).filter(0b00011111);
  EXPECT_CALL(config_.stream, endpoint_discovery(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, SinglePacketMessageWithFormatIsUnknown) {
  // These messages are always complete in one UMP, so their format must be 0.
  this->expect_unknown(midi2::ump::stream::endpoint_discovery{}.format(3));
  this->expect_unknown(midi2::ump::stream::endpoint_info_notification{}.format(1));
  this->expect_unknown(midi2::ump::stream::device_identity_notification{}.format(2));
  this->expect_unknown(midi2::ump::stream::jr_configuration_request{}.format(1));
  this->expect_unknown(midi2::ump::stream::jr_configuration_notification{}.format(1));
  this->expect_unknown(midi2::ump::stream::function_block_discovery{}.format(1));
  this->expect_unknown(midi2::ump::stream::function_block_info_notification{}.format(1));
  this->expect_unknown(midi2::ump::stream::start_of_clip{}.format(1));
  this->expect_unknown(midi2::ump::stream::end_of_clip{}.format(1));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, EndpointInfoNotification) {
  constexpr auto message = midi2::ump::stream::endpoint_info_notification{}
                               .format(0x00)
                               .version_major(0x01)
                               .version_minor(0x01)
                               .static_function_blocks(1)
                               .number_function_blocks(0b0101010)
                               .midi2_protocol_capability(1)
                               .midi1_protocol_capability(0)
                               .receive_jr_timestamp_capability(1)
                               .transmit_jr_timestamp_capability(0);
  EXPECT_CALL(config_.stream, endpoint_info_notification(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, DeviceIdentityNotification) {
  constexpr auto message = midi2::ump::stream::device_identity_notification{}
                               .format(0x00)
                               .dev_manuf_sysex_id_1(1)
                               .dev_manuf_sysex_id_2(1)
                               .dev_manuf_sysex_id_3(0)
                               .device_family_lsb(0x79)
                               .device_family_msb(0x7B)
                               .device_family_model_lsb(0x7D)
                               .device_family_model_msb(0x7F)
                               .sw_revision_1(0x7F)
                               .sw_revision_2(0x7D)
                               .sw_revision_3(0x7B)
                               .sw_revision_4(0x79);
  EXPECT_CALL(config_.stream, device_identity_notification(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, EndpointNameNotification) {
  constexpr auto message = midi2::ump::stream::endpoint_name_notification{}
                               .format(0x00)
                               .name1(std::uint8_t{'a'})
                               .name2(std::uint8_t{'b'})
                               .name3(std::uint8_t{'c'})
                               .name4(std::uint8_t{'d'})
                               .name5(std::uint8_t{'e'})
                               .name6(std::uint8_t{'f'})
                               .name7(std::uint8_t{'g'})
                               .name8(std::uint8_t{'h'})
                               .name9(std::uint8_t{'i'})
                               .name10(std::uint8_t{'j'})
                               .name11(std::uint8_t{'k'})
                               .name12(std::uint8_t{'l'})
                               .name13(std::uint8_t{'m'})
                               .name14(std::uint8_t{'m'});
  EXPECT_CALL(config_.stream, endpoint_name_notification(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, ProductInstanceIdNotification) {
  constexpr auto message = midi2::ump::stream::product_instance_id_notification{}
                               .format(0x00)
                               .pid1(0x22)
                               .pid2(0x33)
                               .pid3(0x44)
                               .pid4(0x55)
                               .pid5(0x66)
                               .pid6(0x77)
                               .pid7(0x88)
                               .pid8(0x99)
                               .pid9(0xAA)
                               .pid10(0xBB)
                               .pid11(0xCC)
                               .pid12(0xDD)
                               .pid13(0xEE)
                               .pid14(0xFF);
  EXPECT_CALL(config_.stream, product_instance_id_notification(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, JRConfigurationRequest) {
  constexpr auto message = midi2::ump::stream::jr_configuration_request{}.format(0x00).protocol(0x02).rxjr(1).txjr(0);
  EXPECT_CALL(config_.stream, jr_configuration_request(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, JRConfigurationNotification) {
  constexpr auto message =
      midi2::ump::stream::jr_configuration_notification{}.format(0x00).protocol(0x02).rxjr(1).txjr(0);
  EXPECT_CALL(config_.stream, jr_configuration_notification(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, FunctionBlockDiscovery) {
  constexpr auto message = midi2::ump::stream::function_block_discovery{}.format(0x00).block_num(0xFF).filter(0x03);
  EXPECT_CALL(config_.stream, function_block_discovery(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, FunctionBlockDiscoveryAll) {
  constexpr auto message = midi2::ump::stream::function_block_discovery{}.block_num(0xFF).filter(0b11);
  EXPECT_CALL(config_.stream, function_block_discovery(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, FunctionBlockDiscoveryBadBlockIsUnknown) {
  // Function blocks are numbered 0-31; 0xFF requests all of them (M2-104 section 7.1.7).
  this->expect_unknown(midi2::ump::stream::function_block_discovery{}.block_num(0x20));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, FunctionBlockInfoNotification) {
  constexpr auto message = midi2::ump::stream::function_block_info_notification{}
                               .format(0x00)
                               .block_active(1)
                               .block_num(0x1F)
                               .ui_hint(0b10)
                               .midi1(0)
                               .direction(0b10)
                               .first_group(0x0)
                               .num_spanned(0x10)
                               .ci_message_version(0x1)
                               .max_sys8_streams(2);
  EXPECT_CALL(config_.stream, function_block_info_notification(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, FunctionBlockInfoNotificationBadFieldsAreUnknown) {
  // M2-104 section 7.1.8: the block number is 0-31, the first group 0x0-0xF, and the number of groups spanned 1-16.
  using midi2::ump::stream::function_block_info_notification;
  this->expect_unknown(function_block_info_notification{}.block_num(0x20));
  this->expect_unknown(function_block_info_notification{}.first_group(0x10));
  this->expect_unknown(function_block_info_notification{}.num_spanned(0));
  this->expect_unknown(function_block_info_notification{}.num_spanned(17));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, FunctionBlockInfoNotificationBeyondLastGroupIsUnknown) {
  // M2-104 section 6.1.1: a function block can't extend beyond group 0xF.
  this->expect_unknown(midi2::ump::stream::function_block_info_notification{}.first_group(0xF).num_spanned(2));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, FunctionBlockInfoNotificationMidi1) {
  constexpr auto message =
      midi2::ump::stream::function_block_info_notification{}.midi1(2).first_group(0x3).num_spanned(1);
  EXPECT_CALL(config_.stream, function_block_info_notification(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, FunctionBlockInfoNotificationMidi1SpanningGroupsIsUnknown) {
  // M2-104 section 7.1.8: a function block which represents a MIDI 1.0 port spans exactly one group.
  this->expect_unknown(midi2::ump::stream::function_block_info_notification{}.midi1(1).num_spanned(2));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, FunctionBlockNameNotification) {
  constexpr auto message = midi2::ump::stream::function_block_name_notification{}
                               .format(0x00)
                               .block_num(0x1F)
                               .name0('a')
                               .name1('b')
                               .name2('c')
                               .name3('d')
                               .name4('e')
                               .name5('f')
                               .name6('g')
                               .name7('h')
                               .name8('i')
                               .name9('k')
                               .name10('l')
                               .name11('m')
                               .name12('n');
  EXPECT_CALL(config_.stream, function_block_name_notification(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, FunctionBlockNameNotificationBadBlockIsUnknown) {
  this->expect_unknown(midi2::ump::stream::function_block_name_notification{}.block_num(0x20));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, StartOfClip) {
  constexpr auto message = midi2::ump::stream::start_of_clip{}.format(0x00);
  EXPECT_CALL(config_.stream, start_of_clip(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, EndOfClip) {
  constexpr auto message = midi2::ump::stream::end_of_clip{}.format(0x00);
  EXPECT_CALL(config_.stream, end_of_clip(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherStream, BadStatus) {
  // Status 0x3FF is not assigned to a UMP Stream message.
  constexpr std::uint32_t word0 =
      (std::uint32_t{std::to_underlying(midi2::ump::message_type::stream)} << 28) | (std::uint32_t{0x3FF} << 16);
  constexpr std::uint32_t word1 = 0x12345678;
  constexpr std::uint32_t word2 = 0x9ABCDEF0;
  constexpr std::uint32_t word3 = 0x0FEDCBA9;
  EXPECT_CALL(config_.utility, unknown(config_.context, ElementsAre(word0, word1, word2, word3)));
  dispatcher_.dispatch(word0);
  dispatcher_.dispatch(word1);
  dispatcher_.dispatch(word2);
  dispatcher_.dispatch(word3);
}

//*  ___ _           ___       _         *
//* | __| |_____ __ |   \ __ _| |_ __ _  *
//* | _|| / -_) \ / | |) / _` |  _/ _` | *
//* |_| |_\___/_\_\ |___/\__,_|\__\__,_| *
//*                                      *
class UMPDispatcherFlexData : public UMPDispatcher {};

// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetTempo) {
  constexpr auto message =
      midi2::ump::flex_data::set_tempo{}.group(0).form(0).address(1).channel(0).status_bank(0).value1(0xF0F0F0F0);
  EXPECT_CALL(config_.flex, set_tempo(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetTimeSignature) {
  constexpr auto message = midi2::ump::flex_data::set_time_signature{}
                               .group(0)
                               .form(0)
                               .address(1)
                               .channel(3)
                               .status_bank(0)
                               .numerator(1)
                               .denominator(2)
                               .number_of_32_notes(16);
  EXPECT_CALL(config_.flex, set_time_signature(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetMetronome) {
  constexpr auto message = midi2::ump::flex_data::set_metronome{}
                               .group(0)
                               .form(0)
                               .address(1)
                               .channel(3)
                               .status_bank(0)
                               .num_clocks_per_primary_click(24)
                               .bar_accent_part_1(4)
                               .bar_accent_part_2(0)
                               .bar_accent_part_3(0)
                               .num_subdivision_clicks_1(0)
                               .num_subdivision_clicks_2(0);
  EXPECT_CALL(config_.flex, set_metronome(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetKeySignature) {
  using midi2::ump::flex_data::note;
  using midi2::ump::flex_data::sharps_flats;
  constexpr auto message = midi2::ump::flex_data::set_key_signature{}
                               .group(0)
                               .form(0)
                               .address(1)
                               .channel(3)
                               .status_bank(0)
                               .sharps_flats(sharps_flats::double_flat)
                               .tonic_note(note::e);

  EXPECT_EQ(message.sharps_flats(), sharps_flats::double_flat);
  EXPECT_EQ(message.sharps_flats_raw(), std::to_underlying(sharps_flats::double_flat));
  EXPECT_EQ(message.tonic_note(), note::e);
  EXPECT_EQ(message.tonic_note_raw(), std::to_underlying(note::e));

  EXPECT_CALL(config_.flex, set_key_signature(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetChordName) {
  using midi2::ump::flex_data::chord_type;
  using midi2::ump::flex_data::note;
  using midi2::ump::flex_data::sharps_flats;
  constexpr auto message = midi2::ump::flex_data::set_chord_name{}
                               .group(0x0F)
                               .address(0)
                               .channel(3)
                               .tonic_sharps_flats(sharps_flats::sharp)
                               .chord_tonic(note::e)
                               .chord_type(chord_type::augmented)
                               .alter_1_type(1)
                               .alter_1_degree(5)
                               .alter_2_type(2)
                               .alter_2_degree(6)
                               .alter_3_type(3)
                               .alter_3_degree(7)
                               .alter_4_type(4)
                               .alter_4_degree(8)
                               .bass_sharps_flats(sharps_flats::chord_tonic)
                               .bass_note(note::unknown)
                               .bass_chord_type(chord_type::diminished)
                               .bass_alter_1_type(1)
                               .bass_alter_1_degree(3)
                               .bass_alter_2_type(2)
                               .bass_alter_2_degree(4);

  EXPECT_EQ(message.tonic_sharps_flats(), sharps_flats::sharp);
  EXPECT_EQ(message.tonic_sharps_flats_raw(), std::to_underlying(sharps_flats::sharp));
  EXPECT_EQ(message.chord_tonic(), note::e);
  EXPECT_EQ(message.chord_tonic_raw(), std::to_underlying(note::e));
  EXPECT_EQ(message.chord_type(), chord_type::augmented);
  EXPECT_EQ(message.chord_type_raw(), std::to_underlying(chord_type::augmented));
  EXPECT_EQ(message.bass_sharps_flats(), sharps_flats::chord_tonic);
  EXPECT_EQ(message.bass_sharps_flats_raw(), std::to_underlying(sharps_flats::chord_tonic));
  EXPECT_EQ(message.bass_note(), note::unknown);
  EXPECT_EQ(message.bass_note_raw(), std::to_underlying(note::unknown));
  EXPECT_EQ(message.bass_chord_type(), chord_type::diminished);
  EXPECT_EQ(message.bass_chord_type_raw(), std::to_underlying(chord_type::diminished));

  EXPECT_CALL(config_.flex, set_chord_name(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, Text) {
  auto message = midi2::ump::flex_data::text_common{}.group(0).form(0).address(1).channel(3).status_bank(1).status(4);
  message[0] = 0xC2;
  message[1] = 0xA9;
  message[2] = '2';
  message[3] = '0';
  message[4] = '2';
  message[5] = '5';
  message[6] = ' ';
  message[7] = 'P';
  message[8] = 'B';
  message[9] = 'H';
  message[10] = '\0';
  message[11] = '\0';
  EXPECT_CALL(config_.flex, text(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, PerformanceText) {
  auto message = midi2::ump::flex_data::text_common{}.group(0).form(0).address(1).channel(0).status_bank(2).status(1);
  message[0] = 'l';
  message[1] = 'a';
  EXPECT_CALL(config_.flex, text(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, ReservedStatusBank3) {
  // Status banks 0x03-0xFF are reserved (M2-104 table 11): they are not text messages.
  auto const message = midi2::ump::flex_data::text_common{}.group(0).form(0).address(1).status_bank(3).status(1);
  this->expect_unknown(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, ReservedStatusBankFF) {
  auto const message = midi2::ump::flex_data::text_common{}.group(0).form(0).address(1).status_bank(0xFF).status(1);
  this->expect_unknown(message);
}
// Messages whose first word holds a Form or Address value that is reserved for that message are passed to unknown()
// rather than to their handler.
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetTempoToChannelIsUnknown) {
  // Set Tempo may only be sent to a group (Address 1).
  this->expect_unknown(midi2::ump::flex_data::set_tempo{}.address(0).value1(0x01312D00));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetTimeSignatureNonZeroFormIsUnknown) {
  this->expect_unknown(midi2::ump::flex_data::set_time_signature{}.form(1).numerator(4).denominator(2));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetMetronomeReservedAddressIsUnknown) {
  this->expect_unknown(midi2::ump::flex_data::set_metronome{}.address(3).num_clocks_per_primary_click(24));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetKeySignatureReservedAddressIsUnknown) {
  // Set Key Signature may be sent to a channel (Address 0) or a group (Address 1); 2 and 3 are reserved.
  this->expect_unknown(
      midi2::ump::flex_data::set_key_signature{}.address(3).tonic_note(midi2::ump::flex_data::note::e));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetKeySignatureToChannel) {
  constexpr auto message =
      midi2::ump::flex_data::set_key_signature{}.address(0).channel(5).tonic_note(midi2::ump::flex_data::note::e);
  EXPECT_CALL(config_.flex, set_key_signature(config_.context, message)).Times(1);
  this->apply(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetChordNameReservedAddressIsUnknown) {
  this->expect_unknown(midi2::ump::flex_data::set_chord_name{}.address(2).chord_tonic(midi2::ump::flex_data::note::e));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetChordNameNonZeroFormIsUnknown) {
  using midi2::ump::flex_data::set_chord_name;
  auto message = set_chord_name{}.address(1).chord_tonic(midi2::ump::flex_data::note::e);
  get<0>(message).set<set_chord_name::word0::form>(3U);
  this->expect_unknown(message);
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, TextReservedAddressIsUnknown) {
  this->expect_unknown(midi2::ump::flex_data::text_common{}.address(2).status_bank(1).status(1).data({'a', 'b'}));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, PerformanceTextReservedAddressIsUnknown) {
  this->expect_unknown(midi2::ump::flex_data::text_common{}.address(3).status_bank(2).status(1).data({'l', 'a'}));
}
// Messages with an invalid value in a word other than the first are also passed to unknown().
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetKeySignatureInvalidTonicNoteIsUnknown) {
  using midi2::ump::flex_data::note;
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): the test needs an invalid note.
  this->expect_unknown(midi2::ump::flex_data::set_key_signature{}.address(0).tonic_note(static_cast<note>(-1)));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetChordNameReservedTonicSharpsFlatsIsUnknown) {
  using midi2::ump::flex_data::note;
  using midi2::ump::flex_data::sharps_flats;
  // -8 is valid for the bass note's sharps/flats but reserved for the chord tonic's (M2-104 table 13).
  this->expect_unknown(
      midi2::ump::flex_data::set_chord_name{}.chord_tonic(note::e).tonic_sharps_flats(sharps_flats::chord_tonic));
}
// NOLINTNEXTLINE
TEST_F(UMPDispatcherFlexData, SetChordNameInvalidBassNoteIsUnknown) {
  using midi2::ump::flex_data::note;
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): the test needs an invalid note.
  this->expect_unknown(midi2::ump::flex_data::set_chord_name{}.chord_tonic(note::e).bass_note(static_cast<note>(-1)));
}

// A context type which can be neither copied nor moved.
struct pinned_context {
  pinned_context() noexcept = default;
  pinned_context(pinned_context const&) = delete;
  pinned_context(pinned_context&&) noexcept = delete;
  ~pinned_context() noexcept = default;
  pinned_context& operator=(pinned_context const&) = delete;
  pinned_context& operator=(pinned_context&&) noexcept = delete;

  int calls = 0;
};

namespace backend = midi2::ump::dispatcher_backend;
static_assert(backend::utility<backend::utility_null<pinned_context>, pinned_context>);
static_assert(backend::utility<backend::utility_pure<pinned_context>, pinned_context>);
static_assert(backend::utility<backend::utility_base<pinned_context>, pinned_context>);
static_assert(backend::utility<backend::utility_function<pinned_context>, pinned_context>);
static_assert(backend::system<backend::system_null<pinned_context>, pinned_context>);
static_assert(backend::system<backend::system_pure<pinned_context>, pinned_context>);
static_assert(backend::system<backend::system_base<pinned_context>, pinned_context>);
static_assert(backend::system<backend::system_function<pinned_context>, pinned_context>);
static_assert(backend::m1cvm<backend::m1cvm_null<pinned_context>, pinned_context>);
static_assert(backend::m1cvm<backend::m1cvm_pure<pinned_context>, pinned_context>);
static_assert(backend::m1cvm<backend::m1cvm_base<pinned_context>, pinned_context>);
static_assert(backend::m1cvm<backend::m1cvm_function<pinned_context>, pinned_context>);
static_assert(backend::data64<backend::data64_null<pinned_context>, pinned_context>);
static_assert(backend::data64<backend::data64_pure<pinned_context>, pinned_context>);
static_assert(backend::data64<backend::data64_base<pinned_context>, pinned_context>);
static_assert(backend::data64<backend::data64_function<pinned_context>, pinned_context>);
static_assert(backend::m2cvm<backend::m2cvm_null<pinned_context>, pinned_context>);
static_assert(backend::m2cvm<backend::m2cvm_pure<pinned_context>, pinned_context>);
static_assert(backend::m2cvm<backend::m2cvm_base<pinned_context>, pinned_context>);
static_assert(backend::m2cvm<backend::m2cvm_function<pinned_context>, pinned_context>);
static_assert(backend::data128<backend::data128_null<pinned_context>, pinned_context>);
static_assert(backend::data128<backend::data128_pure<pinned_context>, pinned_context>);
static_assert(backend::data128<backend::data128_base<pinned_context>, pinned_context>);
static_assert(backend::data128<backend::data128_function<pinned_context>, pinned_context>);
static_assert(backend::stream<backend::stream_null<pinned_context>, pinned_context>);
static_assert(backend::stream<backend::stream_pure<pinned_context>, pinned_context>);
static_assert(backend::stream<backend::stream_base<pinned_context>, pinned_context>);
static_assert(backend::stream<backend::stream_function<pinned_context>, pinned_context>);
static_assert(backend::flex_data<backend::flex_data_null<pinned_context>, pinned_context>);
static_assert(backend::flex_data<backend::flex_data_pure<pinned_context>, pinned_context>);
static_assert(backend::flex_data<backend::flex_data_base<pinned_context>, pinned_context>);
static_assert(backend::flex_data<backend::flex_data_function<pinned_context>, pinned_context>);

// The handlers are passed a reference to the context so it cannot be const unless they accept a const reference.
static_assert(midi2::ump::ump_dispatcher_config<midi2::ump::function_config<int>&>);
static_assert(!midi2::ump::ump_dispatcher_config<midi2::ump::function_config<int> const&>);
static_assert(midi2::ump::ump_dispatcher_config<midi2::ump::function_config<int const> const&>);

// A backend based on virtual functions.
struct count_note_on : backend::m1cvm_base<pinned_context> {
  void note_on(pinned_context& c, midi2::ump::m1cvm::note_on const&) override { ++c.calls; }
};
struct pinned_config {
  pinned_context context;
  backend::utility_function<pinned_context> utility;
  [[no_unique_address, maybe_unused]] backend::system_null<pinned_context> system;
  count_note_on m1cvm;
  [[no_unique_address, maybe_unused]] backend::data64_null<pinned_context> data64;
  [[no_unique_address, maybe_unused]] backend::m2cvm_null<pinned_context> m2cvm;
  [[no_unique_address, maybe_unused]] backend::data128_null<pinned_context> data128;
  [[no_unique_address, maybe_unused]] backend::stream_null<pinned_context> stream;
  [[no_unique_address, maybe_unused]] backend::flex_data_null<pinned_context> flex;
};

// NOLINTNEXTLINE
TEST(UMPDispatcherContext, HandlersReceiveAReference) {
  pinned_config config;
  pinned_context const* noop_context = nullptr;
  config.utility.on_noop([&noop_context](pinned_context& c) {
    ++c.calls;
    noop_context = &c;
  });
  midi2::ump::ump_dispatcher<std::reference_wrapper<pinned_config>> dispatcher{std::ref(config)};
  auto const dispatch = [&dispatcher](std::uint32_t const v) {
    dispatcher.dispatch(v);
    return false;
  };
  midi2::ump::apply(midi2::ump::utility::noop{}, dispatch);
  EXPECT_EQ(noop_context, &config.context);
  EXPECT_EQ(config.context.calls, 1);
  midi2::ump::apply(midi2::ump::m1cvm::note_on{}.note(60).velocity(127), dispatch);
  EXPECT_EQ(config.context.calls, 2);
}
// NOLINTNEXTLINE
TEST(UMPDispatcherContext, ChangesArePreserved) {
  auto dispatcher = midi2::ump::make_ump_function_dispatcher(0);
  dispatcher.config().utility.on_noop([](int& c) { ++c; });
  auto const dispatch = [&dispatcher](std::uint32_t const v) {
    dispatcher.dispatch(v);
    return false;
  };
  midi2::ump::apply(midi2::ump::utility::noop{}, dispatch);
  midi2::ump::apply(midi2::ump::utility::noop{}, dispatch);
  EXPECT_EQ(dispatcher.config().context, 2);
}

// make_ump_function_dispatcher() copies a context which is an lvalue. The dispatcher's copy is independent of the
// original.
// NOLINTNEXTLINE
TEST(UMPDispatcherContext, MakeFunctionDispatcherCopiesLvalue) {
  struct counter {
    int calls = 0;
  };
  counter original{.calls = 3};
  auto dispatcher = midi2::ump::make_ump_function_dispatcher(original);
  static_assert(std::is_same_v<decltype(dispatcher), midi2::ump::ump_dispatcher<midi2::ump::function_config<counter>>>);
  dispatcher.config().utility.on_noop([](counter& c) { ++c.calls; });
  midi2::ump::apply(midi2::ump::utility::noop{}, [&dispatcher](std::uint32_t const v) {
    dispatcher.dispatch(v);
    return false;
  });
  EXPECT_EQ(dispatcher.config().context.calls, 4);
  EXPECT_EQ(original.calls, 3);
}
// NOLINTNEXTLINE
TEST(UMPDispatcherContext, MakeFunctionDispatcherCopiesConstLvalue) {
  std::string const name{"name"};
  auto dispatcher = midi2::ump::make_ump_function_dispatcher(name);
  static_assert(
      std::is_same_v<decltype(dispatcher), midi2::ump::ump_dispatcher<midi2::ump::function_config<std::string>>>);
  EXPECT_EQ(dispatcher.config().context, "name");
}
// An lvalue context which is a pointer or a std::reference_wrapper<> lets the handlers share an object.
// NOLINTNEXTLINE
TEST(UMPDispatcherContext, MakeFunctionDispatcherPointerLvalue) {
  int calls = 0;
  int* const ptr = &calls;
  auto dispatcher = midi2::ump::make_ump_function_dispatcher(ptr);
  static_assert(std::is_same_v<decltype(dispatcher), midi2::ump::ump_dispatcher<midi2::ump::function_config<int*>>>);
  dispatcher.config().utility.on_noop([](int* const& c) { ++*c; });
  midi2::ump::apply(midi2::ump::utility::noop{}, [&dispatcher](std::uint32_t const v) {
    dispatcher.dispatch(v);
    return false;
  });
  EXPECT_EQ(calls, 1);
}
// NOLINTNEXTLINE
TEST(UMPDispatcherContext, MakeFunctionDispatcherDefaultContext) {
  auto dispatcher = midi2::ump::make_ump_function_dispatcher<std::string>();
  EXPECT_TRUE(dispatcher.config().context.empty());
}
// A context which cannot be copied cannot be passed as an lvalue.
template <typename T>
concept can_make_function_dispatcher = requires(T& t) { midi2::ump::make_ump_function_dispatcher(t); };
static_assert(can_make_function_dispatcher<int>);
static_assert(can_make_function_dispatcher<std::string const>);
static_assert(!can_make_function_dispatcher<std::unique_ptr<int>>);

// A context type with a constructor that takes several arguments. It can be neither copied nor moved, so must be
// constructed in place.
class in_place_context : public pinned_context {
public:
  in_place_context(std::string name, std::unique_ptr<int> number)
      : name_{std::move(name)}, number_{std::move(number)} {}

  [[nodiscard]] std::string const& name() const noexcept { return name_; }
  [[nodiscard]] int number() const { return *number_; }

private:
  std::string name_;
  std::unique_ptr<int> number_;
};

// NOLINTNEXTLINE
TEST(UMPDispatcherInPlace, ContextArguments) {
  // The unique_ptr<> argument can only be moved, so this also checks that the arguments are perfectly forwarded.
  midi2::ump::ump_dispatcher<midi2::ump::function_config<in_place_context>> dispatcher{std::in_place, "name",
                                                                                       std::make_unique<int>(42)};
  EXPECT_EQ(dispatcher.config().context.name(), "name");
  EXPECT_EQ(dispatcher.config().context.number(), 42);

  in_place_context const* noop_context = nullptr;
  dispatcher.config().utility.on_noop([&noop_context](in_place_context& c) {
    ++c.calls;
    noop_context = &c;
  });
  midi2::ump::apply(midi2::ump::utility::noop{}, [&dispatcher](std::uint32_t const v) {
    dispatcher.dispatch(v);
    return false;
  });
  EXPECT_EQ(noop_context, &dispatcher.config().context);
  EXPECT_EQ(dispatcher.config().context.calls, 1);
}
// NOLINTNEXTLINE
TEST(UMPDispatcherInPlace, NoArguments) {
  midi2::ump::ump_dispatcher<midi2::ump::function_config<int>> const a{std::in_place};
  EXPECT_EQ(a.config().context, 0);
  midi2::ump::ump_dispatcher<midi2::ump::function_config<pinned_context>> const b{std::in_place};
  EXPECT_EQ(b.config().context.calls, 0);
}
// NOLINTNEXTLINE
TEST(UMPDispatcherInPlace, ReferenceWrapper) {
  auto context = std::string{"name"};
  using config = midi2::ump::function_config<std::reference_wrapper<std::string>>;
  midi2::ump::ump_dispatcher<config> const dispatcher{std::in_place, context};
  EXPECT_EQ(&dispatcher.config().context.get(), &context);
}
// NOLINTNEXTLINE
TEST(UMPDispatcherInPlace, Constraints) {
  using config = midi2::ump::function_config<in_place_context>;
  using dispatcher_type = midi2::ump::ump_dispatcher<config>;
  using number = std::unique_ptr<int>;
  static_assert(std::is_constructible_v<dispatcher_type, std::in_place_t, char const*, number>);
  // The arguments must be accepted by the context's constructor.
  static_assert(!std::is_constructible_v<dispatcher_type, std::in_place_t>);
  static_assert(!std::is_constructible_v<dispatcher_type, std::in_place_t, char const*>);
  static_assert(!std::is_constructible_v<dispatcher_type, std::in_place_t, char const*, number&>);
  // The tag is required.
  static_assert(!std::is_constructible_v<dispatcher_type, char const*, number>);
  // A reference to a configuration has no context to be constructed.
  static_assert(!std::is_constructible_v<midi2::ump::ump_dispatcher<std::reference_wrapper<config>>, std::in_place_t,
                                         char const*, number>);
}

struct default_config {
  struct empty {};
  [[no_unique_address, maybe_unused]] empty context{};
  [[no_unique_address, maybe_unused]] midi2::ump::dispatcher_backend::utility_null<decltype(context)> utility;
  [[no_unique_address, maybe_unused]] midi2::ump::dispatcher_backend::system_null<decltype(context)> system;
  [[no_unique_address, maybe_unused]] midi2::ump::dispatcher_backend::m1cvm_null<decltype(context)> m1cvm;
  [[no_unique_address, maybe_unused]] midi2::ump::dispatcher_backend::data64_null<decltype(context)> data64;
  [[no_unique_address, maybe_unused]] midi2::ump::dispatcher_backend::m2cvm_null<decltype(context)> m2cvm;
  [[no_unique_address, maybe_unused]] midi2::ump::dispatcher_backend::data128_null<decltype(context)> data128;
  [[no_unique_address, maybe_unused]] midi2::ump::dispatcher_backend::stream_null<decltype(context)> stream;
  [[no_unique_address, maybe_unused]] midi2::ump::dispatcher_backend::flex_data_null<decltype(context)> flex;
};

void UMPDispatcherNeverCrashes(std::vector<std::uint32_t> const& in) {
  midi2::ump::ump_dispatcher p{default_config{}};
  std::ranges::for_each(in, [&p](std::uint32_t ump) { p.dispatch(ump); });
}

#if defined(MIDI2_FUZZTEST) && MIDI2_FUZZTEST
// NOLINTNEXTLINE
FUZZ_TEST(UMPDispatcherFuzz, UMPDispatcherNeverCrashes);
#endif
// NOLINTNEXTLINE
TEST(UMPDispatcherFuzz, Empty) {
  UMPDispatcherNeverCrashes({});
}

template <midi2::ump::message_type MessageType> void process_message(std::span<std::uint32_t> message) {
  if (message.size() == midi2::ump::message_size<MessageType>::value) {
    message[0] = (message[0] & 0x00FFFFFF) | (std::uint32_t{std::to_underlying(MessageType)} << 24);
    midi2::ump::ump_dispatcher p{default_config{}};
    for (auto const w : message) {
      p.dispatch(w);
    }
  }
}

void utility(std::vector<std::uint32_t> message) {
  process_message<midi2::ump::message_type::utility>({std::begin(message), std::end(message)});
}
void system(std::vector<std::uint32_t> message) {
  process_message<midi2::ump::message_type::system>({std::begin(message), std::end(message)});
}
void m1cvm(std::vector<std::uint32_t> message) {
  process_message<midi2::ump::message_type::m1cvm>({std::begin(message), std::end(message)});
}
void data64(std::vector<std::uint32_t> message) {
  process_message<midi2::ump::message_type::data64>({std::begin(message), std::end(message)});
}
void m2cvm(std::vector<std::uint32_t> message) {
  process_message<midi2::ump::message_type::m2cvm>({std::begin(message), std::end(message)});
}
void data128(std::vector<std::uint32_t> message) {
  process_message<midi2::ump::message_type::data128>({std::begin(message), std::end(message)});
}
void flex_data(std::vector<std::uint32_t> message) {
  process_message<midi2::ump::message_type::flex_data>({std::begin(message), std::end(message)});
}
void stream(std::vector<std::uint32_t> message) {
  process_message<midi2::ump::message_type::stream>({std::begin(message), std::end(message)});
}
#if defined(MIDI2_FUZZTEST) && MIDI2_FUZZTEST
// NOLINTNEXTLINE
FUZZ_TEST(UMPDispatcherFuzz, utility);
// NOLINTNEXTLINE
FUZZ_TEST(UMPDispatcherFuzz, system);
// NOLINTNEXTLINE
FUZZ_TEST(UMPDispatcherFuzz, m1cvm);
// NOLINTNEXTLINE
FUZZ_TEST(UMPDispatcherFuzz, data64);
// NOLINTNEXTLINE
FUZZ_TEST(UMPDispatcherFuzz, m2cvm);
// NOLINTNEXTLINE
FUZZ_TEST(UMPDispatcherFuzz, data128);
// NOLINTNEXTLINE
FUZZ_TEST(UMPDispatcherFuzz, flex_data);
// NOLINTNEXTLINE
FUZZ_TEST(UMPDispatcherFuzz, stream);
#endif

// NOLINTNEXTLINE
TEST(UMPDispatcherFuzz, UtilityMessage) {
  utility({});
}
// NOLINTNEXTLINE
TEST(UMPDispatcherFuzz, SystemMessage) {
  system({});
}
// NOLINTNEXTLINE
TEST(UMPDispatcherFuzz, M1CVMMessage) {
  m1cvm({});
}
// NOLINTNEXTLINE
TEST(UMPDispatcherFuzz, Data64Message) {
  data64({});
}
// NOLINTNEXTLINE
TEST(UMPDispatcherFuzz, M2CVMMessage) {
  m2cvm({});
}
// NOLINTNEXTLINE
TEST(UMPDispatcherFuzz, Data128Message) {
  data128({});
}
// NOLINTNEXTLINE
TEST(UMPDispatcherFuzz, FlexDataMessage) {
  flex_data({});
}
// NOLINTNEXTLINE
TEST(UMPDispatcherFuzz, UMPStreamMessage) {
  stream({});
}

}  // end anonymous namespace
