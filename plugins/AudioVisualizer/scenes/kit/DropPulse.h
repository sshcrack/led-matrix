#pragma once

// Song structure for the abstract party scenes: kicks, how far a build-up has
// come, the drop that ends it, and beats counted since then.

#include "AudioRest.h"

namespace AudioKit {

class DropPulse {
    BeatClock clock_;
    float low_ = 0.0f, usualLow_ = 0.0f;  // low end now, and what this song normally has
    float sinceKick_ = 1.0f, sinceDrop_ = 100.0f, building_ = 0.0f, silent_ = 0.0f, lastKick_ = 0.0f, tempoHold_ = 0.0f;
    double dropAt_ = 0.0, lookAt_ = 0.0;
    bool dropped_ = false;

    static float ease(float dt, float tau) { return 1.0f - std::exp(-dt / tau); }

public:
    double beat = 0.0;    // counts up, never back
    float step = 0.0f;    // beats passed this frame
    float kick = 0.0f;    // 1 on a kick, decays
    float build = 0.0f;   // 0..1 through a build-up
    float drop = 0.0f;    // 1 on a drop, gone after about two bars
    float energy = 0.6f;  // 0.35..1
    int look = 0;         // picks palettes and shapes: changes on drops, and every 16 bars without one
    bool kickHit = false, dropHit = false;
    bool quiet = false;  // the held breath before a drop, or no music at all

    // Beats since the last drop, or since the start.
    [[nodiscard]] double since_drop() const { return beat - dropAt_; }

    // Whether a drop came less than this many beats ago.
    [[nodiscard]] bool dropped_within(double beats) const { return dropped_ && since_drop() < beats; }

    void update(const AudioState::Snapshot& audio, const EventTracker& events, float dt)
    {
        using F = AudioProtocol::Feature;
        clock_.update(audio, dt);
        const double before = beat;
        beat = std::max(beat, clock_.beats);
        step = static_cast<float>(beat - before);

        const bool silent = feature(audio, F::Silence) > 0.7f || (audio.flags & AudioProtocol::Silent) != 0;
        silent_ = silent ? silent_ + dt : 0.0f;
        quiet = silent_ > 0.05f;

        const float loud =
            0.4f * feature(audio, F::LoudnessSlow) + 0.35f * feature(audio, F::Loudness) + 0.25f * feature(audio, F::LoudnessFast);
        energy += (std::clamp(0.3f + 0.95f * loud, 0.35f, 1.0f) - energy) * ease(dt, 0.8f);

        // The analyser reports only some of the beats, so once it knows the tempo
        // the clock strikes; until then beats and hard kicks do.
        const float punch = feature(audio, F::Kick);
        // A build-up shakes its confidence just before the drop: hold on to the tempo.
        const bool sure = feature(audio, F::BeatConfidence) > 0.5f && feature(audio, F::TempoStability) > 0.45f;
        tempoHold_ = sure ? 12.0f : std::max(0.0f, tempoHold_ - dt);
        const bool locked = tempoHold_ > 0.0f && audio.feature(F::Bpm) > 1.0f;
        const bool struck = locked ? std::floor(beat) > std::floor(before) : events.beatHit || (punch > 0.6f && punch > lastKick_ + 0.25f);
        lastKick_ = punch;
        sinceKick_ += dt;
        kickHit = !silent && struck && sinceKick_ > 0.16f;
        kick *= std::exp(-dt * 7.0f);
        if (kickHit) {
            sinceKick_ = 0.0f;
            kick = std::max(kick, 0.55f + 0.45f * std::max(punch, energy));
        }

        // Build-up: the low end drops out while the music goes on. Read it from
        // the spectrum: the bass features adapt to a missing bass within seconds.
        // The analyser has no build-up event and misses drops after a loud one.
        const size_t bins = std::min(audio.spectrum.size(), std::max<size_t>(3, audio.spectrum.size() / 16));
        float low = 0.0f;
        for (size_t i = 0; i < bins; ++i) low += audio.spectrum[i] / static_cast<float>(bins);
        if (!silent) {
            low_ += (low - low_) * ease(dt, 0.4f);
            usualLow_ += (low_ - usualLow_) * ease(dt, low_ > usualLow_ ? 1.5f : 25.0f);
        }
        // Rising noise bleeds into the low bins, so a running build-up holds on for longer.
        const bool thin = !silent && usualLow_ > 0.12f && low_ < usualLow_ * (building_ > 1.0f ? 0.62f : 0.38f);
        sinceDrop_ += dt;
        const bool returned = building_ > 2.0f && !silent && low > usualLow_ * 0.7f;
        dropHit = sinceDrop_ > 1.5f && (events.dropHit || returned);
        if (dropHit) {
            sinceDrop_ = 0.0f;
            clock_.beats = std::round(clock_.beats);  // a drop lands on a beat
            dropAt_ = beat = std::max(beat, clock_.beats);
            lookAt_ = beat;
            dropped_ = true;
            ++look;
            build = building_ = 0.0f;
            low_ = std::max(low_, usualLow_);
            kickHit = true;
            kick = 1.0f;
            sinceKick_ = 0.0f;
        }
        else if (thin) {
            // Tightens quickly, then slowly. A breakdown that goes on plays as a
            // normal passage, but the returning bass is still its drop.
            building_ += dt;
            if (building_ < 24.0f)
                build = std::min(1.0f, build + dt / (build < 0.88f ? 7.0f : 40.0f));
            else
                build *= std::exp(-dt / 1.2f);
        }
        else if (!(silent && silent_ < 1.5f)) {
            build *= std::exp(-dt / 1.2f);
            building_ = std::max(0.0f, building_ - 4.0f * dt);
        }
        if (beat - lookAt_ >= 64.0 && build < 0.05f && kickHit) {
            lookAt_ = beat;
            ++look;
        }
        drop = dropped_ ? std::exp(static_cast<float>(-since_drop() / 3.0)) : 0.0f;
    }
};

}  // namespace AudioKit
