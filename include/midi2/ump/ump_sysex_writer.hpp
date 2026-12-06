//===-- UMP SysEx Writer ------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

/// \file ump_sysex_writer.hpp
/// \brief An output iterator which turns a sequence of bytes into UMP System Exclusive messages.
///
/// A sysex_writer holds the data bytes of a single UMP System Exclusive message: at most six for System Exclusive
/// (7-Bit) messages and thirteen for System Exclusive 8 (8-Bit) messages. Its iterator, which is obtained by calling
/// sysex_writer::out(), is an output iterator for std::byte. Each byte written through the iterator is added to the
/// writer's buffer; when the buffer is full and another byte arrives, the buffered bytes are sent as a Start or
/// Continue message. Calling sysex_writer::flush() once the message is complete sends the remaining bytes as an End
/// message (or as a Complete message if the whole message fits in one UMP).
///
/// The traits type selects the kind of message: sysex7_traits for System Exclusive (7-Bit) and sysex8_traits for
/// System Exclusive 8 (8-Bit). sysex7_writer and sysex8_writer are shorthands for writers that use these traits. For
/// example, to send a MIDI-CI message:
///
/// \code
/// midi2::ump::sysex7_writer writer{group, [](auto const& message) { send(message); }};
/// if (midi2::ci::create_message(writer.out(), midi2::ci::trivial_sentinel{}, header, discovery).success) {
///   writer.flush();
/// }
/// \endcode

#ifndef MIDI2_UMP_SYSEX_WRITER_HPP
#define MIDI2_UMP_SYSEX_WRITER_HPP

#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <span>
#include <type_traits>
#include <utility>

#include "midi2/ump/ump_types.hpp"

namespace midi2::ump {

/// \brief Satisfied if a type describes a family of UMP System Exclusive messages for use by sysex_writer.
///
/// The type must provide:
/// - the member types `in_1_type`, `start_type`, `continue_type`, and `end_type`: the message types used for a
///   complete message in one UMP and for the start, continuation, and end of a message which spans several UMPs;
/// - the static data member `capacity`: the number of data bytes that one UMP carries;
/// - the static data member `data_bits`: the number of bits in each data byte that may be non-zero;
/// - the const member function `prepare()`, which is called with each message once its data bytes have been set and
///   fills in its other fields, such as the group.
///
/// The type may also provide the const member function `abort()` which, when called with an `end_type` message that
/// has been passed to `prepare()`, turns it into a message which aborts the sequence. If it does, sysex_writer has an
/// abort() member function.
template <typename T>
concept sysex_traits =
    std::copy_constructible<T> && requires(T const& t, typename T::in_1_type& in_1, typename T::start_type& start,
                                           typename T::continue_type& cont, typename T::end_type& end) {
      { T::capacity } -> std::convertible_to<std::size_t>;
      { T::data_bits } -> std::convertible_to<unsigned>;
      t.prepare(in_1);
      t.prepare(start);
      t.prepare(cont);
      t.prepare(end);
    };

/// \brief Satisfied if a function object of type Function can be called with each of the four message types defined by
///   the System Exclusive traits type Traits.
///
/// A generic lambda such as `[](auto const& message) { ... }` satisfies the concept.
template <typename Function, typename Traits>
concept sysex_function = sysex_traits<Traits> && std::invocable<Function&, typename Traits::in_1_type const&> &&
                         std::invocable<Function&, typename Traits::start_type const&> &&
                         std::invocable<Function&, typename Traits::continue_type const&> &&
                         std::invocable<Function&, typename Traits::end_type const&>;

/// \brief Satisfied if the System Exclusive traits type Traits can turn an End message into one which aborts the
///   sequence.
template <typename Traits>
concept sysex_abortable_traits =
    sysex_traits<Traits> && requires(Traits const& t, typename Traits::end_type& end) { t.abort(end); };

/// \brief The traits for System Exclusive (7-Bit) messages (M2-104 section 7.7).
struct sysex7_traits {
  /// The message type for a complete message in one UMP.
  using in_1_type = data64::sysex7_in_1;
  /// The message type for the first UMP of a message which spans several UMPs.
  using start_type = data64::sysex7_start;
  /// The message type for a UMP between the first and last of a message which spans several UMPs.
  using continue_type = data64::sysex7_continue;
  /// The message type for the last UMP of a message which spans several UMPs.
  using end_type = data64::sysex7_end;
  /// The number of data bytes carried by one UMP.
  static constexpr std::size_t capacity = 6;
  /// The number of bits in each data byte that may be non-zero.
  static constexpr unsigned data_bits = 7;

