#ifdef _WIN32
#include "shared/common/win_compat.h"
#endif
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <random>

#include "nlohmann/json.hpp"
#include "shared/matrix/config/data.h"
#include "shared/matrix/environment/environment.h"
#include "shared/matrix/plugin_loader/loader.h"
#include "spdlog/spdlog.h"

using namespace spdlog;
using json = nlohmann::json;
using std::map;
using std::shared_ptr;
using std::string;
using std::unique_ptr;
using std::vector;

namespace ConfigData {
    void to_json(json &j, const CustomSceneVariant &p) {
        j = {{"id", p.id}, {"label", p.label}, {"description", p.description}, {"properties", p.properties}};
    }

    void from_json(const json &j, CustomSceneVariant &p) {
        p.id = j.value("id", std::string{});
        p.label = j.value("label", p.id);
        p.description = j.value("description", std::string{});
        p.properties = j.value("properties", json::object());
        if (!p.properties.is_object()) p.properties = json::object();
    }

    void to_json(json &j, const Scenes::Scene *&p) {
        j = {
            {"type", p->get_name()},
            {"arguments", p->to_json()},
            {"uuid", p->get_uuid()}
        };
        if (!p->get_variant_id().empty())
            j["variant"] = p->get_variant_id();
    }

    void to_json(json &j, const ImageProviders::General *&p) {
        j = {
            {"type", p->get_name()},
            {"arguments", p->to_json()}
        };
    }


    void to_json(json &j, const SpotifyData &p) {
        j = json{
            {"expires_at", p.expires_at},
            {"client_id", p.client_id},
            {"client_secret", p.client_secret},
            {"pkce", p.pkce},
            {"access_token", p.access_token.value_or("")},
            {"refresh_token", p.refresh_token.value_or("")}
        };
    }

    void to_json(json &j, std::shared_ptr<Preset> p) {
        vector<json> scenes_json;
        scenes_json.reserve(p->scenes.size());
        for (const auto &item: p->scenes) {
            json local_j;
            const auto* scene_ptr = item.get();
            to_json(local_j, scene_ptr);

            scenes_json.push_back(local_j);
        }

        j = json{
            {"scenes", scenes_json},
            {"transition_duration", p->transition_duration},
            {"transition_name", p->transition_name},
            {"display_name", p->display_name}
        };
    }

    void to_json(json &j, const Root &p) {
        j = json{{"presets", p.presets},
                 {"curr", p.curr},
                 {"spotify", p.spotify},
                 {"pluginConfigs", p.pluginConfigs},
                 {"schedules", p.schedules},
                 {"custom_scene_variants", p.custom_scene_variants},
                 {"scheduling_enabled", p.scheduling_enabled},
                 {"brightness_schedule", p.brightness_schedule},
                 {"operation_mode", p.operation_mode},
                 {"automatic_director_seed", p.automatic_director_seed},
                 {"automatic_director_mode", p.automatic_director_mode},
                 {"automatic_preferences", p.automatic_preferences},
                 {"update_settings", p.update_settings},
                 {"environment", p.environment},
                 {"halo", p.halo},
                 {"presence", p.presence},
                 {"steady_brightness", p.steady_brightness},
                 {"music_layer", p.music_layer},
                 {"turned_off", p.turned_off.load()}};
    }

    void from_json(const json &j, UpdateSettings &p) {
        p.auto_update_enabled = j.value("auto_update_enabled", true);
        p.check_interval_hours = j.value("check_interval_hours", 24);
        p.last_check_time = j.value("last_check_time", 0);
        p.update_available = j.value("update_available", false);
        p.latest_version = j.value("latest_version", "");
        p.update_download_url = j.value("update_download_url", "");
    }

