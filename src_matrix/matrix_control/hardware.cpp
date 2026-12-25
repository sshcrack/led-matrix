#include <csignal>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <restinio/websocket/websocket.hpp>

#include "LiveFrameSnapshot.h"
#include "MatrixPresenter.h"
#include "canvas.h"
#include "halo/halo_service.h"
#include "led-matrix.h"
#include "playback_watchdog.h"
#include "server/desktop_ws.h"
#include "shared/common/timesource/TimeSource.h"
#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/interrupt.h"
#include "shared/matrix/runtime_inputs.h"
#include "shared/matrix/server/common.h"
#include "shared/matrix/server/server_utils.h"
#include "shared/matrix/utils/shared.h"  // PlaybackControl
#include "spdlog/spdlog.h"

#ifndef LED_MATRIX_DATA_DIR
#define LED_MATRIX_DATA_DIR "."
#endif

using namespace rgb_matrix;
using namespace spdlog;

static std::unique_ptr<MatrixPresenter> create_presenter(RGBMatrixBase *matrix)
{
    if (matrix->AsEmulator())
        return std::make_unique<EmulatorPresenter>(matrix);
    return std::make_unique<NoopPresenter>(matrix);
}

void hardware_mainloop(rgb_matrix::RGBMatrixBase* matrix, PostProcessor* post_processor, TransitionManager* transition_manager,
                       Config::MainConfig* cfg, Server::DesktopHub* desktop_hub, std::shared_ptr<Scenes::Scene> pinned_scene)
{
    info("Press Ctrl+C to quit");

    WallClock wall_clock;
    auto presenter = create_presenter(matrix);

    // Desktops learn the active scene by name: on connect (active_scene())
    // and on every change (broadcast). No scene object is kept here, so no
    // reference to plugin code outlives the hardware loop.
    auto set_curr_scene = [desktop_hub](const std::shared_ptr<Scenes::Scene>& scene) {
        desktop_hub->set_active_scene(scene ? scene->get_name() : std::string{});
    };

    auto broadcast = [desktop_hub](const std::string& name) { desktop_hub->broadcast("active:" + name); };

    CanvasCoordinator coordinator(matrix, &wall_clock, post_processor, transition_manager, presenter.get(), cfg,
                                  &PlaybackControl::restart_flag(), &Shutdown::flag(), RuntimeInputs::snapshot, set_curr_scene, broadcast);

    // Long enough for a scene that loads or downloads media before its first frame.
#ifdef ENABLE_EMULATOR
    constexpr int watchdog_seconds = 0;
#else
    constexpr int watchdog_seconds = 120;
#endif
    const PlaybackWatchdog::Guard watchdog(PlaybackWatchdog::limits_from_env(watchdog_seconds));

    coordinator.set_recent_scenes_file(std::filesystem::path(LED_MATRIX_DATA_DIR) / "automatic_recent.json");
    coordinator.arm_startup();
    string last_scheduled_preset = "";

    while (!Shutdown::requested()) {
        // Consume pending restart requests before sampling schedule, power and
        // playback state: a request made after this point (e.g. power off right
        // after the check below) stays set and ends the next run() instead of
        // being lost.
        PlaybackControl::report_progress();
        PlaybackControl::acknowledge();
        if (Shutdown::requested())
            break;  // a shutdown signal may have landed right before the clear

        if (cfg->is_scheduling_enabled()) {
            auto active_preset = cfg->get_active_scheduled_preset();
            if (active_preset.has_value() && active_preset.value() != last_scheduled_preset)
            {
                debug("Switching to scheduled preset: {}", active_preset.value());
                cfg->set_curr(active_preset.value());
                last_scheduled_preset = active_preset.value();
                cfg->set_scheduled_off(false);
                Server::broadcast_matrix_enabled(*desktop_hub, !cfg->is_turned_off());
            }
            else if (!active_preset.has_value() && !last_scheduled_preset.empty())
            {

                debug("No active schedule, clearing scheduled preset and turning off canvas");
                last_scheduled_preset = "";
                cfg->set_scheduled_off(true);
                Server::broadcast_matrix_enabled(*desktop_hub, false);
            }
        }

        if (!cfg->is_turned_off()) {
            coordinator.run(pinned_scene);
            debug("Outer loop iteration, checking again...");
            continue;
        }

        coordinator.fade_out();
        matrix->Clear();
        LiveFrame::SnapshotStore::instance().publish_solid_if_requested(
            matrix->width(), matrix->height(), 0, 0, 0);
        for (int i = 0; i < 20 && !Shutdown::requested() && !PlaybackControl::restart_flag().load(); ++i) SleepMillis(50);
    }

    coordinator.fade_out();
    if (const int signo = Shutdown::last_signal())
        info("Interrupt signal received: {}", signo);
    info("Finished, shutting down...");
}

int start_hardware_mainloop(rgb_matrix::RGBMatrixBase* matrix, PostProcessor* post_processor, TransitionManager* transition_manager,
                            Config::MainConfig* cfg, Server::DesktopHub* desktop_hub, std::shared_ptr<Scenes::Scene> pinned_scene)
{
    Shutdown::install_signal_handlers(true);

    debug("Running hardware mainloop...");
    hardware_mainloop(matrix, post_processor, transition_manager, cfg, desktop_hub, pinned_scene);
    return 0;
}
