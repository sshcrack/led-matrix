#include "AudioSpectrumScene.h"

#include <shared/matrix/painter/Painter.h>
#include <shared/matrix/plugin/main.h>
#include <shared/matrix/utils/color.h>

#include <algorithm>
#include <cmath>

#include "kit/FigureKit.h"
#include "kit/SceneryKit.h"

namespace Scenes {
using AudioKit::lerp;
using AudioKit::overlay;
using AudioKit::RGB;
namespace {
constexpr float Pi = 3.14159265358979323846f;
float tempoTrust(const AudioState::Snapshot& audio)
{
    const float confidence = std::clamp(audio.feature(AudioProtocol::Feature::BeatConfidence), 0.0f, 1.0f);
    const float stability = std::clamp(audio.feature(AudioProtocol::Feature::TempoStability), 0.0f, 1.0f);
    return std::clamp((confidence - 0.28f) / 0.52f, 0.0f, 1.0f) * stability;
}
float tempoRate(const AudioState::Snapshot& audio)
{
    const float bpm = audio.feature(AudioProtocol::Feature::Bpm);
    if (!(bpm >= 40.0f))  // NaN until the analyser locks on
        return 1.0f;
    const float target = std::clamp(bpm / 120.0f, 0.55f, 1.65f);
    const float trust = tempoTrust(audio);
    return 1.0f + (target - 1.0f) * trust;
}
float smoothResponse(float previous, float target, float attackSeconds, float releaseSeconds, float dt)
{
    const float time = target > previous ? attackSeconds : releaseSeconds;
    const float alpha = 1.0f - std::exp(-std::max(0.0f, dt) / std::max(0.001f, time));
    return previous + (target - previous) * alpha;
}
}  // namespace

void AudioSpectrumScene::register_properties()
{
    displayMode_->label("Display mode")
        .description("Choose bars, the rose window (circle), spiral, waveform or scrolling spectrogram.")
        .group("Layout");
    barWidth_->label("Bar width").description("Width of spectrum bars.").group("Bars").unit("px");
    gapWidth_->label("Bar gap").description("Space between adjacent spectrum bars.").group("Bars").unit("px");
    mirror_->label("Mirror bars").description("Layer a horizontally mirrored spectrum behind the primary bars.").group("Bars");
    mirrorLayerBrightness_->label("Mirror backdrop brightness")
        .description(
            "Brightness of the mirrored rear layer. Lower values keep overlapping bars readable with monochrome palettes such as "
            "white-on-white.")
        .group("Bars")
        .visible_if("mirror_display", true)
        .step(0.05);
    fallingDots_->label("Peak markers").description("Show falling or outward-moving peak markers.").group("Bars");
    dotFallSpeed_->label("Peak fall speed")
        .description("How quickly peak markers return after a transient.")
        .group("Bars")
        .visible_if("falling_dots", true)
        .step(0.05);
    circleRadius_->label("Radial radius").description("Base radius used by circle and spiral layouts.").group("Radial").step(0.05);
    rotate_->label("Rotate radial layouts").description("Continuously rotate circle and spiral visualizations.").group("Radial");
    rotationSpeed_->label("Rotation speed")
        .description("Speed of radial layout rotation.")
        .group("Radial")
        .visible_if("rotate_visualization", true)
        .step(0.05);
    rainbow_->label("Rainbow palette").description("Color bands by frequency instead of using one base color.").group("Color");
    musicalColor_->label("Musical color shifts")
        .description("Shift hue with spectral centroid, stereo balance and song sections.")
        .group("Color")
        .visible_if("rainbow_colors", true);
    baseColor_->label("Base color")
        .description("Low-frequency/base color when rainbow mode is disabled.")
        .group("Color")
        .visible_if("rainbow_colors", false);
    accentColor_->label("Accent color")
        .description("High-frequency and transient accent color; keeps layered bars readable even with a white base.")
        .group("Color")
        .visible_if("rainbow_colors", false);
    percussionColor_->label("Percussion color accents")
        .description("Let kick, snare and hi-hat subtly shift color emphasis instead of only changing brightness.")
        .group("Color");
    sensitivity_->label("Sensitivity").description("Input gain applied before drawing the spectrum.").group("Response").step(0.05);
    smoothing_->label("Attack smoothing").description("Higher values soften fast upward changes.").group("Response").step(0.02);
    releaseSpeed_->label("Release speed").description("How quickly bars fall after energy disappears.").group("Response").step(0.1);
    beatPulseEnabled_->label("Beat pulse").description("Briefly brighten the visualization on detected beats.").group("Response");
    showWaveform_->label("Waveform overlay").description("Draw the compact waveform over spectrum modes.").group("Overlay");
    waveformStyle_->label("Waveform style").description("Trace, mirrored scope, or filled waveform rendering.").group("Waveform");
    waveformGain_->label("Waveform gain")
        .description("Vertical gain for the waveform without changing spectrum sensitivity.")
        .group("Waveform")
        .step(0.05);
    waveformStabilization_->label("Stabilize waveform")
        .description("Phase-align consecutive audio blocks so the scope morphs smoothly instead of jumping at capture-block boundaries.")
        .group("Waveform");
    waveformSmoothing_->label("Waveform motion smoothing")
        .description("Temporal smoothing applied after phase stabilization. Higher values make the waveform flow more slowly.")
        .group("Waveform")
        .step(0.02);
    waveformThickness_->label("Waveform thickness")
        .description("Trace thickness in pixels. Higher values are brighter but cost slightly more fill work.")
        .group("Waveform");
    stereoMotion_->label("Stereo motion")
        .description("Let stereo balance move radial centers and width open the geometry.")
        .group("Response");

    add_property(barWidth_);
    add_property(gapWidth_);
    add_property(mirror_);
    add_property(mirrorLayerBrightness_);
    add_property(rainbow_);
    add_property(musicalColor_);
    add_property(baseColor_);
    add_property(accentColor_);
    add_property(percussionColor_);
    add_property(fallingDots_);
    add_property(dotFallSpeed_);
    add_property(displayMode_);
    add_property(circleRadius_);
    add_property(rotate_);
    add_property(rotationSpeed_);
    add_property(sensitivity_);
    add_property(smoothing_);
    add_property(releaseSpeed_);
    add_property(beatPulseEnabled_);
    add_property(showWaveform_);
    add_property(waveformStyle_);
    add_property(waveformGain_);
    add_property(waveformStabilization_);
    add_property(waveformSmoothing_);
    add_property(waveformThickness_);
    add_property(stereoMotion_);
    backdrop_->label("Painted backdrop")
        .description("Show the spectrum over a painted night lake. Off: plain black behind the bars.")
        .group("Layout");
    add_property(useSpotifyArtwork_);
    add_property(backdrop_);
}

void AudioSpectrumScene::updateSpectrum(const AudioState::Snapshot& audio, float dt)
{
    if (smoothed_.size() != audio.spectrum.size()) {
        smoothed_.assign(audio.spectrum.size(), 0.0f);
        peaks_.assign(audio.spectrum.size(), 0.0f);
        history_.clear();
    }
    const float attack = 1.0f - std::pow(std::clamp(smoothing_->get(), 0.0f, 0.99f), dt * 60.0f);
    for (size_t i = 0; i < audio.spectrum.size(); ++i) {
        const float target = std::clamp(audio.spectrum[i] * sensitivity_->get(), 0.0f, 1.0f);
        if (target > smoothed_[i])
            smoothed_[i] += (target - smoothed_[i]) * attack;
        else
            smoothed_[i] = std::max(target, smoothed_[i] - releaseSpeed_->get() * dt * 0.16f);
        peaks_[i] = target > peaks_[i] ? target : std::max(0.0f, peaks_[i] - dotFallSpeed_->get() * dt);
    }
    if (displayMode_->get().get() != DisplayMode::SPECTROGRAM) {
        history_.clear();
        return;
    }
    history_.push_front(smoothed_);
    while (history_.size() > static_cast<size_t>(std::max(matrix_width, matrix_height))) history_.pop_back();
}

void AudioSpectrumScene::updateWaveform(const AudioState::Snapshot& audio, float dt)
{
    if (audio.waveform.empty() || matrix_width <= 0) {
        waveformSmoothed_.clear();
        waveformTarget_.clear();
        waveformScratch_.clear();
        return;
    }

    const size_t width = static_cast<size_t>(matrix_width);
    waveformTarget_.resize(width);
    waveformScratch_.resize(width);

    // Resample continuously instead of selecting the strongest signed sample in
    // each display column. Peak-picking makes tiny capture-boundary shifts look
    // like completely different scope shapes.
    const size_t sourceCount = audio.waveform.size();
    for (size_t x = 0; x < width; ++x) {
        const float sourcePosition = width <= 1 || sourceCount <= 1
                                         ? 0.0f
                                         : static_cast<float>(x) * static_cast<float>(sourceCount - 1) / static_cast<float>(width - 1);
        const size_t lo = std::min(sourceCount - 1, static_cast<size_t>(sourcePosition));
        const size_t hi = std::min(sourceCount - 1, lo + 1);
        const float fraction = sourcePosition - static_cast<float>(lo);
        waveformScratch_[x] = std::clamp(audio.waveform[lo] + (audio.waveform[hi] - audio.waveform[lo]) * fraction, -1.0f, 1.0f);
    }

    // A small spatial low-pass removes one-pixel saw teeth while retaining the
    // musical shape. It is applied to the target only, so it cannot accumulate
    // and flatten a stationary waveform over time.
    for (size_t x = 0; x < width; ++x) {
        const float left = waveformScratch_[x == 0 ? x : x - 1];
        const float center = waveformScratch_[x];
        const float right = waveformScratch_[x + 1 < width ? x + 1 : x];
        waveformTarget_[x] = left * 0.15f + center * 0.70f + right * 0.15f;
    }

    if (waveformSmoothed_.size() != width) {
        waveformSmoothed_ = waveformTarget_;
        return;
    }

    if (waveformStabilization_->get() && width > 3) {
        float previousEnergy = 0.0f;
        float targetEnergy = 0.0f;
        for (size_t x = 0; x < width; ++x) {
            previousEnergy += waveformSmoothed_[x] * waveformSmoothed_[x];
            targetEnergy += waveformTarget_[x] * waveformTarget_[x];
        }

        if (previousEnergy > 0.0001f && targetEnergy > 0.0001f) {
            size_t bestShift = 0;
            float bestCorrelation = -2.0f;
            const float denominator = std::sqrt(previousEnergy * targetEnergy);
            for (size_t shift = 0; shift < width; ++shift) {
                float dot = 0.0f;
                for (size_t x = 0; x < width; ++x) dot += waveformSmoothed_[x] * waveformTarget_[(x + shift) % width];
                const float correlation = dot / denominator;
                if (correlation > bestCorrelation) {
                    bestCorrelation = correlation;
                    bestShift = shift;
                }
            }

            // Only phase-lock when there is real similarity. Percussive/noisy
            // blocks should morph naturally instead of being forced into an
            // arbitrary cyclic alignment.
            if (bestCorrelation > 0.18f && bestShift != 0) {
                waveformScratch_ = waveformTarget_;
                for (size_t x = 0; x < width; ++x) waveformTarget_[x] = waveformScratch_[(x + bestShift) % width];
            }
        }
    }

    const float retention = std::clamp(waveformSmoothing_->get(), 0.0f, 0.995f);
    const float blend = 1.0f - std::pow(retention, std::max(0.0f, dt) * 60.0f);
    for (size_t x = 0; x < width; ++x) waveformSmoothed_[x] += (waveformTarget_[x] - waveformSmoothed_[x]) * blend;
}

void AudioSpectrumScene::colorFor(float position, float intensity, const AudioState::Snapshot& audio, uint8_t& r, uint8_t& g,
                                  uint8_t& b) const
{
    const float kick = std::clamp(audio.feature(AudioProtocol::Feature::Kick), 0.0f, 1.0f);
    const float snare = std::clamp(audio.feature(AudioProtocol::Feature::Snare), 0.0f, 1.0f);
    const float hihat = std::clamp(audio.feature(AudioProtocol::Feature::Hihat), 0.0f, 1.0f);
    const float transientLift =
        percussionColor_->get() ? kick * (1.0f - position) * 0.10f + snare * 0.07f + hihat * position * 0.12f : 0.0f;
    intensity = std::clamp(intensity * (1.0f + beatPulse_ * 0.10f) + transientLift, 0.0f, 1.0f);

    if (artworkSnapshot_.valid) {
        const auto c = MediaArtworkState::sample(artworkSnapshot_, position + audio.section_counter * 0.07f);
        r = static_cast<uint8_t>(c.r * intensity);
        g = static_cast<uint8_t>(c.g * intensity);
        b = static_cast<uint8_t>(c.b * intensity);
        return;
    }

    if (!rainbow_->get()) {
        const auto base = baseColor_->get();
        const auto accent = accentColor_->get();
        // The frequency blend deliberately remains visible when the base is
        // white. This gives foreground/high-frequency detail a distinct tint
        // instead of flattening all layered modes into indistinguishable white.
        float mix = std::clamp(0.10f + position * 0.72f, 0.0f, 1.0f);
        if (percussionColor_->get())
            mix = std::clamp(mix + snare * 0.10f + hihat * 0.12f, 0.0f, 1.0f);
        r = static_cast<uint8_t>((base.r * (1.0f - mix) + accent.r * mix) * intensity);
        g = static_cast<uint8_t>((base.g * (1.0f - mix) + accent.g * mix) * intensity);
        b = static_cast<uint8_t>((base.b * (1.0f - mix) + accent.b * mix) * intensity);
        return;
    }

    float hue = position * 285.0f;
    if (musicalColor_->get()) {
        hue += hueShift_;
        if (percussionColor_->get())
            hue += kick * -8.0f + snare * 10.0f + hihat * 14.0f;
    }
    const float saturation = std::clamp(0.78f + hihat * 0.14f - kick * 0.05f, 0.55f, 0.96f);
    color::hsv_to_rgb(hue, saturation, intensity, r, g, b);
}

// The still picture behind the bars: a moonlit lake between mountains, seen
// from a jetty. Painted at 128x128 and sampled to the panel.
void AudioSpectrumScene::paintBackdrop(Backdrop kind)
{
    using namespace Painting;
    using Painting::Rgb;
    painted_ = kind;
    back_.resize(matrix_width, matrix_height);
    front_.resize(matrix_width, matrix_height);
    std::fill(front_.px.begin(), front_.px.end(), RGB{-1, 0, 0});
    if (kind == Backdrop::None)
        return;
    const bool lake = kind == Backdrop::Lake;
    constexpr int Water = 102;
    const float reach = lake ? 102.0f : 128.0f;
    Canvas art, front;
    art.resize(128, 128);
    front.resize(128, 128);
    std::fill(front.px.begin(), front.px.end(), -1.0f);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float t = std::min(1.0f, y / reach);
            Rgb c = t < 0.6f ? mix({0.030f, 0.040f, 0.125f}, {0.085f, 0.080f, 0.220f}, t / 0.6f)
                             : mix({0.085f, 0.080f, 0.220f}, {0.230f, 0.150f, 0.290f}, (t - 0.6f) / 0.4f);
            const float n = SceneryKit::fbm(x * 0.024f, y * 0.075f, 511, 5), low = SceneryKit::fbm(x * 0.024f, (y + 2.4f) * 0.075f, 511, 5);
            const float moon = std::exp(-std::hypot(x - 103.0f, (y - 20.0f) * 1.2f) / 30.0f);
            const float light = std::clamp(0.25f + (n - low) * 5.0f + 0.8f * moon, 0.0f, 1.0f);
            const float step = std::floor(light * 4.0f + SceneryKit::bayer(x, y) * 0.7f) / 4.0f;
            c = mix(c, mix({0.070f, 0.075f, 0.180f}, {0.340f, 0.330f, 0.480f}, step), Painting::smoothstep(0.47f, 0.60f, n) * 0.85f);
            const float halo = 0.20f * std::exp(-std::hypot(x - 103.0f, y - 20.0f) / 11.0f);
            art.set(x, y, {c.r + halo * 0.9f, c.g + halo * 0.9f, c.b + halo});
            if (grain(x, y, 512) > 0.988f && n < 0.50f && t < 0.75f)
                art.set(x, y, scale({0.62f, 0.62f, 0.78f}, 0.5f + 0.5f * grain(x, y, 513)));
        }
    for (int y = 12; y < 29; ++y)
        for (int x = 95; x < 112; ++x) {
            const float d = std::hypot(x + 0.5f - 103.0f, y + 0.5f - 20.0f);
            if (d < 7.0f)
                art.blend(x, y, scale({0.94f, 0.90f, 0.78f}, soft_noise(x * 0.42f, y * 0.42f, 514) > 0.60f ? 0.84f : 1.0f),
                          std::clamp(7.0f - d, 0.0f, 1.0f));
        }
    if (lake) {
        // Mountains with moonlit faces, then the wooded far shore.
        for (int layer = 0; layer < 2; ++layer)
            for (int x = 0; x < 128; ++x) {
                const float seed = 520.0f + layer * 7.0f;
                auto crest = [&](float q) {
                    return Water - (layer ? 10.0f : 20.0f) * (0.5f + soft_noise(q * (layer ? 0.045f : 0.032f), seed)) -
                           3.0f * soft_noise(q * 0.17f, seed + 1) - 1.4f * soft_noise(q * 0.5f, seed + 2);
                };
                const float top = crest(static_cast<float>(x)), slope = crest(x + 1.5f) - crest(x - 1.5f);
                for (int y = static_cast<int>(top); y < Water; ++y) {
                    const float gully = soft_noise((x + (y - top) * 0.7f) * 0.22f, y * 0.09f, 530u + static_cast<uint32_t>(layer));
                    const float side = 0.55f - 0.16f * slope + 1.1f * (gully - 0.5f) + 0.35f * (SceneryKit::bayer(x, y) - 0.5f);
                    const float light = std::clamp(std::floor(side * 4.0f) / 3.0f, 0.0f, 1.0f);
                    const Rgb rock = layer ? Rgb{0.090f, 0.085f, 0.190f} : Rgb{0.135f, 0.120f, 0.255f};
                    art.set(x, y, scale(rock, (0.78f + 0.62f * light) * (y - top < 1.0f ? 1.25f : 1.0f)));
                }
            }
        for (int i = 0; i < 44; ++i) {
            const float h = 4.0f + 6.0f * hash01(i * 7u + 3u), x = i * 3.0f + 2.0f * hash01(i * 5u + 1u);
            conifer_shape(x, Water, h, 540u + i, 1.0f,
                          [&](int px, int py, float f, float) { art.set(px, py, scale({0.045f, 0.065f, 0.115f}, f)); });
        }
        for (int x = 0; x < 128; ++x) art.set(x, Water - 1, {0.040f, 0.055f, 0.105f});
        for (const auto& [x, y] : {std::pair{21, 100}, {23, 100}, {58, 99}, {87, 100}, {113, 99}, {115, 99}})
            art.set(x, y, {0.95f, 0.66f, 0.34f});
        // The jetty on our side, two friends sitting at its end, reeds.
        for (int x = 80; x < 128; ++x) {
            front.set(x, 119, scale({0.36f, 0.27f, 0.36f}, x % 5 == 4 ? 0.55f : 1.0f));
            front.set(x, 120, scale({0.15f, 0.11f, 0.19f}, x % 5 == 4 ? 0.6f : 1.0f));
            front.set(x, 121, {0.055f, 0.045f, 0.10f});
            if ((x - 82) % 13 < 2)
                for (int y = 122; y < 128; ++y) front.set(x, y, {0.075f, 0.060f, 0.12f});
        }
        auto friend_at = [&](float x, Rgb coat, Rgb hair, float lean) {
            front.capsule(x, 116.5f, 3.0f, x + lean * 0.5f, 111.5f, 2.6f, coat);
            front.capsule(x - 2.6f, 112.0f, 0.9f, x - 3.6f, 117.5f, 0.8f, scale(coat, 0.8f));
            front.capsule(x + 2.6f, 112.0f, 0.9f, x + 3.6f, 117.5f, 0.8f, scale(coat, 0.8f));
            front.capsule(x + lean, 106.6f, 2.1f, x + lean, 107.2f, 2.0f, hair);
        };
        friend_at(95.0f, {0.38f, 0.15f, 0.22f}, {0.16f, 0.10f, 0.14f}, 0.6f);
        friend_at(103.5f, {0.13f, 0.25f, 0.33f}, {0.42f, 0.27f, 0.18f}, -0.6f);
        // The spectrum shines on whatever faces it.
        for (int y = 127; y > 90; --y)
            for (int x = 86; x < 112; ++x) {
                float* c = front.at(x, y);
                if (c[0] < 0.0f || y >= 119 || front.at(x, y - 1)[0] >= 0.0f)
                    continue;
                for (int k = 0; k < 3; ++k) c[k] = std::min(1.0f, c[k] * 1.7f + 0.22f);
            }
        for (int i = 0; i < 17; ++i) {
            const float x0 = i * 1.7f - 1.0f, tall = 9.0f + 15.0f * hash01(i * 3u + 9u) * (1.0f - i / 26.0f),
                        bend = 3.0f * (hash01(i * 11u) - 0.35f);
            for (int k = 0; k < static_cast<int>(tall); ++k) {
                const float t = k / tall;
                front.set(static_cast<int>(x0 + bend * t * t), 127 - k, mix({0.040f, 0.070f, 0.090f}, {0.120f, 0.185f, 0.170f}, t));
            }
            if (i % 4 == 1)
                for (int k = 0; k < 5; ++k) front.set(static_cast<int>(x0 + bend), 127 - static_cast<int>(tall) - k, {0.30f, 0.18f, 0.13f});
        }
    }
    for (int y = 0; y < matrix_height; ++y)
        for (int x = 0; x < matrix_width; ++x) {
            const int ax = x * 128 / matrix_width, ay = y * 128 / matrix_height;
            const float* c = art.at(ax, ay);
            const float* f = front.at(ax, ay);
            back_.at(x, y) = RGB{c[0], c[1], c[2]} * (lake ? 275.0f : 210.0f);
            if (std::min({f[0], f[1], f[2]}) >= 0.0f)
                front_.at(x, y) = RGB{f[0], f[1], f[2]} * 255.0f;
        }
}

