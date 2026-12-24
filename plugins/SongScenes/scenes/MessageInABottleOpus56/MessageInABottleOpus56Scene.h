#pragma once

// "Message In A Bottle" as a short film: a castaway, the light he sends out in
// a bottle, and everyone who answers. Film paints any second of the song by
// itself; this scene feeds it the song position and puts it on the panel.

#include "../kit/SongScene.h"
#include "Film.h"

namespace SongScenes {

class MessageInABottleOpus56Scene final : public SongScene {
public:
    MessageInABottleOpus56Scene();
    void initialize(int width, int height) override;

protected:
    void paint(const SongFrame& frame) override;
    void describe(Scenes::SceneDescriptor& d) const override;

private:
    Miab56::Film film_;
    int film_w_ = 0, film_h_ = 0;
};

}  // namespace SongScenes
