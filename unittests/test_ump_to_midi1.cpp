//===-- UMP to MIDI1 protocol -------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// DUT
#include "midi2/ump/ump_to_midi1.hpp"
#include "midi2/ump/ump_utils.hpp"

// Standard Library
#include <algorithm>
#include <any>
#include <array>
#include <ranges>
#include <type_traits>
#include <vector>

// Google Test/Mock
#include <gmock/gmock.h>

namespace {

template <std::ranges::input_range Range> std::vector<std::uint32_t> convert(Range const& range) {
  std::vector<std::uint32_t> output;
  midi2::ump::to_midi1 ump2m1;
  for (auto const ump : range) {
    ump2m1.push(ump);
    while (!ump2m1.empty()) {
      output.push_back(ump2m1.pop());
    }
  }
  return output;
}

using testing::ContainerEq;
using testing::ElementsAre;
using testing::ElementsAreArray;

// NOLINTNEXTLINE
TEST(UMPToMIDI1, Foo) {
  constexpr std::array input{std::uint32_t{0x20816050}, std::uint32_t{0x20817070}};
  EXPECT_THAT(convert(input), ElementsAreArray(input));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, Sysex) {
  constexpr std::array input{std::uint32_t{0x30167E7F}, std::uint32_t{0x0D70024B}, std::uint32_t{0x3026607A},
                             std::uint32_t{0x737F7F7F}, std::uint32_t{0x30267F7D}, std::uint32_t{0x00000000},
                             std::uint32_t{0x30260100}, std::uint32_t{0x00000300}, std::uint32_t{0x30360000},
                             std::uint32_t{0x10000000}};
  EXPECT_THAT(convert(input), ElementsAreArray(input));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, SystemMessageOneByte) {
  constexpr std::array input{std::uint32_t{0x10F80000}};
  EXPECT_THAT(convert(input), ElementsAreArray(input));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2NoteOn) {
  constexpr auto note = 64;
  auto const [w0, w1] =
      midi2::ump::m2cvm::note_on{}.group(0).channel(0).note(note).attribute_type(0).velocity(0xC104).attribute(0);
  auto const [expected0] = midi2::ump::m1cvm::note_on{}.group(0).channel(0).note(note).velocity(0x60);
  std::array const input{std::uint32_t{w0}, std::uint32_t{w1}};
  EXPECT_THAT(convert(input), ElementsAre(std::uint32_t{expected0}));
}
// A MIDI 1.0 Note On with velocity 0 is a Note Off. A MIDI 2.0 Note On whose velocity scales to 0 must be sent with a
// velocity of 1 (M2-104 section D.2.1).
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2NoteOnLowVelocityBecomesOne) {
  constexpr auto note = 64;
  for (auto const velocity : {std::uint16_t{0x0000}, std::uint16_t{0x0001}, std::uint16_t{0x01FF}}) {
    auto const [w0, w1] = midi2::ump::m2cvm::note_on{}.group(0).channel(0).note(note).velocity(velocity);
    auto const [expected] = midi2::ump::m1cvm::note_on{}.group(0).channel(0).note(note).velocity(1);
    std::array const input{std::uint32_t{w0}, std::uint32_t{w1}};
    EXPECT_THAT(convert(input), ElementsAre(std::uint32_t{expected})) << "velocity=" << velocity;
  }
}
// The smallest MIDI 2.0 velocity which scales to a MIDI 1.0 velocity of 1 is unchanged.
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2NoteOnVelocityOneUnchanged) {
  constexpr auto note = 64;
  auto const [w0, w1] = midi2::ump::m2cvm::note_on{}.group(0).channel(0).note(note).velocity(0x0200);
  auto const [expected] = midi2::ump::m1cvm::note_on{}.group(0).channel(0).note(note).velocity(1);
  std::array const input{std::uint32_t{w0}, std::uint32_t{w1}};
  EXPECT_THAT(convert(input), ElementsAre(std::uint32_t{expected}));
}
// A MIDI 2.0 Note Off with a velocity of 0 keeps its velocity.
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2NoteOffZeroVelocity) {
  constexpr auto note = 64;
  auto const [w0, w1] = midi2::ump::m2cvm::note_off{}.group(0).channel(0).note(note).velocity(0);
  auto const [expected] = midi2::ump::m1cvm::note_off{}.group(0).channel(0).note(note).velocity(0);
  std::array const input{std::uint32_t{w0}, std::uint32_t{w1}};
  EXPECT_THAT(convert(input), ElementsAre(std::uint32_t{expected}));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2NoteOff) {
  constexpr auto note = 64;
  auto const [w0, w1] =
      midi2::ump::m2cvm::note_off{}.group(0).channel(0).note(note).attribute_type(0).velocity(0xC104).attribute(0);
  auto const [expected] = midi2::ump::m1cvm::note_off{}.group(0).channel(0).note(note).velocity(0x60);
  std::array const input{std::uint32_t{w0}, std::uint32_t{w1}};
  EXPECT_THAT(convert(input), ElementsAre(std::uint32_t{expected}));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2PolyPressure) {
  constexpr auto note = std::uint8_t{60};
  midi2::ump::m2cvm::poly_pressure ump;
  ump.group(0);
  ump.channel(0);
  ump.note(note);
  ump.pressure(0xF000F000);

  midi2::ump::m1cvm::poly_pressure expected;
  expected.group(0);
  expected.channel(0);
  expected.note(note);
  expected.pressure(0x78);

  std::array const input{std::uint32_t{get<0>(ump)}, std::uint32_t{get<1>(ump)}};
  EXPECT_THAT(convert(input), ElementsAre(std::uint32_t{get<0>(expected)}));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2ProgramChangeNoBank) {
  constexpr auto program = std::uint8_t{60};
  midi2::ump::m2cvm::program_change ump;
  ump.group(0);
  ump.channel(0);
  ump.option_flags(0);
  ump.bank_valid(false);
  ump.program(program);

  midi2::ump::m1cvm::program_change expected;
  expected.group(0);
  expected.channel(0);
  expected.program(program);

  std::array const input{std::uint32_t{get<0>(ump)}, std::uint32_t{get<1>(ump)}};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(std::uint32_t{get<0>(expected)}));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2ProgramChangeWithBank) {
  constexpr auto group = std::uint8_t{0x01};
  constexpr auto channel = std::uint8_t{0x02};
  constexpr auto program = std::uint8_t{60};
  constexpr auto bank_msb = std::uint8_t{0b01010101};
  constexpr auto bank_lsb = std::uint8_t{0b00001111};

  midi2::ump::m2cvm::program_change ump;
  ump.group(group);
  ump.channel(channel);
  ump.option_flags(0);
  ump.bank_valid(true);
  ump.program(program);
  ump.bank_msb(bank_msb);
  ump.bank_lsb(bank_lsb);

  constexpr auto expected0 = midi2::ump::m1cvm::control_change{}
                                 .group(group)
                                 .channel(channel)
                                 .controller(midi2::ump::control::bank_select)
                                 .value(bank_msb);
  constexpr auto expected1 = midi2::ump::m1cvm::control_change{}
                                 .group(group)
                                 .channel(channel)
                                 .controller(midi2::ump::control::bank_select_lsb)
                                 .value(bank_lsb);
  constexpr auto expected2 = midi2::ump::m1cvm::program_change{}.group(group).channel(channel).program(program);

  std::array const input{std::uint32_t{get<0>(ump)}, std::uint32_t{get<1>(ump)}};
  EXPECT_THAT(convert(input), ElementsAre(std::uint32_t{get<0>(expected0)}, std::uint32_t{get<0>(expected1)},
                                          std::uint32_t{get<0>(expected2)}));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2ChannelPressure) {
  constexpr auto ump = midi2::ump::m2cvm::channel_pressure{}.group(0).channel(0).value(0xF000F000);

  constexpr auto expected = midi2::ump::m1cvm::channel_pressure{}.group(0).channel(0).data(0x78);

  std::array const input{std::uint32_t{get<0>(ump)}, std::uint32_t{get<1>(ump)}};
  EXPECT_THAT(convert(input), ElementsAre(std::uint32_t{get<0>(expected)}));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2PerNotePitchBend) {
  midi2::ump::m2cvm::per_note_pitch_bend ump;
  ump.group(0);
  ump.channel(0);
  ump.note(60);
  ump.value(0x80000000);

  std::array const input{std::uint32_t{get<0>(ump)}, std::uint32_t{get<1>(ump)}};
  EXPECT_THAT(convert(input), ElementsAre());
}

// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2RPNController) {
  using midi2::hi7;
  using midi2::lo7;
  constexpr auto group = std::uint8_t{1};
  constexpr auto channel = std::uint8_t{3};
  constexpr auto bank = std::uint8_t{60};
  constexpr auto index = std::uint8_t{21};
  constexpr auto value = std::uint32_t{0x12345678};

  constexpr auto src =
      midi2::ump::m2cvm::rpn_controller{}.group(group).channel(channel).bank(bank).index(index).value(value);

  constexpr auto val14 = midi2::ump::mcm_scale<32, 14>(value);
  std::array<midi2::ump::m1cvm::control_change, 4> cc{};
  using enum midi2::ump::control;
  auto& out0 = cc.at(0).group(group).channel(channel).controller(rpn_msb).value(bank);
  auto& out1 = cc.at(1).group(group).channel(channel).controller(rpn_lsb).value(index);
  auto& out2 = cc.at(2).group(group).channel(channel).controller(data_entry_msb).value(hi7(val14));
  auto& out3 = cc.at(3).group(group).channel(channel).controller(data_entry_lsb).value(lo7(val14));

  std::array const input{std::uint32_t{get<0>(src)}, std::uint32_t{get<1>(src)}};
  EXPECT_THAT(convert(input), ElementsAre(std::uint32_t{get<0>(out0)}, std::uint32_t{get<0>(out1)},
                                          std::uint32_t{get<0>(out2)}, std::uint32_t{get<0>(out3)}));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2RPNControllerTwoChanges) {
  using midi2::hi7;
  using midi2::lo7;
  constexpr auto group = std::uint8_t{1};
  constexpr auto channel = std::uint8_t{3};
  constexpr auto bank = std::uint8_t{60};
  constexpr auto index = std::uint8_t{21};
  constexpr auto value0 = std::uint32_t{0x12345678};
  constexpr auto value1 = std::uint32_t{0x87654321};

  std::vector<std::uint32_t> input;
  input.reserve(4);
  {
    // This test modifies the same RPN controller twice in succession. We
    // expect that the MIDI-1 messages to set the RPN value are sent just
    // once.
    auto const input_append = [&input](std::uint32_t const v) {
      input.push_back(v);
      return false;
    };
    constexpr auto rpnc = [] constexpr {
      return midi2::ump::m2cvm::rpn_controller{}.group(group).channel(channel).bank(bank).index(index);
    };
    midi2::ump::apply(rpnc().value(value0), input_append);
    midi2::ump::apply(rpnc().value(value1), input_append);
  }
  std::vector<std::uint32_t> expected;
  expected.reserve(6);
  {
    auto const expected_append = [&expected](std::uint32_t const v) {
      expected.push_back(v);
      return false;
    };
    constexpr auto value0_14 = midi2::ump::mcm_scale<32, 14>(value0);
    constexpr auto value1_14 = midi2::ump::mcm_scale<32, 14>(value1);
    using enum midi2::ump::control;
    constexpr auto cc = [] constexpr { return midi2::ump::m1cvm::control_change{}.group(group).channel(channel); };
    midi2::ump::apply(cc().controller(rpn_msb).value(bank), expected_append);
    midi2::ump::apply(cc().controller(rpn_lsb).value(index), expected_append);
    midi2::ump::apply(cc().controller(data_entry_msb).value(hi7(value0_14)), expected_append);
    midi2::ump::apply(cc().controller(data_entry_lsb).value(lo7(value0_14)), expected_append);
    midi2::ump::apply(cc().controller(data_entry_msb).value(hi7(value1_14)), expected_append);
    midi2::ump::apply(cc().controller(data_entry_lsb).value(lo7(value1_14)), expected_append);
  }
  EXPECT_THAT(convert(input), ElementsAreArray(expected));
}

// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2RPNTwoDifferentControllers) {
  constexpr auto group = std::uint8_t{1};
  constexpr auto channel = std::uint8_t{3};
  constexpr auto bank = std::uint8_t{60};
  // The controller values we'll be sending.
  constexpr std::array values{std::uint32_t{0x12345678}, std::uint32_t{0x87654321}, std::uint32_t{0xCAFEBABE}};

  std::vector<std::uint32_t> input;
  input.reserve(10);
  {
    // This test mixes up the modification of two different RPN controllers, sending different values for then each
    // time. This verifies that controller MBS/LSB values are cached correctly.
    auto const input_append = [&input](std::uint32_t const v) {
      input.push_back(v);
      return false;
    };
    constexpr auto rpnc = [] constexpr { return midi2::ump::m2cvm::rpn_controller{}.group(group).channel(channel); };
    midi2::ump::apply(rpnc().bank(bank).index(17).value(values[0]), input_append);
    midi2::ump::apply(rpnc().bank(bank).index(17).value(values[1]), input_append);
    midi2::ump::apply(rpnc().bank(bank).index(18).value(values[1]), input_append);
    midi2::ump::apply(rpnc().bank(bank).index(18).value(values[0]), input_append);
    midi2::ump::apply(rpnc().bank(bank).index(17).value(values[2]), input_append);
  }

  std::vector<std::uint32_t> expected;
  input.reserve(16);
  {
    auto const expected_append = [&expected](std::uint32_t const v) {
      expected.push_back(v);
      return false;
    };
    // values14[] has the 32 bit controller values[] rescaled to 14 bits.
    std::array<std::uint16_t, values.size()> values14{};
    std::ranges::transform(values, std::begin(values14),
                           [](std::uint32_t v) { return midi2::ump::mcm_scale<32, 14>(v); });

    using enum midi2::ump::control;
    using midi2::hi7;
    using midi2::lo7;
    constexpr auto cc = [] constexpr { return midi2::ump::m1cvm::control_change{}.group(group).channel(channel); };
    midi2::ump::apply(cc().controller(rpn_msb).value(bank), expected_append);
    midi2::ump::apply(cc().controller(rpn_lsb).value(17), expected_append);
    midi2::ump::apply(cc().controller(data_entry_msb).value(hi7(values14[0])), expected_append);
    midi2::ump::apply(cc().controller(data_entry_lsb).value(lo7(values14[0])), expected_append);
    midi2::ump::apply(cc().controller(data_entry_msb).value(hi7(values14[1])), expected_append);
    midi2::ump::apply(cc().controller(data_entry_lsb).value(lo7(values14[1])), expected_append);

    midi2::ump::apply(cc().controller(rpn_msb).value(bank), expected_append);
    midi2::ump::apply(cc().controller(rpn_lsb).value(18), expected_append);
    midi2::ump::apply(cc().controller(data_entry_msb).value(hi7(values14[1])), expected_append);
    midi2::ump::apply(cc().controller(data_entry_lsb).value(lo7(values14[1])), expected_append);
    midi2::ump::apply(cc().controller(data_entry_msb).value(hi7(values14[0])), expected_append);
    midi2::ump::apply(cc().controller(data_entry_lsb).value(lo7(values14[0])), expected_append);

    midi2::ump::apply(cc().controller(rpn_msb).value(bank), expected_append);
    midi2::ump::apply(cc().controller(rpn_lsb).value(17), expected_append);
    midi2::ump::apply(cc().controller(data_entry_msb).value(hi7(values14[2])), expected_append);
    midi2::ump::apply(cc().controller(data_entry_lsb).value(lo7(values14[2])), expected_append);
  }
  EXPECT_THAT(convert(input), ElementsAreArray(expected));
}

// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2NRPNController) {
  constexpr auto group = std::uint8_t{1};
  constexpr auto channel = std::uint8_t{3};
  constexpr auto bank = std::uint8_t{60};
  constexpr auto index = std::uint8_t{21};
  constexpr auto value = std::uint32_t{0x87654321};

  std::vector<std::uint32_t> input;
  midi2::ump::apply(
      midi2::ump::m2cvm::nrpn_controller{}.group(group).channel(channel).bank(bank).index(index).value(value),
      [&input](std::uint32_t const v) {
        input.push_back(v);
        return false;
      });

  constexpr auto val14 = midi2::ump::mcm_scale<32, 14>(value);
  using midi2::hi7;
  using midi2::lo7;
  using midi2::ump::m1cvm::control_change;

  std::vector<std::uint32_t> expected;
  {
    auto const expected_append = [&expected](std::uint32_t const v) {
      expected.push_back(v);
      return false;
    };
    constexpr auto cc = [] constexpr { return control_change{}.group(group).channel(channel); };
    using enum midi2::ump::control;
    midi2::ump::apply(cc().controller(nrpn_msb).value(bank), expected_append);
    midi2::ump::apply(cc().controller(nrpn_lsb).value(index), expected_append);
    midi2::ump::apply(cc().controller(data_entry_msb).value(hi7(val14)), expected_append);
    midi2::ump::apply(cc().controller(data_entry_lsb).value(lo7(val14)), expected_append);
  }
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAreArray(expected));
}
// Appends the words of a UMP message to a vector.
template <typename Message> void append(std::vector<std::uint32_t>& out, Message const& message) {
  midi2::ump::apply(message, [&out](std::uint32_t const v) {
    out.push_back(v);
    return false;
  });
}

// The kind of MIDI 1.0 Control Change sequence written by append_pn_sequence().
enum class pn : std::uint8_t {
  rpn,              ///< An RPN parameter number followed by its value.
  nrpn,             ///< An NRPN parameter number followed by its value.
  rpn_value_only,   ///< The value of the RPN most recently sent: the parameter number is left out.
  nrpn_value_only,  ///< The value of the NRPN most recently sent: the parameter number is left out.
};

