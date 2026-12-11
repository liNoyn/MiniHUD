// SPDX-License-Identifier: LGPL-3.0-only
// Port of minihud.renderer.shapes.ShapeManager (maruohon/minihud, LGPL-3.0).
#pragma once

#include <memory>
#include <vector>

#include "shape/Shapes.h"

namespace minihud::shape {

class ShapeManager {
public:
    static ShapeManager& get();

    // Registers the per-world data section and the renderer provider.
    void init();

    // Creates a shape of the type at the camera entity's position.
    ShapeBase* addShape(ShapeType type);
    void       removeShape(ShapeBase* shape);
    void       clear();

    [[nodiscard]] std::vector<std::unique_ptr<ShapeBase>> const& shapes() const { return mShapes; }
    [[nodiscard]] ShapeBase*                                     getSelectedShape() const { return mSelected; }
    void                                                         setSelectedShape(ShapeBase* s) { mSelected = s; }

    [[nodiscard]] nlohmann::json toJson() const;
    void                         fromJson(nlohmann::json const& obj);

private:
    std::vector<std::unique_ptr<ShapeBase>> mShapes;
    ShapeBase*                              mSelected = nullptr;
    bool                                    mInit     = false;
};

} // namespace minihud::shape
