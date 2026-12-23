// Rear halo light: UART protocol (the parser the Pro Micro firmware runs),
// edge sampling and smoothing, settings parsing, and the real sender service
// writing into a pseudo-terminal.
#include <fcntl.h>
#include <poll.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "../firmware/halo-pro-micro/src/engine.h"
#include "halo/halo_service.h"
#include "halo/mini_uart.h"
#include "shared/matrix/config/data.h"
#include "shared/matrix/halo/layer.h"
#include "shared/matrix/halo/protocol.h"
#include "shared/matrix/halo/sampler.h"
#include "shared/matrix/halo/settings.h"

using namespace Halo;

namespace {
int failures = 0;
void check(bool ok, const std::string& what)
{
    if (!ok) {
        std::cerr << "FAIL: " << what << '\n';
        ++failures;
    }
}

bool feed_all(Parser& p, const std::vector<std::uint8_t>& bytes, int* valid = nullptr)
{
    bool any = false;
    for (auto b : bytes)
        if (p.feed(b)) {
            any = true;
            if (valid)
                ++*valid;
        }
    return any;
}

void protocol()
{
    const std::uint8_t check_str[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    check(crc8(check_str, 9) == 0xF4, "CRC-8 check value");

    // Fixture computed independently (python) for the firmware/daemon contract.
    const std::vector<std::uint8_t> fixture = {0xA5, 0x5A, 0x0A, 0x01, 0x80, 0x28, 0x02, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x10, 0xDD};
    const std::uint8_t rgb[] = {255, 0, 0, 0, 255, 16};
    std::uint8_t buf[kMaxFrameBytes];
    const size_t n = encode(buf, 128, 40, 2, rgb);
    check(n == fixture.size() && std::memcmp(buf, fixture.data(), n) == 0, "encoder matches fixture");

    Parser p;
    int valid = 0;
    check(feed_all(p, fixture, &valid) && valid == 1, "fixture parses");
    check(p.frame.brightness == 128 && p.frame.led_count == 40 && p.frame.zones == 2 && p.frame.rgb[0] == 255 && p.frame.rgb[4] == 255 &&
              p.frame.rgb[5] == 16,
          "fixture content");

    check(encode(buf, 1, 0, 2, rgb) == 0 && encode(buf, 1, 40, 0, rgb) == 0 && encode(buf, 1, 40, 17, rgb) == 0 &&
              encode(buf, 1, 201, 2, rgb) == 0,
          "encoder rejects out-of-range arguments");

    // Every single-bit corruption of every byte is rejected (CRC + framing).
    int accepted = 0;
    for (size_t i = 0; i < fixture.size(); ++i)
        for (int bit = 0; bit < 8; ++bit) {
            auto bad = fixture;
            bad[i] ^= std::uint8_t(1 << bit);
            Parser q;
            feed_all(q, bad, &accepted);
        }
    check(accepted == 0, "corrupted frames are dropped (accepted " + std::to_string(accepted) + ")");

    // Truncated frame, then a good one: the good one still parses.
    Parser t;
    valid = 0;
    std::vector<std::uint8_t> stream(fixture.begin(), fixture.begin() + 9);
    stream.insert(stream.end(), fixture.begin(), fixture.end());
    feed_all(t, stream, &valid);
    check(valid == 1, "truncated frame followed by a good frame resyncs");

    // Boot noise (console text) around frames never lights anything by itself.
    Parser noise;
    valid = 0;
    std::vector<std::uint8_t> boot;
    for (const char* c = "[    0.000000] Booting Linux on physical CPU 0x0\r\nraspberrypi login: "; *c; ++c)
        boot.push_back(std::uint8_t(*c));
    feed_all(noise, boot, &valid);
    check(valid == 0, "console noise yields no frame");
    boot.insert(boot.end(), fixture.begin(), fixture.end());
    boot.insert(boot.end(), {0xA5, 0xA5, 0x5A, 0x00, 0xFF});
    boot.insert(boot.end(), fixture.begin(), fixture.end());
    feed_all(noise, boot, &valid);
    check(valid == 2, "frames are found between noise and false sync bytes");

    // Pseudo-random garbage with the sync pair sprinkled in never validates.
    unsigned seed = 12345;
    Parser fuzz;
    valid = 0;
    for (int i = 0; i < 200000; ++i) {
        seed = seed * 1103515245u + 12345u;
        std::uint8_t b = std::uint8_t(seed >> 16);
        if ((seed >> 8) % 11 == 0)
            b = kSync0;
        if ((seed >> 8) % 13 == 0)
            b = kSync1;
        if (fuzz.feed(b))
            ++valid;
    }
    // A random 8-bit CRC passes 1/256 of the time, but only for well-formed
    // headers; a handful of accidental frames in 200k bytes is expected, the
    // parser must simply never crash or loop. The checksum is the defence.
    check(valid < 400, "fuzz stays sane (" + std::to_string(valid) + " accidental frames)");

    // A maximum-size frame round-trips.
    std::uint8_t big[3 * kMaxZones];
    for (size_t i = 0; i < sizeof(big); ++i) big[i] = std::uint8_t(i * 5);
    const size_t m = encode(buf, 255, 200, kMaxZones, big);
    check(m == kMaxFrameBytes, "max frame size");
    Parser bp;
    std::vector<std::uint8_t> v(buf, buf + m);
    check(feed_all(bp, v) && bp.frame.zones == kMaxZones && std::memcmp(bp.frame.rgb, big, sizeof(big)) == 0, "max frame round trip");
}

void protocol_v2()
{
    const std::uint8_t check_str[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    check(crc16(check_str, 9) == 0x29B1, "CRC-16 check value");

    std::uint8_t rgb[3 * kMaxColors], buf[kMaxFrameBytes2];
    for (size_t i = 0; i < sizeof(rgb); ++i) rgb[i] = std::uint8_t(i * 7);
    const size_t n = encode_colors(buf, 200, 120, kMaxColors, kSquareRoot, 7, 40, rgb);
    check(n == kMaxFrameBytes2, "largest colour frame");
    const std::vector<std::uint8_t> frame(buf, buf + n);
    Parser p;
    check(feed_all(p, frame) && p.frame.version == 2 && p.frame.brightness == 200 && p.frame.led_count == 120 &&
              p.frame.zones == kMaxColors && p.frame.format == kSquareRoot && p.frame.fade == 7 && p.frame.quiet == 40 &&
              std::memcmp(p.frame.rgb, rgb, sizeof(rgb)) == 0 && p.pending() == 0,
          "colour frame round trip");

    int accepted = 0;
    for (size_t i = 0; i < frame.size(); ++i)
        for (int bit = 0; bit < 8; ++bit) {
            auto bad = frame;
            bad[i] ^= std::uint8_t(1 << bit);
            Parser q;
            feed_all(q, bad, &accepted);
        }
    check(accepted == 0, "corrupted version 2 frames are dropped");

    // Both versions back to back, after a frame that lost a byte.
    auto stream = frame;
    stream.erase(stream.begin() + 50);
    stream.insert(stream.end(), frame.begin(), frame.end());
    const size_t v1 = encode(buf, 1, 40, 2, rgb);
    stream.insert(stream.end(), buf, buf + v1);
    stream.insert(stream.end(), frame.begin(), frame.end());
    Parser mixed;
    int valid = 0;
    feed_all(mixed, stream, &valid);
    check(valid == 3 && mixed.errors() >= 1, "resync and mixed versions (" + std::to_string(valid) + ")");

    const size_t c = encode_config(buf, 50, 12, 1);
    check(
        feed_all(p, {buf, buf + c}) && p.frame.type == kConfig && p.frame.failsafe == 50 && p.frame.max_current == 12 && p.frame.order == 1,
        "config round trip");
    const size_t st = encode_status(buf);
    check(feed_all(p, {buf, buf + st}) && p.frame.type == kStatus, "status request");

    // Later senders may append fields and add types.
    std::uint8_t longer[] = {0, 0, 0, kVersion2, kConfig, 50, 12, 1, 99, 98, 0, 0};
    const size_t l = finish_v2(longer, 7);
    check(feed_all(p, {longer, longer + l}) && p.frame.max_current == 12, "extra bytes are ignored");
    std::uint8_t unknown[] = {0, 0, 0, kVersion2, 77, 1, 0, 0};
    const size_t u = finish_v2(unknown, 3);
    check(feed_all(p, {unknown, unknown + u}) && p.frame.type == 77, "unknown types parse");
    Engine e(40, 120, 2500);
    check(e.accept(p.frame, 5) == 0 && !e.have_frame(), "unknown types change nothing");
}

// The firmware's own logic, compiled for the PC.
void firmware()
{
    std::vector<Rgb> leds(120);
    const auto set = [&](std::uint8_t i, std::uint8_t r, std::uint8_t g, std::uint8_t b) { leds[i] = {r, g, b}; };
    Parser p;
    std::uint8_t buf[kMaxFrameBytes2];
    const auto colours = [&](Engine& e, std::uint32_t now, std::uint8_t brightness, std::uint8_t count,
                             const std::vector<std::uint8_t>& rgb, std::uint8_t fade, ColorFormat format = kLinear) {
        const size_t n = encode_colors(buf, brightness, 40, count, format, fade, 38, rgb.data());
        check(feed_all(p, {buf, buf + n}), "test frame parses");
        return e.accept(p.frame, now);
    };
    const auto average = [&](int count) {
        double sum = 0;
        for (int i = 0; i < count; ++i) sum += leds[i].r;
        return sum / count;
    };

    Engine e(40, 120, 2500);
    e.render(set);
    check(leds[0] == Rgb{} && leds[39] == Rgb{}, "dark before the first frame");
    check(colours(e, 1000, 255, 1, {255, 128, 0}, 0) == 38, "quiet time comes from the frame");
    check(e.tick(1008), "a new colour updates the strip");
    e.render(set);
    check(leds[0] == Rgb{255, 128, 0} && leds[39] == Rgb{255, 128, 0}, "one colour fills the strip");
    check(!e.tick(1016), "a finished picture needs no update");

    // A 100 ms fade is even, monotonic and exact at its end.
    colours(e, 2000, 255, 1, {0, 128, 0}, 10);
    e.tick(2000);
    int previous = 256;
    bool steady = true;
    for (std::uint32_t t = 2008; t <= 2104; t += 8) {
        e.tick(t);
        e.render(set);
        steady &= leds[5].r <= previous;
        previous = leds[5].r;
        if (t == 2048)
            check(leds[5].r > 115 && leds[5].r < 150, "half way through the fade (" + std::to_string(leds[5].r) + ")");
    }
    check(steady && leds[5] == Rgb{0, 128, 0}, "fade ends at the target");

    // The last update before the next frame completes a short rest, but not a long fade.
    colours(e, 2200, 255, 1, {100, 0, 0}, 4);
    e.tick(2220, true);
    e.render(set);
    check(leds[5].r == 100, "a frame's fade ends before the next frame");
    colours(e, 2300, 255, 1, {0, 0, 0}, 100);
    e.tick(2320, true);
    e.render(set);
    check(leds[5].r > 90, "long fades keep their speed");

    // Every LED its own colour, and more or fewer colours than before.
    std::vector<std::uint8_t> each(3 * 40);
    for (int i = 0; i < 40; ++i) each[3 * i] = std::uint8_t(i * 6);
    colours(e, 3000, 255, 40, each, 0);
    e.tick(3000);
    e.render(set);
    bool exact = true;
    for (int i = 0; i < 40; ++i) exact &= std::abs(leds[i].r - i * 6) <= 1;
    check(exact, "one colour per LED");
    colours(e, 3100, 255, 2, {200, 0, 0, 0, 0, 0}, 0);
    e.tick(3100);
    e.render(set);
    check(leds[0].r == 200 && std::abs(leds[10].r - 100) <= 1 && leds[20].r == 0 && std::abs(leds[30].r - 100) <= 1,
          "blends between colours and across the seam");

    // Levels below one step keep their average, and black stays black.
    colours(e, 3200, 255, 1, {10, 0, 0}, 0, kSquareRoot);
    e.tick(3200);
    e.render(set);
    check(std::abs(average(40) - 255.0 * 120 / 65535) < 0.05 && leds[7].g == 0,
          "dim colours keep their average (" + std::to_string(average(40)) + ")");
    colours(e, 3300, 0, 1, {255, 255, 255}, 0);
    e.tick(3300);
    e.render(set);
    check(average(40) == 0, "brightness 0 is dark");

    // Version 1 still works.
    const std::uint8_t two[] = {255, 0, 0, 255, 0, 0};
    const size_t v1 = encode(buf, 255, 30, 2, two);
    check(feed_all(p, {buf, buf + v1}) && e.accept(p.frame, 4000) > 0, "version 1 frame accepted");
    e.tick(4000);
    e.tick(4200);
    e.render(set);
    check(e.led_count == 30 && leds[29] == Rgb{255, 0, 0}, "version 1 colours");

    // Failsafe: frames stop, the strip fades out. Also across the 49-day millis() overflow.
    for (const std::uint32_t start : {5000u, 0xFFFFFC00u}) {
        Engine f(40, 120, 2500);
        colours(f, start, 255, 1, {255, 255, 255}, 0);
        f.tick(start);
        f.tick(start + 2900);
        f.render(set);
        check(leds[0].r == 255, "holds the picture for a while");
        for (std::uint32_t t = 3000; t < 3700; t += 8) f.tick(start + t);
        f.render(set);
        check(leds[0].r == 0, "failsafe fades to dark");
    }

    // Config: the current limit can only go down.
    const size_t low = encode_config(buf, 1, 10, 1);
    feed_all(p, {buf, buf + low});
    e.accept(p.frame, 6000);
    check(e.max_ma() == 1000 && e.order() == 1, "config lowers the limit");
    const size_t high = encode_config(buf, 30, 255, 0);
    feed_all(p, {buf, buf + high});
    e.accept(p.frame, 6000);
    check(e.max_ma() == 2500, "config cannot raise the limit");
    std::vector<std::uint8_t> white(3 * 120, 255);
    apply_current_cap(white.data(), 360, 2500, 60);
    check(white[0] * 360 * 60 / 765 <= 2500 && white[0] > 80, "current cap");

    // Status picture, for 10 s.
    const size_t st = encode_status(buf);
    feed_all(p, {buf, buf + st});
    e.accept(p.frame, 7000);
    check(e.status_active(7500) && !e.status_active(17000), "status ends by itself");
    e.render_status(0, set);
    check(leds[0].g > 0 && leds[1].g > 0 && leds[2] == Rgb{} && leds[3].b > 0 && leds[4] == Rgb{}, "status: version and good link");
    e.render_status(5, set);
    check(leds[3].r > 0 && leds[5].r > 0 && leds[6] == Rgb{} && leds[3].b == 0, "status: link errors");
}

void sampling()
{
    // Paint a 128x128 display: top edge red, right green, bottom blue, left white, interior grey.
    const int w = 128, h = 128;
    auto pixel = [&](int x, int y) -> Rgb {
        const int dt = y, dr = w - 1 - x, db = h - 1 - y, dl = x;
        const int near = std::min({dt, dr, db, dl});
        if (near >= 8)
            return {90, 90, 90};
        if (near == dt)
            return {255, 0, 0};
        if (near == dr)
            return {0, 255, 0};
        if (near == db)
            return {0, 0, 255};
        return {255, 255, 255};
    };
    int reads = 0;
    const auto zones = sample_zones(w, h, [&](int x, int y) {
        ++reads;
        check(x >= 0 && x < w && y >= 0 && y < h, "sample inside the display");
        return pixel(x, y);
    });
    check(reads == kEdgeZones * 16, "sparse: 16 reads per zone (" + std::to_string(reads) + ")");
    int custom_reads = 0;
    const auto deeper = sample_zones(
        w, h,
        [&](int, int y) -> Rgb {
            ++custom_reads;
            return y == 14 ? Rgb{200, 0, 0} : Rgb{};
        },
        12, 14);
    check(custom_reads == kEdgeZones * 24 && deeper[0] == Rgb{100, 0, 0}, "custom density and depth change the actual samples");
    const Rgb edges[] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}};
    // The zones beside a corner also read a few pixels nearer the other edge, so check the inner two per edge.
    for (int edge = 0; edge < 4; ++edge)
        for (int part : {1, 2}) check(zones[edge * kZonesPerEdge + part] == edges[edge], "edge colour " + std::to_string(edge));

    // Zone order is clockwise: a bright patch on the right half of the top edge lights zones 2 and 3.
    const auto patch = sample_zones(w, h, [&](int x, int y) -> Rgb { return (y < 8 && x >= w / 2) ? Rgb{200, 100, 50} : Rgb{}; });
    check(patch[2] == Rgb{200, 100, 50} && patch[3] == patch[2] && patch[1] == Rgb{} && patch[5] == Rgb{}, "clockwise zone order");
    // Bottom-left patch is zones 10 and 11 (bottom, clockwise = right to left, second half).
    const auto bl = sample_zones(w, h, [&](int x, int y) -> Rgb { return (y >= h - 8 && x < w / 2) ? Rgb{9, 8, 7} : Rgb{}; });
    check(bl[10] == Rgb{9, 8, 7} && bl[11] == bl[10] && bl[9] == Rgb{} && bl[13] == Rgb{}, "bottom-left zones");

    // Odd sizes and tiny panels do not read outside.
    for (auto [sw, sh] : {std::pair{64, 32}, {5, 5}, {200, 7}}) {
        sample_zones(sw, sh, [&](int x, int y) {
            check(x >= 0 && x < sw && y >= 0 && y < sh, "in-bounds sample on odd size");
            return Rgb{};
        });
    }

    EdgeColour glint, sparse, neutral;
    for (int i = 0; i < 16; ++i) {
        glint.add(i < 8 ? Rgb{0, 0, 240} : Rgb{255, 255, 255});
        sparse.add(i ? Rgb{} : Rgb{255, 0, 0});
        neutral.add(i < 8 ? Rgb{30, 30, 30} : Rgb{90, 90, 90});
    }
    check(glint.result().b > 220 && glint.result().r < 75, "blue survives white highlights");
    check(sparse.result() == Rgb{16, 0, 0}, "isolated glints stay dim");
    check(neutral.result() == Rgb{60, 60, 60}, "neutral scenes remain neutral");
    ZoneSmoother adaptive(0.24f, 0.9f);
    Zones cut{};
    adaptive.step(cut);
    cut.fill({255, 255, 255});
    const auto bright = adaptive.step(cut)[0];
    check(bright.r > 230 && bright.r == bright.g && bright.g == bright.b, "large neutral cuts settle quickly");
    adaptive.reset();
    cut.fill({});
    adaptive.step(cut);
    cut.fill({10, 10, 10});
    check(adaptive.step(cut)[0].r <= 4, "small fluctuations are damped");

    // The panel's CIE1931 curve: half drive is about 19 % light, the ends stay put.
    const auto near = [](float a, float b, float tolerance = 0.002f) { return std::abs(a - b) < tolerance; };
    check(near(to_light({255, 255, 255}).g, 1.f) && to_light({}).r == 0 && near(to_light({128, 0, 0}).r, 0.186f), "panel brightness curve");
    const auto orange = to_light({128, 64, 0}), lifted = to_light({128, 64, 0}, 50);
    check(lifted.r > 1.5f * orange.r && near(lifted.g / lifted.r, orange.g / orange.r) && lifted.b == 0,
          "boost lifts dark colours and keeps their hue");
    check(near(to_light({255, 0, 0}, 100).r, 1.f), "boost never exceeds full drive");

    // LED 0 on the loop: only zone 4 (first of the right edge) is lit.
    std::array<Light, kEdgeZones> one{};
    one[4] = {1, 0, 0};
    const auto zone_centre = [&](int zone, bool reverse) { return resample_loop(one, {(zone + 0.5f) / kEdgeZones, reverse}); };
    check(zone_centre(4, false)[0].r == 255 && zone_centre(4, false)[1].r == 0 && zone_centre(0, false)[4].r == 255, "clockwise strip");
    check(zone_centre(6, true)[2].r == 255 && zone_centre(6, true)[1].r == 0, "anticlockwise strip");
    const auto corner = resample_loop(one, layout_from_slot(10, 40, false));
    check(corner[0].r == 128 && corner[1].r == 128 && corner[2].r == 0, "a slot on the corner blends both neighbours");
    check(resample_loop(one, layout_from_slot(39, 40, true))[0].r == 0, "slots next to the seam stay in range");

    // The older settings keep their positions: eighths of the loop, from the middle of the first.
    check(near(layout_from_rotation(0, false, false).start, 1 / 16.f) && near(layout_from_rotation(6, false, true).start, 14 / 16.f),
          "rotation layout");
    check(near(layout_from_rotation(0, true, false).start, 15 / 16.f) && near(layout_from_rotation(0, true, true).start, 14 / 16.f) &&
              near(layout_from_rotation(2, true, false).start, 19 / 16.f),
          "reversed rotation layout");

    ZoneSmoother sm(0.5f);
    Zones white{};
    white.fill({200, 100, 0});
    check(sm.step(white)[0] == Rgb{200, 100, 0}, "first step snaps to the target");
    Zones black{};
    const auto s1 = sm.step(black)[0];
    check(s1.r == 100 && s1.g == 50, "step moves half way");
    Rgb last = s1;
    for (int i = 0; i < 20; ++i) last = sm.step(black)[0];
    check(last == Rgb{}, "converges to the target");
}

void settings()
{
    Settings d;
    check(!d.enabled && d.mode == "match" && d.led_count == 40 && d.device == "/dev/serial0", "defaults");
    check(d.validate().empty(), "defaults validate");
    check(d.protocol == 1 && Settings(nlohmann::json{{"protocol", 2}}).protocol == 2, "older firmware is the default");
    check(d.sample_columns == 8 && d.sample_depth == 6 && d.boost == 50, "old-config sampling defaults");
    check(Settings(nlohmann::json{{"boost", 130}}).boost == 100, "boost is clamped");
    check(nlohmann::json(Settings(nlohmann::json{{"boost", 20}}))["boost"] == 20, "boost round trip");
    check(d.scene_lights && Settings(nlohmann::json{{"boost", 20}}).scene_lights, "older configs show scene lights");
    check(nlohmann::json(Settings(nlohmann::json{{"scene_lights", false}}))["scene_lights"] == false, "scene lights round trip");
    Settings bad_boost;
    bad_boost.boost = -1;
    check(!bad_boost.validate().empty(), "strict validate rejects boost");
    Settings custom_sampling = nlohmann::json{{"sample_columns", 16}, {"sample_depth", 24}};
    const auto sampling_json = nlohmann::json(custom_sampling);
    check(sampling_json["sample_columns"] == 16 && sampling_json["sample_depth"] == 24, "sampling settings round trip");
    custom_sampling.sample_columns = 17;
    check(!custom_sampling.validate().empty(), "sampling density is bounded");

    Settings s = nlohmann::json{{"enabled", true}, {"mode", "fixed"},          {"brightness", 30}, {"color", "#00FF7f"},
                                {"led_count", 33}, {"device", "/dev/ttyAMA0"}, {"rotation", 3},    {"reverse", true}};
    check(s.enabled && s.mode == "fixed" && s.brightness == 30 && s.led_count == 33 && s.device == "/dev/ttyAMA0" && s.rotation == 3 &&
              s.reverse,
          "parses all keys");
    unsigned char r, g, b;
    check(parse_color(s.color, r, g, b) && r == 0 && g == 255 && b == 127, "colour parse");
    check(!parse_color("00ff00", r, g, b) && !parse_color("#00ff0", r, g, b) && !parse_color("#00ff0g", r, g, b), "bad colours");

    Settings bad = nlohmann::json{{"mode", "disco"}, {"brightness", 500}, {"led_count", 0}, {"color", "red"},
                                  {"rotation", 99},  {"enabled", "yes"},  {"device", ""}};
    check(bad.mode == "match" && bad.brightness == 100 && bad.led_count == 1 && bad.color == d.color && bad.rotation == 7 && !bad.enabled &&
              bad.device == "/dev/serial0",
          "lenient parse clamps and defaults");
    check(Settings(nlohmann::json::array()).mode == "match", "non-object json keeps defaults");

    Settings v;
    v.brightness = 101;
    check(!v.validate().empty(), "strict validate rejects");

    // The device is opened as root before the privilege drop: only serial port names pass.
    for (const char* ok : {"/dev/serial0", "/dev/ttyAMA0", "/dev/ttyS0", "/dev/ttyUSB12", "/dev/ttyACM0", "/dev/pts/3"})
        check(is_allowed_device(ok), std::string("allowed device ") + ok);
    for (const char* no : {"", "/etc/shadow", "/dev/sda", "/dev/serial", "/dev/ttyS0/../../etc/passwd", "/dev/ttyUSB0x", "/dev/pts/",
                           "/dev/ttyS12345", "/var/lib/led-matrix/config.json", "dev/serial0"})
        check(!is_allowed_device(no), std::string("rejected device ") + no);
    Settings dev;
    dev.device = "/etc/shadow";
    check(!dev.validate().empty(), "validate rejects a non-serial device");
    check(Settings(nlohmann::json{{"device", "/etc/shadow"}}).device == "/dev/serial0", "lenient parse drops a non-serial device");
    nlohmann::json j = s;
    check(Settings(j).color == s.color && Settings(j).led_count == 33, "json round trip");

    // Persisted in the config root next to environment.
    ConfigData::Root root;
    root.halo = s;
    nlohmann::json rj = root;
    check(rj.contains("halo") && rj["halo"]["led_count"] == 33, "halo is written to the config");
    ConfigData::Root back = rj.get<ConfigData::Root>();
    check(back.halo.enabled && back.halo.mode == "fixed", "halo is read from the config");
    nlohmann::json old = rj;
    old.erase("halo");
    check(!old.get<ConfigData::Root>().halo.enabled, "old config without halo keeps it off");
}

void test_steps()
{
    // Every side gets its own colour, exactly up to the corner, whichever way the strip runs.
    for (const int leds : {16, 40, 63, 200})
        for (const bool reverse : {false, true})
            for (const int first : {0, 1, leds / 4, leds - 1})
                for (int i = 0; i < leds; ++i) {
                    const int slot = ((first + (reverse ? -i : i)) % leds + leds) % leds;
                    const Rgb c = test_color(TestStep::sides, i, leds, leds, first, reverse, 0);
                    const Rgb want = kSideColors[4 * slot / leds];
                    if (c.r != want.r || c.g != want.g || c.b != want.b) {
                        check(false, "side colour of LED " + std::to_string(i) + "/" + std::to_string(leds));
                        return;
                    }
                }
    // The running light starts at LED 0 and moves towards higher LEDs.
    const auto brightest = [](unsigned tick) {
        int best = 0;
        for (int i = 1; i < 40; ++i)
            if (test_color(TestStep::direction, i, 40, 40, 0, false, tick).r >
                test_color(TestStep::direction, best, 40, 40, 0, false, tick).r)
                best = i;
        return best;
    };
    check(brightest(0) == 0 && brightest(15) == 10 && brightest(45) == 30 && brightest(60) == 0, "the running light laps the strip");
}

std::vector<std::uint8_t> read_available(int fd, int wait_ms)
{
    std::vector<std::uint8_t> out;
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(wait_ms);
    while (std::chrono::steady_clock::now() < end) {
        pollfd pfd{fd, POLLIN, 0};
        if (poll(&pfd, 1, 20) > 0) {
            std::uint8_t b[256];
            const ssize_t n = ::read(fd, b, sizeof(b));
            if (n > 0)
                out.insert(out.end(), b, b + n);
        }
    }
    return out;
}

void service_over_pty()
{
    const int master = posix_openpt(O_RDWR | O_NOCTTY);
    if (master < 0 || grantpt(master) != 0 || unlockpt(master) != 0) {
        std::cerr << "SKIP: no pty available\n";
        return;
    }
    const std::string slave = ptsname(master);
    // Raw master so we read exactly what was written.
    // (the service sets raw mode on the slave; the master side is passthrough)

    auto& svc = Service::instance();
    Settings s;
    s.enabled = true;
    s.mode = "fixed";
    s.color = "#80ff40";
    s.brightness = 40;
    s.led_count = 36;
    s.device = slave;
    svc.start(s);

    Parser parser;
    int frames = 0, status_frames = 0;
    Frame last;
    std::vector<std::uint8_t> last_rgb;  // the parser reuses its buffer
    auto collect = [&](int ms) {
        for (auto b : read_available(master, ms))
            if (parser.feed(b)) {
                ++frames;
                last = parser.frame;
                if (last.rgb) {
                    last_rgb.assign(last.rgb, last.rgb + 3 * last.zones);
                    last.rgb = last_rgb.data();
                }
                else
                    ++status_frames;
            }
    };
    collect(1000);
    check(frames >= 8 && frames <= 20, "about 15 frames/s in fixed mode (got " + std::to_string(frames) + " in 1 s)");
    check(last.zones == kEdgeZones && last.led_count == 36 && last.brightness == 102, "frame header from settings");
    const auto fixed = to_light({0x80, 0xff, 0x40});
    const auto byte = [](float v) { return int(v * 255 + 0.5f); };
    check(last.rgb[0] == byte(fixed.r) && last.rgb[1] == 255 && last.rgb[2] == byte(fixed.b) && last.rgb[3 * kEdgeZones - 1] == last.rgb[2],
          "fixed colour in every zone, converted to linear light");
    const auto sent = svc.status()["last_frame"];
    check(sent["brightness"] == 102 && sent["colors"].size() == kEdgeZones && sent["colors"][0] == "#2fff0b",
          "status shows the last frame");

    svc.set_power_gain(0);
    collect(220);
    check(last.brightness == 0, "standby suppresses fixed mode");
    svc.set_power_gain(255);
    // Match mode: the service asks for a sample and follows the display.
    s.mode = "match";
    s.brightness = 100;
    svc.update_settings(s);
    collect(200);
    Zones red{};
    red.fill({255, 0, 0});
    for (int i = 0; i < 30; ++i) {
        svc.submit_zones(red);
        collect(70);
    }
    check(last.brightness == 255 && last.rgb[0] > 250 && last.rgb[1] == 0, "match mode follows submitted colours");
    // The strip layout settings take effect: LED 0 at the top-left corner, either way round.
    Zones top{};
    for (int i = 0; i < kZonesPerEdge; ++i) top[i] = {255, 0, 0};
    s.first_led = 0;
    s.led_count = 63;
    svc.update_settings(s);
    svc.submit_zones(top);
    collect(1500);
    check(last.led_count == 63 && last.zones == kMaxZones && last.rgb[3] > 250 && last.rgb[3 * 15] == 0, "selected slot clockwise");
    s.reverse = true;
    svc.update_settings(s);
    collect(300);
    check(last.rgb[3] == 0 && last.rgb[3 * 15] > 250, "reversing the strip preserves the selected slot");
    // Protocol 2 sends one colour per LED with fine dark steps.
    check(!svc.show_firmware_status().empty(), "firmware status needs protocol 2");
    s.protocol = 2;
    s.first_led = 0;
    s.led_count = 40;
    s.reverse = false;
    svc.update_settings(s);
    collect(1000);
    check(last.version == kVersion2 && last.zones == 40 && last.led_count == 40 && last.format == kSquareRoot && last.quiet > 0 &&
              last.rgb[3 * 5] > 250 && last.rgb[3 * 25] == 0,
          "protocol 2 sends every LED");
    check(svc.status()["last_frame"]["colors"].size() == 40, "status lists every LED");
    check(svc.show_firmware_status().empty(), "firmware status accepted");
    collect(500);
    check(status_frames == 3, "the status request is sent three times");
    s.led_count = 100;
    svc.update_settings(s);
    collect(300);
    check(last.zones == kMaxColors && last.led_count == 100, "long strips get evenly spaced colours");
    s.protocol = 1;
    s.led_count = 63;
    svc.update_settings(s);
    svc.submit_black();
    collect(1500);
    check(last.rgb[0] < 5, "match mode follows the display going dark");

    // Disabling sends off frames.
    s.enabled = false;
    svc.update_settings(s);
    collect(300);
    check(last.brightness == 0, "disabling sends brightness 0");
    const int before = frames;
    collect(2500);
    check(frames - before <= 20, "no frames are sent after the off burst");

    // An alignment test can run while the halo is disabled, using the draft count.
    svc.test_alignment({.led_count = 45});
    collect(1200);
    check(svc.status()["test_active"] == true && last.led_count == 45 && last.brightness == 40 && last.zones == kMaxZones &&
              last.rgb[0] == 255 && last.rgb[1] == 255 && last.rgb[2] == 255 && last.rgb[3] == 0 && last.rgb[4] == 255 && last.rgb[5] == 0,
          "alignment test marks LED zero and direction");
    svc.test_alignment({.led_count = 60, .first_led = 15});
    collect(250);
    check(last.led_count == 60 && last.rgb[0] == 255 && last.rgb[1] == 0 && last.rgb[4] == 255 && last.rgb[3 * 12 + 2] == 255,
          "clockwise draft shows the first LED, direction and top-left corner");
    svc.test_alignment({.led_count = 60, .first_led = 30});
    collect(250);
    check(last.rgb[3 * 12 + 2] == 0 && last.rgb[3 * 8 + 2] == 255 && svc.status()["test_first_led"] == 30,
          "selecting a different position moves the top-left marker without saving");
    svc.test_alignment({.led_count = 60, .first_led = 15, .reverse = true});
    collect(250);
    check(last.rgb[3 * 8 + 2] == 0 && last.rgb[3 * 4 + 2] == 255, "reverse follows the draft direction");
    // The setup guide shows one thing per step, on exact LEDs with protocol 2.
    const auto lit = [&](int i) { return std::array<int, 3>{last.rgb[3 * i], last.rgb[3 * i + 1], last.rgb[3 * i + 2]}; };
    const auto dark = [&](int i) { return lit(i) == std::array<int, 3>{}; };
    svc.test_alignment({.led_count = 40, .step = TestStep::count, .protocol = 2});
    collect(250);
    check(last.version == kVersion2 && last.zones == 40 && lit(39)[0] == 255 && lit(39)[2] == 0 && lit(38)[0] == lit(38)[2] && !dark(0),
          "count step: all LEDs glow and the last one is orange");
    svc.test_alignment({.led_count = 40, .step = TestStep::start, .protocol = 2});
    collect(250);
    check(lit(0) == std::array<int, 3>{255, 255, 255} && dark(1) && dark(39) && dark(20), "start step: only LED 0");
    svc.test_alignment({.led_count = 40, .first_led = 0, .reverse = true, .step = TestStep::sides, .protocol = 2});
    collect(250);
    check(lit(0)[0] == 255 && lit(0)[2] == 0 && lit(1)[1] > 0 && lit(10)[0] == 255 && lit(11)[2] == 255 && lit(39)[1] == 0,
          "sides step: no blend at LED 0 when it sits in the corner");
    check(svc.status()["test_step"] == "sides", "status names the step");
    svc.test_alignment({.led_count = 40, .step = TestStep::start, .protocol = 1});
    collect(250);
    check(last.version != kVersion2 && last.zones == kMaxZones && lit(0)[0] == 255 && dark(1), "steps also work with protocol 1");
    svc.test_alignment({});
    collect(250);
    check(svc.status()["test_active"] == false && last.led_count == 63 && last.brightness == 0,
          "stopping the test restores the disabled halo and saved LED count");

    check(svc.status()["frames_sent"].get<int>() > 0 && svc.status()["device_open"] == true, "status");

    // After the off burst the UART is released (an open one costs CPU on the Pi),
    // and switching the halo on again opens it right away.
    collect(2500);
    check(svc.status()["device_open"] == false, "a disabled halo releases the UART");
    s.enabled = true;
    svc.update_settings(s);
    const int before_reopen = frames;
    collect(600);
    check(svc.status()["device_open"] == true && frames - before_reopen >= 3, "enabling reopens the UART");
    svc.stop();
    close(master);

    // A missing device never throws or blocks.
    Settings missing;
    missing.enabled = true;
    missing.device = "/dev/ttyUSB97";
    svc.start(missing);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    const auto st = svc.status();
    check(st["device_open"] == false && st["error"].is_string(), "missing device is reported, not fatal");
    svc.stop();

    // A disallowed name or a regular file is never opened, even if it is in the settings.
    char path[] = "/tmp/halo-not-a-tty-XXXXXX";
    const int file = mkstemp(path);
    check(file >= 0, "temp file");
    for (const std::string& device : {std::string("/etc/shadow"), std::string(path)}) {
        Settings bad_dev;
        bad_dev.enabled = true;
        bad_dev.device = device;
        svc.start(bad_dev);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        check(svc.status()["device_open"] == false, "not opened: " + device);
        svc.stop();
    }
    struct stat st_file{};
    check(file >= 0 && fstat(file, &st_file) == 0 && st_file.st_size == 0, "nothing was written to the regular file");
    if (file >= 0) {
        close(file);
        unlink(path);
    }
}

// Light a scene adds around the frame.
void layers()
{
    const auto near = [](float a, float b) { return std::abs(a - b) < 0.02f; };
    // Positions run clockwise from the top-left corner, seen from the front.
    check(near(ray_exit({0.5f, 0.5f}, 0, -1), 0.125f) && near(ray_exit({0.5f, 0.5f}, 1, 0), 0.375f) &&
              near(ray_exit({0.5f, 0.5f}, 0, 1), 0.625f) && near(ray_exit({0.5f, 0.5f}, -1, 0), 0.875f),
          "layer: rays leave through the middle of each edge");
    check(near(ray_exit({0.87f, 0.15f}, -1, 0), 0.9625f), "layer: a lamp near the top lights the wall at its height");
    for (int i = 0; i < 16; ++i) {
        const float p = (i + 0.5f) / 16;
        const auto at = frame_point(p);
        check(near(ray_exit({0.5f, 0.5f}, at.x - 0.5f, at.y - 0.5f), p), "layer: frame_point and ray_exit agree");
    }

    Layer spot;
    spot.light(0.98f, 0.1f, {255, 0, 0}, 0.5f);
    check(spot.at(0.98f).r > 0.45f && spot.at(0.03f).r > 0.2f && spot.at(0.5f).r == 0 && spot.at(0.98f).g == 0,
          "layer: a light wraps around the corner");
    Layer burst;
    burst.light_near({0.2f, 0.1f}, 0.5f, {0, 0, 255}, 0.5f);
    check(burst.at(0.05f).b > 0.4f && burst.at(0.375f).b == 0 && burst.at(0.625f).b == 0,
          "layer: only the frame nearby catches a point light");

    // The strip layout only changes which LED shows a position.
    Zones edge{};
    edge.fill({40, 60, 90});
    MatchMixer mixer;
    for (int i = 0; i < 20; ++i) mixer.step(edge, spot, 50);
    for (const int count : {16, 40, 60}) {
        int brightest[2] = {};
        for (int reverse = 0; reverse < 2; ++reverse)
            for (int i = 1; i < count; ++i)
                if (mixer.at({0.25f, reverse == 1}, i, count).r > mixer.at({0.25f, reverse == 1}, brightest[reverse], count).r)
                    brightest[reverse] = i;
        check(std::abs(brightest[0] - 0.73f * count) <= 1 && std::abs(brightest[1] - 0.27f * count) <= 1,
              "layer: position holds for " + std::to_string(count) + " LEDs, either way round");
    }

    // Without a layer the colours are exactly the edge colours.
    MatchMixer plain;
    ZoneSmoother reference{0.24f, 0.9f};
    edge[3] = {255, 10, 0};
    plain.step(edge, {}, 50);
    std::array<Light, kEdgeZones> zones;
    std::ranges::transform(reference.step(edge), zones.begin(), [](Rgb c) { return to_light(c, 50); });
    bool same = !plain.layer_lit();
    for (int i = 0; i < 40; ++i) {
        const Light a = plain.at({}, i, 40), b = loop_light(zones, {}, i, 40);
        same = same && a.r == b.r && a.g == b.g && a.b == b.b;
    }
    check(same, "layer: none leaves the edge colours untouched");

    // Mixing adds light, is capped and keeps the hue.
    Layer strong;
    for (int i = 0; i < 5; ++i) strong.glow({255, 128, 0}, 1);
    MatchMixer capped;
    for (int i = 0; i < 30; ++i) capped.step({}, strong, 50);
    const Light c = capped.at({}, 0, 40), orange = to_light({255, 128, 0});
    check(near(c.r, kMaxLayerLight) && near(c.g / c.r, orange.g / orange.r) && c.b == 0, "layer: capped with its hue");
    Zones white{};
    white.fill({255, 255, 255});
    for (int i = 0; i < 30; ++i) capped.step(white, strong, 50);
    const Light full = capped.at({}, 0, 40);
    check(full.r <= 1 && full.r > full.g && full.g > full.b, "layer: too much light keeps its hue");

    // Cross-fade and the way out: straight to dark, never up again, within a second.
    Layer half;
    half.glow({0, 0, 255}, 0.4f);
    Layer from;
    from.glow({255, 0, 0}, 0.4f);
    half.fade_from(from, 0.25f);
    check(near(half.at(0).r, 0.3f) && near(half.at(0).b, 0.1f), "layer: cross-fade");
    LayerSmoother smoother;
    for (int i = 0; i < 10; ++i) smoother.step(strong);
    float last = smoother.value().at(0).r;
    bool falls = true, hue = true;
    for (int i = 0; i < 12; ++i) {
        smoother.step({});
        const Light now = smoother.value().at(0);
        falls = falls && now.r <= last;
        hue = hue && (now.r < 0.01f || near(now.g / now.r, orange.g / orange.r));
        last = now.r;
    }
    check(falls && hue && !smoother.lit() && last == 0, "layer: fades out within a second and keeps its hue");

    // A strobing scene cannot strobe the wall: above 3 flashes a second only a ripple is left.
    for (const int period : {2, 3, 4, 5}) {
        LayerSmoother wall;
        Layer flash;
        flash.glow({255, 255, 255}, 1);
        float low = 1, high = 0;
        for (int i = 0; i < 90; ++i) {
            wall.step(i % period == 0 ? flash : Layer{});
            if (i > 45) {
                low = std::min(low, wall.value().at(0).r);
                high = std::max(high, wall.value().at(0).r);
            }
        }
        check(high - low <= 0.16f, "layer: strobe at " + std::to_string(15 / period) + " Hz is a ripple");
    }
}

// Finding the mini UART's control register from a fake sysfs tty directory.
void mini_uart()
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / ("halo_mini_uart_" + std::to_string(getpid()));
    fs::create_directories(dir / "device" / "of_node");
    auto put = [&](const fs::path& file, const std::string& text) { std::ofstream(dir / file, std::ios::binary) << text; };
    put("iomem_base", "0x3F215040\n");
    put("iomem_reg_shift", "2\n");
    put("console", "N\n");
    put("device/of_node/compatible", std::string("brcm,bcm2835-aux-uart\0", 22));
    const auto reg = mini_uart_control_register(dir);
    check(reg && *reg == 0x3F215060, "mini UART: AUX_MU_CNTL_REG = base + (8 << shift)");

    put("console", "Y\n");
    check(!mini_uart_control_register(dir), "mini UART: a console keeps its receiver");
    put("console", "N\n");

    put("device/of_node/compatible", std::string("arm,pl011\0arm,primecell\0", 25));
    check(!mini_uart_control_register(dir), "mini UART: a PL011 is left alone");

    put("device/of_node/compatible", std::string("brcm,bcm2835-aux-uart\0", 22));
    put("iomem_base", "garbage\n");
    check(!mini_uart_control_register(dir), "mini UART: unreadable base");

    check(disable_mini_uart_receiver("/dev/null").empty(), "mini UART: not a ttyS device");
    fs::remove_all(dir);
}
}  // namespace

int main()
{
    test_steps();
    protocol();
    protocol_v2();
    firmware();
    sampling();
    settings();
    layers();
    mini_uart();
    service_over_pty();
    if (failures) {
        std::cerr << failures << " halo check(s) failed\n";
        return 1;
    }
    std::cout << "halo smoke passed\n";
    return 0;
}
