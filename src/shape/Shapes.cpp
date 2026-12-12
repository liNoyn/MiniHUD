// SPDX-License-Identifier: LGPL-3.0-only
#include "shape/Shapes.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <unordered_set>

#include "config/Configs.h"
#include "config/Toggles.h"
#include "render/ShapeRenderUtils.h"
#include "render/WorldRenderer.h"
#include "util/Lang.h"

namespace minihud::shape {

namespace {

constexpr char const* kTypeIds[] = {
    "box",
    "centered_box",
    "circle",
    "square",
    "rhombus",
    "block_line",
    "sphere_blocky",
    "adjustable_spawn_sphere",
    "can_spawn_sphere",
    "can_despawn_sphere",
    "despawn_sphere",
    "clipped_spawn_sphere_y",
    "ellipsoid_spawn",
    "cone",
    "pyramid",
    "diamond_pyramid",
    "octagon_pyramid",
};
static_assert(std::size(kTypeIds) == static_cast<std::size_t>(ShapeType::COUNT));

std::string num(double v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", v);
    return buf;
}

std::string blockSnapId(BlockSnap s) {
    switch (s) {
    case BlockSnap::CENTER: return "center";
    case BlockSnap::CORNER: return "corner";
    default: return "none";
    }
}

BlockSnap blockSnapFromId(std::string const& s) {
    if (s == "center") return BlockSnap::CENTER;
    if (s == "corner") return BlockSnap::CORNER;
    return BlockSnap::NONE;
}

std::string renderTypeId(ShapeRenderType t) {
    switch (t) {
    case ShapeRenderType::FULL_BLOCK: return "full_block";
    case ShapeRenderType::INNER_EDGE: return "inner_edge";
    default: return "outer_edge";
    }
}

ShapeRenderType renderTypeFromId(std::string const& s) {
    if (s == "full_block") return ShapeRenderType::FULL_BLOCK;
    if (s == "inner_edge") return ShapeRenderType::INNER_EDGE;
    return ShapeRenderType::OUTER_EDGE;
}

double axisValue(DVec3 const& v, Axis a) { return a == Axis::X ? v.x : a == Axis::Y ? v.y : v.z; }

bool isPositive(Direction d) { return d == Direction::UP || d == Direction::SOUTH || d == Direction::EAST; }

using Interval = std::optional<std::pair<int, int>>;

bool contains(Interval const& iv, int y) { return iv && y >= iv->first && y <= iv->second; }

nlohmann::json vecToJson(DVec3 const& v) { return nlohmann::json::array({v.x, v.y, v.z}); }

std::optional<DVec3> vecFromJson(nlohmann::json const& obj, char const* key) {
    auto it = obj.find(key);
    if (it == obj.end() || !it->is_array() || it->size() != 3) return std::nullopt;
    for (auto const& e : *it) {
        if (!e.is_number()) return std::nullopt;
    }
    return DVec3{(*it)[0].get<double>(), (*it)[1].get<double>(), (*it)[2].get<double>()};
}

// The (inclusive) block range whose centers are within [c - r, c + r].
Interval centerRange(double c, double r) {
    if (r < 0) return std::nullopt;
    int const lo = static_cast<int>(std::ceil(c - r - 0.5));
    int const hi = static_cast<int>(std::floor(c + r - 0.5));
    if (lo > hi) return std::nullopt;
    return std::pair{lo, hi};
}

constexpr double kEpsilon = 1e-6;

} // namespace

std::string shapeTypeId(ShapeType t) { return kTypeIds[static_cast<int>(t)]; }

std::string shapeTypeDisplayName(ShapeType t) { return tr("minihud.name.shapes." + shapeTypeId(t)); }

std::optional<ShapeType> shapeTypeFromId(std::string const& id) {
    for (int i = 0; i < static_cast<int>(ShapeType::COUNT); ++i) {
        if (id == kTypeIds[i]) return static_cast<ShapeType>(i);
    }
    return std::nullopt;
}

std::string renderTypeDisplayName(ShapeRenderType t) { return tr("minihud.name.shape_render_type." + renderTypeId(t)); }

std::string blockSnapDisplayName(BlockSnap s) { return tr("minihud.name.block_snap." + blockSnapId(s)); }

// ---------------------------------------------------------------- ShapeBase

ShapeBase::ShapeBase(ShapeType type, Color4f color) : mType(type), mDisplayName(shapeTypeDisplayName(type)), mColor(color) {}

void ShapeBase::setColor(Color4f c) {
    mColor = c;
    markDirty();
}

void ShapeBase::setShapeEnabled(bool e) {
    mEnabled = e;
    if (e) markDirty();
}

void ShapeBase::setRenderLines(bool v) {
    if (mRenderLines != v) {
        mRenderLines = v;
        markDirty();
    }
}

bool ShapeBase::isEnabled() const { return BaseOverlayRenderer::isEnabled() && minihud::isEnabled(Renderer::SHAPE_RENDERER); }

std::vector<std::string> ShapeBase::getWidgetHoverLines() const {
    return {tr("minihud.hover.shape.type", {shapeTypeDisplayName(mType)})};
}

nlohmann::json ShapeBase::toJson() const {
    nlohmann::json obj   = BaseOverlayRenderer::toJson();
    obj["type"]          = shapeTypeId(mType);
    obj["color"]         = mColor.intValue;
    obj["enabled"]       = mEnabled;
    obj["render_lines"]  = mRenderLines;
    obj["display_name"]  = mDisplayName;
    obj["layers"]        = mLayerRange.toJson();
    return obj;
}

void ShapeBase::fromJson(nlohmann::json const& obj) {
    BaseOverlayRenderer::fromJson(obj);
    if (obj.contains("color") && obj["color"].is_number()) mColor = Color4f::fromColor(obj["color"].get<std::uint32_t>());
    mEnabled     = obj.value("enabled", true);
    mRenderLines = obj.value("render_lines", false);
    mDisplayName = obj.value("display_name", shapeTypeDisplayName(mType));
    if (obj.contains("layers")) mLayerRange.fromJson(obj["layers"]);
    markDirty();
}

// ---------------------------------------------------------------- ShapeBlocky

bool ShapeBlocky::needsUpdate(render::OverlayContext const& ctx) {
    if (mNeedsUpdate || mLayerRange.revision() != mLastLayerRevision) return true;
    // Only the part around the player is built.
    return std::abs(ctx.entityBlockPos.x - mLastUpdatePos.x) > 16 || std::abs(ctx.entityBlockPos.z - mLastUpdatePos.z) > 16;
}

void ShapeBlocky::update(DVec3 const& cam, render::OverlayContext const& ctx) {
    mLastLayerRevision = mLayerRange.revision();
    startBuffers();

    Bounds const b     = getBounds();
    int const    range = (ctx.renderDistanceChunks + 1) * 16;
    int const    minX  = std::max(b.minX, ctx.entityBlockPos.x - range);
    int const    maxX  = std::min(b.maxX, ctx.entityBlockPos.x + range);
    int const    minZ  = std::max(b.minZ, ctx.entityBlockPos.z - range);
    int const    maxZ  = std::min(b.maxZ, ctx.entityBlockPos.z + range);
    if (minX > maxX || minZ > maxZ) {
        uploadBuffers();
        return;
    }

    // Column cache with a 2 block border (the shell test of a neighbor needs
    // the neighbor's neighbors), clipped to the layer range and the world.
    constexpr int  kBorder = 2;
    int const      w       = maxX - minX + 1 + kBorder * 2;
    int const      d       = maxZ - minZ + 1 + kBorder * 2;
    std::vector<Interval> cache(static_cast<std::size_t>(w) * static_cast<std::size_t>(d));
    LayerRange const&     layers   = mLayerRange;
    long long const       layerMin = layers.getLayerMin();
    long long const       layerMax = layers.getLayerMax();
    for (int ix = 0; ix < w; ++ix) {
        for (int iz = 0; iz < d; ++iz) {
            int const x  = minX - kBorder + ix;
            int const z  = minZ - kBorder + iz;
            Interval  iv = getColumn(x, z);
            if (iv && layers.getLayerMode() != LayerMode::ALL) {
                if (layers.getAxis() == Axis::Y) {
                    int const lo = static_cast<int>(std::max<long long>(iv->first, layerMin));
                    int const hi = static_cast<int>(std::min<long long>(iv->second, layerMax));
                    iv           = lo <= hi ? Interval{{lo, hi}} : std::nullopt;
                } else {
                    long long const c = layers.getAxis() == Axis::X ? x : z;
                    if (c < layerMin || c > layerMax) iv.reset();
                }
            }
            if (iv) {
                int const lo = std::max(iv->first, ctx.minY);
                int const hi = std::min(iv->second, ctx.maxY - 1);
                iv           = lo <= hi ? Interval{{lo, hi}} : std::nullopt;
            }
            cache[static_cast<std::size_t>(ix) * d + iz] = iv;
        }
    }
    auto col = [&](int x, int z) -> Interval const& {
        static Interval const kNone;
        int const ix = x - (minX - kBorder);
        int const iz = z - (minZ - kBorder);
        if (ix < 0 || iz < 0 || ix >= w || iz >= d) return kNone;
        return cache[static_cast<std::size_t>(ix) * d + iz];
    };
    auto inside  = [&](int x, int y, int z) { return contains(col(x, z), y); };
    auto isShell = [&](int x, int y, int z) {
        if (!inside(x, y, z)) return false;
        for (Direction dir : kAllDirections) {
            if (!inside(x + xOffset(dir), y + yOffset(dir), z + zOffset(dir))) return true;
        }
        return false;
    };

    for (int x = minX; x <= maxX; ++x) {
        for (int z = minZ; z <= maxZ; ++z) {
            Interval const& iv = col(x, z);
            if (!iv) continue;
            auto const [lo, hi] = *iv;
            // y values that have all four horizontal neighbors inside
            int innerLo = INT_MIN, innerHi = INT_MAX;
            for (Direction dir : kHorizontalDirections) {
                Interval const& n = col(x + xOffset(dir), z + zOffset(dir));
                if (!n) {
                    innerLo = INT_MAX;
                    innerHi = INT_MIN;
                    break;
                }
                innerLo = std::max(innerLo, n->first);
                innerHi = std::min(innerHi, n->second);
            }
            for (int y = lo; y <= hi; ++y) {
                if (y > lo && y < hi && y >= innerLo && y <= innerHi) {
                    y = std::min(hi - 1, innerHi); // skip the interior run
                    continue;
                }
                BPos const pos{x, y, z};
                for (Direction dir : kAllDirections) {
                    int const nx = x + xOffset(dir), ny = y + yOffset(dir), nz = z + zOffset(dir);
                    bool const nIn = inside(nx, ny, nz);
                    bool       draw;
                    switch (mRenderType) {
                    case ShapeRenderType::OUTER_EDGE: draw = !nIn; break;
                    case ShapeRenderType::INNER_EDGE: draw = nIn && !isShell(nx, ny, nz); break;
                    default: draw = !nIn || !isShell(nx, ny, nz); break; // FULL_BLOCK
                    }
                    if (draw) {
                        render::renderBlockPosSideQuad(pos, dir, 0.0, mColor, cam, mQuadBuilder);
                        if (mRenderLines) render::renderBlockPosSideQuadLines(pos, dir, 0.0, mColor.withAlpha(1.f), cam, mLineBuilder);
                    }
                }
            }
        }
    }
    uploadBuffers();
}

std::vector<std::string> ShapeBlocky::getWidgetHoverLines() const { return ShapeBase::getWidgetHoverLines(); }

nlohmann::json ShapeBlocky::toJson() const {
    nlohmann::json obj = ShapeBase::toJson();
    obj["render_type"] = renderTypeId(mRenderType);
    return obj;
}

void ShapeBlocky::fromJson(nlohmann::json const& obj) {
    ShapeBase::fromJson(obj);
    mRenderType = renderTypeFromId(obj.value("render_type", std::string("outer_edge")));
}

// ---------------------------------------------------------------- ShapeCircleBase

ShapeCircleBase::ShapeCircleBase(ShapeType type, Color4f color, double radius) : ShapeBlocky(type, color) { setRadius(radius); }

// Java: a new shape starts at the middle of the block; moveTo() keeps the exact position.
void ShapeCircleBase::initAt(DVec3 const& p) { setCenter({std::floor(p.x) + 0.5, std::floor(p.y), std::floor(p.z) + 0.5}); }

void ShapeCircleBase::setCenter(DVec3 const& c) {
    mCenter = c;
    updateEffectiveCenter();
}

void ShapeCircleBase::setRadius(double r) {
    if (r < 0 || r > 1024) return;
    mRadius   = r;
    mRadiusSq = r * r;
    markDirty();
}

void ShapeCircleBase::setBlockSnap(BlockSnap s) {
    mSnap = s;
    updateEffectiveCenter();
}

void ShapeCircleBase::setMainAxis(Direction d) {
    mMainAxis = d;
    markDirty();
}

void ShapeCircleBase::updateEffectiveCenter() {
    DVec3 const c = mCenter;
    switch (mSnap) {
    case BlockSnap::CENTER: mEffectiveCenter = {std::floor(c.x) + 0.5, std::floor(c.y), std::floor(c.z) + 0.5}; break;
    case BlockSnap::CORNER: mEffectiveCenter = {std::floor(c.x), std::floor(c.y), std::floor(c.z)}; break;
    default: mEffectiveCenter = c; break;
    }
    markDirty();
}

std::vector<std::string> ShapeCircleBase::getWidgetHoverLines() const {
    auto lines = ShapeBlocky::getWidgetHoverLines();
    DVec3 const& c = mCenter;
    DVec3 const& e = mEffectiveCenter;
    lines.push_back(tr("minihud.hover.shape.radius", {num(mRadius)}));
    lines.push_back(tr("minihud.hover.shape.center", {num(c.x), num(c.y), num(c.z)}));
    lines.push_back(tr("minihud.hover.shape.block_snap", {blockSnapDisplayName(mSnap)}));
    if (mSnap != BlockSnap::NONE) lines.push_back(tr("minihud.hover.shape.effective_center", {num(e.x), num(e.y), num(e.z)}));
    return lines;
}

nlohmann::json ShapeCircleBase::toJson() const {
    nlohmann::json obj = ShapeBlocky::toJson();
    obj["center"]      = {mCenter.x, mCenter.y, mCenter.z};
    obj["radius"]      = mRadius;
    obj["snap"]        = blockSnapId(mSnap);
    obj["main_axis"]   = directionName(mMainAxis);
    return obj;
}

void ShapeCircleBase::fromJson(nlohmann::json const& obj) {
    ShapeBlocky::fromJson(obj);
    if (auto it = obj.find("center"); it != obj.end() && it->is_array() && it->size() == 3) {
        mCenter = {(*it)[0].get<double>(), (*it)[1].get<double>(), (*it)[2].get<double>()};
    }
    setRadius(obj.value("radius", mRadius));
    mSnap = blockSnapFromId(obj.value("snap", blockSnapId(mSnap)));
    if (auto d = directionFromName(obj.value("main_axis", std::string("up")))) mMainAxis = *d;
    updateEffectiveCenter();
}

// ---------------------------------------------------------------- ShapeCircle

ShapeCircle::ShapeCircle() : ShapeCircleBase(ShapeType::CIRCLE, config::Colors::SHAPE_CIRCLE.getColor(), 16) {}

ShapeCircle::ShapeCircle(ShapeType type, Color4f color) : ShapeCircleBase(type, color, 16) {}

void ShapeCircle::setHeight(int h) {
    if (h < 1 || h > 4096) return;
    mHeight = h;
    markDirty();
}

std::pair<int, int> ShapeCircle::axisRange() const {
    int const c = static_cast<int>(std::floor(axisValue(mEffectiveCenter, axisOf(mMainAxis))));
    return isPositive(mMainAxis) ? std::pair{c, c + mHeight - 1} : std::pair{c - mHeight + 1, c};
}

std::optional<std::pair<int, int>> ShapeCircle::circleRow(double cu, double cv, int v) const {
    double const dv  = v + 0.5 - cv;
    double const rem = mRadiusSq - dv * dv;
    if (rem < 0) return std::nullopt;
    double const s  = std::sqrt(rem);
    int const    lo = static_cast<int>(std::ceil(cu - s - 0.5));
    int const    hi = static_cast<int>(std::floor(cu + s - 0.5));
    if (lo > hi) return std::nullopt;
    return std::pair{lo, hi};
}

ShapeBlocky::Bounds ShapeCircle::getBounds() const {
    DVec3 const& c  = mEffectiveCenter;
    int const    r  = static_cast<int>(std::ceil(mRadius)) + 1;
    auto const   ar = axisRange();
    switch (axisOf(mMainAxis)) {
    case Axis::X: return {ar.first, static_cast<int>(std::floor(c.z)) - r, ar.second, static_cast<int>(std::floor(c.z)) + r};
    case Axis::Z: return {static_cast<int>(std::floor(c.x)) - r, ar.first, static_cast<int>(std::floor(c.x)) + r, ar.second};
    default:
        return {static_cast<int>(std::floor(c.x)) - r, static_cast<int>(std::floor(c.z)) - r, static_cast<int>(std::floor(c.x)) + r,
                static_cast<int>(std::floor(c.z)) + r};
    }
}

std::optional<std::pair<int, int>> ShapeCircle::getColumn(int x, int z) const {
    DVec3 const& c  = mEffectiveCenter;
    auto const   ar = axisRange();
    switch (axisOf(mMainAxis)) {
    case Axis::X: // circle in the y-z plane, extruded along x
        if (x < ar.first || x > ar.second) return std::nullopt;
        return circleRow(c.y, c.z, z);
    case Axis::Z: // circle in the x-y plane, extruded along z
        if (z < ar.first || z > ar.second) return std::nullopt;
        return circleRow(c.y, c.x, x);
    default: {
        auto const row = circleRow(c.x, c.z, z);
        if (!row || x < row->first || x > row->second) return std::nullopt;
        return ar;
    }
    }
}

std::vector<std::string> ShapeCircle::getWidgetHoverLines() const {
    auto lines = ShapeCircleBase::getWidgetHoverLines();
    lines.push_back(tr("minihud.hover.shape.height", {std::to_string(mHeight)}));
    lines.push_back(tr("minihud.hover.shape.circle.main_axis", {directionNameLower(mMainAxis)}));
    return lines;
}

nlohmann::json ShapeCircle::toJson() const {
    nlohmann::json obj = ShapeCircleBase::toJson();
    obj["height"]      = mHeight;
    return obj;
}

void ShapeCircle::fromJson(nlohmann::json const& obj) {
    ShapeCircleBase::fromJson(obj);
    setHeight(obj.value("height", 1));
}

// ---------------------------------------------------------------- ShapeSphereBlocky

ShapeSphereBlocky::ShapeSphereBlocky() : ShapeCircleBase(ShapeType::SPHERE_BLOCKY, config::Colors::SHAPE_SPHERE_BLOCKY.getColor(), 16) {}

ShapeBlocky::Bounds ShapeSphereBlocky::getBounds() const {
    DVec3 const& c = mEffectiveCenter;
    int const    r = static_cast<int>(std::ceil(mRadius)) + 1;
    return {static_cast<int>(std::floor(c.x)) - r, static_cast<int>(std::floor(c.z)) - r, static_cast<int>(std::floor(c.x)) + r,
            static_cast<int>(std::floor(c.z)) + r};
}

std::optional<std::pair<int, int>> ShapeSphereBlocky::getColumn(int x, int z) const {
    DVec3 const& c   = mEffectiveCenter;
    double const dx  = x + 0.5 - c.x;
    double const dz  = z + 0.5 - c.z;
    double const rem = mRadiusSq - dx * dx - dz * dz;
    if (rem < 0) return std::nullopt;
    double const s  = std::sqrt(rem);
    // block centers (y + 0.5) within the radius
    int const lo = static_cast<int>(std::ceil(c.y - s - 0.5));
    int const hi = static_cast<int>(std::floor(c.y + s - 0.5));
    if (lo > hi) return std::nullopt;
    return std::pair{lo, hi};
}

// ---------------------------------------------------------------- ShapeSpawnSphere

ShapeSpawnSphere::ShapeSpawnSphere(ShapeType type, Color4f color, double radius) : ShapeCircleBase(type, color, radius) {}

void ShapeSpawnSphere::setMargin(double m) {
    mMargin = m;
    markDirty();
}

ShapeBlocky::Bounds ShapeSpawnSphere::getBounds() const {
    DVec3 const& c = mEffectiveCenter;
    int const    r = static_cast<int>(std::ceil(mRadius + std::abs(mMargin))) + 2;
    return {static_cast<int>(std::floor(c.x)) - r, static_cast<int>(std::floor(c.z)) - r, static_cast<int>(std::floor(c.x)) + r,
            static_cast<int>(std::floor(c.z)) + r};
}

std::optional<std::pair<int, int>> ShapeSpawnSphere::getColumn(int x, int z) const {
    // ShapeSpawnSphere.isPositionOnOrInsideRing(): the point (x + 0.5, y + 1,
    // z + 0.5) strictly within the radius of either the center or the
    // center of the block's quadrant (the center moved out by the margin).
    DVec3 const& c  = mEffectiveCenter;
    double const qx = x <= c.x ? c.x - mMargin : c.x + mMargin;
    double const qz = z <= c.z ? c.z - mMargin : c.z + mMargin;
    double const px = x + 0.5, pz = z + 0.5;
    double const h0 = (px - c.x) * (px - c.x) + (pz - c.z) * (pz - c.z);
    double const hq = (px - qx) * (px - qx) + (pz - qz) * (pz - qz);
    double const rem = mRadiusSq - std::min(h0, hq);
    if (rem <= 0) return std::nullopt;
    double const s = std::sqrt(rem);
    // y + 1 in (cy - s, cy + s)
    int const lo = static_cast<int>(std::floor(c.y - s - 1.0)) + 1;
    int const hi = static_cast<int>(std::ceil(c.y + s - 1.0)) - 1;
    if (lo > hi) return std::nullopt;
    return std::pair{lo, hi};
}

std::vector<std::string> ShapeSpawnSphere::getWidgetHoverLines() const {
    auto lines = ShapeCircleBase::getWidgetHoverLines();
    lines.push_back(tr("minihud.hover.shape.margin", {num(mMargin)}));
    return lines;
}

nlohmann::json ShapeSpawnSphere::toJson() const {
    nlohmann::json obj = ShapeCircleBase::toJson();
    obj["margin"]      = mMargin;
    return obj;
}

void ShapeSpawnSphere::fromJson(nlohmann::json const& obj) {
    ShapeCircleBase::fromJson(obj);
    setMargin(obj.value("margin", 1.5));
}

// ---------------------------------------------------------------- ShapeSquare / ShapeRhombus

ShapeSquare::ShapeSquare() : ShapeCircle(ShapeType::SQUARE, config::Colors::SHAPE_SQUARE.getColor()) {}

std::optional<std::pair<int, int>> ShapeSquare::circleRow(double cu, double cv, int v) const {
    // isPositionOnOrInsideSquare(): the block centers within the radius on both axes
    if (std::abs(v + 0.5 - cv) > mRadius + kEpsilon) return std::nullopt;
    return centerRange(cu, mRadius + kEpsilon);
}

ShapeRhombus::ShapeRhombus() : ShapeCircle(ShapeType::RHOMBUS, config::Colors::SHAPE_RHOMBUS.getColor()) {}

std::optional<std::pair<int, int>> ShapeRhombus::circleRow(double cu, double cv, int v) const {
    // isPositionOnOrInsideRhombus(): |du| + |dv| <= radius
    return centerRange(cu, mRadius + kEpsilon - std::abs(v + 0.5 - cv));
}

// ---------------------------------------------------------------- ShapeSpawnSphereClippedY

ShapeSpawnSphereClippedY::ShapeSpawnSphereClippedY()
: ShapeSpawnSphere(ShapeType::CLIPPED_SPAWN_SPHERE_Y, config::Colors::SHAPE_ADJUSTABLE_SPAWN_SPHERE.getColor(), 24) {}

void ShapeSpawnSphereClippedY::setTopTrim(double v) {
    mTopTrim = std::max(0.0, v);
    markDirty();
}

void ShapeSpawnSphereClippedY::setBottomTrim(double v) {
    mBottomTrim = std::max(0.0, v);
    markDirty();
}

std::optional<std::pair<int, int>> ShapeSpawnSphereClippedY::getColumn(int x, int z) const {
    auto iv = ShapeSpawnSphere::getColumn(x, z);
    if (!iv) return iv;
    // isInsideSphereWithYClip(): y + 0.5 within [cy - (r - bottom), cy + (r - top)]
    double const cy   = mEffectiveCenter.y;
    double const minY = cy - (mRadius - mBottomTrim);
    double const maxY = cy + (mRadius - mTopTrim);
    int const    lo   = std::max(iv->first, static_cast<int>(std::ceil(minY - 0.5)));
    int const    hi   = std::min(iv->second, static_cast<int>(std::floor(maxY - 0.5)));
    if (lo > hi) return std::nullopt;
    return std::pair{lo, hi};
}

std::vector<std::string> ShapeSpawnSphereClippedY::getWidgetHoverLines() const {
    auto lines = ShapeSpawnSphere::getWidgetHoverLines();
    lines.push_back(tr("minihud.hover.shape.clip_top", {num(mTopTrim)}));
    lines.push_back(tr("minihud.hover.shape.clip_bottom", {num(mBottomTrim)}));
    return lines;
}

nlohmann::json ShapeSpawnSphereClippedY::toJson() const {
    nlohmann::json obj = ShapeSpawnSphere::toJson();
    obj["top_trim"]    = mTopTrim;
    obj["bottom_trim"] = mBottomTrim;
    return obj;
}

void ShapeSpawnSphereClippedY::fromJson(nlohmann::json const& obj) {
    ShapeSpawnSphere::fromJson(obj);
    setTopTrim(obj.value("top_trim", 0.0));
    setBottomTrim(obj.value("bottom_trim", 0.0));
}

// ---------------------------------------------------------------- ShapeEllipsoidSpawn

ShapeEllipsoidSpawn::ShapeEllipsoidSpawn()
: ShapeSpawnSphere(ShapeType::ELLIPSOID_SPAWN, config::Colors::SHAPE_ADJUSTABLE_SPAWN_SPHERE.getColor(), 24) {}

void ShapeEllipsoidSpawn::setRadiusY(double v) {
    mRadiusY = std::clamp(v, 0.0, 1024.0);
    markDirty();
}

void ShapeEllipsoidSpawn::setRadiusZ(double v) {
    mRadiusZ = std::clamp(v, 0.0, 1024.0);
    markDirty();
}

ShapeBlocky::Bounds ShapeEllipsoidSpawn::getBounds() const {
    DVec3 const& c  = mEffectiveCenter;
    int const    rx = static_cast<int>(std::ceil(mRadius)) + 1;
    int const    rz = static_cast<int>(std::ceil(mRadiusZ)) + 1;
    return {static_cast<int>(std::floor(c.x)) - rx, static_cast<int>(std::floor(c.z)) - rz, static_cast<int>(std::floor(c.x)) + rx,
            static_cast<int>(std::floor(c.z)) + rz};
}

std::optional<std::pair<int, int>> ShapeEllipsoidSpawn::getColumn(int x, int z) const {
    // isPositionOnOrInsideEllipsoidRing(): the block center inside the ellipsoid
    if (mRadius <= 0 || mRadiusY <= 0 || mRadiusZ <= 0) return std::nullopt;
    DVec3 const& c   = mEffectiveCenter;
    double const dx  = x + 0.5 - c.x;
    double const dz  = z + 0.5 - c.z;
    double const rem = 1.0 - dx * dx / (mRadius * mRadius) - dz * dz / (mRadiusZ * mRadiusZ);
    if (rem < 0) return std::nullopt;
    return centerRange(c.y, mRadiusY * std::sqrt(rem));
}

std::vector<std::string> ShapeEllipsoidSpawn::getWidgetHoverLines() const {
    auto lines = ShapeSpawnSphere::getWidgetHoverLines();
    lines.push_back(tr("minihud.hover.shape.radius_y", {num(mRadiusY)}));
    lines.push_back(tr("minihud.hover.shape.radius_z", {num(mRadiusZ)}));
    return lines;
}

nlohmann::json ShapeEllipsoidSpawn::toJson() const {
    nlohmann::json obj = ShapeSpawnSphere::toJson();
    obj["radius_y"]    = mRadiusY;
    obj["radius_z"]    = mRadiusZ;
    return obj;
}

void ShapeEllipsoidSpawn::fromJson(nlohmann::json const& obj) {
    ShapeSpawnSphere::fromJson(obj);
    setRadiusY(obj.value("radius_y", mRadius));
    setRadiusZ(obj.value("radius_z", mRadius));
}

// ---------------------------------------------------------------- ShapeTapered

ShapeTapered::ShapeTapered(ShapeType type, Color4f color) : ShapeBlocky(type, color) {}

void ShapeTapered::setOrigin(BPos const& p) {
    mOrigin = p;
    markDirty();
}

void ShapeTapered::setBottomRadius(int r) {
    if (r < 0 || r > 1024) return;
    mBottomRadius = r;
    markDirty();
}

void ShapeTapered::setTopRadius(int r) {
    if (r < 0 || r > 1024) return;
    mTopRadius = r;
    markDirty();
}

void ShapeTapered::setHeight(int h) {
    if (h < 0 || h > 384) return;
    mHeight = h;
    markDirty();
}

void ShapeTapered::setDirection(Direction d) {
    mDirection = d;
    markDirty();
}

void ShapeTapered::initAt(DVec3 const& pos) { setOrigin(BPos::ofFloored(pos)); }

double ShapeTapered::boundaryAt(int h) const {
    double const progress = static_cast<double>(h) / layerCount();
    return mBottomRadius - (mBottomRadius - mTopRadius) * progress;
}

ShapeBlocky::Bounds ShapeTapered::getBounds() const {
    int const   r = std::max(mBottomRadius, mTopRadius) + 1;
    int const   h = layerCount();
    BPos const& o = mOrigin;
    switch (mDirection) {
    case Direction::NORTH: return {o.x - r, o.z - h, o.x + r, o.z};
    case Direction::SOUTH: return {o.x - r, o.z, o.x + r, o.z + h};
    case Direction::WEST: return {o.x - h, o.z - r, o.x, o.z + r};
    case Direction::EAST: return {o.x, o.z - r, o.x + h, o.z + r};
    default: return {o.x - r, o.z - r, o.x + r, o.z + r};
    }
}

std::optional<std::pair<int, int>> ShapeTapered::getColumn(int x, int z) const {
    // generateShapeBlocks(): the layers h = 0 .. height of the offsets (u, v)
    // inside the layer boundary, placed in the world by remapToBlockPos().
    BPos const& o = mOrigin;
    int const   n = layerCount();

    if (mDirection == Direction::UP || mDirection == Direction::DOWN) {
        int const u = x - o.x;
        int const v = z - o.z;
        // The layers containing (u, v) are contiguous, as the boundary
        // changes linearly with h.
        auto in = [&](int h) { return isInsideLayer(u, v, boundaryAt(h)); };
        int  lo, hi;
        if (mBottomRadius >= mTopRadius) {
            if (!in(0)) return std::nullopt;
            lo    = 0;
            int a = 0, b = n; // in(a): find the last layer inside
            while (a < b) {
                int const m = (a + b + 1) / 2;
                if (in(m)) a = m;
                else b = m - 1;
            }
            hi = a;
        } else {
            if (!in(n)) return std::nullopt;
            hi    = n;
            int a = 0, b = n; // in(b): find the first layer inside
            while (a < b) {
                int const m = (a + b) / 2;
                if (in(m)) b = m;
                else a = m + 1;
            }
            lo = a;
        }
        if (mDirection == Direction::UP) return std::pair{o.y + lo, o.y + hi};
        return std::pair{o.y - hi, o.y - lo};
    }

    // Horizontal directions: the column is along one of the layer axes.
    int  h, fixed;
    bool vertical; // the column axis is v (else u)
    switch (mDirection) {
    case Direction::NORTH: h = o.z - z, fixed = x - o.x, vertical = true; break; // (u, v, -h)
    case Direction::SOUTH: h = z - o.z, fixed = x - o.x, vertical = true; break; // (u, v, h)
    case Direction::WEST: h = o.x - x, fixed = z - o.z, vertical = false; break; // (-h, u, v)
    default: h = x - o.x, fixed = z - o.z, vertical = false; break;              // EAST (h, u, v)
    }
    if (h < 0 || h > n) return std::nullopt;
    double const bd = boundaryAt(h);
    auto         in = [&](int w) { return vertical ? isInsideLayer(fixed, w, bd) : isInsideLayer(w, fixed, bd); };
    if (!in(0)) return std::nullopt;
    int a = 0, b = static_cast<int>(std::ceil(bd)) + 1;
    while (a < b) {
        int const m = (a + b + 1) / 2;
        if (in(m)) a = m;
        else b = m - 1;
    }
    return std::pair{o.y - a, o.y + a};
}

std::vector<std::string> ShapeTapered::getWidgetHoverLines() const {
    auto lines = ShapeBlocky::getWidgetHoverLines();
    lines.push_back(tr("minihud.hover.shape.origin", {std::to_string(mOrigin.x), std::to_string(mOrigin.y), std::to_string(mOrigin.z)}));
    lines.push_back(tr("minihud.hover.shape.bottom_radius", {std::to_string(mBottomRadius)}));
    lines.push_back(tr("minihud.hover.shape.top_radius", {std::to_string(mTopRadius)}));
    lines.push_back(tr("minihud.hover.shape.height", {std::to_string(mHeight)}));
    lines.push_back(tr("minihud.hover.shape.direction", {directionNameLower(mDirection)}));
    return lines;
}

nlohmann::json ShapeTapered::toJson() const {
    nlohmann::json obj   = ShapeBlocky::toJson();
    obj["origin_x"]      = mOrigin.x;
    obj["origin_y"]      = mOrigin.y;
    obj["origin_z"]      = mOrigin.z;
    obj["bottom_radius"] = mBottomRadius;
    obj["top_radius"]    = mTopRadius;
    obj["height"]        = mHeight;
    obj["direction"]     = directionNameLower(mDirection);
    return obj;
}

void ShapeTapered::fromJson(nlohmann::json const& obj) {
    ShapeBlocky::fromJson(obj);
    mOrigin = {obj.value("origin_x", 0), obj.value("origin_y", 0), obj.value("origin_z", 0)};
    setBottomRadius(obj.value("bottom_radius", 8));
    setTopRadius(obj.value("top_radius", 0));
    setHeight(obj.value("height", 16));
    if (auto d = directionFromName(obj.value("direction", std::string("up")))) mDirection = *d;
    markDirty();
}

ShapeCone::ShapeCone() : ShapeTapered(ShapeType::CONE, config::Colors::SHAPE_CONE.getColor()) {}

bool ShapeCone::isInsideLayer(int u, int v, double b) const { return static_cast<double>(u) * u + static_cast<double>(v) * v <= b * b; }

ShapePyramid::ShapePyramid() : ShapeTapered(ShapeType::PYRAMID, config::Colors::SHAPE_PYRAMID.getColor()) {}

bool ShapePyramid::isInsideLayer(int u, int v, double b) const { return std::abs(u) <= b && std::abs(v) <= b; }

ShapeDiamondPyramid::ShapeDiamondPyramid() : ShapeTapered(ShapeType::DIAMOND_PYRAMID, config::Colors::SHAPE_DIAMOND_PYRAMID.getColor()) {}

bool ShapeDiamondPyramid::isInsideLayer(int u, int v, double b) const { return std::abs(u) + std::abs(v) <= b; }

ShapeOctagonPyramid::ShapeOctagonPyramid() : ShapeTapered(ShapeType::OCTAGON_PYRAMID, config::Colors::SHAPE_OCTAGON_PYRAMID.getColor()) {}

bool ShapeOctagonPyramid::isInsideLayer(int u, int v, double b) const {
    bool const insideSquare  = std::abs(u) <= b && std::abs(v) <= b;
    bool const insideChamfer = std::abs(u) + std::abs(v) <= b * 1.5;
    return insideSquare && insideChamfer;
}

// ---------------------------------------------------------------- ShapeBox

namespace {

constexpr double kBoxMaxDimensions = 10000.0;
// A 10000 block box with a 0.5 grid would have 20000 lines per side.
constexpr int kMaxGridLines = 4096;

} // namespace

ShapeBox::ShapeBox() : ShapeBox(ShapeType::BOX, config::Colors::SHAPE_BOX.getColor()) {}

ShapeBox::ShapeBox(ShapeType type, Color4f color) : ShapeBase(type, color) {}

void ShapeBox::initAt(DVec3 const& pos) {
    mCorner1 = pos;
    mCorner2 = pos + mGridSize;
    setBoxFromCorners();
}

void ShapeBox::moveTo(DVec3 const& pos) {
    DVec3 const diff = mCorner2 - mCorner1;
    mCorner1         = pos;
    mCorner2         = pos + diff;
    setBoxFromCorners();
}

void ShapeBox::setCorner1(DVec3 const& c) {
    mCorner1 = c;
    setBoxFromCorners();
}

void ShapeBox::setCorner2(DVec3 const& c) {
    mCorner2 = c;
    setBoxFromCorners();
}

void ShapeBox::setBoxFromCorners() {
    DVec3 const mn{std::min(mCorner1.x, mCorner2.x), std::min(mCorner1.y, mCorner2.y), std::min(mCorner1.z, mCorner2.z)};
    DVec3 const mx{std::max(mCorner1.x, mCorner2.x), std::max(mCorner1.y, mCorner2.y), std::max(mCorner1.z, mCorner2.z)};
    // clampBox(): too large boxes become the default 1x1x1 box
    if (mx.x - mn.x > kBoxMaxDimensions || mx.y - mn.y > kBoxMaxDimensions || mx.z - mn.z > kBoxMaxDimensions) {
        mMin = {0, 0, 0};
        mMax = {1, 1, 1};
    } else {
        mMin = mn;
        mMax = mx;
    }
    markDirty();
}

void ShapeBox::setEnabledSidesMask(int mask) {
    mSidesMask = mask & 0x3F;
    markDirty();
}

void ShapeBox::toggleGridEnabled() {
    mGridEnabled = !mGridEnabled;
    markDirty();
}

void ShapeBox::setGridSize(DVec3 const& v) {
    mGridSize = {std::clamp(v.x, 0.5, 1024.0), std::clamp(v.y, 0.5, 1024.0), std::clamp(v.z, 0.5, 1024.0)};
    markDirty();
}

void ShapeBox::setGridStartOffset(DVec3 const& v) {
    mGridStart = {std::clamp(v.x, 0.0, 1024.0), std::clamp(v.y, 0.0, 1024.0), std::clamp(v.z, 0.0, 1024.0)};
    markDirty();
}

void ShapeBox::setGridEndOffset(DVec3 const& v) {
    mGridEnd = {std::clamp(v.x, 0.0, 1024.0), std::clamp(v.y, 0.0, 1024.0), std::clamp(v.z, 0.0, 1024.0)};
    markDirty();
}

bool ShapeBox::shouldRender() const {
    if (!ShapeBase::shouldRender()) return false;
    // The render perimeter: the box expanded by twice the render distance
    render::OverlayContext const ctx = render::currentOverlayContext();
    if (!ctx.player) return false;
    double const m = ctx.renderDistanceChunks * 16.0 * 2.0;
    DVec3 const& p = ctx.entityPos;
    return p.x >= mMin.x - m && p.x <= mMax.x + m && p.y >= mMin.y - m && p.y <= mMax.y + m && p.z >= mMin.z - m && p.z <= mMax.z + m;
}

bool ShapeBox::needsUpdate(render::OverlayContext const& ctx) {
    if (mNeedsUpdate) return true;
    // The vertices are relative to the camera position of the last update.
    return std::abs(ctx.entityBlockPos.x - mLastUpdatePos.x) > 64 || std::abs(ctx.entityBlockPos.y - mLastUpdatePos.y) > 64
        || std::abs(ctx.entityBlockPos.z - mLastUpdatePos.z) > 64;
}

void ShapeBox::update(DVec3 const& cam, render::OverlayContext const&) {
    startBuffers();
    double const x1 = mMin.x - cam.x, y1 = mMin.y - cam.y, z1 = mMin.z - cam.z;
    double const x2 = mMax.x - cam.x, y2 = mMax.y - cam.y, z2 = mMax.z - cam.z;
    for (Direction side : kAllDirections) {
        if (isSideEnabled(side)) render::renderBoxSideQuad(x1, y1, z1, x2, y2, z2, side, mColor, mQuadBuilder);
    }

    // renderBoxEnabledEdgeLines(): an edge is drawn if either side is enabled
    Color4f const c     = mColor.withAlpha(1.f);
    bool const    down  = isSideEnabled(Direction::DOWN);
    bool const    up    = isSideEnabled(Direction::UP);
    bool const    north = isSideEnabled(Direction::NORTH);
    bool const    south = isSideEnabled(Direction::SOUTH);
    bool const    west  = isSideEnabled(Direction::WEST);
    bool const    east  = isSideEnabled(Direction::EAST);
    auto          line  = [&](double ax, double ay, double az, double bx, double by, double bz) {
        mLineBuilder.posColor(ax, ay, az, c);
        mLineBuilder.posColor(bx, by, bz, c);
    };
    // along x
    if (down || north) line(x1, y1, z1, x2, y1, z1);
    if (up || north) line(x1, y2, z1, x2, y2, z1);
    if (down || south) line(x1, y1, z2, x2, y1, z2);
    if (up || south) line(x1, y2, z2, x2, y2, z2);
    // along z
    if (down || west) line(x1, y1, z1, x1, y1, z2);
    if (up || west) line(x1, y2, z1, x1, y2, z2);
    if (down || east) line(x2, y1, z1, x2, y1, z2);
    if (up || east) line(x2, y2, z1, x2, y2, z2);
    // along y
    if (north || west) line(x1, y1, z1, x1, y2, z1);
    if (north || east) line(x2, y1, z1, x2, y2, z1);
    if (south || west) line(x1, y1, z2, x1, y2, z2);
    if (south || east) line(x2, y1, z2, x2, y2, z2);

    if (mGridEnabled) renderGridLines(cam);
    uploadBuffers();
}

void ShapeBox::renderGridLines(DVec3 const& cam) {
    if (isSideEnabled(Direction::DOWN)) renderGridLinesY(mMin.y, cam);
    if (isSideEnabled(Direction::UP)) renderGridLinesY(mMax.y, cam);
    if (isSideEnabled(Direction::NORTH)) renderGridLinesZ(mMin.z, cam);
    if (isSideEnabled(Direction::SOUTH)) renderGridLinesZ(mMax.z, cam);
    if (isSideEnabled(Direction::WEST)) renderGridLinesX(mMin.x, cam);
    if (isSideEnabled(Direction::EAST)) renderGridLinesX(mMax.x, cam);
}

void ShapeBox::renderGridLinesX(double x, DVec3 const& cam) {
    Color4f const c    = mColor.withAlpha(1.f);
    auto          line = [&](double ax, double ay, double az, double bx, double by, double bz) {
        mLineBuilder.posColor(ax - cam.x, ay - cam.y, az - cam.z, c);
        mLineBuilder.posColor(bx - cam.x, by - cam.y, bz - cam.z, c);
    };
    double end = mMax.y - mGridEnd.y, min = mMin.z + mGridStart.z, max = mMax.z - mGridEnd.z;
    int    n   = 0;
    for (double y = mMin.y + mGridStart.y; y <= end && n < kMaxGridLines; y += mGridSize.y, ++n) line(x, y, min, x, y, max);
    end = mMax.z - mGridEnd.z, min = mMin.y + mGridStart.y, max = mMax.y - mGridEnd.y, n = 0;
    for (double z = mMin.z + mGridStart.z; z <= end && n < kMaxGridLines; z += mGridSize.z, ++n) line(x, min, z, x, max, z);
}

void ShapeBox::renderGridLinesY(double y, DVec3 const& cam) {
    Color4f const c    = mColor.withAlpha(1.f);
    auto          line = [&](double ax, double ay, double az, double bx, double by, double bz) {
        mLineBuilder.posColor(ax - cam.x, ay - cam.y, az - cam.z, c);
        mLineBuilder.posColor(bx - cam.x, by - cam.y, bz - cam.z, c);
    };
    double end = mMax.x - mGridEnd.x, min = mMin.z + mGridStart.z, max = mMax.z - mGridEnd.z;
    int    n   = 0;
    for (double x = mMin.x + mGridStart.x; x <= end && n < kMaxGridLines; x += mGridSize.x, ++n) line(x, y, min, x, y, max);
    end = mMax.z - mGridEnd.z, min = mMin.x + mGridStart.x, max = mMax.x - mGridEnd.x, n = 0;
    for (double z = mMin.z + mGridStart.z; z <= end && n < kMaxGridLines; z += mGridSize.z, ++n) line(min, y, z, max, y, z);
}

void ShapeBox::renderGridLinesZ(double z, DVec3 const& cam) {
    Color4f const c    = mColor.withAlpha(1.f);
    auto          line = [&](double ax, double ay, double az, double bx, double by, double bz) {
        mLineBuilder.posColor(ax - cam.x, ay - cam.y, az - cam.z, c);
        mLineBuilder.posColor(bx - cam.x, by - cam.y, bz - cam.z, c);
    };
    double end = mMax.x - mGridEnd.x, min = mMin.y + mGridStart.y, max = mMax.y - mGridEnd.y;
    int    n   = 0;
    for (double x = mMin.x + mGridStart.x; x <= end && n < kMaxGridLines; x += mGridSize.x, ++n) line(x, min, z, x, max, z);
    end = mMax.y - mGridEnd.y, min = mMin.x + mGridStart.x, max = mMax.x - mGridEnd.x, n = 0;
    for (double y = mMin.y + mGridStart.y; y <= end && n < kMaxGridLines; y += mGridSize.y, ++n) line(min, y, z, max, y, z);
}

std::vector<std::string> ShapeBox::getWidgetHoverLines() const {
    auto lines = ShapeBase::getWidgetHoverLines();
    lines.push_back(tr("minihud.hover.shape.box.corner1", {num(mCorner1.x), num(mCorner1.y), num(mCorner1.z)}));
    lines.push_back(tr("minihud.hover.shape.box.corner2", {num(mCorner2.x), num(mCorner2.y), num(mCorner2.z)}));
    return lines;
}

nlohmann::json ShapeBox::toJson() const {
    nlohmann::json obj       = ShapeBase::toJson();
    obj["corner1"]           = vecToJson(mCorner1);
    obj["corner2"]           = vecToJson(mCorner2);
    obj["enabled_sides"]     = mSidesMask;
    obj["grid_enabled"]      = mGridEnabled;
    obj["grid_size"]         = vecToJson(mGridSize);
    obj["grid_start_offset"] = vecToJson(mGridStart);
    obj["grid_end_offset"]   = vecToJson(mGridEnd);
    return obj;
}

void ShapeBox::fromJson(nlohmann::json const& obj) {
    ShapeBase::fromJson(obj);
    if (auto v = vecFromJson(obj, "corner1")) mCorner1 = *v;
    if (auto v = vecFromJson(obj, "corner2")) mCorner2 = *v;
    setEnabledSidesMask(obj.value("enabled_sides", 0x3F));
    mGridEnabled = obj.value("grid_enabled", true);
    if (auto v = vecFromJson(obj, "grid_size")) setGridSize(*v);
    if (auto v = vecFromJson(obj, "grid_start_offset")) setGridStartOffset(*v);
    if (auto v = vecFromJson(obj, "grid_end_offset")) setGridEndOffset(*v);
    setBoxFromCorners();
}

// ---------------------------------------------------------------- ShapeCenteredBox

ShapeCenteredBox::ShapeCenteredBox() : ShapeBox(ShapeType::CENTERED_BOX, config::Colors::SHAPE_BOX.getColor()) {}

void ShapeCenteredBox::setBoxFromDimensions() {
    mCorner1 = {mCenter.x - mWidth / 2, mCenter.y - mHeight / 2, mCenter.z - mDepth / 2};
    mCorner2 = {mCenter.x + mWidth / 2, mCenter.y + mHeight / 2, mCenter.z + mDepth / 2};
    setBoxFromCorners();
}

void ShapeCenteredBox::setCenter(DVec3 const& c) {
    mCenter = c;
    setBoxFromDimensions();
}

void ShapeCenteredBox::setWidth(double v) {
    mWidth = std::max(v, 0.0);
    setBoxFromDimensions();
}

void ShapeCenteredBox::setHeight(double v) {
    mHeight = std::max(v, 0.0);
    setBoxFromDimensions();
}

void ShapeCenteredBox::setDepth(double v) {
    mDepth = std::max(v, 0.0);
    setBoxFromDimensions();
}

std::vector<std::string> ShapeCenteredBox::getWidgetHoverLines() const {
    auto lines = ShapeBase::getWidgetHoverLines();
    lines.push_back(tr("minihud.hover.shape.center", {num(mCenter.x), num(mCenter.y), num(mCenter.z)}));
    lines.push_back(tr("minihud.hover.shape.box.size", {num(mWidth), num(mHeight), num(mDepth)}));
    return lines;
}

nlohmann::json ShapeCenteredBox::toJson() const {
    nlohmann::json obj = ShapeBox::toJson();
    obj["width"]       = mWidth;
    obj["height"]      = mHeight;
    obj["depth"]       = mDepth;
    obj["center"]      = vecToJson(mCenter);
    return obj;
}

void ShapeCenteredBox::fromJson(nlohmann::json const& obj) {
    ShapeBox::fromJson(obj);
    mCenter = vecFromJson(obj, "center").value_or(DVec3{});
    mWidth  = std::max(0.0, obj.value("width", 16.0));
    mHeight = std::max(0.0, obj.value("height", 16.0));
    mDepth  = std::max(0.0, obj.value("depth", 16.0));
    setBoxFromDimensions();
}

// ---------------------------------------------------------------- ShapeLineBlock

ShapeLineBlock::ShapeLineBlock() : ShapeBase(ShapeType::BLOCK_LINE, config::Colors::SHAPE_LINE_BLOCKY.getColor()) {}

DVec3 ShapeLineBlock::snapped(DVec3 const& p) const {
    // ShapeBlocky.getBlockSnappedPosition()
    switch (mSnap) {
    case BlockSnap::CENTER: return {std::floor(p.x) + 0.5, std::floor(p.y), std::floor(p.z) + 0.5};
    case BlockSnap::CORNER: return {std::floor(p.x), std::floor(p.y), std::floor(p.z)};
    default: return p;
    }
}

void ShapeLineBlock::setStartPos(DVec3 const& p) {
    mStart = p;
    markDirty();
}

void ShapeLineBlock::setEndPos(DVec3 const& p) {
    mEnd = p;
    markDirty();
}

void ShapeLineBlock::setBlockSnap(BlockSnap s) {
    mSnap = s;
    markDirty();
}

void ShapeLineBlock::initAt(DVec3 const& pos) {
    mStart = pos;
    mEnd   = pos + DVec3{16, 16, 16};
    markDirty();
}

void ShapeLineBlock::moveTo(DVec3 const& pos) {
    DVec3 const diff = mEnd - mStart;
    mStart           = pos;
    mEnd             = pos + diff;
    markDirty();
}

bool ShapeLineBlock::needsUpdate(render::OverlayContext const& ctx) {
    if (mNeedsUpdate || mLayerRange.revision() != mLastLayerRevision) return true;
    return std::abs(ctx.entityBlockPos.x - mLastUpdatePos.x) > 16 || std::abs(ctx.entityBlockPos.z - mLastUpdatePos.z) > 16;
}

void ShapeLineBlock::update(DVec3 const& cam, render::OverlayContext const& ctx) {
    mLastLayerRevision = mLayerRange.revision();
    startBuffers();
    DVec3 const a = snapped(mStart);
    DVec3 const b = snapped(mEnd);
    DVec3 const d = b - a;
    if (d.x * d.x + d.y * d.y + d.z * d.z > 30000.0 * 30000.0) {
        uploadBuffers();
        return;
    }

    // The blocks the segment goes through (a voxel traversal, like the
    // malilib RayTracer), limited to the area around the player.
    int const                          range = (ctx.renderDistanceChunks + 1) * 16;
    std::unordered_set<BPos, BPosHash> positions;
    auto                               add = [&](BPos const& p) {
        if (std::abs(p.x - ctx.entityBlockPos.x) > range || std::abs(p.z - ctx.entityBlockPos.z) > range) return;
        if (p.y < ctx.minY || p.y >= ctx.maxY) return;
        if (mLayerRange.getLayerMode() != LayerMode::ALL && !mLayerRange.isPositionWithinRange(p)) return;
        positions.insert(p);
    };
    BPos       p      = BPos::ofFloored(a);
    BPos const end    = BPos::ofFloored(b);
    auto       step   = [](double v) { return v > 0 ? 1 : v < 0 ? -1 : 0; };
    int const  sx     = step(d.x), sy = step(d.y), sz = step(d.z);
    auto       tFirst = [](double start, double dir, int cell, int s) {
        if (s == 0) return std::numeric_limits<double>::infinity();
        double const boundary = s > 0 ? cell + 1.0 : static_cast<double>(cell);
        return (boundary - start) / dir;
    };
    auto   tDelta = [](double dir) { return dir == 0 ? std::numeric_limits<double>::infinity() : std::abs(1.0 / dir); };
    double tx = tFirst(a.x, d.x, p.x, sx), ty = tFirst(a.y, d.y, p.y, sy), tz = tFirst(a.z, d.z, p.z, sz);
    double const dx = tDelta(d.x), dy = tDelta(d.y), dz = tDelta(d.z);
    add(p);
    int const maxSteps = std::abs(end.x - p.x) + std::abs(end.y - p.y) + std::abs(end.z - p.z) + 3;
    for (int i = 0; i < maxSteps && p != end; ++i) {
        if (tx <= ty && tx <= tz) {
            if (tx > 1.0) break;
            p.x += sx;
            tx += dx;
        } else if (ty <= tz) {
            if (ty > 1.0) break;
            p.y += sy;
            ty += dy;
        } else {
            if (tz > 1.0) break;
            p.z += sz;
            tz += dz;
        }
        add(p);
    }
    add(end);

    // renderBlockPositions(): the sides not next to another line block
    Color4f const lineColor = mColor.withAlpha(1.f);
    for (BPos const& pos : positions) {
        for (Direction dir : kAllDirections) {
            if (positions.contains({pos.x + xOffset(dir), pos.y + yOffset(dir), pos.z + zOffset(dir)})) continue;
            render::renderBlockPosSideQuad(pos, dir, 0.0, mColor, cam, mQuadBuilder);
            if (mRenderLines) render::renderBlockPosSideQuadLines(pos, dir, 0.0, lineColor, cam, mLineBuilder);
        }
    }
    uploadBuffers();
}

std::vector<std::string> ShapeLineBlock::getWidgetHoverLines() const {
    auto lines = ShapeBase::getWidgetHoverLines();
    lines.push_back(tr("minihud.hover.shape.line.start", {num(mStart.x), num(mStart.y), num(mStart.z)}));
    lines.push_back(tr("minihud.hover.shape.line.end", {num(mEnd.x), num(mEnd.y), num(mEnd.z)}));
    lines.push_back(tr("minihud.hover.shape.block_snap", {blockSnapDisplayName(mSnap)}));
    return lines;
}

nlohmann::json ShapeLineBlock::toJson() const {
    nlohmann::json obj = ShapeBase::toJson();
    obj["start"]       = vecToJson(mStart);
    obj["end"]         = vecToJson(mEnd);
    obj["snap"]        = blockSnapId(mSnap);
    return obj;
}

void ShapeLineBlock::fromJson(nlohmann::json const& obj) {
    ShapeBase::fromJson(obj);
    if (auto v = vecFromJson(obj, "start")) mStart = *v;
    if (auto v = vecFromJson(obj, "end")) mEnd = *v;
    mSnap = blockSnapFromId(obj.value("snap", std::string("center")));
    markDirty();
}

// ---------------------------------------------------------------- factory

std::unique_ptr<ShapeBase> createShape(ShapeType type) {
    switch (type) {
    case ShapeType::CIRCLE: return std::make_unique<ShapeCircle>();
    case ShapeType::SPHERE_BLOCKY: return std::make_unique<ShapeSphereBlocky>();
    case ShapeType::DESPAWN_SPHERE:
        return std::make_unique<ShapeSpawnSphere>(type, config::Colors::SHAPE_DESPAWN_SPHERE.getColor(), 128);
    case ShapeType::CAN_DESPAWN_SPHERE:
        return std::make_unique<ShapeSpawnSphere>(type, config::Colors::SHAPE_CAN_DESPAWN_SPHERE.getColor(), 32);
    case ShapeType::CAN_SPAWN_SPHERE:
        return std::make_unique<ShapeSpawnSphere>(type, config::Colors::SHAPE_CAN_SPAWN_SPHERE.getColor(), 24);
    case ShapeType::ADJUSTABLE_SPAWN_SPHERE:
        return std::make_unique<ShapeSpawnSphere>(type, config::Colors::SHAPE_ADJUSTABLE_SPAWN_SPHERE.getColor(), 24);
    case ShapeType::BOX: return std::make_unique<ShapeBox>();
    case ShapeType::CENTERED_BOX: return std::make_unique<ShapeCenteredBox>();
    case ShapeType::SQUARE: return std::make_unique<ShapeSquare>();
    case ShapeType::RHOMBUS: return std::make_unique<ShapeRhombus>();
    case ShapeType::BLOCK_LINE: return std::make_unique<ShapeLineBlock>();
    case ShapeType::CLIPPED_SPAWN_SPHERE_Y: return std::make_unique<ShapeSpawnSphereClippedY>();
    case ShapeType::ELLIPSOID_SPAWN: return std::make_unique<ShapeEllipsoidSpawn>();
    case ShapeType::CONE: return std::make_unique<ShapeCone>();
    case ShapeType::PYRAMID: return std::make_unique<ShapePyramid>();
    case ShapeType::DIAMOND_PYRAMID: return std::make_unique<ShapeDiamondPyramid>();
    case ShapeType::OCTAGON_PYRAMID: return std::make_unique<ShapeOctagonPyramid>();
    default: return nullptr;
    }
}

} // namespace minihud::shape
