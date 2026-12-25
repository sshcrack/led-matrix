#pragma once

#include <atomic>
#include <functional>
#include <memory>

#include "FrameSink.h"
#include "MatrixPresenter.h"
#include "Programme.h"
#include "SceneRenderer.h"
#include "TransitionEngine.h"
#include "led-matrix.h"
#include "shared/common/timesource/TimeSource.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/post_processor.h"
#include "shared/matrix/runtime_inputs.h"
#include "shared/matrix/transition_manager.h"

using rgb_matrix::FrameCanvas;
using rgb_matrix::RGBMatrixBase;

class CanvasCoordinator {
public:
    CanvasCoordinator(RGBMatrixBase *matrix,
                      TimeSource *time_source,
                      PostProcessor *post_processor,
                      TransitionManager *transition_manager,
                      MatrixPresenter *presenter,
                      Config::MainConfig *cfg,
                      const std::atomic<bool> *exit_flag,
                      const std::atomic<bool> *interrupt_flag,
                      std::function<RuntimeInputs::Snapshot()> runtime_inputs,
                      std::function<void(std::shared_ptr<Scenes::Scene>)> set_curr_scene,
                      std::function<void(const std::string &)> broadcast);
    ~CanvasCoordinator();

    /// Where Automatic Mode remembers the recently shown scenes across restarts.
    void set_recent_scenes_file(std::filesystem::path file) { automatic_.set_recent_file(std::move(file)); }
    /// The next scene appears with the startup animation.
    void arm_startup() { frame_sink_.arm_wake(PowerAnimation::Kind::Boot); }
    void fade_out() { frame_sink_.fade_out(); }
    /// Plays the configured mode (or `pinned_scene`) until playback restarts or stops.
    void run(std::shared_ptr<Scenes::Scene> pinned_scene = nullptr);
    /// Plays `programme`: picks its next scene, renders it, runs the transition.
    void run(Programme& programme);

private:
    RGBMatrixBase *matrix_;
    TimeSource *time_source_;
    PostProcessor* post_processor_;
    MatrixPresenter *presenter_;
    Config::MainConfig *config_;
    const std::atomic<bool> *exit_flag_;
    const std::atomic<bool> *interrupt_flag_;
    FrameCanvas *first_offscreen_canvas_ = nullptr;
    FrameCanvas *second_offscreen_canvas_ = nullptr;
    FrameCanvas *composite_offscreen_canvas_ = nullptr;
    std::shared_ptr<Scenes::Scene> forced_scene_;

    std::function<RuntimeInputs::Snapshot()> runtime_inputs_fn_;
    std::function<void(std::shared_ptr<Scenes::Scene>)> set_curr_scene_fn_;
    std::function<void(const std::string &)> broadcast_fn_;

    AutomaticProgramme automatic_;

    void prepare(const std::shared_ptr<Scenes::Scene>& scene);
    void show_fallback(tmillis_t wait_ms);
    void hand_off(Programme& programme, const std::shared_ptr<Scenes::Scene>& scene, const std::shared_ptr<Scenes::Scene>& next_scene);
    /// Every frame, scene or transition, reaches the panel through this sink.
    FrameSink frame_sink_;
    /// One owner of the desktop render session across scene and transition phases.
    DesktopHandoff desktop_handoff_;
    SceneRenderer renderer_;
    TransitionEngine transition_engine_;
};
