#pragma once

// The recording's musical events at a song time: baked beats, drum hits,
// guitar notes and voice level (Timing.h). Everything the film reacts to comes
// from here, so it stays in time with or without live audio on the matrix.

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <span>

#include "Core.h"
#include "Timing.h"

namespace SongScenes::Miab56 {

/// The events were measured on a transfer that runs 0.045 % slower than the
/// album master Spotify streams and starts 69 ms earlier (onset correlation of
/// both files, residual under 2 ms over the whole song). This maps Spotify's
/// position to the measured timeline.
constexpr float from_spotify(float seconds)
{
    return std::max(0.0f, (seconds - 0.0693f) / (1.0f - 0.000451f));
}

struct Music {
    float t = 0.0f;
    float beat = 0.0f;          ///< beats since the first riff note, fractional
    float phase = 0.0f;         ///< 0..1 within the beat
    float kick = 0.0f;          ///< 1 on a kick, decaying
    float snare = 0.0f;         ///< 1 on a snare, decaying
    float cymbal = 0.0f;        ///< 1 on a cymbal, decaying slowly
    float guitar = 0.0f;        ///< 1 on a guitar note, decaying
    float guitar_since = 9.0f;  ///< seconds since the last guitar note
    int guitar_index = 0;       ///< which note
    int snare_index = 0;
    int cymbal_index = 0;
    float voice = 0.0f;  ///< 0..1
    float level = 0.0f;  ///< 0..1

    static Music at(float t)
    {
        Music m;
        m.t = t;
        const auto ms = static_cast<std::uint32_t>(std::max(0.0f, t) * 1000.0f);
        const auto last = [ms](std::span<const std::uint32_t> table) {
            return static_cast<int>(std::upper_bound(table.begin(), table.end(), ms) - table.begin()) - 1;
        };
        const auto since = [&](std::span<const std::uint32_t> table, int i) {
            return i < 0 ? 9.0f : t - static_cast<float>(table[static_cast<size_t>(i)]) * 0.001f;
        };
        const std::span<const std::uint32_t> beats(Timing::Beats);
        const int b = last(beats);
        if (b < 0) {
            m.beat = (t - static_cast<float>(beats[0]) * 0.001f) / 0.397f;
            m.phase = m.beat - std::floor(m.beat);
        }
        else {
            const auto i = static_cast<size_t>(b);
            const float a = static_cast<float>(beats[i]) * 0.001f;
            const float z = i + 1 < beats.size() ? static_cast<float>(beats[i + 1]) * 0.001f : a + 0.397f;
            m.phase = clamp01((t - a) / (z - a));
            m.beat = static_cast<float>(b) + m.phase;
        }
        m.kick = std::exp(-since(Timing::Kicks, last(Timing::Kicks)) / 0.12f);
        m.snare_index = last(Timing::Snares);
        m.snare = std::exp(-since(Timing::Snares, m.snare_index) / 0.14f);
        m.cymbal_index = last(Timing::Cymbals);
        m.cymbal = std::exp(-since(Timing::Cymbals, m.cymbal_index) / 0.45f);
        m.guitar_index = last(Timing::Guitar);
        m.guitar_since = since(Timing::Guitar, m.guitar_index);
        m.guitar = std::exp(-m.guitar_since / 0.12f);
        m.voice = sample(Timing::Voice, t * 20.0f);
        m.level = sample(Timing::Level, t * 10.0f);
        return m;
    }

private:
    static float sample(std::span<const std::uint8_t> table, float x)
    {
        x = std::clamp(x, 0.0f, static_cast<float>(table.size() - 1));
        const auto i = static_cast<size_t>(x);
        const size_t j = std::min(i + 1, table.size() - 1);
        return mix(static_cast<float>(table[i]), static_cast<float>(table[j]), x - static_cast<float>(i)) / 255.0f;
    }
};

}  // namespace SongScenes::Miab56
