// AutomaticDirector: candidate scoring, selection and dwell planning.
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <random>
#include <unordered_set>

#include "AutomaticDirectorInternal.h"
#include "shared/matrix/environment/environment.h"
#include "shared/matrix/input_ids.h"

using namespace AutomaticDirectorDetail;

namespace {
// Only infer a palette for looks with an identifiable colour cue.
// fits: tags describe when a scene suits the room, not what it paints.
std::string_view palette(const std::vector<std::string>& tags)
{
    if (has_any_tag(tags, {"time:night", "weather:snow", "season:winter"}))
        return "cool";
    if (has_any_tag(tags, {"time:dusk", "time:dawn", "season:autumn"}))
        return "warm";
    if (has_any_tag(tags, {"cozy", "desert", "warm", "sunset", "fire"}))
        return "warm";
    if (has_any_tag(tags, {"water", "sea", "space", "night", "cool"}))
        return "cool";
    if (has_any_tag(tags, {"garden", "forest", "green"}))
        return "green";
    return {};
}

bool similar_subject(const std::vector<std::string>& a, const std::vector<std::string>& b)
{
    for (auto tag : {"garden", "forest", "home", "desert", "space", "city", "sea", "water", "spectrum", "tunnel", "particles", "fractal"})
        if (has_tag(a, tag) && has_tag(b, tag))
            return true;
    return false;
}

// How well a scene's `fits:<id>` tags match the moment, -1..1. Each aspect
// (time, weather, season) the scene declares counts once: +1 when the moment
// is one it fits, -1 when it is not; aspects the moment does not know are
// skipped. 0 for scenes without fits tags (they suit any moment).
float environment_fit(const std::vector<std::string>& tags, const Environment::Moment& m)
{
    static constexpr std::string_view times[] = {"dawn", "day", "dusk", "night"};
    static constexpr std::string_view weathers[] = {"clear", "cloudy", "fog", "rain", "snow", "storm"};
    static constexpr std::string_view seasons[] = {"spring", "summer", "autumn", "winter"};
    auto aspect = [&](const auto& ids, const char* now) -> std::optional<float> {
        bool declared = false, match = false;
        for (const auto& id : ids) {
            if (!has_tag(tags, std::string("fits:") + std::string(id)))
                continue;
            declared = true;
            match = match || (now != nullptr && id == now);
        }
        if (!declared || now == nullptr)
            return std::nullopt;
        return match ? 1.0f : -1.0f;
    };
    float sum = 0.0f;
    int counted = 0;
    for (const auto part : {aspect(times, m.time ? Environment::fit_id(*m.time) : nullptr),
                            aspect(weathers, m.weather ? Environment::fit_id(*m.weather) : nullptr),
                            aspect(seasons, m.season ? Environment::fit_id(*m.season) : nullptr)}) {
        if (part) {
            sum += *part;
            ++counted;
        }
    }
    return counted > 0 ? sum / static_cast<float>(counted) : 0.0f;
}

bool occasion_active(const Environment::Moment& m, std::string_view id)
{
    return std::find(m.occasions.begin(), m.occasions.end(), id) != m.occasions.end();
}
}  // namespace

bool AutomaticDirector::too_energetic(const Scenes::EffectiveSceneProfile& profile, const Context& context) const
{
    // Party mode is an explicit wish for energy, whatever plays.
    if (mode_ == Mode::Party || !(context.audio_active || context.spotify))
        return false;
    return MusicStyle::calm_music(context.style, context.target_intensity) && MusicStyle::energetic_look(profile.tags, profile.intensity);
}

float AutomaticDirector::history_multiplier(
    const std::string& scene,
    const std::string& family,
    const std::string& role) const
{
    float multiplier = 1.0f;
    for (std::size_t index = 0; index < history_.size(); ++index) {
        const auto& entry = history_[history_.size() - 1 - index];
        const float scene_recency = index == 0 ? 0.16f : (index == 1 ? 0.34f : (index == 2 ? 0.58f : 0.76f));
        if (entry.scene == scene) {
            multiplier = std::min(multiplier, scene_recency);  // apply_rest() covers the time after this
            continue;
        }
        if (!family.empty() && entry.family == family) {
            const float family_penalty = index == 0 ? 0.62f : (index == 1 ? 0.73f : 0.84f);
            multiplier = std::min(multiplier, family_penalty);
        }
        if (!role.empty() && entry.role == role) {
            float role_penalty = 1.0f;
            if (role == "media")
                role_penalty = index == 0 ? 0.46f : (index == 1 ? 0.68f : 0.86f);
            else if (role == "director")
                role_penalty = index == 0 ? 0.52f : (index == 1 ? 0.72f : 0.88f);
            else if (role == "reactive")
                role_penalty = index == 0 ? 0.80f : (index == 1 ? 0.90f : 0.96f);
            else if (role == "ambient")
                role_penalty = index == 0 ? 0.88f : 0.96f;
            multiplier = std::min(multiplier, role_penalty);
        }
    }
    return multiplier;
}

