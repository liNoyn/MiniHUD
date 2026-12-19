// SPDX-License-Identifier: LGPL-3.0-only
#include "gui/Widgets.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "gui/Gui2d.h"
#include "gui/GuiManager.h"
#include "input/InputHandler.h"
#include "input/KeyCodes.h"
#include "util/Lang.h"
#include "util/StringUtils.h"

namespace minihud::gui {

namespace {

long long nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool blink() { return (nowMs() / 530) % 2 == 0; }

bool isContinuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

std::size_t prevChar(std::string const& s, std::size_t i) {
    if (i == 0) return 0;
    --i;
    while (i > 0 && isContinuation(s[i])) --i;
    return i;
}

std::size_t nextChar(std::string const& s, std::size_t i) {
    if (i >= s.size()) return s.size();
    ++i;
    while (i < s.size() && isContinuation(s[i])) ++i;
    return i;
}

// ---- clipboard (UTF-8 <-> CF_UNICODETEXT)

std::string clipboardText() {
    std::string out;
    if (!OpenClipboard(nullptr)) return out;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (auto const* w = static_cast<wchar_t const*>(GlobalLock(h))) {
            int const n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
            if (n > 1) {
                out.resize(static_cast<std::size_t>(n - 1));
                WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), n, nullptr, nullptr);
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

void setClipboardText(std::string const& s) {
    int const n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 0 || !OpenClipboard(nullptr)) return;
    EmptyClipboard();
    if (HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, static_cast<SIZE_T>(n) * sizeof(wchar_t))) {
        if (auto* w = static_cast<wchar_t*>(GlobalLock(mem))) {
            MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w, n);
            GlobalUnlock(mem);
            if (!SetClipboardData(CF_UNICODETEXT, mem)) GlobalFree(mem);
        } else {
            GlobalFree(mem);
        }
    }
    CloseClipboard();
}

// One line of the clipboard, without control characters.
std::string singleLine(std::string s) {
    if (auto p = s.find_first_of("\r\n"); p != std::string::npos) s.erase(p);
    std::erase_if(s, [](char c) { return static_cast<unsigned char>(c) < 0x20; });
    return s;
}

} // namespace

// ---- Button

Button::Button(Rect r, std::string l, Action a) : label(std::move(l)), action(std::move(a)) { rect = r; }

void Button::render(Gui2d& g, float mx, float my) {
    if (!visible) return;
    if (labelSupplier) label = labelSupplier();
    theme::ButtonStyle const st = !enabled ? theme::ButtonStyle::Off : selected ? theme::ButtonStyle::Green : style;
    theme::button(g, rect, label, st, rect.contains(mx, my), enabled ? textColor : 0);
}

bool Button::mouseClicked(float x, float y, MouseButton b) {
    if (!visible || !enabled || !rect.contains(x, y)) return false;
    if (action) action(b);
    return true;
}

// ---- Switch

float Switch::layoutWidth() {
    if (theme::isJava()) return 60.f;
    return theme::kSwitchW + 5.f + std::max(layoutTextWidth(tr("minihud.gui.label.on")), layoutTextWidth(tr("minihud.gui.label.off"))) + 2.f;
}

void Switch::render(Gui2d& g, float mx, float my) {
    if (!visible) return;
    bool const  on  = mGet && mGet();
    bool const  hot = enabled && rect.contains(mx, my);
    float const cy  = rect.y + rect.h / 2.f;
    if (theme::isJava()) { // malilib's ConfigButtonBoolean
        theme::button(g, {rect.x, cy - theme::kCtlH / 2.f, rect.w, theme::kCtlH}, on ? "true" : "false",
                      enabled ? theme::ButtonStyle::Gray : theme::ButtonStyle::Off, hot, on ? 0xFF00AA00 : 0xFFAA0000);
        return;
    }
    theme::drawSwitch(g, rect.x, cy - theme::kSwitchH / 2.f, on, hot, enabled);
    if (showState) {
        std::string const t = tr(on ? "minihud.gui.label.on" : "minihud.gui.label.off");
        g.text(t, rect.x + theme::kSwitchW + 5.f, theme::textY(g, rect.y, rect.h), on ? theme::kText : theme::kTextDim, false);
    }
}

