//===-- Demo Pico Device ------------------------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// A USB MIDI 2.0 device for the Raspberry Pi Pico (RP2040) or Pico 2 (RP2350), built from the midi2 library, which the
// MIDI 2.0 Workbench (https://github.com/midi2-dev/MIDI2.0Workbench) can connect to and test. It is the firmware
// counterpart of the coremidi_device demo: the device behaves in the same way, but it is a USB device rather than a
// pair of CoreMIDI virtual endpoints.
//
// USB is handled by TinyUSB with the tusb_ump class driver (https://github.com/midi2-dev/tusb_ump), which passes each
// Universal MIDI Packet to and from the application unchanged. The device answers:
//
// - UMP Stream messages: Endpoint Discovery (with the Endpoint Info, Device Identity, Endpoint Name, Product Instance
//   Id and Stream Configuration Notifications), Stream Configuration Request, and Function Block Discovery (with the
//   Function Block Info and Name Notifications).
// - MIDI-CI messages carried in SysEx7 on the function block's group: Discovery, Invalidate MUID, Inquiry: Endpoint,
//   Profile Inquiry, Property Exchange Capabilities, and Property Exchange Get for the ResourceList and DeviceInfo
//   resources. The header of each Get request is parsed by the peejay JSON parser
//   (https://github.com/paulhuggett/peejay).
//
// The device's MUID is chosen by the RP2040/RP2350's random number generator. When its MUID is invalidated, or another
// device's Discovery uses the same MUID, the device picks a new MUID and broadcasts a Discovery message so that other
// devices can connect to it again.
//
// The device remembers the Receivable Maximum SysEx Message Size reported by the devices that most recently sent it a
// Discovery or Reply to Discovery message. A Property Exchange reply that would be larger than that size is sent in
// chunks.
//
// The Product Instance Id, and the USB serial number, is the board's unique ID. Channel voice note messages are logged.
// The log is written to the board's default UART (115200 baud; GP0 and GP1 on a Pico). Typing 'd' at the console turns
// debug logging on or off. With debug logging, the program also logs each UMP message that it receives or sends as
// hexadecimal words, and the bytes of each System Exclusive message. The on-board LED (if the board has one that is
// driven by a GPIO pin) flashes until a USB host configures the device, then stays lit.
//
// The build's options (see CMakeLists.txt) set the endpoint name, whether debug logging starts on, and the size of
// the largest System Exclusive message that the device sends to another device, whatever size that device reports.

#include "pico_device.hpp"

// Pico SDK
#include <pico/rand.h>
#include <pico/stdlib.h>
#include <pico/unique_id.h>

// TinyUSB and tusb_ump
#include <tusb.h>
#include <ump_device.h>

// midi2 library
#include <midi2/adt/plru_cache.hpp>
#include <midi2/ci/ci_create_message.hpp>
#include <midi2/ci/ci_dispatcher.hpp>
#include <midi2/ci/ci_types.hpp>
#include <midi2/ump/ump_dispatcher.hpp>
#include <midi2/ump/ump_sysex_writer.hpp>
#include <midi2/ump/ump_types.hpp>

// peejay JSON parser
#include <peejay/rules/non_terminal_rule.hpp>

// Standard library
#include <algorithm>
#include <array>
#include <cinttypes>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <functional>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>

// NOLINTNEXTLINE(google-build-using-namespace)
using namespace midi2::literals;
// NOLINTNEXTLINE(google-build-using-namespace)
using namespace std::string_view_literals;

using pico_device::function_block_group;
using pico_device::function_block_name;
using pico_device::function_block_number;

