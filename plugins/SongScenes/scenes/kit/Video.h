#pragma once

// Music-video toolkit for song scenes: a song scene is a pixel-art music video
// made of many shots, not one tableau (docs/SONG_SCENES.md). This header has
// the pieces every shot needs. Header-only so tests can use it.
//
//   Ease::*      easing curves for animation (0..1 -> 0..1)
//   Keyframes    a value animated over time by keys with easings
//   Camera       pan / zoom / rotate / shake between world and screen pixels
//   Shot, ShotList  the edit: shots tile the song, each enters by a transition
//   composite()  mixes the outgoing and incoming shot for a transition
//   Sprite, draw_sprite()  pixel-art sprites written as text rows
//   line(), fill_rect()  drawing primitives missing from AudioKit::Buffer

#include <shared/matrix/audio_kit.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace SongScenes {

using AudioKit::RGB;

// ---- easing -------------------------------------------------------------------

namespace Ease {
inline float clamp01(float x)
{
    return std::clamp(x, 0.0f, 1.0f);
}
inline float linear(float x)
{
    return clamp01(x);
}
inline float in_quad(float x)
{
    x = clamp01(x);
    return x * x;
}
inline float out_quad(float x)
{
    x = clamp01(x);
    return 1.0f - (1.0f - x) * (1.0f - x);
}
inline float in_out_quad(float x)
{
    x = clamp01(x);
    return x < 0.5f ? 2 * x * x : 1.0f - 2 * (1 - x) * (1 - x);
}
inline float in_cubic(float x)
{
    x = clamp01(x);
    return x * x * x;
}
inline float out_cubic(float x)
{
    x = 1.0f - clamp01(x);
    return 1.0f - x * x * x;
}
inline float in_out_cubic(float x)
{
    x = clamp01(x);
    return x < 0.5f ? 4 * x * x * x : 1.0f - 4 * (1 - x) * (1 - x) * (1 - x);
}
inline float smooth(float x)
{
    x = clamp01(x);
    return x * x * (3.0f - 2.0f * x);
}
/// Overshoots and settles: pops, arrivals.
inline float out_back(float x)
{
    x = clamp01(x);
    constexpr float c1 = 1.70158f, c3 = c1 + 1.0f;
    return 1.0f + c3 * (x - 1) * (x - 1) * (x - 1) + c1 * (x - 1) * (x - 1);
}
/// Springy settle: things snapping into place.
inline float out_elastic(float x)
{
    x = clamp01(x);
    if (x <= 0.0f || x >= 1.0f)
        return x;
    return std::pow(2.0f, -10.0f * x) * std::sin((x * 10.0f - 0.75f) * (AudioKit::Tau / 3.0f)) + 1.0f;
}
inline float out_bounce(float x)
{
    x = clamp01(x);
    constexpr float n = 7.5625f, d = 2.75f;
    if (x < 1 / d)
        return n * x * x;
    if (x < 2 / d) {
        x -= 1.5f / d;
        return n * x * x + 0.75f;
    }
    if (x < 2.5f / d) {
        x -= 2.25f / d;
        return n * x * x + 0.9375f;
    }
    x -= 2.625f / d;
    return n * x * x + 0.984375f;
}
}  // namespace Ease

using EaseFn = float (*)(float);

/// Progress 0..1 of a window [start, start + length) at time t, eased.
inline float window(float t, float start, float length, EaseFn ease = Ease::linear)
{
    return ease(length > 0.0f ? (t - start) / length : (t >= start ? 1.0f : 0.0f));
}

/// Value animated by keys: before the first key it holds the first value,
/// after the last the last; between keys it moves with the *later* key's ease.
class Keyframes {
public:
    struct Key {
        float t = 0.0f;
        float v = 0.0f;
        EaseFn ease = Ease::in_out_cubic;
    };
    Keyframes() = default;
    Keyframes(std::initializer_list<Key> keys) : keys_(keys)
    {
        std::sort(keys_.begin(), keys_.end(), [](const Key& a, const Key& b) { return a.t < b.t; });
    }
    [[nodiscard]] float at(float t) const
    {
        if (keys_.empty())
            return 0.0f;
        if (t <= keys_.front().t)
            return keys_.front().v;
        for (size_t i = 1; i < keys_.size(); ++i) {
            const auto& a = keys_[i - 1];
            const auto& b = keys_[i];
            if (t < b.t) {
                const float p = b.t > a.t ? (t - a.t) / (b.t - a.t) : 1.0f;
                return a.v + (b.v - a.v) * b.ease(p);
            }
        }
        return keys_.back().v;
    }

private:
    std::vector<Key> keys_;
};

