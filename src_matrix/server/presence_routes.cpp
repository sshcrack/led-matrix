#include "presence_routes.h"

#include <ctime>
#include <nlohmann/json.hpp>

#include "presence/presence_service.h"
#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/server/server_utils.h"

using json = nlohmann::json;

namespace {
constexpr int kMaxGuestHours = 14 * 24;

/// Applies a partial update; returns an error text (empty on success).
std::string apply_patch(const json& patch, Presence::Settings& settings)
{
    for (const auto& [key, value] : patch.items()) {
        if (key == "enabled" || key == "control") {
            if (!value.is_boolean())
                return key + " must be true or false";
            (key == "enabled" ? settings.enabled : settings.control) = value;
        }
        else if (key == "away_minutes") {
            if (!value.is_number_integer() || value < Presence::kMinAwayMinutes || value > Presence::kMaxAwayMinutes)
                return "away_minutes must be 5..240";
            settings.away_minutes = value;
        }
        else if (key == "guest_hours") {
            if (!value.is_number_integer() || value < 0 || value > kMaxGuestHours)
                return "guest_hours must be 0..336";
            const int hours = value;
            settings.guests_until = hours == 0 ? 0 : static_cast<std::int64_t>(std::time(nullptr)) + hours * 3600;
        }
        else if (key == "phones") {
            if (!value.is_array() || value.size() > Presence::kMaxPhones)
                return "phones must be a list of at most 10";
            settings.phones.clear();
            for (const auto& phone : value) {
                if (!phone.is_object() || !phone.contains("mac") || !phone["mac"].is_string() || !phone.contains("name") ||
                    !phone["name"].is_string() || phone["name"].get_ref<const std::string&>().size() > 60)
                    return "a phone needs a mac and a name of at most 60 characters";
                const auto mac = Presence::normalize_mac(phone["mac"]);
                if (mac.empty())
                    return "mac must look like aa:bb:cc:dd:ee:ff";
                settings.phones.push_back({mac, phone["name"]});
            }
        }
        else {
            return "Unknown home detection setting: " + key;
        }
    }
    settings.sanitize();
    return {};
}
}  // namespace

std::unique_ptr<Server::router_t> Server::add_presence_routes(std::unique_ptr<router_t> router, Config::MainConfig* cfg,
                                                              Presence::Service* presence)
{
    const auto status = [presence](const auto& req) { return presence->status(req->remote_endpoint().address().to_string()); };

    router->http_get("/presence", [status](const auto& req, auto) { return reply_with_json(req, status(req)); });

    // Partial update: only the given keys change.
    router->http_post("/presence", [cfg, presence, status](const auto& req, auto) {
        const json patch = json::parse(req->body(), nullptr, false);
        if (!patch.is_object())
            return reply_with_error(req, "Expected a JSON object");
        auto settings = cfg->get_presence();
        if (const auto problem = apply_patch(patch, settings); !problem.empty())
            return reply_with_error(req, problem);
        const bool saved = cfg->set_presence(settings);
        presence->update_settings(settings);
        if (!saved)
            return reply_with_error(req, "Could not save the home detection settings", restinio::status_internal_server_error());
        return reply_with_json(req, status(req));
    });

    // Looks for all devices in the network; poll GET /presence until "scanning" is false.
    router->http_get("/presence/scan", [](const auto& req, auto) { return reply_use_post(req); });
    router->http_post("/presence/scan", [presence, status](const auto& req, auto) {
        presence->request_scan();
        return reply_with_json(req, status(req));
    });

    return router;
}
