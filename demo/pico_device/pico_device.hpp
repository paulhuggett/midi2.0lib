//===-- Demo Pico Device ------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// The values that the device's USB descriptors (usb_descriptors.cpp) share with its UMP and MIDI-CI messages
// (pico_device.cpp).

#ifndef MIDI2_DEMO_PICO_DEVICE_HPP
#define MIDI2_DEMO_PICO_DEVICE_HPP

#include <cstdint>
#include <string_view>

namespace pico_device {

// The build defines MIDI2_PICO_ENDPOINT_NAME (see CMakeLists.txt). The name is both the USB product name and the UMP
// endpoint name.
constexpr auto endpoint_name = std::string_view{MIDI2_PICO_ENDPOINT_NAME};
// The name of the device's function block, which is also the name of its USB Group Terminal Block.
constexpr auto function_block_name = std::string_view{"midi2lib Block"};

// The device has a single bidirectional function block which spans one group. It is also described by a USB Group
// Terminal Block.
constexpr auto function_block_number = std::uint8_t{0};
constexpr auto function_block_group = std::uint8_t{0};

}  // end namespace pico_device

#endif  // MIDI2_DEMO_PICO_DEVICE_HPP