// ---- camera -------------------------------------------------------------------

/// 2D camera over a world measured in pixels. (x, y) is the world point shown
/// at the screen centre; zoom 2 shows half as much world, twice as big.
struct Camera {
    float x = 64.0f, y = 64.0f;
    float zoom = 1.0f;
    float angle = 0.0f;  ///< radians, counter-clockwise
    float shake_x = 0.0f, shake_y = 0.0f;
    int screen_w = 128, screen_h = 128;

    /// Screen pixel (centre at sx + 0.5) -> world point.
    [[nodiscard]] std::pair<float, float> to_world(float sx, float sy) const
    {
        const float dx = (sx - screen_w * 0.5f - shake_x) / zoom;
        const float dy = (sy - screen_h * 0.5f - shake_y) / zoom;
        const float c = std::cos(-angle), s = std::sin(-angle);
        return {x + dx * c - dy * s, y + dx * s + dy * c};
    }
    /// World point -> screen position.
    [[nodiscard]] std::pair<float, float> to_screen(float wx, float wy) const
    {
        const float dx = wx - x, dy = wy - y;
        const float c = std::cos(angle), s = std::sin(angle);
        return {screen_w * 0.5f + (dx * c - dy * s) * zoom + shake_x, screen_h * 0.5f + (dx * s + dy * c) * zoom + shake_y};
    }
    /// Deterministic shake: amplitude in screen pixels, `t` drives it.
    void shake(float amplitude, float t)
    {
        shake_x = amplitude * (std::sin(t * 71.0f) * 0.6f + std::sin(t * 37.0f) * 0.4f);
        shake_y = amplitude * (std::sin(t * 53.0f + 1.3f) * 0.6f + std::sin(t * 29.0f) * 0.4f);
    }
};

// ---- the edit ----------------------------------------------------------------

enum class Transition {
    Cut,          ///< hard cut on the start time
    Crossfade,    ///< dissolve
    WipeLeft,     ///< new shot slides in from the right edge
    WipeDown,     ///< new shot revealed top to bottom
    Iris,         ///< circle opens from the centre
    ZoomIn,       ///< old shot zooms into the centre and fades as the new one appears
    Flash,        ///< white flash, then the new shot
    Glitch,       ///< blocky, row-shifted dissolve
    Pixelate,     ///< old shot coarsens into blocks, new one sharpens out of them
    Morph,        ///< both shots ripple like liquid while one melts into the other
    LumaKey,      ///< the new shot's brightest parts appear first, then the rest
    ZoomThrough,  ///< camera pushes into the outgoing shot's focus (an eye, a window), the new shot opens out of it
    Authored,     ///< the scene draws it itself in paint_transition() (match cuts)
};

struct Shot {
    float start = 0.0f;  ///< seconds; the shot runs until the next one starts
    std::string_view id;
    Transition in = Transition::Cut;
    float in_length = 0.0f;  ///< seconds the transition takes, starting at `start`
    /// ZoomThrough: the opening in the *outgoing* shot the camera flies into
    /// (screen pixels, as that shot paints it at its end), e.g. the pupil.
    float focus_x = 64.0f, focus_y = 64.0f, focus_r = 6.0f;
};

class ShotList {
public:
    ShotList() = default;
    ShotList(float duration, std::vector<Shot> shots) : duration_(duration), shots_(std::move(shots))
    {
        std::sort(shots_.begin(), shots_.end(), [](const Shot& a, const Shot& b) { return a.start < b.start; });
        if (shots_.empty() || shots_.front().start > 0.0f)
            shots_.insert(shots_.begin(), Shot{0.0f, "start"});
    }

    struct State {
        int index = 0;
        const Shot* shot = nullptr;
        const Shot* previous = nullptr;  ///< the outgoing shot while transition < 1
        float start = 0.0f, end = 0.0f;
        float local = 0.0f;            ///< seconds into this shot
        float progress = 0.0f;         ///< 0..1 through this shot
        float transition = 1.0f;       ///< 0..1 through the incoming transition; 1 when done
        float previous_local = 0.0f;   ///< seconds into the outgoing shot
        float previous_length = 0.0f;  ///< the outgoing shot's full length
    };

