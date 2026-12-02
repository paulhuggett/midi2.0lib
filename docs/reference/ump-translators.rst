Protocol translators
====================

.. code-block:: cpp

   #include "midi2/ump/ump_to_midi2.hpp"
   #include "midi2/ump/ump_to_midi1.hpp"

   namespace midi2::ump {
     class ump_to_midi2;
     class to_midi1;
   }

The two classes translate a stream of UMP words between the MIDI 1.0 and MIDI 2.0
Protocols, following appendix D (Translation) of M2-104. Both are translators: they
satisfy :cpp:concept:`midi2::translator`, with ``std::uint32_t`` as their input and
output types, and have the ``push()``, ``empty()``, ``pop()``, and ``reset()`` members
described in :ref:`reference/library:translators`. For each word of input there are at
most four words of output.

``ump_to_midi2`` can be copied and moved but not assigned; ``to_midi1`` can't be copied,
moved, or assigned. See :ref:`reference/library:copying translators`.

``ump_to_midi2``
----------------

``class ump_to_midi2``

   Replaces MIDI 1.0 Channel Voice messages with their MIDI 2.0 Channel Voice
   equivalents.

``constexpr ump_to_midi2() noexcept``
   Constructs a translator. Each output message has the group of the input message that
   produced it.

``void flush(std::uint8_t group, std::uint8_t channel)``
   *Requires:* ``group`` and ``channel`` are at most 15.

   If a Data Entry MSB is held for ``group`` and ``channel`` (see below), produces the
   Registered or Assignable Controller message for it. Otherwise does nothing. Pop all
   waiting output before calling it.

``constexpr void reset()``
   Discards any waiting output and forgets every Bank Select, parameter number, and held
   Data Entry value.

Translation:

* Note Off, Note On, Poly Pressure, Channel Pressure, and Pitch Bend become the MIDI 2.0
  messages of the same names. 7-bit values are scaled to 16 or 32 bits, and the 14-bit
  Pitch Bend to 32 bits, with :cpp:func:`midi2::ump::mcm_scale`. A Note On with a velocity
  of 0 becomes a MIDI 2.0 Note Off with a velocity of 0x8000.
* A Bank Select MSB or LSB (Control Change 0 or 32) is recorded for its group and channel
  and produces no output. A Program Change becomes a MIDI 2.0 Program Change; if either
  Bank Select value has been recorded for its group and channel, the Bank Valid flag is
  set and the bank is included. A value that hasn't been recorded is 0, and an MSB resets
  the LSB to 0.
* An RPN or NRPN parameter number (Control Change 101, 100, 99, or 98) is recorded for its
  group and channel and produces no output. RPN and NRPN share one parameter number on
  each channel, so a change from RPN to NRPN, or from NRPN to RPN, forgets both halves of
  the old one. An MSB and LSB that are both 7F, in either order (the RPN or NRPN Null
  Function), deselect the parameter number and are not translated (M2-104 section D.3.3).
* A Data Entry MSB (Control Change 6) is held. It is sent, as a MIDI 2.0 Registered
  Controller (for an RPN) or Assignable Controller (for an NRPN) whose value is the MSB
  and LSB scaled to 32 bits, when a Data Entry LSB (Control Change 38), another Data
  Entry MSB, a parameter number, or Reset All Controllers arrives on the same group and
  channel, or when ``flush()`` is called. If no Data Entry LSB has arrived, the LSB is
  taken to be 0. Data Entry with no parameter number selected produces no output.
  A Data Entry LSB on its own is sent with the most recent Data Entry MSB. A parameter
  number forgets that MSB, which belongs to the previous parameter, so a Data Entry LSB
  produces no output until a Data Entry MSB arrives for the new one.
* Every other Control Change becomes a MIDI 2.0 Control Change with its value scaled to
  32 bits. Reset All Controllers (Control Change 121) also deselects the parameter
  number.
* A NOOP, a message with a reserved message type or status, and a message whose words
  fail ``check()`` are discarded. Every other message is passed through unchanged.

``to_midi1``
------------

``class to_midi1``

   Replaces MIDI 2.0 Channel Voice messages with their MIDI 1.0 Channel Voice
   equivalents.

``to_midi1()``
   Constructs a translator.

``void reset()``
   Discards any waiting output and forgets the parameter numbers most recently sent.

Translation:

* Note Off, Note On, Poly Pressure, Control Change, Channel Pressure, and Pitch Bend
  become the MIDI 1.0 messages of the same names. Values are scaled down to 7 or 14 bits
  by discarding their least significant bits. A Note On whose velocity scales to 0 is
  sent with a velocity of 1, so that it isn't taken for a Note Off. The attributes of
  Note On and Note Off are discarded.
* A Program Change becomes a MIDI 1.0 Program Change. If its Bank Valid flag is set, it
  is preceded by Bank Select MSB and LSB.
* A Registered Controller or Assignable Controller becomes the Control Change messages of
  an RPN or NRPN sequence: parameter number MSB and LSB (Control Change 101 and 100, or 99
  and 98), then Data Entry MSB and LSB (Control Change 6 and 38). The translator
  remembers the parameter number that it most recently sent for each group and channel,
  and whether it was an RPN or an NRPN. It doesn't send the parameter number again if
  neither has changed. A MIDI 1.0 receiver has one current parameter number for each
  channel, so a change from RPN to NRPN, or from NRPN to RPN, always sends it. The
  translator remembers at most 32 group and channel combinations, in a pseudo-LRU cache.

  Some messages that are passed on change the parameter number that the receiver has
  selected. After a MIDI 1.0 or MIDI 2.0 Control Change 101, 100, 99, 98, or 121 (Reset
  All Controllers, which sets the parameter number to null), the translator forgets the
  parameter number for that group and channel. After a System Reset, it forgets them
  all. The next Registered or Assignable Controller then sends its parameter number.
* The MIDI 2.0 messages that have no MIDI 1.0 equivalent are discarded: the per-note
  controllers, the relative controllers, Per-Note Management, and Per-Note Pitch Bend.
* A NOOP, a message with a reserved message type or status, and a message whose words
  fail ``check()`` are discarded. Every other message is passed through unchanged. That
  includes Utility, SysEx8, Mixed Data
  Set, Flex Data, and UMP Stream messages, which a MIDI 1.0 Protocol UMP endpoint may
  also use (M2-104 section 3.2.1.2).

To send MIDI 2.0 Protocol messages to a MIDI 1.0 bytestream, give the output of
``to_midi1`` to a :cpp:class:`midi2::bytestream::to_bytestream`.
