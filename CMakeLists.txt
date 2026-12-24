cmake_minimum_required(VERSION 3.21.0)

set(CMAKE_EXPORT_COMPILE_COMMANDS True)
if(WIN32)
    set(VCPKG_APPLOCAL_DEPS ON)
    # Global Windows defines: prevent min/max macros and std::byte vs Windows
    # byte ambiguity. WIN32_LEAN_AND_MEAN is intentionally NOT defined
    # globally because it breaks dsound.h/mmsystem.h dependencies in
    # portaudio (requires full windows.h). Winsock ordering is instead
    # handled per-file via win_compat.h which includes winsock2.h before
    # windows.h where needed.
    add_compile_definitions(NOMINMAX _WIN32_WINNT=0x0601 _HAS_STD_BYTE=0)
endif()
# fmt and other UTF-8 dependent headers require /utf-8 on MSVC.
# Without it, fmt/base.h triggers: "Unicode support requires compiling with /utf-8"
# Use generator expression so it works before project() (when MSVC var is not yet set).
add_compile_options("$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
add_compile_options("$<$<C_COMPILER_ID:MSVC>:/utf-8>")
set(RPI_RGB_LED_MATRIX_FONTS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shared/fonts)

option(ENABLE_DESKTOP "Build desktop application" OFF)
# Generic scene offload is a normal part of desktop builds on both Linux and
# Windows. The rpi-rgb-led-matrix fork provides a native headless emulator on
# Windows, so worker scenes do not require GPIO, pthreads, mmap, or SDL there.
option(ENABLE_SCENE_WORKER "Bundle the generic scene offload worker with desktop builds" ON)
# Scene offload is part of the desktop runtime now. Older desktop build trees may
# still have ENABLE_SCENE_WORKER=OFF cached from before Windows/Linux worker
# support became mandatory; heal that stale cache instead of silently packaging
# a RenderOffload UI that can never start its worker.
if(ENABLE_DESKTOP AND NOT ENABLE_SCENE_WORKER)
    message(STATUS "Desktop scene worker is required; overriding cached ENABLE_SCENE_WORKER=OFF")
    set(ENABLE_SCENE_WORKER ON CACHE BOOL
        "Bundle the generic scene offload worker with desktop builds" FORCE)
endif()
option(DESKTOP_DEBUG_CONSOLE "If the desktop should have a console window for debugging" OFF)
option(SKIP_WEB_BUILD "Skip building and installing the React web application" OFF)

if(ENABLE_DESKTOP)
    list(APPEND VCPKG_MANIFEST_FEATURES "desktop")
    if(ENABLE_SCENE_WORKER)
        # The worker executes the same matrix-scene plugins against the headless
        # rpi-rgb-led-matrix emulator, but in a separate process. Pulling these
        # features into desktop builds does not enable the matrix daemon itself.
        list(APPEND VCPKG_MANIFEST_FEATURES "matrix" "emulator")
    endif()
else()
    list(APPEND VCPKG_MANIFEST_FEATURES "matrix")
endif()

# Option to enable/disable emulator
option(ENABLE_EMULATOR "Enable LED matrix emulator functionality" OFF)
if(ENABLE_EMULATOR)
    list(APPEND VCPKG_MANIFEST_FEATURES "emulator" "emulator-window" "shadertoy-preview")
endif()

if(ENABLE_EMULATOR AND ENABLE_DESKTOP)
    message(FATAL_ERROR "Cannot enable both ENABLE_EMULATOR and ENABLE_DESKTOP at the same time. Please choose one.")
endif()

# Option to enable update mechanism testing (bypasses platform restrictions)
option(ENABLE_UPDATE_TESTING "Enable update mechanism testing on any platform" OFF)

if(ENABLE_UPDATE_TESTING)
    message(STATUS "Update testing enabled. This will bypass platform checks and always run the update script.")
endif()

include(cmake/BuildCache.cmake)
include(cmake/subdirlist.cmake)
include(cmake/vcpkg_features.cmake)

subdirlist(PLUGIN_DIRS ${CMAKE_SOURCE_DIR}/plugins/)
foreach(PLUGIN_NAME ${PLUGIN_DIRS})
    # Convert plugin name to kebab-case
    to_kebab_case(${PLUGIN_NAME} PLUGIN_NAME_KABAB)
    if(ENABLE_DESKTOP)
        set(FEATURE_NAME "${PLUGIN_NAME_KABAB}-desktop")
        check_vcpkg_feature_exists("${FEATURE_NAME}" FEATURE_EXISTS)
        if(FEATURE_EXISTS)
            list(APPEND VCPKG_MANIFEST_FEATURES "${FEATURE_NAME}")
        endif()
    else()
        set(FEATURE_NAME "${PLUGIN_NAME_KABAB}-matrix")
        check_vcpkg_feature_exists("${FEATURE_NAME}" FEATURE_EXISTS)
        if(FEATURE_EXISTS)
            list(APPEND VCPKG_MANIFEST_FEATURES "${FEATURE_NAME}")
        endif()
    endif()

    set(PLUGIN_DIR "${CMAKE_SOURCE_DIR}/plugins/${PLUGIN_NAME}")
    if(EXISTS "${PLUGIN_DIR}/overlay-ports/")
        list(APPEND VCPKG_OVERLAY_PORTS "${PLUGIN_DIR}/overlay-ports/")
    endif()

endforeach()

set(VERSION 1.25.2)
if(ENABLE_DESKTOP)
    project(led-matrix-desktop VERSION ${VERSION})
else()
    project(led-matrix VERSION ${VERSION})
endif()

# Keep CTest discovery available for every build flavor. Desktop-only plugin
# regression tests live in subdirectories and otherwise are invisible when
# ctest is run from the build root.
enable_testing()

# Deprecated alias for LED_MATRIX_SANITIZE=address (see cmake/Sanitizers.cmake).
option(ENABLE_SANITIZERS "Deprecated: use LED_MATRIX_SANITIZE=address" OFF)
include(cmake/Sanitizers.cmake)
include(cmake/Warnings.cmake)

include(cmake/update_package_version.cmake)

add_package_json_version_update(PACKAGE_JSON_PATH "react-web/package.json" TARGET_NAME "update_package_version")


set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_SOURCE_DIR}/cmake/modules/")

