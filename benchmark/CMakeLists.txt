#===-- CMakeLists ------------------------------------------------------------*- C++ -*-===//
#
# midi2 library under the MIT license.
# See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
#
# SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
#===------------------------------------------------------------------------------------===//

include(FetchContent)
# Prefer an installed copy of the library. FIND_PACKAGE_ARGS was added in CMake 3.24: older versions always fetch it.
set(find_benchmark)
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.24)
  set(find_benchmark FIND_PACKAGE_ARGS NAMES benchmark)
endif()
# We don't want the library's own tests. They need Google Test.
set(BENCHMARK_ENABLE_TESTING No)
FetchContent_Declare(
  benchmark
  GIT_REPOSITORY https://github.com/google/benchmark.git
  GIT_TAG        v1.9.4
  ${find_benchmark}
)
FetchContent_MakeAvailable(benchmark)

add_executable(midi2_benchmark m2benchmark.cpp)
midi2_setup_target(midi2_benchmark)
target_link_libraries(midi2_benchmark PRIVATE midi2 benchmark::benchmark)

set(clang_options
  -Wno-exit-time-destructors
  -Wno-global-constructors
  -Wno-used-but-marked-unused
)
set(gcc_options)
set(msvc_options -wd4702) # unreachable code.
target_compile_options(midi2_benchmark PRIVATE
  $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:${clang_options}>
  $<$<CXX_COMPILER_ID:GNU>:${gcc_options}>
  $<$<CXX_COMPILER_ID:MSVC>:${msvc_options}>
)
