# Tests of the desktop build.
if(ENABLE_DESKTOP)
    add_executable(desktop_lid_power_smoke tests/desktop_lid_power_smoke.cpp)
    target_compile_features(desktop_lid_power_smoke PRIVATE cxx_std_23)
    add_test(NAME desktop_lid_power_smoke COMMAND desktop_lid_power_smoke)

    add_executable(desktop_stream_state_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/desktop_stream_state_smoke.cpp
    )
    target_compile_features(desktop_stream_state_smoke PRIVATE cxx_std_23)
    target_include_directories(desktop_stream_state_smoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/shared/desktop/include
        ${CMAKE_CURRENT_SOURCE_DIR}/shared/common/include
    )
    add_test(NAME desktop_stream_state_smoke COMMAND $<TARGET_FILE:desktop_stream_state_smoke>)

    # Desktop update paths (release parsing, matrix status, the refusal to install unverified packages) on fixtures.
    add_executable(desktop_update_release_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/desktop_update_release_smoke.cpp
    )
    target_compile_features(desktop_update_release_smoke PRIVATE cxx_std_23)
    target_link_libraries(desktop_update_release_smoke PRIVATE SharedToolsDesktop SharedToolsCommon)
    add_test(NAME desktop_update_release_smoke COMMAND $<TARGET_FILE:desktop_update_release_smoke>)
    if(WIN32)
        add_custom_command(TARGET desktop_update_release_smoke POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SharedToolsDesktop> $<TARGET_FILE_DIR:desktop_update_release_smoke>
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SharedToolsCommon> $<TARGET_FILE_DIR:desktop_update_release_smoke>
        )
    else()
        set_tests_properties(desktop_update_release_smoke PROPERTIES
            ENVIRONMENT "LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/shared/desktop:${CMAKE_BINARY_DIR}/shared/common:${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib")
    endif()

    add_executable(ytdlp_policy_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ytdlp_policy_smoke.cpp
    )
    target_compile_features(ytdlp_policy_smoke PRIVATE cxx_std_23)
    target_link_libraries(ytdlp_policy_smoke PRIVATE SharedToolsDesktop SharedToolsCommon)
    add_test(NAME ytdlp_policy_smoke COMMAND $<TARGET_FILE:ytdlp_policy_smoke>)
    if(WIN32)
        add_custom_command(TARGET ytdlp_policy_smoke POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SharedToolsDesktop> $<TARGET_FILE_DIR:ytdlp_policy_smoke>
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SharedToolsCommon> $<TARGET_FILE_DIR:ytdlp_policy_smoke>
        )
    else()
        set_tests_properties(ytdlp_policy_smoke PROPERTIES
            ENVIRONMENT "LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/shared/desktop:${CMAKE_BINARY_DIR}/shared/common:${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib")
    endif()

    add_executable(video_stream_stop_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/video_stream_stop_smoke.cpp
    )
    target_compile_features(video_stream_stop_smoke PRIVATE cxx_std_23)
    target_link_libraries(video_stream_stop_smoke PRIVATE SharedToolsDesktop SharedToolsCommon)
    add_test(NAME video_stream_stop_smoke COMMAND $<TARGET_FILE:video_stream_stop_smoke>)
    if(WIN32)
        add_custom_command(TARGET video_stream_stop_smoke POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SharedToolsDesktop> $<TARGET_FILE_DIR:video_stream_stop_smoke>
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SharedToolsCommon> $<TARGET_FILE_DIR:video_stream_stop_smoke>
        )
    else()
        set_tests_properties(video_stream_stop_smoke PROPERTIES
            ENVIRONMENT "LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/shared/desktop:${CMAKE_BINARY_DIR}/shared/common:${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib")
    endif()

    if(NOT WIN32)
        foreach(video_test IN ITEMS video_startup_smoke video_switch_integration video_buffering_integration)
            add_executable(${video_test} tests/${video_test}.cpp)
            target_compile_features(${video_test} PRIVATE cxx_std_23)
            target_compile_definitions(${video_test} PRIVATE PLUGIN_NAME="Video")
            target_include_directories(${video_test} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
            target_link_libraries(${video_test} PRIVATE Video SharedToolsDesktop SharedToolsCommon)
            add_test(NAME ${video_test} COMMAND $<TARGET_FILE:${video_test}>)
            set_tests_properties(${video_test} PROPERTIES TIMEOUT 30
                ENVIRONMENT "LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/plugins/Video:${CMAKE_BINARY_DIR}/shared/desktop:${CMAKE_BINARY_DIR}/shared/common:${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib")
        endforeach()
    endif()

    add_executable(spotify_mv_stop_latency_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/spotify_mv_stop_latency_smoke.cpp
    )
    target_compile_features(spotify_mv_stop_latency_smoke PRIVATE cxx_std_23)
    target_compile_definitions(spotify_mv_stop_latency_smoke PRIVATE PLUGIN_NAME="SpotifyMV")
    target_include_directories(spotify_mv_stop_latency_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(spotify_mv_stop_latency_smoke PRIVATE SpotifyMV SharedToolsDesktop SharedToolsCommon)
    add_test(NAME spotify_mv_stop_latency_smoke COMMAND $<TARGET_FILE:spotify_mv_stop_latency_smoke>)
    if(NOT WIN32)
        set_tests_properties(spotify_mv_stop_latency_smoke PROPERTIES
            ENVIRONMENT "LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/plugins/SpotifyMV:${CMAKE_BINARY_DIR}/shared/desktop:${CMAKE_BINARY_DIR}/shared/common:${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib")
    endif()

    # End-to-end SpotifyMV producer flows (track change, skip-and-return,
    # rapid skips, failures, stop, cache, producer handover) with fake
    # yt-dlp/ffmpeg scripts on PATH.
    add_executable(spotify_mv_flow_integration
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/spotify_mv_flow_integration.cpp
    )
    target_compile_features(spotify_mv_flow_integration PRIVATE cxx_std_23)
    target_compile_definitions(spotify_mv_flow_integration PRIVATE PLUGIN_NAME="SpotifyMV")
    target_include_directories(spotify_mv_flow_integration PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(spotify_mv_flow_integration PRIVATE SpotifyMV SharedToolsDesktop SharedToolsCommon)
    add_test(NAME spotify_mv_flow_integration COMMAND $<TARGET_FILE:spotify_mv_flow_integration>)
    set_tests_properties(spotify_mv_flow_integration PROPERTIES TIMEOUT 120)
    if(NOT WIN32)
        set_tests_properties(spotify_mv_flow_integration PROPERTIES
            ENVIRONMENT "LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/plugins/SpotifyMV:${CMAKE_BINARY_DIR}/shared/desktop:${CMAKE_BINARY_DIR}/shared/common:${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib")
    endif()

    add_executable(websocket_plugin_dispatch_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/websocket_plugin_dispatch_smoke.cpp
    )
    target_compile_features(websocket_plugin_dispatch_smoke PRIVATE cxx_std_23)
    find_package(spdlog CONFIG REQUIRED)
    target_link_libraries(websocket_plugin_dispatch_smoke PRIVATE SharedToolsDesktop SharedToolsCommon spdlog::spdlog)
    add_dependencies(websocket_plugin_dispatch_smoke SpotifyMV)
    add_test(NAME websocket_plugin_dispatch_smoke COMMAND $<TARGET_FILE:websocket_plugin_dispatch_smoke>)
    if(NOT WIN32)
        set_tests_properties(websocket_plugin_dispatch_smoke PROPERTIES
            ENVIRONMENT "PLUGIN_DIR=${CMAKE_BINARY_DIR}/plugins;LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/shared/desktop:${CMAKE_BINARY_DIR}/shared/common:${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib")
    endif()

    # Shutdown / lifetime regressions of the shared desktop layer (WebSocket
    # client vs plugin threads, engine url, child descriptor inheritance).
    # Most informative under desktop-linux-tsan / desktop-linux-asan.
    add_executable(desktop_threading_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/desktop_threading_smoke.cpp
    )
    target_compile_features(desktop_threading_smoke PRIVATE cxx_std_23)
    find_package(spdlog CONFIG REQUIRED)
    target_link_libraries(desktop_threading_smoke PRIVATE SharedToolsDesktop SharedToolsCommon spdlog::spdlog)
    add_test(NAME desktop_threading_smoke COMMAND $<TARGET_FILE:desktop_threading_smoke>)
    set_tests_properties(desktop_threading_smoke PROPERTIES TIMEOUT 120)
    if(WIN32)
        add_custom_command(TARGET desktop_threading_smoke POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SharedToolsDesktop> $<TARGET_FILE_DIR:desktop_threading_smoke>
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SharedToolsCommon> $<TARGET_FILE_DIR:desktop_threading_smoke>
        )
    else()
        set_tests_properties(desktop_threading_smoke PROPERTIES
            ENVIRONMENT "LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/shared/desktop:${CMAKE_BINARY_DIR}/shared/common:${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib")
    endif()
endif()