AutomaticDirector::Look::Look(const Scenes::Scene& scene, const Scenes::SceneDescriptor& descriptor)
    : variant(scene.get_variant_id()), family(descriptor.family), eligible(descriptor.automatic_eligible)
{
    const auto* selected = Scenes::find_variant(descriptor, variant);
    enabled_by_default = Scenes::automatic_default(descriptor, selected);
    profile = Scenes::effective_profile(descriptor, selected);
    music_profile = with_music_layer(profile, true);
}

void AutomaticDirector::prepare_look(const std::shared_ptr<Scenes::Scene>& scene, const Scenes::SceneDescriptor& descriptor)
{
    catalog_.insert_or_assign(scene, Look(*scene, descriptor));
}

const AutomaticDirector::Look* AutomaticDirector::prepared_look(const std::shared_ptr<Scenes::Scene>& scene) const
{
    const auto it = catalog_.find(scene);
    return it != catalog_.end() && it->second.variant == scene->get_variant_id() ? &it->second : nullptr;
}

Scenes::EffectiveSceneProfile AutomaticDirector::profile_of(const std::shared_ptr<Scenes::Scene>& scene, bool music_layer) const
{
    if (const auto* look = prepared_look(scene))
        return music_layer ? look->music_profile : look->profile;
    const auto descriptor = scene->get_descriptor();
    return with_music_layer(Scenes::effective_profile(descriptor, Scenes::find_variant(descriptor, scene->get_variant_id())), music_layer);
}

std::vector<AutomaticDirector::Candidate> AutomaticDirector::rank(
    const std::vector<std::shared_ptr<Scenes::Scene>>& scenes,
    const RuntimeInputs::Snapshot& runtime_inputs,
    const std::string& exclude_name) const
{
    return rank_impl(scenes, runtime_inputs, exclude_name, true);
}

