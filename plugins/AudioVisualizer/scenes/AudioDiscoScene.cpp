#include <array>

#include "MusicVistaScenes.h"
#include "kit/FigureKit.h"
#include "kit/GenreVistaKit.h"

// A seventies club seen from the dance floor. The room is a real box, so the
// mirror ball's dots run over walls, floor and ceiling as they should; the
// dancers move through choreographed poses that land on the beat.

namespace Scenes {
using namespace AudioKit;

namespace {
constexpr float Focal = 90.0f, EyeY = 60.0f;                                 // horizon of the picture
constexpr float Floor = -1.55f, Ceiling = 2.75f, Side = 4.4f, Back = 10.5f;  // metres around the eye
constexpr float BallZ = 4.6f, BallH = 2.32f, BallR = 0.56f;

// A pose: hips, neck and head offsets, hands from the neck, feet with their lift. Units of 1/62 body height.
struct Pose {
    float hip, dip, neck, head, lx, ly, rx, ry, lf, ll, rf, rl;
};
using Move = std::array<Pose, 4>;  // one pose per beat
constexpr std::array<Move, 8> Moves{{
    // Pointing to the ceiling and across the body.
    {{{3, 1, -1, 1, -9, 17, 17, -15, -8, 0, 7, 0},
      {-3, 4, 1, -1, -9, 17, -9, 14, -8, 0, 7, 0},
      {3, 1, -1, 1, -9, 17, 17, -15, -8, 0, 7, 0},
      {-3, 4, 2, -1, -9, 17, 13, 16, -8, 0, 7, 0}}},
    // Side step and clap.
    {{{-2, 3, 0, -1, -20, 3, 20, 3, -11, 0, 8, 0},
      {4, 0, 2, 1, -1, -3, 2, -3, 4, 0, 10, 0},
      {2, 3, 0, 1, -20, 3, 20, 3, -8, 0, 11, 0},
      {-4, 0, -2, -1, -2, -3, 1, -3, -10, 0, -4, 0}}},
    // Both arms wave overhead.
    {{{4, 1, 0, 2, -8, -20, 15, -16, -6, 0, 7, 0},
      {-4, 1, 0, -2, -15, -16, 8, -20, -7, 0, 6, 0},
      {4, 1, 0, 2, -8, -20, 15, -16, -6, 0, 7, 0},
      {-4, 1, 0, -2, -15, -16, 8, -20, -7, 0, 6, 0}}},
    // Rolling forearms, down and up again.
    {{{2, 1, 1, 1, -4, 6, 5, 9, -7, 0, 7, 0},
      {-2, 5, -1, -1, -4, 7, 5, 10, -8, 0, 8, 0},
      {2, 8, 1, 1, -4, 6, 5, 9, -9, 0, 9, 0},
      {-2, 4, -1, -1, -4, 5, 5, 8, -8, 0, 8, 0}}},
    // Fist pumps with a lifted knee.
    {{{-1, 0, 0, 0, -10, 9, 10, -20, -5, 0, 7, 9},
      {1, 5, 0, 1, -12, 5, 12, 3, -7, 0, 7, 0},
      {1, 0, 0, 0, -10, -20, 10, 9, -7, 9, 5, 0},
      {-1, 5, 0, -1, -12, 3, 12, 5, -7, 0, 7, 0}}},
    // The twist.
    {{{4, 5, -2, 0, -15, 7, 6, 12, -5, 0, 8, 0},
      {-4, 7, 2, 0, -6, 12, 15, 7, -8, 0, 5, 0},
      {4, 6, -2, 0, -15, 7, 6, 12, -5, 0, 8, 0},
      {-4, 4, 2, 0, -6, 12, 15, 7, -8, 0, 5, 0}}},
    // A turn, arms flung out at the end.
    {{{0, 1, 0, 0, -9, -17, 9, -17, -4, 0, 4, 0},
      {0, 0, 0, 0, -6, -20, 6, -20, -3, 0, 3, 0},
      {0, 4, 0, 0, -20, -4, 20, -4, -10, 0, 10, 0},
      {2, 1, 0, 1, -9, 17, 19, -7, -8, 0, 8, 0}}},
    // Kicks to the side.
    {{{-3, 1, -2, -1, -17, -8, 15, 7, -3, 0, 17, 7},
      {0, 4, 0, 0, -8, 9, 8, 9, -6, 0, 6, 0},
      {3, 1, 2, 1, -15, 7, 17, -8, -17, 7, 3, 0},
      {0, 4, 0, 0, -8, 9, 8, 9, -6, 0, 6, 0}}},
}};

enum class Wear : uint8_t { Suit, Dress, Shirt, Jumpsuit };
enum class Hair : uint8_t { Afro, Long, Short, Bob, Puffs };
struct Dancer {
    float x, foot, size;
    Wear wear;
    Hair hair;
    int first;    // the move this dancer starts with
    bool mirror;  // dances it the other way round
    RGB top, legs, skin, hairColor;
};
// Far to near; the last three are the stars of the floor.
constexpr RGB Ebony{108, 62, 46}, Brown{158, 96, 66}, Tan{212, 146, 104}, Fair{246, 186, 150};
constexpr RGB Black{40, 24, 36}, Auburn{150, 62, 36}, Blond{246, 200, 104};
constexpr std::array<Dancer, 11> Cast{{
    {36, 80, 0.33f, Wear::Shirt, Hair::Short, 2, false, {70, 190, 180}, {70, 60, 130}, Tan, Black},
    {48, 79, 0.31f, Wear::Dress, Hair::Long, 5, true, {250, 120, 90}, {250, 120, 90}, Fair, Auburn},
    {81, 79, 0.31f, Wear::Shirt, Hair::Afro, 1, false, {250, 200, 80}, {120, 60, 60}, Ebony, Black},
    {93, 80, 0.33f, Wear::Dress, Hair::Bob, 4, true, {150, 110, 240}, {150, 110, 240}, Brown, Black},
    {5, 95, 0.60f, Wear::Shirt, Hair::Afro, 3, false, {244, 110, 60}, {86, 62, 140}, Brown, Black},
    {43, 91, 0.52f, Wear::Dress, Hair::Puffs, 7, false, {70, 200, 220}, {70, 200, 220}, Ebony, Black},
    {85, 91, 0.52f, Wear::Shirt, Hair::Short, 0, true, {120, 200, 90}, {60, 90, 150}, Fair, Blond},
    {123, 95, 0.60f, Wear::Dress, Hair::Long, 2, true, {250, 90, 150}, {250, 90, 150}, Tan, Black},
    {24, 117, 1.0f, Wear::Dress, Hair::Long, 2, false, {255, 186, 60}, {255, 186, 60}, Tan, Auburn},
    {105, 117, 1.0f, Wear::Jumpsuit, Hair::Puffs, 7, true, {214, 60, 150}, {176, 46, 136}, Brown, Black},
    {64, 123, 1.08f, Wear::Suit, Hair::Afro, 0, false, {250, 240, 246}, {236, 222, 238}, Ebony, Black},
}};

Vec project(float x, float y, float z)
{
    return {64.0f + x * Focal / z, EyeY - y * Focal / z};
}
}  // namespace

void AudioDiscoScene::register_properties()
{
    add_property(sensitivity_);
    add_property(spinSpeed_);
    add_property(spotCount_);
}

void AudioDiscoScene::build_room()
{
    room_.assign(128 * 128, {});
    for (int py = 0; py < 128; ++py)
        for (int px = 0; px < 128; ++px) {
            const float dx = (px + 0.5f - 64.0f) / Focal, dy = (EyeY - py - 0.5f) / Focal;
            const float tx = Side / std::max(0.001f, std::fabs(dx)),
                        ty = (dy < 0.0f ? Floor : Ceiling) / (std::fabs(dy) < 0.001f ? 0.001f : dy);
            const float z = std::min({tx, ty, Back}), wx = dx * z, wy = dy * z, up = wy - Floor;
            const float fade = std::exp(-(Back - z) * 0.09f);  // brightest at the stage end
            auto& c = room_[static_cast<size_t>(py * 128 + px)];
            const float grain = 0.93f + 0.14f * hash(static_cast<uint32_t>(py * 128 + px) * 11u);
            if (z >= Back) {
                // Stage end: arches of light tubes around the booth.
                c.base = RGB{58, 22, 84};
                const float d = len(wx, std::max(0.0f, up - 1.1f));
                const float ring = (d - 1.15f) / 0.44f;
                const int i = static_cast<int>(std::floor(ring));
                if (i >= 0 && i < Arches) {
                    c.lamp = static_cast<int16_t>(Tiles + i);
                    c.share = ring - static_cast<float>(i) < 0.66f ? 1.0f : 0.16f;
                }
                else if (i < 0)
                    c.base = RGB{84, 28, 96};
            }
            else if (z == tx) {
                // Side walls: mirrors between padded pillars, each pillar with a tube.
                const float at = z / 1.45f, u = fract(at);
                const int i = std::min(Tubes / 2 - 1, static_cast<int>(at) - 1);
                const bool pillar = u > 0.62f;
                if (pillar) {
                    const float round = 1.0f - std::fabs(u - 0.81f) / 0.19f;
                    c.base = RGB{120, 38, 92} * (0.35f + 0.65f * round) * (fract(up * 1.8f) < 0.10f ? 0.6f : 1.0f);
                }
                else {
                    const bool rim = u < 0.05f || u > 0.57f || up < 0.9f || up > 3.7f;
                    c.base = up < 0.8f ? RGB{70, 24, 66}
                             : rim     ? RGB{190, 120, 90}
                                       : lerp(RGB{40, 24, 78}, RGB{92, 48, 126}, fract((up + u) * 0.9f) < 0.22f ? 1.0f : 0.25f);
                }
                if (i >= 0 && up > 0.5f && up < 3.95f) {
                    const float off = std::fabs(u - 0.81f);
                    c.lamp = static_cast<int16_t>(Tiles + Arches + i + (dx > 0.0f ? Tubes / 2 : 0));
                    c.share = off < 0.055f ? 1.0f : 0.40f * std::max(0.0f, 1.0f - off * 3.0f);
                }
                c.base = c.base * fade;
            }
            else if (dy < 0.0f) {
                // Glass floor over coloured lamps.
                const float u = wx / 0.95f + TileCols * 0.5f, v = (z - 1.6f) / 0.85f;
                const int col = static_cast<int>(std::floor(u)), row = static_cast<int>(std::floor(v));
                if (col < 0 || col >= TileCols || row < 0 || row >= TileRows)
                    c.base = RGB{74, 26, 70} * fade;
                else {
                    const float fu = std::fabs(fract(u) - 0.5f), fv = std::fabs(fract(v) - 0.5f), pixel = z / Focal;
                    const bool seam = fu > 0.5f - 0.5f * pixel - 0.012f || fv > 0.5f - 0.35f * pixel * z - 0.012f;
                    c.base = seam ? RGB{30, 14, 44} : RGB{30, 18, 48};
                    c.lamp = static_cast<int16_t>(row * TileCols + col);
                    // Brightest over the lamp in the middle of a tile.
                    c.share = seam ? 0.10f : 0.72f + 0.34f * (1.0f - 2.0f * std::max(fu, fv));
                }
            }
            else {
                // Dark ceiling with beams and rows of small bulbs.
                const float u = fract(wx / 1.1f + 0.5f), v = fract(z / 1.1f);
                const float pixel = z / Focal;
                c.base = (v < 0.16f ? RGB{66, 34, 84} : RGB{30, 14, 46}) * fade;
                if (std::fabs(u - 0.5f) < 0.62f * pixel && std::fabs(v - 0.55f) < 0.9f * pixel) {
                    c.lamp = static_cast<int16_t>(Tiles + static_cast<int>(z * 1.7f) % Arches);
                    c.share = 0.75f;
                }
            }
            c.base = c.base * grain;
        }
    for (size_t i = 0; i < Tiles; ++i)
        tileHue_[i] = palette_.value + 120.0f * hash(static_cast<uint32_t>(i) * 7u), tileLit_[i] = hash(static_cast<uint32_t>(i) * 3u);
}

void AudioDiscoScene::next_pattern()
{
    const uint32_t step = beatCount_ % 8u, kind = beatCount_ / 8u % 4u;
    for (int i = 0; i < Tiles; ++i) {
        const int row = i / TileCols, col = i % TileCols;
        const float rx = std::fabs(col - 3.5f), rz = std::fabs(static_cast<float>(row) - 2.0f);
        bool on;
        if (kind == 0)
            on = (row + col + static_cast<int>(step)) % 2 == 0;
        else if (kind == 1)
            on = static_cast<uint32_t>(std::max(rx + 0.5f, rz)) % 4u == step % 4u;  // rings run outwards
        else if (kind == 2)
            on = (col + row + static_cast<int>(step)) % 4 < 2;
        else
            on = hash(beatCount_ * 97u + static_cast<uint32_t>(i)) < 0.5f;
        if (on) {
            tileLit_[static_cast<size_t>(i)] = 1.0f;
            tileHue_[static_cast<size_t>(i)] =
                palette_.value + (kind == 1 ? 40.0f * static_cast<float>(step % 4u) : (row + col) % 3 * 55.0f) - 40.0f;
        }
    }
}

void AudioDiscoScene::draw_ball()
{
    const Vec c = project(0, BallH, BallZ);
    const float r = BallR * Focal / BallZ;
    rect(buf_, 64, 0, 65, static_cast<int>(c.y - r) + 1, RGB{150, 130, 170});
    glow(buf_, c.x, c.y, r * 2.3f, hsv(palette_.value, 0.35f, 0.42f));
    const RGB left = hsv(palette_.value, 0.55f, 1.0f), right = hsv(palette_.value + 140.0f, 0.55f, 1.0f);
    for (int y = static_cast<int>(c.y - r); y <= static_cast<int>(c.y + r); ++y) {
        const float ny = (y + 0.5f - c.y) / r, half = std::sqrt(std::max(0.0f, 1.0f - ny * ny));
        const int band = (y - static_cast<int>(c.y - r)) / 2;
        const bool joint = (y - static_cast<int>(c.y - r)) % 2 == 1;
        for (int x = static_cast<int>(c.x - r); x <= static_cast<int>(c.x + r); ++x) {
            const float nx = (x + 0.5f - c.x) / r;
            if (std::fabs(nx) >= half || !buf_.inside(x, y))
                continue;
            const float s = nx / half, nz = std::sqrt(1.0f - s * s) * half;
            // Longitude without atan2: close enough for facets.
            const float lon = s * (1.0f + 0.5708f * s * s) + spin_, facet = lon * (2.0f + 7.0f * half) / Pi * 1.6f;
            const int cell = static_cast<int>(std::floor(facet));
            const float g = hash(static_cast<uint32_t>((cell + 4096) * 131 + band * 7919));
            float v = 0.22f + 0.40f * nz - 0.22f * ny + 0.30f * (g - 0.5f);
            if (fract(facet) < 0.16f || (joint && r > 9.0f && g < 0.5f))
                v *= 0.55f;
            RGB col = lerp(left, right, 0.5f + 0.6f * nx) * std::max(0.08f, v) + RGB{40, 36, 52} * nz;
            const float flash = fract(g * 7.0f + spin_ * 0.9f);
            if (flash < 0.13f)
                col = RGB{255, 250, 240};
            buf_.at(x, y) = col;
        }
    }
}

void AudioDiscoScene::draw_booth()
{
    Pen pen(buf_);
    const RGB accent = hsv(palette_.value + 40.0f, 0.75f, 1.0f);
    const float nod = beat_.v * 0.9f;
    // The DJ, headphones on, one hand on the record, the other in the air.
    const RGB shirt{255, 236, 210}, skin = Brown;
    pen.limb({62.0f, 63.5f + nod * 0.4f}, {66.0f, 63.5f + nod * 0.4f}, 2.6f, 2.6f, shirt * 0.9f);
    pen.limb({64, 64}, {64, 69}, 3.4f, 3.2f, shirt * 0.8f);
    pen.limb({67, 63.5f}, {70.5f, 61.0f - 6.0f * clock_.lift()}, 1.1f, 0.9f, shirt, {});
    pen.disc({70.8f, 60.0f - 6.4f * clock_.lift()}, 1.2f, skin);
    pen.limb({61, 64}, {58.5f, 67.5f}, 1.1f, 0.9f, shirt);
    pen.disc({64, 58.6f + nod}, 2.8f, skin);
    pen.limb({62.0f, 56.6f + nod}, {66.0f, 56.6f + nod}, 1.1f, 1.1f, accent);
    // Booth with a strip of level lights, speakers on both sides.
    rect(buf_, 53, 67, 76, 75, RGB{52, 20, 70});
    rect(buf_, 53, 67, 76, 68, RGB{255, 190, 130});
    for (int i = 0; i < 10; ++i) {
        const float v = spectrum_.band(static_cast<float>(i) * 0.1f, static_cast<float>(i + 1) * 0.1f);
        for (int j = 0; j < 5; ++j)
            buf_.set(54 + i * 2 + (i > 4 ? 1 : 0), 73 - j,
                     hsv(palette_.value + 12.0f * static_cast<float>(j), 0.75f, static_cast<float>(j) < v * 5.0f + 0.5f ? 1.0f : 0.22f));
    }
    for (const int x : {42, 78}) {
        rect(buf_, x, 57, x + 8, 75, RGB{34, 18, 46});
        rect(buf_, x, 57, x + 8, 58, RGB{150, 96, 140});
        for (const float y : {62.0f, 70.0f}) {
            pen.disc({static_cast<float>(x) + 4.0f, y}, 3.2f + 0.5f * kick_.v, RGB{120, 86, 128});
            pen.disc({static_cast<float>(x) + 4.0f, y}, 1.5f + 0.9f * kick_.v, lerp(RGB{60, 36, 70}, accent, kick_.v));
        }
    }
}

void AudioDiscoScene::draw_dancer(size_t index)
{
    const auto& d = Cast[index];
    const bool star = d.size > 0.9f, mid = d.size > 0.45f;
    // From one pose to the next, arriving exactly on the beat.
    const auto at = static_cast<int64_t>(std::floor(clock_.beats));
    const auto f = static_cast<float>(clock_.beats - static_cast<double>(at)), t = smoothstep(0.30f, 1.0f, f);
    struct Key {
        const Pose* pose;
        bool flip;
        int move, step;
    };
    const auto key = [&](int64_t beat) {
        const auto phrase = beat / 8;
        const int move = static_cast<int>((phrase + d.first) % static_cast<int64_t>(Moves.size())), step = static_cast<int>(beat % 4);
        return Key{&Moves[static_cast<size_t>(move)][static_cast<size_t>(step)], d.mirror != (phrase % 2 != 0), move, step};
    };
    const Key a = key(at), b = key(at + 1);
    Pose p{};
    {
        const auto side = [](const Key& k) {
            Pose q = *k.pose;
            if (k.flip) {
                q.hip = -q.hip, q.neck = -q.neck, q.head = -q.head;
                std::swap(q.lx, q.rx), std::swap(q.ly, q.ry), std::swap(q.lf, q.rf), std::swap(q.ll, q.rl);
                q.lx = -q.lx, q.rx = -q.rx, q.lf = -q.lf, q.rf = -q.rf;
            }
            return q;
        };
        const Pose q0 = side(a), q1 = side(b);
        const auto go = [&](float Pose::* m) { p.*m = q0.*m + (q1.*m - q0.*m) * t; };
        for (const auto m : {&Pose::hip, &Pose::dip, &Pose::neck, &Pose::head, &Pose::lx, &Pose::ly, &Pose::rx, &Pose::ry, &Pose::lf,
                             &Pose::ll, &Pose::rf, &Pose::rl})
            go(m);
    }
    if (a.move == 3 && b.move == 3) {  // forearms roll around each other
        const auto r = static_cast<float>(std::fmod(clock_.beats, 1.0)) * Tau * 2.0f;
        p.lx += 2.0f * std::cos(r), p.ly += 3.4f * std::sin(r), p.rx -= 2.0f * std::cos(r), p.ry -= 3.4f * std::sin(r);
    }
    // The turn runs over two beats; seen from the side the figure is narrow.
    float facing = 1.0f;
    if (a.move == 6 && a.step < 2)
        facing = std::cos((static_cast<float>(a.step) + f) * Pi);
    const float wide = std::copysign(std::max(0.30f, std::fabs(facing)), facing);
    p.dip = p.dip * 0.75f + 1.2f * beat_.v;

    const float k = d.size;
    const auto place = [&](float x, float y) { return Vec{d.x + x * wide * k, d.foot - y * k}; };
    Pen pen(buf_);
    pen.light = {d.x < 40.0f ? 0.6f : d.x > 88.0f ? -0.6f : -0.35f, -0.85f};
    pen.rimWidth = star ? 1.7f : 1.1f;
    const float dim = star ? 1.0f : mid ? 0.82f : 0.66f;
    const RGB back = hsv(palette_.value + (index % 2 == 0 ? 0.0f : 140.0f), 0.60f, 1.0f), rim = back * (star ? 0.62f : mid ? 0.45f : 0.0f);
    const auto cloth = [&](const RGB& c, float v) { return RGB{c.r * v * dim, c.g * v * dim * 0.94f, c.b * v * dim}; };
    const RGB top = cloth(d.top, 0.88f), shade = cloth(d.top, 0.58f), legs = cloth(d.legs, 0.84f), far_leg = cloth(d.legs, 0.60f);
    const RGB skin = cloth(d.skin, 1.0f), hair = cloth(d.hairColor, 1.0f),
              shoe = d.wear == Wear::Suit ? cloth({90, 40, 60}, 1) : cloth({255, 214, 220}, 0.8f);
    const bool bare = d.wear == Wear::Dress, flared = !bare;

    pen.ellipse(d.x + p.hip * 0.4f * k, d.foot + 0.6f * k, 14.0f * k, 2.6f * k, RGB{16, 8, 26});
    const Vec hip = place(p.hip, 31.0f - p.dip), neck = place(p.neck, 50.0f - p.dip * 0.95f),
              head = neck + Vec{p.head * k * 0.8f, -7.0f * k};
    const auto leg = [&](float s, float foot, float lift, const RGB& c) {
        const Vec start = hip + Vec{s * 2.8f * wide * k, 1.0f * k}, ankle = place(foot, 2.6f + lift);
        const Vec knee = joint(start, ankle, 14.3f * k, 14.0f * k, foot * wide < p.hip * wide ? 1.0f : -1.0f);
        if (flared) {
            pen.limb(start, knee, 3.5f * k, 2.5f * k, c, rim);
            const Vec v = ankle - knee;
            const float l = std::max(0.1f, len(v.x, v.y));
            const Vec n{-v.y / l, v.x / l};
            pen.quad(knee + n * (2.4f * k), ankle + n * (4.3f * k), ankle - n * (4.3f * k), knee - n * (2.4f * k), c, rim);
        }
        else {
            pen.limb(start, knee, 2.7f * k, 1.9f * k, s * wide > 0 ? skin * 0.84f : skin, rim);
            pen.limb(knee, ankle, 2.0f * k, 1.3f * k, s * wide > 0 ? skin * 0.84f : skin, rim);
        }
        pen.limb(ankle + Vec{0.0f, 1.2f * k}, ankle + Vec{(foot * wide > 0 ? 2.6f : -2.6f) * k, 1.8f * k}, 1.7f * k, 1.2f * k, shoe);
    };
    const auto arm = [&](float s, float hx, float hy, const RGB& c) {
        const Vec shoulder = neck + Vec{s * 5.6f * wide * k, 2.2f * k}, hand = neck + Vec{hx * wide * k, hy * k};
        // Raised arms bend outwards, lowered ones with the elbow away from the body.
        const float out = s * wide > 0.0f ? 1.0f : -1.0f;
        const Vec elbow = joint(shoulder, hand, 10.6f * k, 10.4f * k, hand.y < shoulder.y ? out : -out);
        const RGB low = bare || d.wear == Wear::Shirt ? skin : c;
        pen.limb(shoulder, elbow, 2.3f * k, 1.8f * k, bare ? skin : c, rim);
        pen.limb(elbow, hand, 1.8f * k, 1.4f * k, low, rim);
        pen.disc(hand, 1.7f * k, skin, rim);
    };
    const Vec chest_l = neck + Vec{-5.8f * wide * k, 1.4f * k}, chest_r = neck + Vec{5.8f * wide * k, 1.4f * k};
    const float waist = bare ? 3.4f : 4.0f, swing = -(p.hip) * 0.7f;
    for (int pass = mid ? 0 : 1; pass < 2; ++pass) {  // the ones at the back need no outline
        pen.outline = pass == 0 ? (star ? 1.1f : 0.7f) : 0.0f;
        pen.outlineColor = {20, 8, 32};
        const bool front = facing > 0.0f;
        if (d.hair == Hair::Long) {  // falls behind the shoulders and lags behind
            pen.limb(head + Vec{0, -0.5f * k}, head + Vec{(swing * 0.9f) * k, 11.0f * k}, 5.4f * k, 4.0f * k, hair, rim);
        }
        else if (d.hair == Hair::Afro)
            pen.disc(head + Vec{0, -1.8f * k}, 8.0f * k, hair, rim);
        else if (d.hair == Hair::Puffs)
            for (const float s : {-1.0f, 1.0f})
                pen.disc(head + Vec{s * 5.9f * k, (-3.6f + 0.8f * beat_.v) * k}, 3.9f * k, hair, rim * 0.45f);
        else if (d.hair == Hair::Bob)
            pen.limb(head + Vec{0, -0.8f * k}, head + Vec{0, 3.0f * k}, 5.8f * k, 5.4f * k, hair, rim);
        // The arm that reaches across the body comes last.
        if (!(p.rx < 4.0f) || !front)
            arm(1.0f, p.rx, p.ry, shade);
        leg(-1.0f, p.lf, p.ll, wide > 0 ? legs : far_leg);
        leg(1.0f, p.rf, p.rl, wide > 0 ? far_leg : legs);
        pen.quad(chest_l, chest_r, hip + Vec{waist * wide * k, -1.0f * k}, hip + Vec{-waist * wide * k, -1.0f * k}, top, rim);
        pen.limb(neck + Vec{-3.6f * wide * k, 3.4f * k}, neck + Vec{3.6f * wide * k, 3.4f * k}, 2.6f * k, 2.6f * k, top);
        if (bare)
            pen.quad(hip + Vec{-waist * std::fabs(wide) * k, -4.0f * k}, hip + Vec{waist * std::fabs(wide) * k, -4.0f * k},
                     hip + Vec{(8.2f + swing) * k, 9.0f * k}, hip + Vec{(-8.2f + swing) * k, 9.0f * k}, top, rim);
        else
            pen.limb(hip + Vec{-1.6f * wide * k, 0}, hip + Vec{1.6f * wide * k, 0}, 3.4f * k, 3.4f * k, legs);
        if (pass == 1 && mid) {
            if (!bare)
                pen.limb(hip + Vec{-3.6f * wide * k, -2.2f * k}, hip + Vec{3.6f * wide * k, -2.2f * k}, 0.8f * k, 0.8f * k,
                         d.wear == Wear::Suit ? RGB{120, 60, 90} : RGB{255, 214, 110} * dim);
            if (front && (d.wear == Wear::Suit || d.wear == Wear::Jumpsuit)) {
                // Open collar over a dark shirt, with a gold chain.
                const RGB inner = d.wear == Wear::Suit ? RGB{96, 26, 74} : skin;
                pen.quad(neck + Vec{-2.6f * wide * k, 1.0f * k}, neck + Vec{2.6f * wide * k, 1.0f * k}, neck + Vec{0.5f * k, 11.0f * k},
                         neck + Vec{-0.5f * k, 11.0f * k}, inner);
                pen.disc(neck + Vec{0, 5.4f * k}, 0.8f * k, RGB{255, 220, 100});
            }
        }
        pen.limb(neck + Vec{0, 1.6f * k}, head, 1.9f * k, 1.9f * k, skin * 0.82f);
        pen.limb(head + Vec{0, -0.8f * k}, head + Vec{0, 1.2f * k}, 4.3f * k, 3.7f * k, front ? skin : hair,
                 pass == 1 ? rim * 0.7f : RGB{});
        if (front) {
            // Hairline, then a small face for the ones close to us.
            if (d.hair == Hair::Afro)
                pen.limb(head + Vec{-2.6f * k, -4.4f * k}, head + Vec{2.6f * k, -4.4f * k}, 1.9f * k, 1.9f * k, hair);
            else {
                pen.limb(head + Vec{-2.4f * k, -4.2f * k}, head + Vec{2.6f * k, -3.8f * k}, 2.1f * k, 1.7f * k, hair,
                         pass == 1 ? rim : RGB{});
                if (d.hair == Hair::Long || d.hair == Hair::Bob)
                    for (const float s : {-1.0f, 1.0f})
                        pen.limb(head + Vec{s * 4.2f * k, -2.5f * k}, head + Vec{(s * 4.6f + swing * 0.3f) * k, 3.6f * k}, 1.3f * k,
                                 1.0f * k, hair);
            }
            if (star && pass == 1 && facing > 0.6f) {
                const int hx = static_cast<int>(std::floor(head.x + p.head * 0.35f)), hy = static_cast<int>(std::floor(head.y));
                const RGB ink{36, 14, 34};
                buf_.set(hx - 2, hy, ink), buf_.set(hx + 2, hy, ink);
                if (d.wear == Wear::Suit)  // sunglasses
                    rect(buf_, hx - 3, hy - 1, hx + 4, hy + 1, ink), buf_.set(hx - 2, hy - 1, back), buf_.set(hx + 2, hy - 1, back);
                const RGB lips = d.wear == Wear::Suit ? RGB{255, 240, 230} : RGB{230, 50, 80};
                for (int i = -1; i <= 1; ++i) buf_.set(hx + i, hy + 3, lips);
            }
        }
        arm(-1.0f, p.lx, p.ly, top);
        if (p.rx < 4.0f && front)
            arm(1.0f, p.rx, p.ry, top);
    }
    // Sequins flash one by one as the ball turns.
    if (bare && mid)
        for (uint32_t i = 0; i < (star ? 22u : 8u); ++i) {
            const uint32_t tick = static_cast<uint32_t>(time_ * 7.0f + hash(i * 3u) * 9.0f);
            const float u = hash(i * 131u + tick * 977u) - 0.5f, v = hash(i * 71u + tick * 313u);
            const Vec s = mix(neck + Vec{0, 5.0f * k}, hip + Vec{swing * 0.7f * k, 7.0f * k}, v) + Vec{u * (7.0f + 6.0f * v) * k, 0};
            buf_.set(static_cast<int>(s.x), static_cast<int>(s.y), RGB{255, 248, 220} * (star ? 1.0f : 0.75f));
        }
}

bool AudioDiscoScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (room_.empty())
        build_room();
    if (spots_.size() != static_cast<size_t>(spotCount_->get())) {
        spots_.clear();
        for (uint32_t i = 0; i < static_cast<uint32_t>(spotCount_->get()); ++i)
            spots_.push_back({hash(i * 7u + 1u) * Tau, -0.95f + 1.25f * hash(i * 13u + 3u), 0.10f + 0.09f * hash(i * 19u),
                              static_cast<int>(hash(i * 31u + 2u) * 31.0f), i % 3u == 0});
    }
    spectrum_.update(audio, dt, 0.04f, 0.25f);
    clock_.update(audio, dt);
    if (clock_.beats > 6400.0)
        clock_.beats -= 6400.0;
    const float kick = feature(audio, AudioProtocol::Feature::Kick), energy = std::min(1.0f, spectrum_.level * 1.6f);
    if (events_.beatHit) {
        beat_.hit(0.6f + 0.4f * kick);
        ++beatCount_;
        next_pattern();
    }
    if (events_.onsetHit && kick > 0.35f)
        kick_.hit(kick);
    if (events_.dropHit)
        drop_.hit();
    if (events_.dropHit || events_.sectionHit)
        palette_.next();
    beat_.decay(dt, 0.2f);
    kick_.decay(dt, 0.15f);
    drop_.decay(dt, 2.0f);
    palette_.update(dt, 0.8f);
    spin_ += dt * Tau * (tempo(audio, 70.0f, 180.0f, 110.0f) / 60.0f / 16.0f) * spinSpeed_->get() * (1.0f + 1.2f * drop_.v);
    if (spin_ > Tau * 100.0f)
        spin_ -= Tau * 100.0f;