    void from_json(const json &j, Root &p) {
        p.curr = j.value("curr", "Default");
        if (j.contains("presets")) {
            j.at("presets").get_to(p.presets);
        } else {
            p.presets = {
                {"Default", Preset::create_default()}
            };
        }

        // Properly set atomic<bool> using .store()
        bool turned_off_val = j.value("turned_off", false);
        p.turned_off.store(turned_off_val);
        p.spotify = j.value("spotify", SpotifyData());
        p.pluginConfigs = j.value("pluginConfigs", std::map<string, string>());
        p.schedules = j.value("schedules", std::map<string, Schedule>());
        p.custom_scene_variants = j.value("custom_scene_variants", std::map<string, vector<CustomSceneVariant>>());
        p.scheduling_enabled = j.value("scheduling_enabled", false);
        p.brightness_schedule = j.contains("brightness_schedule")
            ? j.at("brightness_schedule").get<BrightnessSchedule>()
            : BrightnessSchedule{};
        p.operation_mode = j.value("operation_mode", std::string("automatic"));
        if (p.operation_mode != "automatic" && p.operation_mode != "manual") p.operation_mode = "automatic";
        p.automatic_director_seed = j.value("automatic_director_seed", std::uint64_t{0});
        p.automatic_director_mode = j.contains("automatic_director_mode") && j.at("automatic_director_mode").is_string()
            ? j.at("automatic_director_mode").get<std::string>() : std::string("mixed");
        if (!ConfigData::valid_director_mode(p.automatic_director_mode))
            p.automatic_director_mode = "mixed";
        p.automatic_preferences = j.value("automatic_preferences", std::map<string, string>());
        p.update_settings = j.value("update_settings", UpdateSettings());
        p.environment = j.contains("environment") && j.at("environment").is_object()
            ? j.at("environment").get<Environment::Settings>()
            : Environment::Settings{};
        p.halo = j.contains("halo") ? j.at("halo").get<Halo::Settings>() : Halo::Settings{};
        p.presence = j.contains("presence") ? j.at("presence").get<Presence::Settings>() : Presence::Settings{};
        p.steady_brightness =
            j.contains("steady_brightness") && j.at("steady_brightness").is_boolean() && j.at("steady_brightness").get<bool>();
        p.music_layer = !j.contains("music_layer") || !j.at("music_layer").is_boolean() || j.at("music_layer").get<bool>();
        // First start with the shared environment: a weather_ambience preset
        // with its own (pre-environment) location becomes the manual location.
        if (!j.contains("environment") && j.contains("presets")) {
            if (const auto legacy = Environment::legacy_weather_location(j.at("presets"))) {
                p.environment.latitude = legacy->latitude;
                p.environment.longitude = legacy->longitude;
                spdlog::info("Moved the weather scene location {:.4f}, {:.4f} to the real-world location setting",
                             legacy->latitude, legacy->longitude);
                if (legacy->conflicts > 0)
                    spdlog::warn("{} other weather scene preset(s) had a different location; the real-world location is global now",
                                 legacy->conflicts);
            }
        }
    }

    void to_json(json &j, const BrightnessSchedule &p) {
        j = json{
            {"enabled", p.enabled},
            {"mode", p.mode},
            {"night_warmth", p.night_warmth},
            {"day_brightness", p.day_brightness},
            {"night_brightness", p.night_brightness},
            {"night_start_hour", p.night_start_hour},
            {"night_start_minute", p.night_start_minute},
            {"night_end_hour", p.night_end_hour},
            {"night_end_minute", p.night_end_minute},
            {"fade_minutes", p.fade_minutes},
        };
    }

    void from_json(const json &j, BrightnessSchedule &p) {
        const BrightnessSchedule defaults;
        p.enabled = j.value("enabled", defaults.enabled);
        p.mode = j.value("mode", defaults.mode);
        p.night_warmth = j.value("night_warmth", defaults.night_warmth);
        p.day_brightness = j.value("day_brightness", defaults.day_brightness);
        p.night_brightness = j.value("night_brightness", defaults.night_brightness);
        p.night_start_hour = j.value("night_start_hour", defaults.night_start_hour);
        p.night_start_minute = j.value("night_start_minute", defaults.night_start_minute);
        p.night_end_hour = j.value("night_end_hour", defaults.night_end_hour);
        p.night_end_minute = j.value("night_end_minute", defaults.night_end_minute);
        p.fade_minutes = j.value("fade_minutes", defaults.fade_minutes);
        p.sanitize();
    }

