//===-- UMP -------------------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// Force the UMP text-common message to include the str() method. (The MIDI2_TEXT_COMMON_STRING CMake option may
// already have defined it.)
#ifndef MIDI2_TEXT_COMMON_STRING
#define MIDI2_TEXT_COMMON_STRING (1)
#endif

#include "midi2/ump/ump_types.hpp"

// Standard library
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <ranges>
#include <tuple>
#include <utility>
#include <vector>

// Google test
#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace {

template <typename T> class UMPCheckFixture : public testing::Test {
public:
  T value_;
};
using ump_types = ::testing::Types<
    midi2::ump::utility::noop, midi2::ump::utility::jr_clock, midi2::ump::utility::jr_timestamp,
    midi2::ump::utility::delta_clockstamp_tpqn, midi2::ump::utility::delta_clockstamp,

    midi2::ump::system::midi_time_code, midi2::ump::system::song_position_pointer, midi2::ump::system::song_select,
    midi2::ump::system::tune_request, midi2::ump::system::timing_clock, midi2::ump::system::sequence_start,
    midi2::ump::system::sequence_continue, midi2::ump::system::sequence_stop, midi2::ump::system::active_sensing,
    midi2::ump::system::reset,

    midi2::ump::m1cvm::note_on, midi2::ump::m1cvm::note_off, midi2::ump::m1cvm::poly_pressure,
    midi2::ump::m1cvm::control_change, midi2::ump::m1cvm::program_change, midi2::ump::m1cvm::channel_pressure,
    midi2::ump::m1cvm::pitch_bend,

    midi2::ump::m2cvm::note_off, midi2::ump::m2cvm::note_on, midi2::ump::m2cvm::poly_pressure,
    midi2::ump::m2cvm::rpn_per_note_controller, midi2::ump::m2cvm::nrpn_per_note_controller,
    midi2::ump::m2cvm::rpn_controller, midi2::ump::m2cvm::nrpn_controller, midi2::ump::m2cvm::rpn_relative_controller,
    midi2::ump::m2cvm::nrpn_relative_controller, midi2::ump::m2cvm::per_note_management,
    midi2::ump::m2cvm::control_change, midi2::ump::m2cvm::program_change, midi2::ump::m2cvm::channel_pressure,
    midi2::ump::m2cvm::pitch_bend, midi2::ump::m2cvm::per_note_pitch_bend,

    midi2::ump::stream::endpoint_discovery, midi2::ump::stream::endpoint_info_notification,
    midi2::ump::stream::device_identity_notification, midi2::ump::stream::endpoint_name_notification,
    midi2::ump::stream::product_instance_id_notification, midi2::ump::stream::jr_configuration_request,
    midi2::ump::stream::jr_configuration_notification, midi2::ump::stream::function_block_discovery,
    midi2::ump::stream::function_block_info_notification, midi2::ump::stream::function_block_name_notification,
    midi2::ump::stream::start_of_clip, midi2::ump::stream::end_of_clip,

    midi2::ump::flex_data::set_tempo, midi2::ump::flex_data::set_time_signature, midi2::ump::flex_data::set_metronome,
    midi2::ump::flex_data::set_key_signature, midi2::ump::flex_data::set_chord_name, midi2::ump::flex_data::text_common,

    midi2::ump::data128::sysex8_in_1, midi2::ump::data128::sysex8_start, midi2::ump::data128::sysex8_continue,
    midi2::ump::data128::sysex8_end, midi2::ump::data128::mds_header, midi2::ump::data128::mds_payload>;
TYPED_TEST_SUITE(UMPCheckFixture, ump_types);
TYPED_TEST(UMPCheckFixture, Check) {
  ASSERT_TRUE(midi2::ump::check(this->value_));
}

template <typename T>
concept has_max_size = requires { midi2::ump::max_size<T>::value; };

TEST(UMPTypesMaxSize, MessagesAccessibleAsArrays) {
  using namespace midi2::ump;  // NOLINT(google-build-using-namespace)
  EXPECT_EQ(max_size_v<data64::sysex7_in_1>, data64::sysex7_in_1{}.max_size());
  EXPECT_EQ(max_size_v<data64::sysex7_start>, 6U);
  EXPECT_EQ(max_size_v<data64::sysex7_continue>, 6U);
  EXPECT_EQ(max_size_v<data64::sysex7_end>, 6U);
  EXPECT_EQ(max_size_v<stream::endpoint_name_notification>, stream::endpoint_name_notification{}.max_size());
  EXPECT_EQ(max_size_v<stream::product_instance_id_notification>,
            stream::product_instance_id_notification{}.max_size());
  EXPECT_EQ(max_size_v<stream::function_block_name_notification>,
            stream::function_block_name_notification{}.max_size());
  EXPECT_EQ(max_size_v<flex_data::text_common>, flex_data::text_common{}.max_size());
  EXPECT_EQ(max_size_v<data128::sysex8_in_1>, data128::sysex8_in_1{}.max_size());
  EXPECT_EQ(max_size_v<data128::sysex8_start>, 13U);
  EXPECT_EQ(max_size_v<data128::sysex8_continue>, 13U);
  EXPECT_EQ(max_size_v<data128::sysex8_end>, 13U);
}
TEST(UMPTypesMaxSize, IsNotTheNumberOfWords) {
  using namespace midi2::ump;  // NOLINT(google-build-using-namespace)
  EXPECT_EQ(max_size_v<stream::endpoint_name_notification>, 14U);
  EXPECT_EQ(std::tuple_size_v<stream::endpoint_name_notification>, 4U);
}
TEST(UMPTypesMaxSize, CvQualifiedTypes) {
  using namespace midi2::ump;  // NOLINT(google-build-using-namespace)
  EXPECT_EQ(max_size_v<data64::sysex7_in_1 const>, 6U);
  EXPECT_EQ(max_size_v<data64::sysex7_in_1 volatile>, 6U);
  EXPECT_EQ(max_size_v<stream::function_block_name_notification const volatile>, 13U);
}
TEST(UMPTypesMaxSize, TypesWithoutMaxSize) {
  using namespace midi2::ump;  // NOLINT(google-build-using-namespace)
  EXPECT_TRUE(has_max_size<data64::sysex7_in_1>);
  EXPECT_FALSE(has_max_size<m2cvm::note_on>);
  EXPECT_FALSE(has_max_size<stream::endpoint_discovery>);
  EXPECT_FALSE(has_max_size<data128::mds_payload>);
  // Types which have a max_size() member function but are not UMP messages.
  EXPECT_FALSE((has_max_size<std::array<int, 4>>));
  EXPECT_FALSE(has_max_size<std::vector<int>>);
  EXPECT_FALSE(has_max_size<int>);
}

