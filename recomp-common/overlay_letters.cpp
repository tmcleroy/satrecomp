// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of recomp-common: https://github.com/tmcleroy/recomp-common
//
// The text over the game in the screen's own letters (overlay_letters.h).
#include "overlay_letters.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h" // (own_pictures.cmake downloads it, with stb_image.h)

namespace recomp::overlay {

namespace {
    constexpr unsigned char kFont[] = {
#include "overlay_font.inc"
    };
    constexpr unsigned char kRetroFont[] = {
#include "overlay_font_retro.inc"
    };
    constexpr float kRetroDots = 1400.0f / 75; // (its em, in its dots)
    constexpr float kCapital = 3.7f; // (a capital's height in the usual size, in the game's lines)
} // namespace

struct ScreenLetters::Font {
    stbtt_fontinfo info{};
    bool good = false;
    float capital = 0.7f; // (a capital's height, of the em)
    float dots = 0;       // (the em, in dots each a whole number of pixels; 0 for smooth letters)

    Font(const unsigned char *data, float dots) : dots(dots) {
        good = stbtt_InitFont(&info, data, 0) != 0;
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        if (good && stbtt_GetCodepointBox(&info, 'H', &x0, &y0, &x1, &y1) && y1 > 0) {
            capital = static_cast<float>(y1) * stbtt_ScaleForMappingEmToPixels(&info, 1);
        }
    }
};

ScreenLetters::ScreenLetters()
    : m_smooth(std::make_unique<Font>(kFont, 0.0f)), m_retro(std::make_unique<Font>(kRetroFont, kRetroDots)), m_font(m_smooth.get()) {}
ScreenLetters::~ScreenLetters() = default;

void ScreenLetters::Retro(bool on) {
    Font *font = on ? m_retro.get() : m_smooth.get();
    if (font != m_font) {
        m_font = font;
        m_letters.clear();
    }
}

bool ScreenLetters::Fit(float width, float height, int lines) {
    if (!m_font->good || lines <= 0 || height < 2.0f * static_cast<float>(lines)) {
        return false;
    }
    if (width != m_width || height != m_height) {
        m_letters.clear();
    }
    m_width = width;
    m_height = height;
    return true;
}

void ScreenLetters::Begin(int columns, int lines) {
    m_lines.clear();
    m_across = m_width / static_cast<float>(std::max(1, columns));
    m_down = m_height / static_cast<float>(std::max(1, lines));
    m_times = std::max(1.0f, static_cast<float>(lines) / 240);
}

int ScreenLetters::LineHeight(Size size) const {
    return static_cast<int>(std::lround(static_cast<float>(Layer::LineHeight(size)) * m_times));
}

float ScreenLetters::Em(Size size) const {
    const float usual = kCapital * m_times / m_font->capital * m_down;
    const int step = size == Size::ExtraLarge ? 2 : size == Size::Large ? 1 : 0;
    const float em = usual * (1.0f + 0.5f * static_cast<float>(step));
    if (m_font->dots > 0) {
        // (a whole number of pixels a dot: up from a third over, as a size too small is hard to read, and each size a pixel
        // more than the one under it at least)
        const auto dot = [&](float wanted) { return std::max(1.0f, std::floor(wanted / m_font->dots + 0.7f)); };
        return m_font->dots * std::max(dot(em), dot(usual) + static_cast<float>(step));
    }
    return std::round(em * 4) / 4;
}

float ScreenLetters::Advance(uint32_t code, float em) const {
    if (code >= kEvenDigit && code <= kEvenDigit + 10) {
        float widest = 0;
        for (uint32_t digit = '0'; digit <= '9'; digit++) {
            widest = std::max(widest, Advance(digit, em));
        }
        return std::ceil(widest);
    }
    if (text::Hangul(code)) {
        return em;
    }
    if (!stbtt_FindGlyphIndex(&m_font->info, static_cast<int>(code))) {
        return em * 0.7f;
    }
    int advance = 0, bearing = 0;
    const int glyph = stbtt_FindGlyphIndex(&m_font->info, static_cast<int>(code));
    stbtt_GetGlyphHMetrics(&m_font->info, glyph ? glyph : stbtt_FindGlyphIndex(&m_font->info, '?'), &advance, &bearing);
    return static_cast<float>(advance) * stbtt_ScaleForMappingEmToPixels(&m_font->info, em);
}

int ScreenLetters::Width(const std::string &text, Size size) {
    float width = 0;
    const float em = Em(size);
    for (size_t at = 0, bytes = 0; at < text.size(); at += bytes) {
        width += Advance(text::Decode(text.data() + at, text.size() - at, bytes), em);
    }
    return static_cast<int>(std::ceil(width / m_across));
}

void ScreenLetters::Line(float x, float y, Size size, text::Color colour, const std::string &text) {
    if (!text.empty()) {
        m_lines.push_back({x, y, size, colour, text});
    }
}

std::string ScreenLetters::Key() const {
    std::string key = (m_font->dots > 0 ? "retro " : "") + std::to_string(m_width) + "x" + std::to_string(m_height);
    for (const Written &line : m_lines) {
        const uint32_t colour = line.colour.r | line.colour.g << 8 | line.colour.b << 16 | static_cast<uint32_t>(line.colour.a) << 24;
        key += "\n" + std::to_string(line.x) + "," + std::to_string(line.y) + "," + std::to_string(static_cast<int>(line.size)) + "," +
               std::to_string(colour) + "," + line.text;
    }
    return key;
}

const ScreenLetters::Letter &ScreenLetters::LetterOf(uint32_t code, float em) {
    const auto [at, fresh] = m_letters.try_emplace({code, static_cast<int>(em * 4)});
    Letter &letter = at->second;
    if (!fresh) {
        return letter;
    }
    int width = 0, height = 0, left = 0, top = 0;
    std::vector<uint8_t> ink;
    if (!stbtt_FindGlyphIndex(&m_font->info, static_cast<int>(code))) {
        // (what the font has not, Hangul and an arrow: the menu's, its dots as large as they come)
        uint32_t dots[8 * 8] = {};
        const text::Canvas canvas{dots, 8, 8};
        if (text::Hangul(code)) {
            canvas.Syllable(0, 0, 1, code, {255, 255, 255, 255});
        } else {
            const text::Glyph glyph = text::GlyphOf(code);
            for (int n = 0; n < 40; n++) {
                dots[n / 5 * 8 + n % 5] = glyph.columns[n % 5] >> (n / 5) & 1;
            }
        }
        width = height = std::max(8, static_cast<int>(em));
        top = -static_cast<int>(std::lround(em * 0.83f));
        ink.resize(static_cast<size_t>(width) * height);
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                ink[static_cast<size_t>(y) * width + x] = dots[(y * 8 / height) * 8 + x * 8 / width] ? 255 : 0;
            }
        }
    } else {
        const float scale = stbtt_ScaleForMappingEmToPixels(&m_font->info, em);
        int glyph = stbtt_FindGlyphIndex(&m_font->info, static_cast<int>(code));
        if (!glyph) {
            glyph = stbtt_FindGlyphIndex(&m_font->info, '?');
        }
        int right = 0, bottom = 0;
        stbtt_GetGlyphBitmapBox(&m_font->info, glyph, scale, scale, &left, &top, &right, &bottom);
        width = right - left;
        height = bottom - top;
        if (width <= 0 || height <= 0) {
            return letter; // (a space)
        }
        ink.resize(static_cast<size_t>(width) * height);
        stbtt_MakeGlyphBitmap(&m_font->info, ink.data(), width, height, width, scale, scale, glyph);
    }
    // (the outline: the letter spread by a disc, or the retro ones' by a square, a dot wide)
    const bool square = m_font->dots > 0;
    const float spread = square ? std::max(2.0f, std::round(em / m_font->dots)) : std::max(1.5f, em * 0.125f);
    const int edge = static_cast<int>(std::ceil(spread + 0.5f));
    letter.left = left - edge;
    letter.top = top - edge;
    letter.width = width + 2 * edge;
    letter.height = height + 2 * edge;
    letter.ink.assign(static_cast<size_t>(letter.width) * letter.height, 0);
    letter.edge.assign(letter.ink.size(), 0);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            const uint8_t dot = ink[static_cast<size_t>(y) * width + x];
            if (!dot) {
                continue;
            }
            letter.ink[static_cast<size_t>(y + edge) * letter.width + x + edge] = dot;
            for (int dy = -edge; dy <= edge; dy++) {
                for (int dx = -edge; dx <= edge; dx++) {
                    const float away = square ? static_cast<float>(std::max(std::abs(dx), std::abs(dy))) : std::sqrt(static_cast<float>(dx * dx + dy * dy));
                    const float near = std::clamp(spread + (square ? 1.0f : 0.5f) - away, 0.0f, 1.0f);
                    uint8_t &to = letter.edge[static_cast<size_t>(y + edge + dy) * letter.width + x + edge + dx];
                    to = std::max(to, static_cast<uint8_t>(static_cast<float>(dot) * near));
                }
            }
        }
    }
    return letter;
}