std::vector<AutomaticDirector::Candidate> AutomaticDirector::rank_impl(const std::vector<std::shared_ptr<Scenes::Scene>>& scenes,
                                                                       const RuntimeInputs::Snapshot& runtime_inputs,
                                                                       const std::string& exclude_name, bool explain) const
{
    std::vector<Candidate> ranked;
    ranked.reserve(scenes.size());
    std::vector<float> unrested;
    unrested.reserve(scenes.size());
    const auto journey = journey_.frame();
    const auto context = music_context(runtime_inputs);
    const bool music_casting = music_led(context);
    const auto moment = Environment::moment_of(
        Environment::conditions_from(runtime_inputs, std::chrono::system_clock::now()));

    // Scenes that recently crashed or bailed out immediately sit out a backoff
    // cooldown. If nothing else is eligible they are still better than the
    // fallback screen, so the second pass ignores cooldowns.
    bool skipped_cooling = false;
    for (const bool honor_cooldowns : {true, false}) {
        if (!honor_cooldowns && (!ranked.empty() || !skipped_cooling))
            break;
        for (const auto& scene : scenes) {
            if (!scene || scene->get_name() == exclude_name)
                continue;
            if (honor_cooldowns && cooling_down(scene->get_name())) {
                skipped_cooling = true;
                continue;
            }
            // Rebuilding a descriptor can allocate every sibling variant and
            // its JSON properties. Only the selected profiles are needed here.
            const auto* cached = prepared_look(scene);
            std::optional<Look> live;
            const auto& look = cached ? *cached : live.emplace(*scene, scene->get_descriptor());
            if (!look.eligible)
                continue;
            if (!RuntimeInputs::satisfies(scene->get_effective_runtime_inputs(), runtime_inputs))
                continue;

            const auto preference = preferences_.find(look_key(*scene));
            static const std::string no_preference;
            const std::string& preferred = preference != preferences_.end() ? preference->second : no_preference;
            if (preferred == "hidden" || (preferred.empty() && !look.enabled_by_default))
                continue;
            const auto& profile = context.music_layer ? look.music_profile : look.profile;
            const auto role = presentation_role(profile);

            // Holiday scenes (tag "occasion:<id>") only play while their
            // occasion is on: by the calendar or forced in the web UI.
            bool occasion_scene = false, occasion_on = false;
            for (const auto& tag : profile.tags)
                if (tag.rfind("occasion:", 0) == 0) {
                    occasion_scene = true;
                    occasion_on = occasion_on || occasion_active(moment, std::string_view(tag).substr(9));
                }
            if (occasion_scene && !occasion_on)
                continue;

            // Tool availability makes SpotifyMV manually usable, but Automatic Mode
            // waits for a decoded first frame for this exact track. This keeps the
            // loading animation out of unattended playback.
            if (has_tag(profile.tags, "spotify-video")) {
                if (!context.spotify_mv_ready)
                    continue;
                if (track_intro_.music_video_shown && !track_intro_.track_id.empty()
                    && track_intro_.track_id == context.spotify_track_id)
                    continue;
            }

            Candidate candidate;
            candidate.scene = scene;
            candidate.score = 1.0f;
            // Mid-scene probes only consume scores and scene identities.
            const auto reason = [&](std::string_view text) {
                if (explain)
                    candidate.reasons.emplace_back(text);
            };
            if (explain)
                candidate.reasons.push_back("journey phase: " + std::string(journey.phase));
            if (has_tag(profile.tags, journey.motif) || look.family == journey.motif) {
                const float motif_strength = 4.0f * journey.progress * (1.0f - journey.progress);
                candidate.score += (context.audio_active ? weight::journey_motif_music : weight::journey_motif_ambient) * motif_strength;
                if (explain)
                    candidate.reasons.push_back("continues the " + std::string(journey.motif) + " journey motif");
            }

            // Without music a scene calmer than the journey is only half as wrong
            // as one that is too lively: most scenery is calm by nature.
            const auto fit_to = [&](float value, float target) {
                const float off = value - target;
                return 1.0f - (off < 0.0f && !music_casting ? -0.5f * off : std::abs(off));
            };
            const float intensity_fit = fit_to(profile.intensity, context.target_intensity);
            const float motion_fit = fit_to(profile.motion, context.target_motion);
            candidate.score += intensity_fit * weight::intensity_fit + motion_fit * weight::motion_fit;
            reason(intensity_fit > 0.82f ? "energy closely fits context" : "energy fits context");
            if (motion_fit > 0.82f)
                reason("motion fits current pace");

            // Curated repo shaders are authored and visually reviewed specifically
            // for the physical matrix. When the desktop renderer is available they
            // should not merely tie older CPU-rendered approximations with the same
            // semantic profile. `showcase` is metadata-driven so future agent-made
            // shaders can opt into the same quality tier without hard-coded names.
            if (has_tag(profile.tags, "showcase")) {
                candidate.score += weight::showcase;
                reason("visually curated showcase scene");
            }

            if (music_casting) {
                // Music-first casting: while music plays, looks that visibly
                // react to it lead; ambient scenery only appears as a short
                // breather during calm passages after a run of music looks.
                if (has_tag(profile.tags, "music-showcase")) {
                    candidate.score += weight::music_showcase;
                    reason("featured music visualizer");
                }
                if (context.style.confidence > 0.0f) {
                    const float fit = MusicStyle::style_fit(context.style, profile.tags);
                    candidate.score += weight::style_fit * context.style.confidence * (fit - 0.35f);
                    if (explain && fit >= 0.45f)
                        candidate.reasons.push_back("suits " + std::string(MusicStyle::name(context.style.dominant))
                            + " music (" + context.style.source + ")");
                }
                if (!is_music_look(profile) && role != "media" && role != "director") {
                    const bool breather = context.target_intensity < 0.36f && music_streak() >= 3;
                    candidate.score -= breather ? weight::breather_penalty : weight::non_music_in_session;
                    reason(breather ? "calm passage allows an ambient breather" : "not music-reactive while music plays");
                }
                candidate.score += profile.music_affinity * weight::music_affinity_live;
                if (profile.music_affinity > 0.72f)
                    reason("strong live-music affinity");
                if (has_tag(profile.tags, "audio-reactive"))
                    candidate.score += weight::audio_reactive_live;
                if (has_tag(profile.tags, "shader") && has_tag(profile.tags, "audio-reactive")) {
                    candidate.score += weight::audio_reactive_shader_live;
                    reason("GPU shader uses live music analysis");
                }
                if (has_any_tag(profile.tags, {"depth", "tunnel"}) && context.bass > 0.28f) {
                    candidate.score += context.bass * 0.30f + context.beat_strength * 0.12f;
                    reason("bass supports depth motion");
                }
                if (has_tag(profile.tags, "particles") && context.rhythmicity > 0.24f) {
                    candidate.score += context.rhythmicity * 0.34f;
                    reason("percussion suits particle motion");
                }
                if (has_any_tag(profile.tags, {"geometric", "symmetry"}) && context.tempo_trust > 0.34f) {
                    candidate.score += context.tempo_trust * 0.24f + context.brightness * 0.08f;
                    reason("stable tempo suits geometry");
                }
                if (has_any_tag(profile.tags, {"flow", "ribbons", "organic"}) && context.rhythmicity < 0.48f)
                    candidate.score += (0.48f - context.rhythmicity) * 0.34f;
                if (context.target_intensity < 0.38f
                    && has_any_tag(profile.tags, {"calm", "soft", "minimal", "airy"}))
                    candidate.score += 0.32f;
                if (context.target_intensity > 0.72f
                    && has_any_tag(profile.tags, {"energetic", "vivid", "dense"}))
                    candidate.score += 0.30f + context.drop * 0.14f;
            }
            else if (context.spotify) {
                candidate.score += profile.music_affinity * weight::music_affinity_spotify_only;
                if (profile.music_affinity > 0.70f)
                    reason("fits Spotify playback without audio capture");
            }
            else {
                candidate.score += (1.0f - profile.music_affinity) * weight::ambient_affinity_quiet;
                if (has_tag(profile.tags, "shader") && has_any_tag(profile.tags, {"ambient", "scenic", "calm"})) {
                    candidate.score += weight::scenic_shader_quiet;
                    reason("curated shader fits ambient playback");
                }
                if (context.audio_available && context.target_intensity < 0.30f && profile.intensity > 0.70f)
                    candidate.score -= 0.55f;
            }

            if (context.spotify) {
                const bool album_art = has_tag(profile.tags, "album-art");
                const bool spotify_video = has_tag(profile.tags, "spotify-video");
                if (album_art) {
                    candidate.score += weight::album_art_base;
                    if (track_intro_.cover_shown() && context.spotify_progress >= 0.14f
                        && context.spotify_progress <= 0.82f)
                        candidate.score -= weight::album_art_repeat_penalty;
                    if (context.spotify_progress < 0.12f) {
                        candidate.score += weight::album_art_track_intro;
                        reason("album art suits the start of this track");
                    }
                    else if (context.spotify_progress > 0.84f) {
                        candidate.score += weight::album_art_track_outro;
                        reason("album art is a clean end-of-track choice");
                    }
                    else {
                        candidate.score += 0.10f;
                        reason("Spotify playback is available");
                    }
                }
                if (spotify_video) {
                    candidate.score += weight::spotify_video_base;
                    if (context.spotify_progress >= 0.10f && context.spotify_progress <= 0.78f) {
                        candidate.score += weight::spotify_video_mid_track;
                        reason("music video fits the middle of the track");
                    }
                    else if (context.spotify_progress < 0.10f) {
                        candidate.score -= weight::spotify_video_intro_penalty;
                        reason("video startup deferred behind track intro");
                    }
                    else {
                        candidate.score -= weight::spotify_video_late_penalty;
                        reason("too late in track to start a music video");
                    }
                    if (context.spotify_remaining_seconds > 0.0f && context.spotify_remaining_seconds < 35.0f)
                        candidate.score -= weight::spotify_video_ending_penalty;
                    if (context.spotify_mv_ready)
                        reason("prepared SpotifyMV frame matches this track");
                }
            }

            // ---- director mode and the real-world moment --------------------
            const float fit = environment_fit(profile.tags, moment);
            const bool adaptive = has_tag(profile.tags, "environment-adaptive");
            const bool scenery = adaptive || occasion_scene
                || has_any_tag(profile.tags, {"scenery", "landscape", "nature"});
            const bool calm_tags = has_any_tag(profile.tags, {"calm", "soft", "minimal", "airy"});
            auto add_fit = [&](float weight) {
                candidate.score += weight * fit;
                if (fit > 0.4f)
                    reason("fits the time, weather or season outside");
                else if (fit < -0.4f)
                    reason("does not fit the time, weather or season outside");
            };
            // Adjust the energy of untagged looks too. Explicit moods and
            // music-led choices keep their own pacing.
            if (!music_casting && (mode_ == Mode::Mixed || mode_ == Mode::Environment)) {
                const float energy = 0.6f * profile.intensity + 0.4f * profile.motion;
                if (moment.time == Environment::TimeOfDay::Night) {
                    candidate.score += 1.2f * (0.5f - energy);
                    if (has_any_tag(profile.tags, {"dark", "time:night", "minimal"}))
                        candidate.score += 0.20f;
                    reason("quieter motion and lower intensity at night");
                }
                else if (moment.time == Environment::TimeOfDay::Dusk && mode_ == Mode::Mixed) {
                    candidate.score += 0.75f * (energy - 0.5f);
                    reason("livelier motion at dusk");
                }
            }
            switch (mode_) {
                case Mode::Mixed:
                    add_fit(weight::environment_fit_mixed);
                    if (occasion_on) {
                        candidate.score += weight::occasion_mixed;
                        reason("holiday scene while the holiday is on");
                    }
                    break;
                case Mode::Environment:
                    add_fit(weight::environment_fit_strong);
                    if (adaptive) {
                        candidate.score += weight::environment_adaptive;
                        reason("shows the real time, weather and season");
                    }
                    if (occasion_on) {
                        candidate.score += weight::occasion_strong;
                        reason("holiday scene while the holiday is on");
                    }
                    if (!scenery) {
                        candidate.score -= weight::off_mode;
                        reason("not scenery (environment mode)");
                    }
                    break;
                case Mode::Party:
                    add_fit(0.10f);
                    if (is_music_look(profile) || has_tag(profile.tags, "music-showcase")) {
                        candidate.score += weight::party_music;
                        reason("music look (party mode)");
                    }
                    if (has_any_tag(profile.tags, {"energetic", "vivid", "dense", "party", "style:party", "style:edm"}))
                        candidate.score += 0.30f;
                    if (role == "ambient" && profile.intensity < 0.40f) {
                        candidate.score -= weight::off_mode * 0.65f;
                        reason("too calm for party mode");
                    }
                    if (occasion_on)
                        candidate.score += 0.30f;
                    break;
                case Mode::Cinema:
                    add_fit(0.35f);
                    if (scenery || has_any_tag(profile.tags, {"space", "depth", "cinematic"})) {
                        candidate.score += 0.85f;
                        reason("wide scenery for Cinema");
                    }
                    break;
                case Mode::Focus:
                    candidate.score -= profile.motion * 1.4f;
                    if (has_any_tag(profile.tags, {"minimal", "soft", "geometric", "organic"}))
                        candidate.score += 0.55f;
                    reason("steady motion preferred for Focus");
                    break;
                case Mode::Sleep:
                    candidate.score -= 1.8f * (profile.intensity + profile.motion);
                    if (has_any_tag(profile.tags, {"dark", "night", "time:night", "soft"}))
                        candidate.score += 0.6f;
                    reason("low activity preferred for Sleep");
                    break;
                case Mode::Cozy:
                    if (palette(profile.tags) == "warm" || has_tag(profile.tags, "home")) {
                        candidate.score += 0.85f;
                        reason("warm scenery for Cozy");
                    }
                    [[fallthrough]];
                case Mode::Chill:
                    add_fit(0.50f);
                    if (calm_tags)
                        candidate.score += 0.30f;
                    if (profile.intensity > 0.55f) {
                        candidate.score -= (profile.intensity - 0.55f) * 3.0f;
                        reason("too intense for chill mode");
                    }
                    if (occasion_on)
                        candidate.score += 0.50f;
                    break;
            }

            const auto memory = memory_.find(scene->get_name());
            const std::optional<float> measured_load = memory != memory_.end()
                ? memory->second.render_load : std::nullopt;
            const float cost = effective_cost(scene, profile, measured_load, offloadable_);
            if (cost > performance_budget) {
                candidate.score -= (cost - performance_budget) * weight::over_budget;
                reason(measured_load.has_value() && cost != profile.performance_cost ? "measured Pi render load is too high"
                                                                                     : "deprioritized for Pi render cost");
            }
            else {
                candidate.score += weight::under_budget * (performance_budget - cost);
            }

            // Long-unseen looks slowly gain priority so a large catalog is actually
            // explored instead of the same well-fitting handful winning forever.
            const bool shown_before = memory != memory_.end() && memory->second.last_shown_ms.has_value();
            const std::uint64_t unseen_ms = shown_before ? clock_ms_ - *memory->second.last_shown_ms : std::numeric_limits<std::uint64_t>::max();
            const float freshness = unseen_ms <= freshness_delay_ms ? 0.0f
                : std::min(1.0f, static_cast<float>(unseen_ms - freshness_delay_ms) / static_cast<float>(freshness_ramp_ms));
            candidate.score += weight::freshness * freshness;
            if (shown_before && freshness >= 0.5f)
                reason("not shown for a while");
            if (preferred == "favorite") {
                candidate.score += weight::favorite;
                reason("marked as a favorite");
            }

            if (!history_.empty()) {
                const auto& previous = history_.back();
                if (context.drop < 0.35f && role != "media" && previous.role != "media") {
                    const auto tone = palette(profile.tags);
                    if (!tone.empty() && tone == palette(previous.tags)) {
                        candidate.score += 0.18f;
                        reason("continues the previous palette");
                    }
                    if (similar_subject(profile.tags, previous.tags)) {
                        candidate.score -= 0.32f;
                        reason("similar subject to the last scene");
                    }
                }
                const float intensity_delta = std::abs(profile.intensity - previous.intensity);
                const float motion_delta = std::abs(profile.motion - previous.motion);
                const float continuity = 1.0f - std::clamp(0.62f * intensity_delta + 0.38f * motion_delta, 0.0f, 1.0f);
                candidate.score += continuity * weight::continuity;
                if (continuity > 0.78f)
                    reason("continues the visual trajectory");

                // Ordinary handoffs should form an arc instead of channel surfing.
                // A detected drop is the deliberate exception: it may justify a
                // large jump in visual intensity.
                if (intensity_delta > 0.48f && context.drop < 0.35f)
                    candidate.score -= weight::abrupt_energy_jump;
                if (context.energy_trend > 0.14f && profile.intensity > previous.intensity + 0.06f)
                    candidate.score += weight::follows_energy_trend;
                else if (context.energy_trend < -0.14f && profile.intensity + 0.06f < previous.intensity)
                    candidate.score += weight::follows_energy_trend;
            }

            if (const auto skip = skipped_at_.find(look_key(*scene)); skip != skipped_at_.end()) {
                const float remaining = 1.f - static_cast<float>(clock_ms_ - skip->second) / 900000.f;
                if (remaining > 0) {
                    candidate.score -= 1.2f * remaining;
                    reason("recently skipped by viewer");
                }
            }

            // Taken off last: the repeat factor below must not shrink it.
            const float mismatch = too_energetic(profile, context) ? MusicStyle::EnergeticMismatch : 0.0f;
            if (mismatch > 0.0f)
                reason("too energetic for calm music");
            unrested.push_back(candidate.score - mismatch);
            const float history = history_multiplier(scene->get_name(), look.family, role);
            candidate.score = candidate.score * history - mismatch;
            if (history < 0.9f)
                reason("recent style/scene repetition penalty");

            ranked.push_back(std::move(candidate));
        }
    }

    apply_rest(ranked, unrested, explain);

    std::stable_sort(ranked.begin(), ranked.end(), [](const Candidate& a, const Candidate& b) {
        if (std::abs(a.score - b.score) > 0.0001f)
            return a.score > b.score;
        const auto a_key = a.scene->get_name() + ":" + a.scene->get_variant_id();
        const auto b_key = b.scene->get_name() + ":" + b.scene->get_variant_id();
        return a_key < b_key;
    });
    return ranked;
}

