Code and data size
==================

This page records how much flash and RAM midi2 needs in a few small, realistic devices
built for an ARMv7-M microcontroller, and explains how the figures were measured. The
programs and scripts are in the repository's ``src/footprint`` directory, so anyone can
reproduce the figures, and compare them as the library changes.

Results
-------

Measured at commit ``e3e29d0`` with the Arm GNU Toolchain 14.2.Rel1 (GCC 14.2.1) for a
Cortex-M4, optimizing for size (``-Os``). All figures are in bytes.

.. list-table::
   :header-rows: 1
   :widths: 40 15 15 15

   * - Device
     - Flash
     - Static RAM
     - Stack
   * - ``ump_synth``: a MIDI 2.0 synth on a UMP transport
     - 220
     - 20
     - 16
   * - ``din_midi1_synth``: a synth with a 5-pin DIN MIDI 1.0 input
     - 1,202
     - 56
     - 64
   * - ``din_midi2_synth``: as ``din_midi1_synth``, translating its input to MIDI 2.0
     - 5,810
     - 1,636
     - 184
   * - ``discoverable_synth``: ``ump_synth`` that answers UMP and MIDI-CI Discovery
     - 3,428
     - 92
     - 300

Flash
   The code, constant data, and initial values of variables that the device adds to a
   program. It is the size of the ``.text``, ``.rodata``, ``.data``, ``.init_array``,
   and other sections that are loaded into flash, less the same for a *baseline* program
   (see below).

Static RAM
   The ``.data`` and ``.bss`` sections, less the same for the baseline program: the
   objects that the device keeps for as long as it runs.

Stack
   The deepest stack that the device can use, starting from ``main()``. It is worked out
   from the call graph that GCC writes, which gives each function's stack use. The
   MIDI-CI dispatcher calls its message handlers through member function pointers, which
   the call graph can't follow, so the figure for ``discoverable_synth`` assumes that any
   of the dispatcher's member functions may be called. That makes it an upper bound.

The figures don't include an interrupt vector table, the C runtime's startup code,
drivers for the device's hardware, or whatever the device does with the messages it
receives (making sound, for example).

Other targets and settings
^^^^^^^^^^^^^^^^^^^^^^^^^^

Flash, in bytes, at the same commit. Static RAM is the same in every case. Link-time
optimization (LTO) combines the program and the library before optimizing them; the
stack can't be measured from its call graph.

.. list-table::
   :header-rows: 1
   :widths: 40 15 15 15 15

   * - Device
     - Cortex-M4 ``-Os``
     - Cortex-M3 ``-Os``
     - Cortex-M4 ``-O2``
     - Cortex-M4 ``-Os`` LTO
   * - ``ump_synth``
     - 220
     - 220
     - 216
     - 216
   * - ``din_midi1_synth``
     - 1,202
     - 1,210
     - 1,368
     - 1,012
   * - ``din_midi2_synth``
     - 5,810
     - 5,822
     - 7,040
     - 6,396
   * - ``discoverable_synth``
     - 3,428
     - 3,428
     - 3,168
     - 3,132

At ``-O2``, the stack figures are 4, 32, 104, and 208 bytes.

The devices
-----------

Each device is a complete program that reads its input from, and writes its output to,
``volatile`` memory-mapped registers, so the compiler can't remove or precompute the code
being measured. Each uses compile-time configurations: handlers are static member
functions, and every group of messages that a device doesn't need uses the library's
``*_null`` backend, which does nothing. A device that chooses its handlers at run time,
with :cpp:func:`midi2::ump::make_ump_function_dispatcher` or
``midi2::ci::make_function_dispatcher()``, holds ``std::function<>`` objects and will be
larger. :doc:`ump-dispatcher` describes both kinds.

``ump_synth`` (``src/footprint/ump_synth.cpp``)
   A UMP-native MIDI 2.0 synth. A :cpp:class:`midi2::ump::ump_dispatcher` passes the MIDI
   2.0 Note On, Note Off, Control Change, and Pitch Bend messages to the synth's handlers.

``din_midi1_synth`` (``src/footprint/din_midi1_synth.cpp``)
   A synth with a 5-pin DIN MIDI 1.0 input. :cpp:class:`midi2::bytestream::to_ump` turns
   each byte from the UART into MIDI 1.0 UMP messages, and a dispatcher passes the MIDI 1.0
   Note On, Note Off, Control Change, and Pitch Bend messages to the handlers.