namespace {

// The identity of the device. 0x7D is the manufacturer ID reserved for non-commercial and educational use.
constexpr auto manufacturer_id = std::array{std::uint8_t{0x7D}, std::uint8_t{0x00}, std::uint8_t{0x00}};
constexpr auto software_revision =
    std::array{std::uint8_t{0x00}, std::uint8_t{0x00}, std::uint8_t{0x00}, std::uint8_t{0x01}};

// The largest System Exclusive message that the device will receive.
constexpr auto max_sysex_size = std::size_t{512};

// The smallest Receivable Maximum SysEx Message Size that a MIDI-CI device may report (M2-101). It is also the size
// assumed for a device whose size is not known. Sizes include the F0 and F7 bytes.
constexpr auto min_sysex_size = std::size_t{128};

// The build's options.
constexpr auto debug_at_start = MIDI2_PICO_DEBUG != 0;
// If not zero, the largest System Exclusive message that the device sends to any other device, whatever size that
// device reports.
constexpr auto peer_sysex_size_override = std::size_t{MIDI2_PICO_PEER_SYSEX_SIZE};
static_assert(peer_sysex_size_override == 0 ||
                  (peer_sysex_size_override >= min_sysex_size && peer_sysex_size_override <= 0x0FFFFFFF),
              "MIDI2_PICO_PEER_SYSEX_SIZE must be 0 or a number from 128 to 0x0FFFFFFF");

// How long the device waits for the USB host to make room for a message that it sends before it gives up and discards
// the message.
constexpr auto send_timeout_ms = std::uint32_t{500};

// The UMP stream format field values (section 7.1 of the UMP specification).
enum class stream_format : std::uint8_t { complete = 0x0, start = 0x1, cont = 0x2, end = 0x3 };

// The protocol values used by the Stream Configuration messages.
constexpr auto midi2_protocol = std::uint8_t{0x02};

// MIDI-CI Device ID 0x7F addresses the whole function block.
constexpr auto function_block_device_id = 0x7F_b7;

// The Property Exchange resources that the device implements.
constexpr auto resource_list_json = R"([{"resource":"DeviceInfo"}])"sv;
constexpr auto device_info_json =
    R"({"manufacturerId":[125,0,0],"manufacturer":"midi2lib","familyId":[0,0],"family":"Demo",)"
    R"("modelId":[0,0],"model":"Pico Device","versionId":[0,0,0,1],"version":"0.0.1"})"sv;
constexpr auto status_ok_json = R"({"status":200})"sv;
constexpr auto status_bad_request_json = R"({"status":400})"sv;
constexpr auto status_not_found_json = R"({"status":404})"sv;

// The board's unique ID as hexadecimal digits: the device's Product Instance Id.
using board_id = std::array<char, 2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES>;

/// Returns the board's unique ID as hexadecimal digits.
///
/// \returns  The board's unique ID.
board_id get_board_id() {
  std::array<char, board_id{}.size() + 1> str{};  // pico_get_unique_board_id_string() writes a terminating null.
  pico_get_unique_board_id_string(str.data(), str.size());
  board_id result{};
  std::ranges::copy(std::span{str}.first(result.size()), result.begin());
  return result;
}

/// The text bytes carried by one UMP Stream message.
///
/// \tparam ChunkSize  The number of text bytes that the message carries.
template <std::size_t ChunkSize> using text_chunk = std::array<std::uint8_t, ChunkSize>;

/// Calls a function for each of the pieces that a text string is split into when it is carried by a sequence of UMP
/// Stream messages.
///
/// \tparam ChunkSize  The number of text bytes that each UMP Stream message carries. Must not be zero.
/// \tparam Function  A function which accepts a stream_format value and a text_chunk<ChunkSize>.
/// \param text  The text to be sent. An empty string is sent as a single message.
/// \param function  The function called for each piece of the text.
template <std::size_t ChunkSize, std::invocable<stream_format, text_chunk<ChunkSize> const&> Function>
  requires(ChunkSize > 0)
void for_each_text_chunk(std::string_view text, Function function) {
  auto const chunks = std::max(std::size_t{1}, (text.size() + ChunkSize - 1) / ChunkSize);
  for (auto index = std::size_t{0}; index < chunks; ++index) {
    text_chunk<ChunkSize> bytes{};
    auto const piece = text.substr(std::min(text.size(), index * ChunkSize), ChunkSize);
    std::ranges::transform(piece, bytes.begin(), [](char const c) { return static_cast<std::uint8_t>(c); });
    auto format = stream_format::cont;
    if (chunks == 1) {
      format = stream_format::complete;
    } else if (index == 0) {
      format = stream_format::start;
    } else if (index == chunks - 1) {
      format = stream_format::end;
    }
    function(format, bytes);
  }
}

/// Returns the data bytes carried by a SysEx7 message.
///
/// \tparam Sysex7  One of the midi2::ump::data64 SysEx7 message types.
/// \param message  The SysEx7 message.
/// \param out  Storage for the data bytes. The returned span refers to it.
/// \returns  The data bytes of the message: at most six.
template <midi2::ump::data64::sysex7_message Sysex7>
std::span<std::byte const> sysex7_data(Sysex7 const& message, std::array<std::byte, 6>& out) {
  out = std::array{std::byte{message.data0()}, std::byte{message.data1()}, std::byte{message.data2()},
                   std::byte{message.data3()}, std::byte{message.data4()}, std::byte{message.data5()}};
  return std::span{out}.first(std::min(std::size_t{message.number_of_bytes()}, out.size()));
}

/// The parts of a Property Exchange request header that the device uses.
struct request_header {
  /// The value of the "resource" member.
  std::u8string resource;
};

/// The JSON parser's policies. A request header needs neither floating-point numbers nor line numbers, so the parser
/// is built without them.
struct header_policies : peejay::default_policies {
  using float_type = peejay::no_float_type;
  static constexpr bool pos_tracking = false;
};

/// Parses a Property Exchange request header such as {"resource":"DeviceInfo"}. The "resource" member is required. The
/// header may have other members, such as "resId" or "offset": they are skipped.
class request_header_rule final : public peejay::rules::lenient_object_rule<header_policies, 1> {
public:
  using value_type = request_header;

  /// \param header  The object which receives the header's members.
  explicit request_header_rule(request_header* const header)
      : lenient_object_rule{{u8"resource"sv, &header->resource}} {}
  [[nodiscard]] char const* name() const noexcept override { return "request header"; }
};

/// Finds the value of the "resource" member of a Property Exchange request header such as {"resource":"DeviceInfo"}.
/// The header may have other members, such as "resId" or "offset": they are ignored.
///
/// \param header  The header data from a Property Exchange request.
/// \returns  The value of the "resource" member, or a description of the error if the header is not valid JSON or is
///   not an object with a string "resource" member.
std::expected<std::u8string, std::string> resource_name(std::span<char const> const header) {
  request_header result;
  peejay::rules::context<header_policies, request_header_rule> context{&result};
  auto parser = context.make_parser();
  parser.input(header | std::views::transform([](char const c) { return static_cast<char8_t>(c); })).eof();
  if (auto const err = parser.last_error()) {
    return std::unexpected{err.message()};
  }
  return std::move(result.resource);
}

/// Writes UMP words to the log as hexadecimal.
///
/// \param prefix  The text which starts the line.
/// \param words  The words to be logged.
void log_hex_words(char const* const prefix, std::span<std::uint32_t const> const words) {
  std::printf("%s", prefix);
  for (auto const word : words) {
    std::printf(" %08" PRIX32, word);
  }
  std::printf("\n");
}

/// Writes bytes to the log as hexadecimal, 16 bytes to a line.
///
/// \param prefix  The text which starts the first line.
/// \param bytes  The bytes to be logged.
/// \param total  The size of the message from which \p bytes were taken. If it is larger than the number of bytes, the
///   message was too large to be held in full.
void log_hex_bytes(char const* const prefix, std::span<std::byte const> const bytes, std::size_t const total) {
  constexpr auto bytes_per_line = std::size_t{16};
  std::printf("%s (%zu bytes):", prefix, total);
  for (auto index = std::size_t{0}; index < bytes.size(); ++index) {
    if (index > 0 && index % bytes_per_line == 0) {
      std::printf("\n  ");
    }
    std::printf(" %02X", std::to_integer<unsigned>(bytes[index]));
  }
  std::printf(total > bytes.size() ? " ...\n" : "\n");
}

/// Returns a random MUID. Values from 0x0FFFFF00 are reserved.
///
/// \param avoid  A MUID that the result must differ from: the MUID being replaced, if any.
/// \returns  A new MUID.
midi2::ci::muid make_muid(std::optional<midi2::ci::muid> const avoid = std::nullopt) {
  constexpr auto first_reserved = std::uint32_t{0x0FFFFF00};
  for (;;) {
    if (auto const value = get_rand_32() & 0x0FFFFFFFU; value < first_reserved) {
      if (auto const result = midi2::ci::muid{value}; result != avoid) {
        return result;
      }
    }
  }
}

/// Returns the size of a MIDI-CI message as a System Exclusive message.
///
/// \tparam Message  One of the midi2::ci message types.
/// \param header  The header of the message.
/// \param message  The body of the message.
/// \returns  The number of bytes in the message, including the F0 and F7 bytes, or nothing if the message is not
///   defined for the header's MIDI-CI version or is larger than min_sysex_size bytes (and so too large to send to some
///   devices).
template <midi2::ci::ci_message Message>
std::optional<std::size_t> ci_message_size(midi2::ci::header const& header, Message const& message) {
  // create_message() doesn't write the F0 and F7 bytes.
  std::array<std::byte, min_sysex_size - 2> bytes{};
  auto const result = midi2::ci::create_message(bytes.begin(), bytes.end(), header, message);
  if (!result.success) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(std::distance(bytes.begin(), result.out)) + 2U;
}

/// A MIDI 2.0 device which answers UMP Stream and MIDI-CI messages received from the USB host.
class device {
public:
  /// \param muid  The device's MIDI-CI MUID.
  explicit device(midi2::ci::muid const muid) : muid_{muid}, product_instance_id_{get_board_id()} {
    std::ranges::transform(product_instance_id_, ci_product_instance_id_.begin(),
                           [](char const c) { return midi2::ci::b7{static_cast<std::uint8_t>(c)}; });
  }
  device(device const&) = delete;
  device(device&&) = delete;
  ~device() noexcept = default;
  device& operator=(device const&) = delete;
  device& operator=(device&&) = delete;

