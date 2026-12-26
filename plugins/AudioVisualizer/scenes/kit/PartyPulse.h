#pragma once

// What an abstract party scene needs to know about the music: 16 lively bands,
// a clear hit per kick, the beat grid, and where the track is between a
// build-up and its drop. The analyser has no build-up feature and only reports
// drops after a near-silent gap, so both are worked out here as well.

#include <array>

#include "AudioRest.h"

namespace AudioKit {

class PartyPulse {
public:
    static constexpr int Bands = 16;

private:
    using F = AudioProtocol::Feature;
    static constexpr float MinDropGap = 14.0f;  // beats before the picture may change again

    struct Trend {  // the last second against the last quarter of a minute
        float now = 0.0f, usual = 0.0f;
        void update(float v, float dt, float hold)
        {
            now += (v - now) * (1.0f - std::exp(-dt / 1.2f));
            usual += (v - usual) * (1.0f - std::exp(-dt / (14.0f * hold)));
        }
        [[nodiscard]] float rise() const { return now - usual; }
    };
    BeatClock clock_;
    Trend bright_, low_;
    std::array<float, Bands> mean_{}, top_{};
    float lowNow_ = 0.0f, lowBar_ = 0.0f, bassGone_ = 0.0f, brightNow_ = 0.0f, brightest_ = 0.0f, kickBefore_ = 0.0f, sinceKick_ = 1.0f,
          quiet_ = 0.0f, building_ = 0.0f, time_ = 0.0f;
    bool primed_ = false;

    void follow_bands(const AudioState::Snapshot& a, float dt)
    {
        const auto n = static_cast<int>(a.spectrum.size());
        std::array<float, Bands> raw{};
        float loudest = 0.12f;
        for (int i = 0; i < Bands && n > 0; ++i) {
            const int from = i * n / Bands, to = std::clamp((i + 1) * n / Bands, from + 1, n);
            float sum = 0.0f, peak = 0.0f;
            for (int k = from; k < std::min(to, n); ++k) {
                sum += a.spectrum[static_cast<size_t>(k)];
                peak = std::max(peak, a.spectrum[static_cast<size_t>(k)]);
            }
            raw[static_cast<size_t>(i)] = 0.6f * peak + 0.4f * sum / static_cast<float>(to - from);
        }
        for (size_t i = 0; i < Bands; ++i) {
            top_[i] = std::max(raw[i], top_[i] - dt * 0.06f);
            loudest = std::max(loudest, top_[i]);
        }
        // Each band is measured against its own recent range, so a dense mix
        // still jumps instead of standing there as a solid block.
        const float ease = 1.0f - std::exp(-dt / 2.5f), fall = std::exp(-dt * 7.0f);
        std::array<float, Bands> lively{};
        for (size_t i = 0; i < Bands; ++i) {
            mean_[i] += (raw[i] - mean_[i]) * ease;
            const float floor = 0.55f * mean_[i], ceiling = std::max(top_[i], 0.22f * loudest);
            const float v = std::clamp((raw[i] - floor) / std::max(0.05f, ceiling - floor), 0.0f, 1.0f);
            lively[i] = v * std::sqrt(v);
        }
        // Push neighbours apart: wide humps become single bars.
        for (size_t i = 0; i < Bands; ++i) {
            const size_t from = i < 2 ? 0 : i - 2, to = std::min<size_t>(i + 2, Bands - 1);
            float around = 0.0f;
            for (size_t k = from; k <= to; ++k) around += lively[k];
            around /= static_cast<float>(to - from + 1);
            bands[i] = std::max(std::clamp(lively[i] * 1.6f - around * 0.7f, 0.0f, 1.0f), bands[i] * fall);
        }
    }

