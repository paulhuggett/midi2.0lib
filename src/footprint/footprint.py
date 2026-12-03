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
"""Reports the code and data size of the footprint programs. See docs/reference/footprint.rst.

Run by the footprint-report target in src/footprint/CMakeLists.txt. For each device it prints:

- flash: .text, .rodata, .data (whose initial values are stored in flash), and the other sections that are loaded
  into flash, less the same for the baseline program.
- static RAM: .data and .bss, less the same for the baseline program.
- stack: the worst-case stack depth from main(), worked out from the call graph that GCC writes with
  -fcallgraph-info=su. Not reported for a build with link-time optimization.
"""

import argparse
import re
import subprocess
import sys
from pathlib import Path

FLASH_SECTIONS = (".text", ".rodata", ".data", ".init_array", ".fini_array", ".ARM.exidx", ".ARM.extab")
RAM_SECTIONS = (".data", ".bss", ".noinit")


def run(*command):
    return subprocess.run(command, capture_output=True, text=True, check=True).stdout


def section_sizes(tool_prefix, elf):
    sizes = {}
    for line in run(f"{tool_prefix}size", "-A", str(elf)).splitlines():
        match = re.match(r"^(\.\S+)\s+(\d+)\s+\d+", line)
        if match:
            sizes[match.group(1)] = int(match.group(2))
    flash = sum(sizes.get(s, 0) for s in FLASH_SECTIONS)
    ram = sum(sizes.get(s, 0) for s in RAM_SECTIONS)
    return flash, ram


def load_call_graph(ci_files):
    """Returns the stack use of each function and the functions that each one calls."""
    frame, calls, notes = {}, {}, set()
    for ci in ci_files:
        text = ci.read_text(errors="replace")
        for match in re.finditer(r'node: \{ title: "([^"]+)" label: "([^"]*)"', text):
            name = match.group(1).rsplit(":", 1)[-1]
            size = re.search(r"(\d+) bytes \((static|dynamic|dynamic,bounded)\)", match.group(2))
            if size:
                frame[name] = max(frame.get(name, 0), int(size.group(1)))
                if size.group(2) != "static":
                    notes.add(f"{name} has a dynamically sized stack frame")
            else:
                frame.setdefault(name, 0)  # A function defined elsewhere, such as in the C library
        for match in re.finditer(r'edge: \{ sourcename: "([^"]+)" targetname: "([^"]+)"', text):
            source, target = (s.rsplit(":", 1)[-1] for s in match.groups())
            calls.setdefault(source, set()).add(target)
    # The MIDI-CI dispatcher calls its own message handlers through a table of member function pointers. GCC can't
    # follow those calls, so assume that an indirect call may reach any of the dispatcher's member functions. Any other
    # indirect call makes the result a lower bound.
    dispatcher_members = {f for f in frame if "13ci_dispatcherI" in f}
    for source, targets in calls.items():
        if "__indirect_call" in targets:
            targets.discard("__indirect_call")
            if dispatcher_members:
                targets |= dispatcher_members - {source}
            else:
                notes.add(f"{source} makes an indirect call which isn't included")
    return frame, calls, notes


def worst_stack(frame, calls, notes, root="main"):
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
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--tool-prefix", required=True, help="The prefix of the binutils tools, e.g. arm-none-eabi-")
    parser.add_argument("--build-dir", required=True, type=Path)
    parser.add_argument("--source-dir", required=True, type=Path)
    parser.add_argument("--settings", required=True, help="A description of the CPU and options")
    parser.add_argument("programs", nargs="+", help="name=path-to-elf; the first is the baseline")
    args = parser.parse_args()

    programs = [p.split("=", 1) for p in args.programs]
    ci_files = {name: sorted((args.build_dir / "CMakeFiles").glob(f"{name}.dir/**/*.ci")) for name, _ in programs}
    library_ci = sorted((args.build_dir / "CMakeFiles").glob("midi2_footprint_lib.dir/**/*.ci"))

    compiler = run(f"{args.tool_prefix}g++", "--version").splitlines()[0]
    try:
        commit = run("git", "-C", str(args.source_dir), "describe", "--always", "--dirty", "--tags").strip()
    except (subprocess.CalledProcessError, FileNotFoundError):
        commit = "unknown"
    print(f"midi2 {commit}; {compiler}; {args.settings}")
    print()

    base_name, base_elf = programs[0]
    base_flash, base_ram = section_sizes(args.tool_prefix, base_elf)
    have_stack = all(ci_files[name] for name, _ in programs)
    print("| Device | Flash (bytes) | Static RAM (bytes) | Stack (bytes) |")
    print("|---|---:|---:|---:|")
    all_notes = set()
    for name, elf in programs[1:]:
        flash, ram = section_sizes(args.tool_prefix, elf)
        stack = "n/a"
        if have_stack:
            frame, calls, notes = load_call_graph(ci_files[name] + library_ci)
            stack = str(worst_stack(frame, calls, notes))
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
