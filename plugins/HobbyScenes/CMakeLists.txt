register_plugin(HobbyScenes
        matrix/HobbyScenes.cpp
        matrix/HobbyScenes.h
        matrix/scenes/AlpineLakeScene.cpp
        matrix/scenes/AlpineLakeScene.h
        matrix/scenes/Backdrop.h
        matrix/scenes/BalloonFestivalScene.cpp
        matrix/scenes/BalloonFestivalScene.h
        matrix/scenes/Draw.h
        matrix/scenes/FigureDraw.h
        matrix/scenes/HorseDraw.h
        matrix/scenes/HobbyScene.cpp
        matrix/scenes/HobbyScene.h
        matrix/scenes/HorseScenes.cpp
        matrix/scenes/HorseScenes.h
        matrix/scenes/HikingScenes.cpp
        matrix/scenes/HikingScenes.h
        matrix/scenes/LandscapeKit.h
        matrix/scenes/SkiingScene.cpp
        matrix/scenes/SkiingScene.h
        matrix/scenes/SoccerScene.cpp
        matrix/scenes/SoccerScene.h
        matrix/scenes/SportScenes.cpp
        matrix/scenes/SportScenes.h
        matrix/scenes/SceneryDraw.h
        matrix/scenes/SeasonScenes.cpp
        matrix/scenes/SeasonScenes.h
        matrix/scenes/RailwayViaductScene.cpp
        matrix/scenes/RailwayViaductScene.h
        matrix/scenes/RiverVillageScene.cpp
        matrix/scenes/RiverVillageScene.h
        matrix/scenes/GrowingTownScene.cpp
        matrix/scenes/GrowingTownScene.h
        matrix/scenes/TownPlan.h
        matrix/scenes/HarbourScene.cpp
        matrix/scenes/DesertDunesScene.cpp
        matrix/scenes/DesertDunesScene.h
        matrix/scenes/SpaceStationWindowScene.cpp
        matrix/scenes/BonsaiTerrariumScene.cpp
        matrix/scenes/BonsaiTerrariumScene.h
        matrix/scenes/SpaceStationWindowScene.h
        matrix/scenes/HarbourScene.h
        matrix/scenes/KoiPondScene.cpp
        matrix/scenes/KoiPondScene.h
        matrix/scenes/MurmurationScene.cpp
        matrix/scenes/MurmurationScene.h
        matrix/scenes/NewYearScene.cpp
        matrix/scenes/HalloweenScene.cpp
        matrix/scenes/HalloweenScene.h
        matrix/scenes/NewYearScene.h
        matrix/scenes/AllotmentScene.cpp
        matrix/scenes/AllotmentScene.h
        matrix/scenes/ActivityScenes.cpp
        matrix/scenes/ActivityScenes.h
        matrix/scenes/HolidayScenes.cpp
        matrix/scenes/HolidayScenes.h
)

if(ENABLE_EMULATOR)
    add_executable(horse_gait_loop_test tests/gait_loop.cpp)
    target_include_directories(horse_gait_loop_test PRIVATE ${CMAKE_SOURCE_DIR}/shared/matrix/include)
    add_test(NAME horse_gait_loop COMMAND horse_gait_loop_test)
    add_executable(town_plan_test tests/town_plan.cpp)
    target_include_directories(town_plan_test PRIVATE ${CMAKE_SOURCE_DIR}/shared/matrix/include)
    add_test(NAME town_plan COMMAND town_plan_test)
endif()
