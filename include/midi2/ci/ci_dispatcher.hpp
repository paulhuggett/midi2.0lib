//===-- CI Dispatcher ---------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

/// \file ci_dispatcher.hpp
/// \brief  The dispatcher for MIDI Capability Inquiry messages

#ifndef MIDI2_CI_DISPATCHER_HPP
#define MIDI2_CI_DISPATCHER_HPP

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <version>

#include "midi2/ci/ci_dispatcher_backend.hpp"
#include "midi2/ci/ci_types.hpp"
#include "midi2/dispatcher.hpp"

namespace midi2::ci {

/// \brief Satisfied by types which can be used to configure a ci_dispatcher.
///
/// The type must have a constant buffer_size member (the size of the buffer used to hold message bodies) which is at
/// least the size of a MIDI-CI message header, a context member (which is passed by reference to each of the message
/// handlers), and members named system, management, profile, property_exchange, and process_inquiry which satisfy the
/// corresponding dispatcher_backend concepts.
///
/// The context is passed to the handlers as an lvalue and with any const qualification that the configuration has. This
/// is why the concept uses decltype((v.context)): decltype(v.context) would be the type with which the member was
/// declared, so would accept a const configuration whose handlers take a reference to a non-const context.
///
/// The type may also have a property_exchange_stream member. See ci_dispatcher_stream_config.
template <typename T>
concept ci_dispatcher_config = requires(T v) {
  { v.buffer_size } -> std::convertible_to<std::size_t>;
  requires std::remove_cvref_t<T>::buffer_size >= sizeof(packed::header);
  { v.context };
  { v.system } -> dispatcher_backend::system<decltype((v.context))>;
  { v.management } -> dispatcher_backend::management<decltype((v.context))>;
  { v.profile } -> dispatcher_backend::profile<decltype((v.context))>;
  { v.property_exchange } -> dispatcher_backend::property_exchange<decltype((v.context))>;
  { v.process_inquiry } -> dispatcher_backend::process_inquiry<decltype((v.context))>;
};

/// \brief Satisfied by ci_dispatcher configuration types which receive Property Exchange messages in pieces.
///
/// In addition to the requirements of ci_dispatcher_config, the type must have a property_exchange_stream member which
/// satisfies dispatcher_backend::property_exchange_stream. The dispatcher passes the Get, Get Reply, Set, Set Reply,
/// Subscription, Subscription Reply, and Notify messages to this member instead of to the property_exchange member.
/// Their header and property data may then be larger than the buffer.
template <typename T>
concept ci_dispatcher_stream_config = ci_dispatcher_config<T> && requires(T v) {
  { v.property_exchange_stream } -> dispatcher_backend::property_exchange_stream<decltype((v.context))>;
};

/// \brief A configuration type for the ci_dispatcher which uses std::function<> for all of the available callbacks.
///
/// \tparam Context  The type of the context object. It is passed by reference to the callbacks to enable sharing of
///   context.
/// \tparam BufferSize  The size of the buffer used to hold the body of a message.
template <typename Context, std::size_t BufferSize> struct function_config {
  /// \brief Constructs the configuration.
  /// \param c  The context object which is passed by reference to each of the callbacks.
  constexpr explicit function_config(Context c = Context{}) : context(std::move(c)) {}
  /// \brief Constructs the configuration with a context object which is constructed in place.
  /// \tparam Args  The types of the arguments forwarded to the constructor of \p Context.
  /// \param args  Arguments forwarded to the constructor of \p Context.
  template <typename... Args>
    requires std::constructible_from<Context, Args...>
  constexpr explicit function_config(std::in_place_t, Args&&... args) : context(std::forward<Args>(args)...) {}

  [[no_unique_address]] Context context;                ///< The context object passed to the callbacks.
  static constexpr auto buffer_size = BufferSize;       ///< The size of the buffer used to hold the body of a message.
  dispatcher_backend::system_function<Context> system;  ///< Callbacks for system events.
  dispatcher_backend::management_function<Context> management;  ///< Callbacks for management messages.
  dispatcher_backend::profile_function<Context> profile;        ///< Callbacks for profile configuration messages.
  /// Callbacks for property exchange messages.
  dispatcher_backend::property_exchange_function<Context> property_exchange;
  /// Callbacks for process inquiry messages.
  dispatcher_backend::process_inquiry_function<Context> process_inquiry;
};

/// \brief A configuration type for the ci_dispatcher which uses std::function<> for all of the available callbacks and
/// receives Property Exchange messages in pieces.
///
/// \tparam Context  The type of the context object. It is passed by reference to the callbacks to enable sharing of
///   context.
/// \tparam BufferSize  The size of the buffer used to hold the body of a message.
template <typename Context, std::size_t BufferSize>
struct function_stream_config : function_config<Context, BufferSize> {
  using function_config<Context, BufferSize>::function_config;
  /// Callbacks for the pieces of Property Exchange messages.
  dispatcher_backend::property_exchange_stream_function<Context> property_exchange_stream;
};

/// \brief Satisfied by trivially copyable types with an alignment of 1, which can be safely accessed in a byte buffer.
template <typename T>
concept unaligned_copyable = alignof(T) == 1 && std::is_trivially_copyable_v<T>;

/// \brief Accepts the bytes of a MIDI-CI message, decodes the message, and calls the configured handler.
///
/// The bytes passed to dispatch() begin with the Universal System Exclusive ID (0x7E) that follows the System
/// Exclusive Start (0xF0) byte. Messages whose Destination MUID is neither the broadcast MUID nor accepted by the
/// system.check_muid() handler are ignored.
///
/// \note Once a message has been dispatched, any further bytes are discarded until reset() is called to prepare the
///   dispatcher for the next message.
///
/// Each byte must be a 7-bit System Exclusive data byte. If a byte with its most significant bit set is received, the
/// message is malformed: it is abandoned without a handler being called (except property_exchange_stream.abort() if a
/// streamed Property Exchange message is in progress) and the rest of its bytes are discarded until reset() is called.
///
/// If the configuration satisfies ci_dispatcher_stream_config, Property Exchange messages which carry header and
/// property data are passed to its property_exchange_stream member in pieces of at most config_type::buffer_size bytes.
/// Otherwise, each message must fit in the buffer.
///
/// \tparam Config  A type satisfying ci_dispatcher_config (or a std::reference_wrapper<> of one) which provides the
///   context value, the buffer size, and the message handlers.
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
class ci_dispatcher {
public:
  /// Type of input messages
  using input_type = std::byte;
  /// The configuration type.
  using config_type = std::remove_reference_t<std::unwrap_reference_t<Config>>;
  /// True if Property Exchange messages are passed to the configuration's property_exchange_stream member in pieces.
  static constexpr bool pe_stream = ci_dispatcher_stream_config<config_type>;

