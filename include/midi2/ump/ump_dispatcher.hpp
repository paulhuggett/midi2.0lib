//===-- UMP Dispatcher --------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

/// \file ump_dispatcher.hpp
/// \brief Defines the UMP dispatcher

#ifndef MIDI2_UMP_DISPATCHER_HPP
#define MIDI2_UMP_DISPATCHER_HPP

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstdint>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>

#include "midi2/dispatcher.hpp"
#include "midi2/ump/ump_dispatcher_backend.hpp"
#include "midi2/ump/ump_types.hpp"
#include "midi2/utils.hpp"

namespace midi2::ump {

// See M2-104-UM (UMP Format & MIDI 2.0 Protocol v.1.1.2 2023-10-27)
//    Table 4 Message Type (MT) Allocation

/// \brief Returns the number of 32-bit words in a UMP message of the given message type.
/// \param mt  The message type.
/// \returns The number of 32-bit words in a message of type \p mt.
[[nodiscard]] constexpr unsigned ump_message_size(message_type const mt) noexcept {
  using enum message_type;
  switch (mt) {
  case utility: return message_size<utility>();
  case system: return message_size<system>();
  case m1cvm: return message_size<m1cvm>();
  case data64: return message_size<data64>();
  case m2cvm: return message_size<m2cvm>();
  case data128: return message_size<data128>();
  case reserved32_06: return message_size<reserved32_06>();
  case reserved32_07: return message_size<reserved32_07>();
  case reserved64_08: return message_size<reserved64_08>();
  case reserved64_09: return message_size<reserved64_09>();
  case reserved64_0a: return message_size<reserved64_0a>();
  case reserved96_0b: return message_size<reserved96_0b>();
  case reserved96_0c: return message_size<reserved96_0c>();
  case flex_data: return message_size<flex_data>();
  case reserved128_0e: return message_size<reserved128_0e>();
  case stream: return message_size<stream>();
  default: return 0U;
  }
}

/// \brief Satisfied by types which can be used to configure a ump_dispatcher.
///
/// The type must have a member named context (which is passed by reference to each of the message handlers) and members
/// named utility, system, m1cvm, data64, m2cvm, data128, stream, and flex which satisfy the corresponding
/// dispatcher_backend concepts.
///
/// The context is passed to the handlers as an lvalue and with any const qualification that the configuration has. This
/// is why the concept uses decltype((v.context)): decltype(v.context) would be the type with which the member was
/// declared, so would accept a const configuration whose handlers take a reference to a non-const context.
template <typename T>
concept ump_dispatcher_config = requires(T v) {
  { v.context };
  { v.utility } -> dispatcher_backend::utility<decltype((v.context))>;
  { v.system } -> dispatcher_backend::system<decltype((v.context))>;
  { v.m1cvm } -> dispatcher_backend::m1cvm<decltype((v.context))>;
  { v.data64 } -> dispatcher_backend::data64<decltype((v.context))>;
  { v.m2cvm } -> dispatcher_backend::m2cvm<decltype((v.context))>;
  { v.data128 } -> dispatcher_backend::data128<decltype((v.context))>;
  { v.stream } -> dispatcher_backend::stream<decltype((v.context))>;
  { v.flex } -> dispatcher_backend::flex_data<decltype((v.context))>;
};

/// A configuration type for the ump_dispatcher which uses std::function<> for all the available callbacks.
/// \note This is probably the simplest possible configuration type to use, but may not always be the most time and
///   space efficient. Use judiciously!
///
/// \tparam Context  The type of the context object. It is passed by reference to the callbacks to enable sharing
///   of context.
template <typename Context> struct function_config {
  /// \brief Constructs the configuration.
  /// \param c  The context object which is passed by reference to each of the callbacks.
  explicit function_config(Context c) : context{std::move(c)} {}
  /// \brief Constructs the configuration with a context object which is constructed in place.
  /// \tparam Args  The types of the arguments forwarded to the constructor of \p Context.
  /// \param args  Arguments forwarded to the constructor of \p Context.
  template <typename... Args>
    requires std::constructible_from<Context, Args...>
  constexpr explicit function_config(std::in_place_t, Args&&... args) : context(std::forward<Args>(args)...) {}

  [[no_unique_address]] Context context;                  ///< The context object passed to the callbacks.
  dispatcher_backend::utility_function<Context> utility;  ///< Callbacks for utility messages.
  dispatcher_backend::system_function<Context> system;    ///< Callbacks for system messages.
  dispatcher_backend::m1cvm_function<Context> m1cvm;      ///< Callbacks for MIDI 1.0 channel voice messages.
  dispatcher_backend::data64_function<Context> data64;    ///< Callbacks for data 64-bit (SysEx7) messages.
  dispatcher_backend::m2cvm_function<Context> m2cvm;      ///< Callbacks for MIDI 2.0 channel voice messages.
  dispatcher_backend::data128_function<Context> data128;  ///< Callbacks for data 128-bit messages.
  dispatcher_backend::stream_function<Context> stream;    ///< Callbacks for UMP stream messages.
  dispatcher_backend::flex_data_function<Context> flex;   ///< Callbacks for flex data messages.
};

/// \brief Accepts a sequence of 32-bit UMP words, assembles them into complete messages, and calls the configured
/// handler for each message.
///
/// Messages whose message type or status is reserved or not recognized are passed to the utility.unknown() handler,
/// as are messages whose words fail ump::check() because a field holds a value that is not permitted for that message.
///
/// \tparam Config  A type satisfying ump_dispatcher_config (or a std::reference_wrapper<> of one) which provides the
///   context value and the message handlers.
template <typename Config>
  requires ump_dispatcher_config<std::unwrap_reference_t<Config>>
class ump_dispatcher {
public:
  /// Type of input messages
  using input_type = std::uint32_t;
  /// The configuration type.
  using config_type = std::remove_reference_t<std::unwrap_reference_t<Config>>;

