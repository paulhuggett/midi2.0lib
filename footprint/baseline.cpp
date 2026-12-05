//===-- Footprint baseline ----------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// The same harness as the devices, with no midi2 code. Its size is subtracted from each device's.

#include <utility>

#include "harness.hpp"

int main() {
  while (more_words()) {
    auto const w = read_word();
    VOICE(note_on, w, w >> 8, w >> 16);
    write_word(static_cast<std::uint32_t>(std::to_underlying(read_byte())));
  }
}

FOOTPRINT_ENTRY_POINT
