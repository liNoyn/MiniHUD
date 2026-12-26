// SPDX-License-Identifier: LGPL-3.0-only
// The widget drawing of Item Scroller's config screen (src/Overlay.cpp,
// LGPL-3.0, the same author), in layout units.
#include "gui/Theme.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>

#include "gui/Gui2d.h"
#include "gui/Widgets.h"
#include "input/KeyBind.h"
#include "util/StringUtils.h"

namespace minihud::gui::theme {

namespace {

bool isContinuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

void popChar(std::string& s) {
    while (!s.empty() && isContinuation(s.back())) s.pop_back();
    if (!s.empty()) s.pop_back();
}

std::size_t charLen(unsigned char c) { return c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1; }

} // namespace

Rect inset(Rect const& r, float d) { return {r.x + d, r.y + d, r.w - 2 * d, r.h - 2 * d}; }

void fillLarge(Gui2d& g, float x1, float y1, float x2, float y2, std::uint32_t argb) {
    for (float y = y1; y < y2; y += 32.f) g.fill(x1, y, x2, std::min(y2, y + 32.f), argb);
}

void fill(Gui2d& g, Rect const& r, std::uint32_t argb) {
    if (r.w <= 0 || r.h <= 0) return;
    g.fill(r.x, r.y, r.x + r.w, r.y + r.h, argb);
}

std::string fitEnd(Gui2d& g, std::string s, float w) {
    if (g.textWidth(s) <= w) return s;
    while (!s.empty() && g.textWidth(s + "...") > w) popChar(s);
    return s + "...";
}

std::string fitStart(Gui2d& g, std::string s, float w) {
    while (!s.empty() && g.textWidth(s) > w) s.erase(0, charLen(static_cast<unsigned char>(s[0])));
    return s;
}

float textY(Gui2d& g, float y, float h) {
    // the game font sits low in its line
    return y + (h - g.lineHeight()) / 2.f - 1.f;
}

namespace {

// A stone button of gui.png (200 x 20 each: disabled, normal), like Java
// Edition's nine slice: the left part, the middle repeated, the last 3 pixels.
bool stoneButton(Gui2d& g, Rect const& r, bool off) {
    constexpr float            tw = 200.f, th = 20.f, edge = 3.f;
    float const                v  = off ? 46.f : 66.f;
    std::vector<sprites::Quad> q;
    // the height: the top part, then the bottom 3 pixels
    auto column = [&](float x, float w, float u) {
        if (r.h >= th) {
            q.push_back({x, r.y, w, r.h, u, v, w, th});
            return;
        }
        q.push_back({x, r.y, w, r.h - edge, u, v, w, r.h - edge});
        q.push_back({x, r.y + r.h - edge, w, edge, u, v + th - edge, w, edge});
    };
    float x = r.x, left = r.w - edge, u = 0.f;
    while (left > 0.f) {
        float const w = std::min(left, tw - edge - u);
        column(x, w, u);
        x += w;
        left -= w;
        u = edge;
    }
    column(r.x + r.w - edge, edge, tw - edge);
    return g.sprites(sprites::Sheet::GameGui, std::move(q));
}

// A button of Java Edition: hovered, the outline is white. The chosen one
// (Chosen) is drawn disabled, like malilib's button of the open tab. Without
// the texture it is drawn with rectangles.
void buttonBody(Gui2d& g, Rect const& r, ButtonStyle style, bool hot) {
    if (r.w >= 6.f && r.h >= 6.f && stoneButton(g, r, style != ButtonStyle::Normal)) {
        if (hot) g.outline(r.x, r.y, r.x + r.w, r.y + r.h, kText);
        return;
    }
    fill(g, r, hot ? kText : kEdge);
    Rect const in = inset(r, 1.f);
    if (in.w <= 0 || in.h <= 0) return;
    if (style != ButtonStyle::Normal) {
        fill(g, in, kOff);
        fill(g, {in.x, in.y + in.h - 1.f, in.w, 1.f}, kOffSide);
        return;
    }
    fill(g, in, kButton);
    // the same few specks every frame, from the button's size
    if (in.w >= 24.f && in.h >= 10.f) {
        auto      seed = static_cast<std::uint32_t>(in.w) * 2654435761u + 12345u;
        int const n    = std::min(40, static_cast<int>(in.w * in.h / 70.f));
        for (int i = 0; i < n; ++i) {
            seed             = seed * 1664525u + 1013904223u;
            float const w    = 2.f + static_cast<float>((seed >> 28) & 3);
            float const sx   = 1.f + static_cast<float>((seed >> 8) % static_cast<std::uint32_t>(in.w - 7.f));
            float const sy   = 1.f + static_cast<float>((seed >> 20) % static_cast<std::uint32_t>(in.h - 4.f));
            fill(g, {in.x + sx, in.y + sy, w, 1.f}, (seed & 0x80) != 0 ? 0x12FFFFFF : 0x16000000);
        }
    }
    fill(g, {in.x, in.y, in.w, 1.f}, kButtonHi);
    fill(g, {in.x, in.y, 1.f, in.h}, kButtonHi);
    fill(g, {in.x, in.y + in.h - 2.f, in.w, 2.f}, kButtonSide);
}

} // namespace

void button(Gui2d& g, Rect const& r, std::string const& label, ButtonStyle style, bool hot, std::uint32_t fg) {
    buttonBody(g, r, style, style != ButtonStyle::Off && hot);
    Rect const        f = inset(r, 1.f);
    std::string const s = fitEnd(g, label, f.w - 4.f);
    float const       x = f.x + (f.w - g.textWidth(s)) / 2.f;
    // malilib ButtonGeneric: gray while disabled, light yellow while hovered
    bool const          off = style != ButtonStyle::Normal;
    std::uint32_t const c   = off ? kOffText : hot ? 0xFFFFFFA0 : kButtonText;
    g.text(s, std::floor(x), textY(g, r.y, r.h), fg ? fg : c, true);
}

float buttonWidth(Gui2d& g, std::string const& label) { return g.textWidth(label) + kButtonPad; }

void slider(Gui2d& g, Rect const& r, float t) {
    // malilib WidgetSlider: the knob does not light up
    buttonBody(g, {r.x + 1.f, r.y, r.w - 3.f, r.h}, ButtonStyle::Off, false);
    buttonBody(g, {std::round(r.x + 2.f + std::clamp(t, 0.f, 1.f) * (r.w - 4.f - kKnobW)), r.y, kKnobW, r.h}, ButtonStyle::Normal, false);
}

void field(Gui2d& g, Rect const& r, bool focused, bool invalid) {
    fill(g, r, invalid ? kInvalid : focused ? kText : kFaint);
    fill(g, inset(r, 1.f), kField);
}

namespace {

void drawIcons(Gui2d& g, std::initializer_list<Icon> list, float x, float y) {
    std::vector<sprites::Quad> quads;
    for (Icon i : list) {
        float u = 0, v = 0;
        sprites::cell(i, u, v);
        quads.push_back({x, y, sprites::kIconSize, sprites::kIconSize, u, v, sprites::kIconSize, sprites::kIconSize});
    }
    if (g.sprites(sprites::Sheet::Icons, std::move(quads))) return;
    for (Icon i : list) { // the texture is not ready: pixel by pixel
        for (auto const& r : sprites::pixels(i)) {
            fill(g, {x + static_cast<float>(r.x), y + static_cast<float>(r.y), static_cast<float>(r.length), 1.f}, r.color);
        }
    }
}

// malilib RenderUtils.drawHoverText: above and right of the mouse, every
// line white, no shadow, a purple frame fading downwards.
void drawTooltip(Gui2d& g, float W, float mx, float my, std::vector<std::string> const& lines) {
    float tw = 0.f;
    for (auto const& l : lines) tw = std::max(tw, g.textWidth(l));
    tw             = std::ceil(tw);
    float const lh = 10.f;
    float const th = static_cast<float>(lines.size()) * lh - 2.f;
    float       x  = std::floor(mx) + 4.f;
    float const y  = std::max(8.f, std::floor(my) - th - 6.f);
    if (x + tw + 6.f > W) x = std::max(2.f, W - tw - 8.f);
    constexpr std::uint32_t bg = 0xF0100010;
    Rect const              f{x - 3.f, y - 3.f, tw + 6.f, th + 6.f};
    fill(g, {f.x, f.y - 1.f, f.w, 1.f}, bg);
    fill(g, {f.x, f.y + f.h, f.w, 1.f}, bg);
    fillLarge(g, f.x, f.y, f.x + f.w, f.y + f.h, bg);
    fill(g, {f.x - 1.f, f.y, 1.f, f.h}, bg);
    fill(g, {f.x + f.w, f.y, 1.f, f.h}, bg);
    int const   steps = 8;
    float const sh    = (f.h - 2.f) / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        auto const mix = [&](int a, int b) { return static_cast<std::uint32_t>(a + (b - a) * i / (steps - 1)); };
        auto const c   = 0x50000000u | (mix(0x50, 0x28) << 16) | mix(0xFF, 0x7F);
        float const fy = f.y + 1.f + static_cast<float>(i) * sh;
        fill(g, {f.x, fy, 1.f, sh}, c);
        fill(g, {f.x + f.w - 1.f, fy, 1.f, sh}, c);
    }
    fill(g, {f.x, f.y, f.w, 1.f}, 0x505000FF);
    fill(g, {f.x, f.y + f.h - 1.f, f.w, 1.f}, 0x5028007F);
    for (std::size_t i = 0; i < lines.size(); ++i) {
        g.text(lines[i], x, y - 1.f + static_cast<float>(i) * lh, 0xFFFFFFFF, false);
    }
}

} // namespace

