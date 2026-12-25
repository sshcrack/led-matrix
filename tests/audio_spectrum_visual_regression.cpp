#include <emulator.h>
#include <led-matrix.h>
#include <matrix-factory.h>
#include <shared/matrix/audio_state.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

#include "plugins/AudioVisualizer/scenes/AudioSpectrumScene.h"

namespace {
constexpr int Width = 128;
constexpr int Height = 128;
constexpr float Pi = 3.14159265358979323846f;

std::vector<std::uint8_t> capture(rgb_matrix::FrameCanvas* canvas)
{
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(Width) * Height * 3);
    for (int y = 0; y < Height; ++y) {
        for (int x = 0; x < Width; ++x) {
            std::uint8_t r = 0, g = 0, b = 0;
            canvas->GetPixel(x, y, &r, &g, &b);
            const auto index = static_cast<std::size_t>((y * Width + x) * 3);
            pixels[index] = r;
            pixels[index + 1] = g;
            pixels[index + 2] = b;
        }
    }
    return pixels;
}

float changed_pixel_fraction(const std::vector<std::uint8_t>& a, const std::vector<std::uint8_t>& b)
{
    int changed = 0;
    for (int pixel = 0; pixel < Width * Height; ++pixel) {
        const auto i = static_cast<std::size_t>(pixel) * 3;
        const int delta = std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i])) +
                          std::abs(static_cast<int>(a[i + 1]) - static_cast<int>(b[i + 1])) +
                          std::abs(static_cast<int>(a[i + 2]) - static_cast<int>(b[i + 2]));
        if (delta > 24)
            ++changed;
    }
    return static_cast<float>(changed) / static_cast<float>(Width * Height);
}

int pixel_luma(rgb_matrix::FrameCanvas* canvas, int x, int y)
{
    std::uint8_t r = 0, g = 0, b = 0;
    canvas->GetPixel(x, y, &r, &g, &b);
    return (static_cast<int>(r) + static_cast<int>(g) + static_cast<int>(b)) / 3;
}

AudioProtocol::Frame waveform_frame(std::uint32_t sequence, float phase)
{
    AudioProtocol::Frame frame;
    frame.sequence = sequence;
    frame.set(AudioProtocol::Feature::LoudnessFast, 0.65f);
    frame.set(AudioProtocol::Feature::BeatConfidence, 0.0f);
    frame.spectrum.assign(64, 0.2f);
    frame.waveform.resize(64);
    for (std::size_t i = 0; i < frame.waveform.size(); ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(frame.waveform.size());
        frame.waveform[i] = std::sin((x * 4.0f + phase) * 2.0f * Pi) * 0.72f + std::sin((x * 9.0f + phase * 1.7f) * 2.0f * Pi) * 0.18f;
    }
    return frame;
}
}  // namespace

int main()
{
    rgb_matrix::RGBMatrix::Options led;
    led.rows = Height;
    led.cols = Width;
    led.chain_length = 1;
    led.parallel = 1;
    rgb_matrix::EmulatorOptions emulator;
    emulator.headless = true;
    emulator.refresh_rate_hz = 60;
    std::unique_ptr<rgb_matrix::EmulatorMatrix> matrix(rgb_matrix::EmulatorMatrix::Create(led, emulator));
    if (!matrix) {
        std::cerr << "failed to create emulator matrix\n";
        return 2;
    }
    auto* canvas = matrix->CreateFrameCanvas();

    Scenes::AudioSpectrumScene scene;
    scene.register_properties();
    scene.load_properties({{"display_mode", "WAVEFORM"},
                           {"waveform_style", "TRACE"},
                           {"waveform_gain", 0.8f},
                           {"stereo_motion", false},
                           {"beat_pulse", false},
                           {"rainbow_colors", false},
                           {"base_color", 0xFFFFFF},
                           {"accent_color", 0xFFFFFF}});
    scene.initialize(Width, Height);

    std::vector<std::uint8_t> previous;
    float accumulated_change = 0.0f;
    int comparisons = 0;
    for (std::uint32_t frame_index = 0; frame_index < 18; ++frame_index) {
        // Deliberately jump the capture phase as real independent audio blocks do.
        AudioState::update(waveform_frame(frame_index + 1, (frame_index % 2 == 0) ? 0.03f : 0.41f));
        scene.render_frame(canvas, 1.0 / 60.0, true);
        auto pixels = capture(canvas);
        if (!previous.empty() && frame_index >= 4) {
            accumulated_change += changed_pixel_fraction(previous, pixels);
            ++comparisons;
        }
        previous = std::move(pixels);
    }

    const float average_change = comparisons > 0 ? accumulated_change / comparisons : 1.0f;
    std::cout << "waveform changed-pixel fraction=" << average_change << '\n';
    bool failed = false;
    if (average_change > 0.040f) {
        std::cerr << "waveform redraws too abruptly between independent audio blocks\n";
        failed = true;
    }

    // The mirrored rear layer must stay readable behind the bars, on plain black
    // and in front of the painted lake, even when both colors are white.
    for (const bool painted : {false, true}) {
        Scenes::AudioSpectrumScene layeredScene;
        layeredScene.register_properties();
        layeredScene.load_properties({{"display_mode", "NORMAL"},
                                      {"painted_backdrop", painted},
                                      {"bar_width", 2},
                                      {"gap_width", 1},
                                      {"mirror_display", true},
                                      {"rainbow_colors", false},
                                      {"base_color", 0xFFFFFF},
                                      {"accent_color", 0xFFFFFF},
                                      {"percussion_color", false},
                                      {"falling_dots", false},
                                      {"beat_pulse", false},
                                      {"smoothing", 0.0f},
                                      {"sensitivity", 1.0f}});
        layeredScene.initialize(Width, Height);

        AudioProtocol::Frame spectrumFrame;
        spectrumFrame.sequence = painted ? 101 : 100;
        spectrumFrame.spectrum.assign(42, 0.0f);
        spectrumFrame.spectrum[2] = 0.25f;
        spectrumFrame.spectrum[40] = 0.75f;
        AudioState::update(spectrumFrame);
        layeredScene.render_frame(canvas, 1.0 / 60.0, true);

        // At x=6, display bar 2 (25% tall) overlaps the mirrored display bar 40
        // (75% tall). Its top row should read clearly brighter than the rear-only
        // row above it. Painted bars stand on the shore, not on the bottom edge.
        const int top = painted ? 77 : 96;
        const int foregroundLuma = pixel_luma(canvas, 6, top);
        const int rearLuma = pixel_luma(canvas, 6, top - 1);
        std::cout << (painted ? "painted" : "plain") << " white mirror foreground/rear luma=" << foregroundLuma << '/' << rearLuma << '\n';
        if (foregroundLuma < 180 || rearLuma <= 0 || foregroundLuma < static_cast<int>(rearLuma * 1.6f)) {
            std::cerr << "white mirrored spectrum layers are not visually separated\n";
            for (int y = top - 4; y < top + 4; ++y) std::cerr << "  row " << y << ": " << pixel_luma(canvas, 6, y) << '\n';
            failed = true;
        }
    }

    return failed ? 1 : 0;
}
