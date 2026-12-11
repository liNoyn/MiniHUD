// SPDX-License-Identifier: MIT
// Adapted from ch1-k-mc/BetterF3-Bedrock src/render/Gui2d.cpp
// (Copyright (c) 2020 - 2026 cominixo / TreyRuffy and contributors, MIT;
// see licenses/BetterF3-Bedrock-MIT.txt). Modified for MiniHUD.
#include "gui/Gui2d.h"

#include <unordered_map>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <optional>
#include <string_view>

#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/CaretMeasureData.h"
#include "mc/client/gui/Font.h"
#include "mc/client/gui/FontHandle.h"
#include "mc/client/gui/GuiData.h"
#include "mc/client/gui/ScreenSizeData.h"
#include "mc/client/gui/TextAlignment.h"
#include "mc/client/gui/TextMeasureData.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/input/RectangleArea.h"

#include "gui/UiFont.h"
#include "util/StringUtils.h"

namespace minihud::gui {

namespace {

::mce::Color toColor(std::uint32_t argb) {
    return ::mce::Color(
        static_cast<float>((argb >> 16) & 0xFF) / 255.f,
        static_cast<float>((argb >> 8) & 0xFF) / 255.f,
        static_cast<float>(argb & 0xFF) / 255.f,
        static_cast<float>((argb >> 24) & 0xFF) / 255.f
    );
}

} // namespace

Gui2d::Gui2d(MinecraftUIRenderContext& ctx, ClientInstance& ci) : mCtx(ctx), mClient(ci) {
    auto   gd = ci.getGuiData();
    ::Vec2 ui = gd->mScreenSizeData.get().clientUIScreenSize.get();
    mWidth = mBaseWidth = ui.x;
    mHeight = mBaseHeight = ui.y;
    float const px        = gd->mGuiScale;
    mPixelsPerUnit        = px > 0.f && px < 64.f ? px : 1.f;
}

void Gui2d::setScale(float scale) {
    flush();
    mScale  = scale > 0.f ? scale : 1.f;
    mWidth  = mBaseWidth / mScale;
    mHeight = mBaseHeight / mScale;
}

float Gui2d::snap(float v) const {
    if (mScale == 1.f) return v;
    return std::round(v * mScale * mPixelsPerUnit) / mPixelsPerUnit;
}

Gui2d::~Gui2d() { flush(); }

Font& Gui2d::font() {
    if (!mFont) {
        ::FontHandle handle = mClient.getFontHandle();
        mFont               = handle.mDefaultFont.get();
    }
    return *mFont;
}

void Gui2d::setUiFont(bool on, float lineHeight) {
    flush();
    mUiFont     = on && ui_font::available();
    mLineHeight = lineHeight;
    if (mUiFont) ui_font::setPixelSize(static_cast<int>(std::lround(lineHeight * mScale * mPixelsPerUnit)));
}

namespace {
// Minecraft's formatting colors (§0 .. §f).
std::uint32_t formatColor(char c, std::uint32_t fallback) {
    static constexpr std::uint32_t kColors[16] = {0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xFFAA00, 0xAAAAAA,
                                                  0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF};
    if (c >= '0' && c <= '9') return (fallback & 0xFF000000) | kColors[c - '0'];
    if (c >= 'a' && c <= 'f') return (fallback & 0xFF000000) | kColors[c - 'a' + 10];
    if (c == 'r') return fallback;
    return 0; // a style code: keep the color
}
} // namespace

void Gui2d::flushUiText() {
    if (mUiRuns.empty()) return;
    std::vector<ui_font::Run> runs;
    runs.reserve(mUiRuns.size());
    for (auto& r : mUiRuns) runs.push_back({std::move(r.text), r.x, r.y, r.color});
    mUiRuns.clear();
    if (ui_font::draw(mCtx, runs, 1.f / mPixelsPerUnit)) return;
    // the atlas is not drawable yet: the game font for this frame
    float const k = 1.f / mPixelsPerUnit;
    for (auto const& r : runs) {
        float const        s = mLineHeight * mScale / 9.f;
        ::RectangleArea    area{r.x * k, mBaseWidth * 4.f, r.y * k, r.y * k + 10.f * s};
        ::TextMeasureData  tmd{s, 0.0f, false, false, false, ::ui::TextAlignment::Left};
        ::CaretMeasureData cmd{0, false};
        mCtx.drawText(font(), area, std::string(r.text), toColor(r.color | 0xFF000000), static_cast<float>((r.color >> 24) & 0xFF) / 255.f,
                      ::ui::TextAlignment::Left, tmd, cmd);
        mTextPending = true;
    }
}

void Gui2d::flush() {
    flushUiText();
    if (!mTextPending) return;
    mTextPending = false;
    mCtx.flushText(0.0f, std::nullopt);
}

void Gui2d::fill(float x1, float y1, float x2, float y2, std::uint32_t argb) {
    if (x1 > x2) std::swap(x1, x2);
    if (y1 > y2) std::swap(y1, y2);
    float const a = static_cast<float>((argb >> 24) & 0xFF) / 255.f;
    if (x1 == x2 || y1 == y2 || a <= 0.f) return;
    // Text is batched; draw it first so later rectangles cover it correctly.
    flush();
    ::RectangleArea r{snap(x1), snap(x2), snap(y1), snap(y2)};
    if (r._x0 == r._x1 || r._y0 == r._y1) return;
    mCtx.fillRectangle(r, toColor(argb | 0xFF000000), a);
}

void Gui2d::outline(float x1, float y1, float x2, float y2, std::uint32_t argb) {
    fill(x1, y1, x2, y1 + 1, argb);
    fill(x1, y2 - 1, x2, y2, argb);
    fill(x1, y1 + 1, x1 + 1, y2 - 1, argb);
    fill(x2 - 1, y1 + 1, x2, y2 - 1, argb);
}

void Gui2d::text(std::string const& s, float x, float y, std::uint32_t argb, bool shadow, float scale) {
    if (s.empty()) return;
    if (mUiFont) {
        // split at the formatting codes; positions in whole screen pixels
        float const   unit  = mScale * mPixelsPerUnit;
        float         px    = std::round(x * unit);
        float const   py    = std::round(y * unit);
        std::uint32_t color = argb;
        std::string   part;
        auto          emit  = [&] {
            if (part.empty()) return;
            mUiRuns.push_back({part, px, py, color});
            px += ui_font::width(part);
            part.clear();
        };
        for (std::size_t i = 0; i < s.size(); ++i) {
            if (s.compare(i, 2, "\xC2\xA7") == 0 && i + 2 < s.size()) { // §x
                emit();
                if (std::uint32_t c = formatColor(static_cast<char>(std::tolower(static_cast<unsigned char>(s[i + 2]))), argb)) color = c;
                i += 2;
                continue;
            }
            part += s[i];
        }
        emit();
        return;
    }
    float const        k = mScale;
    ::RectangleArea    r{snap(x), mBaseWidth * 4.f + x * k, snap(y), snap(y) + 10.f * scale * k};
    ::TextMeasureData  tmd{scale * k, 0.0f, shadow, false, false, ::ui::TextAlignment::Left};
    ::CaretMeasureData cmd{0, false};
    float const        alpha = static_cast<float>((argb >> 24) & 0xFF) / 255.f;
    mCtx.drawText(font(), r, std::string(s), toColor(argb | 0xFF000000), alpha <= 0.f ? 1.f : alpha, ::ui::TextAlignment::Left, tmd, cmd);
    mTextPending = true;
}

namespace {
std::unordered_map<std::string, float> gWidths;
bool                                   gWidthsChanged = false;
} // namespace

float Gui2d::textWidth(std::string const& s, float scale) {
    if (s.empty()) return 0.f;
    if (mUiFont) return ui_font::width(str::stripFormatting(s)) / (mScale * mPixelsPerUnit) * scale;
    // Formatting codes take no space.
    std::string const plain = str::stripFormatting(s);
    auto              it    = gWidths.find(plain);
    if (it == gWidths.end()) {
        it             = gWidths.emplace(plain, static_cast<float>(mCtx.getLineLength(font(), plain, 1.0f, false))).first;
        gWidthsChanged = true;
    }
    return it->second * scale;
}

namespace {
float gLayoutUnitPixels = 0.f;
}

void setLayoutFont(float unitPixels) { gLayoutUnitPixels = unitPixels > 0.f && ui_font::available() ? unitPixels : 0.f; }

float layoutTextWidth(std::string const& s) {
    std::string const plain = str::stripFormatting(s);
    if (gLayoutUnitPixels > 0.f) return ui_font::width(plain) / gLayoutUnitPixels;
    if (auto it = gWidths.find(plain); it != gWidths.end()) return it->second;
    float w = 0.f;
    for (std::size_t i = 0; i < plain.size(); ++i) {
        auto const c = static_cast<unsigned char>(plain[i]);
        if (c < 0x80) w += 6.f;
        else if ((c & 0xC0) == 0xC0) w += 11.f; // the first byte of a multi-byte character
    }
    return w;
}

bool takeTextWidthsChanged() {
    bool const changed = gWidthsChanged;
    gWidthsChanged     = false;
    return changed;
}

} // namespace minihud::gui