  /// \brief Constructs a dispatcher.
  /// \tparam OtherConfig  A type which is convertible to \p Config.
  /// \param config  The configuration which provides the context value and the message handlers.
  template <typename OtherConfig>
    requires(std::convertible_to<OtherConfig, Config> &&
             !std::is_same_v<std::remove_cvref_t<OtherConfig>, ump_dispatcher>)
  constexpr explicit ump_dispatcher(OtherConfig&& config) : config_{std::forward<OtherConfig>(config)} {
    static_assert(midi2::dispatcher<Config, std::uint32_t, decltype(*this)>);
  }

  /// \brief Constructs a dispatcher with a context object which is constructed in place.
  ///
  /// The arguments that follow std::in_place are passed to the configuration's std::in_place_t constructor which, for
  /// function_config, forwards them to the constructor of the context object. The std::in_place tag distinguishes the
  /// arguments from a configuration. For example:
  ///
  ///     ump_dispatcher<function_config<std::string>> dispatcher{std::in_place, "name"};
  ///
  /// \tparam Args  The types of the arguments forwarded to the constructor of the context object.
  /// \param args  Arguments forwarded to the constructor of the context object.
  template <typename... Args>
    requires std::constructible_from<Config, std::in_place_t, Args...>
  constexpr explicit ump_dispatcher(std::in_place_t, Args&&... args)
      : config_(std::in_place, std::forward<Args>(args)...) {
    static_assert(midi2::dispatcher<Config, std::uint32_t, decltype(*this)>);
  }

  /// \brief Discards any partially assembled message.
  constexpr void reset() noexcept {
    // Note that this member function has to be defined in the class declaration to avoid a spurious GCC
    // warning that the function is defined but not used. See <https://gcc.gnu.org/bugzilla/show_bug.cgi?id=79001>
    pos_ = 0;
    std::ranges::fill(message_, std::uint8_t{0});
  }
  /// \brief Processes a 32-bit UMP word.
  ///
  /// When the word completes a message, the corresponding handler is called.
  ///
  /// \param ump  The UMP word.
  void dispatch(std::uint32_t const ump) {
    // Note that this member function has to be defined in the class declaration to avoid a spurious GCC
    // warning that the function is defined but not used. See <https://gcc.gnu.org/bugzilla/show_bug.cgi?id=79001>
    assert(pos_ < message_.size());
    message_[pos_] = ump;
    ++pos_;
    if (auto const mt = static_cast<message_type>((message_[0] >> 28) & 0xF); pos_ >= ump_message_size(mt)) {
      using enum message_type;
      switch (mt) {
      case utility: this->utility_message(); break;
      case system: this->system_message(); break;
      case m1cvm: this->m1cvm_message(); break;
      case m2cvm: this->m2cvm_message(); break;
      case flex_data: this->flex_data_message(); break;
      case stream: this->stream_message(); break;
      case data64: this->data64_message(); break;
      case data128: this->data128_message(); break;

      case reserved32_06:
      case reserved32_07:
      case reserved64_08:
      case reserved64_09:
      case reserved64_0a:
      case reserved96_0b:
      case reserved96_0c:
      case reserved128_0e: this->unknown(); break;
      default:
        assert(false);
        unreachable();
        break;
      }
      pos_ = 0;
    }
  }

