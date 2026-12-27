// Private helpers shared by the AutomaticDirector translation units.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "AutomaticDirector.h"
#include "RenderPlacement.h"
#include "shared/matrix/scene_descriptor.h"

namespace AutomaticDirectorDetail {
bool has_tag(const std::vector<std::string>& tags, std::string_view wanted);
bool has_any_tag(const std::vector<std::string>& tags, std::initializer_list<std::string_view> wanted);
std::string presentation_role(const Scenes::EffectiveSceneProfile& profile);
/// A look that visibly reacts to the music (as opposed to ambient scenery).
bool is_music_look(const Scenes::EffectiveSceneProfile& profile);

using DirectorContext = AutomaticDirector::Context;

DirectorContext context_for(const RuntimeInputs::Snapshot& runtime_inputs, const VisualJourney::Frame& journey);
/// A scene tagged MusicLayer::Tag shows spectrum bars while the layer is live:
/// it then counts as a gentle music look (reactive, affinity just above the
/// music-look threshold, a little more energy) but stays below dedicated
/// visualizers. Unchanged otherwise.
Scenes::EffectiveSceneProfile with_music_layer(Scenes::EffectiveSceneProfile profile, bool music_layer);
float effective_cost(const std::shared_ptr<Scenes::Scene>& scene, const Scenes::EffectiveSceneProfile& profile,
                     const std::optional<float>& measured_load, const AutomaticDirector::OffloadRule& offloadable);

// Descriptor performance costs are priors on a 0..1 scale where anything above
// the budget is expected to strain the Pi.
inline constexpr float performance_budget = 0.90f;
// RenderPlacement starts desktop offload once a frame exceeds its pressure
// budget fraction, so a measured load at that fraction maps onto the edge of
// the descriptor budget.
inline constexpr float measured_load_to_cost = performance_budget / static_cast<float>(RenderPlacement::PressureBudgetFraction);
// Additive ranking weights. A candidate starts at 1.0; the fit terms dominate
// (up to ~2.3), context bonuses are 0.1-0.4 each, and Spotify lifecycle terms
// are deliberately larger because track timing is a hard presentation cue.
namespace weight {
inline constexpr float journey_motif_music = 0.12f;
inline constexpr float journey_motif_ambient = 0.32f;
inline constexpr float intensity_fit = 1.42f;
inline constexpr float motion_fit = 0.86f;
inline constexpr float showcase = 0.24f;
inline constexpr float music_affinity_live = 1.02f;
inline constexpr float audio_reactive_live = 0.22f;
inline constexpr float audio_reactive_shader_live = 0.30f;
inline constexpr float music_affinity_spotify_only = 0.42f;
inline constexpr float ambient_affinity_quiet = 0.42f;
inline constexpr float scenic_shader_quiet = 0.18f;
inline constexpr float album_art_base = 1.10f;
inline constexpr float album_art_repeat_penalty = 0.48f;
inline constexpr float album_art_track_intro = 0.78f;
inline constexpr float album_art_track_outro = 0.58f;
inline constexpr float spotify_video_base = 0.86f;
inline constexpr float spotify_video_mid_track = 1.02f;
inline constexpr float spotify_video_intro_penalty = 0.72f;
inline constexpr float spotify_video_late_penalty = 1.35f;
inline constexpr float spotify_video_ending_penalty = 1.20f;
inline constexpr float over_budget = 2.35f;
inline constexpr float under_budget = 0.20f;
inline constexpr float freshness = 0.28f;
inline constexpr float continuity = 0.18f;
inline constexpr float abrupt_energy_jump = 0.24f;
inline constexpr float follows_energy_trend = 0.16f;
inline constexpr float favorite = 0.40f;
// Live-music session casting.
inline constexpr float music_showcase = 0.55f;       // "music-showcase" tier
inline constexpr float style_fit = 2.00f;            // * confidence * (fit - neutral)
inline constexpr float non_music_in_session = 1.60f; // ambient scenery while music plays
inline constexpr float breather_penalty = 0.30f;     // ...unless a calm passage invites a breather
// Director modes and the real-world moment (see environment_fit()).
inline constexpr float environment_fit_mixed = 0.35f;  // * fit (-1..1)
inline constexpr float environment_fit_strong = 1.20f;
inline constexpr float environment_adaptive = 0.50f;
inline constexpr float occasion_mixed = 0.60f;
inline constexpr float occasion_strong = 1.00f;
inline constexpr float party_music = 0.50f;
inline constexpr float off_mode = 1.40f;                // scene does not suit the mode
}  // namespace weight

// Live-music dwell (seconds) and minimum time before mid-scene cuts (ms).
inline constexpr float showcase_dwell_s = 45.0f;
inline constexpr float showcase_dwell_calm_s = 52.0f;
inline constexpr float showcase_dwell_peak_s = 38.0f;
inline constexpr float breather_dwell_s = 20.0f;
inline constexpr std::uint64_t showcase_min_dwell_ms = 24000;
inline constexpr std::uint64_t music_min_dwell_ms = 18000;
inline constexpr std::uint64_t mismatch_hold_ms = 10000;
inline constexpr float phrase_tau_s = 10.0f;

// Rest after a showing, counted in presentations rather than minutes: a scene
// comes back once this share of the scenes that suit the moment has been shown.
inline constexpr float rest_share = 0.65f;
inline constexpr float rest_max = 32.0f;
inline constexpr float rest_penalty = 1.80f;
inline constexpr float rest_suitable_window = 1.70f;  // score distance that still suits the moment
inline constexpr float rest_same_look = 0.30f;        // the variant shown last time, when the scene has others
// Selection: how far from the best score a scene may be, and how sharply better scores win.
inline constexpr float selection_window = 0.95f;
inline constexpr float selection_temperature = 0.40f;
inline constexpr std::size_t selection_pool = 12;  // scenes, not looks
inline constexpr std::uint64_t ambient_min_dwell_ms = 20000;

// Lead-in: for some tracks a cover look goes up before the song ends, so the
// song change happens on screen.
inline constexpr std::size_t lead_in_percent = 50;
inline constexpr float lead_in_latest_s = 4.0f;     // later, the transition would run into the change
inline constexpr float lead_in_earliest_s = 14.0f;  // mid-scene cut
inline constexpr float lead_in_handoff_s = 30.0f;   // a scene ending here hands over to the cover early
inline constexpr float lead_in_tail_s = 10.0f;      // cover time left for the new song
inline constexpr std::uint64_t lead_in_min_dwell_ms = 8000;

inline constexpr std::uint64_t freshness_delay_ms = 6 * 60000;
inline constexpr std::uint64_t freshness_ramp_ms = 24 * 60000;
inline constexpr std::uint64_t failure_cooldown_base_ms = 2 * 60000;
inline constexpr std::uint64_t failure_cooldown_max_ms = 30 * 60000;
}  // namespace AutomaticDirectorDetail