// A column of light: rounded by a bright and a dark side, ribbed like glass,
// hottest at the tip, with a glow that fades out ahead of it.
void AudioSpectrumScene::drawColumn(int x, int width, int from, int length, int direction, const RGB& color, float brightness)
{
    const float inv = 1.0f / static_cast<float>(std::max(1, length));
    for (int w = 0; w < width; ++w) {
        const int px = x + w;
        if (px < 0 || px >= frame_.w)
            continue;
        const float side = width < 2 ? 1.0f : w == 0 ? 1.08f : w == width - 1 ? 0.84f : 1.0f;
        for (int row = 0; row < length; ++row) {
            const int y = from + row * direction;
            if (y < 0 || y >= frame_.h)
                break;
            const int left = length - 1 - row;  // rows to the tip
            const float v = static_cast<float>(row + 1) * inv;
            const float power = (0.56f + 0.44f * v) * side * (row % 6 == 5 && left > 2 ? 0.88f : 1.0f) * brightness;
            RGB c = color * power;
            if (left < 3)
                c = lerp(c, RGB{255, 250, 240} * brightness, left == 0 ? 0.60f : 0.22f);
            frame_.at(px, y) = backdrop_->get() ? lerp(frame_.at(px, y), c, 0.93f) : c;
        }
        if (!backdrop_->get() || length < 1)
            continue;
        float glow = 0.30f * brightness;
        // It lights dark air only, so a mirrored bar behind the tip stays distinct.
        for (int k = 0; k < 9; ++k, glow *= 0.72f) {
            const int y = from + (length + k) * direction;
            if (y < 0 || y >= frame_.h)
                break;
            const RGB behind = frame_.at(px, y);
            const float dark = std::max(0.0f, 1.0f - (behind.r + behind.g + behind.b) / 380.0f);
            frame_.add(px, y, color * (glow * dark));
        }
    }
}