# Persist the exact source revision in crash reports so an address/minidump can
# be matched back to the build that produced it. Configure still succeeds when
# building from a source archive without .git metadata.
execute_process(
    COMMAND git rev-parse --short=12 HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE LED_MATRIX_GIT_REVISION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE LED_MATRIX_GIT_REVISION_RESULT
)
if(NOT LED_MATRIX_GIT_REVISION_RESULT EQUAL 0 OR LED_MATRIX_GIT_REVISION STREQUAL "")
    set(LED_MATRIX_GIT_REVISION "unknown")
endif()

# Version and revision live in a generated header, not in compile definitions.
# A -D flag is part of every object's compiler-cache key, so a global version
# define made each release bump (and the revision each commit) recompile the
# whole tree on Linux CI. Only the few files that include this header rebuild.
set(LED_MATRIX_GENERATED_DIR ${CMAKE_BINARY_DIR}/generated)
configure_file(${CMAKE_SOURCE_DIR}/cmake/led_matrix_version.h.in
        ${LED_MATRIX_GENERATED_DIR}/led_matrix_version.h @ONLY)


# Add update testing flag if enabled
if(ENABLE_UPDATE_TESTING)
    add_compile_definitions(ENABLE_UPDATE_TESTING=1)
endif()

# Set default install prefix to build directory if not specified
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/install" CACHE PATH "Installation Directory" FORCE)
endif()


if(SKIP_MS_WAIT)
    add_definitions(-DSKIP_MS_WAIT)
endif()

# Set RPATH settings
if(ENABLE_DESKTOP)
    # Desktop DEB installs shared libs to /usr/lib/led-matrix-desktop.
    # $ORIGIN/../lib/led-matrix-desktop resolves correctly for both
    # local dev installs (install/bin/ -> install/lib/led-matrix-desktop/)
    # and system DEB installs (/usr/bin/ -> /usr/lib/led-matrix-desktop/).
    set(CMAKE_INSTALL_RPATH "$ORIGIN/../lib/led-matrix-desktop")
else()
    # Matrix DEB installs shared libs to /usr/lib/led-matrix.
    # $ORIGIN/../lib/led-matrix resolves correctly for both
    # local dev installs (install/bin/ -> install/lib/led-matrix/)
    # and system DEB installs (/usr/bin/ -> /usr/lib/led-matrix/).
    set(CMAKE_INSTALL_RPATH "$ORIGIN/../lib/led-matrix")
endif()
set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)

set(CMAKE_CXX_STANDARD 23)

add_subdirectory(shared)
if(ENABLE_DESKTOP)
    set(SOURCES
        src_desktop/main.cpp
        src_desktop/filters.cpp
        src_desktop/single_instance_manager.cpp
        src_desktop/app_setup.cpp
        src_desktop/matrix_connection.cpp
        src_desktop/settings_panel.cpp
        src_desktop/tray_window.cpp
    )

    if(WIN32)
        list(APPEND SOURCES src_desktop/app_icon.rc)
    endif()
else()
    set(SOURCES
        src_matrix/main.cpp
        src_matrix/daemon.cpp
        src_matrix/server/request_guard.cpp
        src_matrix/recovery/recovery.cpp
        src_matrix/recovery/recovery_state.cpp
        src_matrix/matrix_control/canvas.cpp
        src_matrix/matrix_control/Programme.cpp
        src_matrix/matrix_control/hardware.cpp
        src_matrix/matrix_control/SceneScheduler.cpp
        src_matrix/matrix_control/AutomaticDirector.cpp
        src_matrix/matrix_control/AutomaticDirectorContext.cpp
        src_matrix/matrix_control/AutomaticDirectorRanking.cpp
        src_matrix/matrix_control/AutomaticDirectorSwitching.cpp
        src_matrix/matrix_control/AutomaticDirectorDiagnostics.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix/matrix_control/VisualJourney.cpp
        src_matrix/matrix_control/TransitionPlanner.cpp
        src_matrix/matrix_control/SceneLabRuntime.cpp
        src_matrix/matrix_control/FrameSink.cpp
        src_matrix/matrix_control/playback_watchdog.cpp
        src_matrix/matrix_control/refresh_monitor.cpp
        src_matrix/matrix_control/SceneRenderer.cpp
        src_matrix/matrix_control/TransitionEngine.cpp
        src_matrix/matrix_control/DesktopHandoff.cpp
        src_matrix/matrix_control/LiveFrameSnapshot.cpp
        src_matrix/halo/halo_service.cpp
        src_matrix/halo/mini_uart.cpp
        src_matrix/server/canvas_status.cpp
        src_matrix/server/custom_assets_management.cpp
        src_matrix/server/desktop_ws.cpp
        src_matrix/server/live_frame_ws.cpp
        src_matrix/server/other_routes.cpp
        src_matrix/server/post_processing_routes.cpp
        src_matrix/server/preset_management.cpp
        src_matrix/server/scene_management.cpp
        src_matrix/server/scene_lab.cpp
        src_matrix/server/schedule_management.cpp
        src_matrix/server/environment_routes.cpp
        src_matrix/server/halo_routes.cpp
        src_matrix/server/presence_routes.cpp
        src_matrix/presence/network.cpp
        src_matrix/presence/presence_service.cpp
        src_matrix/presence/tracker.cpp
        src_matrix/server/hardware_routes.cpp
        src_matrix/hardware/panel_options.cpp
        src_matrix/server/server.cpp
        src_matrix/server/update_routes.cpp
        src_matrix/server_port.cpp
        src_matrix/udp_server.cpp
    )
endif()



# Adding plugins
add_subdirectory(plugins)

# Collect the list of matrix plugin targets published by register_plugin()
# Add an executable with the above sources
add_executable(${PROJECT_NAME}
    ${SOURCES}
)

