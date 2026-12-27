register_plugin(SpotifyScenes
        matrix/SpotifyPreviewProvider.cpp
        matrix/SpotifyPreviewProvider.h
        matrix/SpotifyScenes.cpp
        matrix/SpotifyScenes.h
        scenes/CoverOnlyRoom.cpp
        scenes/CoverOnlyScene.cpp
        scenes/CoverOnlyScene.h
        scenes/CoverEqualizerScene.cpp
        scenes/CoverEqualizerScene.h
        scenes/HalftoneScene.cpp
        scenes/HalftoneScene.h
        scenes/SpotifyArtworkScene.cpp
        scenes/SpotifyArtworkScene.h
        scenes/VinylScene.cpp
        scenes/VinylScene.h
        matrix/manager/shared_spotify.cpp
        matrix/manager/shared_spotify.h
        matrix/manager/song_bpm_getter.cpp
        matrix/manager/song_bpm_getter.h
        matrix/manager/tempo_lookup.cpp
        matrix/manager/tempo_lookup.h
        matrix/manager/genre_lookup.cpp
        matrix/manager/genre_lookup.h
        matrix/manager/spotify.cpp
        matrix/manager/spotify.h
        matrix/manager/state.cpp
        matrix/manager/state.h
        matrix/manager/track.cpp
        matrix/manager/track.h
)

if(NOT ENABLE_DESKTOP)
        # Curl
        find_package(CURL REQUIRED)
        include_directories(${CURL_INCLUDE_DIR})
        target_link_libraries(SpotifyScenes PRIVATE ${CURL_LIBRARIES})


        # HTTP Requests

        find_package(cpr CONFIG REQUIRED)
        target_link_libraries(SpotifyScenes PRIVATE cpr::cpr)
endif()

if(TARGET SpotifyScenesSceneWorker)
        find_package(CURL REQUIRED)
        find_package(cpr CONFIG REQUIRED)
        target_link_libraries(SpotifyScenesSceneWorker PRIVATE ${CURL_LIBRARIES} cpr::cpr)
endif()
