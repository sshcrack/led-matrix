#pragma once
// Halo UART protocol: the one definition shared by the daemon (encoder) and
// the Pro Micro firmware (parser). Plain C++ with no STL and no exceptions so
// it also compiles for the ATmega32U4; tests/halo_smoke.cpp runs this very
// parser against fixtures and garbage.
//
// One-way, Pi -> Pro Micro, 115200 8N1. Two versions share the sync bytes; the
// firmware accepts both, older firmware drops version 2.
//
// Version 1:
//   0xA5 0x5A  LEN  PAYLOAD[LEN]  CRC8
//   PAYLOAD = 1 BRIGHTNESS(0..255) LED_COUNT(1..200) ZONES(1..16) ZONES x (R G B)
//   LEN     = 4 + 3*ZONES      (7..52)
//   CRC8    = CRC-8 (poly 0x07, init 0x00, no reflection) over LEN and PAYLOAD
//
// Version 2:
//   0xA5 0x5A  LEN  PAYLOAD[LEN]  CRC16(high byte first)
//   PAYLOAD = 2 TYPE BODY
//   CRC16   = CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) over LEN and PAYLOAD
//   TYPE 1 colours: BRIGHTNESS LED_COUNT COUNT(1..60) FORMAT FADE QUIET COUNT x (R G B)
//     FORMAT 0: channel is linear light. FORMAT 1: channel is the square root of
//     the light, which gives dark colours fine steps in the same 8 bits.
//     FADE: time to reach these colours, in 10 ms. QUIET: the sender stays silent
//     for this many ms after the frame, so the firmware may update the strip.
//   TYPE 2 config: FAILSAFE(100 ms, at least 5) MAX_CURRENT(100 mA) ORDER(0 GRB, 1 RGB)
//     Lost at power-off. The current limit can only lower the built-in one.
//   TYPE 3 status: no body. Shows firmware version and link errors on the strip.
//   Receivers ignore unknown types and extra bytes at the end of a body, so both
//   can be added later. Send types 2 and 3 before a colour frame, never in its
//   QUIET time.
//
// Colours are spaced evenly around the LED loop, starting at LED 0; the firmware
// interpolates between neighbours (the last one blends into the first). With
// COUNT = LED_COUNT every LED has its own colour.
#include <stddef.h>
#include <stdint.h>

namespace Halo {

constexpr uint8_t kSync0 = 0xA5;
constexpr uint8_t kSync1 = 0x5A;
constexpr uint8_t kVersion = 1;
constexpr uint8_t kMaxZones = 16;
constexpr uint8_t kMaxLeds = 200;
constexpr uint8_t kHeaderBytes = 4;                        // version, brightness, led count, zones
constexpr uint8_t kMaxLen = kHeaderBytes + 3 * kMaxZones;  // 52
constexpr uint8_t kMaxFrameBytes = 2 + 1 + kMaxLen + 1;    // 56
constexpr uint32_t kBaud = 115200;

constexpr uint8_t kVersion2 = 2;
constexpr uint8_t kMaxColors = 60;                                // limited by the Pro Micro's 2.5 kB of RAM
constexpr uint8_t kColorHeaderBytes = 8;                          // version, type, and the six fields before the colours
constexpr uint8_t kMaxLen2 = kColorHeaderBytes + 3 * kMaxColors;  // 188
constexpr uint8_t kMaxFrameBytes2 = 2 + 1 + kMaxLen2 + 2;         // 193

enum MessageType : uint8_t { kColors = 1, kConfig = 2, kStatus = 3 };
enum ColorFormat : uint8_t { kLinear = 0, kSquareRoot = 1 };

inline uint8_t crc8(const uint8_t* data, size_t n, uint8_t crc = 0)
{
    for (size_t i = 0; i < n; ++i) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; ++b) crc = (crc & 0x80) ? uint8_t((crc << 1) ^ 0x07) : uint8_t(crc << 1);
    }
    return crc;
}

