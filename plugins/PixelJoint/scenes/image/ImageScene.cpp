#include "ImageScene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <future>
#include <vector>

#include "Magick++.h"
#include "shared/matrix/plugin_loader/loader.h"
#include "shared/matrix/utils/shared.h"
#include "shared/matrix/utils/utils.h"
#include "spdlog/spdlog.h"

using namespace std;
using namespace spdlog;

namespace {
constexpr float kFadeSeconds = 0.8f;
constexpr float kPanSpeed = 14.0f;    // pixels per second at a 128 pixel panel
constexpr float kPanRest = 1.5f;      // seconds at rest at either end
constexpr size_t kMaxPanFrames = 48;  // wide animations need memory for every frame
constexpr size_t kMaxFrames = 600;

float smooth(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

Post* raw(std::variant<std::unique_ptr<Post>, std::shared_ptr<Post>>& post)
{
    return std::visit([](auto& p) -> Post* { return p.get(); }, post);
}

struct Pixels {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};
Pixels read_pixels(const Magick::Image& img)
{
    Pixels out{static_cast<int>(img.columns()), static_cast<int>(img.rows()), {}};
    const Magick::PixelPacket* p = img.getConstPixels(0, 0, img.columns(), img.rows());
    if (!p)
        throw std::runtime_error("Image pixel data is unavailable");
    out.rgba.resize(static_cast<size_t>(out.w) * static_cast<size_t>(out.h) * 4);
    for (size_t i = 0; i < out.rgba.size() / 4; ++i) {
        out.rgba[i * 4] = ScaleQuantumToChar(p[i].red);
        out.rgba[i * 4 + 1] = ScaleQuantumToChar(p[i].green);
        out.rgba[i * 4 + 2] = ScaleQuantumToChar(p[i].blue);
        out.rgba[i * 4 + 3] = 255 - ScaleQuantumToChar(p[i].opacity);
    }
    return out;
}

// The mount behind a picture: its own colours, spread wide and turned down, so
// a portrait or a sprite never stands on switched-off LEDs.
std::vector<float> paint_mount(const Pixels& art, int width, int height)
{
    constexpr int Cells = 10;
    std::array<std::array<float, 4>, Cells * Cells> cells{};
    for (int y = 0; y < art.h; ++y)
        for (int x = 0; x < art.w; ++x) {
            const uint8_t* p = &art.rgba[static_cast<size_t>(y * art.w + x) * 4];
            auto& c = cells[static_cast<size_t>(y * Cells / art.h * Cells + x * Cells / art.w)];
            const float a = p[3] / 255.0f;
            for (size_t i = 0; i < 3; ++i) c[i] += p[i] * a;
            c[3] += a;
        }
    std::array<float, 4> mean{};
    for (const auto& c : cells)
        for (size_t i = 0; i < 4; ++i) mean[i] += c[i];
    std::vector<float> out(static_cast<size_t>(width * height) * 3);
    const auto cell = [&](int x, int y, size_t i) {
        const auto& c = cells[static_cast<size_t>(std::clamp(y, 0, Cells - 1) * Cells + std::clamp(x, 0, Cells - 1))];
        // An empty cell takes the average colour of the whole picture.
        const float own = c[3] > 0.5f ? c[i] / c[3] : 0.0f, all = mean[3] > 0.5f ? mean[i] / mean[3] : 40.0f;
        const float trust = std::min(1.0f, c[3] * Cells * Cells / static_cast<float>(art.w * art.h));
        return all + (own - all) * trust * 0.75f;
    };
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const float u = (x + 0.5f) / width * Cells - 0.5f, v = (y + 0.5f) / height * Cells - 0.5f;
            const int cx = static_cast<int>(std::floor(u)), cy = static_cast<int>(std::floor(v));
            const float fx = smooth(u - cx), fy = smooth(v - cy);
            const float dx = 2.0f * (x + 0.5f) / width - 1.0f, dy = 2.0f * (y + 0.5f) / height - 1.0f;
            const float vignette = 0.46f - 0.13f * (dx * dx + dy * dy);
            // A faint canvas weave.
            const float weave = (x + y) % 2 ? 1.06f : 0.95f;
            for (size_t i = 0; i < 3; ++i) {
                const float top = cell(cx, cy, i) * (1 - fx) + cell(cx + 1, cy, i) * fx;
                const float low = cell(cx, cy + 1, i) * (1 - fx) + cell(cx + 1, cy + 1, i) * fx;
                out[static_cast<size_t>(y * width + x) * 3 + i] = (8.0f + top * (1 - fy) + low * fy) * vignette * weave;
            }
        }
    return out;
}
}  // namespace