// Appends the MIDI 1.0 Control Change messages of an RPN or NRPN sequence to a vector. Unless kind is one of the
// "value only" kinds, the parameter number (Control Change 101/100 or 99/98) is sent before the value.
void append_pn_sequence(std::vector<std::uint32_t>& out, std::uint8_t const group, std::uint8_t const channel,
                        pn const kind, std::uint8_t const msb, std::uint8_t const lsb, std::uint32_t const value) {
  using enum midi2::ump::control;
  auto const cc = [group, channel] { return midi2::ump::m1cvm::control_change{}.group(group).channel(channel); };
  auto const is_rpn = kind == pn::rpn || kind == pn::rpn_value_only;
  if (kind == pn::rpn || kind == pn::nrpn) {
    append(out, cc().controller(is_rpn ? rpn_msb : nrpn_msb).value(msb));
    append(out, cc().controller(is_rpn ? rpn_lsb : nrpn_lsb).value(lsb));
  }
  auto const value14 = midi2::ump::mcm_scale<32, 14>(value);
  append(out, cc().controller(data_entry_msb).value(midi2::hi7(value14)));
  append(out, cc().controller(data_entry_lsb).value(midi2::lo7(value14)));
}

// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2RPNThenNRPNWithTheSameNumber) {
  // A MIDI 1.0 receiver has a single current parameter number for each channel, so an NRPN replaces an RPN and vice
  // versa. Each change between RPN and NRPN must send the parameter number again, even if the bank and index are
  // unchanged.
  constexpr auto group = std::uint8_t{1};
  constexpr auto channel = std::uint8_t{3};
  constexpr auto bank = std::uint8_t{0};
  constexpr auto index = std::uint8_t{0};
  constexpr std::array values{std::uint32_t{0x12345678}, std::uint32_t{0x87654321}, std::uint32_t{0xCAFEBABE},
                              std::uint32_t{0x40000000}};

  auto const rpnc = [] { return midi2::ump::m2cvm::rpn_controller{}.group(group).channel(channel); };
  auto const nrpnc = [] { return midi2::ump::m2cvm::nrpn_controller{}.group(group).channel(channel); };
  std::vector<std::uint32_t> input;
  append(input, rpnc().bank(bank).index(index).value(values[0]));
  append(input, nrpnc().bank(bank).index(index).value(values[1]));
  append(input, rpnc().bank(bank).index(index).value(values[2]));
  append(input, rpnc().bank(bank).index(index).value(values[3]));

  std::vector<std::uint32_t> expected;
  append_pn_sequence(expected, group, channel, pn::rpn, bank, index, values[0]);
  append_pn_sequence(expected, group, channel, pn::nrpn, bank, index, values[1]);
  append_pn_sequence(expected, group, channel, pn::rpn, bank, index, values[2]);
  // The RPN is unchanged, so it isn't sent again.
  append_pn_sequence(expected, group, channel, pn::rpn_value_only, bank, index, values[3]);
  EXPECT_THAT(convert(input), ElementsAreArray(expected));
}

// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2NRPNThenRPNThenNRPN) {
  constexpr auto group = std::uint8_t{2};
  constexpr auto channel = std::uint8_t{5};
  constexpr std::array values{std::uint32_t{0x12345678}, std::uint32_t{0x87654321}, std::uint32_t{0xCAFEBABE}};

  auto const rpnc = [] { return midi2::ump::m2cvm::rpn_controller{}.group(group).channel(channel); };
  auto const nrpnc = [] { return midi2::ump::m2cvm::nrpn_controller{}.group(group).channel(channel); };
  std::vector<std::uint32_t> input;
  append(input, nrpnc().bank(1).index(1).value(values[0]));
  append(input, rpnc().bank(0).index(0).value(values[1]));
  append(input, nrpnc().bank(1).index(1).value(values[2]));

  std::vector<std::uint32_t> expected;
  append_pn_sequence(expected, group, channel, pn::nrpn, 1, 1, values[0]);
  append_pn_sequence(expected, group, channel, pn::rpn, 0, 0, values[1]);
  append_pn_sequence(expected, group, channel, pn::nrpn, 1, 1, values[2]);
  EXPECT_THAT(convert(input), ElementsAreArray(expected));
}

