// SPDX-License-Identifier: LGPL-3.0-only
#include "shape/LayerRange.h"

#include <algorithm>
#include <climits>

#include "util/Lang.h"

namespace minihud::shape {

namespace {

constexpr char const* kModeIds[] = {"all", "single_layer", "all_above", "all_below", "layer_range"};

int coord(Axis a, int x, int y, int z) {
    switch (a) {
    case Axis::X: return x;
    case Axis::Z: return z;
    default: return y;
    }
}

} // namespace

std::string layerModeId(LayerMode m) { return kModeIds[static_cast<int>(m)]; }

std::string layerModeDisplayName(LayerMode m) { return tr("malilib.label.layer_range.mode." + layerModeId(m)); }

std::string axisName(Axis a) {
    switch (a) {
    case Axis::X: return "x";
    case Axis::Z: return "z";
    default: return "y";
    }
}

void LayerRange::setLayerMode(LayerMode m) {
    mMode = m;
    changed();
}
void LayerRange::setAxis(Axis a) {
    mAxis = a;
    changed();
}
void LayerRange::setLayerSingle(int v) {
    mLayerSingle = v;
    changed();
}
void LayerRange::setLayerAbove(int v) {
    mLayerAbove = v;
    changed();
}
void LayerRange::setLayerBelow(int v) {
    mLayerBelow = v;
    changed();
}
void LayerRange::setLayerRangeMin(int v) {
    mLayerRangeMin = v;
    changed();
}
void LayerRange::setLayerRangeMax(int v) {
    mLayerRangeMax = v;
    changed();
}

void LayerRange::setToPosition(BPos const& pos) {
    int const v = coord(mAxis, pos.x, pos.y, pos.z);
    switch (mMode) {
    case LayerMode::SINGLE_LAYER: mLayerSingle = v; break;
    case LayerMode::ALL_ABOVE: mLayerAbove = v; break;
    case LayerMode::ALL_BELOW: mLayerBelow = v; break;
    case LayerMode::LAYER_RANGE:
        mLayerRangeMin = v;
        mLayerRangeMax = v;
        break;
    default: break;
    }
    changed();
}

int LayerRange::getLayerMin() const {
    switch (mMode) {
    case LayerMode::SINGLE_LAYER: return mLayerSingle;
    case LayerMode::ALL_ABOVE: return mLayerAbove;
    case LayerMode::LAYER_RANGE: return std::min(mLayerRangeMin, mLayerRangeMax);
    default: return INT_MIN;
    }
}

int LayerRange::getLayerMax() const {
    switch (mMode) {
    case LayerMode::SINGLE_LAYER: return mLayerSingle;
    case LayerMode::ALL_BELOW: return mLayerBelow;
    case LayerMode::LAYER_RANGE: return std::max(mLayerRangeMin, mLayerRangeMax);
    default: return INT_MAX;
    }
}

bool LayerRange::isPositionWithinRange(int x, int y, int z) const {
    if (mMode == LayerMode::ALL) return true;
    int const v = coord(mAxis, x, y, z);
    return v >= getLayerMin() && v <= getLayerMax();
}

void LayerRange::moveLayer(int amount) {
    switch (mMode) {
    case LayerMode::SINGLE_LAYER: mLayerSingle += amount; break;
    case LayerMode::ALL_ABOVE: mLayerAbove += amount; break;
    case LayerMode::ALL_BELOW: mLayerBelow += amount; break;
    case LayerMode::LAYER_RANGE:
        mLayerRangeMin += amount;
        mLayerRangeMax += amount;
        break;
    default: return;
    }
    changed();
}

std::string LayerRange::getCurrentLayerString() const {
    switch (mMode) {
    case LayerMode::SINGLE_LAYER: return std::to_string(mLayerSingle);
    case LayerMode::ALL_ABOVE: return std::to_string(mLayerAbove);
    case LayerMode::ALL_BELOW: return std::to_string(mLayerBelow);
    case LayerMode::LAYER_RANGE: return std::to_string(mLayerRangeMin) + " ... " + std::to_string(mLayerRangeMax);
    default: return "";
    }
}

nlohmann::json LayerRange::toJson() const {
    return {
        {"mode", layerModeId(mMode)},
        {"axis", axisName(mAxis)},
        {"layer_single", mLayerSingle},
        {"layer_above", mLayerAbove},
        {"layer_below", mLayerBelow},
        {"layer_range_min", mLayerRangeMin},
        {"layer_range_max", mLayerRangeMax},
    };
}

void LayerRange::fromJson(nlohmann::json const& obj) {
    if (!obj.is_object()) return;
    std::string const mode = obj.value("mode", std::string("all"));
    mMode                  = LayerMode::ALL;
    for (int i = 0; i < static_cast<int>(LayerMode::COUNT); ++i) {
        if (mode == kModeIds[i]) mMode = static_cast<LayerMode>(i);
    }
    std::string const axis = obj.value("axis", std::string("y"));
    mAxis                  = axis == "x" ? Axis::X : axis == "z" ? Axis::Z : Axis::Y;
    mLayerSingle           = obj.value("layer_single", 0);
    mLayerAbove            = obj.value("layer_above", 0);
    mLayerBelow            = obj.value("layer_below", 0);
    mLayerRangeMin         = obj.value("layer_range_min", 0);
    mLayerRangeMax         = obj.value("layer_range_max", 0);
    changed();
}

} // namespace minihud::shape
