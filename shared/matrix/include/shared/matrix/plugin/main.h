#pragma once

#include <shared/matrix/server/common.h>
#include <shared/matrix/server/desktop_hub.h>
#include <shared/matrix/wrappers.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
// ReSharper disable once CppUnusedIncludeDirective
// This is included so the plugins don't have to include it every time
#include "shared/common/plugin_macros.h"
#include "shared/matrix/post_processing_effect.h"
#include "shared/matrix/transition_effect.h"
#include "shared/matrix/preview.h"

using std::string;
using std::vector;
using router_t = restinio::router::express_router_t<>;

namespace Config {
class MainConfig;
}

namespace Plugins
{
    class BasicPlugin
    {
        vector<std::shared_ptr<ImageProviderWrapper>> image_providers;
        vector<std::shared_ptr<ShaderProviderWrapper>> shader_providers;
        vector<std::shared_ptr<SceneWrapper>> scenes;
        vector<std::shared_ptr<Previews::DataProvider>> preview_data_providers;
        std::atomic<Config::MainConfig*> host_config_{nullptr};
        std::atomic<Server::DesktopHub*> desktop_hub_{nullptr};
        // width in the high, height in the low 32 bits: one atomic, so a
        // reader never sees the width of one size and the height of another.
        std::atomic<std::uint64_t> matrix_size_{0};

        virtual vector<std::unique_ptr<ImageProviderWrapper>>
        create_image_providers() = 0;

        virtual vector<std::unique_ptr<ShaderProviderWrapper>>
        create_shader_providers() {
            return {};
        }

        virtual vector<std::unique_ptr<SceneWrapper>> create_scenes() = 0;

        virtual vector<std::unique_ptr<Previews::DataProvider>> create_preview_data_providers() {
            return {};
        }

    public:
        // Transport seam, matching DesktopPlugin: integration tests can join
        // the real scene/plugin logic without opening a production socket.
        using MessageSink = std::function<void(const std::string&, const std::string&)>;
        static SHARED_MATRIX_API void set_message_sink(MessageSink sink);
        static SHARED_MATRIX_API bool deliver_to_message_sink(const std::string& plugin, const std::string& message);
        virtual vector<std::unique_ptr<PostProcessingEffect>> create_effects() {
            return {};
        }

        virtual vector<std::unique_ptr<TransitionEffect>> create_transitions() {
            return {};
        }

        /// Runtime Input ids this plugin can publish in production. Registry
        /// validation uses these declarations to reject misspelled or orphaned
        /// scene requirements before playback starts.
        [[nodiscard]] virtual vector<std::string> get_runtime_input_ids() const {
            return {};
        }
        std::string _plugin_location;

        [[nodiscard]] std::string get_plugin_location() const
        {
            return _plugin_location;
        }

        /// The host's config (daemon, scene worker, preview generator). The
        /// host attaches it through PluginManager::attach_host_config() before
        /// before_server_init() and keeps it alive until the plugin is
        /// destroyed. Null while the host builds its config (scenes created
        /// for saved presets then see no config) and in hosts without one.
        [[nodiscard]] Config::MainConfig* host_config() const noexcept { return host_config_.load(std::memory_order_acquire); }

        void set_host_config(Config::MainConfig* config) noexcept { host_config_.store(config, std::memory_order_release); }

        /// The daemon's desktop connections. Attached through
        /// PluginManager::attach_desktop_hub() before before_server_init() and
        /// detached (null) before the daemon destroys it. Null in hosts without
        /// desktop sockets (scene worker, preview generator): messages to the
        /// desktop are then dropped and no desktop counts as connected.
        [[nodiscard]] Server::DesktopHub* desktop_hub() const noexcept { return desktop_hub_.load(std::memory_order_acquire); }

        void set_desktop_hub(Server::DesktopHub* hub) noexcept { desktop_hub_.store(hub, std::memory_order_release); }

        struct MatrixSize {
            int width = 0;
            int height = 0;
        };

        /// The size of the matrix the host renders for. Attached through
        /// PluginManager::attach_matrix_size() before before_server_init()
        /// (the scene worker re-attaches it per render session); 0x0 until
        /// then. Scenes use their canvas size instead.
        [[nodiscard]] MatrixSize matrix_size() const noexcept
        {
            const auto packed = matrix_size_.load(std::memory_order_acquire);
            return {static_cast<int>(packed >> 32), static_cast<int>(packed & 0xffffffffU)};
        }