// M2-104-UM Figure 64: word 1 is r (bit 31), program (bits 30-24), reserved (23-16), r (15), bank msb (14-8),
// r (7), bank lsb (6-0).
TEST(UMPTypesM2CVMProgramChange, ProgramFieldLayout) {
  constexpr auto message = midi2::ump::m2cvm::program_change{}.program(0x7F);
  EXPECT_EQ(std::uint32_t{get<1>(message)}, 0x7F000000U);
  EXPECT_EQ(message.program(), 0x7F);
}
TEST(UMPTypesM2CVMProgramChange, ReservedBitIsNotPartOfProgram) {
  std::array<std::uint32_t, 2> words{std::uint32_t{get<0>(midi2::ump::m2cvm::program_change{})}, 0x85000000U};
  auto const message = midi2::ump::m2cvm::program_change{std::span{words}};
  EXPECT_EQ(message.program(), 0x05);
}
TEST(UMPTypesSysex7, AssignIndividually) {
  constexpr auto message =
      midi2::ump::data64::sysex7_in_1{}.group(0).number_of_bytes(4).data0(0x7E).data1(0x7F).data2(0x07).data3(0x0D);
  auto message2 = midi2::ump::data64::sysex7_in_1{}.group(0).number_of_bytes(4);
  message2[0] = 0x7E;
  message2[1] = 0x7F;
  message2[2] = 0x07;
  message2[3] = 0x0D;
  EXPECT_EQ(message, message2);
}
TEST(UMPTypesSysex7, InitializerList) {
  constexpr auto message =
      midi2::ump::data64::sysex7_in_1{}.group(0).number_of_bytes(4).data0(0x7E).data1(0x7F).data2(0x07).data3(0x0D);
  constexpr auto message2 = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x7E, 0x7F, 0x07, 0x0D});
  EXPECT_EQ(message, message2);
}
TEST(UMPTypesSysex7, Range) {
  constexpr auto message =
      midi2::ump::data64::sysex7_in_1{}.group(0).number_of_bytes(4).data0(0x7E).data1(0x7F).data2(0x07).data3(0x0D);
  constexpr std::array values{0x7E, 0x7F, 0x07, 0x0D};
  constexpr auto message2 = midi2::ump::data64::sysex7_in_1{}.group(0).data(values);
  EXPECT_EQ(message, message2);
}
TEST(UMPTypesSysex7, RangeWithProjection) {
  // The elements of the range are std::byte, which is not integral: the projection converts them.
  constexpr auto message =
      midi2::ump::data64::sysex7_in_1{}.group(0).number_of_bytes(4).data0(0x7E).data1(0x7F).data2(0x07).data3(0x0D);
  constexpr std::array values{std::byte{0x7E}, std::byte{0x7F}, std::byte{0x07}, std::byte{0x0D}};
  constexpr auto message2 = midi2::ump::data64::sysex7_in_1{}.group(0).data(
      values, [](std::byte const b) { return std::to_integer<std::uint8_t>(b); });
  EXPECT_EQ(message, message2);
}
TEST(UMPTypesSysex7, TransformedRange) {
  constexpr auto message =
      midi2::ump::data64::sysex7_in_1{}.group(0).number_of_bytes(4).data0(0x7E).data1(0x7F).data2(0x07).data3(0x0D);
  constexpr std::array values{std::byte{0x7E}, std::byte{0x7F}, std::byte{0x07}, std::byte{0x0D}};
  constexpr auto message2 = midi2::ump::data64::sysex7_in_1{}.group(0).data(
      values | std::views::transform([](std::byte const b) { return std::to_integer<std::uint8_t>(b); }));
  EXPECT_EQ(message, message2);
}
TEST(UMPTypesSysex7, IteratorAssignData) {
  constexpr auto message =
      midi2::ump::data64::sysex7_in_1{}.group(0).number_of_bytes(4).data0(0x7E).data1(0x7F).data2(0x07).data3(0x0D);
  constexpr std::array values{0x7E, 0x7F, 0x07, 0x0D};
  constexpr auto message2 = midi2::ump::data64::sysex7_in_1{}.group(0).data(values.begin(), values.end());
  EXPECT_EQ(message, message2);
}
TEST(UMPTypesSysex7, IteratorRead) {
  auto message = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x7E, 0x7F, 0x07, 0x0D});
  auto first = message.begin();
  auto last = message.end();
  EXPECT_EQ(std::distance(first, last), 4U);
  EXPECT_EQ(*first, 0x7E);
  ++first;
  EXPECT_EQ(*first, 0x7F);
  ++first;
  EXPECT_EQ(*first, 0x07);
  ++first;
  EXPECT_EQ(*first, 0x0D);
  ++first;
  EXPECT_EQ(first, last);
}
TEST(UMPTypesSysex7, ConstIteratorRead) {
  constexpr auto message = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x7E, 0x7F, 0x07, 0x0D});
  auto first = message.begin();
  auto last = message.end();
  EXPECT_EQ(std::distance(first, last), 4U);
  EXPECT_EQ(*first, 0x7E);
  ++first;
  EXPECT_EQ(*first, 0x7F);
  ++first;
  EXPECT_EQ(*first, 0x07);
  ++first;
  EXPECT_EQ(*first, 0x0D);
  ++first;
  EXPECT_EQ(first, last);
}
TEST(UMPTypesSysex7, IteratorWrite) {
  auto message = midi2::ump::data64::sysex7_in_1{}.group(0);
  EXPECT_TRUE(message.empty());
  EXPECT_EQ(message.size(), 0U);
  message.data({1, 2, 3});
  EXPECT_FALSE(message.empty());
  EXPECT_EQ(message.size(), 3U);
  auto first = message.begin();
  auto last = message.end();
  *first = 4;
  EXPECT_EQ(*first, 4);
  ++first;
  EXPECT_EQ(*first, 2);
  ++first;
  EXPECT_EQ(*first, 3);
  ++first;
  EXPECT_EQ(first, last);
}
TEST(UMPTypesSysex7, IteratorWriteUsingAlgorithm) {
  using testing::ElementsAreArray;

  auto message = midi2::ump::data64::sysex7_in_1{}.group(0);
  constexpr std::array src{0x1, 0x3, 0x5, 0x7};
  std::ranges::copy(src, message.begin());
  using count_type = midi2::ump::data64::sysex7_in_1::word0::number_of_bytes::uinteger;
  message.number_of_bytes(static_cast<count_type>(src.size()));
  EXPECT_THAT(message, ElementsAreArray(src));
}
TEST(UMPTypesSysex7, IteratorSubtract) {
  using testing::ElementsAreArray;

  auto message = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x1, 0x3, 0x5, 0x7});
  auto first = std::begin(message);
  auto last = std::end(message);
  EXPECT_EQ(last - first, 4U);
}
TEST(UMPTypesSysex7, IteratorSubscript) {
  auto message = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x1, 0x3, 0x5, 0x7});
  auto const first = message.begin();
  EXPECT_EQ(first[0], 0x1);
  EXPECT_EQ(first[3], 0x7);
  auto const last = message.end();
  EXPECT_EQ(last[-1], 0x7);
  EXPECT_EQ(last[-4], 0x1);
  first[1] = 0x9;
  EXPECT_EQ(message[1], 0x9);
}
TEST(UMPTypesSysex7, ConstIteratorSubscript) {
  constexpr auto message = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x1, 0x3, 0x5, 0x7});
  auto const first = message.begin();
  EXPECT_EQ(first[0], 0x1);
  EXPECT_EQ(first[2], 0x5);
}
TEST(UMPTypesSysex7, IteratorPostfix) {
  auto message = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x1, 0x3, 0x5, 0x7});
  auto it = message.begin();
  auto const prev = it++;
  EXPECT_EQ(prev, message.begin());
  EXPECT_EQ(*prev, 0x1);
  EXPECT_EQ(*it, 0x3);
  auto const prev2 = it--;
  EXPECT_EQ(*prev2, 0x3);
  EXPECT_EQ(it, message.begin());
}
TEST(UMPTypesSysex7, ProxyPostfix) {
  using proxy = midi2::ump::details::array_subscript_proxy<midi2::ump::data64::sysex7_in_1>;
  auto message = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x1, 0x3, 0x5, 0x7});
  auto p = proxy{message, 1};
  auto const prev = p++;
  EXPECT_EQ(prev.index(), 1U);
  EXPECT_EQ(p.index(), 2U);
  auto const prev2 = p--;
  EXPECT_EQ(prev2.index(), 2U);
  EXPECT_EQ(p.index(), 1U);
}
TEST(UMPTypesSysex7, IteratorConstAndNonConstCompare) {
  auto message = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x1, 0x3, 0x5, 0x7});
  auto const& cmessage = message;
  midi2::ump::data64::sysex7_in_1::const_iterator cit = cmessage.begin();
  EXPECT_TRUE(cit == message.begin());
  EXPECT_TRUE(cit < message.end());
  cit = message.begin() + 2;  // Assign a non-const iterator to a const iterator.
  EXPECT_EQ(*cit, 0x5);
}
TEST(UMPTypesSysex7, CopyBetweenMessages) {
  using testing::ElementsAre;
  auto const src = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x1, 0x3, 0x5, 0x7});
  auto dest = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x0, 0x0, 0x0, 0x0});
  std::ranges::copy(src, dest.begin());
  EXPECT_THAT(dest, ElementsAre(0x1, 0x3, 0x5, 0x7));
}
TEST(UMPTypesSysex7, AssignProxyToProxy) {
  auto message = midi2::ump::data64::sysex7_in_1{}.group(0).data({0x1, 0x3, 0x5, 0x7});
  // Assigning one element to another must copy the value, not change which element the left-hand side refers to.
  *message.begin() = *(message.begin() + 3);
  EXPECT_EQ(message[0], 0x7);
  EXPECT_EQ(message[3], 0x7);
  message[1] = message[2];
  EXPECT_EQ(message[1], 0x5);
}
TEST(UMPTypesSysex7, ReadArray) {
  constexpr auto message =
      midi2::ump::data64::sysex7_in_1{}.group(0).number_of_bytes(4).data0(0x7E).data1(0x7F).data2(0x07).data3(0x0D);
  EXPECT_EQ(message[0], 0x7E);
  EXPECT_EQ(message[1], 0x7F);
  EXPECT_EQ(message[2], 0x07);
  EXPECT_EQ(message[3], 0x0D);
  EXPECT_EQ(message[4], 0x00);
  EXPECT_EQ(message[5], 0x00);
}
// The number_of_bytes field is 4 bits wide, but a SysEx7 packet holds at most 6 data bytes. Larger (invalid) values
// must not let size() or end() reach beyond the packet's data.
TEST(UMPTypesSysex7, NumberOfBytesAboveMaxSizeIsLimited) {
  using sysex7_in_1 = midi2::ump::data64::sysex7_in_1;
  using count_type = sysex7_in_1::word0::number_of_bytes::uinteger;
  for (auto n = 7U; n <= 15U; ++n) {
    auto message = sysex7_in_1{}.group(0).number_of_bytes(static_cast<count_type>(n));
    EXPECT_EQ(message.size(), message.max_size()) << "number_of_bytes " << n;
    EXPECT_FALSE(message.empty());
    EXPECT_EQ(message.end() - message.begin(), 6);
    EXPECT_EQ(message.cend() - message.cbegin(), 6);
    auto const& cmessage = message;
    EXPECT_EQ(cmessage.end() - cmessage.begin(), 6);
  }
}
TEST(UMPTypesSysex7, NumberOfBytesUpToMaxSize) {
  using sysex7_in_1 = midi2::ump::data64::sysex7_in_1;
  using count_type = sysex7_in_1::word0::number_of_bytes::uinteger;
  for (auto n = 0U; n <= 6U; ++n) {
    auto const message = sysex7_in_1{}.group(0).number_of_bytes(static_cast<count_type>(n));
    EXPECT_EQ(message.size(), n);
    EXPECT_EQ(message.empty(), n == 0U);
    EXPECT_EQ(message.end() - message.begin(), static_cast<std::ptrdiff_t>(n));
  }
}

// M2-104-UM sections 7.5.3-7.5.5: Set Tempo, Set Time Signature, and Set Metronome are sent to a group (address 1),
// in one UMP (format 0), in status bank 0.
TEST(UMPTypesFlexDataSetTempo, DefaultIsValidAndAddressedToGroup) {
  auto const message = midi2::ump::flex_data::set_tempo{};
  EXPECT_EQ(message.address(), 1U);
  EXPECT_TRUE(midi2::ump::check(message));
}
TEST(UMPTypesFlexDataSetTempo, ChannelAddressIsInvalid) {
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::set_tempo{}.address(0)));
}
TEST(UMPTypesFlexDataSetTempo, FormatOtherThanZeroIsInvalid) {
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::set_tempo{}.form(1)));
}
TEST(UMPTypesFlexDataSetTempo, StatusBankOtherThanZeroIsInvalid) {
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::set_tempo{}.status_bank(7)));
}
TEST(UMPTypesFlexDataSetTimeSignature, DefaultIsValidAndAddressedToGroup) {
  auto const message = midi2::ump::flex_data::set_time_signature{};
  EXPECT_EQ(message.address(), 1U);
  EXPECT_TRUE(midi2::ump::check(message));
}
TEST(UMPTypesFlexDataSetTimeSignature, ChannelAddressIsInvalid) {
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::set_time_signature{}.address(0)));
}
TEST(UMPTypesFlexDataSetMetronome, DefaultIsValidAndAddressedToGroup) {
  auto const message = midi2::ump::flex_data::set_metronome{};
  EXPECT_EQ(message.address(), 1U);
  EXPECT_TRUE(midi2::ump::check(message));
}
TEST(UMPTypesFlexDataSetMetronome, ChannelAddressIsInvalid) {
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::set_metronome{}.address(0)));
}

// M2-104-UM sections 7.5.1, 7.5.7, and 7.5.8: Set Key Signature and Set Chord Name may be sent to a channel (address 0)
// or a group (address 1). Addresses 2 and 3 are reserved.
TEST(UMPTypesFlexDataSetKeySignature, ChannelAndGroupAddressesAreValid) {
  EXPECT_TRUE(midi2::ump::check(midi2::ump::flex_data::set_key_signature{}.address(0)));
  EXPECT_TRUE(midi2::ump::check(midi2::ump::flex_data::set_key_signature{}.address(1)));
}
TEST(UMPTypesFlexDataSetKeySignature, ReservedAddressIsInvalid) {
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::set_key_signature{}.address(2)));
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::set_key_signature{}.address(3)));
}
TEST(UMPTypesFlexDataSetKeySignature, StatusBankOtherThanZeroIsInvalid) {
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::set_key_signature{}.status_bank(1)));
}
TEST(UMPTypesFlexDataSetChordName, ChannelAndGroupAddressesAreValid) {
  EXPECT_TRUE(midi2::ump::check(midi2::ump::flex_data::set_chord_name{}.address(0)));
  EXPECT_TRUE(midi2::ump::check(midi2::ump::flex_data::set_chord_name{}.address(1)));
}
TEST(UMPTypesFlexDataSetChordName, ReservedAddressIsInvalid) {
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::set_chord_name{}.address(3)));
}
// set_chord_name has no accessors for its format and status bank fields, so set them through the first word.
TEST(UMPTypesFlexDataSetChordName, FormatOtherThanZeroIsInvalid) {
  using midi2::ump::flex_data::set_chord_name;
  auto message = set_chord_name{};
  get<0>(message).set<set_chord_name::word0::form>(2U);
  EXPECT_FALSE(midi2::ump::check(message));
}
TEST(UMPTypesFlexDataSetChordName, StatusBankOtherThanZeroIsInvalid) {
  using midi2::ump::flex_data::set_chord_name;
  auto message = set_chord_name{};
  get<0>(message).set<set_chord_name::word0::status_bank>(1U);
  EXPECT_FALSE(midi2::ump::check(message));
}

// M2-104-UM sections 7.5.1 and 7.5.9: a text message may be sent to a channel (address 0) or a group (address 1).
// Addresses 2 and 3 are reserved. Every format is valid, because a text message may span several UMPs.
TEST(UMPTypesFlexDataText, ChannelAndGroupAddressesAreValid) {
  EXPECT_TRUE(midi2::ump::check(midi2::ump::flex_data::text_common{}.status_bank(1).address(0)));
  EXPECT_TRUE(midi2::ump::check(midi2::ump::flex_data::text_common{}.status_bank(1).address(1)));
}
TEST(UMPTypesFlexDataText, ReservedAddressIsInvalid) {
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::text_common{}.status_bank(1).address(2)));
  EXPECT_FALSE(midi2::ump::check(midi2::ump::flex_data::text_common{}.status_bank(2).address(3)));
}
TEST(UMPTypesFlexDataText, EveryFormatIsValid) {
  using midi2::ump::flex_data::text_common;
  constexpr auto message = text_common{}.status_bank(1);
  EXPECT_TRUE(midi2::ump::check(text_common{message}.form(0)));
  EXPECT_TRUE(midi2::ump::check(text_common{message}.form(1)));
  EXPECT_TRUE(midi2::ump::check(text_common{message}.form(2)));
  EXPECT_TRUE(midi2::ump::check(text_common{message}.form(3)));
}