    void BrightnessSchedule::sanitize() {
        if (mode != "solar" && mode != "fixed")
            mode = "clock";
        night_warmth = std::clamp(night_warmth, 0, 100);
        day_brightness = std::clamp(day_brightness, 1, 100);
        night_brightness = std::clamp(night_brightness, 1, 100);
        night_start_hour = std::clamp(night_start_hour, 0, 23);
        night_start_minute = std::clamp(night_start_minute, 0, 59);
        night_end_hour = std::clamp(night_end_hour, 0, 23);
        night_end_minute = std::clamp(night_end_minute, 0, 59);
        fade_minutes = std::clamp(fade_minutes, 0, 180);
    }

    BrightnessSchedule::Output BrightnessSchedule::current() const
    {
        const auto now = std::time(nullptr);
        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        std::optional<double> elevation;
        if (enabled && mode == "solar") {
            const auto conditions = Environment::current();
            // Artistic scene overrides never change physical panel brightness.
            if (conditions.sun_known)
                elevation = conditions.sun.elevation_deg;
        }
        return resolve(local.tm_hour * 60 + local.tm_min, elevation);
    }

    BrightnessSchedule::Output BrightnessSchedule::resolve(int minute, std::optional<double> elevation) const
    {
        if (!enabled)
            return {-1, 0, false};
        if (mode == "fixed")
            return {day_brightness, 0, false};
        const bool solar = mode == "solar";
        double night = night_fraction(minute);
        if (solar && elevation) {
            // Smoothstep from sunset to the end of civil twilight, reversed at dawn.
            const double t = std::clamp(-*elevation / 6.0, 0.0, 1.0);
            night = t * t * (3.0 - 2.0 * t);
        }
        return {static_cast<int>(std::lround(std::lerp(double(day_brightness), double(night_brightness), night))),
                solar ? static_cast<int>(std::lround(night_warmth * night)) : 0, solar && !elevation};
    }

    int BrightnessSchedule::brightness_at(int minute) const
    {
        return static_cast<int>(std::lround(std::lerp(double(day_brightness), double(night_brightness), night_fraction(minute))));
    }

    double BrightnessSchedule::night_fraction(int minute_of_day) const
    {
        constexpr int day_minutes = 24 * 60;
        minute_of_day = ((minute_of_day % day_minutes) + day_minutes) % day_minutes;
        const int start = night_start_hour * 60 + night_start_minute;
        const int end = night_end_hour * 60 + night_end_minute;
        if (start == end)
            return 0.0;

        const auto since = [&](int boundary) { return (minute_of_day - boundary + day_minutes) % day_minutes; };
        const int night_length = (end - start + day_minutes) % day_minutes;
        const int day_length = day_minutes - night_length;
        const bool is_night = since(start) < night_length;

        const double to = is_night ? 1.0 : 0.0;
        const int elapsed = is_night ? since(start) : since(end);
        const int phase_length = is_night ? night_length : day_length;
        const int fade = std::min(fade_minutes, phase_length);
        if (fade <= 0 || elapsed >= fade) return to;

        const double t = static_cast<double>(elapsed) / static_cast<double>(fade);
        return is_night ? t : 1.0 - t;
    }

    void from_json(const json &j, Schedule &p) {
        j.at("id").get_to(p.id);
        j.at("name").get_to(p.name);
        j.at("preset_id").get_to(p.preset_id);
        j.at("start_hour").get_to(p.start_hour);
        j.at("start_minute").get_to(p.start_minute);
        j.at("end_hour").get_to(p.end_hour);
        j.at("end_minute").get_to(p.end_minute);
        j.at("days_of_week").get_to(p.days_of_week);
        p.enabled = j.value("enabled", true);
    }

    void from_json(const json &j, SpotifyData &p) {
        string access, refresh;
        tmillis_t expires_at = 0;

        if (j.contains("access_token"))
            j.at("access_token").get_to(access);

        if (j.contains("refresh_token"))
            j.at("refresh_token").get_to(refresh);

        if (j.contains("expires_at"))
            j.at("expires_at").get_to(expires_at);

        if (!access.empty()) {
            p.access_token = access;
        }

        if (!refresh.empty()) {
            p.refresh_token = refresh;
        }

        p.expires_at = expires_at;
        p.client_id = j.value("client_id", "");
        p.client_secret = j.value("client_secret", "");
        p.pkce = j.value("pkce", false);
    }

