// SPDX-License-Identifier: LGPL-3.0-only
#include "gui/ShapeScreens.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

#include "config/Configs.h"
#include "config/Toggles.h"
#include "data/DataStorage.h"
#include "gui/ConfigScreen.h"
#include "gui/ConfigTabs.h"
#include "gui/ConfigWidgets.h"
#include "gui/Gui2d.h"
#include "gui/GuiManager.h"
#include "render/OverlayRenderer.h"
#include "render/WorldRenderer.h"
#include "shape/ShapeManager.h"
#include "util/Color.h"
#include "util/Lang.h"
#include "util/StringUtils.h"

namespace minihud::gui {

namespace {

float        rowH() { return theme::kRowH + theme::kRowGap; }
float const& kH = theme::kCtlH; // control height (of the style in use)

shape::ShapeType gNewShapeType = shape::ShapeType::CIRCLE;

void dirty() { data::DataStorage::get().markWorldDataDirty(); }

std::string num(double v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", v);
    return buf;
}

std::optional<double> parseDouble(std::string const& s) {
    try {
        std::size_t idx = 0;
        double      v   = std::stod(s, &idx);
        if (idx != str::trim(s).size() && idx != s.size()) return std::nullopt;
        return v;
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<int> parseInt(std::string const& s) {
    try {
        std::size_t idx = 0;
        int         v   = std::stoi(s, &idx);
        if (idx != s.size()) return std::nullopt;
        return v;
    } catch (...) {
        return std::nullopt;
    }
}

// Dark on the light Ore UI buttons, bright on the gray Java ones.
std::string onOff(bool v) {
    if (theme::isJava()) return v ? "§aON" : "§cOFF";
    return v ? "§2ON" : "§4OFF";
}

} // namespace

void openShapeManager() { GuiManager::get().open(std::make_unique<ShapeManagerScreen>()); }

void openShapeEditor() {
    if (auto* s = shape::ShapeManager::get().getSelectedShape()) {
        GuiManager::get().open(std::make_unique<ShapeEditorScreen>(*s));
    } else {
        openShapeManager();
    }
}

// ---------------------------------------------------------------- manager

ShapeManagerScreen::ShapeManagerScreen() { title = tr("minihud.gui.title.shape_manager"); }

namespace {

// malilib WidgetShapeEntry: the body of a row, behind its buttons.
class ShapeRow : public Widget {
public:
    ShapeRow(Rect r, shape::ShapeBase* s, bool odd, std::function<void()> click) : mShape(s), mOdd(odd), mClick(std::move(click)) { rect = r; }
    void render(Gui2d& g, float mx, float my) override {
        bool const selected = shape::ShapeManager::get().getSelectedShape() == mShape;
        theme::fill(g, rect, selected || rect.contains(mx, my) ? 0x70FFFFFF : mOdd ? 0x20FFFFFF : 0x50FFFFFF);
        if (selected) g.outline(rect.x, rect.y, rect.x + rect.w, rect.y + rect.h, 0xFFE0E0E0);
        g.text(mShape->getDisplayName(), rect.x + 4.f, rect.y + 6.f, theme::kText, false);
    }
    bool mouseClicked(float x, float y, MouseButton) override {
        if (x >= buttonsX || !rect.contains(x, y)) return false;
        mClick();
        return true;
    }
    [[nodiscard]] std::string hoverText() const override {
        std::string out;
        for (auto const& l : mShape->getWidgetHoverLines()) out += (out.empty() ? "" : "\n") + l;
        return out;
    }

    float buttonsX = 0; // the first button's left edge

private:
    shape::ShapeBase*     mShape;
    bool                  mOdd;
    std::function<void()> mClick;
};

} // namespace

// The positions of MiniHUD's GuiShapeManager and WidgetShapeEntry.
void ShapeManagerScreen::initJava() {
    auto const& tabs   = configTabs();
    std::size_t shapes = 0;
    while (shapes + 1 < tabs.size() && !tabs[shapes].shapes) ++shapes;
    float const y = addJavaTabs(*this, shapes) + 22.f;

    auto              textW     = [](std::string const& s) { return std::ceil(layoutTextWidth(s)) + theme::kButtonPad; };
    auto              onOffW    = [&textW](std::string const& key) { return std::max(textW(tr(key, {onOff(true)})), textW(tr(key, {onOff(false)}))); };
    std::string const toggleKey = "minihud.gui.button.shape_renderer_toggle", enabledKey = "minihud.gui.button.shape_entry.enabled";

    auto& toggle = add<Button>(Rect{10.f, y + 1.f, onOffW(toggleKey), 20.f}, "", [](MouseButton) {
        renderer(Renderer::SHAPE_RENDERER).getBooleanConfig().toggleBooleanValue();
    });
    toggle.labelSupplier = [toggleKey] { return tr(toggleKey, {onOff(minihud::isEnabled(Renderer::SHAPE_RENDERER))}); };

    std::string const addText = tr("minihud.button.shapes.add_shape");
    float const       addX    = width - 10.f - textW(addText);
    add<Button>(Rect{addX, y, textW(addText), 20.f}, addText, [this](MouseButton) {
        if (!render::currentOverlayContext().player) return;
        shape::ShapeManager::get().addShape(gNewShapeType);
        requestInit();
    });

    mListY = y + 24.f;
    float const rowX = 12.f, rowW = width - 20.f - 14.f, rh = 22.f;
    auto const& list = shape::ShapeManager::get().shapes();
    mVisibleRows     = std::max(1, static_cast<int>((height - 6.f - mListY) / rh));
    mRowCount        = static_cast<int>(list.size());
    mScroll          = std::clamp(mScroll, 0, std::max(0, mRowCount - mVisibleRows));
    std::string const confText = tr("minihud.gui.button.configure");
    std::string const remText  = tr("minihud.gui.button.remove");
    for (int row = 0; row < mVisibleRows && mScroll + row < mRowCount; ++row) {
        shape::ShapeBase* s  = list[static_cast<std::size_t>(mScroll + row)].get();
        float const       ry = mListY + static_cast<float>(row) * rh;
        auto& body = add<ShapeRow>(Rect{rowX, ry, rowW, rh}, s, ((mScroll + row) & 1) != 0, [s] {
            auto& mgr = shape::ShapeManager::get();
            mgr.setSelectedShape(mgr.getSelectedShape() == s ? nullptr : s);
            dirty();
        });
        float x = rowX + rowW - 2.f - textW(remText);
        add<Button>(Rect{x, ry + 1.f, textW(remText), 20.f}, remText, [this, s](MouseButton) {
            shape::ShapeManager::get().removeShape(s);
            requestInit();
        });
        x -= 1.f + onOffW(enabledKey);
        auto& en         = add<Button>(Rect{x, ry + 1.f, onOffW(enabledKey), 20.f}, "", [s](MouseButton) {
            s->toggleEnabled();
            dirty();
        });
        en.labelSupplier = [s, enabledKey] { return tr(enabledKey, {onOff(s->isShapeEnabled())}); };
        x -= 2.f + textW(confText);
        add<Button>(Rect{x, ry + 1.f, textW(confText), 20.f}, confText, [s](MouseButton) {
            GuiManager::get().open(std::make_unique<ShapeEditorScreen>(*s));
        });
        body.buttonsX = x;
    }

    std::vector<std::string> names;
    for (int i = 0; i < static_cast<int>(shape::ShapeType::COUNT); ++i) names.push_back(shape::shapeTypeDisplayName(static_cast<shape::ShapeType>(i)));
    float ddW = 160.f;
    for (auto const& n : names) ddW = std::max(ddW, std::ceil(layoutTextWidth(n)) + 22.f);
    add<DropDown>(Rect{addX - ddW - 4.f, y + 1.f, ddW, 18.f}, std::move(names), [] { return static_cast<int>(gNewShapeType); }, [](int i) {
        gNewShapeType = static_cast<shape::ShapeType>(i);
    });
}

void ShapeManagerScreen::init() {
    layoutWindow();
    if (theme::isJava()) {
        initJava();
        return;
    }
    Rect const  body = theme::windowBody(mWindow);
    float const ox   = body.x + theme::kPad;
    float       y    = body.y + theme::kPad;
    // Global toggles: overlay rendering and the shape renderer
    // Labels are placed by their text width (6 GUI units per glyph).
    auto labelW = [](std::string const& s) { return layoutTextWidth(s) + 6.f; };
    auto btnW   = [](std::string const& s) { return layoutTextWidth(s) + 14.f; };
    std::string const ovText = tr("minihud.label.shapes.overlay_rendering");
    std::string const srText = tr("minihud.label.shapes.shape_renderer");
    float             x      = ox;
    add<Label>(Rect{x, y, labelW(ovText), kH}, ovText);
    x += labelW(ovText);
    add<Switch>(Rect{x, y, Switch::layoutWidth(), kH}, [] { return config::Generic::OVERLAYS_RENDERING_TOGGLE.getBooleanValue(); }, [] {
        config::Generic::OVERLAYS_RENDERING_TOGGLE.toggleBooleanValue();
    });
    x += Switch::layoutWidth() + 10.f;
    add<Label>(Rect{x, y, labelW(srText), kH}, srText);
    x += labelW(srText);
    add<Switch>(Rect{x, y, Switch::layoutWidth(), kH}, [] { return minihud::isEnabled(Renderer::SHAPE_RENDERER); }, [] {
        renderer(Renderer::SHAPE_RENDERER).getBooleanConfig().toggleBooleanValue();
    });
    y += kH + theme::kPad;

    // Shape type selector + add button (the dropdown of the Java screen)
    auto& typeBtn = add<Button>(Rect{ox, y, 140.f, kH}, "", [](MouseButton b) {
        int const n   = static_cast<int>(shape::ShapeType::COUNT);
        int const cur = static_cast<int>(gNewShapeType);
        gNewShapeType = static_cast<shape::ShapeType>((cur + (b == MouseButton::Right ? n - 1 : 1)) % n);
    });
    typeBtn.labelSupplier = [] { return shape::shapeTypeDisplayName(gNewShapeType); };
    std::string const addText = tr("minihud.button.shapes.add_shape");
    add<Button>(Rect{ox + 140.f + theme::kGap, y, btnW(addText), kH}, addText, [this](MouseButton) {
        if (!render::currentOverlayContext().player) return;
        shape::ShapeManager::get().addShape(gNewShapeType);
        requestInit();
    });
    y += kH + theme::kPad;

    auto const& shapes = shape::ShapeManager::get().shapes();
    mVisibleRows       = std::max(1, static_cast<int>((body.y + body.h - theme::kPad - y) / rowH()));
    mRowCount          = static_cast<int>(shapes.size());
    mScroll            = std::clamp(mScroll, 0, std::max(0, mRowCount - mVisibleRows));

    std::string const confText = tr("minihud.gui.button.configure");
    std::string const remText  = tr("minihud.gui.button.remove");
    float const       nameW    = std::max(100.f, body.w - 2 * theme::kPad - theme::kSwitchW - 2.f - btnW(confText) - btnW(remText) - 3 * theme::kGap);
    for (int row = 0; row < mVisibleRows && mScroll + row < mRowCount; ++row) {
        shape::ShapeBase* s  = shapes[static_cast<std::size_t>(mScroll + row)].get();
        float const       ry = y + row * rowH();
        bool const        selected = shape::ShapeManager::get().getSelectedShape() == s;

        auto& name = add<Button>(Rect{ox, ry, nameW, kH}, s->getDisplayName(), [this, s](MouseButton) {
            auto& mgr = shape::ShapeManager::get();
            mgr.setSelectedShape(mgr.getSelectedShape() == s ? nullptr : s);
            dirty();
            requestInit();
        });
        std::string hover;
        for (auto const& l : s->getWidgetHoverLines()) hover += (hover.empty() ? "" : "\n") + l;
        name.mHover   = hover;
        name.selected = selected;

        float bx = ox + nameW + theme::kGap;
        auto& en     = add<Switch>(Rect{bx, ry, theme::kSwitchW + 2.f, kH}, [s] { return s->isShapeEnabled(); }, [s] {
            s->toggleEnabled();
            dirty();
        });
        en.showState = false;
        bx += theme::kSwitchW + 2.f + theme::kGap;
        add<Button>(Rect{bx, ry, btnW(confText), kH}, confText, [s](MouseButton) {
            GuiManager::get().open(std::make_unique<ShapeEditorScreen>(*s));
        });
        bx += btnW(confText) + theme::kGap;
        add<Button>(Rect{bx, ry, btnW(remText), kH}, remText, [this, s](MouseButton) {
            shape::ShapeManager::get().removeShape(s);
            requestInit();
        });
    }
}

void ShapeManagerScreen::render(Gui2d& g, float mx, float my) {
    renderWindow(g, mx, my);
    if (theme::isJava()) { // the list's scroll bar
        Rect const  track{width - 19.f, mListY, 8.f, height - mListY - 10.f};
        float const bar  = std::floor((track.h - 2.f) * std::min(1.f, static_cast<float>(mVisibleRows) / static_cast<float>(std::max(1, mRowCount))));
        int const   maxS = std::max(1, mRowCount - mVisibleRows);
        theme::scrollBar(g, track, mListY + 1.f + (track.h - 2.f - bar) * static_cast<float>(mScroll) / static_cast<float>(maxS), bar, false);
    }
    renderWidgets(g, mx, my);
}

bool ShapeManagerScreen::mouseScrolled(float x, float y, float delta) {
    if (modalWidget()) return Screen::mouseScrolled(x, y, delta);
    int const before = mScroll;
    mScroll          = std::clamp(mScroll + (delta > 0 ? -1 : 1), 0, std::max(0, mRowCount - mVisibleRows));
    if (mScroll != before) requestInit();
    return true;
}

// ---------------------------------------------------------------- editor

ShapeEditorScreen::ShapeEditorScreen(shape::ShapeBase& s) : mShape(s) { title = tr("minihud.gui.title.shape_editor"); }

void ShapeEditorScreen::init() {
    shape::ShapeBase& s = mShape;
    layoutWindow();
    Rect const  body = theme::windowBody(mWindow);
    float const lx = body.x + theme::kPad, vx = lx + 120.f, vw = 160.f;
    float const top = body.y + theme::kPad;
    float       y   = top;

    auto addRow = [&](std::string const& label) {
        add<Label>(Rect{lx, y, vx - lx - theme::kGap, kH}, label);
        float const ry = y;
        y += rowH();
        return ry;
    };
    auto addField = [&](std::string const& label, std::function<std::string()> get, std::function<bool(std::string const&)> set) {
        float const ry = addRow(label);
        auto&       f  = add<TextField>(Rect{vx, ry, vw, kH}, get());
        f.reload       = std::move(get);
        f.onCommit     = [set = std::move(set)](std::string const& v) {
            if (!set(v)) return false;
            dirty();
            return true;
        };
    };

    auto dblField = [&](std::string const& label, std::function<double()> get, std::function<void(double)> set, bool allowNegative = true) {
        addField(
            label,
            [get] { return num(get()); },
            [set, allowNegative](std::string const& v) {
                auto d = parseDouble(v);
                if (!d || (!allowNegative && *d < 0)) return false;
                set(*d);
                return true;
            }
        );
    };
    auto intFieldRow = [&](std::string const& label, std::function<int()> get, std::function<void(int)> set) {
        addField(
            label,
            [get] { return std::to_string(get()); },
            [set](std::string const& v) {
                auto i = parseInt(v);
                if (!i) return false;
                set(*i);
                return true;
            }
        );
    };
    // x / y / z fields, and optionally a "set to player" button
    auto vecRow = [&](std::string const& label, std::function<DVec3()> get, std::function<void(DVec3 const&)> set, bool playerButton) {
        float const ry = addRow(label);
        float const fw = 60.f;
        for (int axis = 0; axis < 3; ++axis) {
            auto getAxis = [get, axis] {
                DVec3 const p = get();
                return num(axis == 0 ? p.x : axis == 1 ? p.y : p.z);
            };
            auto& f    = add<TextField>(Rect{vx + axis * (fw + 4.f), ry, fw, kH}, getAxis());
            f.reload   = getAxis;
            f.onCommit = [get, set, axis](std::string const& v) {
                auto d = parseDouble(v);
                if (!d) return false;
                DVec3 p                                   = get();
                (axis == 0 ? p.x : axis == 1 ? p.y : p.z) = *d;
                set(p);
                dirty();
                return true;
            };
        }
        if (playerButton) {
            add<Button>(Rect{vx + 3 * (fw + 4.f), ry, 110.f, kH}, tr("minihud.gui.button.set_to_player"), [set](MouseButton) {
                auto ctx = render::currentOverlayContext();
                if (!ctx.player) return;
                set(ctx.entityPos);
                dirty();
            });
        }
    };
    auto cycleRow = [&](std::string const& label, std::function<std::string()> text, std::function<void(MouseButton)> click) {
        float const ry  = addRow(label);
        auto&       b   = add<Button>(Rect{vx, ry, vw, kH}, "", [click = std::move(click)](MouseButton bt) {
            click(bt);
            dirty();
        });
        b.labelSupplier = std::move(text);
    };
    auto cycle = [](int cur, int n, MouseButton bt) { return (cur + (bt == MouseButton::Right ? n - 1 : 1)) % n; };

    // Common: name, color, enabled
    addField(
        tr("minihud.label.shapes.display_name"),
        [&s] { return s.getDisplayName(); },
        [&s](std::string const& v) {
            s.setDisplayName(v);
            return true;
        }
    );
    {
        float const ry = addRow(tr("minihud.label.shapes.color"));
        auto&       f  = add<TextField>(Rect{vx, ry, vw - kH - theme::kGap, kH}, Color4f::toHexString(s.getColor().intValue));
        f.reload       = [&s] { return Color4f::toHexString(s.getColor().intValue); };
        f.onCommit     = [&s](std::string const& v) {
            auto c = Color4f::parse(v);
            if (!c) return false;
            s.setColor(Color4f::fromColor(*c));
            dirty();
            return true;
        };
        add<ColorIndicator>(Rect{vx + vw - kH, ry, kH, kH}, [&s] { return s.getColor().intValue; });
    }
    cycleRow(
        tr("minihud.label.shapes.render_through"),
        [&s] { return onOff(s.renderThrough()); },
        [&s](MouseButton) { s.setRenderThrough(!s.renderThrough()); }
    );
    if (dynamic_cast<shape::ShapeBlocky*>(&s) || dynamic_cast<shape::ShapeLineBlock*>(&s)) {
        cycleRow(
            tr("minihud.label.shapes.render_lines"),
            [&s] { return onOff(s.shouldRenderLines()); },
            [&s](MouseButton) { s.toggleRenderLines(); }
        );
    }

    // Circle based shapes (circle, square, rhombus, spheres)
    if (auto* c = dynamic_cast<shape::ShapeCircleBase*>(&s)) {
        dblField(tr("minihud.label.shapes.radius"), [c] { return c->getRadius(); }, [c](double v) { c->setRadius(v); }, false);
        vecRow(tr("minihud.label.shapes.center"), [c] { return c->getCenter(); }, [c](DVec3 const& p) { c->setCenter(p); }, true);
        cycleRow(
            tr("minihud.button.shapes.block_snap", {""}),
            [c] { return shape::blockSnapDisplayName(c->getBlockSnap()); },
            [c, cycle](MouseButton bt) { c->setBlockSnap(static_cast<BlockSnap>(cycle(static_cast<int>(c->getBlockSnap()), 3, bt))); }
        );
    }
    if (auto* circle = dynamic_cast<shape::ShapeCircle*>(&s)) {
        intFieldRow(tr("minihud.label.shapes.height"), [circle] { return circle->getHeight(); }, [circle](int v) { circle->setHeight(v); });
        cycleRow(
            tr("minihud.button.shapes.circle.main_axis"),
            [circle] { return directionNameLower(circle->getMainAxis()); },
            [circle, cycle](MouseButton bt) {
                circle->setMainAxis(static_cast<Direction>(cycle(static_cast<int>(circle->getMainAxis()), 6, bt)));
            }
        );
    }
    if (auto* spawn = dynamic_cast<shape::ShapeSpawnSphere*>(&s)) {
        dblField(tr("minihud.label.shapes.margin"), [spawn] { return spawn->getMargin(); }, [spawn](double v) { spawn->setMargin(v); });
    }
    if (auto* clipped = dynamic_cast<shape::ShapeSpawnSphereClippedY*>(&s)) {
        dblField(tr("minihud.label.shapes.clip_top"), [clipped] { return clipped->getTopTrim(); }, [clipped](double v) { clipped->setTopTrim(v); }, false);
        dblField(
            tr("minihud.label.shapes.clip_bottom"),
            [clipped] { return clipped->getBottomTrim(); },
            [clipped](double v) { clipped->setBottomTrim(v); },
            false
        );
    }
    if (auto* ell = dynamic_cast<shape::ShapeEllipsoidSpawn*>(&s)) {
        dblField(tr("minihud.label.shapes.radius_y"), [ell] { return ell->getRadiusY(); }, [ell](double v) { ell->setRadiusY(v); }, false);
        dblField(tr("minihud.label.shapes.radius_z"), [ell] { return ell->getRadiusZ(); }, [ell](double v) { ell->setRadiusZ(v); }, false);
    }

    // Cone / pyramids
    if (auto* tp = dynamic_cast<shape::ShapeTapered*>(&s)) {
        vecRow(
            tr("minihud.label.shapes.origin"),
            [tp] {
                BPos const& o = tp->getOrigin();
                return DVec3{static_cast<double>(o.x), static_cast<double>(o.y), static_cast<double>(o.z)};
            },
            [tp](DVec3 const& p) { tp->setOrigin(BPos::ofFloored(p)); },
            true
        );
        intFieldRow(tr("minihud.label.shapes.bottom_radius"), [tp] { return tp->getBottomRadius(); }, [tp](int v) { tp->setBottomRadius(v); });
        intFieldRow(tr("minihud.label.shapes.top_radius"), [tp] { return tp->getTopRadius(); }, [tp](int v) { tp->setTopRadius(v); });
        intFieldRow(tr("minihud.label.shapes.height"), [tp] { return tp->getHeight(); }, [tp](int v) { tp->setHeight(v); });
        cycleRow(
            tr("minihud.label.shapes.direction"),
            [tp] { return directionNameLower(tp->getDirection()); },
            [tp, cycle](MouseButton bt) { tp->setDirection(static_cast<Direction>(cycle(static_cast<int>(tp->getDirection()), 6, bt))); }
        );
    }

    // Block based shapes: the render type
    if (auto* blocky = dynamic_cast<shape::ShapeBlocky*>(&s)) {
        cycleRow(
            tr("minihud.button.shapes.render_type"),
            [blocky] { return shape::renderTypeDisplayName(blocky->getRenderType()); },
            [blocky, cycle](MouseButton bt) {
                blocky->setRenderType(static_cast<ShapeRenderType>(cycle(static_cast<int>(blocky->getRenderType()), 3, bt)));
            }
        );
    }

    // Boxes
    if (auto* cbox = dynamic_cast<shape::ShapeCenteredBox*>(&s)) {
        vecRow(tr("minihud.label.shapes.center"), [cbox] { return cbox->getCenter(); }, [cbox](DVec3 const& p) { cbox->setCenter(p); }, true);
        vecRow(
            tr("minihud.label.shapes.box.size"),
            [cbox] { return DVec3{cbox->getWidth(), cbox->getHeight(), cbox->getDepth()}; },
            [cbox](DVec3 const& p) {
                cbox->setWidth(p.x);
                cbox->setHeight(p.y);
                cbox->setDepth(p.z);
            },
            false
        );
    } else if (auto* box = dynamic_cast<shape::ShapeBox*>(&s)) {
        vecRow(tr("minihud.label.shapes.box.corner1"), [box] { return box->getCorner1(); }, [box](DVec3 const& p) { box->setCorner1(p); }, true);
        vecRow(tr("minihud.label.shapes.box.corner2"), [box] { return box->getCorner2(); }, [box](DVec3 const& p) { box->setCorner2(p); }, true);
    }
    if (auto* box = dynamic_cast<shape::ShapeBox*>(&s)) {
        // The enabled sides: one toggle button per side
        float const ry = addRow(tr("minihud.label.shapes.box.sides"));
        float       bx = vx;
        for (Direction side : kAllDirections) {
            auto& b = add<Button>(Rect{bx, ry, 34.f, kH}, "", [box, side](MouseButton) {
                box->setEnabledSidesMask(box->getEnabledSidesMask() ^ (1 << static_cast<int>(side)));
                dirty();
            });
            b.labelSupplier = [box, side] {
                return (box->isSideEnabled(side) ? "§a" : "§c") + tr("minihud.label.shapes.side." + directionNameLower(side));
            };
            bx += 38.f;
        }
        cycleRow(
            tr("minihud.label.shapes.box.grid"),
            [box] { return onOff(box->isGridEnabled()); },
            [box](MouseButton) { box->toggleGridEnabled(); }
        );
        vecRow(tr("minihud.label.shapes.box.grid_size"), [box] { return box->getGridSize(); }, [box](DVec3 const& p) { box->setGridSize(p); }, false);
        vecRow(
            tr("minihud.label.shapes.box.grid_start"),
            [box] { return box->getGridStartOffset(); },
            [box](DVec3 const& p) { box->setGridStartOffset(p); },
            false
        );
        vecRow(
            tr("minihud.label.shapes.box.grid_end"),
            [box] { return box->getGridEndOffset(); },
            [box](DVec3 const& p) { box->setGridEndOffset(p); },
            false
        );
    }

    // Block line
    if (auto* line = dynamic_cast<shape::ShapeLineBlock*>(&s)) {
        vecRow(tr("minihud.label.shapes.line.start"), [line] { return line->getStartPos(); }, [line](DVec3 const& p) { line->setStartPos(p); }, true);
        vecRow(tr("minihud.label.shapes.line.end"), [line] { return line->getEndPos(); }, [line](DVec3 const& p) { line->setEndPos(p); }, true);
        cycleRow(
            tr("minihud.button.shapes.block_snap", {""}),
            [line] { return shape::blockSnapDisplayName(line->getBlockSnap()); },
            [line, cycle](MouseButton bt) { line->setBlockSnap(static_cast<BlockSnap>(cycle(static_cast<int>(line->getBlockSnap()), 3, bt))); }
        );
    }

    // Layer range (malilib WidgetLayerRange)
    y += 6.f;
    shape::LayerRange& lr = s.getLayerRange();
    {
        float const ry = addRow(tr("malilib.label.layer_range.mode"));
        auto& b = add<Button>(Rect{vx, ry, vw, kH}, "", [this, &lr](MouseButton bt) {
            int const n   = static_cast<int>(shape::LayerMode::COUNT);
            int const cur = static_cast<int>(lr.getLayerMode());
            lr.setLayerMode(static_cast<shape::LayerMode>((cur + (bt == MouseButton::Right ? n - 1 : 1)) % n));
            dirty();
            requestInit();
        });
        b.labelSupplier = [&lr] { return shape::layerModeDisplayName(lr.getLayerMode()); };
    }
    if (lr.getLayerMode() != shape::LayerMode::ALL) {
        {
            float const ry = addRow(tr("malilib.label.layer_range.axis"));
            auto& b = add<Button>(Rect{vx, ry, vw, kH}, "", [&lr](MouseButton bt) {
                int const cur = static_cast<int>(lr.getAxis());
                lr.setAxis(static_cast<Axis>((cur + (bt == MouseButton::Right ? 2 : 1)) % 3));
                dirty();
            });
            b.labelSupplier = [&lr] { return shape::axisName(lr.getAxis()); };
        }
        auto intField = [&](std::string const& label, std::function<int()> get, std::function<void(int)> set) {
            addField(
                label,
                [get] { return std::to_string(get()); },
                [set](std::string const& v) {
                    auto i = parseInt(v);
                    if (!i) return false;
                    set(*i);
                    return true;
                }
            );
        };
        switch (lr.getLayerMode()) {
        case shape::LayerMode::SINGLE_LAYER:
            intField(tr("malilib.label.layer_range.layer"), [&lr] { return lr.getLayerSingle(); }, [&lr](int v) { lr.setLayerSingle(v); });
            break;
        case shape::LayerMode::ALL_ABOVE:
            intField(tr("malilib.label.layer_range.layer"), [&lr] { return lr.getLayerAbove(); }, [&lr](int v) { lr.setLayerAbove(v); });
            break;
        case shape::LayerMode::ALL_BELOW:
            intField(tr("malilib.label.layer_range.layer"), [&lr] { return lr.getLayerBelow(); }, [&lr](int v) { lr.setLayerBelow(v); });
            break;
        case shape::LayerMode::LAYER_RANGE:
            intField(tr("malilib.label.layer_range.min"), [&lr] { return lr.getLayerRangeMin(); }, [&lr](int v) { lr.setLayerRangeMin(v); });
            intField(tr("malilib.label.layer_range.max"), [&lr] { return lr.getLayerRangeMax(); }, [&lr](int v) { lr.setLayerRangeMax(v); });
            break;
        default: break;
        }
        float const ry = y;
        add<Button>(Rect{vx, ry, vw, kH}, tr("malilib.button.layer_range.set_to_player"), [&lr](MouseButton) {
            auto ctx = render::currentOverlayContext();
            if (!ctx.player) return;
            lr.setToPosition(ctx.entityBlockPos);
            dirty();
        });
        y += rowH();
    }

    // Scrolling: everything above is moved up by the scroll amount, and the
    // rows outside of the area between the title and the back button hidden.
    float const bottom = body.y + body.h - kH - 2 * theme::kPad;
    mContentHeight     = y - top;
    mScroll            = std::clamp(mScroll, 0.f, std::max(0.f, mContentHeight - (bottom - top)));
    for (auto& w : widgets) {
        w->rect.y -= mScroll;
        if (w->rect.y < top - 0.5f || w->rect.y + w->rect.h > bottom) w->visible = false;
    }

    // Back to the list
    std::string const back = tr("malilib.button.misc.back");
    add<Button>(Rect{lx, body.y + body.h - theme::kPad - kH, std::max(60.f, layoutTextWidth(back) + 14.f), kH}, back, [](MouseButton) {
        GuiManager::get().back();
    });
}

bool ShapeEditorScreen::mouseScrolled(float, float, float delta) {
    float const before = mScroll;
    mScroll            = std::max(0.f, mScroll + (delta > 0 ? -rowH() : rowH()));
    if (mScroll != before) requestInit();
    return true;
}

void ShapeEditorScreen::render(Gui2d& g, float mx, float my) {
    std::string const base = title;
    title += " - " + mShape.getDisplayName();
    renderWindow(g, mx, my);
    title = base;
    renderWidgets(g, mx, my);
}

} // namespace minihud::gui
