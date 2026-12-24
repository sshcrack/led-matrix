#include <array>

#include "GenreVistaScenes.h"
#include "kit/FigureKit.h"

namespace Scenes {
using namespace AudioKit;

namespace {
// Design space 128x128. The half-pipe is one profile extruded towards a
// vanishing point: scale 1 is the front edge, BackScale the far edge.
constexpr float LipX = 44.0f, LipY = 78.0f;  // half width and height of the coping
constexpr float FlatX = 13.0f, FloorY = 116.0f;
constexpr float CurveW = LipX - FlatX + 0.4f, CurveH = 44.0f;
constexpr float VanishX = 64.0f, VanishY = 54.0f;
constexpr float BackScale = 0.80f, RideScale = 0.90f;
constexpr float WallTop = 66.0f, FenceTop = 47.0f;
constexpr int Bands = 8;

float profile(float x)
{
    const float a = std::fabs(x - 64.0f);
    if (a >= LipX)
        return LipY;
    if (a <= FlatX)
        return FloorY;
    const float e = (a - FlatX) / CurveW;
    return FloorY - CurveH + CurveH * std::sqrt(1.0f - e * e);
}

// Riding line: q runs 0..1 from the left coping to the right one.
struct Ride {
    Vec p;
    float angle;  // of the surface, radians
};
Ride ride_line(float q)
{
    constexpr float Arc = 0.40f;  // share of the way spent in one transition
    Ride r;
    if (q > Arc && q < 1.0f - Arc) {
        const float t = (q - Arc) / (1.0f - 2.0f * Arc);
        r.p = {64.0f - FlatX + 2.0f * FlatX * t, FloorY};
        r.angle = 0.0f;
    }
    else {
        const bool left = q < 0.5f;
        const float t = std::clamp(left ? q / Arc : (1.0f - q) / Arc, 0.0f, 1.0f);  // 0 at the coping
        const float a = (1.0f - t) * 1.42f;
        const float out = FlatX + CurveW * std::sin(a);
        r.p = {left ? 64.0f - out : 64.0f + out, FloorY - CurveH + CurveH * std::cos(a)};
        r.angle = left ? a : -a;
    }
    r.p = {VanishX + (r.p.x - VanishX) * RideScale, VanishY + (r.p.y - VanishY) * RideScale};
    return r;
}

// Paint in the park: a muted rainbow on the wall behind the ride and sprayed
// colour fields on the plywood. Neither has outlines, so the skater stays the
// only crisp, bright shape.
constexpr int Pieces = 3, Arcs = 4;
constexpr int MuralBand = 8, WindowBand = 16;  // offsets in glowBand_
constexpr float ArcX = 64.0f, ArcY = 104.0f;
struct Spray {
    float x, y, rx, ry;
};
constexpr Spray Sprays[Pieces] = {{8.0f, 92.0f, 13.0f, 9.0f}, {19.0f, 105.0f, 12.0f, 9.0f}, {108.0f, 108.0f, 13.0f, 8.0f}};
constexpr float HutX = 108.0f, HutY = 86.0f, HutW = 15.0f, HutH = 12.0f;  // lit window under the right deck
constexpr float GroundY = 121.0f;

// One crossing in beats: the ride, then the air.
constexpr float RideBeats = 2.4f, AirBeats = 1.6f, LegBeats = RideBeats + AirBeats;

// Body positions through a crossing. Every phase has its own: absorb the
// landing, stand up over the flat, pump, pop off the coping, tuck, reach for
// the ramp again. Arm angles run from hanging (0) over level (1.6) to up (3.1).
struct Key {
    float t, crouch, bend, armF, armB;
};
constexpr Key Keys[] = {{0.0f, 0.30f, 0.45f, 1.7f, 1.6f},  {0.35f, 1.0f, 0.95f, 1.2f, 1.5f},  {0.85f, 0.45f, 0.45f, 0.9f, 1.2f},
                        {1.25f, 0.15f, 0.20f, 0.7f, 0.9f}, {1.80f, 0.90f, 0.85f, 0.8f, 0.5f}, {2.20f, 0.35f, 0.35f, 1.8f, 1.1f},
                        {2.45f, 0.0f, 0.05f, 2.7f, 1.7f},  {2.85f, 0.95f, 0.60f, 1.9f, 2.1f}, {3.35f, 1.0f, 0.70f, 2.0f, 2.3f},
                        {3.75f, 0.10f, 0.20f, 1.9f, 1.8f}, {4.0f, 0.30f, 0.45f, 1.7f, 1.6f}};

enum Trick { Grab, Method, Kickflip, Handplant, TrickCount };
}  // namespace

void AudioSkateparkScene::register_properties()
{
    add_property(sensitivity_);
    add_property(speed_);
    add_property(graffiti_);
}

void AudioSkateparkScene::init_world()
{
    const int W = matrix_width, H = matrix_height;
    const float sx = W / 128.0f, sy = H / 128.0f;
    world_.resize(W, H);
    glowBand_.assign(static_cast<size_t>(W * H), -1);
    glowTint_.assign(static_cast<size_t>(W * H), 0.0f);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float gx = (x + 0.5f) / sx, gy = (y + 0.5f) / sy;
            const int px = static_cast<int>(gx), py = static_cast<int>(gy);
            const auto i = static_cast<size_t>(y * W + x);
            const float grain = 0.93f + 0.14f * hash(static_cast<uint32_t>(x * 7919 + y * 104729));

            // First depth at which the line of sight meets the ramp.
            float depth = 0.0f;
            for (float k = 1.0f; k >= BackScale; k -= 0.005f) {
                const float wx = VanishX + (gx - VanishX) / k, wy = VanishY + (gy - VanishY) / k;
                if (wy >= profile(wx)) {
                    depth = k;
                    break;
                }
            }
            RGB c;
            const bool skirt = depth >= 1.0f;
            if (skirt) {
                const float edge = gy - profile(gx);
                if (gy >= GroundY) {
                    // Pavement in front of the ramp.
                    c = lerp(RGB{84, 66, 92}, RGB{58, 46, 72}, (gy - GroundY) / 7.0f) * grain;
                    if (gy < GroundY + 1.0f)
                        c = RGB{34, 24, 48};
                }
                else {
                    // Worn plywood sheets: warm where the lamps reach, scuffed, with darker joints.
                    const int sheet = px / 22;
                    const float ply = 0.90f + 0.16f * hash(static_cast<uint32_t>(sheet * 71 + 5)) +
                                      0.10f * std::sin(gy * 1.1f + 2.0f * std::sin(gx * 0.21f + sheet));
                    c = lerp(RGB{112, 76, 84}, RGB{66, 46, 72}, (gy - LipY) / 44.0f) * (ply * grain);
                    if (px % 22 == 10 || py == 100)
                        c = c * 0.68f;
                    if (hash(static_cast<uint32_t>((px + py / 2) * 131 + (py / 3) * 977)) > 0.965f)
                        c = c * 1.35f;
                    if (graffiti_->get() && edge > 3.2f)
                        for (int p = 0; p < Pieces; ++p) {
                            const Spray& sp = Sprays[p];
                            const float dx = (gx - sp.x) / sp.rx, dy = (gy - sp.y) / sp.ry, d2 = dx * dx + dy * dy;
                            const float speck = 0.72f + 0.28f * hash(static_cast<uint32_t>(x * 31 + y * 977));
                            const float a = std::min(1.0f, 1.5f * std::max(0.0f, 1.0f - d2)) * speck;
                            if (a > 0.05f && (glowBand_[i] < 0 || a > glowTint_[i])) {
                                glowBand_[i] = static_cast<int8_t>(p);
                                glowTint_[i] = a;
                            }
                        }
                }
                if (edge < 1.6f)
                    c = RGB{236, 196, 170};
                else if (edge < 3.2f)
                    c = RGB{120, 80, 90};
            }
            else if (depth > 0.0f) {
                const float wx = VanishX + (gx - VanishX) / depth, a = std::fabs(wx - 64.0f);
                const float far = (1.0f - depth) / (1.0f - BackScale);
                if (a >= LipX - 0.4f) {
                    c = RGB{128, 100, 122} * (0.95f - 0.2f * far);  // deck
                    if (a < LipX + 1.4f)
                        c = RGB{255, 236, 214};  // steel coping
                }
                else {
                    // The low sun stands on the right, so the left wall catches it.
                    const float steep = std::clamp((a - FlatX) / CurveW, 0.0f, 1.0f);
                    const RGB wood = wx < 64.0f ? lerp(RGB{176, 122, 116}, RGB{255, 178, 118}, steep)
                                                : lerp(RGB{176, 122, 116}, RGB{104, 72, 118}, steep);
                    c = wood * ((0.92f - 0.22f * far) * grain);
                    if (std::fabs(a - FlatX) < 0.5f || std::fabs(a - FlatX - 15.0f) < 0.45f)
                        c = c * 0.72f;  // sheet seams
                }
            }
            else if (gy >= WallTop) {
                // Concrete wall behind the ramp, kept dark so the skater stands out.
                c = lerp(RGB{70, 54, 98}, RGB{50, 38, 78}, (gy - WallTop) / 38.0f) * (0.5f + 0.5f * grain);
                const float arc = (len(gx - ArcX, gy - ArcY) - 11.0f) / 6.5f;
                if (gy < WallTop + 1.5f)
                    c = RGB{150, 112, 140};
                else if (graffiti_->get() && arc < Arcs) {
                    const int ring = arc < 0.0f ? 0 : static_cast<int>(arc);
                    glowBand_[i] = static_cast<int8_t>(MuralBand + ring);
                    glowTint_[i] = arc > 0.0f && arc - ring < 0.14f ? 0.25f : 1.0f;
                }
            }
            else {
                const float t = gy / WallTop;
                c = t < 0.45f   ? lerp(RGB{22, 34, 96}, RGB{78, 74, 158}, t / 0.45f)
                    : t < 0.75f ? lerp(RGB{78, 74, 158}, RGB{236, 124, 128}, (t - 0.45f) / 0.3f)
                                : lerp(RGB{236, 124, 128}, RGB{255, 196, 118}, (t - 0.75f) / 0.25f);
                const float streak = std::sin(gy * 0.9f + std::sin(gx * 0.045f) * 2.4f);
                if (gy > 12.0f && gy < 44.0f && streak > 0.86f && std::sin(gx * 0.09f + std::floor(gy / 7.0f) * 2.3f) > -0.1f)
                    c = lerp(c, RGB{255, 156, 150}, 0.42f);
                // Skyline: far hazy blocks, then nearer ones with windows that follow a band.
                const int fb = px / 9, nb = (px + 4) / 13;
                if (gy > 40.0f - 11.0f * hash(static_cast<uint32_t>(fb * 37 + 11)))
                    c = lerp(RGB{120, 82, 146}, RGB{216, 122, 134}, (gy - 30.0f) / 36.0f);
                const float roof = 50.0f - 17.0f * hash(static_cast<uint32_t>(nb * 53 + 4));
                if (gy > roof) {
                    c = RGB{54, 42, 92};
                    const int cx = (px + 4) % 13;
                    if (cx > 1 && cx < 12 && cx % 3 != 1 && py % 4 >= 2 && gy > roof + 2.0f &&
                        hash(static_cast<uint32_t>((cx / 3) * 131 + (py / 4) * 17 + nb * 977)) > 0.35f) {
                        glowBand_[i] = static_cast<int8_t>(WindowBand + ((nb * 3) & 7));
                        c = RGB{70, 52, 96};
                    }
                }
                // Chain-link fence.
                if (gy > FenceTop && ((px + py) % 5 == 0 || (px - py + 500) % 5 == 0)) {
                    c = lerp(c, RGB{40, 34, 70}, 0.42f);
                    glowBand_[i] = -1;
                }
                if (py == static_cast<int>(FenceTop) || (gy > FenceTop && px % 32 == 16)) {
                    c = RGB{150, 134, 170};
                    glowBand_[i] = -1;
                }
            }
            world_.at(x, y) = c;
        }

