#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include "shared/matrix/halo/layer.h"

/// The picture between "dark" and "showing a scene". One spark of light lives behind the display:
///
///  * **Boot**, the long one: two lights race up the edges from the bottom and meet at the top.
///    The spark falls into the middle and ignites the picture in a rainbow shockwave.
///  * **On**, quick: only the ignition.
///  * **Off**, quick: the picture is drawn into the spark, which flicks away over the top edge.
///
/// Works on one still picture and keeps no other state, so a frame depends only on its time.
/// `tint` is the display's white (night warmth); the picture is expected to carry it already.
class PowerAnimation {
public:
    enum class Kind { Boot, On, Off };

    PowerAnimation(Kind kind, int width, int height, std::vector<std::uint8_t> picture, Halo::Rgb tint = {255, 255, 255})
        : kind_(kind),
          width_(width),
          height_(height),
          unit_(static_cast<float>(std::min(width, height)) / 128),
          cx_(static_cast<float>(width - 1) / 2),
          cy_(static_cast<float>(height - 1) / 2),
          corner_(std::sqrt(cx_ * cx_ + cy_ * cy_)),
          picture_(std::move(picture)),
          tint_{static_cast<float>(tint.r) / 255, static_cast<float>(tint.g) / 255, static_cast<float>(tint.b) / 255}
    {
    }

    static constexpr float duration(Kind kind)
    {
        switch (kind) {
            case Kind::Boot:
                return kRace + kFall + kIgnite;
            case Kind::On:
                return kQuickIgnite;
            case Kind::Off:
                return kGather + kRise;
        }
        return 0;
    }

    /// Boot shows nothing of the picture before this time. The two lights have just met at the
    /// top, so it can also wait here for another picture.
    static constexpr float opening() { return kRace; }

    /// RGB frame `time` seconds in. From duration() on it is the picture itself (Boot, On) or black (Off).
    void render(float time, std::vector<std::uint8_t>& out) const
    {
        out.assign(picture_.size(), 0);
        if (time >= duration(kind_)) {
            if (kind_ != Kind::Off)
                out = picture_;
            return;
        }
        if (kind_ == Kind::Off) {
            if (time < kGather)
                gather(time / kGather, out);
            else
                spark(1 - (time - kGather) / kRise, true, out);
            return;
        }
        if (kind_ == Kind::On) {
            ignite(time / kQuickIgnite, out);
            return;
        }
        const float t = time - kRace;
        if (t < kDrain)
            race(time, out);
        if (t >= kFall)
            ignite((t - kFall) / kIgnite, out);
        else if (t >= 0)
            spark(t / kFall, false, out);
    }

    /// The light on the wall that is not in the picture.
    void paint_halo(float time, Halo::Layer& layer) const
    {
        constexpr float kTop = 0.125f;
        constexpr Halo::Rgb kMet{170, 110, 255}, kFlash{255, 225, 190};
        if (kind_ == Kind::Off) {
            layer.glow(kMet, 0.4f * smooth(time / kGather));
            return;
        }
        if (kind_ == Kind::On) {
            layer.glow(kFlash, 0.4f * (1 - smooth(time / kQuickIgnite)));
            return;
        }
        const float t = time - kRace;
        if (t < 0) {
            const float u = smooth(time / kRace);
            const float level = 0.6f * smooth(time / 0.25f);
            layer.light(loop_position(u, true), 0.1f, kLeft, level);
            layer.light(loop_position(u, false), 0.1f, kRight, level);
            return;
        }
        if (t < kFall) {
            const float u = t / kFall;
            layer.light(kTop, 0.3f - 0.18f * u, kMet, 0.6f * (1 - u * u));
            return;
        }
        layer.glow(kFlash, 0.5f * (1 - smooth((t - kFall) / kIgnite)));
    }

    /// Brightness of a halo that cannot follow the animation (fixed colour): 0..1.
    [[nodiscard]] float halo_gain(float time) const
    {
        const float u = smooth(time / duration(kind_));
        return kind_ == Kind::Off ? 1 - u : u;
    }

    /// Brightness of a halo that follows it. It only fades out with the spark.
    [[nodiscard]] float matched_halo_gain(float time) const { return kind_ == Kind::Off ? 1 - smooth((time - kGather) / kRise) : 1; }

private:
    using Color = std::array<float, 3>;

