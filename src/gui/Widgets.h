// SPDX-License-Identifier: LGPL-3.0-only
// A small widget set for MiniHUD's screens (the malilib BaseScreen /
// GenericButton / BaseTextFieldWidget equivalents), drawn and behaving like
// the config screen of Item Scroller for LeviLamina: buttons act when
// pressed, the tooltip of the hovered element shows at once (not while a
// mouse button is held), the wheel over a value changes it.
#pragma once

#include "gui/Theme.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace minihud::gui {

class Gui2d;

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    [[nodiscard]] bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

inline constexpr std::uint32_t kWhite  = 0xFFFFFFFF;
inline constexpr std::uint32_t kGray   = 0xFFA0A0A0;
inline constexpr std::uint32_t kYellow = 0xFFFFFF55;

enum class MouseButton { Left = 0, Right = 1, Middle = 2 };

class Widget {
public:
    virtual ~Widget() = default;
    virtual void render(Gui2d& g, float mx, float my) = 0;
    // Drawn after every widget (a dialog over the screen).
    virtual void renderOverlay(Gui2d&, float, float) {}
    virtual bool mouseClicked(float, float, MouseButton) { return false; }
    virtual bool mouseReleased(float, float, MouseButton) { return false; }
    // +1 / -1 over the widget; true when used (the list does not scroll then).
    virtual bool mouseScrolled(float, float, int) { return false; }
    virtual bool keyPressed(int) { return false; }
    virtual bool keyReleased(int) { return false; }
    virtual bool charTyped(std::string const&) { return false; }
    [[nodiscard]] virtual bool focused() const { return false; }
    virtual void               setFocused(bool) {}
    // A dialog that takes all input while it is open.
    [[nodiscard]] virtual bool modal() const { return false; }
    // Paragraphs separated by '\n'; the first is drawn white, the rest dim.
    [[nodiscard]] virtual std::string hoverText() const { return mHover; }

    Rect        rect;
    bool        visible = true;
    bool        enabled = true;
    std::string mHover;
};

class Button : public Widget {
public:
    using Action = std::function<void(MouseButton)>;
    Button(Rect r, std::string label, Action action);

    void render(Gui2d& g, float mx, float my) override;
    bool mouseClicked(float x, float y, MouseButton b) override;

    std::string                  label;
    std::function<std::string()> labelSupplier; // re-evaluated each frame when set
    Action                       action;
    std::uint32_t                textColor = 0; // 0: the style's color
    theme::ButtonStyle           style     = theme::ButtonStyle::Gray;
    bool                         selected  = false; // a selected tab (green)
};

// An on/off switch (WorldAtlas' look) at the left of its rectangle, with
// "On" / "Off" after it (Item Scroller); the whole rectangle is clickable.
class Switch : public Widget {
public:
    Switch(Rect r, std::function<bool()> get, std::function<void()> toggle) : mGet(std::move(get)), mToggle(std::move(toggle)) { rect = r; }
    void render(Gui2d& g, float mx, float my) override;
    bool mouseClicked(float x, float y, MouseButton b) override;

    bool showState = true; // the "On" / "Off" text
    // The width of the switch with its state text, for laying out a row.
    [[nodiscard]] static float layoutWidth();

private:
    std::function<bool()> mGet;
    std::function<void()> mToggle;
};

// A text line, cut with "..." when it is wider than its rectangle.
class Label : public Widget {
public:
    Label(Rect r, std::string text, std::uint32_t color = kWhite) : text(std::move(text)), color(color) { rect = r; }
    void render(Gui2d& g, float mx, float my) override;

    std::string   text;
    std::uint32_t color;
};

// A one line text field: click to place the caret, Left / Right / Home /
// End, Backspace / Delete, Ctrl+A / C / X / V, Enter commits, Escape
// restores the value. Right click clears it (malilib).
class TextField : public Widget {
public:
    TextField(Rect r, std::string value);

    void render(Gui2d& g, float mx, float my) override;
    bool mouseClicked(float x, float y, MouseButton b) override;
    bool mouseScrolled(float x, float y, int dir) override;
    bool keyPressed(int vk) override;
    bool charTyped(std::string const& s) override;
    [[nodiscard]] bool focused() const override { return mFocused; }
    void               setFocused(bool f) override;
    // Focus without committing, the caret at `caret` (after a re-layout).
    void                      focusAt(std::size_t caret);
    [[nodiscard]] std::size_t caret() const { return mCaret; }