  /// \brief Returns the dispatcher's configuration.
  /// \returns A reference to the dispatcher's configuration.
  [[nodiscard]] constexpr config_type& config() noexcept { return config_; }
  /// \brief Returns the dispatcher's configuration.
  /// \returns A const reference to the dispatcher's configuration.
  [[nodiscard]] constexpr config_type const& config() const noexcept { return config_; }

private:
  void utility_message();
  void system_message();
  void m1cvm_message();
  void data64_message();
  void m2cvm_message();
  void stream_message();
  void data128_message();
  void flex_data_message();

  /// Constructs a message of type \p Message from the words of \p span and passes it to \p handler if every word
  /// passes its check() function. Otherwise, the words are passed to the utility.unknown() handler. The words come
  /// from outside, so they must be checked before the message is constructed: they may hold values that are not
  /// permitted for the message, such as a reserved Address in a Flex Data message.
  ///
  /// \tparam Message  The type of the message.
  /// \tparam Handler  A function which can be called with a `Message const&`.
  /// \param span  The words of the message.
  /// \param handler  The function to be called with the message.
  template <ump_message Message, std::invocable<Message const&> Handler>
  void call_if_valid(std::span<std::uint32_t, std::tuple_size_v<Message>> const span, Handler const& handler) {
    if (ump::check<Message>(span)) {
      handler(Message{span});
    } else {
      auto& c = this->config();
      c.utility.unknown(c.context, span);
    }
  }
  void unknown() {
    auto& c = this->config();
    c.utility.unknown(c.context, std::span{message_.data(), pos_});
  }
  // TODO: replace message_/pos_ with inplace_vector<> eventually.
  std::array<std::uint32_t, 4> message_{};
  std::uint8_t pos_ = 0;