// The picture above the shore again: stretched, broken by ripples, darker.
void AudioSpectrumScene::drawLake()
{
    const int rows = frame_.h - waterline_;
    if (rows <= 0)
        return;
    const float stretch = 0.66f * static_cast<float>(waterline_) / static_cast<float>(rows);
    for (int y = waterline_; y < frame_.h; ++y) {
        const float nearness = static_cast<float>(y - waterline_) / static_cast<float>(rows);
        const int from = std::max(0, waterline_ - 1 - static_cast<int>((y - waterline_) * stretch));
        const float wave = std::sin(y * 1.7f - time_ * 2.1f) * (0.4f + 1.5f * nearness) + std::sin(y * 0.6f + time_ * 1.3f) * nearness +
                           1.2f * nearness * radialKick_ * std::sin(y * 2.6f + time_ * 7.0f);
        const int shift = static_cast<int>(std::lround(wave));
        const float dim = (0.66f - 0.34f * nearness) * (0.92f + 0.08f * std::sin(y * 2.3f + time_ * 1.9f));
        for (int x = 0; x < frame_.w; ++x) {
            // Averaged sideways, so the bars melt into streaks of light.
            const int at = std::clamp(x + shift, 1, std::max(1, frame_.w - 2));
            const RGB seen = frame_.at(at - 1, from) + frame_.at(at, from) + frame_.at(std::min(at + 1, frame_.w - 1), from);
            frame_.at(x, y) = seen * (dim * 0.40f) + RGB{9, 14, 32};
        }
    }
    // Short glints drift through the moonlight.
    for (uint32_t i = 0; i < 34; ++i) {
        const float t = time_ * (0.3f + 0.35f * AudioKit::hash(i * 3u)) + 9.0f * AudioKit::hash(i * 5u), age = t - std::floor(t);
        const auto turn = static_cast<uint32_t>(t);
        const float nearness = AudioKit::hash(i * 17u + turn * 31u);
        const float x = (i % 2 ? 0.80f + 0.16f * (AudioKit::hash(i * 11u + turn * 7u) - 0.5f) * (0.4f + nearness)
                               : AudioKit::hash(i * 11u + turn * 7u)) *
                        frame_.w;
        const int wide = 2 + static_cast<int>(3.0f * nearness);
        for (int k = 0; k < wide; ++k)
            frame_.mix(static_cast<int>(x) + k, waterline_ + 1 + static_cast<int>(nearness * rows), RGB{226, 220, 214},
                       0.42f * std::sin(age * AudioKit::Pi));
    }
}