    [[nodiscard]] bool empty() const { return shots_.empty(); }
    [[nodiscard]] const std::vector<Shot>& shots() const { return shots_; }

    [[nodiscard]] State at(float t) const
    {
        State s;
        if (shots_.empty())
            return s;
        t = std::clamp(t, 0.0f, duration_);
        int i = 0;
        while (i + 1 < static_cast<int>(shots_.size()) && shots_[static_cast<size_t>(i + 1)].start <= t) ++i;
        s.index = i;
        s.shot = &shots_[static_cast<size_t>(i)];
        s.start = s.shot->start;
        s.end = i + 1 < static_cast<int>(shots_.size()) ? shots_[static_cast<size_t>(i + 1)].start : duration_;
        s.local = t - s.start;
        s.progress = s.end > s.start ? std::clamp(s.local / (s.end - s.start), 0.0f, 1.0f) : 1.0f;
        if (i > 0 && s.shot->in != Transition::Cut && s.shot->in_length > 0.0f && s.local < s.shot->in_length) {
            s.transition = s.local / s.shot->in_length;
            s.previous = &shots_[static_cast<size_t>(i - 1)];
            s.previous_local = t - s.previous->start;
            s.previous_length = s.start - s.previous->start;
        }
        return s;
    }

private:
    float duration_ = 0.0f;
    std::vector<Shot> shots_;
};

/// Mix the outgoing shot `from` and the incoming shot `to` into `out` for
/// transition progress p (0 = all `from`, 1 = all `to`). All three buffers
/// have the same size; `out` must be a third buffer (wipes and warps read
/// `from`/`to` at other pixels).
void zoom_through(AudioKit::Buffer& out, const AudioKit::Buffer& from, const AudioKit::Buffer& to, float fx, float fy, float fr, float p);

