// SPDX-License-Identifier: LGPL-3.0-only
// Ports of minihud.renderer.shapes.ShapeType, ShapeBase, ShapeCircleBase,
// ShapeCircle, ShapeSphereBlocky and ShapeSpawnSphere (+ the despawn /
// can despawn / can spawn variants) (maruohon/minihud, LGPL-3.0), and of
// ShapeBox, ShapeCenteredBox, ShapeSquare, ShapeRhombus, ShapeLineBlock,
// ShapeSpawnSphereClippedY, ShapeEllipsoidSpawn, ShapeTaperedBase, ShapeCone,
// ShapePyramid, ShapeDiamondPyramid and ShapeOctagonPyramid
// (sakura-ryoko/minihud, LGPL-3.0).
#pragma once

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "config/Values.h"
#include "render/OverlayRenderer.h"
#include "shape/LayerRange.h"
#include "util/Color.h"

namespace minihud::shape {

// In the order of the Java ShapeType enum (sakura-ryoko/minihud).
enum class ShapeType {
    BOX,
    CENTERED_BOX,
    CIRCLE,
    SQUARE,
    RHOMBUS,
    BLOCK_LINE,
    SPHERE_BLOCKY,
    ADJUSTABLE_SPAWN_SPHERE,
    CAN_SPAWN_SPHERE,
    CAN_DESPAWN_SPHERE,
    DESPAWN_SPHERE,
    CLIPPED_SPAWN_SPHERE_Y,
    ELLIPSOID_SPAWN,
    CONE,
    PYRAMID,
    DIAMOND_PYRAMID,
    OCTAGON_PYRAMID,
    COUNT
};

[[nodiscard]] std::string              shapeTypeId(ShapeType t); // "circle", ...
[[nodiscard]] std::string              shapeTypeDisplayName(ShapeType t);
[[nodiscard]] std::optional<ShapeType> shapeTypeFromId(std::string const& id);
[[nodiscard]] std::string              renderTypeDisplayName(ShapeRenderType t);
[[nodiscard]] std::string              blockSnapDisplayName(BlockSnap s);

class ShapeBase : public render::BaseOverlayRenderer {
public:
    explicit ShapeBase(ShapeType type, Color4f color);

    [[nodiscard]] ShapeType          getType() const { return mType; }
    [[nodiscard]] std::string const& getDisplayName() const { return mDisplayName; }
    void                             setDisplayName(std::string name) { mDisplayName = std::move(name); }
    [[nodiscard]] Color4f const&     getColor() const { return mColor; }
    void                             setColor(Color4f c);
    [[nodiscard]] bool               isShapeEnabled() const { return mEnabled; }
    void                             setShapeEnabled(bool e);
    void                             toggleEnabled() { setShapeEnabled(!mEnabled); }
    [[nodiscard]] bool               shouldRenderLines() const { return mRenderLines; }
    void                             setRenderLines(bool v);
    void                             toggleRenderLines() { setRenderLines(!mRenderLines); }
    [[nodiscard]] LayerRange&        getLayerRange() { return mLayerRange; }

    // The overlay toggle and the Shape Renderer toggle.
    [[nodiscard]] bool isEnabled() const override;
    [[nodiscard]] bool shouldRender() const override { return mEnabled; }
    [[nodiscard]] std::string saveId() const override { return ""; }

    [[nodiscard]] virtual std::vector<std::string> getWidgetHoverLines() const;

    [[nodiscard]] nlohmann::json toJson() const override;
    void                         fromJson(nlohmann::json const& obj) override;

    // Something about the geometry changed.
    void markDirty() { setNeedsUpdate(); }

    // ShapeBase.onShapeInit(): place a new shape at the camera entity.
    virtual void initAt(DVec3 const& pos) { (void)pos; }
    // ShapeBase.moveToPosition()
    virtual void moveTo(DVec3 const& pos) { initAt(pos); }

protected:
    ShapeType   mType;
    std::string mDisplayName;
    Color4f     mColor;
    bool        mEnabled     = true;
    bool        mRenderLines = false;
    LayerRange  mLayerRange;
    unsigned    mLastLayerRevision = 0;
};

// The shapes are made of contiguous runs of blocks along y for each (x, z)
// column, so the outer shell can be found from the neighbor columns without
// visiting the whole volume (despawn spheres are 257 blocks across).
class ShapeBlocky : public ShapeBase {
public:
    using ShapeBase::ShapeBase;

    [[nodiscard]] ShapeRenderType getRenderType() const { return mRenderType; }
    void                          setRenderType(ShapeRenderType t) {
        mRenderType = t;
        markDirty();
    }

    bool needsUpdate(render::OverlayContext const& ctx) override;
    void update(DVec3 const& cameraPos, render::OverlayContext const& ctx) override;