void AudioSpectrumScene::renderBars(const AudioState::Snapshot& audio)
{
    const int barWidth = std::max(1, barWidth_->get());
    const int stride = std::max(1, barWidth + gapWidth_->get());
    const int count = std::min<int>(smoothed_.size(), std::max(1, matrix_width / stride));
    const auto mode = displayMode_->get().get();
    const int centerTop = (matrix_height - 1) / 2;
    const int centerBottom = matrix_height / 2;
    const int centerReach = std::max(1, std::min(centerTop + 1, matrix_height - centerBottom));
    const int tallest = waterline_ < matrix_height ? waterline_ - 4 : matrix_height;

    auto sourceIndexFor = [&](int displayIndex) -> size_t {
        if (count <= 1 || smoothed_.size() <= 1)
            return 0;
        return std::min(smoothed_.size() - 1,
                        static_cast<size_t>(std::lround(static_cast<double>(displayIndex) * static_cast<double>(smoothed_.size() - 1) /
                                                        static_cast<double>(count - 1))));
    };
    auto xFor = [&](int displayIndex) {
        if (mode != DisplayMode::EDGES_TO_CENTER)
            return displayIndex * stride;
        // Lay the first half inwards from the left edge and the second half
        // inwards from the right edge. Keep the actual bar flush to the edge;
        // the gap remains on its inward side.
        const int leftCount = (count + 1) / 2;
        if (displayIndex < leftCount)
            return displayIndex * stride;
        return matrix_width - barWidth - (displayIndex - leftCount) * stride;
    };
    auto colorAt = [&](int i) {
        uint8_t r, g, b;
        colorFor(count <= 1 ? 0.0f : static_cast<float>(i) / static_cast<float>(count - 1), 1.0f, audio, r, g, b);
        return RGB{static_cast<float>(r), static_cast<float>(g), static_cast<float>(b)};
    };
    auto drawMarker = [&](int x, int y, const RGB& color, float brightness) {
        for (int w = 0; w < barWidth; ++w) {
            frame_.set(x + w, y, lerp(color, RGB{255, 255, 255}, 0.25f) * brightness);
            if (backdrop_->get())
                for (int k : {-1, 1}) frame_.add(x + w, y + k, color * (0.16f * brightness));
        }
    };

    if (mode == DisplayMode::CENTER_OUT) {
        for (int i = 0; i < count; ++i) {
            const size_t source = sourceIndexFor(i);
            const RGB color = colorAt(i);
            const int extent = static_cast<int>(std::lround(std::clamp(smoothed_[source], 0.0f, 1.0f) * centerReach));
            drawColumn(xFor(i), barWidth, centerTop, extent, -1, color, 1.0f);
            drawColumn(xFor(i), barWidth, centerBottom, extent, 1, color, 1.0f);
            const float peak = std::clamp(peaks_[source], 0.0f, 1.0f);
            if (fallingDots_->get() && peak > 0.001f) {
                const int reach = static_cast<int>(std::lround(peak * (centerReach - 1)));
                drawMarker(xFor(i), centerTop - reach, color, 1.0f);
                drawMarker(xFor(i), centerBottom + reach, color, 1.0f);
            }
        }
        return;
    }

    auto drawLayer = [&](bool mirrored, float brightness) {
        for (int i = 0; i < count; ++i) {
            const size_t source = sourceIndexFor(i);
            const RGB color = colorAt(i);
            const int x = mirrored ? matrix_width - barWidth - xFor(i) : xFor(i);
            // A quiet band still stands on the shore as a small lantern.
            const int least = backdrop_->get() && !mirrored ? 2 : 0;
            const int height = std::max(least, static_cast<int>(std::lround(std::clamp(smoothed_[source], 0.0f, 1.0f) * tallest)));
            drawColumn(x, barWidth, waterline_ - 1, height, -1, color, brightness);
            const float peak = std::clamp(peaks_[source], 0.0f, 1.0f);
            if (fallingDots_->get() && peak > 0.02f)
                drawMarker(x, std::max(0, waterline_ - 1 - static_cast<int>(std::lround(peak * (tallest - 1)))), color, brightness);
        }
    };
    // Mirroring is a real rear layer: painted first and dimmer, so monochrome
    // palettes stay readable. EDGES_TO_CENTER is symmetrical already.
    if (mode == DisplayMode::NORMAL && mirror_->get())
        drawLayer(true, std::clamp(mirrorLayerBrightness_->get(), 0.0f, 1.0f));
    drawLayer(false, 1.0f);
    drawLake();
    if (waterline_ < matrix_height)
        overlay(frame_, front_);
}

