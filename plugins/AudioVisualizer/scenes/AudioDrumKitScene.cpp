#include <array>

#include "GenreVistaScenes.h"
#include "kit/FigureKit.h"

namespace Scenes {
using namespace AudioKit;

namespace {
// Design space 128x128, the kit seen from the front row. The drummer is
// right-handed, so the hi-hat and snare stand on our right.
constexpr float KickX = 62.0f, KickY = 91.0f, KickR = 21.0f;
constexpr float FloorY = 98.0f;  // where the stage meets the backdrop

struct Drum {
    float x, y, rx, ry, h;  // centre of the head, head radii, shell height
};
enum DrumId { TomLeft, TomRight, FloorTom, Snare, DrumCount };
constexpr Drum Drums[DrumCount] = {{48.0f, 53.0f, 12.0f, 3.4f, 14.0f},
                                   {76.0f, 53.0f, 12.0f, 3.4f, 14.0f},
                                   {23.0f, 79.0f, 14.0f, 4.0f, 25.0f},
                                   {100.0f, 79.0f, 12.5f, 3.8f, 8.0f}};

struct CymbalSpec {
    float x, y, r, tilt;
};
enum CymbalId { Ride, Crash, HatTop, CymbalCount };
constexpr CymbalSpec Cymbals[CymbalCount] = {{22.0f, 41.0f, 19.0f, -0.20f}, {104.0f, 31.0f, 18.0f, 0.22f}, {114.0f, 63.0f, 12.0f, 0.03f}};

// Where a stick lands and where the hand holding it is at that moment.
struct Strike {
    Vec tip, hand;
};
enum Target { ToHat, ToSnare, ToTomLeft, ToTomRight, ToFloorTom, ToRide, ToCrash };
constexpr Strike Strikes[] = {{{106.0f, 61.5f}, {85.0f, 50.0f}}, {{100.0f, 79.0f}, {90.0f, 61.0f}}, {{49.0f, 53.0f}, {40.0f, 41.0f}},
                              {{77.0f, 53.0f}, {86.0f, 41.0f}},  {{25.0f, 78.5f}, {35.0f, 63.0f}},  {{31.0f, 40.0f}, {43.0f, 33.0f}},
                              {{97.0f, 29.0f}, {87.0f, 36.0f}}};

constexpr RGB Chrome{226, 230, 246};

// Shell of a drum: sparkle lacquer with vertical highlights, chrome hoops and lugs.
void paint_shell(Pen& pen, const Drum& d)
{
    pen.paint(d.x - d.rx - 1.0f, d.y - d.ry - 1.0f, d.x + d.rx + 1.0f, d.y + d.h + d.ry + 2.0f, [&](float x, float y, RGB& out) {
        const float n = (x - d.x) / d.rx;
        if (std::fabs(n) >= 1.0f)
            return 0.0f;
        const float bow = d.ry * std::sqrt(1.0f - n * n);
        const float t = y - d.y - bow;  // 0 at the upper hoop
        if (y < d.y - bow || t > d.h)
            return 0.0f;
        const float key = std::exp(-(n + 0.42f) * (n + 0.42f) * 40.0f), fill = std::exp(-(n - 0.66f) * (n - 0.66f) * 26.0f);
        const float round = 0.42f + 0.58f * std::sqrt(1.0f - n * n);
        if (t < 2.0f || t > d.h - 1.8f) {
            out = Chrome * (0.42f + 0.32f * round + 0.5f * key);
            return 1.0f;
        }
        const float sparkle = hash(static_cast<uint32_t>(static_cast<int>(x * 2.0f) * 811 + static_cast<int>(y * 2.0f) * 37));
        out =
            RGB{206, 22, 44} * (round * (0.80f + 0.24f * sparkle)) + RGB{255, 170, 170} * (0.62f * key) + RGB{90, 50, 150} * (0.55f * fill);
        for (float lug : {-0.72f, -0.18f, 0.36f, 0.84f})
            if (std::fabs(n - lug) * d.rx < 0.75f && t > 3.0f && t < std::min(d.h - 3.0f, 8.0f))
                out = Chrome * (0.60f + 0.4f * round);
        return 1.0f;
    });
}
}  // namespace

void AudioDrumKitScene::register_properties()
{
    add_property(sensitivity_);
    add_property(glowAmount_);
    add_property(sticks_);
}

void AudioDrumKitScene::init_world()
{
    const int W = matrix_width, H = matrix_height;
    room_.resize(W, H);
    kit_.resize(W, H);
    kit_.fill({-1.0f, 0.0f, 0.0f});
    wash_.assign(static_cast<size_t>(W * H), 0.0f);
    Pen pen(room_);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float gx = (x + 0.5f) / pen.sx, gy = (y + 0.5f) / pen.sy;
            const auto i = static_cast<size_t>(y * W + x);
            RGB c;
            if (gy < FloorY) {
                // Heavy curtain: soft vertical folds, lit from below and behind the drummer.
                const float fold = 0.5f + 0.5f * std::sin(gx * 0.62f + 0.8f * std::sin(gx * 0.17f));
                const float dx = (gx - 63.0f) / 60.0f, dy = (gy - 46.0f) / 50.0f;
                c = RGB{26, 18, 50} * (0.6f + 0.5f * fold);
                wash_[i] = std::exp(-(dx * dx + dy * dy) * 1.7f) * (0.72f + 0.28f * fold);
            }
            else {
                const float z = 40.0f / (gy - 78.0f);  // 2 at the back, 0.8 in front
                const float wx = (gx - 64.0f) * z;
                const float board = wx / 9.0f + 50.0f;
                c = RGB{104, 64, 52} * (0.80f + 0.3f * hash(static_cast<uint32_t>(static_cast<int>(board) * 37)));
                if (board - static_cast<int>(board) < 0.09f)
                    c = c * 0.6f;
                // The drummer's rug.
                const float u = std::fabs(wx) / 58.0f, v = (gy - 101.0f) / 24.0f;
                if (u < 1.0f && v > 0.0f && v < 1.0f) {
                    const float edge = std::min((1.0f - u) * 2.4f, std::min(v, 1.0f - v) * 2.2f);
                    // A plain field with a border, so the stand legs read against it.
                    c = edge < 0.08f ? RGB{150, 116, 80} : edge < 0.24f ? RGB{38, 40, 88} : RGB{104, 28, 46};
                    if (edge >= 0.30f && edge < 0.36f)
                        c = RGB{124, 60, 56};
                }
                // Contact shadow under the kit.
                const float sx = (gx - 62.0f) / 62.0f, sy = (gy - 109.0f) / 8.0f;
                c = c * (1.0f - 0.55f * std::exp(-(sx * sx + sy * sy) * 1.6f));
                wash_[i] = 0.30f * std::exp(-(gx - 64.0f) * (gx - 64.0f) / 2600.0f);
            }
            room_.at(x, y) = c;
        }

