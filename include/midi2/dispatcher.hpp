//===-- Dispatcher Concept ----------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

/// \file dispatcher.hpp
/// \brief The dispatcher concept for MIDI message dispatchers.

#ifndef MIDI2_DISPATCHER_HPP
#define MIDI2_DISPATCHER_HPP

#include <concepts>
#include <type_traits>
#include <utility>

namespace midi2 {

/// \brief Concept defining the interface for a dispatcher object.
///
/// The dispatcher types provided by the library implement the protocol defined by this concept.
/// Type T must define the following two types:
///
/// - A type `input_type` which is the same as InputType.
/// - A type `config_type` which is the same as Config with any std::reference_wrapper<> and reference removed.
///
/// It must also define these functions:
///
/// - `dispatch(InputType{})`: Deliver a single value to the dispatcher.
/// - `config()`: access the configuration object. It must be callable on both a const and a non-const object.
///
/// The library's dispatchers also have a `reset()` member function which restores the dispatcher to its initial state,
/// dropping any partially processed message, but the concept doesn't require it.
///
/// Config is the configuration type, which may be a std::reference_wrapper<>. InputType is the type of the values
/// passed to dispatch(), and T is the type to be checked.
template <typename Config, typename InputType, typename T>
concept dispatcher = requires(T v) {
  /// Type of input messages
  requires std::same_as<typename std::remove_reference_t<T>::input_type, InputType>;
  /// The configuration type.
  requires std::same_as<typename std::remove_reference_t<T>::config_type,
                        std::remove_reference_t<std::unwrap_reference_t<Config>>>;

  { v.dispatch(InputType{}) };
  { v.config() } -> std::convertible_to<std::unwrap_reference_t<Config>&>;
  { std::as_const(v).config() } -> std::convertible_to<std::remove_reference_t<std::unwrap_reference_t<Config>> const&>;
};

}  // end namespace midi2

#endif  // MIDI2_DISPATCHER_HPP