void ScreenLetters::Paint(uint32_t *pixels, int width, int height, float left, float top, uint8_t solid) {
    // (a pixel here has its alpha as how much of it shows, its colour whole: what is over it, and what of it shows through)
    const auto over = [&](int x, int y, uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
        if (!a || x < 0 || y < 0 || x >= width || y >= height) {
            return;
        }
        uint32_t &to = pixels[static_cast<size_t>(y) * width + x];
        const uint32_t under = (to >> 24) * (255 - a) / 255, both = a + under;
        const auto mix = [&](uint32_t colour, int shift) { return ((colour * a + ((to >> shift) & 0xFF) * under) / both) << shift; };
        to = mix(r, 0) | mix(g, 8) | mix(b, 16) | both << 24;
    };
    for (const Written &line : m_lines) {
        const float em = Em(line.size);
        const float base = std::round(top + line.y * m_down + (static_cast<float>(LineHeight(line.size)) * m_down + m_font->capital * em) / 2);
        // (all the outlines, then the letters over them)
        for (const bool ink : {false, true}) {
            float pen = left + line.x * m_across;
            for (size_t at = 0, bytes = 0; at < line.text.size(); at += bytes) {
                const uint32_t said = text::Decode(line.text.data() + at, line.text.size() - at, bytes);
                const float advance = Advance(said, em);
                const bool even = said >= kEvenDigit && said <= kEvenDigit + 10;
                const uint32_t code = !even ? said : said == kEvenDigit + 10 ? ' ' : said - kEvenDigit + '0';
                const float aside = even ? std::floor((advance - Advance(code, em)) / 2) : 0; // (in the middle of its place)
                const Letter &letter = LetterOf(code, em);
                const std::vector<uint8_t> &from = ink ? letter.ink : letter.edge;
                const int x0 = static_cast<int>(std::lround(pen + aside)) + letter.left, y0 = static_cast<int>(base) + letter.top;
                for (int y = 0; y < letter.height; y++) {
                    for (int x = 0; x < letter.width; x++) {
                        const uint32_t a = static_cast<uint32_t>(from[static_cast<size_t>(y) * letter.width + x]) * line.colour.a / 255 * solid / 255;
                        if (ink) {
                            over(x0 + x, y0 + y, line.colour.r, line.colour.g, line.colour.b, a);
                        } else {
                            over(x0 + x, y0 + y, 0, 0, 0, a);
                        }
                    }
                }
                pen += advance;
            }
        }
    }
}

} // namespace recomp::overlay
