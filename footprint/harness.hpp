//===-- Footprint harness -----------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

/// \file harness.hpp
/// \brief Stand-ins for a device's hardware, shared by the footprint programs.
///
/// On the target, input is read from and output written to volatile memory-mapped registers, so the compiler can
/// neither remove nor constant-fold the code being measured. On the host (FOOTPRINT_HOST defined), input comes from a
/// script and output is printed, so that each program can be checked before it is measured.

#ifndef MIDI2_FOOTPRINT_HARNESS_HPP
#define MIDI2_FOOTPRINT_HARNESS_HPP

#include <cstddef>
#include <cstdint>

#ifdef FOOTPRINT_HOST
#include <cstdio>
#include <vector>

inline std::vector<std::uint32_t> host_words;
inline std::vector<std::uint8_t> host_bytes;
inline std::size_t host_word_index = 0;
inline std::size_t host_byte_index = 0;

[[nodiscard]] inline bool more_words() {
  return host_word_index < host_words.size();
}
[[nodiscard]] inline bool more_bytes() {
  return host_byte_index < host_bytes.size();
}
inline std::uint32_t read_word() {
  return host_words.at(host_word_index++);
}
inline std::byte read_byte() {
  return std::byte{host_bytes.at(host_byte_index++)};
}
inline void write_word(std::uint32_t const w) {
  std::printf("tx %08X\n", static_cast<unsigned>(w));
}
inline void voice(char const* const what, unsigned const a, unsigned const b, unsigned const c) {
  std::printf("%s %u %u %u\n", what, a, b, c);
}
// Reports an event for the "synth engine".
#define VOICE(what, a, b, c) voice(#what, a, b, c)

#else

[[nodiscard]] inline bool more_words() {
  return true;
}
[[nodiscard]] inline bool more_bytes() {
  return true;
}
[[nodiscard]] inline std::uint32_t read_word() {
  return *reinterpret_cast<std::uint32_t volatile*>(0x40000000);
}
[[nodiscard]] inline std::byte read_byte() {
  return std::byte{*reinterpret_cast<std::uint8_t volatile*>(0x40000004)};
}
inline void write_word(std::uint32_t const w) {
  *reinterpret_cast<std::uint32_t volatile*>(0x40000008) = w;
}
// Register numbers for the "synth engine".
inline constexpr unsigned note_on_reg = 0;
inline constexpr unsigned note_off_reg = 1;
inline constexpr unsigned cc_reg = 2;
inline constexpr unsigned bend_reg = 3;
inline void voice_reg(unsigned const reg, unsigned const a, unsigned const b, unsigned const c) {
  auto* const p = reinterpret_cast<std::uint32_t volatile*>(0x40001000 + reg * 16);
  p[0] = a;
  p[1] = b;
  p[2] = c;
}
// Reports an event for the "synth engine".
#define VOICE(what, a, b, c) voice_reg(what##_reg, a, b, c)

// The programs are linked without the C runtime's startup files, which normally define this. It is used to register
// the destructors of static objects.
extern "C" {
inline void* __dso_handle = nullptr;
}

#endif  // FOOTPRINT_HOST

// The entry point when linked without the C runtime's startup files.
#ifdef FOOTPRINT_HOST
#define FOOTPRINT_ENTRY_POINT
#else
#define FOOTPRINT_ENTRY_POINT             \
  extern "C" [[noreturn]] void _start() { \
    main();                               \
    for (;;) {                            \
    }                                     \
  }
#endif

#endif  // MIDI2_FOOTPRINT_HARNESS_HPP
