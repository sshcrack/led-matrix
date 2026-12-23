#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <optional>

#include "AutomaticDirector.h"
#include "FrameSink.h"
#include "MatrixPresenter.h"
#include "SceneRenderer.h"
#include "SceneScheduler.h"
#include "TransitionEngine.h"
#include "TransitionPlanner.h"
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

    /// The next scene appears with the startup animation.
    void arm_startup() { frame_sink_.arm_wake(PowerAnimation::Kind::Boot); }
    void fade_out() { frame_sink_.fade_out(); }
    void run(std::shared_ptr<Scenes::Scene> pinned_scene = nullptr);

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

    SceneScheduler scheduler_;
    AutomaticDirector automatic_director_;
    std::uint64_t automatic_director_generation_ = 0;
    std::optional<std::uint64_t> automatic_preferences_version_;
    TransitionPlanner transition_planner_;
    std::vector<std::shared_ptr<Scenes::Scene>> automatic_scenes_;
    std::shared_ptr<ConfigData::Preset> automatic_preset_;

    void ensure_automatic_catalog();
    void sync_director_seed();
    void sync_automatic_preferences();
    void prepare_automatic_scenes(const RuntimeInputs::Snapshot &runtime_inputs);
    /// Every frame, scene or transition, reaches the panel through this sink.
    FrameSink frame_sink_;
    /// One owner of the desktop render session across scene and transition phases.
    DesktopHandoff desktop_handoff_;
    SceneRenderer renderer_;
    TransitionEngine transition_engine_;
};