  /// Processes the UMP messages that the USB host has sent and any input from the console. Call this repeatedly
  /// after tud_task().
  void poll();

  [[nodiscard]] constexpr midi2::ci::muid muid() const noexcept { return muid_; }
  [[nodiscard]] constexpr std::string_view product_instance_id() const noexcept {
    return {product_instance_id_.data(), product_instance_id_.size()};
  }

  /// Records that the host has selected an alternate setting of the USB MIDI Streaming interface. It takes effect
  /// on the next call to poll(): this function may be called while a message is being processed.
  ///
  /// \param alt  The alternate setting: 0 for USB MIDI 1.0, 1 for USB MIDI 2.0.
  void set_alternate_setting(std::uint8_t const alt) noexcept { pending_alt_setting_ = alt; }

private:
  // The dispatchers' configurations. Each handler is a static member function which receives the device as its
  // context; the null backends ignore the messages that the device doesn't handle. (The library's function_config
  // types are simpler to set up, but their std::function members bring in code that a firmware build can do without.)

  // UMP
  struct ump_m1cvm : midi2::ump::dispatcher_backend::m1cvm_null<device*> {
    static void note_on(device*&, midi2::ump::m1cvm::note_on const& m) {
      std::printf("MIDI 1.0 note on:  group=%u channel=%u note=%u velocity=%u\n", static_cast<unsigned>(m.group()),
                  static_cast<unsigned>(m.channel()), static_cast<unsigned>(m.note()),
                  static_cast<unsigned>(m.velocity()));
    }
    static void note_off(device*&, midi2::ump::m1cvm::note_off const& m) {
      std::printf("MIDI 1.0 note off: group=%u channel=%u note=%u velocity=%u\n", static_cast<unsigned>(m.group()),
                  static_cast<unsigned>(m.channel()), static_cast<unsigned>(m.note()),
                  static_cast<unsigned>(m.velocity()));
    }
  };
  struct ump_m2cvm : midi2::ump::dispatcher_backend::m2cvm_null<device*> {
    static void note_on(device*&, midi2::ump::m2cvm::note_on const& m) {
      std::printf("Note on:  group=%u channel=%u note=%u velocity=%u\n", static_cast<unsigned>(m.group()),
                  static_cast<unsigned>(m.channel()), static_cast<unsigned>(m.note()),
                  static_cast<unsigned>(m.velocity()));
    }
    static void note_off(device*&, midi2::ump::m2cvm::note_off const& m) {
      std::printf("Note off: group=%u channel=%u note=%u velocity=%u\n", static_cast<unsigned>(m.group()),
                  static_cast<unsigned>(m.channel()), static_cast<unsigned>(m.note()),
                  static_cast<unsigned>(m.velocity()));
    }
  };
  struct ump_data64 : midi2::ump::dispatcher_backend::data64_null<device*> {
    static void sysex7_in_1(device*& self, midi2::ump::data64::sysex7_in_1 const& m) { self->sysex7(m, true, true); }
    static void sysex7_start(device*& self, midi2::ump::data64::sysex7_start const& m) { self->sysex7(m, true, false); }
    static void sysex7_continue(device*& self, midi2::ump::data64::sysex7_continue const& m) {
      self->sysex7(m, false, false);
    }
    static void sysex7_end(device*& self, midi2::ump::data64::sysex7_end const& m) { self->sysex7(m, false, true); }
  };
  struct ump_stream : midi2::ump::dispatcher_backend::stream_null<device*> {
    static void endpoint_discovery(device*& self, midi2::ump::stream::endpoint_discovery const& m) {
      self->endpoint_discovery(m);
    }
    static void jr_configuration_request(device*& self, midi2::ump::stream::jr_configuration_request const& m) {
      self->stream_configuration_request(m);
    }
    static void function_block_discovery(device*& self, midi2::ump::stream::function_block_discovery const& m) {
      self->function_block_discovery(m);
    }
  };
  struct ump_config {
    device* context;
    [[no_unique_address]] midi2::ump::dispatcher_backend::utility_null<device*> utility;
    [[no_unique_address]] midi2::ump::dispatcher_backend::system_null<device*> system;
    [[no_unique_address]] ump_m1cvm m1cvm;
    [[no_unique_address]] ump_data64 data64;
    [[no_unique_address]] ump_m2cvm m2cvm;
    [[no_unique_address]] midi2::ump::dispatcher_backend::data128_null<device*> data128;
    [[no_unique_address]] ump_stream stream;
    [[no_unique_address]] midi2::ump::dispatcher_backend::flex_data_null<device*> flex;
  };