    // Floodlight masts on both sides.
    Pen pen(world_);
    for (float mx : {7.0f, 121.0f}) {
        pen.rect(mx - 0.5f, 16.0f, mx + 1.5f, 75.0f, RGB{52, 44, 78});
        pen.rect(mx - 6.0f, 9.0f, mx + 7.0f, 17.0f, RGB{40, 34, 62});
    }

    // Furniture in front of the plywood; whatever it covers no longer glows.
    const Buffer before = world_;
    pen.light = {0.75f, -0.66f};
    const RGB leafDark{26, 62, 60}, leaf{44, 104, 76}, leafLit{70, 60, 20};
    const auto bush = [&](float x, float y, float size) {
        for (int l = 0; l < 13; ++l) {
            const auto u = static_cast<uint32_t>(l * 13 + static_cast<int>(x) * 7);
            const float a = Pi * (0.08f + 0.84f * l / 12.0f), reach = size * (0.75f + 0.4f * hash(u));
            const Vec tip{x - std::cos(a) * reach, y - std::sin(a) * reach};
            pen.limb({x, y}, tip, 1.3f, 0.6f, l % 3 == 0 ? leafDark : leaf, leafLit);
        }
    };
    bush(4.0f, 121.0f, 13.0f);
    bush(16.0f, 122.0f, 9.0f);
    // Bench and a potted plant below the hut window.
    const RGB slat{150, 92, 62}, iron{38, 30, 54};
    for (float x : {102.0f, 114.0f}) pen.rect(x, 110.0f, x + 1.5f, 122.0f, iron);
    for (float y : {107.0f, 110.0f}) pen.rect(100.0f, y, 118.0f, y + 2.0f, slat);
    pen.rect(99.0f, 114.0f, 119.0f, 116.0f, {186, 118, 76});
    bush(124.0f, 114.0f, 9.0f);
    pen.quad({120.5f, 113.5f}, {127.5f, 113.5f}, {126.5f, 122.0f}, {121.5f, 122.0f}, {150, 74, 58}, {60, 40, 20});
    pen.rect(HutX - 1.5f, HutY - 1.5f, HutX + HutW + 1.5f, HutY + HutH + 2.5f, {58, 38, 56});
    pen.rect(HutX - 2.5f, HutY + HutH + 1.0f, HutX + HutW + 2.5f, HutY + HutH + 2.5f, {150, 110, 104});
    for (size_t i = 0; i < world_.px.size(); ++i) {
        const RGB &a = before.px[i], &b = world_.px[i];
        if (a.r != b.r || a.g != b.g || a.b != b.b)
            glowBand_[i] = -1;
    }
    // Six panes, each with its own band.
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float gx = ((x + 0.5f) / sx - HutX) / HutW * 3.0f, gy = ((y + 0.5f) / sy - HutY) / HutH * 2.0f;
            if (gx < 0.0f || gx >= 3.0f || gy < 0.0f || gy >= 2.0f)
                continue;
            const float fx = gx - std::floor(gx), fy = gy - std::floor(gy);
            if (fx < 0.1f || fx > 0.9f || fy < 0.09f || fy > 0.91f)
                continue;
            const auto i = static_cast<size_t>(y * W + x);
            world_.px[i] = lerp(RGB{96, 62, 44}, RGB{70, 40, 40}, gy * 0.5f);
            glowBand_[i] = static_cast<int8_t>(WindowBand + static_cast<int>(gx) + 3 * static_cast<int>(gy));
        }
    paintedGraffiti_ = graffiti_->get();
}

