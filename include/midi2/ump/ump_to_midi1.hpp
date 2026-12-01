//===-- UMP to MIDI 1.0 UMP ---------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

/// \file ump_to_midi1.hpp
/// \brief Converts UMP messages from MIDI 2.0 to MIDI 1.0.

#ifndef MIDI2_UMP_UMP_TO_MIDI1_HPP
#define MIDI2_UMP_UMP_TO_MIDI1_HPP

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>
#include <utility>

#include "midi2/adt/fifo.hpp"
#include "midi2/adt/plru_cache.hpp"
#include "midi2/translator.hpp"
#include "midi2/ump/ump_dispatcher.hpp"
#include "midi2/ump/ump_dispatcher_backend.hpp"
#include "midi2/ump/ump_types.hpp"
#include "midi2/ump/ump_utils.hpp"

namespace midi2::ump {

/// \brief Converts MIDI 2.0 UMP (Universal MIDI Packet) messages to MIDI 1.0 UMP.
///
/// MIDI 2.0 Channel Voice messages are translated to their MIDI 1.0 Channel Voice equivalents (following the
/// "Translation" appendix of M2-104 UMP). MIDI 2.0 Channel Voice messages with no MIDI 1.0 equivalent, NOOP, and
/// messages with a reserved message type or status are discarded. All other messages, including the Utility, SysEx8,
/// Mixed Data Set, Flex Data, and UMP Stream messages that a MIDI 1.0 Protocol UMP endpoint may also use (M2-104
/// section 3.2.1.2), are passed through unchanged.
///
/// It maintains a context that includes a cache of the RPN/NRPN parameter numbers most recently sent for each group
/// and channel, and a FIFO for output messages.
class to_midi1 {
public:
  /// \brief The type of an input UMP message.
  using input_type = std::uint32_t;
  /// \brief The type of an output MIDI 1.0 message.
  using output_type = std::uint32_t;

  /// \brief Constructs a translator.
  constexpr to_midi1() = default;
  // The translator cannot be copied or moved.
  to_midi1(to_midi1 const&) = delete;
  to_midi1(to_midi1&&) noexcept = delete;
  /// \brief Destroys the translator.
  ~to_midi1() noexcept = default;
  to_midi1& operator=(to_midi1 const&) = delete;
  to_midi1& operator=(to_midi1&&) noexcept = delete;

  /// \brief Checks if the output is empty
  /// \return True if the output FIFO is empty, false otherwise.
  [[nodiscard]] constexpr bool empty() const noexcept { return context_.output.empty(); }

  /// \brief Pops the front message from the output FIFO.
  /// \return The first message in the output FIFO.
  /// \note This method asserts that the output FIFO is not empty.
  [[nodiscard]] constexpr output_type pop() noexcept {
    assert(!empty());
    return context_.output.pop_front();
  }

  /// \brief Pushes an input UMP message for processing.
  /// \param ump The input UMP message.
  void push(input_type const ump) { dispatcher_.dispatch(ump); }

  /// \brief Restores the translator to its original state.
  ///
  /// Any in-flight messages and cached parameter numbers are lost.
  void reset() {
    context_.reset();
    dispatcher_.reset();
  }

private:
  /// \brief Holds the converter's state
  ///
  /// An instance is passed to each of the message handlers as each message is processed. It enables sharing of state.
  struct context_type {
    template <typename T>
      requires(std::tuple_size_v<T> >= 0)
    constexpr void push(T const& value) {
      ump::apply(value, [this](std::uint32_t const v) {
        output.push_back(v);
        return false;
      });
    }