  /// \brief Constructs a dispatcher with a device ID and group of 0 and a default-constructed configuration.
  constexpr ci_dispatcher() noexcept : ci_dispatcher{b7{0U}, 0U, Config{}} {}

  /// \brief Constructs a dispatcher with a device ID and group of 0.
  /// \tparam OtherConfig  A type which is convertible to \p Config.
  /// \param config  The configuration which provides the context value and the message handlers.
  template <typename OtherConfig>
    requires(std::convertible_to<OtherConfig, Config> &&
             !std::is_same_v<std::remove_cvref_t<OtherConfig>, ci_dispatcher>)
  constexpr explicit ci_dispatcher(OtherConfig&& config) : config_{std::forward<OtherConfig>(config)} {
    header_.device_id = b7{0U};
    static_assert(midi2::dispatcher<Config, std::byte, decltype(*this)>);
  }

  /// \brief Constructs a dispatcher.
  /// \tparam OtherConfig  A type which is convertible to \p Config.
  /// \param device_id  The device ID which is recorded in the header passed to the message handlers.
  /// \param group  The UMP group which is passed to the system.check_muid() handler.
  /// \param config  The configuration which provides the context value and the message handlers.
  template <typename OtherConfig>
    requires(std::convertible_to<OtherConfig, Config>)
  constexpr explicit ci_dispatcher(b7 const device_id, std::uint8_t const group, OtherConfig&& config)
      : config_{std::forward<OtherConfig>(config)}, group_{group} {
    header_.device_id = device_id;
    static_assert(midi2::dispatcher<Config, std::byte, decltype(*this)>);
  }

  /// \brief Constructs a dispatcher with a device ID and group of 0 and a context object which is constructed in place.
  ///
  /// The arguments are passed to the configuration's std::in_place_t constructor which, for function_config and
  /// function_stream_config, forwards them to the constructor of the context object. The std::in_place tag
  /// distinguishes the arguments from those of the other constructors. For example:
  ///
  ///     ci_dispatcher<function_config<std::string, 128>> dispatcher{std::in_place, "name"};
  ///
  /// \tparam Args  The types of the arguments forwarded to the constructor of the context object.
  /// \param args  Arguments forwarded to the constructor of the context object.
  template <typename... Args>
    requires std::constructible_from<Config, std::in_place_t, Args...>
  constexpr explicit ci_dispatcher(std::in_place_t, Args&&... args)
      : ci_dispatcher(b7{0U}, std::uint8_t{0}, std::in_place, std::forward<Args>(args)...) {}

  /// \brief Constructs a dispatcher with a context object which is constructed in place.
  ///
  /// The arguments that follow std::in_place are passed to the configuration's std::in_place_t constructor which, for
  /// function_config and function_stream_config, forwards them to the constructor of the context object.
  ///
  /// \tparam Args  The types of the arguments forwarded to the constructor of the context object.
  /// \param device_id  The device ID which is recorded in the header passed to the message handlers.
  /// \param group  The UMP group which is passed to the system.check_muid() handler.
  /// \param args  Arguments forwarded to the constructor of the context object.
  template <typename... Args>
    requires std::constructible_from<Config, std::in_place_t, Args...>
  constexpr explicit ci_dispatcher(b7 const device_id, std::uint8_t const group, std::in_place_t, Args&&... args)
      : config_(std::in_place, std::forward<Args>(args)...), group_{group} {
    header_.device_id = device_id;
    static_assert(midi2::dispatcher<Config, std::byte, decltype(*this)>);
  }

  /// \brief Sets the UMP group which is passed to the system.check_muid() handler.
  /// \param group  The UMP group.
  constexpr void set_group(std::uint8_t const group) noexcept { group_ = group; }
  /// \brief Returns the UMP group which is passed to the system.check_muid() handler.
  /// \returns The UMP group.
  [[nodiscard]] constexpr std::uint8_t get_group() const noexcept { return group_; }
  /// \brief Sets the device ID which is recorded in the header passed to the message handlers.
  /// \param device_id  The device ID.
  constexpr void set_device_id(b7 const device_id) noexcept { header_.device_id = device_id; }
  /// \brief Returns the device ID which is recorded in the header passed to the message handlers.
  /// \returns The device ID.
  [[nodiscard]] constexpr b7 get_device_id() const noexcept { return header_.device_id; }

  /// \brief Prepares the dispatcher to receive a new message.
  ///
  /// Any partially received message is abandoned. If a streamed Property Exchange message is abandoned, the
  /// property_exchange_stream.abort() handler is called; no other handler is called. The group, device ID, and
  /// configuration are unchanged. Call this function at the start of each System Exclusive message (or after its end).
  constexpr void reset() noexcept(!pe_stream) {
    this->abandon_stream();
    count_ = header_size;
    type_ = static_cast<message>(0x00);
    consumer_ = &ci_dispatcher::header;
    pos_ = 0;
    auto const device_id = header_.device_id;
    header_ = {};
    header_.device_id = device_id;
  }

  /// \brief Processes a byte of a MIDI-CI message.
  ///
  /// When the byte completes a message, the corresponding handler is called. A byte with its most significant bit set
  /// abandons the message.
  ///
  /// \param s7  The byte.
  void dispatch(std::byte s7);

