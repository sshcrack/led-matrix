#pragma once

// What a music scene does when the audio stream stops (the desktop app closes,
// the network drops out): it keeps showing its calm picture instead of a black
// panel, asks once to be replaced and stays up while the transition fades it
// out. Also the beat clock of scenes that sway or bounce.

#include <shared/matrix/audio_kit.h>

namespace AudioKit {

class AudioRest {
    static constexpr float Hold = 3.0f;   // silence bridged before the scene ends
    static constexpr float Leave = 4.0f;  // still alive for the transition afterwards
    float gone_ = Hold + Leave;           // starts used up: without any audio the scene ends at once
    bool asked_ = true;

public:
    bool keep = true;  // what render() returns

    // Turns a stale snapshot into silence. Returns false when it did.
    bool update(AudioState::Snapshot& audio, float dt)
    {
        if (audio.fresh()) {
            gone_ = 0.0f;
            asked_ = false;
            keep = true;
            return true;
        }
        gone_ += dt;
        keep = gone_ < Hold + Leave;
        if (gone_ >= Hold && !asked_) {
            asked_ = true;
            keep = false;
        }
        audio.features.fill(0.0f);
        std::fill(audio.spectrum.begin(), audio.spectrum.end(), 0.0f);
        std::fill(audio.waveform.begin(), audio.waveform.end(), 0.0f);
        audio.flags = AudioProtocol::Silent;
        return false;
    }
};

// Beats since the scene started. Runs at the detected tempo and eases towards
// the analyser's beat phase, so movement lands on the beat without jumping.
struct BeatClock {
    double beats = 0.0;

    void update(const AudioState::Snapshot& audio, float dt)
    {
        const float bpm = audio.feature(AudioProtocol::Feature::Bpm);  // NaN until the analyser locks on
        const float rate = std::isfinite(bpm) && bpm > 1.0f ? std::clamp(bpm, 60.0f, 180.0f) : 96.0f;
        beats += dt * rate / 60.0f;
        const float phase = audio.feature(AudioProtocol::Feature::BeatPhase);
        const float trust = audio.feature(AudioProtocol::Feature::BeatConfidence);
        if (!std::isfinite(phase) || !std::isfinite(trust) || trust < 0.3f)
            return;
        const float off = static_cast<float>(std::remainder(static_cast<double>(phase) - beats, 1.0));
        beats += off * (1.0f - std::exp(-dt * 4.0f * std::min(trust, 1.0f)));
    }
    // 0 on the beat, 1 halfway to the next.
    [[nodiscard]] float lift(float offset = 0.0f) const
    {
        const auto t = static_cast<float>(beats - std::floor(beats)) + offset;
        return std::fabs(std::sin(t * Pi));
    }
    // Sways -1..1, one way per beat.
    [[nodiscard]] float sway(float offset = 0.0f) const
    {
        const auto t = static_cast<float>(std::fmod(beats, 2.0)) + offset;
        return std::sin(t * Pi);
    }
};

}  // namespace AudioKit
