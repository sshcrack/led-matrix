#pragma once

// "Black Hole Sun" as an animated film in a miniature suburb: a man with a red
// umbrella among smiling masks, a sun with a spot in it, and everything it
// takes. The film (Film.h) is a pure function of the song position, cut to
// timings measured in the recording (Track.h), so seeks and late joins land
// on the right frame and it needs no live audio.

#include "../kit/SongScene.h"
#include "Film.h"

namespace SongScenes {

class BlackHoleSunOpus56Scene final : public SongScene {
public:
    BlackHoleSunOpus56Scene();

protected:
    void paint(const SongFrame& frame) override;
    void describe(Scenes::SceneDescriptor& d) const override;

private:
    Suburb::Film film_;
    Suburb::Film::Pixels pixels_;
};

}  // namespace SongScenes