void icon(Gui2d& g, Icon i, float x, float y) { drawIcons(g, {i}, x, y); }

void keyBindSettingsIcon(Gui2d& g, KeyBindSettings const& s, float x, float y) {
    drawIcons(
        g,
        {s.activateOn == KeyAction::PRESS ? Icon::Activate0 : s.activateOn == KeyAction::RELEASE ? Icon::Activate1 : Icon::Activate2,
         s.allowExtraKeys ? Icon::ExtraKeys0 : Icon::ExtraKeys1,
         s.orderSensitive ? Icon::Order1 : Icon::Order0,
         s.exclusive ? Icon::Exclusive1 : Icon::Exclusive0,
         s.cancel ? Icon::Cancel1 : Icon::Cancel0},
        x,
        y
    );
}

void tooltip(Gui2d& g, float W, float mx, float my, std::string const& text) {
    if (text.empty()) return;
    // malilib does not wrap: wide lines are kept, up to half the screen, then
    // wrapped by words for ASCII and by characters otherwise
    float const              maxW = std::max(220.f, W * 0.5f);
    std::vector<std::string> out;
    for (auto const& para : str::split(text, '\n')) {
        std::string cur;
        std::size_t i = 0;
        while (i < para.size()) {
            std::size_t const n  = charLen(static_cast<unsigned char>(para[i]));
            std::string const ch = para.substr(i, n);
            if (!cur.empty() && g.textWidth(cur + ch) > maxW) {
                auto const sp = cur.find_last_of(' ');
                if (n == 1 && ch != " " && sp != std::string::npos && sp > 0) {
                    out.push_back(cur.substr(0, sp));
                    cur = cur.substr(sp + 1);
                } else {
                    out.push_back(cur);
                    cur.clear();
                }
                if (ch == " ") {
                    i += n;
                    continue;
                }
            }
            cur += ch;
            i += n;
        }
        out.push_back(cur);
    }
    drawTooltip(g, W, mx, my, out);
}

void scrollBar(Gui2d& g, Rect const& track, float thumbY, float thumbH) {
    // malilib GuiScrollBar
    fill(g, track, 0x44FFFFFF);
    fill(g, {track.x + 1.f, std::round(thumbY), track.w - 2.f, std::round(thumbH)}, 0xFFFFFFFF);
}

Rect windowBody(Rect const& win) {
    Rect const body = inset(win, 1.f);
    return {body.x, body.y + kHeaderH, body.w, body.h - kHeaderH};
}

void drawTitle(Gui2d& g, std::string const& title, std::string const& version) {
    // malilib GuiBase.drawTitle
    g.text(version.empty() ? title : title + " " + version, 20.f, 9.f, kText, true);
}

} // namespace minihud::gui::theme