# Generic desktop scene execution lives in a child process. It links the matrix
# scene runtime while the GUI links the desktop runtime, avoiding symbol/type
# collisions between the two plugin managers. Worker plugin DSOs are copies of
# the normal matrix plugin halves and therefore pick up new scenes automatically.
if(ENABLE_DESKTOP AND ENABLE_SCENE_WORKER)
    add_executable(led-matrix-scene-worker
        ${CMAKE_CURRENT_SOURCE_DIR}/src_scene_worker/main.cpp
    )
    target_link_libraries(led-matrix-scene-worker PRIVATE SceneWorkerRuntime)
    target_compile_features(led-matrix-scene-worker PRIVATE cxx_std_23)
    target_compile_definitions(led-matrix-scene-worker PRIVATE ENABLE_EMULATOR SCENE_WORKER)
    if(NOT WIN32)
        target_link_options(led-matrix-scene-worker PRIVATE -rdynamic)
    endif()

    # The installed worker lives beside led-matrix-desktop and resolves shared
    # libraries from ../lib/led-matrix-desktop. In the build tree those same
    # libraries live under shared/{common,matrix}, so give the worker an
    # explicit build-only RPATH instead of forcing the install RPATH while
    # developing/testing.
    if(NOT WIN32)
        set_target_properties(led-matrix-scene-worker PROPERTIES
            BUILD_WITH_INSTALL_RPATH FALSE
            BUILD_RPATH "$<TARGET_FILE_DIR:SharedToolsCommon>;$<TARGET_FILE_DIR:SharedToolsMatrix>"
            INSTALL_RPATH "$ORIGIN/../lib/led-matrix-desktop"
        )
    endif()

    find_package(ixwebsocket CONFIG REQUIRED)
    find_package(rpi-rgb-led-matrix CONFIG REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GraphicsMagick REQUIRED IMPORTED_TARGET GraphicsMagick++)
    find_package(magic_enum CONFIG REQUIRED)
    find_package(restinio REQUIRED)
    find_package(nlohmann_json 3.2.0 REQUIRED)
    find_package(spdlog CONFIG REQUIRED)

    target_link_libraries(led-matrix-scene-worker PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        ixwebsocket::ixwebsocket
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        PkgConfig::GraphicsMagick
        magic_enum::magic_enum
        restinio::restinio
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        ${CMAKE_DL_LIBS}
    )
    if(WIN32)
        target_link_libraries(led-matrix-scene-worker PRIVATE ws2_32)
        # Windows has no RPATH. Stage every DLL known to the worker's link graph
        # beside the executable so build-tree smoke tests and dynamically loaded
        # scene plugins see the same runtime environment as the installed app.
        add_custom_command(TARGET led-matrix-scene-worker POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:SharedToolsCommon>"
                "$<TARGET_FILE:SharedToolsMatrix>"
                $<TARGET_RUNTIME_DLLS:led-matrix-scene-worker>
                "$<TARGET_FILE_DIR:led-matrix-scene-worker>"
            COMMAND_EXPAND_LISTS
        )
    endif()

    get_property(SCENE_WORKER_PLUGIN_TARGETS GLOBAL PROPERTY SCENE_WORKER_PLUGIN_TARGETS)
    if(SCENE_WORKER_PLUGIN_TARGETS)
        add_dependencies(led-matrix-scene-worker ${SCENE_WORKER_PLUGIN_TARGETS})
    endif()

    # The worker is part of the desktop runtime, not an optional standalone
    # tool. Keep targeted/IDE builds of the desktop executable from producing
    # a GUI that cannot offload scenes.
    add_dependencies(${PROJECT_NAME} led-matrix-scene-worker)

    install(TARGETS led-matrix-scene-worker
        RUNTIME DESTINATION bin
    )

    add_test(NAME scene_worker_registry_smoke
        COMMAND $<TARGET_FILE:led-matrix-scene-worker>
            --list-scenes
            --plugin-dir ${CMAKE_BINARY_DIR}/scene_plugins
    )
    # These are representative CPU-heavy / data-driven scenes that should be
    # present without any hand-written desktop renderer. The output is sorted.
    set_tests_properties(scene_worker_registry_smoke PROPERTIES
        PASS_REGULAR_EXPRESSION "boids.*julia_set.*metablob.*reaction_diffusion.*spotify"
    )

    add_test(NAME scene_worker_render_smoke
        COMMAND $<TARGET_FILE:led-matrix-scene-worker>
            --self-test
            --plugin-dir ${CMAKE_BINARY_DIR}/scene_plugins
    )
    set_tests_properties(scene_worker_render_smoke PROPERTIES
        PASS_REGULAR_EXPRESSION "\"ok\":true"
    )

    add_test(NAME scene_worker_contract_smoke
        COMMAND $<TARGET_FILE:led-matrix-scene-worker>
            --self-test --contract-fixture ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/remote_metablob_contract_v1.json
            --plugin-dir ${CMAKE_BINARY_DIR}/scene_plugins)
    set_tests_properties(scene_worker_contract_smoke PROPERTIES PASS_REGULAR_EXPRESSION "\"ok\":true")

    # Parallel workers share one temp config; a save must never expose a
    # truncated file to another process reading it (#180).
    if(NOT WIN32)
        add_executable(main_config_atomic_save_smoke
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/main_config_atomic_save_smoke.cpp
        )
        target_compile_features(main_config_atomic_save_smoke PRIVATE cxx_std_23)
        target_link_libraries(main_config_atomic_save_smoke PRIVATE
            SharedToolsCommon SharedToolsMatrix PkgConfig::GraphicsMagick spdlog::spdlog nlohmann_json::nlohmann_json)
        add_test(NAME main_config_atomic_save_smoke COMMAND $<TARGET_FILE:main_config_atomic_save_smoke>)
        set_tests_properties(main_config_atomic_save_smoke PROPERTIES ENVIRONMENT
            "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:SharedToolsMatrix>:$<TARGET_FILE_DIR:SharedToolsCommon>:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib")
    endif()

    add_executable(scene_worker_singleton_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scene_worker_singleton_smoke.cpp
    )
    target_compile_features(scene_worker_singleton_smoke PRIVATE cxx_std_23)
    add_test(NAME scene_worker_singleton_smoke
        COMMAND $<TARGET_FILE:scene_worker_singleton_smoke>
            $<TARGET_FILE:led-matrix-scene-worker>
            ${CMAKE_BINARY_DIR}/scene_plugins
    )
    set_tests_properties(scene_worker_singleton_smoke PROPERTIES RUN_SERIAL TRUE)

    add_test(NAME desktop_scene_worker_build_dependency_smoke
        COMMAND ${CMAKE_COMMAND}
            -DBUILD_DIR=${CMAKE_BINARY_DIR}
            -DWORKER_FILE=$<TARGET_FILE:led-matrix-scene-worker>
            -DCONFIG=$<CONFIG>
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/desktop_scene_worker_build_dependency_smoke.cmake
    )
    set_tests_properties(desktop_scene_worker_build_dependency_smoke PROPERTIES
        RUN_SERIAL TRUE
    )