    // --- the parts that never move ------------------------------------------------------------
    Pen k(kit_);
    k.hard = true;
    k.light = {-0.8f, -0.5f};
    const RGB steel{136, 140, 166}, shine{110, 110, 110};
    const auto tripod = [&](float x, float top, float foot, float spread) {
        k.limb({x, top}, {x, foot - 7.0f}, 0.8f, 0.9f, steel, shine);
        k.limb({x, foot - 8.0f}, {x - spread, foot}, 0.7f, 0.7f, steel, shine);
        k.limb({x, foot - 8.0f}, {x + spread, foot}, 0.7f, 0.7f, steel, shine);
        k.limb({x, foot - 8.0f}, {x, foot + 1.5f}, 0.7f, 0.7f, steel, shine);
        k.disc({x, (top + foot) * 0.5f}, 1.4f, Chrome);  // wing nut
    };
    // Cymbal stands: tripod, tube and a boom arm up to the cymbal.
    tripod(9.0f, 62.0f, 108.0f, 7.0f);
    k.limb({9.0f, 62.0f}, {Cymbals[Ride].x, Cymbals[Ride].y}, 0.8f, 0.7f, steel, shine);
    tripod(120.0f, 50.0f, 104.0f, 6.0f);
    k.limb({120.0f, 50.0f}, {Cymbals[Crash].x, Cymbals[Crash].y}, 0.8f, 0.7f, steel, shine);
    tripod(Cymbals[HatTop].x, 58.0f, 113.0f, 8.0f);
    k.limb({107.0f, 114.0f}, {113.0f, 111.0f}, 1.4f, 1.0f, Chrome * 0.7f);  // hi-hat pedal
    // Snare basket.
    tripod(Drums[Snare].x, 88.0f, 113.0f, 9.0f);
    // Tom holder, then the bass drum shell behind its front head.
    k.limb({62.0f, 72.0f}, {62.0f, 60.0f}, 1.6f, 1.6f, Chrome * 0.7f, shine);
    k.limb({55.0f, 62.0f}, {69.0f, 62.0f}, 1.2f, 1.2f, Chrome * 0.7f, shine);
    k.paint(KickX - KickR - 2.0f, KickY - KickR - 8.0f, KickX + KickR + 2.0f, KickY, [&](float x, float y, RGB& out) {
        // The tube of the shell runs away from us, up and slightly smaller.
        for (float s = 0.0f; s < 1.0f; s += 0.08f) {
            const float r = KickR * (1.0f - 0.06f * s), dx = x - KickX, dy = y - (KickY - 5.5f * s);
            if (dx * dx + dy * dy < r * r) {
                const float n = dx / KickR;
                const float key = std::exp(-(n + 0.4f) * (n + 0.4f) * 30.0f);
                out = RGB{206, 22, 44} *
                          (0.62f + 0.2f * hash(static_cast<uint32_t>(static_cast<int>(x * 2) * 811 + static_cast<int>(y * 2) * 37))) +
                      RGB{255, 170, 170} * (0.6f * key);
                return 1.0f;
            }
        }
        return 0.0f;
    });
    for (float s : {-1.0f, 1.0f}) {  // spurs
        k.limb({KickX + s * 19.0f, KickY + 6.0f}, {KickX + s * 26.0f, 114.0f}, 0.9f, 0.8f, steel, shine);
        k.disc({KickX + s * 26.0f, 114.0f}, 1.4f, {40, 36, 50});
    }
    // Front hoop and its claws; the head inside is drawn every frame.
    k.paint(KickX - KickR - 1.0f, KickY - KickR - 1.0f, KickX + KickR + 1.0f, KickY + KickR + 1.0f, [&](float x, float y, RGB& out) {
        const float dx = x - KickX, dy = y - KickY, d = len(dx, dy);
        if (d > KickR || d < KickR - 3.0f)
            return 0.0f;
        const float lit = std::clamp(0.62f - 0.4f * (dx * 0.6f + dy) / KickR, 0.3f, 1.0f);
        out = d < KickR - 2.3f ? RGB{255, 210, 200} * lit : RGB{230, 30, 52} * lit + RGB{60, 30, 30} * lit;
        const float a = std::atan2(dy, dx) / Tau * 8.0f + 8.5f;
        if (std::fabs(a - std::floor(a) - 0.5f) < 0.075f)
            out = Chrome * (0.45f + 0.55f * lit);
        return 1.0f;
    });
    for (float s : {-1.0f, 0.0f, 1.0f})  // floor tom legs
        k.limb({Drums[FloorTom].x + s * 11.0f, 88.0f}, {Drums[FloorTom].x + s * 12.5f, s == 0.0f ? 113.0f : 111.0f}, 0.7f, 0.7f,
               Chrome * 0.8f, shine);
    for (const auto& d : Drums) paint_shell(k, d);
    // The snare is a metal shell.
    const Drum& sn = Drums[Snare];
    k.paint(sn.x - sn.rx, sn.y, sn.x + sn.rx, sn.y + sn.h + sn.ry, [&](float x, float y, RGB& out) {
        const float n = (x - sn.x) / sn.rx;
        if (std::fabs(n) >= 1.0f)
            return 0.0f;
        const float t = y - sn.y - sn.ry * std::sqrt(1.0f - n * n);
        if (t < 2.0f || t > sn.h - 1.8f)
            return 0.0f;
        const float band = 0.5f + 0.5f * std::cos(n * 9.0f + 1.0f);
        out = lerp(RGB{84, 88, 118}, RGB{240, 242, 255}, band * band);
        if (std::fabs(std::fabs(n) - 0.45f) < 0.06f)
            out = RGB{70, 72, 96};
        return 1.0f;
    });
}