void AudioSkateparkScene::draw_skater(const Pose& pose)
{
    Pen pen(buf_);
    pen.light = {0.75f, -0.66f};
    constexpr float Size = 1.15f, Leg = 6.4f * Size, Arm = 5.4f * Size;
    const float f = pose.facing;
    struct Frame {
        Vec at, fwd, up;
        [[nodiscard]] Vec operator()(float x, float y) const { return at + fwd * (x * Size) + up * (y * Size); }
    };
    const auto frame = [&](const Vec& origin, float angle) -> Frame {
        const float c = std::cos(angle), s = std::sin(angle);
        return {origin, {f * c, f * s}, {s, -c}};
    };
    // The board has its own angle; the body balances over the feet at another.
    const Frame board = frame(pose.pos, pose.angle);
    const float side = f * board.up.y <= 0.0f ? 1.0f : -1.0f;
    const Vec footB = board(-3.9f, 2.0f + pose.boardGap), footF = board(3.9f, 2.0f + pose.boardGap);
    const Frame body = frame(mix(footB, footF, 0.5f), pose.angle + pose.twist);
    const Vec hip = body(-2.4f * pose.crouch, 11.0f - 5.6f * pose.crouch);
    const float cb = std::cos(pose.bend), sb = std::sin(pose.bend);
    const Frame torso{hip, body.fwd * cb - body.up * sb, body.up * cb + body.fwd * sb};
    const Vec neck = torso(0.0f, 8.6f), head = neck + (torso.up * 0.65f + body.up * 0.35f) * (4.4f * Size) + torso.fwd * (0.6f * Size);
    const auto hand = [&](float dir, float raise) {
        return neck + (torso.fwd * (std::sin(raise) * dir) - torso.up * std::cos(raise)) * (9.4f * Size);
    };
    Vec handF = hand(1.0f, pose.armF), handB = hand(-1.0f, pose.armB);
    if (pose.grab > 0.0f) {
        Vec& grabbing = pose.frontGrab ? handF : handB;
        grabbing = mix(grabbing, board(pose.frontGrab ? 4.6f : 0.6f, 1.6f), pose.grab);
    }
    handB = mix(handB, pose.plant, pose.planted);
    const Vec kneeB = joint(hip, footB, Leg, Leg, side), kneeF = joint(hip, footF, Leg, Leg, -side);
    const Vec elbowB = joint(neck, handB, Arm, Arm, side), elbowF = joint(neck, handF, Arm, Arm, -side);

    const RGB shirt{255, 212, 56}, jeans{120, 178, 250}, skin{246, 186, 146}, helmet{250, 246, 236}, shoe{255, 90, 70};
    const RGB rim{90, 60, 30};
    // The first pass lays a dark outline so the skater stands out against the park.
    for (int pass = 0; pass < 2; ++pass) {
        pen.outline = pass == 0 ? 1.1f : 0.0f;
        const float roll = std::cos(pose.boardRoll);
        const RGB deck = roll >= 0.0f ? RGB{255, 128, 60} : RGB{255, 70, 150};  // the underside shows while it flips
        const float thick = 1.0f + 1.3f * (1.0f - std::fabs(roll));
        pen.limb(board(-5.5f, 1.0f), board(5.5f, 1.0f), thick, thick, deck);
        pen.limb(board(5.5f, 1.0f), board(7.6f, 2.2f), 1.0f, 0.9f, deck);
        pen.limb(board(-5.5f, 1.0f), board(-7.6f, 2.2f), 1.0f, 0.9f, deck);
        const float wheelY = roll >= 0.0f ? -0.6f : 2.6f;
        pen.disc(board(-4.4f, wheelY), 1.3f, {255, 244, 210});
        pen.disc(board(4.4f, wheelY), 1.3f, {255, 244, 210});
        pen.limb(neck, elbowF, 1.8f, 1.5f, shirt * 0.72f);
        pen.limb(elbowF, handF, 1.5f, 1.3f, skin * 0.88f);
        pen.limb(hip, kneeB, 2.6f, 2.1f, jeans * 0.75f, rim);
        pen.limb(kneeB, footB, 2.1f, 1.8f, jeans * 0.75f, rim);
        pen.limb(hip, kneeF, 2.6f, 2.1f, jeans, rim);
        pen.limb(kneeF, footF, 2.1f, 1.8f, jeans, rim);
        for (const Vec& foot : {footB, footF}) pen.limb(foot - board.fwd * 0.7f, foot + board.fwd * 1.8f, 1.4f, 1.2f, shoe);
        pen.limb(hip, neck, 2.7f, 3.2f, shirt, rim);
        pen.limb(neck, elbowB, 1.8f, 1.6f, shirt, rim);
        pen.limb(elbowB, handB, 1.5f, 1.4f, skin);
        pen.disc(head, 3.5f, skin);
        pen.disc(head + torso.up * 1.3f - torso.fwd * 0.5f, 3.5f, helmet);
        if (pass == 1)
            pen.limb(head + torso.fwd * 1.8f - torso.up * 0.7f, head + torso.fwd * 2.8f - torso.up * 0.9f, 1.0f, 0.8f, skin);
    }
}