// NOLINTNEXTLINE
TEST(UMPToMIDI1, M2PNChannelsAreIndependent) {
  // The parameter number most recently sent is remembered separately for each group and channel.
  constexpr auto group = std::uint8_t{1};
  constexpr std::array values{std::uint32_t{0x12345678}, std::uint32_t{0x87654321}, std::uint32_t{0xCAFEBABE},
                              std::uint32_t{0x40000000}};

  auto const rpnc = [](std::uint8_t const channel) {
    return midi2::ump::m2cvm::rpn_controller{}.group(group).channel(channel);
  };
  auto const nrpnc = [](std::uint8_t const g, std::uint8_t const channel) {
    return midi2::ump::m2cvm::nrpn_controller{}.group(g).channel(channel);
  };
  std::vector<std::uint32_t> input;
  append(input, rpnc(3).bank(0).index(2).value(values[0]));
  append(input, nrpnc(group, 4).bank(0).index(2).value(values[1]));  // A different channel.
  append(input, nrpnc(2, 3).bank(0).index(2).value(values[2]));      // A different group.
  append(input, rpnc(3).bank(0).index(2).value(values[3]));

  std::vector<std::uint32_t> expected;
  append_pn_sequence(expected, group, 3, pn::rpn, 0, 2, values[0]);
  append_pn_sequence(expected, group, 4, pn::nrpn, 0, 2, values[1]);
  append_pn_sequence(expected, 2, 3, pn::nrpn, 0, 2, values[2]);
  // Group 1, channel 3 still has RPN 0/2 selected.
  append_pn_sequence(expected, group, 3, pn::rpn_value_only, 0, 2, values[3]);
  EXPECT_THAT(convert(input), ElementsAreArray(expected));
}

// NOLINTNEXTLINE
TEST(UMPToMIDI1, PassThroughControlChangeForgetsPN) {
  // A Control Change which selects a parameter number (101, 100, 99, 98) or Reset All Controllers (121) changes the
  // receiver's parameter number, so the next RPN must send its parameter number again. This is true whether the
  // Control Change arrives as a MIDI 1.0 or a MIDI 2.0 message.
  constexpr auto group = std::uint8_t{1};
  constexpr auto channel = std::uint8_t{3};
  constexpr std::array values{std::uint32_t{0x12345678}, std::uint32_t{0x87654321}};
  using enum midi2::ump::control;
  for (auto const controller : {rpn_msb, rpn_lsb, nrpn_msb, nrpn_lsb, reset_all_controllers}) {
    for (auto const midi2_cc : {false, true}) {
      SCOPED_TRACE(testing::Message() << "controller=" << static_cast<unsigned>(controller)
                                      << " midi2_cc=" << midi2_cc);
      auto const rpnc = [] {
        return midi2::ump::m2cvm::rpn_controller{}.group(group).channel(channel).bank(0).index(2);
      };
      auto const m1cc =
          midi2::ump::m1cvm::control_change{}.group(group).channel(channel).controller(controller).value(0);
      std::vector<std::uint32_t> input;
      append(input, rpnc().value(values[0]));
      if (midi2_cc) {
        append(input,
               midi2::ump::m2cvm::control_change{}.group(group).channel(channel).controller(controller).value(0));
      } else {
        append(input, m1cc);
      }
      append(input, rpnc().value(values[1]));

      std::vector<std::uint32_t> expected;
      append_pn_sequence(expected, group, channel, pn::rpn, 0, 2, values[0]);
      append(expected, m1cc);
      append_pn_sequence(expected, group, channel, pn::rpn, 0, 2, values[1]);
      EXPECT_THAT(convert(input), ElementsAreArray(expected));
    }
  }
}

// NOLINTNEXTLINE
TEST(UMPToMIDI1, PassThroughControlChangeOtherChannelKeepsPN) {
  // A Control Change on a different channel, or one which doesn't change the parameter number, doesn't make the
  // translator send the parameter number again.
  constexpr auto group = std::uint8_t{1};
  constexpr auto channel = std::uint8_t{3};
  constexpr std::array values{std::uint32_t{0x12345678}, std::uint32_t{0x87654321}};
  using enum midi2::ump::control;
  auto const rpnc = [] { return midi2::ump::m2cvm::rpn_controller{}.group(group).channel(channel).bank(0).index(2); };
  auto const other_channel = midi2::ump::m1cvm::control_change{}.group(group).channel(4).controller(rpn_msb).value(0);
  auto const other_group = midi2::ump::m1cvm::control_change{}.group(2).channel(channel).controller(rpn_msb).value(0);
  auto const volume = midi2::ump::m1cvm::control_change{}.group(group).channel(channel).controller(7).value(100);
  std::vector<std::uint32_t> input;
  append(input, rpnc().value(values[0]));
  append(input, other_channel);
  append(input, other_group);
  append(input, volume);
  append(input, rpnc().value(values[1]));

  std::vector<std::uint32_t> expected;
  append_pn_sequence(expected, group, channel, pn::rpn, 0, 2, values[0]);
  append(expected, other_channel);
  append(expected, other_group);
  append(expected, volume);
  append_pn_sequence(expected, group, channel, pn::rpn_value_only, 0, 2, values[1]);
  EXPECT_THAT(convert(input), ElementsAreArray(expected));
}