void AudioDrumKitScene::strike(int hand, int target, float power)
{
    auto& h = hands_[static_cast<size_t>(hand)];
    h.target = target;
    h.since = 0.0f;
    h.power = power;
}

void AudioDrumKitScene::draw_cymbal(float cx, float cy, float r, float tilt, float ring)
{
    Pen pen(buf_);
    const float ca = std::cos(tilt), sa = std::sin(tilt), ry = r * 0.24f;
    // Signed distance to an ellipse, near enough at its edge for sub-pixel
    // coverage: the cymbal then glides instead of jumping from row to row.
    const auto cover = [&](float lx, float ly, float a, float b) {
        const float nx = lx / a, ny = ly / b, gx = nx / a, gy = ny / b;
        const float f = 1.0f - nx * nx - ny * ny;
        if (f < -0.6f)
            return 0.0f;
        return std::clamp(f / (2.0f * std::sqrt(gx * gx + gy * gy) + 0.0001f) * pen.sx + 0.5f, 0.0f, 1.0f);
    };
    const float reach = r * std::fabs(sa) + ry + 2.5f;
    pen.paint(cx - r - 1.0f, cy - reach, cx + r + 1.0f, cy + reach, [&](float x, float y, RGB& out) {
        const float dx = x - cx, dy = y - cy;
        const float lx = dx * ca + dy * sa, ly = -dx * sa + dy * ca;
        const float top = cover(lx, ly, r, ry), under = top < 1.0f ? cover(lx, ly - 1.0f, r, ry) : 1.0f;
        const float any = std::max(top, under);
        if (any <= 0.0f)
            return 0.0f;
        const float nx = lx / r, ny = ly / ry, d2 = nx * nx + ny * ny;
        // Light on a lathed disc fans out from the centre in two opposite wedges.
        const float wedge = d2 > 0.001f ? (nx * 0.80f - ny * 0.60f) * (nx * 0.80f - ny * 0.60f) / d2 : 0.0f;
        out = lerp(RGB{176, 104, 30}, RGB{255, 226, 120}, wedge * wedge) * (0.88f + 0.24f * ring) + RGB{40, 36, 24} * ring;
        // The bell stands up in the middle, the thin edge shows below.
        const float bell = cover(lx, ly + r * 0.07f, r * 0.24f, r * 0.12f);
        if (bell > 0.0f)
            out = lerp(out, lerp(RGB{255, 236, 160}, RGB{190, 120, 40}, 0.5f + 2.0f * nx), bell);
        if (top < 1.0f)
            out = lerp(RGB{120, 72, 26}, out, top);
        return any;
    });
}

