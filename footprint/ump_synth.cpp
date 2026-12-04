//===-- Footprint: UMP synth --------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// A UMP-native MIDI 2.0 synth. It receives UMP words and plays notes.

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

}  // end anonymous namespace

int main() {
#ifdef FOOTPRINT_HOST
  // Note On, Control Change, Pitch Bend, and Note Off on channel 2, then a MIDI 1.0 Note On which is ignored.
  host_words = {0x40923C00, 0xC0000000, 0x40B20700, 0x80000000, 0x40E20000,
                0x12345678, 0x40823C00, 0x00000000, 0x20903C7F};
#endif
  while (more_words()) {
    dispatcher.dispatch(read_word());
  }
}

FOOTPRINT_ENTRY_POINT