inline void composite(AudioKit::Buffer& out, const AudioKit::Buffer& from, const AudioKit::Buffer& to, Transition kind, float p,
                      float fx = 64.0f, float fy = 64.0f, float fr = 6.0f)
{
    if (kind == Transition::ZoomThrough) {
        zoom_through(out, from, to, fx, fy, fr, p);
        return;
    }
    p = Ease::clamp01(p);
    const int w = out.w, h = out.h;
    const auto px = [&](const AudioKit::Buffer& b, int x, int y) {
        return b.px[static_cast<size_t>(std::clamp(y, 0, h - 1) * w + std::clamp(x, 0, w - 1))];
    };
    std::vector<RGB>& o = out.px;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const RGB a = px(from, x, y);
            const RGB b = px(to, x, y);
            RGB c = b;
            switch (kind) {
                case Transition::Cut:
                    c = p < 1.0f ? a : b;
                    break;
                case Transition::Crossfade:
                    c = AudioKit::lerp(a, b, Ease::smooth(p));
                    break;
                case Transition::WipeLeft: {
                    const float edge = w * (1.0f - Ease::in_out_cubic(p));
                    c = x + 0.5f >= edge ? px(to, static_cast<int>(x - edge), y) : a;
                    break;
                }
                case Transition::WipeDown: {
                    const float edge = h * Ease::in_out_cubic(p);
                    c = AudioKit::lerp(a, b, Ease::clamp01(edge - y));
                    break;
                }
                case Transition::Iris: {
                    const float r = Ease::in_out_cubic(p) * std::sqrt(static_cast<float>(w * w + h * h)) * 0.5f;
                    const float d = AudioKit::len(x + 0.5f - w * 0.5f, y + 0.5f - h * 0.5f);
                    c = AudioKit::lerp(a, b, Ease::clamp01(r - d + 0.5f));
                    break;
                }
                case Transition::ZoomIn: {
                    const float z = 1.0f + 3.0f * Ease::in_cubic(p);
                    const int sx = static_cast<int>((x + 0.5f - w * 0.5f) / z + w * 0.5f);
                    const int sy = static_cast<int>((y + 0.5f - h * 0.5f) / z + h * 0.5f);
                    c = AudioKit::lerp(px(from, sx, sy), b, Ease::smooth((p - 0.35f) / 0.65f));
                    break;
                }
                case Transition::Flash: {
                    const RGB white{255, 255, 255};
                    c = p < 0.3f ? AudioKit::lerp(a, white, p / 0.3f) : AudioKit::lerp(white, b, Ease::out_quad((p - 0.3f) / 0.7f));
                    break;
                }
                case Transition::Glitch: {
                    const auto row = static_cast<uint32_t>(y / 3);
                    const float noise = AudioKit::hash(row * 7919u + static_cast<uint32_t>(p * 12.0f) * 104729u);
                    const int shift = static_cast<int>((noise - 0.5f) * 24.0f * std::sin(p * AudioKit::Pi));
                    const float cell = AudioKit::hash(static_cast<uint32_t>((y / 4) * 131 + (x / 4)) * 2654435761u);
                    c = cell < p ? px(to, x + shift, y) : px(from, x - shift, y);
                    break;
                }
                case Transition::Morph: {
                    // Warp both images along a smooth flow field that peaks mid-way,
                    // so shapes visibly flow from one shot into the other.
                    const float m = std::sin(p * AudioKit::Pi);
                    const float flow_x = std::sin(y * 0.11f + p * 5.0f) + std::sin((x + y) * 0.07f - p * 3.0f);
                    const float flow_y = std::cos(x * 0.09f - p * 4.0f) + std::sin((x - y) * 0.06f + p * 2.0f);
                    const float amp = 7.0f * m;
                    const RGB wa = px(from, static_cast<int>(x + flow_x * amp * p), static_cast<int>(y + flow_y * amp * p));
                    const RGB wb = px(to, static_cast<int>(x - flow_x * amp * (1 - p)), static_cast<int>(y - flow_y * amp * (1 - p)));
                    c = AudioKit::lerp(wa, wb, Ease::smooth(p));
                    break;
                }
                case Transition::LumaKey: {
                    const float luma = (b.r * 0.299f + b.g * 0.587f + b.b * 0.114f) / 255.0f;
                    c = AudioKit::lerp(a, b, Ease::clamp01((p * 1.3f - (1.0f - luma)) * 4.0f));
                    break;
                }
                case Transition::Authored:
                case Transition::ZoomThrough:
                    c = AudioKit::lerp(a, b, Ease::smooth(p));
                    break;
                case Transition::Pixelate: {
                    const float m = std::sin(p * AudioKit::Pi);
                    const int block = 1 + static_cast<int>(m * 15.0f);
                    const int bx = x / block * block + block / 2, by = y / block * block + block / 2;
                    c = p < 0.5f ? px(from, bx, by) : px(to, bx, by);
                    break;
                }
            }
            o[static_cast<size_t>(y * w + x)] = c;
        }
    }
}

/// The "fly into the eye" transition. The camera zooms into the circle
/// (fx, fy, fr) of `from` until it fills the screen; inside that circle the
/// incoming shot is visible from the start (shrunk to fit the opening) and
/// grows to full size, drifting to the screen centre. Usable on its own in an
/// authored paint_transition() too.
inline void zoom_through(AudioKit::Buffer& out, const AudioKit::Buffer& from, const AudioKit::Buffer& to, float fx, float fy, float fr,
                         float p)
{
    const int w = out.w, h = out.h;
    fr = std::max(1.0f, fr);
    const float e = Ease::in_out_cubic(p);
    // Zoom so the opening ends up larger than the farthest screen corner.
    const float reach = AudioKit::len(std::max(fx, w - fx), std::max(fy, h - fy)) + 2.0f;
    const float z = std::pow(reach * 1.6f / fr, e);
    const float cx = fx + (w * 0.5f - fx) * e, cy = fy + (h * 0.5f - fy) * e;
    // Incoming frame: scaled with the opening (its half-width = the opening's
    // radius on screen) until it reaches its real size.
    const float scale = std::min(1.0f, fr * z / (w * 0.5f));
    const auto sample = [&](const AudioKit::Buffer& b, float x, float y) {
        const int ix = std::clamp(static_cast<int>(std::floor(x)), 0, w - 1);
        const int iy = std::clamp(static_cast<int>(std::floor(y)), 0, h - 1);
        return b.px[static_cast<size_t>(iy * w + ix)];
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            const float sx = fx + dx / z, sy = fy + dy / z;  // point in the outgoing shot
            const float d = AudioKit::len(sx - fx, sy - fy);
            const float inside = Ease::clamp01((fr - d) * z * 0.6f + 0.5f);
            const RGB a = sample(from, sx, sy);
            // The incoming shot fills the opening; past p = 0.85 it also takes
            // over outside it, so the end is exactly the new shot.
            const RGB b = sample(to, w * 0.5f + dx / scale, h * 0.5f + dy / scale);
            const float take = std::max(inside, Ease::smooth((p - 0.85f) / 0.15f));
            out.px[static_cast<size_t>(y * w + x)] = AudioKit::lerp(a, b, take);
        }
}