inline uint16_t crc16(const uint8_t* data, size_t n)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < n; ++i) {
        crc ^= uint16_t(uint16_t(data[i]) << 8);
        for (uint8_t b = 0; b < 8; ++b) crc = (crc & 0x8000) ? uint16_t((crc << 1) ^ 0x1021) : uint16_t(crc << 1);
    }
    return crc;
}

/// A received message. `rgb` points into the parser and is valid until the next feed().
struct Frame {
    uint8_t version = 0;
    uint8_t type = kColors;
    uint8_t brightness = 0;
    uint8_t led_count = 0;
    uint8_t zones = 0;  // number of colours
    uint8_t format = kLinear;
    uint8_t fade = 0;   // 10 ms
    uint8_t quiet = 0;  // ms
    const uint8_t* rgb = nullptr;
    // kConfig
    uint8_t failsafe = 0;     // 100 ms
    uint8_t max_current = 0;  // 100 mA
    uint8_t order = 0;
};

/// Writes one frame to `out` (at least kMaxFrameBytes). Returns its size, or 0
/// when the arguments are out of range.
inline size_t encode(uint8_t* out, uint8_t brightness, uint8_t led_count, uint8_t zones, const uint8_t* rgb)
{
    if (zones < 1 || zones > kMaxZones || led_count < 1 || led_count > kMaxLeds)
        return 0;
    const uint8_t len = uint8_t(kHeaderBytes + 3 * zones);
    out[0] = kSync0;
    out[1] = kSync1;
    out[2] = len;
    out[3] = kVersion;
    out[4] = brightness;
    out[5] = led_count;
    out[6] = zones;
    for (size_t i = 0; i < size_t(3) * zones; ++i) out[7 + i] = rgb[i];
    out[3 + len] = crc8(out + 2, size_t(len) + 1);
    return size_t(4) + len;
}

/// Wraps a version 2 payload already placed at out + 3. Returns the frame size.
inline size_t finish_v2(uint8_t* out, uint8_t len)
{
    out[0] = kSync0;
    out[1] = kSync1;
    out[2] = len;
    const uint16_t crc = crc16(out + 2, size_t(len) + 1);
    out[3 + len] = uint8_t(crc >> 8);
    out[4 + len] = uint8_t(crc);
    return size_t(5) + len;
}

/// Version 2 colour frame, at most kMaxFrameBytes2 bytes. Returns 0 when out of range.
inline size_t encode_colors(uint8_t* out, uint8_t brightness, uint8_t led_count, uint8_t count, ColorFormat format, uint8_t fade,
                            uint8_t quiet, const uint8_t* rgb)
{
    if (count < 1 || count > kMaxColors || led_count < 1 || led_count > kMaxLeds)
        return 0;
    const uint8_t head[kColorHeaderBytes] = {kVersion2, kColors, brightness, led_count, count, format, fade, quiet};
    for (uint8_t i = 0; i < kColorHeaderBytes; ++i) out[3 + i] = head[i];
    for (size_t i = 0; i < size_t(3) * count; ++i) out[3 + kColorHeaderBytes + i] = rgb[i];
    return finish_v2(out, uint8_t(kColorHeaderBytes + 3 * count));
}

inline size_t encode_config(uint8_t* out, uint8_t failsafe, uint8_t max_current, uint8_t order)
{
    const uint8_t body[] = {kVersion2, kConfig, failsafe, max_current, order};
    for (uint8_t i = 0; i < sizeof(body); ++i) out[3 + i] = body[i];
    return finish_v2(out, sizeof(body));
}

inline size_t encode_status(uint8_t* out)
{
    out[3] = kVersion2;
    out[4] = kStatus;
    return finish_v2(out, 2);
}