    [[nodiscard]] std::vector<std::string> getWidgetHoverLines() const override;
    [[nodiscard]] nlohmann::json           toJson() const override;
    void                                   fromJson(nlohmann::json const& obj) override;

protected:
    struct Bounds {
        int minX, minZ, maxX, maxZ;
    };
    // The xz area covered by the shape.
    [[nodiscard]] virtual Bounds getBounds() const = 0;
    // The (inclusive) y range of the shape in a column; nullopt if none.
    [[nodiscard]] virtual std::optional<std::pair<int, int>> getColumn(int x, int z) const = 0;

    ShapeRenderType mRenderType = ShapeRenderType::OUTER_EDGE;
};

class ShapeCircleBase : public ShapeBlocky {
public:
    ShapeCircleBase(ShapeType type, Color4f color, double radius);

    // ShapeCircleBase(): the center of the block the camera entity is in
    void initAt(DVec3 const& pos) override;
    void moveTo(DVec3 const& pos) override { setCenter(pos); }

    [[nodiscard]] DVec3 const& getCenter() const { return mCenter; }
    [[nodiscard]] DVec3 const& getEffectiveCenter() const { return mEffectiveCenter; }
    void                       setCenter(DVec3 const& c);
    [[nodiscard]] double       getRadius() const { return mRadius; }
    void                       setRadius(double r);
    [[nodiscard]] BlockSnap    getBlockSnap() const { return mSnap; }
    void                       setBlockSnap(BlockSnap s);
    [[nodiscard]] Direction    getMainAxis() const { return mMainAxis; }
    void                       setMainAxis(Direction d);

    [[nodiscard]] std::vector<std::string> getWidgetHoverLines() const override;
    [[nodiscard]] nlohmann::json           toJson() const override;
    void                                   fromJson(nlohmann::json const& obj) override;

protected:
    void updateEffectiveCenter();

    DVec3     mCenter{};
    DVec3     mEffectiveCenter{};
    double    mRadius   = 16;
    double    mRadiusSq = 256;
    BlockSnap mSnap     = BlockSnap::CENTER;
    Direction mMainAxis = Direction::UP;
};

class ShapeCircle : public ShapeCircleBase {
public:
    explicit ShapeCircle();
    ShapeCircle(ShapeType type, Color4f color);

    [[nodiscard]] int getHeight() const { return mHeight; }
    void              setHeight(int h);

    [[nodiscard]] std::vector<std::string> getWidgetHoverLines() const override;
    [[nodiscard]] nlohmann::json           toJson() const override;
    void                                   fromJson(nlohmann::json const& obj) override;

protected:
    [[nodiscard]] Bounds                              getBounds() const override;
    [[nodiscard]] std::optional<std::pair<int, int>> getColumn(int x, int z) const override;

    // The block range along the main axis.
    [[nodiscard]] std::pair<int, int> axisRange() const;
    // The (inclusive) range of block coordinates u on the row v of the 2D
    // shape (center (cu, cv)) that gets extruded along the main axis.
    [[nodiscard]] virtual std::optional<std::pair<int, int>> circleRow(double cu, double cv, int v) const;

    int mHeight = 1;
};

// ShapeSquare: |du| <= r and |dv| <= r, extruded along the main axis.
class ShapeSquare : public ShapeCircle {
public:
    ShapeSquare();

protected:
    [[nodiscard]] std::optional<std::pair<int, int>> circleRow(double cu, double cv, int v) const override;
};

// ShapeRhombus: |du| + |dv| <= r, extruded along the main axis.
class ShapeRhombus : public ShapeCircle {
public:
    ShapeRhombus();

protected:
    [[nodiscard]] std::optional<std::pair<int, int>> circleRow(double cu, double cv, int v) const override;
};

class ShapeSphereBlocky : public ShapeCircleBase {
public:
    ShapeSphereBlocky();

protected:
    [[nodiscard]] Bounds                              getBounds() const override;
    [[nodiscard]] std::optional<std::pair<int, int>> getColumn(int x, int z) const override;
};

// The mob spawning distance spheres (despawn 128, can despawn 32, can spawn
// 24). Same distances on Bedrock Edition.
class ShapeSpawnSphere : public ShapeCircleBase {
public:
    ShapeSpawnSphere(ShapeType type, Color4f color, double radius);

    [[nodiscard]] double getMargin() const { return mMargin; }
    void                 setMargin(double m);

    [[nodiscard]] std::vector<std::string> getWidgetHoverLines() const override;
    [[nodiscard]] nlohmann::json           toJson() const override;
    void                                   fromJson(nlohmann::json const& obj) override;

protected:
    [[nodiscard]] Bounds                              getBounds() const override;
    [[nodiscard]] std::optional<std::pair<int, int>> getColumn(int x, int z) const override;

private:
    double mMargin = 1.5;
};

// ShapeSpawnSphereClippedY: a spawn sphere with the top and bottom cut off.
class ShapeSpawnSphereClippedY : public ShapeSpawnSphere {
public:
    ShapeSpawnSphereClippedY();

