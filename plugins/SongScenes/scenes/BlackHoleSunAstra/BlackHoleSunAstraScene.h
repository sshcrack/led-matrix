#pragma once

#include "../kit/SongScene.h"
#include "Film.h"

namespace SongScenes {
class BlackHoleSunAstraScene final : public SongScene {
public:
    BlackHoleSunAstraScene();

private:
    Astra::Print frame_;
    void paint(const SongFrame& frame) override;
    void describe(Scenes::SceneDescriptor& d) const override;
};
}  // namespace SongScenes