    void from_json(const json &j, std::shared_ptr<Preset> &p) {
        vector<std::shared_ptr<Scenes::Scene> > scenes;
        if (j.contains("scenes")) {
            vector<json> scenes_json = j.at("scenes");

            scenes.reserve(scenes_json.size());

            for (const auto &item: scenes_json)
                scenes.push_back(Scenes::Scene::from_json(item));
        }


        p = std::make_shared<Preset>();

        p->scenes = std::move(scenes);
        p->transition_duration = j.value("transition_duration", static_cast<tmillis_t>(750));
        p->transition_name = j.value("transition_name", std::string("blend"));
        p->display_name = j.value("display_name", std::string());
    }

    void from_json(const json &j, std::unique_ptr<ImageProviders::General> &p) {
        p = std::move(ImageProviders::General::from_json(j));
    }

    void from_json(const json &j, std::unique_ptr<Scenes::Scene> &p) {
        p = std::move(Scenes::Scene::from_json(j));
    }

    bool SpotifyData::has_auth() const {
        return access_token.has_value() && !access_token->empty() &&
               refresh_token.has_value() && !refresh_token->empty() && expires_at != 0;
    }

    std::shared_ptr<Preset> Preset::create_default() {
        vector<shared_ptr<Scenes::Scene> > scenes;
        for (const auto &scene_wrapper: Plugins::PluginManager::instance()->get_scenes()) {
            auto scene = scene_wrapper->create();
            
            scene->update_default_properties();
            scene->register_properties();

            // Initialize from registered defaults, including required properties.
            // Loading an empty object makes required demo/plugin properties reject
            // an otherwise valid fresh-install default configuration.
            spdlog::debug("Creating default scene: {}", scene->get_name());
            nlohmann::json defaults = nlohmann::json::object();
            for (const auto &property : scene->get_properties())
                if (property) property->dump_to_json(defaults);
            scene->load_properties(defaults);

            scenes.push_back(std::move(scene));
        }

        auto preset = std::make_shared<Preset>();
        preset->scenes = scenes;
        preset->transition_duration = 750;
        preset->transition_name = "blend";
        preset->display_name = "Default";

        return preset;
    }

    bool SpotifyData::is_expired() const {
        return GetTimeInMillis() > this->expires_at;
    }

    bool Schedule::is_active_now() const {
        if (!enabled) return false;
        
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        std::tm result{};
        auto* tm =
#ifdef _WIN32
            localtime_s(&result, &time_t) ? nullptr : &result;
#else
            localtime_r(&time_t, &result);
#endif
        if (!tm) return false;
        
        return is_active_at_time(tm->tm_hour, tm->tm_min, tm->tm_wday);
    }
    
    bool Schedule::is_active_at_time(int hour, int minute, int day_of_week) const {
        if (!enabled) return false;
        
        // Check if today is in the scheduled days
        if (std::find(days_of_week.begin(), days_of_week.end(), day_of_week) == days_of_week.end()) {
            return false;
        }
        
        // Convert times to minutes for easier comparison
        int current_minutes = hour * 60 + minute;
        int start_minutes = start_hour * 60 + start_minute;
        int end_minutes = end_hour * 60 + end_minute;
        
        // Handle schedules that cross midnight
        if (start_minutes > end_minutes) {
            return current_minutes >= start_minutes || current_minutes <= end_minutes;
        } else {
            return current_minutes >= start_minutes && current_minutes <= end_minutes;
        }
    }

    void to_json(json &j, const UpdateSettings &p) {
        j = json{
            {"auto_update_enabled", p.auto_update_enabled},
            {"check_interval_hours", p.check_interval_hours},
            {"last_check_time", p.last_check_time},
            {"update_available", p.update_available},
            {"latest_version", p.latest_version},
            {"update_download_url", p.update_download_url}
        };
    }

    void to_json(json &j, const Schedule &p) {
        j = json{
            {"id", p.id},
            {"name", p.name},
            {"preset_id", p.preset_id},
            {"start_hour", p.start_hour},
            {"start_minute", p.start_minute},
            {"end_hour", p.end_hour},
            {"end_minute", p.end_minute},
            {"days_of_week", p.days_of_week},
            {"enabled", p.enabled}
        };
    }
}
