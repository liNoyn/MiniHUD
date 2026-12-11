// SPDX-License-Identifier: LGPL-3.0-only
#include "render/PixelFont.h"

#include <array>
#include <cstdint>

namespace minihud::render::font {

namespace {

using Glyph = std::array<std::uint8_t, 5>; // rows, bit 2 = leftmost column

Glyph const* glyphFor(char c) {
    static constexpr std::array<Glyph, 10> kDigits{{
        {0b111, 0b101, 0b101, 0b101, 0b111}, // 0
        {0b010, 0b110, 0b010, 0b010, 0b111}, // 1
        {0b111, 0b001, 0b111, 0b100, 0b111}, // 2
        {0b111, 0b001, 0b111, 0b001, 0b111}, // 3
        {0b101, 0b101, 0b111, 0b001, 0b001}, // 4
        {0b111, 0b100, 0b111, 0b001, 0b111}, // 5
        {0b111, 0b100, 0b111, 0b101, 0b111}, // 6
        {0b111, 0b001, 0b010, 0b010, 0b010}, // 7
        {0b111, 0b101, 0b111, 0b101, 0b111}, // 8
        {0b111, 0b101, 0b111, 0b001, 0b111}, // 9
    }};
    static constexpr Glyph kMinus{0b000, 0b000, 0b111, 0b000, 0b000};
    static constexpr Glyph kComma{0b000, 0b000, 0b000, 0b010, 0b100};
    static constexpr Glyph kDot{0b000, 0b000, 0b000, 0b000, 0b010};
    static constexpr Glyph kSpace{0, 0, 0, 0, 0};
    static constexpr Glyph kO{0b000, 0b111, 0b101, 0b101, 0b111};
    static constexpr Glyph kF{0b011, 0b010, 0b111, 0b010, 0b010};
    static constexpr Glyph kColon{0b000, 0b010, 0b000, 0b010, 0b000};
    static constexpr std::array<Glyph, 26> kLetters{{
        {0b010, 0b101, 0b111, 0b101, 0b101}, // A
        {0b110, 0b101, 0b110, 0b101, 0b110}, // B
        {0b011, 0b100, 0b100, 0b100, 0b011}, // C
        {0b110, 0b101, 0b101, 0b101, 0b110}, // D
        {0b111, 0b100, 0b110, 0b100, 0b111}, // E
        {0b111, 0b100, 0b110, 0b100, 0b100}, // F
        {0b011, 0b100, 0b101, 0b101, 0b011}, // G
        {0b101, 0b101, 0b111, 0b101, 0b101}, // H
        {0b111, 0b010, 0b010, 0b010, 0b111}, // I
        {0b001, 0b001, 0b001, 0b101, 0b010}, // J
        {0b101, 0b101, 0b110, 0b101, 0b101}, // K
        {0b100, 0b100, 0b100, 0b100, 0b111}, // L
        {0b101, 0b111, 0b111, 0b101, 0b101}, // M
        {0b101, 0b111, 0b111, 0b111, 0b101}, // N
        {0b010, 0b101, 0b101, 0b101, 0b010}, // O
        {0b110, 0b101, 0b110, 0b100, 0b100}, // P
        {0b010, 0b101, 0b101, 0b111, 0b011}, // Q
        {0b110, 0b101, 0b110, 0b101, 0b101}, // R
        {0b011, 0b100, 0b010, 0b001, 0b110}, // S
        {0b111, 0b010, 0b010, 0b010, 0b010}, // T
        {0b101, 0b101, 0b101, 0b101, 0b111}, // U
        {0b101, 0b101, 0b101, 0b101, 0b010}, // V
        {0b101, 0b101, 0b111, 0b111, 0b101}, // W
        {0b101, 0b101, 0b010, 0b101, 0b101}, // X
        {0b101, 0b101, 0b010, 0b010, 0b010}, // Y
        {0b111, 0b001, 0b010, 0b100, 0b111}, // Z
    }};
    static constexpr Glyph kParenL{0b001, 0b010, 0b010, 0b010, 0b001};
    static constexpr Glyph kParenR{0b100, 0b010, 0b010, 0b010, 0b100};
    static constexpr Glyph kSlash{0b001, 0b001, 0b010, 0b100, 0b100};
    static constexpr Glyph kPlus{0b000, 0b010, 0b111, 0b010, 0b000};
    static constexpr Glyph kApostrophe{0b010, 0b010, 0b000, 0b000, 0b000};
    if (c >= '0' && c <= '9') return &kDigits[static_cast<std::size_t>(c - '0')];
    if (c >= 'A' && c <= 'Z') return &kLetters[static_cast<std::size_t>(c - 'A')];
    // lower case: upper case glyphs, except the small 'o' and 'f' of "n of m"
    if (c >= 'a' && c <= 'z' && c != 'o' && c != 'f') return &kLetters[static_cast<std::size_t>(c - 'a')];
    switch (c) {
    case '(': return &kParenL;
    case ')': return &kParenR;
    case '/': return &kSlash;
    case '+': return &kPlus;
    case '\'': return &kApostrophe;
    case '-': return &kMinus;
    case ',': return &kComma;
    case '.': return &kDot;
    case 'o': return &kO;
    case 'f': return &kF;
    case ':': return &kColon;
    default: return &kSpace;
    }
}

} // namespace

int textWidth(std::string_view text) {
    if (text.empty()) return 0;
    return static_cast<int>(text.size()) * kGlyphAdvance - 1;
}

void drawText(
    std::string_view text,
    DVec3 const&     origin,
    DVec3 const&     right,
    DVec3 const&     down,
    double           pixel,
    Color4f const&   color,
    VertexBuilder&   quads
) {
    DVec3 const r = right * pixel;
    DVec3 const d = down * pixel;
    for (std::size_t ci = 0; ci < text.size(); ++ci) {
        Glyph const& glyph = *glyphFor(text[ci]);
        DVec3 const  charOrigin = origin + r * static_cast<double>(ci * kGlyphAdvance);
        for (int row = 0; row < kGlyphHeight; ++row) {
            for (int col = 0; col < kGlyphWidth; ++col) {
                if (!(glyph[static_cast<std::size_t>(row)] & (0b100 >> col))) continue;
                DVec3 const p0 = charOrigin + r * static_cast<double>(col) + d * static_cast<double>(row);
                DVec3 const p1 = p0 + d;
                DVec3 const p2 = p1 + r;
                DVec3 const p3 = p0 + r;
                quads.posColor(p0.x, p0.y, p0.z, color);
                quads.posColor(p1.x, p1.y, p1.z, color);
                quads.posColor(p2.x, p2.y, p2.z, color);
                quads.posColor(p3.x, p3.y, p3.z, color);
            }
        }
    }
}

} // namespace minihud::render::font
