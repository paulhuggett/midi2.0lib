#!/usr/bin/env python3
# ===-- footprint.py ------------------------------------------------------------------=== #
#
# midi2 library under the MIT license.
# See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
#
# SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
# ===----------------------------------------------------------------------------------=== #
"""
Reports the code and data size of the footprint programs. See docs/reference/footprint.rst.

Run by the midi2_footprint_report target in footprint/CMakeLists.txt. For each device it prints:

- flash: .text, .rodata, .data (whose initial values are stored in flash), and the other sections that are loaded
  into flash, less the same for the baseline program.
- static RAM: .data and .bss, less the same for the baseline program.
- stack: the worst-case stack depth from main(), worked out from the call graph that GCC writes with
  -fcallgraph-info=su. Not reported for a build with link-time optimization.

The section sizes and the compiler version are read from the ELF files themselves, so no other tools are run apart
from git, which names the commit.
"""

import argparse
import re
import struct
# Used only to run git describe, with fixed arguments and no shell.
import subprocess  # nosec B404
import sys
from pathlib import Path

FLASH_SECTIONS = (".text", ".rodata", ".data", ".init_array", ".fini_array", ".ARM.exidx", ".ARM.extab")
RAM_SECTIONS = (".data", ".bss", ".noinit")
# A node and an edge of the call graph that GCC writes with -fcallgraph-info=su.
NODE = re.compile(r'node: \{ title: "([^"]+)" label: "([^"]*)"')
EDGE = re.compile(r'edge: \{ sourcename: "([^"]+)" targetname: "([^"]+)"')
# The line of a call graph node's label which gives the function's stack use.
STACK_USE = re.compile(r"(\d+) bytes \((static|dynamic|dynamic,bounded)\)")