endif()
# The scene worker's render state (`RenderRuntime`) is a library of its own so tests can run
# it in-process instead of through the worker executable. It is built next to the worker and
# in the emulator build, where CI runs the full suite. It links the matrix runtime only (never
# the desktop one), like the worker does.
if(ENABLE_EMULATOR OR (ENABLE_DESKTOP AND ENABLE_SCENE_WORKER))
    find_package(rpi-rgb-led-matrix CONFIG REQUIRED)
    find_package(nlohmann_json 3.2.0 REQUIRED)
    find_package(spdlog CONFIG REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GraphicsMagick REQUIRED IMPORTED_TARGET GraphicsMagick++)

    add_library(SceneWorkerRuntime STATIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src_scene_worker/RenderRuntime.cpp
    )
    target_compile_features(SceneWorkerRuntime PUBLIC cxx_std_23)
    target_compile_definitions(SceneWorkerRuntime PUBLIC ENABLE_EMULATOR)
    target_include_directories(SceneWorkerRuntime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src_scene_worker)
    set_target_properties(SceneWorkerRuntime PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(SceneWorkerRuntime PUBLIC
        SharedToolsCommon
        SharedToolsMatrix
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        PkgConfig::GraphicsMagick
    )

    # The composer is shared by the Pi's TransitionEngine and the worker; these run it, and the
    # worker's RenderRuntime, in-process with a stepped clock.
    foreach(TEST_NAME transition_composer_smoke scene_worker_runtime_smoke)
        add_executable(${TEST_NAME} ${CMAKE_CURRENT_SOURCE_DIR}/tests/${TEST_NAME}.cpp)
        target_compile_features(${TEST_NAME} PRIVATE cxx_std_23)
        target_compile_definitions(${TEST_NAME} PRIVATE ENABLE_EMULATOR)
        target_link_libraries(${TEST_NAME} PRIVATE SceneWorkerRuntime fmt::fmt)
        add_test(NAME ${TEST_NAME} COMMAND $<TARGET_FILE:${TEST_NAME}>)
        if(WIN32)
            add_custom_command(TARGET ${TEST_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "$<TARGET_FILE:SharedToolsCommon>"
                    "$<TARGET_FILE:SharedToolsMatrix>"
                    $<TARGET_RUNTIME_DLLS:${TEST_NAME}>
                    "$<TARGET_FILE_DIR:${TEST_NAME}>"
                COMMAND_EXPAND_LISTS
            )
        else()
            set_tests_properties(${TEST_NAME} PROPERTIES ENVIRONMENT
                "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:SharedToolsMatrix>:$<TARGET_FILE_DIR:SharedToolsCommon>:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib")
        endif()
    endforeach()
endif()
# CrashReporter is shared by the Linux/Pi daemon, Linux/Windows desktop, and
# scene worker. Native development builds exercise both std::terminate and the
# OS fatal-crash path in a subprocess so the handler itself is regression-tested.
if(ENABLE_DESKTOP OR ENABLE_EMULATOR)
    add_executable(spotify_mv_track_requests_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/spotify_mv_track_requests_smoke.cpp
    )
    target_compile_features(spotify_mv_track_requests_smoke PRIVATE cxx_std_23)
    target_include_directories(spotify_mv_track_requests_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME spotify_mv_track_requests_smoke COMMAND $<TARGET_FILE:spotify_mv_track_requests_smoke>)

    add_executable(crash_reporter_probe tests/crash_reporter_probe.cpp)
    target_compile_features(crash_reporter_probe PRIVATE cxx_std_23)
    find_package(spdlog CONFIG REQUIRED)
    target_link_libraries(crash_reporter_probe PRIVATE SharedToolsCommon spdlog::spdlog)
    if(WIN32)
        # Project DLLs are not covered by vcpkg's applocal step. Keep the probe
        # self-contained so native Windows CTest can exercise the real handler.
        add_custom_command(TARGET crash_reporter_probe POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:SharedToolsCommon>"
                $<TARGET_RUNTIME_DLLS:crash_reporter_probe>
                "$<TARGET_FILE_DIR:crash_reporter_probe>"
            COMMAND_EXPAND_LISTS
        )
    else()
        target_link_options(crash_reporter_probe PRIVATE -rdynamic)
        set_target_properties(crash_reporter_probe PROPERTIES
            BUILD_WITH_INSTALL_RPATH FALSE
            BUILD_RPATH "$<TARGET_FILE_DIR:SharedToolsCommon>"
        )
    endif()

    foreach(CRASH_MODE terminate segfault exception)
        add_test(NAME crash_reporter_${CRASH_MODE}_smoke
            COMMAND ${CMAKE_COMMAND}
                -DPROBE=$<TARGET_FILE:crash_reporter_probe>
                -DCRASH_DIR=${CMAKE_BINARY_DIR}/crash-reporter-${CRASH_MODE}
                -DMODE=${CRASH_MODE}
                -DWIN32_TEST=${WIN32}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/crash_reporter_smoke.cmake
        )
        set_tests_properties(crash_reporter_${CRASH_MODE}_smoke PROPERTIES RUN_SERIAL TRUE)
    endforeach()

    add_test(NAME crash_reporter_retention_smoke
        COMMAND ${CMAKE_COMMAND}
            -DPROBE=$<TARGET_FILE:crash_reporter_probe>
            -DCRASH_DIR=${CMAKE_BINARY_DIR}/crash-reporter-retention
            -DMODE=exception
            -DSEED_OLD_REPORTS=30
            -DWIN32_TEST=${WIN32}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/crash_reporter_smoke.cmake
    )
    set_tests_properties(crash_reporter_retention_smoke PROPERTIES RUN_SERIAL TRUE)
endif()

if(ENABLE_DESKTOP)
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

    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "led-matrix-desktop")
    if(NOT WIN32)
        find_package(PkgConfig REQUIRED) # Include functions provided by PkgConfig module.

        pkg_check_modules(DBUS REQUIRED dbus-1) # This calls pkgconfig with appropriate arguments
        # Use results of pkg_check_modules() call.
        include_directories(${DBUS_INCLUDE_DIRS})
        link_directories(${DBUS_LIBRARY_DIRS})

        target_link_libraries(${PROJECT_NAME} PRIVATE ${DBUS_LIBRARIES})
    endif()

    find_package(tray CONFIG REQUIRED)
    find_package(hello-imgui CONFIG REQUIRED)
    find_package(implot CONFIG REQUIRED)
    find_package(cpr CONFIG REQUIRED)

    target_link_libraries(${PROJECT_NAME} PRIVATE hello-imgui::hello_imgui tray::tray cpr::cpr)
    target_include_directories(${PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/traypp/include
    )

    install(
        DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/src_desktop/assets/
        DESTINATION share/led-matrix-desktop/assets
    )
else()
    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "led-matrix")
endif()

# LICENSE destination differs: FHS doc path for desktop DEB, flat dir for matrix TGZ
if(ENABLE_DESKTOP)
    install(FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
        DESTINATION share/doc/led-matrix-desktop
    )
else()
    install(FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
        DESTINATION share/doc/led-matrix
        RENAME copyright
    )
endif()

# Install update script for matrix builds (not for desktop)
if(NOT ENABLE_DESKTOP)
    install(FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/scripts/update_service.sh
        DESTINATION lib/led-matrix
        PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE
    )
    # led-matrix.service starts the app through it: the updated version below
    # /var/lib/led-matrix-app, or this package's own binary.
    install(PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/scripts/launcher.sh
        DESTINATION lib/led-matrix
        RENAME launcher
    )
    # Root side of recovery mode (repair/reset the data partition), docs/RECOVERY.md.
    install(PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/scripts/recovery_action.sh DESTINATION lib/led-matrix)
    # Root side of the panel hardware settings in the web UI (GET/POST /hardware).
    install(PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/scripts/apply_hardware.sh DESTINATION lib/led-matrix)

    # Configure and install systemd service unit
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix.service.in"
        "${CMAKE_BINARY_DIR}/led-matrix.service"
        @ONLY
    )
    install(FILES "${CMAKE_BINARY_DIR}/led-matrix.service"
        DESTINATION "lib/systemd/system"
    )
    # Root-side half of the web UI update: the hardened daemon cannot sudo, so it queues a request file.
    install(FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-update.path"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-update.service"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-recovery.path"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-recovery.service"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-hardware.path"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-hardware.service"
        DESTINATION "lib/systemd/system"
    )