// M2-104-UM section 7.7: a SysEx7 UMP holds 0 to 6 bytes.
TEST(UMPTypesData64Sysex7, NumberOfBytes) {
  using midi2::ump::data64::sysex7_in_1;
  EXPECT_TRUE(midi2::ump::check(sysex7_in_1{}));
  EXPECT_TRUE(midi2::ump::check(sysex7_in_1{}.number_of_bytes(6)));
  EXPECT_FALSE(midi2::ump::check(sysex7_in_1{}.number_of_bytes(7)));
  EXPECT_FALSE(midi2::ump::check(sysex7_in_1{}.number_of_bytes(15)));
}
// M2-104-UM sections 7.8 and 7.8.1: a SysEx8 UMP holds 1 to 14 bytes, including the stream ID. 0xF aborts a message
// in an End UMP.
TEST(UMPTypesData128Sysex8, DefaultIsValid) {
  EXPECT_EQ(midi2::ump::data128::sysex8_in_1{}.number_of_bytes(), 1U);
  EXPECT_TRUE(midi2::ump::check(midi2::ump::data128::sysex8_in_1{}));
  EXPECT_TRUE(midi2::ump::check(midi2::ump::data128::sysex8_start{}));
  EXPECT_TRUE(midi2::ump::check(midi2::ump::data128::sysex8_continue{}));
  EXPECT_TRUE(midi2::ump::check(midi2::ump::data128::sysex8_end{}));
}
TEST(UMPTypesData128Sysex8, NumberOfBytes) {
  using midi2::ump::data128::sysex8_in_1;
  EXPECT_FALSE(midi2::ump::check(sysex8_in_1{}.number_of_bytes(0)));
  EXPECT_TRUE(midi2::ump::check(sysex8_in_1{}.number_of_bytes(14)));
  EXPECT_FALSE(midi2::ump::check(sysex8_in_1{}.number_of_bytes(15)));
  EXPECT_TRUE(midi2::ump::check(midi2::ump::data128::sysex8_end{}.number_of_bytes(15)));
}
// M2-104-UM section 7.9.1: a final chunk numbered 0 ends a Mixed Data Set whose data may not be valid.
TEST(UMPTypesData128MdsHeader, ChunkNumber) {
  using midi2::ump::data128::mds_header;
  EXPECT_EQ(mds_header{}.chunk_num(), 0U);
  EXPECT_TRUE(midi2::ump::check(mds_header{}));
  EXPECT_TRUE(midi2::ump::check(mds_header{}.chunks_in_mds(3).chunk_num(1)));
  EXPECT_TRUE(midi2::ump::check(mds_header{}.chunks_in_mds(3).chunk_num(0)));
}
// M2-104-UM section 7.9: a Mixed Data Set ends when the number of this chunk equals the number of chunks, so the
// chunk number can't be larger unless the number of chunks is 0 (unknown).
TEST(UMPTypesData128MdsHeader, ChunkCount) {
  using midi2::ump::data128::mds_header;
  EXPECT_TRUE(midi2::ump::check(mds_header{}.chunks_in_mds(3).chunk_num(3)));
  EXPECT_FALSE(midi2::ump::check(mds_header{}.chunks_in_mds(3).chunk_num(4)));
  EXPECT_TRUE(midi2::ump::check(mds_header{}.chunks_in_mds(0).chunk_num(0xFFFF)));
  EXPECT_TRUE(midi2::ump::check(mds_header{}.chunks_in_mds(0xFFFF).chunk_num(0xFFFF)));
}
// M2-104-UM section 7.2.3.1: the number of ticks per quarter note is 1-65535; 0 is reserved.
TEST(UMPTypesUtilityDeltaClockstampTpqn, TicksPerQuarterNote) {
  using midi2::ump::utility::delta_clockstamp_tpqn;
  EXPECT_EQ(delta_clockstamp_tpqn{}.ticks_pqn(), 1U);
  EXPECT_TRUE(midi2::ump::check(delta_clockstamp_tpqn{}));
  EXPECT_TRUE(midi2::ump::check(delta_clockstamp_tpqn{}.ticks_pqn(0xFFFF)));
  EXPECT_FALSE(midi2::ump::check(delta_clockstamp_tpqn{}.ticks_pqn(0)));
}
// M2-104-UM section 7.1: these UMP Stream messages are always complete in one UMP, so their format must be 0.
TEST(UMPTypesStream, SinglePacketFormat) {
  using midi2::ump::stream::device_identity_notification;
  using midi2::ump::stream::end_of_clip;
  using midi2::ump::stream::endpoint_discovery;
  using midi2::ump::stream::endpoint_info_notification;
  using midi2::ump::stream::function_block_discovery;
  using midi2::ump::stream::function_block_info_notification;
  using midi2::ump::stream::jr_configuration_notification;
  using midi2::ump::stream::jr_configuration_request;
  using midi2::ump::stream::start_of_clip;
  EXPECT_TRUE(midi2::ump::check(endpoint_discovery{}));
  EXPECT_FALSE(midi2::ump::check(endpoint_discovery{}.format(1)));
  EXPECT_FALSE(midi2::ump::check(endpoint_info_notification{}.format(2)));
  EXPECT_FALSE(midi2::ump::check(device_identity_notification{}.format(3)));
  EXPECT_FALSE(midi2::ump::check(jr_configuration_request{}.format(1)));
  EXPECT_FALSE(midi2::ump::check(jr_configuration_notification{}.format(1)));
  EXPECT_FALSE(midi2::ump::check(function_block_discovery{}.format(1)));
  EXPECT_FALSE(midi2::ump::check(function_block_info_notification{}.format(1)));
  EXPECT_FALSE(midi2::ump::check(start_of_clip{}.format(1)));
  EXPECT_FALSE(midi2::ump::check(end_of_clip{}.format(1)));
}
// M2-104-UM section 7.1: names may span several UMPs, so every format is valid.
TEST(UMPTypesStream, MultiPacketFormat) {
  using midi2::ump::stream::endpoint_name_notification;
  using midi2::ump::stream::function_block_name_notification;
  using midi2::ump::stream::product_instance_id_notification;
  EXPECT_TRUE(midi2::ump::check(endpoint_name_notification{}.format(3)));
  EXPECT_TRUE(midi2::ump::check(product_instance_id_notification{}.format(3)));
  EXPECT_TRUE(midi2::ump::check(function_block_name_notification{}.format(3)));
}
// M2-104-UM sections 7.1.7-7.1.9: function blocks are numbered 0-31. 0xFF requests every function block.
TEST(UMPTypesStream, FunctionBlockNumber) {
  using midi2::ump::stream::all_function_blocks;
  using midi2::ump::stream::function_block_discovery;
  using midi2::ump::stream::function_block_info_notification;
  using midi2::ump::stream::function_block_name_notification;
  using midi2::ump::stream::max_function_block;
  EXPECT_TRUE(midi2::ump::check(function_block_discovery{}.block_num(max_function_block)));
  EXPECT_TRUE(midi2::ump::check(function_block_discovery{}.block_num(all_function_blocks)));
  EXPECT_FALSE(midi2::ump::check(function_block_discovery{}.block_num(0x20)));
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}.block_num(max_function_block)));
  EXPECT_FALSE(midi2::ump::check(function_block_info_notification{}.block_num(0x20)));
  EXPECT_TRUE(midi2::ump::check(function_block_name_notification{}.block_num(max_function_block)));
  EXPECT_FALSE(midi2::ump::check(function_block_name_notification{}.block_num(0x20)));
}
// M2-104-UM section 7.1.8: the first group is 0x0-0xF and the number of groups spanned is 1-16.
TEST(UMPTypesStream, FunctionBlockInfoGroups) {
  using midi2::ump::stream::function_block_info_notification;
  EXPECT_EQ(function_block_info_notification{}.num_spanned(), 1U);
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}));
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}.first_group(0xF)));
  EXPECT_FALSE(midi2::ump::check(function_block_info_notification{}.first_group(0x10)));
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}.num_spanned(16)));
  EXPECT_FALSE(midi2::ump::check(function_block_info_notification{}.num_spanned(0)));
  EXPECT_FALSE(midi2::ump::check(function_block_info_notification{}.num_spanned(17)));
}
// M2-104-UM section 6.1.1: the group numbers of a function block are monotonically increasing, so it can't extend
// beyond the last group, 0xF.
TEST(UMPTypesStream, FunctionBlockInfoLastGroup) {
  using midi2::ump::stream::function_block_info_notification;
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}.first_group(0x0).num_spanned(16)));
  EXPECT_FALSE(midi2::ump::check(function_block_info_notification{}.first_group(0x1).num_spanned(16)));
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}.first_group(0x8).num_spanned(8)));
  EXPECT_FALSE(midi2::ump::check(function_block_info_notification{}.first_group(0x8).num_spanned(9)));
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}.first_group(0xF).num_spanned(1)));
  EXPECT_FALSE(midi2::ump::check(function_block_info_notification{}.first_group(0xF).num_spanned(2)));
}
// M2-104-UM section 7.1.8: a function block which represents a MIDI 1.0 port spans exactly one group.
TEST(UMPTypesStream, FunctionBlockInfoMidi1SpansOneGroup) {
  using midi2::ump::stream::function_block_info_notification;
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}.midi1(0).num_spanned(2)));
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}.midi1(1).num_spanned(1)));
  EXPECT_FALSE(midi2::ump::check(function_block_info_notification{}.midi1(1).num_spanned(2)));
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}.midi1(2).num_spanned(1)));
  EXPECT_FALSE(midi2::ump::check(function_block_info_notification{}.midi1(2).num_spanned(16)));
  // 3 is reserved, so the rule doesn't apply.
  EXPECT_TRUE(midi2::ump::check(function_block_info_notification{}.midi1(3).num_spanned(2)));
}

// ump::check() can check the raw words of a message before the message is constructed from them.
TEST(UMPTypesCheckWords, ValidWords) {
  using midi2::ump::flex_data::set_key_signature;
  // Set Key Signature to channel 1: one sharp, tonic note E.
  static constexpr auto words = std::array{std::uint32_t{0xD0000005}, std::uint32_t{0x15000000}, 0U, 0U};
  static_assert(midi2::ump::check<set_key_signature>(words));
  EXPECT_TRUE(midi2::ump::check<set_key_signature>(words));
}
TEST(UMPTypesCheckWords, InvalidFirstWord) {
  using midi2::ump::flex_data::set_key_signature;
  // Address 2 is reserved.
  static constexpr auto words = std::array{std::uint32_t{0xD0200005}, std::uint32_t{0x15000000}, 0U, 0U};
  static_assert(!midi2::ump::check<set_key_signature>(words));
  EXPECT_FALSE(midi2::ump::check<set_key_signature>(words));
}
TEST(UMPTypesCheckWords, InvalidSecondWord) {
  using midi2::ump::flex_data::set_key_signature;
  // A tonic note of 0xF (-1 as a 4-bit two's complement value) is not a valid note.
  static constexpr auto words = std::array{std::uint32_t{0xD0000005}, std::uint32_t{0x1F000000}, 0U, 0U};
  static_assert(!midi2::ump::check<set_key_signature>(words));
  EXPECT_FALSE(midi2::ump::check<set_key_signature>(words));
}
TEST(UMPTypesCheckWords, InvalidFourthWord) {
  using midi2::ump::flex_data::set_chord_name;
  // Set Chord Name to channel 1 with chord tonic E, but a bass note of 0xF, which is not a valid note.
  static constexpr auto words =
      std::array{std::uint32_t{0xD0000006}, std::uint32_t{0x05000000}, 0U, std::uint32_t{0x0F000000}};
  static_assert(!midi2::ump::check<set_chord_name>(words));
  EXPECT_FALSE(midi2::ump::check<set_chord_name>(words));
}
TEST(UMPTypesCheckWords, RuleAcrossWords) {
  using midi2::ump::stream::function_block_info_notification;
  // Function Block Info Notification for a MIDI 1.0 port (word 0) which spans one group (word 1).
  static constexpr auto one_group =
      std::array{std::uint32_t{0xF0110004}, std::uint32_t{0x00010000}, std::uint32_t{0}, std::uint32_t{0}};
  static_assert(midi2::ump::check<function_block_info_notification>(one_group));
  EXPECT_TRUE(midi2::ump::check<function_block_info_notification>(one_group));
  // Each word is valid on its own, but a MIDI 1.0 port can't span two groups.
  static constexpr auto two_groups =
      std::array{std::uint32_t{0xF0110004}, std::uint32_t{0x00020000}, std::uint32_t{0}, std::uint32_t{0}};
  static_assert(!midi2::ump::check<function_block_info_notification>(two_groups));
  EXPECT_FALSE(midi2::ump::check<function_block_info_notification>(two_groups));
}

/// Replaces word \p I of \p message with \p value using the non-const overload of get<>().
/// \tparam I  The index of the word to be replaced.
/// \tparam Message  The type of the UMP message.
/// \param message  The message whose word is to be replaced.
/// \param value  The new value of word \p I.
/// \returns The modified message.
template <std::size_t I, typename Message> constexpr Message set_word(Message message, std::uint32_t const value) {
  get<I>(message) = std::tuple_element_t<I, Message>{value};
  return message;
}

