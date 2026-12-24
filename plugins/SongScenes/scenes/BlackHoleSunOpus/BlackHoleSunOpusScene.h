#pragma once

// "Black Hole Sun" (Soundgarden), an independent second take on the song's
// music video (docs/SONG_SCENES.md). It follows a boy in a yellow raincoat
// through a sick suburban summer where everyone wears a grinning mask: he
// wakes, hides, watches the sun rot, takes his mask off under the black sun,
// falls through it during the solo and finally drifts into it while the
// world spirals in; the video closes on his eye shutting.

#include "../kit/SongScene.h"

namespace SongScenes {

class BlackHoleSunOpusScene final : public SongScene {
public:
    BlackHoleSunOpusScene();

    void initialize(int width, int height) override;

protected:
    void paint_shot(const SongFrame& frame, std::string_view shot, float local, float length, AudioKit::Buffer& target) override;
    void paint_transition(const SongFrame& frame, const ShotList::State& state, const AudioKit::Buffer& from, const AudioKit::Buffer& to,
                          AudioKit::Buffer& out) override;
    void describe(Scenes::SceneDescriptor& d) const override;

private:
    AudioKit::Buffer scratch_;  ///< post effects (heat shimmer, water) and clipped layers
};

}  // namespace SongScenes