endif()

# Main Target Compile
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
if(NOT WIN32)
    target_link_options(${PROJECT_NAME} PRIVATE -rdynamic)
endif()

# Add emulator flag if enabled
if(ENABLE_EMULATOR)
    target_compile_definitions(${PROJECT_NAME} PRIVATE ENABLE_EMULATOR)
    find_package(CLI11 CONFIG REQUIRED)
    target_link_libraries(${PROJECT_NAME} PRIVATE CLI11::CLI11)
endif()

# Define FHS paths for matrix builds (emulator uses local paths; source files
# provide fallback defaults so the build is not broken without the defines).
if(ENABLE_EMULATOR)
    # Local writable paths for development — no sudo needed.
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        LED_MATRIX_DATA_DIR="${CMAKE_INSTALL_PREFIX}/data"
        LED_MATRIX_SHARE_DIR="${CMAKE_INSTALL_PREFIX}/share/led-matrix"
    )
elseif(NOT ENABLE_DESKTOP)
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        LED_MATRIX_DATA_DIR="/var/lib/led-matrix"
        LED_MATRIX_SHARE_DIR="/usr/share/led-matrix"
    )
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE SharedToolsCommon)
if(ENABLE_DESKTOP)
    target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src_desktop)
    target_link_libraries(${PROJECT_NAME} PRIVATE SharedToolsCommon)
    target_link_libraries(${PROJECT_NAME} PRIVATE SharedToolsDesktop)

    if(DESKTOP_DEBUG_CONSOLE)
        add_definitions(-DUSE_DESKTOP_CONSOLE)
    else()
        set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()
else()
    target_include_directories(${PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src_matrix
    )

    target_link_libraries(${PROJECT_NAME} PRIVATE SharedToolsMatrix)
    # HTTP Server
    find_package(restinio REQUIRED)
    find_package(magic_enum CONFIG REQUIRED)

    target_link_libraries(${PROJECT_NAME} PRIVATE restinio::restinio magic_enum::magic_enum)

    # GraphicsMagick (via vcpkg pkg-config to resolve transitive deps)

    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GraphicsMagick REQUIRED IMPORTED_TARGET GraphicsMagick++)
    target_link_libraries(${PROJECT_NAME} PRIVATE PkgConfig::GraphicsMagick)

    # HTTP Requests

    find_package(cpr CONFIG REQUIRED)
    target_link_libraries(${PROJECT_NAME} PRIVATE cpr::cpr)

    find_package(rpi-rgb-led-matrix CONFIG REQUIRED)

    target_link_libraries(${PROJECT_NAME} PRIVATE rpi_rgb_led_matrix::rpi-rgb-led-matrix)
    target_include_directories(${PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rpi-rgb-led-matrix/include
    )

    install(FILES
        "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib/librpi-rgb-led-matrix.so"
        DESTINATION "lib/led-matrix"
    )
endif()

# spdlog
find_package(spdlog CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE spdlog::spdlog)

# JSON
find_package(nlohmann_json 3.2.0 REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE nlohmann_json::nlohmann_json)


# Link plugins as well
target_link_libraries(${PROJECT_NAME} PRIVATE ${CMAKE_DL_LIBS})


# ---------------------------------------------------------------------------
# preview_gen: headless scene-preview GIF generator (emulator builds only)
# ---------------------------------------------------------------------------
if(ENABLE_EMULATOR)
    # Tunable preview parameters - override on the command line as needed.
    set(PREVIEW_FPS "15" CACHE STRING "Frames per second for scene preview GIFs")
    set(PREVIEW_FRAMES "90" CACHE STRING "Total frames per scene preview GIF (90 @ 15fps = 6 s)")
    set(PREVIEW_WIDTH "128" CACHE STRING "Preview GIF width (pixels)")
    set(PREVIEW_HEIGHT "128" CACHE STRING "Preview GIF height (pixels)")

    add_executable(preview_gen
        ${CMAKE_CURRENT_SOURCE_DIR}/src_preview_gen/main.cpp
    )

    target_compile_features(preview_gen PRIVATE cxx_std_23)
    target_compile_definitions(preview_gen PRIVATE ENABLE_EMULATOR)

    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GraphicsMagick REQUIRED IMPORTED_TARGET GraphicsMagick++)
    target_link_libraries(preview_gen PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        spdlog::spdlog
        nlohmann_json::nlohmann_json
        PkgConfig::GraphicsMagick
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        ${CMAKE_DL_LIBS}
    )

    # preview_gen loads plugins dynamically at runtime, so make the dependency
    # explicit when building this target (and the CTest smoke tests) directly.
    get_property(MATRIX_PLUGIN_TARGETS GLOBAL PROPERTY MATRIX_PLUGIN_TARGETS)
    if(MATRIX_PLUGIN_TARGETS)
        add_dependencies(preview_gen ${MATRIX_PLUGIN_TARGETS})
    endif()

    # Install the binary itself so users can manually generate/regenerate previews
    install(TARGETS preview_gen
        DESTINATION bin
    )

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
        SharedToolsCommon SharedToolsMatrix nlohmann_json::nlohmann_json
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
    # scenic and an audio-reactive shader so both preview contracts stay wired.
    find_program(SHADERTOY_PREVIEW_XVFB_RUN xvfb-run)
    if(WIN32 OR SHADERTOY_PREVIEW_XVFB_RUN OR DEFINED ENV{DISPLAY})
        add_test(NAME shadertoy_scene_preview_smoke
            COMMAND ${CMAKE_COMMAND} -E env ${PREVIEW_TEST_ENV}
                $<TARGET_FILE:preview_gen>
                --output ${CMAKE_BINARY_DIR}/shadertoy-preview-smoke-ctest
                --scenes shader:scenic_aurora,shader:music_neon_orbit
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

if(NOT ENABLE_DESKTOP)
    # Install scene previews from scene_previews/. The GIFs are NOT tracked in git
    # (they bloated clones): fetch them from the `scene-previews` release with
    # ./scripts/fetch_scene_previews.sh, regenerate with
    # ./scripts/generate_scene_previews.sh and publish with
    # ./scripts/publish_scene_previews.sh.
    file(GLOB _scene_preview_gifs "${CMAKE_CURRENT_SOURCE_DIR}/scene_previews/*.gif")
    if(NOT _scene_preview_gifs)
        message(WARNING "scene_previews/ has no GIFs; the package will have no scene thumbnails. Run scripts/fetch_scene_previews.sh")
    endif()

    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/scene_previews/"
        DESTINATION share/led-matrix/scene_previews
        OPTIONAL
        FILES_MATCHING PATTERN "*.gif"
    )
