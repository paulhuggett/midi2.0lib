//===-- Demo Pico Device: USB descriptors -------------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// The USB descriptors of the Pico demo device. The device has one configuration with an Audio Control interface and a
// MIDI Streaming interface, as the USB Device Class Definition for MIDI Devices, Release 2.0, describes:
//
// - Alternate setting 0 is a USB MIDI 1.0 interface with one cable, for hosts that do not support USB MIDI 2.0.
// - Alternate setting 1 carries Universal MIDI Packets. Its endpoints refer to a single bidirectional Group Terminal
//   Block which spans the function block's group. A host reads the Group Terminal Block descriptor with a
//   class-specific request.
//
// The tusb_ump class driver selects between the alternate settings: the application always sends and receives UMP.
//
// An Interface Association Descriptor groups the two interfaces. Without it, TinyUSB gives the class driver only the
// first (Audio Control) interface, and stalls the host's requests to the MIDI Streaming interface: a host which asks
// for alternate setting 1 or for the Group Terminal Block descriptor is refused and falls back to USB MIDI 1.0.

#include "pico_device.hpp"

// Pico SDK
#include <pico/unique_id.h>
// TinyUSB and tusb_ump
#include <tusb.h>
#include <ump_device.h>

// Standard library
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace {

// USB VID 0xCAFE is TinyUSB's example vendor ID. It must not be used by a commercial product.
constexpr auto usb_vid = std::uint16_t{0xCAFE};
constexpr auto usb_pid = std::uint16_t{0x4D32};

// String descriptor indices.
enum class string : std::uint8_t {
  language = 0,
  manufacturer = 1,
  product = 2,
  serial = 3,
  block = 4,
};

// Interface numbers.
enum class itf_num : std::uint8_t {
  audio_control = 0,
  midi_streaming = 1,
  total = 2,
};

// The jacks of alternate setting 0, laid out as TinyUSB's MIDI class lays out one cable: data from the host arrives
// at the embedded IN jack, which is connected to an external OUT jack; data to the host leaves from the embedded OUT
// jack, which is connected to an external IN jack.
enum class jack : std::uint8_t {
  embedded_in = 1,
  external_in = 2,
  embedded_out = 3,
  external_out = 4,
};

constexpr auto group_terminal_block_id = std::uint8_t{1};
constexpr auto endpoint_number = std::uint8_t{0x01};
constexpr auto endpoint_size = std::uint16_t{64};

// Class-specific descriptor types and subtypes (USB Device Class Definition for MIDI Devices, Release 2.0, appendix
// A).
constexpr auto cs_interface = std::uint8_t{0x24};
constexpr auto cs_endpoint = std::uint8_t{0x25};
constexpr auto cs_gr_trm_block = std::uint8_t{0x26};
constexpr auto ms_header = std::uint8_t{0x01};
constexpr auto midi_in_jack = std::uint8_t{0x02};
constexpr auto midi_out_jack = std::uint8_t{0x03};
constexpr auto ms_general = std::uint8_t{0x01};
constexpr auto ms_general_2_0 = std::uint8_t{0x02};
constexpr auto gr_trm_block_header = std::uint8_t{0x01};
constexpr auto gr_trm_block = std::uint8_t{0x02};
constexpr auto jack_embedded = std::uint8_t{0x01};
constexpr auto jack_external = std::uint8_t{0x02};
constexpr auto audio_subclass_control = std::uint8_t{0x01};
constexpr auto audio_subclass_midi_streaming = std::uint8_t{0x03};

// The lengths of the parts of the configuration descriptor.
constexpr auto ms_jacks_length = std::uint16_t{6 + 6 + 9 + 9};
constexpr auto alt0_length = std::uint16_t{9 + 7 + ms_jacks_length + 7 + 5 + 7 + 5};
constexpr auto alt1_length = std::uint16_t{9 + 7 + 7 + 5 + 7 + 5};
constexpr auto configuration_length = std::uint16_t{9 + 8 + 9 + 9 + alt0_length + alt1_length};

constexpr auto device_descriptor = tusb_desc_device_t{
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    // The class is given by each interface. A device with an Interface Association Descriptor uses these codes.
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = usb_vid,
    .idProduct = usb_pid,
    .bcdDevice = 0x0100,
    .iManufacturer = std::to_underlying(string::manufacturer),
    .iProduct = std::to_underlying(string::product),
    .iSerialNumber = std::to_underlying(string::serial),
    .bNumConfigurations = 1,
};

// clang-format would reflow the descriptor tables, which are laid out by hand so that each descriptor can be read.
// clang-format off
constexpr auto configuration_descriptor = std::to_array<std::uint8_t>({
    // Configuration
    9, TUSB_DESC_CONFIGURATION, U16_TO_U8S_LE(configuration_length), std::to_underlying(itf_num::total),
    1,     // bConfigurationValue
    0,     // iConfiguration
    0x80,  // bmAttributes: bus powered
    50,    // bMaxPower: 100mA

    // Interface Association: the Audio Control and MIDI Streaming interfaces are one function
    8, TUSB_DESC_INTERFACE_ASSOCIATION, std::to_underlying(itf_num::audio_control) /*bFirstInterface*/,
    std::to_underlying(itf_num::total) /*bInterfaceCount*/, TUSB_CLASS_AUDIO, 0x00 /*bFunctionSubClass*/,
    0x00 /*bFunctionProtocol*/, 0 /*iFunction*/,

    // Audio Control interface (no endpoints)
    9, TUSB_DESC_INTERFACE, std::to_underlying(itf_num::audio_control), 0 /*bAlternateSetting*/, 0 /*bNumEndpoints*/,
    TUSB_CLASS_AUDIO, audio_subclass_control, 0 /*bInterfaceProtocol*/, 0 /*iInterface*/,
    // Class-specific Audio Control interface header
    9, cs_interface, ms_header, U16_TO_U8S_LE(0x0100) /*bcdADC*/, U16_TO_U8S_LE(9) /*wTotalLength*/,
    1 /*bInCollection*/, std::to_underlying(itf_num::midi_streaming),

    // MIDI Streaming interface, alternate setting 0: USB MIDI 1.0
    9, TUSB_DESC_INTERFACE, std::to_underlying(itf_num::midi_streaming), 0 /*bAlternateSetting*/, 2 /*bNumEndpoints*/,
    TUSB_CLASS_AUDIO, audio_subclass_midi_streaming, 0 /*bInterfaceProtocol*/, 0 /*iInterface*/,
    // Class-specific MIDI Streaming interface header
    7, cs_interface, ms_header, U16_TO_U8S_LE(0x0100) /*bcdMSC*/, U16_TO_U8S_LE(7 + ms_jacks_length),
    // Jacks
    6, cs_interface, midi_in_jack, jack_embedded, std::to_underlying(jack::embedded_in), 0 /*iJack*/,
    6, cs_interface, midi_in_jack, jack_external, std::to_underlying(jack::external_in), 0 /*iJack*/,
    9, cs_interface, midi_out_jack, jack_embedded, std::to_underlying(jack::embedded_out), 1 /*bNrInputPins*/,
    std::to_underlying(jack::external_in), 1 /*baSourcePin*/, 0 /*iJack*/,
    9, cs_interface, midi_out_jack, jack_external, std::to_underlying(jack::external_out), 1 /*bNrInputPins*/,
    std::to_underlying(jack::embedded_in), 1 /*baSourcePin*/, 0 /*iJack*/,
    // Bulk OUT endpoint, which feeds the embedded IN jack
    7, TUSB_DESC_ENDPOINT, endpoint_number, TUSB_XFER_BULK, U16_TO_U8S_LE(endpoint_size), 0 /*bInterval*/,
    5, cs_endpoint, ms_general, 1 /*bNumEmbMIDIJack*/, std::to_underlying(jack::embedded_in),
    // Bulk IN endpoint, which is fed by the embedded OUT jack
    7, TUSB_DESC_ENDPOINT, TUSB_DIR_IN_MASK | endpoint_number, TUSB_XFER_BULK, U16_TO_U8S_LE(endpoint_size),
    0 /*bInterval*/,
    5, cs_endpoint, ms_general, 1 /*bNumEmbMIDIJack*/, std::to_underlying(jack::embedded_out),

    // MIDI Streaming interface, alternate setting 1: USB MIDI 2.0 (UMP)
    9, TUSB_DESC_INTERFACE, std::to_underlying(itf_num::midi_streaming), 1 /*bAlternateSetting*/, 2 /*bNumEndpoints*/,
    TUSB_CLASS_AUDIO, audio_subclass_midi_streaming, 0 /*bInterfaceProtocol*/, 0 /*iInterface*/,
    // Class-specific MIDI Streaming interface header. A USB MIDI 2.0 interface has no jacks.
    7, cs_interface, ms_header, U16_TO_U8S_LE(0x0200) /*bcdMSC*/, U16_TO_U8S_LE(7) /*wTotalLength*/,
    // Bulk OUT endpoint, which carries the Group Terminal Block's input
    7, TUSB_DESC_ENDPOINT, endpoint_number, TUSB_XFER_BULK, U16_TO_U8S_LE(endpoint_size), 0 /*bInterval*/,
    5, cs_endpoint, ms_general_2_0, 1 /*bNumGrpTrmBlock*/, group_terminal_block_id,
    // Bulk IN endpoint, which carries the Group Terminal Block's output
    7, TUSB_DESC_ENDPOINT, TUSB_DIR_IN_MASK | endpoint_number, TUSB_XFER_BULK, U16_TO_U8S_LE(endpoint_size),
    0 /*bInterval*/,
    5, cs_endpoint, ms_general_2_0, 1 /*bNumGrpTrmBlock*/, group_terminal_block_id,
});
static_assert(configuration_descriptor.size() == configuration_length);

// The Group Terminal Block descriptor, which a host reads with a class-specific request. It describes the same group as
// the function block.
constexpr auto group_terminal_block_length = std::uint16_t{5 + 13};
constexpr auto midi2_protocol = std::uint8_t{0x11};  // MIDI 2.0 Protocol without JR timestamps
constexpr auto group_terminal_block_descriptor = std::to_array<std::uint8_t>({
    // Header
    5, cs_gr_trm_block, gr_trm_block_header, U16_TO_U8S_LE(group_terminal_block_length),
    // Group Terminal Block
    13, cs_gr_trm_block, gr_trm_block, group_terminal_block_id,
    0x00,  // bGrpTrmBlkType: bidirectional
    pico_device::function_block_group,
    1,  // nNumGroupTrm
    std::to_underlying(string::block), midi2_protocol,
    U16_TO_U8S_LE(0),  // wMaxInputBandwidth: unknown
    U16_TO_U8S_LE(0),  // wMaxOutputBandwidth: unknown
});
// clang-format on
static_assert(group_terminal_block_descriptor.size() == group_terminal_block_length);

// The longest string, in UTF-16 code units, that the device reports. Longer strings are truncated.
constexpr auto max_string_length = std::size_t{31};
// The string descriptor most recently requested. TinyUSB sends it after tud_descriptor_string_cb() returns.
std::array<std::uint16_t, max_string_length + 1> string_descriptor{};

}  // end anonymous namespace