// ---------------------------------------------------------------- loading
ImageScene::LoadResult ImageScene::load(const std::shared_ptr<ImageProviders::General>& category, const int width, const int height,
                                        const float seconds, const std::atomic<bool>& is_exiting)
{
    try {
        auto post_res = category->get_next_image();
        if (!post_res)
            return unexpected(post_res.error());
        if (!post_res->has_value())
            return nullopt;  // the category is used up
        auto post = std::move(post_res->value());

        // Landscapes keep the panel's height and pan sideways, as far as the time
        // allows. Everything else is fitted in whole.
        const float travel = std::max(0.0f, (seconds - 2.0f * kPanRest) * kPanSpeed * static_cast<float>(width) / 128.0f);
        const int room = width + static_cast<int>(std::min(travel, 2.0f * static_cast<float>(width)));
        auto images = raw(post)->process_images(room, height);
        if (!images || images->empty())
            return unexpected("Could not load image " + raw(post)->get_image_url());

        Artwork art;
        art.name = raw(post)->get_filename();
        const bool animated = images->size() > 1;
        int shown_w = static_cast<int>(images->front().columns());
        const bool pans = shown_w > width && images->size() <= kMaxPanFrames;
        if (shown_w > width && !pans) {
            // A long wide animation: fit it in instead, a pan would need too much memory.
            for (auto& img : *images) img.scale(Magick::Geometry(static_cast<size_t>(width), static_cast<size_t>(height)));
        }
        // Rounding can leave a picture a pixel or two short of the panel: close that gap.
        const auto close_gap = [](size_t have, int want) {
            const int gap = want - static_cast<int>(have);
            return gap > 0 && gap <= 2 ? static_cast<size_t>(want) : have;
        };
        for (auto& img : *images) {
            Magick::Geometry size(close_gap(img.columns(), width), close_gap(img.rows(), height));
            if (size.width() == img.columns() && size.height() == img.rows())
                continue;
            size.aspect(true);
            img.scale(size);
        }
        const Pixels first = read_pixels(images->front());
        art.width = pans ? first.w : width;
        art.height = height;
        const auto mount = paint_mount(first, art.width, art.height);
        // A cut-out sprite throws the shadow of its own shape, a picture that of its frame.
        bool cut_out = false;
        for (size_t i = 3; i < first.rgba.size() && !cut_out; i += 4) cut_out = first.rgba[i] < 128;
        for (size_t n = 0; n < std::min(images->size(), kMaxFrames); ++n) {
            if (is_exiting)
                return nullopt;
            const Pixels px = n == 0 ? first : read_pixels((*images)[n]);
            const int x0 = (art.width - px.w) / 2, y0 = (art.height - px.h) / 2;
            Artwork::Frame frame;
            frame.rgb.resize(static_cast<size_t>(art.width * art.height) * 3);
            for (int y = 0; y < art.height; ++y)
                for (int x = 0; x < art.width; ++x) {
                    const size_t to = static_cast<size_t>(y * art.width + x) * 3;
                    const int sx = x - x0, sy = y - y0;
                    const bool inside = sx >= 0 && sy >= 0 && sx < px.w && sy < px.h;
                    const uint8_t* p = inside ? &px.rgba[static_cast<size_t>(sy * px.w + sx) * 4] : nullptr;
                    const float a = p ? p[3] / 255.0f : 0.0f;
                    // The picture casts a soft shadow on its mount.
                    float shade = 1.0f;
                    if (cut_out) {
                        const int cx = sx - 3, cy = sy - 4;
                        if (cx >= 0 && cy >= 0 && cx < px.w && cy < px.h && px.rgba[static_cast<size_t>(cy * px.w + cx) * 4 + 3] >= 128)
                            shade = 0.4f;
                    }
                    else if (!inside) {
                        const int out = std::max({-sx - 1, sx - px.w, -sy - 1, sy - px.h, 0});
                        shade = out < 5 ? 0.30f + 0.14f * static_cast<float>(out) : 1.0f;
                    }
                    for (size_t i = 0; i < 3; ++i) {
                        const float back = mount[to + i] * shade;
                        frame.rgb[to + i] = static_cast<uint8_t>(std::clamp(p ? p[i] * a + back * (1.0f - a) : back, 0.0f, 255.0f));
                    }
                }
            const auto delay = (*images)[n].animationDelay();  // hundredths of a second
            frame.seconds = animated ? (delay > 0 ? static_cast<float>(delay) / 100.0f : 0.1f) : 0.0f;
            art.frames.push_back(std::move(frame));
        }
        return art;
    }
    catch (const std::exception& e) {
        return unexpected(std::string("Loading an image failed: ") + e.what());
    }
}

void ImageScene::start_loading()
{
    if (next_.valid() || providers.empty() || retry_in_ > 0.0f)
        return;
    curr_category %= static_cast<unsigned>(providers.size());
    next_ = async(launch::async, load, providers[curr_category], matrix_width, matrix_height,
                  static_cast<float>(image_display_duration->get()) / 1000.0f, std::cref(is_exiting));
}

