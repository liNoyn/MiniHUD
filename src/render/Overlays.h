// SPDX-License-Identifier: LGPL-3.0-only
// Ports of the minihud.renderer.OverlayRenderer* classes and
// minihud.renderer.RenderContainer (maruohon/minihud, LGPL-3.0).
#pragma once

#include <optional>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "config/Toggles.h"
#include "render/OverlayRenderer.h"

namespace minihud::render {

struct TextPlate;

class OverlayRendererBlockGrid : public BaseOverlayRenderer {
public:
    std::string saveId() const override { return "block_grid"; }
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
};

class OverlayRendererRegion : public BaseOverlayRenderer {
public:
    std::string saveId() const override { return "region_files"; }
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
};

class OverlayRendererSlimeChunks : public BaseOverlayRenderer {
public:
    std::string    saveId() const override { return "slime_chunks"; }
    bool           renderThrough() const override;
    void           onEnabled() override;
    bool           shouldRender() const override;
    bool           needsUpdate(OverlayContext const& ctx) override;
    void           update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
    nlohmann::json toJson() const override;
    void           fromJson(nlohmann::json const& obj) override;

private:
    double mTopY = 80;
};

class OverlayRendererSpawnableChunks : public BaseOverlayRenderer {
public:
    explicit OverlayRendererSpawnableChunks(Renderer toggle) : mToggle(toggle) {}
    std::string    saveId() const override;
    void           onEnabled() override;
    bool           shouldRender() const override;
    bool           needsUpdate(OverlayContext const& ctx) override;
    void           update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
    nlohmann::json toJson() const override;
    void           fromJson(nlohmann::json const& obj) override;
    void           setNewPos(BPos p) { mNewPos = p; }

private:
    Renderer            mToggle;
    BPos                mPosCenter{};
    std::optional<BPos> mNewPos;
    std::optional<double> mTopY;
};

class OverlayRendererRandomTickableChunks : public BaseOverlayRenderer {
public:
    explicit OverlayRendererRandomTickableChunks(Renderer toggle) : mToggle(toggle) {}
    std::string    saveId() const override;
    void           onEnabled() override;
    bool           shouldRender() const override;
    bool           needsUpdate(OverlayContext const& ctx) override;
    void           update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
    nlohmann::json toJson() const override;
    void           fromJson(nlohmann::json const& obj) override;
    void           setNewPos(DVec3 p) { mNewPos = p; }

private:
    void renderChunkEdge(ChunkPos const& cp, Direction side, DVec3 const& cameraPos, Color4f const& color, OverlayContext const& ctx);

    Renderer             mToggle;
    DVec3                mPos{};
    std::optional<DVec3> mNewPos;
};

class OverlayRendererSpawnableColumnHeights : public BaseOverlayRenderer {
public:
    std::string saveId() const override { return "spawnable_column_heights"; }
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
    void        markChunkChanged(int cx, int cz);

private:
    std::unordered_set<std::int64_t> mChangedChunks;
    std::int64_t                     mLastCheckTime = 0;
};

class OverlayRendererBeaconRange : public BaseOverlayRenderer {
public:
    std::string saveId() const override { return "beacon_range"; }
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
    void        clear() override;
    void        checkNeedsUpdate(BPos const& pos, bool isBeacon);
    void        checkNeedsUpdate(ChunkPos const& cp);

    // OverlayRenderer.renderBeaconBoxForPlayerIfHoldingItem()
    static void renderHeldBeaconPreview(DVec3 const& cameraPos, OverlayContext const& ctx, VertexBuilder& quads, VertexBuilder& lines);
    static Color4f getColorForLevel(int level);

private:
    std::set<BPos>     mBeaconPositions;
    std::set<ChunkPos> mBeaconChunks;
    std::int64_t       mLastAutoUpdate = 0;
};

class OverlayRendererLightLevel : public BaseOverlayRenderer {
public:
    std::string saveId() const override { return "light_level"; }
    bool        renderThrough() const override;
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;

private:
    struct LightLevelInfo {
        BPos   pos;
        double y; // the marker height (lightLevelAutoHeight)
        int    block;
        int    sky;
    };
    void updateLightLevels(OverlayContext const& ctx, BPos const& center);
    void renderLightLevels(DVec3 const& cameraPos, OverlayContext const& ctx);

    std::vector<LightLevelInfo> mLightInfoList;
    Direction                   mLastDirection = Direction::NORTH;
};

// BaseBlockPositionListOverlayRenderer
class BlockPositionListOverlayRenderer : public BaseOverlayRenderer {
public:
    struct OrderedPos {
        BPos pos;
        int  order;
    };
    using PositionMap = std::unordered_map<std::int64_t, std::vector<OrderedPos>>;

    bool needsUpdate(OverlayContext const& ctx) override;
    void update(DVec3 const& cameraPos, OverlayContext const& ctx) override;

    // renderPositionText()
    void renderPositionText(DVec3 const& cameraPos, OverlayContext const& ctx, VertexBuilder& quads);

protected:
    [[nodiscard]] virtual Color4f     overlayColor() const = 0;
    [[nodiscard]] virtual bool        isDirty() const      = 0;
    [[nodiscard]] virtual PositionMap positions()          = 0;