// get<>() can be used in constant expressions. Each message namespace has its own get<>() functions.
static_assert(std::uint32_t{get<0>(midi2::ump::utility::delta_clockstamp_tpqn{}.ticks_pqn(96))} == 0x00300060U);
static_assert(std::uint32_t{get<0>(midi2::ump::system::song_select{}.song(0x12))} == 0x10F31200U);
static_assert(std::uint32_t{get<0>(midi2::ump::m1cvm::note_on{}.velocity(0x40))} == 0x20900040U);
static_assert(std::uint32_t{get<0>(midi2::ump::data64::sysex7_in_1{}.number_of_bytes(6))} == 0x30060000U);
static_assert(std::uint32_t{get<1>(midi2::ump::m2cvm::note_on{}.velocity(0xFFFF))} == 0xFFFF0000U);
static_assert(std::uint32_t{get<1>(midi2::ump::stream::endpoint_discovery{}.filter(0x1F))} == 0x0000001FU);
static_assert(std::uint32_t{get<1>(midi2::ump::flex_data::set_tempo{}.value1(0x02FAF080))} == 0x02FAF080U);
static_assert(std::uint32_t{get<1>(midi2::ump::data128::mds_header{}.chunk_num(1))} == 0x00000001U);
static_assert(std::uint32_t{get<0>(midi2::ump::data128::sysex8_in_1{}.stream_id(0x12))} == 0x50011200U);

static_assert(set_word<0>(midi2::ump::utility::delta_clockstamp_tpqn{}, 0x00300060U).ticks_pqn() == 96U);
static_assert(set_word<0>(midi2::ump::system::song_select{}, 0x10F31200U).song() == 0x12U);
static_assert(set_word<0>(midi2::ump::m1cvm::note_on{}, 0x20900040U).velocity() == 0x40U);
static_assert(set_word<0>(midi2::ump::data64::sysex7_in_1{}, 0x30060000U).number_of_bytes() == 6U);
static_assert(set_word<1>(midi2::ump::m2cvm::note_on{}, 0xFFFF0000U).velocity() == 0xFFFFU);
static_assert(set_word<1>(midi2::ump::stream::endpoint_discovery{}, 0x0000001FU).filter() == 0x1FU);
static_assert(set_word<1>(midi2::ump::flex_data::set_tempo{}, 0x02FAF080U).value1() == 0x02FAF080U);
static_assert(set_word<1>(midi2::ump::data128::mds_header{}, 0x00000001U).chunk_num() == 1U);
static_assert(set_word<0>(midi2::ump::data128::sysex8_in_1{}, 0x50011200U).stream_id() == 0x12U);

static_assert([] {
  auto const [w0, w1] = midi2::ump::m2cvm::note_on{}.velocity(0xFFFF);
  return std::uint32_t{w1};
}() == 0xFFFF0000U);

static_assert(midi2::ump::check(midi2::ump::m2cvm::note_on{}));
static_assert(!midi2::ump::check(midi2::ump::data64::sysex7_in_1{}.number_of_bytes(7)));

// apply() calls the function for each word until it returns true.
static_assert(midi2::ump::apply(midi2::ump::m2cvm::note_on{}.velocity(0xFFFF),
                                [](std::uint32_t const w) { return w == 0xFFFF0000U; }));

// M2-104-UM section 7.5.7: a key signature has up to 7 sharps or 7 flats; -8 means unknown or non-standard.
TEST(UMPTypesFlexDataSetKeySignature, AllSharpsFlatsValuesAreValid) {
  using midi2::ump::flex_data::note;
  using midi2::ump::flex_data::set_key_signature;
  using midi2::ump::flex_data::sharps_flats;
  for (auto v = -8; v <= 7; ++v) {
    auto const sf = static_cast<sharps_flats>(v);
    auto const message = set_key_signature{}.group(0).sharps_flats(sf).tonic_note(note::c);
    EXPECT_TRUE(midi2::ump::check(message)) << "sharps/flats value " << v;
    EXPECT_EQ(message.sharps_flats(), sf);
    EXPECT_EQ(message.sharps_flats_raw(), v);
  }
}

TEST(UMPTypesFlexDataSetChordName, TonicSharpsFlatsOutsideEnumerationIsInvalid) {
  using midi2::ump::flex_data::set_chord_name;
  using midi2::ump::flex_data::sharps_flats;
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): the test needs a value outside the enumeration.
  auto const message = set_chord_name{}.group(0).tonic_sharps_flats(static_cast<sharps_flats>(3));
  EXPECT_FALSE(midi2::ump::check(message));
}

// M2-104-UM section 7.5.8, table 13: the tonic may be double sharp to double flat. Every other value is reserved.
TEST(UMPTypesFlexDataSetChordName, TonicSharpsFlatsDoubleFlatToDoubleSharpAreValid) {
  using midi2::ump::flex_data::note;
  using midi2::ump::flex_data::set_chord_name;
  using midi2::ump::flex_data::sharps_flats;
  for (auto const sf : {sharps_flats::double_flat, sharps_flats::flat, sharps_flats::natural, sharps_flats::sharp,
                        sharps_flats::double_sharp}) {
    SCOPED_TRACE(std::to_underlying(sf));
    EXPECT_TRUE(midi2::ump::check(set_chord_name{}.group(0).tonic_sharps_flats(sf).chord_tonic(note::c)));
  }
}

TEST(UMPTypesFlexDataSetChordName, TonicSharpsFlatsChordTonicIsInvalid) {
  using midi2::ump::flex_data::note;
  using midi2::ump::flex_data::set_chord_name;
  using midi2::ump::flex_data::sharps_flats;
  // -8 means "same as the chord tonic", which is only meaningful for the bass note.
  auto const message = set_chord_name{}.group(0).tonic_sharps_flats(sharps_flats::chord_tonic).chord_tonic(note::c);
  EXPECT_FALSE(midi2::ump::check(message));
}

// M2-104-UM section 7.5.8: a bass sharps/flats value of -8 means that the bass note is the same as the chord tonic.
TEST(UMPTypesFlexDataSetChordName, BassSharpsFlatsChordTonicIsValid) {
  using midi2::ump::flex_data::note;
  using midi2::ump::flex_data::set_chord_name;
  using midi2::ump::flex_data::sharps_flats;
  auto const message = set_chord_name{}
                           .group(0)
                           .chord_tonic(note::c)
                           .bass_sharps_flats(sharps_flats::chord_tonic)
                           .bass_note(note::unknown);
  EXPECT_TRUE(midi2::ump::check(message));
}

// M2-104-UM Figure 51: the low byte of word 0 is option flags (bits 7-2), D (bit 1), S (bit 0).
TEST(UMPTypesM2CVMPerNoteManagement, FlagsAreIndependent) {
  using per_note_management = midi2::ump::m2cvm::per_note_management;
  constexpr per_note_management empty;
  auto const base = std::uint32_t{get<0>(empty)};

  auto const s = per_note_management{}.set_to_default(1);
  EXPECT_EQ(std::uint32_t{get<0>(s)}, base | 0x01U);
  EXPECT_EQ(s.option_flags(), 0U);
  EXPECT_EQ(s.detach(), 0U);

  auto const d = per_note_management{}.detach(1);
  EXPECT_EQ(std::uint32_t{get<0>(d)}, base | 0x02U);
  EXPECT_EQ(d.option_flags(), 0U);
  EXPECT_EQ(d.set_to_default(), 0U);

  auto const o = per_note_management{}.option_flags(0x3F);
  EXPECT_EQ(std::uint32_t{get<0>(o)}, base | 0xFCU);
  EXPECT_EQ(o.detach(), 0U);
  EXPECT_EQ(o.set_to_default(), 0U);
}

TEST(UMPTypesSysex8, AssignIndividually) {
  using sysex8_in_1 = midi2::ump::data128::sysex8_in_1;
  constexpr auto message = sysex8_in_1{}.group(0).number_of_bytes(5).data0(0x7E).data1(0x7F).data2(0x07).data3(0x0D);
  auto message2 = sysex8_in_1{}.group(0).number_of_bytes(5);
  message2[0] = 0x7E;
  message2[1] = 0x7F;
  message2[2] = 0x07;
  message2[3] = 0x0D;
  EXPECT_EQ(message, message2);
}
TEST(UMPTypesSysex8, AllElements) {
  using sysex8_in_1 = midi2::ump::data128::sysex8_in_1;
  constexpr auto message = sysex8_in_1{}
                               .group(0)
                               .number_of_bytes(14)
                               .data0(0x7E)
                               .data1(0x7F)
                               .data2(0x07)
                               .data3(0x0D)
                               .data4(0x01)
                               .data5(0x02)
                               .data6(0x03)
                               .data7(0x04)
                               .data8(0x05)
                               .data9(0x06)
                               .data10(0x07)
                               .data11(0x08)
                               .data12(0x09);
  EXPECT_EQ(message[0], 0x7E);
  EXPECT_EQ(message[1], 0x7F);
  EXPECT_EQ(message[2], 0x07);
  EXPECT_EQ(message[3], 0x0D);
  EXPECT_EQ(message[4], 0x01);
  EXPECT_EQ(message[5], 0x02);
  EXPECT_EQ(message[6], 0x03);
  EXPECT_EQ(message[7], 0x04);
  EXPECT_EQ(message[8], 0x05);
  EXPECT_EQ(message[9], 0x06);
  EXPECT_EQ(message[10], 0x07);
  EXPECT_EQ(message[11], 0x08);
  EXPECT_EQ(message[12], 0x09);
}
TEST(UMPTypesSysex8, InitializerList) {
  using sysex8_in_1 = midi2::ump::data128::sysex8_in_1;
  constexpr auto message = sysex8_in_1{}.group(0).data({0x7E, 0x7F, 0x07, 0x0D});
  ASSERT_EQ(message.number_of_bytes(), 5U);
  ASSERT_EQ(message.size(), 4U);
  EXPECT_EQ(message[0], 0x7E);
  EXPECT_EQ(message[1], 0x7F);
  EXPECT_EQ(message[2], 0x07);
  EXPECT_EQ(message[3], 0x0D);
}
TEST(UMPTypesSysex8, InitializerListMaxLength) {
  using sysex8_in_1 = midi2::ump::data128::sysex8_in_1;
  constexpr auto message =
      sysex8_in_1{}.group(0).data({0x7E, 0x7F, 0x07, 0x0D, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09});
  ASSERT_EQ(message.number_of_bytes(), 14U);
  ASSERT_EQ(message.size(), 13U);
  EXPECT_EQ(message[0], 0x7E);
  EXPECT_EQ(message[1], 0x7F);
  EXPECT_EQ(message[2], 0x07);
  EXPECT_EQ(message[3], 0x0D);
  EXPECT_EQ(message[4], 0x01);
  EXPECT_EQ(message[5], 0x02);
  EXPECT_EQ(message[6], 0x03);
  EXPECT_EQ(message[7], 0x04);
  EXPECT_EQ(message[8], 0x05);
  EXPECT_EQ(message[9], 0x06);
  EXPECT_EQ(message[10], 0x07);
  EXPECT_EQ(message[11], 0x08);
  EXPECT_EQ(message[12], 0x09);
}
TEST(UMPTypesSysex8, IteratorWriteUsingAlgorithm) {
  using testing::ElementsAreArray;
  using sysex8_in_1 = midi2::ump::data128::sysex8_in_1;
  auto message = sysex8_in_1{}.group(0);
  constexpr std::array src{0x1, 0x3, 0x5, 0x7};
  std::ranges::copy(src, message.begin());
  using count_type = sysex8_in_1::word0::number_of_bytes::uinteger;
  message.number_of_bytes(static_cast<count_type>(src.size() + 1U));  // +1 for the stream ID
  EXPECT_THAT(message, ElementsAreArray(src));
}
TEST(UMPTypesSysex8, ReadArray) {
  using sysex8_in_1 = midi2::ump::data128::sysex8_in_1;
  constexpr auto message = sysex8_in_1{}.group(0).number_of_bytes(5).data0(0x7E).data1(0x7F).data2(0x07).data3(0x0D);
  EXPECT_EQ(message[0], 0x7E);
  EXPECT_EQ(message[1], 0x7F);
  EXPECT_EQ(message[2], 0x07);
  EXPECT_EQ(message[3], 0x0D);
  EXPECT_EQ(message[4], 0x00);
  EXPECT_EQ(message[5], 0x00);
  EXPECT_EQ(message[6], 0x00);
  EXPECT_EQ(message[7], 0x00);
  EXPECT_EQ(message[8], 0x00);
  EXPECT_EQ(message[9], 0x00);
  EXPECT_EQ(message[10], 0x00);
  EXPECT_EQ(message[11], 0x00);
  EXPECT_EQ(message[12], 0x00);
}
// M2-104-UM section 7.8: "# of bytes" counts the stream ID as well as the data bytes (1-14). 0 is invalid and 0xF
// aborts the message.
TEST(UMPTypesSysex8, NumberOfBytesIncludesStreamId) {
  using testing::ElementsAre;
  using sysex8_in_1 = midi2::ump::data128::sysex8_in_1;
  constexpr auto message = sysex8_in_1{}.group(0).stream_id(3).number_of_bytes(3).data0(0x11).data1(0x22).data2(0x33);
  EXPECT_EQ(message.size(), 2U);
  EXPECT_FALSE(message.empty());
  EXPECT_THAT(message, ElementsAre(0x11, 0x22));
}
TEST(UMPTypesSysex8, StreamIdOnlyIsEmpty) {
  using sysex8_end = midi2::ump::data128::sysex8_end;
  constexpr auto message = sysex8_end{}.group(0).number_of_bytes(1);
  EXPECT_EQ(message.size(), 0U);
  EXPECT_TRUE(message.empty());
  EXPECT_EQ(message.begin(), message.end());
}
TEST(UMPTypesSysex8, InvalidAndAbortCountsAreEmpty) {
  using sysex8_end = midi2::ump::data128::sysex8_end;
  EXPECT_TRUE(sysex8_end{}.group(0).number_of_bytes(0).empty());
  EXPECT_TRUE(sysex8_end{}.group(0).number_of_bytes(0xF).empty());
}
TEST(UMPTypesSysex8, DataFromRangeSetsNumberOfBytes) {
  using sysex8_in_1 = midi2::ump::data128::sysex8_in_1;
  constexpr std::array src{0x01, 0x02, 0x03};
  auto const message = sysex8_in_1{}.group(0).data(src);
  EXPECT_EQ(message.number_of_bytes(), 4U);
  EXPECT_EQ(message.size(), 3U);
  auto const message2 = sysex8_in_1{}.group(0).data(src.begin(), src.end());
  EXPECT_EQ(message2.number_of_bytes(), 4U);
  EXPECT_EQ(message2.size(), 3U);
}
TEST(UMPTypesSysex8, DataFromRangeWithProjection) {
  using sysex8_in_1 = midi2::ump::data128::sysex8_in_1;
  constexpr std::array src{std::byte{0x01}, std::byte{0x02}, std::byte{0xFF}};
  auto const message =
      sysex8_in_1{}.group(0).data(src, [](std::byte const b) { return std::to_integer<std::uint8_t>(b); });
  EXPECT_EQ(message.number_of_bytes(), 4U);
  ASSERT_EQ(message.size(), 3U);
  EXPECT_EQ(message[0], 0x01U);
  EXPECT_EQ(message[1], 0x02U);
  EXPECT_EQ(message[2], 0xFFU);
}

