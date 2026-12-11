// SPDX-License-Identifier: LGPL-3.0-only
// The layout follows Item Scroller's config screen (src/Overlay.cpp
// drawWindow / drawList / optionRow; LGPL-3.0, the same author).
#include "gui/ConfigScreen.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "config/ConfigStorage.h"
#include "config/Configs.h"
#include "config/Options.h"
#include "gui/ConfigTabs.h"
#include "gui/ConfigWidgets.h"
#include "gui/Gui2d.h"
#include "gui/GuiManager.h"
#include "gui/ShapeScreens.h"
#include "gui/Theme.h"
#include "input/InputHandler.h"
#include "input/KeyCodes.h"
#include "util/Lang.h"
#include "util/StringUtils.h"

namespace minihud::gui {

namespace {

// Remembered between openings, like malilib's per-mod tab memory. MiniHUD
// opens on the Info Lines tab by default.
std::size_t gTab    = 3;
int         gScroll = 0;

constexpr float kRowStep = theme::kRowH + theme::kRowGap;

bool matches(config::ConfigOption const& o, std::string const& needle) {
    return str::toLower(str::stripFormatting(o.getDisplayName())).find(needle) != std::string::npos
        || str::toLower(o.getName()).find(needle) != std::string::npos;
}

std::vector<ConfigRow> filtered(ConfigTab const& tab, std::string const& search) {
    if (search.empty()) return tab.rows;
    std::string const      needle = str::toLower(search);
    std::vector<ConfigRow> out;
    for (auto const& r : tab.rows) {
        // "modified" lists the changed options (Item Scroller)
        bool const modified = r.option->isModified() || (r.hotkey && r.hotkey->isModified());
        if (matches(*r.option, needle) || (r.hotkey && matches(*r.hotkey, needle)) || (needle == "modified" && modified)) out.push_back(r);
    }
    return out;
}

std::string rowTip(ConfigRow const& r) {
    std::string tip = str::stripFormatting(r.option->getDisplayName()) + "  (" + r.option->getName() + ")";
    if (std::string c = r.option->getComment(); !c.empty()) {
        // some translations keep Java's escaped line breaks
        for (std::size_t p; (p = c.find("\\n")) != std::string::npos;) c.replace(p, 2, "\n");
        tip += "\n" + c;
    }
    return tip;
}

} // namespace

ConfigScreen::ConfigScreen() { title = "MiniHUD"; }

void openConfigScreen() { GuiManager::get().open(std::make_unique<ConfigScreen>()); }

void ConfigScreen::setTab(std::size_t tab) {
    auto const& tabs = configTabs();
    if (tab >= tabs.size()) return;
    if (tabs[tab].shapes) {
        openShapeManager();
        return;
    }
    gTab    = tab;
    gScroll = 0;
    mSearch.clear(); // the search applies to the tab it was typed in
    mSearchFocused = false;
    requestInit();
}

void ConfigScreen::scrollTo(int row) {
    int const clamped = std::clamp(row, 0, std::max(0, mRowCount - mVisibleRows));
    if (clamped == gScroll) return;
    gScroll = clamped;
    requestInit();
}

void ConfigScreen::init() {
    using namespace theme;
    mLangCode = Lang::get().code();
    auto const& tabs = configTabs();
    if (gTab >= tabs.size() || tabs[gTab].shapes) gTab = 0;

    layoutWindow();
    Rect const body = inset(mWindow, 1.f);

    // tabs (they wrap onto more lines when the window is narrow)
    float       x = body.x + kPad, y = body.y + kHeaderH + kPad;
    float const right = body.x + body.w - kPad;
    for (std::size_t i = 0; i < tabs.size(); ++i) {
        std::string label = tr(tabs[i].titleKey);
        float const bw    = layoutTextWidth(label) + 14.f;
        if (x + bw > right && x > body.x + kPad) {
            x = body.x + kPad;
            y += kTabH + kGap;
        }
        auto& b    = add<Button>(Rect{x, y, bw, kTabH}, std::move(label), [this, i](MouseButton mb) {
            if (mb == MouseButton::Left) setTab(i);
        });
        b.selected = i == gTab;
        x += bw + kGap;
    }
    y += kTabH + kPad;

    // search: the list follows it as it is typed
    auto& search      = add<TextField>(Rect{body.x + kPad, y, body.w - 2 * kPad, kCtlH + 1.f}, mSearch);
    search.hint       = tr("malilib.gui.label.search_hint");
    search.searchIcon = true;
    search.onChange   = [this, &search](std::string const& s) {
        mSearch        = s;
        mSearchCaret   = search.caret();
        mSearchFocused = true;
        gScroll        = 0;
        requestInit();
    };
    search.onCommit = [](std::string const&) { return true; };
    if (mSearchFocused) search.focusAt(mSearchCaret);
    mSearchField = &search;
    y += kCtlH + 1.f + kPad;

    mSeparatorY = y - kPad / 2 - 0.5f;
    mList       = {body.x + kPad, y + kPad / 2, body.w - 2 * kPad, body.y + body.h - kPad - (y + kPad / 2)};

    auto const rows = filtered(tabs[gTab], mSearch);
    mRowCount       = static_cast<int>(rows.size());
    // whole rows; the last one may go without its gap
    mVisibleRows = std::max(1, static_cast<int>((mList.h + kRowGap) / kRowStep));
    gScroll      = std::clamp(gScroll, 0, std::max(0, mRowCount - mVisibleRows));
    bool const bar = mRowCount > mVisibleRows;
    mRowW          = mList.w - (bar ? kScrollbar + kGap : 0.f);
    mTrack         = bar ? Rect{mList.x + mList.w - kScrollbar, mList.y, kScrollbar, mList.h} : Rect{};

    // the value column starts after the longest name, as in malilib
    float labelW = 0.f;
    for (auto const& r : rows) labelW = std::max(labelW, layoutTextWidth(r.option->getDisplayName()));
    float const ctlX  = mList.x + std::clamp(labelW + 2 * kPad + 6.f, 80.f, mRowW * 0.48f);
    float const resetW = resetButtonWidth();

    for (int i = 0; i < mVisibleRows && gScroll + i < mRowCount; ++i) {
        ConfigRow const&      r   = rows[static_cast<std::size_t>(gScroll + i)];
        config::ConfigOption& opt = *r.option;
        Rect const            row{mList.x, mList.y + static_cast<float>(i) * kRowStep, mRowW, kRowH};
        float const           bandH = row.h - 1.f; // above the row's lip
        auto& label  = add<Label>(Rect{row.x + kPad, row.y, ctlX - row.x - 2 * kPad, bandH}, opt.getDisplayName(), kText);
        label.mHover = rowTip(r);

        Rect const rb{row.x + row.w - kPad - resetW, row.y + (bandH - kCtlH) / 2, resetW, kCtlH};
        float const avail = std::max(30.f, rb.x - kGap * 2 - ctlX);
        if (r.hotkey) {
            auto& toggle = static_cast<config::BooleanConfig&>(opt);
            auto& hotkey = *r.hotkey;
            addToggleHotkeyEditor(*this, toggle, hotkey, ctlX, row.y, bandH, avail);
            addResetButton(*this, rb, [&toggle, &hotkey] { return toggle.isModified() || hotkey.isModified(); }, [&toggle, &hotkey] {
                toggle.resetToDefault();
                hotkey.resetToDefault();
            });
        } else {
            addConfigEditor(*this, opt, ctlX, row.y, bandH, avail);
            addResetButton(*this, rb, [&opt] { return opt.isModified(); }, [&opt] { opt.resetToDefault(); });
        }
    }
}

void ConfigScreen::render(Gui2d& g, float mx, float my) {
    using namespace theme;
    renderWindow(g, mx, my, "v" MINIHUD_VERSION);
    Rect const body = inset(mWindow, 1.f);
    fill(g, {body.x, mSeparatorY, body.w, 1.f}, kEdge);

    // the rows: raised dark bars
    int const shown = std::min(mVisibleRows, mRowCount - gScroll);
    for (int i = 0; i < shown; ++i) {
        Rect const row{mList.x, mList.y + static_cast<float>(i) * kRowStep, mRowW, kRowH};
        bool const hot = !modalWidget() && row.contains(mx, my);
        fill(g, row, kEdge);
        Rect const in = inset(row, kPx);
        fill(g, {in.x, in.y + in.h - 1.f, in.w, 1.f}, kRowSide);
        fill(g, {in.x, in.y, in.w, in.h - 1.f}, hot ? kRowHover : kRow);
    }
    if (mRowCount == 0) g.text(tr("minihud.gui.label.no_matches"), mList.x + kPad, mList.y + kPad, kTextDim, false);

    // the scroll bar (whole rows)
    if (mTrack.w > 0) {
        int const maxScroll = std::max(1, mRowCount - mVisibleRows);
        if (mDragging) {
            float const t = std::clamp((my - mDragOffset - mTrack.y - kPx) / std::max(1.f, mTrack.h - 2 * kPx - mThumbH), 0.f, 1.f);
            scrollTo(static_cast<int>(std::lround(t * static_cast<float>(maxScroll))));
        }
        float const frac = std::clamp(static_cast<float>(mVisibleRows) / static_cast<float>(mRowCount), 0.05f, 1.f);
        mThumbH          = std::max(12.f, (mTrack.h - 2 * kPx) * frac);
        mThumbY          = mTrack.y + kPx + (mTrack.h - 2 * kPx - mThumbH) * static_cast<float>(gScroll) / static_cast<float>(maxScroll);
        scrollBar(g, mTrack, mThumbY, mThumbH, mDragging || (!modalWidget() && mTrack.contains(mx, my)));
    }

    renderWidgets(g, mx, my);
    if (mSearchField) mSearchFocused = mSearchField->focused();
    // lay the screen out again once the names were measured with the real font
    // and in the new language when it was switched
    if (takeTextWidthsChanged() || Lang::get().code() != mLangCode) requestInit();
}

bool ConfigScreen::mouseClicked(float x, float y, MouseButton b) {
    if (!modalWidget() && b == MouseButton::Left && mTrack.w > 0 && mTrack.contains(x, y)) {
        mHeld = true;
        // on the thumb: keep the grab point; elsewhere: center the thumb there
        mDragOffset = y >= mThumbY && y < mThumbY + mThumbH ? y - mThumbY : mThumbH / 2;
        mDragging   = true;
        return true;
    }
    return Screen::mouseClicked(x, y, b);
}

bool ConfigScreen::mouseReleased(float x, float y, MouseButton b) {
    if (b == MouseButton::Left) mDragging = false;
    return Screen::mouseReleased(x, y, b);
}

bool ConfigScreen::mouseScrolled(float x, float y, float delta) {
    if (Screen::mouseScrolled(x, y, delta)) return true;
    scrollTo(gScroll + (delta > 0 ? -1 : 1));
    return true;
}

bool ConfigScreen::keyPressed(int vk) {
    if (Screen::keyPressed(vk)) return true;
    if (vk == keys::TAB) { // the next tab (Shift: the previous one), skipping Shapes
        auto const& tabs = configTabs();
        std::size_t t    = gTab;
        for (std::size_t n = 0; n < tabs.size(); ++n) {
            t = (t + (input::isShiftDown() ? tabs.size() - 1 : 1)) % tabs.size();
            if (!tabs[t].shapes) break;
        }
        setTab(t);
        return true;
    }
    return false;
}

bool ConfigScreen::charTyped(std::string const& s) {
    if (Screen::charTyped(s)) return true;
    // typing anywhere searches (Item Scroller)
    if (s.empty() || s == " " || input::isCtrlDown()) return false;
    mSearch += s;
    mSearchCaret   = mSearch.size();
    mSearchFocused = true;
    gScroll        = 0;
    requestInit();
    return true;
}

void ConfigScreen::onClose() { config::save(); }

} // namespace minihud::gui