    // Seconds.
    static constexpr float kRace = 1.4f, kFall = 0.4f, kIgnite = 0.9f;
    static constexpr float kDrain = 0.25f;  // the race's trails follow the spark over the top
    static constexpr float kQuickIgnite = 0.5f, kGather = 0.3f, kRise = 0.2f;

    static constexpr Halo::Rgb kLeft{0, 170, 255}, kRight{255, 30, 150};

    static float smooth(float t)
    {
        t = std::clamp(t, 0.f, 1.f);
        return t * t * (3 - 2 * t);
    }

    static Color rainbow(float hue)
    {
        const auto channel = [hue](float offset) {
            const float h = hue + offset;
            return 255 * std::clamp(std::abs((h - std::floor(h)) * 6 - 3) - 1, 0.f, 1.f);
        };
        return {channel(0), channel(2.f / 3), channel(1.f / 3)};
    }

    /// Adds light of the animation itself, in the display's white.
    void add(std::vector<std::uint8_t>& out, int x, int y, const Color& light) const
    {
        const auto i = index(x, y);
        for (std::size_t c = 0; c < 3; ++c)
            out[i + c] = static_cast<std::uint8_t>(std::min(255.f, static_cast<float>(out[i + c]) + light[c] * tint_[c]));
    }

    [[nodiscard]] std::size_t index(int x, int y) const { return (static_cast<std::size_t>(y) * width_ + x) * 3; }

    /// Halo position of a racing light: from the middle of the bottom edge (0) to the middle of the top (1).
    [[nodiscard]] float loop_position(float way, bool left) const
    {
        const float w = static_cast<float>(width_), h = static_cast<float>(height_);
        const float at = way * (w + h);
        const float quarters = at < w / 2 ? at / w : at < w / 2 + h ? 0.5f + (at - w / 2) / h : 1.5f + (at - w / 2 - h) / w;
        return 0.625f + (left ? 0.25f : -0.25f) * quarters;
    }

    void race(float time, std::vector<std::uint8_t>& out) const
    {
        const float depth = std::max(3.f, 14 * unit_);  // how far the light reaches into the panel
        const float total = static_cast<float>(width_ + height_);
        const float head = smooth(time / kRace) * 1.02f;
        const float tail = smooth((time - 0.35f) / (kRace + kDrain - 0.35f)) * 1.02f;
        if (head <= tail)
            return;
        const float appear = smooth(time / 0.2f);
        const int band = static_cast<int>(std::ceil(depth));
        for (int y = 0; y < height_; ++y)
            for (int x = 0; x < width_; ++x) {
                const bool middle = y >= band && y < height_ - band;
                if (middle && x == band)
                    x = std::max(x, width_ - band);
                const int side = std::min(x, width_ - 1 - x), top = y, bottom = height_ - 1 - y;
                const int edge = std::min({side, top, bottom});
                if (edge >= band)
                    continue;
                // Way along the frame at the nearest edge.
                const float across = std::abs(static_cast<float>(x) - cx_);
                float way;
                if (edge == bottom)
                    way = across;
                else if (edge == side)
                    way = static_cast<float>(width_) / 2 + static_cast<float>(bottom);
                else
                    way = total - across;
                way /= total;
                const float along = way > head ? 0 : std::clamp((way - tail) / (head - tail), 0.f, 1.f);
                const float inward = 1 - static_cast<float>(edge) / depth;
                const float ahead = (way - head) * total;
                const float aura = std::clamp(1 - std::sqrt(ahead * ahead + static_cast<float>(edge * edge)) / depth, 0.f, 1.f);
                const float light = appear * std::min(1.f, along * inward * inward * inward + aura);
                if (light <= 0)
                    continue;
                const float white = aura * aura;
                const Halo::Rgb color = static_cast<float>(x) < cx_ ? kLeft : kRight;
                add(out, x, y,
                    {light * std::lerp(static_cast<float>(color.r), 255.f, white),
                     light * std::lerp(static_cast<float>(color.g), 255.f, white),
                     light * std::lerp(static_cast<float>(color.b), 255.f, white)});
            }
    }

