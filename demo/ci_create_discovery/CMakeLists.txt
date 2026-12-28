#===-- CMakeLists ----------------------------------------------------*- mode: cmake -*-===//
#
# midi2 library under the MIT license.
# See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
#
# SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
#===------------------------------------------------------------------------------------===//

add_executable(midi2_demo_ci_create_discovery ci_create_discovery.cpp)
target_link_libraries(midi2_demo_ci_create_discovery PRIVATE midi2)
midi2_setup_target(midi2_demo_ci_create_discovery)
add_test(NAME midi2_demo_ci_create_discovery COMMAND midi2_demo_ci_create_discovery)
