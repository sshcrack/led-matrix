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

// Bright stickers on the plywood beside the pipe: plain shapes, never letters.
// The wall behind the riding line stays calm, with one big muted rainbow.
constexpr int Pieces = 4, Arcs = 4;
constexpr int MuralBand = 8, WindowBand = 16;  // offsets in glowBand_
constexpr float ArcX = 64.0f, ArcY = 104.0f;
constexpr Vec Star[] = {{10.5f, 80},    {13.1f, 86.7f}, {20.1f, 87.1f}, {14.7f, 91.7f}, {16.5f, 98.5f},
                        {10.5f, 94.7f}, {4.5f, 98.5f},  {6.3f, 91.7f},  {0.9f, 87.1f},  {7.9f, 86.7f}};
constexpr Vec Arrow[] = {{4, 108}, {13, 108}, {13, 102}, {23, 111}, {13, 120}, {13, 114}, {4, 114}};
constexpr Vec Crown[] = {{110, 96}, {108.5f, 84}, {113.5f, 88.5f}, {117.5f, 81.5f}, {121.5f, 88.5f}, {126.5f, 84}, {125, 96}};
constexpr Vec Gem[] = {{105, 107}, {109, 102}, {117, 102}, {121, 107}, {113, 119}};
struct Outline {
    const Vec* points;
    int count, piece;
};
constexpr Outline Outlines[] = {{Star, 10, 0}, {Arrow, 7, 1}, {Crown, 7, 2}, {Gem, 5, 3}};

// Signed distance to a closed outline, negative inside.
float outline_distance(const Outline& o, float x, float y)
{
    float best = 1e6f;
    bool inside = false;
    for (int i = 0, j = o.count - 1; i < o.count; j = i++) {
        const Vec a = o.points[j], b = o.points[i], d = b - a;
        const float t = std::clamp(((x - a.x) * d.x + (y - a.y) * d.y) / (d.x * d.x + d.y * d.y), 0.0f, 1.0f);
        best = std::min(best, len(x - a.x - d.x * t, y - a.y - d.y * t));
        if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x)
            inside = !inside;
    }
    return inside ? -best : best;
}

struct Ink {
    float distance = 100.0f;
    int piece = -1;
};
Ink nearest_ink(float x, float y)
{
    Ink ink;
    for (const auto& o : Outlines) {
        const float d = outline_distance(o, x, y) - 0.6f;  // slightly rounded, like a spray can
        if (d < ink.distance)
            ink = {d, o.piece};
    }
    return ink;
}

