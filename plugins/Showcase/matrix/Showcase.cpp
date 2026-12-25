#include "Showcase.h"

#include "../scenes/LaunchReelScene.h"
#include "shared/common/plugin_macros.h"

REGISTER_PLUGIN(Showcase, Showcase)

vector<std::unique_ptr<Plugins::SceneWrapper>> Showcase::create_scenes()
{
    vector<std::unique_ptr<Plugins::SceneWrapper>> created;
    created.push_back(std::make_unique<Scenes::LaunchReelSceneWrapper>());
    return created;
}