// ---- pixel art ------------------------------------------------------------------

/// A pixel-art sprite written as text rows of equal length; each character is
/// a palette key, '.' or ' ' is transparent.
///
///   constexpr std::string_view kEye[] = {
///       "..wwww..",
///       ".wwppww.",
///       "..wwww..",
///   };
///   draw_sprite(buf, kEye, {{'w', white}, {'p', pupil}}, 60, 40, 3);
struct PaletteEntry {
    char key;
    RGB color;
};

/// Draw `rows` with its top-left corner at (x, y), each sprite pixel as a
/// scale x scale block. `alpha` fades the whole sprite; `flip` mirrors it.
inline void draw_sprite(AudioKit::Buffer& buf, std::span<const std::string_view> rows, std::initializer_list<PaletteEntry> palette, float x,
                        float y, int scale = 1, float alpha = 1.0f, bool flip = false)
{
    if (alpha <= 0.0f || scale <= 0)
        return;
    const int ox = static_cast<int>(std::floor(x)), oy = static_cast<int>(std::floor(y));
    for (size_t r = 0; r < rows.size(); ++r) {
        const auto row = rows[r];
        for (size_t col = 0; col < row.size(); ++col) {
            const char k = row[flip ? row.size() - 1 - col : col];
            if (k == '.' || k == ' ')
                continue;
            const PaletteEntry* entry = nullptr;
            for (const auto& e : palette)
                if (e.key == k) {
                    entry = &e;
                    break;
                }
            if (!entry)
                continue;
            for (int dy = 0; dy < scale; ++dy)
                for (int dx = 0; dx < scale; ++dx) {
                    const int px = ox + static_cast<int>(col) * scale + dx, py = oy + static_cast<int>(r) * scale + dy;
                    if (buf.inside(px, py))
                        buf.mix(px, py, entry->color, alpha);
                }
        }
    }
}

/// Anti-aliased line of the given width.
inline void line(AudioKit::Buffer& buf, float x0, float y0, float x1, float y1, const RGB& c, float width = 1.0f, bool additive = false)
{
    const float dx = x1 - x0, dy = y1 - y0;
    const float length2 = dx * dx + dy * dy;
    const float half = width * 0.5f;
    const int minx = static_cast<int>(std::floor(std::min(x0, x1) - half - 1));
    const int maxx = static_cast<int>(std::ceil(std::max(x0, x1) + half + 1));
    const int miny = static_cast<int>(std::floor(std::min(y0, y1) - half - 1));
    const int maxy = static_cast<int>(std::ceil(std::max(y0, y1) + half + 1));
    for (int y = std::max(0, miny); y <= std::min(buf.h - 1, maxy); ++y)
        for (int x = std::max(0, minx); x <= std::min(buf.w - 1, maxx); ++x) {
            const float px = x + 0.5f - x0, py = y + 0.5f - y0;
            const float u = length2 > 0.0f ? std::clamp((px * dx + py * dy) / length2, 0.0f, 1.0f) : 0.0f;
            const float d = AudioKit::len(px - u * dx, py - u * dy);
            const float a = std::clamp(half + 0.5f - d, 0.0f, 1.0f);
            if (a <= 0.0f)
                continue;
            if (additive)
                buf.add(x, y, c * a);
            else
                buf.mix(x, y, c, a);
        }
}

inline void fill_rect(AudioKit::Buffer& buf, int x, int y, int w, int h, const RGB& c, float alpha = 1.0f)
{
    for (int yy = std::max(0, y); yy < std::min(buf.h, y + h); ++yy)
        for (int xx = std::max(0, x); xx < std::min(buf.w, x + w); ++xx) buf.mix(xx, yy, c, alpha);
}

}  // namespace SongScenes
