#===-- CMakeLists ----------------------------------------------------*- mode: cmake -*-===//
#
# midi2 library under the MIT license.
# See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
#
# SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
#===------------------------------------------------------------------------------------===//

cmake_minimum_required(VERSION 3.12)
project(midi2 VERSION 1.0 LANGUAGES CXX)

if ((CMAKE_MAJOR_VERSION GREATER_EQUAL 3 AND CMAKE_MINOR_VERSION GREATER_EQUAL 25) OR CMAKE_MAJOR_VERSION GREATER_EQUAL 4)
  cmake_policy(SET CMP0140 NEW)
endif()

option(MIDI2_WERROR    "Enable warnings-as-errors" No )
option(MIDI2_COVERAGE  "Enable code coverage"      No )
option(MIDI2_SANITIZE  "Enable sanitizers"         No )
option(MIDI2_FUZZTEST  "Enable Fuzz Testing"       No )
option(MIDI2_UNITTEST  "Enable Unit Testing"       Yes)
option(MIDI2_DEMO      "Enable the demo programs"  No )
option(MIDI2_DOC_EXAMPLES "Build (and test) the documentation's example programs" No)
option(MIDI2_BENCHMARK "Enable the benchmark"      No )
option(MIDI2_TEXT_COMMON_STRING "Enable std::string in the UMP text_common message class" No)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(FetchContent)
include(setup_target)

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG HEAD
)
FetchContent_Declare(
  icubaby
  GIT_REPOSITORY https://github.com/paulhuggett/icubaby.git
  GIT_TAG v1.5
)
if(MIDI2_FUZZTEST)
  # If we're fuzz testing, stop icubaby from dragging in Google Test.
  # This interferes with fuzztest's attempt to set up the library.
  set(ICUBABY_UNIT_TESTS No CACHE BOOL "Disable icubaby unit tests")
endif()
FetchContent_MakeAvailable(icubaby)

set(INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(adt_headers
  "${INCLUDE_DIR}/midi2/adt/bitfield.hpp"
  "${INCLUDE_DIR}/midi2/adt/fifo.hpp"
  "${INCLUDE_DIR}/midi2/adt/plru_cache.hpp"
  "${INCLUDE_DIR}/midi2/adt/uinteger.hpp"
)
set(bytestream_headers
  "${INCLUDE_DIR}/midi2/bytestream/bytestream_to_ump.hpp"
  "${INCLUDE_DIR}/midi2/bytestream/bytestream_types.hpp"
  "${INCLUDE_DIR}/midi2/bytestream/ump_to_bytestream.hpp"
  "${INCLUDE_DIR}/midi2/bytestream/usbm1_to_bytestream.hpp"
)
set(ci_headers
  "${INCLUDE_DIR}/midi2/ci/ci7text.hpp"
  "${INCLUDE_DIR}/midi2/ci/ci_create_message.hpp"
  "${INCLUDE_DIR}/midi2/ci/ci_dispatcher.hpp"
  "${INCLUDE_DIR}/midi2/ci/ci_dispatcher_backend.hpp"
  "${INCLUDE_DIR}/midi2/ci/ci_types.hpp"
)
set(ump_headers
  "${INCLUDE_DIR}/midi2/ump/ump_as_array.hpp"
  "${INCLUDE_DIR}/midi2/ump/ump_dispatcher.hpp"
  "${INCLUDE_DIR}/midi2/ump/ump_dispatcher_backend.hpp"
  "${INCLUDE_DIR}/midi2/ump/ump_sysex_writer.hpp"
  "${INCLUDE_DIR}/midi2/ump/ump_to_midi1.hpp"
  "${INCLUDE_DIR}/midi2/ump/ump_to_midi2.hpp"
  "${INCLUDE_DIR}/midi2/ump/ump_types.hpp"
  "${INCLUDE_DIR}/midi2/ump/ump_utils.hpp"
)
set(MIDI2_HEADERS
  ${adt_headers}
  ${bytestream_headers}
  ${ci_headers}
  ${ump_headers}
  "${INCLUDE_DIR}/midi2/dispatcher.hpp"
  "${INCLUDE_DIR}/midi2/mcoded7.hpp"
  "${INCLUDE_DIR}/midi2/midi2.hpp"
  "${INCLUDE_DIR}/midi2/translator.hpp"
  "${INCLUDE_DIR}/midi2/utils.hpp"
)
source_group(adt FILES ${adt_headers})
source_group(bytestream FILES ${bytestream_headers})
source_group(ci FILES ${ci_headers})
source_group(ump FILES ${ump_headers})

add_library(midi2 ${MIDI2_HEADERS}
  src/bytestream_to_ump.cpp
  src/ump_to_midi1.cpp
  src/ump_to_midi2.cpp
)
target_link_libraries(midi2 PUBLIC icubaby)
setup_target(midi2)
# MIDI2_TEXT_COMMON_STRING adds a member function to a class in a header, so the definition is needed by everything
# that uses midi2.
if(MIDI2_TEXT_COMMON_STRING)
  target_compile_definitions(midi2 PUBLIC MIDI2_TEXT_COMMON_STRING=1)
endif()
target_include_directories(midi2 PUBLIC
  $<BUILD_INTERFACE:${INCLUDE_DIR}>
  $<INSTALL_INTERFACE:include>
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
set(MIDI2_CONFIG_DESTINATION "share/${PROJECT_NAME}")
install(TARGETS midi2 EXPORT midi2-targets)
install(EXPORT midi2-targets NAMESPACE midi2:: DESTINATION "${MIDI2_CONFIG_DESTINATION}")
# The trailing slash installs the contents of the include directory rather than the directory itself.
install(DIRECTORY "${INCLUDE_DIR}/" DESTINATION include)
# The package configuration file finds icubaby before it imports the midi2 targets.
configure_package_config_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/midi2-config.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/midi2-config.cmake"
  INSTALL_DESTINATION "${MIDI2_CONFIG_DESTINATION}"
)
# The version file lets find_package() accept or reject the installed package when the caller asks for a version.
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/midi2-config-version.cmake"
  VERSION "${PROJECT_VERSION}"
  COMPATIBILITY SameMajorVersion
)
install(FILES
  "${CMAKE_CURRENT_BINARY_DIR}/midi2-config.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/midi2-config-version.cmake"
  DESTINATION "${MIDI2_CONFIG_DESTINATION}"
)