    PositionMap   mTextPositions;
    mutable bool  mWasDisabled  = true;
    std::uint64_t mSeenRevision = ~0ull;
    int          mUpdatePositionHysteresis = 16;
    int          mOverlayRenderChunkRange  = 8;
    int          mTextRenderChunkRange     = 2;
};

class OverlayRendererSpawnerPositions : public BlockPositionListOverlayRenderer {
public:
    std::string saveId() const override { return "spawner_positions"; }
    bool        shouldRender() const override;

protected:
    Color4f     overlayColor() const override;
    bool        isDirty() const override;
    PositionMap positions() override;
};

class OverlayRendererWaterFalls : public BlockPositionListOverlayRenderer {
public:
    std::string saveId() const override { return "water_falls"; }
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;

protected:
    Color4f     overlayColor() const override;
    bool        isDirty() const override;
    PositionMap positions() override;
};

class OverlayRendererStructures : public BaseOverlayRenderer {
public:
    std::string saveId() const override { return "structures"; }
    bool        renderThrough() const override;
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
};

// ---------------------------------------------------------------- MiniHUD 1.21
// Ports of sakura-ryoko/minihud (LGPL-3.0) OverlayRendererBiomeBorders,
// OverlayRendererConduitRange, OverlayRendererLightningRodRange and
// OverlayRendererVillagerInfo.

class OverlayRendererBiomeBorders : public BaseOverlayRenderer {
public:
    struct Quad {
        int       x, y, z; // start block
        int       width, height;
        Direction side;
        int       biomeId;
    };

    std::string saveId() const override { return ""; }
    bool        useCulling() const override { return true; }
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
    void        onEnabled() override;
    void        clear() override;

private:
    std::unordered_map<std::int64_t, std::vector<Quad>> mQuads; // sub chunk -> quads
    std::optional<BPos>                                 mCenter; // sub chunk coordinates
    int                                                 mDimension    = -1;
    bool                                                mHasPending   = false;
    bool                                                mPendingBuildable = false;
    std::int64_t                                        mLastPendingTry = 0;
};

class OverlayRendererConduitRange : public BaseOverlayRenderer {
public:
    std::string saveId() const override { return ""; }
    bool        renderThrough() const override;
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;

private:
    std::int64_t mLastUpdate = 0;
};

class OverlayRendererLightningRodRange : public BaseOverlayRenderer {
public:
    std::string saveId() const override { return ""; }
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
    void        onBlockChanged(BPos const& pos, bool isRod);
    void        clear() override;

private:
    std::set<BPos> mRods;
    std::set<BPos> mEligible;
    BPos           mScanCenter{};
    bool           mRescan = true;
};

class OverlayRendererVillagerInfo : public BaseOverlayRenderer {
public:
    std::string saveId() const override { return ""; }
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const&) override { return false; }
    void        update(DVec3 const&, OverlayContext const&) override {}

    // Client tick: refreshes the trade / conversion data (integrated server).
    void onClientTick(OverlayContext const& ctx);
    // The text plates (render/TextPlates.h), each HUD frame.
    void producePlates(std::vector<TextPlate>& out);
    void clear() override;
};

// Village bounds, points of interest and dwellers (Bedrock addition).
class OverlayRendererVillages : public BaseOverlayRenderer {
public:
    std::string saveId() const override { return ""; }
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;
    void        clear() override;
    void        producePlates(std::vector<TextPlate>& out);

private:
    std::uint64_t mGeneration = ~0ull;
};
void tickVillages(OverlayContext const& ctx);
void clearVillages();
void renderVillagerLinks(DVec3 const& cam, OverlayContext const& ctx, VertexBuilder& quads, VertexBuilder& lines);

// Bedrock versions of the vanilla Java debug renderers MiniHUD toggles
// (DebugRendererCollisionBox, ...SolidFace, ...HeightMap, ...Water).
class OverlayRendererDebug : public BaseOverlayRenderer {
public:
    explicit OverlayRendererDebug(Renderer toggle) : mToggle(toggle) {}
    std::string saveId() const override { return ""; }
    bool        shouldRender() const override;
    bool        needsUpdate(OverlayContext const& ctx) override;
    void        update(DVec3 const& cameraPos, OverlayContext const& ctx) override;

private:
    Renderer     mToggle;
    std::int64_t mLastUpdateTime = 0;
};

// Entity hitboxes / supporting blocks (debug toggles), drawn every frame.
void renderEntityDebug(DVec3 const& cameraPos, OverlayContext const& ctx, VertexBuilder& quads, VertexBuilder& lines);

namespace overlays {
OverlayRendererBlockGrid&                 blockGrid();
OverlayRendererBeaconRange&               beaconRange();
OverlayRendererLightLevel&                lightLevel();
OverlayRendererRandomTickableChunks&      randomTicksFixed();
OverlayRendererRandomTickableChunks&      randomTicksPlayer();
OverlayRendererRegion&                    regionFiles();
OverlayRendererSlimeChunks&               slimeChunks();
OverlayRendererSpawnableChunks&           spawnableChunksFixed();
OverlayRendererSpawnableChunks&           spawnableChunksPlayer();
OverlayRendererSpawnableColumnHeights&    spawnableColumnHeights();
OverlayRendererSpawnerPositions&          spawnerPositions();
OverlayRendererStructures&                structures();
OverlayRendererWaterFalls&                waterFalls();
OverlayRendererBiomeBorders&              biomeBorders();
OverlayRendererConduitRange&              conduitRange();
OverlayRendererLightningRodRange&         lightningRodRange();
OverlayRendererVillagerInfo&              villagerInfo();
OverlayRendererVillages&                  villages();

// RenderContainer + the toggle callbacks, block change listeners and the
// per world save data of the renderers.
void registerAll();
void unregisterAll();
// The renderer belonging to a toggle (nullptr for the shape renderer).
BaseOverlayRenderer* forToggle(Renderer toggle);
} // namespace overlays

} // namespace minihud::render