  [[no_unique_address]] Config config_;
};

/// \brief Deduces the dispatcher's configuration type from the constructor argument.
/// \tparam T  The configuration type.
template <typename T> ump_dispatcher(T) -> ump_dispatcher<T>;

#define MIDI2_CALL_IF_VALID(type, fn) this->call_if_valid<type>(span, [&c](type const& m) { (fn)(c.context, m); })

// utility message
// ~~~~~~~~~~~~~~~
// 32 bit utility messages
template <typename Config>
  requires ump_dispatcher_config<std::unwrap_reference_t<Config>>
void ump_dispatcher<Config>::utility_message() {
  constexpr auto size = ump_message_size(message_type::utility);
  auto const span = std::span<std::uint32_t, size>{message_.data(), size};
  assert(pos_ == size);

  auto& c = this->config();
  using enum mt::utility;
  switch (static_cast<mt::utility>((message_[0] >> 20) & 0x0F)) {
  // 7.2.1 NOOP
  case noop: c.utility.noop(c.context); break;
  // 7.2.2.1 JR Clock
  case jr_clock: MIDI2_CALL_IF_VALID(utility::jr_clock, c.utility.jr_clock); break;
  // 7.2.2.2 JR Timestamp
  case jr_ts: MIDI2_CALL_IF_VALID(utility::jr_timestamp, c.utility.jr_timestamp); break;
  // 7.2.3.1 Delta Clockstamp Ticks Per Quarter Note (DCTPQ)
  case delta_clock_tick: MIDI2_CALL_IF_VALID(utility::delta_clockstamp_tpqn, c.utility.delta_clockstamp_tpqn); break;
  // 7.2.3.2 Delta Clockstamp (DC): Ticks Since Last Event
  case delta_clock_since: MIDI2_CALL_IF_VALID(utility::delta_clockstamp, c.utility.delta_clockstamp); break;
  default: c.utility.unknown(c.context, span); break;
  }
}

// system message
// ~~~~~~~~~~~~~~
// 32-bit System Common and Real Time
template <typename Config>
  requires ump_dispatcher_config<std::unwrap_reference_t<Config>>
void ump_dispatcher<Config>::system_message() {
  constexpr auto size = ump_message_size(message_type::system);
  auto const span = std::span<std::uint32_t, size>{message_.data(), size};
  assert(pos_ == span.size());

  using enum mt::system_crt;
  auto& c = this->config();
  switch (static_cast<mt::system_crt>((message_[0] >> 16) & 0xFF)) {
  case timing_code: MIDI2_CALL_IF_VALID(system::midi_time_code, c.system.midi_time_code); break;
  case spp: MIDI2_CALL_IF_VALID(system::song_position_pointer, c.system.song_position_pointer); break;
  case song_select: MIDI2_CALL_IF_VALID(system::song_select, c.system.song_select); break;
  case tune_request: MIDI2_CALL_IF_VALID(system::tune_request, c.system.tune_request); break;
  case timing_clock: MIDI2_CALL_IF_VALID(system::timing_clock, c.system.timing_clock); break;
  case sequence_start: MIDI2_CALL_IF_VALID(system::sequence_start, c.system.seq_start); break;
  case sequence_continue: MIDI2_CALL_IF_VALID(system::sequence_continue, c.system.seq_continue); break;
  case sequence_stop: MIDI2_CALL_IF_VALID(system::sequence_stop, c.system.seq_stop); break;
  case active_sensing: MIDI2_CALL_IF_VALID(system::active_sensing, c.system.active_sensing); break;
  case system_reset: MIDI2_CALL_IF_VALID(system::reset, c.system.reset); break;
  default: c.utility.unknown(c.context, span); break;
  }
}

// m1cvm message
// ~~~~~~~~~~~~~
// 32 Bit MIDI 1.0 Channel Voice Messages
template <typename Config>
  requires ump_dispatcher_config<std::unwrap_reference_t<Config>>
void ump_dispatcher<Config>::m1cvm_message() {
  constexpr auto size = ump_message_size(message_type::system);
  auto const span = std::span<std::uint32_t, size>{message_.data(), size};
  assert(pos_ == span.size());

  using enum mt::m1cvm;
  auto& c = this->config();
  switch (static_cast<mt::m1cvm>((message_[0] >> 20) & 0xF)) {
  case note_off: MIDI2_CALL_IF_VALID(m1cvm::note_off, c.m1cvm.note_off); break;
  case note_on: MIDI2_CALL_IF_VALID(m1cvm::note_on, c.m1cvm.note_on); break;
  case poly_pressure: MIDI2_CALL_IF_VALID(m1cvm::poly_pressure, c.m1cvm.poly_pressure); break;
  case cc: MIDI2_CALL_IF_VALID(m1cvm::control_change, c.m1cvm.control_change); break;
  case program_change: MIDI2_CALL_IF_VALID(m1cvm::program_change, c.m1cvm.program_change); break;
  case channel_pressure: MIDI2_CALL_IF_VALID(m1cvm::channel_pressure, c.m1cvm.channel_pressure); break;
  case pitch_bend: MIDI2_CALL_IF_VALID(m1cvm::pitch_bend, c.m1cvm.pitch_bend); break;
  default: c.utility.unknown(c.context, span); break;
  }
}

// data64 message
// ~~~~~~~~~~~~~~
template <typename Config>
  requires ump_dispatcher_config<std::unwrap_reference_t<Config>>
void ump_dispatcher<Config>::data64_message() {
  constexpr auto size = ump_message_size(message_type::data64);
  auto const span = std::span<std::uint32_t, size>{message_.data(), size};
  assert(pos_ == size);

  using enum mt::data64;
  auto& c = this->config();
  switch (static_cast<mt::data64>((message_[0] >> 20) & 0x0F)) {
  case sysex7_in_1: MIDI2_CALL_IF_VALID(data64::sysex7_in_1, c.data64.sysex7_in_1); break;
  case sysex7_start: MIDI2_CALL_IF_VALID(data64::sysex7_start, c.data64.sysex7_start); break;
  case sysex7_continue: MIDI2_CALL_IF_VALID(data64::sysex7_continue, c.data64.sysex7_continue); break;
  case sysex7_end: MIDI2_CALL_IF_VALID(data64::sysex7_end, c.data64.sysex7_end); break;
  default: c.utility.unknown(c.context, span); break;
  }
}

// m2cvm message
// ~~~~~~~~~~~~~
// 64 bit MIDI 2.0 Channel Voice Messages
template <typename Config>
  requires ump_dispatcher_config<std::unwrap_reference_t<Config>>
void ump_dispatcher<Config>::m2cvm_message() {
  constexpr auto size = message_size<message_type::m2cvm>();
  auto const span = std::span<std::uint32_t, size>{message_.data(), size};
  assert(pos_ == size);

  using enum mt::m2cvm;
  auto& c = this->config();
  switch (static_cast<mt::m2cvm>((message_[0] >> 20) & 0xF)) {
    // 7.4.1 MIDI 2.0 Note Off Message
  case note_off: MIDI2_CALL_IF_VALID(m2cvm::note_off, c.m2cvm.note_off); break;
    // 7.4.2 MIDI 2.0 Note On Message
  case note_on: MIDI2_CALL_IF_VALID(m2cvm::note_on, c.m2cvm.note_on); break;
    // 7.4.3 MIDI 2.0 Poly Pressure Message
  case poly_pressure: MIDI2_CALL_IF_VALID(m2cvm::poly_pressure, c.m2cvm.poly_pressure); break;
    // 7.4.4 MIDI 2.0 Registered Per-Note Controller Message
  case rpn_per_note: MIDI2_CALL_IF_VALID(m2cvm::rpn_per_note_controller, c.m2cvm.rpn_per_note_controller); break;
    // 7.4.4 MIDI 2.0 Assignable Per-Note Controller Message
  case nrpn_per_note: MIDI2_CALL_IF_VALID(m2cvm::nrpn_per_note_controller, c.m2cvm.nrpn_per_note_controller); break;
    // 7.4.5 MIDI 2.0 Per-Note Management Message
  case per_note_manage: MIDI2_CALL_IF_VALID(m2cvm::per_note_management, c.m2cvm.per_note_management); break;
    // 7.4.6 MIDI 2.0 Control Change Message
  case cc: MIDI2_CALL_IF_VALID(m2cvm::control_change, c.m2cvm.control_change); break;
    // 7.4.7 MIDI 2.0 Registered Controller (RPN) and Assignable Controller (NRPN) Message
  case rpn: MIDI2_CALL_IF_VALID(m2cvm::rpn_controller, c.m2cvm.rpn_controller); break;
  case nrpn: MIDI2_CALL_IF_VALID(m2cvm::nrpn_controller, c.m2cvm.nrpn_controller); break;
    // 7.4.8 MIDI 2.0 Relative Registered Controller (RPN) and Assignable Controller (NRPN) Message
  case rpn_relative: MIDI2_CALL_IF_VALID(m2cvm::rpn_relative_controller, c.m2cvm.rpn_relative_controller); break;
  case nrpn_relative: MIDI2_CALL_IF_VALID(m2cvm::nrpn_relative_controller, c.m2cvm.nrpn_relative_controller); break;
    // 7.4.9 MIDI 2.0 Program Change Message
  case program_change: MIDI2_CALL_IF_VALID(m2cvm::program_change, c.m2cvm.program_change); break;
    // 7.4.10 MIDI 2.0 Channel Pressure Message
  case channel_pressure: MIDI2_CALL_IF_VALID(m2cvm::channel_pressure, c.m2cvm.channel_pressure); break;
    // 7.4.11 MIDI 2.0 Pitch Bend Message
  case pitch_bend: MIDI2_CALL_IF_VALID(m2cvm::pitch_bend, c.m2cvm.pitch_bend); break;
    // 7.4.12 MIDI 2.0 Per-Note Pitch Bend Message
  case pitch_bend_per_note: MIDI2_CALL_IF_VALID(m2cvm::per_note_pitch_bend, c.m2cvm.per_note_pitch_bend); break;
  default: c.utility.unknown(c.context, std::span{message_.data(), 2}); break;
  }
}

// ump stream message
// ~~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ump_dispatcher_config<std::unwrap_reference_t<Config>>
void ump_dispatcher<Config>::stream_message() {
  using stream::device_identity_notification;
  using stream::end_of_clip;
  using stream::endpoint_discovery;
  using stream::endpoint_info_notification;
  using stream::endpoint_name_notification;
  using stream::function_block_discovery;
  using stream::function_block_info_notification;
  using stream::function_block_name_notification;
  using stream::jr_configuration_notification;
  using stream::jr_configuration_request;
  using stream::product_instance_id_notification;
  using stream::start_of_clip;

  constexpr auto size = message_size<message_type::stream>();
  auto const span = std::span<std::uint32_t, size>{message_.data(), size};
  assert(pos_ == size);

  auto& c = this->config();

  switch (static_cast<mt::stream>((message_[0] >> 16) & ((std::uint32_t{1} << 10) - 1U))) {
    // 7.1.1 Endpoint Discovery Message
  case mt::stream::endpoint_discovery: MIDI2_CALL_IF_VALID(endpoint_discovery, c.stream.endpoint_discovery); break;
    // 7.1.2 Endpoint Info Notification Message
  case mt::stream::endpoint_info_notification: MIDI2_CALL_IF_VALID(endpoint_info_notification, c.stream.endpoint_info_notification); break;
    // 7.1.3 Device Identity Notification Message
  case mt::stream::device_identity_notification: MIDI2_CALL_IF_VALID(device_identity_notification, c.stream.device_identity_notification); break;
    // 7.1.4 Endpoint Name Notification
  case mt::stream::endpoint_name_notification: MIDI2_CALL_IF_VALID(endpoint_name_notification, c.stream.endpoint_name_notification); break;
    // 7.1.5 Product Instance Id Notification Message
  case mt::stream::product_instance_id_notification: MIDI2_CALL_IF_VALID(product_instance_id_notification, c.stream.product_instance_id_notification); break;
    // 7.1.6.2 Stream Configuration Request
  case mt::stream::jr_configuration_request: MIDI2_CALL_IF_VALID(jr_configuration_request, c.stream.jr_configuration_request); break;
    // 7.1.6.3 Stream Configuration Notification Message
  case mt::stream::jr_configuration_notification: MIDI2_CALL_IF_VALID(jr_configuration_notification, c.stream.jr_configuration_notification); break;
    // 7.1.7 Function Block Discovery Message
  case mt::stream::function_block_discovery: MIDI2_CALL_IF_VALID(function_block_discovery, c.stream.function_block_discovery); break;
    // 7.1.8 Function Block Info Notification
  case mt::stream::function_block_info_notification: MIDI2_CALL_IF_VALID(function_block_info_notification, c.stream.function_block_info_notification); break;
    // 7.1.9 Function Block Name Notification
  case mt::stream::function_block_name_notification: MIDI2_CALL_IF_VALID(function_block_name_notification, c.stream.function_block_name_notification); break;
    // 7.1.10 Start of Clip Message
  case mt::stream::start_of_clip: MIDI2_CALL_IF_VALID(start_of_clip, c.stream.start_of_clip); break;
    // 7.1.11 End of Clip Message
  case mt::stream::end_of_clip: MIDI2_CALL_IF_VALID(end_of_clip, c.stream.end_of_clip); break;
  default: c.utility.unknown(c.context, std::span{message_.data(), 4}); break;
  }
}

// data128 message
// ~~~~~~~~~~~~~~~
template <typename Config>
  requires ump_dispatcher_config<std::unwrap_reference_t<Config>>
void ump_dispatcher<Config>::data128_message() {
  constexpr auto size = message_size<message_type::stream>();
  auto const span = std::span<std::uint32_t, size>{message_.data(), size};
  assert(pos_ == size);

  using enum mt::data128;
  auto& c = this->config();
  switch (static_cast<mt::data128>((message_[0] >> 20) & 0x0F)) {
  case sysex8_in_1: MIDI2_CALL_IF_VALID(data128::sysex8_in_1, c.data128.sysex8_in_1); break;
  case sysex8_start: MIDI2_CALL_IF_VALID(data128::sysex8_start, c.data128.sysex8_start); break;
  case sysex8_continue: MIDI2_CALL_IF_VALID(data128::sysex8_continue, c.data128.sysex8_continue); break;
  case sysex8_end: MIDI2_CALL_IF_VALID(data128::sysex8_end, c.data128.sysex8_end); break;
  case mixed_data_set_header: MIDI2_CALL_IF_VALID(data128::mds_header, c.data128.mds_header); break;
  case mixed_data_set_payload: MIDI2_CALL_IF_VALID(data128::mds_payload, c.data128.mds_payload); break;
  default: c.utility.unknown(c.context, span); break;
  }
}

// flex data message
// ~~~~~~~~~~~~~~~~~
template <typename Config>
  requires ump_dispatcher_config<std::unwrap_reference_t<Config>>
void ump_dispatcher<Config>::flex_data_message() {
  constexpr auto size = message_size<message_type::flex_data>();
  auto const span = std::span<std::uint32_t, size>{message_.data(), size};
  assert(pos_ == size);

  auto const status_bank = (message_[0] >> 8) & 0xFF;
  auto& c = this->config();
  // Status banks 0x01 (Metadata Text) and 0x02 (Performance Text Events) use the Text Messages Common Format. Banks
  // 0x03-0xFF are reserved (M2-104 section 7.5.1, table 11).
  if (status_bank == 1 || status_bank == 2) {
    MIDI2_CALL_IF_VALID(flex_data::text_common, c.flex.text);
  } else if (status_bank == 0) {
    using enum mt::flex_data;
    switch (static_cast<mt::flex_data>(message_[0] & 0xFF)) {
      // 7.5.3 Set Tempo Message
    case set_tempo: MIDI2_CALL_IF_VALID(flex_data::set_tempo, c.flex.set_tempo); break;
      // 7.5.4 Set Time Signature Message
    case set_time_signature: MIDI2_CALL_IF_VALID(flex_data::set_time_signature, c.flex.set_time_signature); break;
      // 7.5.5 Set Metronome Message
    case set_metronome: MIDI2_CALL_IF_VALID(flex_data::set_metronome, c.flex.set_metronome); break;
      // 7.5.7 Set Key Signature Message
    case set_key_signature: MIDI2_CALL_IF_VALID(flex_data::set_key_signature, c.flex.set_key_signature); break;
      // 7.5.8 Set Chord Name Message
    case set_chord_name: MIDI2_CALL_IF_VALID(flex_data::set_chord_name, c.flex.set_chord_name); break;
    default: c.utility.unknown(c.context, span); break;
    }
  } else {
    c.utility.unknown(c.context, span);
  }
}

#undef MIDI2_CALL_IF_VALID

/// \brief Creates a ump_dispatcher which uses std::function<> for all of the message handlers.
///
/// Handlers are installed using the on_...() member functions of the configuration's members. For example:
/// `dispatcher.config().m1cvm.on_note_on(...)`.
///
/// The dispatcher's configuration holds its own context object of type std::remove_cvref_t<Context>. It is moved from
/// \p context if that is an rvalue, or copied if it is an lvalue. To share an object with the handlers, pass a pointer
/// to it or a std::reference_wrapper<> (from std::ref()). A context that can be neither copied nor moved can be
/// constructed in place by the ump_dispatcher constructor which takes std::in_place.
///
/// \tparam Context  The type of the context argument.
/// \param context  The value of the context object which is stored by the dispatcher's configuration and passed by
///   reference to each of the handlers.
/// \returns The new dispatcher.
template <typename Context>
  requires std::constructible_from<std::remove_cvref_t<Context>, Context>
ump_dispatcher<function_config<std::remove_cvref_t<Context>>> make_ump_function_dispatcher(
    Context&& context = Context{}) {
  using config = function_config<std::remove_cvref_t<Context>>;
  return ump_dispatcher<config>{config{std::forward<Context>(context)}};
}

}  // end namespace midi2::ump

#endif  // MIDI2_UMP_DISPATCHER_HPP