// TinyUSB callbacks
// ~~~~~~~~~~~~~~~~~
// TinyUSB declares these functions with C linkage.

std::uint8_t const* tud_descriptor_device_cb() {
  return reinterpret_cast<std::uint8_t const*>(&device_descriptor);
}

std::uint8_t const* tud_descriptor_configuration_cb(std::uint8_t const index) {
  (void)index;  // There is just one configuration.
  return configuration_descriptor.data();
}

std::uint16_t const* tud_descriptor_string_cb(std::uint8_t const index, std::uint16_t const langid) {
  (void)langid;
  // The serial number is the board's unique ID: 16 hexadecimal digits.
  std::array<char, (2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES) + 1> serial{};
  auto text = std::string_view{};
  switch (static_cast<string>(index)) {
  case string::language:
    string_descriptor[1] = 0x0409;  // English (United States)
    string_descriptor[0] = static_cast<std::uint16_t>((TUSB_DESC_STRING << 8U) | 4U);
    return string_descriptor.data();
  case string::manufacturer: text = "midi2lib"; break;
  case string::product: text = pico_device::endpoint_name; break;
  case string::serial:
    pico_get_unique_board_id_string(serial.data(), serial.size());
    text = std::string_view{serial.data()};
    break;
  case string::block: text = pico_device::function_block_name; break;
  default: return nullptr;
  }
  text = text.substr(0, max_string_length);
  // The strings are ASCII, so each character is one UTF-16 code unit.
  std::ranges::transform(text, string_descriptor.begin() + 1,
                         [](char const c) { return static_cast<std::uint16_t>(static_cast<unsigned char>(c)); });
  string_descriptor[0] = static_cast<std::uint16_t>((TUSB_DESC_STRING << 8U) | (2U * text.size() + 2U));
  return string_descriptor.data();
}

// tusb_ump calls this function when the host requests a class-specific descriptor from the MIDI Streaming interface.
bool tud_ump_get_req_itf_cb(std::uint8_t const rhport, tusb_control_request_t const* const request) {
  // wValue is 0x26 (CS_GR_TRM_BLOCK) in the high byte and the alternate setting (1) in the low byte.
  constexpr auto group_terminal_block_request = std::uint16_t{(cs_gr_trm_block << 8U) | 0x01U};
  if (request->wValue != group_terminal_block_request) {
    return false;
  }
  auto const length = std::min(request->wLength, group_terminal_block_length);
  // TinyUSB's tud_control_xfer() takes a pointer to non-const data, but doesn't modify it when sending.
  return tud_control_xfer(rhport, request, const_cast<std::uint8_t*>(group_terminal_block_descriptor.data()), length);
}