bool Switch::mouseClicked(float x, float y, MouseButton b) {
    if (!visible || !enabled || b != MouseButton::Left || !rect.contains(x, y)) return false;
    if (mToggle) mToggle();
    return true;
}

// ---- Label

void Label::render(Gui2d& g, float, float) {
    if (!visible) return;
    g.text(theme::fitEnd(g, text, rect.w), rect.x, theme::textY(g, rect.y, rect.h), color, false);
}

// ---- TextField

TextField::TextField(Rect r, std::string v) : value(std::move(v)) {
    rect   = r;
    mCaret = value.size();
}

void TextField::setFocused(bool f) {
    if (mFocused && !f) commit();
    if (f && !mFocused) {
        mCaret     = std::min(mCaret, value.size());
        mSelectAll = false;
    }
    mFocused = f;
}

void TextField::focusAt(std::size_t caret) {
    mFocused   = true;
    mSelectAll = false;
    mCaret     = std::min(caret, value.size());
    while (mCaret > 0 && mCaret < value.size() && isContinuation(value[mCaret])) --mCaret;
}

void TextField::commit() {
    if (onCommit) invalid = !onCommit(value);
    if (!invalid && reload) value = reload();
    mCaret     = std::min(mCaret, value.size());
    mViewStart = std::min(mViewStart, mCaret);
}

void TextField::edited() {
    invalid = false;
    if (onChange) onChange(value);
}

bool TextField::eraseSelection() {
    if (!mSelectAll) return false;
    mSelectAll = false;
    value.clear();
    mCaret = mViewStart = 0;
    return true;
}

void TextField::insert(std::string const& s) {
    eraseSelection();
    std::string const add = s.substr(0, value.size() < 256 ? 256 - value.size() : 0);
    if (add.empty()) return;
    value.insert(mCaret, add);
    mCaret += add.size();
}

void TextField::render(Gui2d& g, float mx, float my) {
    if (!visible) return;
    mStops.clear();
    if (!mFocused && reload && !invalid) {
        value  = reload();
        mCaret = std::min(mCaret, value.size());
    }
    theme::field(g, rect, mFocused, enabled && rect.contains(mx, my), invalid);
    float const inner = rect.w - 8.f;
    float const tx    = rect.x + 4.f;
    float const ty    = theme::textY(g, rect.y, rect.h);
    if (value.empty() && !mFocused) {
        float hx = tx;
        if (searchIcon) {
            theme::searchIcon(g, tx, rect.y + (rect.h - 7.f) / 2.f, theme::kFaint);
            hx += 12.f;
        }
        if (!hint.empty()) g.text(theme::fitEnd(g, hint, inner - (hx - tx)), hx, ty, theme::kFaint, false);
        return;
    }
    // keep the caret in view
    mViewStart = std::min(mViewStart, mCaret);
    while (mViewStart < mCaret && g.textWidth(value.substr(mViewStart, mCaret - mViewStart)) > inner - 2.f) mViewStart = nextChar(value, mViewStart);
    std::string shown = value.substr(mViewStart);
    while (!shown.empty() && g.textWidth(shown) > inner) shown.erase(prevChar(shown, shown.size()));
    if (mFocused && mSelectAll && !shown.empty()) theme::fill(g, {tx, ty - 1.f, g.textWidth(shown), g.lineHeight() + 2.f}, theme::kSelection);
    bool const java = theme::isJava();
    g.text(shown, tx, ty, !enabled ? theme::kOffText : java ? 0xFFE0E0E0 : theme::kText, java);
    for (std::size_t i = 0;; i = nextChar(shown, i)) {
        mStops.emplace_back(mViewStart + i, i == 0 ? 0.f : g.textWidth(shown.substr(0, i)));
        if (i >= shown.size()) break;
    }
    if (mFocused && !mSelectAll && blink()) {
        float const cx = tx + g.textWidth(value.substr(mViewStart, mCaret - mViewStart));
        theme::fill(g, {cx, ty - 0.5f, 2.f * theme::kPx, g.lineHeight() + 1.f}, theme::kText);
    }
}