endif()

if(NOT SKIP_WEB_BUILD AND NOT ENABLE_DESKTOP)
    # Check for Node.js
    find_program(NODEJS node)
    if(NOT NODEJS)
        message(FATAL_ERROR "Node.js not found! Please install Node.js.")
    endif()

    # Check for pnpm
    find_program(PNPM pnpm)
    if(NOT PNPM)
        message(FATAL_ERROR "pnpm not found! Please install pnpm.")
    endif()

    # Install React web dependencies
    add_custom_target(react_web_install ALL
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/install_deps.sh"
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Installing React web dependencies"
    )

    # Build web version, depends on install
    add_custom_target(react_web_build ALL
        COMMAND ${PNPM} run build
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/react-web
        COMMENT "Building React web version"
        DEPENDS react_web_install
    )

    # Make main target depend on react_web_build
    add_dependencies(${PROJECT_NAME} react_web_build)
endif()

set(INSTALL_DESTINATION "bin")

# Install target
install(TARGETS ${PROJECT_NAME}
    DESTINATION ${INSTALL_DESTINATION}
)

# Install vcpkg package licenses
# Find all copyright files during configure step
file(GLOB_RECURSE COPYRIGHT_FILES
    "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/share/*/copyright")

# Only set up install rules for directories that actually contain copyright files
foreach(COPYRIGHT_FILE ${COPYRIGHT_FILES})
    get_filename_component(PACKAGE_DIR "${COPYRIGHT_FILE}" DIRECTORY)
    get_filename_component(PACKAGE_NAME "${PACKAGE_DIR}" NAME)

    if(ENABLE_DESKTOP)
        install(FILES "${COPYRIGHT_FILE}"
            DESTINATION "share/doc/led-matrix-desktop/licenses/${PACKAGE_NAME}")
    else()
        install(FILES "${COPYRIGHT_FILE}"
            DESTINATION "share/doc/led-matrix/licenses/${PACKAGE_NAME}")
    endif()
endforeach()

# Create plugins directory
if(ENABLE_DESKTOP)
    install(DIRECTORY DESTINATION "lib/led-matrix-desktop/plugins")
else()
    install(DIRECTORY DESTINATION "lib/led-matrix/plugins")
endif()

if(NOT ENABLE_DESKTOP)
    # Install whatever frontend build is present, unconditionally.
    #
    # SKIP_WEB_BUILD must only skip *building* react-web/dist (see the
    # react_web_* targets above). Gating this install rule on SKIP_WEB_BUILD
    # used to silently ship a package with no web UI at all, because CI builds
    # the frontend in the `prepare` job and passes the result in via the
    # web-build artifact while configuring with -DSKIP_WEB_BUILD=ON.
    # OPTIONAL keeps a fresh tree that has never built the frontend working.
    install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/react-web/dist/
        DESTINATION share/led-matrix/web
        OPTIONAL
    )

    # Add sync to RPI if enabled
    option(SYNC_TO_RPI "Sync to Raspberry Pi after install" OFF)
    if(SYNC_TO_RPI)
        install(CODE "execute_process(COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/sync.sh)")
    endif()

    install(TARGETS SharedToolsCommon SharedToolsMatrix
        RUNTIME DESTINATION lib/led-matrix      # .dll (Windows)
        ARCHIVE DESTINATION lib/led-matrix      # .lib (Windows static or import lib)
        LIBRARY DESTINATION lib/led-matrix      # .so/.dylib (Unix)
    )

    # Install fonts to shared data directory
    install(FILES
        "${RPI_RGB_LED_MATRIX_FONTS_DIR}/7x13.bdf"
        DESTINATION "share/led-matrix"
    )