if(MIDI2_UNITTEST OR MIDI2_FUZZTEST OR MIDI2_DEMO OR MIDI2_DOC_EXAMPLES)
  enable_testing()
endif()

if(MIDI2_DOC_EXAMPLES)
  add_subdirectory(docs/examples)
endif(MIDI2_DOC_EXAMPLES)

if(MIDI2_DEMO)
  # The demo programs use the peejay JSON parser. We don't want its unit or system tests.
  set(PEEJAY_UNITTEST No)
  set(PEEJAY_SYSTEMTEST No)
  FetchContent_Declare(
    peejay
    GIT_REPOSITORY https://github.com/paulhuggett/peejay.git
    GIT_TAG v2.3.1
    GIT_SHALLOW Yes
  )
  # The compressed Property Exchange demo uses zlib to inflate property data. It needs only the static library: not
  # zlib's shared library, tests, or installation. It is a SYSTEM dependency so that warnings from its headers and
  # macros (such as the old-style cast in inflateInit()) are not reported in our code.
  set(ZLIB_BUILD_TESTING No)
  set(ZLIB_BUILD_SHARED No)
  set(ZLIB_INSTALL No)
  FetchContent_Declare(
    zlib
    GIT_REPOSITORY https://github.com/madler/zlib.git
    GIT_TAG v1.4
    GIT_SHALLOW Yes
    SYSTEM
  )
  FetchContent_MakeAvailable(peejay zlib)

  add_subdirectory(demo)
endif(MIDI2_DEMO)

if(MIDI2_FUZZTEST)
  set(FUZZTEST_FUZZING_MODE On)
  set(FUZZTEST_REPO_BRANCH "1635d42" CACHE STRING "FuzzTest repository branch.")
  message(STATUS "Getting fuzztest dependency at branch ${FUZZTEST_REPO_BRANCH}")
  FetchContent_Declare(
    fuzztest
    GIT_REPOSITORY https://github.com/google/fuzztest.git
    GIT_TAG ${FUZZTEST_REPO_BRANCH}
  )
  FetchContent_MakeAvailable(fuzztest)

  fuzztest_setup_fuzzing_flags()
  foreach(target gtest gmock gtest_main gmock_main)
    target_compile_features(${target} PUBLIC cxx_std_23)
  endforeach()
elseif(MIDI2_UNITTEST)
  # ------------------------------------------------------------
  # GoogleTest
  # ------------------------------------------------------------
  message(STATUS "Getting GoogleTest dependency")
  # We don't want to install either gtest or gmock.
  # set(INSTALL_GTEST Off CACHE BOOL "Disable gtest install")
  # set(INSTALL_GMOCK Off CACHE BOOL "Disable gmock install")

  # Tell gtest to link against the "Multi-threaded Debug DLL runtime library"
  # on Windows.
  set(gtest_force_shared_crt On CACHE BOOL "Always use msvcrt.dll")

  FetchContent_MakeAvailable(googletest)

  # Adjust some compilation options for the googletest targets
  foreach(target gtest gmock gtest_main gmock_main)
    if(TARGET ${target})
      target_compile_options(${target} PRIVATE
        $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:
        -Wno-deprecated-declarations
        -Wno-covered-switch-default>
      )
      target_compile_features(${target} PUBLIC cxx_std_23)
      target_compile_definitions(${target} PUBLIC GTEST_REMOVE_LEGACY_TEST_CASEAPI_=1)
      set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE On)
    endif()
  endforeach()
endif()

if (MIDI2_FUZZTEST OR MIDI2_UNITTEST)
  include(GoogleTest)

  add_subdirectory(unittests)
endif()

if(MIDI2_BENCHMARK)
  add_subdirectory(benchmark)
endif(MIDI2_BENCHMARK)
