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

float rowStep() { return theme::kRowH + theme::kRowGap; }

bool matches(config::ConfigOption const& o, std::string const& needle) {
    return str::toLower(str::stripFormatting(o.getDisplayName())).find(needle) != std::string::npos
        || str::toLower(o.getName()).find(needle) != std::string::npos;
}

KeyBind const* keyBindOf(ConfigRow const& r) {
    if (r.hotkey) return &r.hotkey->getKeyBind();
    if (r.option->kind() == config::Kind::Hotkey) return &static_cast<config::HotkeyConfig*>(r.option)->getKeyBind();
    if (r.option->kind() == config::Kind::HotkeyedBoolean) return &static_cast<config::HotkeyedBooleanConfig*>(r.option)->getKeyBind();
    return nullptr;
}

// GuiConfigs.getConfigWidth() of MiniHUD (malilib's 204 by default)
float javaConfigWidth(std::string const& tabKey) {
    if (tabKey.ends_with(".generic")) return 200.f;
    if (tabKey.ends_with(".colors")) return 100.f;
    if (tabKey.ends_with(".generic_hotkeys")) return 204.f;
    return 260.f;
}

KeyBindSettings searchKeySettings() {
    KeyBindSettings s;
    s.context        = KeyContext::ANY;
    s.activateOn     = KeyAction::BOTH;
    s.allowExtraKeys = true;
    s.orderSensitive = false;
    s.cancel         = false;
    return s;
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

ConfigScreen::ConfigScreen() : mSearchKeys("", searchKeySettings()) { title = "MiniHUD"; }

void openConfigScreen() { GuiManager::get().open(std::make_unique<ConfigScreen>()); }

void ConfigScreen::setTab(std::size_t tab) {
    auto const& tabs = configTabs();
    if (tab >= tabs.size()) return;
    if (tabs[tab].shapes) {
        if (theme::isJava()) GuiManager::get().replace(std::make_unique<ShapeManagerScreen>());
        else openShapeManager();
        return;
    }
    gTab    = tab;
    gScroll = 0;
    mSearch.clear(); // the search applies to the tab it was typed in
    mSearchFocused = false;
    requestInit();
}

float addJavaTabs(Screen& screen, std::size_t selected) {
    auto const& tabs = configTabs();
    float       x = 10.f, y = 26.f;
    for (std::size_t i = 0; i < tabs.size(); ++i) {
        std::string label = tr(tabs[i].titleKey);
        float const w     = std::ceil(layoutTextWidth(label)) + theme::kButtonPad;
        if (x >= screen.width - w - 10.f) {
            x = 10.f;
            y += 22.f;
        }
        auto& b    = screen.add<Button>(Rect{x, y, w, 20.f}, std::move(label), [i](MouseButton) {
            if (configTabs()[i].shapes) {
                GuiManager::get().replace(std::make_unique<ShapeManagerScreen>());
                return;
            }
            gTab    = i;
            gScroll = 0;
            GuiManager::get().replace(std::make_unique<ConfigScreen>());
        });
        b.selected = i == selected;
        b.enabled  = i != selected;
        x += w + 2.f;
    }
    return y;
}

void ConfigScreen::setSearchOpen(bool open) {
    mSearchOpen    = open;
    mSearchFocused = open;
    mSearchCaret   = mSearch.size();
    gScroll        = 0;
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
    mSearchField = nullptr;
    title        = isJava() ? "MiniHUD Configs -" : "MiniHUD";
    if (isJava()) {
        initJava();
        return;
    }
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
    addSearchField({body.x + kPad, y, body.w - 2 * kPad, kCtlH + 1.f});
    mSearchField->hint       = tr("malilib.gui.label.search_hint");
    mSearchField->searchIcon = true;
    y += kCtlH + 1.f + kPad;

    mSeparatorY = y - kPad / 2 - 0.5f;
    mList       = {body.x + kPad, y + kPad / 2, body.w - 2 * kPad, body.y + body.h - kPad - (y + kPad / 2)};

    auto const rows = filtered(tabs[gTab], mSearch);
    mRowCount       = static_cast<int>(rows.size());
    // whole rows; the last one may go without its gap
    mVisibleRows = std::max(1, static_cast<int>((mList.h + kRowGap) / rowStep()));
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
        Rect const            row{mList.x, mList.y + static_cast<float>(i) * rowStep(), mRowW, kRowH};
        float const           bandH = row.h - 1.f; // above the row's lip
        auto& label  = add<Label>(Rect{row.x + kPad, row.y, ctlX - row.x - 2 * kPad, bandH}, opt.getDisplayName(), kText);
        label.mHover = rowTip(r);

        Rect const  rb{row.x + row.w - kPad - resetW, row.y + (bandH - kCtlH) / 2, resetW, kCtlH};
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

void ConfigScreen::addSearchField(Rect r) {
    auto& search    = add<TextField>(r, mSearch);
    search.onChange = [this, &search](std::string const& s) {
        mSearch        = s;
        mSearchCaret   = search.caret();
        mSearchFocused = true;
        gScroll        = 0;
        requestInit();
    };
    search.onCommit = [](std::string const&) { return true; };
    if (mSearchFocused) search.focusAt(mSearchCaret);
    mSearchField = &search;
}

namespace {
class SearchIcon : public Widget {
public:
    SearchIcon(Rect r, std::function<void()> click) : mClick(std::move(click)) { rect = r; }
    void render(Gui2d& g, float, float) override { theme::icon(g, theme::Icon::Search, rect.x, rect.y); }
    bool mouseClicked(float x, float y, MouseButton) override {
        if (!rect.contains(x, y)) return false;
        mClick();
        return true;
    }

private:
    std::function<void()> mClick;
};
} // namespace

// The positions of malilib's GuiConfigsBase, WidgetListConfigOptions and
// WidgetSearchBarConfigs and of MiniHUD's GuiConfigs.
void ConfigScreen::initJava() {
    using namespace theme;
    ConfigTab const& tab   = configTabs()[gTab];
    float const      listX = 10.f, listY = addJavaTabs(*this, gTab) + 24.f;
    float const      listW = width - 20.f, listH = height - listY - 30.f;

    // the search bar: closed, only its icon
    bool const  keySearch = !tab.titleKey.ends_with(".colors");
    float const sx = listX + 2.f, sy = listY + 4.f, sw = listW - 14.f;
    float const fieldY = keySearch ? sy + 3.f : sy;
    add<SearchIcon>(Rect{sx + 2.f, fieldY + 1.f, 12.f, 12.f}, [this] { setSearchOpen(!mSearchOpen); });
    if (mSearchOpen) {
        addSearchField({sx + 18.f, fieldY, (keySearch ? sw - 160.f : sw) - 19.f, 14.f});
        if (keySearch) {
            auto& b = add<KeyBindButton>(Rect{sx + sw - 150.f, sy, 140.f, 20.f}, mSearchKeys, [this] {
                gScroll = 0;
                requestInit();
            });
            b.showConflicts = false;
        }
    }
    float const offset = keySearch ? 23.f : 17.f;

    auto rows = filtered(tab, mSearchOpen ? mSearch : std::string{});
    if (mSearchOpen && keySearch && !mSearchKeys.keys().empty()) {
        std::erase_if(rows, [this](ConfigRow const& r) {
            KeyBind const* k = keyBindOf(r);
            return !k || !k->overlaps(mSearchKeys);
        });
    }
    mList        = {listX + 2.f, listY + 4.f + offset, listW - 14.f, listH - 4.f - offset};
    mRowW        = mList.w;
    mRowCount    = static_cast<int>(rows.size());
    mVisibleRows = std::max(1, static_cast<int>(mList.h / kRowH));
    gScroll      = std::clamp(gScroll, 0, std::max(0, mRowCount - mVisibleRows));
    mTrack       = {listX + listW - 9.f, mList.y, kScrollbar, listH - offset - 8.f};

    float labelW = 0.f;
    for (auto const& r : rows) labelW = std::max(labelW, layoutTextWidth(r.option->getDisplayName()));
    float const configW = javaConfigWidth(tab.titleKey);
    labelW              = std::ceil(std::max(60.f, std::min(labelW, mList.w - configW - resetButtonWidth() - 14.f)));
    for (int i = 0; i < mVisibleRows && gScroll + i < mRowCount; ++i) {
        ConfigRow const&  r     = rows[static_cast<std::size_t>(gScroll + i)];
        float const       y     = mList.y + static_cast<float>(i) * kRowH + 1.f;
        auto&             label = add<Label>(Rect{mList.x, y, labelW, kCtlH}, r.option->getDisplayName(), kText);
        std::string const tip   = rowTip(r);
        auto const        nl    = tip.find('\n'); // malilib: the comment only
        label.mHover            = nl == std::string::npos ? std::string{} : tip.substr(nl + 1);
        addJavaConfigRow(*this, *r.option, r.hotkey, mList.x + labelW + 10.f, y, configW);
    }
}

void ConfigScreen::render(Gui2d& g, float mx, float my) {
    using namespace theme;
    renderWindow(g, mx, my, isJava() ? MINIHUD_VERSION : "v" MINIHUD_VERSION);
    Rect const body = inset(mWindow, 1.f);
    if (!isJava()) fill(g, {body.x, mSeparatorY, body.w, 1.f}, kEdge);

    int const shown = std::min(mVisibleRows, mRowCount - gScroll);
    for (int i = 0; i < shown && !isJava(); ++i) {
        Rect const row{mList.x, mList.y + static_cast<float>(i) * rowStep(), mRowW, kRowH};
        bool const hot = !modalWidget() && row.contains(mx, my);
        drawRow(g, row, hot);
    }
    if (mRowCount == 0) g.text(tr("minihud.gui.label.no_matches"), mList.x + kPad, mList.y + kPad, kTextDim, false);

    // the scroll bar (whole rows)
    if (mTrack.w > 0) {
        int const maxScroll = std::max(1, mRowCount - mVisibleRows);
        if (mDragging) {
            float const t = std::clamp((my - mDragOffset - mTrack.y - kPx) / std::max(1.f, mTrack.h - 2 * kPx - mThumbH), 0.f, 1.f);
            scrollTo(static_cast<int>(std::lround(t * static_cast<float>(maxScroll))));
        }
        float const frac = std::clamp(static_cast<float>(mVisibleRows) / static_cast<float>(std::max(1, mRowCount)), 0.05f, 1.f);
        mThumbH          = std::max(12.f, (mTrack.h - 2 * kPx) * frac);
        mThumbY          = mTrack.y + kPx + (mTrack.h - 2 * kPx - mThumbH) * static_cast<float>(gScroll) / static_cast<float>(maxScroll);
        scrollBar(g, mTrack, mThumbY, mThumbH, mDragging || (!modalWidget() && mTrack.contains(mx, my)));
    }

    renderWidgets(g, mx, my);
    if (mSearchField) mSearchFocused = mSearchField->focused();
    // lay the screen out again in the new language when it was switched
    if (Lang::get().code() != mLangCode) requestInit();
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
    int const step = theme::isJava() ? 3 : 1;
    scrollTo(gScroll + (delta > 0 ? -step : step));
    return true;
}

bool ConfigScreen::keyPressed(int vk) {
    // malilib: Escape closes the search bar first
    if (theme::isJava() && mSearchOpen && !modalWidget() && vk == keys::ESCAPE) {
        setSearchOpen(false);
        return true;
    }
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
    if (theme::isJava() && !mSearchOpen) {
        mSearch.clear();
        mSearchOpen = true;
    }
    mSearch += s;
    mSearchCaret   = mSearch.size();
    mSearchFocused = true;
    gScroll        = 0;
    requestInit();
    return true;
}

void ConfigScreen::onClose() { config::save(); }

} // namespace minihud::gui