    /// \brief Represents a key for the parameter number cache.
    ///
    /// A MIDI 1.0 receiver has a single current parameter number for each channel, which is selected by either an RPN
    /// (Control Change 101 and 100) or an NRPN (Control Change 99 and 98). The key therefore doesn't distinguish
    /// between RPN and NRPN: that is part of the cached value.
    struct pn_cache_key {
      /// \brief Constructs a key.
      /// \param group  The group number
      /// \param channel  The channel number
      constexpr pn_cache_key(std::uint8_t const group, std::uint8_t const channel) noexcept
          : v_{static_cast<std::uint16_t>(group | (channel << 4))} {
        assert(group < 0x10 && channel < 0x10);
      }
      /// \brief Compares two keys for equality.
      /// \returns True if the two keys are equal; false otherwise.
      constexpr friend bool operator==(pn_cache_key const&, pn_cache_key const&) noexcept = default;
      /// \brief Returns the key packed into an unsigned 16-bit integer.
      /// \returns The packed key value.
      [[nodiscard]] explicit operator std::uint16_t() const noexcept { return v_; }

      /// \brief Returns the group number.
      /// \returns The group number.
      [[nodiscard]] constexpr std::uint8_t group() const noexcept { return v_ & 0x000F; }
      /// \brief Returns the channel number.
      /// \returns The channel number.
      [[nodiscard]] constexpr std::uint8_t channel() const noexcept { return (v_ >> 4) & 0x000F; }

    private:
      std::uint16_t v_ = 0;
    };

    /// \brief Represents a value in the parameter number cache: the parameter number most recently sent for a group
    /// and channel.
    struct pn_cache_value {
      /// True if the parameter number was sent as an RPN (Registered Parameter Number), false if it was sent as an NRPN
      /// (Non-Registered Parameter Number).
      bool is_rpn = false;
      /// The parameter number MSB (the MIDI 2.0 bank).
      std::uint8_t msb = 0;
      /// The parameter number LSB (the MIDI 2.0 index).
      std::uint8_t lsb = 0;
      /// \brief Compares two values for equality.
      /// \returns True if the two values are equal; false otherwise.
      constexpr friend bool operator==(pn_cache_value const&, pn_cache_value const&) noexcept = default;
    };

    void reset() {
      pn_cache.clear();
      output.clear();
    }
    using pn_cache_type = adt::plru_cache<std::uint16_t, pn_cache_value, 4, 8>;
    pn_cache_type pn_cache;

    /// \brief Returns true if a MIDI 1.0 Control Change message with the given controller number changes the parameter
    /// number selected on a receiver.
    ///
    /// These are the RPN and NRPN parameter number controllers (Control Change 101, 100, 99, and 98) and Reset All
    /// Controllers (Control Change 121), which sets the RPN and NRPN to the null value (RP-015).
    /// \param controller  The controller number.
    /// \returns True if the controller changes the selected parameter number.
    [[nodiscard]] static constexpr bool changes_pn(std::uint8_t const controller) noexcept {
      using enum control;
      switch (static_cast<control>(controller)) {
      case rpn_msb:
      case rpn_lsb:
      case nrpn_msb:
      case nrpn_lsb:
      case reset_all_controllers: return true;
      default: return false;
      }
    }
    /// \brief Forgets the parameter number most recently sent on a group and channel, so that the next Registered or
    /// Assignable Controller message for that group and channel sends it again.
    /// \param key  The group and channel.
    void forget_pn(pn_cache_key const& key) noexcept { pn_cache.erase(static_cast<std::uint16_t>(key)); }
    adt::fifo<std::uint32_t, 4> output;
  };
  friend struct std::hash<midi2::ump::to_midi1::context_type::pn_cache_key>;

