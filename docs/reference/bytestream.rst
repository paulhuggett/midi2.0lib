Bytestream translators
======================

.. code-block:: cpp

   #include "midi2/bytestream/bytestream_to_ump.hpp"
   #include "midi2/bytestream/ump_to_bytestream.hpp"
   #include "midi2/bytestream/usbm1_to_bytestream.hpp"
   #include "midi2/bytestream/bytestream_types.hpp"

   namespace midi2::bytestream {
     class to_ump;
     class to_bytestream;
     class usbm1_to_bytestream;
     enum class status : std::uint8_t;
     constexpr bool is_system_real_time_message(std::byte) noexcept;
     constexpr bool is_status_byte(std::byte) noexcept;
   }

The three classes are translators: each satisfies :cpp:concept:`midi2::translator`, and
has ``push()``, ``empty()``, ``pop()``, and ``reset()`` members as described in
:ref:`reference/library:translators`. This page describes how each one translates, and
the members that it adds.

``to_ump``
----------

``class to_ump``

   Translates a MIDI 1.0 bytestream to MIDI 1.0 Protocol UMP messages. ``input_type`` is
   ``std::byte`` and ``output_type`` is ``std::uint32_t``.

``constexpr to_ump() noexcept``
   Constructs a translator for group 0.

``explicit constexpr to_ump(std::uint8_t group) noexcept``
   *Requires:* ``group`` is at most 15.

   Constructs a translator whose output is in group ``group``.

``void set_group(std::uint8_t group) noexcept``
   *Requires:* ``group`` is at most 15.

   Resets the translator, then sets the group of its output to ``group``.

``constexpr std::uint8_t get_group() const noexcept``
   Returns the group of the translator's output.

``void reset() noexcept``
   Discards any partly received message and any waiting output, and forgets the running
   status. The group is unchanged.

Translation:

* A Channel Voice message becomes a MIDI 1.0 Channel Voice message (UMP message type
  0x2). Running status is supported. A Note On with velocity 0 is passed on as it is.
* A System Common or System Real Time message becomes a System message (message type
  0x1). Running status doesn't apply to System Common messages: data bytes that follow a
  complete System Common message are ignored until the next status byte.
* A System Real Time byte (``F8``, ``FA``, ``FB``, ``FC``, ``FE``, or ``FF``) is translated
  as soon as it arrives, even between the bytes of another message, which it doesn't
  affect.
* The data bytes of a System Exclusive message become a sequence of SysEx7 packets
  (message type 0x3) of up to six bytes. ``F0`` and ``F7`` are not included. A message of
  up to six bytes becomes a single "complete in one" packet. A packet is produced when it
  is full and the next data byte arrives, or when the message ends.
* Any other status byte ends a System Exclusive message, as if ``F7`` had been received
  first.
* Data bytes before the first status byte are ignored. The reserved System Common status
  bytes ``F4`` and ``F5`` produce no output, but, like the other status bytes that aren't
  System Real Time, they end a System Exclusive message and cancel running status.
* The reserved System Real Time status bytes ``F9`` and ``FD`` are ignored. Like the other
  System Real Time bytes, they may appear anywhere and don't end a System Exclusive
  message or affect running status (MIDI 1.0 Detailed Specification, "Running Status").

For each byte of input there are at most four words of output.

``to_bytestream``
-----------------

``class to_bytestream``

   Translates MIDI 1.0 Protocol UMP messages to a MIDI 1.0 bytestream. ``input_type`` is
   ``std::uint32_t`` and ``output_type`` is ``std::byte``.

   A ``to_bytestream`` can be copied and moved but not assigned: see
   :ref:`reference/library:copying translators`.

``constexpr to_bytestream() noexcept``
   Constructs a translator that passes the messages of every group.

``explicit constexpr to_bytestream(std::uint16_t group_bitmap) noexcept``
   Constructs a translator that passes only the messages of the groups selected by
   ``group_bitmap``, as for ``set_group_filter()``.

