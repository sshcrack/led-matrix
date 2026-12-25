// Music scenes while the audio stream stops: calm picture, one request to be
// replaced, still alive for the transition. Also the beat clock.
#include <cmath>
#include <iostream>
#include <limits>

#include "kit/AudioRest.h"

namespace {
int failures = 0;
void check(bool ok, const char* what)
{
    if (!ok) {
        std::cerr << "FAIL: " << what << '\n';
        ++failures;
    }
}

AudioState::Snapshot snapshot(bool fresh)
{
    AudioState::Snapshot s;
    s.available = true;
    s.age_seconds = fresh ? 0.0f : 10.0f;
    s.spectrum.assign(8, 0.7f);
    s.features.fill(0.5f);
    return s;
}
}  // namespace

int main()
{
    {
        AudioKit::AudioRest rest;
        auto none = snapshot(false);
        rest.update(none, 0.02f);
        check(!rest.keep, "a scene that never had audio ends at once");
    }
    {
        AudioKit::AudioRest rest;
        auto playing = snapshot(true);
        check(rest.update(playing, 0.02f) && rest.keep && playing.spectrum[0] == 0.7f, "fresh audio passes through");
        int requests = 0, first = -1, last = -1;
        for (int i = 0; i < 500; ++i) {  // 10 s
            auto stale = snapshot(false);
            check(!rest.update(stale, 0.02f) && stale.spectrum[0] == 0.0f && stale.features[0] == 0.0f, "stale audio turns silent");
            if (!rest.keep && i < 300) {
                ++requests;
                first = i;
            }
            if (rest.keep)
                last = i;
        }
        check(requests == 1 && first >= 145 && first <= 155, "asks once to be replaced after three seconds");
        check(last > 300 && last < 400, "stays up for the transition, then ends");
        auto back = snapshot(true);
        check(rest.update(back, 0.02f) && rest.keep, "recovers when the audio returns");
    }
    {
        AudioKit::BeatClock clock;
        auto unlocked = snapshot(true);
        unlocked.set(AudioProtocol::Feature::Bpm, std::numeric_limits<float>::quiet_NaN());
        unlocked.set(AudioProtocol::Feature::BeatPhase, std::numeric_limits<float>::quiet_NaN());
        for (int i = 0; i < 50; ++i) clock.update(unlocked, 0.02f);
        check(std::isfinite(clock.beats) && clock.beats > 1.0, "runs without a tempo");
        double time = 0.0, before = clock.beats;
        bool forward = true;
        for (int i = 0; i < 500; ++i) {
            time += 0.02;
            auto locked = snapshot(true);
            locked.set(AudioProtocol::Feature::Bpm, 120.0f);
            locked.set(AudioProtocol::Feature::BeatPhase, static_cast<float>(std::fmod(time * 2.0, 1.0)));
            locked.set(AudioProtocol::Feature::BeatConfidence, 0.9f);
            clock.update(locked, 0.02f);
            forward &= clock.beats >= before;
            before = clock.beats;
        }
        check(forward, "never runs backwards");
        check(std::fabs(std::remainder(clock.beats - time * 2.0, 1.0)) < 0.05, "settles on the beat");
    }
    if (failures == 0)
        std::cout << "audio_rest_smoke passed\n";
    return failures == 0 ? 0 : 1;
}
