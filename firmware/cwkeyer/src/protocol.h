// The protocol between keyer and PC (StyXmtr, LogRunner) over USB CDC.
//
// This is the original. StyXmtr includes the file directly
// (src/device/cwkeyer.cpp). MIRRORED in LogRunner
// src/logrunner/cwkey/protocol.py - its tests/test_cwkey_protocol.py reads
// this file from ../StyXmtr and compares every constant. Whoever changes
// something here changes it there too.
//
// A frame: SOF, type, length, payload, CRC-8 (polynomial 0x07, init 0x00)
// over type, length and payload. Numbers little-endian. After a corrupted
// frame the receiver searches for the next SOF and continues checking.
//
// The keyer sends edges, not states: each edge carries the time in
// microseconds on the keyer's clock. The remote side plays them back later
// with a fixed delay - this keeps the shape of the characters intact, no
// matter how much the link in between stutters.
#pragma once
#include <stdint.h>

namespace proto {

constexpr uint8_t SOF = 0xA5;
constexpr uint8_t VERSION = 1;
constexpr uint8_t MAX_PAYLOAD = 32;

// Keyer -> PC
constexpr uint8_t MSG_HELLO = 0x01;      // version u8, fw_major u8, fw_minor u8
constexpr uint8_t MSG_KEY = 0x02;        // seq u16, state u8, t_us u32
constexpr uint8_t MSG_HEARTBEAT = 0x03;  // seq u16 (last edge), state u8, t_us u32
constexpr uint8_t MSG_CONFIG = 0x04;     // settings, CONFIG_SIZE bytes

// PC -> Keyer
constexpr uint8_t MSG_SET_CONFIG = 0x81; // settings, CONFIG_SIZE bytes
constexpr uint8_t MSG_QUERY = 0x82;      // empty; reply HELLO and CONFIG

constexpr uint8_t KEY_PAYLOAD = 7;
constexpr uint8_t CONFIG_SIZE = 8;
// mode u8, wpm u8, weight u8, flags u8, tone_hz u16, volume u8, reserved u8

constexpr uint8_t MODE_STRAIGHT = 0;
constexpr uint8_t MODE_IAMBIC_A = 1;
constexpr uint8_t MODE_IAMBIC_B = 2;
constexpr uint8_t MODE_BUG = 3;

constexpr uint8_t FLAG_REVERSE = 0x01;   // paddles swapped
constexpr uint8_t FLAG_SIDETONE = 0x02;  // sidetone on

constexpr uint8_t WPM_MIN = 5, WPM_MAX = 60;
constexpr uint8_t WEIGHT_MIN = 25, WEIGHT_MAX = 75;  // 50 = 1:1
constexpr uint16_t TONE_MIN = 300, TONE_MAX = 1200;
constexpr uint8_t VOLUME_MAX = 100;

constexpr uint32_t HEARTBEAT_MS = 100;

inline uint8_t crc8(const uint8_t *data, uint8_t len, uint8_t crc = 0) {
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
    }
    return crc;
}

}  // namespace proto