// NOLINTNEXTLINE
TEST(UMPToMIDI1, SystemResetForgetsPN) {
  constexpr auto group = std::uint8_t{1};
  constexpr std::array values{std::uint32_t{0x12345678}, std::uint32_t{0x87654321}, std::uint32_t{0xCAFEBABE}};
  auto const rpnc = [](std::uint8_t const channel) {
    return midi2::ump::m2cvm::rpn_controller{}.group(group).channel(channel).bank(0).index(2);
  };
  auto const reset = midi2::ump::system::reset{}.group(group);
  std::vector<std::uint32_t> input;
  append(input, rpnc(3).value(values[0]));
  append(input, rpnc(4).value(values[1]));
  append(input, reset);
  append(input, rpnc(3).value(values[2]));
  append(input, rpnc(4).value(values[2]));

  std::vector<std::uint32_t> expected;
  append_pn_sequence(expected, group, 3, pn::rpn, 0, 2, values[0]);
  append_pn_sequence(expected, group, 4, pn::rpn, 0, 2, values[1]);
  append(expected, reset);
  append_pn_sequence(expected, group, 3, pn::rpn, 0, 2, values[2]);
  append_pn_sequence(expected, group, 4, pn::rpn, 0, 2, values[2]);
  EXPECT_THAT(convert(input), ElementsAreArray(expected));
}

// NOLINTNEXTLINE
TEST(UMPToMIDI1, PitchBend) {
  constexpr auto group = std::uint8_t{1};
  constexpr auto channel = std::uint8_t{3};
  constexpr auto value = std::uint32_t{0xFFFF0000};

  constexpr auto pb = midi2::ump::m2cvm::pitch_bend{}.group(group).channel(channel).value(value);

  constexpr auto expected = midi2::ump::m1cvm::pitch_bend{}
                                .group(group)
                                .channel(channel)
                                .lsb_data((value >> (32 - 14)) & 0x7F)
                                .msb_data(((value >> (32 - 14)) >> 7) & 0x7F);

  std::array const input{std::uint32_t{get<0>(pb)}, std::uint32_t{get<1>(pb)}};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(std::uint32_t{get<0>(expected)}));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M1NoteOff) {
  midi2::ump::m1cvm::note_off off;
  auto const ump = std::uint32_t{get<0>(off)};
  std::array const input{ump};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(ump));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M1NoteOn) {
  midi2::ump::m1cvm::note_on non;
  auto const ump = std::uint32_t{get<0>(non)};
  std::array const input{ump};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(ump));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M1PolyPressure) {
  midi2::ump::m1cvm::poly_pressure poly_pressure;
  auto const ump = std::uint32_t{get<0>(poly_pressure)};
  std::array const input{ump};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(ump));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M1ControlChange) {
  midi2::ump::m1cvm::control_change control_change;
  auto const ump = std::uint32_t{get<0>(control_change)};
  std::array const input{ump};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(ump));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M1ProgramChange) {
  midi2::ump::m1cvm::program_change program_change;
  auto const ump = std::bit_cast<std::uint32_t>(get<0>(program_change));
  std::array const input{ump};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(ump));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M1ChannelPressure) {
  midi2::ump::m1cvm::channel_pressure channel_pressure;
  auto const ump = std::bit_cast<std::uint32_t>(get<0>(channel_pressure));
  std::array const input{ump};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(ump));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, M1PitchBend) {
  midi2::ump::m1cvm::pitch_bend pitch_bend;
  auto const ump = std::bit_cast<std::uint32_t>(get<0>(pitch_bend));
  std::array const input{ump};
  auto const actual = convert(input);
  EXPECT_THAT(actual, ElementsAre(ump));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, SystemMessagePassThrough) {
  midi2::ump::to_midi1 ump2m1;
  std::vector<std::uint32_t> output;
  std::vector<std::uint32_t> input;

  auto add = [&input]<typename T>(T const& ump) {
    static_assert(std::tuple_size_v<T> == 1);
    input.emplace_back(std::uint32_t{get<0>(ump)});
  };

  add(midi2::ump::system::midi_time_code{});
  add(midi2::ump::system::song_position_pointer{});
  add(midi2::ump::system::song_select{});
  add(midi2::ump::system::tune_request{});
  add(midi2::ump::system::timing_clock{});
  add(midi2::ump::system::sequence_start{});
  add(midi2::ump::system::sequence_continue{});
  add(midi2::ump::system::sequence_stop{});
  add(midi2::ump::system::active_sensing{});
  add(midi2::ump::system::reset{});

  for (auto const message : input) {
    ump2m1.push(message);
    while (!ump2m1.empty()) {
      output.push_back(ump2m1.pop());
    }
  }
  EXPECT_THAT(input, ContainerEq(output));
}

