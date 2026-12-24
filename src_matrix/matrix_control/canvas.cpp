#include "canvas.h"

#include <utility>

#include "SceneLabRuntime.h"
#include "shared/matrix/diagnostics.h"
#include "shared/matrix/playback_control.h"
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
      automatic_(cfg, time_source, runtime_inputs_fn_, [](const Scenes::Scene& scene) { return DesktopHandoff::offloadable(scene); }),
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

void CanvasCoordinator::run(std::shared_ptr<Scenes::Scene> pinned_scene)
{
    automatic_.begin_run();

    if (pinned_scene) {
        PinnedProgramme pinned(std::move(pinned_scene));
        run(pinned);
        return;
    }
    if (auto lab = SceneLabRuntime::instance().snapshot(runtime_inputs_fn_()); lab.active && lab.scene) {
        LabProgramme session(std::move(lab), runtime_inputs_fn_);
        run(session);
        return;
    }
    if (config_->is_automatic_mode()) {
        automatic_.ensure_catalog();
        run(automatic_);
        return;
    }
    auto preset = config_->get_curr();
    if (!preset) {
        error("config->get_curr() returned null, using fallback preset");
        preset = ConfigData::Preset::create_default();
    }
    ManualProgramme manual(std::move(preset), runtime_inputs_fn_);
    run(manual);
}

void CanvasCoordinator::prepare(const std::shared_ptr<Scenes::Scene>& scene)
{
    scene->set_post_effect_sink(post_processor_);
    if (!scene->is_initialized())
        scene->initialize(matrix_->width(), matrix_->height());
}

void CanvasCoordinator::show_fallback(const tmillis_t wait_ms)
{
    set_curr_scene_fn_(nullptr);
    renderer_.render_fallback();
    presenter_->present();
    SleepMillis(wait_ms);
}

void CanvasCoordinator::run(Programme& programme)
{
    auto& diagnostics = Diagnostics::RuntimeDiagnostics::instance();
    const auto interrupted = [this] { return *exit_flag_ || (interrupt_flag_ && *interrupt_flag_); };

    // Never carry a scene chosen by a transition into another programme.
    forced_scene_.reset();

    int no_scene_count = 0;
    while (!interrupted() && programme.active()) {
        PlaybackControl::report_progress();
        const auto runtime_inputs = runtime_inputs_fn_();
        auto scene = std::exchange(forced_scene_, nullptr);
        if (!scene)
            scene = programme.next(runtime_inputs);
        if (!scene) {
            if (no_scene_count++ < 3)
                error("Could not find scene to display.");
            show_fallback(300);
            continue;
        }
        if (!programme.ready(scene)) {
            show_fallback(250);
            continue;
        }
        no_scene_count = 0;

        prepare(scene);
        const auto presentation = programme.begin(scene, runtime_inputs);
        const tmillis_t end_ms = time_source_->now_ms() + presentation.duration_ms + presentation.grace_ms;

        set_curr_scene_fn_(scene);
        debug("Now displaying scene: {}", scene->get_name());
        broadcast_fn_(scene->get_name());

        auto next_scene = programme.preselect(scene, runtime_inputs);
        if (next_scene)
            prepare(next_scene);

        auto inputs_still_available = programme.inputs_check(scene);
        auto switch_requested = programme.start(scene);
        Programme::Result result;
        result.early_exit = renderer_.render_scene_phase(scene, composite_offscreen_canvas_, end_ms, std::move(inputs_still_available),
                                                         std::move(switch_requested), &result.skipped);
        result.interrupted = interrupted();
        const bool should_handoff = programme.finished(scene, result);

        diagnostics.begin_transition_timeline();
        if (should_handoff && !next_scene) {
            next_scene = programme.successor(scene);
            if (next_scene)
                prepare(next_scene);
        }
        if (should_handoff && next_scene && RuntimeInputs::satisfies(next_scene->get_effective_runtime_inputs(), runtime_inputs_fn_())) {
            hand_off(programme, scene, next_scene);
            diagnostics.end_transition_timeline();
        }
        else {
            diagnostics.cancel_transition_timeline();
        }

        programme.round_ended();
        scene->after_render_stop();
    }
}

void CanvasCoordinator::hand_off(Programme& programme, const std::shared_ptr<Scenes::Scene>& scene,
                                 const std::shared_ptr<Scenes::Scene>& next_scene)
{
    const auto transition = programme.transition(scene, next_scene);
    const auto current_input_spec = scene->get_effective_runtime_inputs();
    const auto next_input_spec = next_scene->get_effective_runtime_inputs();
    std::function<bool()> inputs_still_available;
    if (!current_input_spec.required.empty() || !next_input_spec.required.empty()) {
        inputs_still_available = [this, current_input_spec, next_input_spec] {
            const auto snapshot = runtime_inputs_fn_();
            return RuntimeInputs::satisfies(current_input_spec, snapshot) && RuntimeInputs::satisfies(next_input_spec, snapshot);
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

    forced_scene_ = transition_engine_
                        .render_transition_phase(scene, next_scene, first_offscreen_canvas_, second_offscreen_canvas_,
                                                 composite_offscreen_canvas_, matrix_->width(), matrix_->height(), transition.duration_ms,
                                                 transition.name, transition.delay_ms, std::move(inputs_still_available))
                        .forced_scene;

    if (prime_incoming_desktop_stream && forced_scene_ != next_scene)
        broadcast_fn_(scene->get_name());
}
