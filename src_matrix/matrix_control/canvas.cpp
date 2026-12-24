#include "canvas.h"

#include <algorithm>
#include <chrono>
#include <ctime>

#include "SceneLabRuntime.h"
#include "shared/matrix/diagnostics.h"
#include "shared/matrix/playback_control.h"
#include "shared/matrix/plugin_loader/loader.h"
#include "shared/matrix/utils/utils.h"
#include "spdlog/spdlog.h"

using namespace std;
using namespace spdlog;

CanvasCoordinator::CanvasCoordinator(RGBMatrixBase* matrix, TimeSource* time_source, PostProcessor* post_processor,
                                     TransitionManager* transition_manager, MatrixPresenter* presenter, Config::MainConfig* cfg,
                                     const std::atomic<bool>* exit_flag, const std::atomic<bool>* interrupt_flag,
                                     std::function<RuntimeInputs::Snapshot()> runtime_inputs,
                                     std::function<void(std::shared_ptr<Scenes::Scene>)> set_curr_scene,
                                     std::function<void(const std::string&)> broadcast)
    : matrix_(matrix),
      time_source_(time_source),
      post_processor_(post_processor),
      presenter_(presenter),
      config_(cfg),
      exit_flag_(exit_flag),
      interrupt_flag_(interrupt_flag),
      runtime_inputs_fn_(std::move(runtime_inputs)),
      set_curr_scene_fn_(std::move(set_curr_scene)),
      broadcast_fn_(std::move(broadcast)),
      automatic_director_(cfg->get_automatic_director_seed(),
                          [](const Scenes::Scene& scene) { return DesktopHandoff::offloadable(scene); }),
      frame_sink_(matrix, time_source, post_processor, presenter),
      renderer_(matrix, time_source, &frame_sink_, exit_flag, interrupt_flag, &desktop_handoff_),
      transition_engine_(time_source, transition_manager, &frame_sink_, exit_flag, interrupt_flag, &desktop_handoff_)
{
    frame_sink_.set_brightness_provider([cfg] { return cfg->get_brightness_schedule().current(); });
    // `exit_flag` is the playback restart request, `interrupt_flag` the shutdown.
    frame_sink_.set_interrupt_check([cfg, exit_flag, interrupt_flag] {
        if ((interrupt_flag && *interrupt_flag) || cfg->is_turned_off())
            return FrameSink::Interrupt::Stop;
        return *exit_flag ? FrameSink::Interrupt::Restart : FrameSink::Interrupt::None;
    });
    first_offscreen_canvas_ = matrix->CreateFrameCanvas();
    second_offscreen_canvas_ = matrix->CreateFrameCanvas();
    composite_offscreen_canvas_ = matrix->CreateFrameCanvas();
}

CanvasCoordinator::~CanvasCoordinator() = default;

void CanvasCoordinator::ensure_automatic_catalog()
{
    if (!automatic_scenes_.empty()) return;

    automatic_preset_ = std::make_shared<ConfigData::Preset>();
    automatic_preset_->transition_duration = 750;
    automatic_preset_->transition_name = "blend";
    automatic_preset_->display_name = "Automatic";

    for (const auto &wrapper : Plugins::PluginManager::instance()->get_scenes()) {
        if (!wrapper) continue;
        const auto descriptor = wrapper->get_default()->get_descriptor();
        if (!descriptor.automatic_eligible) continue;

        auto create_instance = [&](const std::string &variant_id) {
            auto instance = wrapper->create();
            instance->update_default_properties();
            instance->register_properties();
            if (!variant_id.empty()) instance->apply_variant(variant_id);
            else instance->load_properties(nlohmann::json::object());
            auto& scene = automatic_scenes_.emplace_back(std::move(instance));
            // User shader headers are editable while the daemon is running.
            if (!scene->get_name().starts_with("custom_shader:"))
                automatic_director_.prepare_look(scene, descriptor);
        };

        const bool follows_real_world = std::ranges::find(descriptor.tags, "environment-adaptive") != descriptor.tags.end();
        if (descriptor.variants.empty() || follows_real_world) create_instance("");
        for (const auto &variant : descriptor.variants) create_instance(variant.id);
    }
    info("Automatic Director catalog contains {} curated scene looks", automatic_scenes_.size());
}

