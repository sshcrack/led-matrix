#include "Programme.h"

#include <algorithm>
#include <fstream>
#include <utility>

#include "shared/matrix/audio_state.h"
#include "shared/matrix/diagnostics.h"
#include "shared/matrix/plugin_loader/loader.h"
#include "spdlog/spdlog.h"

using Diagnostics::RuntimeDiagnostics;

namespace {
/// Empty when `scene` needs no Runtime Input.
std::function<bool()> required_inputs_check(const Programme::ScenePtr& scene, const Programme::InputsFn& inputs)
{
    const auto spec = scene->get_effective_runtime_inputs();
    if (spec.required.empty())
        return {};
    return [inputs, spec] { return RuntimeInputs::satisfies(spec, inputs()); };
}
}  // namespace

// --- Manual ---------------------------------------------------------------------------------------

ManualProgramme::ManualProgramme(std::shared_ptr<ConfigData::Preset> preset, InputsFn inputs)
    : preset_(std::move(preset)), inputs_(std::move(inputs))
{
}

Programme::ScenePtr ManualProgramme::next(const RuntimeInputs::Snapshot& inputs)
{
    return scheduler_.select_scene(scheduler_.build_weighted_scenes(preset_->scenes, inputs));
}

Programme::Presentation ManualProgramme::begin(const ScenePtr& scene, const RuntimeInputs::Snapshot&)
{
    duration_ms_ = scene->get_duration();
    transition_ = {.duration_ms = scheduler_.resolve_transition_duration(preset_, scene),
                   .name = scheduler_.resolve_transition_name(preset_, scene)};
    return {.duration_ms = duration_ms_};
}

Programme::ScenePtr ManualProgramme::preselect(const ScenePtr& scene, const RuntimeInputs::Snapshot& inputs)
{
    if (!scheduler_.should_schedule_transition(transition_.duration_ms, duration_ms_))
        return nullptr;
    return scheduler_.select_scene(scheduler_.build_weighted_scenes(preset_->scenes, inputs, scene->get_name()));
}

std::function<bool()> ManualProgramme::inputs_check(const ScenePtr& scene)
{
    return required_inputs_check(scene, inputs_);
}

// --- Scene Lab ------------------------------------------------------------------------------------

LabProgramme::LabProgramme(SceneLabRuntime::Snapshot session, InputsFn inputs) : session_(std::move(session)), inputs_(std::move(inputs)) {}

bool LabProgramme::active()
{
    return SceneLabRuntime::instance().lease_active(session_.generation);
}

bool LabProgramme::ready(const ScenePtr& scene)
{
    return RuntimeInputs::missing_required(scene->get_effective_runtime_inputs(), inputs_()).empty();
}

std::function<bool()> LabProgramme::inputs_check(const ScenePtr& scene)
{
    return [this, spec = scene->get_effective_runtime_inputs()] { return active() && RuntimeInputs::satisfies(spec, inputs_()); };
}

// --- Automatic ------------------------------------------------------------------------------------

AutomaticProgramme::AutomaticProgramme(Config::MainConfig* config, TimeSource* time_source, InputsFn inputs,
                                       AutomaticDirector::OffloadRule offloadable)
    : config_(config),
      time_source_(time_source),
      inputs_(std::move(inputs)),
      director_(config->get_automatic_director_seed(), std::move(offloadable))
{
}

void AutomaticProgramme::begin_run()
{
    sync_seed();
    publish_state();
    journey_updated_ms_ = time_source_->now_ms();
}

void AutomaticProgramme::set_recent_file(std::filesystem::path file)
{
    recent_file_ = std::move(file);
    std::ifstream in(recent_file_);
    if (!in)
        return;
    sync_seed();
    director_.load_recent(nlohmann::json::parse(in, nullptr, false));
}

void AutomaticProgramme::save_recent()
{
    // Losing the last few minutes in a power cut is fine; writing the card for every scene is not.
    constexpr tmillis_t save_interval_ms = 5 * 60000;
    const auto now = time_source_->now_ms();
    if (recent_file_.empty() || (recent_saved_ms_ && now - *recent_saved_ms_ < save_interval_ms))
        return;
    recent_saved_ms_ = now;
    auto temporary = recent_file_;
    temporary += ".tmp";
    std::ofstream out(temporary, std::ios::trunc);
    out << director_.save_recent().dump();
    out.close();
    std::error_code error;
    if (out)
        std::filesystem::rename(temporary, recent_file_, error);
    if (!out || error)
        spdlog::warn("Could not save the recently shown scenes");
}