// Spiral layout: the bands wind outwards from the centre.
void AudioSpectrumScene::renderCircle(const AudioState::Snapshot& audio)
{
    const float stereoBalance = stereoMotion_->get() ? stereoBalanceResponse_ : 0.0f;
    const float stereoWidth = stereoMotion_->get() ? stereoWidthResponse_ : 0.0f;
    const float cx = matrix_width * (0.5f + stereoBalance * 0.08f);
    const float cy = matrix_height * 0.5f;
    const float size = static_cast<float>(std::min(matrix_width, matrix_height));
    const float baseRadius = size * 0.21f * circleRadius_->get() * (1.0f + radialKick_ * 0.045f + beatPulse_ * 0.025f);
    const float maxLength = size * 0.30f;

    for (size_t i = 0; i < smoothed_.size(); ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(std::max<size_t>(1, smoothed_.size() - 1));
        const float angle = rotation_ + t * 2.0f * Pi * 2.4f;
        const float radius = baseRadius * (0.35f + t * (1.5f + stereoWidth * 0.28f));
        const float length = std::clamp(smoothed_[i], 0.0f, 1.0f) * maxLength;

        for (float distance = 0.0f; distance <= length; distance += 0.7f) {
            const int x = static_cast<int>(std::round(cx + std::cos(angle) * (radius + distance)));
            const int y = static_cast<int>(std::round(cy + std::sin(angle) * (radius + distance)));
            uint8_t r, g, b;
            colorFor(t, 0.28f + 0.72f * distance / std::max(1.0f, length), audio, r, g, b);
            frame_.add(x, y, RGB{static_cast<float>(r), static_cast<float>(g), static_cast<float>(b)});
        }

        // Falling markers follow the same spiral path as their bar.
        if (fallingDots_->get() && i < peaks_.size() && peaks_[i] > 0.001f) {
            const float peakRadius = radius + std::clamp(peaks_[i], 0.0f, 1.0f) * maxLength;
            const float tangentX = -std::sin(angle);
            const float tangentY = std::cos(angle);
            uint8_t r, g, b;
            colorFor(t, 1.0f, audio, r, g, b);

            for (int width = -1; width <= 1; ++width) {
                const int x = static_cast<int>(std::round(cx + std::cos(angle) * peakRadius + tangentX * width));
                const int y = static_cast<int>(std::round(cy + std::sin(angle) * peakRadius + tangentY * width));
                frame_.add(x, y, RGB{static_cast<float>(r), static_cast<float>(g), static_cast<float>(b)});
            }
        }
    }
}

