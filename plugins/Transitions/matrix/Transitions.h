#pragma once

#include "shared/matrix/plugin/main.h"
#include "shared/matrix/transition_effect.h"

namespace Plugins
{
    class Transitions : public BasicPlugin
    {
    public:
        Transitions() = default;
        ~Transitions() override = default;

        vector<std::unique_ptr<ImageProviderWrapper>>
        create_image_providers() override { return {}; }

        vector<std::unique_ptr<SceneWrapper>>
        create_scenes() override { return {}; }

        std::string get_plugin_name() const override { return "Transitions"; }

        vector<std::unique_ptr<TransitionEffect>>
        create_transitions() override;
    };
}

// ─── Blend ────────────────────────────────────────────────────────────────────
/// Linear pixel crossfade between two canvases.
class BlendTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "blend"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};

// ─── Swipe ────────────────────────────────────────────────────────────────────
/// Horizontal wipe: the incoming scene slides in from the right.
class SwipeTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "swipe"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};

// ─── Morph ────────────────────────────────────────────────────────────────────
/// Luminance-weighted reveal: bright pixels of 'to' appear before dark ones.
class MorphTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "morph"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};

// ─── Radial Reveal ───────────────────────────────────────────────────────────
/// Circular reveal from center with a soft edge.
class RadialRevealTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "radial_reveal"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};

// ─── Checker Reveal ──────────────────────────────────────────────────────────
/// Checkerboard-style staged reveal using 8x8 tiles.
class CheckerRevealTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "checker_reveal"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};

// ─── Ordered Dissolve ────────────────────────────────────────────────────────
/// Deterministic dissolve using an 8x8 Bayer threshold pattern.
class OrderedDissolveTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "ordered_dissolve"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};

// ─── Random Dissolve ─────────────────────────────────────────────────────────
/// Hash-based pseudo-random dissolve with deterministic per-pixel ordering.
class RandomDissolveTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "random_dissolve"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};


// ─── Glitch Cut ──────────────────────────────────────────────────────────────
/// Scanline/block displacement with RGB-tinted hard cuts. Cheap and deterministic.
class GlitchTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "glitch_cut"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};

// ─── CRT Collapse ────────────────────────────────────────────────────────────
/// Collapses the outgoing image into a bright center line, then expands the incoming image.
class CrtCollapseTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "crt_collapse"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};

// ─── Block Dissolve ──────────────────────────────────────────────────────────
/// Coarse hash-based dissolve that reads clearly on low-resolution matrices.
class BlockDissolveTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "block_dissolve"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};

// ─── Soft Wipe ───────────────────────────────────────────────────────────────
/// Diagonal sweep with a wide feathered edge, like a light passing over the panel.
class SoftWipeTransition : public TransitionEffect {
public:
    std::string get_name() const override { return "soft_wipe"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};

// ─── Cloud Dissolve ──────────────────────────────────────────────────────────
/// The incoming scene spreads out of soft, irregular patches, like fog lifting.
class CloudDissolveTransition : public TransitionEffect {
public:
    std::string get_name() const override { return "cloud_dissolve"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;

private:
    void build(int width, int height);
    std::vector<float> threshold_;  // when each pixel turns, evenly spread over 0..1
    int width_ = 0, height_ = 0;
};

// ─── Zoom Blend ──────────────────────────────────────────────────────────────
/// Incoming scene zooms into place while blending from the current scene.
class ZoomBlendTransition : public TransitionEffect
{
public:
    std::string get_name() const override { return "zoom_blend"; }
    void apply(uint8_t* dst, const uint8_t* from, const uint8_t* to, float alpha, int width, int height) override;
};