``din_midi2_synth`` (``src/footprint/din_midi2_synth.cpp``)
   The same input, translated to MIDI 2.0 by :cpp:class:`midi2::ump::to_midi2` and
   dispatched to the handlers of ``ump_synth``.

``discoverable_synth`` (``src/footprint/discoverable_synth.cpp``)
   ``ump_synth``, made discoverable. It answers UMP Endpoint Discovery and Function Block
   Discovery with an Endpoint Info Notification and a Function Block Info Notification.
   It passes System Exclusive (7-bit) messages to a
   :cpp:class:`midi2::ci::ci_dispatcher` with a 32-byte buffer, and answers MIDI-CI
   Discovery with a Reply to Discovery, written by :cpp:func:`midi2::ci::create_message`
   through a :cpp:class:`midi2::ump::sysex7_writer`.

``baseline`` (``src/footprint/baseline.cpp``)
   The same input and output registers with no midi2 code. Its size is subtracted from
   each device's.

``harness.hpp`` holds the input and output functions, and ``synth.hpp`` holds the synth's
handlers. This is the whole of ``ump_synth``:

.. literalinclude:: ../../src/footprint/ump_synth.cpp
   :language: cpp
   :start-after: // A UMP-native MIDI 2.0 synth.

Build settings
^^^^^^^^^^^^^^

The devices, and midi2's three source files, are compiled with the settings that a
size-conscious firmware build would use: ``-mcpu=cortex-m4 -mthumb -mfloat-abi=soft -Os
-DNDEBUG -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-unwind-tables
-fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections``. They are linked
with newlib-nano (``--specs=nano.specs --specs=nosys.specs``), without the C runtime's
startup files (``-nostartfiles``), and with ``-Wl,--gc-sections`` to remove anything
unused. midi2's own CMake target is not used because it adds hardening options, such as
``-fstack-protector-strong``, that a firmware build would not.

Where the space goes
--------------------

* The UMP dispatcher costs very little. With compile-time handlers it is inlined into its
  caller, and its only data is a 20-byte buffer for the message being assembled.
* :cpp:class:`midi2::bytestream::to_ump` adds about 1 KB of code and 32 bytes of RAM.
* :cpp:class:`midi2::ump::to_midi2` adds about 4.6 KB of flash and 1,580 bytes of RAM.
  It keeps Bank Select and RPN/NRPN state for every channel of all 16 groups, and it
  contains a dispatcher for every message type so that it can pass on the messages it
  doesn't translate. A device with a MIDI 1.0 input that can work with MIDI 1.0 values
  can leave it out, as ``din_midi1_synth`` does.
* In ``discoverable_synth``, the UMP Stream replies and MIDI-CI Discovery (parsing the
  message, building the reply, and splitting it into SysEx7 packets) add about 3.2 KB to
  ``ump_synth``. Profile Configuration and Property Exchange would need more code and a
  larger buffer.
* The translators are initialized by code that runs at startup, not at compile time.
  That code is included in the figures.

Reproducing the figures
-----------------------

You need the `Arm GNU Toolchain
<https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads>`_ (for
``arm-none-eabi``) on your ``PATH``, CMake 3.22 or later, Ninja, and Python 3. From the
root of the repository:

.. code-block:: console

   $ cmake -S src/footprint -B build-footprint -G Ninja --toolchain arm-none-eabi.cmake
   $ cmake --build build-footprint --target footprint-report

The report begins with the commit, the compiler version, and the settings, followed by
the table of results. These options change the settings:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Option
     - Default
     - Effect
   * - ``MIDI2_FOOTPRINT_CPU``
     - ``cortex-m4``
     - The ``-mcpu`` value. For example, ``cortex-m3`` for ARMv7-M without the DSP
       extension.
   * - ``MIDI2_FOOTPRINT_OPT``
     - ``-Os``
     - The optimization option.
   * - ``MIDI2_FOOTPRINT_LTO``
     - ``No``
     - Uses link-time optimization. The stack is not reported.

Each device also builds for the host, where it reads a short script of messages and
prints what its handlers receive and what it sends. ``ctest`` checks the output, which
shows that the measured code really does handle those messages:

.. code-block:: console

   $ cmake -S src/footprint -B build-footprint-host -G Ninja
   $ cmake --build build-footprint-host
   $ ctest --test-dir build-footprint-host

Figures from a different compiler, or a different version of the same compiler, are
likely to differ by a few percent. To track the library's footprint over time, compare
reports made with the same toolchain.
