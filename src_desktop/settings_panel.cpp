#include "app_state.h"
#include "settings_panel.h"
#include "filters.h"
#include "matrix_connection.h"

#include <iostream>

#include <fmt/format.h>
#include <imgui.h>
#include "imgui_stdlib.h"
#include <shared/desktop/utils.h>
#include <spdlog/spdlog.h>

using namespace Config;

namespace desktop_app::detail {
SettingsPanel::SettingsPanel(Plugins::PluginManager* pluginManager, ConfigManager* configManager)
    : pl(pluginManager),
      cfg(configManager),
      hostname(configManager->getGeneralConfig().getHostname()),
      port(configManager->getGeneralConfig().getPort()),
      fpsLimit(configManager->getGeneralConfig().getFpsLimit()),
      udpFpsLimit(configManager->getGeneralConfig().getUdpFpsLimit()),
      matrixOnOnStart(cfg->getGeneralConfig().isTurnMatrixOnOnStart()),
      matrixOffOnExit(cfg->getGeneralConfig().isTurnMatrixOffOnExit()),
      ytdlpPathInput(cfg->getGeneralConfig().getYtDlpPath()),
      ytdlpStatusError(check_ytdlp_available())
{
}

    void SettingsPanel::render_producer_role(const WebsocketClient& client)
    {
        // With several desktops connected, the matrix picks one producer that
        // streams frames; the others stay on standby (see Server::register_desktop_producer).
        using Role = DesktopStreamState::ProducerRole;
        const ImVec4 green(0.2f, 0.8f, 0.3f, 1.0f);
        const ImVec4 amber(1.0f, 0.7f, 0.2f, 1.0f);
        switch (client.producerRole()) {
            case Role::Selected:
                ImGui::TextColored(green, "Matrix role: selected desktop");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s",
                                      "The matrix uses this desktop as its producer: it streams frames "
                                      "for desktop scenes and receives producer-only plugin requests.");
                break;
            case Role::Standby:
                ImGui::TextColored(amber, "Matrix role: standby (another desktop is selected)");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s",
                                      "Another connected desktop streams to the matrix. This desktop takes over "
                                      "when that one disconnects, or when it stays clearly more relevant "
                                      "(e.g. it has audio playing) for a few seconds.");
                break;
            case Role::Unreported:
                ImGui::TextDisabled("Matrix role: not reported (older matrix, this desktop streams)");
                break;
            case Role::Disconnected:
                return;
        }
        if (const int relevance = client.lastReportedRelevance(); relevance >= 0) {
            ImGui::SameLine();
            ImGui::TextDisabled("relevance %d/100", relevance);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s",
                                  "How useful this desktop is as producer right now, as reported to the matrix. "
                                  "A standby desktop clearly more relevant than the selected one takes over.");
        }
        if (!client.isMatrixEnabled())
            ImGui::TextDisabled("Matrix is off: streaming paused");
    }

    void SettingsPanel::render() {
        General &generalCfg = cfg->getGeneralConfig();
        ImGui::SeparatorText("General Device Settings");

        if (ImGui::InputTextWithHint("LED Matrix hostname", "e.g. led-matrix.local or 10.4.1.2", &hostname,
                                     ImGuiInputTextFlags_CallbackCharFilter, hostname_filter)) {
            std::cout << "Hostname changed to: " << hostname << std::endl;
            generalCfg.setHostname(hostname);
            ws->stop();
        }

        static std::string apiToken = generalCfg.getApiToken();
        if (ImGui::InputTextWithHint("API token", "optional", &apiToken, ImGuiInputTextFlags_Password)) {
            generalCfg.setApiToken(apiToken);
            ws->stop();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", "Only needed when LED_MATRIX_API_TOKEN is set on the Pi (/etc/default/led-matrix).");

        bool somethingInvalid = false;
        if (hostname.empty()) {
            const ImVec2 min = ImGui::GetItemRectMin();
            const ImVec2 max = ImGui::GetItemRectMax();
            ImDrawList *draw_list = ImGui::GetWindowDrawList();
            draw_list->AddRect(min, max, IM_COL32(255, 0, 0, 255), 0.0f, 0, 2.0f);
            somethingInvalid = true;
        }

        if (ImGui::InputScalar("Port", ImGuiDataType_U16, &port, nullptr, nullptr, "%u", ImGuiInputTextFlags_None)) {
            std::cout << "Port changed to: " << port << std::endl;
            generalCfg.setPort(port);
        }

        if (port < 1 || port > 65535) {
            const ImVec2 min = ImGui::GetItemRectMin();
            const ImVec2 max = ImGui::GetItemRectMax();
            ImDrawList *draw_list = ImGui::GetWindowDrawList();
            draw_list->AddRect(min, max, IM_COL32(255, 0, 0, 255), 0.0f, 0, 2.0f);
            somethingInvalid = true;
        }

        if (ImGui::InputInt("FPS Limit", &fpsLimit, 1, 5, ImGuiInputFlags_None)) {
            if (fpsLimit < 1) fpsLimit = 1;
            if (fpsLimit > 360) fpsLimit = 360;
            generalCfg.setFpsLimit(fpsLimit);
            HelloImGui::GetRunnerParams()->fpsIdling.fpsIdle = fpsLimit;
        }
        if (fpsLimit < 1 || fpsLimit > 360) {
            const ImVec2 min = ImGui::GetItemRectMin();
            const ImVec2 max = ImGui::GetItemRectMax();
            ImDrawList *draw_list = ImGui::GetWindowDrawList();
            draw_list->AddRect(min, max, IM_COL32(255, 0, 0, 255), 0.0f, 0, 2.0f);
            somethingInvalid = true;
        }

        if (ImGui::SliderInt("UDP Send FPS", &udpFpsLimit, 1, 120, "%d FPS")) {
            if (udpFpsLimit < 1) udpFpsLimit = 1;
            if (udpFpsLimit > 120) udpFpsLimit = 120;
            generalCfg.setUdpFpsLimit(udpFpsLimit);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s",
                              "Limits the rate at which frames are sent to the Pi. "
                              "Lower this if the Pi can't keep up (e.g. 15-25 FPS).");

        if (somethingInvalid) {
            ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Please fix the highlighted fields.");
        } else if (initialConnect) {
            ws->setUrl(fmt::format("ws://{}:{}/desktopWebsocket", hostname, port));
            ws->start();
            matrixVersionManager.checkMatrixVersionAsync(hostname, port);
            initialConnect = false;
            start_power_control(generalCfg.isTurnMatrixOnOnStart() && !restartedForUpdate);
        }

        if (HelloImGui::GetRunnerParams()->appWindowParams.hidden) {
            return;
        }

        if (startMinimized) {
            if (startupFrameCounter > 10) {
                spdlog::info("Hiding window after startup.");
                HelloImGui::GetRunnerParams()->appWindowParams.hidden = true;
                startMinimized = false;
            } else {
                startupFrameCounter++;
            }
            return;
        }

        if (ImGui::Checkbox("Turn Matrix On on Start", &matrixOnOnStart)) {
            generalCfg.setTurnMatrixOnOnStart(matrixOnOnStart);
        }
        ImGui::SameLine();
        if (ImGui::Checkbox("Turn Matrix Off on Exit", &matrixOffOnExit)) {
            generalCfg.setTurnMatrixOffOnExit(matrixOffOnExit);
        }

        bool followLid = generalCfg.isFollowLaptopLid();
        if (ImGui::Checkbox("Follow laptop lid", &followLid)) {
            generalCfg.setFollowLaptopLid(followLid);
            cfg->saveConfig();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Turn the matrix off when the lid closes and on when it opens.");

        ImGui::SeparatorText("External Tools");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##ytdlpPath", "yt-dlp binary path (empty = use PATH)", &ytdlpPathInput);

        auto applyYtDlpPath = [&] {
            generalCfg.setYtDlpPath(ytdlpPathInput);
            ytdlpStatusError = check_ytdlp_available();
            cfg->saveConfig();
        };

        if (ImGui::Button("Apply yt-dlp Path")) {
            applyYtDlpPath();
        }
        ImGui::SameLine();
        if (ImGui::Button("Browse...")) {
            const auto selectedPath = open_file_dialog("Select yt-dlp binary");
            if (!selectedPath.empty()) {
                ytdlpPathInput = selectedPath;
                applyYtDlpPath();
            }
        }
        if (!ytdlpPathInput.empty()) {
            ImGui::SameLine();
            if (ImGui::Button("Use PATH")) {
                ytdlpPathInput.clear();
                applyYtDlpPath();
            }
        }

        if (ytdlpStatusError.empty()) {
            const auto configured = generalCfg.getYtDlpPath();
            if (configured.empty())
                ImGui::TextColored(ImVec4(0.2f, 0.8f, 0.3f, 1.0f), "yt-dlp: found in PATH");
            else
                ImGui::TextColored(ImVec4(0.2f, 0.8f, 0.3f, 1.0f), "yt-dlp: configured binary is available");
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.25f, 0.25f, 1.0f), "%s", ytdlpStatusError.c_str());
        }
        ImGui::TextDisabled("Shared by Video and SpotifyMV. You can change this at any time.");

        auto state = ws->getReadyState();
        const std::string stateStr = ws->getReadyStateString();
        ImGui::Text("WebSocket is currently: %s", stateStr.c_str());

        if (state == ix::ReadyState::Closed) {
            if (ws->isTransportStarted()) {
                ImGui::BeginDisabled();
                ImGui::Button("Reconnecting...", ImVec2(0, 0));
                ImGui::EndDisabled();
            } else if (ImGui::Button("Connect", ImVec2(0, 0))) {
                ws->setUrl(fmt::format("ws://{}:{}/desktopWebsocket", hostname, port));
                ws->start();
                matrixVersionManager.checkMatrixVersionAsync(hostname, port);
                spdlog::info("Connecting to WebSocket at ws://{}:{}/desktopWebsocket", hostname, port);
            }
            return;
        }
        if (state == ix::ReadyState::Connecting) {
            ImGui::BeginDisabled();
            ImGui::Button("Connecting...", ImVec2(0, 0));
            ImGui::EndDisabled();
            return;
        }
        if (state == ix::ReadyState::Closing) {
            ImGui::BeginDisabled();
            ImGui::Button("Disconnecting...", ImVec2(0, 0));
            ImGui::EndDisabled();
            return;
        }
        if (ImGui::Button("Disconnect", ImVec2(0, 0))) {
            ws->stop();
            spdlog::info("Disconnecting from WebSocket at ws://{}:{}/desktopWebsocket", hostname, port);
        }

        ImGui::Text("Active Scene: %s", ws->getActiveScene().c_str());
        render_producer_role(*ws);
        auto last = ws->getLastError();
        if (!last.empty()) {
            ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Last Error: %s", last.c_str());
        }

        ImGui::SeparatorText("Plugin Settings");
        auto plugins = pl->get_plugins();
        if (plugins.empty()) {
            ImGui::Text("No plugins loaded.");
            return;
        }

        static std::pair<std::string, Plugins::DesktopPlugin *> selected = plugins[0];
        {
            ImGui::BeginChild("Plugin Selector Pane", ImVec2(150, 0),
                              ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
            for (const auto &currPair : plugins) {
                if (ImGui::Selectable(currPair.first.c_str(), selected.first == currPair.first))
                    selected = currPair;
            }
            ImGui::EndChild();
        }

        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::BeginChild(selected.first.c_str(), ImVec2(0, -ImGui::GetFrameHeightWithSpacing()));
        selected.second->render();
        ImGui::EndChild();
        ImGui::EndGroup();

        // With "Match Matrix Version" the desktop follows the matrix by itself.
        if (!updateManager.isFollowMatrixEnabled())
            matrixVersionManager.render(ImGui::GetCurrentContext());
    }

    void render_app_menu_items(HelloImGui::RunnerParams &runnerParams, ConfigManager *cfg) {
        General &generalCfg = cfg->getGeneralConfig();
        bool autostartEnabled = generalCfg.isAutostartEnabled();
        if (ImGui::MenuItem("Start with System", nullptr, autostartEnabled)) {
            generalCfg.setAutostartEnabled(!autostartEnabled);
        }

        if (ImGui::MenuItem("Save Config", nullptr, false)) {
            cfg->saveConfig();
        }

        ImGui::Separator();

        // Matrix version compatibility info
        auto matrixVersionInfo = matrixVersionManager.getLastCheckResult();
        std::string matrixVersionText = "Matrix Version: ";
        ImVec4 matrixVersionColor = ImVec4(0.7f, 0.7f, 0.7f, 1.0f); // Default gray

        switch (matrixVersionInfo.compatibility) {
            case MatrixVersionChecker::VersionCompatibility::Compatible:
                matrixVersionText += matrixVersionInfo.version.toString() + " ✓";
                matrixVersionColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f); // Green
                break;
            case MatrixVersionChecker::VersionCompatibility::MatrixNewer:
                matrixVersionText += matrixVersionInfo.version.toString() + " (newer)";
                matrixVersionColor = ImVec4(0.0f, 0.8f, 1.0f, 1.0f); // Blue
                break;
            case MatrixVersionChecker::VersionCompatibility::DesktopNewer:
                matrixVersionText += matrixVersionInfo.version.toString() + " (needs update)";
                matrixVersionColor = ImVec4(1.0f, 0.8f, 0.0f, 1.0f); // Orange
                break;
            case MatrixVersionChecker::VersionCompatibility::NetworkError:
                matrixVersionText += "Connection Error";
                matrixVersionColor = ImVec4(1.0f, 0.0f, 0.0f, 1.0f); // Red
                break;
            case MatrixVersionChecker::VersionCompatibility::ParseError:
                matrixVersionText += "Parse Error";
                matrixVersionColor = ImVec4(1.0f, 0.0f, 0.0f, 1.0f); // Red
                break;
        }

        // Use colored text for the menu item (read-only)
        ImGui::TextColored(matrixVersionColor, "%s", matrixVersionText.c_str());

        if (matrixVersionInfo.compatibility == MatrixVersionChecker::VersionCompatibility::DesktopNewer) {
            if (ImGui::MenuItem("Show Matrix Update Dialog")) {
                matrixVersionManager.clearDialogs();
                matrixVersionManager.checkMatrixVersionAsync(generalCfg.getHostname(), generalCfg.getPort());
            }
        }

        ImGui::Separator();

        if (ImGui::MenuItem("Check for Updates", nullptr, false)) {
            updateManager.checkForUpdatesManual();
        }

        if (const auto pending = updateManager.pendingRestartVersion(); !pending.empty()) {
            if (ImGui::MenuItem(("Restart to Update to v" + pending).c_str()))
                updateManager.requestRestart(false);
        }
        if (const auto status = updateManager.statusLine(); !status.empty())
            ImGui::TextDisabled("%s", status.c_str());

        bool updateNotificationsEnabled = updateManager.isUpdateNotificationsEnabled();
        if (ImGui::MenuItem("Check for Updates Automatically", nullptr, updateNotificationsEnabled)) {
            updateManager.setUpdateNotificationsEnabled(!updateNotificationsEnabled);
        }

        bool autoUpdate = updateManager.isAutoUpdateEnabled();
        if (ImGui::MenuItem("Install Updates Automatically", nullptr, autoUpdate)) {
            updateManager.setAutoUpdateEnabled(!autoUpdate);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s",
                              "Download and install updates in the background and restart while hidden in the tray.\n"
                              "Off: ask first.");

        bool followMatrix = updateManager.isFollowMatrixEnabled();
        if (ImGui::MenuItem("Match Matrix Version", nullptr, followMatrix)) {
            updateManager.setFollowMatrixEnabled(!followMatrix);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s",
                              "Run the same release as the matrix, so desktop rendering stays available.\n"
                              "When a newer release is out and the matrix updates itself, it updates first.");

        if (ImGui::BeginMenu("Update Settings")) {
            auto &prefs = updateManager.getUpdatePreferences();

            if (!prefs.skippedVersion.empty()) {
                ImGui::Text("Skipped version: %s", prefs.skippedVersion.c_str());
                if (ImGui::MenuItem("Clear skipped version")) {
                    prefs.skippedVersion = "";
                    prefs.save();
                }
                ImGui::Separator();
            }

            int remindDays = prefs.remindIntervalDays;
            if (ImGui::SliderInt("Remind interval (days)", &remindDays, 1, 30)) {
                prefs.remindIntervalDays = remindDays;
                prefs.save();
            }

            if (ImGui::MenuItem("Reset all preferences")) {
                updateManager.resetUpdatePreferences();
            }

            ImGui::EndMenu();
        }

        ImGui::Separator();

        if (ImGui::MenuItem("Hide to tray")) {
            runnerParams.appWindowParams.hidden = true;
        }
    }
}
