#pragma once
// Text for painted pictures: large hand-drawn numerals that read across a room
// and BDF text with a dark contour, both drawn into a Painting::Canvas so they
// sit in the scene's light instead of on a black box.
#include <graphics.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Draw.h"

namespace Painting {

struct LetterStyle {
    Rgb top{1.0f, 1.0f, 1.0f};
    Rgb bottom{1.0f, 1.0f, 1.0f};
    Rgb contour{0.02f, 0.03f, 0.08f};
    float contour_alpha = 0.65f;
    float alpha = 1.0f;
};

/// Numerals 9x14 pixels with a 3 pixel stroke, enlarged 1 to 4 times with
/// rounded (not blocky) edges. Digits share one width, so a running counter
/// does not jump. Knows 0-9, '-', ':' and '*' (the degree sign).
class Numerals {
public:
    struct Glyph {
        int w = 0, h = 0;
        std::vector<uint8_t> on;
        [[nodiscard]] bool at(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h && on[static_cast<size_t>(y * w + x)] != 0; }
    };

    static constexpr int kHeight = 14;

    [[nodiscard]] int width(std::string_view text, int size)
    {
        int w = 0;
        for (const char c : text) w += glyph(c, size).w + gap(size);
        return text.empty() ? 0 : w - gap(size);
    }

    /// Draws with the top left corner at (x, y); returns the x after the text.
    int draw(Canvas& cv, int x, int y, std::string_view text, int size, const LetterStyle& style)
    {
        for (const char c : text) {
            const Glyph& g = glyph(c, size);
            if (style.contour_alpha > 0.0f)
                for (int j = -1; j <= g.h; ++j)
                    for (int i = -1; i <= g.w; ++i)
                        if (!g.at(i, j) && nearness(g, i, j))
                            cv.blend(x + i, y + j, style.contour, style.contour_alpha * style.alpha);
            for (int j = 0; j < g.h; ++j) {
                const Rgb row = mix(style.top, style.bottom, static_cast<float>(j) / std::max(1, kHeight * size - 1));
                for (int i = 0; i < g.w; ++i) {
                    if (!g.at(i, j))
                        continue;
                    // Lit from above: a bright upper edge and a shaded lower one.
                    const Rgb c2 = !g.at(i, j - 1) ? mix(row, {1.0f, 1.0f, 1.0f}, 0.45f) : !g.at(i, j + 1) ? scale(row, 0.70f) : row;
                    cv.blend(x + i, y + j, c2, style.alpha);
                }
            }
            x += g.w + gap(size);
        }
        return x;
    }

    const Glyph& glyph(char c, int size)
    {
        auto [it, fresh] = cache_.try_emplace({c, size});
        if (fresh) {
            Glyph g = source(c);
            if (size == 2 || size == 4)
                g = twice(g);
            if (size == 4)
                g = twice(g);
            if (size == 3)
                g = thrice(g);
            it->second = std::move(g);
        }
        return it->second;
    }

private:
    std::map<std::pair<char, int>, Glyph> cache_;

    static int gap(int size) { return size + 1; }
    static bool nearness(const Glyph& g, int x, int y)
    {
        for (int j = -1; j <= 1; ++j)
            for (int i = -1; i <= 1; ++i)
                if (g.at(x + i, y + j))
                    return true;
        return false;
    }

