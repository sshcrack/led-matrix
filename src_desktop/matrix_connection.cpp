#include "matrix_connection.h"

#include <cpr/cpr.h>
#include <fmt/format.h>
#include <shared/desktop/config.h>
#include <spdlog/spdlog.h>

#include "app_state.h"

namespace desktop_app::detail {
std::shared_ptr<WebsocketClient> ws_sp;
WebsocketClient* ws = nullptr;
UpdateChecker::UpdateManager updateManager;
MatrixVersionChecker::MatrixVersionManager matrixVersionManager;

bool change_matrix_status(const std::string& hostname, uint16_t port, bool turnOn)
{
    try {
        auto url = fmt::format("http://{}:{}/set_enabled", hostname, port);

        cpr::Header headers;
        if (const auto auth = Config::matrixAuthorizationHeader(); !auth.empty())
            headers["Authorization"] = auth;
        cpr::Response response =
            cpr::Post(cpr::Url(url), headers, cpr::Payload{{"enabled", turnOn ? "true" : "false"}}, cpr::Timeout{5000L});
        if (response.error) {
            spdlog::error("Failed to change matrix status: {}", response.error.message);
        }
        else if (response.status_code != 200) {
            spdlog::error("Matrix power request returned HTTP {}", response.status_code);
        }
        else {
            spdlog::info("Matrix turned {} successfully.", turnOn ? "on" : "off");
            return true;
        }
    }
    catch (const std::exception& e) {
        spdlog::error("Exception while changing matrix status: {}", e.what());
    }
    return false;
}

void init_websocket()
{
    ws_sp = WebsocketClient::create();
    ws = ws_sp.get();
    WebsocketClient::setInstance(ws);
}
}  // namespace desktop_app::detail