    [[nodiscard]] double getTopTrim() const { return mTopTrim; }
    [[nodiscard]] double getBottomTrim() const { return mBottomTrim; }
    void                 setTopTrim(double v);
    void                 setBottomTrim(double v);

    [[nodiscard]] std::vector<std::string> getWidgetHoverLines() const override;
    [[nodiscard]] nlohmann::json           toJson() const override;
    void                                   fromJson(nlohmann::json const& obj) override;

protected:
    [[nodiscard]] std::optional<std::pair<int, int>> getColumn(int x, int z) const override;

private:
    double mTopTrim    = 0;
    double mBottomTrim = 0;
};

// ShapeEllipsoidSpawn: the radius is the x radius.
class ShapeEllipsoidSpawn : public ShapeSpawnSphere {
public:
    ShapeEllipsoidSpawn();

    [[nodiscard]] double getRadiusY() const { return mRadiusY; }
    [[nodiscard]] double getRadiusZ() const { return mRadiusZ; }
    void                 setRadiusY(double v);
    void                 setRadiusZ(double v);

    [[nodiscard]] std::vector<std::string> getWidgetHoverLines() const override;
    [[nodiscard]] nlohmann::json           toJson() const override;
    void                                   fromJson(nlohmann::json const& obj) override;

protected:
    [[nodiscard]] Bounds                              getBounds() const override;
    [[nodiscard]] std::optional<std::pair<int, int>> getColumn(int x, int z) const override;

private:
    double mRadiusY = 24;
    double mRadiusZ = 24;
};

// ShapeTaperedBase: layers from the origin along the direction, the size
// going linearly from the bottom radius to the top radius.
class ShapeTapered : public ShapeBlocky {
public:
    ShapeTapered(ShapeType type, Color4f color);

    [[nodiscard]] BPos const& getOrigin() const { return mOrigin; }
    void                      setOrigin(BPos const& p);
    [[nodiscard]] int         getBottomRadius() const { return mBottomRadius; }
    void                      setBottomRadius(int r);
    [[nodiscard]] int         getTopRadius() const { return mTopRadius; }
    void                      setTopRadius(int r);
    [[nodiscard]] int         getHeight() const { return mHeight; }
    void                      setHeight(int h);
    [[nodiscard]] Direction   getDirection() const { return mDirection; }
    void                      setDirection(Direction d);

    void initAt(DVec3 const& pos) override;

    [[nodiscard]] std::vector<std::string> getWidgetHoverLines() const override;
    [[nodiscard]] nlohmann::json           toJson() const override;
    void                                   fromJson(nlohmann::json const& obj) override;

protected:
    // Whether the layer offset (u, v) is inside a layer of the given size.
    // Monotonic: true for a size means true for any larger size, and false
    // for an offset means false for any offset further out.
    [[nodiscard]] virtual bool isInsideLayer(int u, int v, double boundary) const = 0;

    [[nodiscard]] Bounds                              getBounds() const override;
    [[nodiscard]] std::optional<std::pair<int, int>> getColumn(int x, int z) const override;

private:
    [[nodiscard]] double boundaryAt(int h) const;
    [[nodiscard]] int    layerCount() const { return std::max(1, mHeight); }

    BPos      mOrigin{};
    int       mBottomRadius = 8;
    int       mTopRadius    = 0;
    int       mHeight       = 16;
    Direction mDirection    = Direction::UP;
};

class ShapeCone : public ShapeTapered {
public:
    ShapeCone();

protected:
    [[nodiscard]] bool isInsideLayer(int u, int v, double boundary) const override;
};

class ShapePyramid : public ShapeTapered {
public:
    ShapePyramid();

protected:
    [[nodiscard]] bool isInsideLayer(int u, int v, double boundary) const override;
};

class ShapeDiamondPyramid : public ShapeTapered {
public:
    ShapeDiamondPyramid();

protected:
    [[nodiscard]] bool isInsideLayer(int u, int v, double boundary) const override;
};

class ShapeOctagonPyramid : public ShapeTapered {
public:
    ShapeOctagonPyramid();

protected:
    [[nodiscard]] bool isInsideLayer(int u, int v, double boundary) const override;
};

// ShapeBox: a box between two corners, with per side toggles and grid lines.
class ShapeBox : public ShapeBase {
public:
    ShapeBox();
    ShapeBox(ShapeType type, Color4f color);