else()
    set(DESKTOP_SHARED_TARGETS SharedToolsCommon SharedToolsDesktop)
    if(ENABLE_SCENE_WORKER)
        list(APPEND DESKTOP_SHARED_TARGETS SharedToolsMatrix)
    endif()
    install(TARGETS ${DESKTOP_SHARED_TARGETS}
        RUNTIME DESTINATION bin                         # .dll (Windows)
        ARCHIVE DESTINATION lib/led-matrix-desktop      # .lib (Windows static or import lib)
        LIBRARY DESTINATION lib/led-matrix-desktop      # .so/.dylib (Unix)
    )
    if(WIN32)
        # The Windows triplet uses dynamic linkage. CMake/vcpkg applocal makes
        # build-tree targets runnable, but CPack only sees explicit install
        # rules. Bundle the release vcpkg DLL set so the desktop executable,
        # scene worker, and dynamically loaded scene plugins are self-contained.
        install(DIRECTORY
            "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/bin/"
            DESTINATION bin
            FILES_MATCHING PATTERN "*.dll"
        )
    endif()
    if(ENABLE_SCENE_WORKER AND NOT WIN32)
        # The headless worker directly imports the emulator build of the matrix
        # library. Unlike Windows (where vcpkg DLLs are copied to bin by the
        # desktop runtime install rules), Unix packages must install this vcpkg
        # shared object explicitly beside SharedToolsMatrix.
        find_package(rpi-rgb-led-matrix CONFIG REQUIRED)
        install(FILES "$<TARGET_FILE:rpi_rgb_led_matrix::rpi-rgb-led-matrix>"
            DESTINATION lib/led-matrix-desktop
        )
    endif()

endif()



if(ENABLE_DESKTOP)

    # -------------------
    # CPack configuration
    # -------------------
    if(WIN32)
        # Ship the MSVC runtime next to the exe (app-local), so the per-user
        # install runs without the VC++ Redistributable. InstallRequiredSystemLibraries
        # does nothing with clang++, so pick the newest CRT redist folder ourselves.
        set(_crt_dirs "")
        if(DEFINED ENV{VCToolsRedistDir})
            file(TO_CMAKE_PATH "$ENV{VCToolsRedistDir}" _redist)
            file(GLOB _crt_dirs LIST_DIRECTORIES true "${_redist}/x64/Microsoft.VC*.CRT")
        endif()
        if(NOT _crt_dirs)
            set(_pf86 "ProgramFiles(x86)")
            find_program(LED_MATRIX_VSWHERE vswhere PATHS "$ENV{${_pf86}}/Microsoft Visual Studio/Installer")
            if(LED_MATRIX_VSWHERE)
                execute_process(COMMAND "${LED_MATRIX_VSWHERE}" -latest -products * -property installationPath
                    OUTPUT_VARIABLE _vs_path OUTPUT_STRIP_TRAILING_WHITESPACE)
                file(TO_CMAKE_PATH "${_vs_path}" _vs_path)
                file(GLOB _crt_dirs LIST_DIRECTORIES true "${_vs_path}/VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT")
            endif()
        endif()
        if(_crt_dirs)
            list(SORT _crt_dirs COMPARE NATURAL ORDER DESCENDING)
            list(GET _crt_dirs 0 _crt_dir)
            file(GLOB _crt_dlls "${_crt_dir}/*.dll")
            install(FILES ${_crt_dlls} DESTINATION bin)
            message(STATUS "Bundling the MSVC runtime from ${_crt_dir}")
        else()
            message(WARNING "MSVC runtime redist not found: the desktop package will need the VC++ Redistributable")
        endif()
    endif()
    set(CPACK_PACKAGE_NAME "led-matrix-desktop")
    set(CPACK_PACKAGE_VENDOR "sshcrack")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "LED Matrix Project Desktop Application (used to control led-matrix)")
    set(CPACK_PACKAGE_VERSION_MAJOR "${PROJECT_VERSION_MAJOR}")
    set(CPACK_PACKAGE_VERSION_MINOR "${PROJECT_VERSION_MINOR}")
    set(CPACK_PACKAGE_VERSION_PATCH "${PROJECT_VERSION_PATCH}")
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
    set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
    set(CPACK_PACKAGE_CONTACT "hendrik@sshcrack.me")

    if(WIN32)
        # A ZIP plus a per-user setup .exe built from it (packaging/windows/):
        # the app installs to %LOCALAPPDATA% and updates itself, no admin rights.
        set(CPACK_GENERATOR "ZIP")
        set(CPACK_SYSTEM_NAME "win64")
        set(CPACK_LED_MATRIX_SETUP_NSI "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/setup.nsi")
        set(CPACK_LED_MATRIX_SETUP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/src_desktop/assets/app_settings/icon.ico")
        set(CPACK_POST_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/build_setup.cmake")
    else()
        set(CPACK_GENERATOR "DEB;TGZ")

        # --- Debian-specific settings ---
        # Install prefix for DEB packages (files land at /usr/bin, /usr/lib/..., etc.)
        set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")

        set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
        set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "amd64")

        # Runtime dependencies: dbus (used via pkg-config), and common GUI libs
        # pulled in by hello-imgui / SDL / X11.  List only what dpkg won't
        # auto-detect via shlibs so the package still installs on a minimal system.
        set(CPACK_DEBIAN_PACKAGE_DEPENDS
            "libc6 (>= 2.17), libstdc++6 (>= 10), libdbus-1-3, libgl1")

        set(CPACK_DEBIAN_PACKAGE_DESCRIPTION
            "LED Matrix Desktop Controller\n"
            " A desktop application for controlling RGB LED matrix panels\n"
            " connected to a Raspberry Pi.  Communicates with the on-device\n"
            " led-matrix service over the network.")

        # Generate a proper changelog.Debian.gz so lintian is happy
        # (content is minimal; a real changelog lives in the git history)
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/changelog.Debian"
            "led-matrix-desktop (${PROJECT_VERSION}) stable; urgency=low\n\n"
            "  * See https://github.com/sshcrack/led-matrix/releases\n\n"
            " -- sshcrack <hendrik@sshcrack.me>  Sat, 01 Jan 2000 00:00:00 +0000\n")
        set(CPACK_DEBIAN_CHANGELOG "${CMAKE_CURRENT_BINARY_DIR}/changelog.Debian")

        # Install a .desktop file so the app appears in application launchers
        set(DESKTOP_FILE_CONTENT
            "[Desktop Entry]\nType=Application\nName=LED Matrix Controller\n"
            "Comment=Control your RGB LED matrix panels\n"
            "Exec=/usr/bin/led-matrix-desktop\n"
            "Icon=led-matrix-desktop\n"
            "Categories=Utility;\n"
            "Terminal=false\n")
        file(WRITE "${CMAKE_BINARY_DIR}/led-matrix-desktop.desktop" ${DESKTOP_FILE_CONTENT})
        install(FILES "${CMAKE_BINARY_DIR}/led-matrix-desktop.desktop"
            DESTINATION share/applications)

        # Install app icon so the desktop entry finds it
        install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/src_desktop/assets/app_settings/icon.png"
            DESTINATION share/icons/hicolor/512x512/apps
            RENAME led-matrix-desktop.png
        )
        install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/src_desktop/assets/app_settings/icon.svg"
            DESTINATION share/icons/hicolor/scalable/apps
            RENAME led-matrix-desktop.svg
        )
        install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/src_desktop/assets/app_settings/icon.png"
            DESTINATION share/pixmaps
            RENAME led-matrix-desktop.png
        )

        # Post-install / pre-remove scripts are not strictly needed but make
        # dpkg -i work cleanly on a system without the icon cache already primed.
        set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
            "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian/postinst"
            "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian/prerm")
    endif()
    include(CPack)