``constexpr void set_group_filter(std::uint16_t group_bitmap) noexcept``
   Resets the translator, then passes only the messages of the groups whose bits are set
   in ``group_bitmap``: bit *n* selects group *n*. Messages of the other groups are
   discarded. A value of 0 selects every group.

``constexpr std::uint16_t get_group_filter() const noexcept``
   Returns the bitmap of the groups whose messages are passed. If every group is
   selected, it is 0xFFFF.

``constexpr void reset() noexcept``
   Discards any waiting output and any partly received System Exclusive message, and
   forgets the running status and the System Exclusive message in progress. The group
   filter is unchanged.

Translation:

* A MIDI 1.0 Channel Voice message becomes the equivalent bytestream message. Running
  status is used: the status byte is omitted when it is the same as the previous
  Channel Voice message's status byte.
* A System message becomes the equivalent bytestream message. A System Common message
  cancels running status; a System Real Time message doesn't.
* A sequence of SysEx7 packets becomes ``F0``, the data bytes, and ``F7``. A Continue or
  End packet is discarded unless it continues the System Exclusive message in progress,
  which was started by a Start packet from the same group. A "complete in one" packet
  with no data bytes is discarded. A Start or "complete in one" packet from the same
  group that arrives while a message is in progress ends that message with ``F7``
  before it starts the new one.
* UMPs from different groups may be interleaved, but a bytestream can carry only one
  System Exclusive message at a time. While one group's message is in progress, SysEx7
  packets from the other groups are discarded. A Channel Voice or System Common message
  from another group ends the message in progress with ``F7`` before it is output, and
  the rest of that message is discarded. System Real Time messages don't end it.
  A group filter that selects a single group avoids both.
* Every other message is discarded. That includes MIDI 2.0 Channel Voice messages: pass
  them to a :cpp:class:`midi2::ump::to_midi1` first. A System, MIDI 1.0 Channel Voice, or
  SysEx7 message whose words fail ``check()``, such as a SysEx7 packet with more than six
  bytes, is discarded too.

For each word of input there are at most nine bytes of output.

``usbm1_to_bytestream``
-----------------------

``class usbm1_to_bytestream``

   Extracts the MIDI 1.0 bytestream from the USB-MIDI 1.0 Event Packets of one virtual
   cable. ``input_type`` is ``std::uint32_t``: one Event Packet, with the cable number
   and Code Index Number (CIN) in its most significant byte. ``output_type`` is
   ``std::byte``.

``constexpr usbm1_to_bytestream() noexcept``
   Constructs a translator for cable 0.

``explicit constexpr usbm1_to_bytestream(std::uint8_t cable) noexcept``
   *Requires:* ``cable`` is at most 15.

   Constructs a translator for cable ``cable``.

``constexpr void set_cable(std::uint8_t cable) noexcept``
   *Requires:* ``cable`` is at most 15.

   Resets the translator, then selects cable ``cable``.

``constexpr std::uint8_t get_cable() const noexcept``
   Returns the selected cable.

``constexpr void reset() noexcept``
   Discards any waiting output. The cable is unchanged.

Translation: a packet for another cable is ignored. Otherwise, the CIN gives the number of
the packet's three MIDI bytes that are used (0 to 3), and those bytes are output in order.
The bytes are not otherwise checked. For each packet there are at most three bytes of
output.

Bytestream types
----------------

``enum class status : std::uint8_t``
   The status bytes of a MIDI 1.0 bytestream. The Channel Voice statuses, ``note_off``
   (0x80) to ``pitch_bend`` (0xE0), have a channel number of 0. The System statuses are
   ``sysex_start`` (0xF0) to ``system_reset`` (0xFF), including ``reserved1`` to
   ``reserved4`` for the undefined statuses.

``constexpr bool is_system_real_time_message(std::byte b) noexcept``
   Returns ``true`` if ``b`` is the status byte of a System Real Time message: 0xF8,
   0xFA, 0xFB, 0xFC, 0xFE, or 0xFF.

``constexpr bool is_status_byte(std::byte b) noexcept``
   Returns ``true`` if the most significant bit of ``b`` is set.
