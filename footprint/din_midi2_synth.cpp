//===-- Footprint: DIN MIDI 2.0 synth -----------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// The synth from ump_synth with a 5-pin DIN MIDI 1.0 input. Each byte from the UART is turned into MIDI 1.0 UMP by
// bytestream::to_ump, translated to MIDI 2.0 by ump::to_midi2, then dispatched.

#include "midi2/bytestream/bytestream_to_ump.hpp"
#include "midi2/ump/ump_to_midi2.hpp"
#include "synth.hpp"

namespace {

struct config {
  [[no_unique_address]] synth_context context;
  [[no_unique_address]] backend::utility_null<synth_context> utility;
  [[no_unique_address]] backend::system_null<synth_context> system;
  [[no_unique_address]] backend::m1cvm_null<synth_context> m1cvm;
  [[no_unique_address]] backend::data64_null<synth_context> data64;
  [[no_unique_address]] synth m2cvm;
  [[no_unique_address]] backend::data128_null<synth_context> data128;
  [[no_unique_address]] backend::stream_null<synth_context> stream;
  [[no_unique_address]] backend::flex_data_null<synth_context> flex;
};
midi2::ump::ump_dispatcher<config> dispatcher{config{}};
midi2::bytestream::to_ump bytestream_to_ump{0};
midi2::ump::to_midi2 midi1_to_midi2;

}  // end anonymous namespace

int main() {
#ifdef FOOTPRINT_HOST
  // Note On, a running-status Note On with velocity 0 (which becomes Note Off), Control Change, and Pitch Bend on
  // channel 2.
  host_bytes = {0x92, 0x3C, 0x7F, 0x3C, 0x00, 0xB2, 0x07, 0x64, 0xE2, 0x01, 0x40};
#endif
  while (more_bytes()) {
    bytestream_to_ump.push(read_byte());
    while (!bytestream_to_ump.empty()) {
      midi1_to_midi2.push(bytestream_to_ump.pop());
      while (!midi1_to_midi2.empty()) {
        dispatcher.dispatch(midi1_to_midi2.pop());
      }
    }
  }
}

FOOTPRINT_ENTRY_POINT
