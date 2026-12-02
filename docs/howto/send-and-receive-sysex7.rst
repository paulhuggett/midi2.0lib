Send and receive System Exclusive messages over UMP
===================================================

UMP carries a 7-bit System Exclusive message as a sequence of SysEx7 packets (Data 64-bit
messages), each holding up to six bytes. A message of up to six bytes is sent as one
"complete in one" packet. A longer message is sent as a Start packet, any number of
Continue packets, and an End packet. The ``F0`` and ``F7`` bytes are not sent.

There are two ways to send a message: let a :cpp:class:`midi2::ump::sysex7_writer` split
the bytes into packets, or build the packets yourself. The two programs below do the same
thing in each of these ways: they split a message into packets, then reassemble it with a
dispatcher. Both print:

.. code-block:: text

   30167E7F 06027D01 30260002 00010000 30320000 00000000
   received 14 bytes: 7E 7F 06 02 7D 01 00 02 00 01 00 00 00 00

Sending with a writer
---------------------

.. literalinclude:: ../examples/howto_sysex7_writer.cpp
   :language: cpp
   :start-after: SPDX-License-Identifier: MIT

* A ``sysex7_writer`` is constructed from the group and a function that it calls with
  each packet. The function is called with each of the four packet types, so a generic
  lambda is the simplest choice. Here, it uses ``midi2::ump::apply()`` to pass each
  32-bit word of the packet on.
* ``writer.out()`` returns an output iterator for ``std::byte``, so the bytes can come
  from any algorithm that writes to an output iterator, such as ``std::ranges::copy()``
  or :cpp:func:`midi2::ci::create_message` (see :doc:`carry-midi-ci-over-ump`).
* The writer holds at most six bytes: one packet's worth. A packet isn't sent as soon as
  it is full, because until the next byte arrives the writer can't tell whether it is
  the last packet of the message. Call ``flush()`` once the message is complete, to send
  the last packet.
* A writer can be reused: after ``flush()`` it is ready for the next message. The
  writer must outlive its iterators.

Building the packets yourself
-----------------------------

The writer is usually the simplest choice. This program shows what it does for you: it
replaces the writer with a ``send_sysex7()`` function that builds the packets itself.
Unlike the writer, ``send_sysex7()`` needs the whole message in memory, but because it
can see the whole message it knows which packet is the last as soon as it reaches it.

.. literalinclude:: ../examples/howto_sysex7.cpp
   :language: cpp
   :start-after: SPDX-License-Identifier: MIT

The four packet types are ``midi2::ump::data64::sysex7_in_1``, ``sysex7_start``,
``sysex7_continue``, and ``sysex7_end``. Their data bytes are a container of up to
``max_size()`` (six) bytes:

* ``data(range)`` copies the bytes of a range into the packet and sets its
  ``number_of_bytes`` field to the number copied. There are also overloads that take
  an initializer list, a range and a projection (for example, to convert ``std::byte``
  to an integer), or an iterator and a sentinel.
* ``data(index)`` reads one byte, and ``data(index, value)`` writes one. The fields can
  also be reached individually as ``data0()`` to ``data5()``.

Receiving
---------

* A dispatcher passes each packet to the ``sysex7_in_1()``, ``sysex7_start()``,
  ``sysex7_continue()``, or ``sysex7_end()`` handler of its ``data64`` backend.
* A packet is a range of its data bytes: ``begin()`` and ``end()`` cover the first
  ``number_of_bytes()`` bytes, ``size()`` returns their number, and ``operator[]`` reads
  or writes one of them. The ``number_of_bytes`` field can hold values up to 15, but a
  packet that claims more than six bytes is treated as holding six. A dispatcher passes
  such a packet to the ``utility.unknown()`` handler instead, because it fails
  ``check()``.
* The dispatcher doesn't reassemble messages, because it doesn't allocate memory. Your
  handlers decide where the bytes go. Often they don't need to be stored at all: a
  :cpp:class:`midi2::ci::ci_dispatcher` can be given each byte as it arrives, as
  :doc:`carry-midi-ci-over-ump` shows.
* Packets on different groups belong to different messages. If you receive more than one
  group, keep the state for each group separately.

To convert System Exclusive messages between a MIDI 1.0 bytestream and UMP, use
:cpp:class:`midi2::bytestream::to_ump` and :cpp:class:`midi2::bytestream::to_bytestream`,
which do all of this for you.

The 8-bit System Exclusive messages (``midi2::ump::data128::sysex8_in_1`` and the
others) work in the same way, with up to 13 bytes in each packet. Each of their packets
also carries a stream ID, so that several messages can be interleaved on one group. Their
``number_of_bytes`` field counts the stream ID as well as the data bytes, so it is one
more than ``size()``. :cpp:class:`midi2::ump::sysex8_writer` sends them, and is
constructed from the group, an optional stream ID, and the function. See
:ref:`reference/ump-messages:sending system exclusive messages`.
