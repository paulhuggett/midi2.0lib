#===-- CMakeLists ----------------------------------------------------*- mode: cmake -*-===//
#
# midi2 library under the MIT license.
# See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
#
# SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
#===------------------------------------------------------------------------------------===//

add_executable (midi2_unittests
  test_bitfield.cpp
  test_bytestream_to_ump.cpp
  test_ci7.cpp
  test_ci_create_message.cpp
  test_ci_dispatcher.cpp
  test_ci_dispatcher_backend.cpp
  test_ci_types.cpp
  test_fifo.cpp
  test_mcoded7.cpp
  test_plru_cache.cpp
  test_scale.cpp
  test_ump_bytestream_round_trip.cpp
  test_ump_dispatcher.cpp
  test_ump_dispatcher_backend.cpp
  test_ump_sysex_writer.cpp
  test_ump_to_bytestream.cpp
  test_ump_to_midi1.cpp
  test_ump_to_midi2.cpp
  test_ump_types.cpp
  test_usbm1_to_bytestream.cpp
  test_utils.cpp
)
target_compile_definitions(midi2_unittests PRIVATE
  MIDI2_FUZZTEST=$<BOOL:${MIDI2_FUZZTEST}>
  MIDI2_TEST_EXPECT_TEXT_COMMON_STRING=$<BOOL:${MIDI2_TEXT_COMMON_STRING}>
)
target_link_libraries(midi2_unittests PRIVATE midi2)
midi2_setup_target(midi2_unittests PEDANTIC $<NOT:$<BOOL:${MIDI2_FUZZTEST}>>)

set(clang_options )
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang$")
  set(extra_flags
    -Wno-exit-time-destructors
    -Wno-global-constructors
    -Wno-unneeded-member-function
    -Wno-unused-member-function
    -Wno-used-but-marked-unused
  )
  foreach(flag IN LISTS extra_flags)
    midi2_flag_if_available(${flag} new_flag)
    list(APPEND clang_options ${new_flag})
  endforeach()
endif()
set(gcc_options)
set(msvc_options -wd4702) # unreachable code.
target_compile_options(
  midi2_unittests
  PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:${clang_options}>
    $<$<CXX_COMPILER_ID:GNU>:${gcc_options}>
    $<$<CXX_COMPILER_ID:MSVC>:${msvc_options}>
)

if (MIDI2_FUZZTEST)
  target_link_libraries(midi2_unittests PRIVATE gtest gmock)
  link_fuzztest(midi2_unittests)
else ()
  target_link_libraries(midi2_unittests PRIVATE gmock_main)
endif (MIDI2_FUZZTEST)

include(GoogleTest)
gtest_discover_tests(midi2_unittests DISCOVERY_MODE PRE_TEST)
