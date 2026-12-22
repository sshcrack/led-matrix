#include "schedule_management.h"
#include "shared/matrix/utils/shared.h"
#include "shared/matrix/server/server_utils.h"
#include "shared/matrix/utils/uuid.h"
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>
#include <chrono>
#include <ctime>

using json = nlohmann::json;
using namespace spdlog;

static json brightness_status(const ConfigData::BrightnessSchedule& schedule)
{
    json result = schedule;
    const auto output = schedule.current();
    result["current_brightness"] = output.brightness;
    result["current_warmth"] = output.warmth;
    result["clock_fallback"] = output.clock_fallback;
    return result;
}

std::unique_ptr<Server::router_t> Server::add_schedule_routes(std::unique_ptr<router_t> router, Config::MainConfig* cfg)
{
    // GET routes
    router->http_get("/schedules", [cfg](const auto& req, auto) {
        const auto schedules = cfg->get_schedules();
        return reply_with_json(req, json(schedules));
    });

    router->http_get("/schedule", [cfg](const auto& req, auto) {
        const auto qp = restinio::parse_query(req->header().query());
        if (!qp.has("id")) {
            return reply_with_error(req, "No schedule ID given");
        }

        const string id{qp["id"]};
        const auto schedules = cfg->get_schedules();
        const auto it = schedules.find(id);

        if (it == schedules.end()) {
            return reply_with_error(req, "Schedule not found");
        }

        return reply_with_json(req, json(it->second));
    });

    router->http_get("/brightness_schedule",
                     [cfg](const auto& req, auto) { return reply_with_json(req, brightness_status(cfg->get_brightness_schedule())); });

    router->http_post("/brightness_schedule", [cfg](const auto& req, auto) {
        ConfigData::BrightnessSchedule schedule;
        try {
            schedule = json::parse(req->body()).template get<ConfigData::BrightnessSchedule>();
        }
        catch (const std::exception& ex) {
            warn("Invalid brightness schedule payload: {}", ex.what());
            return reply_with_error(req, "Invalid json payload");
        }
        if (!cfg->set_brightness_schedule(schedule))
            return reply_with_error(req, "Could not save the brightness schedule", restinio::status_internal_server_error());
        return reply_with_json(req, brightness_status(cfg->get_brightness_schedule()));
    });

    router->http_get("/scheduling_status", [cfg](const auto& req, auto) {
        const auto enabled = cfg->is_scheduling_enabled();
        const auto active_preset = cfg->get_active_scheduled_preset();

        return reply_with_json(req, {
                                   {"enabled", enabled},
                                   {"active_preset", active_preset.value_or("none")}
                               });
    });

    router->http_post("/scheduling_status", [cfg](const auto& req, auto) {
        string str_body = req->body();
        json j;
        try {
            j = json::parse(str_body);
        }
        catch (std::exception& ex) {
            warn("Invalid json payload {}", ex.what());
            return reply_with_error(req, "Invalid json payload");
        }

        if (!j["enabled"].is_boolean()) {
            return reply_with_error(req, "No enabled parameter given");
        }

        bool enabled = j["enabled"].get<bool>();
        const bool saved = cfg->set_scheduling_enabled(enabled);
        PlaybackControl::restart("scheduling_enabled_changed");
        if (!saved)
            return reply_with_error(req, "Could not save the scheduling setting", restinio::status_internal_server_error());

        return reply_with_json(req, {{"enabled", enabled}});
    });

    // POST routes
    router->http_post("/schedule", [cfg](auto req, auto) {
        const auto qp = restinio::parse_query(req->header().query());
        string id;

        if (qp.has("id")) {
            id = qp["id"];
        }
        else {
            id = uuid::generate_uuid_v4();
        }

        string str_body = req->body();
        json j;
        try {
            j = json::parse(str_body);
            j["id"] = id;
        }
        catch (std::exception& ex) {
            warn("Invalid json payload {}", ex.what());
            return reply_with_error(req, "Invalid json payload");
        }

        try {
            ConfigData::Schedule schedule;
            j.get_to(schedule);
            schedule.id = id; // Ensure ID matches

            // Validate schedule data
            if (schedule.start_hour < 0 || schedule.start_hour > 23 ||
                schedule.end_hour < 0 || schedule.end_hour > 23 ||
                schedule.start_minute < 0 || schedule.start_minute > 59 ||
                schedule.end_minute < 0 || schedule.end_minute > 59) {
                return reply_with_error(req, "Invalid time values");
            }

            // Validate days of week
            for (const int day: schedule.days_of_week) {
                if (day < 0 || day > 6) {
                    return reply_with_error(req, "Invalid day of week");
                }
            }

            // Check if preset exists
            const auto presets = cfg->get_presets();
            if (!presets.contains(schedule.preset_id)) {
                return reply_with_error(req, "Preset not found");
            }

            const bool saved = cfg->set_schedule(id, schedule);
            PlaybackControl::restart("schedule_changed");
            if (!saved)
                return reply_with_error(req, "Could not save the schedule", restinio::status_internal_server_error());
            return reply_with_json(req, {{"success", "Schedule saved"}, {"id", id}});
        }
        catch (std::exception& ex) {
            warn("Invalid schedule data {}", ex.what());
            return reply_with_error(req, "Could not parse schedule data");
        }
    });

    // DELETE routes
    router->http_delete("/schedule", [cfg](auto req, auto) {
        const auto qp = restinio::parse_query(req->header().query());
        if (!qp.has("id")) {
            return reply_with_error(req, "No schedule ID given");
        }

        const string id{qp["id"]};
        const auto result = cfg->delete_schedule(id);
        if (result == Config::Change::NotFound)
            return reply_with_error(req, "Schedule not found");
        PlaybackControl::restart("schedule_deleted");
        if (result == Config::Change::SaveFailed)
            return reply_with_error(req, "Could not save the deletion", restinio::status_internal_server_error());

        return reply_with_json(req, {{"success", "Schedule deleted"}});
    });

    return router;
}