bool AudioSkateparkScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    const int W = matrix_width, H = matrix_height;
    if (world_.w != W || world_.h != H || paintedGraffiti_ != graffiti_->get())
        init_world();
    spectrum_.update(audio, dt, 0.05f, 0.3f);

    const float kick = feature(audio, AudioProtocol::Feature::Kick);
    if (events_.beatHit)
        beat_.hit(0.5f + 0.5f * kick);
    if (events_.onsetHit && kick > 0.35f)
        kick_.hit(kick);
    if (events_.dropHit) {
        drop_.hit();
        palette_.next();
    }
    if (events_.sectionHit)
        palette_.next();
    beat_.decay(dt, 0.25f);
    kick_.decay(dt, 0.2f);
    drop_.decay(dt, 3.0f);
    palette_.update(dt, 1.5f);

    // Ride clock in beats, calm at any tempo: faster songs ride in half time.
    // Take-off and landing fall on beats.
    float bpm = tempo(audio, 50.0f, 200.0f, 100.0f);
    while (bpm > 84.0f) bpm *= 0.5f;
    const float clockDt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.12f);
    ride_ += clockDt * std::max(bpm, 50.0f) / 60.0f * speed_->get();
    if (events_.beatHit && std::fabs(speed_->get() - 1.0f) < 0.05f)
        ride_ += (std::round(ride_ * 2.0f) * 0.5f - ride_) * 0.15f;
    if (ride_ >= 2.0f * LegBeats)
        ride_ -= 2.0f * LegBeats;
    const bool toRight = ride_ < LegBeats;
    const float leg = toRight ? ride_ : ride_ - LegBeats;
    const float side = toRight ? 1.0f : -1.0f;  // the coping ahead

    Pose pose;
    for (size_t i = 1; i < std::size(Keys); ++i)
        if (leg <= Keys[i].t || i + 1 == std::size(Keys)) {
            const Key &a = Keys[i - 1], &b = Keys[i];
            const float t = smoothstep(a.t, b.t, leg);
            const auto ease = [t](float from, float to) { return from + (to - from) * t; };
            pose.crouch = ease(a.crouch, b.crouch);
            pose.bend = ease(a.bend, b.bend);
            pose.armF = ease(a.armF, b.armF);
            pose.armB = ease(a.armB, b.armB);
            break;
        }
    float shadowX = 0.0f, shadowY = 0.0f, shadow = 0.0f;
    // Dust where the wheels cross the coping, on the way out and on the way in.
    float dust = 0.0f, dustX = 0.0f, dustY = 0.0f;
    if (leg < RideBeats) {
        airborne_ = false;
        const float u = leg / RideBeats;
        const float q = u - 0.12f * std::sin(Tau * u) / Tau;
        const Ride r = ride_line(toRight ? q : 1.0f - q);
        pose.pos = r.p;
        pose.angle = r.angle;
        pose.twist = -0.22f * r.angle;  // the body stays a little more upright than the wall
        pose.facing = side;
        shadowX = r.p.x;
        shadowY = r.p.y;
        shadow = 1.0f - std::min(1.0f, std::fabs(r.angle));
        const Ride from = ride_line(toRight ? 0.0f : 1.0f);
        dust = std::max(0.0f, 1.0f - leg / 0.45f);
        dustX = from.p.x;
        dustY = from.p.y;
    }
    else {
        if (!airborne_) {
            // A new trick for every air; a drop earns the highest one.
            airborne_ = true;
            ++airs_;
            trick_ = airs_ % TrickCount;
            if (drop_.v > 0.45f && trick_ == Handplant)
                trick_ = Grab;
            airHeight_ = 24.0f + 9.0f * std::min(1.0f, spectrum_.level * 1.8f) + 6.0f * drop_.v;
        }
        const float v = (leg - RideBeats) / AirBeats;  // 0..1 through the air
        const Ride lip = ride_line(toRight ? 1.0f : 0.0f);
        const float hop = 4.0f * v * (1.0f - v);
        // hold: the trick itself; the arc starts and ends exactly on the coping.
        const float hold = smoothstep(0.14f, 0.40f, v) * smoothstep(0.86f, 0.60f, v);
        const float level = smoothstep(0.0f, 0.5f, v) * smoothstep(1.0f, 0.5f, v);
        pose.pos = {lip.p.x - side * 4.0f * hop, lip.p.y - airHeight_ * hop};
        pose.angle = lip.angle * (1.0f - 0.74f * level);
        pose.twist = -0.22f * lip.angle * (1.0f - level);
        // One slow half turn, so the nose points back down at the ramp.
        pose.facing = side * std::cos(Pi * smoothstep(0.22f, 0.82f, v));
        if (std::fabs(pose.facing) < 0.35f)
            pose.facing = pose.facing < 0.0f ? -0.35f : 0.35f;
        dust = std::max(0.0f, 1.0f - (leg - RideBeats) / 0.45f);
        dustX = lip.p.x;
        dustY = lip.p.y;
        switch (trick_) {
            case Grab:
                // Trailing hand on the board, the other thrown up.
                pose.grab = hold;
                pose.angle -= side * 0.18f * hold;
                pose.armF += 0.8f * hold;
                break;
            case Method:
                // Board pulled up behind the back, chest arched to the sky.
                pose.grab = hold;
                pose.frontGrab = true;
                pose.angle += side * 0.55f * hold;
                pose.twist -= side * 0.75f * hold;
                pose.bend -= 0.75f * hold;
                pose.armB += 0.7f * hold;
                break;
            case Kickflip:
                // The feet let go, the board turns once below them and is caught again.
                pose.boardRoll = Tau * smoothstep(0.20f, 0.62f, v);
                pose.boardGap = 5.0f * smoothstep(0.12f, 0.30f, v) * smoothstep(0.72f, 0.56f, v);
                break;
            default: {
                // Handplant: one straight arm on the coping, legs folding over the top.
                const float up = smoothstep(0.05f, 0.45f, v) * smoothstep(0.98f, 0.62f, v);
                pose.angle = lip.angle * (1.0f - up) - side * (Pi - 0.45f) * up;
                pose.twist = -0.22f * lip.angle * (1.0f - up) + side * 0.30f * up;
                pose.pos = {lip.p.x - side * 3.0f * up, lip.p.y - 27.0f * up};
                pose.plant = {lip.p.x, lip.p.y - 1.0f};
                pose.planted = smoothstep(0.30f, 0.75f, up);
                pose.crouch = 0.35f + 0.35f * up;
                pose.bend = 0.3f;
                pose.frontGrab = true;
                pose.grab = smoothstep(0.6f, 1.0f, up);
                pose.facing = side * std::cos(Pi * smoothstep(0.70f, 0.95f, v));
                if (std::fabs(pose.facing) < 0.35f)
                    pose.facing = pose.facing < 0.0f ? -0.35f : 0.35f;
                break;
            }
        }
    }

    // --- cached park, with the music in the windows and the paint ----------------------------
    std::array<RGB, Pieces> paint;
    std::array<RGB, Arcs> mural;
    std::array<float, Bands> window;
    for (int i = 0; i < Pieces; ++i) {
        const float v = spectrum_.band(i / static_cast<float>(Pieces), (i + 1) / static_cast<float>(Pieces));
        paint[static_cast<size_t>(i)] = hsv(palette_.value + i * 40.0f, 0.62f, 1.0f) * (0.30f + 0.38f * v);
    }
    for (int i = 0; i < Arcs; ++i) {
        const float v = spectrum_.band(i / static_cast<float>(Arcs), (i + 1) / static_cast<float>(Arcs));
        mural[static_cast<size_t>(i)] = hsv(palette_.value + 150.0f + i * 32.0f, 0.76f, 1.0f) * (0.07f + 0.36f * v);
    }
    for (int i = 0; i < Bands; ++i) {
        const float v = spectrum_.band(i / static_cast<float>(Bands), (i + 1) / static_cast<float>(Bands));
        window[static_cast<size_t>(i)] = 0.25f + 0.85f * v;
    }
    for (size_t i = 0; i < buf_.px.size(); ++i) {
        const int band = glowBand_[i];
        if (band < 0)
            buf_.px[i] = world_.px[i];
        else if (band >= WindowBand)
            buf_.px[i] = world_.px[i] + RGB{190, 140, 60} * window[static_cast<size_t>(band - WindowBand)];
        else if (band >= MuralBand)
            buf_.px[i] = world_.px[i] + mural[static_cast<size_t>(band - MuralBand)] * glowTint_[i];
        else
            buf_.px[i] = lerp(world_.px[i], paint[static_cast<size_t>(band)], 0.75f * glowTint_[i]);
    }

    Pen pen(buf_);
    pen.light = {0.75f, -0.66f};
    // --- floodlights: a bank of lamps on each mast -------------------------------------------
    const float flood = 0.75f + 0.12f * kick_.v + 0.13f * drop_.v;
    for (float mx : {7.0f, 121.0f}) {
        for (int l = 0; l < 6; ++l) {
            const float lx = mx - 4.5f + (l % 3) * 4.0f, ly = 10.0f + (l / 3) * 4.0f;
            pen.rect(lx, ly, lx + 3.0f, ly + 2.5f, RGB{255, 246, 214} * flood);
        }
        pen.pool(mx, 13.0f, 26.0f, 22.0f, RGB{120, 104, 84} * flood);
    }

    // --- friends on the decks, nodding along -------------------------------------------------
    const auto friend_at = [&](float x, float y, const RGB& top, const RGB& hair, float dir, float lag) {
        const float nod = std::max(0.0f, beat_.v - lag) * 1.6f;
        const RGB skin{226, 160, 124}, legs{40, 38, 84}, rim{80, 50, 30};
        pen.limb({x - 1.6f, y - 9.0f}, {x - 2.0f, y}, 1.6f, 1.3f, legs, rim);
        pen.limb({x + 1.6f, y - 9.0f}, {x + 2.2f, y}, 1.6f, 1.3f, legs, rim);
        pen.limb({x, y - 9.5f}, {x, y - 15.0f + nod * 0.4f}, 2.5f, 2.8f, top, rim);
        pen.limb({x - dir * 2.4f, y - 15.0f}, {x - dir * 3.6f, y - 9.5f}, 1.1f, 1.0f, top * 0.8f);
        pen.limb({x + dir * 2.4f, y - 15.0f}, {x + dir * 5.0f, y - 12.0f - nod * 2.0f}, 1.1f, 1.0f, top, rim);
        pen.disc({x + dir * 0.4f * nod, y - 20.0f + nod}, 2.6f, skin, rim);
        pen.limb({x - 1.8f, y - 21.4f + nod}, {x + 1.8f, y - 21.4f + nod}, 1.5f, 1.5f, hair);
    };
    friend_at(12.0f, 76.0f, {60, 190, 170}, {60, 30, 34}, 1.0f, 0.0f);
    friend_at(121.0f, 76.0f, {250, 150, 60}, {200, 60, 70}, -1.0f, 0.25f);
    // Boombox by the left mast: the speakers push on the kick.
    pen.rect(0.0f, 69.0f, 7.0f, 76.0f, {44, 38, 66});
    pen.rect(0.0f, 69.0f, 7.0f, 70.0f, {190, 180, 210});
    pen.disc({3.5f, 73.0f}, 1.9f + 0.7f * kick_.v, lerp(RGB{150, 140, 170}, RGB{255, 220, 150}, kick_.v));

    if (shadow > 0.0f)
        pen.paint(shadowX - 9.0f, shadowY - 1.0f, shadowX + 9.0f, shadowY + 3.0f, [&](float x, float y, RGB& out) {
            out = {62, 36, 58};
            const float nx = (x - shadowX) / 9.0f, ny = (y - shadowY - 1.0f) / 2.0f;
            return 0.75f * shadow * std::clamp((1.0f - nx * nx - ny * ny) * 2.0f, 0.0f, 1.0f);
        });
    if (dust > 0.0f)
        pen.pool(dustX, dustY - 1.0f, 4.0f + 6.0f * (1.0f - dust), 2.0f + 3.0f * (1.0f - dust), RGB{150, 130, 120} * dust);
    draw_skater(pose);

    buf_.blit(canvas);
    return true;
}

SceneDescriptor AudioSkateparkScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "skatepark";
    d.tags = {"music",       "skate",         "punk",           "dusk",       "spectrum",   "audio-reactive",
              "beat-driven", "drop-reactive", "music-showcase", "style:rock", "style:party"};
    d.intensity = 0.68f;
    d.motion = 0.66f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.40f;
    return d;
}
}  // namespace Scenes