TEST(UMPTypesTextCommon, InitializerList) {
  using text_common = midi2::ump::flex_data::text_common;
  constexpr auto message = text_common{}.group(0).data({'a', 'b', 'c', 'd'});
  ASSERT_EQ(message.number_of_bytes(), 4U);
#if defined(MIDI2_TEXT_COMMON_STRING) && MIDI2_TEXT_COMMON_STRING
  EXPECT_EQ(message.str(), u8"abcd");
#endif
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], 'c');
  EXPECT_EQ(message[3], 'd');
  EXPECT_EQ(message[4], '\0');
  EXPECT_EQ(message[5], '\0');
  EXPECT_EQ(message[6], '\0');
  EXPECT_EQ(message[7], '\0');
  EXPECT_EQ(message[8], '\0');
  EXPECT_EQ(message[9], '\0');
  EXPECT_EQ(message[10], '\0');
  EXPECT_EQ(message[11], '\0');
}
TEST(UMPTypesTextCommon, InitializerListMaxLength) {
  using text_common = midi2::ump::flex_data::text_common;
  constexpr auto message = text_common{}.group(0).data({'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l'});
  EXPECT_EQ(message.number_of_bytes(), 12U);
#if defined(MIDI2_TEXT_COMMON_STRING) && MIDI2_TEXT_COMMON_STRING
  EXPECT_EQ(message.str(), u8"abcdefghijkl");
#endif
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], 'c');
  EXPECT_EQ(message[3], 'd');
  EXPECT_EQ(message[4], 'e');
  EXPECT_EQ(message[5], 'f');
  EXPECT_EQ(message[6], 'g');
  EXPECT_EQ(message[7], 'h');
  EXPECT_EQ(message[8], 'i');
  EXPECT_EQ(message[9], 'j');
  EXPECT_EQ(message[10], 'k');
  EXPECT_EQ(message[11], 'l');
}
// data(u8string_view) must copy only the characters in the view: a string_view isn't null-terminated.
TEST(UMPTypesTextCommon, DataFromStringViewStopsAtEndOfView) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using text_common = midi2::ump::flex_data::text_common;
  // A const lvalue selects the data(std::u8string_view const&) overload rather than the range overload.
  constexpr auto view = u8"abcdef"sv.substr(0, 2);
  auto const message = text_common{}.group(0).data(view);
  EXPECT_EQ(message.size(), 2U);
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], '\0');
}
TEST(UMPTypesTextCommon, DataFromRangeWithProjection) {
  using text_common = midi2::ump::flex_data::text_common;
  constexpr std::array src{std::byte{'a'}, std::byte{'b'}};
  auto const message = text_common{}.group(0).data(
      src, [](std::byte const b) { return static_cast<char8_t>(std::to_integer<std::uint8_t>(b)); });
  EXPECT_EQ(message.size(), 2U);
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], '\0');
}
TEST(UMPTypesTextCommon, DataFromStringViewOfUnterminatedArray) {
  using text_common = midi2::ump::flex_data::text_common;
  // Evaluating in a constant expression means that a read past the end of the array fails to compile.
  static constexpr std::array<char8_t, 3> chars{u8'x', u8'y', u8'z'};
  static constexpr std::u8string_view view{chars.data(), chars.size()};
  auto const message = text_common{}.group(0).data(view);
  EXPECT_EQ(message.size(), 3U);
  EXPECT_EQ(message[2], 'z');
}
TEST(UMPTypesTextCommon, DataFromStringViewTruncatesAtMaxSize) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using text_common = midi2::ump::flex_data::text_common;
  constexpr auto view = u8"abcdefghijklmn"sv;
  auto const message = text_common{}.group(0).data(view);
  EXPECT_EQ(message.size(), 12U);
  EXPECT_EQ(message[11], 'l');
}

TEST(UMPTypesTextCommon, DataSetByIteratorSentinel) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using text_common = midi2::ump::flex_data::text_common;
  constexpr auto str = u8"hello"sv;
  constexpr auto message = text_common{}.group(0).data(std::begin(str), std::end(str));
  ASSERT_EQ(message.number_of_bytes(), 5U);
#if defined(MIDI2_TEXT_COMMON_STRING) && MIDI2_TEXT_COMMON_STRING
  EXPECT_EQ(message.str(), str);
#endif
  EXPECT_EQ(message[0], 'h');
  EXPECT_EQ(message[1], 'e');
  EXPECT_EQ(message[2], 'l');
  EXPECT_EQ(message[3], 'l');
  EXPECT_EQ(message[4], 'o');
  EXPECT_EQ(message[5], '\0');
  EXPECT_EQ(message[6], '\0');
  EXPECT_EQ(message[7], '\0');
  EXPECT_EQ(message[8], '\0');
  EXPECT_EQ(message[9], '\0');
  EXPECT_EQ(message[10], '\0');
  EXPECT_EQ(message[11], '\0');
}
TEST(UMPTypesTextCommon, IteratorWriteUsingAlgorithm) {
  using testing::ElementsAreArray;
  using text_common = midi2::ump::flex_data::text_common;
  auto message = text_common{}.group(0);
  constexpr std::array src{'a', 'b', 'c', 'd'};
  std::ranges::copy(src, message.begin());
  EXPECT_THAT(message, ElementsAreArray(src));
#if defined(MIDI2_TEXT_COMMON_STRING) && MIDI2_TEXT_COMMON_STRING
  EXPECT_EQ(message.str(), u8"abcd");
#endif
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], 'c');
  EXPECT_EQ(message[3], 'd');
  EXPECT_EQ(message[4], '\0');
  EXPECT_EQ(message[5], '\0');
  EXPECT_EQ(message[6], '\0');
  EXPECT_EQ(message[7], '\0');
  EXPECT_EQ(message[8], '\0');
  EXPECT_EQ(message[9], '\0');
  EXPECT_EQ(message[10], '\0');
  EXPECT_EQ(message[11], '\0');
}
TEST(UMPTypesTextCommon, IteratorWriteUsingAlgorithmMaxLength) {
  using testing::ElementsAreArray;
  using text_common = midi2::ump::flex_data::text_common;
  auto message = text_common{}.group(0);
  constexpr std::array src{'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l'};
  std::ranges::copy(src, message.begin());
  EXPECT_THAT(message, ElementsAreArray(src));
#if defined(MIDI2_TEXT_COMMON_STRING) && MIDI2_TEXT_COMMON_STRING
  EXPECT_EQ(message.str(), u8"abcdefghijkl");
#endif
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], 'c');
  EXPECT_EQ(message[3], 'd');
  EXPECT_EQ(message[4], 'e');
  EXPECT_EQ(message[5], 'f');
  EXPECT_EQ(message[6], 'g');
  EXPECT_EQ(message[7], 'h');
  EXPECT_EQ(message[8], 'i');
  EXPECT_EQ(message[9], 'j');
  EXPECT_EQ(message[10], 'k');
  EXPECT_EQ(message[11], 'l');
}
TEST(UMPTypesTextCommon, MaxSize) {
  EXPECT_EQ(midi2::ump::flex_data::text_common{}.max_size(), 12U);
}
TEST(UMPTypesTextCommon, ReadArray) {
  using text_common = midi2::ump::flex_data::text_common;
  auto message = text_common{}.group(0).data({'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l'});
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], 'c');
  EXPECT_EQ(message[3], 'd');
  EXPECT_EQ(message[4], 'e');
  EXPECT_EQ(message[5], 'f');
  EXPECT_EQ(message[6], 'g');
  EXPECT_EQ(message[7], 'h');
  EXPECT_EQ(message[8], 'i');
  EXPECT_EQ(message[9], 'j');
  EXPECT_EQ(message[10], 'k');
  EXPECT_EQ(message[11], 'l');
  message.data({'a', 'b'});
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], '\0');
  EXPECT_EQ(message[3], '\0');
  EXPECT_EQ(message[4], '\0');
  EXPECT_EQ(message[5], '\0');
  EXPECT_EQ(message[6], '\0');
  EXPECT_EQ(message[7], '\0');
  EXPECT_EQ(message[8], '\0');
  EXPECT_EQ(message[9], '\0');
  EXPECT_EQ(message[10], '\0');
  EXPECT_EQ(message[11], '\0');
}
#if defined(MIDI2_TEXT_COMMON_STRING) && MIDI2_TEXT_COMMON_STRING
TEST(UMPTypesTextCommon, String) {
  using text_common = midi2::ump::flex_data::text_common;
  constexpr auto message = text_common{}.group(0).data({'a', 'b', 'c', 'd', 'e', 'f', 'g'});
  EXPECT_EQ(message.str(), u8"abcdefg");
}
#endif  // MIDI2_TEXT_COMMON_STRING
TEST(UMPTypesTextCommon, FromStringView) {
  using text_common = midi2::ump::flex_data::text_common;
  auto message = text_common{}.group(0).data("abcdefg");
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], 'c');
  EXPECT_EQ(message[3], 'd');
  EXPECT_EQ(message[4], 'e');
  EXPECT_EQ(message[5], 'f');
  EXPECT_EQ(message[6], 'g');
  EXPECT_EQ(message[7], '\0');
  EXPECT_EQ(message[8], '\0');
  EXPECT_EQ(message[9], '\0');
  EXPECT_EQ(message[10], '\0');
  EXPECT_EQ(message[11], '\0');
  message.data("ab");
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], '\0');
  EXPECT_EQ(message[3], '\0');
  EXPECT_EQ(message[4], '\0');
  EXPECT_EQ(message[5], '\0');
  EXPECT_EQ(message[6], '\0');
  EXPECT_EQ(message[7], '\0');
  EXPECT_EQ(message[8], '\0');
  EXPECT_EQ(message[9], '\0');
  EXPECT_EQ(message[10], '\0');
  EXPECT_EQ(message[11], '\0');
}
TEST(UMPTypesTextCommon, FromStringTooLong) {
  using text_common = midi2::ump::flex_data::text_common;
  auto message = text_common{}.group(0).data("abcdefghijklmnopqrstuvwxyz");
  EXPECT_EQ(message[0], 'a');
  EXPECT_EQ(message[1], 'b');
  EXPECT_EQ(message[2], 'c');
  EXPECT_EQ(message[3], 'd');
  EXPECT_EQ(message[4], 'e');
  EXPECT_EQ(message[5], 'f');
  EXPECT_EQ(message[6], 'g');
  EXPECT_EQ(message[7], 'h');
  EXPECT_EQ(message[8], 'i');
  EXPECT_EQ(message[9], 'j');
  EXPECT_EQ(message[10], 'k');
  EXPECT_EQ(message[11], 'l');
}