  /// \brief Returns the dispatcher's configuration.
  /// \returns A const reference to the dispatcher's configuration.
  [[nodiscard]] constexpr config_type const& config() const noexcept { return config_; }
  /// \brief Returns the dispatcher's configuration.
  /// \returns A reference to the dispatcher's configuration.
  [[nodiscard]] constexpr config_type& config() noexcept { return config_; }

private:
  static constexpr auto header_size = sizeof(ci::packed::header);

  [[no_unique_address]] Config config_;

  using consumer_fn = void (ci_dispatcher::*)();

  std::size_t count_ = header_size;
  message type_ = static_cast<message>(0x00);
  std::uint8_t group_ = 0;
  consumer_fn consumer_ = &ci_dispatcher::header;

  // Note that the struct keyword is necessary to avoid an error from gcc about a conflict with header().
  struct header header_;

  // TODO: replace buffer_/pos_ with inplace_vector<> at some point.
  std::array<std::byte, config_type::buffer_size> buffer_{};
  unsigned pos_ = 0;

  // The number of bytes of the header or property data of a streamed Property Exchange message which are yet to be
  // received.
  std::uint16_t stream_remaining_ = 0;
  // True between the calls to the property_exchange_stream start() and end() handlers.
  bool stream_active_ = false;

  void discard();
  void overflow();
  void abandon_message();

  constexpr void header();
  // "Management" messages
  void discovery();
  void discovery_reply();
  void endpoint();
  void endpoint_reply();
  void invalidate_muid();
  void ack();
  void nak();

  // Profile messages
  void profile_inquiry();
  void profile_inquiry_reply();
  void profile_added();
  void profile_removed();
  void profile_details();
  void profile_details_reply();
  void profile_on();
  void profile_off();
  void profile_enabled();
  void profile_disabled();
  void profile_specific_data();

  // Property Exchange messages
  void pe_capabilities();
  void pe_capabilities_reply();
  void property_exchange();

  // Streamed Property Exchange messages

  /// Converts a message type to the corresponding Property Exchange type.
  /// \param m  The type of a Property Exchange message which has header and property data.
  /// \returns The Property Exchange type.
  [[nodiscard]] static constexpr ci::property_exchange::property_exchange_type pe_type(message m) noexcept;
  /// Calls the property_exchange_stream.abort() handler if a streamed message is in progress.
  constexpr void abandon_stream();
  /// Prepares to receive the next piece of the header or property data of a streamed message.
  constexpr void stream_next_piece() noexcept;
  /// Consumes the Request ID and header length and calls the property_exchange_stream.start() handler.
  void pe_stream_start();
  /// Consumes a piece of the header data and passes it to the property_exchange_stream.header_data() handler.
  void pe_stream_header_data();
  /// Consumes the chunk fields and calls the property_exchange_stream.chunk() handler, followed by end() if there is no
  /// property data.
  void pe_stream_chunk();
  /// Consumes a piece of the property data and passes it to the property_exchange_stream.property_data() handler. The
  /// last piece is followed by a call to end().
  void pe_stream_property_data();