bool TextField::mouseClicked(float x, float y, MouseButton b) {
    if (!visible || !enabled) return false;
    bool const inside = rect.contains(x, y);
    if (inside && b == MouseButton::Right) {
        value.clear(); // malilib: right click clears the field
        mCaret = mViewStart = 0;
        mSelectAll          = false;
        mFocused            = true;
        edited();
        return true;
    }
    setFocused(inside);
    if (inside) {
        mSelectAll = false;
        // the caret at the character boundary nearest to the click
        if (!mStops.empty()) {
            float const target = x - rect.x - 4.f;
            std::size_t best   = mStops.front().first;
            float       bestD  = std::abs(target);
            for (auto const& [i, sx] : mStops) {
                if (float const d = std::abs(sx - target); d < bestD) {
                    bestD = d;
                    best  = i;
                }
            }
            mCaret = std::min(best, value.size());
        } else {
            mCaret = value.size();
        }
    }
    return inside;
}

bool TextField::mouseScrolled(float x, float y, int dir) {
    if (!visible || !enabled || !onWheel || !rect.contains(x, y)) return false;
    onWheel(dir);
    return true;
}

bool TextField::keyPressed(int vk) {
    if (!mFocused) return false;
    bool const ctrl = input::isCtrlDown();
    if (ctrl) {
        switch (vk) {
        case 'A': mSelectAll = !value.empty(); break;
        case 'C':
            if (mSelectAll) setClipboardText(value);
            break;
        case 'X':
            if (mSelectAll) {
                setClipboardText(value);
                eraseSelection();
                edited();
            }
            break;
        case 'V': {
            std::string const s = singleLine(clipboardText());
            if (!s.empty()) {
                insert(s);
                edited();
            }
            break;
        }
        default: break;
        }
        // nothing else is typed while Ctrl is held
        if (vk != keys::ESCAPE && vk != keys::ENTER) return true;
    }
    switch (vk) {
    case keys::BACKSPACE:
        if (!eraseSelection() && mCaret > 0) {
            std::size_t const p = prevChar(value, mCaret);
            value.erase(p, mCaret - p);
            mCaret = p;
        }
        edited();
        return true;
    case keys::DELETE_:
        if (!eraseSelection() && mCaret < value.size()) value.erase(mCaret, nextChar(value, mCaret) - mCaret);
        edited();
        return true;
    case keys::LEFT:
        mCaret     = mSelectAll ? 0 : prevChar(value, mCaret);
        mSelectAll = false;
        return true;
    case keys::RIGHT:
        mCaret     = mSelectAll ? value.size() : nextChar(value, mCaret);
        mSelectAll = false;
        return true;
    case keys::HOME:
        mCaret     = 0;
        mSelectAll = false;
        return true;
    case keys::END:
        mCaret     = value.size();
        mSelectAll = false;
        return true;
    case keys::ENTER: commit(); return true;
    case keys::ESCAPE:
        invalid = false;
        if (reload) value = reload();
        mCaret     = value.size();
        mSelectAll = false;
        mFocused   = false;
        return true;
    case keys::TAB: return true;
    default: break;
    }
    // Printable keys go on to charTyped(); the rest are swallowed while
    // typing (the key event itself is cancelled by the GUI manager).
    return keys::toChar(vk, false).empty();
}

bool TextField::charTyped(std::string const& s) {
    if (!mFocused) return false;
    insert(s);
    edited();
    return true;
}

// ---- DropDown

namespace {
constexpr float kDropBar = 10.f; // the list's scroll bar
}

int DropDown::shown() const { return std::min(10, static_cast<int>(mEntries.size())); }

void DropDown::render(Gui2d& g, float, float) {
    if (!visible) return;
    Rect const box{rect.x + 1.f, rect.y, rect.w - 2.f, rect.h - 1.f};
    theme::fill(g, box, 0xFFC0C0C0);
    theme::fill(g, theme::inset(box, 1.f), 0xFF101010);
    int const i = mGet ? mGet() : -1;
    g.text(i >= 0 && i < static_cast<int>(mEntries.size()) ? mEntries[static_cast<std::size_t>(i)] : "-", rect.x + 4.f, theme::textY(g, rect.y, rect.h),
           0xFFE0E0E0, false);
    if (!mOpen) theme::icon(g, theme::Icon::ArrowDown, rect.x + rect.w - 16.f, rect.y + 2.f);
}

