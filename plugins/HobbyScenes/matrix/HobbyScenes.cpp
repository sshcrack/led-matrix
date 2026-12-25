#include "HobbyScenes.h"

#include "scenes/ActivityScenes.h"
#include "scenes/AllotmentScene.h"
#include "scenes/AlpineLakeScene.h"
#include "scenes/BalloonFestivalScene.h"
#include "scenes/BonsaiTerrariumScene.h"
#include "scenes/DesertDunesScene.h"
#include "scenes/GrowingTownScene.h"
#include "scenes/HalloweenScene.h"
#include "scenes/HarbourScene.h"
#include "scenes/HikingScenes.h"
#include "scenes/HolidayScenes.h"
#include "scenes/HorseScenes.h"
#include "scenes/KoiPondScene.h"
#include "scenes/MurmurationScene.h"
#include "scenes/NewYearScene.h"
#include "scenes/RailwayViaductScene.h"
#include "scenes/RiverVillageScene.h"
#include "scenes/SeasonScenes.h"
#include "scenes/SkiingScene.h"
#include "scenes/SoccerScene.h"
#include "scenes/SpaceStationWindowScene.h"
#include "scenes/SportScenes.h"

using namespace Hobbies;

REGISTER_PLUGIN(HobbyScenes, HobbyPlugin)

vector<std::unique_ptr<SceneWrapper>> HobbyPlugin::create_scenes()
{
    vector<std::unique_ptr<SceneWrapper>> wrappers;
    wrappers.push_back(std::make_unique<HobbySceneWrapper<SunsetGallopScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<MistyHerdScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<RidgeTrailScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<SummitNightScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<AlpineLakeScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<BasketballScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<SoccerScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<ForestPathScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<CottageScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<RailwayViaductScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<RiverVillageScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<BalloonFestivalScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<HarbourScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<GrowingTownScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<DesertDunesScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<SpaceStationWindowScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<BonsaiTerrariumScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<KoiPondScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<MurmurationScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<AllotmentScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<CyclingScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<SkiingScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<ChristmasMarketScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<ChristmasSleighScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<NewYearRooftopScene>>());
    wrappers.push_back(std::make_unique<HobbySceneWrapper<HalloweenLaneScene>>());
    return wrappers;
}

vector<std::unique_ptr<ImageProviderWrapper>> HobbyPlugin::create_image_providers() { return {}; }

std::optional<string> HobbyPlugin::before_server_init()
{
    publish_town(host_config());
    return std::nullopt;
}

HobbyPlugin::HobbyPlugin() = default;
