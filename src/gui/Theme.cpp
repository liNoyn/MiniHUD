// SPDX-License-Identifier: LGPL-3.0-only
// The widget drawing of Item Scroller's config screen (src/Overlay.cpp,
// LGPL-3.0, the same author), in layout units. The switch follows the
// toggle of WorldAtlas' settings (kurumin-server/WorldAtlas McGui::toggle).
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

namespace {

bool gJava = false;

struct ColorValue {
    std::uint32_t* var;
    std::uint32_t  java;
    std::uint32_t  ore = *var;
};
struct MetricValue {
    float* var;
    float  java;
    float  ore = *var;
};

} // namespace

bool isJava() { return gJava; }

void useStyle(UiStyle style) {
    // the Ore UI values are read from the variables before the first change
    static ColorValue const colors[]{
        {&kBackdrop, 0xB0000000},
        {&kEdge, 0xFF000000},
        {&kText, 0xFFFFFFFF},
        {&kTextDim, 0xFFA8A8A8},
        {&kFaint, 0xFFA0A0A0},
        {&kButton, 0xFF6F6F6F},
        {&kButtonHover, 0xFF6F6F6F},
        {&kButtonSide, 0xFF565656},
        {&kButtonHi, 0xFFAAAAAA},
        {&kButtonText, 0xFFE0E0E0},
        {&kButtonFaint, 0xFFE0E0E0},
        {&kOff, 0xFF2C2C2C},
        {&kOffSide, 0xFF242424},
        {&kOffText, 0xFFA0A0A0},
        {&kField, 0xFF000000},
    };
    static MetricValue const metrics[]{
        {&kPad, 10.f},
        {&kGap, 2.f},
        {&kHeaderH, 18.f},
        {&kTabH, 20.f},
        {&kCtlH, 20.f},
        {&kRowH, 22.f},
        {&kRowGap, 0.f},
        {&kScrollbar, 8.f},
        {&kCtlMaxW, 204.f},
        {&kButtonPad, 10.f},
        {&kNumberW, 56.f},
        {&kSwitchW, 44.f},
    };
    bool const java = style == UiStyle::JAVA;
    if (java == gJava) return;
    gJava = java;
    for (auto const& c : colors) *c.var = java ? c.java : c.ore;
    for (auto const& m : metrics) *m.var = java ? m.java : m.ore;
}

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
    return y + (h - g.lineHeight()) / 2.f - (gJava ? 1.f : 0.f);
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
// (Green) is drawn disabled, like malilib's button of the open tab. Without
// the texture it is drawn with rectangles.
void javaButton(Gui2d& g, Rect const& r, ButtonStyle style, bool hot) {
    if (r.w >= 6.f && r.h >= 6.f && stoneButton(g, r, style == ButtonStyle::Off || style == ButtonStyle::Green)) {
        if (hot) g.outline(r.x, r.y, r.x + r.w, r.y + r.h, kText);
        return;
    }
    fill(g, r, hot ? kText : kEdge);
    Rect const in = inset(r, 1.f);
    if (in.w <= 0 || in.h <= 0) return;
    if (style == ButtonStyle::Off || style == ButtonStyle::Green) {
        fill(g, in, kOff);
        fill(g, {in.x, in.y + in.h - 1.f, in.w, 1.f}, kOffSide);
        return;
    }
    fill(g, in, hot ? kButtonHover : kButton);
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

void button3d(Gui2d& g, Rect const& r, ButtonStyle style, bool hot) {
    if (gJava) {
        javaButton(g, r, style, hot);
        return;
    }
    std::uint32_t face = hot ? kButtonHover : kButton, lip = kButtonSide, hi = kButtonHi;
    switch (style) {
    case ButtonStyle::Green:
        face = hot ? kGreenHover : kGreen;
        lip  = kGreenSide;
        hi   = kGreenHi;
        break;
    case ButtonStyle::Off:
        face = kOff;
        lip  = kOffSide;
        hi   = kOff;
        break;
    case ButtonStyle::Dark:
        face = hot ? kDarkHover : kDark;
        lip  = kDarkSide;
        hi   = 0x30FFFFFF;
        break;
    case ButtonStyle::Gray: break;
    }
    fill(g, r, kEdge);
    Rect const in = inset(r, kPx);
    fill(g, {in.x, in.y + in.h - kLip, in.w, kLip}, lip);
    Rect const f{in.x, in.y, in.w, in.h - kLip};
    fill(g, f, face);
    fill(g, {f.x, f.y, f.w, 2 * kPx}, hi);
}

Rect faceOf(Rect const& r) {
    if (gJava) return inset(r, 1.f);
    return {r.x + kPx, r.y + kPx, r.w - 2 * kPx, r.h - 2 * kPx - kLip};
}

std::uint32_t buttonText(ButtonStyle style) {
    switch (style) {
    case ButtonStyle::Green:
    case ButtonStyle::Dark: return kText;
    case ButtonStyle::Off: return kOffText;
    case ButtonStyle::Gray: break;
    }
    return kButtonText;
}

void button(Gui2d& g, Rect const& r, std::string const& label, ButtonStyle style, bool hot, std::uint32_t fg) {
    button3d(g, r, style, style != ButtonStyle::Off && hot);
    Rect const        f = faceOf(r);
    std::string const s = fitEnd(g, label, f.w - 4.f);
    float const       x = f.x + (f.w - g.textWidth(s)) / 2.f;
    if (gJava) { // malilib ButtonGeneric: gray while disabled, light yellow while hovered
        bool const          off = style == ButtonStyle::Off || style == ButtonStyle::Green;
        std::uint32_t const c   = off ? kOffText : hot ? 0xFFFFFFA0 : kButtonText;
        g.text(s, std::floor(x), textY(g, r.y, r.h), fg ? fg : c, true);
        return;
    }
    g.text(s, x, textY(g, f.y + kPx, f.h), fg ? fg : buttonText(style), false);
}

float buttonWidth(Gui2d& g, std::string const& label) { return g.textWidth(label) + kButtonPad; }

void drawSwitch(Gui2d& g, float x, float y, bool on, bool hot, bool enabled) {
    // WorldAtlas: the track is twice as wide as high; "p" is one GUI pixel
    float const p  = 1.f;
    Rect const  t{x + p, y + p, kSwitchW - 2 * p, kSwitchH - 2 * p}; // the track, the knob overhangs it by p
    fill(g, t, kEdge);
    std::uint32_t const track = !enabled ? kOff : on ? kGreen : 0xFF58595A;
    fill(g, inset(t, p), track);
    float const half = t.w / 2.f;
    float const mx   = on ? t.x + half * 0.5f : t.x + half * 1.5f;
    float const my   = t.y + t.h / 2.f;
    if (on) {
        fill(g, {std::round(mx - p * 0.5f), std::round(my - t.h * 0.22f), p, std::round(t.h * 0.44f)}, kText);
    } else {
        float const s = std::round(t.h * 0.2f);
        g.outline(mx - s, my - s, mx + s, my + s, kButton);
    }
    // the knob: a raised light button over the free half, overhanging the track
    float const kx = on ? t.x + t.w - half - p : t.x - p;
    Rect const  k{kx, t.y - p, half + 2 * p, t.h + 2 * p};
    fill(g, k, kEdge);
    Rect const ki = inset(k, p);
    fill(g, {ki.x, ki.y, ki.w, ki.h - 2 * p}, hot && enabled ? 0xFFECECEE : kButton);
    fill(g, {ki.x, ki.y + ki.h - 2 * p, ki.w, 2 * p}, kButtonSide);
    fill(g, {ki.x, ki.y, ki.w, kPx}, 0x30FFFFFF);
}

void slider(Gui2d& g, Rect const& r, float t, bool hot) {
    if (gJava) { // malilib WidgetSlider: the knob does not light up
        javaButton(g, {r.x + 1.f, r.y, r.w - 3.f, r.h}, ButtonStyle::Off, false);
        javaButton(g, {std::round(r.x + 2.f + std::clamp(t, 0.f, 1.f) * (r.w - 4.f - kKnobW)), r.y, kKnobW, r.h}, ButtonStyle::Gray, false);
        return;
    }
    float const cy = std::round(r.y + r.h / 2.f);
    Rect const  bar{r.x, cy - 2.f, r.w, 4.f};
    fill(g, bar, kEdge);
    Rect const in = inset(bar, kPx);
    fill(g, in, kTrack);
    float const kx = std::round(r.x + std::clamp(t, 0.f, 1.f) * (r.w - kKnobW));
    fill(g, {in.x, in.y, std::max(0.f, kx + kKnobW / 2.f - in.x), in.h}, kGreen);
    button3d(g, {kx, r.y, kKnobW, r.h}, ButtonStyle::Gray, hot);
}

void field(Gui2d& g, Rect const& r, bool focused, bool hover, bool invalid) {
    if (gJava) hover = false;
    fill(g, r, invalid ? kInvalid : focused ? kText : hover ? kTextDim : kFaint);
    fill(g, inset(r, 1.f), kField);
}

namespace {
void line(Gui2d& g, float x0, float y0, float x1, float y1, float t, std::uint32_t c) {
    float const len = std::hypot(x1 - x0, y1 - y0);
    int const   n   = std::max(1, static_cast<int>(std::ceil(len / std::max(0.375f, t * 0.6f))));
    for (int i = 0; i <= n; ++i) {
        float const f = static_cast<float>(i) / static_cast<float>(n);
        fill(g, {x0 + (x1 - x0) * f - t / 2, y0 + (y1 - y0) * f - t / 2, t, t}, c);
    }
}
void circle(Gui2d& g, float cx, float cy, float r, float t, std::uint32_t c) {
    int const n = std::max(12, static_cast<int>(r * 6));
    for (int i = 0; i < n; ++i) {
        float const a = 6.2831853f * static_cast<float>(i) / static_cast<float>(n);
        fill(g, {cx + std::cos(a) * r - t / 2, cy + std::sin(a) * r - t / 2, t, t}, c);
    }
}
} // namespace

void closeIcon(Gui2d& g, Rect const& f, std::uint32_t c) {
    float const cx = f.x + f.w / 2, cy = f.y + f.h / 2, s = std::min(f.w, f.h) * 0.26f;
    line(g, cx - s, cy - s, cx + s, cy + s, 1.1f, c);
    line(g, cx - s, cy + s, cx + s, cy - s, 1.1f, c);
}

void searchIcon(Gui2d& g, float x, float y, std::uint32_t c) {
    circle(g, x + 3.f, y + 3.f, 2.5f, 0.9f, c);
    line(g, x + 4.75f, y + 4.75f, x + 7.f, y + 7.f, 1.1f, c);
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
void javaTooltip(Gui2d& g, float W, float mx, float my, std::vector<std::string> const& lines) {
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

void tooltip(Gui2d& g, float W, float H, float mx, float my, std::string const& text) {
    if (text.empty()) return;
    // wrap at 220 units, by words for ASCII and by characters otherwise
    // (malilib does not wrap: wide lines are kept, up to half the screen)
    float const                               maxW = gJava ? std::max(220.f, W * 0.5f) : 220.f;
    std::vector<std::pair<std::string, bool>> out; // line, first paragraph
    bool                                      first = true;
    for (auto const& para : str::split(text, '\n')) {
        std::string cur;
        std::size_t i = 0;
        while (i < para.size()) {
            std::size_t const n  = charLen(static_cast<unsigned char>(para[i]));
            std::string const ch = para.substr(i, n);
            if (!cur.empty() && g.textWidth(cur + ch) > maxW) {
                auto const sp = cur.find_last_of(' ');
                if (n == 1 && ch != " " && sp != std::string::npos && sp > 0) {
                    out.emplace_back(cur.substr(0, sp), first);
                    cur = cur.substr(sp + 1);
                } else {
                    out.emplace_back(cur, first);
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
        out.emplace_back(cur, first);
        first = false;
    }
    if (gJava) {
        std::vector<std::string> lines;
        for (auto& [l, f] : out) lines.push_back(std::move(l));
        javaTooltip(g, W, mx, my, lines);
        return;
    }
    float w = 0;
    for (auto const& [l, f] : out) w = std::max(w, g.textWidth(l));
    float const lineH = g.lineHeight() + 1.f;
    float const h     = static_cast<float>(out.size()) * lineH + 8.f;
    w += 10.f;
    float x = mx + 8.f, y = my + 6.f;
    if (x + w > W) x = std::max(0.f, mx - w - 3.f);
    if (y + h > H) y = std::max(0.f, H - h);
    Rect const r{x, y, w, h};
    fill(g, r, kEdge);
    fill(g, inset(r, kPx), kTipLine);
    fill(g, inset(r, 2 * kPx), kTipBg);
    for (std::size_t i = 0; i < out.size(); ++i) {
        g.text(out[i].first, r.x + 5.f, r.y + 4.f + static_cast<float>(i) * lineH, out[i].second ? kText : kTextDim, false);
    }
}

void scrollBar(Gui2d& g, Rect const& track, float thumbY, float thumbH, bool hot) {
    if (gJava) { // malilib GuiScrollBar
        fill(g, track, 0x44FFFFFF);
        fill(g, {track.x + 1.f, std::round(thumbY), track.w - 2.f, std::round(thumbH)}, 0xFFFFFFFF);
        return;
    }
    fill(g, track, kEdge);
    button3d(g, {track.x + kPx, std::round(thumbY), track.w - 2 * kPx, std::round(thumbH)}, ButtonStyle::Gray, hot);
}

Rect windowRect(float W, float H) {
    if (gJava) return {0.f, 0.f, W, H}; // the whole screen
    float const maxW = std::max(160.f, W - 12.f), maxH = std::max(120.f, H - 12.f);
    float const ww   = std::clamp(W * 0.84f, std::min(380.f, maxW), std::min(640.f, maxW));
    float const wh   = std::clamp(H * 0.86f, std::min(230.f, maxH), maxH);
    return {std::round((W - ww) / 2), std::round((H - wh) / 2), ww, wh};
}

Rect windowBody(Rect const& win) {
    Rect const body = inset(win, 1.f);
    return {body.x, body.y + kHeaderH, body.w, body.h - kHeaderH};
}

void drawRow(Gui2d& g, Rect const& row, bool hot) {
    fill(g, row, kEdge);
    Rect const in = inset(row, kPx);
    fill(g, {in.x, in.y + in.h - 1.f, in.w, 1.f}, kRowSide);
    fill(g, {in.x, in.y, in.w, in.h - 1.f}, hot ? kRowHover : kRow);
}

Rect drawWindow(Gui2d& g, Rect const& win, std::string const& title, std::string const& version, bool closeHot) {
    if (gJava) { // GuiBase.drawTitle
        g.text(version.empty() ? title : title + " " + version, win.x + 20.f, win.y + 9.f, kText, false);
        return {};
    }
    fill(g, win, kEdge);
    Rect const body = inset(win, 1.f);
    fillLarge(g, body.x, body.y, body.x + body.w, body.y + body.h, kPanel);
    // the title bar: the title in the middle, the close button on the right
    Rect const hd{body.x, body.y, body.w, kHeaderH};
    fill(g, hd, kHeader);
    fill(g, {hd.x, hd.y + hd.h - 1.f, hd.w, 1.f}, kEdge);
    float const tw = g.textWidth(title) + (version.empty() ? 0.f : 5.f + g.textWidth(version));
    float const ty = textY(g, hd.y, hd.h - 1.f);
    g.text(title, hd.x + (hd.w - tw) / 2, ty, kText, false);
    if (!version.empty()) g.text(version, hd.x + (hd.w - tw) / 2 + g.textWidth(title) + 5.f, ty, kTextDim, false);
    Rect const cb{hd.x + hd.w - kPad - kCtlH, hd.y + (hd.h - 1.f - kCtlH) / 2, kCtlH, kCtlH};
    button3d(g, cb, ButtonStyle::Gray, closeHot);
    closeIcon(g, faceOf(cb), kButtonText);
    return cb;
}

} // namespace minihud::gui::theme
