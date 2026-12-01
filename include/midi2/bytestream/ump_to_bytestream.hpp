//===-- UMP to Bytestream -----------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

#ifndef MIDI2_UMP_UMP_TO_BYTESTREAM_HPP
#define MIDI2_UMP_UMP_TO_BYTESTREAM_HPP

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <utility>

#include "midi2/adt/fifo.hpp"
#include "midi2/bytestream/bytestream_types.hpp"
#include "midi2/translator.hpp"
#include "midi2/ump/ump_dispatcher.hpp"
#include "midi2/ump/ump_dispatcher_backend.hpp"
#include "midi2/ump/ump_types.hpp"
#include "midi2/utils.hpp"

namespace midi2::bytestream {

/// \brief An integral constant which holds the number of bytes of a specific message type.
template <status> struct message_size {};

/// \brief An integral constant which holds the number of bytes of a note-off message.
template <> struct message_size<status::note_off> : std::integral_constant<unsigned, 3> {};
/// \brief An integral constant which holds the number of bytes of a note-on message.
template <> struct message_size<status::note_on> : std::integral_constant<unsigned, 3> {};
/// \brief An integral constant which holds the number of bytes of a poly-pressure message.
template <> struct message_size<status::poly_pressure> : std::integral_constant<unsigned, 3> {};
/// \brief An integral constant which holds the number of bytes of a continuous-controller message.
template <> struct message_size<status::cc> : std::integral_constant<unsigned, 3> {};
/// \brief An integral constant which holds the number of bytes of a program-change message.
template <> struct message_size<status::program_change> : std::integral_constant<unsigned, 2> {};
/// \brief An integral constant which holds the number of bytes of a channel-pressure message.
template <> struct message_size<status::channel_pressure> : std::integral_constant<unsigned, 2> {};
/// \brief An integral constant which holds the number of bytes of a pitch-bend message.
template <> struct message_size<status::pitch_bend> : std::integral_constant<unsigned, 3> {};

// System Common Messages
/// \brief An integral constant which holds the number of bytes of a system exclusive start
///   message.
template <> struct message_size<status::sysex_start> : std::integral_constant<unsigned, 1> {};
/// \brief An integral constant which holds the number of bytes of a timing-code message.
template <> struct message_size<status::timing_code> : std::integral_constant<unsigned, 2> {};
/// \brief An integral constant which holds the number of bytes of a song-position-pointer message.
template <> struct message_size<status::spp> : std::integral_constant<unsigned, 3> {};
/// \brief An integral constant which holds the number of bytes of a song-select message.
template <> struct message_size<status::song_select> : std::integral_constant<unsigned, 2> {};
/// \brief An integral constant which holds the number of bytes of a tune-request message.
template <> struct message_size<status::tune_request> : std::integral_constant<unsigned, 1> {};
/// \brief An integral constant which holds the number of bytes of a system-exclusive-stop message.
template <> struct message_size<status::sysex_stop> : std::integral_constant<unsigned, 1> {};
// System Realtime Messages
/// \brief An integral constant which holds the number of bytes of a timing-clock message.
template <> struct message_size<status::timing_clock> : std::integral_constant<unsigned, 1> {};
/// \brief An integral constant which holds the number of bytes of a sequence-start message.
template <> struct message_size<status::sequence_start> : std::integral_constant<unsigned, 1> {};
/// \brief An integral constant which holds the number of bytes of a sequence-continue message.
template <> struct message_size<status::sequence_continue> : std::integral_constant<unsigned, 1> {};
/// \brief An integral constant which holds the number of bytes of a sequence-stop message.
template <> struct message_size<status::sequence_stop> : std::integral_constant<unsigned, 1> {};
/// \brief An integral constant which holds the number of bytes of an active-sensing message.
template <> struct message_size<status::active_sensing> : std::integral_constant<unsigned, 1> {};
/// \brief An integral constant which holds the number of bytes of a system-reset message.
template <> struct message_size<status::system_reset> : std::integral_constant<unsigned, 1> {};

/// \brief Converts UMP messages to a MIDI 1.0 Bytestream
class to_bytestream {
public:
  /// \brief The type of input from a 32-bit UMP stream
  using input_type = std::uint32_t;
  /// \brief The type of output to a bytestream
  using output_type = std::byte;