void DropDown::renderOverlay(Gui2d& g, float mx, float my) {
    if (!mOpen) return;
    int const   n   = shown();
    float const top = rect.y + rect.h;
    theme::fillLarge(g, rect.x, top, rect.x + rect.w, top + static_cast<float>(n) * rect.h + 2.f, 0xFF101010);
    g.outline(rect.x, top, rect.x + rect.w, top + static_cast<float>(n) * rect.h + 2.f, 0xFFE0E0E0);
    float const barX = rect.x + rect.w - kDropBar - 1.f;
    for (int i = 0; i < n; ++i) {
        Rect const row{rect.x + 1.f, top + 1.f + static_cast<float>(i) * rect.h, barX - rect.x - 1.f, rect.h};
        theme::fill(g, row, row.contains(mx, my) ? 0x60FFFFFF : ((mScroll + i) & 1) != 0 ? 0x20FFFFFF : 0x30FFFFFF);
        g.text(mEntries[static_cast<std::size_t>(mScroll + i)], rect.x + 4.f, theme::textY(g, row.y, row.h), 0xFFE0E0E0, false);
    }
    Rect const  track{barX, top + 1.f, kDropBar, static_cast<float>(n) * rect.h};
    float const total = static_cast<float>(std::max<std::size_t>(1, mEntries.size()));
    float const bar   = std::floor((track.h - 2.f) * std::min(1.f, static_cast<float>(n) / total));
    int const   maxS  = std::max(1, static_cast<int>(mEntries.size()) - n);
    theme::scrollBar(g, track, track.y + 1.f + (track.h - 2.f - bar) * static_cast<float>(mScroll) / static_cast<float>(maxS), bar, false);
}

bool DropDown::mouseClicked(float x, float y, MouseButton) {
    if (!visible || !enabled) return false;
    if (!mOpen) {
        if (!rect.contains(x, y)) return false;
        mOpen = true;
        return true;
    }
    float const top = rect.y + rect.h + 1.f;
    int const   i   = y < top ? -1 : static_cast<int>((y - top) / rect.h);
    if (i >= 0 && i < shown() && x >= rect.x && x < rect.x + rect.w) {
        if (x >= rect.x + rect.w - kDropBar - 1.f) return true; // the scroll bar: use the wheel
        if (mSet) mSet(mScroll + i);
    }
    mOpen = false;
    return true;
}

bool DropDown::mouseScrolled(float, float, int dir) {
    if (!mOpen) return false;
    mScroll = std::clamp(mScroll - dir, 0, static_cast<int>(mEntries.size()) - shown());
    return true;
}

bool DropDown::keyPressed(int vk) {
    if (!mOpen) return false;
    if (vk == keys::ESCAPE) mOpen = false;
    return true;
}

// ---- Slider

void Slider::render(Gui2d& g, float mx, float my) {
    if (!visible) return;
    if (mDragging && mSet) mSet(std::clamp((mx - rect.x - theme::kKnobW / 2.f) / std::max(1.f, rect.w - theme::kKnobW), 0.f, 1.f));
    theme::slider(g, rect, mGet ? mGet() : 0.f, mDragging || (enabled && rect.contains(mx, my)));
    if (valueText) {
        std::string const t = valueText();
        g.text(t, std::floor(rect.x + rect.w / 2.f - g.textWidth(t) / 2.f), theme::textY(g, rect.y, rect.h), 0xFFFFFFA0, false);
    }
}

bool Slider::mouseClicked(float x, float y, MouseButton b) {
    if (!visible || !enabled || b != MouseButton::Left || !rect.contains(x, y)) return false;
    mDragging = true;
    if (mSet) mSet(std::clamp((x - rect.x - theme::kKnobW / 2.f) / std::max(1.f, rect.w - theme::kKnobW), 0.f, 1.f));
    return true;
}

bool Slider::mouseReleased(float, float, MouseButton b) {
    if (!mDragging || b != MouseButton::Left) return false;
    mDragging = false;
    return true;
}

bool Slider::mouseScrolled(float x, float y, int dir) {
    if (!visible || !enabled || !onWheel || !rect.contains(x, y)) return false;
    onWheel(dir);
    return true;
}

// ---- Screen

