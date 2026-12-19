// SPDX-License-Identifier: LGPL-3.0-only
// Ports of minihud.gui.GuiShapeManager and GuiShapeEditor (maruohon/minihud,
// LGPL-3.0).
#pragma once

#include "gui/Widgets.h"

namespace minihud::shape {
class ShapeBase;
}

namespace minihud::gui {

class ShapeManagerScreen : public Screen {
public:
    ShapeManagerScreen();
    void init() override;
    void render(Gui2d& g, float mx, float my) override;
    bool mouseScrolled(float x, float y, float delta) override;

private:
    void initJava();

    int   mScroll      = 0;
    int   mVisibleRows = 0;
    float mListY       = 0; // Java style: the first row
    int mRowCount    = 0;
};

class ShapeEditorScreen : public Screen {
public:
    explicit ShapeEditorScreen(shape::ShapeBase& shape);
    void init() override;
    void render(Gui2d& g, float mx, float my) override;
    bool mouseScrolled(float x, float y, float delta) override;

private:
    shape::ShapeBase& mShape;
    float             mScroll        = 0.f;
    float             mContentHeight = 0.f;
};

void openShapeManager();
// The selected shape's editor, or the manager when none is selected.
void openShapeEditor();

} // namespace minihud::gui
