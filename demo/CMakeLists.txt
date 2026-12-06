#===-- CMakeLists ----------------------------------------------------*- mode: cmake -*-===//
#
# midi2 library under the MIT license.
# See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
#
# SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
#===------------------------------------------------------------------------------------===//

add_subdirectory(ci_create_discovery)
add_subdirectory(ci_dispatcher)
add_subdirectory(ump_dispatcher_function)
add_subdirectory(midi1_to_ump)
add_subdirectory(send_ump)
add_subdirectory(pe_viewer)
add_subdirectory(pe_zlib_viewer)
if(APPLE)
  add_subdirectory(coremidi_device)
endif()
# pico_device is firmware for the Raspberry Pi Pico. It is built with the Pico SDK as a project of its own: see
# pico_device/CMakeLists.txt.