  // Process Inquiry messages
  void process_inquiry_capabilities();
  void process_inquiry_capabilities_reply();
  void process_inquiry_midi_message_report();
  void process_inquiry_midi_message_report_reply();
  void process_inquiry_midi_message_report_end();
};

/// \brief Deduces the dispatcher's configuration type from the constructor arguments.
/// \tparam Context  The configuration type.
template <typename Context> ci_dispatcher(b7, std::uint8_t, Context) -> ci_dispatcher<Context>;

template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
constexpr void ci_dispatcher<Config>::header() {
  struct message_dispatch_info {
    message type;
    std::uint8_t v1size;
    std::uint8_t v2size;
    consumer_fn consumer;
  };

  static constexpr std::array messages = {
      message_dispatch_info{message::profile_inquiry, 0, 0, &ci_dispatcher::profile_inquiry},
      message_dispatch_info{message::profile_inquiry_reply,
                            offsetof(ci::profile_configuration::packed::inquiry_reply_v1_pt1, ids),
                            offsetof(ci::profile_configuration::packed::inquiry_reply_v1_pt1, ids),
                            &ci_dispatcher::profile_inquiry_reply},
      message_dispatch_info{message::profile_set_on, sizeof(ci::profile_configuration::packed::on_v1),
                            sizeof(ci::profile_configuration::packed::on_v2), &ci_dispatcher::profile_on},
      message_dispatch_info{message::profile_set_off, sizeof(ci::profile_configuration::packed::off_v1),
                            sizeof(ci::profile_configuration::packed::off_v2), &ci_dispatcher::profile_off},
      message_dispatch_info{message::profile_enabled, sizeof(ci::profile_configuration::packed::enabled_v1),
                            sizeof(ci::profile_configuration::packed::enabled_v2), &ci_dispatcher::profile_enabled},
      message_dispatch_info{message::profile_disabled, sizeof(ci::profile_configuration::packed::disabled_v1),
                            sizeof(ci::profile_configuration::packed::disabled_v2), &ci_dispatcher::profile_disabled},
      message_dispatch_info{message::profile_added, sizeof(ci::profile_configuration::packed::added_v1),
                            sizeof(ci::profile_configuration::packed::added_v1), &ci_dispatcher::profile_added},
      message_dispatch_info{message::profile_removed, sizeof(ci::profile_configuration::packed::removed_v1),
                            sizeof(ci::profile_configuration::packed::removed_v1), &ci_dispatcher::profile_removed},
      message_dispatch_info{message::profile_details, sizeof(ci::profile_configuration::packed::details_v1),
                            sizeof(ci::profile_configuration::packed::details_v1), &ci_dispatcher::profile_details},
      message_dispatch_info{
          message::profile_details_reply, offsetof(ci::profile_configuration::packed::details_reply_v1, data),
          offsetof(ci::profile_configuration::packed::details_reply_v1, data), &ci_dispatcher::profile_details_reply},
      message_dispatch_info{
          message::profile_specific_data, offsetof(ci::profile_configuration::packed::specific_data_v1, data),
          offsetof(ci::profile_configuration::packed::specific_data_v1, data), &ci_dispatcher::profile_specific_data},

      message_dispatch_info{message::pe_capability, sizeof(ci::property_exchange::packed::capabilities_v1),
                            sizeof(ci::property_exchange::packed::capabilities_v2), &ci_dispatcher::pe_capabilities},
      message_dispatch_info{message::pe_capability_reply, sizeof(ci::property_exchange::packed::capabilities_reply_v1),
                            sizeof(ci::property_exchange::packed::capabilities_reply_v2),
                            &ci_dispatcher::pe_capabilities_reply},
      message_dispatch_info{message::pe_get, offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
                            offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
                            &ci_dispatcher::property_exchange},
      message_dispatch_info{
          message::pe_get_reply, offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
          offsetof(ci::property_exchange::packed::property_exchange_pt1, header), &ci_dispatcher::property_exchange},
      message_dispatch_info{message::pe_set, offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
                            offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
                            &ci_dispatcher::property_exchange},
      message_dispatch_info{
          message::pe_set_reply, offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
          offsetof(ci::property_exchange::packed::property_exchange_pt1, header), &ci_dispatcher::property_exchange},
      message_dispatch_info{message::pe_sub, offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
                            offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
                            &ci_dispatcher::property_exchange},
      message_dispatch_info{
          message::pe_sub_reply, offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
          offsetof(ci::property_exchange::packed::property_exchange_pt1, header), &ci_dispatcher::property_exchange},
      message_dispatch_info{message::pe_notify, offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
                            offsetof(ci::property_exchange::packed::property_exchange_pt1, header),
                            &ci_dispatcher::property_exchange},

      message_dispatch_info{message::pi_capability, 0, 0, &ci_dispatcher::process_inquiry_capabilities},
      message_dispatch_info{message::pi_capability_reply, 0, sizeof(ci::process_inquiry::packed::capabilities_reply_v2),
                            &ci_dispatcher::process_inquiry_capabilities_reply},
      message_dispatch_info{message::pi_mm_report, 0, sizeof(ci::process_inquiry::packed::midi_message_report_v2),
                            &ci_dispatcher::process_inquiry_midi_message_report},
      message_dispatch_info{message::pi_mm_report_reply, 0,
                            sizeof(ci::process_inquiry::packed::midi_message_report_reply_v2),
                            &ci_dispatcher::process_inquiry_midi_message_report_reply},
      message_dispatch_info{message::pi_mm_report_end, 0, 0, &ci_dispatcher::process_inquiry_midi_message_report_end},

      message_dispatch_info{message::discovery, sizeof(packed::discovery_v1), sizeof(packed::discovery_v2),
                            &ci_dispatcher::discovery},
      message_dispatch_info{message::discovery_reply, sizeof(packed::discovery_reply_v1),
                            sizeof(packed::discovery_reply_v2), &ci_dispatcher::discovery_reply},
      message_dispatch_info{message::endpoint, sizeof(packed::endpoint_v1), sizeof(packed::endpoint_v1),
                            &ci_dispatcher::endpoint},
      message_dispatch_info{message::endpoint_reply, offsetof(packed::endpoint_reply_v1, data),
                            offsetof(packed::endpoint_reply_v1, data), &ci_dispatcher::endpoint_reply},
      message_dispatch_info{message::ack, offsetof(packed::ack_v1, message), offsetof(packed::ack_v1, message),
                            &ci_dispatcher::ack},
      message_dispatch_info{message::invalidate_muid, sizeof(packed::invalidate_muid_v1),
                            sizeof(packed::invalidate_muid_v1), &ci_dispatcher::invalidate_muid},
      message_dispatch_info{message::nak, sizeof(packed::nak_v1), offsetof(packed::nak_v2, message),
                            &ci_dispatcher::nak},
  };
  auto const* const h = reinterpret_cast<packed::header const*>(buffer_.data());
  type_ = static_cast<message>(h->sub_id_2);
  header_.version = to_underlying(h->version);
  header_.remote_muid = details::from_le7(h->source_muid);
  header_.local_muid = details::from_le7(h->destination_muid);

  auto& c = this->config();
  auto const first = std::begin(messages);
  auto const last = std::end(messages);
  auto const pred = [](message_dispatch_info const& a, message_dispatch_info const& b) constexpr {
    return a.type < b.type;
  };
  assert(std::is_sorted(first, last, pred));
  if (auto const pos = std::lower_bound(first, last, message_dispatch_info{type_, 0, 0, nullptr}, pred);
      pos == last || pos->type != type_) {
    // An unknown message type.
    consumer_ = &ci_dispatcher::discard;
    count_ = 0;

    c.system.unknown_midici(c.context, header_);
  } else if (header_.local_muid != broadcast_muid && !c.system.check_muid(c.context, group_, header_.local_muid)) {
    // The message wasn't intended for us.
    consumer_ = &ci_dispatcher::discard;
    count_ = 0;
  } else {
    assert(pos->consumer != nullptr && "consumer must not be null");
    consumer_ = pos->consumer;
    count_ = header_.version == b7{1U} ? pos->v1size : pos->v2size;
    if (count_ == 0) {
      (this->*consumer_)();
    }
  }
  pos_ = 0;
}

// discovery
// ~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::discovery() {
  auto const handler = [this](unaligned_copyable auto const* const v) {
    assert(pos_ == sizeof(*v));
    auto& c = this->config();
    c.management.discovery(c.context, header_, discovery::make(*v));
  };
  if (header_.version == b7{1U}) {
    handler(reinterpret_cast<packed::discovery_v1 const*>(buffer_.data()));
  } else {
    handler(reinterpret_cast<packed::discovery_v2 const*>(buffer_.data()));
  }
  consumer_ = &ci_dispatcher::discard;
}

// discovery reply
// ~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::discovery_reply() {
  auto const handler = [this](unaligned_copyable auto const* const v) {
    assert(pos_ == sizeof(*v));
    auto& c = this->config();
    c.management.discovery_reply(c.context, header_, discovery_reply::make(*v));
  };
  if (header_.version == b7{1U}) {
    handler(reinterpret_cast<packed::discovery_reply_v1 const*>(buffer_.data()));
  } else {
    handler(reinterpret_cast<packed::discovery_reply_v2 const*>(buffer_.data()));
  }
  consumer_ = &ci_dispatcher::discard;
}

