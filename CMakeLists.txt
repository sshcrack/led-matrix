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

set(VERSION 1.31.2)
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
        src_desktop/lid_monitor.cpp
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

include(cmake/SceneWorker.cmake)
include(cmake/SharedTests.cmake)
include(cmake/DesktopTests.cmake)

if(ENABLE_DESKTOP)
    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "led-matrix-desktop")
    if(NOT WIN32)
        find_package(PkgConfig REQUIRED) # Include functions provided by PkgConfig module.

        pkg_check_modules(DBUS REQUIRED dbus-1) # This calls pkgconfig with appropriate arguments
        # Use results of pkg_check_modules() call.
        include_directories(${DBUS_INCLUDE_DIRS})
        link_directories(${DBUS_LIBRARY_DIRS})

        target_link_libraries(${PROJECT_NAME} PRIVATE ${DBUS_LIBRARIES})
    else()
        target_link_libraries(${PROJECT_NAME} PRIVATE comctl32)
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


include(cmake/PreviewGenerator.cmake)
include(cmake/EmulatorTests.cmake)
include(cmake/WebBuild.cmake)
include(cmake/Install.cmake)
include(cmake/Packaging.cmake)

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