    /// The spark between the top edge (0) and the middle (1), trailing behind its movement.
    void spark(float progress, bool rising, std::vector<std::uint8_t>& out) const
    {
        const float radius = std::max(1.2f, 3.5f * unit_);
        const float reach = radius * 2.5f;
        const float length = std::max(2.f, (4 + 26 * (rising ? 1 - progress : progress)) * unit_);
        // Out of sight at 0, with its trail when it leaves.
        const float outside = rising ? std::max(reach, 30 * unit_) : reach;
        const float head = std::lerp(-outside, cy_, progress * progress);
        const int x0 = std::max(0, static_cast<int>(cx_ - reach)), x1 = std::min(width_ - 1, static_cast<int>(cx_ + reach) + 1);
        for (int y = 0; y < height_; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float dx = static_cast<float>(x) - cx_, dy = static_cast<float>(y) - head;
                const float behind = rising ? dy : -dy;
                const float along = std::clamp(behind / length, 0.f, 1.f);
                const float off = std::sqrt(dx * dx + (behind < 0 ? dy * dy : 0));
                const float core = std::clamp(1 - off / (radius * (1 - 0.8f * along)), 0.f, 1.f) * (1 - along);
                const float aura = std::clamp(1 - std::sqrt(dx * dx + dy * dy) / reach, 0.f, 1.f);
                const float white = 255 * std::sqrt(core), violet = 110 * aura * aura;
                if (white + violet > 0)
                    add(out, x, y, {white + 0.7f * violet, 0.95f * white + 0.4f * violet, white + violet});
            }
    }

    /// Rainbow rim of a wave; `behind` is 0 at its front and 1 where it ends.
    static Color rim(float behind, float dx, float dy, float turn)
    {
        const float light = (1 - behind) * (1 - behind);
        const float white = std::clamp(1 - behind * 5, 0.f, 1.f);
        Color color = rainbow(std::atan2(dy, dx) / (2 * std::numbers::pi_v<float>)+turn);
        for (auto& c : color) c = light * std::lerp(c, 255.f, white);
        return color;
    }

    void ignite(float progress, std::vector<std::uint8_t>& out) const
    {
        const float band = corner_ * 0.22f;
        const float front = (1 - (1 - progress) * (1 - progress)) * (corner_ + band);
        const float flash = 160 * std::max(0.f, 1 - progress * 4);
        for (int y = 0; y < height_; ++y)
            for (int x = 0; x < width_; ++x) {
                const float dx = static_cast<float>(x) - cx_, dy = static_cast<float>(y) - cy_;
                const float behind = (front - std::sqrt(dx * dx + dy * dy)) / band;
                if (behind <= 0)
                    continue;
                const auto i = index(x, y);
                const float shown = std::min(behind, 1.f);
                for (std::size_t c = 0; c < 3; ++c) out[i + c] = static_cast<std::uint8_t>(static_cast<float>(picture_[i + c]) * shown);
                if (behind >= 1 && flash <= 0)
                    continue;
                Color light = behind < 1 ? rim(behind, dx, dy, progress * 0.4f) : Color{};
                for (auto& c : light) c += flash;
                add(out, x, y, light);
            }
    }

    void gather(float progress, std::vector<std::uint8_t>& out) const
    {
        // Slow start, then it falls in. Ends at the size of the spark.
        const float band = corner_ * 0.22f;
        const float pull = progress * progress;
        const float front = std::lerp(corner_ + band, std::max(1.2f, 3.5f * unit_), pull);
        const float zoom = std::pow(std::max(1.f, corner_ / front), 0.35f);
        const float rim_width = std::min(band, front);
        const float heat = 120 * pull * pull;
        for (int y = 0; y < height_; ++y)
            for (int x = 0; x < width_; ++x) {
                const float dx = static_cast<float>(x) - cx_, dy = static_cast<float>(y) - cy_;
                const float behind = (front - std::sqrt(dx * dx + dy * dy)) / rim_width;
                if (behind <= 0)
                    continue;
                const int sx = std::clamp(static_cast<int>(cx_ + dx * zoom + 0.5f), 0, width_ - 1);
                const int sy = std::clamp(static_cast<int>(cy_ + dy * zoom + 0.5f), 0, height_ - 1);
                const auto from = index(sx, sy), to = index(x, y);
                const float shown = std::min(behind, 1.f);
                for (std::size_t c = 0; c < 3; ++c) out[to + c] = static_cast<std::uint8_t>(static_cast<float>(picture_[from + c]) * shown);
                Color light = behind < 1 ? rim(behind, dx, dy, -progress * 0.4f) : Color{};
                for (auto& c : light) c += heat;
                add(out, x, y, light);
            }
    }

    Kind kind_;
    int width_, height_;
    float unit_, cx_, cy_, corner_;
    std::vector<std::uint8_t> picture_;
    Color tint_;
};