    static Glyph source(char c)
    {
        using Rows = std::array<const char*, kHeight>;
        static constexpr const char *R = "..#####..", *F = ".#######.", *O = "###...###", *E = "......###", *W = "#########",
                                    *L = "###......";
        static constexpr Rows zero{R, F, O, O, O, O, O, O, O, O, O, O, F, R};
        static constexpr Rows one{"...###...", "..####...", ".#####...", ".#####...", "...###...", "...###...", "...###...",
                                  "...###...", "...###...", "...###...", "...###...", "...###...", F,           F};
        static constexpr Rows two{R, F, O, E, E, ".....###.", "....###..", "...###...", "..###....", ".###.....", L, L, W, W};
        static constexpr Rows three{R, F, O, E, E, "...#####.", "...#####.", E, E, E, E, O, F, R};
        static constexpr Rows four{E, ".....####", "....#####", "...######", "..###.###", ".###..###", O, O, W, W, E, E, E, E};
        static constexpr Rows five{W, W, L, L, L, "#######..", "########.", E, E, E, E, O, F, R};
        static constexpr Rows six{R, F, O, L, L, "#######..", "########.", O, O, O, O, O, F, R};
        static constexpr Rows seven{W,           W,           E,           E,           ".....###.", ".....###.", "....###..",
                                    "....###..", "...###...", "...###...", "...###...", "...###...", "...###...", "...###..."};
        static constexpr Rows eight{R, F, O, O, O, F, F, O, O, O, O, O, F, R};
        static constexpr Rows nine{R, F, O, O, O, O, O, ".########", "..#######", E, E, O, F, R};
        static constexpr const char *d = "...", *D = "###", *m = "......", *M = "######", *n = ".....";
        static constexpr Rows colon{d, d, d, D, D, D, d, d, D, D, D, d, d, d};
        static constexpr Rows minus{m, m, m, m, m, m, M, M, M, m, m, m, m, m};
        static constexpr Rows degree{".###.", "##.##", "##.##", "##.##", ".###.", n, n, n, n, n, n, n, n, n};
        static constexpr std::array<const Rows*, 10> digits{&zero, &one, &two, &three, &four, &five, &six, &seven, &eight, &nine};
        const Rows* rows = c >= '0' && c <= '9' ? digits[static_cast<size_t>(c - '0')] : c == ':' ? &colon : c == '*' ? &degree : &minus;
        Glyph g;
        g.w = static_cast<int>(std::string_view((*rows)[0]).size());
        g.h = kHeight;
        for (const char* row : *rows)
            for (int i = 0; i < g.w; ++i) g.on.push_back(row[i] == '#');
        return g;
    }
    // Scale2x and Scale3x round the stairs of a diagonal and keep corners.
    static Glyph twice(const Glyph& s)
    {
        Glyph g{s.w * 2, s.h * 2, std::vector<uint8_t>(static_cast<size_t>(s.w * s.h * 4))};
        for (int y = 0; y < s.h; ++y)
            for (int x = 0; x < s.w; ++x) {
                const bool p = s.at(x, y), a = s.at(x, y - 1), b = s.at(x + 1, y), c = s.at(x - 1, y), d = s.at(x, y + 1);
                auto put = [&](int i, int j, bool v) { g.on[static_cast<size_t>((y * 2 + j) * g.w + x * 2 + i)] = v; };
                put(0, 0, c == a && c != d && a != b ? a : p);
                put(1, 0, a == b && a != c && b != d ? b : p);
                put(0, 1, d == c && d != b && c != a ? c : p);
                put(1, 1, b == d && b != a && d != c ? d : p);
            }
        return g;
    }
    static Glyph thrice(const Glyph& s)
    {
        Glyph g{s.w * 3, s.h * 3, std::vector<uint8_t>(static_cast<size_t>(s.w * s.h * 9))};
        for (int y = 0; y < s.h; ++y)
            for (int x = 0; x < s.w; ++x) {
                const bool a = s.at(x - 1, y - 1), b = s.at(x, y - 1), c = s.at(x + 1, y - 1), d = s.at(x - 1, y), e = s.at(x, y),
                           f = s.at(x + 1, y), k = s.at(x - 1, y + 1), h = s.at(x, y + 1), l = s.at(x + 1, y + 1);
                const bool db = d == b && b != f && d != h, bf = b == f && b != d && f != h, dh = d == h && d != b && h != f,
                           hf = h == f && d != h && b != f;
                const std::array<bool, 9> v{
                    db ? d : e, (db && e != c) || (bf && e != a) ? b : e, bf ? f : e, (db && e != k) || (dh && e != a) ? d : e,
                    e,          (bf && e != l) || (hf && e != c) ? f : e, dh ? d : e, (dh && e != l) || (hf && e != k) ? h : e,
                    hf ? f : e};
                for (int i = 0; i < 9; ++i) g.on[static_cast<size_t>((y * 3 + i / 3) * g.w + x * 3 + i % 3)] = v[static_cast<size_t>(i)];
            }
        return g;
    }
};

/// BDF text (UTF-8) with a dark contour. Reuse one object per scene: it keeps
/// its scratch memory between frames.
class Lettering final : public rgb_matrix::Canvas {
public:
    [[nodiscard]] static int width_of(const rgb_matrix::Font& font, std::string_view text)
    {
        int w = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            // Only the degree sign is used beyond ASCII; continuation bytes have no width.
            const auto c = static_cast<unsigned char>(text[i]);
            if ((c & 0xC0U) != 0x80U)
                w += font.CharacterWidth(c < 0x80U ? c : 0xB0U);
        }
        return w;
    }
    /// `bold` doubles the stroke to the right, for the thin 7x13 font; `spacing`
    /// adds pixels between letters.
    void draw(Painting::Canvas& cv, const rgb_matrix::Font& font, int x, int baseline, const std::string& text, const LetterStyle& style,
              bool bold = false, int spacing = 0)
    {
        width_ = cv.w;
        height_ = cv.h;
        points_.clear();
        rgb_matrix::DrawText(this, font, x, baseline, rgb_matrix::Color(255, 255, 255), nullptr, text.c_str(), spacing);
        if (bold) {
            const size_t count = points_.size();
            for (size_t i = 0; i < count; ++i)
                if (points_[i].first + 1 < cv.w)
                    points_.emplace_back(points_[i].first + 1, points_[i].second);
        }
        if (style.contour_alpha > 0.0f) {
            covered_.assign(static_cast<size_t>(cv.w * cv.h), 0);
            for (const auto& [px, py] : points_) covered_[static_cast<size_t>(py * cv.w + px)] = 1;
            for (const auto& [px, py] : points_)
                for (int j = -1; j <= 1; ++j)
                    for (int i = -1; i <= 1; ++i) {
                        const int nx = px + i, ny = py + j;
                        if (nx < 0 || ny < 0 || nx >= cv.w || ny >= cv.h)
                            continue;
                        auto& seen = covered_[static_cast<size_t>(ny * cv.w + nx)];
                        if (seen != 0)
                            continue;
                        seen = 1;
                        cv.blend(nx, ny, style.contour, style.contour_alpha * style.alpha);
                    }
        }
        const float top = static_cast<float>(baseline - font.baseline()), tall = static_cast<float>(std::max(1, font.baseline()));
        for (const auto& [px, py] : points_)
            cv.blend(px, py, mix(style.top, style.bottom, (static_cast<float>(py) - top) / tall), style.alpha);
    }

    // rgb_matrix::Canvas: collects the lit pixels of the font.
    int width() const override { return width_; }
    int height() const override { return height_; }
    void SetPixel(int x, int y, uint8_t, uint8_t, uint8_t) override
    {
        if (x >= 0 && y >= 0 && x < width_ && y < height_)
            points_.emplace_back(x, y);
    }
    void Clear() override {}
    void Fill(uint8_t, uint8_t, uint8_t) override {}

private:
    int width_ = 0, height_ = 0;
    std::vector<std::pair<int, int>> points_;
    std::vector<uint8_t> covered_;
};

}  // namespace Painting