/// Byte-at-a-time parser. Any garbage, truncated frame or bad checksum is
/// dropped and the parser re-synchronises on the next sync pair, even when it
/// sits inside the bytes of a failed frame.
class Parser {
public:
    /// Feed one received byte. True when `frame` now holds a new, valid message.
    bool feed(uint8_t byte)
    {
        drop(done_);
        done_ = 0;
        if (n_ == sizeof(buf_))
            drop(1);  // cannot happen after a rescan; defensive
        buf_[n_++] = byte;
        return scan();
    }

    void reset() { n_ = done_ = 0; }
    /// Bytes buffered for a frame that is not complete yet.
    size_t pending() const { return n_ - done_; }
    /// Complete frames dropped for a bad checksum or header (stops at 65535).
    uint16_t errors() const { return errors_; }

    Frame frame;

private:
    void drop(size_t k)
    {
        if (k == 0)
            return;
        if (k >= n_) {
            n_ = 0;
            return;
        }
        for (size_t i = 0; i + k < n_; ++i) buf_[i] = buf_[i + k];
        n_ -= k;
    }

    static bool length_ok(uint8_t version, uint8_t len)
    {
        if (version == kVersion)
            return len >= kHeaderBytes + 3 && len <= kMaxLen && (len - kHeaderBytes) % 3 == 0;
        return version == kVersion2 && len >= 2 && len <= kMaxLen2;
    }

    bool decode_v1(uint8_t len)
    {
        if (crc8(buf_ + 2, size_t(len) + 1) != buf_[3 + len] || buf_[5] < 1 || buf_[5] > kMaxLeds || buf_[6] != (len - kHeaderBytes) / 3)
            return false;
        frame = Frame{};
        frame.version = kVersion;
        frame.brightness = buf_[4];
        frame.led_count = buf_[5];
        frame.zones = buf_[6];
        frame.rgb = buf_ + 7;
        return true;
    }

    bool decode_v2(uint8_t len)
    {
        const uint16_t crc = crc16(buf_ + 2, size_t(len) + 1);
        if (buf_[3 + len] != uint8_t(crc >> 8) || buf_[4 + len] != uint8_t(crc))
            return false;
        const uint8_t* body = buf_ + 5;
        frame = Frame{};
        frame.version = kVersion2;
        frame.type = buf_[4];
        if (frame.type == kColors) {
            if (len < kColorHeaderBytes || body[1] < 1 || body[1] > kMaxLeds || body[2] < 1 || body[2] > kMaxColors ||
                len < kColorHeaderBytes + 3 * body[2])
                return false;
            frame.brightness = body[0];
            frame.led_count = body[1];
            frame.zones = body[2];
            frame.format = body[3];
            frame.fade = body[4];
            frame.quiet = body[5];
            frame.rgb = body + 6;
        }
        else if (frame.type == kConfig) {
            if (len < 5)
                return false;
            frame.failsafe = body[0];
            frame.max_current = body[1];
            frame.order = body[2];
        }
        return true;
    }

    bool scan()
    {
        for (;;) {
            // Align on the sync pair.
            while (n_ > 0 && buf_[0] != kSync0) drop(1);
            if (n_ >= 2 && buf_[1] != kSync1) {
                drop(1);
                continue;
            }
            if (n_ < 4)
                return false;
            const uint8_t len = buf_[2], version = buf_[3];
            if (!length_ok(version, len)) {
                drop(1);
                continue;
            }
            const size_t total = size_t(version == kVersion ? 4 : 5) + len;
            if (n_ < total)
                return false;
            if (!(version == kVersion ? decode_v1(len) : decode_v2(len))) {
                if (errors_ != 0xFFFF)
                    ++errors_;
                drop(1);
                continue;
            }
            done_ = uint8_t(total);  // removed by the next feed(), so frame.rgb stays valid
            return true;
        }
    }

    uint8_t buf_[kMaxFrameBytes2] = {};
    uint8_t n_ = 0, done_ = 0;
    uint16_t errors_ = 0;
};

}  // namespace Halo