void AutomaticDirector::apply_rest(std::vector<Candidate>& ranked, const std::vector<float>& unrested, bool explain) const
{
    if (ranked.empty())
        return;
    // How many different scenes suit this moment decides how long one rests, so
    // a small collection still cycles and a large one is used in full.
    const float best = *std::max_element(unrested.begin(), unrested.end());
    std::unordered_set<std::string> suitable;
    for (std::size_t i = 0; i < ranked.size(); ++i)
        if (unrested[i] >= best - rest_suitable_window)
            suitable.insert(ranked[i].scene->get_name());
    const float rest = std::floor(std::min(rest_max, rest_share * static_cast<float>(suitable.size())));

    for (auto& candidate : ranked) {
        const auto memory = memory_.find(candidate.scene->get_name());
        if (memory == memory_.end() || !memory->second.last_presentation)
            continue;
        // Covers and music videos follow the track.
        if (presentation_role(profile_of(candidate.scene, last_context_.music_layer)) == "media")
            continue;
        if (!candidate.scene->get_variant_id().empty() && memory->second.last_look == look_key(*candidate.scene))
            candidate.score -= rest_same_look;
        const float since = static_cast<float>(presentation_count_ - *memory->second.last_presentation + 1);
        const float recovered = since / (rest + 1.0f);
        if (recovered >= 1.0f)
            continue;
        candidate.score -= rest_penalty * (1.0f - recovered * recovered);
        if (explain)
            candidate.reasons.emplace_back("resting after a recent showing");
    }
}

