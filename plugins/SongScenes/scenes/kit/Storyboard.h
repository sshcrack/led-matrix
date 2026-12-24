#pragma once

// A song's timeline: sections, timed cues and a tempo map, in song seconds.
// Song scenes describe their song with one Storyboard (written by the agent
// from the lyrics, the audio analysis and listening) and query it every frame
// with the song time from SongClock. Header-only so tests can use it.
//
// Sections tile the song: each runs from its start to the next one's start
// (the last to the song's end). Cues are named moments ("sun_rises",
// "hook") with a length; the same id may appear many times (every chorus).
// Tempo segments give the beat grid, so beats land even without live audio.

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>
#include <vector>

namespace SongScenes {

struct Section {
    float start = 0.0f;   ///< seconds
    std::string_view id;  ///< "intro", "verse1", "chorus2", "solo", ...
    float energy = 0.5f;  ///< 0..1, how big the section feels
};

struct Cue {
    float at = 0.0f;      ///< seconds
    float length = 1.0f;  ///< seconds, > 0
    std::string_view id;
};

struct TempoSegment {
    float start = 0.0f;  ///< time of a downbeat (first beat of a bar)
    float bpm = 120.0f;
    int beats_per_bar = 4;
};

class Storyboard {
public:
    Storyboard(float duration, std::vector<Section> sections, std::vector<Cue> cues, std::vector<TempoSegment> tempo)
        : duration_(duration), sections_(std::move(sections)), cues_(std::move(cues)), tempo_(std::move(tempo))
    {
        std::sort(sections_.begin(), sections_.end(), [](const auto& a, const auto& b) { return a.start < b.start; });
        std::sort(cues_.begin(), cues_.end(), [](const auto& a, const auto& b) { return a.at < b.at; });
        std::sort(tempo_.begin(), tempo_.end(), [](const auto& a, const auto& b) { return a.start < b.start; });
        if (sections_.empty() || sections_.front().start > 0.0f)
            sections_.insert(sections_.begin(), Section{0.0f, "start", 0.5f});
        if (tempo_.empty())
            tempo_.push_back(TempoSegment{});
    }

    [[nodiscard]] float duration() const { return duration_; }
    [[nodiscard]] const std::vector<Section>& sections() const { return sections_; }
    [[nodiscard]] const std::vector<Cue>& cues() const { return cues_; }

    struct SectionState {
        int index = 0;
        const Section* section = nullptr;
        const Section* next = nullptr;  ///< nullptr in the last section
        float start = 0.0f, end = 0.0f;
        float since = 0.0f;     ///< seconds into the section
        float until = 0.0f;     ///< seconds left
        float progress = 0.0f;  ///< 0..1
    };

    [[nodiscard]] SectionState section_at(float t) const
    {
        t = std::clamp(t, 0.0f, duration_);
        int i = 0;
        while (i + 1 < static_cast<int>(sections_.size()) && sections_[static_cast<size_t>(i + 1)].start <= t) ++i;
        SectionState s;
        s.index = i;
        s.section = &sections_[static_cast<size_t>(i)];
        s.next = i + 1 < static_cast<int>(sections_.size()) ? &sections_[static_cast<size_t>(i + 1)] : nullptr;
        s.start = s.section->start;
        s.end = s.next ? s.next->start : duration_;
        s.since = t - s.start;
        s.until = s.end - t;
        s.progress = s.end > s.start ? std::clamp(s.since / (s.end - s.start), 0.0f, 1.0f) : 1.0f;
        return s;
    }

    /// Section energy, crossfaded over `fade` seconds around each boundary so
    /// palettes and densities driven by it never jump.
    [[nodiscard]] float energy_at(float t, float fade = 2.0f) const
    {
        const auto s = section_at(t);
        float e = s.section->energy;
        if (s.since < fade * 0.5f && s.index > 0) {
            const float prev = sections_[static_cast<size_t>(s.index - 1)].energy;
            e = prev + (e - prev) * smooth(0.5f + s.since / fade);
        }
        else if (s.next && s.until < fade * 0.5f) {
            e = e + (s.next->energy - e) * smooth(0.5f - s.until / fade);
        }
        return e;
    }

    /// Progress 0..1 through the first occurrence of `id` covering t, or a
    /// negative value when none does.
    [[nodiscard]] float cue_progress(std::string_view id, float t) const
    {
        for (const auto& c : cues_)
            if (c.id == id && t >= c.at && t < c.at + c.length)
                return (t - c.at) / c.length;
        return -1.0f;
    }

    /// 0..1 envelope of `id`: rises over `attack` seconds from each cue's
    /// start, holds, and falls over `release` seconds after its end.
    [[nodiscard]] float cue_level(std::string_view id, float t, float attack = 0.4f, float release = 1.0f) const
    {
        float level = 0.0f;
        for (const auto& c : cues_) {
            if (c.id != id || t < c.at || t > c.at + c.length + release)
                continue;
            const float in = attack > 0.0f ? std::clamp((t - c.at) / attack, 0.0f, 1.0f) : 1.0f;
            const float out = t <= c.at + c.length ? 1.0f : (release > 0.0f ? 1.0f - (t - c.at - c.length) / release : 0.0f);
            level = std::max(level, smooth(in) * smooth(std::clamp(out, 0.0f, 1.0f)));
        }
        return level;
    }

    /// Seconds since the latest start of `id` at or before t, or a negative
    /// value when it has not happened yet.
    [[nodiscard]] float since_cue(std::string_view id, float t) const
    {
        float since = -1.0f;
        for (const auto& c : cues_) {
            if (c.at > t)
                break;
            if (c.id == id)
                since = t - c.at;
        }
        return since;
    }

    struct Beat {
        long index = 0;          ///< beats since the song start (monotonic)
        float phase = 0.0f;      ///< 0..1 within the beat
        int in_bar = 0;          ///< 0 = downbeat
        float bar_phase = 0.0f;  ///< 0..1 within the bar
        float bpm = 120.0f;
    };

    [[nodiscard]] Beat beat_at(float t) const
    {
        long base = 0;
        for (size_t i = 0; i < tempo_.size(); ++i) {
            const auto& seg = tempo_[i];
            const float spb = 60.0f / std::max(1.0f, seg.bpm);
            const bool last = i + 1 == tempo_.size() || tempo_[i + 1].start > t;
            if (!last) {
                base += static_cast<long>(std::floor((tempo_[i + 1].start - seg.start) / spb + 0.5f));
                continue;
            }
            const float beats = (t - seg.start) / spb;
            const float whole = std::floor(beats);
            Beat b;
            b.bpm = seg.bpm;
            b.index = base + static_cast<long>(whole);
            b.phase = beats - whole;
            const int per_bar = std::max(1, seg.beats_per_bar);
            const long in_seg = static_cast<long>(whole);
            b.in_bar = static_cast<int>(((in_seg % per_bar) + per_bar) % per_bar);
            b.bar_phase = (static_cast<float>(b.in_bar) + b.phase) / static_cast<float>(per_bar);
            return b;
        }
        return {};
    }

private:
    static float smooth(float x)
    {
        x = std::clamp(x, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    }

    float duration_;
    std::vector<Section> sections_;
    std::vector<Cue> cues_;
    std::vector<TempoSegment> tempo_;
};

}  // namespace SongScenes
