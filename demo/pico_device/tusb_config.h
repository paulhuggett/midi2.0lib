//===-- TinyUSB configuration for the Pico demo -------------------------------*- C++ -*-===//
//
// midi2 library under the MIT license.
// See https://github.com/paulhuggett/AM_MIDI2.0Lib/blob/main/LICENSE for license information.
//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
//===------------------------------------------------------------------------------------===//

// TinyUSB reads this file (by name) to learn which device classes to build. The device has a single USB MIDI 2.0
// interface, implemented by the tusb_ump class driver (https://github.com/midi2-dev/tusb_ump) rather than by one of
// TinyUSB's own classes.

#ifndef MIDI2_DEMO_PICO_DEVICE_TUSB_CONFIG_H
#define MIDI2_DEMO_PICO_DEVICE_TUSB_CONFIG_H

// The Pico SDK's tinyusb_device target defines CFG_TUSB_MCU and CFG_TUSB_OS.
#ifndef CFG_TUSB_MCU
#error "CFG_TUSB_MCU must be defined"
#endif

#define CFG_TUD_ENABLED 1
#define CFG_TUSB_RHPORT0_MODE (OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)

#define CFG_TUSB_MEM_SECTION
#define CFG_TUSB_MEM_ALIGN __attribute__((aligned(4)))

#define CFG_TUD_ENDPOINT0_SIZE 64

// None of TinyUSB's own classes are used.
#define CFG_TUD_CDC 0
#define CFG_TUD_MSC 0
#define CFG_TUD_HID 0
#define CFG_TUD_MIDI 0
#define CFG_TUD_VENDOR 0

// One tusb_ump interface. Its FIFO sizes are in bytes and must be multiples of 4 (one UMP word). The transmit FIFO is
// large enough to hold a Property Exchange reply of the largest size that the device sends: when it is full, the
// device waits for the host to read from it.
#define CFG_TUD_UMP 1
#define CFG_TUD_UMP_RX_BUFSIZE 512
#define CFG_TUD_UMP_TX_BUFSIZE 1024

#endif  // MIDI2_DEMO_PICO_DEVICE_TUSB_CONFIG_H