// invalidate muid
// ~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::invalidate_muid() {
  using type = packed::invalidate_muid_v1;
  auto& c = this->config();
  c.management.invalidate_muid(c.context, header_,
                               invalidate_muid::make(*reinterpret_cast<type const*>(buffer_.data())));
  consumer_ = &ci_dispatcher::discard;
}

// ack
// ~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::ack() {
  auto const* const ptr = reinterpret_cast<packed::ack_v1 const*>(buffer_.data());
  auto const message_length = details::from_le7(ptr->message_length).get();
  if (pos_ == offsetof(packed::ack_v1, message) && message_length > 0U) {
    // We've got the fixed-size part of the message. Now wait for the variable-length message buffer.
    count_ = message_length;
    return;
  }
  assert(pos_ == offsetof(packed::ack_v1, message) + message_length);
  auto& c = this->config();
  c.management.ack(c.context, header_, ack::make(*ptr));
  consumer_ = &ci_dispatcher::discard;
}

// nak
// ~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::nak() {
  using v1_type = packed::nak_v1;
  using v2_type = packed::nak_v2;

  auto const handler = [this](unaligned_copyable auto const& reply) {
    auto& c = this->config();
    c.management.nak(c.context, header_, nak::make(reply));
    consumer_ = &ci_dispatcher::discard;
  };
  if (header_.version == b7{1U}) {
    assert(pos_ == sizeof(v1_type));
    handler(*reinterpret_cast<v1_type const*>(buffer_.data()));
    return;
  }

  auto const* const v2ptr = reinterpret_cast<v2_type const*>(buffer_.data());
  auto const message_length = details::from_le7(v2ptr->message_length).get();
  if (pos_ == offsetof(ci::packed::nak_v2, message) && message_length > 0) {
    count_ = message_length;
    return;
  }
  assert(pos_ == offsetof(ci::packed::nak_v2, message) + message_length);
  handler(*v2ptr);
}

// endpoint
// ~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::endpoint() {
  using type = ci::packed::endpoint_v1;
  assert(pos_ == sizeof(type));
  auto& c = this->config();
  c.management.endpoint(c.context, header_, ci::endpoint::make(*reinterpret_cast<type const*>(buffer_.data())));
  consumer_ = &ci_dispatcher::discard;
}

// endpoint reply
// ~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::endpoint_reply() {
  using type = ci::packed::endpoint_reply_v1;
  auto const* const ptr = reinterpret_cast<type const*>(buffer_.data());
  auto const data_length = details::from_le7(ptr->data_length).get();
  if (pos_ == offsetof(type, data) && data_length > 0) {
    // We've got the basic structure. Now get the variable length data array.
    count_ = data_length;
    return;
  }
  assert(pos_ == offsetof(type, data) + data_length);
  auto& c = this->config();
  c.management.endpoint_reply(c.context, header_, ci::endpoint_reply::make(*ptr));
  consumer_ = &ci_dispatcher::discard;
}

// profile inquiry
// ~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_inquiry() {
  auto& c = this->config();
  c.profile.inquiry(c.context, header_);
  consumer_ = &ci_dispatcher::discard;
}

// profile inquiry reply
// ~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_inquiry_reply() {
  using pt1_type = ci::profile_configuration::packed::inquiry_reply_v1_pt1;
  using pt2_type = ci::profile_configuration::packed::inquiry_reply_v1_pt2;
  auto const* const pt1 = reinterpret_cast<pt1_type const*>(buffer_.data());
  auto const num_enabled = details::from_le7(pt1->num_enabled).get();
  auto const num_enabled_size = num_enabled * sizeof(pt1->ids[0]);
  if (pos_ == offsetof(pt1_type, ids)) {
    // Wait for the variable length "enabled" array (which may be empty) and the fixed size portion of part 2. The
    // number of disabled profiles follows the "enabled" array, so we must wait for it even if there are no enabled
    // profiles.
    count_ = num_enabled_size + offsetof(pt2_type, ids);
    return;
  }

  auto const* const pt2 =
      reinterpret_cast<pt2_type const*>(buffer_.data() + offsetof(pt1_type, ids) + num_enabled_size);
  if (auto const num_disabled = details::from_le7(pt2->num_disabled).get();
      num_disabled > 0 && pos_ == offsetof(pt1_type, ids) + num_enabled_size + offsetof(pt2_type, ids)) {
    // Get the variable length "disabled" array.
    count_ = num_disabled * sizeof(pt2->ids[0]);
    return;
  }
  auto& c = this->config();
  c.profile.inquiry_reply(c.context, header_, ci::profile_configuration::inquiry_reply::make(*pt1, *pt2));
  consumer_ = &ci_dispatcher::discard;
}

// profile added
// ~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_added() {
  using type = ci::profile_configuration::packed::added_v1;
  assert(pos_ == sizeof(type));
  auto& c = this->config();
  c.profile.added(c.context, header_,
                  ci::profile_configuration::added::make(*reinterpret_cast<type const*>(buffer_.data())));
  consumer_ = &ci_dispatcher::discard;
}

// profile removed
// ~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_removed() {
  using type = ci::profile_configuration::packed::removed_v1;
  assert(pos_ == sizeof(type));
  auto& c = this->config();
  c.profile.removed(c.context, header_,
                    ci::profile_configuration::removed::make(*reinterpret_cast<type const*>(buffer_.data())));
  consumer_ = &ci_dispatcher::discard;
}

// profile details inquiry
// ~~~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_details() {
  using type = ci::profile_configuration::packed::details_v1;
  assert(pos_ == sizeof(type));
  auto& c = this->config();
  c.profile.details(c.context, header_,
                    ci::profile_configuration::details::make(*reinterpret_cast<type const*>(buffer_.data())));
  consumer_ = &ci_dispatcher::discard;
}