    // --- room ---------------------------------------------------------------------------------
    const float fade = std::exp(-dt / 0.42f);
    for (size_t i = 0; i < Tiles; ++i) {
        tileLit_[i] *= fade;
        light_[i] = hsv(tileHue_[i], 0.82f, 0.24f + (0.48f + 0.18f * energy) * tileLit_[i]);
    }
    for (int i = 0; i < Arches; ++i) {
        const float u = static_cast<float>(i) / Arches, v = spectrum_.band(u * 0.9f, u * 0.9f + 0.16f);
        light_[static_cast<size_t>(Tiles + i)] =
            hsv(palette_.value + 26.0f * static_cast<float>(i) - 30.0f, 0.78f, std::min(1.0f, 0.34f + 0.70f * v + 0.12f * beat_.v));
    }
    for (int i = 0; i < Tubes; ++i) {
        const float v = spectrum_.value[static_cast<size_t>((i % 6) * 5)];
        light_[static_cast<size_t>(Tiles + Arches + i)] =
            hsv(palette_.value + (i < 6 ? 0.0f : 140.0f) + 12.0f * static_cast<float>(i % 6), 0.72f, std::min(1.0f, 0.42f + 0.62f * v));
    }
    for (size_t i = 0; i < room_.size(); ++i) {
        const auto& c = room_[i];
        if (c.lamp < 0) {
            buf_.px[i] = c.base;
            continue;
        }
        const RGB& l = light_[static_cast<size_t>(c.lamp)];
        buf_.px[i] = {c.base.r + l.r * c.share, c.base.g + l.g * c.share, c.base.b + l.b * c.share};
    }
    Pen pen(buf_);
    draw_booth();
    // --- dots of the mirror ball, along real rays through the room --------------------------------
    const float turn_c = std::cos(spin_), turn_s = std::sin(spin_);
    const RGB white = RGB{255, 244, 230}, tint = hsv(palette_.value + 140.0f, 0.65f, 1.0f);
    const float shine = 0.42f + 0.25f * energy + 0.25f * drop_.v;
    for (const auto& s : spots_) {
        const float c0 = std::cos(s.lon), s0 = std::sin(s.lon), flat = std::sqrt(std::max(0.05f, 1.0f - s.rise * s.rise));
        const float dx = (c0 * turn_c - s0 * turn_s) * flat, dz = (s0 * turn_c + c0 * turn_s) * flat, dy = s.rise;
        const float tx = Side / std::max(0.001f, std::fabs(dx)),
                    ty = dy < 0.0f ? (Floor - BallH) / dy : (Ceiling - BallH) / std::max(dy, 0.001f);
        const float tz = dz > 0.0f ? (Back - BallZ) / dz : 1e6f, t = std::min({tx, ty, tz});
        const float z = BallZ + dz * t;
        if (z < 1.5f)
            continue;
        const Vec p = project(dx * t, BallH + dy * t, z);
        const float size = s.size * (0.8f + 0.12f * t) * Focal / z;
        // Lying flat on the floor, narrow on the side walls, round at the end.
        const float rx = std::max(0.8f, t == tx ? size * 0.45f : size), ry = std::max(0.7f, t == ty ? size * 0.45f : size);
        if (p.x < -4.0f || p.x > 132.0f || p.y < -4.0f || p.y > 132.0f)
            continue;
        const float v = shine * (0.6f + 0.7f * spectrum_.value[static_cast<size_t>(s.band)]);
        pen.pool(p.x, p.y, rx * 1.35f, ry * 1.35f, (s.tinted ? tint : white) * v);
    }
    const auto behind = static_cast<size_t>(4.0f * render_quality_scale());
    for (size_t i = 0; i < behind; ++i) draw_dancer(i);
    // --- moving lights: haze beams from the ceiling with their pools on the floor -------------------
    for (int i = 0; i < 4; ++i) {
        const float s = i < 2 ? -1.0f : 1.0f, in = i % 2 == 0 ? 1.0f : 0.45f;
        const Vec from = project(s * 3.7f * in, 2.5f, 4.4f + 1.6f * static_cast<float>(i % 2));
        const float swing = clock_.sway(0.5f * static_cast<float>(i)) * 0.9f;
        const Vec to = project(s * (0.4f + 1.4f * static_cast<float>(i % 2)) + swing, Floor, 4.6f + 0.7f * static_cast<float>(i % 2));
        const RGB c = hsv(palette_.value + 70.0f * static_cast<float>(i), 0.70f, 1.0f);
        const float power =
            (0.13f + 0.12f * spectrum_.band(0.2f * static_cast<float>(i), 0.2f * static_cast<float>(i) + 0.3f) + 0.05f * drop_.v);
        const int y0 = std::max(0, static_cast<int>(from.y)), y1 = std::min(127, static_cast<int>(to.y));
        for (int y = y0; y <= y1; ++y) {
            const float t = (y + 0.5f - from.y) / (to.y - from.y), x = from.x + (to.x - from.x) * t, w = 1.2f + 9.5f * t;
            const float level = power * (1.15f - 0.65f * t), inv = 1.0f / w;
            for (int px = std::max(0, static_cast<int>(x - w)); px <= std::min(127, static_cast<int>(x + w)); ++px) {
                const float e = (static_cast<float>(px) + 0.5f - x) * inv, k = level * (1.0f - e * e);
                if (k <= 0.0f)
                    continue;
                RGB& o = buf_.at(px, y);
                o.r += c.r * k, o.g += c.g * k, o.b += c.b * k;
            }
        }
        pen.pool(to.x, to.y, 14.0f, 5.0f, c * (power * 2.2f));
        pen.disc(from, 2.0f, RGB{44, 26, 60});
        pen.disc({from.x, from.y + 1.4f}, 1.2f, lerp(c, RGB{255, 255, 255}, 0.6f));
    }
    draw_ball();
    for (size_t i = 4; i < Cast.size(); ++i) draw_dancer(i);
    present_picture(canvas);
    return true;
}

SceneDescriptor AudioDiscoScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "disco";
    d.tags = {"music", "disco", "dance", "party", "night", "spectrum", "audio-reactive", "beat-driven", "drop-reactive",
              "music-showcase", "style:party", "style:edm"};
    d.intensity = 0.70f;
    d.motion = 0.62f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.45f;
    return d;
}
}  // namespace Scenes