bool AudioDrumKitScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    const int W = matrix_width, H = matrix_height;
    if (room_.w != W || room_.h != H)
        init_world();
    spectrum_.update(audio, dt, 0.05f, 0.3f);

    const float kickF = feature(audio, AudioProtocol::Feature::Kick);
    const float snareF = feature(audio, AudioProtocol::Feature::Snare);
    const float hatF = feature(audio, AudioProtocol::Feature::Hihat);
    const auto hit_cymbal = [&](int c, float power) {
        auto& cy = cymbals_[static_cast<size_t>(c)];
        cy.ring.hit(power);
        cy.vel += (c == Ride ? -1.0f : 1.0f) * (c == HatTop ? 0.8f : 0.95f) * power;
    };
    const auto hat = [&](float power) {
        strike(0, ToHat, power);
        hit_cymbal(HatTop, power);
        hatOpen_ = std::max(hatOpen_, power > 0.85f ? 1.0f : 0.25f);
    };
    // The strongest detected voice decides which drum is played.
    if (events_.onsetHit && fill_ >= 4) {
        if (kickF > 0.3f && kickF >= snareF)
            kick_.hit(0.6f + 0.4f * kickF);
        else if (snareF > 0.3f && snareF >= hatF * 0.6f) {
            snare_.hit(0.6f + 0.4f * snareF);
            strike(1, ToSnare, 0.6f + 0.4f * snareF);
        }
        else if (hatF > 0.25f)
            hat(0.5f + 0.5f * hatF);
        else {
            // Something else moved: answer on the toms.
            const bool left = ++hits_ % 2 != 0;
            (left ? tom1_ : tom2_).hit(0.8f);
            strike(left ? 0 : 1, left ? ToTomLeft : ToTomRight, 0.8f);
        }
    }
    if (events_.beatHit) {
        beat_.hit();
        if (fill_ >= 4 && crashHold_ <= 0.0f)
            hat(0.6f);  // keeps time
    }
    if (events_.sectionHit || events_.dropHit) {
        palette_.next();
        if (events_.dropHit) {
            // Both hands on the crashes.
            drop_.hit();
            kick_.hit();
            strike(0, ToRide, 1.0f);
            strike(1, ToCrash, 1.0f);
            hit_cymbal(Ride, 1.0f);
            hit_cymbal(Crash, 1.0f);
            crashHold_ = 0.9f;
            fill_ = 4;
        }
        else {
            fill_ = 0;
            fillClock_ = 0.0f;
        }
    }
    // A new section is announced with a roll round the toms into a crash.
    if (fill_ < 4) {
        fillClock_ -= dt;
        if (fillClock_ <= 0.0f) {
            fillClock_ += 0.15f;
            switch (fill_++) {
                case 0:
                    tom2_.hit();
                    strike(1, ToTomRight, 1.0f);
                    break;
                case 1:
                    tom1_.hit();
                    strike(0, ToTomLeft, 1.0f);
                    break;
                case 2:
                    floorTom_.hit();
                    strike(0, ToFloorTom, 1.0f);
                    break;
                default:
                    kick_.hit();
                    strike(1, ToCrash, 1.0f);
                    hit_cymbal(Crash, 0.9f);
                    crashHold_ = 0.8f;
                    break;
            }
        }
    }
    crashHold_ = std::max(0.0f, crashHold_ - dt);
    kick_.decay(dt, 0.16f);
    snare_.decay(dt, 0.15f);
    tom1_.decay(dt, 0.2f);
    tom2_.decay(dt, 0.2f);
    floorTom_.decay(dt, 0.22f);
    beat_.decay(dt, 0.22f);
    drop_.decay(dt, 2.5f);
    swell_ += (drop_.v - swell_) * (1.0f - std::exp(-dt / 0.25f));  // light swells in, it never jumps
    palette_.update(dt, 1.5f);
    hatOpen_ *= std::exp(-dt / 0.22f);
    sway_ += dt;
    if (sway_ > Tau * 100.0f)
        sway_ -= Tau * 100.0f;

    // Cymbals swing on their stands like damped pendulums.
    for (int i = 0; i < CymbalCount; ++i) {
        auto& c = cymbals_[static_cast<size_t>(i)];
        c.ring.decay(dt, i == HatTop ? 0.12f : 0.7f);
        const int steps = std::max(1, static_cast<int>(std::ceil(dt * 120.0f)));
        const float h = dt / steps, stiff = i == HatTop ? 300.0f : 34.0f, damp = i == HatTop ? 14.0f : 1.5f;
        for (int s = 0; s < steps; ++s) {
            c.vel += (-stiff * c.angle - damp * c.vel) * h;
            c.angle += c.vel * h;
        }
        c.angle = std::clamp(c.angle, -0.5f, 0.5f);
    }

    // --- curtain and coloured backlight -----------------------------------------------------------
    const float energy = std::min(1.0f, spectrum_.level * 1.6f);
    const float back = glowAmount_->get();
    const RGB accent = hsv(palette_.value, 0.78f, 1.0f);
    const RGB glowC = accent * (back * (0.44f + 0.16f * energy + 0.06f * beat_.v + 0.12f * swell_));
    for (size_t i = 0; i < buf_.px.size(); ++i) buf_.px[i] = room_.px[i] + glowC * wash_[i];
    Pen pen(buf_);
    // Row of par cans over the kit, one per band, with soft cones of light.
    constexpr int Cans = 5;
    for (int i = 0; i < Cans; ++i) {
        const float lv = spectrum_.band(i / static_cast<float>(Cans), (i + 1) / static_cast<float>(Cans));
        const float x = 12.0f + i * 26.0f;
        const RGB c = hsv(palette_.value + (i % 2 == 0 ? 35.0f : -25.0f), 0.62f, 1.0f);
        const RGB cone = c * (back * (0.12f + 0.30f * lv + 0.06f * swell_));
        const float lean = (64.0f - x) * 0.0032f;
        const int y1 = static_cast<int>(74.0f * pen.sy);
        for (int y = static_cast<int>(6.0f * pen.sy); y < y1; ++y) {
            const float gy = (y + 0.5f) / pen.sy, half = 3.0f + (gy - 6.0f) * 0.17f, mid = x + (gy - 6.0f) * lean;
            const float fade = 1.0f - (gy - 6.0f) / 68.0f, inv = 1.0f / (half * pen.sx);
            for (int px = std::max(0, static_cast<int>((mid - half) * pen.sx));
                 px < std::min(W, static_cast<int>((mid + half) * pen.sx) + 1); ++px) {
                const float a = 1.0f - std::fabs(px + 0.5f - mid * pen.sx) * inv;
                if (a > 0.0f)
                    buf_.add(px, y, cone * (a * fade));
            }
        }
        pen.rect(x - 3.0f, 0.0f, x + 3.0f, 5.0f, {74, 70, 98});
        pen.rect(x - 2.5f, 5.0f, x + 2.5f, 6.5f, lerp(c, RGB{255, 255, 255}, 0.55f) * (0.75f + 0.25f * lv));
        pen.pool(x, 7.0f, 7.0f, 6.0f, c * (0.25f + 0.25f * lv));
    }

    // --- drummer ---------------------------------------------------------------------------------------
    const bool playing = sticks_->get();
    std::array<Vec, 2> tip{}, grip{};
    if (playing) {
        for (size_t i = 0; i < 2; ++i) {
            auto& h = hands_[i];
            h.since += dt;
            const int home = i == 0 ? ToHat : ToSnare;
            if (h.since > 0.45f)
                h.target = home;
            // Stroke: down in an eased sweep, off the head again, then settle at
            // the ready height. The stick trails the wrist like a whip.
            const auto stroke = [](float t) {
                if (t < 0.07f)
                    return 0.7f * (1.0f - smoothstep(0.0f, 0.07f, std::max(t, 0.0f)));
                return smoothstep(0.07f, 0.36f, t) - 0.3f * smoothstep(0.42f, 0.95f, t);
            };
            const Strike& s = Strikes[h.target];
            const float power = 0.6f + 0.4f * h.power;
            // Long moves across the kit take longer and swing up over the drums.
            if (!h.placed) {
                h.overTip = s.tip;
                h.overHand = s.hand;
            }
            const float distant = len(s.tip.x - h.overTip.x, s.tip.y - h.overTip.y);
            const float travel = 1.0f - std::exp(-dt / (0.035f + 0.075f * smoothstep(12.0f, 50.0f, distant)));
            h.overTip = mix(h.overTip, s.tip, travel);
            h.overHand = mix(h.overHand, s.hand, travel);
            const float arc = -0.16f * distant;
            const Vec wantTip = h.overTip + Vec{0.0f, arc - 15.0f * power * stroke(h.since - 0.02f)};
            const Vec wantHand = h.overHand + Vec{0.0f, arc - 7.0f * power * stroke(h.since)};
            if (!h.placed) {
                h.tip = wantTip;
                h.hand = wantHand;
            }
            h.tip = mix(h.tip, wantTip, 1.0f - std::exp(-dt / 0.032f));
            h.hand = mix(h.hand, wantHand, 1.0f - std::exp(-dt / 0.045f));
            tip[i] = h.tip;
            grip[i] = h.hand;
        }
        const float nod = beat_.v;
        const float x = 63.0f + 0.8f * std::sin(sway_ * 0.9f);
        const RGB rim = lerp(accent, RGB{255, 255, 255}, 0.45f) * 0.85f, shirt{52, 56, 92}, skin{226, 160, 122}, hair{92, 46, 30};
        pen.light = {0.0f, -1.0f};
        const Vec chest{x, 37.0f + 0.6f * nod};
        pen.limb({x, 70.0f}, chest + Vec{0.0f, 3.0f}, 7.0f, 8.5f, shirt, rim);
        pen.limb(chest + Vec{-7.5f, 1.5f}, chest + Vec{7.5f, 1.5f}, 3.6f, 3.6f, shirt, rim);
        const Vec head{x + 0.6f * nod, 24.0f + 2.2f * nod};
        pen.limb(head + Vec{0.0f, 0.5f}, head + Vec{0.0f, 7.5f}, 6.2f, 5.4f, hair, rim);  // long hair
        pen.limb(chest, head + Vec{0.0f, 4.0f}, 2.4f, 2.4f, skin * 0.7f);
        pen.limb(head + Vec{0.0f, 0.5f}, head + Vec{0.0f, 2.8f}, 4.0f, 3.3f, skin);
        pen.limb(head + Vec{-3.6f, -2.8f}, head + Vec{3.6f, -2.8f}, 1.9f, 1.9f, RGB{216, 44, 60}, rim * 0.6f);  // bandana
        pen.rect(head.x - 2.4f, head.y + 0.4f, head.x - 0.9f, head.y + 1.5f, {48, 26, 34});
        pen.rect(head.x + 0.9f, head.y + 0.4f, head.x + 2.4f, head.y + 1.5f, {48, 26, 34});
        // Upper arms go behind the toms, forearms are drawn in front of the kit below.
        pen.light = {-0.3f, -0.95f};
        for (size_t i = 0; i < 2; ++i) {
            const float d = i == 0 ? -1.0f : 1.0f;
            const Vec shoulder = chest + Vec{d * 9.0f, 1.5f};
            // Reaching across the chest the elbow hangs below the arm, otherwise it points out.
            const bool front = grip[i].y <= 53.0f;
            const float bend = (grip[i].x - shoulder.x) * d < 0.0f ? -d : d;
            Vec want = joint(shoulder, grip[i], 17.0f, 19.0f, bend);
            want.y = std::clamp(want.y, 43.0f, front ? 49.0f : 58.0f);
            // It follows the hand with a delay, which bends the arm through every stroke.
            elbow_[i] = hands_[i].placed ? mix(elbow_[i], want, 1.0f - std::exp(-dt / 0.09f)) : want;
            hands_[i].placed = true;
            pen.limb(shoulder, elbow_[i], 3.2f, 2.6f, shirt * 1.2f, rim);
            if (!front)  // reaching down past the toms
                pen.limb(elbow_[i], grip[i], 2.5f, 2.0f, skin, rim * 0.7f);
        }
    }

    // --- kit -----------------------------------------------------------------------------------------------
    overlay(buf_, kit_);
    // Bass drum front head: cream skin with a painted emblem, pushed out by the kick.
    const float push = kick_.v;
    pen.paint(KickX - KickR, KickY - KickR, KickX + KickR, KickY + KickR, [&](float x, float y, RGB& out) {
        const float dx = x - KickX, dy = y - KickY, d2 = dx * dx + dy * dy;
        constexpr float R = KickR - 2.9f;
        if (d2 > R * R)
            return 0.0f;
        const float lit = 0.80f - 0.011f * (dx * 0.6f + dy) + 0.16f * push;
        out = RGB{232, 218, 204} * lit;
        const float swell = 1.0f + 0.10f * push, r2 = d2 / (swell * swell);
        if (r2 < 11.5f * 11.5f)
            out = r2 > 10.0f * 10.0f ? RGB{250, 200, 80} * lit : lerp(RGB{34, 26, 58}, accent, 0.22f + 0.4f * push);
        // Lightning bolt.
        const float bx = dx / swell, by = dy / swell;
        const bool upper = by > -8.0f && by < 1.4f && std::fabs(bx + 0.42f * by + 0.2f) < 2.6f - 0.05f * by;
        const bool lower = by > -1.4f && by < 8.0f && std::fabs(bx + 0.42f * by - 1.6f) < 2.5f * (8.0f - by) / 9.4f;
        if (upper || lower)
            out = RGB{255, 214, 70} * (0.92f + 0.12f * push);
        return std::clamp((R - std::sqrt(d2)) * pen.sx + 0.5f, 0.0f, 1.0f);
    });
    // Drum heads dip and light up where the stick lands.
    const float level[DrumCount] = {tom1_.v, tom2_.v, floorTom_.v, snare_.v};
    for (int i = 0; i < DrumCount; ++i) {
        const Drum& d = Drums[i];
        pen.ellipse(d.x, d.y, d.rx, d.ry, Chrome * 0.86f);
        pen.ellipse(d.x, d.y + 0.2f, d.rx - 1.3f, d.ry - 0.9f, lerp(RGB{206, 198, 206}, RGB{255, 250, 236}, level[i]));
        if (level[i] > 0.08f)
            pen.pool(d.x, d.y, d.rx * 1.25f, d.ry * 2.4f, lerp(accent, RGB{255, 240, 210}, 0.6f) * (0.45f * level[i]));
    }

    // --- cymbals ------------------------------------------------------------------------------------------------
    draw_cymbal(Cymbals[Ride].x, Cymbals[Ride].y, Cymbals[Ride].r, Cymbals[Ride].tilt + cymbals_[Ride].angle, cymbals_[Ride].ring.v);
    draw_cymbal(Cymbals[Crash].x, Cymbals[Crash].y, Cymbals[Crash].r, Cymbals[Crash].tilt + cymbals_[Crash].angle, cymbals_[Crash].ring.v);
    const auto& ht = Cymbals[HatTop];
    draw_cymbal(ht.x, ht.y + 2.6f, ht.r, 0.0f, 0.0f);
    draw_cymbal(ht.x, ht.y - 1.8f * hatOpen_, ht.r, ht.tilt + cymbals_[HatTop].angle, cymbals_[HatTop].ring.v);
    pen.limb({ht.x, ht.y - 8.0f}, {ht.x, ht.y - 2.0f}, 0.6f, 0.6f, Chrome * 0.8f);

    // --- forearms and sticks ----------------------------------------------------------------------------------------
    if (playing)
        for (size_t i = 2; i-- > 0;) {
            const RGB rim = lerp(accent, RGB{255, 255, 255}, 0.5f) * 0.6f;
            if (grip[i].y <= 53.0f)
                pen.limb(elbow_[i], grip[i], 2.6f, 1.8f, RGB{226, 160, 122}, rim);
            const Vec along = tip[i] - grip[i];
            const float l = std::max(1.0f, len(along.x, along.y));
            // The hand turns in the wrist with the stick.
            const Vec palm = grip[i] + along * (3.2f / l);
            pen.limb(palm - along * (4.0f / l), tip[i], 0.95f, 0.75f, {255, 224, 160});
            pen.disc(tip[i], 1.2f, {255, 240, 200});
            pen.limb(grip[i], palm, 1.9f, 2.3f, {236, 172, 132}, rim);
        }

    buf_.blit(canvas);
    return true;
}

SceneDescriptor AudioDrumKitScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "drum-kit";
    d.tags = {"music", "rock", "drums", "stage", "instrument", "audio-reactive", "beat-driven", "drop-reactive",
              "music-showcase", "style:rock", "style:hiphop"};
    d.intensity = 0.72f;
    d.motion = 0.65f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.45f;
    return d;
}
}  // namespace Scenes
