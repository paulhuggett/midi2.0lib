#===-- CMakeLists ----------------------------------------------------*- mode: cmake -*-===//
#
# midi2 library under the MIT license.
# See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
#
# SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
#===------------------------------------------------------------------------------------===//

# Measures the code and data size of midi2 in a set of small, realistic devices. See docs/reference/footprint.rst.
#
# Arm (the measurement):
#   cmake -S footprint -B build-footprint -G Ninja --toolchain arm-none-eabi.cmake
#   cmake --build build-footprint --target midi2_footprint_report
#
# Host (checks that each device handles its messages):
#   cmake -S footprint -B build-footprint-host -G Ninja
#   cmake --build build-footprint-host && ctest --test-dir build-footprint-host

cmake_minimum_required(VERSION 3.22)
project(midi2_footprint LANGUAGES CXX)

set(MIDI2_FOOTPRINT_CPU "cortex-m4" CACHE STRING "The -mcpu value for an Arm build")
set(MIDI2_FOOTPRINT_OPT "-Os" CACHE STRING "The optimization option")
option(MIDI2_FOOTPRINT_LTO "Use link-time optimization (the stack depth is not reported)" No)

get_filename_component(MIDI2_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

include(FetchContent)
# Keep this in step with the version of icubaby in ../CMakeLists.txt.
FetchContent_Declare(
  icubaby
  GIT_REPOSITORY https://github.com/paulhuggett/icubaby.git
  GIT_TAG v1.6
)
set(ICUBABY_UNIT_TESTS No CACHE BOOL "Disable icubaby unit tests")
FetchContent_MakeAvailable(icubaby)

set(programs baseline ump_synth din_midi1_synth din_midi2_synth discoverable_synth)

# The settings that a size-conscious firmware build would use.
set(compile_options ${MIDI2_FOOTPRINT_OPT} -ffunction-sections -fdata-sections)
set(link_options)
if(CMAKE_CROSSCOMPILING)
  list(APPEND compile_options
    -mcpu=${MIDI2_FOOTPRINT_CPU} -mthumb -mfloat-abi=soft
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-unwind-tables -fno-asynchronous-unwind-tables
  )
  list(APPEND link_options
    -mcpu=${MIDI2_FOOTPRINT_CPU} -mthumb -mfloat-abi=soft
    -nostartfiles --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections
  )
  if(MIDI2_FOOTPRINT_LTO)
    # CMake chooses the options, and an archiver (gcc-ar) which can index LTO objects.
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION Yes)
  else()
    # The call graph, with each function's stack use, from which footprint.py works out the worst-case stack depth.
    list(APPEND compile_options -fstack-usage -fcallgraph-info=su)
  endif()
endif()

# midi2's source files, built with the same settings as the programs. (The library's own CMake target adds hardening
# options which a firmware build would not use.)
add_library(midi2_footprint_lib STATIC
  "${MIDI2_ROOT}/src/bytestream_to_ump.cpp"
  "${MIDI2_ROOT}/src/ump_to_midi1.cpp"
  "${MIDI2_ROOT}/src/ump_to_midi2.cpp"
)
target_include_directories(midi2_footprint_lib PUBLIC "${MIDI2_ROOT}/include")
target_link_libraries(midi2_footprint_lib PUBLIC icubaby)
target_compile_features(midi2_footprint_lib PUBLIC cxx_std_23)
target_compile_definitions(midi2_footprint_lib PUBLIC NDEBUG $<$<NOT:$<BOOL:${CMAKE_CROSSCOMPILING}>>:FOOTPRINT_HOST>)
target_compile_options(midi2_footprint_lib PUBLIC ${compile_options})
set_target_properties(midi2_footprint_lib PROPERTIES CXX_EXTENSIONS No)

foreach(program IN LISTS programs)
  add_executable(midi2_footprint_${program} ${program}.cpp)
  target_link_libraries(midi2_footprint_${program} PRIVATE midi2_footprint_lib)
  target_link_options(midi2_footprint_${program} PRIVATE ${link_options})
  set_target_properties(midi2_footprint_${program} PROPERTIES CXX_EXTENSIONS No)
  if(CMAKE_CROSSCOMPILING)
    set_target_properties(midi2_footprint_${program} PROPERTIES SUFFIX ".elf")
    target_link_options(midi2_footprint_${program} PRIVATE "-Wl,-Map=$<TARGET_FILE_DIR:midi2_footprint_${program}>/${program}.map")
  endif()
endforeach()

if(CMAKE_CROSSCOMPILING)
  # Prints the table of results.
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(program_args)
  set(program_targets)
  foreach(program IN LISTS programs)
    list(APPEND program_targets midi2_footprint_${program})
    list(APPEND program_args "${program}=$<TARGET_FILE:midi2_footprint_${program}>")
  endforeach()
  add_custom_target(midi2_footprint_report
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/footprint.py"
            --build-dir "${CMAKE_BINARY_DIR}"
            --source-dir "${MIDI2_ROOT}"
            --settings "${MIDI2_FOOTPRINT_CPU} ${MIDI2_FOOTPRINT_OPT}$<$<BOOL:${MIDI2_FOOTPRINT_LTO}>: LTO>"
            ${program_args}
    DEPENDS ${program_targets}
    VERBATIM
  )
else()
  # Each program prints what its handlers receive and what it sends. Check that the devices really do their jobs.
  enable_testing()
  foreach(program IN LISTS programs)
    if(NOT program STREQUAL "baseline")
      add_test(NAME midi2_footprint_${program} COMMAND midi2_footprint_${program})
    endif()
  endforeach()
  set_tests_properties(midi2_footprint_ump_synth PROPERTIES PASS_REGULAR_EXPRESSION
    "^note_on 2 60 49152\ncc 2 7 2147483648\nbend 2 305419896 0\nnote_off 2 60 0\n$")
  set_tests_properties(midi2_footprint_din_midi1_synth PROPERTIES PASS_REGULAR_EXPRESSION
    "^note_on 2 60 127\nnote_on 2 60 0\ncc 2 7 100\nbend 2 8193 0\n$")
  set_tests_properties(midi2_footprint_din_midi2_synth PROPERTIES PASS_REGULAR_EXPRESSION
    "^note_on 2 60 65535\nnote_off 2 60 32768\ncc 2 7 3374617161\nbend 2 2147745824 0\n$")
  # Endpoint Info Notification, Function Block Info Notification, the Note On, then a MIDI-CI Reply to Discovery
  # (sub-ID 2 = 0x71) in SysEx7 packets.
  set_tests_properties(midi2_footprint_discoverable_synth PROPERTIES PASS_REGULAR_EXPRESSION
    "^tx F0010101\ntx 81000200\ntx 00000000\ntx 00000000\ntx F0118003\ntx 00010200\ntx 00000000\ntx 00000000\nnote_on 2 60 49152\ntx 30167E7F\ntx 0D71[0-9A-F]+\n(tx [0-9A-F]+\n)*tx 303[0-9A-F]+\ntx [0-9A-F]+\n$")
endif()
