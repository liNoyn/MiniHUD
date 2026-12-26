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
#include "mc/client/gui/FontRepository.h"
#include "mc/client/gui/GuiData.h"
#include "mc/client/gui/ScreenSizeData.h"
#include "mc/client/gui/TextAlignment.h"
#include "mc/client/gui/TextMeasureData.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/input/RectangleArea.h"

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

// Java draws every character with the font that has it: Latin letters keep the
// game's own font next to Japanese or Chinese ones. Bedrock takes one font for
// the whole text, so mixed texts are drawn in parts. Formatting codes carry over.
template <class F>
void eachRun(std::string const& s, F&& part) {
    std::string codes, run;
    int         kind = 0; // 1: the game's own font, 2: the font of wide characters
    for (std::size_t i = 0; i < s.size();) {
        auto const c = static_cast<unsigned char>(s[i]);
        if (c == 0xC2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA7) {
            std::string const code = s.substr(i, 3);
            run += code;
            codes = code[2] == 'r' ? std::string{} : codes + code;
            i += 3;
            continue;
        }
        std::size_t const n    = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
        int const         want = c == ' ' ? kind : n >= 3 ? 2 : 1;
        if (kind != 0 && want != kind) {
            part(run, kind == 1);
            run = codes;
        }
        if (want != 0) kind = want;
        run.append(s, i, n);
        i += n;
    }
    if (!run.empty()) part(run, kind != 2);
}

// The smooth font of the game's own menus; the pixel font until it is loaded.
Font* menuFont(::FontHandle& handle) {
    if (auto* fonts = handle.mFontRepository.get().get()) {
        auto const  id  = fonts->mSmoothFontLatinFontId;
        auto const& all = fonts->mLoadedFonts.get();
        if (id < all.size()) return all[id].get().get();
    }
    return handle.mDefaultFont.get();
}

// The game draws the Latin letters of its smooth font smaller than the wide ones, low in the line and with a shadow a whole
// GUI pixel away: brought in line with each other here.
constexpr float kLatin = 1.12f, kLatinUp = 1.4f, kShadow = 0.5f;
bool hasWide(std::string const& s) {
    return std::any_of(s.begin(), s.end(), [](char ch) { return static_cast<unsigned char>(ch) >= 0xE0; });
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
        mFont               = menuFont(handle);
        mSmooth             = mFont != handle.mDefaultFont.get();
    }
    return *mFont;
}

void Gui2d::flush() {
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

bool Gui2d::sprites(sprites::Sheet sheet, std::vector<sprites::Quad> quads) {
    flush();
    for (auto& q : quads) {
        float const x = snap(q.x), y = snap(q.y);
        q.w = snap(q.x + q.w) - x;
        q.h = snap(q.y + q.h) - y;
        q.x = x;
        q.y = y;
    }
    return sprites::draw(mCtx, sheet, quads);
}

void Gui2d::outline(float x1, float y1, float x2, float y2, std::uint32_t argb) {
    fill(x1, y1, x2, y1 + 1, argb);
    fill(x1, y2 - 1, x2, y2, argb);
    fill(x1, y1 + 1, x1 + 1, y2 - 1, argb);
    fill(x2 - 1, y1 + 1, x2, y2 - 1, argb);
}

void Gui2d::text(std::string const& s, float x, float y, std::uint32_t argb, bool shadow, float scale) {
    if (s.empty()) return;
    (void)font(); // finds out which one it is
    float const        k     = mScale;
    ::CaretMeasureData cmd{0, false};
    float const        alpha = static_cast<float>((argb >> 24) & 0xFF) / 255.f;
    float const        up    = mSmooth && !hasWide(s) ? kLatinUp * scale : 0.f;
    auto const         draw  = [&](std::string const& all, float left, float top, std::uint32_t color, bool gameShadow) {
        eachRun(all, [&](std::string const& run, bool latin) {
            float const       size = mSmooth && latin ? scale * kLatin : scale;
            float const       high = top - (size - scale) * 7.f; // one base line
            ::TextMeasureData tmd{size * k, 0.0f, gameShadow, false, false, ::ui::TextAlignment::Left};
            ::RectangleArea   r{snap(left), mBaseWidth * 4.f + left * k, snap(high), snap(high) + 10.f * size * k};
            mCtx.drawText(font(), r, std::string(run), toColor(color | 0xFF000000), alpha <= 0.f ? 1.f : alpha, ::ui::TextAlignment::Left, tmd, cmd);
            left += runWidth(run) * size;
        });
    };
    if (shadow && mSmooth) draw(str::stripFormatting(s), x + kShadow * scale, y - up + kShadow * scale, (argb & 0xFF000000) | ((argb >> 2) & 0x3F3F3F), false);
    draw(s, x, y - up, argb, shadow && !mSmooth);
    mTextPending = true;
}

namespace {
std::unordered_map<std::string, float> gWidths;
} // namespace

float Gui2d::textWidth(std::string const& s, float scale) {
    float w = 0.f;
    (void)font();
    eachRun(s, [&](std::string const& run, bool latin) { w += runWidth(run) * (mSmooth && latin ? kLatin : 1.f); });
    return w * scale;
}

float Gui2d::runWidth(std::string const& s) {
    if (s.empty()) return 0.f;
    // Formatting codes take no space.
    std::string const plain = str::stripFormatting(s);
    auto              it    = gWidths.find(plain);
    if (it == gWidths.end()) {
        it = gWidths.emplace(plain, static_cast<float>(mCtx.getLineLength(font(), plain, 1.0f, false))).first;
    }
    return it->second;
}

namespace {
Gui2d* gLayoutGui = nullptr;
}

void setLayoutGui(Gui2d* g) { gLayoutGui = g; }

float layoutTextWidth(std::string const& s) {
    if (gLayoutGui) return gLayoutGui->textWidth(s);
    std::string const plain = str::stripFormatting(s);
    if (auto it = gWidths.find(plain); it != gWidths.end()) return it->second;
    float w = 0.f;
    for (std::size_t i = 0; i < plain.size(); ++i) {
        auto const c = static_cast<unsigned char>(plain[i]);
        if (c < 0x80) w += 6.f;
        else if ((c & 0xC0) == 0xC0) w += 11.f; // the first byte of a multi-byte character
    }
    return w;
}

} // namespace minihud::gui
