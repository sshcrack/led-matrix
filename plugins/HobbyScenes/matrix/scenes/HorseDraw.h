#pragma once
// A horse in side view and its gaits: smooth outlines for the body, neck and
// head, jointed legs, a mane and tail that follow the movement.
#include <array>
#include <span>

#include "Draw.h"

namespace Hobbies {
enum class Gait { Gallop, Walk, Graze, Stand };
constexpr float gallopStride = 42.0f;
constexpr float gallopFrequency = 1.15f;
constexpr float gallopStance = 0.30f;
constexpr float gallopOffsets[] = {0.0f, 0.30f, 0.10f, 0.42f};

// Foot coordinates relative to the unpitched shoulder/hip and ground.
// Contact is linear; the return arc reaches behind, folds, then reaches ahead.
inline Point gallop_hoof(bool front, float phase)
{
    phase -= std::floor(phase);
    const float start = front ? 6.3f : 7.5f;
    if (phase < gallopStance)
        return {start - gallopStride * phase, -0.65f};
    const float u = (phase - gallopStance) / (1 - gallopStance);
    constexpr float times[] = {0, 0.20f, 0.45f, 0.75f, 0.92f, 1};
    const Point fore[] = {{-6.3f, -0.65f}, {-7, -5}, {-1, -8.5f}, {10.5f, -5}, {8, -1.5f}, {6.3f, -0.65f}};
    const Point hind[] = {{-5.1f, -0.65f}, {-11, -4}, {-4, -8}, {6, -5.5f}, {8.5f, -2}, {7.5f, -0.65f}};
    const Point* keys = front ? fore : hind;
    int j = 0;
    while (j < 4 && u > times[j + 1]) ++j;
    auto tangent = [&](int n) -> Point {
        if (n == 0 || n == 5)
            return {-gallopStride * (1 - gallopStance), 0};
        const float span = times[n + 1] - times[n - 1];
        return {(keys[n + 1].x - keys[n - 1].x) / span, (keys[n + 1].y - keys[n - 1].y) / span};
    };
    const float span = times[j + 1] - times[j];
    const float v = (u - times[j]) / span, v2 = v * v, v3 = v2 * v;
    const Point a = keys[j], b = keys[j + 1], m = tangent(j), n = tangent(j + 1);
    auto hermite = [&](float av, float bv, float mv, float nv) {
        return (2 * v3 - 3 * v2 + 1) * av + (v3 - 2 * v2 + v) * span * mv + (-2 * v3 + 3 * v2) * bv + (v3 - v2) * span * nv;
    };
    return {hermite(a.x, b.x, m.x, n.x), std::min(-0.65f, hermite(a.y, b.y, m.y, n.y))};
}

constexpr float walkStride = 18.0f;
constexpr float walkFrequency = 0.55f;
constexpr float walkStance = 0.65f;
// Near hind -> near fore -> far hind -> far fore: four lateral footfalls.
constexpr float walkOffsets[] = {0.5f, 0.75f, 0.0f, 0.25f};
inline Point walk_hoof(float phase)
{
    phase -= std::floor(phase);
    const float reach = walkStride * walkStance * 0.5f;
    if (phase < walkStance)
        return {reach - walkStride * phase, -0.65f};
    const float u = (phase - walkStance) / (1 - walkStance);
    // Hermite endpoint velocities match stance: lift-off and landing retract
    // smoothly rather than stopping in mid-air before every contact.
    const float ease = u * u * (3 - 2 * u);
    const float tangent = -walkStride * (1 - walkStance);
    const float dx = -reach + 2 * reach * ease + tangent * (2 * u * u * u - 3 * u * u + u);
    return {dx, -0.65f - 1.8f * std::pow(std::sin(kPi * u), 2.0f)};
}

struct HorseCoat {
    Rgb body{0.45f, 0.26f, 0.14f}, mane{0.10f, 0.07f, 0.06f};
    Rgb legs = body;  // below the knee (black on a bay)
    Rgb hoof{0.14f, 0.11f, 0.10f};
    Rgb light{1.0f, 0.95f, 0.85f};  // colour of the light along the back
    float shine = 0.25f;            // how strong that light is
    float contrast = 1.0f;          // 0 for a flat silhouette
    bool blaze = false;             // a white stripe down the face
    // For Gait::Walk: 0..1 lowers the head to the grass, and `clock` (seconds)
    // keeps tail and jaw moving while the horse stands with a still phase.
    float graze = 0.0f, clock = 0.0f;
};

// Fills a smooth closed outline (Catmull-Rom through the points), shaded from
// a lit back to a dark belly.
inline void fill_outline(Canvas& cv, std::span<const Point> points, const HorseCoat& coat, float tone)
{
    constexpr int steps = 5, rows = 3;
    std::array<Point, 80> line;
    const int n = static_cast<int>(points.size()), count = n * steps;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (int i = 0; i < count; ++i) {
        const int j = i / steps;
        const float t = static_cast<float>(i % steps) / steps, t2 = t * t, t3 = t2 * t;
        const Point a = points[(j + n - 1) % n], b = points[j], c = points[(j + 1) % n], d = points[(j + 2) % n];
        auto spline = [&](float p, float q, float r, float u) {
            return 0.5f * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - u) * t2 + (3 * q - p - 3 * r + u) * t3);
        };
        line[i] = {spline(a.x, b.x, c.x, d.x), spline(a.y, b.y, c.y, d.y)};
        x0 = std::min(x0, line[i].x);
        x1 = std::max(x1, line[i].x);
        y0 = std::min(y0, line[i].y);
        y1 = std::max(y1, line[i].y);
    }
    const int left = std::max(0, static_cast<int>(x0)), right = std::min(cv.w - 1, static_cast<int>(x1));
    const int top = std::max(0, static_cast<int>(y0)), bottom = std::min(cv.h - 1, static_cast<int>(y1));
    if (left > right || top > bottom)
        return;
    const int width = right - left + 1;
    static thread_local std::vector<float> cover, crest;
    cover.assign(static_cast<size_t>(width * (bottom - top + 1)), 0.0f);
    crest.assign(static_cast<size_t>(width), -1.0f);
    for (int y = top; y <= bottom; ++y)
        for (int r = 0; r < rows; ++r) {
            const float sy = y + (r + 0.5f) / rows;
            std::array<float, 12> cross;
            int found = 0;
            for (int i = 0; i < count && found < 12; ++i) {
                const Point a = line[i], b = line[(i + 1) % count];
                if ((a.y <= sy) != (b.y <= sy))
                    cross[found++] = a.x + (sy - a.y) / (b.y - a.y) * (b.x - a.x);
            }
            for (int i = 1; i < found; ++i)
                for (int j = i; j > 0 && cross[j] < cross[j - 1]; --j) std::swap(cross[j], cross[j - 1]);
            for (int i = 0; i + 1 < found; i += 2)
                for (int x = std::max(left, static_cast<int>(cross[i])); x <= std::min(right, static_cast<int>(cross[i + 1])); ++x)
                    cover[static_cast<size_t>((y - top) * width + x - left)] +=
                        std::clamp(std::min(cross[i + 1], x + 1.0f) - std::max(cross[i], static_cast<float>(x)), 0.0f, 1.0f) / rows;
        }
    const float tall = std::max(1.0f, y1 - y0);
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x) {
            const float a = cover[static_cast<size_t>((y - top) * width + x - left)];
            if (a <= 0.02f)
                continue;
            float& first = crest[static_cast<size_t>(x - left)];
            if (first < 0.0f)
                first = static_cast<float>(y);
            const float down = std::min(1.0f, (y - first) / (0.75f * tall));
            Rgb c = scale(coat.body, tone * (1.0f + coat.contrast * (0.20f - 0.62f * down * down)));
            c = mix(c, coat.light, coat.shine * std::max(0.0f, 1.0f - (y - first) / 1.7f));
            cv.blend(x, y, c, a);
        }
}