  /// Sets the group of a message.
  /// \tparam Message  One of the four System Exclusive (7-Bit) message types.
  /// \param message  The message whose fields are to be set.
  template <data64::sysex7_message Message> constexpr void prepare(Message& message) const noexcept {
    assert(group < 16U && "group number is out of range");
    message.group(group);
  }

  /// The UMP group on which the messages are sent. Must be less than 16.
  std::uint8_t group = 0;
};

/// \brief The traits for System Exclusive 8 (8-Bit) messages (M2-104 section 7.8).
///
/// The data bytes of a System Exclusive 8 message begin with a 16-bit Manufacturer ID (M2-104 section 7.10) rather
/// than the 7- or 21-bit ID of a System Exclusive (7-Bit) message. The writer sends the bytes it is given unchanged, so
/// they must already use the 16-bit form. A Universal System Exclusive ID (0x7E or 0x7F) becomes 0x00 followed by the
/// 7-bit ID: to send the output of ci::create_message(), write a 0x00 byte before it.
struct sysex8_traits {
  /// The message type for a complete message in one UMP.
  using in_1_type = data128::sysex8_in_1;
  /// The message type for the first UMP of a message which spans several UMPs.
  using start_type = data128::sysex8_start;
  /// The message type for a UMP between the first and last of a message which spans several UMPs.
  using continue_type = data128::sysex8_continue;
  /// The message type for the last UMP of a message which spans several UMPs.
  using end_type = data128::sysex8_end;
  /// The number of data bytes carried by one UMP, not counting the Stream ID.
  static constexpr std::size_t capacity = 13;
  /// The number of bits in each data byte that may be non-zero.
  static constexpr unsigned data_bits = 8;

  /// Sets the group and stream ID of a message.
  /// \tparam Message  One of the four System Exclusive 8 (8-Bit) message types.
  /// \param message  The message whose fields are to be set.
  template <typename Message>
    requires(std::same_as<Message, in_1_type> || std::same_as<Message, start_type> ||
             std::same_as<Message, continue_type> || std::same_as<Message, end_type>)
  constexpr void prepare(Message& message) const noexcept {
    assert(group < 16U && "group number is out of range");
    message.group(group).stream_id(stream_id);
  }
  /// Turns an End message into one which aborts the message (M2-104 section 7.8.1).
  /// \param message  The End message to be changed.
  // NOLINTNEXTLINE(readability-convert-member-functions-to-static)
  constexpr void abort(end_type& message) const noexcept { message.number_of_bytes(0xFU); }

