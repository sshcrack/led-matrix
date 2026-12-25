#include "ImagePreviewFixture.h"

#include <Magick++.h>

#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>

#include "shared/matrix/post.h"
#include "shared/matrix/utils/consts.h"

namespace fs = std::filesystem;

namespace {
// The host never resolves: only the seeded cache files are ever read. One
// picture per way of showing them: fitted, panned, and mounted with holes.
constexpr std::array<const char*, 3> FixtureUrls{"https://preview.invalid/pixeljoint-square.png",
                                                 "https://preview.invalid/pixeljoint-wide.png",
                                                 "https://preview.invalid/pixeljoint-sprite.png"};

fs::path cache_path(const char* url)
{
    Post post(url, false);
    return Constants::post_dir / post.get_filename();
}

void write_fixture_image(size_t kind, const fs::path& path)
{
    const size_t width = kind == 1 ? 160 : kind == 2 ? 24 : 48, height = kind == 2 ? 40 : 48;
    Magick::Image image(Magick::Geometry(width, height), Magick::ColorRGB(0.03, 0.04, 0.10));
    // A single-colour image starts out with a palette, which would win over the pixels below.
    image.classType(Magick::DirectClass);
    image.matte(kind == 2);
    image.modifyImage();
    auto* pixels = image.getPixels(0, 0, width, height);
    for (size_t y = 0; y < height; ++y) {
        for (size_t x = 0; x < width; ++x) {
            const double nx = kind == 2 ? (static_cast<double>(x) - 12.0) / 12.0 : (static_cast<double>(x % 48) - 24.0) / 24.0,
                         ny = (static_cast<double>(y) - height * 0.5) / (height * 0.5);
            const double radius = std::sqrt(nx * nx + ny * ny);
            const double band = std::floor(radius * 6.0) / 6.0, along = static_cast<double>(x) / width;
            const bool inside = radius < 0.92;
            auto& pixel = pixels[y * width + x];
            pixel.red = static_cast<MagickLib::Quantum>((inside ? 0.25 + band * 0.7 : 0.10 + 0.40 * along) * MaxRGB);
            pixel.green = static_cast<MagickLib::Quantum>((inside ? 0.75 - band * 0.5 : 0.16) * MaxRGB);
            pixel.blue = static_cast<MagickLib::Quantum>((inside ? 0.45 + (1.0 - band) * 0.4 : 0.40 - 0.20 * along) * MaxRGB);
            pixel.opacity = kind == 2 && !inside ? MaxRGB : 0;
        }
    }
    image.syncPixels();
    image.write(path.string());
}

class Provider final : public Previews::DataProvider {
public:
    [[nodiscard]] std::string_view id() const override { return ImagePreviewFixture::InputId; }

    void begin(const Previews::RunContext&) override
    {
        active_ = ImagePreviewFixture::enabled();
        if (!active_)
            return;
        std::error_code ec;
        fs::create_directories(Constants::post_dir, ec);
        if (ec)
            throw std::runtime_error("Could not create " + Constants::post_dir.string() + ": " + ec.message());
        for (size_t i = 0; i < FixtureUrls.size(); ++i) write_fixture_image(i, cache_path(FixtureUrls[i]));
    }

    // ImageScene deletes a decoded post file (store_processed_file=false), so
    // seed it again before the collection cycles back to it.
    void update(const Scenes::SceneFrameContext&) override
    {
        if (!active_)
            return;
        std::error_code ec;
        for (size_t i = 0; i < FixtureUrls.size(); ++i)
            if (const auto path = cache_path(FixtureUrls[i]); !fs::exists(path, ec))
                write_fixture_image(i, path);
    }

    void end() noexcept override
    {
        if (!active_)
            return;
        std::error_code ec;
        for (const char* url : FixtureUrls) fs::remove(cache_path(url), ec);
    }

private:
    bool active_ = false;
};
}  // namespace

namespace ImagePreviewFixture {
bool enabled()
{
    const char* value = std::getenv("LED_MATRIX_PREVIEW_OFFLINE");
    return value != nullptr && *value != '\0' && std::string_view(value) != "0";
}

nlohmann::json providers_json()
{
    return nlohmann::json::array({{{"type", "collection"}, {"arguments", {{"images", FixtureUrls}}}}});
}

std::unique_ptr<Previews::DataProvider> make_provider()
{
    return std::make_unique<Provider>();
}
}  // namespace ImagePreviewFixture