Widget* Screen::modalWidget() const {
    for (auto const& w : widgets) {
        if (w->modal()) return w.get();
    }
    return nullptr;
}

void Screen::layoutWindow() {
    mWindow      = theme::windowRect(width, height);
    if (theme::isJava()) {
        mCloseButton = {};
        return;
    }
    Rect const b = theme::inset(mWindow, 1.f);
    mCloseButton = {b.x + b.w - theme::kPad - theme::kCtlH, b.y + (theme::kHeaderH - 1.f - theme::kCtlH) / 2, theme::kCtlH, theme::kCtlH};
}

void Screen::renderWindow(Gui2d& g, float mx, float my, std::string const& version) {
    theme::drawWindow(g, mWindow, title, version, !modalWidget() && mCloseButton.contains(mx, my));
}

void Screen::render(Gui2d& g, float mx, float my) {
    if (mWindow.w > 0) renderWindow(g, mx, my);
    renderWidgets(g, mx, my);
}

void Screen::renderWidgets(Gui2d& g, float mx, float my, std::string const& extraTip) {
    for (auto& w : widgets) w->render(g, mx, my);
    for (auto& w : widgets) w->renderOverlay(g, mx, my);
    if (mHeld || modalWidget()) return;
    // the tooltip of the top-most hovered widget, at once (Item Scroller)
    std::string tip;
    bool        onWidget = false;
    for (auto it = widgets.rbegin(); it != widgets.rend(); ++it) {
        if ((*it)->visible && (*it)->rect.contains(mx, my)) {
            tip      = (*it)->hoverText();
            onWidget = true;
            break;
        }
    }
    if (!onWidget && mCloseButton.contains(mx, my)) tip = tr("minihud.gui.label.close_hint");
    else if (!onWidget) tip = extraTip;
    if (!tip.empty()) theme::tooltip(g, width, height, mx, my, tip);
}

bool Screen::mouseClicked(float x, float y, MouseButton b) {
    mHeld = true;
    if (Widget* m = modalWidget()) return m->mouseClicked(x, y, b);
    if (b == MouseButton::Left && mCloseButton.contains(x, y)) {
        GuiManager::get().back();
        return true;
    }
    bool handled = false;
    // Copy: an action may rebuild the widget list.
    std::vector<Widget*> list;
    for (auto& w : widgets) list.push_back(w.get());
    for (auto* w : list) {
        if (!handled && w->mouseClicked(x, y, b)) {
            handled = true;
            if (needsInit) break;
        } else if (w->focused() && !w->rect.contains(x, y)) {
            w->setFocused(false);
        }
    }
    return handled;
}

bool Screen::mouseReleased(float x, float y, MouseButton b) {
    mHeld        = false;
    bool handled = false;
    std::vector<Widget*> list;
    for (auto& w : widgets) list.push_back(w.get());
    for (auto* w : list) {
        if (w->mouseReleased(x, y, b)) {
            handled = true;
            if (needsInit) break; // the widgets are rebuilt
        }
    }
    return handled;
}

bool Screen::mouseScrolled(float x, float y, float delta) {
    int const dir = delta > 0 ? 1 : -1;
    if (Widget* m = modalWidget()) {
        m->mouseScrolled(x, y, dir);
        return true;
    }
    for (auto it = widgets.rbegin(); it != widgets.rend(); ++it) {
        if ((*it)->mouseScrolled(x, y, dir)) return true;
    }
    return false;
}

bool Screen::keyPressed(int vk) {
    if (Widget* m = modalWidget()) {
        m->keyPressed(vk);
        return true;
    }
    for (auto& w : widgets) {
        if (w->focused() && w->keyPressed(vk)) return true;
    }
    if (vk == keys::ESCAPE) {
        GuiManager::get().back();
        return true;
    }
    return false;
}

bool Screen::keyReleased(int vk) {
    if (Widget* m = modalWidget()) {
        m->keyReleased(vk);
        return true;
    }
    for (auto& w : widgets) {
        if (w->focused() && w->keyReleased(vk)) return true;
    }
    return false;
}

bool Screen::charTyped(std::string const& s) {
    if (modalWidget()) return true;
    for (auto& w : widgets) {
        if (w->focused() && w->charTyped(s)) return true;
    }
    return false;
}

} // namespace minihud::gui