  /// \brief Constructs a translator which passes messages from all groups.
  constexpr to_bytestream() noexcept = default;
  /// \brief Constructs a translator which passes only messages from the specified groups.
  /// \param group_bitmap  A bitmap indicating which groups should be included in the output: bit \e n selects group
  ///   \e n. A value of 0 selects every group.
  explicit constexpr to_bytestream(std::uint16_t const group_bitmap) noexcept { this->set_group_filter(group_bitmap); }
  /// \brief Constructs a translator with the same state as \p other.
  /// \param other  The translator to be copied.
  constexpr to_bytestream(to_bytestream const& other) : context_{other.context_}, dispatcher_{other.dispatcher_} {
    this->attach_context();
  }
  /// \brief Constructs a translator by moving the state of \p other.
  /// \param other  The translator whose state is to be moved.
  constexpr to_bytestream(to_bytestream&& other) noexcept
      : context_{std::move(other.context_)}, dispatcher_{other.dispatcher_} {
    this->attach_context();
  }
  /// \brief Destroys the translator.
  constexpr ~to_bytestream() noexcept = default;

  /// Translators cannot be assigned.
  to_bytestream& operator=(to_bytestream const&) = delete;
  /// Translators cannot be assigned.
  to_bytestream& operator=(to_bytestream&&) noexcept = delete;

  /// \brief Checks if the output has no elements
  /// \returns True if there are no bytes waiting to be popped; false otherwise.
  [[nodiscard]] constexpr bool empty() const noexcept { return context_.output.empty(); }
  /// \brief Pops and returns the next available byte for the bytestream
  /// \return The next available byte
  /// \pre !empty()
  [[nodiscard]] constexpr output_type pop() noexcept {
    assert(!empty());
    return context_.output.pop_front();
  }

  /// \brief Provides a word of UMP input to the translator
  /// \param ump  The word of input to be translated
  void push(input_type const ump) { dispatcher_.dispatch(ump); }

  /// \brief Resets the translator, then filters the output to include only messages from the specified groups.
  ///
  /// Any in-flight messages are lost.
  ///
  /// \param group_bitmap  A bitmap indicating which groups should be included in the output: bit \e n selects group
  ///   \e n. A value of 0 selects every group.
  constexpr void set_group_filter(std::uint16_t const group_bitmap) noexcept {
    this->reset();
    context_.only_groups = group_bitmap == 0 ? std::uint16_t{0xFFFF} : group_bitmap;
  }
  /// \brief Returns the group filter.
  /// \returns A bitmap in which bit \e n is set if messages from group \e n are included in the output. If every group
  ///   is selected, the value is 0xFFFF.
  [[nodiscard]] constexpr std::uint16_t get_group_filter() const noexcept { return context_.only_groups; }
  /// \brief Restore the translator to its original state.
  ///
  /// Any in-flight messages are lost. The group filter is unchanged.
  constexpr void reset() noexcept {
    context_.reset();
    dispatcher_.reset();
  }

private:
  struct context_type {
    constexpr void push_back(std::byte const s) {
      if (!is_status_byte(s) || is_system_real_time_message(s)) {
        // Not a status byte or a system real-time message, so always emit. Don't update running status.
        output.push_back(s);
        return;
      }
      // Any status byte other than a System Real Time message ends a System Exclusive message in a MIDI 1.0
      // bytestream, but an EOX (0xF7) should always be sent at its end (MIDI 1.0 Detailed Specification 4.2.1). If
      // a message from another group, or a new System Exclusive message, interrupts one that is in progress, end it
      // here with 0xF7. The rest of the interrupted message is then discarded.
      if (sysex_group && s != sysex_stop_byte) {
        output.push_back(sysex_stop_byte);
        sysex_group.reset();
      }
      // Running status applies only to channel messages. A System Common status byte (0xF0-0xF7) is always emitted.
      // Recording it as the last status cancels running status for the following channel message.
      if (s >= std::byte{0xF0} || status != s) {
        output.push_back(s);
      }
      status = s;
    }

    /// \returns true if the message should be filtered; false if the message should be allowed.
    [[nodiscard]] constexpr bool filter_message(unsigned const group) const {
      assert(group < 16U);
      return (only_groups & (1U << group)) == 0U;
    }
    template <typename T> [[nodiscard]] constexpr bool filter_message(T const& in) const {
      return (only_groups & (1U << in.group())) == 0U;
    }
    constexpr void reset() noexcept {
      status.reset();
      sysex_group.reset();
      output.clear();
    }
    static constexpr auto sysex_start_byte = to_byte(bytestream::status::sysex_start);
    static constexpr auto sysex_stop_byte = to_byte(bytestream::status::sysex_stop);

