# Tests of the emulator build, which CI runs in full.
if(ENABLE_EMULATOR)
    enable_testing()
    set(PREVIEW_TEST_ENV
        "PLUGIN_DIR=${CMAKE_BINARY_DIR}/plugins"
        # Font plugins resolve fonts next to their DSO, which only exists in
        # the install tree. Their before_server_init() failure is fatal.
        "COUNTDOWN_FONT_DIRECTORY=${RPI_RGB_LED_MATRIX_FONTS_DIR}"
        "WEATHER_FONT_DIRECTORY=${RPI_RGB_LED_MATRIX_FONTS_DIR}"
        "LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/shared/matrix:${CMAKE_BINARY_DIR}/shared/common:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib"
    )
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    if(UNIX)
        add_test(NAME release_artifacts_test COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_artifacts_test.py)
        add_test(NAME split_debug_symbols_test COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/split_debug_symbols_test.py ${CMAKE_COMMAND}
            ${CMAKE_CURRENT_SOURCE_DIR}/cmake/split_debug_symbols.cmake
            ${CMAKE_OBJCOPY} ${CMAKE_READELF} ${CMAKE_CXX_COMPILER})
        add_test(NAME update_transaction_test COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/update_transaction_test.py
            ${CMAKE_CURRENT_SOURCE_DIR}/scripts/update_service.sh
            ${CMAKE_CURRENT_SOURCE_DIR}/scripts/launcher.sh)
        set_tests_properties(update_transaction_test PROPERTIES TIMEOUT 90)
        add_test(NAME apply_hardware_test COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/apply_hardware_test.py
            ${CMAKE_CURRENT_SOURCE_DIR}/scripts/apply_hardware.sh)
        set_tests_properties(apply_hardware_test PROPERTIES TIMEOUT 60)
        add_test(NAME recovery_action_test COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/recovery_action_test.py
            ${CMAKE_CURRENT_SOURCE_DIR}/scripts/recovery_action.sh)
        set_tests_properties(recovery_action_test PROPERTIES TIMEOUT 60)
        # GET only reads (#140): runs the installed daemon, so install first;
        # skipped (77) without an install tree. Serial: it owns the install
        # tree's config.json.
        add_test(NAME route_methods_test COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/route_methods_test.py --install ${CMAKE_INSTALL_PREFIX})
        set_tests_properties(route_methods_test PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE SKIP_RETURN_CODE 77)
    endif()
    add_executable(video_scene_switch_integration tests/video_scene_switch_integration.cpp)
    target_compile_features(video_scene_switch_integration PRIVATE cxx_std_23)
    target_compile_definitions(video_scene_switch_integration PRIVATE ENABLE_EMULATOR PLUGIN_NAME="Video")
    target_include_directories(video_scene_switch_integration PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(video_scene_switch_integration PRIVATE Video SharedToolsMatrix SharedToolsCommon
        rpi_rgb_led_matrix::rpi-rgb-led-matrix spdlog::spdlog fmt::fmt PkgConfig::GraphicsMagick)
    add_test(NAME video_scene_switch_integration COMMAND video_scene_switch_integration)
    set_tests_properties(video_scene_switch_integration PROPERTIES ENVIRONMENT
        "PLUGIN_DIR=${CMAKE_BINARY_DIR}/plugins;LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/plugins/Video:${CMAKE_BINARY_DIR}/shared/matrix:${CMAKE_BINARY_DIR}/shared/common:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib")

    # A power cut must neither lose an acknowledged config save nor keep the
    # daemon from starting with a damaged config.json (#217).
    add_executable(main_config_recovery_smoke tests/main_config_recovery_smoke.cpp)
    target_compile_features(main_config_recovery_smoke PRIVATE cxx_std_23)
    target_link_libraries(main_config_recovery_smoke PRIVATE SharedToolsMatrix SharedToolsCommon
        rpi_rgb_led_matrix::rpi-rgb-led-matrix spdlog::spdlog fmt::fmt PkgConfig::GraphicsMagick)
    add_test(NAME main_config_recovery_smoke COMMAND main_config_recovery_smoke)
    set_tests_properties(main_config_recovery_smoke PROPERTIES ENVIRONMENT
        "LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/shared/matrix:${CMAKE_BINARY_DIR}/shared/common:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib")

    add_executable(ambiance_packs_smoke tests/ambiance_packs_smoke.cpp)
    target_compile_features(ambiance_packs_smoke PRIVATE cxx_std_23)
    target_link_libraries(ambiance_packs_smoke PRIVATE SharedToolsMatrix SharedToolsCommon
        rpi_rgb_led_matrix::rpi-rgb-led-matrix spdlog::spdlog fmt::fmt PkgConfig::GraphicsMagick)
    if(MATRIX_PLUGIN_TARGETS)
        add_dependencies(ambiance_packs_smoke ${MATRIX_PLUGIN_TARGETS})
    endif()
    add_test(NAME ambiance_packs_smoke COMMAND ambiance_packs_smoke)
    set_tests_properties(ambiance_packs_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(spotify_cover_lifecycle_smoke
        tests/spotify_cover_lifecycle_smoke.cpp
        plugins/SpotifyScenes/scenes/CoverOnlyScene.cpp
        plugins/SpotifyScenes/scenes/CoverOnlyRoom.cpp
        plugins/SpotifyScenes/scenes/SpotifyArtworkScene.cpp
        plugins/SpotifyScenes/matrix/manager/state.cpp
        plugins/SpotifyScenes/matrix/manager/track.cpp)
    target_compile_features(spotify_cover_lifecycle_smoke PRIVATE cxx_std_23)
    target_include_directories(spotify_cover_lifecycle_smoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/plugins/SpotifyScenes)
    target_link_libraries(spotify_cover_lifecycle_smoke PRIVATE SharedToolsMatrix SharedToolsCommon
        rpi_rgb_led_matrix::rpi-rgb-led-matrix spdlog::spdlog fmt::fmt PkgConfig::GraphicsMagick)
    add_test(NAME spotify_cover_lifecycle_smoke COMMAND spotify_cover_lifecycle_smoke)
    set_tests_properties(spotify_cover_lifecycle_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}" TIMEOUT 20)

    add_executable(media_fetch_probe tests/media_fetch_probe.cpp)
    target_compile_features(media_fetch_probe PRIVATE cxx_std_23)
    target_link_libraries(media_fetch_probe PRIVATE SharedToolsMatrix PkgConfig::GraphicsMagick)
    add_test(NAME media_fetch_smoke COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/media_fetch_smoke.py $<TARGET_FILE:media_fetch_probe>)
    set_tests_properties(media_fetch_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}" TIMEOUT 30)

    add_executable(media_utilities_smoke tests/media_utilities_smoke.cpp)
    target_compile_features(media_utilities_smoke PRIVATE cxx_std_23)
    target_link_libraries(media_utilities_smoke PRIVATE SharedToolsMatrix
        rpi_rgb_led_matrix::rpi-rgb-led-matrix PkgConfig::GraphicsMagick)
    add_test(NAME media_utilities_smoke COMMAND media_utilities_smoke)
    set_tests_properties(media_utilities_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(live_frame_snapshot_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/live_frame_snapshot_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/LiveFrameSnapshot.cpp
    )
    target_compile_features(live_frame_snapshot_smoke PRIVATE cxx_std_23)
    target_include_directories(live_frame_snapshot_smoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix
    )
    target_link_libraries(live_frame_snapshot_smoke PRIVATE
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
    )
    add_test(NAME live_frame_snapshot_smoke COMMAND $<TARGET_FILE:live_frame_snapshot_smoke>)
    set_tests_properties(live_frame_snapshot_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(brightness_schedule_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/brightness_schedule_smoke.cpp
    )
    target_compile_features(brightness_schedule_smoke PRIVATE cxx_std_23)
    target_link_libraries(brightness_schedule_smoke PRIVATE SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json magic_enum::magic_enum fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick)
    add_test(NAME brightness_schedule_smoke COMMAND $<TARGET_FILE:brightness_schedule_smoke>)
    set_tests_properties(brightness_schedule_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(environment_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/environment_smoke.cpp
    )
    target_compile_features(environment_smoke PRIVATE cxx_std_23)
    target_link_libraries(environment_smoke PRIVATE SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json magic_enum::magic_enum fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick)
    add_test(NAME environment_smoke COMMAND $<TARGET_FILE:environment_smoke>)
    set_tests_properties(environment_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    # Live-network probe (real Open-Meteo/Deezer/GitHub requests). Skipped unless
    # LED_MATRIX_NETWORK_TESTS=1: `LED_MATRIX_NETWORK_TESTS=1 ctest -L network`.
    add_executable(network_paths_probe
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/network_paths_probe.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/plugins/SpotifyScenes/matrix/manager/genre_lookup.cpp
    )
    target_compile_features(network_paths_probe PRIVATE cxx_std_23)
    target_include_directories(network_paths_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(network_paths_probe PRIVATE SharedToolsCommon SharedToolsMatrix cpr::cpr nlohmann_json::nlohmann_json magic_enum::magic_enum fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick)
    add_test(NAME network_paths_probe COMMAND $<TARGET_FILE:network_paths_probe>)
    set_tests_properties(network_paths_probe PROPERTIES
        ENVIRONMENT "${PREVIEW_TEST_ENV}" LABELS network SKIP_RETURN_CODE 77 TIMEOUT 300)

    # Config saves must not restart playback; only PlaybackControl intents do (#197).
    add_executable(playback_control_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/playback_control_smoke.cpp
    )
    target_compile_features(playback_control_smoke PRIVATE cxx_std_23)
    target_link_libraries(playback_control_smoke PRIVATE SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json spdlog::spdlog PkgConfig::GraphicsMagick)
    add_test(NAME playback_control_smoke COMMAND $<TARGET_FILE:playback_control_smoke>)
    set_tests_properties(playback_control_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(halo_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/halo_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/halo_service.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/mini_uart.cpp
    )
    target_compile_features(halo_smoke PRIVATE cxx_std_23)
    target_include_directories(halo_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(halo_smoke PRIVATE SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick)
    add_test(NAME halo_smoke COMMAND $<TARGET_FILE:halo_smoke>)
    set_tests_properties(halo_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    # Home detection: network tables, home/away decision, service and power state.
    add_executable(presence_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/presence_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/presence/network.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/presence/presence_service.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/presence/tracker.cpp)
    target_compile_features(presence_smoke PRIVATE cxx_std_23)
    target_include_directories(presence_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(presence_smoke PRIVATE SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick)
    add_test(NAME presence_smoke COMMAND $<TARGET_FILE:presence_smoke>)
    set_tests_properties(presence_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    # Scene halo layers through the renderer, transitions, frame sink and sender (#341).
    add_executable(halo_scene_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/halo_scene_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/FrameSink.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneRenderer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/TransitionEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/DesktopHandoff.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/LiveFrameSnapshot.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/halo_service.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/mini_uart.cpp
    )
    target_compile_features(halo_scene_smoke PRIVATE cxx_std_23)
    target_compile_definitions(halo_scene_smoke PRIVATE ENABLE_EMULATOR)
    target_include_directories(halo_scene_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(halo_scene_smoke PRIVATE SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick)
    add_test(NAME halo_scene_smoke COMMAND $<TARGET_FILE:halo_scene_smoke>)
    set_tests_properties(halo_scene_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(update_release_parse_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/update_release_parse_smoke.cpp
    )
    target_compile_features(update_release_parse_smoke PRIVATE cxx_std_23)
    target_link_libraries(update_release_parse_smoke PRIVATE SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json magic_enum::magic_enum fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick)
    add_test(NAME update_release_parse_smoke COMMAND $<TARGET_FILE:update_release_parse_smoke>)
    set_tests_properties(update_release_parse_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(releases_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/releases_smoke.cpp
    )
    target_compile_features(releases_smoke PRIVATE cxx_std_23)
    target_link_libraries(releases_smoke PRIVATE SharedToolsCommon nlohmann_json::nlohmann_json spdlog::spdlog)
    add_test(NAME releases_smoke COMMAND $<TARGET_FILE:releases_smoke>)
    set_tests_properties(releases_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(recovery_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/recovery_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/recovery/recovery_state.cpp
    )
    target_compile_features(recovery_smoke PRIVATE cxx_std_23)
    target_include_directories(recovery_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(recovery_smoke PRIVATE nlohmann_json::nlohmann_json)
    add_test(NAME recovery_smoke COMMAND $<TARGET_FILE:recovery_smoke>)

    add_executable(panel_options_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/panel_options_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/hardware/panel_options.cpp
    )
    target_compile_features(panel_options_smoke PRIVATE cxx_std_23)
    target_include_directories(panel_options_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(panel_options_smoke PRIVATE rpi_rgb_led_matrix::rpi-rgb-led-matrix nlohmann_json::nlohmann_json)
    add_test(NAME panel_options_smoke COMMAND $<TARGET_FILE:panel_options_smoke>)
    set_tests_properties(panel_options_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(playback_watchdog_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/playback_watchdog_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/playback_watchdog.cpp
    )
    target_compile_features(playback_watchdog_smoke PRIVATE cxx_std_23)
    target_include_directories(playback_watchdog_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(playback_watchdog_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix nlohmann_json::nlohmann_json spdlog::spdlog fmt::fmt PkgConfig::GraphicsMagick
    )
    target_link_options(playback_watchdog_smoke PRIVATE -rdynamic)
    add_test(NAME playback_watchdog_smoke COMMAND $<TARGET_FILE:playback_watchdog_smoke>)
    set_tests_properties(playback_watchdog_smoke PROPERTIES TIMEOUT 60 ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(refresh_monitor_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/refresh_monitor_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/refresh_monitor.cpp
    )
    target_compile_features(refresh_monitor_smoke PRIVATE cxx_std_23)
    target_include_directories(refresh_monitor_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(refresh_monitor_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix nlohmann_json::nlohmann_json spdlog::spdlog fmt::fmt PkgConfig::GraphicsMagick
    )
    add_test(NAME refresh_monitor_smoke COMMAND $<TARGET_FILE:refresh_monitor_smoke>)
    set_tests_properties(refresh_monitor_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(request_guard_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/request_guard_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/server/request_guard.cpp
    )
    target_compile_features(request_guard_smoke PRIVATE cxx_std_23)
    target_include_directories(request_guard_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(request_guard_smoke PRIVATE SharedToolsCommon SharedToolsMatrix restinio::restinio spdlog::spdlog PkgConfig::GraphicsMagick)
    add_test(NAME request_guard_smoke COMMAND $<TARGET_FILE:request_guard_smoke>)
    set_tests_properties(request_guard_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(pkce_smoke ${CMAKE_CURRENT_SOURCE_DIR}/tests/pkce_smoke.cpp)
    target_compile_features(pkce_smoke PRIVATE cxx_std_23)
    target_include_directories(pkce_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/plugins/SpotifyScenes/matrix)
    target_include_directories(pkce_smoke SYSTEM PRIVATE ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include)
    add_test(NAME pkce_smoke COMMAND $<TARGET_FILE:pkce_smoke>)

    add_executable(spotify_login_attempt_smoke ${CMAKE_CURRENT_SOURCE_DIR}/tests/spotify_login_attempt_smoke.cpp)
    target_compile_features(spotify_login_attempt_smoke PRIVATE cxx_std_23)
    target_include_directories(spotify_login_attempt_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/plugins/SpotifyScenes/matrix)
    add_test(NAME spotify_login_attempt_smoke COMMAND $<TARGET_FILE:spotify_login_attempt_smoke>)

    add_executable(property_compat_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/property_compat_smoke.cpp
    )
    target_compile_features(property_compat_smoke PRIVATE cxx_std_23)
    target_link_libraries(property_compat_smoke PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        nlohmann_json::nlohmann_json
        magic_enum::magic_enum
        fmt::fmt
        spdlog::spdlog
        PkgConfig::GraphicsMagick
    )
    add_test(NAME property_compat_smoke COMMAND $<TARGET_FILE:property_compat_smoke>)
    set_tests_properties(property_compat_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(desktop_producer_ownership_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/desktop_producer_ownership_smoke.cpp
    )
    target_compile_features(desktop_producer_ownership_smoke PRIVATE cxx_std_23)
    target_link_libraries(desktop_producer_ownership_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix restinio::restinio
        nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick
    )
    add_test(NAME desktop_producer_ownership_smoke COMMAND $<TARGET_FILE:desktop_producer_ownership_smoke>)
    set_tests_properties(desktop_producer_ownership_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(plugin_lifecycle_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/plugin_lifecycle_smoke.cpp
    )
    target_compile_features(plugin_lifecycle_smoke PRIVATE cxx_std_23)
    target_link_libraries(plugin_lifecycle_smoke PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        nlohmann_json::nlohmann_json
        fmt::fmt
        spdlog::spdlog
        PkgConfig::GraphicsMagick
    )
    add_test(NAME plugin_lifecycle_smoke COMMAND $<TARGET_FILE:plugin_lifecycle_smoke>)
    set_tests_properties(plugin_lifecycle_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(scene_load_failure_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scene_load_failure_smoke.cpp
    )
    target_compile_features(scene_load_failure_smoke PRIVATE cxx_std_23)
    target_link_libraries(scene_load_failure_smoke PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        nlohmann_json::nlohmann_json
        fmt::fmt
        spdlog::spdlog
        PkgConfig::GraphicsMagick
    )
    add_test(NAME scene_load_failure_smoke COMMAND $<TARGET_FILE:scene_load_failure_smoke>)
    set_tests_properties(scene_load_failure_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(runtime_inputs_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_inputs_smoke.cpp
    )
    target_compile_features(runtime_inputs_smoke PRIVATE cxx_std_23)
    target_link_libraries(runtime_inputs_smoke PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        nlohmann_json::nlohmann_json
        fmt::fmt
        spdlog::spdlog
        PkgConfig::GraphicsMagick
    )
    add_test(NAME runtime_inputs_smoke COMMAND $<TARGET_FILE:runtime_inputs_smoke>)
    set_tests_properties(runtime_inputs_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(spotify_progress_interpolation_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/spotify_progress_interpolation_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/plugins/SpotifyScenes/matrix/manager/state.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/plugins/SpotifyScenes/matrix/manager/track.cpp
    )
    target_compile_features(spotify_progress_interpolation_smoke PRIVATE cxx_std_23)
    target_include_directories(spotify_progress_interpolation_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(spotify_progress_interpolation_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json PkgConfig::GraphicsMagick
    )
    add_test(NAME spotify_progress_interpolation_smoke COMMAND $<TARGET_FILE:spotify_progress_interpolation_smoke>)
    set_tests_properties(spotify_progress_interpolation_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(spotify_mv_runtime_ready_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/spotify_mv_runtime_ready_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirector.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorContext.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorRanking.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorSwitching.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorDiagnostics.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/VisualJourney.cpp
    )
    target_compile_features(spotify_mv_runtime_ready_smoke PRIVATE cxx_std_23)
    target_include_directories(spotify_mv_runtime_ready_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(spotify_mv_runtime_ready_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix nlohmann_json::nlohmann_json
        fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick ${CMAKE_DL_LIBS}
    )
    if(MATRIX_PLUGIN_TARGETS)
        add_dependencies(spotify_mv_runtime_ready_smoke ${MATRIX_PLUGIN_TARGETS})
    endif()
    add_test(NAME spotify_mv_runtime_ready_smoke COMMAND $<TARGET_FILE:spotify_mv_runtime_ready_smoke>)
    set_tests_properties(spotify_mv_runtime_ready_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(transition_planner_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/transition_planner_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/TransitionPlanner.cpp
    )
    target_compile_features(transition_planner_smoke PRIVATE cxx_std_23)
    target_include_directories(transition_planner_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(transition_planner_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick
    )
    add_test(NAME transition_planner_smoke COMMAND $<TARGET_FILE:transition_planner_smoke>)
    set_tests_properties(transition_planner_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(audio_rest_smoke ${CMAKE_CURRENT_SOURCE_DIR}/tests/audio_rest_smoke.cpp)
    target_compile_features(audio_rest_smoke PRIVATE cxx_std_23)
    target_include_directories(audio_rest_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/plugins/AudioVisualizer/scenes)
    target_link_libraries(audio_rest_smoke PRIVATE SharedToolsCommon SharedToolsMatrix)
    add_test(NAME audio_rest_smoke COMMAND $<TARGET_FILE:audio_rest_smoke>)
    set_tests_properties(audio_rest_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(section_tracker_smoke ${CMAKE_CURRENT_SOURCE_DIR}/tests/section_tracker_smoke.cpp)
    target_compile_features(section_tracker_smoke PRIVATE cxx_std_23)
    add_test(NAME section_tracker_smoke COMMAND $<TARGET_FILE:section_tracker_smoke>)

    add_executable(canvas_coordinator_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/canvas_coordinator_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/canvas.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/Programme.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneLabRuntime.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneScheduler.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/TransitionPlanner.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirector.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorContext.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorRanking.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorSwitching.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorDiagnostics.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/VisualJourney.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/FrameSink.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneRenderer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/TransitionEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/DesktopHandoff.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/LiveFrameSnapshot.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/halo_service.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/mini_uart.cpp
    )
    target_compile_features(canvas_coordinator_smoke PRIVATE cxx_std_23)
    target_compile_definitions(canvas_coordinator_smoke PRIVATE ENABLE_EMULATOR)
    target_include_directories(canvas_coordinator_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(canvas_coordinator_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix nlohmann_json::nlohmann_json
        spdlog::spdlog fmt::fmt PkgConfig::GraphicsMagick ${CMAKE_DL_LIBS}
    )
    add_test(NAME canvas_coordinator_smoke COMMAND $<TARGET_FILE:canvas_coordinator_smoke>)
    set_tests_properties(canvas_coordinator_smoke PROPERTIES TIMEOUT 60 ENVIRONMENT "${PREVIEW_TEST_ENV}")

    # Offline Automatic Director simulation against recorded music analysis
    # (tests/audio_analysis_dump output). Not a CTest: a judging tool.
    add_executable(director_music_sim
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/director_music_sim.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/Programme.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneLabRuntime.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneScheduler.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/TransitionPlanner.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirector.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorContext.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorRanking.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorSwitching.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorDiagnostics.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/VisualJourney.cpp
    )
    target_compile_features(director_music_sim PRIVATE cxx_std_23)
    target_include_directories(director_music_sim PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(director_music_sim PRIVATE
        SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick
        rpi_rgb_led_matrix::rpi-rgb-led-matrix ${CMAKE_DL_LIBS}
    )
    install(TARGETS director_music_sim DESTINATION bin)

    add_executable(automatic_director_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/automatic_director_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirector.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorContext.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorRanking.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorSwitching.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorDiagnostics.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/VisualJourney.cpp
    )
    target_compile_features(automatic_director_smoke PRIVATE cxx_std_23)
    target_include_directories(automatic_director_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(automatic_director_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick
    )
    add_test(NAME automatic_director_smoke COMMAND $<TARGET_FILE:automatic_director_smoke>)
    set_tests_properties(automatic_director_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(music_style_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/music_style_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirector.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorContext.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorRanking.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorSwitching.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/AutomaticDirectorDiagnostics.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/VisualJourney.cpp
    )
    target_compile_features(music_style_smoke PRIVATE cxx_std_23)
    target_include_directories(music_style_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(music_style_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick
    )
    add_test(NAME music_style_smoke COMMAND $<TARGET_FILE:music_style_smoke>)
    set_tests_properties(music_style_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(runtime_selection_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_selection_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneScheduler.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/FrameSink.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneRenderer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/TransitionEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/DesktopHandoff.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/LiveFrameSnapshot.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/halo_service.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/mini_uart.cpp
    )
    target_compile_features(runtime_selection_smoke PRIVATE cxx_std_23)
    target_compile_definitions(runtime_selection_smoke PRIVATE ENABLE_EMULATOR)
    target_include_directories(runtime_selection_smoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix
    )
    target_link_libraries(runtime_selection_smoke PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        spdlog::spdlog
        fmt::fmt
        PkgConfig::GraphicsMagick
    )
    add_test(NAME runtime_selection_smoke COMMAND $<TARGET_FILE:runtime_selection_smoke>)
    set_tests_properties(runtime_selection_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(scene_renderer_cadence_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scene_renderer_cadence_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/FrameSink.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneRenderer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/DesktopHandoff.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/LiveFrameSnapshot.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/halo_service.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/mini_uart.cpp
    )
    target_compile_features(scene_renderer_cadence_smoke PRIVATE cxx_std_23)
    target_compile_definitions(scene_renderer_cadence_smoke PRIVATE ENABLE_EMULATOR)
    target_include_directories(scene_renderer_cadence_smoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix
    )
    target_link_libraries(scene_renderer_cadence_smoke PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        spdlog::spdlog
        fmt::fmt
        PkgConfig::GraphicsMagick
    )
    add_test(NAME scene_renderer_cadence_smoke COMMAND $<TARGET_FILE:scene_renderer_cadence_smoke>)
    set_tests_properties(scene_renderer_cadence_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(render_placement_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/render_placement_smoke.cpp
    )
    target_compile_features(render_placement_smoke PRIVATE cxx_std_23)
    target_include_directories(render_placement_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    add_test(NAME render_placement_smoke COMMAND $<TARGET_FILE:render_placement_smoke>)

    add_executable(desktop_handoff_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/desktop_handoff_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/DesktopHandoff.cpp
    )
    target_compile_features(desktop_handoff_smoke PRIVATE cxx_std_23)
    target_compile_definitions(desktop_handoff_smoke PRIVATE ENABLE_EMULATOR)
    target_include_directories(desktop_handoff_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(desktop_handoff_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix
        nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick
    )
    add_test(NAME desktop_handoff_smoke COMMAND $<TARGET_FILE:desktop_handoff_smoke>)
    set_tests_properties(desktop_handoff_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(scene_renderer_frame_hold_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scene_renderer_frame_hold_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/FrameSink.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneRenderer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/DesktopHandoff.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/LiveFrameSnapshot.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/halo_service.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/mini_uart.cpp
    )
    target_compile_features(scene_renderer_frame_hold_smoke PRIVATE cxx_std_23)
    target_compile_definitions(scene_renderer_frame_hold_smoke PRIVATE ENABLE_EMULATOR)
    target_include_directories(scene_renderer_frame_hold_smoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix
    )
    target_link_libraries(scene_renderer_frame_hold_smoke PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        spdlog::spdlog
        fmt::fmt
        PkgConfig::GraphicsMagick
    )
    add_test(NAME scene_renderer_frame_hold_smoke COMMAND $<TARGET_FILE:scene_renderer_frame_hold_smoke>)
    set_tests_properties(scene_renderer_frame_hold_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(frame_sink_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/frame_sink_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/FrameSink.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/halo_service.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/mini_uart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneRenderer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/TransitionEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/DesktopHandoff.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/LiveFrameSnapshot.cpp
    )
    target_compile_features(frame_sink_smoke PRIVATE cxx_std_23)
    target_compile_definitions(frame_sink_smoke PRIVATE ENABLE_EMULATOR)
    target_include_directories(frame_sink_smoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix
    )
    target_link_libraries(frame_sink_smoke PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        spdlog::spdlog
        fmt::fmt
        PkgConfig::GraphicsMagick
    )
    add_test(NAME frame_sink_smoke COMMAND $<TARGET_FILE:frame_sink_smoke>)
    set_tests_properties(frame_sink_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(transition_frame_hold_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/transition_frame_hold_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/FrameSink.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/TransitionEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/DesktopHandoff.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/LiveFrameSnapshot.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/halo_service.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/halo/mini_uart.cpp
    )
    target_compile_features(transition_frame_hold_smoke PRIVATE cxx_std_23)
    target_compile_definitions(transition_frame_hold_smoke PRIVATE ENABLE_EMULATOR)
    target_include_directories(transition_frame_hold_smoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix
    )
    target_link_libraries(transition_frame_hold_smoke PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        spdlog::spdlog
        fmt::fmt
        PkgConfig::GraphicsMagick
    )
    add_test(NAME transition_frame_hold_smoke COMMAND $<TARGET_FILE:transition_frame_hold_smoke>)
    set_tests_properties(transition_frame_hold_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(remote_render_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/remote_render_smoke.cpp
    )
    set_target_properties(remote_render_smoke PROPERTIES BUILD_WITH_INSTALL_RPATH FALSE)
    target_compile_features(remote_render_smoke PRIVATE cxx_std_23)
    target_compile_definitions(remote_render_smoke PRIVATE ENABLE_EMULATOR PLUGIN_NAME="RenderOffload")
    target_link_libraries(remote_render_smoke PRIVATE
        RenderOffload SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix
        nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick
    )
    add_test(NAME remote_render_smoke COMMAND $<TARGET_FILE:remote_render_smoke>)
    set_tests_properties(remote_render_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(frame_stream_smoke tests/frame_stream_smoke.cpp)
    set_target_properties(frame_stream_smoke PROPERTIES BUILD_WITH_INSTALL_RPATH FALSE)
    target_compile_features(frame_stream_smoke PRIVATE cxx_std_23)
    target_compile_definitions(frame_stream_smoke PRIVATE ENABLE_EMULATOR)
    target_link_libraries(frame_stream_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix
        nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick
    )
    add_test(NAME frame_stream_smoke COMMAND $<TARGET_FILE:frame_stream_smoke>)
    set_tests_properties(frame_stream_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    if(TARGET Shadertoy)
        add_dependencies(frame_stream_smoke Shadertoy)
        add_test(NAME shader_frame_start_smoke COMMAND $<TARGET_FILE:frame_stream_smoke> --shader)
        set_tests_properties(shader_frame_start_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")
    endif()

    add_executable(remote_scene_contract_smoke tests/remote_scene_contract_smoke.cpp)
    target_compile_features(remote_scene_contract_smoke PRIVATE cxx_std_23)
    target_link_libraries(remote_scene_contract_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix
        nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog PkgConfig::GraphicsMagick)
    add_test(NAME remote_scene_contract_smoke COMMAND $<TARGET_FILE:remote_scene_contract_smoke>
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/remote_scene_contract_v1.json)
    set_tests_properties(remote_scene_contract_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(scene_lab_runtime_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scene_lab_runtime_smoke.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/SceneLabRuntime.cpp
    )
    target_compile_features(scene_lab_runtime_smoke PRIVATE cxx_std_23)
    target_include_directories(scene_lab_runtime_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix)
    target_link_libraries(scene_lab_runtime_smoke PRIVATE
        SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json fmt::fmt spdlog::spdlog
        PkgConfig::GraphicsMagick ${CMAKE_DL_LIBS}
    )
    if(MATRIX_PLUGIN_TARGETS)
        add_dependencies(scene_lab_runtime_smoke ${MATRIX_PLUGIN_TARGETS})
    endif()
    add_test(NAME scene_lab_runtime_smoke COMMAND $<TARGET_FILE:scene_lab_runtime_smoke>)
    set_tests_properties(scene_lab_runtime_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_executable(scene_descriptor_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scene_descriptor_smoke.cpp
    )
    target_compile_features(scene_descriptor_smoke PRIVATE cxx_std_23)
    target_link_libraries(scene_descriptor_smoke PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        fmt::fmt
        spdlog::spdlog
        PkgConfig::GraphicsMagick
    )
    add_test(NAME scene_descriptor_smoke COMMAND $<TARGET_FILE:scene_descriptor_smoke>)
    set_tests_properties(scene_descriptor_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")

    add_test(NAME lighthouse_lighting
        COMMAND ${CMAKE_COMMAND} -E env ${PREVIEW_TEST_ENV}
            ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/lighthouse_lighting.py
            $<TARGET_FILE:preview_gen>
    )
    add_test(NAME scene_registry_smoke
        COMMAND ${CMAKE_COMMAND} -E env ${PREVIEW_TEST_ENV}
            $<TARGET_FILE:preview_gen>
            --dump-manifest
            --manifest-out ${CMAKE_BINARY_DIR}/scene-manifest-test.json
    )
    set_tests_properties(scene_registry_smoke PROPERTIES FIXTURES_SETUP scene_manifest)
    add_test(NAME music_showcase_coverage
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/music_showcase_coverage.py
            ${CMAKE_BINARY_DIR}/scene-manifest-test.json
    )
    set_tests_properties(music_showcase_coverage PROPERTIES FIXTURES_REQUIRED scene_manifest)
    add_test(NAME scenery_eligibility_coverage
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/scenery_eligibility_coverage.py
            ${CMAKE_BINARY_DIR}/scene-manifest-test.json
    )
    set_tests_properties(scenery_eligibility_coverage PROPERTIES FIXTURES_REQUIRED scene_manifest)
    # Every Automatic Mode scene and variant over 90 s of virtual time: complete
    # by 3 s, never collapsing, near-black or frozen (#309).
    add_test(NAME scene_startup_liveness
        COMMAND ${CMAKE_COMMAND} -E env ${PREVIEW_TEST_ENV}
            ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/scene_startup_liveness.py
            $<TARGET_FILE:preview_gen>
            ${CMAKE_BINARY_DIR}/scene-manifest-test.json
            ${CMAKE_BINARY_DIR}/scene-startup-liveness
    )
    set_tests_properties(scene_startup_liveness PROPERTIES FIXTURES_REQUIRED scene_manifest TIMEOUT 900)
    add_test(NAME virtual_scene_preview_smoke
        COMMAND ${CMAKE_COMMAND} -E env ${PREVIEW_TEST_ENV}
            $<TARGET_FILE:preview_gen>
            --output ${CMAKE_BINARY_DIR}/preview-smoke
            --frames 30
            --fps 30
            --virtual-time-only
            --strict
    )
    # Sanitizer builds render every previewable scene, wall-clock ones too, so
    # scene-level ASan/UBSan reports fail CI. A short capture can be still
    # (clock shows minutes), so only the visual-liveness check is relaxed.
    if(NOT LED_MATRIX_SANITIZE STREQUAL "OFF")
        add_test(NAME sanitizer_scene_sweep
            COMMAND ${CMAKE_COMMAND} -E env ${PREVIEW_TEST_ENV} LED_MATRIX_PREVIEW_OFFLINE=1
                $<TARGET_FILE:preview_gen>
                --output ${CMAKE_BINARY_DIR}/sanitizer-scene-sweep
                --frames 30
                --fps 30
                --strict
                --allow-still
        )
        set_tests_properties(sanitizer_scene_sweep PROPERTIES TIMEOUT 600)
    endif()

    # Daemon + desktop scene worker recovery soak (#143, docs/memory-safety-report.md).
    # ENABLE_EMULATOR and ENABLE_DESKTOP are mutually exclusive, so the worker
    # comes from the sibling desktop build (emulator_build -> desktop_build,
    # emulator_asan_build -> desktop_asan_build, ...) and both are run from
    # their build/install trees. Opt-in: it needs both builds and takes 1-3 minutes.
    # Exits 77 (skipped) when either binary is missing.
    option(LED_MATRIX_SOAK_TESTS "Register the daemon/worker recovery soak (ctest -L soak)" OFF)
    if(LED_MATRIX_SOAK_TESTS AND UNIX AND NOT APPLE)
        get_filename_component(SOAK_BUILD_NAME "${CMAKE_BINARY_DIR}" NAME)
        get_filename_component(SOAK_BUILD_PARENT "${CMAKE_BINARY_DIR}" DIRECTORY)
        string(REPLACE "emulator" "desktop" SOAK_WORKER_BUILD_NAME "${SOAK_BUILD_NAME}")
        set(SOAK_TIME_SCALE 1)
        set(SOAK_COMMAND ${Python3_EXECUTABLE})
        if(NOT LED_MATRIX_SANITIZE STREQUAL "OFF")
            # Sanitizer builds run several times slower; env.sh sets *SAN_OPTIONS
            # and the third-party suppressions.
            set(SOAK_TIME_SCALE 3)
            set(SOAK_COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/scripts/sanitizers/env.sh ${Python3_EXECUTABLE})
        endif()
        foreach(SOAK_PROFILE quick full)
            if(SOAK_PROFILE STREQUAL "quick")
                set(SOAK_TEST recovery_soak)
                set(SOAK_TIMEOUT 300)
            else()
                set(SOAK_TEST recovery_soak_full)
                set(SOAK_TIMEOUT 1500)
            endif()
            math(EXPR SOAK_TIMEOUT_SCALED "${SOAK_TIMEOUT} * ${SOAK_TIME_SCALE}")
            add_test(NAME ${SOAK_TEST}
                COMMAND ${SOAK_COMMAND} ${CMAKE_CURRENT_SOURCE_DIR}/tests/recovery_soak.py
                    --daemon-install ${CMAKE_INSTALL_PREFIX}
                    --worker-build ${SOAK_BUILD_PARENT}/${SOAK_WORKER_BUILD_NAME}
                    --profile ${SOAK_PROFILE}
                    --time-scale ${SOAK_TIME_SCALE}
            )
            # Serial: it owns the install tree's config.json and all of its CPU.
            set_tests_properties(${SOAK_TEST} PROPERTIES
                LABELS "soak;soak-${SOAK_PROFILE}"
                RUN_SERIAL TRUE
                SKIP_RETURN_CODE 77
                TIMEOUT ${SOAK_TIMEOUT_SCALED})
        endforeach()
    endif()
    add_test(NAME audio_scene_preview_smoke
        COMMAND ${CMAKE_COMMAND} -E env ${PREVIEW_TEST_ENV}
            $<TARGET_FILE:preview_gen>
            --output ${CMAKE_BINARY_DIR}/audio-preview-smoke
            --scenes audio_spectrum,music_director
            --frames 36
            --fps 18
            --audio-bpm 132
            --audio-profile percussion
            --virtual-time-only
            --strict
    )
    add_test(NAME declared_preview_provider_smoke
        COMMAND ${CMAKE_COMMAND} -E env ${PREVIEW_TEST_ENV}
            $<TARGET_FILE:preview_gen>
            --output ${CMAKE_BINARY_DIR}/declared-preview-provider-smoke
            --scenes audio_spectrum,spotify
            --frames 24
            --fps 12
            --preview-option audio:bpm=132
            --preview-option audio:profile=percussion
            --preview-option spotify.playback:duration_ms=30000
            --strict
    )

    # Built-in/local Shadertoy scenes are desktop-rendered in production, but
    # preview_gen renders them through an isolated hidden-GL worker. Exercise a
    # 2D and a ray-marched shader so both preview contracts stay wired.
    find_program(SHADERTOY_PREVIEW_XVFB_RUN xvfb-run)
    if(WIN32 OR SHADERTOY_PREVIEW_XVFB_RUN OR DEFINED ENV{DISPLAY})
        add_test(NAME shadertoy_scene_preview_smoke
            COMMAND ${CMAKE_COMMAND} -E env ${PREVIEW_TEST_ENV}
                $<TARGET_FILE:preview_gen>
                --output ${CMAKE_BINARY_DIR}/shadertoy-preview-smoke-ctest
                --scenes shader:music_celestial_bloom,shader:music_neon_orbit
                --frames 18
                --fps 12
                --audio-bpm 132
                --audio-profile percussion
                --virtual-time-only
                --strict
        )
    endif()

    add_test(NAME visual_regression_smoke
        COMMAND ${CMAKE_COMMAND}
            -DPREVIEW_GEN=$<TARGET_FILE:preview_gen>
            -DOUTPUT_DIR=${CMAKE_BINARY_DIR}/visual-regression-smoke
            -DBASELINE=${CMAKE_CURRENT_SOURCE_DIR}/tests/visual_regression_baselines.json
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/visual_regression_smoke.cmake
    )
    set_tests_properties(visual_regression_smoke PROPERTIES ENVIRONMENT "${PREVIEW_TEST_ENV}")
    if(SKIP_WEB_BUILD)
        add_test(NAME install_without_web_smoke
            COMMAND ${CMAKE_COMMAND} --install ${CMAKE_BINARY_DIR}
                --prefix ${CMAKE_BINARY_DIR}/install-smoke
        )
    endif()
endif()
