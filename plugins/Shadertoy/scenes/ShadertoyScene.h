#pragma once

#include <filesystem>
#include <optional>

#include "ShaderMetadata.h"
#include "matrix/ShadertoyPlugin.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/config/shader_providers/general.h"
#include "shared/matrix/wrappers.h"

namespace Scenes {
extern std::atomic_bool switchToNextRandomShader;

class StreamedShaderScene : public Scene {
    std::uint64_t request_id_ = 0;
    double waiting_seconds_ = 0;
    std::weak_ptr<const FrameStream::Frame> last_frame_;

protected:
    ShadertoyPlugin* plugin;
    StreamedShaderScene();
    void request_shader(const std::string& message);
    bool show_shader(rgb_matrix::FrameCanvas* canvas);

public:
    void after_render_stop() override;
};

class ShadertoyScene : public StreamedShaderScene {
    // Make lastUrlSent a static member variable, declared here
    static std::string lastUrlSent;

    std::vector<std::shared_ptr<ShaderProviders::General> > providers;
    unsigned int curr_provider_index = 0;
    unsigned int failed_provider_count = 0;
    bool showing_loading_animation = false;
    unsigned int loading_animation_frame = 0;

    void render_loading_animation(rgb_matrix::FrameCanvas* canvas);

public:
    ShadertoyScene() = default;

    ~ShadertoyScene() override = default;

    bool render(rgb_matrix::FrameCanvas* canvas) override;

    string get_name() const override;
    std::string get_category() const override { return "Shaders"; }

    void register_properties() override;

    void load_properties(const nlohmann::json& j) override;

    tmillis_t get_default_duration() override { return 20000; }

    int get_default_weight() override { return 5; }

    void after_render_stop() override;

    // Properties for the scene
    PropertyPointer<nlohmann::json> json_providers = MAKE_PROPERTY(
        "shader_providers", nlohmann::json, nlohmann::json::parse(R"([{"type":"random","arguments":{"min_page":0,"max_page":100}}])"));

    [[nodiscard]] bool needs_desktop_app() override { return true; }
    [[nodiscard]] SceneCapabilities get_capabilities() const override
    {
        auto caps = Scene::get_capabilities();
        // The Pi already receives fully rendered shader pixels from the
        // Shadertoy desktop plugin. Sending that proxy scene through the
        // generic worker would add a second hop without moving GPU work.
        caps.supports_remote_rendering = false;
        return caps;
    }
};

    class ShadertoySceneWrapper : public Plugins::SceneWrapper {
    public:
        std::unique_ptr<Scenes::Scene> create() override;
    };

    class CustomShadertoyScene : public StreamedShaderScene {
        std::filesystem::path shader_path_;
        std::string scene_name_;
        std::string scene_prefix_;
        std::string last_shader_sent_;
        // Installed shaders live in the running release. User shaders can
        // change in place and must still pick up edits during playback.
        std::optional<CustomShaderMetadata> builtin_metadata_;
        [[nodiscard]] bool audio_reactive() const;

    public:
        explicit CustomShadertoyScene(std::filesystem::path shader_path, std::string scene_prefix = "custom_shader:");
        ~CustomShadertoyScene() override = default;

        bool render(rgb_matrix::FrameCanvas *canvas) override;
        string get_name() const override;
        std::string get_category() const override { return scene_prefix_ == "shader:" ? "Shaders" : "Custom Shaders"; }
        [[nodiscard]] SceneDescriptor get_descriptor() const override;
        [[nodiscard]] Previews::SceneSpec get_preview_spec() const override;
        void register_properties() override {}
        tmillis_t get_default_duration() override { return 20000; }
        int get_default_weight() override { return 5; }
        [[nodiscard]] bool needs_desktop_app() override { return true; }
        [[nodiscard]] bool supports_virtual_time() const override { return true; }
        [[nodiscard]] SceneCapabilities get_capabilities() const override;
        void after_render_stop() override;
    };

    class CustomShadertoySceneWrapper : public Plugins::SceneWrapper {
        std::filesystem::path shader_path_;
        std::string scene_prefix_;
        std::string name_;

    public:
        explicit CustomShadertoySceneWrapper(std::filesystem::path shader_path, std::string scene_prefix = "custom_shader:");
        std::unique_ptr<Scenes::Scene> create() override;
        std::string get_name() override { return name_; }
    };
} // namespace Scenes