    std::string                             value;
    std::string                             hint;               // shown dim while empty
    bool                                    searchIcon = false; // a magnifier before the hint
    bool                                    invalid    = false;
    // Called with the text when Enter is pressed or focus is lost; returns
    // false when the value is rejected (shown red).
    std::function<bool(std::string const&)> onCommit;
    // Called after each edit (live search).
    std::function<void(std::string const&)> onChange;
    std::function<std::string()>            reload;  // fetches the current value when not focused
    std::function<void(int)>                onWheel; // the wheel over the field (+1 / -1)

private:
    void commit();
    void edited();
    void insert(std::string const& s);
    bool eraseSelection();

    bool        mFocused   = false;
    bool        mSelectAll = false;
    std::size_t mCaret     = 0;       // byte offset, on a character boundary
    std::size_t mViewStart = 0;       // first shown byte
    // the character boundaries of the last frame's shown text (byte offset,
    // x from the text start), for click positions
    std::vector<std::pair<std::size_t, float>> mStops;
};

// malilib WidgetDropDownList (Java style): a box with the chosen entry that
// opens the list of all entries below it.
class DropDown : public Widget {
public:
    DropDown(Rect r, std::vector<std::string> entries, std::function<int()> get, std::function<void(int)> set)
    : mEntries(std::move(entries)),
      mGet(std::move(get)),
      mSet(std::move(set)) {
        rect = r;
    }
    void render(Gui2d& g, float mx, float my) override;
    void renderOverlay(Gui2d& g, float mx, float my) override;
    bool mouseClicked(float x, float y, MouseButton b) override;
    bool mouseScrolled(float x, float y, int dir) override;
    bool keyPressed(int vk) override;
    [[nodiscard]] bool modal() const override { return mOpen; }

private:
    [[nodiscard]] int shown() const;

    std::vector<std::string> mEntries;
    std::function<int()>     mGet;
    std::function<void(int)> mSet;
    bool                     mOpen   = false;
    int                      mScroll = 0;
};

// A slider (Item Scroller): drag the knob or use the wheel.
class Slider : public Widget {
public:
    Slider(Rect r, std::function<float()> get, std::function<void(float)> set) : mGet(std::move(get)), mSet(std::move(set)) { rect = r; }
    void render(Gui2d& g, float mx, float my) override;
    bool mouseClicked(float x, float y, MouseButton b) override;
    bool mouseReleased(float x, float y, MouseButton b) override;
    bool mouseScrolled(float x, float y, int dir) override;

    std::function<void(int)>     onWheel;
    std::function<std::string()> valueText; // drawn over the slider (Java style)

private:
    std::function<float()>     mGet;
    std::function<void(float)> mSet;
    bool                       mDragging = false;
};

class Screen {
public:
    virtual ~Screen() = default;
    virtual void init() = 0;
    virtual void render(Gui2d& g, float mx, float my);
    virtual bool mouseClicked(float x, float y, MouseButton b);
    virtual bool mouseReleased(float x, float y, MouseButton b);
    virtual bool mouseScrolled(float x, float y, float delta);
    virtual bool keyPressed(int vk);
    virtual bool keyReleased(int vk);
    virtual bool charTyped(std::string const& s);
    virtual void onClose() {}

    template <class T, class... A>
    T& add(A&&... args) {
        auto  w   = std::make_unique<T>(std::forward<A>(args)...);
        auto& ref = *w;
        widgets.push_back(std::move(w));
        return ref;
    }
    void clearWidgets() { widgets.clear(); }
    // Rebuilds the widgets on the next frame (after a value changed the layout).
    void requestInit() { needsInit = true; }
    // The widget with a dialog open, if any.
    [[nodiscard]] Widget* modalWidget() const;

    float width = 0, height = 0;

    std::string                          title;
    std::vector<std::unique_ptr<Widget>> widgets;
    bool                                 needsInit = true;

protected:
    // The widgets, their dialogs and the tooltip of the hovered widget, or
    // `extraTip` when no widget is hovered (subclasses draw their
    // background first).
    void renderWidgets(Gui2d& g, float mx, float my, std::string const& extraTip = {});
    // The standard window: its rectangle, drawn by renderWindow.
    Rect mWindow{};
    Rect mCloseButton{};
    void layoutWindow();
    void renderWindow(Gui2d& g, float mx, float my, std::string const& version = {});
    bool mHeld = false; // a mouse button is down
};

} // namespace minihud::gui