// The translator holds a cache which cannot be copied, so the translator itself can be neither copied nor moved.
static_assert(!std::is_copy_constructible_v<midi2::ump::to_midi1>);
static_assert(!std::is_move_constructible_v<midi2::ump::to_midi1>);
static_assert(!std::is_copy_assignable_v<midi2::ump::to_midi1>);
static_assert(!std::is_move_assignable_v<midi2::ump::to_midi1>);

// M2-104 section 3.2.1.2: a UMP MIDI 1.0 Protocol device may use Utility, SysEx8 and Mixed Data Set, Flex Data, and
// UMP Stream messages, so they are passed through unchanged.
template <typename T> class UMPToMIDI1PassThrough : public testing::Test {
public:
  static std::vector<std::uint32_t> words(T const& message) {
    std::vector<std::uint32_t> result;
    midi2::ump::apply(message, [&result](std::uint32_t const v) {
      result.push_back(v);
      return false;
    });
    return result;
  }
};
// clang-format off
using PassThroughTypes = ::testing::Types<
  midi2::ump::utility::jr_clock,
  midi2::ump::utility::jr_timestamp,
  midi2::ump::utility::delta_clockstamp_tpqn,
  midi2::ump::utility::delta_clockstamp,

  midi2::ump::data128::sysex8_in_1,
  midi2::ump::data128::sysex8_start,
  midi2::ump::data128::sysex8_continue,
  midi2::ump::data128::sysex8_end,
  midi2::ump::data128::mds_header,
  midi2::ump::data128::mds_payload,

  midi2::ump::stream::endpoint_discovery,
  midi2::ump::stream::endpoint_info_notification,
  midi2::ump::stream::device_identity_notification,
  midi2::ump::stream::endpoint_name_notification,
  midi2::ump::stream::product_instance_id_notification,
  midi2::ump::stream::jr_configuration_request,
  midi2::ump::stream::jr_configuration_notification,
  midi2::ump::stream::function_block_discovery,
  midi2::ump::stream::function_block_info_notification,
  midi2::ump::stream::function_block_name_notification,
  midi2::ump::stream::start_of_clip,
  midi2::ump::stream::end_of_clip,

  midi2::ump::flex_data::set_tempo,
  midi2::ump::flex_data::set_time_signature,
  midi2::ump::flex_data::set_metronome,
  midi2::ump::flex_data::set_key_signature,
  midi2::ump::flex_data::set_chord_name
  >;
// clang-format on
TYPED_TEST_SUITE(UMPToMIDI1PassThrough, PassThroughTypes);
// NOLINTNEXTLINE
TYPED_TEST(UMPToMIDI1PassThrough, PassThrough) {
  auto const input = this->words(TypeParam{});
  EXPECT_THAT(convert(input), ContainerEq(input));
}
// NOLINTNEXTLINE
TEST(UMPToMIDI1, TextPassesThrough) {
  auto const message =
      midi2::ump::flex_data::text_common{}.group(0).form(0).address(1).status_bank(1).status(1).data0('M').data1('I');
  auto const input = std::array{std::uint32_t{get<0>(message)}, std::uint32_t{get<1>(message)},
                                std::uint32_t{get<2>(message)}, std::uint32_t{get<3>(message)}};
  EXPECT_THAT(convert(input), ElementsAreArray(input));
}
// A NOOP carries no information, so it is discarded.
// NOLINTNEXTLINE
TEST(UMPToMIDI1, NoopIsDiscarded) {
  constexpr auto input = std::array{std::uint32_t{0x00000000}};
  EXPECT_THAT(convert(input), testing::IsEmpty());
}
// A Utility message with a reserved status is discarded.
// NOLINTNEXTLINE
TEST(UMPToMIDI1, ReservedUtilityIsDiscarded) {
  constexpr auto input = std::array{std::uint32_t{0x00F00000}};
  EXPECT_THAT(convert(input), testing::IsEmpty());
}

// reset() discards a partly received multi-word message, so it can't corrupt the next input.
// NOLINTNEXTLINE
TEST(UMPToMIDI1, ResetDiscardsPartialMessage) {
  midi2::ump::to_midi1 ump2m1;
  ump2m1.push(std::uint32_t{0x30167E7F});  // The first word of a two-word SysEx7 packet.
  ump2m1.reset();
  ump2m1.push(std::uint32_t{0x20903C40});  // A MIDI 1.0 Note On.
  std::vector<std::uint32_t> output;
  while (!ump2m1.empty()) {
    output.push_back(ump2m1.pop());
  }
  EXPECT_THAT(output, ElementsAre(std::uint32_t{0x20903C40}));
}

}  // end anonymous namespace