AutomaticDirector::Decision AutomaticDirector::choose(
    const std::vector<std::shared_ptr<Scenes::Scene>>& scenes,
    const RuntimeInputs::Snapshot& runtime_inputs,
    const std::string& exclude_name,
    const std::shared_ptr<Scenes::Scene>& preferred_scene)
{
    Decision decision;
    const auto context = observe(runtime_inputs);
    sync_track_context(context.spotify ? context.spotify_track_id : std::string{});
    last_exclude_name_ = exclude_name;
    ++decision_count_;
    decision.ranked = rank(scenes, runtime_inputs, exclude_name);
    if (decision.ranked.empty()) {
        last_scene_.clear();
        last_variant_.clear();
        last_score_ = 0.0f;
        last_reasons_ = {"no eligible automatic scene"};
        last_ranked_.clear();
        return decision;
    }

    // Randomness is limited to candidates that are genuinely competitive with
    // the best score. The draw is between scenes, each entering with its best
    // look, so a scene with many variants does not crowd out the others.
    std::vector<std::size_t> pool;
    for (std::size_t i = 0; i < decision.ranked.size() && pool.size() < selection_pool; ++i) {
        if (decision.ranked.front().score - decision.ranked[i].score > selection_window)
            break;
        const auto name = decision.ranked[i].scene->get_name();
        if (std::none_of(pool.begin(), pool.end(), [&](std::size_t p) { return decision.ranked[p].scene->get_name() == name; }))
            pool.push_back(i);
    }

    std::size_t selected = decision.ranked.size();
    if (preferred_scene) {
        const auto preferred_name = preferred_scene->get_name();
        const auto preferred_variant = preferred_scene->get_variant_id();
        for (std::size_t i = 0; i < decision.ranked.size(); ++i) {
            const auto& candidate_scene = decision.ranked[i].scene;
            if (candidate_scene == preferred_scene
                || (candidate_scene->get_name() == preferred_name
                    && candidate_scene->get_variant_id() == preferred_variant)) {
                selected = i;
                break;
            }
        }
    }

    if (selected == decision.ranked.size()) {
        const auto draw = [&](const std::vector<std::size_t>& options) {
            std::vector<double> weights;
            weights.reserve(options.size());
            for (const auto i : options)
                weights.push_back(std::exp((decision.ranked[i].score - decision.ranked[options.front()].score) / selection_temperature));
            return options[std::discrete_distribution<std::size_t>(weights.begin(), weights.end())(rng_)];
        };
        selected = draw(pool);
        // Then one of that scene's looks.
        const auto name = decision.ranked[selected].scene->get_name();
        std::vector<std::size_t> looks;
        for (std::size_t i = selected; i < decision.ranked.size(); ++i)
            if (decision.ranked[i].scene->get_name() == name &&
                decision.ranked[selected].score - decision.ranked[i].score <= selection_window)
                looks.push_back(i);
        selected = draw(looks);
    }

    decision.scene = decision.ranked[selected].scene;
    decision.score = decision.ranked[selected].score;
    decision.reasons = decision.ranked[selected].reasons;
    last_scene_ = decision.scene->get_name();
    last_variant_ = decision.scene->get_variant_id();
    last_score_ = decision.score;
    last_reasons_ = decision.reasons;
    last_ranked_ = decision.ranked;
    return decision;
}

