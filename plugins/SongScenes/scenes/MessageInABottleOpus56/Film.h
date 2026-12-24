#pragma once

// The whole film: any second of the song, painted on its own.

#include "Engine.h"

namespace SongScenes::Miab56 {

class Film {
public:
    void resize(int w, int h);
    /// Paint the film at `t` seconds of the measured recording.
    void paint(float t);
    /// Finished picture, linear 0..1 per channel.
    [[nodiscard]] const Frame& frame() const { return now_; }

private:
    Frame now_, before_;
};

}  // namespace SongScenes::Miab56