    std::uint16_t only_groups =
        std::uint16_t{0xFFFF};        ///< A bitmap indicating which groups should be included in the output
    std::optional<std::byte> status;  ///< Last status emitted.
    /// The group of the System Exclusive message that is in progress in the output: 0xF0 has been emitted but 0xF7
    /// has not. A MIDI 1.0 bytestream can carry only one System Exclusive message at a time.
    std::optional<std::uint8_t> sysex_group;
    /// The largest output from one UMP is 9 bytes: a SysEx7 "complete in one" packet that interrupts a System
    /// Exclusive message in progress produces 0xF7, 0xF0, six data bytes, and 0xF7.
    adt::fifo<std::byte, 16> output;
  };

  struct to_bytestream_config {
    /// \brief Handlers for the SYSTEM COMMON and SYSTEM REAL TIME groups of messages.
    class system {
    public:
      /// \brief Writes a MIDI Time Code message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void midi_time_code(context_type* const ctxt, ump::system::midi_time_code const& in) {
        static_assert(message_size<status::timing_code>() == 2);
        system::push(ctxt, in.group(), status::timing_code, std::byte{in.time_code()});
      }
      /// \brief Writes a Song Position Pointer message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void song_position_pointer(context_type* const ctxt,
                                                  ump::system::song_position_pointer const& in) {
        static_assert(message_size<status::spp>() == 3);
        system::push(ctxt, in.group(), status::spp, std::byte{in.position_lsb()}, std::byte{in.position_msb()});
      }
      /// \brief Writes a Song Select message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void song_select(context_type* const ctxt, ump::system::song_select const& in) {
        static_assert(message_size<status::song_select>() == 2);
        system::push(ctxt, in.group(), status::song_select, std::byte{in.song()});
      }
      /// \brief Writes a Tune Request message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void tune_request(context_type* const ctxt, ump::system::tune_request const& in) {
        static_assert(message_size<status::tune_request>() == 1);
        system::push(ctxt, in.group(), status::tune_request);
      }
      /// \brief Writes a Timing Clock message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void timing_clock(context_type* const ctxt, ump::system::timing_clock const& in) {
        static_assert(message_size<status::timing_clock>() == 1);
        system::push(ctxt, in.group(), status::timing_clock);
      }
      /// \brief Writes a Start message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void seq_start(context_type* const ctxt, ump::system::sequence_start const& in) {
        static_assert(message_size<status::sequence_start>() == 1);
        system::push(ctxt, in.group(), status::sequence_start);
      }
      /// \brief Writes a Continue message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void seq_continue(context_type* const ctxt, ump::system::sequence_continue const& in) {
        static_assert(message_size<status::sequence_continue>() == 1);
        system::push(ctxt, in.group(), status::sequence_continue);
      }
      /// \brief Writes a Stop message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void seq_stop(context_type* const ctxt, ump::system::sequence_stop const& in) {
        static_assert(message_size<status::sequence_stop>() == 1);
        system::push(ctxt, in.group(), status::sequence_stop);
      }
      /// \brief Writes a Active Sensing message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void active_sensing(context_type* const ctxt, ump::system::active_sensing const& in) {
        static_assert(message_size<status::active_sensing>() == 1);
        system::push(ctxt, in.group(), status::active_sensing);
      }
      /// \brief Writes a Reset message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void reset(context_type* const ctxt, ump::system::reset const& in) {
        static_assert(message_size<status::system_reset>() == 1);
        system::push(ctxt, in.group(), status::system_reset);
      }

    private:
      static constexpr void push(context_type* const ctxt, unsigned const group, status const s) {
        if (!ctxt->filter_message(group)) {
          ctxt->push_back(to_byte(s));
        }
      }
      static constexpr void push(context_type* const ctxt, unsigned const group, status const s, std::byte const b1) {
        if (!ctxt->filter_message(group)) {
          ctxt->push_back(to_byte(s));
          ctxt->push_back(b1);
        }
      }
      static constexpr void push(context_type* const ctxt, unsigned const group, status const s, std::byte const b1,
                                 std::byte const b2) {
        if (!ctxt->filter_message(group)) {
          ctxt->push_back(to_byte(s));
          ctxt->push_back(b1);
          ctxt->push_back(b2);
        }
      }
    };
    /// \brief Handlers for the MIDI 1.0 CHANNEL VOICE group of messages.
    class m1cvm {
    public:
      /// \brief Writes a MIDI 1.0 Note Off message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void note_off(context_type* const ctxt, ump::m1cvm::note_off const& in) {
        if (ctxt->filter_message(in)) {
          return;
        }
        static_assert(message_size<status::note_off>() == 3);
        ctxt->push_back(to_byte(status::note_off) | std::byte{in.channel()});
        ctxt->push_back(std::byte{in.note()});
        ctxt->push_back(std::byte{in.velocity()});
      }
      /// \brief Writes a MIDI 1.0 Note On message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void note_on(context_type* const ctxt, ump::m1cvm::note_on const& in) {
        if (ctxt->filter_message(in)) {
          return;
        }
        static_assert(message_size<status::note_on>() == 3);
        ctxt->push_back(to_byte(status::note_on) | std::byte{in.channel()});
        ctxt->push_back(std::byte{in.note()});
        ctxt->push_back(std::byte{in.velocity()});
      }
      /// \brief Writes a MIDI 1.0 Poly Pressure message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void poly_pressure(context_type* const ctxt, ump::m1cvm::poly_pressure const& in) {
        if (ctxt->filter_message(in)) {
          return;
        }
        static_assert(message_size<status::poly_pressure>() == 3);
        ctxt->push_back(to_byte(status::poly_pressure) | std::byte{in.channel()});
        ctxt->push_back(std::byte{in.note()});
        ctxt->push_back(std::byte{in.pressure()});
      }
      /// \brief Writes a MIDI 1.0 Control Change message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void control_change(context_type* const ctxt, ump::m1cvm::control_change const& in) {
        if (ctxt->filter_message(in)) {
          return;
        }
        static_assert(message_size<status::cc>() == 3);
        ctxt->push_back(to_byte(status::cc) | std::byte{in.channel()});
        ctxt->push_back(std::byte{in.controller()});
        ctxt->push_back(std::byte{in.value()});
      }
      /// \brief Writes a MIDI 1.0 Program Change message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void program_change(context_type* const ctxt, ump::m1cvm::program_change const& in) {
        if (ctxt->filter_message(in)) {
          return;
        }
        static_assert(message_size<status::program_change>() == 2);
        ctxt->push_back(to_byte(status::program_change) | std::byte{in.channel()});
        ctxt->push_back(std::byte{in.program()});
      }
      /// \brief Writes a MIDI 1.0 Channel Pressure message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void channel_pressure(context_type* const ctxt, ump::m1cvm::channel_pressure const& in) {
        if (ctxt->filter_message(in)) {
          return;
        }
        static_assert(message_size<status::channel_pressure>() == 2);
        ctxt->push_back(to_byte(status::channel_pressure) | std::byte{in.channel()});
        ctxt->push_back(std::byte{in.data()});
      }
      /// \brief Writes a MIDI 1.0 Pitch Bend message to the bytestream unless its group is filtered.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static constexpr void pitch_bend(context_type* const ctxt, ump::m1cvm::pitch_bend const& in) {
        if (ctxt->filter_message(in)) {
          return;
        }
        static_assert(message_size<status::pitch_bend>() == 3);
        ctxt->push_back(to_byte(status::pitch_bend) | std::byte{in.channel()});
        ctxt->push_back(std::byte{in.lsb_data()});
        ctxt->push_back(std::byte{in.msb_data()});
      }
    };
    /// \brief Handlers for the DATA 64 BIT group of messages.
    class data64 {
    public:
      /// \brief Translates a Complete System Exclusive in One UMP message unless its group is filtered.
      /// Emits the complete message, including the 0xF0 and 0xF7 bytes. A message with no data bytes is discarded, as
      /// is a message that arrives while a System Exclusive message from another group is in progress.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static void sysex7_in_1(context_type* const ctxt, ump::data64::sysex7_in_1 const& in) {
        if (ctxt->filter_message(in) || data64::sysex_on_other_group(ctxt, in)) {
          return;
        }
        if (in.number_of_bytes() > 0) {
          ctxt->push_back(sysex_start);
          data64::write_sysex_bytes(ctxt, in);
          ctxt->push_back(sysex_stop);
          ctxt->sysex_group.reset();
        }
      }
      /// \brief Translates a System Exclusive Start message unless its group is filtered.
      /// Emits 0xF0 followed by the message data bytes. The message is discarded if a System Exclusive message from
      /// another group is in progress.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static void sysex7_start(context_type* const ctxt, ump::data64::sysex7_start const& in) {
        if (ctxt->filter_message(in) || data64::sysex_on_other_group(ctxt, in)) {
          return;
        }
        ctxt->push_back(sysex_start);
        ctxt->sysex_group = static_cast<std::uint8_t>(in.group());
        data64::write_sysex_bytes(ctxt, in);
      }
      /// \brief Translates a System Exclusive Continue message unless its group is filtered.
      /// Emits the message data bytes. The message is discarded unless it continues the System Exclusive message in
      /// progress, which was started by a System Exclusive Start message from the same group.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static void sysex7_continue(context_type* const ctxt, ump::data64::sysex7_continue const& in) {
        // Skip this message if we're filtering the associated group or if its System Exclusive message is not the
        // one in progress in the output.
        if (ctxt->filter_message(in) || ctxt->sysex_group != in.group()) {
          return;
        }
        data64::write_sysex_bytes(ctxt, in);
      }
      /// \brief Translates a System Exclusive End message unless its group is filtered.
      /// Emits the message data bytes followed by 0xF7. The message is discarded unless it ends the System Exclusive
      /// message in progress, which was started by a System Exclusive Start message from the same group.
      /// \param ctxt  The translator context.
      /// \param in  The incoming message.
      static void sysex7_end(context_type* const ctxt, ump::data64::sysex7_end const& in) {
        // Skip this message if we're filtering the associated group or if its System Exclusive message is not the
        // one in progress in the output.
        if (ctxt->filter_message(in) || ctxt->sysex_group != in.group()) {
          return;
        }
        data64::write_sysex_bytes(ctxt, in);
        ctxt->push_back(sysex_stop);
        ctxt->sysex_group.reset();
      }

    private:
      static constexpr auto sysex_start = context_type::sysex_start_byte;
      static constexpr auto sysex_stop = context_type::sysex_stop_byte;

      /// \returns True if a System Exclusive message from a group other than that of \p in is in progress in the
      ///   output. A MIDI 1.0 bytestream can't carry two System Exclusive messages at once, so \p in is discarded.
      template <typename T>
      [[nodiscard]] static constexpr bool sysex_on_other_group(context_type const* const ctxt, T const& in) {
        return ctxt->sysex_group.has_value() && *ctxt->sysex_group != in.group();
      }

      template <typename T> static void write_sysex_bytes(context_type* const ctxt, T const& in) {
        auto const number_of_bytes = in.number_of_bytes();
        if (number_of_bytes > 0) {
          ctxt->push_back(std::byte{in.data0()});
        }
        if (number_of_bytes > 1) {
          ctxt->push_back(std::byte{in.data1()});
        }
        if (number_of_bytes > 2) {
          ctxt->push_back(std::byte{in.data2()});
        }
        if (number_of_bytes > 3) {
          ctxt->push_back(std::byte{in.data3()});
        }
        if (number_of_bytes > 4) {
          ctxt->push_back(std::byte{in.data4()});
        }
        if (number_of_bytes > 5) {
          ctxt->push_back(std::byte{in.data5()});
        }
      }
    };
    context_type* context = nullptr;
    [[no_unique_address]] ump::dispatcher_backend::utility_null<decltype(context)> utility{};
    [[no_unique_address]] class system system{};
    [[no_unique_address]] class m1cvm m1cvm{};
    [[no_unique_address]] class data64 data64{};
    [[no_unique_address]] ump::dispatcher_backend::m2cvm_null<decltype(context)> m2cvm{};
    [[no_unique_address]] ump::dispatcher_backend::data128_null<decltype(context)> data128{};
    [[no_unique_address]] ump::dispatcher_backend::stream_null<decltype(context)> stream{};
    [[no_unique_address]] ump::dispatcher_backend::flex_data_null<decltype(context)> flex{};
  };

  /// \brief Points the dispatcher's configuration at this translator's context.
  ///
  /// The dispatcher's configuration holds a pointer to context_. A copied or moved dispatcher still points at the
  /// context of the translator from which it came, so it must be re-attached to this one.
  constexpr void attach_context() noexcept { dispatcher_.config().context = &context_; }

  context_type context_;
  ump::ump_dispatcher<to_bytestream_config> dispatcher_{to_bytestream_config{.context = &context_}};
};

static_assert(translator<std::uint32_t, std::byte, to_bytestream>);

}  // end namespace midi2::bytestream

#endif  // MIDI2_UMP_UMP_TO_BYTESTREAM_HPP