// profile details reply
// ~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_details_reply() {
  using type = ci::profile_configuration::packed::details_reply_v1;
  auto const* const reply = reinterpret_cast<type const*>(buffer_.data());
  if (auto const data_length = details::from_le7(reply->data_length).get();
      pos_ == offsetof(type, data) && data_length > 0) {
    count_ = data_length * sizeof(type::data[0]);
    return;
  }
  auto& c = this->config();
  c.profile.details_reply(c.context, header_, ci::profile_configuration::details_reply::make(*reply));
  consumer_ = &ci_dispatcher::discard;
}

// profile on
// ~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_on() {
  auto const handler = [this](unaligned_copyable auto const* const v) {
    assert(pos_ == sizeof(*v));
    auto& c = this->config();
    c.profile.on(c.context, header_, ci::profile_configuration::on::make(*v));
  };
  if (header_.version == b7{1U}) {
    handler(reinterpret_cast<ci::profile_configuration::packed::on_v1 const*>(buffer_.data()));
  } else {
    handler(reinterpret_cast<ci::profile_configuration::packed::on_v2 const*>(buffer_.data()));
  }
  consumer_ = &ci_dispatcher::discard;
}

// profile off
// ~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_off() {
  auto const handler = [this](unaligned_copyable auto const* const v) {
    assert(pos_ == sizeof(*v));
    auto& c = this->config();
    c.profile.off(c.context, header_, ci::profile_configuration::off::make(*v));
  };
  if (header_.version == b7{1U}) {
    handler(reinterpret_cast<ci::profile_configuration::packed::off_v1 const*>(buffer_.data()));
  } else {
    handler(reinterpret_cast<ci::profile_configuration::packed::off_v2 const*>(buffer_.data()));
  }
  consumer_ = &ci_dispatcher::discard;
}

// profile enabled
// ~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_enabled() {
  auto const handler = [this](unaligned_copyable auto const* const v) {
    assert(pos_ == sizeof(*v));
    auto& c = this->config();
    c.profile.enabled(c.context, header_, ci::profile_configuration::enabled::make(*v));
  };
  if (header_.version == b7{1U}) {
    handler(reinterpret_cast<ci::profile_configuration::packed::enabled_v1 const*>(buffer_.data()));
  } else {
    handler(reinterpret_cast<ci::profile_configuration::packed::enabled_v2 const*>(buffer_.data()));
  }
  consumer_ = &ci_dispatcher::discard;
}

// profile disabled
// ~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_disabled() {
  auto const handler = [this](unaligned_copyable auto const* const v) {
    assert(pos_ == sizeof(*v));
    auto& c = this->config();
    c.profile.disabled(c.context, header_, ci::profile_configuration::disabled::make(*v));
  };
  if (header_.version == b7{1U}) {
    handler(reinterpret_cast<ci::profile_configuration::packed::disabled_v1 const*>(buffer_.data()));
  } else {
    handler(reinterpret_cast<ci::profile_configuration::packed::disabled_v2 const*>(buffer_.data()));
  }
  consumer_ = &ci_dispatcher::discard;
}

// profile specific data
// ~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::profile_specific_data() {
  using type = ci::profile_configuration::packed::specific_data_v1;
  auto const* const reply = reinterpret_cast<type const*>(buffer_.data());
  if (auto const data_length = details::from_le7(reply->data_length).get();
      pos_ == offsetof(type, data) && data_length > 0) {
    count_ = data_length * sizeof(type::data[0]);
    return;
  }
  auto& c = this->config();
  c.profile.specific_data(c.context, header_, ci::profile_configuration::specific_data::make(*reply));
  consumer_ = &ci_dispatcher::discard;
}

// pe capabilities
// ~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::pe_capabilities() {
  auto const handler = [this](unaligned_copyable auto const* const v) {
    assert(pos_ == sizeof(*v));
    auto& c = this->config();
    c.property_exchange.capabilities(c.context, header_, ci::property_exchange::capabilities::make(*v));
  };
  if (header_.version == b7{1U}) {
    handler(reinterpret_cast<ci::property_exchange::packed::capabilities_v1 const*>(buffer_.data()));
  } else {
    handler(reinterpret_cast<ci::property_exchange::packed::capabilities_v2 const*>(buffer_.data()));
  }
  consumer_ = &ci_dispatcher::discard;
}

// pe capabilities reply
// ~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::pe_capabilities_reply() {
  auto const handler = [this](unaligned_copyable auto const* const v) {
    assert(pos_ == sizeof(*v));
    auto& c = this->config();
    c.property_exchange.capabilities_reply(c.context, header_, ci::property_exchange::capabilities_reply::make(*v));
  };
  if (header_.version == b7{1U}) {
    handler(reinterpret_cast<ci::property_exchange::packed::capabilities_reply_v1 const*>(buffer_.data()));
  } else {
    handler(reinterpret_cast<ci::property_exchange::packed::capabilities_reply_v2 const*>(buffer_.data()));
  }
  consumer_ = &ci_dispatcher::discard;
}

