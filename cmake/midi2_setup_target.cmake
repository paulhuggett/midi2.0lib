
# SPDX-FileCopyrightText: Copyright © 2022 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
# MIT License
#
# Copyright (c) 2022-2024 Paul Bowen-Huggett
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

include (CheckCXXCompilerFlag)
include (CheckLinkerFlag)

# flag if available
# ~~~~~~~~~~~~~~~~~
# If the compiler accepts the command-line flag given by the
# 'flag' parameter, 'result' is set to flag otherwise to an
# empty string.
function(midi2_flag_if_available flag result)
  string(MAKE_C_IDENTIFIER "MIDI2_HAS_${flag}" flag_var)
  check_cxx_compiler_flag(${flag} ${flag_var})
  if (${flag_var})
    set(${result} ${flag})
  else()
    unset(${result})
  endif()
  set(${result} "${${result}}" PARENT_SCOPE)
endfunction()


function (midi2_setup_target target)
  cmake_parse_arguments (
    arg # prefix
    "" # options
    "PEDANTIC" # one-value-keywords
    "" # multi-value-keywords
    ${ARGN}
  )
  # PEDANTIC defaults to "Yes".
  if ("${arg_PEDANTIC}" STREQUAL "")
    set (arg_PEDANTIC "Yes")
  endif ()

  set (clang_warning_options
    -Weverything
    -Wno-c++14-extensions
    -Wno-c++98-compat
    -Wno-c++98-compat-pedantic
    -Wno-c99-extensions
    -Wno-documentation-unknown-command
    -Wno-packed
    -Wno-padded
    -Wno-switch-default
    -Wno-undef
    -Wno-weak-vtables
  )
  # Some clang warning switches are not available in all versions of the compiler.
  if (CMAKE_CXX_COMPILER_ID MATCHES "Clang$")
    # Set flags that are not available in all versions of clang.
    set(extra_flags
      -Wno-c++20-compat
      -Wno-c++2a-compat
      -Wno-covered-switch-default
      -Wno-ctad-maybe-unsupported
      -Wno-missing-include-dirs
      -Wno-poison-system-directories
      -Wno-unsafe-buffer-usage
      -Wno-switch-enum
    )
    foreach(flag IN LISTS extra_flags)
      midi2_flag_if_available(${flag} new_flag)
      list(APPEND clang_warning_options ${new_flag})
    endforeach()
  endif ()

  set (gcc_warning_options
    -Wall
    -Wextra
    -Wtrampolines
    -pedantic
  )
  if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    check_cxx_compiler_flag (-Wbidi-chars=any MIDI2_GCC_W_BIDI_CHARS)
    list (APPEND gcc_warning_options $<$<BOOL:${MIDI2_GCC_W_BIDI_CHARS}>:-Wbidi-chars=any>)
  endif()

  set (msvc_warning_options
    -W4
    -wd4324 # 4324: structure was padded due to alignment specifier
    -wd4068 # 4068: unknown pragma
  )

  set (clang_options
    -fstack-protector-strong
  )
  set (gcc_options
    -fstack-clash-protection
    -fstack-protector-strong
    -fPIE
    -pie
    -U_FORTIFY_SOURCE
    -D_FORTIFY_SOURCE=3
  )
  set (msvc_options /bigobj)

  # (The LINUX variable needs CMake 3.25.)
  if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # TODO: On AArch64 use -mbranch-protection=standard?
    list (APPEND clang_options -fstack-clash-protection)
    list (APPEND gcc_options   -fstack-clash-protection)

    check_cxx_compiler_flag(-fcf-protection=full MIDI2_FCF_PROTECTION_FULL)
    list (APPEND clang_options $<$<BOOL:${MIDI2_FCF_PROTECTION_FULL}>:-fcf-protection=full>)
    list (APPEND gcc_options   $<$<BOOL:${MIDI2_FCF_PROTECTION_FULL}>:-fcf-protection=full>)
  endif ()

  if (MIDI2_WERROR)
    list (APPEND clang_options -Werror)
    list (APPEND gcc_options -Werror)
    list (APPEND msvc_options /WX)
  endif ()
  if (MIDI2_COVERAGE)
    list (APPEND clang_options -fprofile-instr-generate -fcoverage-mapping)
    list (APPEND gcc_options -fprofile-arcs -ftest-coverage)
  endif ()
  if (MIDI2_SANITIZE)
    list (APPEND clang_options -fsanitize=undefined -fsanitize=address)
    list (APPEND gcc_options -fsanitize=undefined -fsanitize=address -fno-sanitize-recover)
  endif ()

  list (APPEND clang_options $<$<BOOL:${arg_PEDANTIC}>:${clang_warning_options}>)
  list (APPEND gcc_options   $<$<BOOL:${arg_PEDANTIC}>:${gcc_warning_options}>)
  list (APPEND msvc_options  $<$<BOOL:${arg_PEDANTIC}>:${msvc_warning_options}>)

  set (clang_definitions
    _GLIBCXX_ASSERTIONS
    _LIB_CPP_ASSERT
    _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG
  )
  set (gcc_definitions
    _GLIBCXX_ASSERTIONS
    _LIB_CPP_ASSERT
    _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG
  )
  set(msvc_definitions )

  target_compile_options (${target} PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>,$<CXX_COMPILER_ID:IntelLLVM>>:${clang_options}>
    $<$<CXX_COMPILER_ID:GNU>:${gcc_options}>
    $<$<CXX_COMPILER_ID:MSVC>:${msvc_options}>
  )

  target_compile_definitions (${target} PRIVATE MIDI2_FUZZTEST=$<BOOL:${MIDI2_FUZZTEST}>)
  target_compile_definitions (${target} PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:${clang_definitions}>
    $<$<CXX_COMPILER_ID:GNU>:${gcc_definitions}>
    $<$<CXX_COMPILER_ID:MSVC>:${msvc_definitions}>
  )

  target_compile_features (${target} PUBLIC cxx_std_23)
  target_link_options (${target} PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>,$<CXX_COMPILER_ID:IntelLLVM>>:${clang_options}>
    $<$<CXX_COMPILER_ID:GNU>:${gcc_options}>
    $<$<CXX_COMPILER_ID:MSVC>:>
  )

  # If the link step supports -Wl,-Map generate a map file from the link.
  check_linker_flag (CXX "-Wl,-Map=map.txt" midi2_map_supported)
  if (midi2_map_supported)
    target_link_options (${target} PRIVATE "-Wl,-Map=$<TARGET_FILE_DIR:${target}>/map.txt")
  endif ()

  # Restrict dlopen(3) calls to shared objects. Supported since binutils 2.10.
  check_linker_flag (CXX "-Wl,-z,nodlopen" midi2_nodlopen_supported)
  if (midi2_nodlopen_supported)
    target_link_options (${target} PRIVATE "-Wl,-z,nodlopen")
  endif ()
  # Enable data execution prevention by marking stack memory as non-executable. Supported since binutils 2.14.
  check_linker_flag (CXX "-Wl,-z,noexecstack" midi2_noexecstack_supported)
  if (midi2_noexecstack_supported)
      target_link_options (${target} PRIVATE "-Wl,-z,noexecstack")
  endif()
  # Mark relocation table entries resolved at load- time as read-only. Supported since binutils 2.15.
  check_linker_flag (CXX "-Wl,-z,relro" midi2_relro_supported)
  if (midi2_relro_supported)
      target_link_options (${target} PRIVATE "-Wl,-z,relro")
  endif ()
  # Mark relocation table entries resolved at load- time as read-only. Disable lazy binding. Supported since binutils 2.15.
  check_linker_flag (CXX "-Wl,-z,now" midi2_now_supported)
  if (midi2_now_supported)
      target_link_options (${target} PRIVATE "-Wl,-z,now")
  endif()
endfunction (midi2_setup_target)

