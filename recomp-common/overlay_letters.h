// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of recomp-common: https://github.com/tmcleroy/recomp-common
//
// The text over the game (overlay_text.h) in letters of the screen's own size, on a layer over the picture: Retro, square
// dots each a whole number of pixels (Jersey 10), or Smooth (Inter, the launcher's). While one of these is
// overlay::g_layer, what is written with overlay_text.h is measured in its widths and kept here, not drawn on the game's
// picture; Paint then puts it on the layer. Not for an arcade monitor or a small window (Fit). After cps2recomp's.
// A port that uses it builds overlay_letters.cpp in a target recomp_own_pictures (own_pictures.cmake) was called for, which
// gives it stb_truetype.h, and ships Inter-OFL.txt and Jersey10-OFL.txt.
#pragma once

#include "overlay_text.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace recomp::overlay {

class ScreenLetters : public Layer {
public:
    struct Written {
        float x, y;
        Size size;
        text::Color colour;
        std::string text;
    };
    // What is written on it, taken out for a while (Take) and given back
    struct Kept {
        std::vector<Written> lines;
        float across, down, times;
    };
    Kept Take() { return {m_lines, m_across, m_down, m_times}; }
    void Give(const Kept &kept) {
        m_lines = kept.lines;
        m_across = kept.across;
        m_down = kept.down;
        m_times = kept.times;
    }

    ScreenLetters();
    ~ScreenLetters() override;

    // The letters from now on: the smooth ones, or the retro ones, each of whose dots is a whole number of pixels
    void Retro(bool on);

    // The picture is to be `width` x `height` pixels of the layer: false where that is too small for these letters
    // (`lines`: how many of the game's own it shows)
    bool Fit(float width, float height, int lines);

    void Begin(int columns, int lines) override;
    int Width(const std::string &text, Size size) override;
    int LineHeight(Size size) const override;
    void Line(float x, float y, Size size, text::Color colour, const std::string &text) override;

    // What it holds, for telling whether the layer has to be painted again
    std::string Key() const;
    bool Any() const { return !m_lines.empty(); }
    // How many lines are kept, and only the first `count` kept on (what is drawn twice is written once)
    size_t Count() const { return m_lines.size(); }
    void Keep(size_t count) { if (count < m_lines.size()) { m_lines.erase(m_lines.begin() + static_cast<std::ptrdiff_t>(count), m_lines.end()); } }
    // Onto a layer, red in the low byte, alpha in the high as how much shows (straight), the picture's corner at `left`, `top`
    // (`ink`: how solid the letters are, of 255)
    void Paint(uint32_t *pixels, int width, int height, float left = 0, float top = 0, uint8_t ink = 255);

private:
    struct Letter {
        int left = 0, top = 0, width = 0, height = 0; // from the pen's place on the baseline
        std::vector<uint8_t> ink, edge;               // how much of each pixel the letter, and its dark outline, cover
    };
    struct Font;
    float Em(Size size) const;
    float Advance(uint32_t code, float em) const;
    const Letter &LetterOf(uint32_t code, float em);

    std::unique_ptr<Font> m_smooth, m_retro;
    Font *m_font; // (the one of them in use)
    std::map<std::pair<uint32_t, int>, Letter> m_letters; // (by letter and size, in quarters of a pixel)
    std::vector<Written> m_lines;
    float m_width = 0, m_height = 0, m_across = 1, m_down = 1; // (the picture on the layer; a pixel of the game's)
    float m_times = 1; // (a picture of more lines than 240, an upright one: the letters as much larger, as tall on the screen)
};

} // namespace recomp::overlay