void AutomaticProgramme::ensure_catalog()
{
    if (!scenes_.empty())
        return;

    preset_ = std::make_shared<ConfigData::Preset>();
    preset_->transition_duration = 750;
    preset_->transition_name = "blend";
    preset_->display_name = "Automatic";

    for (const auto& wrapper : Plugins::PluginManager::instance()->get_scenes()) {
        if (!wrapper)
            continue;
        const auto descriptor = wrapper->get_default()->get_descriptor();
        if (!descriptor.automatic_eligible)
            continue;

        auto create_instance = [&](const std::string& variant_id) {
            auto instance = wrapper->create();
            instance->update_default_properties();
            instance->register_properties();
            if (!variant_id.empty())
                instance->apply_variant(variant_id);
            else
                instance->load_properties(nlohmann::json::object());
            auto& scene = scenes_.emplace_back(std::move(instance));
            // User shader headers are editable while the daemon is running.
            if (!scene->get_name().starts_with("custom_shader:"))
                director_.prepare_look(scene, descriptor);
        };

        const bool follows_real_world = std::ranges::find(descriptor.tags, "environment-adaptive") != descriptor.tags.end();
        if (descriptor.variants.empty() || follows_real_world)
            create_instance("");
        for (const auto& variant : descriptor.variants) create_instance(variant.id);
    }
    spdlog::info("Automatic Director catalog contains {} curated scene looks", scenes_.size());
}

void AutomaticProgramme::sync_seed()
{
    // Saving the seed does not restart playback, so it is picked up here: at
    // the start of a run and before every scene choice.
    const auto seed = config_->get_automatic_director_seed();
    const auto generation = config_->get_automatic_director_generation();
    if (director_.seed() != seed || generation_ != generation) {
        director_.reseed(seed);
        generation_ = generation;
        spdlog::info("Automatic Director reseeded with {}", seed);
    }
}

void AutomaticProgramme::sync_preferences()
{
    const auto mode = AutomaticDirector::parse_mode(config_->get_automatic_director_mode()).value_or(AutomaticDirector::Mode::Mixed);
    if (director_.mode() != mode) {
        director_.set_mode(mode);
        spdlog::info("Automatic Director mode: {}", AutomaticDirector::mode_name(mode));
    }
    const auto version = config_->get_automatic_preferences_version();
    if (preferences_version_ == version)
        return;
    director_.set_preferences(config_->get_automatic_preferences());
    preferences_version_ = version;
}

void AutomaticProgramme::prepare_scenes(const RuntimeInputs::Snapshot& inputs)
{
    for (const auto& scene : scenes_) {
        if (!scene)
            continue;
        try {
            scene->prepare_runtime(inputs);
        }
        catch (const std::exception& e) {
            RuntimeDiagnostics::instance().record_scene_error(scene->get_name() + "/prepare", e.what());
            spdlog::debug("Automatic background preparation for '{}' failed: {}", scene->get_name(), e.what());
        }
    }
}

void AutomaticProgramme::advance_journey()
{
    const auto now = time_source_->now_ms();
    if (now >= journey_updated_ms_)
        director_.advance_journey(now - journey_updated_ms_);
    journey_updated_ms_ = now;
}

void AutomaticProgramme::publish_state()
{
    RuntimeDiagnostics::instance().set_director_state(director_.diagnostics());
}

Programme::ScenePtr AutomaticProgramme::choose(const RuntimeInputs::Snapshot& inputs, const std::string& exclude, const ScenePtr& preferred)
{
    decision_ = director_.choose(scenes_, inputs, exclude, preferred);
    publish_state();
    return decision_.scene;
}

Programme::ScenePtr AutomaticProgramme::next(const RuntimeInputs::Snapshot& inputs)
{
    advance_journey();
    sync_seed();
    sync_preferences();
    prepare_scenes(inputs);
    return choose(inputs, "");
}

Programme::Presentation AutomaticProgramme::begin(const ScenePtr& scene, const RuntimeInputs::Snapshot& inputs)
{
    duration_ms_ = director_.presentation_duration(scene, inputs);
    director_.record_played(scene);
    save_recent();
    transition_ = {.duration_ms = scheduler_.resolve_transition_duration(preset_, scene),
                   .name = scheduler_.resolve_transition_name(preset_, scene)};
    // The Director ends scenes, so a handoff can wait briefly for a musical
    // phrase; the grace only bounds that wait.
    return {.duration_ms = duration_ms_, .grace_ms = AutomaticDirector::phrase_grace_ms};
}