TEST(UMPTypesEndpointName, MaxSize) {
  EXPECT_EQ(midi2::ump::stream::endpoint_name_notification{}.max_size(), 14U);
}
TEST(UMPTypesEndpointName, DefaultIsEmpty) {
  constexpr auto message = midi2::ump::stream::endpoint_name_notification{};
  EXPECT_TRUE(message.empty());
  EXPECT_EQ(message.size(), 0U);
  EXPECT_EQ(message.begin(), message.end());
}
TEST(UMPTypesEndpointName, InitializerList) {
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  constexpr auto message = endpoint_name_notification{}.name({'a', 'b', 'c'});
  EXPECT_FALSE(message.empty());
  ASSERT_EQ(message.size(), 3U);
  EXPECT_EQ(message[0], u8'a');
  EXPECT_EQ(message[1], u8'b');
  EXPECT_EQ(message[2], u8'c');
  for (auto index = std::size_t{3}; index < message.max_size(); ++index) {
    EXPECT_EQ(message[index], u8'\0') << "index " << index;
  }
}
// The name bytes are, in order, the fields name1 to name14 which are spread across all four words.
TEST(UMPTypesEndpointName, InitializerListMaxLength) {
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  constexpr auto message =
      endpoint_name_notification{}.name({'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n'});
  EXPECT_EQ(message.size(), 14U);
  EXPECT_EQ(message.name1(), 'a');
  EXPECT_EQ(message.name2(), 'b');
  EXPECT_EQ(message.name3(), 'c');
  EXPECT_EQ(message.name6(), 'f');
  EXPECT_EQ(message.name7(), 'g');
  EXPECT_EQ(message.name10(), 'j');
  EXPECT_EQ(message.name11(), 'k');
  EXPECT_EQ(message.name14(), 'n');
  EXPECT_EQ(std::uint32_t{get<0>(message)} & 0xFFFFU, 0x6162U);
  EXPECT_EQ(std::uint32_t{get<1>(message)}, 0x63646566U);
  EXPECT_EQ(std::uint32_t{get<2>(message)}, 0x6768696AU);
  EXPECT_EQ(std::uint32_t{get<3>(message)}, 0x6B6C6D6EU);
}
TEST(UMPTypesEndpointName, NameFromRange) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  auto const message = endpoint_name_notification{}.name(u8"Demo"sv);
  ASSERT_EQ(message.size(), 4U);
  EXPECT_TRUE(std::ranges::equal(message, u8"Demo"sv));
}
TEST(UMPTypesEndpointName, NameFromRangeTruncatesAtMaxSize) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  auto const message = endpoint_name_notification{}.name(u8"abcdefghijklmnopqrstuvwxyz"sv);
  ASSERT_EQ(message.size(), 14U);
  EXPECT_TRUE(std::ranges::equal(message, u8"abcdefghijklmn"sv));
}
TEST(UMPTypesEndpointName, NameFromRangeWithProjection) {
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  constexpr std::array src{std::byte{'x'}, std::byte{'y'}};
  auto const message = endpoint_name_notification{}.name(
      src, [](std::byte const b) { return static_cast<char8_t>(std::to_integer<std::uint8_t>(b)); });
  ASSERT_EQ(message.size(), 2U);
  EXPECT_EQ(message[0], u8'x');
  EXPECT_EQ(message[1], u8'y');
}
TEST(UMPTypesEndpointName, NameFromTransformedRange) {
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  constexpr std::array src{'A', 'B', 'C'};
  auto const message =
      endpoint_name_notification{}.name(src | std::views::transform([](char const c) { return c + ('a' - 'A'); }));
  ASSERT_EQ(message.size(), 3U);
  EXPECT_EQ(message[0], u8'a');
  EXPECT_EQ(message[2], u8'c');
}
TEST(UMPTypesEndpointName, NameSetByIteratorSentinel) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  constexpr auto str = u8"hello"sv;
  auto const message = endpoint_name_notification{}.name(std::begin(str), std::end(str));
  ASSERT_EQ(message.size(), 5U);
  EXPECT_TRUE(std::ranges::equal(message, str));
}
// The const iterators read the bytes and the non-const iterators can change them.
TEST(UMPTypesEndpointName, Iterators) {
  using testing::ElementsAre;
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  auto message = endpoint_name_notification{}.name({'a', 'b', 'c'});
  EXPECT_EQ(std::distance(message.cbegin(), message.cend()), 3);
  EXPECT_THAT(std::ranges::subrange(message.cbegin(), message.cend()), ElementsAre(u8'a', u8'b', u8'c'));
  EXPECT_EQ(std::distance(message.begin(), message.end()), 3);
  std::ranges::fill(message, u8'x');
  EXPECT_THAT(message, ElementsAre(u8'x', u8'x', u8'x'));
}
// Setting a shorter name zeroes the bytes left over from a longer one.
TEST(UMPTypesEndpointName, ShorterNameClearsTheRest) {
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  auto message =
      endpoint_name_notification{}.name({'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n'});
  message.name({'x', 'y'});
  ASSERT_EQ(message.size(), 2U);
  EXPECT_EQ(message[0], u8'x');
  EXPECT_EQ(message[1], u8'y');
  for (auto index = std::size_t{2}; index < message.max_size(); ++index) {
    EXPECT_EQ(message[index], u8'\0') << "index " << index;
  }
}
// Setting the name leaves the other fields alone.
TEST(UMPTypesEndpointName, NameKeepsFormat) {
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  auto const message = endpoint_name_notification{}.format(0x1).name({'a'});
  EXPECT_EQ(message.format(), 0x1U);
  EXPECT_EQ(message.name1(), 'a');
}
TEST(UMPTypesEndpointName, IndexedName) {
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  auto message = endpoint_name_notification{};
  message.name(0, u8'p').name(13, u8'q');
  EXPECT_EQ(message.name(0), u8'p');
  EXPECT_EQ(message.name1(), 'p');
  EXPECT_EQ(message.name(13), u8'q');
  EXPECT_EQ(message.name14(), 'q');
}
TEST(UMPTypesEndpointName, SubscriptWrite) {
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  auto message = endpoint_name_notification{};
  message[0] = u8'h';
  message[1] = u8'i';
  message[1] = message[0];
  EXPECT_EQ(message.size(), 2U);
  EXPECT_EQ(message.name1(), 'h');
  EXPECT_EQ(message.name2(), 'h');
  auto const& cmessage = message;
  EXPECT_EQ(cmessage[0], u8'h');
}
TEST(UMPTypesEndpointName, IteratorWriteUsingAlgorithm) {
  using testing::ElementsAreArray;
  using endpoint_name_notification = midi2::ump::stream::endpoint_name_notification;
  auto message = endpoint_name_notification{};
  constexpr std::array src{u8'a', u8'b', u8'c', u8'd'};
  std::ranges::copy(src, message.begin());
  EXPECT_THAT(message, ElementsAreArray(src));
}

TEST(UMPTypesProductInstanceId, MaxSize) {
  EXPECT_EQ(midi2::ump::stream::product_instance_id_notification{}.max_size(), 14U);
}
TEST(UMPTypesProductInstanceId, DefaultIsEmpty) {
  constexpr auto message = midi2::ump::stream::product_instance_id_notification{};
  EXPECT_TRUE(message.empty());
  EXPECT_EQ(message.size(), 0U);
  EXPECT_EQ(message.begin(), message.end());
}
TEST(UMPTypesProductInstanceId, InitializerList) {
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  constexpr auto message = product_instance_id_notification{}.pid({'a', 'b', 'c'});
  EXPECT_FALSE(message.empty());
  ASSERT_EQ(message.size(), 3U);
  EXPECT_EQ(message[0], u8'a');
  EXPECT_EQ(message[1], u8'b');
  EXPECT_EQ(message[2], u8'c');
  for (auto index = std::size_t{3}; index < message.max_size(); ++index) {
    EXPECT_EQ(message[index], u8'\0') << "index " << index;
  }
}
// The ID bytes are, in order, the fields pid1 to pid14 which are spread across all four words.
TEST(UMPTypesProductInstanceId, InitializerListMaxLength) {
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  constexpr auto message =
      product_instance_id_notification{}.pid({'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n'});
  EXPECT_EQ(message.size(), 14U);
  EXPECT_EQ(message.pid1(), 'a');
  EXPECT_EQ(message.pid2(), 'b');
  EXPECT_EQ(message.pid3(), 'c');
  EXPECT_EQ(message.pid6(), 'f');
  EXPECT_EQ(message.pid7(), 'g');
  EXPECT_EQ(message.pid10(), 'j');
  EXPECT_EQ(message.pid11(), 'k');
  EXPECT_EQ(message.pid14(), 'n');
  EXPECT_EQ(std::uint32_t{get<0>(message)} & 0xFFFFU, 0x6162U);
  EXPECT_EQ(std::uint32_t{get<1>(message)}, 0x63646566U);
  EXPECT_EQ(std::uint32_t{get<2>(message)}, 0x6768696AU);
  EXPECT_EQ(std::uint32_t{get<3>(message)}, 0x6B6C6D6EU);
}
TEST(UMPTypesProductInstanceId, PidFromRange) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  auto const message = product_instance_id_notification{}.pid(u8"midi2lib-0001"sv);
  ASSERT_EQ(message.size(), 13U);
  EXPECT_TRUE(std::ranges::equal(message, u8"midi2lib-0001"sv));
}
TEST(UMPTypesProductInstanceId, PidFromRangeTruncatesAtMaxSize) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  auto const message = product_instance_id_notification{}.pid(u8"abcdefghijklmnopqrstuvwxyz"sv);
  ASSERT_EQ(message.size(), 14U);
  EXPECT_TRUE(std::ranges::equal(message, u8"abcdefghijklmn"sv));
}
TEST(UMPTypesProductInstanceId, PidFromRangeWithProjection) {
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  constexpr std::array src{std::byte{'x'}, std::byte{'y'}};
  auto const message = product_instance_id_notification{}.pid(
      src, [](std::byte const b) { return static_cast<char8_t>(std::to_integer<std::uint8_t>(b)); });
  ASSERT_EQ(message.size(), 2U);
  EXPECT_EQ(message[0], u8'x');
  EXPECT_EQ(message[1], u8'y');
}
TEST(UMPTypesProductInstanceId, PidFromTransformedRange) {
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  constexpr std::array src{'A', 'B', 'C'};
  auto const message =
      product_instance_id_notification{}.pid(src | std::views::transform([](char const c) { return c + ('a' - 'A'); }));
  ASSERT_EQ(message.size(), 3U);
  EXPECT_EQ(message[0], u8'a');
  EXPECT_EQ(message[2], u8'c');
}
TEST(UMPTypesProductInstanceId, PidSetByIteratorSentinel) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  constexpr auto str = u8"hello"sv;
  auto const message = product_instance_id_notification{}.pid(std::begin(str), std::end(str));
  ASSERT_EQ(message.size(), 5U);
  EXPECT_TRUE(std::ranges::equal(message, str));
}
// The const iterators read the bytes and the non-const iterators can change them.
TEST(UMPTypesProductInstanceId, Iterators) {
  using testing::ElementsAre;
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  auto message = product_instance_id_notification{}.pid({'a', 'b', 'c'});
  EXPECT_EQ(std::distance(message.cbegin(), message.cend()), 3);
  EXPECT_THAT(std::ranges::subrange(message.cbegin(), message.cend()), ElementsAre(u8'a', u8'b', u8'c'));
  EXPECT_EQ(std::distance(message.begin(), message.end()), 3);
  std::ranges::fill(message, u8'x');
  EXPECT_THAT(message, ElementsAre(u8'x', u8'x', u8'x'));
}
// Setting a shorter ID zeroes the bytes left over from a longer one.
TEST(UMPTypesProductInstanceId, ShorterPidClearsTheRest) {
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  auto message =
      product_instance_id_notification{}.pid({'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n'});
  message.pid({'x', 'y'});
  ASSERT_EQ(message.size(), 2U);
  EXPECT_EQ(message[0], u8'x');
  EXPECT_EQ(message[1], u8'y');
  for (auto index = std::size_t{2}; index < message.max_size(); ++index) {
    EXPECT_EQ(message[index], u8'\0') << "index " << index;
  }
}
// Setting the ID leaves the other fields alone.
TEST(UMPTypesProductInstanceId, PidKeepsFormat) {
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  auto const message = product_instance_id_notification{}.format(0x1).pid({'a'});
  EXPECT_EQ(message.format(), 0x1U);
  EXPECT_EQ(message.pid1(), 'a');
}
TEST(UMPTypesProductInstanceId, IndexedPid) {
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  auto message = product_instance_id_notification{};
  message.pid(0, u8'p').pid(13, u8'q');
  EXPECT_EQ(message.pid(0), u8'p');
  EXPECT_EQ(message.pid1(), 'p');
  EXPECT_EQ(message.pid(13), u8'q');
  EXPECT_EQ(message.pid14(), 'q');
}
TEST(UMPTypesProductInstanceId, SubscriptWrite) {
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  auto message = product_instance_id_notification{};
  message[0] = u8'h';
  message[1] = u8'i';
  message[1] = message[0];
  EXPECT_EQ(message.size(), 2U);
  EXPECT_EQ(message.pid1(), 'h');
  EXPECT_EQ(message.pid2(), 'h');
  auto const& cmessage = message;
  EXPECT_EQ(cmessage[0], u8'h');
}
TEST(UMPTypesProductInstanceId, IteratorWriteUsingAlgorithm) {
  using testing::ElementsAreArray;
  using product_instance_id_notification = midi2::ump::stream::product_instance_id_notification;
  auto message = product_instance_id_notification{};
  constexpr std::array src{u8'a', u8'b', u8'c', u8'd'};
  std::ranges::copy(src, message.begin());
  EXPECT_THAT(message, ElementsAreArray(src));
}

