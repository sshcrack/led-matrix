#include "AmbientScenes.h"

#include "scenes/AuroraLakeScene.h"
#include "scenes/ClockScene.h"
#include "scenes/MetaBlobScene.h"
#include "scenes/NeonTunnelScene.h"
#include "scenes/PlanetaryVistaScene.h"
#include "scenes/RainScene.h"
#include "scenes/StarFieldScene.h"
#include "scenes/TidalAquariumScene.h"

using namespace Scenes;
using namespace AmbientScenes;

REGISTER_PLUGIN(AmbientScenes, AmbientPlugin)

vector<std::unique_ptr<SceneWrapper>> AmbientPlugin::create_scenes() {
    vector<std::unique_ptr<SceneWrapper>> created;
    created.push_back(std::make_unique<StarFieldSceneWrapper>());
    created.push_back(std::make_unique<MetaBlobSceneWrapper>());
    created.push_back(std::make_unique<ClockSceneWrapper>());
    created.push_back(std::make_unique<NeonTunnelSceneWrapper>());
    created.push_back(std::make_unique<RainSceneWrapper>());
    created.push_back(std::make_unique<AuroraLakeSceneWrapper>());
    created.push_back(std::make_unique<PlanetaryVistaSceneWrapper>());
    created.push_back(std::make_unique<TidalAquariumSceneWrapper>());
    return created;
}

vector<std::unique_ptr<ImageProviderWrapper> >
AmbientPlugin::create_image_providers() {
    return {};
}


AmbientPlugin::AmbientPlugin() = default;
