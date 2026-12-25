#pragma once

#include <cmath>

#include "shared/matrix/Scene.h"

namespace Scenes {
// A filmed take can start a scene exactly on a downbeat. Only replace the beat
// trigger in that case, leaving the strength, spectrum and other events live.
struct BeatTiming {
    PropertyPointer<float> bpm = MAKE_PROPERTY_MINMAX("fixed_bpm", float, 0.0f, 0.0f, 200.0f);

    BeatTiming() { bpm->label("Fixed tempo").description("BPM from scene start. Zero follows the detected beat."); }

    [[nodiscard]] bool hit(const SceneFrameContext& frame, bool detected) const
    {
        const double rate = bpm->get() / 60.0;
        if (rate <= 0)
            return detected;
        const double now = frame.elapsed_seconds;
        return frame.frame_index == 1 || std::floor(now * rate) != std::floor((now - frame.delta_seconds) * rate);
    }
};
}  // namespace Scenes