void CanvasCoordinator::sync_director_seed()
{
    // Saving the seed does not restart playback, so it is picked up here: at
    // run() start and before every automatic scene choice (first pick and
    // the successor chosen for a transition).
    const auto configured_seed = config_->get_automatic_director_seed();
    const auto configured_generation = config_->get_automatic_director_generation();
    if (automatic_director_.seed() != configured_seed || automatic_director_generation_ != configured_generation) {
        automatic_director_.reseed(configured_seed);
        automatic_director_generation_ = configured_generation;
        info("Automatic Director reseeded with {}", configured_seed);
    }
}

void CanvasCoordinator::sync_automatic_preferences()
{
    const auto mode = AutomaticDirector::parse_mode(config_->get_automatic_director_mode()).value_or(AutomaticDirector::Mode::Mixed);
    if (automatic_director_.mode() != mode) {
        automatic_director_.set_mode(mode);
        info("Automatic Director mode: {}", AutomaticDirector::mode_name(mode));
    }
    const auto version = config_->get_automatic_preferences_version();
    if (automatic_preferences_version_ == version) return;
    automatic_director_.set_preferences(config_->get_automatic_preferences());
    automatic_preferences_version_ = version;
}

void CanvasCoordinator::prepare_automatic_scenes(const RuntimeInputs::Snapshot &runtime_inputs)
{
    for (const auto &scene : automatic_scenes_) {
        if (!scene) continue;
        try {
            scene->prepare_runtime(runtime_inputs);
        } catch (const std::exception &e) {
            Diagnostics::RuntimeDiagnostics::instance().record_scene_error(
                scene->get_name() + "/prepare", e.what());
            debug("Automatic background preparation for '{}' failed: {}", scene->get_name(), e.what());
        }
    }
}

