#===-- CMakeLists ----------------------------------------------------*- mode: cmake -*-===//
#
# midi2 library under the MIT license.
# See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
#
# SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
#===------------------------------------------------------------------------------------===//

# A USB MIDI 2.0 device for the Raspberry Pi Pico which the MIDI 2.0 Workbench can connect to: the firmware counterpart
# of the coremidi_device demo. It is a project of its own, built with the Raspberry Pi Pico SDK (version 2.0 or later)
# and its Arm toolchain, rather than part of the library's build:
#
#   cmake -S demo/pico_device -B build-pico -G Ninja -DPICO_SDK_PATH=/path/to/pico-sdk
#   cmake --build build-pico
#
# Copy build-pico/midi2_demo_pico_device.uf2 to the board while it is in BOOTSEL mode. Set PICO_BOARD (for example,
# -DPICO_BOARD=pico2) to build for a different board.

cmake_minimum_required(VERSION 3.22)

# Firmware is built for size unless another build type is requested. (The Pico SDK would otherwise choose Release.)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE MinSizeRel CACHE STRING "The build type" FORCE)
endif()
set(PICO_BOARD pico CACHE STRING "The board for which the device is built")
set(MIDI2_PICO_ENDPOINT_NAME "midi2lib Pico Device" CACHE STRING "The device's UMP endpoint name and USB product name")
option(MIDI2_PICO_DEBUG "Start with debug logging turned on" No)
option(MIDI2_WERROR "Treat warnings in the demo's own sources as errors" No)
set(MIDI2_PICO_PEER_SYSEX_SIZE 0 CACHE STRING
  "If not 0, the largest System Exclusive message (from 128 bytes) that the device sends to any other device, whatever size that device reports. Use this to see chunked Property Exchange replies.")

# The Pico SDK must be imported before the project is declared.
if(NOT PICO_SDK_PATH AND DEFINED ENV{PICO_SDK_PATH})
  set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()
if(NOT PICO_SDK_PATH OR NOT EXISTS "${PICO_SDK_PATH}/external/pico_sdk_import.cmake")
  message(FATAL_ERROR "Set PICO_SDK_PATH to the location of the Raspberry Pi Pico SDK")
endif()
set(PICO_SDK_PATH "${PICO_SDK_PATH}" CACHE PATH "The location of the Raspberry Pi Pico SDK")
include("${PICO_SDK_PATH}/external/pico_sdk_import.cmake")

project(midi2_pico_device LANGUAGES C CXX ASM)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED Yes)
set(CMAKE_CXX_EXTENSIONS No)

if(PICO_SDK_VERSION_STRING VERSION_LESS "2.0.0")
  message(FATAL_ERROR "The Raspberry Pi Pico SDK version 2.0.0 or later is required (found ${PICO_SDK_VERSION_STRING})")
endif()
pico_sdk_init()

get_filename_component(MIDI2_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

include(FetchContent)
# Keep these in step with ../../CMakeLists.txt.
set(ICUBABY_UNIT_TESTS No CACHE BOOL "Disable icubaby unit tests")
FetchContent_Declare(
  icubaby
  GIT_REPOSITORY https://github.com/paulhuggett/icubaby.git
  GIT_TAG v1.5
)
set(PEEJAY_UNITTEST No)
set(PEEJAY_SYSTEMTEST No)
set(PEEJAY_DOC_EXAMPLES No)
FetchContent_Declare(
  peejay
  GIT_REPOSITORY https://github.com/paulhuggett/peejay.git
  GIT_TAG v2.3.1
  GIT_SHALLOW Yes
)
# The tusb_ump TinyUSB class driver. It has no CMake build of its own: its source is compiled with the device's.
FetchContent_Declare(
  tusb_ump
  GIT_REPOSITORY https://github.com/midi2-dev/tusb_ump.git
  GIT_TAG v0.8.0
  GIT_SHALLOW Yes
)
FetchContent_MakeAvailable(icubaby peejay tusb_ump)
# peejay always adds its pj2-dump tool, which is a host program and cannot be linked for the board.
if(TARGET pj2-dump)
  set_target_properties(pj2-dump PROPERTIES EXCLUDE_FROM_ALL Yes)
endif()

# midi2's source files. (The library's own CMake target adds hardening options which a firmware build doesn't use.)
add_library(midi2_pico STATIC
  "${MIDI2_ROOT}/src/bytestream_to_ump.cpp"
  "${MIDI2_ROOT}/src/ump_to_midi1.cpp"
  "${MIDI2_ROOT}/src/ump_to_midi2.cpp"
)
target_include_directories(midi2_pico PUBLIC "${MIDI2_ROOT}/include")
target_link_libraries(midi2_pico PUBLIC icubaby)

add_executable(midi2_demo_pico_device
  pico_device.cpp
  usb_descriptors.cpp
  "${tusb_ump_SOURCE_DIR}/ump_device.cpp"
)
# TinyUSB finds tusb_config.h in this directory.
target_include_directories(midi2_demo_pico_device PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(midi2_demo_pico_device SYSTEM PRIVATE "${tusb_ump_SOURCE_DIR}")
target_compile_definitions(midi2_demo_pico_device PRIVATE
  "MIDI2_PICO_ENDPOINT_NAME=\"${MIDI2_PICO_ENDPOINT_NAME}\""
  "MIDI2_PICO_DEBUG=$<BOOL:${MIDI2_PICO_DEBUG}>"
  "MIDI2_PICO_PEER_SYSEX_SIZE=${MIDI2_PICO_PEER_SYSEX_SIZE}"
  # GCC's call graph (-fstack-usage -fcallgraph-info=su) puts the worst case at a little under 2 KB, the SDK's
  # default. Reserve the whole of the 4 KB scratch bank that holds the stack instead.
  PICO_STACK_SIZE=0x1000
)
# The demo's own sources are built with warnings.
set(warning_options -Wall -Wextra)
if(MIDI2_WERROR)
  list(APPEND warning_options -Werror)
endif()
set_source_files_properties(pico_device.cpp usb_descriptors.cpp PROPERTIES COMPILE_OPTIONS "${warning_options}")
target_link_libraries(midi2_demo_pico_device PRIVATE
  midi2_pico
  peejay::peejay
  pico_rand
  pico_stdlib
  pico_unique_id
  tinyusb_device
)
# The log is written to the board's UART. The USB port carries only MIDI.
pico_enable_stdio_uart(midi2_demo_pico_device 1)
pico_enable_stdio_usb(midi2_demo_pico_device 0)
pico_add_extra_outputs(midi2_demo_pico_device)