        void set_matrix_size(int width, int height) noexcept
        {
            const auto packed = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(width)) << 32) | static_cast<std::uint32_t>(height);
            matrix_size_.store(packed, std::memory_order_release);
        }

        /// True while at least one desktop controller is connected.
        [[nodiscard]] bool is_desktop_connected() const noexcept
        {
            const auto* hub = desktop_hub();
            return hub != nullptr && hub->has_controller();
        }

        virtual ~BasicPlugin() = default;

        vector<std::shared_ptr<ImageProviderWrapper>> get_image_providers()
        {
            if (image_providers.empty())
            {
                auto providers = create_image_providers();
                image_providers.reserve(providers.size());
                for (auto &item : providers)
                {
                    image_providers.push_back(std::move(item));
                }
            }

            return image_providers;
        }

        vector<std::shared_ptr<ShaderProviderWrapper>> get_shader_providers()
        {
            if (shader_providers.empty())
            {
                auto providers = create_shader_providers();
                shader_providers.reserve(providers.size());
                for (auto &item : providers)
                {
                    shader_providers.push_back(std::move(item));
                }
            }

            return shader_providers;
        }

        vector<std::shared_ptr<SceneWrapper>> get_scenes()
        {
            if (scenes.empty())
            {
                auto sc = create_scenes();
                scenes.reserve(sc.size());
                for (auto &item : sc)
                {
                    scenes.push_back(std::move(item));
                }
            }

            return scenes;
        }


        vector<std::shared_ptr<Previews::DataProvider>> get_preview_data_providers()
        {
            if (preview_data_providers.empty())
            {
                auto providers = create_preview_data_providers();
                preview_data_providers.reserve(providers.size());
                for (auto &item : providers)
                    preview_data_providers.push_back(std::move(item));
            }
            return preview_data_providers;
        }

        // Lifecycle hooks. Hosts run them through plugin/lifecycle.h, so a
        // returned error string or a thrown exception is handled the same way
        // in the daemon, the scene worker and the preview generator: init
        // failures are fatal, pre_exit failures are logged.
        //
        // before_server_init(): runs before the HTTP server accepts requests.
        //   Create every object that register_routes() handlers touch here.
        // after_server_init(): runs once the HTTP server is listening, so it
        //   may block on a request to it (e.g. an OAuth callback). Routes can
        //   already be called while it runs.
        // pre_exit(): runs during shutdown; must tolerate the init hooks having
        //   failed or never run.
        virtual std::optional<string> before_server_init()
        {
            return std::nullopt;
        };

        virtual std::optional<string> after_server_init()
        {
            return std::nullopt;
        };

        virtual std::optional<string> pre_exit()
        {
            return std::nullopt;
        }

        /// Return with a string value to send an initial message to the desktop client
        virtual std::optional<std::vector<std::string>> on_websocket_open()
        {
            // Default implementation does nothing
            return std::nullopt;
        }

        /// Returns true if the request has been handled by this plugin
        virtual std::unique_ptr<router_t> register_routes(std::unique_ptr<router_t> router) { return router; }

        /// Return true if the request has been handled by this plugin
        virtual bool on_udp_packet(const uint8_t /*pluginId*/, const uint8_t* /*data*/, const size_t /*size*/) { return false; }

        virtual std::string get_plugin_name() const = 0;

        // Some desktop plugins are single physical media producers. Multiple
        // controller connections may coexist, but only the elected producer
        // owner may receive commands or publish state for such a plugin.
        [[nodiscard]] virtual bool requires_single_desktop_producer() const
        {
            return false;
        }

        virtual void on_websocket_message(const std::string& /*message*/)
        {
            // Default implementation does nothing
        }

        virtual void send_msg_to_desktop(const std::string &msg)
        {
            if (deliver_to_message_sink(get_plugin_name(), msg))
                return;
            if (const auto* hub = desktop_hub())
                hub->send_plugin_message(get_plugin_name(), msg, requires_single_desktop_producer());
        }

    };
}