bool ImageScene::take_next()
{
    if (!next_.valid() || next_.wait_for(chrono::seconds(0)) != future_status::ready)
        return false;
    auto result = next_.get();
    if (!result) {
        warn("Could not get next image: {}", result.error());
        // Skip a broken file at once, but do not hammer an unreachable site.
        if (++failures_ > 3)
            retry_in_ = 5.0f;
        return false;
    }
    if (!result->has_value()) {
        providers[curr_category]->flush();
        ++curr_category;
        // Every source came up empty in a row: wait before starting over.
        if (++failures_ > static_cast<int>(providers.size()) + 2)
            retry_in_ = 5.0f;
        return false;
    }
    failures_ = 0;
    if (art_) {
        previous_ = panel_;
        fade_ = 1.0f;
    }
    art_ = std::move(result->value());
    debug("Showing {}", art_->name);
    frame_ = 0;
    frame_time_ = shown_ = 0.0f;
    return true;
}

// ---------------------------------------------------------------- showing
void ImageScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    set_target_fps(30);
    retry_in_ = 0.0f;
    start_loading();
}

void ImageScene::after_render_stop()
{
    // The next visit opens with a new picture, not with the rest of this one.
    shown_ = 1e6f;
    fade_ = 0.0f;
    Scene::after_render_stop();
}

void ImageScene::compose(std::vector<uint8_t>& out) const
{
    const size_t row = static_cast<size_t>(matrix_width) * 3;
    out.resize(row * static_cast<size_t>(matrix_height));
    int x = 0;
    if (const int travel = art_->width - matrix_width; travel > 0) {
        const float whole = std::max(1.0f, static_cast<float>(image_display_duration->get()) / 1000.0f - 2.0f * kPanRest);
        x = std::clamp(static_cast<int>(std::lround(travel * smooth((shown_ - kPanRest) / whole))), 0, travel);
    }
    const auto& rgb = art_->frames[frame_].rgb;
    for (int y = 0; y < matrix_height; ++y)
        std::copy_n(&rgb[static_cast<size_t>(y * art_->width + x) * 3], row, &out[static_cast<size_t>(y) * row]);
}

bool ImageScene::render(rgb_matrix::FrameCanvas* canvas)
{
    const float dt = static_cast<float>(frame_context().delta_seconds);
    retry_in_ = std::max(0.0f, retry_in_ - dt);

    // Nothing to show yet (first picture of the scene): wait for it. The panel
    // keeps the previous scene's last frame meanwhile.
    for (int attempt = 0; !art_ && attempt < 10; ++attempt) {
        retry_in_ = 0.0f;
        start_loading();
        // Slow downloads (each has its own timeout) hold up playback, but it is not hung.
        while (next_.valid() && next_.wait_for(chrono::seconds(1)) != future_status::ready) PlaybackControl::report_progress();
        take_next();
    }
    if (!art_) {
        error("No image could be loaded");
        hold_current_frame();
        return false;
    }

    shown_ += dt;
    frame_time_ += dt;
    for (size_t n = 0; art_->frames.size() > 1 && frame_time_ >= art_->frames[frame_].seconds && n < art_->frames.size(); ++n) {
        frame_time_ -= art_->frames[frame_].seconds;
        frame_ = (frame_ + 1) % art_->frames.size();
    }
    start_loading();
    // A picture stays (and keeps moving) until the next one is ready.
    if (shown_ * 1000.0f >= static_cast<float>(image_display_duration->get()))
        take_next();

    compose(panel_);
    if (fade_ > 0.0f) {
        fade_ = std::max(0.0f, fade_ - dt / kFadeSeconds);
        const int old = static_cast<int>(256.0f * smooth(fade_));
        for (size_t i = 0; i < panel_.size(); ++i) panel_[i] = static_cast<uint8_t>((panel_[i] * (256 - old) + previous_[i] * old) >> 8);
    }
    canvas->SetRGB(0, 0, matrix_width, matrix_height, panel_.data());
    wait_until_next_frame();
    return true;
}

ImageScene::~ImageScene()
{
    is_exiting = true;
    while (next_.valid() && next_.wait_for(chrono::seconds(1)) != future_status::ready) PlaybackControl::report_progress();
}

string ImageScene::get_name() const {
    return "image_scene";
}

void ImageScene::load_properties(const nlohmann::json &j) {
    Scene::load_properties(j);

    auto is_array = json_providers.get()->get().is_array();
    if (!is_array)
        throw std::runtime_error("Providers of image scene " + this->get_name() + " must be an array");

    auto arr = json_providers->get();
    if (arr.empty())
        throw std::runtime_error("No image providers given for image scene " + this->get_name());

    providers.clear();
    for (const auto &provider_json: arr) {
        providers.push_back(ImageProviders::General::from_json(provider_json));
    }
}

std::unique_ptr<Scenes::Scene> ImageSceneWrapper::create() {
    return std::make_unique<ImageScene>();
}