else()
    include(InstallRequiredSystemLibraries)
    set(CPACK_PACKAGE_NAME "led-matrix")
    set(CPACK_PACKAGE_VENDOR "sshcrack")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "LED Matrix Controller (Raspberry Pi)")
    set(CPACK_PACKAGE_VERSION_MAJOR "${PROJECT_VERSION_MAJOR}")
    set(CPACK_PACKAGE_VERSION_MINOR "${PROJECT_VERSION_MINOR}")
    set(CPACK_PACKAGE_VERSION_PATCH "${PROJECT_VERSION_PATCH}")
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
    set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
    set(CPACK_PACKAGE_CONTACT "hendrik@sshcrack.me")

    # --- DEB + TGZ ---
    set(CPACK_GENERATOR "DEB;TGZ")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_SYSTEM_NAME "arm64")
    set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "arm64")
    set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
    set(CPACK_DEBIAN_PACKAGE_DEPENDS
        "libc6 (>= 2.17), libstdc++6 (>= 12), debconf, jq, curl, ca-certificates, util-linux, systemd")
    # Collects core dumps of the service (see LimitCORE in led-matrix.service).
    set(CPACK_DEBIAN_PACKAGE_SUGGESTS "systemd-coredump, gdb")
    set(CPACK_DEBIAN_PACKAGE_DESCRIPTION
        "LED Matrix Controller (Raspberry Pi)\n"
        " Service binary for driving RGB LED matrix panels on arm64 Raspberry Pi.\n"
        " Controls the display hardware and serves a web-based UI for configuration.\n"
        " After GPIO initialisation the process drops privileges to pi:pi.\n"
        " See https://github.com/sshcrack/led-matrix")

    set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/config"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/templates"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/postinst"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/prerm"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/postrm")

    # NB: the DEB generator ignores CPACK_PACKAGE_FILE_NAME and uses
    # CPACK_DEBIAN_FILE_NAME instead ("CPACK_DEBIAN_PACKAGE_FILE_NAME" is not
    # a real variable — a previous typo of that name silently produced the
    # default hyphenated name and broke the release upload expecting "_arm64").
    set(CPACK_PACKAGE_FILE_NAME "led-matrix-${PROJECT_VERSION}-arm64")
    set(CPACK_DEBIAN_FILE_NAME "led-matrix-${PROJECT_VERSION}_arm64.deb")
    # xz: about half the download of the default gzip.
    set(CPACK_DEBIAN_COMPRESSION_TYPE xz)

    # Debug info goes to its own archive, not to the Pi (docs/DEBUG_SYMBOLS.md).
    if(CMAKE_CROSSCOMPILING)
        set(CPACK_LED_MATRIX_OBJCOPY "${CMAKE_OBJCOPY}")
        set(CPACK_LED_MATRIX_READELF "${CMAKE_READELF}")
        set(CPACK_LED_MATRIX_SYMBOLS_FILE
            "${CMAKE_BINARY_DIR}/led-matrix-${PROJECT_VERSION}-arm64-debug-symbols.tar.xz")
        set(CPACK_PRE_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/split_debug_symbols.cmake")
    endif()

    # Refuse to build a DEB/TGZ without the web UI instead of shipping a
    # package whose matrix serves 403 {"error":"Invalid path"} for /web/.
    # Must be set before include(CPack). CPack `include()`s this file right
    # after reading its own configuration, so it is the reliable hook here —
    # a `package` target does not exist yet at configure time to depend on.
    set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_CURRENT_BINARY_DIR}/cpack_verify_web_assets.cmake")
    file(WRITE "${CPACK_PROJECT_CONFIG_FILE}"
"set(LED_MATRIX_SKIP_WEB_BUILD \"${SKIP_WEB_BUILD}\")\n"
"set(LED_MATRIX_WEB_DIST \"${CMAKE_CURRENT_SOURCE_DIR}/react-web/dist\")\n"
"include(\"${CMAKE_CURRENT_SOURCE_DIR}/cmake/verify_web_assets.cmake\")\n")

    include(CPack)
endif()

# The transport can be exercised on the real Pi without opening GPIO or
# creating a matrix. The emulator preset additionally checks canvas readback.
if(NOT ENABLE_EMULATOR AND NOT ENABLE_DESKTOP)
    add_executable(remote_render_smoke ${CMAKE_CURRENT_SOURCE_DIR}/tests/remote_render_smoke.cpp)
    target_compile_features(remote_render_smoke PRIVATE cxx_std_23)
    target_compile_definitions(remote_render_smoke PRIVATE PLUGIN_NAME="RenderOffload")
    target_link_libraries(remote_render_smoke PRIVATE
        RenderOffload SharedToolsCommon SharedToolsMatrix rpi_rgb_led_matrix::rpi-rgb-led-matrix
        spdlog::spdlog fmt::fmt PkgConfig::GraphicsMagick)
endif()

add_executable(frame_cadence_smoke tests/frame_cadence_smoke.cpp)
target_compile_features(frame_cadence_smoke PRIVATE cxx_std_23)
target_include_directories(frame_cadence_smoke PRIVATE shared/common/include)
add_test(NAME frame_cadence_smoke COMMAND frame_cadence_smoke)

# Extra warnings for our own targets (not thirdparty/ submodules or vcpkg).
led_matrix_enable_project_warnings()
