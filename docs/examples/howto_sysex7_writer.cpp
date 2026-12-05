// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iostream>
#include <iterator>
#include <ranges>
#include <vector>

#include "midi2/ump/ump_dispatcher.hpp"
#include "midi2/ump/ump_sysex_writer.hpp"
#include "midi2/ump/ump_types.hpp"

namespace {

namespace d64 = midi2::ump::data64;

// Collects the bytes of the SysEx7 packets that make up a message.
struct receiver {
  std::vector<std::uint8_t> message;

  template <typename Packet> void append(Packet const& packet) {
    // A SysEx7 packet can be used as a range of its data bytes.
    std::ranges::copy(packet, std::back_inserter(message));
  }
  void complete() {
    std::cout << std::format("\nreceived {} bytes:", message.size());
    for (auto const b : message) {
      std::cout << std::format(" {:02X}", b);
    }
    std::cout << '\n';
    message.clear();
  }
};

}  // end anonymous namespace

int main() {
  auto dispatcher = midi2::ump::make_ump_function_dispatcher(receiver{});
  dispatcher.config()
      .data64
      .on_sysex7_in_1([](receiver& r, d64::sysex7_in_1 const& p) {
        r.message.clear();
        r.append(p);
        r.complete();
      })
      .on_sysex7_start([](receiver& r, d64::sysex7_start const& p) {
        r.message.clear();
        r.append(p);
      })
      .on_sysex7_continue([](receiver& r, d64::sysex7_continue const& p) { r.append(p); })
      .on_sysex7_end([](receiver& r, d64::sysex7_end const& p) {
        r.append(p);
        r.complete();
      });

  // Called with each SysEx7 packet: sends the packet's 32-bit words to the dispatcher.
  auto const send_packet = [&dispatcher](auto const& packet) {
    midi2::ump::apply(packet, [&dispatcher](std::uint32_t const word) {
      std::cout << std::format("{:08X} ", word);
      dispatcher.dispatch(word);
      return false;  // Continue with the next word
    });
  };
  // Splits the bytes written to it into SysEx7 packets on group 0.
  midi2::ump::sysex7_writer writer{0, send_packet};

  // A Universal Non-Real Time Identity Reply: 14 bytes, which need three packets.
  std::vector<std::uint8_t> const identity{0x7E, 0x7F, 0x06, 0x02, 0x7D, 0x01, 0x00,
                                           0x02, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00};
  // writer.out() is an output iterator for std::byte.
  std::ranges::copy(identity | std::views::transform([](std::uint8_t const b) { return std::byte{b}; }), writer.out());
  writer.flush();  // The message is complete: send the End packet.
}