  /// The UMP group on which the messages are sent. Must be less than 16.
  std::uint8_t group = 0;
  /// The Stream ID of the messages. A device which supports only one stream uses 0.
  std::uint8_t stream_id = 0;
};

/// \brief Sends the bytes written through its output iterator as a series of UMP System Exclusive messages.
///
/// The writer buffers no more than the data bytes that are carried by a single UMP message. It cannot send a full
/// buffer as soon as the last byte that fits arrives: until another byte is written or flush() is called, it is not
/// known whether those bytes are the last of the message (Complete or End) or are followed by more (Start or Continue).
///
/// The writer must outlive its iterators. The state is held by the writer rather than the iterator, so the iterator is
/// cheap to copy and incrementing it does nothing. This allows the writer to be used with ci::create_message(), which
/// advances copies of the iterator to check that there is room for each part of a message: pass ci::trivial_sentinel
/// as create_message()'s sentinel. (With a sentinel that could stop the message part way through, the parts that were
/// written would already have been sent when create_message() fails.)
///
/// \tparam Traits  A type which describes the kind of System Exclusive message to be sent: sysex7_traits or
///   sysex8_traits.
/// \tparam Function  A function object which is called with each message.
template <sysex_traits Traits, sysex_function<Traits> Function> class sysex_writer {
public:
  /// \brief An output iterator for std::byte which writes to a sysex_writer.
  class iterator {
  public:
    /// The iterator category: this is an output iterator.
    using iterator_category = std::output_iterator_tag;
    /// Output iterators have no value type.
    using value_type = void;
    /// A signed integer type used to represent the distance between two iterators.
    using difference_type = std::ptrdiff_t;
    /// Output iterators have no pointer type.
    using pointer = void;
    /// Output iterators have no reference type.
    using reference = void;

    /// Constructs an iterator which is not associated with a writer. It must not be written to.
    constexpr iterator() noexcept = default;
    /// Constructs an iterator which writes to \p writer.
    /// \param writer  The writer to which bytes are written. It must outlive the iterator.
    constexpr explicit iterator(sysex_writer& writer) noexcept : writer_{std::addressof(writer)} {}

    /// Adds a byte to the writer. If the writer's buffer was already full, the buffered bytes are sent first.
    /// \param b  The byte to be written. For System Exclusive (7-Bit) messages, the top bit must be clear.
    /// \returns *this
    constexpr iterator& operator=(std::byte const b) noexcept(nothrow_function) {
      assert(writer_ != nullptr && "An iterator which is not associated with a writer must not be written to");
      writer_->push(b);
      return *this;
    }
    /// Does nothing: the result can be assigned a byte.
    /// \returns *this
    [[nodiscard]] constexpr iterator& operator*() noexcept { return *this; }
    /// Does nothing: the writer's position moves only when a byte is written.
    /// \returns *this
    constexpr iterator& operator++() noexcept { return *this; }
    /// Does nothing: the writer's position moves only when a byte is written.
    /// \returns *this
    constexpr iterator operator++(int) noexcept { return *this; }

  private:
    sysex_writer* writer_ = nullptr;
  };

  /// Constructs a writer whose messages are described by \p traits and sent by calling \p function.
  /// \param traits  Describes the messages to be sent, such as their group.
  /// \param function  The function object which is called with each message.
  constexpr sysex_writer(Traits traits, Function function) noexcept(std::is_nothrow_move_constructible_v<Traits> &&
                                                                    std::is_nothrow_move_constructible_v<Function>)
      : traits_{std::move(traits)}, function_{std::move(function)} {}
  sysex_writer(sysex_writer const&) = delete;
  sysex_writer(sysex_writer&&) = delete;
  ~sysex_writer() noexcept = default;
  sysex_writer& operator=(sysex_writer const&) = delete;
  sysex_writer& operator=(sysex_writer&&) = delete;

  /// \returns An output iterator which writes to this writer.
  [[nodiscard]] constexpr iterator out() noexcept { return iterator{*this}; }

  /// Sends the buffered bytes as the final message of the sequence: Complete (in_1) if no message has been sent since
  /// the previous call to flush(), and End otherwise. The writer is then ready for the next sequence. If no bytes have
  /// been written since the previous call to flush(), nothing is sent.
  constexpr void flush() noexcept(nothrow_function) {
    if (started_) {
      this->send<typename Traits::end_type>();
    } else if (size_ > 0U) {
      this->send<typename Traits::in_1_type>();
    }
    this->reset();
  }

  /// Discards any buffered bytes without sending them. A sequence which has been started is not ended.
  constexpr void reset() noexcept {
    size_ = 0U;
    started_ = false;
  }

  /// Abandons the message. If a Start message has been sent, an End message which aborts the message is sent;
  /// otherwise nothing is sent. The buffered bytes are discarded and the writer is ready for the next sequence.
  ///
  /// This function is available only if the traits type can abort a message (System Exclusive 8).
  constexpr void abort() noexcept(nothrow_function)
    requires sysex_abortable_traits<Traits>
  {
    if (started_) {
      auto message = typename Traits::end_type{};
      traits_.prepare(message);
      traits_.abort(message);
      function_(std::as_const(message));
    }
    this->reset();
  }

private:
  /// True if \p Function is called without throwing for each of the four message types.
  static constexpr bool nothrow_function =
      std::is_nothrow_invocable_v<Function&, typename Traits::in_1_type const&> &&
      std::is_nothrow_invocable_v<Function&, typename Traits::start_type const&> &&
      std::is_nothrow_invocable_v<Function&, typename Traits::continue_type const&> &&
      std::is_nothrow_invocable_v<Function&, typename Traits::end_type const&>;

  /// Adds a byte to the buffer. If the buffer is already full, its contents are sent first as a Start or Continue
  /// message.
  /// \param b  The byte to be added. Only the low Traits::data_bits bits may be set.
  constexpr void push(std::byte const b) noexcept(nothrow_function) {
    assert(std::to_integer<unsigned>(b) < (1U << Traits::data_bits) && "data byte is out of range");
    if (size_ >= buffer_.size()) {
      if (started_) {
        this->send<typename Traits::continue_type>();
      } else {
        this->send<typename Traits::start_type>();
        started_ = true;
      }
      size_ = 0U;
    }
    buffer_[size_] = std::to_integer<std::uint8_t>(b);
    ++size_;
  }

  /// Sends the contents of the buffer as a message of type \p Message.
  /// \tparam Message  One of the four message types defined by Traits.
  template <typename Message> constexpr void send() const noexcept(nothrow_function) {
    auto message = Message{}.data(std::span{buffer_}.first(size_));
    traits_.prepare(message);
    function_(std::as_const(message));
  }

  [[no_unique_address]] Traits traits_;
  [[no_unique_address]] Function function_;
  /// The bytes which have been written but not yet sent.
  std::array<std::uint8_t, Traits::capacity> buffer_{};
  /// The number of bytes in buffer_.
  std::uint8_t size_ = 0U;
  /// True if a Start message has been sent but the sequence has not been ended by flush().
  bool started_ = false;
};

/// \brief A sysex_writer which sends System Exclusive (7-Bit) messages.
///
/// \tparam Function  A function object which is called with each sysex7_in_1, sysex7_start, sysex7_continue, and
///   sysex7_end message.
template <sysex_function<sysex7_traits> Function> class sysex7_writer : public sysex_writer<sysex7_traits, Function> {
public:
  /// Constructs a writer whose messages are sent on UMP group \p group by calling \p function.
  /// \param group  The UMP group on which the messages are sent. Must be less than 16.
  /// \param function  The function object which is called with each message.
  constexpr sysex7_writer(std::uint8_t const group,
                          Function function) noexcept(std::is_nothrow_move_constructible_v<Function>)
      : sysex_writer<sysex7_traits, Function>{sysex7_traits{.group = group}, std::move(function)} {}
};

/// \brief A sysex_writer which sends System Exclusive 8 (8-Bit) messages.
///
/// The bytes are sent unchanged, so they must begin with a 16-bit Manufacturer ID: see sysex8_traits.
///
/// \tparam Function  A function object which is called with each sysex8_in_1, sysex8_start, sysex8_continue, and
///   sysex8_end message.
template <sysex_function<sysex8_traits> Function> class sysex8_writer : public sysex_writer<sysex8_traits, Function> {
public:
  /// Constructs a writer whose messages are sent on UMP group \p group with stream ID 0 by calling \p function.
  /// \param group  The UMP group on which the messages are sent. Must be less than 16.
  /// \param function  The function object which is called with each message.
  constexpr sysex8_writer(std::uint8_t const group,
                          Function function) noexcept(std::is_nothrow_move_constructible_v<Function>)
      : sysex8_writer{group, 0, std::move(function)} {}
  /// Constructs a writer whose messages are sent on UMP group \p group with stream ID \p stream_id by calling
  /// \p function.
  /// \param group  The UMP group on which the messages are sent. Must be less than 16.
  /// \param stream_id  The Stream ID of the messages.
  /// \param function  The function object which is called with each message.
  constexpr sysex8_writer(std::uint8_t const group, std::uint8_t const stream_id,
                          Function function) noexcept(std::is_nothrow_move_constructible_v<Function>)
      : sysex_writer<sysex8_traits, Function>{sysex8_traits{.group = group, .stream_id = stream_id},
                                              std::move(function)} {}
};

}  // end namespace midi2::ump

#endif  // MIDI2_UMP_SYSEX_WRITER_HPP
