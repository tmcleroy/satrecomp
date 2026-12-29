// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of recomp-common: https://github.com/tmcleroy/recomp-common
//
// The text a port draws over the game (names, chat, the connection, a match's code), in four sizes. Every dot is a whole
// pixel of the game's own picture, so it reads on a 15 kHz monitor as on a modern one; nothing is smaller than 5x7
// letters. Each letter has a dark outline. Needs text.h alone.
#pragma once

#include "text.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace recomp::overlay {

enum class Size {
    Small,      // 5x7
    Medium,     // 5x7 in bold
    Large,      // Medium, twice as tall
    ExtraLarge, // Small, twice as large
};
constexpr int kSizes = 4;

// Where the text goes instead of the game's picture, while there is such a place: letters of the screen's size
// (overlay_letters.h), which have widths of their own. In the picture's pixels, as all here is.
struct Layer {
    virtual ~Layer() = default;
    virtual void Begin(int columns, int lines) = 0; // (a picture of that size, to be written over from the start)
    virtual int Width(const std::string &text, Size size) = 0;
    virtual void Line(float x, float y, Size size, text::Color colour, const std::string &text) = 0;
    virtual int LineHeight(Size size) const { return size == Size::ExtraLarge ? 15 : size == Size::Large ? 12 : 8; }
};
inline Layer *g_layer = nullptr;

// A letter's cell across, and a line's box (its letters and a pixel or two over and under them), in pixels
constexpr int CharWidth(Size size) {
    return size == Size::Small ? 6 : size == Size::ExtraLarge ? 12 : 7;
}
inline int LineHeight(Size size) {
    if (g_layer) {
        return g_layer->LineHeight(size);
    }
    return size == Size::Small || size == Size::Medium ? 10 : 17;
}
constexpr int HangulWidth(Size size) {
    return size == Size::ExtraLarge ? 16 : 8;
}

inline int Width(const std::string &text, Size size) {
    if (g_layer) {
        return g_layer->Width(text, size);
    }
    int width = 0;
    for (size_t at = 0, bytes = 0; at < text.size(); at += bytes) {
        width += text::Hangul(text::Decode(text.data() + at, text.size() - at, bytes)) ? HangulWidth(size) : CharWidth(size);
    }
    return std::max(0, width - 1); // (the last letter's gap left out)
}

// A reading's number, for words around it that are to stay where they are as it changes: at least `places` characters, filled up
// from the left, each as wide as the next (on the layer the digits have widths of their own: there kEvenDigit's stand for
// them, all as wide as the widest, and kEvenDigit + 10 for a blank one)
constexpr uint32_t kEvenDigit = 0xE000;
inline std::string Number(const std::string &number, size_t places) {
    const std::string filled = std::string(number.size() < places ? places - number.size() : 0, ' ') + number;
    if (!g_layer) {
        return filled;
    }
    std::string text;
    for (const char c : filled) {
        if (c == ' ' || (c >= '0' && c <= '9')) {
            text += "\xEE\x80"; // (U+E000 to U+E00A)
            text += static_cast<char>(0x80 + (c == ' ' ? 10 : c - '0'));
        } else {
            text += c;
        }
    }
    return text;
}

// The size, or the largest under it that `text` fits `room` pixels in (Small where none does)
inline Size Fitting(const std::string &text, Size size, int room) {
    while (size != Size::Small && Width(text, size) > room) {
        size = static_cast<Size>(static_cast<int>(size) - 1);
    }
    return size;
}

// The text in lines of at most `room` pixels, broken at spaces (a word longer than a line, inside it)
inline std::vector<std::string> Lines(const std::string &text, Size size, int room) {
    std::vector<std::string> lines;
    std::string rest = text;
    while (Width(rest, size) > room) {
        size_t cut = 0, space = 0;
        for (size_t at = 0, bytes = 0; at < rest.size(); at += bytes) {
            text::Decode(rest.data() + at, rest.size() - at, bytes);
            if (cut && Width(rest.substr(0, at + bytes), size) > room) {
                break;
            }
            cut = at + bytes;
            if (rest[at] == ' ') {
                space = at;
            }
        }
        if (cut >= rest.size()) {
            break;
        }
        if (space > 0 && rest[cut] != ' ') {
            cut = space;
        }
        std::string line = rest.substr(0, cut);
        line.resize(line.find_last_not_of(' ') + 1);
        lines.push_back(std::move(line));
        const size_t next = rest.find_first_not_of(' ', cut);
        rest = next == std::string::npos ? "" : rest.substr(next);
    }
    if (!rest.empty() || lines.empty()) {
        lines.push_back(rest);
    }
    return lines;
}

// Medium's letters whose strokes would run together doubled, drawn for it: rows of six dots, bit 5 on the left
struct Bold {
    char letter;
    unsigned char rows[8];
};
inline constexpr Bold kBold[] = {
    {'M', {0x21, 0x33, 0x3F, 0x3F, 0x2D, 0x21, 0x21}}, {'N', {0x33, 0x3B, 0x3F, 0x37, 0x33, 0x33, 0x33}},
    {'W', {0x21, 0x21, 0x2D, 0x3F, 0x3F, 0x33, 0x21}}, {'G', {0x1E, 0x33, 0x30, 0x37, 0x33, 0x33, 0x1E}},
    {'Q', {0x1E, 0x33, 0x33, 0x33, 0x37, 0x32, 0x1D}}, {'m', {0x00, 0x00, 0x36, 0x3F, 0x3F, 0x33, 0x33}},
    {'w', {0x00, 0x00, 0x33, 0x33, 0x3F, 0x3F, 0x12}}, {'0', {0x1E, 0x33, 0x37, 0x3F, 0x3B, 0x33, 0x1E}},
    {'#', {0x12, 0x3F, 0x12, 0x12, 0x3F, 0x12, 0x00}}, {'@', {0x1E, 0x33, 0x37, 0x35, 0x37, 0x30, 0x1E}},
    {'&', {0x1C, 0x36, 0x1C, 0x1D, 0x36, 0x36, 0x1D}}, {'"', {0x33, 0x33, 0x12, 0x00, 0x00, 0x00, 0x00}},
};