// Radial layout: a rose window. Twelve petals of stained glass run from the hub
// to the rim; light climbs each petal with its band, the hub glows on the kick
// and the bands wander slowly around the window.
namespace {
enum : uint8_t { Wall, Tracery, Petal, Hub, Roundel, Lead };
constexpr int Petals = 12;
}  // namespace

void AudioSpectrumScene::buildWindow()
{
    windowW_ = matrix_width;
    windowH_ = matrix_height;
    windowHub_ = circleRadius_->get();
    window_.assign(static_cast<size_t>(matrix_width * matrix_height), {});
    const float unit = 128.0f / static_cast<float>(std::min(matrix_width, matrix_height));
    const float hub = std::clamp(16.0f * windowHub_ / 0.70f, 9.0f, 24.0f);
    for (int py = 0; py < matrix_height; ++py)
        for (int px = 0; px < matrix_width; ++px) {
            const float x = (px + 0.5f - matrix_width * 0.5f) * unit, y = (py + 0.5f - matrix_height * 0.5f) * unit;
            const float d = std::sqrt(x * x + y * y), turn = std::atan2(y, x) / (2.0f * Pi) + 0.5f;
            const float sector = turn * Petals, u = (sector - std::floor(sector)) * 2.0f - 1.0f;
            const float half = d * Pi / Petals, across = u * half;  // px from the middle of the petal
            Pane& p = window_[static_cast<size_t>(py * matrix_width + px)];
            p.petal = static_cast<uint8_t>(static_cast<int>(sector) % Petals);
            p.along = std::clamp((d - hub) / (50.0f - hub), 0.0f, 1.0f);
            const int ix = static_cast<int>(x + 64.0f), iy = static_cast<int>(y + 64.0f);
            const float glass = 0.80f + 0.34f * Painting::soft_noise(x * 0.30f + 40.0f, y * 0.30f + 40.0f, 601);
            const float up = d > 0.1f ? (-0.55f * x - 0.83f * y) / d : 0.0f;  // light falls in from the upper left
            const float block = Painting::Painter::texture(Painting::Texture::Stone, ix, iy, 602);
            // Rounded stone bars: bright towards the light, dark behind.
            auto carve = [&](float middle, float width) {
                return (1.05f - 0.5f * ((d - middle) / width) * up) * (0.86f + 0.2f * Painting::grain(ix, iy, 603));
            };
            if (d > 62.5f) {
                p.kind = Wall;
                p.shade = block * (d < 65.0f ? 0.55f : 1.0f);
                continue;
            }
            p.kind = Tracery;
            p.shade = 0.95f * (0.86f + 0.2f * Painting::grain(ix, iy, 603));
            if (d > 56.5f) {
                p.shade = carve(59.5f, 3.0f) * (std::fabs(d - 59.5f) < 0.6f ? 0.62f : 1.0f);
                continue;
            }
            if (std::fabs(d - hub) < 1.5f) {
                p.shade = carve(hub, 1.5f);
                continue;
            }
            if (d < hub) {  // the hub: eight small petals around a boss
                const float s8 = turn * 8.0f, v = (s8 - std::floor(s8)) * 2.0f - 1.0f, wide = d * Pi / 8.0f;
                p.petal = static_cast<uint8_t>(static_cast<int>(s8) % 8);
                p.along = d / hub;
                p.kind = std::fabs(d - hub * 0.36f) < 0.55f || (d > hub * 0.36f && wide - std::fabs(v * wide) < 0.55f) ? Lead : Hub;
                p.shade = glass;
                continue;
            }
            const float arch = 40.0f, archHalf = arch * Pi / Petals;
            const float inside = d < arch ? half - std::fabs(across) : archHalf - std::sqrt(across * across + (d - arch) * (d - arch));
            if (inside > 1.0f) {
                const float ring = (d + 0.05f * across * across) / 7.0f, cut = ring - std::floor(ring);
                const bool lead = cut < 0.13f || (d > 27.0f && std::fabs(across) < 0.5f);
                p.kind = lead ? Lead : Petal;
                p.shade = glass * (0.80f + 0.34f * Painting::hash01(static_cast<uint32_t>(static_cast<int>(ring) * 31 + p.petal * 7 +
                                                                                          (across > 0 ? 3 : 0))));
                continue;
            }
            if (inside > 0.0f)
                p.shade *= across * x > 0.0f ? 0.70f : 1.18f;
            // Between the arches: a round light over every pillar.
            const float corner = half - std::fabs(across), rd = std::sqrt(corner * corner + (d - 50.8f) * (d - 50.8f));
            if (rd < 4.4f) {
                p.kind = rd > 3.5f ? Lead : Roundel;
                p.petal = static_cast<uint8_t>(static_cast<int>(sector + 0.5f) % Petals);
                p.shade = glass * (1.15f - 0.10f * rd);
            }
        }
}