// property exchange
// ~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::property_exchange() {
  if constexpr (pe_stream) {
    this->pe_stream_start();
  } else {
    using ci::property_exchange::packed::property_exchange_pt1;
    using ci::property_exchange::packed::property_exchange_pt2;
    auto size = offsetof(property_exchange_pt1, header);
    auto const* const pt1 = reinterpret_cast<property_exchange_pt1 const*>(buffer_.data());
    auto const header_length = details::from_le7(pt1->header_length).get();
    if (pos_ == size && header_length > 0) {
      count_ = header_length * sizeof(pt1->header[0]);
      return;
    }
    size += header_length;
    constexpr auto pt2_size = offsetof(property_exchange_pt2, data);
    if (pos_ == size) {
      count_ = pt2_size;
      return;
    }

    auto const* const pt2 = reinterpret_cast<property_exchange_pt2 const*>(buffer_.data() + size);
    size += pt2_size;
    auto const data_length = details::from_le7(pt2->data_length).get();
    if (pos_ == size && data_length > 0) {
      count_ = data_length * sizeof(pt2->data[0]);
      return;
    }

    using chunk_info = ci::property_exchange::chunk_info;

    auto const chunk = chunk_info{.number_of_chunks = details::from_le7(pt2->number_of_chunks),
                                  .chunk_number = details::from_le7(pt2->chunk_number)};
    auto const request = b7{to_underlying(pt1->request_id)};
    auto const header = std::span{&pt1->header[0], header_length};
    auto const data = std::span{&pt2->data[0], data_length};

    auto& c = this->config();
    using enum message;
    using ci::property_exchange::get;
    using ci::property_exchange::get_reply;
    using ci::property_exchange::notify;
    using ci::property_exchange::set;
    using ci::property_exchange::set_reply;
    using ci::property_exchange::subscription;
    using ci::property_exchange::subscription_reply;

    auto& pe = c.property_exchange;
    switch (type_) {
    case pe_get: pe.get(c.context, header_, get::make(chunk, request, header)); break;
    case pe_get_reply: pe.get_reply(c.context, header_, get_reply::make(chunk, request, header, data)); break;
    case pe_set: pe.set(c.context, header_, set::make(chunk, request, header, data)); break;
    case pe_set_reply: pe.set_reply(c.context, header_, set_reply::make(chunk, request, header, data)); break;
    case pe_sub: pe.subscription(c.context, header_, subscription::make(chunk, request, header, data)); break;
    case pe_sub_reply:
      pe.subscription_reply(c.context, header_, subscription_reply::make(chunk, request, header, data));
      break;
    case pe_notify: pe.notify(c.context, header_, notify::make(chunk, request, header, data)); break;
    default: // LCOV_EXCL_LINE:
      assert(false);// LCOV_EXCL_LINE:
      break;// LCOV_EXCL_LINE:
    }
    consumer_ = &ci_dispatcher::discard;
  }
}

// pe type
// ~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
constexpr ci::property_exchange::property_exchange_type ci_dispatcher<Config>::pe_type(message const m) noexcept {
  using enum ci::property_exchange::property_exchange_type;
  switch (m) {
  case message::pe_get: return get;
  case message::pe_get_reply: return get_reply;
  case message::pe_set: return set;
  case message::pe_set_reply: return set_reply;
  case message::pe_sub: return subscription;
  case message::pe_sub_reply: return subscription_reply;
  case message::pe_notify: return notify;
  default:// LCOV_EXCL_LINE:
    assert(false && "not a property exchange message with header and property data");// LCOV_EXCL_LINE:
    return get; // LCOV_EXCL_LINE:
  }
}

// abandon stream
// ~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
constexpr void ci_dispatcher<Config>::abandon_stream() {
  if constexpr (pe_stream) {
    if (stream_active_) {
      stream_active_ = false;
      auto& c = this->config();
      c.property_exchange_stream.abort(c.context, header_);
    }
  }
}

// stream next piece
// ~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
constexpr void ci_dispatcher<Config>::stream_next_piece() noexcept {
  assert(stream_remaining_ > 0);
  pos_ = 0;
  count_ = std::min(std::size_t{stream_remaining_}, buffer_.size());
}

// pe stream start
// ~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::pe_stream_start() {
  using ci::property_exchange::packed::property_exchange_pt1;
  using ci::property_exchange::packed::property_exchange_pt2;
  static_assert(offsetof(property_exchange_pt2, data) <= sizeof(packed::header),
                "ci_dispatcher_config guarantees room for the fixed fields of a property exchange message");
  assert(pos_ == offsetof(property_exchange_pt1, header));

  auto const* const pt1 = reinterpret_cast<property_exchange_pt1 const*>(buffer_.data());
  auto const start = ci::property_exchange::stream_start{.type = pe_type(type_),
                                                         .request = b7{to_underlying(pt1->request_id)},
                                                         .header_length = details::from_le7(pt1->header_length)};
  stream_active_ = true;
  stream_remaining_ = start.header_length.get();
  if (stream_remaining_ > 0) {
    consumer_ = &ci_dispatcher::pe_stream_header_data;
    this->stream_next_piece();
  } else {
    consumer_ = &ci_dispatcher::pe_stream_chunk;
    pos_ = 0;
    count_ = offsetof(property_exchange_pt2, data);
  }
  auto& c = this->config();
  c.property_exchange_stream.start(c.context, header_, start);
}

// pe stream header data
// ~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::pe_stream_header_data() {
  using ci::property_exchange::packed::property_exchange_pt2;
  assert(pos_ > 0 && pos_ <= stream_remaining_);
#if defined(__cpp_lib_start_lifetime_as) && __cpp_lib_start_lifetime_as >= 202207L
  auto const piece = std::span{std::start_lifetime_as<char const>(buffer_.data()), pos_};
#else
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  auto const piece = std::span{reinterpret_cast<char const*>(buffer_.data()), pos_};
#endif
  stream_remaining_ = static_cast<std::uint16_t>(stream_remaining_ - pos_);
  if (stream_remaining_ > 0) {
    this->stream_next_piece();
  } else {
    consumer_ = &ci_dispatcher::pe_stream_chunk;
    pos_ = 0;
    count_ = offsetof(property_exchange_pt2, data);
  }
  auto& c = this->config();
  c.property_exchange_stream.header_data(c.context, header_, piece);
}

// pe stream chunk
// ~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::pe_stream_chunk() {
  using ci::property_exchange::packed::property_exchange_pt2;
  assert(pos_ == offsetof(property_exchange_pt2, data));

#if defined(__cpp_lib_start_lifetime_as) && __cpp_lib_start_lifetime_as >= 202207L
  auto const* const pt2 = std::start_lifetime_as<property_exchange_pt2 const>(buffer_.data());
#else
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  auto const* const pt2 = reinterpret_cast<property_exchange_pt2 const*>(buffer_.data());
#endif
  auto const chunk =
      ci::property_exchange::stream_chunk{.chunk = {.number_of_chunks = details::from_le7(pt2->number_of_chunks),
                                                    .chunk_number = details::from_le7(pt2->chunk_number)},
                                          .data_length = details::from_le7(pt2->data_length)};
  stream_remaining_ = chunk.data_length.get();
  auto& c = this->config();
  if (stream_remaining_ > 0) {
    consumer_ = &ci_dispatcher::pe_stream_property_data;
    this->stream_next_piece();
    c.property_exchange_stream.chunk(c.context, header_, chunk);
    return;
  }
  stream_active_ = false;
  consumer_ = &ci_dispatcher::discard;
  c.property_exchange_stream.chunk(c.context, header_, chunk);
  c.property_exchange_stream.end(c.context, header_);
}