  // MIDI-CI
  struct ci_system : midi2::ci::dispatcher_backend::system_null<device*> {
    // The broadcast MUID is always accepted. Otherwise, only messages addressed to this device are dispatched.
    static bool check_muid(device*& self, std::uint8_t, midi2::ci::muid const m) { return m == self->muid(); }
    static void buffer_overflow(device*&) { std::printf("MIDI-CI message is too large\n"); }
  };
  struct ci_management : midi2::ci::dispatcher_backend::management_null<device*> {
    static void discovery(device*& self, midi2::ci::header const& h, midi2::ci::discovery const& d) {
      self->ci_discovery(h, d);
    }
    static void discovery_reply(device*& self, midi2::ci::header const& h, midi2::ci::discovery_reply const& r) {
      self->ci_discovery_reply(h, r);
    }
    static void invalidate_muid(device*& self, midi2::ci::header const& h, midi2::ci::invalidate_muid const& i) {
      self->ci_invalidate_muid(h, i);
    }
    static void endpoint(device*& self, midi2::ci::header const& h, midi2::ci::endpoint const& e) {
      self->ci_endpoint(h, e);
    }
  };
  struct ci_profile : midi2::ci::dispatcher_backend::profile_null<device*> {
    static void inquiry(device*& self, midi2::ci::header const& h) { self->ci_profile_inquiry(h); }
  };
  struct ci_property_exchange : midi2::ci::dispatcher_backend::property_exchange_null<device*> {
    static void capabilities(device*& self, midi2::ci::header const& h,
                             midi2::ci::property_exchange::capabilities const&) {
      self->ci_pe_capabilities(h);
    }
    static void get(device*& self, midi2::ci::header const& h, midi2::ci::property_exchange::get const& g) {
      self->ci_pe_get(h, g);
    }
  };
  struct ci_config {
    static constexpr std::size_t buffer_size = max_sysex_size;
    device* context;
    [[no_unique_address]] ci_system system;
    [[no_unique_address]] ci_management management;
    [[no_unique_address]] ci_profile profile;
    [[no_unique_address]] ci_property_exchange property_exchange;
    [[no_unique_address]] midi2::ci::dispatcher_backend::process_inquiry_null<device*> process_inquiry;
  };

  midi2::ci::muid muid_;
  bool debug_ = debug_at_start;
  std::optional<std::uint8_t> pending_alt_setting_;
  board_id product_instance_id_;
  midi2::ci::b7_array<board_id{}.size()> ci_product_instance_id_{};
  // The Receivable Maximum SysEx Message Size reported by the devices that most recently sent a Discovery or Reply to
  // Discovery message, keyed by MUID. The cache holds eight entries: when a ninth device is discovered, the size of a
  // device that it has not dealt with for some time is forgotten. A forgotten device is assumed to accept only the
  // smallest size.
  midi2::adt::plru_cache<std::uint32_t, std::size_t, 4, 2> peer_sysex_sizes_;
  // With debug logging, the words of the UMP message being received and the bytes of the System Exclusive message
  // being received. A message that is too large to be held in full is logged in part.
  std::array<std::uint32_t, 4> rx_words_{};
  std::size_t rx_size_ = 0;
  std::array<std::byte, max_sysex_size> rx_sysex_{};
  std::size_t rx_sysex_size_ = 0;
  // With debug logging, the bytes of the System Exclusive message being sent. It is logged before it is sent, so it is
  // not part of the device's state.
  mutable std::array<std::byte, max_sysex_size> tx_sysex_{};
  midi2::ump::ump_dispatcher<ump_config> ump_{ump_config{.context = this}};
  midi2::ci::ci_dispatcher<ci_config> ci_{function_block_device_id, function_block_group, ci_config{.context = this}};

  void receive(std::span<std::uint32_t const> words);
  void select_alternate_setting(std::uint8_t alt);
  void poll_console();

  // Debug logging
  void log_received_word(std::uint32_t word);

  // Sending
  void send_words(std::span<std::uint32_t const> words) const;
  /// Sends a UMP message to the USB host.
  /// \tparam Message  One of the midi2::ump message types.
  /// \param message  The message to be sent.
  template <midi2::ump::ump_message Message> void send(Message const& message) const {
    std::array<std::uint32_t, 4> words{};
    auto size = std::size_t{0};
    midi2::ump::apply(message, [&words, &size](std::uint32_t const word) {
      words.at(size++) = word;
      return false;
    });
    this->send_words(std::span{words}.first(size));
  }
  /// Sends a MIDI-CI reply to the device that sent a request.
  /// \tparam Message  One of the midi2::ci message types.
  /// \param request  The header of the request being answered.
  /// \param device_id  The Device ID of the reply.
  /// \param message  The body of the reply.
  template <midi2::ci::ci_message Message>
  void send_ci(midi2::ci::header const& request, midi2::ci::b7 const device_id, Message const& message) const {
    this->send_ci(
        midi2::ci::header{
            .device_id = device_id,
            .version = request.version == 1_b7 ? 1_b7 : 2_b7,
            .remote_muid = muid_,
            .local_muid = request.remote_muid,
        },
        message);
  }
  /// Sends a MIDI-CI message that is not a reply to every device on the function block's group.
  /// \tparam Message  One of the midi2::ci message types.
  /// \param message  The body of the message.
  template <midi2::ci::ci_message Message> void broadcast_ci(Message const& message) const {
    this->send_ci(
        midi2::ci::header{
            .device_id = function_block_device_id,
            .version = 2_b7,
            .remote_muid = muid_,
            .local_muid = midi2::ci::broadcast_muid,
        },
        message);
  }
  /// Sends a MIDI-CI message as a series of UMP System Exclusive (7-Bit) messages on the function block's group. The
  /// message is sent as it is created: it is not held in a buffer.
  /// \tparam Message  One of the midi2::ci message types.
  /// \param header  The header of the message.
  /// \param message  The body of the message.
  template <midi2::ci::ci_message Message> void send_ci(midi2::ci::header const& header, Message const& message) const {
    if (debug_) {
      // Log the whole message before it is sent so that the log shows the System Exclusive message before the UMP
      // messages which carry it.
      auto const result = midi2::ci::create_message(tx_sysex_.begin(), tx_sysex_.end(), header, message);
      if (result.success) {
        auto const size = static_cast<std::size_t>(std::distance(tx_sysex_.begin(), result.out));
        log_hex_bytes("-> SysEx", std::span{tx_sysex_}.first(size), size);
      } else {
        std::printf("-> SysEx (more than %zu bytes)\n", tx_sysex_.size());
      }
    }
    auto const sender = [this](auto const& sysex7) { this->send(sysex7); };
    midi2::ump::sysex7_writer writer{function_block_group, sender};
    if (!midi2::ci::create_message(writer.out(), midi2::ci::trivial_sentinel{}, header, message).success) {
      std::printf("MIDI-CI message is not defined for this version\n");
      return;
    }
    writer.flush();
  }