    // A build-up brightens the mix and takes the bass away; the drop is
    // where the bass comes back. Loudness and the onset rate say little:
    // the analyser levels them out.
    void follow_build(const AudioState::Snapshot& a, bool silent, float dt)
    {
        const float low = 0.55f * feature(a, F::Bass) + 0.45f * feature(a, F::SubBass);
        const float bright = 0.8f * feature(a, F::SpectralCentroid) + 0.2f * feature(a, F::Treble);
        if (!primed_ && !silent) {
            primed_ = true;
            bright_ = {bright, bright};
            low_ = {low, low};
        }
        lowNow_ += (low - lowNow_) * (1.0f - std::exp(-dt / 0.07f));
        lowBar_ += (low - lowBar_) * (1.0f - std::exp(-dt / 0.5f));
        brightNow_ += (bright - brightNow_) * (1.0f - std::exp(-dt / 0.07f));
        if (silent)
            return;
        // What is usual stops moving during a build-up, or it would catch up,
        // and settles quickly after a drop.
        const bool settling = sinceDrop < 16.0f;
        const float hold = settling ? 0.15f : build > 0.1f ? 8.0f : 1.0f;
        bright_.update(bright, dt, hold);
        low_.update(low, dt, hold);
        if (lowBar_ < 0.65f * low_.usual)
            bassGone_ += dt;
        else if (lowBar_ > 0.85f * low_.usual)
            bassGone_ = 0.0f;
        const float tension = 3.0f * std::max(0.0f, bright_.rise()) + 1.2f * std::max(0.0f, -low_.rise() - 0.12f);
        if (!settling && tension > 0.2f) {
            building_ += dt;
            build = std::min(1.0f, build + dt * std::clamp(1.3f * tension, 0.3f, 1.0f) / 6.5f);
            if (building_ > 24.0f) {  // no build-up lasts this long: a new part of the track
                bright_.usual = bright_.now;
                low_.usual = low_.now;
                building_ = 0.0f;
            }
        }
        else {
            build = std::max(0.0f, build - dt / 2.5f);
            if (build <= 0.0f)
                building_ = 0.0f;
        }
        brightest_ = build > 0.0f ? std::max(brightest_, bright_.now) : bright_.now;
    }

public:
    std::array<float, Bands> bands{};  // 0..1, fast up, soft down
    float kick = 0.0f, bass = 0.0f;    // 0..1
    float energy = 0.5f;               // 0..1, moves over a bar
    float build = 0.0f;                // 0..1 through a build-up
    float drop = 0.0f;                 // 1 at a drop, gone after two bars
    float hush = 0.0f;                 // 1 in the short gap before a drop
    float sinceDrop = 1000.0f;         // beats
    double beats = 0.0;                // never runs backwards
    int cycle = 0;                     // counts drops: next colours, next arrangement
    bool kickHit = false, dropHit = false;

    [[nodiscard]] float phase() const { return static_cast<float>(beats - std::floor(beats)); }
    [[nodiscard]] int beat() const { return static_cast<int>(beats); }

    // `live` is false once the audio stopped; the pulse then idles gently.
    void update(const AudioState::Snapshot& a, const EventTracker& events, float dt, bool live)
    {
        time_ += dt;
        const double before = beats;
        clock_.update(a, dt);
        beats = std::max(before, clock_.beats);
        const auto step = static_cast<float>(beats - before);
        sinceDrop += step;

        const float loud = feature(a, F::LoudnessFast);
        const bool silent = !live || a.event(AudioProtocol::Silent) || loud < 0.03f;
        quiet_ = silent ? quiet_ + dt : 0.0f;
        hush += ((silent && quiet_ < 1.2f ? 1.0f : 0.0f) - hush) * (1.0f - std::exp(-dt * 14.0f));

        follow_bands(a, dt);
        follow_build(a, silent, dt);

        const float hit = feature(a, F::Kick);
        sinceKick_ += dt;
        kickHit = live && sinceKick_ > 0.16f && (events.beatHit || hit - kickBefore_ > 0.22f);
        kickBefore_ = hit;
        kick *= std::exp(-dt * 7.0f);
        if (kickHit) {
            kick = std::max(kick, std::clamp(0.35f + 1.1f * hit, 0.0f, 1.0f));
            sinceKick_ = 0.0f;
        }
        else if (live && lowBar_ > 0.6f && beat() != static_cast<int>(before) && sinceKick_ * 2.0f > dt / std::max(step, 1e-4f)) {
            // In a loud drop the analyser hardly hears single kicks: the beat
            // clock carries them on while the heavy low end lasts.
            kickHit = true;
            kick = std::max(kick, 0.75f);
            sinceKick_ = 0.0f;
        }
        bass += (0.55f * feature(a, F::Bass) + 0.45f * feature(a, F::SubBass) - bass) * (1.0f - std::exp(-dt * 12.0f));

        const bool dulled = build > 0.6f && brightNow_ < bright_.usual + 0.35f * (brightest_ - bright_.usual);
        const bool bassBack = build > 0.35f && (bassGone_ > 0.6f || dulled) && lowNow_ > std::max(0.3f, low_.usual * 0.85f);
        dropHit = live && sinceDrop > MinDropGap && (events.dropHit || bassBack);
        drop *= std::exp(-step / 3.0f);
        if (dropHit) {
            drop = kick = 1.0f;
            kickHit = true;
            sinceKick_ = 0.0f;
            sinceDrop = 0.0f;
            build = building_ = 0.0f;
            clock_.beats = beats = std::ceil(beats);  // this kick is the one, wherever the tracker was
            bassGone_ = 0.0f;
            ++cycle;
        }
        const float want = std::clamp(0.1f + 0.4f * loud + 0.65f * lowBar_ * lowBar_ + 0.45f * build, 0.0f, 1.0f);
        energy += (std::max(want, drop) - energy) * (1.0f - std::exp(-dt / (dropHit ? 0.05f : 0.7f)));

        // Quiet passages and pauses keep a slow swell going.
        const float idle = std::clamp(1.0f - 8.0f * std::max(loud, hush), 0.0f, 1.0f);
        if (idle > 0.0f)
            for (size_t i = 0; i < Bands; ++i) {
                const float swell = 0.30f + 0.20f * std::sin(time_ * 1.4f - static_cast<float>(i) * 0.55f);
                bands[i] = std::max(bands[i], idle * swell);
            }
    }
};

}  // namespace AudioKit
