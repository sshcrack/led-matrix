#pragma once

#include <atomic>
#include <expected>
#include <future>
#include <optional>
#include <utility>

#include "led-matrix.h"
#include "matrix/ImagePreviewFixture.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/config/data.h"
#include "shared/matrix/plugin/main.h"
#include "shared/matrix/utils/utils.h"
#include "spdlog/spdlog.h"

struct ImageInfo {
    vector<Magick::Image> frames;
    std::variant<std::unique_ptr<Post>, std::shared_ptr<Post> > post;
};

/// A picture ready to show: opaque RGB frames as tall as the panel. A wide one
/// is broader than the panel and pans; one that does not fill it is mounted on
/// a dark, blurred copy of itself.
struct Artwork {
    int width = 0, height = 0;
    struct Frame {
        std::vector<uint8_t> rgb;
        float seconds = 0.0f;
    };
    std::vector<Frame> frames;
    std::string name;
};

const std::string PROVIDER_DEFAULT = R"(
[
{
  "type": "pages",
  "arguments": {
    "pages_begin": 0,
    "pages_end": -1
  }
}
])";

class ImageScene final : public Scenes::Scene {
    using LoadResult = std::expected<optional<Artwork>, string>;

    std::vector<std::shared_ptr<ImageProviders::General> > providers;
    unsigned int curr_category = 0;
    std::atomic<bool> is_exiting{false};
    std::future<LoadResult> next_;  // the following picture loads while one is up
    float retry_in_ = 0.0f;
    int failures_ = 0;

    std::optional<Artwork> art_;
    size_t frame_ = 0;
    float frame_time_ = 0.0f, shown_ = 0.0f;  // seconds
    std::vector<uint8_t> panel_, previous_;   // what is on the panel; the picture that fades out
    float fade_ = 0.0f;                       // 1..0 while `previous_` gives way

    void start_loading();
    /// Takes a finished load. True when a new picture is up.
    bool take_next();
    void compose(std::vector<uint8_t>& out) const;
    static LoadResult load(const std::shared_ptr<ImageProviders::General>& category, int width, int height, float seconds,
                           const std::atomic<bool>& is_exiting);

    PropertyPointer<tmillis_t> image_display_duration = MAKE_PROPERTY("display_duration", tmillis_t, 15000);
    PropertyPointer<nlohmann::json> json_providers = MAKE_PROPERTY("providers", nlohmann::json,
                                                                   nlohmann::json::parse(PROVIDER_DEFAULT));

public:
    void initialize(int width, int height) override;
    void after_render_stop() override;
    /// Return true if scene should continue rendering
    bool render(rgb_matrix::FrameCanvas *canvas) override;

    [[nodiscard]] string get_name() const override;

    std::string get_category() const override { return "Images"; }
    Scenes::SceneCapabilities get_capabilities() const override {
        auto caps = Scenes::Scene::get_capabilities();
        caps.requires_network = true;
        return caps;
    }

    // Offline previews (LED_MATRIX_PREVIEW_OFFLINE, CI's sanitizer sweep) show a
    // fixture image instead of scraping the network; published previews keep
    // the real artwork.
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        if (!ImagePreviewFixture::enabled())
            return Scene::get_preview_spec();
        auto spec = Previews::SceneSpec::with_inputs({ImagePreviewFixture::InputId});
        spec.set_property("providers", ImagePreviewFixture::providers_json());
        spec.set_property("display_duration", 2000);  // shows the change of pictures too
        return spec;
    }

    void register_properties() override {
        image_display_duration->label("Time per picture");
        add_property(image_display_duration);
        add_property(json_providers);
        json_providers->label("Sources").control("image_sources");
    }

    using Scene::Scene;

    ~ImageScene() override;

    void load_properties(const nlohmann::json &j) override;


    tmillis_t get_default_duration() override {
        return 25000;
    }

    int get_default_weight() override {
        return 7;
    }
};

class ImageSceneWrapper final : public Plugins::SceneWrapper {
    std::unique_ptr<Scenes::Scene> create() override;
};