def read_sections(elf):
    """
    Returns {name: contents} for each section of a 32-bit little-endian ELF file.

    The contents of a section which occupies no space in the file, such as .bss, are given as zero bytes of the
    section's size.
    """
    data = Path(elf).read_bytes()
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:  # EI_CLASS = ELFCLASS32, EI_DATA = ELFDATA2LSB
        raise ValueError(f"{elf} is not a 32-bit little-endian ELF file")
    (shoff,) = struct.unpack_from("<I", data, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    # Each section header: sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, ...
    headers = [struct.unpack_from("<IIIIII", data, shoff + i * shentsize) for i in range(shnum)]
    names_offset = headers[shstrndx][4]
    sh_nobits = 8
    sections = {}
    for sh_name, sh_type, _, _, sh_offset, sh_size in headers:
        start = names_offset + sh_name
        name = data[start : data.index(b"\0", start)].decode()
        sections[name] = bytes(sh_size) if sh_type == sh_nobits else data[sh_offset : sh_offset + sh_size]
    return sections


def section_sizes(sections):
    flash = sum(len(sections.get(s, b"")) for s in FLASH_SECTIONS)
    ram = sum(len(sections.get(s, b"")) for s in RAM_SECTIONS)
    return flash, ram


def compilers(sections):
    """Returns the compiler versions that GCC records in the .comment section, such as "GCC: (...) 14.2.1"."""
    strings = sections.get(".comment", b"").decode(errors="replace").split("\0")
    return [s for s in strings if s.startswith("GCC:")]


def describe_commit(source_dir):
    """Names the commit of the source directory, or returns "unknown"."""
    command = ["git", "describe", "--always", "--dirty", "--tags"]
    try:
        # The command and its arguments are fixed, and no shell is used, so nothing from outside can be executed.
        result = subprocess.run(command, cwd=source_dir, capture_output=True, text=True, check=True)  # nosec B603
    except (subprocess.CalledProcessError, FileNotFoundError, NotADirectoryError):
        return "unknown"
    return result.stdout.strip()


def function_name(title):
    """Returns the function's name from a call graph title, which may begin with a file name and a colon."""
    return title.rsplit(":", 1)[-1]


def stack_use(label):
    """Returns the match for the stack use in a node's label, or None for a function defined elsewhere."""
    # The label's lines are separated by the two characters \n.
    return next(filter(None, map(STACK_USE.fullmatch, label.split("\\n"))), None)


def read_nodes(text, frame, notes):
    """Records the stack use of each function in a call graph file."""
    for match in NODE.finditer(text):
        name = function_name(match.group(1))
        size = stack_use(match.group(2))
        if not size:
            frame.setdefault(name, 0)  # A function defined elsewhere, such as in the C library
            continue
        frame[name] = max(frame.get(name, 0), int(size.group(1)))
        if size.group(2) != "static":
            notes.add(f"{name} has a dynamically sized stack frame")


def read_edges(text, calls):
    """Records the functions that each function in a call graph file calls."""
    for match in EDGE.finditer(text):
        source, target = map(function_name, match.groups())
        calls.setdefault(source, set()).add(target)


def resolve_indirect_calls(frame, calls, notes):
    """
    Replaces each indirect call with the functions that it may reach.

    The MIDI-CI dispatcher calls its own message handlers through a table of member function pointers. GCC can't
    follow those calls, so assume that an indirect call may reach any of the dispatcher's member functions. Any other
    indirect call makes the result a lower bound.
    """
    dispatcher_members = {f for f in frame if "13ci_dispatcherI" in f}
    for source, targets in calls.items():
        if "__indirect_call" not in targets:
            continue
        targets.discard("__indirect_call")
        if dispatcher_members:
            targets |= dispatcher_members - {source}
        else:
            notes.add(f"{source} makes an indirect call which isn't included")


def load_call_graph(ci_files):
    """Returns the stack use of each function and the functions that each one calls."""
    frame, calls, notes = {}, {}, set()
    for ci in ci_files:
        text = ci.read_text(errors="replace")
        read_nodes(text, frame, notes)
        read_edges(text, calls)
    resolve_indirect_calls(frame, calls, notes)
    return frame, calls, notes


def worst_stack(frame, calls, root="main"):
    memo, active = {}, set()

    def depth(function):
        if function in memo:
            return memo[function]
        if function in active:
            return 0  # A cycle: either recursion or a result of the assumption about indirect calls
        active.add(function)
        deepest = max((depth(callee) for callee in calls.get(function, ())), default=0)
        active.discard(function)
        memo[function] = frame.get(function, 0) + deepest
        return memo[function]

    return depth(root)


def main():
    parser = argparse.ArgumentParser(description=__doc__.strip(), formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", required=True, type=Path)
    parser.add_argument("--source-dir", required=True, type=Path)
    parser.add_argument("--settings", required=True, help="A description of the CPU and options")
    parser.add_argument("programs", nargs="+", help="name=path-to-elf; the first is the baseline")
    args = parser.parse_args()

    programs = [p.split("=", 1) for p in args.programs]
    # Each program's CMake target is its name with the prefix midi2_footprint_.
    cmake_files = args.build_dir / "CMakeFiles"
    ci_files = {name: sorted(cmake_files.glob(f"midi2_footprint_{name}.dir/**/*.ci")) for name, _ in programs}
    library_ci = sorted(cmake_files.glob("midi2_footprint_lib.dir/**/*.ci"))

    sections = {name: read_sections(elf) for name, elf in programs}
    compiler = "; ".join(dict.fromkeys(c for s in sections.values() for c in compilers(s))) or "unknown compiler"
    print(f"midi2 {describe_commit(args.source_dir)}; {compiler}; {args.settings}")
    print()

    base_name = programs[0][0]
    base_flash, base_ram = section_sizes(sections[base_name])
    have_stack = all(ci_files[name] for name, _ in programs)
    print("| Device | Flash (bytes) | Static RAM (bytes) | Stack (bytes) |")
    print("|---|---:|---:|---:|")
    all_notes = set()
    for name, _ in programs[1:]:
        flash, ram = section_sizes(sections[name])
        stack = "n/a"
        if have_stack:
            frame, calls, notes = load_call_graph(ci_files[name] + library_ci)
            stack = str(worst_stack(frame, calls))
            all_notes |= notes
        print(f"| {name} | {flash - base_flash} | {ram - base_ram} | {stack} |")
    print()
    print(f"Flash and static RAM exclude the {base_name} program ({base_flash} bytes of flash and {base_ram} bytes "
          "of RAM). Stack is the worst-case depth from main().")
    for note in sorted(all_notes):
        print(f"Note: {note}; the stack figure may be too low.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