  struct to_midi1_config {
    /// \brief Utility messages go straight through.
    struct utility {
      /// \brief Discards a NOOP message.
      static constexpr void noop(context_type const* const) {
        // Just consume NOOP messages
      }
      /// \brief Passes a JR Clock message (M2-104 section 7.2.2.1) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void jr_clock(context_type* const ctxt, ump::utility::jr_clock const& in) { ctxt->push(in); }
      /// \brief Passes a JR Timestamp message (M2-104 section 7.2.2.2) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void jr_timestamp(context_type* const ctxt, ump::utility::jr_timestamp const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Delta Clockstamp Ticks Per Quarter Note (DCTPQ) message (M2-104 section 7.2.3.1) through to
      /// the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void delta_clockstamp_tpqn(context_type* const ctxt,
                                                  ump::utility::delta_clockstamp_tpqn const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Delta Clockstamp (DC) message (M2-104 section 7.2.3.2) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void delta_clockstamp(context_type* const ctxt, ump::utility::delta_clockstamp const& in) {
        ctxt->push(in);
      }
      /// \brief Discards a message whose message type or status is reserved or not recognized.
      static constexpr void unknown(context_type const*, std::span<std::uint32_t>) {  // LCOV_EXCL_LINE
        // Just drop bad messages
      }
    };
    /// \brief Handles System messages by passing them straight through without change.
    struct system {
      /// \brief Passes a MIDI Time Code message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in The input for the MIDI Time Code message
      static constexpr void midi_time_code(context_type* const ctxt, ump::system::midi_time_code const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Song Position Pointer message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in The input for the Song Position Pointer message
      static constexpr void song_position_pointer(context_type* const ctxt,
                                                  ump::system::song_position_pointer const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Song Select message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in The input for the Song Select message
      static constexpr void song_select(context_type* const ctxt, ump::system::song_select const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Tune Request message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in The input for the Tune Request message
      static constexpr void tune_request(context_type* const ctxt, ump::system::tune_request const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Timing Clock message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in The input for the Timing Clock message
      static constexpr void timing_clock(context_type* const ctxt, ump::system::timing_clock const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Start message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in The input for the Sequence Start message
      static constexpr void seq_start(context_type* const ctxt, ump::system::sequence_start const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Continue message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in The input for the Sequence Continue message
      static constexpr void seq_continue(context_type* const ctxt, ump::system::sequence_continue const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Stop message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in The input for the Sequence Stop message
      static constexpr void seq_stop(context_type* const ctxt, ump::system::sequence_stop const& in) { ctxt->push(in); }
      /// \brief Passes a Active Sensing message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in The input for the Active Sensing message
      static constexpr void active_sensing(context_type* const ctxt, ump::system::active_sensing const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Reset message through unchanged.
      ///
      /// A receiver which is reset no longer has the parameter numbers that were sent to it, so they are forgotten.
      /// \param ctxt The context for the conversion process.
      /// \param in The input for the Reset message
      static void reset(context_type* const ctxt, ump::system::reset const& in) {
        ctxt->pn_cache.clear();
        ctxt->push(in);
      }
    };
    /// \brief Handles m1cvm messages by passing them straight through without change.
    struct m1cvm {
      /// \brief Passes a MIDI 1.0 Note Off message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in A note-off description structure.
      static constexpr void note_off(context_type* const ctxt, ump::m1cvm::note_off const& in) { ctxt->push(in); }
      /// \brief Passes a MIDI 1.0 Note On message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in A note-on description structure
      static constexpr void note_on(context_type* const ctxt, ump::m1cvm::note_on const& in) { ctxt->push(in); }
      /// \brief Passes a MIDI 1.0 Poly Pressure message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in A structure with the details of a "poly pressure" event.
      static constexpr void poly_pressure(context_type* const ctxt, ump::m1cvm::poly_pressure const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a MIDI 1.0 Control Change message through unchanged.
      ///
      /// If the message changes the parameter number selected on the receiver (see context_type::changes_pn()), the
      /// parameter number most recently sent on its group and channel is forgotten.
      /// \param ctxt The context for the conversion process.
      /// \param in A structure with the details of a control-change event.
      static void control_change(context_type* const ctxt, ump::m1cvm::control_change const& in) {
        if (context_type::changes_pn(in.controller())) {
          ctxt->forget_pn(context_type::pn_cache_key{in.group(), in.channel()});
        }
        ctxt->push(in);
      }
      /// \brief Passes a MIDI 1.0 Program Change message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in A structure with the details of a program-change event.
      static constexpr void program_change(context_type* const ctxt, ump::m1cvm::program_change const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a MIDI 1.0 Channel Pressure message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in A structure with the details of a channel-pressure event.
      static constexpr void channel_pressure(context_type* const ctxt, ump::m1cvm::channel_pressure const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a MIDI 1.0 Pitch Bend message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in A structure with the details of a pitch-bend event.
      static constexpr void pitch_bend(context_type* const ctxt, ump::m1cvm::pitch_bend const& in) { ctxt->push(in); }
    };
    /// \brief Handles data64 messages by passing them straight through without change.
    struct data64 {
      /// \brief Passes a System Exclusive (7-bit) Complete message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in A system exclusive message
      static constexpr void sysex7_in_1(context_type* const ctxt, ump::data64::sysex7_in_1 const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a System Exclusive (7-bit) Start message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in A system exclusive message
      static constexpr void sysex7_start(context_type* const ctxt, ump::data64::sysex7_start const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a System Exclusive (7-bit) Continue message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in A system exclusive message
      static constexpr void sysex7_continue(context_type* const ctxt, ump::data64::sysex7_continue const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a System Exclusive (7-bit) End message through unchanged.
      /// \param ctxt The context for the conversion process.
      /// \param in A system exclusive message
      static constexpr void sysex7_end(context_type* const ctxt, ump::data64::sysex7_end const& in) { ctxt->push(in); }
    };

    /// \brief Translates MIDI 2.0 Channel Voice Messages (m2cvm) to m1cvm messages.
    class m2cvm {
    public:
      /// \brief Translates a MIDI 2.0 note off message to a MIDI 1.0 note off message.
      /// \param ctxt The context for the conversion process.
      /// \param in The input MIDI 2.0 note off message.
      static void note_off(context_type* ctxt, ump::m2cvm::note_off const& in);

      /// \brief Translates a MIDI 2.0 note on message to a MIDI 1.0 note on message.
      /// \param ctxt The context for the conversion process.
      /// \param in The input MIDI 2.0 note on message.
      static void note_on(context_type* ctxt, ump::m2cvm::note_on const& in);

      /// \brief Translates a MIDI 2.0 poly pressure message to a MIDI 1.0 poly pressure message.
      /// \param ctxt The context for the conversion process.
      /// \param in The input MIDI 2.0 poly pressure message.
      static void poly_pressure(context_type* ctxt, ump::m2cvm::poly_pressure const& in);

      /// \brief Translates a MIDI 2.0 program change message to a MIDI 1.0 program change message.
      /// \param ctxt The context for the conversion process.
      /// \param in The input MIDI 2.0 program change message.
      static void program_change(context_type* ctxt, ump::m2cvm::program_change const& in);

      /// \brief Translates a MIDI 2.0 channel pressure message to a MIDI 1.0 channel pressure message.
      /// \param ctxt The context for the conversion process.
      /// \param in The input MIDI 2.0 channel pressure message.
      static void channel_pressure(context_type* ctxt, ump::m2cvm::channel_pressure const& in);

      /// \brief Translates a MIDI 2.0 RPN controller message to a MIDI 1.0 controller message.
      /// \param ctxt The context for the conversion process.
      /// \param in The input MIDI 2.0 RPN controller message.
      static void rpn_controller(context_type* ctxt, ump::m2cvm::rpn_controller const& in);

      /// \brief Translates a MIDI 2.0 NRPN controller message to a MIDI 1.0 controller message.
      /// \param ctxt The context for the conversion process.
      /// \param in The input MIDI 2.0 NRPN controller message.
      static void nrpn_controller(context_type* ctxt, ump::m2cvm::nrpn_controller const& in);

      /// \brief Discards a Registered Per-Note Controller message: it has no MIDI 1.0 equivalent.
      static constexpr void rpn_per_note_controller(context_type const*,
                                                    midi2::ump::m2cvm::rpn_per_note_controller const&) {
        // do nothing: cannot be translated to MIDI 1
      }
      /// \brief Discards a Assignable Per-Note Controller message: it has no MIDI 1.0 equivalent.
      static constexpr void nrpn_per_note_controller(context_type const*,
                                                     midi2::ump::m2cvm::nrpn_per_note_controller const&) {
        // do nothing: cannot be translated to MIDI 1
      }
      /// \brief Discards a Relative Registered Controller message: it has no MIDI 1.0 equivalent.
      static constexpr void rpn_relative_controller(context_type const*, ump::m2cvm::rpn_relative_controller const&) {
        // do nothing: cannot be translated to MIDI 1
      }
      /// \brief Discards a Relative Assignable Controller message: it has no MIDI 1.0 equivalent.
      static constexpr void nrpn_relative_controller(context_type const*, ump::m2cvm::nrpn_relative_controller const&) {
        // do nothing: cannot be translated to MIDI 1
      }

      /// \brief Discards a Per-Note Management message: it has no MIDI 1.0 equivalent.
      static constexpr void per_note_management(context_type const*, ump::m2cvm::per_note_management const&) {
        // do nothing: cannot be translated to MIDI 1
      }

      /// \brief Translates a MIDI 2.0 control change message to a MIDI 1.0 control change message.
      ///
      /// If the message changes the parameter number selected on the receiver (see context_type::changes_pn()), the
      /// parameter number most recently sent on its group and channel is forgotten.
      /// \param ctxt The context for the conversion process.
      /// \param in The input MIDI 2.0 control change message.
      static void control_change(context_type* ctxt, ump::m2cvm::control_change const& in);

      /// \brief Translates a MIDI 2.0 pitch bend message to a MIDI 1.0 pitch bend message.
      /// \param ctxt The context for the conversion process.
      /// \param in The input MIDI 2.0 pitch bend message.
      static void pitch_bend(context_type* ctxt, ump::m2cvm::pitch_bend const& in);

      /// \brief Discards a Per-Note Pitch Bend message: it has no MIDI 1.0 equivalent.
      static constexpr void per_note_pitch_bend(context_type const*, ump::m2cvm::per_note_pitch_bend const&) {
        // do nothing: cannot be translated to MIDI 1
      }

    private:
      /// \brief Translates a Registered Controller or Assignable Controller message to an RPN or NRPN sequence.
      ///
      /// The parameter number (Control Change 101 and 100 for an RPN, or 99 and 98 for an NRPN) is sent only if it
      /// differs from the one most recently sent for the same group and channel. Data Entry MSB and LSB (Control Change
      /// 6 and 38) are always sent.
      ///
      /// \param ctxt The context for the conversion process.
      /// \param key The group and channel of the message.
      /// \param pn The parameter number and whether it is an RPN or NRPN.
      /// \param value The value of the controller.
      static void pn_message(context_type* ctxt, context_type::pn_cache_key const& key,
                             context_type::pn_cache_value const& pn, std::uint32_t value);

      /// \brief Sends the Control Change messages which select a parameter number.
      /// \param ctxt The context for the conversion process.
      /// \param key The group and channel of the message.
      /// \param pn The parameter number and whether it is an RPN or NRPN.
      static void send_controller_number(context_type* ctxt, context_type::pn_cache_key const& key,
                                         context_type::pn_cache_value const& pn);
    };
    /// \brief Data 128-bit messages go straight through.
    struct data128 {
      /// \brief Passes a System Exclusive 8 (8-bit) Complete in One UMP message (M2-104 section 7.8) through to the
      /// output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void sysex8_in_1(context_type* const ctxt, ump::data128::sysex8_in_1 const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a System Exclusive 8 (8-bit) Start message (M2-104 section 7.8) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void sysex8_start(context_type* const ctxt, ump::data128::sysex8_start const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a System Exclusive 8 (8-bit) Continue message (M2-104 section 7.8) through to the output
      /// unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void sysex8_continue(context_type* const ctxt, ump::data128::sysex8_continue const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a System Exclusive 8 (8-bit) End message (M2-104 section 7.8) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void sysex8_end(context_type* const ctxt, ump::data128::sysex8_end const& in) { ctxt->push(in); }
      /// \brief Passes a Mixed Data Set Header message (M2-104 section 7.9) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void mds_header(context_type* const ctxt, ump::data128::mds_header const& in) { ctxt->push(in); }
      /// \brief Passes a Mixed Data Set Payload message (M2-104 section 7.9) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void mds_payload(context_type* const ctxt, ump::data128::mds_payload const& in) {
        ctxt->push(in);
      }
    };
    /// \brief UMP Stream messages go straight through.
    struct stream {
      /// \brief Passes a Endpoint Discovery message (M2-104 section 7.1.1) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void endpoint_discovery(context_type* const ctxt, ump::stream::endpoint_discovery const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Endpoint Info Notification message (M2-104 section 7.1.2) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void endpoint_info_notification(context_type* const ctxt,
                                                       ump::stream::endpoint_info_notification const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Device Identity Notification message (M2-104 section 7.1.3) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void device_identity_notification(context_type* const ctxt,
                                                         ump::stream::device_identity_notification const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Endpoint Name Notification message (M2-104 section 7.1.4) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void endpoint_name_notification(context_type* const ctxt,
                                                       ump::stream::endpoint_name_notification const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Product Instance Id Notification message (M2-104 section 7.1.5) through to the output
      /// unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void product_instance_id_notification(context_type* const ctxt,
                                                             ump::stream::product_instance_id_notification const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Stream Configuration Request message (M2-104 section 7.1.6.2) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void jr_configuration_request(context_type* const ctxt,
                                                     ump::stream::jr_configuration_request const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Stream Configuration Notification message (M2-104 section 7.1.6.3) through to the output
      /// unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void jr_configuration_notification(context_type* const ctxt,
                                                          ump::stream::jr_configuration_notification const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Function Block Discovery message (M2-104 section 7.1.7) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void function_block_discovery(context_type* const ctxt,
                                                     ump::stream::function_block_discovery const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Function Block Info Notification message (M2-104 section 7.1.8) through to the output
      /// unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void function_block_info_notification(context_type* const ctxt,
                                                             ump::stream::function_block_info_notification const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Function Block Name Notification message (M2-104 section 7.1.9) through to the output
      /// unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void function_block_name_notification(context_type* const ctxt,
                                                             ump::stream::function_block_name_notification const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Start of Clip message (M2-104 section 7.1.10) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void start_of_clip(context_type* const ctxt, ump::stream::start_of_clip const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a End of Clip message (M2-104 section 7.1.11) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void end_of_clip(context_type* const ctxt, ump::stream::end_of_clip const& in) {
        ctxt->push(in);
      }
    };
    /// \brief Flex Data messages go straight through.
    struct flex_data {
      /// \brief Passes a Set Tempo message (M2-104 section 7.5.3) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void set_tempo(context_type* const ctxt, ump::flex_data::set_tempo const& in) { ctxt->push(in); }
      /// \brief Passes a Set Time Signature message (M2-104 section 7.5.4) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void set_time_signature(context_type* const ctxt, ump::flex_data::set_time_signature const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Set Metronome message (M2-104 section 7.5.5) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void set_metronome(context_type* const ctxt, ump::flex_data::set_metronome const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Set Key Signature message (M2-104 section 7.5.7) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void set_key_signature(context_type* const ctxt, ump::flex_data::set_key_signature const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Set Chord Name message (M2-104 section 7.5.8) through to the output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void set_chord_name(context_type* const ctxt, ump::flex_data::set_chord_name const& in) {
        ctxt->push(in);
      }
      /// \brief Passes a Flex Data text (Text Messages Common Format) message (M2-104 section 7.5.9) through to the
      /// output unchanged.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      constexpr static void text(context_type* const ctxt, ump::flex_data::text_common const& in) { ctxt->push(in); }
    };
    context_type* context = nullptr;
    [[no_unique_address]] struct utility utility{};
    [[no_unique_address]] struct system system{};
    [[no_unique_address]] struct m1cvm m1cvm{};
    [[no_unique_address]] struct data64 data64{};
    [[no_unique_address]] class m2cvm m2cvm{};
    [[no_unique_address]] struct data128 data128{};
    [[no_unique_address]] struct stream stream{};
    [[no_unique_address]] struct flex_data flex{};
  };
  context_type context_;
  ump::ump_dispatcher<to_midi1_config> dispatcher_{to_midi1_config{.context = &context_}};
};

static_assert(translator<std::uint32_t, std::uint32_t, to_midi1>);

}  // end namespace midi2::ump

#endif  // MIDI2_UMP_UMP_TO_MIDI1_HPP
