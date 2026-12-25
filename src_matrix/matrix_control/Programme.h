#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "AutomaticDirector.h"
#include "SceneLabRuntime.h"
#include "SceneScheduler.h"
#include "TransitionPlanner.h"
#include "shared/common/timesource/TimeSource.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/runtime_inputs.h"

/// Decides what plays, for how long and what follows. One adapter per playback
/// mode; CanvasCoordinator renders whatever its programme says and knows no modes.
///
/// The coordinator calls it in this order, once per scene:
///   active -> next -> ready -> begin -> preselect -> start -> finished ->
///   successor (only without a preselected scene) -> transition -> round_ended
/// A scene that already appeared through a transition skips `next`.
class Programme {
public:
    using ScenePtr = std::shared_ptr<Scenes::Scene>;
    using InputsFn = std::function<RuntimeInputs::Snapshot()>;

    struct Presentation {
        tmillis_t duration_ms = 0;
        /// Extra time the scene may stay while a handoff waits for its moment.
        tmillis_t grace_ms = 0;
    };
    struct Result {
        bool early_exit = false;
        bool skipped = false;
        /// Playback restarts or the daemon shuts down.
        bool interrupted = false;
    };
    struct Transition {
        tmillis_t duration_ms = 0;
        std::string name = "blend";
        tmillis_t delay_ms = 0;
    };

    virtual ~Programme() = default;

    /// False ends the run.
    [[nodiscard]] virtual bool active() { return true; }
    /// Null shows the fallback picture and asks again.
    [[nodiscard]] virtual ScenePtr next(const RuntimeInputs::Snapshot& inputs) = 0;
    /// False shows the fallback picture instead of `scene` and asks again.
    [[nodiscard]] virtual bool ready(const ScenePtr&) { return true; }
    [[nodiscard]] virtual Presentation begin(const ScenePtr& scene, const RuntimeInputs::Snapshot& inputs) = 0;
    /// A successor that must be ready before `scene` starts.
    [[nodiscard]] virtual ScenePtr preselect(const ScenePtr&, const RuntimeInputs::Snapshot&) { return nullptr; }
    /// Polled while `scene` plays; false ends it. Empty when nothing can be lost.
    [[nodiscard]] virtual std::function<bool()> inputs_check(const ScenePtr&) { return {}; }
    /// `scene` goes on the panel now. The returned check is polled while it plays;
    /// true asks for a handoff before its time is up.
    [[nodiscard]] virtual std::function<bool()> start(const ScenePtr&) { return {}; }
    /// `scene` is done. True hands off to a successor.
    [[nodiscard]] virtual bool finished(const ScenePtr&, const Result& result) { return !result.early_exit; }
    [[nodiscard]] virtual ScenePtr successor(const ScenePtr&) { return nullptr; }
    [[nodiscard]] virtual Transition transition(const ScenePtr&, const ScenePtr&) { return {}; }
    virtual void round_ended() {}
};

/// Plays the scenes of a preset by weight.
class ManualProgramme final : public Programme {
public:
    ManualProgramme(std::shared_ptr<ConfigData::Preset> preset, InputsFn inputs);

    ScenePtr next(const RuntimeInputs::Snapshot& inputs) override;
    Presentation begin(const ScenePtr& scene, const RuntimeInputs::Snapshot& inputs) override;
    ScenePtr preselect(const ScenePtr& scene, const RuntimeInputs::Snapshot& inputs) override;
    std::function<bool()> inputs_check(const ScenePtr& scene) override;
    Transition transition(const ScenePtr&, const ScenePtr&) override { return transition_; }

private:
    std::shared_ptr<ConfigData::Preset> preset_;
    InputsFn inputs_;
    SceneScheduler scheduler_;
    tmillis_t duration_ms_ = 0;
    Transition transition_;
};

/// Holds the one scene of a Scene Lab session until its lease ends.
class LabProgramme final : public Programme {
public:
    LabProgramme(SceneLabRuntime::Snapshot session, InputsFn inputs);

