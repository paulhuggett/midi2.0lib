//===-- Footprint: DIN MIDI 1.0 synth -----------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// A synth with a 5-pin DIN MIDI 1.0 input. Each byte from the UART is turned into MIDI 1.0 UMP by bytestream::to_ump
// and dispatched to handlers for the MIDI 1.0 Channel Voice messages. Compare din_midi2_synth, which translates the
// messages to MIDI 2.0 first.

#include "midi2/bytestream/bytestream_to_ump.hpp"
#include "synth.hpp"

namespace {

namespace m1cvm = midi2::ump::m1cvm;

struct midi1_synth : backend::m1cvm_null<synth_context> {
  static void note_on(synth_context&, m1cvm::note_on const& m) { VOICE(note_on, m.channel(), m.note(), m.velocity()); }
  static void note_off(synth_context&, m1cvm::note_off const& m) {
    VOICE(note_off, m.channel(), m.note(), m.velocity());
  }
  static void control_change(synth_context&, m1cvm::control_change const& m) {
    VOICE(cc, m.channel(), m.controller(), m.value());
  }
  static void pitch_bend(synth_context&, m1cvm::pitch_bend const& m) {
    VOICE(bend, m.channel(), (static_cast<unsigned>(m.msb_data()) << 7) | m.lsb_data(), 0U);
  }
};

struct config {
  [[no_unique_address]] synth_context context;
  [[no_unique_address]] backend::utility_null<synth_context> utility;
  [[no_unique_address]] backend::system_null<synth_context> system;
  [[no_unique_address]] midi1_synth m1cvm;
  [[no_unique_address]] backend::data64_null<synth_context> data64;
  [[no_unique_address]] backend::m2cvm_null<synth_context> m2cvm;
  [[no_unique_address]] backend::data128_null<synth_context> data128;
  [[no_unique_address]] backend::stream_null<synth_context> stream;
  [[no_unique_address]] backend::flex_data_null<synth_context> flex;
};
midi2::ump::ump_dispatcher<config> dispatcher{config{}};
midi2::bytestream::to_ump bytestream_to_ump{0};

}  // end anonymous namespace

int main() {
#ifdef FOOTPRINT_HOST
  // Note On, a running-status Note On with velocity 0, Control Change, and Pitch Bend on channel 2.
  host_bytes = {0x92, 0x3C, 0x7F, 0x3C, 0x00, 0xB2, 0x07, 0x64, 0xE2, 0x01, 0x40};
#endif
  while (more_bytes()) {
    bytestream_to_ump.push(read_byte());
    while (!bytestream_to_ump.empty()) {
      dispatcher.dispatch(bytestream_to_ump.pop());
    }
  }
}

FOOTPRINT_ENTRY_POINT