    [[nodiscard]] DVec3 const& getCorner1() const { return mCorner1; }
    [[nodiscard]] DVec3 const& getCorner2() const { return mCorner2; }
    void                       setCorner1(DVec3 const& c);
    void                       setCorner2(DVec3 const& c);
    [[nodiscard]] int          getEnabledSidesMask() const { return mSidesMask; }
    void                       setEnabledSidesMask(int mask);
    [[nodiscard]] bool         isSideEnabled(Direction side) const { return (mSidesMask & (1 << static_cast<int>(side))) != 0; }
    [[nodiscard]] bool         isGridEnabled() const { return mGridEnabled; }
    void                       toggleGridEnabled();
    [[nodiscard]] DVec3 const& getGridSize() const { return mGridSize; }
    void                       setGridSize(DVec3 const& v);
    [[nodiscard]] DVec3 const& getGridStartOffset() const { return mGridStart; }
    void                       setGridStartOffset(DVec3 const& v);
    [[nodiscard]] DVec3 const& getGridEndOffset() const { return mGridEnd; }
    void                       setGridEndOffset(DVec3 const& v);

    void initAt(DVec3 const& pos) override;
    void moveTo(DVec3 const& pos) override;

    [[nodiscard]] bool shouldRender() const override;
    bool               needsUpdate(render::OverlayContext const& ctx) override;
    void               update(DVec3 const& cameraPos, render::OverlayContext const& ctx) override;

    [[nodiscard]] std::vector<std::string> getWidgetHoverLines() const override;
    [[nodiscard]] nlohmann::json           toJson() const override;
    void                                   fromJson(nlohmann::json const& obj) override;

protected:
    void setBoxFromCorners();

    DVec3 mCorner1{};
    DVec3 mCorner2{};
    // The (clamped) box: min and max
    DVec3 mMin{0, 0, 0};
    DVec3 mMax{1, 1, 1};
    int   mSidesMask   = 0x3F;
    bool  mGridEnabled = true;
    DVec3 mGridSize{16, 16, 16};
    DVec3 mGridStart{};
    DVec3 mGridEnd{};

private:
    void renderGridLines(DVec3 const& cam);
    void renderGridLinesX(double x, DVec3 const& cam);
    void renderGridLinesY(double y, DVec3 const& cam);
    void renderGridLinesZ(double z, DVec3 const& cam);
};

// ShapeCenteredBox: a box from a center and the width (x), height (y) and
// depth (z).
class ShapeCenteredBox : public ShapeBox {
public:
    ShapeCenteredBox();

    [[nodiscard]] DVec3 const& getCenter() const { return mCenter; }
    void                       setCenter(DVec3 const& c);
    [[nodiscard]] double       getWidth() const { return mWidth; }
    [[nodiscard]] double       getHeight() const { return mHeight; }
    [[nodiscard]] double       getDepth() const { return mDepth; }
    void                       setWidth(double v);
    void                       setHeight(double v);
    void                       setDepth(double v);

    void initAt(DVec3 const& pos) override { setCenter(pos); }
    void moveTo(DVec3 const& pos) override { setCenter(pos); }

    [[nodiscard]] std::vector<std::string> getWidgetHoverLines() const override;
    [[nodiscard]] nlohmann::json           toJson() const override;
    void                                   fromJson(nlohmann::json const& obj) override;

private:
    void setBoxFromDimensions();

    DVec3  mCenter{};
    double mWidth  = 16;
    double mHeight = 16;
    double mDepth  = 16;
};

// ShapeLineBlock: the blocks a line between two points goes through.
class ShapeLineBlock : public ShapeBase {
public:
    ShapeLineBlock();

    [[nodiscard]] DVec3 const& getStartPos() const { return mStart; }
    [[nodiscard]] DVec3 const& getEndPos() const { return mEnd; }
    void                       setStartPos(DVec3 const& p);
    void                       setEndPos(DVec3 const& p);
    [[nodiscard]] BlockSnap    getBlockSnap() const { return mSnap; }
    void                       setBlockSnap(BlockSnap s);

    void initAt(DVec3 const& pos) override;
    void moveTo(DVec3 const& pos) override;

    bool needsUpdate(render::OverlayContext const& ctx) override;
    void update(DVec3 const& cameraPos, render::OverlayContext const& ctx) override;

    [[nodiscard]] std::vector<std::string> getWidgetHoverLines() const override;
    [[nodiscard]] nlohmann::json           toJson() const override;
    void                                   fromJson(nlohmann::json const& obj) override;

private:
    [[nodiscard]] DVec3 snapped(DVec3 const& p) const;

    DVec3     mStart{};
    DVec3     mEnd{};
    BlockSnap mSnap = BlockSnap::CENTER;
};

// ShapeType.createShape()
[[nodiscard]] std::unique_ptr<ShapeBase> createShape(ShapeType type);

} // namespace minihud::shape