  // UMP Stream
  void endpoint_discovery(midi2::ump::stream::endpoint_discovery const& message) const;
  void stream_configuration_request(midi2::ump::stream::jr_configuration_request const& message) const;
  void function_block_discovery(midi2::ump::stream::function_block_discovery const& message) const;
  /// Sends a text string as a sequence of UMP Stream messages, each of which carries a piece of the text.
  /// \tparam Message  The type of the UMP Stream messages: one which is accessible as an array of text bytes.
  /// \tparam SetText  A function which stores a piece of the text in a message.
  /// \param text  The text to be sent.
  /// \param set_text  The function called to store each piece of the text in its message.
  template <midi2::ump::ump_message Message,
            std::invocable<Message&, text_chunk<midi2::ump::max_size_v<Message>> const&> SetText>
  void send_text(std::string_view const text, SetText set_text) const {
    constexpr auto max_size = midi2::ump::max_size_v<Message>;
    for_each_text_chunk<max_size>(text, [this, &set_text](stream_format const format, text_chunk<max_size> const& c) {
      auto message = Message{}.format(std::to_underlying(format));
      std::invoke(set_text, message, c);
      this->send(message);
    });
  }
  void send_stream_configuration() const;
  void send_function_block_info() const;
  void send_function_block_name() const;

  // SysEx7
  /// Passes the data bytes of a SysEx7 message to the MIDI-CI dispatcher.
  /// \tparam Sysex7  One of the midi2::ump::data64 SysEx7 message types.
  /// \param message  The SysEx7 message.
  /// \param start  True if the message starts a new System Exclusive message.
  /// \param end  True if the message ends a System Exclusive message.
  template <midi2::ump::data64::sysex7_message Sysex7>
  void sysex7(Sysex7 const& message, bool const start, bool const end) {
    if (message.group() != function_block_group) {
      return;
    }
    if (start) {
      ci_.reset();
    }
    std::array<std::byte, 6> buffer{};
    auto const data = sysex7_data(message, buffer);
    if (debug_) {
      // Log the whole System Exclusive message before the final bytes reach the MIDI-CI dispatcher, so that the log
      // shows the request before the reply.
      if (start) {
        rx_sysex_size_ = 0;
      }
      for (auto const b : data) {
        if (rx_sysex_size_ < rx_sysex_.size()) {
          rx_sysex_[rx_sysex_size_] = b;
        }
        ++rx_sysex_size_;
      }
      if (end) {
        log_hex_bytes("<- SysEx", std::span{rx_sysex_}.first(std::min(rx_sysex_size_, rx_sysex_.size())),
                      rx_sysex_size_);
      }
    }
    for (auto const b : data) {
      ci_.dispatch(b);
    }
  }

  // MIDI-CI
  void ci_discovery(midi2::ci::header const& header, midi2::ci::discovery const& discovery);
  void ci_discovery_reply(midi2::ci::header const& header, midi2::ci::discovery_reply const& reply);
  void ci_invalidate_muid(midi2::ci::header const& header, midi2::ci::invalidate_muid const& invalidate);
  void change_muid();
  void send_discovery() const;
  void ci_endpoint(midi2::ci::header const& header, midi2::ci::endpoint const& endpoint) const;
  void ci_profile_inquiry(midi2::ci::header const& header) const;
  void ci_pe_capabilities(midi2::ci::header const& header) const;
  void ci_pe_get(midi2::ci::header const& header, midi2::ci::property_exchange::get const& get);
  void send_pe_get_reply(midi2::ci::header const& request, midi2::ci::b7 request_id, std::string_view reply_header,
                         std::string_view data);