    bool active() override;
    ScenePtr next(const RuntimeInputs::Snapshot&) override { return session_.scene; }
    bool ready(const ScenePtr& scene) override;
    Presentation begin(const ScenePtr&, const RuntimeInputs::Snapshot&) override { return {.duration_ms = 3600000}; }
    std::function<bool()> inputs_check(const ScenePtr& scene) override;

private:
    SceneLabRuntime::Snapshot session_;
    InputsFn inputs_;
};

/// Repeats one scene (`--scene` of the emulator).
class PinnedProgramme final : public Programme {
public:
    explicit PinnedProgramme(ScenePtr scene) : scene_(std::move(scene)) {}

    ScenePtr next(const RuntimeInputs::Snapshot&) override { return scene_; }
    Presentation begin(const ScenePtr& scene, const RuntimeInputs::Snapshot&) override { return {.duration_ms = scene->get_duration()}; }

private:
    ScenePtr scene_;
};

/// Automatic Mode: owns the Director and its session (seed, preferences, visual
/// journey, diagnostics), which outlives single runs.
class AutomaticProgramme final : public Programme {
public:
    AutomaticProgramme(Config::MainConfig* config, TimeSource* time_source, InputsFn inputs, AutomaticDirector::OffloadRule offloadable);

    /// Picks up a changed seed and publishes the Director's state. Called for
    /// every playback run, whatever its mode.
    void begin_run();
    /// Keeps the recently shown scenes in this file, so a restart continues the
    /// rotation. Without one they are only remembered in memory.
    void set_recent_file(std::filesystem::path file);
    /// Creates the scenes of Automatic Mode from the loaded plugins, once.
    void ensure_catalog();

    ScenePtr next(const RuntimeInputs::Snapshot& inputs) override;
    Presentation begin(const ScenePtr& scene, const RuntimeInputs::Snapshot& inputs) override;
    std::function<bool()> inputs_check(const ScenePtr& scene) override;
    std::function<bool()> start(const ScenePtr& scene) override;
    bool finished(const ScenePtr& scene, const Result& result) override;
    ScenePtr successor(const ScenePtr& scene) override;
    Transition transition(const ScenePtr& from, const ScenePtr& to) override;
    void round_ended() override;

    /// Why the last scene ended early, and how the last choice was ranked (director_music_sim).
    [[nodiscard]] const std::string& switch_reason() const { return switch_reason_; }
    [[nodiscard]] const AutomaticDirector::Decision& last_decision() const { return decision_; }

private:
    void sync_seed();
    void sync_preferences();
    void prepare_scenes(const RuntimeInputs::Snapshot& inputs);
    void advance_journey();
    void publish_state();
    void save_recent();
    ScenePtr choose(const RuntimeInputs::Snapshot& inputs, const std::string& exclude, const ScenePtr& preferred = nullptr);
    bool switch_requested(const ScenePtr& scene);

    Config::MainConfig* config_;
    TimeSource* time_source_;
    InputsFn inputs_;
    AutomaticDirector director_;
    TransitionPlanner planner_;
    SceneScheduler scheduler_;
    std::vector<ScenePtr> scenes_;
    std::shared_ptr<ConfigData::Preset> preset_;
    std::filesystem::path recent_file_;
    std::optional<tmillis_t> recent_saved_ms_;
    std::uint64_t generation_ = 0;
    std::optional<std::uint64_t> preferences_version_;
    tmillis_t journey_updated_ms_ = 0;

    // The scene on the panel.
    tmillis_t duration_ms_ = 0;
    tmillis_t started_ms_ = 0;
    tmillis_t next_background_ms_ = 0;
    std::uint64_t errors_before_ = 0;
    bool switch_triggered_ = false;
    ScenePtr preferred_;
    Transition transition_;
    std::string switch_reason_;
    AutomaticDirector::Decision decision_;
};