void AudioSpectrumScene::renderRadial(const AudioState::Snapshot& audio, float dt)
{
    const size_t bins = smoothed_.size();
    if (bins < 2)
        return;
    if (windowW_ != matrix_width || windowH_ != matrix_height || windowHub_ != circleRadius_->get())
        buildWindow();

    // Slow auto-gain so quiet mixes still bloom and loud ones don't saturate.
    float frameMax = 0.0f;
    for (const float v : smoothed_) frameMax = std::max(frameMax, v);
    radialGain_ = frameMax > radialGain_ ? radialGain_ + (frameMax - radialGain_) * std::min(1.0f, dt * 6.0f)
                                         : radialGain_ + (frameMax - radialGain_) * std::min(1.0f, dt * 0.25f);
    const float gain = 1.0f / std::max(0.30f, radialGain_);
    radialBinGain_.resize(bins, 0.3f);
    radialLevel_.resize(bins);
    for (size_t i = 0; i < bins; ++i) {
        float& g = radialBinGain_[i];
        const float v = smoothed_[i];
        g = v > g ? g + (v - g) * std::min(1.0f, dt * 4.0f) : g + (v - g) * std::min(1.0f, dt * 0.15f);
        radialLevel_[i] = std::clamp(0.45f * v * gain + 0.50f * v / std::max(0.12f, g), 0.0f, 1.0f);
    }

    const auto colorAt = [&](float position) {
        uint8_t r, g, b;
        colorFor(position, 1.0f, audio, r, g, b);
        return RGB{static_cast<float>(r), static_cast<float>(g), static_cast<float>(b)};
    };
    std::array<RGB, Petals> color;
    std::array<float, Petals> level{};
    RGB around;
    for (int p = 0; p < Petals; ++p) {
        // Bass to treble and back over half a turn each, so neighbours match.
        float q = static_cast<float>(p) / Petals + 0.25f - rotation_ / (2.0f * Pi);
        q -= std::floor(q);
        const float t = 1.0f - std::fabs(2.0f * q - 1.0f), at = t * static_cast<float>(bins - 1);
        float sum = 0.0f;
        for (int k = -2; k <= 2; ++k)
            sum += radialLevel_[static_cast<size_t>(std::clamp(at + k * bins / 48.0f, 0.0f, static_cast<float>(bins - 1)))];
        // Daylight wanders through the glass while nothing plays.
        const float calm = 0.26f + 0.12f * std::sin(time_ * 0.7f + p * 1.05f);
        level[static_cast<size_t>(p)] = std::max(sum / 5.0f, calm);
        color[static_cast<size_t>(p)] = colorAt(t);
        around = around + color[static_cast<size_t>(p)] * (level[static_cast<size_t>(p)] / Petals);
    }
    const RGB bass = colorAt(0.0f), warm = lerp(bass, RGB{255, 176, 84}, 0.80f);
    const float heart = 0.40f + 0.55f * radialKick_ + 0.20f * beatPulse_;
    const RGB stone{0.62f, 0.58f, 0.64f};
    for (size_t i = 0; i < window_.size(); ++i) {
        const Pane& p = window_[i];
        const RGB& c = color[p.petal % Petals];
        const float v = level[p.petal % Petals];
        RGB out;
        switch (p.kind) {
            case Wall:
                out = RGB{44, 40, 58} * p.shade + RGB{around.r * stone.r, around.g * stone.g, around.b * stone.b} * (0.30f * p.shade);
                break;
            case Tracery:
                out = RGB{88, 82, 100} * p.shade + RGB{c.r * stone.r, c.g * stone.g, c.b * stone.b} * (0.30f * v * p.shade);
                break;
            case Petal: {
                const float edge = v * 1.08f + 0.04f - p.along, on = std::clamp(edge * 9.0f + 0.5f, 0.0f, 1.0f);
                out = lerp(c * 0.20f + RGB{8, 8, 20}, c * (0.74f + 0.30f * p.along), on) * p.shade;
                if (on > 0.0f && edge < 0.16f)  // the front of the light is the brightest pane
                    out = lerp(out, RGB{255, 246, 226}, 0.42f * on * (1.0f - std::max(0.0f, edge) / 0.16f));
                break;
            }
            case Hub:
                out = (p.along < 0.36f ? lerp(warm, RGB{255, 244, 214}, 0.5f)
                       : p.petal % 2   ? warm
                                       : lerp(bass, RGB{206, 60, 84}, 0.80f)) *
                      (p.shade * heart * (1.10f - 0.35f * p.along));
                break;
            case Roundel:
                out = lerp(c, RGB{255, 232, 190}, 0.30f) * (p.shade * (0.28f + 0.72f * v));
                break;
            default:
                out = RGB{13, 11, 22} + c * (0.05f * v);
        }
        frame_.px[i] = out;
    }
}

void AudioSpectrumScene::renderWaveform(const AudioState::Snapshot& audio)
{
    if (waveformSmoothed_.empty())
        return;

    const bool standalone = displayMode_->get().get() == DisplayMode::WAVEFORM;
    const float balance = stereoMotion_->get() ? std::clamp(audio.feature(AudioProtocol::Feature::StereoBalance), -1.0f, 1.0f) : 0.0f;
    const float loudness = std::clamp(audio.feature(AudioProtocol::Feature::LoudnessFast), 0.0f, 1.0f);
    const float center = matrix_height * (0.5f + balance * 0.035f);
    const float amplitude =
        matrix_height * (standalone ? 0.44f : 0.31f) * waveformGain_->get() * (0.86f + loudness * 0.10f + beatPulse_ * 0.08f);
    const int thickness = std::clamp(waveformThickness_->get(), 1, 3);
    const auto style = waveformStyle_->get().get();

    auto sampleForX = [&](int x) {
        const size_t index = std::min(waveformSmoothed_.size() - 1, static_cast<size_t>(std::max(0, x)));
        return std::clamp(waveformSmoothed_[index], -1.0f, 1.0f);
    };

    auto drawTracePoint = [&](int x, int y, float position, float intensity) {
        uint8_t r = 0, g = 0, b = 0;
        colorFor(position, std::clamp(intensity, 0.0f, 1.0f), audio, r, g, b);
        for (int offset = -(thickness - 1); offset <= thickness - 1; ++offset) {
            const float falloff = offset == 0 ? 1.0f : 0.42f;
            frame_.add(x, y + offset, RGB{static_cast<float>(r), static_cast<float>(g), static_cast<float>(b)} * falloff);
        }
    };

    if (style == WaveformStyle::MIRRORED) {
        int previousUpper = static_cast<int>(std::lround(center));
        int previousLower = previousUpper;
        for (int x = 0; x < matrix_width; ++x) {
            const float sample = std::abs(sampleForX(x));
            const int upper = std::clamp(static_cast<int>(std::lround(center - sample * amplitude)), 0, matrix_height - 1);
            const int lower = std::clamp(static_cast<int>(std::lround(center + sample * amplitude)), 0, matrix_height - 1);
            const float position = static_cast<float>(x) / static_cast<float>(std::max(1, matrix_width - 1));
            for (int y = std::min(previousUpper, upper); y <= std::max(previousUpper, upper); ++y)
                drawTracePoint(x, y, position, standalone ? 0.95f : 0.68f);
            for (int y = std::min(previousLower, lower); y <= std::max(previousLower, lower); ++y)
                drawTracePoint(x, y, position, standalone ? 0.95f : 0.68f);
            previousUpper = upper;
            previousLower = lower;
        }
        return;
    }

    int previousY = static_cast<int>(std::lround(center));
    for (int x = 0; x < matrix_width; ++x) {
        const float sample = sampleForX(x);
        const int y = std::clamp(static_cast<int>(std::lround(center - sample * amplitude)), 0, matrix_height - 1);
        const float position = static_cast<float>(x) / static_cast<float>(std::max(1, matrix_width - 1));

        if (style == WaveformStyle::FILLED) {
            const int mid = std::clamp(static_cast<int>(std::lround(center)), 0, matrix_height - 1);
            const int from = std::min(mid, y), to = std::max(mid, y);
            const int span = std::max(1, to - from);
            for (int py = from; py <= to; ++py) {
                const float edge = std::abs(static_cast<float>(py - mid)) / static_cast<float>(span);
                uint8_t r = 0, g = 0, b = 0;
                colorFor(position, (standalone ? 0.26f : 0.15f) + edge * (standalone ? 0.62f : 0.40f), audio, r, g, b);
                frame_.add(x, py, RGB{static_cast<float>(r), static_cast<float>(g), static_cast<float>(b)});
            }
            drawTracePoint(x, y, position, standalone ? 1.0f : 0.72f);
        }
        else {
            const int from = std::min(previousY, y), to = std::max(previousY, y);
            for (int py = from; py <= to; ++py) drawTracePoint(x, py, position, standalone ? 0.96f : 0.68f);
        }
        previousY = y;
    }
}

