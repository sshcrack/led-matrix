#include "SongScenes.h"

#include "../scenes/BlackHoleSun/BlackHoleSunScene.h"
#include "../scenes/BlackHoleSunAstra/BlackHoleSunAstraScene.h"
#include "../scenes/BlackHoleSunOpus/BlackHoleSunOpusScene.h"
#include "../scenes/BlackHoleSunOpus56/BlackHoleSunOpus56Scene.h"
#include "../scenes/MessageInABottleOpus56/MessageInABottleOpus56Scene.h"

using namespace SongScenes;

REGISTER_PLUGIN(SongScenes, SongScenesPlugin)

vector<std::unique_ptr<SceneWrapper>> SongScenesPlugin::create_scenes()
{
    vector<std::unique_ptr<SceneWrapper>> created;
    created.push_back(std::make_unique<SongSceneWrapper<BlackHoleSunScene>>());
    created.push_back(std::make_unique<SongSceneWrapper<BlackHoleSunOpusScene>>());
    created.push_back(std::make_unique<SongSceneWrapper<BlackHoleSunAstraScene>>());
    created.push_back(std::make_unique<SongSceneWrapper<BlackHoleSunOpus56Scene>>());
    created.push_back(std::make_unique<SongSceneWrapper<MessageInABottleOpus56Scene>>());
    return created;
}