TEST(UMPTypesFunctionBlockName, MaxSize) {
  EXPECT_EQ(midi2::ump::stream::function_block_name_notification{}.max_size(), 13U);
}
TEST(UMPTypesFunctionBlockName, DefaultIsEmpty) {
  constexpr auto message = midi2::ump::stream::function_block_name_notification{};
  EXPECT_TRUE(message.empty());
  EXPECT_EQ(message.size(), 0U);
  EXPECT_EQ(message.begin(), message.end());
}
TEST(UMPTypesFunctionBlockName, InitializerList) {
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  constexpr auto message = function_block_name_notification{}.name({'a', 'b', 'c'});
  EXPECT_FALSE(message.empty());
  ASSERT_EQ(message.size(), 3U);
  EXPECT_EQ(message[0], u8'a');
  EXPECT_EQ(message[1], u8'b');
  EXPECT_EQ(message[2], u8'c');
  for (auto index = std::size_t{3}; index < message.max_size(); ++index) {
    EXPECT_EQ(message[index], u8'\0') << "index " << index;
  }
}
// The name bytes are, in order, the fields name0 to name12 which follow block_num and fill the rest of the words.
TEST(UMPTypesFunctionBlockName, InitializerListMaxLength) {
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  constexpr auto message =
      function_block_name_notification{}.name({'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm'});
  EXPECT_EQ(message.size(), 13U);
  EXPECT_EQ(message.name0(), 'a');
  EXPECT_EQ(message.name1(), 'b');
  EXPECT_EQ(message.name4(), 'e');
  EXPECT_EQ(message.name5(), 'f');
  EXPECT_EQ(message.name8(), 'i');
  EXPECT_EQ(message.name9(), 'j');
  EXPECT_EQ(message.name12(), 'm');
  EXPECT_EQ(std::uint32_t{get<0>(message)} & 0xFFFFU, 0x0061U);
  EXPECT_EQ(std::uint32_t{get<1>(message)}, 0x62636465U);
  EXPECT_EQ(std::uint32_t{get<2>(message)}, 0x66676869U);
  EXPECT_EQ(std::uint32_t{get<3>(message)}, 0x6A6B6C6DU);
}
TEST(UMPTypesFunctionBlockName, NameFromRange) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  auto const message = function_block_name_notification{}.name(u8"Demo"sv);
  ASSERT_EQ(message.size(), 4U);
  EXPECT_TRUE(std::ranges::equal(message, u8"Demo"sv));
}
TEST(UMPTypesFunctionBlockName, NameFromRangeTruncatesAtMaxSize) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  auto const message = function_block_name_notification{}.name(u8"abcdefghijklmnopqrstuvwxyz"sv);
  ASSERT_EQ(message.size(), 13U);
  EXPECT_TRUE(std::ranges::equal(message, u8"abcdefghijklm"sv));
}
TEST(UMPTypesFunctionBlockName, NameFromRangeWithProjection) {
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  constexpr std::array src{std::byte{'x'}, std::byte{'y'}};
  auto const message = function_block_name_notification{}.name(
      src, [](std::byte const b) { return static_cast<char8_t>(std::to_integer<std::uint8_t>(b)); });
  ASSERT_EQ(message.size(), 2U);
  EXPECT_EQ(message[0], u8'x');
  EXPECT_EQ(message[1], u8'y');
}
TEST(UMPTypesFunctionBlockName, NameFromTransformedRange) {
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  constexpr std::array src{'A', 'B', 'C'};
  auto const message = function_block_name_notification{}.name(
      src | std::views::transform([](char const c) { return c + ('a' - 'A'); }));
  ASSERT_EQ(message.size(), 3U);
  EXPECT_EQ(message[0], u8'a');
  EXPECT_EQ(message[2], u8'c');
}
TEST(UMPTypesFunctionBlockName, NameSetByIteratorSentinel) {
  // NOLINTNEXTLINE(google-build-using-namespace)
  using namespace std::literals::string_view_literals;
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  constexpr auto str = u8"hello"sv;
  auto const message = function_block_name_notification{}.name(std::begin(str), std::end(str));
  ASSERT_EQ(message.size(), 5U);
  EXPECT_TRUE(std::ranges::equal(message, str));
}
// The const iterators read the bytes and the non-const iterators can change them.
TEST(UMPTypesFunctionBlockName, Iterators) {
  using testing::ElementsAre;
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  auto message = function_block_name_notification{}.name({'a', 'b', 'c'});
  EXPECT_EQ(std::distance(message.cbegin(), message.cend()), 3);
  EXPECT_THAT(std::ranges::subrange(message.cbegin(), message.cend()), ElementsAre(u8'a', u8'b', u8'c'));
  EXPECT_EQ(std::distance(message.begin(), message.end()), 3);
  std::ranges::fill(message, u8'x');
  EXPECT_THAT(message, ElementsAre(u8'x', u8'x', u8'x'));
}
// Setting a shorter name zeroes the bytes left over from a longer one.
TEST(UMPTypesFunctionBlockName, ShorterNameClearsTheRest) {
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  auto message =
      function_block_name_notification{}.name({'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm'});
  message.name({'x', 'y'});
  ASSERT_EQ(message.size(), 2U);
  EXPECT_EQ(message[0], u8'x');
  EXPECT_EQ(message[1], u8'y');
  for (auto index = std::size_t{2}; index < message.max_size(); ++index) {
    EXPECT_EQ(message[index], u8'\0') << "index " << index;
  }
}
// Setting the name leaves the other fields alone.
TEST(UMPTypesFunctionBlockName, NameKeepsOtherFields) {
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  auto const message = function_block_name_notification{}.format(0x1).block_num(0x7F).name({'a'});
  EXPECT_EQ(message.format(), 0x1U);
  EXPECT_EQ(message.block_num(), 0x7FU);
  EXPECT_EQ(message.name0(), 'a');
}
TEST(UMPTypesFunctionBlockName, IndexedName) {
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  auto message = function_block_name_notification{};
  message.name(0, u8'p').name(12, u8'q');
  EXPECT_EQ(message.name(0), u8'p');
  EXPECT_EQ(message.name0(), 'p');
  EXPECT_EQ(message.name(12), u8'q');
  EXPECT_EQ(message.name12(), 'q');
}
TEST(UMPTypesFunctionBlockName, SubscriptWrite) {
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  auto message = function_block_name_notification{};
  message[0] = u8'h';
  message[1] = u8'i';
  message[1] = message[0];
  EXPECT_EQ(message.size(), 2U);
  EXPECT_EQ(message.name0(), 'h');
  EXPECT_EQ(message.name1(), 'h');
  auto const& cmessage = message;
  EXPECT_EQ(cmessage[0], u8'h');
}
TEST(UMPTypesFunctionBlockName, IteratorWriteUsingAlgorithm) {
  using testing::ElementsAreArray;
  using function_block_name_notification = midi2::ump::stream::function_block_name_notification;
  auto message = function_block_name_notification{};
  constexpr std::array src{u8'a', u8'b', u8'c', u8'd'};
  std::ranges::copy(src, message.begin());
  EXPECT_THAT(message, ElementsAreArray(src));
}

TEST(UMPTypesEndpointDiscovery, FilterRequests) {
  using endpoint_discovery = midi2::ump::stream::endpoint_discovery;
  using enum endpoint_discovery::filter_mask;
  auto const message =
      endpoint_discovery{}.filter(std::to_underlying(device_identity) | std::to_underlying(endpoint_name));
  EXPECT_FALSE(message.filter_requests(endpoint_info));
  EXPECT_TRUE(message.filter_requests(device_identity));
  EXPECT_TRUE(message.filter_requests(endpoint_name));
  EXPECT_FALSE(message.filter_requests(product_instance));
  EXPECT_FALSE(message.filter_requests(stream_configuration));
}
TEST(UMPTypesFunctionBlockDiscovery, FilterRequests) {
  using function_block_discovery = midi2::ump::stream::function_block_discovery;
  using enum function_block_discovery::filter_mask;
  auto const info_only = function_block_discovery{}.filter(std::to_underlying(info));
  EXPECT_TRUE(info_only.filter_requests(info));
  EXPECT_FALSE(info_only.filter_requests(name));
  auto const both = function_block_discovery{}.filter(std::to_underlying(info) | std::to_underlying(name));
  EXPECT_TRUE(both.filter_requests(info));
  EXPECT_TRUE(both.filter_requests(name));
}

