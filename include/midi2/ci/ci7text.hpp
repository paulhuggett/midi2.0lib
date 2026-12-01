//===-- CI Text Codec ---------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

/// \file ci7text.hpp
/// \brief Transcoders between Unicode and the 7-bit text used by MIDI-CI Property Exchange.
///
/// MIDI-CI messages may only carry 7-bit data, so characters outside the ASCII range are written as JSON-style
/// \\uXXXX escape sequences (using UTF-16 surrogate pairs where necessary). The encoder writes the contents of a
/// JSON string value, so it also escapes the characters that JSON requires to be escaped. These are provided as
/// specializations of icubaby::transcoder<> so that they may be used in the same way as icubaby's own transcoders.

#ifndef MIDI2_CI_CI7TEXT_HPP
#define MIDI2_CI_CI7TEXT_HPP

// Standard library
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <type_traits>
#include <utility>

// icubaby library
#include "icubaby/icubaby.hpp"

// local includes
#include "midi2/utils.hpp"

namespace icubaby {

/// \brief Converts Unicode text to 7-bit MIDI-CI text.
///
/// The output is the contents of a JSON string value, as M2-103 requires for Property Exchange: it can be placed
/// between quotation marks. A quotation mark, a backslash, and the control characters U+0000 to U+001F are escaped
/// as JSON requires (\\", \\\\, \\b, \\f, \\n, \\r, \\t, or \\u00XX). Other ASCII characters are copied to the
/// output; all other code points are written as \\uXXXX escape sequences. Don't use it to encode a whole JSON document,
/// whose quotation marks and escape sequences would be escaped again.
///
/// \tparam InputEncoding  The type of the input code units (char8_t, char16_t, or char32_t).
template <unicode_char_type InputEncoding> class transcoder<InputEncoding, char> {
public:
  /// The type of the code units consumed by this transcoder.
  using input_type = InputEncoding;
  /// The type of the code units produced by this transcoder.
  using output_type = char;

  /// This member function is the heart of the transcoder. It accepts a single byte or code unit in the input encoding
  /// and, once an entire code point has been consumed, produces the equivalent code point expressed in the output
  /// encoding. Malformed input is detected and replaced with the Unicode replacement character (U+FFFD REPLACEMENT
  /// CHARACTER).
  ///
  /// \tparam OutputIterator  An output iterator type to which values of type transcoder::output_type can be written.
  /// \param code_unit  A code unit in the source encoding.
  /// \param dest  An output iterator to which the output sequence is written.
  /// \returns  Iterator one past the last element assigned.
  template <std::output_iterator<output_type> OutputIterator>
  OutputIterator operator()(input_type code_unit, OutputIterator dest) noexcept {
    static_assert(icubaby::longest_sequence_v<char32_t> == 1);
    std::array<char32_t, 2> out32{};
    // NOLINTNEXTLINE(llvm-qualified-auto,readability-qualified-auto)
    auto const first = std::begin(out32);
    // NOLINTNEXTLINE(llvm-qualified-auto,readability-qualified-auto)
    auto const last = src_to_32_(code_unit, first);
    std::for_each(first, last, [this, &dest](char32_t c) { dest = this->convert_from_32(c, dest); });
    return dest;
  }

  /// Call once the entire input sequence has been fed to operator(). This function
  /// ensures that the sequence did not end with a partial code point.
  ///
  /// \tparam OutputIterator  An output iterator type to which values of type transcoder::output_type can be written.
  /// \param dest  An output iterator to which the output sequence is written.
  /// \returns  Iterator one past the last element assigned.
  template <std::output_iterator<output_type> OutputIterator> constexpr OutputIterator end_cp(OutputIterator dest) {
    char32_t out32 = 0;
    if (auto* const out_pos = src_to_32_.end_cp(&out32); out_pos != &out32) {
      dest = this->convert_from_32(out32, dest);
    }
    return dest;
  }

  /// \brief Indicates whether the input was well-formed
  /// \returns True if the input was well-formed.
  [[nodiscard]] constexpr bool well_formed() const noexcept { return src_to_32_.well_formed(); }

  /// \brief Indicates whether a "partial" code point has been passed to operator().
  ///
  /// If true, one or more code units are required to build the complete code point.
  ///
  /// \returns True if a partial code-point has been passed to operator() and
  ///   false otherwise.
  [[nodiscard]] constexpr bool partial() const noexcept { return src_to_32_.partial(); }

private:
  transcoder<input_type, char32_t> src_to_32_;

  template <std::output_iterator<char> OutputIterator>
  OutputIterator convert_from_32(char32_t code_unit, OutputIterator dest) {
    // The characters that JSON requires to be escaped and which have a two-character escape sequence.
    auto escape = '\0';
    switch (code_unit) {
    case U'"': escape = '"'; break;
    case U'\\': escape = '\\'; break;
    case U'\b': escape = 'b'; break;
    case U'\f': escape = 'f'; break;
    case U'\n': escape = 'n'; break;
    case U'\r': escape = 'r'; break;
    case U'\t': escape = 't'; break;
    default: break;
    }
    if (escape != '\0') {
      *(dest++) = '\\';
      *(dest++) = escape;
      return dest;
    }
    // Other ASCII characters are copied, except the control characters (U+0000 to U+001F), which JSON requires to be
    // escaped. They, and every character outside ASCII, are written as \uXXXX.
    if (code_unit >= 0x20 && code_unit < (1U << 7)) {
      *(dest++) = static_cast<char>(code_unit);
      return dest;
    }

    std::array<char16_t, 2> out16{};
    // NOLINTNEXTLINE(llvm-qualified-auto,readability-qualified-auto)
    auto const first = out16.begin();
    // NOLINTNEXTLINE(llvm-qualified-auto,readability-qualified-auto)
    auto const last = icubaby::t32_16{}(code_unit, first);
    auto const to_hex = [](unsigned const v) constexpr { return static_cast<char>(v + ((v < 10) ? '0' : 'A' - 10)); };
    std::for_each(first, last, [&dest, &to_hex](char16_t const c) {
      *(dest++) = '\\';
      *(dest++) = 'u';
      *(dest++) = to_hex((static_cast<std::uint16_t>(c) >> 12) & 0x0F);
      *(dest++) = to_hex((static_cast<std::uint16_t>(c) >> 8) & 0x0F);
      *(dest++) = to_hex((static_cast<std::uint16_t>(c) >> 4) & 0x0F);
      *(dest++) = to_hex(static_cast<std::uint16_t>(c) & 0x0F);
    });
    return dest;
  }
};

/// \brief Converts 7-bit MIDI-CI text to Unicode.
///
/// The JSON escape sequences \\\", \\\\, \\/, \\b, \\f, \\n, \\r, \\t, and \\uXXXX are decoded. Input bytes with the
/// most significant bit set, unknown escape sequences, and malformed \\uXXXX sequences cause well_formed() to return
/// false.
///
/// \tparam OutputEncoding  The type of the output code units (char8_t, char16_t, or char32_t).
template <unicode_char_type OutputEncoding> class transcoder<char, OutputEncoding> {
public:
  /// The type of the code units consumed by this transcoder.
  using input_type = char;
  /// The type of the code units produced by this transcoder.
  using output_type = OutputEncoding;

  /// This member function is the heart of the transcoder. It accepts a single byte or code unit in the input encoding
  /// and, once an entire code point has been consumed, produces the equivalent code point expressed in the output
  /// encoding. Malformed input is detected and replaced with the Unicode replacement character (U+FFFD REPLACEMENT
  /// CHARACTER).
  ///
  /// \tparam OutputIterator  An output iterator type to which values of type transcoder::output_type can be written.
  /// \param code_unit  A code unit in the source encoding.
  /// \param dest  An output iterator to which the output sequence is written.
  /// \returns  Iterator one past the last element assigned.
  template <std::output_iterator<output_type> OutputIterator>
  OutputIterator operator()(input_type code_unit, OutputIterator dest) noexcept {
    if ((static_cast<std::byte>(code_unit) & std::byte{1U << 7}) != std::byte{0U}) {
      well_formed_ = false;
      return dest;
    }
    switch (state_) {
    case state::normal:
      if (code_unit == '\\') {
        state_ = state::escape;
      } else {
        dest = hex_to_32_.end_cp(dest);
        *(dest++) = static_cast<output_type>(code_unit);
      }
      break;

    case state::hex1:
    case state::hex2:
    case state::hex3:
      if (this->hex_char(code_unit)) {
        state_ = static_cast<state>(std::to_underlying(state_) + 1);
      } else {
        state_ = state::normal;
        hex_ = 0;
      }
      break;
    case state::hex4:
      if (this->hex_char(code_unit)) {
        dest = hex_to_32_(hex_, dest);
      }
      state_ = state::normal;
      hex_ = 0;
      break;
    case state::escape: dest = this->escape_char(code_unit, dest); break;
    }
    return dest;
  }

  /// Call once the entire input sequence has been fed to operator(). This function
  /// ensures that the sequence did not end with a partial code point.
  ///
  /// \tparam OutputIterator  An output iterator type to which values of type transcoder::output_type can be written.
  /// \param dest  An output iterator to which the output sequence is written.
  /// \returns  Iterator one past the last element assigned.
  template <std::output_iterator<output_type> OutputIterator> constexpr OutputIterator end_cp(OutputIterator dest) {
    dest = hex_to_32_.end_cp(dest);
    if (!hex_to_32_.well_formed() || state_ != state::normal) {
      well_formed_ = false;
    }
    return dest;
  }

  /// \brief Indicates whether the input was well-formed
  /// \returns True if the input was well-formed.
  [[nodiscard]] constexpr bool well_formed() const noexcept { return well_formed_; }  // src_to_32_.well_formed(); }

  /// \brief Indicates whether a "partial" code point has been passed to operator().
  ///
  /// This transcoder does not track partial code points (such as an incomplete escape sequence): call end_cp() and
  /// well_formed() instead.
  ///
  /// \returns False.
  [[nodiscard]] constexpr bool partial() const noexcept { return false; }  // src_to_32_.partial(); }

private:
  enum class state : std::uint8_t {
    normal,
    escape,
    hex1,
    hex2,
    hex3,
    hex4,
  };
  bool well_formed_ = true;
  state state_ = state::normal;
  std::uint_least16_t hex_ = 0;
  icubaby::transcoder<char16_t, output_type> hex_to_32_;

  template <std::output_iterator<output_type> OutputIterator>
  OutputIterator escape_char(input_type code_unit, OutputIterator dest) {
    if (code_unit == 'u') {
      state_ = state::hex1;
      hex_ = 0U;
    } else {
      switch (code_unit) {
      case 'b': code_unit = static_cast<output_type>(0x0008); break;  // backspace
      case 'f': code_unit = static_cast<output_type>(0x000C); break;  // form feed
      case 'n': code_unit = static_cast<output_type>(0x000A); break;  // line feed
      case 'r': code_unit = static_cast<output_type>(0x000D); break;  // carriage return
      case 't': code_unit = static_cast<output_type>(0x0009); break;  // tab
      case '"':
      case '\\':
      case '/': break;
      default: well_formed_ = false; break;
      }
      dest = hex_to_32_.end_cp(dest);
      *(dest++) = static_cast<output_type>(code_unit);
      state_ = state::normal;
    }
    return dest;
  }

  bool hex_char(char const code_unit) {
    auto delta = std::uint_least16_t{0};
    if (code_unit >= '0' && code_unit <= '9') {
      delta = '0';
    } else if (code_unit >= 'a' && code_unit <= 'f') {
      delta = 'a' - 10;
    } else if (code_unit >= 'A' && code_unit <= 'F') {
      delta = 'A' - 10;
    } else {
      well_formed_ = false;
      return false;
    }
    assert(static_cast<std::uint_least16_t>(code_unit) >= delta);
    hex_ <<= 4;
    hex_ |= static_cast<std::uint_least16_t>(code_unit) - delta;
    return true;
  }
};

}  // end namespace icubaby

namespace midi2 {
using icubaby::transcoder;
}  // end namespace midi2

#endif  // MIDI2_CI_CI7TEXT_HPP