std::function<bool()> AutomaticProgramme::inputs_check(const ScenePtr& scene)
{
    return required_inputs_check(scene, inputs_);
}

std::function<bool()> AutomaticProgramme::start(const ScenePtr& scene)
{
    started_ms_ = time_source_->now_ms();
    next_background_ms_ = 0;
    switch_triggered_ = false;
    preferred_ = nullptr;
    switch_reason_.clear();
    errors_before_ = RuntimeDiagnostics::instance().scene_error_count(scene->get_name());
    return [this, scene] { return switch_requested(scene); };
}

bool AutomaticProgramme::switch_requested(const ScenePtr& scene)
{
    advance_journey();
    const auto inputs = inputs_();
    // This runs on the render thread. Background preparation and diagnostics
    // serialization only need a ~1 Hz cadence; the switch check itself stays
    // responsive.
    const auto now = time_source_->now_ms();
    const bool background_due = now >= next_background_ms_;
    if (background_due) {
        next_background_ms_ = now + 1000;
        prepare_scenes(inputs);
    }
    sync_preferences();
    const auto opportunity = director_.consider_switch(scenes_, scene, inputs, now - started_ms_, duration_ms_);
    if (background_due || opportunity.should_switch)
        publish_state();
    if (!opportunity.should_switch)
        return false;
    switch_triggered_ = true;
    preferred_ = opportunity.preferred_scene;
    switch_reason_ = opportunity.reason;
    spdlog::debug("Automatic Director handoff opportunity from '{}': {}", scene->get_name(), opportunity.reason);
    return true;
}

bool AutomaticProgramme::finished(const ScenePtr& scene, const Result& result)
{
    advance_journey();
    // Report before choosing the successor so a crashing scene is already
    // cooling down. Ending because a required input vanished or the coordinator
    // was interrupted is not the scene's fault; a render loop that gives up
    // within seconds effectively is.
    auto& diagnostics = RuntimeDiagnostics::instance();
    const bool inputs_lost = !RuntimeInputs::satisfies(scene->get_effective_runtime_inputs(), inputs_());
    const bool gave_up_early = result.early_exit && !result.skipped && !switch_triggered_ && !result.interrupted && !inputs_lost &&
                               time_source_->now_ms() - started_ms_ < 3000;
    AutomaticDirector::PresentationOutcome outcome;
    outcome.skipped = result.skipped;
    outcome.failed = gave_up_early || diagnostics.scene_error_count(scene->get_name()) > errors_before_;
    if (const auto p95 = diagnostics.scene_render_p95(scene->get_name()); p95.has_value())
        outcome.render_load = static_cast<float>(*p95 * std::max(1, scene->get_declared_target_fps()) / 1000.0);
    director_.report_outcome(scene, outcome);
    if (outcome.failed)
        spdlog::warn("Automatic Director is cooling down '{}' after a failed presentation", scene->get_name());
    return !result.early_exit || switch_triggered_;
}

Programme::ScenePtr AutomaticProgramme::successor(const ScenePtr& scene)
{
    if (!scheduler_.should_schedule_transition(transition_.duration_ms, duration_ms_))
        return nullptr;
    sync_seed();
    return choose(inputs_(), scene->get_name(), preferred_);
}

Programme::Transition AutomaticProgramme::transition(const ScenePtr& from, const ScenePtr& to)
{
    const auto plan = planner_.plan(from, to, transition_.duration_ms, transition_.name, AudioState::snapshot());
    RuntimeDiagnostics::instance().set_transition_state({{"from", from->get_name()},
                                                         {"from_variant", from->get_variant_id()},
                                                         {"to", to->get_name()},
                                                         {"to_variant", to->get_variant_id()},
                                                         {"name", plan.name},
                                                         {"duration_ms", plan.duration_ms},
                                                         {"start_delay_ms", plan.start_delay_ms},
                                                         {"beat_synchronized", plan.beat_synchronized},
                                                         {"reason", plan.reason}});
    spdlog::debug("Automatic transition {} -> {}: {} ms {}, delay {} ms ({})", from->get_name(), to->get_name(), plan.duration_ms,
                  plan.name, plan.start_delay_ms, plan.reason);
    return {.duration_ms = plan.duration_ms, .name = plan.name, .delay_ms = plan.start_delay_ms};
}

void AutomaticProgramme::round_ended()
{
    advance_journey();
    publish_state();
}