void CanvasCoordinator::run(std::shared_ptr<Scenes::Scene> pinned_scene)
{
    sync_director_seed();
    Diagnostics::RuntimeDiagnostics::instance().set_director_state(automatic_director_.diagnostics());

    const auto lab_snapshot = SceneLabRuntime::instance().snapshot(runtime_inputs_fn_());
    const bool lab_mode = !pinned_scene && lab_snapshot.active && lab_snapshot.scene;
    const bool automatic_mode = !lab_mode && !pinned_scene && config_->is_automatic_mode();
    std::shared_ptr<ConfigData::Preset> preset;
    std::vector<std::shared_ptr<Scenes::Scene>> lab_scenes;
    const std::vector<std::shared_ptr<Scenes::Scene>> *scene_source = nullptr;
    if (lab_mode) {
        lab_scenes = {lab_snapshot.scene};
        preset = std::make_shared<ConfigData::Preset>();
        preset->display_name = "Scene Lab";
        preset->transition_duration = 0;
        preset->transition_name = "blend";
        scene_source = &lab_scenes;
    } else if (automatic_mode) {
        ensure_automatic_catalog();
        preset = automatic_preset_;
        scene_source = &automatic_scenes_;
    } else {
        preset = config_->get_curr();
        if (!preset) {
            error("config->get_curr() returned null, using fallback preset");
            preset = ConfigData::Preset::create_default();
        }
        scene_source = &preset->scenes;
    }

    // A coordinator run restarts when configuration/runtime mode changes.
    // Never carry a transition-preselected scene across that mode boundary.
    forced_scene_.reset();

    const auto &scenes = *scene_source;
    const int matrix_width = matrix_->width();
    const int matrix_height = matrix_->height();

    auto &first = first_offscreen_canvas_;
    auto &second = second_offscreen_canvas_;
    auto &composite = composite_offscreen_canvas_;

    auto journey_updated_ms = time_source_->now_ms();
    const auto advance_journey = [&] {
        const auto now = time_source_->now_ms();
        if (automatic_mode && now >= journey_updated_ms)
            automatic_director_.advance_journey(now - journey_updated_ms);
        journey_updated_ms = now;
    };

    int no_scene_count = 0;
    while (!*exit_flag_ && !(interrupt_flag_ && *interrupt_flag_)) {
        PlaybackControl::report_progress();
        if (lab_mode && !SceneLabRuntime::instance().lease_active(lab_snapshot.generation))
            return;
        advance_journey();
        const auto runtime_inputs = runtime_inputs_fn_();

        std::shared_ptr<Scenes::Scene> scene = lab_mode
            ? lab_snapshot.scene
            : (pinned_scene ? pinned_scene : forced_scene_);
        std::string exclude_name = scene ? scene->get_name() : "";
        forced_scene_ = nullptr;

        if (scene == nullptr) {
            if (automatic_mode) {
                sync_director_seed();
                sync_automatic_preferences();
                prepare_automatic_scenes(runtime_inputs);
                const auto decision = automatic_director_.choose(scenes, runtime_inputs, exclude_name);
                scene = decision.scene;
                Diagnostics::RuntimeDiagnostics::instance().set_director_state(automatic_director_.diagnostics());
            } else {
                auto weighted = scheduler_.build_weighted_scenes(scenes, runtime_inputs, exclude_name);
                scene = scheduler_.select_scene(weighted);
            }
        }

        if (scene == nullptr) {
            if (no_scene_count < 3)
                error("Could not find scene to display.");
            no_scene_count++;

            set_curr_scene_fn_(nullptr);
            renderer_.render_fallback();

            presenter_->present();

            SleepMillis(300);
            continue;
        }

        if (lab_mode) {
            const auto missing = RuntimeInputs::missing_required(
                scene->get_effective_runtime_inputs(), runtime_inputs_fn_());
            if (!missing.empty()) {
                set_curr_scene_fn_(nullptr);
                renderer_.render_fallback();
                presenter_->present();
                SleepMillis(250);
                continue;
            }
        }

        no_scene_count = 0;
        scene->set_post_effect_sink(post_processor_);
        if (!scene->is_initialized()) scene->initialize(matrix_width, matrix_height);
        const tmillis_t presentation_duration = lab_mode
            ? 3600000
            : (automatic_mode
                ? automatic_director_.presentation_duration(scene, runtime_inputs)
                : scene->get_duration());
        if (automatic_mode) automatic_director_.record_played(scene);
        // Automatic Mode ends scenes through the Director so a handoff can wait
        // briefly for a musical phrase; the deadline only bounds that wait.
        const tmillis_t end_ms = time_source_->now_ms() + presentation_duration
            + (automatic_mode ? AutomaticDirector::phrase_grace_ms : 0);

        set_curr_scene_fn_(scene);

        debug("Now displaying scene: {}", scene->get_name());
        broadcast_fn_(scene->get_name());

        std::shared_ptr<Scenes::Scene> next_scene;
        auto transition_duration =
            scheduler_.resolve_transition_duration(preset, scene);
        auto transition_name =
            scheduler_.resolve_transition_name(preset, scene);
        if (scheduler_.should_schedule_transition(transition_duration, presentation_duration)
            && !pinned_scene && !automatic_mode && !lab_mode) {
            auto weighted = scheduler_.build_weighted_scenes(scenes, runtime_inputs,
                scene != nullptr ? scene->get_name() : "");
            next_scene = scheduler_.select_scene(weighted);
            if (next_scene != nullptr)
                next_scene->set_post_effect_sink(post_processor_);
            if (next_scene != nullptr && !next_scene->is_initialized())
                next_scene->initialize(matrix_width, matrix_height);
        }

        std::function<bool()> inputs_still_available;
        if (!pinned_scene) {
            const auto input_spec = scene->get_effective_runtime_inputs();
            if (lab_mode) {
                const auto generation = lab_snapshot.generation;
                inputs_still_available = [this, input_spec, generation] {
                    return SceneLabRuntime::instance().lease_active(generation)
                        && RuntimeInputs::satisfies(input_spec, runtime_inputs_fn_());
                };
            } else if (!input_spec.required.empty()) {
                inputs_still_available = [this, input_spec] {
                    return RuntimeInputs::satisfies(input_spec, runtime_inputs_fn_());
                };
            }
        }

        bool director_switch_triggered = false;
        std::shared_ptr<Scenes::Scene> director_preferred_scene;
        const tmillis_t scene_started_ms = time_source_->now_ms();
        std::function<bool()> director_switch_requested;
        if (automatic_mode && !lab_mode && !pinned_scene) {
            director_switch_requested = [this, &scenes, scene, scene_started_ms, presentation_duration,
                                         &director_switch_triggered, &director_preferred_scene, &advance_journey,
                                         next_background_ms = tmillis_t{0}]() mutable {
                advance_journey();
                const auto latest_inputs = runtime_inputs_fn_();
                // This runs on the render thread. Background preparation and
                // diagnostics serialization only need a ~1 Hz cadence; the
                // switch check itself stays responsive.
                const auto now = time_source_->now_ms();
                const bool background_due = now >= next_background_ms;
                if (background_due) {
                    next_background_ms = now + 1000;
                    prepare_automatic_scenes(latest_inputs);
                }
                sync_automatic_preferences();
                const auto opportunity = automatic_director_.consider_switch(
                    scenes, scene, latest_inputs, now - scene_started_ms, presentation_duration);
                if (background_due || opportunity.should_switch)
                    Diagnostics::RuntimeDiagnostics::instance().set_director_state(automatic_director_.diagnostics());
                if (!opportunity.should_switch)
                    return false;
                director_switch_triggered = true;
                director_preferred_scene = opportunity.preferred_scene;
                debug("Automatic Director handoff opportunity from '{}': {}", scene->get_name(), opportunity.reason);
                return true;
            };
        }

        const auto scene_errors_before = automatic_mode
            ? Diagnostics::RuntimeDiagnostics::instance().scene_error_count(scene->get_name()) : 0;
        bool skipped = false;
        bool early_exit = renderer_.render_scene_phase(scene, composite, end_ms, std::move(inputs_still_available),
                                                       std::move(director_switch_requested), &skipped);

        advance_journey();
        if (automatic_mode) {
            // Report before choosing the successor so a crashing scene is
            // already cooling down. Ending because a required input vanished
            // or the coordinator was interrupted is not the scene's fault; a
            // render loop that gives up within seconds effectively is.
            auto &diagnostics = Diagnostics::RuntimeDiagnostics::instance();
            const bool interrupted = *interrupt_flag_ || *exit_flag_;
            const bool inputs_lost = !RuntimeInputs::satisfies(
                scene->get_effective_runtime_inputs(), runtime_inputs_fn_());
            const bool gave_up_early = early_exit && !skipped && !director_switch_triggered && !interrupted && !inputs_lost &&
                                       time_source_->now_ms() - scene_started_ms < 3000;
            AutomaticDirector::PresentationOutcome outcome;
            outcome.skipped = skipped;
            outcome.failed = gave_up_early
                || diagnostics.scene_error_count(scene->get_name()) > scene_errors_before;
            if (const auto p95 = diagnostics.scene_render_p95(scene->get_name()); p95.has_value())
                outcome.render_load = static_cast<float>(
                    *p95 * std::max(1, scene->get_declared_target_fps()) / 1000.0);
            automatic_director_.report_outcome(scene, outcome);
            if (outcome.failed)
                warn("Automatic Director is cooling down '{}' after a failed presentation", scene->get_name());
        }
        const bool should_handoff = !early_exit || director_switch_triggered;
        Diagnostics::RuntimeDiagnostics::instance().begin_transition_timeline();
        if (should_handoff && automatic_mode && !lab_mode
            && scheduler_.should_schedule_transition(transition_duration, presentation_duration)) {
            sync_director_seed();
            const auto latest_inputs = runtime_inputs_fn_();
            const auto decision = automatic_director_.choose(
                scenes, latest_inputs, scene->get_name(), director_preferred_scene);
            next_scene = decision.scene;
            Diagnostics::RuntimeDiagnostics::instance().set_director_state(automatic_director_.diagnostics());
            if (next_scene != nullptr)
                next_scene->set_post_effect_sink(post_processor_);
            if (next_scene != nullptr && !next_scene->is_initialized())
                next_scene->initialize(matrix_width, matrix_height);
        }

        if (should_handoff && !lab_mode && next_scene != nullptr
            && RuntimeInputs::satisfies(
                next_scene->get_effective_runtime_inputs(), runtime_inputs_fn_())) {
            tmillis_t transition_delay = 0;
            if (automatic_mode) {
                const auto plan = transition_planner_.plan(
                    scene, next_scene, transition_duration, transition_name, AudioState::snapshot());
                transition_duration = plan.duration_ms;
                transition_name = plan.name;
                transition_delay = plan.start_delay_ms;
                Diagnostics::RuntimeDiagnostics::instance().set_transition_state({
                    {"from", scene->get_name()}, {"from_variant", scene->get_variant_id()},
                    {"to", next_scene->get_name()}, {"to_variant", next_scene->get_variant_id()},
                    {"name", plan.name}, {"duration_ms", plan.duration_ms},
                    {"start_delay_ms", plan.start_delay_ms},
                    {"beat_synchronized", plan.beat_synchronized}, {"reason", plan.reason}
                });
                debug("Automatic transition {} -> {}: {} ms {}, delay {} ms ({})",
                    scene->get_name(), next_scene->get_name(), transition_duration, transition_name,
                    transition_delay, plan.reason);
            }
            const auto current_input_spec = scene->get_effective_runtime_inputs();
            const auto next_input_spec = next_scene->get_effective_runtime_inputs();
            std::function<bool()> transition_inputs_still_available;
            if (!current_input_spec.required.empty() || !next_input_spec.required.empty()) {
                transition_inputs_still_available = [this, current_input_spec, next_input_spec] {
                    const auto snapshot = runtime_inputs_fn_();
                    return RuntimeInputs::satisfies(current_input_spec, snapshot)
                        && RuntimeInputs::satisfies(next_input_spec, snapshot);
                };
            }
            // Desktop-fed incoming scenes need their packet stream enabled
            // before TransitionEngine asks them for the first transition frame.
            // The outgoing scene is already frozen into the transition snapshot,
            // so stopping its bulk stream at this point is intentional.
            // A desktop-fed outgoing scene (shaders) would otherwise keep
            // streaming ~24 Mbit/s for the whole transition while the worker
            // streams the incoming scene: together they saturated the Pi 3B's
            // Wi-Fi and stalled desktop transitions. Announcing the incoming
            // scene stops it; the Pi only shows the frozen snapshot anyway.
            const bool prime_incoming_desktop_stream =
                next_scene->get_capabilities().requires_desktop || scene->get_capabilities().requires_desktop;
            if (prime_incoming_desktop_stream)
                broadcast_fn_(next_scene->get_name());

            forced_scene_ =
                transition_engine_
                    .render_transition_phase(scene, next_scene, first, second, composite, matrix_width, matrix_height, transition_duration,
                                             transition_name, transition_delay, std::move(transition_inputs_still_available))
                    .forced_scene;
            Diagnostics::RuntimeDiagnostics::instance().end_transition_timeline();

            if (prime_incoming_desktop_stream && forced_scene_ != next_scene)
                broadcast_fn_(scene->get_name());
        }
        else {
            Diagnostics::RuntimeDiagnostics::instance().cancel_transition_timeline();
        }

        advance_journey();
        if (automatic_mode)
            Diagnostics::RuntimeDiagnostics::instance().set_director_state(automatic_director_.diagnostics());
        scene->after_render_stop();
    }
}
