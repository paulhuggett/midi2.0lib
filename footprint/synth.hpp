//===-- Footprint synth -------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

/// \file synth.hpp
/// \brief The MIDI 2.0 Channel Voice handling shared by the footprint programs.
///
/// A minimal synth which responds to Note On, Note Off, Control Change, and Pitch Bend. Every other message is
/// handled by the library's "null" backends, which do nothing.

#ifndef MIDI2_FOOTPRINT_SYNTH_HPP
#define MIDI2_FOOTPRINT_SYNTH_HPP

#include "harness.hpp"
#include "midi2/ump/ump_dispatcher.hpp"

namespace backend = midi2::ump::dispatcher_backend;

struct synth_context {};

struct synth : backend::m2cvm_null<synth_context> {
  static void note_on(synth_context&, midi2::ump::m2cvm::note_on const& m) {
    VOICE(note_on, m.channel(), m.note(), m.velocity());
  }
  static void note_off(synth_context&, midi2::ump::m2cvm::note_off const& m) {
    VOICE(note_off, m.channel(), m.note(), m.velocity());
  }
  static void control_change(synth_context&, midi2::ump::m2cvm::control_change const& m) {
    VOICE(cc, m.channel(), m.controller(), m.value());
  }
  static void pitch_bend(synth_context&, midi2::ump::m2cvm::pitch_bend const& m) {
    VOICE(bend, m.channel(), m.value(), 0U);
  }
};

#endif  // MIDI2_FOOTPRINT_SYNTH_HPP