enum Trick { Grab, Kickflip, Spin, Backflip, Handplant, TrickCount };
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
            const Ink found = skirt ? nearest_ink(gx, gy) : Ink{};
            const float ink = found.distance;
            const int piece = found.piece;

            if (skirt) {
                // Plywood front, framed by a pale edge along the curve.
                const float edge = gy - profile(gx);
                c = lerp(RGB{70, 48, 72}, RGB{38, 28, 54}, (gy - LipY) / 50.0f) * grain;
                if (px % 22 == 10)
                    c = c * 0.65f;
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
            if (graffiti_->get() && piece >= 0 && ink < 1.3f && gy > profile(gx) + 3.0f) {
                if (ink > 0.0f)
                    c = RGB{24, 14, 44};
                else {
                    c = {};
                    glowBand_[i] = static_cast<int8_t>(piece);
                    // Fades from light at the top to deep at the bottom, with a shine along the upper left edge.
                    const bool shine = ink < -0.8f && ink > -2.0f && nearest_ink(gx - 1.4f, gy - 1.4f).distance > -0.4f;
                    glowTint_[i] = shine ? 2.0f : std::clamp(1.05f - (gy - 80.0f) / 60.0f, 0.6f, 1.0f);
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
    paintedGraffiti_ = graffiti_->get();
}

void AudioSkateparkScene::draw_skater(const Pose& pose)
{
    Pen pen(buf_);
    pen.light = {0.75f, -0.66f};
    const float ca = std::cos(pose.angle), sa = std::sin(pose.angle);
    const float f = pose.facing;
    constexpr float Size = 1.15f;
    // Local frame: x towards the nose, y up from the deck.
    const auto at = [&](float x, float y) -> Vec {
        return {pose.pos.x + (x * f * ca + y * sa) * Size, pose.pos.y + (x * f * sa - y * ca) * Size};
    };
    const float side = f * ca >= 0.0f ? 1.0f : -1.0f;

    const float gap = pose.boardGap;
    const Vec footB = at(-3.8f, 2.0f + gap), footF = at(3.8f, 2.0f + gap);
    const float hipH = 12.0f - 5.0f * pose.crouch + gap;
    const Vec hip = at(-1.2f * pose.crouch, hipH);
    const Vec neck = at(1.0f + 2.8f * pose.crouch, hipH + 8.8f - 1.8f * pose.crouch);
    const Vec head = at(1.6f + 3.8f * pose.crouch, hipH + 13.2f - 2.2f * pose.crouch);
    const Vec kneeB = joint(hip, footB, 6.2f * Size, 6.2f * Size, side), kneeF = joint(hip, footF, 6.2f * Size, 6.2f * Size, -side);
    // Arms: balancing by default, one hand on the board in a grab, one on the coping in a handplant.
    Vec handB = at(-8.5f, hipH + 7.0f + 6.0f * pose.arms), handF = at(9.0f, hipH + 6.0f + 4.0f * pose.arms);
    handB = mix(handB, at(-1.5f, 1.4f), pose.grab);
    handB = mix(handB, pose.plant, pose.planted);
    const Vec elbowB = joint(neck, handB, 6.0f * Size, 6.0f * Size, side), elbowF = joint(neck, handF, 6.0f * Size, 6.0f * Size, -side);

    const RGB shirt{255, 212, 56}, jeans{120, 178, 250}, skin{246, 186, 146}, helmet{250, 246, 236};
    const RGB rim = RGB{90, 60, 30};
    // Pass 0 lays a dark outline so the skater stands out against the mural.
    for (int pass = 0; pass < 2; ++pass) {
        const float o = pass == 0 ? 1.4f : 0.25f;
        const RGB dark{18, 10, 36};
        const auto col = [&](const RGB& c) { return pass == 0 ? dark : c; };
        const RGB lit = pass == 0 ? RGB{} : rim;
        // Board: the underside shows while it flips.
        {
            const float roll = std::cos(pose.boardRoll);
            const RGB deck = roll >= 0.0f ? RGB{255, 128, 60} : RGB{255, 70, 150};
            const float thick = 0.8f + 1.3f * (1.0f - std::fabs(roll));
            pen.limb(at(-5.5f, 1.0f), at(5.5f, 1.0f), thick + o, thick + o, col(deck));
            pen.limb(at(5.5f, 1.0f), at(7.4f, 2.0f), 0.8f + o, 0.7f + o, col(deck));
            pen.limb(at(-5.5f, 1.0f), at(-7.4f, 2.0f), 0.8f + o, 0.7f + o, col(deck));
            const float wheelY = roll >= 0.0f ? -0.6f : 2.6f;
            pen.disc(at(-4.4f, wheelY), 1.1f + o, col({255, 244, 210}));
            pen.disc(at(4.4f, wheelY), 1.1f + o, col({255, 244, 210}));
        }
        pen.limb(neck, elbowF, 1.5f + o, 1.3f + o, col(shirt * 0.72f));
        pen.limb(elbowF, handF, 1.2f + o, 1.1f + o, col(skin * 0.85f));
        pen.limb(hip, kneeB, 2.3f + o, 1.9f + o, col(jeans * 0.75f), lit);
        pen.limb(kneeB, footB, 1.9f + o, 1.7f + o, col(jeans * 0.75f), lit);
        pen.limb(hip, kneeF, 2.3f + o, 1.9f + o, col(jeans), lit);
        pen.limb(kneeF, footF, 1.9f + o, 1.7f + o, col(jeans), lit);
        pen.limb(footB + (at(1.0f, 0.0f) - at(0.0f, 0.0f)) * -0.6f, footB + (at(1.0f, 0.0f) - at(0.0f, 0.0f)) * 1.5f, 1.1f + o, 1.0f + o,
                 col({255, 90, 70}));
        pen.limb(footF + (at(1.0f, 0.0f) - at(0.0f, 0.0f)) * -0.6f, footF + (at(1.0f, 0.0f) - at(0.0f, 0.0f)) * 1.5f, 1.1f + o, 1.0f + o,
                 col({255, 90, 70}));
        pen.limb(hip, neck, 2.5f + o, 3.0f + o, col(shirt), lit);
        pen.disc(head, 2.9f + o, col(skin));
        const Vec crown = at(1.3f + 3.8f * pose.crouch, hipH + 14.4f - 2.2f * pose.crouch);
        pen.disc(crown, 2.9f + o, col(helmet));
        if (pass == 1)
            pen.limb(at(3.0f + 3.8f * pose.crouch, hipH + 12.6f - 2.2f * pose.crouch),
                     at(4.0f + 3.8f * pose.crouch, hipH + 12.4f - 2.2f * pose.crouch), 0.9f, 0.7f, skin);
        pen.limb(neck, elbowB, 1.6f + o, 1.4f + o, col(shirt), lit);
        pen.limb(elbowB, handB, 1.3f + o, 1.2f + o, col(skin));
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

    // Ride clock in beats: two across the pipe, two in the air, so take-off,
    // the peak of the trick and the landing fall on beats. Fast songs ride in
    // half time.
    float bpm = tempo(audio, 60.0f, 200.0f, 100.0f);
    if (bpm > 140.0f)
        bpm *= 0.5f;
    const float clockDt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.12f);
    ride_ += clockDt * bpm / 60.0f * speed_->get();
    if (events_.beatHit && std::fabs(speed_->get() - 1.0f) < 0.05f)
        ride_ += (std::round(ride_) - ride_) * 0.25f;
    if (ride_ >= 8.0f)
        ride_ -= 8.0f;
    const bool toRight = ride_ < 4.0f;
    const float leg = toRight ? ride_ : ride_ - 4.0f;  // 0..4 within one crossing

    Pose pose;
    float shadowX = 0.0f, shadowY = 0.0f, shadow = 0.0f;
    if (leg < 2.0f) {
        airborne_ = false;
        const float u = leg * 0.5f;
        const float q = u - 0.3f * std::sin(Tau * u) / Tau;
        const Ride r = ride_line(toRight ? q : 1.0f - q);
        pose.pos = r.p;
        pose.angle = r.angle;
        pose.facing = toRight ? 1.0f : -1.0f;
        // Pumps through the transitions: low on the way in and out, tall across the flat.
        pose.crouch = 0.45f + 0.4f * std::cos(2.0f * Tau * u) + 0.12f * beat_.v;
        pose.arms = 0.35f + 0.25f * std::sin(Tau * u);
        shadowX = r.p.x;
        shadowY = r.p.y;
        shadow = 1.0f - std::min(1.0f, std::fabs(r.angle));
    }
    else {
        if (!airborne_) {
            // A new trick for every air; a drop always earns the backflip.
            airborne_ = true;
            ++airs_;
            trick_ = drop_.v > 0.35f ? Backflip : (airs_ * 7 / 3) % TrickCount;
            airHeight_ = trick_ == Handplant ? 9.0f : 27.0f + 11.0f * std::min(1.0f, spectrum_.level * 1.8f) + 4.0f * drop_.v;
        }
        const float v = (leg - 2.0f) * 0.5f;        // 0..1 through the air
        const float side = toRight ? 1.0f : -1.0f;  // which coping
        const Ride lip = ride_line(toRight ? 1.0f : 0.0f);
        const float hop = 4.0f * v * (1.0f - v);
        const float mid = smoothstep(0.0f, 0.38f, v) * smoothstep(1.0f, 0.62f, v);
        pose.pos = {lip.p.x - side * 5.0f * mid, lip.p.y - airHeight_ * hop};
        pose.angle = lip.angle * (1.0f - 0.72f * mid);
        // Turns round at the top to come down nose first.
        pose.facing = side * std::cos(Pi * smoothstep(0.35f, 0.65f, v));
        if (std::fabs(pose.facing) < 0.3f)
            pose.facing = pose.facing < 0.0f ? -0.3f : 0.3f;
        pose.crouch = 0.35f + 0.5f * mid;
        pose.arms = 0.4f + 0.6f * mid;
        const float turn = smoothstep(0.12f, 0.88f, v);
        switch (trick_) {
            case Grab:
                pose.grab = mid;
                pose.angle -= side * 0.5f * mid;  // tweaked out
                break;
            case Kickflip:
                pose.boardRoll = Tau * 2.0f * smoothstep(0.2f, 0.75f, v);
                pose.boardGap = 4.0f * mid;
                break;
            case Spin:
                pose.facing = side * std::cos(Pi * 3.0f * turn);
                if (std::fabs(pose.facing) < 0.3f)
                    pose.facing = pose.facing < 0.0f ? -0.3f : 0.3f;
                break;
            case Backflip: {
                // Rotate about the hips, not the board.
                const float spin = -side * Tau * turn;
                const float before = pose.angle;
                pose.angle += spin;
                pose.pos.x += 9.0f * (std::sin(before) - std::sin(pose.angle));
                pose.pos.y -= 9.0f * (std::cos(before) - std::cos(pose.angle));
                pose.grab = mid;
                break;
            }
            default: {
                // Handplant: upside down over the coping, held on one hand.
                const float up = mid;
                pose.angle = lip.angle * (1.0f - up) - side * (Pi - 0.35f) * up;
                pose.pos = {lip.p.x - side * 2.0f * up, lip.p.y - 25.0f * up};
                pose.plant = {lip.p.x + side * 0.5f, lip.p.y - 1.0f};
                pose.planted = smoothstep(0.35f, 0.9f, up);
                pose.crouch = 0.5f;
                pose.facing = side;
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
        paint[static_cast<size_t>(i)] = hsv(palette_.value + i * 67.0f, 0.78f, 1.0f) * (0.58f + 0.36f * v + 0.10f * beat_.v);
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
            buf_.px[i] = glowTint_[i] > 1.0f ? RGB{255, 250, 240} * 0.9f : paint[static_cast<size_t>(band)] * glowTint_[i];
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
