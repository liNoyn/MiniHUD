// SPDX-License-Identifier: LGPL-3.0-only
// Port of minihud.gui.ConfigScreen (maruohon/minihud, LGPL-3.0) on top of
// the malilib BaseConfigScreen layout: tab buttons, a search field, a
// scrolling list of options (name, value controls, reset).
#pragma once

#include <string>

#include "gui/Widgets.h"
#include "input/KeyBind.h"

namespace minihud::gui {

class TextField;

class ConfigScreen : public Screen {
public:
    ConfigScreen();
    void init() override;
    void render(Gui2d& g, float mx, float my) override;
    bool mouseClicked(float x, float y, MouseButton b) override;
    bool mouseReleased(float x, float y, MouseButton b) override;
    bool mouseScrolled(float x, float y, float delta) override;
    bool keyPressed(int vk) override;
    bool charTyped(std::string const& s) override;
    void onClose() override;

private:
    void setTab(std::size_t tab);
    void addSearchField(Rect r);
    void setSearchOpen(bool open);
    void scrollTo(int row);

    Rect        mList{};      // the list area
    float       mRowW       = 0;
    int         mVisibleRows = 0;
    int         mRowCount    = 0;
    Rect        mTrack{};     // the scroll bar track (w 0: none)
    float       mThumbY = 0, mThumbH = 0;
    bool        mDragging   = false;
    float       mDragOffset = 0;
    std::string mSearch;
    bool        mSearchFocused = false; // kept across the re-layouts while typing
    std::size_t mSearchCaret   = 0;
    std::string mLangCode; // the language the screen was laid out in
    TextField*  mSearchField   = nullptr;
    // the search field opens with the magnifier button, with a
    // key bind button that filters by hotkey (malilib WidgetSearchBarConfigs)
    bool        mSearchOpen = false;
    KeyBind     mSearchKeys;
};

// malilib's tab buttons, wrapping onto more lines; returns the
// y of the last line.
float addTabs(Screen& screen, std::size_t selected);

void openConfigScreen();

} // namespace minihud::gui