  // Peer System Exclusive sizes
  void record_peer_sysex_size(midi2::ci::muid peer, midi2::ci::b28 size);
  [[nodiscard]] std::size_t peer_sysex_size(midi2::ci::muid peer);
};

void device::poll() {
  if (pending_alt_setting_) {
    auto const alt = *pending_alt_setting_;
    pending_alt_setting_.reset();
    this->select_alternate_setting(alt);
  }
  // Read one UMP message at a time: tud_ump_read_ntoh() returns only whole messages.
  std::array<std::uint32_t, 4> words{};
  while (tud_ump_n_mounted(0) && tud_ump_n_available(0) > 0) {
    auto const count = tud_ump_read_ntoh(0, words.data(), static_cast<std::uint16_t>(words.size()));
    if (count == 0) {
      break;
    }
    this->receive(std::span{words}.first(count));
  }
  this->poll_console();
}

void device::receive(std::span<std::uint32_t const> const words) {
  for (auto const word : words) {
    if (debug_) {
      this->log_received_word(word);
    }
    ump_.dispatch(word);
  }
}

// The host has selected an alternate setting of the MIDI Streaming interface. Any partly received message is
// discarded.
void device::select_alternate_setting(std::uint8_t const alt) {
  std::printf("USB MIDI alternate setting %u (%s)\n", static_cast<unsigned>(alt),
              alt == 1 ? "USB MIDI 2.0" : "USB MIDI 1.0");
  ump_.reset();
  ci_.reset();
  rx_size_ = 0;
}

// Typing 'd' at the console turns debug logging on or off.
void device::poll_console() {
  if (getchar_timeout_us(0) == 'd') {
    debug_ = !debug_;
    std::printf("Debug logging %s\n", debug_ ? "on" : "off");
  }
}

// Collects the words of each received UMP message and logs the message once it is complete.
void device::log_received_word(std::uint32_t const word) {
  rx_words_.at(rx_size_++) = word;
  auto const type = static_cast<midi2::ump::message_type>(rx_words_.at(0) >> 28U);
  if (rx_size_ >= midi2::ump::ump_message_size(type)) {
    log_hex_words("<- UMP:", std::span{rx_words_}.first(rx_size_));
    rx_size_ = 0;
  }
}

// Sends the words of a UMP message to the USB host. If tusb_ump's transmit FIFO doesn't have room for the whole
// message, TinyUSB is run until the host has read enough of it. The message is discarded if the device is
// disconnected or the host doesn't make room in time.
void device::send_words(std::span<std::uint32_t const> const words) const {
  if (debug_) {
    log_hex_words("-> UMP:", words);
  }
  auto const deadline = make_timeout_time_ms(send_timeout_ms);
  while (tud_ump_n_writeable(0) < words.size()) {
    if (!tud_ump_n_mounted(0) || time_reached(deadline)) {
      log_hex_words("Could not send UMP:", words);
      return;
    }
    tud_task();
  }
  // tud_ump_write_hton() takes a pointer to non-const words although it doesn't modify them.
  std::array<std::uint32_t, 4> copy{};
  std::ranges::copy(words, copy.begin());
  tud_ump_write_hton(0, copy.data(), static_cast<std::uint16_t>(words.size()));
}

// UMP Stream
// ~~~~~~~~~~

void device::endpoint_discovery(midi2::ump::stream::endpoint_discovery const& message) const {
  std::printf("Endpoint Discovery: UMP v%u.%u filter=0x%02X\n", static_cast<unsigned>(message.version_major()),
              static_cast<unsigned>(message.version_minor()), static_cast<unsigned>(message.filter()));
  using enum midi2::ump::stream::endpoint_discovery::filter_mask;
  if (message.filter_requests(endpoint_info)) {
    this->send(midi2::ump::stream::endpoint_info_notification{}
                   .version_major(1U)
                   .version_minor(1U)
                   .static_function_blocks(1U)
                   .number_function_blocks(1U)
                   .midi2_protocol_capability(1U)
                   .midi1_protocol_capability(0U)
                   .receive_jr_timestamp_capability(0U)
                   .transmit_jr_timestamp_capability(0U));
  }
  if (message.filter_requests(device_identity)) {
    this->send(midi2::ump::stream::device_identity_notification{}
                   .dev_manuf_sysex_id(manufacturer_id)
                   .device_family_lsb(0U)
                   .device_family_msb(0U)
                   .device_family_model_lsb(0U)
                   .device_family_model_msb(0U)
                   .sw_revision(software_revision));
  }
  if (message.filter_requests(endpoint_name)) {
    this->send_text<midi2::ump::stream::endpoint_name_notification>(pico_device::endpoint_name,
                                                                    [](auto& m, auto const& chunk) { m.name(chunk); });
  }
  if (message.filter_requests(product_instance)) {
    this->send_text<midi2::ump::stream::product_instance_id_notification>(
        this->product_instance_id(), [](auto& m, auto const& chunk) { m.pid(chunk); });
  }
  if (message.filter_requests(stream_configuration)) {
    this->send_stream_configuration();
  }
}

void device::send_stream_configuration() const {
  this->send(midi2::ump::stream::jr_configuration_notification{}.protocol(midi2_protocol).rxjr(0U).txjr(0U));
}

void device::stream_configuration_request(midi2::ump::stream::jr_configuration_request const& message) const {
  std::printf("Stream Configuration Request: protocol=0x%02X rxjr=%u txjr=%u\n",
              static_cast<unsigned>(message.protocol()), static_cast<unsigned>(message.rxjr()),
              static_cast<unsigned>(message.txjr()));
  // The device supports only the MIDI 2.0 protocol without JR timestamps, so it reports that configuration
  // whatever was requested.
  this->send_stream_configuration();
}

void device::function_block_discovery(midi2::ump::stream::function_block_discovery const& message) const {
  constexpr auto all_blocks = std::uint8_t{0xFF};
  auto const block = message.block_num();
  auto const filter = message.filter();
  std::printf("Function Block Discovery: block=0x%02X filter=0x%02X\n", static_cast<unsigned>(block),
              static_cast<unsigned>(filter));
  if (block != all_blocks && block != function_block_number) {
    return;
  }
  using enum midi2::ump::stream::function_block_discovery::filter_mask;
  if (message.filter_requests(info)) {
    this->send_function_block_info();
  }
  if (message.filter_requests(name)) {
    this->send_function_block_name();
  }
}

void device::send_function_block_info() const {
  constexpr auto ui_hint_receiver_and_sender = std::uint8_t{0x3};
  constexpr auto not_midi1 = std::uint8_t{0x0};
  constexpr auto bidirectional = std::uint8_t{0x3};
  constexpr auto midi_ci_version_1_2 = std::uint8_t{0x02};
  this->send(midi2::ump::stream::function_block_info_notification{}
                 .block_active(1U)
                 .block_num(function_block_number)
                 .ui_hint(ui_hint_receiver_and_sender)
                 .midi1(not_midi1)
                 .direction(bidirectional)
                 .first_group(function_block_group)
                 .num_spanned(1U)
                 .ci_message_version(midi_ci_version_1_2)
                 .max_sys8_streams(0U));
}

void device::send_function_block_name() const {
  constexpr auto max_size = midi2::ump::max_size_v<midi2::ump::stream::function_block_name_notification>;
  for_each_text_chunk<max_size>(function_block_name, [this](stream_format const format, text_chunk<max_size> const& c) {
    this->send(midi2::ump::stream::function_block_name_notification{}
                   .format(std::to_underlying(format))
                   .block_num(function_block_number)
                   .name(c));
  });
}

// MIDI-CI
// ~~~~~~~

// The fields that the device's Discovery and Reply to Discovery messages share.
constexpr auto ci_manufacturer =
    std::array{midi2::ci::b7{manufacturer_id[0]}, midi2::ci::b7{manufacturer_id[1]}, midi2::ci::b7{manufacturer_id[2]}};
constexpr auto ci_version = std::array{midi2::ci::b7{software_revision[0]}, midi2::ci::b7{software_revision[1]},
                                       midi2::ci::b7{software_revision[2]}, midi2::ci::b7{software_revision[3]}};
// Bits of the capability inquiry category: 0x04 Profile Configuration, 0x08 Property Exchange.
constexpr auto ci_capabilities = 0x0C_b7;

void device::ci_discovery(midi2::ci::header const& header, midi2::ci::discovery const& discovery) {
  std::printf("MIDI-CI Discovery: from MUID 0x%07" PRIX32 ", CI version 0x%02X\n", header.remote_muid.get(),
              static_cast<unsigned>(header.version.get()));
  if (header.remote_muid == muid_) {
    // Another device is using this device's MUID. Resolve the collision as M2-101 section 5.9.1 option B describes:
    // invalidate the duplicated MUID (so that the other device changes its MUID too), then change this one.
    std::printf("MUID collision: invalidating the duplicated MUID\n");
    this->broadcast_ci(midi2::ci::invalidate_muid{.target_muid = muid_});
    this->change_muid();
    return;
  }
  this->record_peer_sysex_size(header.remote_muid, discovery.max_sysex_size);
  this->send_ci(header, function_block_device_id,
                midi2::ci::discovery_reply{
                    .manufacturer = ci_manufacturer,
                    .family = 0_b14,
                    .model = 0_b14,
                    .version = ci_version,
                    .capability = ci_capabilities,
                    .max_sysex_size = midi2::ci::b28{max_sysex_size},
                    .output_path_id = discovery.output_path_id,
                    .function_block = midi2::ci::b7{function_block_number},
                });
}

void device::ci_discovery_reply(midi2::ci::header const& header, midi2::ci::discovery_reply const& reply) {
  std::printf("MIDI-CI Reply to Discovery: from MUID 0x%07" PRIX32 "\n", header.remote_muid.get());
  this->record_peer_sysex_size(header.remote_muid, reply.max_sysex_size);
}

void device::ci_invalidate_muid(midi2::ci::header const& header, midi2::ci::invalidate_muid const& invalidate) {
  std::printf("MIDI-CI Invalidate MUID: from MUID 0x%07" PRIX32 ", target MUID 0x%07" PRIX32 "\n",
              header.remote_muid.get(), invalidate.target_muid.get());
  // The only thing that the device remembers about another device is the size of the largest System Exclusive message
  // it can receive, and each of the device's transactions is a single request and reply. An Invalidate MUID message
  // for another device therefore needs only that size to be forgotten. One for this device means that it must change
  // its MUID (M2-101 section 5.9). No reply is sent.
  if (invalidate.target_muid == muid_) {
    this->change_muid();
  } else {
    peer_sysex_sizes_.erase(invalidate.target_muid.get());
  }
}

// Remembers the Receivable Maximum SysEx Message Size reported by another device.
void device::record_peer_sysex_size(midi2::ci::muid const peer, midi2::ci::b28 const size) {
  auto value = std::size_t{size.get()};
  if (value < min_sysex_size) {
    // A device may not report a size smaller than the minimum, so a smaller one is a mistake. Rather than make it
    // impossible to send anything to the device, assume the minimum.
    std::printf("  MUID 0x%07" PRIX32 " reports a maximum SysEx size of %zu bytes: assuming %zu\n", peer.get(), value,
                min_sysex_size);
    value = min_sysex_size;
  }
  peer_sysex_sizes_.access(peer.get(), [value](std::uint32_t, std::size_t) { return value; }) = value;
}

// Returns the size of the largest System Exclusive message that may be sent to another device.
std::size_t device::peer_sysex_size(midi2::ci::muid const peer) {
  if constexpr (peer_sysex_size_override != 0) {
    return peer_sysex_size_override;
  }
  if (!peer_sysex_sizes_.contains(peer.get())) {
    return min_sysex_size;
  }
  return peer_sysex_sizes_.access(peer.get(), [](std::uint32_t, std::size_t) { return min_sysex_size; });
}

// Replaces the device's MUID with a new one and broadcasts a Discovery message so that other devices can connect to
// the device again (M2-101 section 5.9).
void device::change_muid() {
  muid_ = make_muid(muid_);
  std::printf("New MUID 0x%07" PRIX32 "\n", muid_.get());
  this->send_discovery();
}

void device::send_discovery() const {
  this->broadcast_ci(midi2::ci::discovery{
      .manufacturer = ci_manufacturer,
      .family = 0_b14,
      .model = 0_b14,
      .version = ci_version,
      .capability = ci_capabilities,
      .max_sysex_size = midi2::ci::b28{max_sysex_size},
      .output_path_id = 0_b7,
  });
}

void device::ci_endpoint(midi2::ci::header const& header, midi2::ci::endpoint const& endpoint) const {
  std::printf("MIDI-CI Inquiry: Endpoint: status=0x%02X\n", static_cast<unsigned>(endpoint.status.get()));
  // Status 0x00 asks for the Product Instance Id.
  if (endpoint.status != 0_b7) {
    return;
  }
  this->send_ci(header, function_block_device_id,
                midi2::ci::endpoint_reply{.status = 0_b7, .information = ci_product_instance_id_});
}

void device::ci_profile_inquiry(midi2::ci::header const& header) const {
  std::printf("MIDI-CI Profile Inquiry: device ID 0x%02X\n", static_cast<unsigned>(header.device_id.get()));
  // The device has no profiles.
  this->send_ci(header, header.device_id, midi2::ci::profile_configuration::inquiry_reply{});
}

void device::ci_pe_capabilities(midi2::ci::header const& header) const {
  std::printf("MIDI-CI Property Exchange Capabilities\n");
  this->send_ci(header, function_block_device_id,
                midi2::ci::property_exchange::capabilities_reply{
                    .num_simultaneous = 1_b7,
                    .major_version = 0_b7,
                    .minor_version = 0_b7,
                });
}

void device::ci_pe_get(midi2::ci::header const& header, midi2::ci::property_exchange::get const& get) {
  std::printf("MIDI-CI Property Exchange Get: %.*s\n", static_cast<int>(get.header.size()), get.header.data());

  auto reply_header = status_ok_json;
  auto data = std::string_view{};
  if (auto const resource = resource_name(get.header); !resource) {
    std::printf("  Bad request: %s\n", resource.error().c_str());
    reply_header = status_bad_request_json;
  } else if (*resource == u8"ResourceList") {
    data = resource_list_json;
  } else if (*resource == u8"DeviceInfo") {
    data = device_info_json;
  } else {
    reply_header = status_not_found_json;
  }
  this->send_pe_get_reply(header, get.request, reply_header, data);
}

// Sends a Reply to Property Exchange Get Inquiry. If the reply would be larger than the requesting device can receive,
// the data is split into chunks, each sent as a message of its own. Only the first chunk carries the reply header
// (M2-101 section 8.3).
void device::send_pe_get_reply(midi2::ci::header const& request, midi2::ci::b7 const request_id,
                               std::string_view const reply_header, std::string_view const data) {
  using midi2::ci::property_exchange::get_reply;
  auto const make_reply = [request_id](std::string_view const header, std::string_view const chunk_data,
                                       midi2::ci::property_exchange::chunk_info const& chunk) {
    return get_reply{
        .chunk = chunk,
        .request = request_id,
        .header = std::span{header.data(), header.size()},
        .data = std::as_bytes(std::span{chunk_data.data(), chunk_data.size()}),
    };
  };
  // The size of a reply carrying no data, with and without the header. The size of a message doesn't depend on the
  // values of its header fields, so the request's header stands in for the reply's.
  auto const first_overhead = ci_message_size(request, make_reply(reply_header, {}, {}));
  auto const rest_overhead = ci_message_size(request, make_reply({}, {}, {}));
  if (!first_overhead || !rest_overhead) {
    std::printf("MIDI-CI message is not defined for this version\n");
    return;
  }
  auto const limit = this->peer_sysex_size(request.remote_muid);
  if (*first_overhead >= limit) {
    std::printf("The reply to MUID 0x%07" PRIX32 " cannot fit in its maximum SysEx size of %zu bytes\n",
                request.remote_muid.get(), limit);
    return;
  }
  // The number of data bytes that fit in the first chunk and in each of the others.
  auto const first_room = limit - *first_overhead;
  auto const rest_room = limit - *rest_overhead;
  auto const chunks =
      data.size() <= first_room ? std::size_t{1} : 1U + ((data.size() - first_room + rest_room - 1U) / rest_room);
  constexpr auto max_chunks = std::size_t{0x3FFF};  // The largest 14-bit value.
  if (chunks > max_chunks) {
    std::printf("The reply to MUID 0x%07" PRIX32 " needs too many chunks (%zu)\n", request.remote_muid.get(), chunks);
    return;
  }
  if (chunks > 1) {
    std::printf("  Sending %zu bytes of data in %zu chunks (MUID 0x%07" PRIX32 " accepts at most %zu bytes)\n",
                data.size(), chunks, request.remote_muid.get(), limit);
  }

  auto remaining = data;
  for (auto number = std::size_t{1}; number <= chunks; ++number) {
    auto const room = number == 1 ? first_room : rest_room;
    auto const piece = remaining.substr(0, room);
    remaining.remove_prefix(piece.size());
    this->send_ci(request, function_block_device_id,
                  make_reply(number == 1 ? reply_header : std::string_view{}, piece,
                             {.number_of_chunks = midi2::ci::b14{chunks}, .chunk_number = midi2::ci::b14{number}}));
  }
}

// The on-board LED flashes until the USB host configures the device, then stays lit. Boards whose LED is not driven
// by a GPIO pin (such as the Pico W) have no indicator.
#ifdef PICO_DEFAULT_LED_PIN
void led_init() {
  gpio_init(PICO_DEFAULT_LED_PIN);
  gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
}
void led_task() {
  constexpr auto flash_interval_ms = std::uint32_t{250};
  static auto next_toggle = make_timeout_time_ms(flash_interval_ms);
  if (tud_ump_n_mounted(0)) {
    gpio_put(PICO_DEFAULT_LED_PIN, true);
  } else if (time_reached(next_toggle)) {
    gpio_xor_mask(1U << PICO_DEFAULT_LED_PIN);
    next_toggle = make_timeout_time_ms(flash_interval_ms);
  }
}
#else
void led_init() {
  // The board has no LED driven by a GPIO pin.
}
void led_task() {
  // The board has no LED driven by a GPIO pin.
}
#endif  // PICO_DEFAULT_LED_PIN

// The device. It is too large to be held on the stack.
device* the_device = nullptr;

}  // end anonymous namespace

// TinyUSB and tusb_ump callbacks
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// These functions have C linkage and are called by tud_task().

void tud_mount_cb() {
  std::printf("USB configured by the host\n");
}
void tud_umount_cb() {
  std::printf("USB disconnected\n");
}
void tud_ump_set_itf_cb(std::uint8_t const itf, std::uint8_t const alt) {
  (void)itf;  // There is just one MIDI Streaming interface.
  if (the_device != nullptr) {
    the_device->set_alternate_setting(alt);
  }
}

int main() {
  stdio_init_all();
  led_init();

  static device dev{make_muid()};
  the_device = &dev;
  tusb_init();

  std::printf("\"%.*s\" is ready (MUID 0x%07" PRIX32
              ", Product Instance Id %.*s). Type 'd' to turn debug logging %s.\n",
              static_cast<int>(pico_device::endpoint_name.size()), pico_device::endpoint_name.data(), dev.muid().get(),
              static_cast<int>(dev.product_instance_id().size()), dev.product_instance_id().data(),
              debug_at_start ? "off" : "on");

  for (;;) {
    tud_task();
    dev.poll();
    led_task();
  }
}