TEST(UMPTypesDeviceIdentity, IndexedSwRevision) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  auto message = device_identity_notification{};
  message.sw_revision(0, 0x01).sw_revision(1, 0x02).sw_revision(2, 0x03).sw_revision(3, 0x7F);
  EXPECT_EQ(message.sw_revision(0), 0x01U);
  EXPECT_EQ(message.sw_revision(1), 0x02U);
  EXPECT_EQ(message.sw_revision(2), 0x03U);
  EXPECT_EQ(message.sw_revision(3), 0x7FU);
  EXPECT_EQ(message.sw_revision_1(), 0x01U);
  EXPECT_EQ(message.sw_revision_2(), 0x02U);
  EXPECT_EQ(message.sw_revision_3(), 0x03U);
  EXPECT_EQ(message.sw_revision_4(), 0x7FU);
  EXPECT_EQ(std::uint32_t{get<3>(message)}, 0x0102037FU);
}
TEST(UMPTypesDeviceIdentity, SwRevisionInitializerList) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  constexpr auto message = device_identity_notification{}.sw_revision({1, 2, 3, 4});
  EXPECT_THAT(message.sw_revision(), testing::ElementsAre(1, 2, 3, 4));
}
// Bytes which are not given a value are set to zero, even if they held a value before.
TEST(UMPTypesDeviceIdentity, SwRevisionShortListClearsTheRest) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  auto message = device_identity_notification{}.sw_revision({1, 2, 3, 4});
  message.sw_revision({5, 6});
  EXPECT_THAT(message.sw_revision(), testing::ElementsAre(5, 6, 0, 0));
}
TEST(UMPTypesDeviceIdentity, SwRevisionFromRange) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  constexpr std::array<std::uint8_t, 4> src{0x10, 0x20, 0x30, 0x40};
  auto const message = device_identity_notification{}.sw_revision(src);
  EXPECT_THAT(message.sw_revision(), testing::ElementsAreArray(src));
}
// Values beyond the size of the field are ignored.
TEST(UMPTypesDeviceIdentity, SwRevisionFromLongRange) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  std::vector const src{1, 2, 3, 4, 5, 6};
  auto const message = device_identity_notification{}.sw_revision(src);
  EXPECT_THAT(message.sw_revision(), testing::ElementsAre(1, 2, 3, 4));
  EXPECT_EQ(message.dev_manuf_sysex_id(), (std::array<std::uint8_t, 3>{}));
}
TEST(UMPTypesDeviceIdentity, SwRevisionFromRangeWithProjection) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  constexpr std::array src{std::byte{0x01}, std::byte{0x02}, std::byte{0x03}};
  auto const message = device_identity_notification{}.sw_revision(
      src, [](std::byte const b) { return std::to_integer<std::uint8_t>(b); });
  EXPECT_THAT(message.sw_revision(), testing::ElementsAre(1, 2, 3, 0));
}
TEST(UMPTypesDeviceIdentity, SwRevisionFromTransformedRange) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  constexpr std::array src{std::byte{0x0A}, std::byte{0x0B}};
  auto const message = device_identity_notification{}.sw_revision(
      src | std::views::transform([](std::byte const b) { return std::to_integer<std::uint8_t>(b); }));
  EXPECT_THAT(message.sw_revision(), testing::ElementsAre(0x0A, 0x0B, 0, 0));
}
// A temporary container is moved into the view from which values are read.
TEST(UMPTypesDeviceIdentity, SwRevisionFromTemporaryContainer) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  auto const message = device_identity_notification{}.sw_revision(std::vector<std::uint8_t>{0x11, 0x22, 0x33});
  EXPECT_THAT(message.sw_revision(), testing::ElementsAre(0x11, 0x22, 0x33, 0));
}
TEST(UMPTypesDeviceIdentity, SwRevisionIteratorSentinel) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  constexpr std::array<std::uint8_t, 4> src{4, 3, 2, 1};
  auto const message = device_identity_notification{}.sw_revision(src.begin(), src.end());
  EXPECT_THAT(message.sw_revision(), testing::ElementsAre(4, 3, 2, 1));
}
TEST(UMPTypesDeviceIdentity, IndexedDevManufSysexId) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  auto message = device_identity_notification{};
  message.dev_manuf_sysex_id(0, 0x00).dev_manuf_sysex_id(1, 0x21).dev_manuf_sysex_id(2, 0x7F);
  EXPECT_EQ(message.dev_manuf_sysex_id(0), 0x00U);
  EXPECT_EQ(message.dev_manuf_sysex_id(1), 0x21U);
  EXPECT_EQ(message.dev_manuf_sysex_id(2), 0x7FU);
  EXPECT_EQ(message.dev_manuf_sysex_id_1(), 0x00U);
  EXPECT_EQ(message.dev_manuf_sysex_id_2(), 0x21U);
  EXPECT_EQ(message.dev_manuf_sysex_id_3(), 0x7FU);
  EXPECT_EQ(std::uint32_t{get<1>(message)}, 0x0000217FU);
}
// A one-byte manufacturer ID is followed by two zero bytes (M2-104 section 7.1.3).
TEST(UMPTypesDeviceIdentity, OneByteDevManufSysexId) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  auto message = device_identity_notification{}.dev_manuf_sysex_id({0x00, 0x21, 0x09});
  message.dev_manuf_sysex_id({0x7D});
  EXPECT_THAT(message.dev_manuf_sysex_id(), testing::ElementsAre(0x7D, 0, 0));
  EXPECT_EQ(std::uint32_t{get<1>(message)}, 0x007D0000U);
}
TEST(UMPTypesDeviceIdentity, DevManufSysexIdFromRange) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  constexpr std::array<std::uint8_t, 3> src{0x00, 0x20, 0x29};
  auto const message = device_identity_notification{}.dev_manuf_sysex_id(src);
  EXPECT_THAT(message.dev_manuf_sysex_id(), testing::ElementsAreArray(src));
}
// Only as many values as the field holds are read, so an unbounded range can be used.
TEST(UMPTypesDeviceIdentity, DevManufSysexIdFromUnboundedRange) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  auto const message = device_identity_notification{}.dev_manuf_sysex_id(std::views::iota(0x40));
  EXPECT_THAT(message.dev_manuf_sysex_id(), testing::ElementsAre(0x40, 0x41, 0x42));
}
TEST(UMPTypesDeviceIdentity, DevManufSysexIdIteratorSentinel) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  std::vector<std::uint8_t> const src{0x00, 0x20};
  auto const message = device_identity_notification{}.dev_manuf_sysex_id(src.begin(), src.end());
  EXPECT_THAT(message.dev_manuf_sysex_id(), testing::ElementsAre(0x00, 0x20, 0));
}
// Setting one array of fields leaves the rest of the message alone.
TEST(UMPTypesDeviceIdentity, FieldsAreIndependent) {
  using device_identity_notification = midi2::ump::stream::device_identity_notification;
  auto const message = device_identity_notification{}
                           .format(0x0)
                           .device_family_lsb(0x11)
                           .device_family_msb(0x22)
                           .device_family_model_lsb(0x33)
                           .device_family_model_msb(0x44)
                           .dev_manuf_sysex_id({0x01, 0x02, 0x03})
                           .sw_revision({0x05, 0x06, 0x07, 0x08});
  EXPECT_THAT(message.dev_manuf_sysex_id(), testing::ElementsAre(1, 2, 3));
  EXPECT_THAT(message.sw_revision(), testing::ElementsAre(5, 6, 7, 8));
  EXPECT_EQ(std::uint32_t{get<1>(message)}, 0x00010203U);
  EXPECT_EQ(std::uint32_t{get<2>(message)}, 0x11223344U);
  EXPECT_EQ(std::uint32_t{get<3>(message)}, 0x05060708U);
}

// ump_message
static_assert(midi2::ump::ump_message<midi2::ump::utility::noop>);
static_assert(midi2::ump::ump_message<midi2::ump::m1cvm::note_on>);
static_assert(midi2::ump::ump_message<midi2::ump::m2cvm::note_on>);
static_assert(midi2::ump::ump_message<midi2::ump::data64::sysex7_in_1>);
static_assert(midi2::ump::ump_message<midi2::ump::stream::endpoint_name_notification>);
static_assert(midi2::ump::ump_message<midi2::ump::flex_data::set_tempo>);
static_assert(!midi2::ump::ump_message<int>, "Not tuple-like");
static_assert(!midi2::ump::ump_message<std::uint32_t>, "Not tuple-like");
static_assert(!midi2::ump::ump_message<std::tuple<std::uint32_t, std::uint32_t>>, "Tuple-like but not UMP words");
static_assert(!midi2::ump::ump_message<std::array<std::uint32_t, 2>>, "Tuple-like but not UMP words");
static_assert(!midi2::ump::ump_message<std::tuple<midi2::ump::m2cvm::note_on::word0, std::uint32_t>>,
              "Only the first element is a UMP word");
static_assert(!midi2::ump::ump_message<std::tuple<>>, "Too few words");
static_assert(!midi2::ump::ump_message<std::tuple<midi2::ump::m2cvm::note_on::word0, midi2::ump::m2cvm::note_on::word0,
                                                  midi2::ump::m2cvm::note_on::word0, midi2::ump::m2cvm::note_on::word0,
                                                  midi2::ump::m2cvm::note_on::word0>>,
              "Too many words");

// The constraints on apply() and check().
/// A function for apply() which returns a value that converts to bool.
struct apply_bool {
  /// \returns False, so that apply() goes on to the next word.
  constexpr bool operator()(std::uint32_t) const noexcept { return false; }
};
/// A function for apply() whose result does not convert to bool.
struct apply_void {
  constexpr void operator()(std::uint32_t) const noexcept { /* do nothing */ }
};
template <typename T, typename Function>
concept can_apply = requires(T const& t, Function f) { midi2::ump::apply(t, f); };
template <typename T, typename Function, std::size_t Index>
concept can_apply_from = requires(T const& t, Function f) { midi2::ump::apply<T, Function, Index>(t, f); };
template <typename T>
concept can_check = requires(T const& t) { midi2::ump::check(t); };

static_assert(can_apply<midi2::ump::m2cvm::note_on, apply_bool>);
static_assert(!can_apply<int, apply_bool>, "Not a UMP message");
static_assert(!can_apply<std::array<std::uint32_t, 2>, apply_bool>, "Not a UMP message");
static_assert(!can_apply<midi2::ump::m2cvm::note_on, apply_void>, "The result doesn't convert to bool");
static_assert(!can_apply<midi2::ump::m2cvm::note_on, int>, "Not a function");
static_assert(can_apply_from<midi2::ump::m2cvm::note_on, apply_bool, 1>);
static_assert(!can_apply_from<midi2::ump::m2cvm::note_on, apply_bool, 2>, "Index is past the last word");
static_assert(can_check<midi2::ump::m2cvm::note_on>);
static_assert(can_check<midi2::ump::utility::noop>);
static_assert(!can_check<int>, "Not a UMP message");
static_assert(!can_check<std::tuple<std::uint32_t>>, "Not a UMP message");

// The data() member functions check the elements of a range after the projection has been applied.
template <typename Message, typename Range, typename... Proj>
concept can_set_data = requires(Message m, Range const& r, Proj... p) { m.data(r, p...); };
/// A projection which converts std::byte to an integer.
struct byte_to_uint8 {
  /// \param b  The byte to be converted.
  /// \returns The value of \p b.
  constexpr std::uint8_t operator()(std::byte const b) const noexcept { return std::to_integer<std::uint8_t>(b); }
};
/// A projection whose result is neither integral nor convertible to char8_t.
struct to_void {
  constexpr void operator()(std::byte) const noexcept { /* do nothing */ }
};
using byte_array = std::array<std::byte, 2>;
static_assert(can_set_data<midi2::ump::data64::sysex7_in_1, byte_array, byte_to_uint8>);
static_assert(!can_set_data<midi2::ump::data64::sysex7_in_1, byte_array>, "std::byte is not integral");
static_assert(!can_set_data<midi2::ump::data64::sysex7_in_1, byte_array, to_void>, "The projection gives void");
static_assert(can_set_data<midi2::ump::data128::sysex8_in_1, byte_array, byte_to_uint8>);
static_assert(!can_set_data<midi2::ump::data128::sysex8_in_1, byte_array>, "std::byte is not integral");
static_assert(can_set_data<midi2::ump::flex_data::text_common, byte_array, byte_to_uint8>);
static_assert(!can_set_data<midi2::ump::flex_data::text_common, byte_array>, "std::byte doesn't convert to char8_t");
static_assert(!can_set_data<midi2::ump::flex_data::text_common, byte_array, to_void>, "The projection gives void");

// sysex7_message
static_assert(midi2::ump::data64::sysex7_message<midi2::ump::data64::sysex7_in_1>);
static_assert(midi2::ump::data64::sysex7_message<midi2::ump::data64::sysex7_start>);
static_assert(midi2::ump::data64::sysex7_message<midi2::ump::data64::sysex7_continue>);
static_assert(midi2::ump::data64::sysex7_message<midi2::ump::data64::sysex7_end>);
static_assert(!midi2::ump::data64::sysex7_message<midi2::ump::m2cvm::note_on>);
static_assert(!midi2::ump::data64::sysex7_message<int>);

}  // end anonymous namespace