// One line, its box's top at y (the letters a pixel under it), each letter outlined. `dot`: how many of the canvas's pixels
// across one of the letters' is, on a canvas that many times the game's own picture (Width and LineHeight are for 1)
inline void Draw(const text::Canvas &canvas, float x, float y, Size size, text::Color colour, const std::string &text, int dot = 1) {
    if (g_layer) {
        g_layer->Line(x / static_cast<float>(dot), y / static_cast<float>(dot), size, colour, text);
        return;
    }
    constexpr int kAcross = 18, kDown = 24; // (a letter's dots, with room for its outline)
    const int tall = size == Size::Large || size == Size::ExtraLarge ? 2 : 1, wide = size == Size::ExtraLarge ? 2 : 1;
    for (size_t at = 0, bytes = 0; at < text.size(); at += bytes) {
        const uint32_t code = text::Decode(text.data() + at, text.size() - at, bytes);
        bool dots[kDown][kAcross] = {};
        // (a dot of the font, its rows from the accents' two over the letter)
        const auto set = [&](int col, int row) {
            for (int dy = 0; dy < tall; dy++) {
                for (int dx = 0; dx < wide; dx++) {
                    dots[1 + row * tall + dy][1 + col * wide + dx] = true;
                }
            }
        };
        const bool hangul = text::Hangul(code);
        if (hangul) {
            uint32_t syllable[8 * 8] = {};
            text::Canvas{syllable, 8, 8}.Syllable(0, 0, 1, code, {255, 255, 255, 255});
            for (int i = 0; i < 64; i++) {
                if (syllable[i]) {
                    set(i % 8, i / 8 + 2);
                }
            }
        } else {
            // (not those with a tilde, which fills in: Ã Ñ Õ and the small ones)
            const bool tilde = code == 0xC3 || code == 0xD1 || code == 0xD5 || code == 0xE3 || code == 0xF1 || code == 0xF5;
            const bool bold = (size == Size::Medium || size == Size::Large) && !tilde;
            const Bold *own = nullptr;
            for (const Bold &letter : kBold) {
                if (bold && code == static_cast<uint32_t>(letter.letter)) {
                    own = &letter;
                }
            }
            const text::Glyph glyph = text::GlyphOf(code);
            for (int row = 0; row < 10; row++) {
                for (int col = 0; col < 6; col++) {
                    if (own) {
                        if (row >= 2 && own->rows[row - 2] >> (5 - col) & 1) {
                            set(col, row);
                        }
                    } else if (col < 5 && (static_cast<unsigned>(glyph.columns[col]) << 2 | glyph.over[col]) >> row & 1) {
                        set(col, row);
                        if (bold) {
                            set(col + 1, row);
                        }
                    }
                }
            }
        }
        const auto on = [&](int col, int row) { return col >= 0 && row >= 0 && col < kAcross && row < kDown && dots[row][col]; };
        const float d = static_cast<float>(dot), left = x - d, top = y - d * static_cast<float>(2 * tall);
        for (int row = 0; row < kDown; row++) {
            for (int col = 0; col < kAcross; col++) {
                if (dots[row][col]) {
                    canvas.Fill(left + d * static_cast<float>(col), top + d * static_cast<float>(row), d, d, colour);
                } else if (on(col - 1, row) || on(col + 1, row) || on(col, row - 1) || on(col, row + 1) || on(col - 1, row - 1)) {
                    canvas.Fill(left + d * static_cast<float>(col), top + d * static_cast<float>(row), d, d, {0, 0, 0, colour.a});
                }
            }
        }
        x += d * static_cast<float>(hangul ? HangulWidth(size) : CharWidth(size));
    }
}

// The menu's letters (text.h's, `dot` pixels a dot; `small`, the smaller ones), for the lines laid out for those: on the layer
// when there is one, in its usual size and in the middle of where they would be. `unit`: how many of the canvas's pixels one
// of the game's picture is
inline float WordsWidth(const char *words, float dot, float unit = 1, bool small = false) {
    if (g_layer) {
        return static_cast<float>(g_layer->Width(words, Size::Medium)) * unit;
    }
    return small ? text::SmallTextWidth(words, dot) : text::TextWidth(words, dot);
}
inline void Words(const text::Canvas &canvas, float x, float y, float dot, text::Color colour, const char *words, float unit = 1, bool small = false) {
    if (g_layer) {
        g_layer->Line(x / unit, y / unit + ((small ? 5.0f : 7.0f) * dot / unit - static_cast<float>(LineHeight(Size::Medium))) / 2, Size::Medium, colour, words);
    } else if (small) {
        canvas.SmallText(x, y, dot, colour, words);
    } else {
        canvas.Text(x, y, dot, 0, colour, words);
    }
}

} // namespace recomp::overlay