// pe stream property data
// ~~~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::pe_stream_property_data() {
  assert(pos_ > 0 && pos_ <= stream_remaining_);
  auto const piece = std::span<std::byte const>{buffer_.data(), pos_};
  stream_remaining_ = static_cast<std::uint16_t>(stream_remaining_ - pos_);
  auto& c = this->config();
  if (stream_remaining_ > 0) {
    this->stream_next_piece();
    c.property_exchange_stream.property_data(c.context, header_, piece);
    return;
  }
  stream_active_ = false;
  consumer_ = &ci_dispatcher::discard;
  c.property_exchange_stream.property_data(c.context, header_, piece);
  c.property_exchange_stream.end(c.context, header_);
}

// process inquiry capabilities
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::process_inquiry_capabilities() {
  if (header_.version > b7{1U}) {
    auto& c = this->config();
    c.process_inquiry.capabilities(c.context, header_);
  }
  consumer_ = &ci_dispatcher::discard;
}

// process inquiry capabilities reply
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::process_inquiry_capabilities_reply() {
  using reply = ci::process_inquiry::capabilities_reply;
  using reply_v2 = ci::process_inquiry::packed::capabilities_reply_v2;

  if (header_.version > b7{1U}) {
    auto& c = this->config();
    c.process_inquiry.capabilities_reply(c.context, header_,
                                         reply::make(*reinterpret_cast<reply_v2 const*>(buffer_.data())));
  }
  consumer_ = &ci_dispatcher::discard;
}

// process inquiry midi message report
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::process_inquiry_midi_message_report() {
  using report = ci::process_inquiry::midi_message_report;
  using report_v2 = ci::process_inquiry::packed::midi_message_report_v2;

  if (header_.version > b7{1U}) {
    auto& c = this->config();
    c.process_inquiry.midi_message_report(c.context, header_,
                                          report::make(*reinterpret_cast<report_v2 const*>(buffer_.data())));
  }
  consumer_ = &ci_dispatcher::discard;
}

// process inquiry midi message report reply
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::process_inquiry_midi_message_report_reply() {
  using reply = ci::process_inquiry::midi_message_report_reply;
  using reply_v2 = ci::process_inquiry::packed::midi_message_report_reply_v2;

  if (header_.version > b7{1U}) {
    auto& c = this->config();
    c.process_inquiry.midi_message_report_reply(c.context, header_,
                                                reply::make(*reinterpret_cast<reply_v2 const*>(buffer_.data())));
  }
  consumer_ = &ci_dispatcher::discard;
}

// process inquiry midi message report end
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::process_inquiry_midi_message_report_end() {
  if (header_.version > b7{1U}) {
    auto& c = this->config();
    c.process_inquiry.midi_message_report_end(c.context, header_);
  }
  consumer_ = &ci_dispatcher::discard;
}

// discard
// ~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::discard() {
  pos_ = 0;
  count_ = buffer_.size();
}

// overflow
// ~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::overflow() {
  this->abandon_stream();
  auto& c = this->config();
  c.system.buffer_overflow(c.context);
  this->abandon_message();
}

// abandon message
// ~~~~~~~~~~~~~~~
/// Abandons the message being received: any streamed Property Exchange message is aborted and the remaining bytes are
/// discarded until reset() is called.
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::abandon_message() {
  this->abandon_stream();
  count_ = 0;
  pos_ = 0;
  consumer_ = &ci_dispatcher::discard;
}

// dispatch
// ~~~~~~~~
template <typename Config>
  requires ci_dispatcher_config<std::unwrap_reference_t<Config>>
void ci_dispatcher<Config>::dispatch(std::byte const s7) {
  // Every byte of a MIDI-CI message is a 7-bit System Exclusive data byte. A byte with its most significant bit set
  // can't be part of a well-formed message, so the message is abandoned without calling a handler.
  if ((s7 & std::byte{0x80}) != std::byte{0}) {
    this->abandon_message();
    return;
  }
  if (count_ > 0) {
    if (pos_ >= buffer_.size()) {
      this->overflow();
      return;
    }
    buffer_[pos_] = s7;
    ++pos_;
    --count_;
  }
  if (count_ == 0) {
    (this->*consumer_)();
  }
}

/// \brief Creates a ci_dispatcher which uses std::function<> for all of the message handlers.
///
/// \tparam Context  The type of the context object.
/// \tparam BufferSize  The size of the buffer used to hold the body of a message.
/// \param device_id  The device ID which is recorded in the header passed to the message handlers.
/// \param group  The UMP group which is passed to the system.check_muid() handler.
/// \param context  The context object which is stored by the dispatcher's configuration and passed by reference to each
///   of the handlers.
/// \returns The new dispatcher.
template <typename Context, std::size_t BufferSize>
ci_dispatcher<function_config<Context, BufferSize>> make_function_dispatcher(b7 const device_id,
                                                                             std::uint8_t const group,
                                                                             Context&& context = Context{}) {
  using config = function_config<Context, BufferSize>;
  return ci_dispatcher{device_id, group, config{std::forward<Context>(context)}};
}

/// \brief Creates a ci_dispatcher which uses std::function<> for all of the message handlers, with a device ID and
/// group of 0 and a default-constructed context.
///
/// \tparam Context  The type of the context object.
/// \tparam BufferSize  The size of the buffer used to hold the body of a message.
/// \returns The new dispatcher.
template <typename Context, std::size_t BufferSize>
ci_dispatcher<function_config<Context, BufferSize>> make_function_dispatcher() {
  using config = function_config<Context, BufferSize>;
  return ci_dispatcher<config>{};
}

}  // end namespace midi2::ci

#endif  // MIDI2_CI_DISPATCHER_HPP
