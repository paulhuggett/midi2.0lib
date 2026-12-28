#===-- CMakeLists ----------------------------------------------------*- mode: cmake -*-===//
#
# midi2 library under the MIT license.
# See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
#
# SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
#===------------------------------------------------------------------------------------===//

add_executable(midi2_demo_pe_zlib_viewer pe_zlib_viewer.cpp mcoded7_decoder.hpp zlib_decoder.hpp)
target_link_libraries(midi2_demo_pe_zlib_viewer PRIVATE midi2 peejay::peejay ZLIB::ZLIBSTATIC)
target_compile_definitions(midi2_demo_pe_zlib_viewer PRIVATE ZLIB_CONST=1)
midi2_setup_target(midi2_demo_pe_zlib_viewer)

add_test(NAME midi2_demo_pe_zlib_viewer COMMAND midi2_demo_pe_zlib_viewer)