bool AutomaticDirector::leads_out(const Context& context) const
{
    // The progress check also rejects playback without a known duration.
    if (!music_cuts_allowed() || !context.spotify || context.spotify_track_id.empty() || context.spotify_progress < 0.5f)
        return false;
    // Drawn from the track, so the answer holds for the whole song.
    return std::hash<std::string>{}(context.spotify_track_id + '/' + std::to_string(seed_)) % 100 < lead_in_percent;
}

tmillis_t AutomaticDirector::presentation_duration(
    const std::shared_ptr<Scenes::Scene>& scene,
    const RuntimeInputs::Snapshot& runtime_inputs) const
{
    if (!scene)
        return 20000;

    auto context = music_context(runtime_inputs);
    // Scenery modes pace by the scene, not by the music.
    context.audio_active = music_led(context);
    const auto descriptor = scene->get_descriptor();
    const auto* variant = Scenes::find_variant(descriptor, scene->get_variant_id());
    const auto profile = with_music_layer(Scenes::effective_profile(descriptor, variant), context.music_layer);

    float seconds = 30.0f;
    if (has_tag(profile.tags, "spotify-video")) {
        seconds = 42.0f;
        if (context.spotify_remaining_seconds > 0.0f)
            seconds = std::min(seconds, std::max(12.0f, context.spotify_remaining_seconds - 7.0f));
    }
    else if (has_tag(profile.tags, "album-art")) {
        seconds = context.spotify_progress < 0.12f ? 24.0f : 20.0f;
        if (leads_out(context) && context.spotify_remaining_seconds <= lead_in_handoff_s)
            seconds = std::max(seconds, context.spotify_remaining_seconds + lead_in_tail_s);
    }
    else if (context.audio_active && has_tag(profile.tags, "music-showcase")) {
        // Featured visualizers get room to develop across several phrases.
        seconds = context.target_intensity < 0.40f ? showcase_dwell_calm_s
            : (context.target_intensity > 0.75f ? showcase_dwell_peak_s : showcase_dwell_s);
    }
    else if (context.audio_active && !is_music_look(profile) && presentation_role(profile) == "ambient") {
        seconds = breather_dwell_s;
    }
    else if (context.audio_active && profile.music_affinity > 0.72f) {
        seconds = profile.intensity > 0.82f ? 18.0f : (profile.intensity < 0.48f ? 27.0f : 22.0f);
    }
    else if (has_any_tag(profile.tags, {"calm", "soft", "minimal"})) {
        seconds = context.audio_active ? 34.0f : 42.0f;
    }
    else if (has_any_tag(profile.tags, {"energetic", "dense", "vivid"})) {
        seconds = 21.0f;
    }
    else if (profile.motion < 0.42f) {
        seconds = context.audio_active ? 31.0f : 38.0f;
    }

    if (presentation_role(profile) != "media") {
        const float influence = context.audio_active ? 0.25f : 1.0f;
        seconds *= 1.0f + (journey_.frame().dwell_scale - 1.0f) * influence;
        if (mode_ == Mode::Sleep || mode_ == Mode::Focus)
            seconds *= mode_ == Mode::Sleep ? 4.f : 3.f;
        else if (mode_ == Mode::Cinema || mode_ == Mode::Cozy)
            seconds *= 2.5f;
        // Scenery wants long looks, a party quick ones.
        seconds *= mode_ == Mode::Environment ? 1.4f : mode_ == Mode::Chill ? 1.3f : mode_ == Mode::Party ? 0.75f : 1.0f;
    }

    const auto memory = memory_.find(scene->get_name());
    const auto measured_load = memory != memory_.end() ? memory->second.render_load : std::nullopt;
    if (effective_cost(scene, profile, measured_load, offloadable_) > performance_budget + 0.12f)
        seconds = std::min(seconds, 18.0f);

    const bool extended = mode_ == Mode::Sleep || mode_ == Mode::Focus || mode_ == Mode::Cozy || mode_ == Mode::Cinema;
    return static_cast<tmillis_t>(std::clamp(seconds, 12.0f, extended ? 210.f : mode_ == Mode::Party ? 60.0f : 90.0f) * 1000.0f);
}