void AudioSpectrumScene::renderSpectrogram(const AudioState::Snapshot& audio)
{
    for (int x = 0; x < matrix_width && x < static_cast<int>(history_.size()); ++x) {
        const auto& column = history_[x];
        for (int y = 0; y < matrix_height; ++y) {
            const size_t index =
                std::min(column.size() - 1, static_cast<size_t>((1.0f - static_cast<float>(y) / matrix_height) * (column.size() - 1)));
            const float value = std::clamp(column[index] * (1.0f - x / static_cast<float>(matrix_width) * 0.45f), 0.0f, 1.0f);
            if (value < 0.025f)
                continue;
            uint8_t r, g, b;
            colorFor(static_cast<float>(index) / column.size(), value, audio, r, g, b);
            frame_.add(matrix_width - 1 - x, y, RGB{static_cast<float>(r), static_cast<float>(g), static_cast<float>(b)});
        }
    }
}

bool AudioSpectrumScene::render(rgb_matrix::FrameCanvas* canvas)
{
    const float dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.05f);
    auto audio = AudioState::snapshot();
    rest_.update(audio, dt);  // keeps the picture up while the audio is gone
    if (audio.spectrum.empty())
        audio.spectrum.assign(64, 0.0f);
    time_ += dt;
    artworkSnapshot_ = useSpotifyArtwork_->get() ? MediaArtworkState::snapshot() : MediaArtworkState::Snapshot{};
    if (frame_.w != matrix_width || frame_.h != matrix_height) {
        frame_.resize(matrix_width, matrix_height);
        painted_ = Backdrop::None;
        back_.resize(0, 0);
    }

    updateSpectrum(audio, dt);
    const auto mode = displayMode_->get().get();
    const bool bars = mode == DisplayMode::NORMAL || mode == DisplayMode::EDGES_TO_CENTER;
    const Backdrop wanted = !backdrop_->get() ? Backdrop::None : bars ? Backdrop::Lake : Backdrop::Sky;
    if (wanted != painted_ || back_.w == 0)
        paintBackdrop(wanted);
    waterline_ = wanted == Backdrop::Lake ? matrix_height * 102 / 128 : matrix_height;
    if (mode != DisplayMode::CIRCLE)
        std::copy(back_.px.begin(), back_.px.end(), frame_.px.begin());
    // Hue follows the sound slowly; jumps of the analysis would flicker.
    const float hueTarget = audio.feature(AudioProtocol::Feature::SpectralCentroid) * 100.0f +
                            audio.feature(AudioProtocol::Feature::StereoBalance) * 24.0f + audio.section_counter % 6 * 36.0f;
    if (std::isfinite(hueTarget))
        hueShift_ += (hueTarget - hueShift_) * (1.0f - std::exp(-dt / 0.8f));
    if (mode == DisplayMode::WAVEFORM || showWaveform_->get())
        updateWaveform(audio, dt);
    else {
        waveformSmoothed_.clear();
        waveformTarget_.clear();
        waveformScratch_.clear();
    }
    const float rawKick = std::clamp(audio.feature(AudioProtocol::Feature::Kick), 0.0f, 1.0f);
    radialKick_ = smoothResponse(radialKick_, rawKick, 0.025f, 0.20f, dt);
    stereoBalanceResponse_ = smoothResponse(
        stereoBalanceResponse_, std::clamp(audio.feature(AudioProtocol::Feature::StereoBalance), -1.0f, 1.0f), 0.12f, 0.28f, dt);
    stereoWidthResponse_ =
        smoothResponse(stereoWidthResponse_, std::clamp(audio.feature(AudioProtocol::Feature::StereoWidth), 0.0f, 1.0f), 0.16f, 0.34f, dt);
    tempoRateResponse_ = smoothResponse(tempoRateResponse_, tempoRate(audio), 0.55f, 0.85f, dt);

    if (!beatPrimed_) {
        lastBeat_ = audio.beat_counter;
        beatPrimed_ = true;
    }
    else {
        if (audio.beat_counter < lastBeat_) {
            lastBeat_ = audio.beat_counter;
        }
        else if (beatPulseEnabled_->get() && audio.beat_counter > lastBeat_) {
            beatPulse_ = std::max(beatPulse_, 0.72f);
            lastBeat_ = audio.beat_counter;
        }
    }
    if (beatPulseEnabled_->get())
        beatPulse_ *= std::exp(-dt / 0.22f);
    else
        beatPulse_ = 0.0f;

    if (rotate_->get()) {
        const float snare = std::clamp(audio.feature(AudioProtocol::Feature::Snare), 0.0f, 1.0f);
        rotation_ += dt * rotationSpeed_->get() * (0.42f + tempoRateResponse_ * 0.38f + snare * 0.08f);
    }

    switch (displayMode_->get().get()) {
        case DisplayMode::CIRCLE:
            renderRadial(audio, dt);
            break;
        case DisplayMode::SPIRAL:
            renderCircle(audio);
            break;
        case DisplayMode::WAVEFORM:
            renderWaveform(audio);
            break;
        case DisplayMode::SPECTROGRAM:
            renderSpectrogram(audio);
            break;
        default:
            renderBars(audio);
            break;
    }
    if (showWaveform_->get() && displayMode_->get().get() != DisplayMode::WAVEFORM)
        renderWaveform(audio);
    frame_.blit(canvas);
    return rest_.keep;
}

std::unique_ptr<Scenes::Scene> AudioSpectrumSceneWrapper::create()
{
    return std::make_unique<AudioSpectrumScene>();
}
}  // namespace Scenes

Scenes::SceneDescriptor Scenes::AudioSpectrumScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "spectrum";
    d.tags = {"music", "spectrum", "bars", "waveform", "audio-reactive", "music-showcase", "style:edm", "style:rock", "style:party", "style:hiphop", "drop-reactive"};
    d.intensity = 0.78f;
    d.motion = 0.72f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.58f;
    d.variants = {
        {"bars",
         "Layered bars",
         "Columns of light on a night lake, with a mirrored row behind and falling peaks",
         {{"display_mode", "NORMAL"}, {"mirror_display", true}, {"musical_color", true}, {"falling_dots", true}, {"smoothing", 0.70f}},
         {"music", "bars"},
         0.72f,
         0.68f,
         1.0f,
         0.52f},
        {"radial",
         "Rose window",
         "A stained-glass window; light climbs each petal with its band and the hub glows on the kick",
         {{"display_mode", "CIRCLE"},
          {"circle_radius", 0.70f},
          {"rotate_visualization", true},
          {"rotation_speed", 0.25f},
          {"beat_pulse", true}},
         {"music", "radial"},
         0.80f,
         0.78f,
         1.0f,
         0.64f},
    };
    return d;
}