// (x,y) is the ground beneath the body. The torso pitches as one assembly;
// stance hooves remain in world space, rather than rotating with the body.
inline void horse(Canvas& cv, float x, float y, float s, float flip, float phase, Gait gait, const HorseCoat& coat)
{
    phase -= std::floor(phase);
    const float tau = 2 * kPi;
    const bool gallop = gait == Gait::Gallop, walk = gait == Gait::Walk, graze = gait == Gait::Graze;
    const float bob = gallop ? -0.4f - 1.4f * std::cos(tau * (phase - 0.86f)) : walk ? 0.22f * std::cos(phase * tau * 2) : 0;
    const float bodyY = -16 + bob;
    const float pitch = gallop ? 0.085f * std::cos(tau * (phase - 0.42f)) : walk ? 0.018f * std::sin(phase * tau * 2) : 0;
    const float ca = std::cos(pitch), sa = std::sin(pitch);
    auto torso = [&](float dx, float dy) -> Point { return {dx * ca - dy * sa, bodyY + dx * sa + dy * ca}; };
    auto screen = [&](Point p) -> Point { return {x + p.x * s * flip, y + p.y * s}; };
    auto line = [&](Point a, float ar, Point b, float br, Rgb color) {
        a = screen(a);
        b = screen(b);
        cv.capsule(a.x, a.y, ar * s, b.x, b.y, br * s, color);
    };
    auto between = [](Point a, Point b, float t) -> Point { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; };

    auto leg = [&](int i) {
        const bool front = i % 2 == 1, near_side = i >= 2;
        const float tone = near_side ? 1.0f - 0.10f * coat.contrast : 1.0f - 0.42f * coat.contrast;
        const float anchorX = front ? 7.0f : -8.5f;
        const Point hip = torso(anchorX, front ? 1.5f : 0.0f);
        Point foot{anchorX, -0.65f};
        if (gallop) {
            foot = gallop_hoof(front, phase - gallopOffsets[i]);
            foot.x += anchorX;
        }
        else if (walk) {
            foot = walk_hoof(phase - walkOffsets[i]);
            foot.x += anchorX;
        }
        else {
            foot.x += front ? (near_side ? 2.6f : -0.6f) : (near_side ? -2.4f : 0.8f);
        }
        // Walking needs a visible elbow/stifle before the carpus/hock.
        // A two-link leg directly from the rump makes the thigh bend backward.
        const Point joint = gallop ? hip : torso(anchorX + (front ? -1.0f : 3.0f), front ? 5.0f : 5.0f);
        const float dx = foot.x - joint.x, dy = foot.y - joint.y;
        const float upper = gallop ? (front ? 8.0f : 8.5f) : 6.5f;
        const float lower = gallop ? (front ? 9.0f : 9.5f) : (front ? 6.3f : 7.0f);
        const float distance = std::max(0.001f, std::sqrt(dx * dx + dy * dy));
        const float d = std::min(distance, upper + lower - 0.001f);
        const float along = (upper * upper - lower * lower + d * d) / (2 * d);
        const float bend = std::sqrt(std::max(0.0f, upper * upper - along * along));
        const float dir = front ? 1.0f : -1.0f;
        const Point knee{joint.x + dx / distance * along + dir * dy / distance * bend,
                         joint.y + dy / distance * along - dir * dx / distance * bend};
        const Rgb thigh = scale(coat.body, tone * (1.0f - 0.10f * coat.contrast)),
                  shin = scale(coat.legs, tone * (1.0f - 0.14f * coat.contrast));
        if (gallop) {
            line(hip, front ? 3.0f : 4.3f, between(hip, knee, 0.6f), front ? 2.1f : 2.9f, thigh);
            line(between(hip, knee, 0.6f), front ? 2.1f : 2.9f, knee, front ? 1.3f : 1.5f, thigh);
        }
        else {
            line(hip, front ? 2.6f : 3.8f, joint, front ? 1.8f : 2.5f, thigh);
            line(joint, front ? 1.8f : 2.5f, knee, front ? 1.0f : 1.15f, thigh);
        }
        const Point fetlock = between(knee, foot, 0.84f);
        line(knee, front ? 1.15f : 1.3f, between(knee, foot, 0.40f), 0.75f, mix(thigh, shin, 0.35f));
        line(between(knee, foot, 0.40f), 0.75f, fetlock, 0.80f, shin);
        line(fetlock, 0.80f, foot, 0.85f, shin);
        line({foot.x - 0.5f, foot.y}, 0.75f, {foot.x + 0.9f, foot.y + 0.05f}, 0.75f, scale(coat.hoof, tone));
    };
    leg(0);
    leg(1);

    // Tail: carried high in the gallop, a lazy swish otherwise.
    const float swish =
        std::sin(phase * tau * (gallop ? 2 : 1) - 0.8f + coat.clock * 1.3f) * (gallop ? 1.0f : 0.5f + 0.5f * std::sin(coat.clock * 0.37f));
    for (int i = 0; i < 3; ++i) {
        const float spread = (i - 1) * (gallop ? 1.5f : 0.7f);
        const Point root = torso(-12.6f, -3.2f),
                    mid = gallop ? torso(-18.5f, -4.6f + spread * 0.7f + swish) : torso(-15.2f, 2.0f + spread * 0.4f);
        const Point end = gallop ? torso(-25.5f + 1.2f * i, -1.0f + spread * 1.6f + swish * 2.0f)
                                 : torso(-15.2f + swish * 1.4f + spread * 0.7f, 9.5f - i);
        line(root, 1.2f, mid, 1.5f, scale(coat.mane, 1.0f + 0.25f * (1 - i) * coat.contrast));
        line(mid, 1.5f, end, 0.45f, scale(coat.mane, 1.0f + 0.25f * (1 - i) * coat.contrast));
    }

    // Body from the withers along the back, round the rump and under the belly.
    static constexpr Point body[] = {{6.2f, -5.5f},  {1.0f, -4.2f},  {-4.5f, -4.7f}, {-9.0f, -5.2f}, {-12.6f, -3.2f},
                                     {-13.3f, 0.6f}, {-11.0f, 4.0f}, {-6.0f, 3.1f},  {0.0f, 4.7f},   {6.0f, 5.1f},
                                     {10.6f, 3.6f},  {12.6f, 0.0f},  {11.0f, -3.6f}};
    std::array<Point, std::size(body)> outline;
    const float deep = gallop ? 1.10f : 1.0f;  // the chest works
    for (size_t i = 0; i < outline.size(); ++i) outline[i] = screen(torso(body[i].x * (gallop ? 0.95f : 1.0f), body[i].y * deep));

    // Neck and head: reaching in the gallop, nodding in the walk, down in the
    // grass or raised and watching.
    const float nod = gallop ? 2.0f * std::cos(tau * (phase - 0.55f)) : walk ? 0.7f * std::cos(tau * (phase - 0.25f) * 2) : 0;
    const float nibble = 0.35f * std::sin(phase * tau * 3 + coat.clock * 4.0f);
    const float down = graze ? 1.0f : walk ? std::clamp(coat.graze, 0.0f, 1.0f) : 0.0f;
    const Point raised =
        gait == Gait::Stand ? torso(14.2f, -13.2f) : torso(gallop ? 17.0f + 0.5f * nod : 15.6f, (gallop ? -10.2f : -11.0f) + nod);
    const Point nose_up =
        gait == Gait::Stand ? torso(21.0f, -9.2f) : torso(gallop ? 23.9f + 0.5f * nod : 21.6f, (gallop ? -5.6f : -6.4f) + 1.2f * nod);
    // On its way to the grass the head swings forward on an arc.
    const float reach = 2.6f * std::sin(down * kPi);
    Point poll = between(raised, {17.0f, -6.6f + nibble}, down), muzzle = between(nose_up, {20.6f, -0.9f + nibble}, down);
    poll.x += reach;
    muzzle.x += reach;
    const Point withers = torso(4.6f, -5.2f), breast = torso(12.2f, 1.0f);
    const Point base = between(withers, breast, 0.5f);
    const float nl = std::max(0.1f, std::hypot(poll.x - base.x, poll.y - base.y));
    const Point nd{(poll.x - base.x) / nl, (poll.y - base.y) / nl}, up{nd.y, -nd.x};
    auto off = [](Point p, Point a, float u, Point b, float v) -> Point { return {p.x + a.x * u + b.x * v, p.y + a.y * u + b.y * v}; };
    const Point crest = off(poll, up, 1.7f, nd, 0.4f), throat = off(poll, up, -2.3f, nd, -1.4f);
    const Point crestMid = off(between(withers, crest, 0.55f), up, 1.1f, nd, 0),
                throatMid = off(between(breast, throat, 0.55f), up, 0.5f, nd, 0);
    const std::array<Point, 7> neck{
        screen(torso(2.0f, -4.2f)), screen(crestMid), screen(crest), screen(throat), screen(throatMid), screen(breast),
        screen(torso(7.0f, 2.0f))};
    fill_outline(cv, outline, coat, 1.0f);
    fill_outline(cv, neck, coat, 1.0f);
    // Mane: locks from the crest, streaming back in the gallop.
    for (int i = 0; i < 7; ++i) {
        const float t = i / 6.0f, wave = std::sin(phase * tau * 2 - 0.4f - t * 1.6f);
        const Point from = t < 0.45f ? off(between(crest, crestMid, t / 0.45f), up, 0.2f, nd, 0)
                                     : off(between(crestMid, withers, (t - 0.45f) / 0.55f), up, 0.2f, nd, 0);
        const Point to =
            gallop ? Point{from.x - 5.0f - wave, from.y - 0.4f + 1.4f * wave} : off(from, up, -2.8f - 0.4f * (i % 2), nd, -1.2f);
        line(from, 1.25f, to, 0.60f, scale(coat.mane, 1.0f + (i % 2 ? 0.14f : 0.0f) * coat.contrast));
    }
    const float hl = std::max(0.1f, std::hypot(muzzle.x - poll.x, muzzle.y - poll.y));
    const Point hd{(muzzle.x - poll.x) / hl, (muzzle.y - poll.y) / hl}, brow{hd.y, -hd.x};
    auto face = [&](float along, float high) { return screen(off(poll, hd, along * hl, brow, high)); };
    const std::array<Point, 8> head{face(-0.10f, 1.5f),  face(0.30f, 1.75f),  face(0.75f, 1.15f),  face(1.03f, 0.75f),
                                    face(1.06f, -0.75f), face(0.80f, -1.10f), face(0.38f, -2.15f), face(0.0f, -1.9f)};
    // Ears behind the brow, pricked or laid back.
    const Point ear = off(poll, hd, 0.2f, brow, 1.4f);
    for (float side : {0.8f, 0.0f})
        line({ear.x - side, ear.y}, 0.75f, off({ear.x - side, ear.y}, hd, gallop ? -2.2f : -0.7f, brow, gallop ? 1.0f : 2.3f), 0.25f,
             scale(coat.body, side > 0 ? 0.7f : 1.05f));
    fill_outline(cv, head, coat, 1.04f);
    if (coat.contrast > 0.3f) {
        const Point nose = off(poll, hd, hl * 0.98f, brow, -0.1f), eye = screen(off(poll, hd, hl * 0.27f, brow, 0.55f));
        line(nose, 0.9f, nose, 0.9f, scale(coat.body, 0.52f));
        cv.blend(static_cast<int>(eye.x), static_cast<int>(eye.y), {0.03f, 0.02f, 0.02f}, std::min(1.0f, s));
        if (coat.blaze)
            line(off(poll, hd, hl * 0.18f, brow, 1.35f), 0.35f, off(poll, hd, hl * 0.85f, brow, 0.75f), 0.40f, {0.94f, 0.92f, 0.88f});
    }
    line(off(poll, hd, -0.2f, brow, 1.6f), 0.7f, off(poll, hd, hl * 0.22f, brow, 1.2f), 0.35f, coat.mane);  // forelock
    leg(2);
    leg(3);
}

inline void horse(Canvas& cv, float x, float y, float s, float flip, float phase, Gait gait, Rgb col, Rgb mane)
{
    HorseCoat coat;
    coat.body = coat.legs = col;
    coat.mane = mane;
    horse(cv, x, y, s, flip, phase, gait, coat);
}
}  // namespace Hobbies
