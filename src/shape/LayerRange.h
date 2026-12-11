// SPDX-License-Identifier: LGPL-3.0-only
// Port of malilib.util.position.LayerRange (maruohon/malilib, LGPL-3.0):
// limits a shape to a range of layers along one axis.
#pragma once

#include <string>

#include <nlohmann/json.hpp>

#include "util/Direction.h"
#include "util/Geometry.h"

namespace minihud::shape {

enum class LayerMode { ALL, SINGLE_LAYER, ALL_ABOVE, ALL_BELOW, LAYER_RANGE, COUNT };

[[nodiscard]] std::string layerModeId(LayerMode m);
[[nodiscard]] std::string layerModeDisplayName(LayerMode m);

class LayerRange {
public:
    [[nodiscard]] LayerMode getLayerMode() const { return mMode; }
    [[nodiscard]] Axis      getAxis() const { return mAxis; }
    [[nodiscard]] int       getLayerSingle() const { return mLayerSingle; }
    [[nodiscard]] int       getLayerAbove() const { return mLayerAbove; }
    [[nodiscard]] int       getLayerBelow() const { return mLayerBelow; }
    [[nodiscard]] int       getLayerRangeMin() const { return mLayerRangeMin; }
    [[nodiscard]] int       getLayerRangeMax() const { return mLayerRangeMax; }

    void setLayerMode(LayerMode m);
    void setAxis(Axis a);
    void setLayerSingle(int v);
    void setLayerAbove(int v);
    void setLayerBelow(int v);
    void setLayerRangeMin(int v);
    void setLayerRangeMax(int v);
    // Sets the current mode's layer(s) to the given position (the
    // "set to player" buttons).
    void setToPosition(BPos const& pos);

    // The layer range values as [min, max] along the axis.
    [[nodiscard]] int getLayerMin() const;
    [[nodiscard]] int getLayerMax() const;

    [[nodiscard]] bool isPositionWithinRange(int x, int y, int z) const;
    [[nodiscard]] bool isPositionWithinRange(BPos const& p) const { return isPositionWithinRange(p.x, p.y, p.z); }

    // Moves the active layer(s) by amount (the scroll adjust hotkey).
    void moveLayer(int amount);

    [[nodiscard]] std::string    getCurrentLayerString() const;
    [[nodiscard]] nlohmann::json toJson() const;
    void                         fromJson(nlohmann::json const& obj);

    // Incremented when anything changes (the shapes redraw).
    [[nodiscard]] unsigned revision() const { return mRevision; }

private:
    void changed() { ++mRevision; }

    LayerMode mMode          = LayerMode::ALL;
    Axis      mAxis          = Axis::Y;
    int       mLayerSingle   = 0;
    int       mLayerAbove    = 0;
    int       mLayerBelow    = 0;
    int       mLayerRangeMin = 0;
    int       mLayerRangeMax = 0;
    unsigned  mRevision      = 0;
};

[[nodiscard]] std::string axisName(Axis a); // "x", "y", "z"

} // namespace minihud::shape
