//===-- Footprint: discoverable synth -----------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// The synth from ump_synth, made discoverable. It answers UMP Endpoint Discovery and Function Block Discovery with UMP
// Stream notifications, and answers MIDI-CI Discovery (carried in SysEx7 packets) with a MIDI-CI Reply to Discovery.

#include <array>

#include "midi2/ci/ci_create_message.hpp"
#include "midi2/ci/ci_dispatcher.hpp"
#include "midi2/ump/ump_sysex_writer.hpp"
#include "synth.hpp"

using namespace midi2::literals;  // for the _b, _b7, _b14, and _b28 literals

namespace {

namespace ci = midi2::ci;
namespace data64 = midi2::ump::data64;
namespace stream = midi2::ump::stream;

constexpr auto ci_group = std::uint8_t{0};
constexpr auto my_muid = 0x0123456_b28;

bool send_word(std::uint32_t const w) {
  write_word(w);
  return false;  // Continue with the next word
}
template <typename Message> void send(Message const& message) {
  midi2::ump::apply(message, send_word);
}

// MIDI-CI

struct ci_context {};

struct ci_system : ci::dispatcher_backend::system_null<ci_context> {
  // Accept messages for this device's MUID. Messages sent to the broadcast MUID are always accepted.
  [[nodiscard]] static bool check_muid(ci_context&, std::uint8_t const group, ci::muid const m) {
    return group == ci_group && m == my_muid;
  }
};

struct ci_management : ci::dispatcher_backend::management_null<ci_context> {
  static void discovery(ci_context&, ci::header const& h, ci::discovery const&) {
    ci::header const reply_header{
        .device_id = 0x7F_b7, .version = 2_b7, .remote_muid = my_muid, .local_muid = h.remote_muid};
    ci::discovery_reply const reply{
        .manufacturer = {0x7D_b7, 0_b7, 0_b7},  // 7D: the manufacturer ID for prototyping and private use
        .family = 0x0001_b14,
        .model = 0x0002_b14,
        .version = {1_b7, 0_b7, 0_b7, 0_b7},
        .capability = 0x00_b7,
        .max_sysex_size = 32_b28,
        .output_path_id = 0_b7,
        .function_block = 0_b7,
    };
    midi2::ump::sysex7_writer writer{ci_group, [](auto const& packet) { send(packet); }};
    ci::create_message(writer.out(), ci::trivial_sentinel{}, reply_header, reply);
    writer.flush();
  }
};

struct ci_config {
  static constexpr std::size_t buffer_size = 32;  // Enough for a Discovery message
  [[no_unique_address]] ci_context context;
  [[no_unique_address]] ci_system system;
  [[no_unique_address]] ci_management management;
  [[no_unique_address]] ci::dispatcher_backend::profile_null<ci_context> profile;
  [[no_unique_address]] ci::dispatcher_backend::property_exchange_null<ci_context> property_exchange;
  [[no_unique_address]] ci::dispatcher_backend::process_inquiry_null<ci_context> process_inquiry;
};
ci::ci_dispatcher<ci_config> ci_dispatcher{0x7F_b7, ci_group, ci_config{}};

// Passes the data bytes of a SysEx7 packet to the MIDI-CI dispatcher.
template <typename Packet> void feed_ci(Packet const& packet, bool const start) {
  if (packet.group() != ci_group) {
    return;
  }
  if (start) {
    ci_dispatcher.reset();  // A new System Exclusive message begins
  }
  for (std::uint8_t const b : packet) {
    ci_dispatcher.dispatch(std::byte{b});
  }
}

// UMP

struct sysex_in : backend::data64_null<synth_context> {
  static void sysex7_in_1(synth_context&, data64::sysex7_in_1 const& p) { feed_ci(p, true); }
  static void sysex7_start(synth_context&, data64::sysex7_start const& p) { feed_ci(p, true); }
  static void sysex7_continue(synth_context&, data64::sysex7_continue const& p) { feed_ci(p, false); }
  static void sysex7_end(synth_context&, data64::sysex7_end const& p) { feed_ci(p, false); }
};

struct stream_in : backend::stream_null<synth_context> {
  static void endpoint_discovery(synth_context&, stream::endpoint_discovery const& m) {
    if (m.filter_requests(stream::endpoint_discovery::filter_mask::endpoint_info)) {
      send(stream::endpoint_info_notification{}
               .version_major(1U)
               .version_minor(1U)
               .static_function_blocks(1U)
               .number_function_blocks(1U)
               .midi2_protocol_capability(1U));
    }
  }
  static void function_block_discovery(synth_context&, stream::function_block_discovery const& m) {
    if ((m.block_num() == 0U || m.block_num() == 0xFFU) &&
        m.filter_requests(stream::function_block_discovery::filter_mask::info)) {
      send(stream::function_block_info_notification{}
               .block_active(1U)
               .block_num(0U)
               .direction(3U)
               .first_group(0U)
               .num_spanned(1U)
               .ci_message_version(2U)
               .max_sys8_streams(0U));
    }
  }
};

struct config {
  [[no_unique_address]] synth_context context;
  [[no_unique_address]] backend::utility_null<synth_context> utility;
  [[no_unique_address]] backend::system_null<synth_context> system;
  [[no_unique_address]] backend::m1cvm_null<synth_context> m1cvm;
  [[no_unique_address]] sysex_in data64;
  [[no_unique_address]] synth m2cvm;
  [[no_unique_address]] backend::data128_null<synth_context> data128;
  [[no_unique_address]] stream_in stream;
  [[no_unique_address]] backend::flex_data_null<synth_context> flex;
};
midi2::ump::ump_dispatcher<config> dispatcher{config{}};

}  // end anonymous namespace

int main() {
#ifdef FOOTPRINT_HOST
  // Endpoint Discovery, Function Block Discovery (all blocks), and a Note On, followed by a MIDI-CI Discovery from
  // MUID 0x0567890 to the broadcast MUID, split into SysEx7 packets.
  host_words = {0xF0000101, 0x0000001F, 0, 0, 0xF010FF01, 0, 0, 0, 0x40923C00, 0xC0000000};
  constexpr std::array discovery{0x7E_b, 0x7F_b, 0x0D_b, 0x70_b, 0x02_b, 0x10_b, 0x71_b, 0x59_b, 0x02_b, 0x7F_b,
                                 0x7F_b, 0x7F_b, 0x7F_b, 0x12_b, 0x23_b, 0x34_b, 0x79_b, 0x2E_b, 0x5D_b, 0x56_b,
                                 0x01_b, 0x00_b, 0x00_b, 0x00_b, 0x7F_b, 0x00_b, 0x02_b, 0x00_b, 0x00_b, 0x00_b};
  midi2::ump::sysex7_writer packets{ci_group, [](auto const& packet) {
                                      midi2::ump::apply(packet, [](std::uint32_t const w) {
                                        host_words.push_back(w);
                                        return false;
                                      });
                                    }};
  auto out = packets.out();
  for (auto const b : discovery) {
    *out++ = b;
  }
  packets.flush();
#endif
  while (more_words()) {
    dispatcher.dispatch(read_word());
  }
}

FOOTPRINT_ENTRY_POINT
